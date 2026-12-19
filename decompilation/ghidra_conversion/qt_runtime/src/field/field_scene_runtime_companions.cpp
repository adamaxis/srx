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
    if (slot >= field_party_companions_.size()) return;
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
        if ((pos.x == 0U && pos.y == 0U) || is_companion_point_blocked(pos) ||
            (pos.x == field_entity_.world_position.x && pos.y == field_entity_.world_position.y)) {
            const auto p1 = compute_formation_point(field_entity_.world_position, slot, active_slot, heading, false);
            const auto p2 = compute_formation_point(field_entity_.world_position, slot, active_slot, heading, true);
            pos = !is_companion_point_blocked(p1) ? p1 : !is_companion_point_blocked(p2) ? p2 : field_entity_.world_position;
        }
        initialize_party_companion_slot(slot, pos, heading);
    }
}

void FieldSceneRuntime::fire_companion_attack(
    const std::size_t slot, const SceneRunnerPosition target_pos,
    const std::string& target_id) {
    if (slot >= FieldPartyRosterRuntime::kSlotCount) return;
    auto& runner = field_party_roster_.records()[slot];
    const auto& comp = field_party_companions_[slot];
    const auto kind = classify_field_combat_action(runner.equipped_inventory_slot, runner.equipped_item_code);
    if (kind == FieldCombatActionKind::weapon_ammo && runner.equipped_inventory_slot >= 0 &&
        static_cast<std::size_t>(runner.equipped_inventory_slot) < runner.inventory_phase_bytes.size()) {
        if (runner.ammo_rounds == 0U && runner.ammo_clips > 0U) {
            --runner.ammo_clips;
            runner.ammo_rounds = weapon_magazine_capacity_for_item(runner.equipped_item_code).value_or(10U);
        }
        if (runner.ammo_rounds > 0U) {
            EntitySpawnCycleState st{};
            st.parent.position_x = comp.world_position.x;
            st.parent.position_y = comp.world_position.y;
            st.parent.heading = comp.heading;
            st.parent.flags = static_cast<std::uint8_t>(runner.flags >> 8U);
            st.parent.field_0x56 = static_cast<std::uint8_t>(runner.equipped_inventory_slot);
            st.parent.field_0x57 = runner.equipped_item_code;
            st.equipment = EntityEquipmentState{runner.ammo_rounds, static_cast<std::int16_t>(runner.record_type)};
            st.action_animation_available = true;
            st.global_mode = static_cast<std::uint8_t>(field_runtime_state_.field_scene_gate);
            st.scene_runtime_state = field_runtime_state_.scene_runtime_state;
            st.entity_flags = st.parent.flags;
            st.source_status_flags = runner.inventory_phase_bytes[static_cast<std::size_t>(runner.equipped_inventory_slot)];
            st.linked_target = SpawnEntityLinkedState{target_pos.x, target_pos.y, 0x01U, false};
            std::vector<std::uint16_t> alloc;
            const auto cycle = process_entity_spawn_cycle(
                st, [] { return true; },
                [this, &alloc]() -> std::optional<std::uint16_t> {
                    for (std::size_t i = 0; i < field_weapon_slots_occupied_.size(); ++i) {
                        if (!field_weapon_slots_occupied_[i]) {
                            field_weapon_slots_occupied_[i] = true;
                            alloc.push_back(static_cast<std::uint16_t>(9U + i));
                            return static_cast<std::uint16_t>(9U + i);
                        }
                    }
                    return std::nullopt;
                },
                [] {}, [] {},
                [this](const std::uint16_t ev) { if (source_audio_event_callback_) source_audio_event_callback_(ev); },
                [&runner](const std::uint16_t rem) { runner.ammo_rounds = rem; });
            for (const auto s : alloc) {
                const bool used = (cycle.primary && cycle.primary_slot == s) || (cycle.secondary && cycle.secondary_slot == s);
                if (!used && s >= 9U && s <= 14U) field_weapon_slots_occupied_[s - 9U] = false;
            }
            if (cycle.primary || cycle.secondary) {
                FieldWeaponProjectilePresentation proj{};
                proj.shooter_facts = runner_combatant_facts(runner);
                proj.shooter_party_slot = slot;
                if (cycle.primary) {
                    proj.primary_record = *cycle.primary;
                    proj.primary_spawn_position = {proj.primary_record.position_x, proj.primary_record.position_y};
                    proj.primary_active = (proj.primary_record.flags & 0x01U) != 0U;
                    proj.primary_slot = cycle.primary_slot;
                    proj.primary_fixed_position = EntityFixedPointPosition{
                        static_cast<std::int32_t>(static_cast<std::int16_t>(proj.primary_record.position_x)) * 0x10000,
                        static_cast<std::int32_t>(static_cast<std::int16_t>(proj.primary_record.position_y)) * 0x10000,
                        proj.primary_record.heading_offset_x, proj.primary_record.heading_offset_y};
                }
                if (cycle.secondary) {
                    proj.source_record = *cycle.secondary;
                    proj.secondary_active = true;
                    proj.secondary_slot = cycle.secondary_slot;
                }
                field_weapon_projectiles_.push_back(std::move(proj));
                source_boundary("field.combat.companion_weapon_fired");
                return;
            }
        }
    }
    const auto scene = state_.field_scene_buffers.scene_reference;
    for (auto& actor : field_default_actors_) {
        if (actor.active && actor.scene_reference == scene &&
            actor.actor_instance_id == target_id && actor.physical_meter > 0U) {
            const auto dmg = static_cast<std::uint8_t>(std::max<int>(1, runner.attributes[2U] / 2));
            actor.physical_meter = actor.physical_meter > dmg ? static_cast<std::uint8_t>(actor.physical_meter - dmg) : 0U;
            actor.combatant.physical_meter = actor.physical_meter;
            source_boundary("field.combat.companion_melee_strike");
            return;
        }
    }
}

void FieldSceneRuntime::advance_party_companions() {
    if (!field_entity_.active || !field_party_roster_.available()) return;
    const auto leader_slot = field_party_roster_.active_slot();
    bool any_companion = false;
    for (std::size_t slot = 0U; slot < FieldPartyRosterRuntime::kSlotCount; ++slot) {
        if (slot != leader_slot && field_party_roster_.slot_active(slot)) {
            any_companion = true;
            if (!field_party_companions_[slot].initialized) sync_party_companions_from_scene_records();
        }
    }
    if (!any_companion) return;

    const auto scene = state_.field_scene_buffers.scene_reference;
    ScriptVal::Array enemies;
    for (const auto& actor : field_default_actors_) {
        if (!actor.active || actor.scene_reference != scene ||
            (actor.source_record_flags & 0x50U) != 0U || actor.physical_meter == 0U ||
            (actor.source_spawn_state_flags & 0x38U) != 0U) continue;
        if ((actor.source_spawn_state_flags & 0x40U) == 0U && !actor.temporary_world_encounter) continue;
        enemies.push_back(sv_obj({
            {"id", sv_str(actor.actor_instance_id)},
            {"x", sv_int(actor.world_position.x)},
            {"y", sv_int(actor.world_position.y)},
        }));
    }

    const auto& records = field_party_roster_.records();
    ScriptVal::Array comp_inputs;
    comp_inputs.reserve(FieldPartyRosterRuntime::kSlotCount);
    for (std::size_t slot = 0U; slot < FieldPartyRosterRuntime::kSlotCount; ++slot) {
        const bool is_comp = slot != leader_slot && field_party_roster_.slot_active(slot);
        const auto& comp = field_party_companions_[slot];
        const auto status = static_cast<std::uint8_t>(records[slot].flags >> 8U);
        const auto p1 = compute_formation_point(field_entity_.world_position, slot, leader_slot, field_movement_state_.heading, false);
        const auto p2 = compute_formation_point(field_entity_.world_position, slot, leader_slot, field_movement_state_.heading, true);
        const bool has_ranged = classify_field_combat_action(
            records[slot].equipped_inventory_slot, records[slot].equipped_item_code) == FieldCombatActionKind::weapon_ammo;
        comp_inputs.push_back(sv_obj({
            {"slot", sv_int(static_cast<int>(slot))}, {"active", sv_bool(is_comp)},
            {"down", sv_bool((status & 0x10U) != 0U)}, {"dead", sv_bool((status & 0x40U) != 0U)},
            {"posture", sv_int(records[slot].posture)}, {"quickness", sv_int(records[slot].attributes[1U])},
            {"has_ranged", sv_bool(has_ranged)}, {"x", sv_int(comp.world_position.x)},
            {"y", sv_int(comp.world_position.y)}, {"heading", sv_int(comp.heading)},
            {"think_timer", sv_int(comp.think_timer)}, {"action_cooldown", sv_int(comp.action_cooldown)},
            {"combat_target_id", sv_str(comp.combat_target_id)},
            {"target_x", sv_int(comp.target_position.x)}, {"target_y", sv_int(comp.target_position.y)},
            {"anim_id", sv_str(comp.animation_id)}, {"anim_frame", sv_int(comp.animation_frame)},
            {"anim_tick", sv_int(comp.animation_tick)},
            {"primary_blocked", sv_bool(is_comp && is_companion_point_blocked(p1))},
            {"opposite_blocked", sv_bool(is_comp && is_companion_point_blocked(p2))},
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
            {"enemies", sv_arr(std::move(enemies))},
            {"companions", sv_arr(std::move(comp_inputs))},
        })});
    const auto* out_val = result.has_value() ? sv_get(*result, "companions") : nullptr;
    const auto* out_array = out_val ? std::get_if<ScriptVal::Array>(&out_val->value) : nullptr;
    if (out_array == nullptr || out_array->size() != FieldPartyRosterRuntime::kSlotCount) return;

    for (std::size_t slot = 0U; slot < FieldPartyRosterRuntime::kSlotCount; ++slot) {
        if (slot == leader_slot || !field_party_roster_.slot_active(slot)) continue;
        const auto& item = out_array->at(slot);
        auto& comp = field_party_companions_[slot];
        const auto get_int = [&](const char* k) -> std::optional<std::int64_t> {
            const auto* p = sv_get(item, k);
            const auto* v = p ? std::get_if<std::int64_t>(&p->value) : nullptr;
            return v ? std::optional<std::int64_t>(*v) : std::nullopt;
        };
        if (const auto nx = get_int("x"), ny = get_int("y"); nx && ny) {
            const SceneRunnerPosition want{static_cast<std::uint16_t>(*nx), static_cast<std::uint16_t>(*ny)};
            if (!is_companion_point_blocked(want) || is_companion_point_blocked(comp.world_position)) comp.world_position = want;
            else if (!is_companion_point_blocked({want.x, comp.world_position.y})) comp.world_position.x = want.x;
            else if (!is_companion_point_blocked({comp.world_position.x, want.y})) comp.world_position.y = want.y;
        }
        if (const auto h = get_int("heading")) comp.heading = static_cast<std::uint16_t>(*h);
        if (const auto d = get_int("direction")) comp.direction = static_cast<std::uint8_t>(*d & 7);
        if (const auto* fp = sv_get(item, "flip_x")) {
            if (const auto* fv = std::get_if<bool>(&fp->value)) comp.flip_x = *fv;
        }
        if (const auto tm = get_int("think_timer")) comp.think_timer = static_cast<std::int16_t>(*tm);
        if (const auto cd = get_int("action_cooldown")) comp.action_cooldown = static_cast<std::int16_t>(*cd);
        if (const auto tx = get_int("target_x"), ty = get_int("target_y"); tx && ty) {
            comp.target_position = {static_cast<std::uint16_t>(*tx), static_cast<std::uint16_t>(*ty)};
        }
        if (const auto* ap = sv_get(item, "anim_id")) {
            if (const auto* av = std::get_if<std::string>(&ap->value)) comp.animation_id = *av;
        }
        if (const auto* tp = sv_get(item, "combat_target_id")) {
            if (const auto* tv = std::get_if<std::string>(&tp->value)) comp.combat_target_id = *tv;
        }
        if (const auto fr = get_int("anim_frame")) comp.animation_frame = static_cast<std::uint8_t>(*fr);
        if (const auto tk = get_int("anim_tick")) comp.animation_tick = static_cast<std::uint8_t>(*tk);
        if (slot < state_.field_scene_buffers.source_metadata.initial_field_records.size()) {
            state_.field_scene_buffers.source_metadata.initial_field_records[slot] = comp.world_position;
        }
        if (const auto* atk = sv_get(item, "attack_requested")) {
            if (const auto* av = std::get_if<bool>(&atk->value); av && *av) {
                const auto ax = get_int("attack_target_x").value_or(comp.target_position.x);
                const auto ay = get_int("attack_target_y").value_or(comp.target_position.y);
                fire_companion_attack(slot, {static_cast<std::uint16_t>(ax), static_cast<std::uint16_t>(ay)}, comp.combat_target_id);
            }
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
    if (found == field_dynamic_actor_artwork_.end()) return false;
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
FieldSceneRuntime::field_party_companion_position_for_dump(const std::size_t slot) const noexcept {
    if (slot >= field_party_companions_.size() || !field_party_companions_[slot].initialized) return std::nullopt;
    return field_party_companions_[slot].world_position;
}

std::string FieldSceneRuntime::field_party_companion_animation_id_for_dump(const std::size_t slot) const {
    if (slot >= field_party_companions_.size() || !field_party_companions_[slot].initialized) return {};
    return field_party_companions_[slot].animation_id;
}
#endif

} // namespace shadowrun::ghidra_conversion::qt_runtime
