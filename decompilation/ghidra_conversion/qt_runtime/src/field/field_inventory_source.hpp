#pragma once

#include "shadowrun_ghidra/session/runner_record_access_conversion.hpp"
#include "shadowrun_ghidra/menus/inventory_action_conversion.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"

#include <cstdint>
#include <cstddef>
#include <optional>

namespace shadowrun::ghidra_conversion::qt_runtime {

enum class EquipmentMutation : std::uint8_t {
    no_change,
    equipped,
    unequipped,
    armor_equipped,
    armor_unequipped,
    rejected_item_action,
    invalid_selection,
};

enum class SelectedItemBranch : std::uint8_t {
    first_aid,
    automatic_use,
    weapon_or_gear,
    armor,
};

std::optional<bool> consume_inventory_source_item(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    std::uint8_t item_code);

std::optional<bool> discard_inventory_source_item(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    std::size_t slot, bool preview);

std::optional<bool> transfer_inventory_source_item(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& source,
    std::size_t source_slot, std::uint8_t item_code,
    RunnerRecordFields& destination, std::size_t destination_slot);

std::optional<SelectedItemBranch> classify_inventory_source_item(
    scripting::GameScriptRuntime& scripts, std::uint8_t item_code,
    bool pending_medical);

std::optional<bool> can_trade_inventory_source_item(
    scripting::GameScriptRuntime& scripts, std::uint8_t item_code);

std::optional<EquipmentMutation> toggle_inventory_source_equipment(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    std::size_t selected_slot, std::uint8_t item_code);

} // namespace shadowrun::ghidra_conversion::qt_runtime
