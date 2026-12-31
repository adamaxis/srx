#pragma once

#include "shadowrun_ghidra/session/runner_record_access_conversion.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"

#include <cstdint>
#include <cstddef>
#include <optional>

namespace shadowrun::ghidra_conversion::qt_runtime {

std::optional<bool> consume_inventory_source_item(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    std::uint8_t item_code);

std::optional<bool> discard_inventory_source_item(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    std::size_t slot, bool preview);

} // namespace shadowrun::ghidra_conversion::qt_runtime
