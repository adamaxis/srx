#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace shadowrun::ghidra_conversion::integration {

constexpr std::size_t kOpeningIntroAnimationServiceCount = 8U;
constexpr std::size_t kOpeningIntroTimedSpriteCount = 6U;
constexpr std::size_t kOpeningIntroFinalProjectionSpriteCount = 3U;
constexpr std::size_t kOpeningIntroSequencePhaseCount = 4U;
constexpr std::size_t kOpeningIntroOverlayPhaseCount = 6U;
constexpr std::size_t kOpeningIntroMotionSpriteCount = 5U;
constexpr std::size_t kOpeningIntroDualSpriteCount = 8U;
constexpr std::size_t kOpeningIntroDualSpritePhaseCount = 4U;
constexpr std::size_t kOpeningIntroPersistentPhaseCount = 4U;
constexpr std::uint16_t kOpeningIntroFinalProjectionStartX = 0x0193U;

struct OpeningIntroSpriteRequest {
    std::uint32_t sprite_descriptor = 0;
    std::uint16_t x = 0;
    std::uint16_t y = 0;
    std::uint16_t palette_flags = 0;
};

enum class OpeningIntroLateTextBatch : std::uint8_t { middle = 1, center, late, scroll };
struct OpeningIntroTextRow { std::uint32_t asset = 0; std::uint16_t destination = 0; std::uint16_t palette = 0; };
struct OpeningIntroScrollState { std::int16_t x_offset = 0; bool transition_fill_started = false; std::uint16_t fade_counter = 0; std::uint8_t dirty_flags = 0; };
struct OpeningIntroPulseState { std::int16_t x_offset = 0; std::uint16_t current_frame = 0; std::uint16_t next_event_frame = 0; std::uint16_t phase = 0; std::uint32_t sprite_descriptor = 0; };
struct OpeningIntroLandingState { std::uint16_t current_frame = 0; std::uint16_t animation_start_frame = 0; std::uint16_t next_event_frame = 0; std::uint16_t phase = 0; std::uint32_t sprite_descriptor = 0; std::uint16_t x_accumulator = 0x7C00U; std::uint16_t y_accumulator = 0xB700U; };
struct OpeningIntroAnimationServiceState { bool scene_animation_enabled = false; bool entity_record_pending = false; std::uint8_t dirty_flags = 0; };
constexpr std::size_t kOpeningIntroPulsePhaseCount = 6U;
constexpr std::size_t kOpeningIntroLandingPhaseCount = 7U;
constexpr std::size_t kOpeningIntroEntityColorCount = 4U;
constexpr std::size_t kOpeningIntroEntityColorWordCount = 15U;
struct OpeningIntroEntityColorState { std::array<std::array<std::uint16_t, kOpeningIntroEntityColorWordCount>, kOpeningIntroEntityColorCount> words{}; bool dirty = false; };

struct OpeningIntroScheduleState {
    std::uint16_t current_entry = 0U;
    std::int32_t countdown = 0;
};

enum class OpeningIntroScheduleKind : std::uint8_t { opening = 1U, stage2 = 2U };
enum class OpeningIntroScheduleAction : std::uint8_t {
    none, render_time_record, render_place_record, render_team_records,
    stamp_focus_outline, focus_hold_complete, render_stage2_story_records,
};

struct OpeningIntroScheduleAdvance {
    OpeningIntroScheduleAction action = OpeningIntroScheduleAction::none;
    bool complete = false;
};

struct OpeningIntroPersistentState {
    std::uint16_t current_frame = 0U;
    std::uint16_t next_event_frame = 0U;
    std::uint16_t stage = 0U;
    std::uint32_t current_sprite_descriptor = 0U;
};

enum class OpeningIntroPersistentOutcome : std::uint8_t {
    no_op, phase, transition, repeated, final,
};
enum class OpeningIntroPersistentActionKind : std::uint8_t {
    play_audio, stage_transition, repeated_stage, set_anchor, final_overlay,
};

struct OpeningIntroPersistentAction {
    OpeningIntroPersistentActionKind kind = OpeningIntroPersistentActionKind::play_audio;
    std::uint16_t first = 0U;
    std::uint16_t second = 0U;
    std::uint16_t third = 0U;
};

struct OpeningIntroPersistentFrame {
    OpeningIntroPersistentOutcome outcome = OpeningIntroPersistentOutcome::no_op;
    std::array<OpeningIntroPersistentAction, 2> actions{};
    std::uint8_t action_count = 0U;
    std::optional<OpeningIntroSpriteRequest> sprite;
};

struct OpeningIntroMotionState {
    std::uint16_t current_frame = 0U;
    std::uint16_t animation_start_frame = 0U;
    std::uint16_t next_event_frame = 0U;
    std::uint16_t phase = 0U;
    std::uint32_t sprite_descriptor = 0U;
    std::uint16_t position = 0U;
    std::uint16_t position_step = 0U;
};

struct OpeningIntroDualSpriteState {
    std::uint16_t current_frame = 0U;
    std::uint16_t next_event_frame = 0U;
    std::uint16_t phase = 0U;
    std::uint32_t left_sprite_descriptor = 0U;
    std::uint32_t right_sprite_descriptor = 0U;
    bool active = false;
};

enum class OpeningIntroDualSpriteControl : std::uint8_t { reset, stop };

struct OpeningIntroAnimationChildCallbacks {
    std::function<void(OpeningIntroPersistentState&)> reset_persistent_sequence;
    std::function<OpeningIntroPersistentFrame(
        OpeningIntroPersistentState&,
        const std::array<std::uint32_t, kOpeningIntroPersistentPhaseCount>&)>
        advance_persistent_sequence;
    std::function<void(OpeningIntroMotionState&)> reset_motion;
    std::function<std::optional<OpeningIntroSpriteRequest>(
        OpeningIntroMotionState&,
        const std::array<std::uint32_t, kOpeningIntroMotionSpriteCount>&,
        std::uint16_t)> advance_motion;
    std::function<void(OpeningIntroDualSpriteState&)> reset_dual_sprites;
    std::function<void(OpeningIntroDualSpriteState&)> stop_dual_sprites;
    std::function<std::optional<std::array<OpeningIntroSpriteRequest, 2>>(
        OpeningIntroDualSpriteState&,
        const std::array<std::uint32_t, kOpeningIntroDualSpriteCount>&)>
        advance_dual_sprites;
};

struct OpeningIntroOverlayState {
    std::uint16_t current_frame = 0U;
    std::uint16_t animation_start_frame = 0U;
    std::uint16_t next_sprite_frame = 0U;
    std::uint16_t phase_index = 0U;
    std::uint16_t scroll_accumulator = 0U;
    std::uint16_t horizontal_scroll = 0U;
    bool horizontal_scroll_written = false;
    std::uint8_t dirty_flags = 0U;
};

enum class OpeningIntroOverlayAction : std::uint8_t {
    none = 0U,
    phase = 1U,
    final_overlay = 2U,
};

struct OpeningIntroOverlayResult {
    OpeningIntroOverlayAction action = OpeningIntroOverlayAction::none;
    std::uint32_t sprite_descriptor = 0U;
    std::uint16_t destination_word = 0U;
    std::uint16_t columns = 0U;
    std::uint16_t rows = 0U;
    std::uint16_t tile_flags = 0U;
    std::uint16_t row_delta = 0U;
    std::uint16_t stream_stride = 0U;
    std::uint16_t audio_event = 0U;
    bool write_transfer_header = false;
    bool clear_left_region = false;
};

struct OpeningIntroSequenceState {
    std::uint16_t current_frame = 0U;
    std::uint16_t next_event_frame = 0U;
    std::uint16_t stage = 0U;
};

enum class OpeningIntroSequenceAction : std::uint8_t {
    none = 0U,
    render_sprite = 1U,
    play_audio = 2U,
    stage_transition = 3U,
    repeated_stage = 4U,
    set_anchor = 5U,
    final_overlay = 6U,
};

struct OpeningIntroSequenceResult {
    OpeningIntroSequenceAction first = OpeningIntroSequenceAction::none;
    OpeningIntroSequenceAction second = OpeningIntroSequenceAction::none;
    std::uint32_t sprite_descriptor = 0U;
    std::uint16_t destination_word = 0U;
    std::uint16_t columns = 0U;
    std::uint16_t rows = 0U;
    std::uint16_t palette_flags = 0U;
    std::uint16_t row_delta = 0U;
    std::uint16_t stream_stride = 0U;
    std::uint16_t audio_event = 0U;
    std::uint16_t transition_start_color = 0U;
    std::uint16_t transition_color = 0U;
    std::uint16_t anchor_x = 0U;
    std::uint16_t anchor_y = 0U;
};

struct OpeningIntroFinalProjectionState {
    std::uint16_t current_frame = 0;
    std::uint16_t animation_start_frame = 0;
    std::uint16_t next_event_frame = 0;
    std::uint16_t phase = 0;
    std::uint32_t sprite_descriptor = 0;
    std::uint16_t x = kOpeningIntroFinalProjectionStartX;
};

struct OpeningIntroTimedSpriteState {
    std::uint16_t current_frame = 0;
    std::uint16_t next_event_frame = 0;
    std::uint16_t descriptor_index = 0;
    std::uint32_t current_sprite_descriptor = 0;
    std::uint16_t x = 0;
    std::uint16_t y = 0;
};

inline void reset_opening_intro_timed_sprites(
    OpeningIntroTimedSpriteState& state) {
    state.next_event_frame = 0U;
    state.descriptor_index = static_cast<std::uint16_t>(kOpeningIntroTimedSpriteCount);
}

inline void begin_opening_intro_timed_sprites(
    OpeningIntroTimedSpriteState& state, const std::uint16_t x,
    const std::uint16_t y) {
    state.next_event_frame = state.descriptor_index = 0U;
    state.x = x;
    state.y = y;
}

constexpr std::size_t kOpeningIntroStageTextCount = 3U;
constexpr std::size_t kOpeningIntroStageTimedPhaseCount = 3U;
struct OpeningIntroStageTimedState { std::uint16_t current_frame = 0U; std::uint16_t animation_start_frame = 0U; std::uint16_t next_event_frame = 0U; std::uint16_t phase = 0U; std::uint32_t current_sprite_descriptor = 0U; std::uint16_t x = 0U; std::uint16_t y = 0U; };
struct OpeningIntroStageProjectionState { std::uint16_t x_accumulator = 0U; std::uint16_t y_accumulator = 0U; };
struct OpeningIntroStageFrameState { std::uint16_t scene_mode = 0U; bool entity_record_pending = false; std::uint8_t dirty_flags = 0U; };
struct OpeningIntroTrividAssets { std::array<std::uint32_t, kOpeningIntroStageTextCount> text_assets{}; };

struct OpeningIntroTrividAnimationState {
    std::uint16_t current_frame = 0;
    std::uint16_t animation_start_frame = 0;
    OpeningIntroStageFrameState frame_state{};
    OpeningIntroStageTimedState timed_state{};
    OpeningIntroStageProjectionState projection_state{};
};

// ROM 0x59D7C countdown reaches its story-text branch at this elapsed index.
constexpr std::uint16_t kOpeningIntroStoryTextElapsedFrameIndex =
    0x01F0U - 0x0164U;

struct OpeningIntroSceneState {
    std::uint16_t current_frame = 0;
    std::uint16_t animation_start_frame = 0;
    std::int16_t x_offset = -0x0040;
    std::int16_t y_offset = -0x0020;
    std::uint16_t x_phase = 0x0138;
    std::uint16_t y_phase = 0x00F1;
};

// ROM 0x5AD1A's opening-scene loop ends at this elapsed frame.
constexpr std::uint16_t kOpeningIntroStageLastFrame = 0x0528U;
constexpr std::uint16_t kOpeningIntroStageFinalTextCountdownFrames = 0x01E0U;
constexpr std::uint16_t kOpeningIntroStageFinalTextElapsedFrameIndex =
    kOpeningIntroStageLastFrame - kOpeningIntroStageFinalTextCountdownFrames;

struct OpeningIntroStageLoopState {
    std::uint16_t current_frame = 0;
    std::uint16_t animation_start_frame = 0;
    OpeningIntroScrollState scroll{};
    std::uint8_t tail_rotor_palette_phase = 0;
    OpeningIntroAnimationServiceState animation_service{};
    OpeningIntroPulseState pulse{};
    OpeningIntroLandingState landing{};
};

struct OpeningIntroLateCallbacks {
    std::function<std::vector<OpeningIntroTextRow>(OpeningIntroLateTextBatch, const std::vector<std::uint32_t>&)> render_text_batch;
    std::function<bool(OpeningIntroScrollState&)> advance_scroll;
    std::function<bool(OpeningIntroScrollState&)> advance_scroll_fade;
    std::function<void(OpeningIntroLandingState&)> reset_landing;
    std::function<std::vector<OpeningIntroSpriteRequest>(OpeningIntroAnimationServiceState&, OpeningIntroPulseState&, const std::array<std::uint32_t, kOpeningIntroPulsePhaseCount>&, OpeningIntroLandingState&, std::uint32_t, std::uint32_t)> advance_animation;
    std::function<void(OpeningIntroEntityColorState&, std::size_t, std::uint16_t)> set_entity_colors;
    std::function<void(OpeningIntroEntityColorState&, std::size_t)> step_entity_colors;
};

struct OpeningIntroStageCallbacks {
    std::function<std::vector<OpeningIntroTextRow>(const std::array<std::uint32_t, kOpeningIntroStageTextCount>&)> render_text_batch;
    std::function<void(OpeningIntroStageProjectionState&)> reset_projection;
    std::function<void(OpeningIntroStageTimedState&)> reset_timed_sprites;
    std::function<std::vector<OpeningIntroSpriteRequest>(OpeningIntroStageFrameState&, OpeningIntroStageTimedState&, OpeningIntroStageProjectionState&, const std::array<std::uint32_t, kOpeningIntroStageTimedPhaseCount>&, std::uint32_t, std::uint32_t)> advance_frame;
    std::function<std::vector<std::uint16_t>(std::uint16_t, std::uint16_t)> service_steps;
};

enum class OpeningIntroSweepKind : std::uint8_t { targeted = 1U, linear_a, linear_b };
constexpr std::size_t kOpeningIntroTargetedSweepPhaseCount = 7U;
constexpr std::size_t kOpeningIntroLinearSweepPhaseCount = 8U;
struct OpeningIntroSweepState { std::uint16_t current_frame = 0U; std::uint16_t next_event_frame = 0U; std::uint16_t phase = 0U; std::uint32_t sprite_descriptor = 0U; std::uint16_t current_x = 0U; std::uint16_t base_y = 0U; std::uint16_t target_x = 0U; };
struct OpeningIntroSweepCallbacks {
    std::function<void(OpeningIntroSweepState&)> reset;
    std::function<std::optional<OpeningIntroSpriteRequest>(OpeningIntroSweepState&, const std::array<std::uint32_t, kOpeningIntroTargetedSweepPhaseCount>&)> advance_targeted;
    std::function<std::optional<OpeningIntroSpriteRequest>(OpeningIntroSweepState&, const std::array<std::uint32_t, kOpeningIntroLinearSweepPhaseCount>&, OpeningIntroSweepKind)> advance_linear;
    bool complete() const { return static_cast<bool>(reset) && static_cast<bool>(advance_targeted) && static_cast<bool>(advance_linear); }
};

} // namespace shadowrun::ghidra_conversion::integration
