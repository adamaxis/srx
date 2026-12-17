#pragma once

#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"
#include "shadowrun_ghidra/title_intro/title_loop_conversion.hpp"

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

struct TitleModeEntryServiceState {
    std::uint8_t transactions_started = 0, vblanks_in_transaction = 0;
    bool active = false, complete = false;
};

struct TitleModeEntryServiceCallbacks {
    std::function<void()> wait_for_vblank;
    std::function<void(std::uint8_t)> run_audio_transaction;
    std::function<void()> flush_audio_bus;
    std::function<void()> service_audio_tick;
};

enum class TitleModeEntryServiceResult { waiting, complete };

struct TitleIdleRestartFadeState {
    std::uint8_t passes_completed = 0, vblanks_in_pass = 0;
    bool active = false, complete = false;
};

inline std::vector<std::int64_t> call_title_service(
    scripting::GameScriptRuntime& scripts, const char* function,
    const std::vector<std::int64_t>& arguments, const std::size_t result_count) {
    const auto values = scripts.call_integers(
        "title_loop_services", function, arguments);
    if (!values || values->size() != result_count) {
        throw std::runtime_error(std::string("title_loop_services Lua ") + function +
                                 " result is invalid: " + scripts.failure());
    }
    return *values;
}

inline bool title_service_flag(const std::int64_t value) {
    if (value != 0 && value != 1) {
        throw std::runtime_error("startup Lua title service flag is invalid");
    }
    return value != 0;
}

inline std::uint8_t title_service_byte(const std::int64_t value) {
    if (value < 0 || value > std::numeric_limits<std::uint8_t>::max()) {
        throw std::runtime_error("startup Lua title service counter is invalid");
    }
    return static_cast<std::uint8_t>(value);
}

inline void assign_title_mode_entry_state(
    TitleModeEntryServiceState& state,
    const std::vector<std::int64_t>& values) {
    state.transactions_started = title_service_byte(values[0]);
    state.vblanks_in_transaction = title_service_byte(values[1]);
    state.active = title_service_flag(values[2]);
    state.complete = title_service_flag(values[3]);
}

inline void begin_title_mode_entry_service_lua(
    scripting::GameScriptRuntime& scripts, TitleModeEntryServiceState& state,
    const TitleModeEntryServiceCallbacks& callbacks) {
    const auto values = call_title_service(
        scripts, "begin_title_mode_entry_service", {}, 8U);
    assign_title_mode_entry_state(state, values);
    if (title_service_flag(values[4]) && callbacks.run_audio_transaction)
        callbacks.run_audio_transaction(title_service_byte(values[7]));
}

inline TitleModeEntryServiceResult advance_title_mode_entry_service_vblank_lua(
    scripting::GameScriptRuntime& scripts, TitleModeEntryServiceState& state,
    const TitleModeEntryServiceCallbacks& callbacks) {
    const auto values = call_title_service(
        scripts, "advance_title_mode_entry_service",
        {state.transactions_started, state.vblanks_in_transaction,
         state.active ? 1 : 0, state.complete ? 1 : 0}, 9U);
    if (title_service_flag(values[4]) && callbacks.wait_for_vblank)
        callbacks.wait_for_vblank();
    assign_title_mode_entry_state(state, values);
    const auto command = title_service_byte(values[8]);
    if (title_service_flag(values[5]) && callbacks.run_audio_transaction)
        callbacks.run_audio_transaction(command);
    if (title_service_flag(values[6]) && callbacks.flush_audio_bus)
        callbacks.flush_audio_bus();
    if (title_service_flag(values[7]) && callbacks.service_audio_tick)
        callbacks.service_audio_tick();
    return state.complete ? TitleModeEntryServiceResult::complete
                          : TitleModeEntryServiceResult::waiting;
}

inline void begin_title_idle_restart_fade_lua(
    scripting::GameScriptRuntime& scripts, TitleIdleRestartFadeState& state) {
    const auto values = call_title_service(
        scripts, "begin_title_idle_restart_fade", {}, 4U);
    state.passes_completed = title_service_byte(values[0]);
    state.vblanks_in_pass = title_service_byte(values[1]);
    state.active = title_service_flag(values[2]);
    state.complete = title_service_flag(values[3]);
}

inline bool advance_title_idle_restart_fade_lua(
    scripting::GameScriptRuntime& scripts, TitleIdleRestartFadeState& state,
    const TitleLoopCallbacks& callbacks) {
    const auto values = call_title_service(
        scripts, "advance_title_idle_restart_fade",
        {state.passes_completed, state.vblanks_in_pass,
         state.active ? 1 : 0, state.complete ? 1 : 0}, 6U);
    const auto wait = title_service_flag(values[4]);
    if (wait && callbacks.wait_for_vblank) callbacks.wait_for_vblank();
    if (wait && callbacks.latch_palette_transition_events)
        callbacks.latch_palette_transition_events();
    state.passes_completed = title_service_byte(values[0]);
    state.vblanks_in_pass = title_service_byte(values[1]);
    state.active = title_service_flag(values[2]);
    state.complete = title_service_flag(values[3]);
    if (title_service_flag(values[5]) && callbacks.step_palette_transition)
        callbacks.step_palette_transition();
    return state.complete;
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
