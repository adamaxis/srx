#include "field_scene_runtime.hpp"
#include "field_scene_runtime_internal.hpp"

#include <algorithm>
#include <cmath>
#include <variant>

namespace shadowrun::ghidra_conversion::qt_runtime {
namespace {

using ScriptVal = scripting::ScriptPersistentValue;
constexpr double kTwoPi = 6.28318530717958647692;
constexpr double kUnitsPerTurn = 65536.0;
constexpr std::uint16_t kFollowOffsetDist = 0x00E0U;
constexpr std::uint16_t kFormationAngle = 0x6000U;

ScriptVal sv_int(const std::int64_t v) { ScriptVal r; r.value = v; return r; }
ScriptVal sv_bool(const bool v) { ScriptVal r; r.value = v; return r; }
ScriptVal sv_str(std::string v) { ScriptVal r; r.value = std::move(v); return r; }
ScriptVal sv_arr(ScriptVal::Array v) { ScriptVal r; r.value = std::move(v); return r; }
ScriptVal sv_obj(ScriptVal::Object v) { ScriptVal r; r.value = std::move(v); return r; }

const ScriptVal* sv_get(const ScriptVal& v, const std::string_view k) {
    const auto* o = std::get_if<ScriptVal::Object>(&v.value);
    if (o == nullptr) return nullptr;
    const auto it = o->find(std::string(k));
    return it == o->end() ? nullptr : &it->second;
}

const char* runner_sprite_stem_for_kind(const std::uint16_t kind) noexcept {
    switch (kind) {
    case 4U: return "lone11_k04_item03";
    case 6U: return "lone11_k06_item03";
    case 9U: return "lone11_k09_item03";
    case 10U: return "lone11_k0a_item03";
    case 11U: return "lone11_k0b_item03";
    default: return "lone11_k03_item03";
    }
}

SceneRunnerPosition compute_formation_point(
    const SceneRunnerPosition leader_pos, const std::size_t slot,
    const std::size_t leader_slot, const std::uint16_t leader_heading,
    const bool opposite) noexcept {
    const std::uint16_t delta =
        (slot == 0U || (slot == 1U && leader_slot == 0U))
            ? static_cast<std::uint16_t>(leader_heading - kFormationAngle)
            : static_cast<std::uint16_t>(leader_heading + kFormationAngle);
    const double rad = static_cast<double>(delta) * kTwoPi / kUnitsPerTurn;
    const int sign = opposite ? -1 : 1;
    const int dx = static_cast<int>(std::lround(std::sin(rad) * kFollowOffsetDist)) * sign;
    const int dy = static_cast<int>(std::lround(-std::cos(rad) * kFollowOffsetDist)) * sign;
    return SceneRunnerPosition{
        static_cast<std::uint16_t>(std::clamp(static_cast<int>(leader_pos.x) + dx, 0, 65535)),
        static_cast<std::uint16_t>(std::clamp(static_cast<int>(leader_pos.y) + dy, 0, 65535))};
}

} // namespace

bool FieldSceneRuntime::is_companion_point_blocked(
    const SceneRunnerPosition pos) const noexcept {
    const auto& metadata = state_.field_scene_buffers.source_metadata;
    if (!metadata.available || metadata.terrain_collision_map.empty()) {
        return false;
    }
    if (pos.x < metadata.terrain_x_inclusive_lower ||
        pos.x >= metadata.terrain_x_exclusive_upper ||
        pos.y < metadata.terrain_y_inclusive_lower ||
        pos.y >= metadata.terrain_y_exclusive_upper) {
        return true;
    }
    return terrain_collision_map_byte(compute_obstruction_grid_index(pos.x, pos.y)) != 0U;
}

void FieldSceneRuntime::initialize_party_companion_slot(
    const std::size_t slot, const SceneRunnerPosition position,
    const std::uint16_t heading) noexcept {
    if (slot >= field_party_companions_.size()) {
        return;
    }
    auto& comp = field_party_companions_[slot];
    comp = FieldCompanionPresentation{};
    comp.initialized = true;
    comp.world_position = position;
    comp.target_position = position;
    comp.heading = heading;
    comp.direction = static_cast<std::uint8_t>(((heading + 0x1000U) >> 13U) & 7U);
    comp.flip_x = comp.direction >= 5U;
    if (slot < state_.field_scene_buffers.source_metadata.initial_field_records.size()) {
        state_.field_scene_buffers.source_metadata.initial_field_records[slot] = position;
    }
}

void FieldSceneRuntime::sync_party_companions_from_scene_records() noexcept {
    const auto active_slot = field_party_roster_.active_slot();
    const auto& records = state_.field_scene_buffers.source_metadata.initial_field_records;
    const auto heading = field_movement_state_.heading;
    for (std::size_t slot = 0U; slot < FieldPartyRosterRuntime::kSlotCount; ++slot) {
        if (!field_party_roster_.slot_active(slot) || slot == active_slot) {
            field_party_companions_[slot].initialized = false;
            continue;
        }
        auto pos = slot < records.size() ? records[slot] : SceneRunnerPosition{};
        if ((pos.x == 0U && pos.y == 0U) ||
            (pos.x == field_entity_.world_position.x && pos.y == field_entity_.world_position.y)) {
            const auto primary = compute_formation_point(field_entity_.world_position, slot, active_slot, heading, false);
            const auto opposite = compute_formation_point(field_entity_.world_position, slot, active_slot, heading, true);
            pos = !is_companion_point_blocked(primary) ? primary
                : !is_companion_point_blocked(opposite) ? opposite
                : field_entity_.world_position;
        }
        initialize_party_companion_slot(slot, pos, heading);
    }
}

void FieldSceneRuntime::advance_party_companions() {
    if (!field_entity_.active || !field_party_roster_.available()) {
        return;
    }
    const auto leader_slot = field_party_roster_.active_slot();
    bool any_companion = false;
    for (std::size_t slot = 0U; slot < FieldPartyRosterRuntime::kSlotCount; ++slot) {
        if (slot != leader_slot && field_party_roster_.slot_active(slot)) {
            any_companion = true;
            if (!field_party_companions_[slot].initialized) {
                sync_party_companions_from_scene_records();
            }
        }
    }
    if (!any_companion) {
        return;
    }

    const auto& records = field_party_roster_.records();
    ScriptVal::Array comp_inputs;
    comp_inputs.reserve(FieldPartyRosterRuntime::kSlotCount);
    for (std::size_t slot = 0U; slot < FieldPartyRosterRuntime::kSlotCount; ++slot) {
        const bool is_comp = slot != leader_slot && field_party_roster_.slot_active(slot);
        const auto& comp = field_party_companions_[slot];
        const auto status = static_cast<std::uint8_t>(records[slot].flags >> 8U);
        const auto primary = compute_formation_point(field_entity_.world_position, slot, leader_slot, field_movement_state_.heading, false);
        const auto opposite = compute_formation_point(field_entity_.world_position, slot, leader_slot, field_movement_state_.heading, true);
        comp_inputs.push_back(sv_obj({
            {"slot", sv_int(static_cast<int>(slot))},
            {"active", sv_bool(is_comp)},
            {"down", sv_bool((status & 0x10U) != 0U)},
            {"dead", sv_bool((status & 0x40U) != 0U)},
            {"posture", sv_int(records[slot].posture)},
            {"x", sv_int(comp.world_position.x)},
            {"y", sv_int(comp.world_position.y)},
            {"heading", sv_int(comp.heading)},
            {"think_timer", sv_int(comp.think_timer)},
            {"target_x", sv_int(comp.target_position.x)},
            {"target_y", sv_int(comp.target_position.y)},
            {"anim_id", sv_str(comp.animation_id)},
            {"anim_frame", sv_int(comp.animation_frame)},
            {"anim_tick", sv_int(comp.animation_tick)},
            {"primary_blocked", sv_bool(is_comp && is_companion_point_blocked(primary))},
            {"opposite_blocked", sv_bool(is_comp && is_companion_point_blocked(opposite))},
        }));
    }

    const auto result = game_scripts_.call_value(
        "party_companions", "step",
        {sv_obj({
            {"leader", sv_obj({
                {"slot", sv_int(static_cast<int>(leader_slot))},
                {"x", sv_int(field_entity_.world_position.x)},
                {"y", sv_int(field_entity_.world_position.y)},
                {"heading", sv_int(field_movement_state_.heading)},
            })},
            {"companions", sv_arr(std::move(comp_inputs))},
        })});
    const auto* out_val = result.has_value() ? sv_get(*result, "companions") : nullptr;
    const auto* out_array = out_val ? std::get_if<ScriptVal::Array>(&out_val->value) : nullptr;
    if (out_array == nullptr || out_array->size() != FieldPartyRosterRuntime::kSlotCount) {
        return;
    }

    for (std::size_t slot = 0U; slot < FieldPartyRosterRuntime::kSlotCount; ++slot) {
        if (slot == leader_slot || !field_party_roster_.slot_active(slot)) {
            continue;
        }
        const auto& item = out_array->at(slot);
        auto& comp = field_party_companions_[slot];
        const auto get_int = [&](const char* k) -> std::optional<std::int64_t> {
            const auto* p = sv_get(item, k);
            const auto* v = p ? std::get_if<std::int64_t>(&p->value) : nullptr;
            return v ? std::optional<std::int64_t>(*v) : std::nullopt;
        };
        if (const auto nx = get_int("x"), ny = get_int("y"); nx && ny) {
            const SceneRunnerPosition want{static_cast<std::uint16_t>(*nx), static_cast<std::uint16_t>(*ny)};
            if (!is_companion_point_blocked(want)) {
                comp.world_position = want;
            } else if (!is_companion_point_blocked({want.x, comp.world_position.y})) {
                comp.world_position.x = want.x;
            } else if (!is_companion_point_blocked({comp.world_position.x, want.y})) {
                comp.world_position.y = want.y;
            }
        }
        if (const auto h = get_int("heading")) comp.heading = static_cast<std::uint16_t>(*h);
        if (const auto d = get_int("direction")) comp.direction = static_cast<std::uint8_t>(*d & 7);
        if (const auto* fp = sv_get(item, "flip_x")) {
            if (const auto* fv = std::get_if<bool>(&fp->value)) comp.flip_x = *fv;
        }
        if (const auto tm = get_int("think_timer")) comp.think_timer = static_cast<std::int16_t>(*tm);
        if (const auto tx = get_int("target_x"), ty = get_int("target_y"); tx && ty) {
            comp.target_position = {static_cast<std::uint16_t>(*tx), static_cast<std::uint16_t>(*ty)};
        }
        if (const auto* ap = sv_get(item, "anim_id")) {
            if (const auto* av = std::get_if<std::string>(&ap->value)) comp.animation_id = *av;
        }
        if (const auto fr = get_int("anim_frame")) comp.animation_frame = static_cast<std::uint8_t>(*fr);
        if (const auto tk = get_int("anim_tick")) comp.animation_tick = static_cast<std::uint8_t>(*tk);
        if (slot < state_.field_scene_buffers.source_metadata.initial_field_records.size()) {
            state_.field_scene_buffers.source_metadata.initial_field_records[slot] = comp.world_position;
        }
    }
}

bool FieldSceneRuntime::resolve_party_runner_sprite(
    const std::size_t slot, const std::uint8_t direction,
    const std::string& animation_id, const std::uint8_t animation_frame,
    const QImage*& image, int& origin_x, int& origin_y,
    bool& flip_x) const noexcept {
    const auto dir = static_cast<std::size_t>(direction & 7U);
    const auto pick = [&](const QImage& img, const int ox, const int oy) noexcept {
        image = &img;
        origin_x = ox;
        origin_y = oy;
        return !img.isNull();
    };
    if (slot == 0U) {
        flip_x = false;
        const auto f2 = static_cast<std::size_t>(animation_frame == 0U ? 0U : 1U);
        if (animation_id == "runner_down" || animation_id == "down") {
            return pick(field_entity_down_images_[dir][f2], field_entity_down_origin_x_[dir][f2], field_entity_down_origin_y_[dir][f2]);
        }
        if (animation_id == "runner_hurt" || animation_id == "hurt") {
            return pick(field_entity_hurt_images_[dir][f2], field_entity_hurt_origin_x_[dir][f2], field_entity_hurt_origin_y_[dir][f2]);
        }
        if (animation_id == "strike") {
            const auto sf = static_cast<std::size_t>(animation_frame & 1U);
            return pick(field_entity_strike_images_[dir][sf], field_entity_strike_origin_x_[dir][sf], field_entity_strike_origin_y_[dir][sf]);
        }
        if (animation_id == "cast" || animation_id == "spell") {
            return pick(field_entity_cast_images_[dir], field_entity_cast_origin_x_[dir], field_entity_cast_origin_y_[dir]);
        }
        if (animation_id == "attack" || animation_id == "weapon") {
            return pick(field_entity_attack_images_[dir], field_entity_attack_origin_x_[dir], field_entity_attack_origin_y_[dir]);
        }
        if (animation_id == "walk" && !field_entity_walk_images_[dir].empty()) {
            const auto wf = static_cast<std::size_t>(animation_frame) % field_entity_walk_images_[dir].size();
            return pick(field_entity_walk_images_[dir][wf], field_entity_walk_origin_x_[dir][wf], field_entity_walk_origin_y_[dir][wf]);
        }
        return pick(field_entity_idle_images_[dir], field_entity_idle_origin_x_[dir], field_entity_idle_origin_y_[dir]);
    }

    const auto found = field_dynamic_actor_artwork_.find(
        runner_sprite_stem_for_kind(field_party_roster_.records()[slot].kind));
    if (found == field_dynamic_actor_artwork_.end()) {
        return false;
    }
    const auto& art = found->second;
    flip_x = dir >= 5U;
    if (animation_id == "walk" && !art.walk_images[dir].empty()) {
        const auto wf = static_cast<std::size_t>(animation_frame) % art.walk_images[dir].size();
        return pick(art.walk_images[dir][wf], art.walk_origin_x[dir][wf], art.walk_origin_y[dir][wf]);
    }
    if ((animation_id == "attack" || animation_id == "weapon" || animation_id == "strike") &&
        !art.item_action_images[dir].empty()) {
        const auto af = std::min<std::size_t>(animation_frame, art.item_action_images[dir].size() - 1U);
        return pick(art.item_action_images[dir][af], art.item_action_origin_x[dir][af], art.item_action_origin_y[dir][af]);
    }
    if ((animation_id == "cast" || animation_id == "spell") && !art.spell_images[dir].empty()) {
        const auto cf = std::min<std::size_t>(animation_frame, art.spell_images[dir].size() - 1U);
        return pick(art.spell_images[dir][cf], art.spell_origin_x[dir][cf], art.spell_origin_y[dir][cf]);
    }
    return pick(art.idle_images[dir], art.idle_origin_x[dir], art.idle_origin_y[dir]);
}

#ifdef SHADOWRUN_QT_QA_DRIVER
std::optional<SceneRunnerPosition>
FieldSceneRuntime::field_party_companion_position_for_dump(
    const std::size_t slot) const noexcept {
    if (slot >= field_party_companions_.size() ||
        !field_party_companions_[slot].initialized) {
        return std::nullopt;
    }
    return field_party_companions_[slot].world_position;
}

std::string FieldSceneRuntime::field_party_companion_animation_id_for_dump(
    const std::size_t slot) const {
    if (slot >= field_party_companions_.size() ||
        !field_party_companions_[slot].initialized) {
        return {};
    }
    return field_party_companions_[slot].animation_id;
}
#endif

} // namespace shadowrun::ghidra_conversion::qt_runtime
