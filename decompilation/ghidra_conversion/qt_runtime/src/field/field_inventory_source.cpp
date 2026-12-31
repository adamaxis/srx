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

} // namespace shadowrun::ghidra_conversion::qt_runtime
