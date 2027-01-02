#include "field_scene_runtime.hpp"
#include "field_scene_runtime_internal.hpp"

#include <algorithm>
#include <variant>

namespace shadowrun::ghidra_conversion::qt_runtime {
namespace {

using ScriptVal = scripting::ScriptPersistentValue;
constexpr double kTwoPi = 6.28318530717958647692;
constexpr double kUnitsPerTurn = 65536.0;
constexpr std::uint16_t kFollowOffsetDist = 0x00E0U;
constexpr std::uint16_t kFormationAngle = 0x6000U;

ScriptVal sv(bool v) { ScriptVal r; r.value = v; return r; }
ScriptVal sv(std::string v) { ScriptVal r; r.value = std::move(v); return r; }
ScriptVal sv(ScriptVal::Array v) { ScriptVal r; r.value = std::move(v); return r; }
ScriptVal sv_i(std::int64_t v) { ScriptVal r; r.value = v; return r; }
ScriptVal sv_o(ScriptVal::Object v) { ScriptVal r; r.value = std::move(v); return r; }

const ScriptVal* sv_get(const ScriptVal& v, const std::string_view k) {
    const auto* o = std::get_if<ScriptVal::Object>(&v.value);
    if (o == nullptr) return nullptr;
    const auto it = o->find(std::string(k));
    return it == o->end() ? nullptr : &it->second;
}

template <typename T> std::optional<T> get_v(const ScriptVal& v, const char* k) {
    const auto* p = sv_get(v, k);
    const auto* x = p ? std::get_if<T>(&p->value) : nullptr;
    return x ? std::optional<T>(*x) : std::nullopt;
}

std::string runner_sprite_stem_for_family(
    const std::uint16_t kind, const std::uint8_t family) {
    constexpr std::uint8_t kFirstRunnerFamily = 3U;
    constexpr std::uint8_t kRunnerPaletteByFamily[]{1U, 2U, 1U, 3U, 1U, 2U, 3U, 1U, 2U, 3U};
    const auto index = static_cast<int>(family) - kFirstRunnerFamily;
    const auto palette = index >= 0 &&
        index < static_cast<int>(sizeof(kRunnerPaletteByFamily) / sizeof(kRunnerPaletteByFamily[0]))
            ? kRunnerPaletteByFamily[index] : static_cast<std::uint8_t>(kind == 4U ? 2U : 1U);
    return "actor-kind-" + std::to_string(kind) + "-palette-" +
           std::to_string(palette);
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

bool FieldSceneRuntime::is_companion_point_blocked(const SceneRunnerPosition pos) const noexcept {
    const auto& md = state_.field_scene_buffers.source_metadata;
    if (!md.available || md.terrain_collision_map.empty()) return false;
    if ((pos.x >> 4U) < md.terrain_x_inclusive_lower || (pos.x >> 4U) >= md.terrain_x_exclusive_upper ||
        (pos.y >> 4U) < md.terrain_y_inclusive_lower || (pos.y >> 4U) >= md.terrain_y_exclusive_upper) return true;
    return terrain_collision_map_byte(compute_obstruction_grid_index(pos.x, pos.y)) != 0U;
}

void FieldSceneRuntime::initialize_party_companion_slot(
    const std::size_t slot, const SceneRunnerPosition position, const std::uint16_t heading) noexcept {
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
    target_candidate_lists_seeded_ = false;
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

std::optional<std::size_t> FieldSceneRuntime::choose_party_swap_slot_lua(const std::size_t active_slot) {
    const auto& records = field_party_roster_.records();
    ScriptVal::Array party_slots;
    for (std::size_t s = 0U; s < FieldPartyRosterRuntime::kSlotCount; ++s) {
        const auto hi = static_cast<std::uint8_t>(records[s].flags >> 8U);
        party_slots.push_back(sv_o({{"active", sv(field_party_roster_.slot_active(s) && (hi & 0x01U) != 0U)},
            {"down", sv((hi & 0x10U) != 0U)}, {"dead", sv((hi & 0x40U) != 0U)}}));
    }
    const auto res = game_scripts_.call_value("party_companions", "choose_swap_slot",
        {sv_i(static_cast<std::int64_t>(active_slot)), sv(std::move(party_slots)),
         sv(field_entity_selection_state_.suppression_override)});
    if (!res.has_value() || !get_v<bool>(*res, "switched").value_or(false)) return std::nullopt;
    const auto nx = get_v<std::int64_t>(*res, "next_slot");
    return (nx.has_value() && *nx >= 0) ? std::optional<std::size_t>(static_cast<std::size_t>(*nx)) : std::nullopt;
}

void FieldSceneRuntime::advance_party_companions() {
    if (!field_entity_.active || !field_party_roster_.available()) return;
    const auto leader_slot = field_party_roster_.active_slot();
    std::array<bool, FieldPartyRosterRuntime::kSlotCount> newly_initialized{};
    bool needs_sync = false;
    for (std::size_t slot = 0U; slot < FieldPartyRosterRuntime::kSlotCount; ++slot) {
        if (slot == leader_slot || !field_party_roster_.slot_active(slot)) continue;
        newly_initialized[slot] = !field_party_companions_[slot].initialized;
        needs_sync = needs_sync || newly_initialized[slot];
    }
    if (needs_sync) sync_party_companions_from_scene_records();

    ScriptVal::Array enemies;
    for (const auto& actor : field_default_actors_) {
        if (!actor.active || actor.scene_reference != state_.field_scene_buffers.scene_reference ||
            (actor.source_record_flags & 0x50U) != 0U || actor.physical_meter == 0U ||
            (actor.source_spawn_state_flags & 0x38U) != 0U) continue;
        if ((actor.source_spawn_state_flags & 0x40U) == 0U && !actor.temporary_world_encounter) continue;
        enemies.push_back(sv_o({{"id", sv(actor.actor_instance_id)},
            {"x", sv_i(actor.world_position.x)}, {"y", sv_i(actor.world_position.y)}}));
    }

    auto& records = field_party_roster_.records();
    ScriptVal::Array party_meters, comp_inputs;
    for (std::size_t slot = 0U; slot < FieldPartyRosterRuntime::kSlotCount; ++slot) {
        const auto& rec = records[slot];
        const auto status = static_cast<std::uint8_t>(rec.flags >> 8U);
        const bool is_comp = slot != leader_slot && field_party_roster_.slot_active(slot);
        party_meters.push_back(sv_o({{"slot", sv_i(static_cast<int>(slot))}, {"physical_meter", sv_i(rec.delay_meter)},
            {"active", sv(field_party_roster_.slot_active(slot) && (status & 0x01U) != 0U)},
            {"dead", sv((status & 0x40U) != 0U)}, {"down", sv((status & 0x10U) != 0U)}}));
        const auto& comp = field_party_companions_[slot];
        const auto p1 = compute_formation_point(field_entity_.world_position, slot, leader_slot, field_movement_state_.heading, false);
        const auto p2 = compute_formation_point(field_entity_.world_position, slot, leader_slot, field_movement_state_.heading, true);
        const auto item_profile = inspect_inventory_source_item(
            game_scripts_, rec.equipped_item_code, false);
        const bool has_ranged = classify_field_combat_action(rec.equipped_inventory_slot, rec.equipped_item_code,
            item_profile.has_value() ? item_profile->combat_action : FieldCombatActionKind::unsupported) == FieldCombatActionKind::weapon_ammo;
        const auto mag_cap = weapon_magazine_capacity_for_item(rec.equipped_item_code).value_or(10U);
        ScriptVal::Array known_spells;
        if (const auto* tbl = field_magic_spell_table(rec.magic_table_index)) {
            for (std::size_t si = 0U; si < tbl->entry_count; ++si) {
                if (const auto* def = find_us_magic_spell(tbl->entries[si].spell_code)) {
                    known_spells.push_back(sv_o({{"id", sv(std::string(def->id))}, {"force", sv_i(tbl->entries[si].force_limit)}}));
                }
            }
        }
        comp_inputs.push_back(sv_o({
            {"slot", sv_i(static_cast<int>(slot))}, {"active", sv(is_comp)},
            {"down", sv((status & 0x10U) != 0U)}, {"dead", sv((status & 0x40U) != 0U)},
            {"posture", sv_i(rec.posture)}, {"quickness", sv_i(rec.attributes[1U])},
            {"strength", sv_i(rec.attributes[2U])}, {"willpower", sv_i(rec.attributes[5U])},
            {"archetype_index", sv_i(rec.archetype_index)}, {"mental_meter", sv_i(rec.behavior_meter)},
            {"has_ranged", sv(has_ranged)}, {"ammo_rounds", sv_i(rec.ammo_rounds)},
            {"ammo_clips", sv_i(rec.ammo_clips)}, {"magazine_capacity", sv_i(mag_cap)},
            {"known_spells", sv(std::move(known_spells))},
            {"x", sv_i(comp.world_position.x)}, {"y", sv_i(comp.world_position.y)},
            {"newly_initialized", sv(newly_initialized[slot])},
            {"heading", sv_i(comp.heading)}, {"think_timer", sv_i(comp.think_timer)},
            {"action_cooldown", sv_i(comp.action_cooldown)}, {"combat_target_id", sv(comp.combat_target_id)},
            {"target_x", sv_i(comp.target_position.x)}, {"target_y", sv_i(comp.target_position.y)},
            {"anim_id", sv(comp.animation_id)}, {"anim_frame", sv_i(comp.animation_frame)},
            {"anim_tick", sv_i(comp.animation_tick)},
            {"primary_blocked", sv(is_comp && is_companion_point_blocked(p1))},
            {"opposite_blocked", sv(is_comp && is_companion_point_blocked(p2))},
        }));
    }

    const auto result = game_scripts_.call_value("party_companions", "step", {sv_o({
        {"leader", sv_o({{"slot", sv_i(static_cast<int>(leader_slot))},
            {"x", sv_i(field_entity_.world_position.x)}, {"y", sv_i(field_entity_.world_position.y)},
            {"heading", sv_i(field_movement_state_.heading)}})},
        {"enemies", sv(std::move(enemies))}, {"party_meters", sv(std::move(party_meters))},
        {"companions", sv(std::move(comp_inputs))},
    })});
    const auto* out_val = result.has_value() ? sv_get(*result, "companions") : nullptr;
    const auto* out_array = out_val ? std::get_if<ScriptVal::Array>(&out_val->value) : nullptr;
    if (out_array == nullptr || out_array->size() != FieldPartyRosterRuntime::kSlotCount) return;

    for (std::size_t slot = 0U; slot < FieldPartyRosterRuntime::kSlotCount; ++slot) {
        if (slot == leader_slot || !field_party_roster_.slot_active(slot)) continue;
        const auto& item = out_array->at(slot);
        auto& comp = field_party_companions_[slot];
        auto& runner = records[slot];
        if (const auto nx = get_v<std::int64_t>(item, "x"), ny = get_v<std::int64_t>(item, "y"); nx && ny) {
            const SceneRunnerPosition want{static_cast<std::uint16_t>(*nx), static_cast<std::uint16_t>(*ny)};
            if (!is_companion_point_blocked(want) || is_companion_point_blocked(comp.world_position)) comp.world_position = want;
            else if (!is_companion_point_blocked({want.x, comp.world_position.y})) comp.world_position.x = want.x;
            else if (!is_companion_point_blocked({comp.world_position.x, want.y})) comp.world_position.y = want.y;
        }
        if (const auto h = get_v<std::int64_t>(item, "heading")) comp.heading = static_cast<std::uint16_t>(*h);
        if (const auto d = get_v<std::int64_t>(item, "direction")) comp.direction = static_cast<std::uint8_t>(*d & 7);
        comp.flip_x = get_v<bool>(item, "flip_x").value_or(false);
        if (const auto tm = get_v<std::int64_t>(item, "think_timer")) comp.think_timer = static_cast<std::int16_t>(*tm);
        if (const auto cd = get_v<std::int64_t>(item, "action_cooldown")) comp.action_cooldown = static_cast<std::int16_t>(*cd);
        if (const auto tx = get_v<std::int64_t>(item, "target_x"), ty = get_v<std::int64_t>(item, "target_y"); tx && ty) {
            comp.target_position = {static_cast<std::uint16_t>(*tx), static_cast<std::uint16_t>(*ty)};
        }
        if (const auto anim = get_v<std::string>(item, "anim_id"); anim && !anim->empty()) comp.animation_id = *anim;
        comp.combat_target_id = get_v<std::string>(item, "combat_target_id").value_or(std::string{});
        if (const auto fr = get_v<std::int64_t>(item, "anim_frame")) comp.animation_frame = static_cast<std::uint8_t>(*fr);
        if (const auto tk = get_v<std::int64_t>(item, "anim_tick")) comp.animation_tick = static_cast<std::uint8_t>(*tk);
        if (slot < state_.field_scene_buffers.source_metadata.initial_field_records.size()) {
            state_.field_scene_buffers.source_metadata.initial_field_records[slot] = comp.world_position;
        }
        if (get_v<bool>(item, "reload_requested").value_or(false)) {
            if (const auto nr = get_v<std::int64_t>(item, "new_ammo_rounds")) runner.ammo_rounds = static_cast<std::uint8_t>(*nr);
            if (const auto nc = get_v<std::int64_t>(item, "new_ammo_clips")) runner.ammo_clips = static_cast<std::uint8_t>(*nc);
        }
        if (!get_v<bool>(item, "attack_requested").value_or(false)) continue;
        const auto kind = get_v<std::string>(item, "attack_kind").value_or(std::string{});
        const auto damage_target = [&](const std::uint8_t dmg, const char* boundary) {
            for (auto& actor : field_default_actors_) {
                if (actor.active && actor.scene_reference == state_.field_scene_buffers.scene_reference &&
                    actor.actor_instance_id == comp.combat_target_id && actor.physical_meter > 0U) {
                    actor.physical_meter = actor.physical_meter > dmg ? static_cast<std::uint8_t>(actor.physical_meter - dmg) : 0U;
                    actor.combatant.physical_meter = actor.physical_meter;
                    source_boundary(boundary);
                    return;
                }
            }
        };
        if (kind == "spell") {
            const auto drain = static_cast<std::uint8_t>(std::max<std::int64_t>(0, get_v<std::int64_t>(item, "spell_drain").value_or(0)));
            runner.behavior_meter = runner.behavior_meter > drain ? static_cast<std::uint8_t>(runner.behavior_meter - drain) : 0U;
            const auto force = static_cast<std::uint8_t>(std::max<std::int64_t>(1, get_v<std::int64_t>(item, "spell_force").value_or(1)));
            if (get_v<std::string>(item, "spell_id").value_or(std::string{}) == "heal_wounds") {
                const auto ts = get_v<std::int64_t>(item, "spell_target_slot").value_or(-1);
                if (ts >= 0 && static_cast<std::size_t>(ts) < FieldPartyRosterRuntime::kSlotCount &&
                    field_party_roster_.slot_active(static_cast<std::size_t>(ts))) {
                    auto& healed = records[static_cast<std::size_t>(ts)];
                    healed.delay_meter = static_cast<std::uint8_t>(std::min<int>(10, healed.delay_meter + force));
                    if (healed.behavior_meter == 0U) healed.behavior_meter = 1U;
                    healed.flags = static_cast<std::uint16_t>((healed.flags & ~0x5000U) | 0x0100U);
                    if (static_cast<std::size_t>(ts) == field_party_roster_.active_slot()) refresh_field_hud_runner_slot();
                    source_boundary("field.combat.companion_spell_heal");
                }
            } else {
                damage_target(force, "field.combat.companion_spell_cast");
            }
        } else if (kind == "ranged" && runner.equipped_inventory_slot >= 0 &&
                   static_cast<std::size_t>(runner.equipped_inventory_slot) < runner.inventory_phase_bytes.size() &&
                   runner.ammo_rounds > 0U) {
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
            st.linked_target = SpawnEntityLinkedState{
                static_cast<std::uint16_t>(get_v<std::int64_t>(item, "attack_target_x").value_or(comp.target_position.x)),
                static_cast<std::uint16_t>(get_v<std::int64_t>(item, "attack_target_y").value_or(comp.target_position.y)), 0x01U, false};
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
            }
        } else if (kind == "melee") {
            damage_target(static_cast<std::uint8_t>(std::max<std::int64_t>(1, get_v<std::int64_t>(item, "melee_damage").value_or(1))),
                          "field.combat.companion_melee_strike");
        }
    }
}

bool FieldSceneRuntime::resolve_party_runner_sprite(
    const std::size_t slot, const std::uint8_t direction,
    const std::string& animation_id, const std::uint8_t animation_frame,
    const QImage*& image, int& origin_x, int& origin_y,
    bool& flip_x) const noexcept {
    if (slot >= FieldPartyRosterRuntime::kSlotCount) return false;
    const auto dir = static_cast<std::size_t>(direction & 7U);
    const auto pick = [&](const QImage& img, const int ox, const int oy) -> bool {
        if (img.isNull()) return false;
        image = &img;
        origin_x = ox;
        origin_y = oy;
        return true;
    };
    const auto pick_vec = [&](const std::vector<QImage>& v, const std::vector<int>& ox,
                              const std::vector<int>& oy, const bool wrap) -> bool {
        if (v.empty()) return false;
        const auto idx = wrap ? (static_cast<std::size_t>(animation_frame) % v.size())
                              : std::min<std::size_t>(animation_frame, v.size() - 1U);
        return pick(v[idx], ox[idx], oy[idx]);
    };
    if (slot == 0U && field_party_roster_.records()[slot].kind == 3U) {
        flip_x = false;
        const auto f2 = static_cast<std::size_t>(animation_frame == 0U ? 0U : 1U);
        if (animation_id == "runner_down" || animation_id == "down")
            return pick(field_entity_down_images_[dir][f2], field_entity_down_origin_x_[dir][f2], field_entity_down_origin_y_[dir][f2]);
        if (animation_id == "runner_hurt" || animation_id == "hurt")
            return pick(field_entity_hurt_images_[dir][f2], field_entity_hurt_origin_x_[dir][f2], field_entity_hurt_origin_y_[dir][f2]);
        if (animation_id == "strike")
            return pick(field_entity_strike_images_[dir][f2], field_entity_strike_origin_x_[dir][f2], field_entity_strike_origin_y_[dir][f2]);
        if (animation_id == "weapon" || animation_id == "attack")
            return pick(field_entity_attack_images_[dir], field_entity_attack_origin_x_[dir], field_entity_attack_origin_y_[dir]);
        if (animation_id == "cast" || animation_id == "spell")
            return pick(field_entity_cast_images_[dir], field_entity_cast_origin_x_[dir], field_entity_cast_origin_y_[dir]);
        if (animation_id == "walk")
            return pick(field_entity_walk_images_[dir][animation_frame % 4U], field_entity_walk_origin_x_[dir][animation_frame % 4U], field_entity_walk_origin_y_[dir][animation_frame % 4U]);
        return pick(field_entity_idle_images_[dir], field_entity_idle_origin_x_[dir], field_entity_idle_origin_y_[dir]);
    }
    const auto& runner = field_party_roster_.records()[slot];
    const auto found = field_dynamic_actor_artwork_.find(
        runner_sprite_stem_for_family(
            runner.kind, field_party_roster_.portrait_asset_family(slot)));
    if (found == field_dynamic_actor_artwork_.end()) return false;
    const auto& art = found->second;
    flip_x = dir >= 5U;
    if ((animation_id == "down" || animation_id == "runner_down") && pick_vec(art.entry_images[dir], art.entry_origin_x[dir], art.entry_origin_y[dir], false)) return true;
    if ((animation_id == "hurt" || animation_id == "runner_hurt") && pick_vec(art.hurt_images[dir], art.hurt_origin_x[dir], art.hurt_origin_y[dir], false)) return true;
    if (animation_id == "walk" && pick_vec(art.walk_images[dir], art.walk_origin_x[dir], art.walk_origin_y[dir], true)) return true;
    if ((animation_id == "attack" || animation_id == "weapon" || animation_id == "strike") && pick_vec(art.item_action_images[dir], art.item_action_origin_x[dir], art.item_action_origin_y[dir], false)) return true;
    if ((animation_id == "cast" || animation_id == "spell") && pick_vec(art.spell_images[dir], art.spell_origin_x[dir], art.spell_origin_y[dir], false)) return true;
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
