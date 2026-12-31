#pragma once

#include "shadowrun_ghidra/session/runner_record_access_conversion.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace shadowrun::ghidra_conversion {

// ROM 0x10D30/0x11740 command selectors.  Selectors zero and one are the
// two inventory columns; the remaining values enter their own source panel.
enum class FieldCommandRoute : std::uint8_t {
    inventory_left = 0,
    inventory_right = 1,
    clips = 2,
    attributes_and_skills = 3,
    cyberware = 4,
    magic = 5,
    pocket_secretary = 6,
};

std::optional<FieldCommandRoute> route_field_command(
    std::uint8_t source_selector);

struct SelectedInventoryItem {
    std::size_t slot = 0;
    std::uint8_t item_code = 0;
    std::uint8_t phase = 0;
};

// ROM 0x12148: FFF0D0 selects the column and FFF0D1 selects the row.  The
// source reads record + 0x66 + 2*row + column; no item is synthesized when
// the cell is empty.
std::optional<SelectedInventoryItem> read_selected_inventory_item(
    const RunnerRecordFields& record,
    std::uint8_t column,
    std::uint8_t row);

enum class InventoryActionChoice : std::uint8_t {
    equip_or_use = 2,
    discard = 3,
    trade = 4,
    cancel = 5,
};

struct InventoryActionInput {
    bool left = false;
    bool right = false;
    bool confirm = false;
    bool cancel = false;
    bool start = false;
};

struct InventoryActionMenuState {
    std::uint8_t column = 0;
    std::uint8_t row = 0;
    std::uint8_t action_selector =
        static_cast<std::uint8_t>(InventoryActionChoice::equip_or_use);
    bool open = false;
};

enum class InventoryActionEvent : std::uint8_t {
    no_change,
    empty_cell,
    opened,
    action_moved,
    dispatched,
    closed,
};

struct InventoryActionResult {
    InventoryActionEvent event = InventoryActionEvent::no_change;
    std::optional<SelectedInventoryItem> item;
    std::optional<InventoryActionChoice> choice;
};

// ROM 0x11740 and inline 0x118C6.  The first confirm opens the four-choice
// action row; a later confirm dispatches the selected choice.  Left/right
// wraps 2..5 while cancel/start returns to the saved inventory cell.
InventoryActionResult advance_inventory_action_loop(
    const RunnerRecordFields& record,
    InventoryActionMenuState& state,
    const InventoryActionInput& input);

// ROM 0x125FA/0x12256..0x12284.  When the old item is a weapon, the source
// first converts loaded rounds to a remaining-ammo percentage (rounding that
// division up), then scales the percentage to the selected weapon's +0x24
// limit (rounding half up). With old_factor == 0, old_rounds is already the
// stored percentage. Factors are extracted item-record fields, not ROM
// addresses retained by the host conversion.
std::uint8_t convert_equipped_ammo(std::uint8_t old_rounds,
                                   std::uint8_t old_factor,
                                   std::uint8_t new_factor);

inline constexpr std::size_t kInventoryTradePartySlotCount = 3U;

struct InventoryTradeState {
    bool open = false;
    SelectedInventoryItem selected_item{};
    std::size_t source_slot = 0U;
    std::size_t recipient_slot = 0U;
    std::size_t recipient_inventory_slot = 0U;
    bool recipient_inventory_full = false;
    bool yes_selected = false;
};

enum class InventoryTradeEvent : std::uint8_t {
    no_change,
    no_recipient,
    recipient_opened,
    choice_moved,
    recipient_advanced,
    full_recipient_advanced,
    finished,
    transfer_requested,
    transfer_failed,
};

struct InventoryTradeInput {
    bool left = false;
    bool right = false;
    bool confirm = false;
};

struct InventoryTradeResult {
    InventoryTradeEvent event = InventoryTradeEvent::no_change;
    std::size_t recipient_slot = 0U;
    std::size_t recipient_inventory_slot = 0U;
    bool recipient_inventory_full = false;
    bool yes_selected = false;
};

// ROM 0x12836/0x1288E scan the next active record, skipping the source runner,
// and 0x1296A lets the player toggle Yes/No before advancing or transferring.
InventoryTradeResult begin_inventory_trade(
    const std::array<RunnerRecordFields, kInventoryTradePartySlotCount>&
        records,
    const std::array<bool, kInventoryTradePartySlotCount>& active_slots,
    std::size_t source_slot,
    const SelectedInventoryItem& selected,
    InventoryTradeState& state);

InventoryTradeResult advance_inventory_trade(
    const std::array<RunnerRecordFields, kInventoryTradePartySlotCount>& records,
    const std::array<bool, kInventoryTradePartySlotCount>& active_slots,
    InventoryTradeState& state,
    const InventoryTradeInput& input);

} // namespace shadowrun::ghidra_conversion
