#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"

#include <filesystem>
#include <string>

using shadowrun::ghidra_conversion::scripting::GameScriptRuntime;

int main() {
    GameScriptRuntime scripts;
    const bool loaded = scripts.load_package(
        SHADOWRUN_GAMEPLAY_SCRIPT_ROOT,
        std::filesystem::path(SHADOWRUN_GHIDRA_ASSET_ROOT) / "dialogue" /
            "script-text.json");
    const auto values = scripts.execute_console_lua(
        "console_counter = 42\nreturn console_counter, type(game)");
    const auto error = scripts.execute_console_lua(
        "error('debug console probe')");
    return loaded && values == "42\ttable" &&
                   error.find("debug console probe") != std::string::npos &&
                   scripts.execute_console_lua("return console_counter") ==
                       "42"
               ? 0
               : 1;
}
