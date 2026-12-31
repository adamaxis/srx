#include "field_inventory_source.hpp"

#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

std::optional<bool> consume_inventory_source_item(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    const std::uint8_t item_code) {
    std::vector<std::int64_t> arguments{item_code};
    arguments.insert(arguments.end(), runner.inventory_item_codes.begin(),
                     runner.inventory_item_codes.end());
    arguments.insert(arguments.end(), runner.inventory_phase_bytes.begin(),
                     runner.inventory_phase_bytes.end());
    const auto result = scripts.call_integers(
        "menu.rules.inventory", "consume_source_item", arguments);
    if (!result.has_value() || result->size() != 3U ||
        result->at(0U) < 0 || result->at(0U) > 8 ||
        result->at(1U) < 0 || result->at(1U) > 0xFF ||
        result->at(2U) < 0 || result->at(2U) > 0xFF) {
        return std::nullopt;
    }
    if (result->at(0U) == 0) return false;
    const auto slot = static_cast<std::size_t>(result->at(0U) - 1);
    runner.inventory_item_codes[slot] =
        static_cast<std::uint8_t>(result->at(1U));
    runner.inventory_phase_bytes[slot] =
        static_cast<std::uint8_t>(result->at(2U));
    if (runner.equipped_inventory_slot == static_cast<std::int8_t>(slot) &&
        result->at(1U) == 0) {
        runner.equipped_inventory_slot = -1;
        runner.equipped_item_code = 0U;
    }
    return true;
}

std::optional<bool> discard_inventory_source_item(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    const std::size_t slot, const bool preview) {
    if (slot >= runner.inventory_item_codes.size()) return false;
    std::vector<std::int64_t> arguments{
        preview ? 1 : 0, static_cast<std::int64_t>(slot),
        runner.equipped_inventory_slot,
        runner.equipped_item_code, runner.ammo_rounds,
        runner.equipped_armor_index};
    arguments.insert(arguments.end(), runner.inventory_item_codes.begin(),
                     runner.inventory_item_codes.end());
    arguments.insert(arguments.end(), runner.inventory_phase_bytes.begin(),
                     runner.inventory_phase_bytes.end());
    const auto result = scripts.call_integers(
        "menu.rules.inventory", "discard_source_item", arguments);
    if (!result.has_value() || result->empty()) return std::nullopt;
    if (result->at(0U) == 0) return false;
    if (result->at(0U) != 1) return std::nullopt;
    if (preview) return result->size() == 1U
                          ? std::optional<bool>(true)
                          : std::nullopt;
    if (result->size() != 21U || result->at(17U) < -1 ||
        result->at(17U) > 7 || result->at(18U) < 0 ||
        result->at(18U) > 0xFF || result->at(19U) < 0 ||
        result->at(19U) > 0xFF || result->at(20U) < 0 ||
        result->at(20U) > 0xFF) {
        return std::nullopt;
    }
    for (std::size_t index = 0; index < runner.inventory_item_codes.size();
         ++index) {
        if (result->at(index + 1U) < 0 || result->at(index + 1U) > 0xFF ||
            result->at(index + 9U) < 0 || result->at(index + 9U) > 0xFF) {
            return std::nullopt;
        }
    }
    for (std::size_t index = 0; index < runner.inventory_item_codes.size();
         ++index) {
        runner.inventory_item_codes[index] =
            static_cast<std::uint8_t>(result->at(index + 1U));
        runner.inventory_phase_bytes[index] =
            static_cast<std::uint8_t>(result->at(index + 9U));
    }
    runner.equipped_inventory_slot =
        static_cast<std::int8_t>(result->at(17U));
    runner.equipped_item_code = static_cast<std::uint8_t>(result->at(18U));
    runner.ammo_rounds = static_cast<std::uint8_t>(result->at(19U));
    runner.equipped_armor_index = static_cast<std::uint8_t>(result->at(20U));
    return true;
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
