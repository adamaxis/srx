#include "console_lua_executor.hpp"

namespace shadowrun::ghidra_conversion::scripting::detail {
namespace {

std::string lua_error_text(lua_State* state) {
    const auto* message = lua_tostring(state, -1);
    return message == nullptr ? "Lua reported a non-string error"
                              : std::string(message);
}

} // namespace

std::string execute_console_lua(lua_State* state,
                                const std::string_view source) {
    if (state == nullptr) {
        return "Lua runtime is unavailable";
    }
    const int stack_base = lua_gettop(state);
    // Make the reusable Lua debug commands available to every console entry.
    lua_getglobal(state, "Debug");
    const bool has_debug = !lua_isnil(state, -1);
    lua_pop(state, 1);
    if (!has_debug) {
        lua_getglobal(state, "require");
        if (lua_isfunction(state, -1)) {
            lua_pushliteral(state, "debug_console");
            ScopedInstructionBudget budget(state);
            lua_pcall(state, 1, 0, 0);
        }
        lua_settop(state, stack_base);
    }
    const auto* bytes = source.empty() ? "" : source.data();
    if (luaL_loadbufferx(state, bytes, source.size(), "=(debug console)",
                         nullptr) != LUA_OK) {
        const auto output = lua_error_text(state);
        lua_settop(state, stack_base);
        return output;
    }

    std::string output;
    {
        ScopedInstructionBudget budget(state);
        if (lua_pcall(state, 0, LUA_MULTRET, 0) != LUA_OK) {
            output = lua_error_text(state);
        } else {
            const int result_count = lua_gettop(state) - stack_base;
            for (int index = stack_base + 1;
                 index <= stack_base + result_count; ++index) {
                if (index > stack_base + 1) {
                    output.push_back('\t');
                }
                const int type = lua_type(state, index);
                if (type == LUA_TSTRING || type == LUA_TNUMBER) {
                    std::size_t length = 0U;
                    const auto* text = lua_tolstring(state, index, &length);
                    output.append(text, length);
                } else if (type == LUA_TBOOLEAN) {
                    output += lua_toboolean(state, index) ? "true" : "false";
                } else if (type == LUA_TNIL) {
                    output += "nil";
                } else {
                    output += lua_typename(state, type);
                }
            }
        }
    }
    lua_settop(state, stack_base);
    return output;
}

} // namespace shadowrun::ghidra_conversion::scripting::detail
