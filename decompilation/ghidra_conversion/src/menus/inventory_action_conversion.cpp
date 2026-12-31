#include "shadowrun_ghidra/menus/inventory_action_conversion.hpp"

#include <algorithm>
#include <cstdint>

namespace shadowrun::ghidra_conversion {
namespace {

std::uint16_t active_weapon_ammo_percent(const std::uint8_t rounds,
                                         const std::uint8_t capacity) {
    const auto numerator = static_cast<std::uint32_t>(rounds) * 100U;
    if (capacity == 0U) {
        // ROM 0x125FA skips DIVU when the item factor is zero and then keeps
        // the low byte of rounds * 100 in the shared +0x4E meter.
        return static_cast<std::uint16_t>(numerator & 0xFFFFU);
    }
    auto percent = numerator / capacity;
    if ((numerator % capacity) != 0U) {
        // The source increments for any nonzero division remainder.
        ++percent;
    }
    return static_cast<std::uint16_t>(percent & 0xFFFFU);
}

std::uint8_t scale_ammo_percent_to_capacity(
    const std::uint16_t percent, const std::uint8_t capacity) {
    const auto scaled = static_cast<std::uint32_t>(percent) * capacity;
    auto result = scaled / 100U;
    if ((scaled % 100U) >= 50U) {
        ++result;
    }
    return static_cast<std::uint8_t>(std::min<std::uint32_t>(result, 0xFFU));
}

} // namespace

std::optional<FieldCommandRoute> route_field_command(
    const std::uint8_t source_selector) {
    if (source_selector > 6U) {
        return std::nullopt;
    }
    return static_cast<FieldCommandRoute>(source_selector);
}

std::optional<SelectedInventoryItem> read_selected_inventory_item(
    const RunnerRecordFields& record,
    const std::uint8_t column,
    const std::uint8_t row) {
    if (column > 1U || row > 3U) {
        return std::nullopt;
    }
    const auto slot = static_cast<std::size_t>(row) * 2U + column;
    const auto item_code = record.inventory_item_codes[slot];
    if (item_code == 0U) {
        return std::nullopt;
    }
    return SelectedInventoryItem{
        slot, item_code, record.inventory_phase_bytes[slot]};
}

namespace {

std::uint8_t wrap_action_selector(const std::uint8_t current,
                                  const bool move_left,
                                  const bool move_right) {
    if (move_left && !move_right) {
        return current <= 2U ? 5U : static_cast<std::uint8_t>(current - 1U);
    }
    if (move_right && !move_left) {
        return current >= 5U ? 2U : static_cast<std::uint8_t>(current + 1U);
    }
    return current;
}

InventoryActionChoice choice_from_selector(const std::uint8_t selector) {
    return static_cast<InventoryActionChoice>(
        std::clamp<std::uint8_t>(selector, 2U, 5U));
}

} // namespace

InventoryActionResult advance_inventory_action_loop(
    const RunnerRecordFields& record,
    InventoryActionMenuState& state,
    const InventoryActionInput& input) {
    if (!state.open) {
        if (!input.confirm) {
            return {};
        }
        const auto selected = read_selected_inventory_item(
            record, state.column, state.row);
        if (!selected) {
            return {InventoryActionEvent::empty_cell, std::nullopt,
                    std::nullopt};
        }
        state.open = true;
        state.action_selector = 2U;
        return {InventoryActionEvent::opened, selected, std::nullopt};
    }

    const auto next_selector = wrap_action_selector(
        state.action_selector, input.left, input.right);
    if (next_selector != state.action_selector) {
        state.action_selector = next_selector;
        return {InventoryActionEvent::action_moved, std::nullopt,
                choice_from_selector(state.action_selector)};
    }

    if (input.cancel || input.start) {
        state.open = false;
        state.action_selector = 2U;
        return {InventoryActionEvent::closed, std::nullopt, std::nullopt};
    }
    if (!input.confirm) {
        return {};
    }

    const auto selected = read_selected_inventory_item(
        record, state.column, state.row);
    if (!selected) {
        state.open = false;
        state.action_selector = 2U;
        return {InventoryActionEvent::empty_cell, std::nullopt,
                    std::nullopt};
    }

    const auto choice = choice_from_selector(state.action_selector);
    if (choice == InventoryActionChoice::cancel) {
        state.open = false;
        state.action_selector = 2U;
        return {InventoryActionEvent::closed, selected, choice};
    }

    state.open = false;
    state.action_selector = 2U;
    return {InventoryActionEvent::dispatched, selected, choice};
}

std::uint8_t convert_equipped_ammo(const std::uint8_t old_rounds,
                                   const std::uint8_t old_factor,
                                   const std::uint8_t new_factor) {
    if (new_factor == 0U) {
        return 0U;
    }
    const auto normalized_percent = old_factor == 0U
        ? static_cast<std::uint32_t>(old_rounds)
        : static_cast<std::uint32_t>(
              active_weapon_ammo_percent(old_rounds, old_factor));
    return scale_ammo_percent_to_capacity(
        static_cast<std::uint16_t>(normalized_percent), new_factor);
}

namespace {

std::optional<std::size_t> next_inventory_trade_recipient(
    const std::array<bool, kInventoryTradePartySlotCount>& active_slots,
    const std::size_t source_slot,
    const std::size_t after_slot) {
    if (source_slot >= kInventoryTradePartySlotCount ||
        after_slot >= kInventoryTradePartySlotCount) {
        return std::nullopt;
    }
    for (std::size_t step = 1U; step <= kInventoryTradePartySlotCount; ++step) {
        const auto candidate =
            (after_slot + step) % kInventoryTradePartySlotCount;
        if (candidate != source_slot && active_slots[candidate]) {
            return candidate;
        }
    }
    return std::nullopt;
}

void select_inventory_trade_recipient(
    const std::array<RunnerRecordFields, kInventoryTradePartySlotCount>&
        records,
    const std::size_t recipient_slot,
    InventoryTradeState& state) {
    state.recipient_slot = recipient_slot;
    const auto& items = records[recipient_slot].inventory_item_codes;
    const auto free_slot = std::find(items.begin(), items.end(), 0U);
    state.recipient_inventory_full = free_slot == items.end();
    state.recipient_inventory_slot = state.recipient_inventory_full
        ? 0U
        : static_cast<std::size_t>(free_slot - items.begin());
    // FFF114 is cleared and toggled by the initial 0x127B0 draw, making No
    // the source default every time a new recipient is shown.
    state.yes_selected = false;
}

InventoryTradeResult inventory_trade_result(
    const InventoryTradeEvent event,
    const InventoryTradeState& state) {
    return InventoryTradeResult{event, state.recipient_slot,
                                state.recipient_inventory_slot,
                                state.recipient_inventory_full,
                                state.yes_selected};
}

} // namespace

InventoryTradeResult begin_inventory_trade(
    const std::array<RunnerRecordFields, kInventoryTradePartySlotCount>&
        records,
    const std::array<bool, kInventoryTradePartySlotCount>& active_slots,
    const std::size_t source_slot,
    const SelectedInventoryItem& selected,
    InventoryTradeState& state) {
    state = InventoryTradeState{};
    if (source_slot >= kInventoryTradePartySlotCount ||
        !active_slots[source_slot] ||
        selected.slot >= records[source_slot].inventory_item_codes.size() ||
        records[source_slot].inventory_item_codes[selected.slot] !=
            selected.item_code ||
        selected.item_code == 0U) {
        return inventory_trade_result(InventoryTradeEvent::transfer_failed,
                                      state);
    }

    state.open = true;
    state.selected_item = selected;
    state.source_slot = source_slot;
    const auto recipient = next_inventory_trade_recipient(
        active_slots, source_slot, source_slot);
    if (!recipient.has_value()) {
        state = InventoryTradeState{};
        return inventory_trade_result(InventoryTradeEvent::no_recipient,
                                      state);
    }
    select_inventory_trade_recipient(records, *recipient, state);
    return inventory_trade_result(InventoryTradeEvent::recipient_opened,
                                  state);
}

InventoryTradeResult advance_inventory_trade(
    const std::array<RunnerRecordFields, kInventoryTradePartySlotCount>& records,
    const std::array<bool, kInventoryTradePartySlotCount>& active_slots,
    InventoryTradeState& state,
    const InventoryTradeInput& input) {
    if (!state.open) {
        return inventory_trade_result(InventoryTradeEvent::no_change, state);
    }
    if (input.left || input.right) {
        state.yes_selected = !state.yes_selected;
        return inventory_trade_result(InventoryTradeEvent::choice_moved,
                                      state);
    }
    if (!input.confirm) {
        return inventory_trade_result(InventoryTradeEvent::no_change, state);
    }

    if (state.recipient_inventory_full || !state.yes_selected) {
        const auto recipient = next_inventory_trade_recipient(
            active_slots, state.source_slot, state.recipient_slot);
        if (!recipient.has_value()) {
            state.open = false;
            return inventory_trade_result(InventoryTradeEvent::finished,
                                          state);
        }
        const auto event = state.recipient_inventory_full
            ? InventoryTradeEvent::full_recipient_advanced
            : InventoryTradeEvent::recipient_advanced;
        select_inventory_trade_recipient(records, *recipient, state);
        return inventory_trade_result(event, state);
    }

    state.open = false;
    return inventory_trade_result(InventoryTradeEvent::transfer_requested,
                                  state);
}

} // namespace shadowrun::ghidra_conversion
