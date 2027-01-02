#!/bin/sh
# Pure-Lua suites, no Qt, no display. Run from the repository root.
# Exits nonzero when any suite exits nonzero (each suite's own exit status, not the pipe's).
set -u
export QT_QPA_PLATFORM=offscreen SRX_HEADLESS=1 SDL_AUDIODRIVER=dummy
export LUA_PATH="decompilation/gameplay/scripts/?.lua;decompilation/gameplay/scripts/?/init.lua;decompilation/gameplay/scripts/tools/?.lua;decompilation/gameplay/tests_lua/?.lua;;"
rc=0
out=$(mktemp) || exit 1
trap 'rm -f "$out"' EXIT
lua_bin=${LUA_BIN:-}
if [ -z "$lua_bin" ]; then
  for candidate in lua5.4 lua54 lua; do
    if command -v "$candidate" >/dev/null 2>&1; then
      lua_bin=$candidate
      break
    fi
  done
fi
if [ -z "$lua_bin" ]; then
  echo "Lua 5.4 interpreter not found (set LUA_BIN to its executable)" >&2
  exit 127
fi
lua_version=$("$lua_bin" -v 2>&1) || exit 127
case "$lua_version" in
  *"Lua 5.4"*) ;;
  *) echo "Lua 5.4 is required; $lua_bin reports: $lua_version" >&2; exit 127 ;;
esac
run() {
  name=$1; shift
  printf '%s: ' "$name"
  if timeout 600 "$lua_bin" "$@" </dev/null >"$out" 2>&1; then tail -1 "$out"; else st=$?; tail -1 "$out"; echo "  -> exit $st"; rc=1; fi
}
for t in menu_tests menu_b_policy_tests matrix_bypass_program_tests pocket_secretary_options_tests shop_route_tests generic_menu_input_tests submenu_tests weapon_ammo_s4_tests hotel_status_tests deck_gpgx_test_deck_tests matrix_actions_tests matrix_program_animation_tests matrix_combat_input_gate_tests matrix_search_display_tests matrix_music_tests command_equipment_status_tests field_alarm_tests field_encounters_tests field_random_events_tests field_safes_tests gates_undersound_tests story_flags_tests equiv_units delay_tests run_target_event_tests run_offer_payment_profile_tests run_current_run_view_tests run_registry_save_validation_tests condition_evaluator_tests dialogue_graph_tests dialogue_framework_tests purchase_handlers_tests building_route_tests building_redmond_entries_tests resource_scene_entry_placement_tests capt_quinton_graph_tests alesandro_graph_tests sharkey_graph_tests kipp_graph_tests wilma_graph_tests macklemann_graph_tests gregory_graph_tests henry_graph_tests chillicut_graph_tests max_graph_tests professor_jefferson_graph_tests vid_phone_affiliation_graph_tests michael_package_tests hospital_entry_tests hollywood_gate_tests council_passport_lodge_tests council_medicine_lodge_tests lone_star_station_tests roscoe_fixer_tests stoker_ambush_emulator_tests stoker_held_fire_retarget_tests tarislar_city_inn_tests wylie_gala_inn_tests council_island_inn_tests tarislar_apartments_tests salish_lodge_tests salish_medicine_lodge_tests salish_spirit_eyes_tests renraku_offices_tests boris_greenhouse_tests sinsearach_ritual_tests world_content_tests field_contact_enumeration_tests obstruction_grid_tests spell_death_tests e1_spell_effect_callback_tests offscreen_death_tests death_drops_tests animator_tests ai_think_tests party_companions_tests story_state_tests world_links_tests world_link_location_tests entity_motion_tests effect_spawn_tests player_spell_no_target_tests player_hurt_tests player_hit_spark_tests unarmed_combat_tests combat_skill_policy_tests combat_engine_tests rules_golden_tests a3_emulator_combat_capture_tests karma_tests taxi_cabbie_tests actor_hit_spark_tests actor_spawn_hit_spark_tests field_barrier_tests screen_effects_tests startup_title_circuit_lights_tests startup_title_loop_services_tests startup_opening_orc_timeline_tests startup_opening_tail_rotor_timeline_tests startup_title_intro_animation_timeline_tests startup_title_intro_timed_sprites_tests; do
  run "$t" "decompilation/gameplay/tests_lua/$t.lua"
done
run "inventory_rules_tests" \
  "decompilation/gameplay/tests_lua/inventory_rules_tests.lua"
run "inventory_source_tests" \
  "decompilation/gameplay/tests_lua/inventory_source_tests.lua"
run "startup_title_intro_final_projection_tests" \
  "decompilation/gameplay/tests_lua/startup_title_intro_final_projection_tests.lua"
run "startup_title_intro_sequence_tests" \
  "decompilation/gameplay/tests_lua/startup_title_intro_sequence_tests.lua"
run "startup_title_setup_tests" \
  "decompilation/gameplay/tests_lua/startup_title_setup_tests.lua"
run "startup_title_intro_overlay_tests" \
  "decompilation/gameplay/tests_lua/startup_title_intro_overlay_tests.lua"
run "startup_title_intro_motion_tests" \
  "decompilation/gameplay/tests_lua/startup_title_intro_motion_tests.lua"
run "startup_title_intro_dual_sprites_tests" \
  "decompilation/gameplay/tests_lua/startup_title_intro_dual_sprites_tests.lua"
run "startup_title_intro_persistent_tests" \
  "decompilation/gameplay/tests_lua/startup_title_intro_persistent_tests.lua"
run "startup_title_intro_schedule_tests" \
  "decompilation/gameplay/tests_lua/startup_title_intro_schedule_tests.lua"
run "startup_title_intro_late_tests" \
  "decompilation/gameplay/tests_lua/startup_title_intro_late_tests.lua"
run "startup_title_intro_stage_tests" \
  "decompilation/gameplay/tests_lua/startup_title_intro_stage_tests.lua"
run "startup_title_intro_sweeps_tests" \
  "decompilation/gameplay/tests_lua/startup_title_intro_sweeps_tests.lua"
run "matrix_node_approach_tests" \
  "decompilation/gameplay/tests_lua/matrix_node_approach_tests.lua"
run "matrix_node_approach_logic_tests" \
  "decompilation/gameplay/tests_lua/matrix_node_approach_logic_tests.lua"
run "matrix_approach_projection_tests" "decompilation/gameplay/tests_lua/matrix_approach_projection_tests.lua"
run "matrix_ic_visuals_tests" "decompilation/gameplay/tests_lua/matrix_ic_visuals_tests.lua"
run "matrix_program_animation_tests" "decompilation/gameplay/tests_lua/matrix_program_animation_tests.lua"
run "matrix_combat_lifecycle_tests" \
  "decompilation/gameplay/tests_lua/matrix_combat_lifecycle_tests.lua"
run "matrix_ic_scheduler_tests" \
  "decompilation/gameplay/tests_lua/matrix_ic_scheduler_tests.lua"
run "field_events_tests" "decompilation/gameplay/tests_lua/field_events_tests.lua"
run "tarislar_tomb_ending_tests" \
  "decompilation/gameplay/tests_lua/tarislar_tomb_ending_tests.lua"
run "matchstick_tests" "decompilation/gameplay/tests_lua/matchstick_tests.lua"
run "ilene_tests" "decompilation/gameplay/tests_lua/ilene_tests.lua"
run "caleb_brightmore_tests" \
  "decompilation/gameplay/tests_lua/caleb_brightmore_tests.lua"
set -- decompilation/gameplay/world/entities/*/interactions.json
run "hospital_cyberware_tests" \
  "decompilation/gameplay/tests_lua/hospital_cyberware_tests.lua"
run "same_map_prompt_return_tests" \
  "decompilation/gameplay/tests_lua/same_map_prompt_return_tests.lua" "$@"
# Informational only: the pre-split reference predates the ROM combat fixes (17130f9c onward),
# so whole-heartbeat mismatches are expected; see reference/INTENDED_DIVERGENCES.md.
printf 'equiv_heartbeat (info): '
timeout 600 "$lua_bin" decompilation/gameplay/tests_lua/equiv_heartbeat.lua 200 1 30 </dev/null 2>/dev/null | tail -1
exit $rc
