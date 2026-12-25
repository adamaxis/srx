#pragma once

#include <string>
#include <string_view>

extern "C" {
#include "lauxlib.h"
#include "lua.h"
}

namespace shadowrun::ghidra_conversion::scripting::detail {

inline constexpr int kScriptInstructionBudget = 100000;

inline void instruction_budget_hook(lua_State* state, lua_Debug*) {
    luaL_error(state, "gameplay script exceeded its instruction budget");
}

class ScopedInstructionBudget final {
public:
    explicit ScopedInstructionBudget(lua_State* state,
                                     const int budget =
                                         kScriptInstructionBudget)
        : state_(state), hook_(lua_gethook(state)), mask_(lua_gethookmask(state)),
          count_(lua_gethookcount(state)) {
        lua_sethook(state_, instruction_budget_hook, LUA_MASKCOUNT, budget);
    }
    ~ScopedInstructionBudget() {
        lua_sethook(state_, hook_, mask_, count_);
    }

    ScopedInstructionBudget(const ScopedInstructionBudget&) = delete;
    ScopedInstructionBudget& operator=(const ScopedInstructionBudget&) = delete;

private:
    lua_State* state_;
    lua_Hook hook_;
    int mask_;
    int count_;
};

std::string execute_console_lua(lua_State* state, std::string_view source);

} // namespace shadowrun::ghidra_conversion::scripting::detail
