#include "shadowrun_ghidra/menus/inventory_action_conversion.hpp"

namespace {

bool expect(const bool condition) {
    return condition;
}

} // namespace

int main() {
    using namespace shadowrun::ghidra_conversion;

    RunnerRecordFields record{};
    record.inventory_item_codes[5] = 0x15U;
    record.inventory_phase_bytes[5] = 4U;
    const auto selected = read_selected_inventory_item(record, 1U, 2U);
    if (!expect(selected && selected->slot == 5U &&
                selected->item_code == 0x15U && selected->phase == 4U)) {
        return 1;
    }
    if (!expect(!read_selected_inventory_item(record, 0U, 0U))) {
        return 2;
    }

    InventoryActionMenuState menu{};
    menu.column = 1U;
    menu.row = 2U;
    auto result = advance_inventory_action_loop(
        record, menu, InventoryActionInput{false, false, true, false, false});
    if (!expect(result.event == InventoryActionEvent::opened && menu.open)) {
        return 3;
    }
    result = advance_inventory_action_loop(
        record, menu, InventoryActionInput{false, true, false, false, false});
    if (!expect(result.event == InventoryActionEvent::action_moved &&
                menu.action_selector == 3U)) {
        return 4;
    }
    result = advance_inventory_action_loop(
        record, menu, InventoryActionInput{false, false, true, false, false});
    if (!expect(result.event == InventoryActionEvent::dispatched &&
                result.choice == InventoryActionChoice::discard &&
                !menu.open)) {
        return 5;
    }

    if (!expect(convert_equipped_ammo(50U, 100U, 25U) == 13U &&
                convert_equipped_ammo(3U, 6U, 12U) == 6U &&
                convert_equipped_ammo(1U, 7U, 50U) == 8U &&
                convert_equipped_ammo(15U, 0U, 50U) == 8U)) {
        return 6;
    }

    std::array<RunnerRecordFields, kInventoryTradePartySlotCount> party{};
    std::array<bool, kInventoryTradePartySlotCount> active_party{
        true, false, false};
    party[0].inventory_item_codes[0] = 0x15U;
    party[0].inventory_phase_bytes[0] = 6U;
    const SelectedInventoryItem party_item{0U, 0x15U, 6U};
    InventoryTradeState trade_state{};
    auto trade = begin_inventory_trade(
        party, active_party, 0U, party_item, trade_state);
    if (!expect(trade.event == InventoryTradeEvent::no_recipient &&
                !trade_state.open)) {
        return 7;
    }

    active_party = {true, true, true};
    party[1].inventory_item_codes.fill(1U);
    trade = begin_inventory_trade(
        party, active_party, 0U, party_item, trade_state);
    if (!expect(trade.event == InventoryTradeEvent::recipient_opened &&
                trade.recipient_slot == 1U &&
                trade.recipient_inventory_full &&
                !trade.yes_selected && trade_state.open)) {
        return 8;
    }
    trade = advance_inventory_trade(
        party, active_party, trade_state,
        InventoryTradeInput{false, false, true});
    if (!expect(trade.event == InventoryTradeEvent::full_recipient_advanced &&
                trade.recipient_slot == 2U &&
                !trade.recipient_inventory_full &&
                trade.recipient_inventory_slot == 0U &&
                !trade.yes_selected)) {
        return 9;
    }
    trade = advance_inventory_trade(
        party, active_party, trade_state,
        InventoryTradeInput{true, false, false});
    if (!expect(trade.event == InventoryTradeEvent::choice_moved &&
                trade.yes_selected)) {
        return 10;
    }
    trade = advance_inventory_trade(
        party, active_party, trade_state,
        InventoryTradeInput{false, false, true});
    if (!expect(trade.event == InventoryTradeEvent::transfer_requested &&
                !trade_state.open &&
                party[0].inventory_item_codes[0] == 0x15U &&
                party[2].inventory_item_codes[0] == 0U)) {
        return 11;
    }

    if (!expect(route_field_command(2U) == FieldCommandRoute::clips &&
                route_field_command(6U) ==
                    FieldCommandRoute::pocket_secretary &&
                !route_field_command(7U))) {
        return 12;
    }
    return 0;
}
