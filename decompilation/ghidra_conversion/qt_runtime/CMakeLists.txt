find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia Network)

# Decode imported actor BMPs and query the Lua-owned Animator.list counts.
# This is a headless asset QA target; it does not construct the game window or
# start audio.
add_executable(shadowrun_ghidra_actor_animation_art_qa
    tests/qa/actor_animation_art_qa.cpp)
target_include_directories(shadowrun_ghidra_actor_animation_art_qa
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../include"
        "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/lua-5.4.9/src")
target_compile_definitions(shadowrun_ghidra_actor_animation_art_qa
    PRIVATE
        SRX_ACTOR_ANIMATION_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        SRX_ACTOR_ANIMATION_SCRIPT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/scripts")
target_link_libraries(shadowrun_ghidra_actor_animation_art_qa
    PRIVATE shadowrun_gameplay_script_runtime Qt6::Gui)
add_test(NAME shadowrun_ghidra_conversion_qt_actor_animation_art_qa
         COMMAND shadowrun_ghidra_actor_animation_art_qa)
set_tests_properties(shadowrun_ghidra_conversion_qt_actor_animation_art_qa
    PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy"
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}")

set(SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/app"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/audio"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/dialogue"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/field"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/menus"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/persistence"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/rendering"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/srx_refactor"
    "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/dr_libs")

# Qt-free audio core: id-keyed resources (dr_flac), frame-locked mixer with
# null/WAV sinks, and the GEMS command layer (doc 26 phases 0-3).
set(SHADOWRUN_GHIDRA_AUDIO_CORE_SOURCES
    src/audio/audio_resources.cpp
    src/audio/audio_mixer.cpp
    src/audio/gems_commands.cpp
    src/audio/live_audio_sink.cpp)

set(SHADOWRUN_GHIDRA_QT_GAME_SOURCES
    src/field/field_scene_runtime.cpp
    src/field/field_scene_runtime_save.cpp
    src/field/field_scene_runtime_command_overview.cpp
    src/field/field_scene_runtime_transitions.cpp
    src/field/field_scene_runtime_services.cpp
    src/field/field_scene_runtime_player_actions.cpp
    src/field/field_scene_runtime_debug.cpp
    src/field/field_scene_runtime_travel.cpp
    src/field/field_scene_runtime_shop_paint.cpp
    src/field/shop_balance_display_renderer.cpp
    src/field/field_scene_runtime_world_effects.cpp
    src/field/field_map_composition.cpp
    src/field/matrix_map_presenter.cpp
    src/field/elevator_selector_runtime.cpp
    src/field/tarislar_credits_title_return_runtime.cpp
    src/menus/attributes_skills_menu_runtime.cpp
    src/field/field_clips_menu_runtime.cpp
    src/menus/shop_menu_runtime.cpp
    src/field/field_party_roster_runtime.cpp
    src/field/field_menu_text_catalog.cpp
    src/field/field_command_overview_bridge.cpp
    src/rendering/genesis_image_compositor.cpp
    src/rendering/numeric_visual_renderer.cpp
    src/dialogue/dialogue_panel.cpp
    src/dialogue/dialogue_panel_presenter.cpp
    src/dialogue/field_dialogue_runtime.cpp
    src/menus/hotel_menu_runtime.cpp
    src/persistence/game_save_snapshot.cpp
    src/persistence/game_save_store.cpp
    src/field/field_mode_text_runtime.cpp
    src/field/field_interaction_runtime.cpp
    src/audio/audio_playback.cpp
    src/audio/qt_audio_sink.cpp
    ${SHADOWRUN_GHIDRA_AUDIO_CORE_SOURCES})

# The reconstructed VDP mirror is retained as a diagnostic in the headless
# QA harness only. The game executable renders the named field-map and
# priority-overlay assets through the ordinary Qt composition path.
set(SHADOWRUN_GHIDRA_QT_QA_DIAGNOSTIC_SOURCES
    src/field/field_vdp_mirror.cpp
    src/rendering/vdp_sprite_limits.cpp
    src/rendering/vdp_frame_latch.cpp
    src/rendering/vdp_model.cpp
    src/rendering/plane_streamer.cpp)

add_executable(shadowrun_frame_debugger_test
    tests/debug/frame_debugger_test.cpp)
target_include_directories(shadowrun_frame_debugger_test
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../include")
add_test(NAME shadowrun_frame_debugger
         COMMAND shadowrun_frame_debugger_test)

add_executable(shadowrun_frame_debug_server_test
    tests/debug/frame_debug_server_test.cpp)
target_include_directories(shadowrun_frame_debug_server_test
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/app"
        "${CMAKE_CURRENT_SOURCE_DIR}/../include")
target_link_libraries(shadowrun_frame_debug_server_test
    PRIVATE Qt6::Core Qt6::Network)
add_test(NAME shadowrun_frame_debug_server
         COMMAND shadowrun_frame_debug_server_test)

add_executable(shadowrun_ghidra_controller_key_mapping_test
    tests/app/controller_key_mapping_test.cpp)
target_include_directories(shadowrun_ghidra_controller_key_mapping_test
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/app"
        "${CMAKE_CURRENT_SOURCE_DIR}/../include")
target_link_libraries(shadowrun_ghidra_controller_key_mapping_test
    PRIVATE Qt6::Core)
add_test(NAME shadowrun_ghidra_controller_key_mapping
         COMMAND shadowrun_ghidra_controller_key_mapping_test)

# Exhaustive controller-mask audit for the source Hotel status/Options path.
# This headless test exercises the runtime controller without constructing the
# Qt window or starting audio.
add_executable(shadowrun_ghidra_hotel_options_input_permutation_test
    tests/menus/hotel_options_input_permutation_test.cpp
    src/menus/hotel_menu_runtime.cpp)
target_include_directories(shadowrun_ghidra_hotel_options_input_permutation_test
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/menus")
target_compile_definitions(shadowrun_ghidra_hotel_options_input_permutation_test
    PRIVATE
        SHADOWRUN_GAMEPLAY_SCRIPT_ROOT="${CMAKE_SOURCE_DIR}/../gameplay/scripts"
        SHADOWRUN_GHIDRA_ASSET_ROOT="${CMAKE_SOURCE_DIR}/../assets")
set_target_properties(shadowrun_ghidra_hotel_options_input_permutation_test
    PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_link_libraries(shadowrun_ghidra_hotel_options_input_permutation_test
    PRIVATE
        shadowrun_ghidra_conversion_modules
        shadowrun_gameplay_script_runtime
        Qt6::Gui)
add_test(NAME shadowrun_ghidra_hotel_options_input_permutation
         COMMAND shadowrun_ghidra_hotel_options_input_permutation_test)

# Missing and legacy settings must select the ROM menu policy; the selected
# port preference is persisted independently of the active game route.
add_executable(shadowrun_ghidra_menu_b_policy_settings_test
    tests/menus/menu_b_policy_settings_test.cpp)
target_include_directories(shadowrun_ghidra_menu_b_policy_settings_test
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/app")
target_compile_definitions(shadowrun_ghidra_menu_b_policy_settings_test
    PRIVATE "SHADOWRUN_QT_WINDOW_SOURCE_PATH=\"${CMAKE_CURRENT_SOURCE_DIR}/src/app/ghidra_conversion_qt_window.hpp\"")
target_link_libraries(shadowrun_ghidra_menu_b_policy_settings_test
    PRIVATE Qt6::Core)
add_test(NAME shadowrun_ghidra_menu_b_policy_settings
         COMMAND shadowrun_ghidra_menu_b_policy_settings_test)
set_tests_properties(shadowrun_ghidra_menu_b_policy_settings
    PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")

# This is the runnable Qt host for the converted source contracts. It is a
# child of the root Ghidra project, not the archived native-port project.
# It deliberately does not link shadowrun_port, shadowrun_native,
# shadowrun_qt, GenesisBus, or the native asset decoder.
add_executable(shadowrun_ghidra_conversion_qt
    src/app/ghidra_conversion_qt_main.cpp
    ${SHADOWRUN_GHIDRA_QT_GAME_SOURCES}
)

# The command-line screenshot and behavior harness is built separately from
# the game executable. CTest invokes this target; the release game only
# contains the interactive Qt application and its runtime systems.
add_executable(shadowrun_ghidra_conversion_qt_qa
    tests/qa/ghidra_conversion_qt_qa_main.cpp
    ${SHADOWRUN_GHIDRA_QT_GAME_SOURCES}
    ${SHADOWRUN_GHIDRA_QT_QA_DIAGNOSTIC_SOURCES}
)
target_include_directories(shadowrun_ghidra_conversion_qt_qa
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
set_target_properties(shadowrun_ghidra_conversion_qt_qa PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_link_libraries(shadowrun_ghidra_conversion_qt_qa
    PRIVATE
        shadowrun_gameplay_script_runtime
        shadowrun_ghidra_conversion_runtime
        Qt6::Widgets
        Qt6::Multimedia
        Qt6::Network
)
target_compile_definitions(shadowrun_ghidra_conversion_qt_qa
    PRIVATE
        SHADOWRUN_QT_QA_DRIVER=1
        SHADOWRUN_US_ROM_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../input/shadowrun_genesis_us.bin")

# ROM map-coverage matrix (tools/map_coverage.py). The checked-in rows must
# match a fresh ROM extraction, and every row the checked-in baseline records
# as PASS must still pass. WRONG/MISSING baseline rows never fail; fixes that
# flip rows to PASS are printed so the baseline can be refreshed.
find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(SRX_MAP_COVERAGE_TOOL "${CMAKE_CURRENT_SOURCE_DIR}/../../../tools/map_coverage.py")
set(SRX_MAP_COVERAGE_FIXTURES
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/map_coverage")
add_test(NAME shadowrun_map_coverage_rows_drift
    COMMAND "${Python3_EXECUTABLE}" "${SRX_MAP_COVERAGE_TOOL}"
        --rom "${CMAKE_CURRENT_SOURCE_DIR}/../../input/shadowrun_genesis_us.bin"
        --rows "${SRX_MAP_COVERAGE_FIXTURES}/rows.tsv"
        --self-test --check-drift)
# Keep each map-coverage shard below five minutes. Each building-exit group
# includes its paired door rows, and the long travel/elevator groups are split.
foreach(_srx_mc_shard IN ITEMS field bexit_early bexit_middle bexit_core
                               bexit_late travel_terminal_early
                               travel_terminal_middle travel_terminal_late
                               travel_vidphone_early travel_vidphone_middle
                               travel_vidphone_late elevator_early
                               elevator_middle elevator_late elevator_final)
    if(_srx_mc_shard STREQUAL "field")
        set(_srx_mc_categories "edge")
        set(_srx_mc_match "")
    elseif(_srx_mc_shard STREQUAL "bexit_early")
        set(_srx_mc_categories "door,bexit")
        set(_srx_mc_match "^(door-|bexit-s(0a|0b|0c|0d|0f|10|12|13)-)")
    elseif(_srx_mc_shard STREQUAL "bexit_middle")
        set(_srx_mc_categories "door,bexit")
        set(_srx_mc_match "^(door-|bexit-s(15|1e)-)")
    elseif(_srx_mc_shard STREQUAL "bexit_core")
        set(_srx_mc_categories "door,bexit")
        set(_srx_mc_match "^(door-|bexit-s1a-)")
    elseif(_srx_mc_shard STREQUAL "bexit_late")
        set(_srx_mc_categories "door,bexit")
        set(_srx_mc_match "^(door-|bexit-s(23|29)-)")
    elseif(_srx_mc_shard STREQUAL "travel_terminal_early")
        set(_srx_mc_categories "travel")
        set(_srx_mc_match "^travel-terminal-s(00|01|02|03|04|05|06)-")
    elseif(_srx_mc_shard STREQUAL "travel_terminal_middle")
        set(_srx_mc_categories "travel")
        set(_srx_mc_match "^travel-terminal-s(15|16|17|18|19|1a|1c|1d|1e|1f)-")
    elseif(_srx_mc_shard STREQUAL "travel_terminal_late")
        set(_srx_mc_categories "travel")
        set(_srx_mc_match "^travel-terminal-s(20|21|22|24|25|26|27|28|29|2a|2b)-")
    elseif(_srx_mc_shard STREQUAL "travel_vidphone_early")
        set(_srx_mc_categories "travel")
        set(_srx_mc_match "^travel-vidphone-s(00|01|02|03|04|05|06)-")
    elseif(_srx_mc_shard STREQUAL "travel_vidphone_middle")
        set(_srx_mc_categories "travel")
        set(_srx_mc_match "^travel-vidphone-s(15|16|17|18|19|1a|1c|1d|1e|1f)-")
    elseif(_srx_mc_shard STREQUAL "travel_vidphone_late")
        set(_srx_mc_categories "travel")
        set(_srx_mc_match "^travel-vidphone-s(20|21|22|24|25|26|27|28|29|2a|2b)-")
    elseif(_srx_mc_shard STREQUAL "elevator_early")
        set(_srx_mc_categories "elevator")
        set(_srx_mc_match "^elevator-s(15|16|17|18|19)-")
    elseif(_srx_mc_shard STREQUAL "elevator_middle")
        set(_srx_mc_categories "elevator")
        set(_srx_mc_match "^elevator-s(1a|1b|1c|1d|1e|1f)-")
    elseif(_srx_mc_shard STREQUAL "elevator_late")
        set(_srx_mc_categories "elevator")
        set(_srx_mc_match "^elevator-s(20|21|22|23|24|25)-")
    else()
        set(_srx_mc_categories "elevator")
        set(_srx_mc_match "^elevator-s(26|27|28|29|2a|2b)-")
    endif()
    set(_srx_mc_name shadowrun_ghidra_conversion_qt_map_coverage_pass_${_srx_mc_shard}_qa)
    set(_srx_mc_filter_args)
    if(_srx_mc_match)
        list(APPEND _srx_mc_filter_args --match "${_srx_mc_match}")
    endif()
    add_test(NAME ${_srx_mc_name}
        COMMAND "${Python3_EXECUTABLE}" "${SRX_MAP_COVERAGE_TOOL}"
            --rom "${CMAKE_CURRENT_SOURCE_DIR}/../../input/shadowrun_genesis_us.bin"
            --rows "${SRX_MAP_COVERAGE_FIXTURES}/rows.tsv"
            --baseline "${SRX_MAP_COVERAGE_FIXTURES}/baseline_results.tsv"
            --run-qa "$<TARGET_FILE:shadowrun_ghidra_conversion_qt_qa>"
            --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
            --out-dir "${CMAKE_CURRENT_BINARY_DIR}/map-coverage-pass-qa-${_srx_mc_shard}"
            --categories "${_srx_mc_categories}"
            ${_srx_mc_filter_args}
            --only-baseline-pass)
    set_tests_properties(${_srx_mc_name}
        PROPERTIES LABELS "map_coverage"
                   TIMEOUT 300
                   ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
endforeach()

# The first cave-room seed routes exercise the production Scene-9-to-Scene-6
# destination entry, then drive shortest cave-exit paths to rooms 0x00..0x03.
add_test(NAME shadowrun_ghidra_conversion_qt_map_coverage_cave_seed_qa
    COMMAND "${Python3_EXECUTABLE}" "${SRX_MAP_COVERAGE_TOOL}"
        --rom "${CMAKE_CURRENT_SOURCE_DIR}/../../input/shadowrun_genesis_us.bin"
        --rows "${SRX_MAP_COVERAGE_FIXTURES}/rows.tsv"
        --baseline "${SRX_MAP_COVERAGE_FIXTURES}/baseline_results.tsv"
        --run-qa "$<TARGET_FILE:shadowrun_ghidra_conversion_qt_qa>"
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --out-dir "${CMAKE_CURRENT_BINARY_DIR}/map-coverage-cave-seed-qa"
        --categories cave
        --match "^cave-room0[0-3]-")
set_tests_properties(shadowrun_ghidra_conversion_qt_map_coverage_cave_seed_qa
    PROPERTIES LABELS "map_coverage"
               TIMEOUT 300
               ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

# Defend the ROM room-7 south exit independently of the broader cave matrix:
# the row must reach its resolved Scene-7 spawn and emit an actual.bmp dump.
add_test(NAME shadowrun_ghidra_conversion_qt_cave_room7_south_qa
    COMMAND "${Python3_EXECUTABLE}" "${SRX_MAP_COVERAGE_TOOL}"
        --rom "${CMAKE_CURRENT_SOURCE_DIR}/../../input/shadowrun_genesis_us.bin"
        --rows "${SRX_MAP_COVERAGE_FIXTURES}/rows.tsv"
        --baseline "${SRX_MAP_COVERAGE_FIXTURES}/baseline_results.tsv"
        --run-qa "$<TARGET_FILE:shadowrun_ghidra_conversion_qt_qa>"
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --out-dir "${CMAKE_CURRENT_BINARY_DIR}/cave-room7-south-qa"
        --categories cave
        --match "^cave-room07-south-r1d4e5e$"
        --require-pass)
set_tests_properties(shadowrun_ghidra_conversion_qt_cave_room7_south_qa
    PROPERTIES LABELS "map_coverage;hill"
               TIMEOUT 300
               ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

# Defend the room-0 south exit independently so its Scene-45 spawn and camera
# are rendered from the freshly loaded profile rather than a later room route.
add_test(NAME shadowrun_ghidra_conversion_qt_cave_room0_south_qa
    COMMAND "${Python3_EXECUTABLE}" "${SRX_MAP_COVERAGE_TOOL}"
        --rom "${CMAKE_CURRENT_SOURCE_DIR}/../../input/shadowrun_genesis_us.bin"
        --rows "${SRX_MAP_COVERAGE_FIXTURES}/rows.tsv"
        --baseline "${SRX_MAP_COVERAGE_FIXTURES}/baseline_results.tsv"
        --run-qa "$<TARGET_FILE:shadowrun_ghidra_conversion_qt_qa>"
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --out-dir "${CMAKE_CURRENT_BINARY_DIR}/cave-room0-south-qa"
        --categories cave
        --match "^cave-room00-south-r14c0fe$"
        --require-pass)
set_tests_properties(shadowrun_ghidra_conversion_qt_cave_room0_south_qa
    PROPERTIES LABELS "map_coverage;hill"
               TIMEOUT 300
               ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

# Defend the room-1 east exit as a second collision-map route from the natural
# cave entry, including its Scene-45 destination and resolved room-11 spawn.
add_test(NAME shadowrun_ghidra_conversion_qt_cave_room1_east_qa
    COMMAND "${Python3_EXECUTABLE}" "${SRX_MAP_COVERAGE_TOOL}"
        --rom "${CMAKE_CURRENT_SOURCE_DIR}/../../input/shadowrun_genesis_us.bin"
        --rows "${SRX_MAP_COVERAGE_FIXTURES}/rows.tsv"
        --baseline "${SRX_MAP_COVERAGE_FIXTURES}/baseline_results.tsv"
        --run-qa "$<TARGET_FILE:shadowrun_ghidra_conversion_qt_qa>"
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --out-dir "${CMAKE_CURRENT_BINARY_DIR}/cave-room1-east-qa"
        --categories cave
        --match "^cave-room01-east-r1b45a6$"
        --require-pass)
set_tests_properties(shadowrun_ghidra_conversion_qt_cave_room1_east_qa
    PROPERTIES LABELS "map_coverage;hill"
               TIMEOUT 300
               ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

# The full matrix takes ~18 minutes, so it is opt-in:
#   cmake -DSRX_MAP_COVERAGE_FULL=ON . && ctest -L map_coverage_full
# Narrow a run with: tools/map_coverage.py --run-qa <qa exe> --match <regex>.
option(SRX_MAP_COVERAGE_FULL "Register the full ~18 minute map-coverage matrix test" OFF)
if(SRX_MAP_COVERAGE_FULL)
    add_test(NAME shadowrun_ghidra_conversion_qt_map_coverage_qa
        COMMAND "${Python3_EXECUTABLE}" "${SRX_MAP_COVERAGE_TOOL}"
            --rom "${CMAKE_CURRENT_SOURCE_DIR}/../../input/shadowrun_genesis_us.bin"
            --rows "${SRX_MAP_COVERAGE_FIXTURES}/rows.tsv"
            --baseline "${SRX_MAP_COVERAGE_FIXTURES}/baseline_results.tsv"
            --run-qa "$<TARGET_FILE:shadowrun_ghidra_conversion_qt_qa>"
            --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
            --out-dir "${CMAKE_CURRENT_BINARY_DIR}/map-coverage-qa")
    set_tests_properties(shadowrun_ghidra_conversion_qt_map_coverage_qa
        PROPERTIES LABELS "map_coverage;map_coverage_full" TIMEOUT 3600
                   ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")
endif()

add_executable(shadowrun_numeric_visual_renderer_test
    tests/rendering/numeric_visual_renderer_test.cpp
    src/rendering/numeric_visual_renderer.cpp
    src/field/shop_balance_display_renderer.cpp)
set_target_properties(shadowrun_numeric_visual_renderer_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_include_directories(shadowrun_numeric_visual_renderer_test
    PRIVATE
        ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS}
        "${CMAKE_CURRENT_SOURCE_DIR}/../include")
target_link_libraries(shadowrun_numeric_visual_renderer_test
    PRIVATE shadowrun_ghidra_conversion_runtime Qt6::Widgets)
add_test(NAME shadowrun_numeric_visual_renderer_qa
         COMMAND shadowrun_numeric_visual_renderer_test)
target_include_directories(shadowrun_ghidra_conversion_qt
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
set_target_properties(shadowrun_ghidra_conversion_qt PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_link_libraries(shadowrun_ghidra_conversion_qt
    PRIVATE
        shadowrun_gameplay_script_runtime
        shadowrun_ghidra_conversion_runtime
        Qt6::Widgets
        Qt6::Multimedia
        Qt6::Network
)

add_executable(shadowrun_field_map_composition_test
    tests/field/field_map_composition_test.cpp
    src/field/field_map_composition.cpp)
target_include_directories(shadowrun_field_map_composition_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
set_target_properties(shadowrun_field_map_composition_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_compile_definitions(shadowrun_field_map_composition_test PRIVATE
    SHADOWRUN_FIELD_MAP_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets")
target_link_libraries(shadowrun_field_map_composition_test
    PRIVATE Qt6::Gui)
add_test(NAME shadowrun_ghidra_conversion_qt_field_map_composition_qa
         COMMAND shadowrun_field_map_composition_test)

add_executable(shadowrun_gameplay_script_runtime_test
    tests/scripting/game_script_runtime_test.cpp)
target_include_directories(shadowrun_gameplay_script_runtime_test
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/srx_refactor")
target_link_libraries(shadowrun_gameplay_script_runtime_test
    PRIVATE shadowrun_gameplay_script_runtime)
target_compile_definitions(shadowrun_gameplay_script_runtime_test PRIVATE
    SHADOWRUN_GAMEPLAY_SCRIPT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/scripts"
    SHADOWRUN_GHIDRA_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    SHADOWRUN_GAMEPLAY_SCRIPT_FIXTURE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/tests/scripting/fixtures")
add_test(NAME shadowrun_gameplay_script_runtime_qa
         COMMAND shadowrun_gameplay_script_runtime_test)

add_executable(shadowrun_field_combat_meter_target_test
    tests/field/field_combat_meter_target_test.cpp)
target_include_directories(shadowrun_field_combat_meter_target_test
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/field"
        "${CMAKE_CURRENT_SOURCE_DIR}/../include")
set_target_properties(shadowrun_field_combat_meter_target_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
add_test(NAME shadowrun_ghidra_conversion_qt_field_combat_meter_target_qa
         COMMAND shadowrun_field_combat_meter_target_test)
set_tests_properties(
    shadowrun_ghidra_conversion_qt_field_combat_meter_target_qa
    PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")

find_program(SHADOWRUN_LUA_EXECUTABLE NAMES lua5.4 lua54 lua)
if(SHADOWRUN_LUA_EXECUTABLE)
    add_test(NAME shadowrun_gameplay_building_return_policy_qa
        COMMAND "${SHADOWRUN_LUA_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/run_lua_ctest.lua"
            "${CMAKE_SOURCE_DIR}/../.."
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/building_route_tests.lua")
    set_tests_properties(shadowrun_gameplay_building_return_policy_qa PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/../.."
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")
    add_test(NAME shadowrun_gameplay_world_links_return_sweep_qa
        COMMAND "${SHADOWRUN_LUA_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/run_lua_ctest.lua"
            "${CMAKE_SOURCE_DIR}/../.."
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/world_links_tests.lua")
    set_tests_properties(shadowrun_gameplay_world_links_return_sweep_qa PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/../.."
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")
    add_test(NAME shadowrun_gameplay_save_load_action_semantics_qa
        COMMAND "${SHADOWRUN_LUA_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/run_lua_ctest.lua"
            "${CMAKE_SOURCE_DIR}/../.."
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/save_load_action_semantics_tests.lua")
    set_tests_properties(shadowrun_gameplay_save_load_action_semantics_qa PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/../.."
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")
    add_test(NAME shadowrun_gameplay_actor_delay_formula_qa
        COMMAND "${SHADOWRUN_LUA_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/run_lua_ctest.lua"
            "${CMAKE_SOURCE_DIR}/../.."
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/delay_tests.lua")
    set_tests_properties(shadowrun_gameplay_actor_delay_formula_qa PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/../.."
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")
    add_test(NAME shadowrun_gameplay_entity_motion_qa
        COMMAND "${SHADOWRUN_LUA_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/run_lua_ctest.lua"
            "${CMAKE_SOURCE_DIR}/../.."
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/entity_motion_tests.lua")
    set_tests_properties(shadowrun_gameplay_entity_motion_qa PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/../..")
    add_test(NAME shadowrun_gameplay_actor_ai_rules_qa
        COMMAND "${SHADOWRUN_LUA_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/run_lua_ctest.lua"
            "${CMAKE_SOURCE_DIR}/../.."
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/ai_think_tests.lua")
    set_tests_properties(shadowrun_gameplay_actor_ai_rules_qa PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/../..")
    add_test(NAME shadowrun_gameplay_world_content_policy_qa
        COMMAND "${SHADOWRUN_LUA_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/run_lua_ctest.lua"
            "${CMAKE_SOURCE_DIR}/../.."
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/world_content_tests.lua")
    set_tests_properties(shadowrun_gameplay_world_content_policy_qa PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/../..")
    add_test(NAME shadowrun_gameplay_actor_animation_state_qa
        COMMAND "${SHADOWRUN_LUA_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/run_lua_ctest.lua"
            "${CMAKE_SOURCE_DIR}/../.."
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/animator_tests.lua")
    set_tests_properties(shadowrun_gameplay_actor_animation_state_qa PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/../..")
    add_test(NAME shadowrun_gameplay_spell_death_pose_qa
        COMMAND "${SHADOWRUN_LUA_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/run_lua_ctest.lua"
            "${CMAKE_SOURCE_DIR}/../.."
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/spell_death_tests.lua")
    set_tests_properties(shadowrun_gameplay_spell_death_pose_qa PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/../.."
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")
    add_test(NAME shadowrun_gameplay_party_down_rules_qa
        COMMAND "${SHADOWRUN_LUA_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/run_lua_ctest.lua"
            "${CMAKE_SOURCE_DIR}/../.."
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/party_down_tests.lua")
    set_tests_properties(shadowrun_gameplay_party_down_rules_qa PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/../..")
    add_test(NAME shadowrun_gameplay_combat_skill_policy_qa
        COMMAND "${SHADOWRUN_LUA_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/run_lua_ctest.lua"
            "${CMAKE_SOURCE_DIR}/../.."
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/combat_skill_policy_tests.lua")
    set_tests_properties(shadowrun_gameplay_combat_skill_policy_qa PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/../.."
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")
    add_test(NAME shadowrun_gameplay_unarmed_reaction_qa
        COMMAND "${SHADOWRUN_LUA_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/run_lua_ctest.lua"
            "${CMAKE_SOURCE_DIR}/../.."
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/unarmed_combat_tests.lua")
    set_tests_properties(shadowrun_gameplay_unarmed_reaction_qa PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/../.."
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")
    add_test(NAME shadowrun_gameplay_karma_upgrade_rules_qa
        COMMAND "${SHADOWRUN_LUA_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/run_lua_ctest.lua"
            "${CMAKE_SOURCE_DIR}/../.."
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/karma_tests.lua")
    set_tests_properties(shadowrun_gameplay_karma_upgrade_rules_qa PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/../.."
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")
    add_test(NAME shadowrun_gameplay_field_encounters_qa
        COMMAND "${SHADOWRUN_LUA_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/run_lua_ctest.lua"
            "${CMAKE_SOURCE_DIR}/../.."
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/field_encounters_tests.lua")
    set_tests_properties(shadowrun_gameplay_field_encounters_qa PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/../.."
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")
    add_test(NAME shadowrun_gameplay_field_random_events_qa
        COMMAND "${SHADOWRUN_LUA_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/run_lua_ctest.lua"
            "${CMAKE_SOURCE_DIR}/../.."
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/field_random_events_tests.lua")
    set_tests_properties(shadowrun_gameplay_field_random_events_qa PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/../.."
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")
    add_test(NAME shadowrun_gameplay_field_barrier_policy_qa
        COMMAND "${SHADOWRUN_LUA_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/run_lua_ctest.lua"
            "${CMAKE_SOURCE_DIR}/../.."
            "${CMAKE_SOURCE_DIR}/../gameplay/tests_lua/field_barrier_tests.lua")
    set_tests_properties(shadowrun_gameplay_field_barrier_policy_qa PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/../.."
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")
endif()

add_executable(shadowrun_vid_phone_script_test
    tests/scripting/vid_phone_script_test.cpp)
target_link_libraries(shadowrun_vid_phone_script_test
    PRIVATE shadowrun_gameplay_script_runtime)
target_compile_definitions(shadowrun_vid_phone_script_test PRIVATE
    SHADOWRUN_GAMEPLAY_SCRIPT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/scripts"
    SHADOWRUN_GHIDRA_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets")
add_test(NAME shadowrun_vid_phone_script_qa
         COMMAND shadowrun_vid_phone_script_test)

add_executable(shadowrun_vid_phone_json_graph_test
    tests/scripting/vid_phone_json_graph_test.cpp)
target_link_libraries(shadowrun_vid_phone_json_graph_test
    PRIVATE shadowrun_gameplay_script_runtime)
target_compile_definitions(shadowrun_vid_phone_json_graph_test PRIVATE
    SHADOWRUN_GAMEPLAY_SCRIPT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/scripts"
    SHADOWRUN_GHIDRA_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets")
add_test(NAME shadowrun_vid_phone_json_graph_qa
         COMMAND shadowrun_vid_phone_json_graph_test)

add_executable(shadowrun_vid_phone_service_conversion_test
    tests/field/vid_phone_service_conversion_test.cpp)
target_include_directories(shadowrun_vid_phone_service_conversion_test
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../include")
target_link_libraries(shadowrun_vid_phone_service_conversion_test
    PRIVATE shadowrun_ghidra_conversion_runtime)
add_test(NAME shadowrun_vid_phone_service_conversion_qa
         COMMAND shadowrun_vid_phone_service_conversion_test)

add_executable(shadowrun_matrix_field_state_save_test
    tests/persistence/matrix_field_state_save_test.cpp
    src/persistence/game_save_snapshot.cpp)
target_include_directories(shadowrun_matrix_field_state_save_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
set_target_properties(shadowrun_matrix_field_state_save_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_link_libraries(shadowrun_matrix_field_state_save_test
    PRIVATE shadowrun_ghidra_conversion_runtime Qt6::Core)
add_test(NAME shadowrun_matrix_field_state_save_qa
         COMMAND shadowrun_matrix_field_state_save_test)
set_tests_properties(shadowrun_matrix_field_state_save_qa PROPERTIES
    ENVIRONMENT "SRX_HEADLESS=1;QT_QPA_PLATFORM=offscreen")

add_executable(shadowrun_run_actor_defeat_test
    tests/scripting/run_actor_defeat_test.cpp)
target_include_directories(shadowrun_run_actor_defeat_test
    PRIVATE src/srx_refactor)
target_link_libraries(shadowrun_run_actor_defeat_test
    PRIVATE shadowrun_gameplay_script_runtime)
target_compile_definitions(shadowrun_run_actor_defeat_test PRIVATE
    SHADOWRUN_GAMEPLAY_SCRIPT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/scripts"
    SHADOWRUN_GHIDRA_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets")
add_test(NAME shadowrun_ghidra_run_actor_defeat
         COMMAND shadowrun_run_actor_defeat_test)

add_executable(shadowrun_gameplay_script_menu_route_test
    ../tests/gameplay_script_menu_route_conversion_test.cpp
    src/field/matrix_map_presenter.cpp)
set(SHADOWRUN_MATRIX_ATTACK_BEAM_TEST_ASSET_DIR
    "${CMAKE_CURRENT_BINARY_DIR}/matrix-attack-beam-test-assets")
set(SHADOWRUN_MATRIX_ATTACK_BEAM_TEST_ASSET_STAMP
    "${SHADOWRUN_MATRIX_ATTACK_BEAM_TEST_ASSET_DIR}/extracted.stamp")
add_custom_command(
    OUTPUT "${SHADOWRUN_MATRIX_ATTACK_BEAM_TEST_ASSET_STAMP}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${SHADOWRUN_MATRIX_ATTACK_BEAM_TEST_ASSET_DIR}"
    COMMAND "$<TARGET_FILE:shadowrun_graphics_extract>"
            "${SHADOWRUN_US_ROM}"
            "${SHADOWRUN_MATRIX_ATTACK_BEAM_TEST_ASSET_DIR}"
            --matrix-attack-beam-assets
    COMMAND "${CMAKE_COMMAND}" -E touch
            "${SHADOWRUN_MATRIX_ATTACK_BEAM_TEST_ASSET_STAMP}"
    DEPENDS shadowrun_graphics_extract "${SHADOWRUN_US_ROM}"
    COMMENT "Extracting ROM Matrix Attack beam frames for presenter QA"
    VERBATIM)
add_custom_target(shadowrun_matrix_attack_beam_test_assets
    DEPENDS "${SHADOWRUN_MATRIX_ATTACK_BEAM_TEST_ASSET_STAMP}")
target_include_directories(shadowrun_gameplay_script_menu_route_test
    PRIVATE
        ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS}
        "${CMAKE_CURRENT_SOURCE_DIR}/../include")
set_target_properties(shadowrun_gameplay_script_menu_route_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_link_libraries(shadowrun_gameplay_script_menu_route_test
    PRIVATE shadowrun_gameplay_script_runtime Qt6::Gui)
add_dependencies(shadowrun_gameplay_script_menu_route_test
    shadowrun_matrix_attack_beam_test_assets)
target_compile_definitions(shadowrun_gameplay_script_menu_route_test PRIVATE
    SHADOWRUN_GAMEPLAY_SCRIPT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/scripts"
    SHADOWRUN_MATRIX_MAP_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    SHADOWRUN_MATRIX_ATTACK_BEAM_ASSET_ROOT="${SHADOWRUN_MATRIX_ATTACK_BEAM_TEST_ASSET_DIR}/cyberspace/matrix"
    SHADOWRUN_MATRIX_MAP_ARTIFACT_DIR="${CMAKE_CURRENT_BINARY_DIR}/matrix-map-route-qa"
    SHADOWRUN_MATRIX_NODE_ACTION_ARTIFACT_DIR="${CMAKE_CURRENT_BINARY_DIR}/matrix-node-action-route-qa"
    SHADOWRUN_MATRIX_CYBER_INFO_ARTIFACT_DIR="${CMAKE_CURRENT_BINARY_DIR}/matrix-cyber-info-qa"
    SHADOWRUN_MATRIX_FLOW_REFERENCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../../research/docs/ghidra/visual-audits/references/matrix-flow"
    SHADOWRUN_MATRIX_MAP_QT_TEST=1)
add_test(NAME shadowrun_ghidra_gameplay_script_menu_route
         COMMAND shadowrun_gameplay_script_menu_route_test)
add_test(NAME shadowrun_matrix_node_menu_render
         COMMAND shadowrun_gameplay_script_menu_route_test
                 --matrix-node-menu-render)
# Exit 77 means every render check passed but the untracked longplay
# reference frame ("video analysis/...") is not present on this machine.
set_tests_properties(shadowrun_ghidra_gameplay_script_menu_route PROPERTIES
    SKIP_RETURN_CODE 77)

add_executable(shadowrun_ghidra_world_scene_entity_conversion_test
    ../tests/world/world_scene_entity_conversion_test.cpp)
target_link_libraries(shadowrun_ghidra_world_scene_entity_conversion_test
    PRIVATE shadowrun_ghidra_conversion_modules)
add_test(NAME shadowrun_ghidra_world_scene_entity_conversion
         COMMAND shadowrun_ghidra_world_scene_entity_conversion_test)

add_executable(shadowrun_world_content_tsv_loader_test
    tests/scripting/world_content_tsv_loader_test.cpp)
target_include_directories(shadowrun_world_content_tsv_loader_test
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../src/scripting")
target_link_libraries(shadowrun_world_content_tsv_loader_test
    PRIVATE shadowrun_gameplay_script_runtime)
target_compile_definitions(shadowrun_world_content_tsv_loader_test PRIVATE
    SHADOWRUN_GAMEPLAY_WORLD_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/world"
    SHADOWRUN_FIELD_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/field")
add_test(NAME shadowrun_world_content_tsv_loader_qa
         COMMAND shadowrun_world_content_tsv_loader_test)

if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # Qt's bundled WinMain shim is built against a different MinGW runtime
    # than this MSYS2 UCRT64 build. Select the GUI subsystem directly while
    # retaining the normal CRT main() startup entry point.
    target_link_options(shadowrun_ghidra_conversion_qt PRIVATE
        "-Wl,--subsystem,windows"
        "-Wl,-e,mainCRTStartup")
    target_link_options(shadowrun_ghidra_conversion_qt_qa PRIVATE
        "-Wl,--subsystem,windows"
        "-Wl,-e,mainCRTStartup")
endif()

function(add_shadowrun_qt_qa_case test_name)
    add_test(NAME "${test_name}"
        COMMAND shadowrun_ghidra_conversion_qt_qa ${ARGN})
    set_tests_properties("${test_name}" PROPERTIES
        # Headless rule: QA never shows a window or takes focus. Windows
        # builds deploy platforms/qoffscreen.dll beside the QA executable
        # (windeployqt block below); Linux/macOS use the Qt install's plugin.
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")
endfunction()

add_test(NAME shadowrun_walkthrough_seg1
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough seg1
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-seg1-gate")
add_test(NAME shadowrun_walkthrough_reach
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough seg1
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-seg1-reach"
        --reach)
set(_shadowrun_seg1_end_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg1_end.json")
add_test(NAME shadowrun_walkthrough_seg1_fixture_determinism
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough seg1
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-seg1-fixture-generation"
        --write-fixture
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-seg1-fixture-generation/seg1_end.generated.json"
        --compare-fixture "${_shadowrun_seg1_end_fixture}")
add_test(NAME shadowrun_walkthrough_seg1_fixture_restore
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough fixture_restore
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-seg1-fixture-restore"
        --from-fixture "${_shadowrun_seg1_end_fixture}")
set_tests_properties(shadowrun_walkthrough_seg1 shadowrun_walkthrough_reach
    shadowrun_walkthrough_seg1_fixture_determinism
    shadowrun_walkthrough_seg1_fixture_restore
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

set(_shadowrun_seg2_start_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg1_end.json")
set(_shadowrun_seg2_end_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg2_end.json")
add_test(NAME shadowrun_walkthrough_w3
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w3
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w3-gate"
        --from-fixture "${_shadowrun_seg2_start_fixture}")
add_test(NAME shadowrun_walkthrough_w3_fixture_determinism
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w3
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w3-fixture-generation"
        --from-fixture "${_shadowrun_seg2_start_fixture}"
        --write-fixture
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w3-fixture-generation/seg2_end.generated.json"
        --compare-fixture "${_shadowrun_seg2_end_fixture}")
add_test(NAME shadowrun_walkthrough_seg2_fixture_restore
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough fixture_restore
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-seg2-fixture-restore"
        --from-fixture "${_shadowrun_seg2_end_fixture}")
set_tests_properties(shadowrun_walkthrough_w3
    shadowrun_walkthrough_w3_fixture_determinism
    shadowrun_walkthrough_seg2_fixture_restore
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w3_scene11_exit
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w3_scene11_exit
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w3-scene11-exit"
        --initial-scene 3)
set_tests_properties(shadowrun_beat_w3_scene11_exit
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w1_stoker_bill
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w1_stoker_bill
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w1-stoker-bill")
set_tests_properties(shadowrun_beat_w1_stoker_bill
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

# Stoker's debt prompt without 250 nuyen (0x213FA -> 0x213E2 referral) and
# the port-only B-always-cancel option both return to the field; the runner
# then enters the Jump House with real input.
add_test(NAME shadowrun_beat_w1_stoker_debt_insufficient
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w1_stoker_debt_insufficient
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w1-stoker-debt-insufficient")
set_tests_properties(shadowrun_beat_w1_stoker_debt_insufficient
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w1_stoker_arrival
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w1_stoker_arrival
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w1-stoker-arrival")
set_tests_properties(shadowrun_beat_w1_stoker_arrival
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w1_puyallup_to_redmond_taxi
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w1_puyallup_to_redmond_taxi
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w1-puyallup-to-redmond-taxi"
        --initial-scene 1)
set_tests_properties(shadowrun_beat_w1_puyallup_to_redmond_taxi
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w1_redmond_to_puyallup_taxi
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w1_redmond_to_puyallup_taxi
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w1-redmond-to-puyallup-taxi"
        --initial-scene 1)
set_tests_properties(shadowrun_beat_w1_redmond_to_puyallup_taxi
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w1_tarislar_ask_shale
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w1_tarislar_ask_shale
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w1-tarislar-ask-shale"
        --initial-scene 1)
set_tests_properties(shadowrun_beat_w1_tarislar_ask_shale
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w1_boris_reveal_alias
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w1_boris_reveal_alias
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w1-boris-reveal-alias"
        --initial-scene 1)
set_tests_properties(shadowrun_beat_w1_boris_reveal_alias
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w3_salish_to_penumbra_taxi
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w3_salish_to_penumbra_taxi
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w3-salish-to-penumbra-taxi"
        --initial-scene 6)
set_tests_properties(shadowrun_beat_w3_salish_to_penumbra_taxi
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w3_redmond_to_salish_taxi
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w3_redmond_to_salish_taxi
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w3-redmond-to-salish-taxi"
        --initial-scene 1)
set_tests_properties(shadowrun_beat_w3_redmond_to_salish_taxi
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w3_owlfeather_first_contact
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w3_owlfeather_first_contact
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w3-owlfeather-first-contact"
        --initial-scene 6)
set_tests_properties(shadowrun_beat_w3_owlfeather_first_contact
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w3_owlfeather_asks_about_michael
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w3_owlfeather_asks_about_michael
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w3-owlfeather-asks-about-michael"
        --initial-scene 6)
set_tests_properties(shadowrun_beat_w3_owlfeather_asks_about_michael
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w3_owlfeather_aragorn_task_briefing
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w3_owlfeather_aragorn_task_briefing
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w3-owlfeather-aragorn-task-briefing"
        --initial-scene 6)
set_tests_properties(shadowrun_beat_w3_owlfeather_aragorn_task_briefing
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w3_owlfeather_return_service
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w3_owlfeather_return_service
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w3-owlfeather-return-service"
        --initial-scene 6)
set_tests_properties(shadowrun_beat_w3_owlfeather_return_service
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w3_aragorn_mitsuhama_contact
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w3_aragorn_mitsuhama_contact
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w3-aragorn-mitsuhama-contact"
        --initial-scene 3)
set_tests_properties(shadowrun_beat_w3_aragorn_mitsuhama_contact
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w3_big_rhino_entry
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w3_big_rhino_entry
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w3-big-rhino-entry"
        --initial-scene 3)
set_tests_properties(shadowrun_beat_w3_big_rhino_entry
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w3_mortimer_aragorn_question
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w3_mortimer_aragorn_question
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w3-mortimer-aragorn-question"
        --initial-scene 11)
set_tests_properties(shadowrun_beat_w3_mortimer_aragorn_question
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w3_penumbra_to_salish_taxi
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w3_penumbra_to_salish_taxi
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w3-penumbra-to-salish-taxi"
        --initial-scene 3)
set_tests_properties(shadowrun_beat_w3_penumbra_to_salish_taxi
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w3_mitsuhama_entry
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w3_mitsuhama_entry
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w3-mitsuhama-entry"
        --initial-scene 3)
set_tests_properties(shadowrun_beat_w3_mitsuhama_entry
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w3_mitsuhama_elevator
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w3_mitsuhama_elevator
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w3-mitsuhama-elevator"
        --initial-scene 30)
set_tests_properties(shadowrun_beat_w3_mitsuhama_elevator
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w3_mitsuhama_elevator_return
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w3_mitsuhama_elevator_return
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w3-mitsuhama-elevator-return"
        --initial-scene 34)
set_tests_properties(shadowrun_beat_w3_mitsuhama_elevator_return
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w3_mitsuhama_return_to_field
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w3_mitsuhama_return_to_field
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w3-mitsuhama-return-to-field"
        --initial-scene 3)
set_tests_properties(shadowrun_beat_w3_mitsuhama_return_to_field
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w4_salish_to_council_taxi
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w4_salish_to_council_taxi
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w4-salish-to-council-taxi"
        --initial-scene 6)
set_tests_properties(shadowrun_beat_w4_salish_to_council_taxi
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w4_spirit_eyes_first_contact
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w4_spirit_eyes_first_contact
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w4-spirit-eyes-first-contact"
        --initial-scene 4)
set_tests_properties(shadowrun_beat_w4_spirit_eyes_first_contact
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w4_spirit_eyes_horn_turn_in
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w4_spirit_eyes_horn_turn_in
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w4-spirit-eyes-horn-turn-in"
        --initial-scene 4)
set_tests_properties(shadowrun_beat_w4_spirit_eyes_horn_turn_in
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w4_spirit_eyes_pelt_turn_in
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w4_spirit_eyes_pelt_turn_in
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w4-spirit-eyes-pelt-turn-in"
        --initial-scene 4)
set_tests_properties(shadowrun_beat_w4_spirit_eyes_pelt_turn_in
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w4_serpent_scale
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w4_serpent_scale
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w4-serpent-scale"
        --initial-scene 47)
set_tests_properties(shadowrun_beat_w4_serpent_scale
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w6_red_buffalo_gift
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w6_red_buffalo_gift
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w6-red-buffalo-gift"
        --initial-scene 6)
set_tests_properties(shadowrun_beat_w6_red_buffalo_gift
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w5_scene7_exit
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w5_scene7_exit
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w5-scene7-exit"
        --initial-scene 7)
set_tests_properties(shadowrun_beat_w5_scene7_exit
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

# The production Salish b2 checkpoint is independently gated while the full
# W3 route continues to cover b3/b4 without narrowing its existing test.
set(_shadowrun_seg2_b2_end_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg2_b2_end.json")
add_test(NAME shadowrun_walkthrough_w3_b2
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w3_b2
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w3-b2-gate"
        --from-fixture "${_shadowrun_seg2_start_fixture}")
add_test(NAME shadowrun_walkthrough_w3_b2_fixture_determinism
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w3_b2
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w3-b2-fixture-generation"
        --from-fixture "${_shadowrun_seg2_start_fixture}"
        --write-fixture
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w3-b2-fixture-generation/seg2_b2_end.generated.json"
        --compare-fixture "${_shadowrun_seg2_b2_end_fixture}")
add_test(NAME shadowrun_walkthrough_seg2_b2_fixture_restore
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough fixture_restore
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-seg2-b2-fixture-restore"
        --from-fixture "${_shadowrun_seg2_b2_end_fixture}")
set_tests_properties(shadowrun_walkthrough_w3_b2
    shadowrun_walkthrough_w3_b2_fixture_determinism
    shadowrun_walkthrough_seg2_b2_fixture_restore
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

set(_shadowrun_seg2_b2_start_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg2_b2_end.json")
set(_shadowrun_seg3_b5_end_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg3_b5_end.json")
add_test(NAME shadowrun_walkthrough_w4
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w4
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w4-gate"
        --from-fixture "${_shadowrun_seg2_b2_start_fixture}")
add_test(NAME shadowrun_walkthrough_w4_fixture_determinism
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w4
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w4-fixture-generation"
        --from-fixture "${_shadowrun_seg2_b2_start_fixture}"
        --write-fixture
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w4-fixture-generation/seg3_b5_end.generated.json"
        --compare-fixture "${_shadowrun_seg3_b5_end_fixture}")
add_test(NAME shadowrun_walkthrough_seg3_fixture_restore
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough fixture_restore
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-seg3-fixture-restore"
        --from-fixture "${_shadowrun_seg3_b5_end_fixture}")
set_tests_properties(shadowrun_walkthrough_w4
    shadowrun_walkthrough_w4_fixture_determinism
    shadowrun_walkthrough_seg3_fixture_restore
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

# The old b7 fixture entered with test-seeded b6 flags. Recheck the b6 service
# from the legitimate b5 checkpoint; keep b7 gated until this physical route passes.
set(_shadowrun_seg3_b6_end_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg3_b6_end.json")
add_test(NAME shadowrun_walkthrough_w4_b6_open_gate
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w4_b6
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w4-b6-open-gate"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg3_b5_end.json")
add_test(NAME shadowrun_walkthrough_w4_b6_fixture_determinism
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w4_b6
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w4-b6-fixture-generation"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg3_b5_end.json"
        --write-fixture
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w4-b6-fixture-generation/seg3_b6_end.generated.json"
        --compare-fixture "${_shadowrun_seg3_b6_end_fixture}")
set_tests_properties(shadowrun_walkthrough_w4_b6_open_gate
    shadowrun_walkthrough_w4_b6_fixture_determinism
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

set(_shadowrun_seg3_b7_end_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg3_b7_end.json")
add_test(NAME shadowrun_walkthrough_w4_b7_open_gate
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w4_b7
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w4-b7-open-gate"
        --from-fixture "${_shadowrun_seg3_b6_end_fixture}")
add_test(NAME shadowrun_walkthrough_w4_b7_fixture_determinism
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w4_b7
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w4-b7-fixture-generation"
        --from-fixture "${_shadowrun_seg3_b6_end_fixture}"
        --write-fixture
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w4-b7-fixture-generation/seg3_b7_end.generated.json"
        --compare-fixture "${_shadowrun_seg3_b7_end_fixture}")
set_tests_properties(shadowrun_walkthrough_w4_b7_open_gate
    shadowrun_walkthrough_w4_b7_fixture_determinism
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

set(_shadowrun_seg4_downtown_arrival_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_downtown_arrival_end.json")
add_test(NAME shadowrun_walkthrough_w5_downtown_arrival
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b13
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b13-gate"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg2_b2_end.json")
add_test(NAME shadowrun_walkthrough_w5_downtown_arrival_fixture_determinism
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b13
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b13-fixture-generation"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg2_b2_end.json"
        --write-fixture
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b13-fixture-generation/seg4_downtown_arrival_end.generated.json"
        --compare-fixture "${_shadowrun_seg4_downtown_arrival_fixture}")
add_test(NAME shadowrun_walkthrough_seg4_downtown_arrival_fixture_restore
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough fixture_restore
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-seg4-b13-fixture-restore"
        --from-fixture "${_shadowrun_seg4_downtown_arrival_fixture}")
set_tests_properties(shadowrun_walkthrough_w5_downtown_arrival
    shadowrun_walkthrough_w5_downtown_arrival_fixture_determinism
    shadowrun_walkthrough_seg4_downtown_arrival_fixture_restore
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

set(_shadowrun_seg4_icarus_entry_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_icarus_entry_end.json")
add_test(NAME shadowrun_walkthrough_w5_b13_icarus_entry
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b13_icarus_entry
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b13-icarus-entry"
        --from-fixture "${_shadowrun_seg4_downtown_arrival_fixture}")
add_test(NAME shadowrun_beat_w5_icarus_entry
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b13_icarus_entry
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w5-icarus-entry"
        --initial-scene 0)
set_tests_properties(shadowrun_beat_w5_icarus_entry
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w5_caleb_b13
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w5_caleb_b13
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w5-caleb-b13"
        --initial-scene 12)
set_tests_properties(shadowrun_beat_w5_caleb_b13
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w5_fuchi_entry
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w5_fuchi_entry
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w5-fuchi-entry"
        --initial-scene 3)
set_tests_properties(shadowrun_beat_w5_fuchi_entry
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w5_fuchi_safe_reward
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w5_fuchi_safe_reward
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w5-fuchi-safe-reward"
        --initial-scene 3)
set_tests_properties(shadowrun_beat_w5_fuchi_safe_reward
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w5_b23_holopix
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w5_b23_holopix
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w5-b23-holopix"
        --initial-scene 0)
set_tests_properties(shadowrun_beat_w5_b23_holopix
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w5_b24_salish_taxi
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w5_b24_salish_taxi
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w5-b24-salish-taxi"
        --initial-scene 0)
set_tests_properties(shadowrun_beat_w5_b24_salish_taxi
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

add_test(NAME shadowrun_beat_w5_salish_to_downtown_taxi
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w5_salish_to_downtown_taxi
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w5-salish-to-downtown-taxi"
        --initial-scene 6)
set_tests_properties(shadowrun_beat_w5_salish_to_downtown_taxi
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_walkthrough_w5_b13_icarus_entry_fixture_determinism
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b13_icarus_entry
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b13-icarus-entry-fixture-generation"
        --from-fixture "${_shadowrun_seg4_downtown_arrival_fixture}"
        --write-fixture
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b13-icarus-entry-fixture-generation/seg4_icarus_entry_end.generated.json"
        --compare-fixture "${_shadowrun_seg4_icarus_entry_fixture}")
add_test(NAME shadowrun_walkthrough_seg4_icarus_entry_fixture_restore
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough fixture_restore
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-seg4-icarus-entry-fixture-restore"
        --from-fixture "${_shadowrun_seg4_icarus_entry_fixture}")
set_tests_properties(shadowrun_walkthrough_w5_b13_icarus_entry
    shadowrun_walkthrough_w5_b13_icarus_entry_fixture_determinism
    shadowrun_walkthrough_seg4_icarus_entry_fixture_restore
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

set(_shadowrun_seg4_b13_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b13_end.json")
add_test(NAME shadowrun_walkthrough_w5_b13_caleb
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b13_caleb
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b13-caleb"
        --from-fixture "${_shadowrun_seg4_icarus_entry_fixture}")
add_test(NAME shadowrun_walkthrough_w5_b13_caleb_fixture_determinism
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b13_caleb
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b13-caleb-fixture-generation"
        --from-fixture "${_shadowrun_seg4_icarus_entry_fixture}"
        --write-fixture
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b13-caleb-fixture-generation/seg4_b13_end.generated.json"
        --compare-fixture "${_shadowrun_seg4_b13_fixture}")
add_test(NAME shadowrun_walkthrough_seg4_b13_fixture_restore
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough fixture_restore
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-seg4-b13-fixture-restore"
        --from-fixture "${_shadowrun_seg4_b13_fixture}")
set_tests_properties(shadowrun_walkthrough_w5_b13_caleb
    shadowrun_walkthrough_w5_b13_caleb_fixture_determinism
    shadowrun_walkthrough_seg4_b13_fixture_restore
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

set(_shadowrun_seg4_b23_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b23_end.json")
add_test(NAME shadowrun_walkthrough_w5_b23
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b23
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b23-gate"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_downtown_arrival_end.json")
add_test(NAME shadowrun_walkthrough_w5_b23_fixture_determinism
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b23
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b23-fixture-generation"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_downtown_arrival_end.json"
        --write-fixture
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b23-fixture-generation/seg4_b23_end.generated.json"
        --compare-fixture "${_shadowrun_seg4_b23_fixture}")
add_test(NAME shadowrun_walkthrough_seg4_b23_fixture_restore
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough fixture_restore
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-seg4-b23-fixture-restore"
        --from-fixture "${_shadowrun_seg4_b23_fixture}")
set_tests_properties(shadowrun_walkthrough_w5_b23
    shadowrun_walkthrough_w5_b23_fixture_determinism
    shadowrun_walkthrough_seg4_b23_fixture_restore
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

set(_shadowrun_seg4_b24_salish_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b24_salish_end.json")
add_test(NAME shadowrun_walkthrough_w5_b24_salish_travel
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b24
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b24-salish"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b23_end.json")
add_test(NAME shadowrun_walkthrough_w5_b24_fixture_determinism
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b24
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b24-fixture-generation"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b23_end.json"
        --write-fixture
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b24-fixture-generation/seg4_b24_salish_end.generated.json"
        --compare-fixture "${_shadowrun_seg4_b24_salish_fixture}")
add_test(NAME shadowrun_walkthrough_seg4_b24_salish_fixture_restore
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough fixture_restore
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-seg4-b24-salish-fixture-restore"
        --from-fixture "${_shadowrun_seg4_b24_salish_fixture}")
set_tests_properties(shadowrun_walkthrough_w5_b24_salish_travel
    shadowrun_walkthrough_w5_b24_fixture_determinism
    shadowrun_walkthrough_seg4_b24_salish_fixture_restore
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

# This negative gate verifies the b24 prerequisite is absent on a real b23
# checkpoint. It is not acceptance of b25's Stark-found path.
set(_shadowrun_seg4_b25_gate_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b25_gate_end.json")
add_test(NAME shadowrun_walkthrough_w5_b25_prerequisite_gate
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b25_gate
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b25-prerequisite-gate"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b23_end.json")
add_test(NAME shadowrun_walkthrough_w5_b25_gate_fixture_determinism
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b25_gate
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b25-gate-fixture-generation"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b23_end.json"
        --write-fixture
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b25-gate-fixture-generation/seg4_b25_gate_end.generated.json"
        --compare-fixture "${_shadowrun_seg4_b25_gate_fixture}")
set_tests_properties(shadowrun_walkthrough_w5_b25_prerequisite_gate
    shadowrun_walkthrough_w5_b25_gate_fixture_determinism
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

set(_shadowrun_seg4_b25_cave_entry_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b25_cave_entry_end.json")
add_test(NAME shadowrun_walkthrough_w5_b25_cave_entry
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b25_cave_entry
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b25-cave-entry"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b24_salish_end.json")
add_test(NAME shadowrun_beat_w5_b25_cave_entry
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b25_cave_entry
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w5-b25-cave-entry"
        --initial-scene 6)
set_tests_properties(shadowrun_beat_w5_b25_cave_entry
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w5_cave_continuation
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w5_cave_continuation
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w5-cave-continuation"
        --initial-scene 45)
set_tests_properties(shadowrun_beat_w5_cave_continuation
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w5_cave_room7_to_scene7
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w5_cave_room7_to_scene7
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w5-cave-room7-to-scene7"
        --initial-scene 45)
set_tests_properties(shadowrun_beat_w5_cave_room7_to_scene7
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w5_b29_cyberheart_turn_in
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w5_b29_cyberheart_turn_in
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w5-b29-cyberheart-turn-in"
        --initial-scene 0)
set_tests_properties(shadowrun_beat_w5_b29_cyberheart_turn_in
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w6_sinsearach_first_audience
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w6_sinsearach_first_audience
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w6-sinsearach-first-audience"
        --initial-scene 9)
set_tests_properties(shadowrun_beat_w6_sinsearach_first_audience
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w6_ilene_contact
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w6_ilene_contact
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w6-ilene-contact"
        --initial-scene 20)
set_tests_properties(shadowrun_beat_w6_ilene_contact
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w6_gillian_gift_return
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w6_gillian_gift_return
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w6-gillian-gift-return"
        --initial-scene 9)
set_tests_properties(shadowrun_beat_w6_gillian_gift_return
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w6_gillian_initiation
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w6_gillian_initiation
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w6-gillian-initiation"
        --initial-scene 9)
set_tests_properties(shadowrun_beat_w6_gillian_initiation
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w6_gillian_frosty_referral
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w6_gillian_frosty_referral
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w6-gillian-frosty-referral"
        --initial-scene 9)
set_tests_properties(shadowrun_beat_w6_gillian_frosty_referral
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w7_tarislar_apartments_first_entry
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w7_tarislar_apartments_first_entry
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w7-tarislar-apartments-first-entry"
        --initial-scene 1)
set_tests_properties(shadowrun_beat_w7_tarislar_apartments_first_entry
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w7_renraku_map_overlay
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w7_renraku_map_overlay
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w7-renraku-map-overlay"
        --initial-scene 40)
set_tests_properties(shadowrun_beat_w7_renraku_map_overlay
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w7_tarislar_tomb_departure
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w7_tarislar_tomb_departure
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w7-tarislar-tomb-departure"
        --initial-scene 1)
set_tests_properties(shadowrun_beat_w7_tarislar_tomb_departure
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w7_tarislar_paired_map_briefing
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w7_tarislar_paired_map_briefing
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w7-tarislar-paired-map-briefing"
        --initial-scene 1)
set_tests_properties(shadowrun_beat_w7_tarislar_paired_map_briefing
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w7_tarislar_post_ito_briefing
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w7_tarislar_post_ito_briefing
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w7-tarislar-post-ito-briefing"
        --initial-scene 1)
set_tests_properties(shadowrun_beat_w7_tarislar_post_ito_briefing
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w7_tarislar_renraku_map_briefing
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w7_tarislar_renraku_map_briefing
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w7-tarislar-renraku-map-briefing"
        --initial-scene 1)
set_tests_properties(shadowrun_beat_w7_tarislar_renraku_map_briefing
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w7_b16_ito_producer
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w7_b16_ito_producer
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w7-b16-ito-producer"
        --initial-scene 0)
set_tests_properties(shadowrun_beat_w7_b16_ito_producer
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w7_b16_ito_live_fight_expected_fail_WALK_010
    COMMAND ${CMAKE_COMMAND}
        "-DTEST_EXECUTABLE=$<TARGET_FILE:shadowrun_ghidra_conversion_qt_qa>"
        "-DASSET_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        "-DSEGMENT=beat_w7_b16_ito_live_fight"
        "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/beat-w7-b16-ito-live-fight"
        "-DINITIAL_SCENE=0"
        "-DBUG_ID=WALK-010"
        "-DEXPECTED_FAILURE_PATTERN=Ito live pad combat did not dispatch the callback after two windows.*transitions=2.*completed=2.*shots=36.*hits=21"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/qa/expect_walkthrough_failure.cmake")
set_tests_properties(shadowrun_beat_w7_b16_ito_live_fight_expected_fail_WALK_010
    PROPERTIES LABELS "walkthrough;expected-failure" TIMEOUT 360
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w8_tomb_antechamber_entry
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w8_tomb_antechamber_entry
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w8-tomb-antechamber-entry"
        --initial-scene 54)
set_tests_properties(shadowrun_beat_w8_tomb_antechamber_entry
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w8_tomb_live_outro_expected_fail_WALK_015
    COMMAND ${CMAKE_COMMAND}
        "-DTEST_EXECUTABLE=$<TARGET_FILE:shadowrun_ghidra_conversion_qt_qa>"
        "-DASSET_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        "-DSEGMENT=beat_w8_tomb_live_outro"
        "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/beat-w8-tomb-live-outro"
        "-DINITIAL_SCENE=54"
        "-DBUG_ID=WALK-015"
        "-DEXPECTED_FAILURE_PATTERN=live Scene-55 outro did not open the warning"
        "-DEXPECTED_AFTER_SCENE=55"
        "-DEXPECTED_AFTER_STORY=0"
        "-DEXPECTED_STEP_ID=advance_live_scene_55_outro_to_warning_boundary"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/qa/expect_walkthrough_failure.cmake")
set_tests_properties(shadowrun_beat_w8_tomb_live_outro_expected_fail_WALK_015
    PROPERTIES LABELS "walkthrough;expected-failure" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_beat_w5_b25_stark_admission
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough beat_w5_b25_stark_admission
        "${CMAKE_CURRENT_BINARY_DIR}/beat-w5-b25-stark-admission"
        --initial-scene 0)
set_tests_properties(shadowrun_beat_w5_b25_stark_admission
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
add_test(NAME shadowrun_walkthrough_w5_b25_cave_entry_fixture_determinism
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b25_cave_entry
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b25-cave-entry-fixture-generation"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b24_salish_end.json"
        --write-fixture
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b25-cave-entry-fixture-generation/seg4_b25_cave_entry_end.generated.json"
        --compare-fixture "${_shadowrun_seg4_b25_cave_entry_fixture}")
add_test(NAME shadowrun_walkthrough_seg4_b25_cave_entry_fixture_restore
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough fixture_restore
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-seg4-b25-cave-entry-fixture-restore"
        --from-fixture "${_shadowrun_seg4_b25_cave_entry_fixture}")
set_tests_properties(shadowrun_walkthrough_w5_b25_cave_entry
    shadowrun_walkthrough_w5_b25_cave_entry_fixture_determinism
    shadowrun_walkthrough_seg4_b25_cave_entry_fixture_restore
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

# b25 is gated until the live Scene-7 b24 exit produces seg4_b24_end. The old
# route seeded MEDICINE_LODGE_TURNED_AWAY, so its acceptance test is invalid.
set(_shadowrun_w5_b25_live_ready FALSE)
if(_shadowrun_w5_b25_live_ready)
set(_shadowrun_seg4_b25_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b25_end.json")

set(_shadowrun_seg4_b29_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b29_end.json")
add_test(NAME shadowrun_walkthrough_w5_b29
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b29
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b29-gate"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b25_end.json")
add_test(NAME shadowrun_walkthrough_w5_b29_fixture_determinism
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b29
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b29-fixture-generation"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b25_end.json"
        --write-fixture
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b29-fixture-generation/seg4_b29_end.generated.json"
        --compare-fixture "${_shadowrun_seg4_b29_fixture}")
add_test(NAME shadowrun_walkthrough_seg4_b29_fixture_restore
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough fixture_restore
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-seg4-b29-fixture-restore"
        --from-fixture "${_shadowrun_seg4_b29_fixture}")
set_tests_properties(shadowrun_walkthrough_w5_b29
    shadowrun_walkthrough_w5_b29_fixture_determinism
    shadowrun_walkthrough_seg4_b29_fixture_restore
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

set(_shadowrun_seg4_b14_entry_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b14_entry_end.json")
add_test(NAME shadowrun_walkthrough_w5_b14_entry
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b14_entry
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b14-entry-gate"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b29_end.json")
add_test(NAME shadowrun_walkthrough_w5_b14_entry_fixture_determinism
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w5_b14_entry
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b14-entry-fixture-generation"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b29_end.json"
        --write-fixture
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w5-b14-entry-fixture-generation/seg4_b14_entry_end.generated.json"
        --compare-fixture "${_shadowrun_seg4_b14_entry_fixture}")
set_tests_properties(shadowrun_walkthrough_w5_b14_entry
    shadowrun_walkthrough_w5_b14_entry_fixture_determinism
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

set(_shadowrun_seg5_b17_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg5_b17_end.json")
add_test(NAME shadowrun_walkthrough_w6_b17
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w6_b17
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w6-b17-gate"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b29_end.json")
add_test(NAME shadowrun_walkthrough_w6_b17_fixture_determinism
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w6_b17
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w6-b17-fixture-generation"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b29_end.json"
        --write-fixture
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w6-b17-fixture-generation/seg5_b17_end.generated.json"
        --compare-fixture "${_shadowrun_seg5_b17_fixture}")
set_tests_properties(shadowrun_walkthrough_w6_b17
    shadowrun_walkthrough_w6_b17_fixture_determinism
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

set(_shadowrun_seg5_b19_fixture
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg5_b19_end.json")
add_test(NAME shadowrun_walkthrough_w6_b19
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w6_b19
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w6-b19"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b29_end.json")
add_test(NAME shadowrun_walkthrough_w6_b19_fixture_determinism
    COMMAND shadowrun_ghidra_conversion_qt_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --walkthrough w6_b19
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w6-b19-fixture-generation"
        --from-fixture "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/walkthrough/seg4_b29_end.json"
        --write-fixture
        "${CMAKE_CURRENT_BINARY_DIR}/walkthrough-w6-b19-fixture-generation/seg5_b19_end.generated.json"
        --compare-fixture "${_shadowrun_seg5_b19_fixture}")
set_tests_properties(shadowrun_walkthrough_w6_b19
    shadowrun_walkthrough_w6_b19_fixture_determinism
    PROPERTIES LABELS "walkthrough" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")
endif()

# W6 b20 remains unretrofitted under the strict route rules; no CTests are
# registered until its real predecessors and mode/effect transitions exist.


# Scene 21's ROM rectangles exercise the real field-tick alarm bridge [C].
# The test writes an actual.bmp checkpoint as a headless QA artifact [H].
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_alarm_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-alarm-qa "${CMAKE_CURRENT_BINARY_DIR}/field-alarm-qa")

# One end-to-end startup/field QA walk. The executable writes its visual
# checkpoints outside the asset tree so this remains a verification artifact,
# not a runtime resource or another generated asset pile.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_startup_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --startup-qa "${CMAKE_CURRENT_BINARY_DIR}/startup-qa")

# Source no-input timeout returns to the ordinary boot/title cycle instead of
# remaining on the fully faded black title frame.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_title_idle_restart_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --title-idle-restart-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/title-idle-restart-qa")

# Launch from the runtime build directory without --assets. The installed
# executable must locate the checked-in named assets from its own path rather
# than depending on the shell's working directory.
# Discovery walks up from the executable's directory for assets/resources.tsv,
# so it can only succeed when the build tree sits inside the source checkout.
# An out-of-tree build dir (e.g. /tmp/build) skips the case instead of failing.
get_filename_component(_shadowrun_assets_root
    "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
file(RELATIVE_PATH _shadowrun_binary_from_assets_root
    "${_shadowrun_assets_root}" "${CMAKE_BINARY_DIR}")
if(_shadowrun_binary_from_assets_root MATCHES "^\\.\\.")
    message(STATUS
        "asset_autodiscovery_qa skipped: build dir is outside ${_shadowrun_assets_root}")
else()
    add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_asset_autodiscovery_qa
                     --startup-dump start_options 0 0
                     "${CMAKE_CURRENT_BINARY_DIR}/asset-autodiscovery-start-options.bmp")
    set_tests_properties(shadowrun_ghidra_conversion_qt_asset_autodiscovery_qa
        PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
endif()

# The six airport rotor descriptors advance every six source frames. Capture
# all six whole screens plus the 36-frame repeat and check the animated strip
# against the horizontally translated, otherwise stable aircraft body.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_opening_rotor_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --opening-rotor-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/opening-rotor-qa")

# The separate Plane-A tail fan cycles three palette overlays every eight
# source VBlanks. Check the rendered pixels and the 24-frame repeat.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_opening_tail_rotor_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --opening-tail-rotor-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/opening-tail-rotor-qa")

# The landing path uses the ROM-selected movement art until the computed Y
# enters its narrow special-image window. Save whole-screen frames at every
# landing event and across entry/exit from that window; the landed sprite's
# top-rotor pixels also follow the shared 0x5B08E palette cycle.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_opening_landing_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --opening-landing-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/opening-landing-qa")

# The source Start edge is sampled and latched during the opening sequence,
# then returns through the New Game field setup without running A/B as skips.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_opening_start_skip_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --opening-start-skip-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/opening-start-skip-qa"
                 60 schedule)

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_opening_start_skip_middle_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --opening-start-skip-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/opening-start-skip-middle-qa"
                 900 stage2_first_loop)

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_opening_start_skip_late_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --opening-start-skip-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/opening-start-skip-late-qa"
                 1600 orchestrator_loop)

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_opening_start_skip_chopper_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --opening-start-skip-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/opening-start-skip-chopper-qa"
                 2400 stage_loop)

# During 0x59D7C the wilderness body layers pan with FFDD08/FFDD0A while the
# Indian's head SAT advances with DD46/DD48. Verify their relative placement
# and capture complete start/midpoint/settled screens from the Gator Shaman
# route.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_opening_wilderness_pan_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --opening-wilderness-pan-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/opening-wilderness-pan-qa")

# ROM 0x5A2D0 replaces all fifteen colors on palette line 1 with white, then
# 0x5A328 steps them once every nine frames. The head SAT and right actor plate
# share this palette while the six timed body/smoke frames continue separately.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_opening_ambush_flash_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --opening-ambush-flash-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/opening-ambush-flash-qa")

# The orc's four source map patches, delayed white hit palette, nine-update
# fade, timed body records, and center clear must stay aligned with 0x5A0B2.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_opening_orc_timeline_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --opening-orc-timeline-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/opening-orc-timeline-qa")

add_executable(shadowrun_ghidra_conversion_qt_title_intro_motion_test
    ../tests/title_intro/title_intro_motion_conversion_test.cpp)
target_link_libraries(shadowrun_ghidra_conversion_qt_title_intro_motion_test
    PRIVATE shadowrun_ghidra_conversion_modules)
add_test(NAME shadowrun_ghidra_conversion_qt_title_intro_motion_qa
         COMMAND shadowrun_ghidra_conversion_qt_title_intro_motion_test)

# The six 0x5A080 updates replace the left wilderness region. At 0x59F8E's
# terminal event, ROM fills that region with the blank tile before drawing the
# death pose. Verify the full-screen lifetime and the cockpit handoff.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_opening_death_layer_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --opening-death-layer-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/opening-death-layer-qa")

# The ROM marks the fixed trivid-left and timed SAT lists high priority
# (0xC000/0xE000) while the moving trivid-right list is low priority (0x6000).
# Whole-screen QA checks these layers across the full 0x115-frame scene loop.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_opening_trivid_layer_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --opening-trivid-layer-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/opening-trivid-layer-qa")

# The Qt preset excludes the broader conversion-test glob, so retain this
# source-contract test here alongside the end-to-end image/cadence QA.
add_executable(shadowrun_ghidra_conversion_qt_title_intro_late_test
    ../tests/title_intro/title_intro_late_conversion_test.cpp)
target_link_libraries(shadowrun_ghidra_conversion_qt_title_intro_late_test
    PRIVATE shadowrun_ghidra_conversion_runtime)
add_test(NAME shadowrun_ghidra_conversion_qt_title_intro_late_qa
         COMMAND shadowrun_ghidra_conversion_qt_title_intro_late_test)

add_executable(shadowrun_ghidra_conversion_qt_title_intro_overlay_test
    ../tests/title_intro/title_intro_overlay_conversion_test.cpp)
target_link_libraries(shadowrun_ghidra_conversion_qt_title_intro_overlay_test
    PRIVATE shadowrun_ghidra_conversion_modules)
add_test(NAME shadowrun_ghidra_conversion_qt_title_intro_overlay_qa
         COMMAND shadowrun_ghidra_conversion_qt_title_intro_overlay_test)

# Keep the pre-title and first title-roll boundaries separate from the longer
# startup walk: the ROM fades SEGA to black, fades FASA in, holds for 0x79
# VBlanks, fades back out, then holds title on black for 0x5A updates before
# revealing the first Shadowrun logo column.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_boot_fasa_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --boot-fasa-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/boot-fasa-qa")

# Capture the ROM-timed Sega lightning phases as composed Qt frames, including
# the palette colors and the strobe handoff that clears the effect.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_sega_shock_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --sega-shock-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/sega-shock-qa")

# Compare the Lua-driven SEGA reveal against independent GPGX screenshots,
# paired with the 30-fps longplay checkpoints documented in the visual audit.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_sega_logo_reveal_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --sega-logo-reveal-qa
                 "${CMAKE_CURRENT_SOURCE_DIR}/../../../research/docs/ghidra/visual-audits/references/boot-sega-logo"
                 "${CMAKE_CURRENT_BINARY_DIR}/sega-logo-reveal-qa")

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_action_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-action-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-action-qa")

# Empty magazines reload, code-zero unarmed strikes, and class-specific
# throwable inputs run through live FieldSceneRuntime inputs. These dumps are
# internal route evidence, not an independent Genesis visual reference.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_player_action_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-player-action-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-player-action-qa")

# Field input is held across multiple ROM-timed updates so direction slew,
# collision-accepted motion, walk-frame cadence, release-to-idle, and the
# replacement actor draw all have visible checkpoints in this scene.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_movement_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-movement-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-movement-qa")

# Scene 17's event-30 contact is an ungated, one-page old-man passage. Keep
# its physical approach and same-map dismissal separate from the larger
# movement census so this field interaction has a focused route test.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_scene17_unidentified_contact_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-scene17-unidentified-contact-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-scene17-unidentified-contact-qa")

# The restaurant's Scene-10 northwest threshold uses the same ROM default
# dialogue profile, but has its own collision record and source map.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_scene10_northwest_contact_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-scene10-northwest-contact-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-scene10-northwest-contact-qa")

# Scene 10's authored default actor is the confirmed generic +0x9E bit-4
# contact. Verify the typed Lua descriptor delays its ROM-selected text until
# the measured first-visible update and decrements the shared 60-frame lock.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_scene10_generic_contact_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-scene10-generic-contact-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-scene10-generic-contact-qa")

# Exercise the same source bit-4 contact after ordinary movement from a
# documented seeded host point; this guards live input-to-dialogue routing in
# addition to the focused first-visible timing fixture above.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_scene10_generic_contact_input_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-scene10-generic-contact-input-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-scene10-generic-contact-input-qa")

# The bulk ROM importer supplies generic dialogue routes for Ricky and the
# hireable runner Marrs. Verify both first-visible updates and save the
# resulting dialogue frame per scene.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_bulk_generic_contacts_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-bulk-generic-contacts-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-bulk-generic-contacts-qa")

# Verify the physical Crime Mall route and the post-load ILENE_MET actor gate.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_crime_mall_ilene_gate_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-crime-mall-ilene-gate-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-crime-mall-ilene-gate-qa")

# Reuse the same route probe for Riannon's event-3 entrance to shared Scene 13.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_riannons_magic_shop_entry_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-riannons-magic-shop-entry-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-riannons-magic-shop-entry-qa")

# The clinic's event-6 doorway is another source-routed entrance to Scene 13.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_dr_bobs_clinic_entry_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-dr-bobs-clinic-entry-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-dr-bobs-clinic-entry-qa")

# Every accepted collision is policy-routed through field_events.lua; the
# native event system records the typed result and still supports scoped
# scene-entry and actor-within-scope rules.
add_executable(shadowrun_ghidra_conversion_qt_field_map_event_system_test
    ../tests/field/field_map_event_system_conversion_test.cpp)
target_link_libraries(
    shadowrun_ghidra_conversion_qt_field_map_event_system_test
    PRIVATE shadowrun_ghidra_conversion_modules)
add_test(NAME shadowrun_ghidra_conversion_qt_field_map_event_system_qa
         COMMAND shadowrun_ghidra_conversion_qt_field_map_event_system_test)

# A projected interaction starts a source 0x10 countdown. 0x16396 fades on
# even counts and publishes FFDF3E only after the signed counter falls below
# zero; keep several full-frame captures so timer and screen clearing stay in
# sync.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_transition_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-transition-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-transition-qa")

# Walk into every ROM event-16 map edge using controller input, then require
# the field runtime to select the ROM scene variant for that exit.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_edge_exit_scene0_west_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-edge-exit-qa scene0_west
                 "${CMAKE_CURRENT_BINARY_DIR}/field-edge-exit-qa/scene0-west")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_edge_exit_scene0_east_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-edge-exit-qa scene0_east
                 "${CMAKE_CURRENT_BINARY_DIR}/field-edge-exit-qa/scene0-east")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_edge_exit_scene3_east_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-edge-exit-qa scene3_east
                 "${CMAKE_CURRENT_BINARY_DIR}/field-edge-exit-qa/scene3-east")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_edge_exit_scene5_west_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-edge-exit-qa scene5_west
                 "${CMAKE_CURRENT_BINARY_DIR}/field-edge-exit-qa/scene5-west")

# Exercise both ROM event-16 transitions in one live controller route so the
# destination collision map is active before the runner walks back to Scene 5.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_edge_exit_scene5_downtown_roundtrip_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-edge-exit-qa scene5_downtown_roundtrip
                 "${CMAKE_CURRENT_BINARY_DIR}/field-edge-exit-qa/scene5-downtown-roundtrip")

# The active field event byte selects a named resource scene, samples its ROM
# bound into a typed floor index, and carries that state through the existing
# Security Terminal result prompt. Captures also verify full-scene replacement
# and clearing the modal before returning to the field.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_terrain_mark_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-terrain-mark-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-terrain-mark-qa")
# World-effect FF2700/FF4700 writes repaint the changed 32x32 cell from a
# donor cell with the same word pair (same rule as the terrain mark).
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_world_effect_repaint_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-world-effect-repaint-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-world-effect-repaint-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_vdp_mirror_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-vdp-mirror-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-vdp-mirror-qa")
set_tests_properties(shadowrun_ghidra_conversion_qt_field_vdp_mirror_qa
    PROPERTIES ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;SRX_VDP_MODEL=0")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_vdp_compose_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-vdp-compose-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-vdp-compose-qa")
set_tests_properties(shadowrun_ghidra_conversion_qt_field_vdp_compose_qa
    PROPERTIES ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;SRX_VDP_MODEL=0")
# Field audio rules: scene-init music (profile +0x40 via audio.lua), the
# Start-menu op-0x20 duck and its restore, music on a scene change.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_audio_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-audio-qa)
# New-game starter handgun profiles exercise 0x55640 during spawn service.
# Seed 0xDF65 yields distinct source counts for the Samurai, Decker, and
# Gator Shaman presets after their different Firearms and command pools.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_pistol_attack_seed_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-archetype samurai
                 --field-pistol-attack-seed-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-pistol-attack-seed-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_pistol_attack_seed_decker_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-archetype decker
                 --field-pistol-attack-seed-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-pistol-attack-seed-decker-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_pistol_attack_seed_gator_shaman_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-archetype gator_shaman
                 --field-pistol-attack-seed-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-pistol-attack-seed-gator-shaman-qa")

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_world_activity_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-world-activity-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-world-activity-qa")

# Party wipe runs the 0xC64C failure modal before the wake passage, then follows
# the 0x136DE scene route to the ROM's DocWagon or Little Chiba arrival record [C].
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_party_wipe_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-party-wipe-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-party-wipe-qa")

# Seed the traced 0x2CE0 inputs, then exercise the normal Qt coordinator,
# Scene-47 preparation, ROM spawn override, and Lua-selected actor list.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_mode_13_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-mode-13-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-mode-13-entry-qa")

# Resolve Scene 2's ROM sum-3 actor sequence through Lua and pass its ordered
# templates through source edge placement, Lua actor initialization, and the
# live field renderer. The selector rolls are injected so this QA isolates the
# spawn path; it does not claim to cover the random chance/frame gate.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_random_encounter_spawn_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-random-encounter-spawn-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-random-encounter-spawn-qa")

# Kill both members of Scene 2's ROM two-Weenr encounter with live aimed
# fire and hold for 600 field updates. ROM 0xA93E/0xAB02 marks each finished
# C0B2 corpse DEAD and 0xA91C keeps it an active, drawn record on its final
# frame; only spell-death (0xA9A6) and Wendigo (0xA9DE) lists reach 0x1E514.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_corpse_persistence_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-corpse-persistence-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-corpse-persistence-qa")

# Physically enter every known Downtown, Puyallup, and Penumbra abandoned-
# building collision record, let scene 52 reach a natural 0x1E166 clock
# opportunity, and capture deterministic actor dispatch in scenes 50-53.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_abandoned_building_encounter_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --abandoned-building-encounter-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/abandoned-building-encounter-qa")

# Scene 26's selector pair 0+0 opens the Hidden Camera prompt; continue
# through its Quickness check, failed-check alarm, and result-page capture.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_hidden_camera_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-hidden-camera-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-hidden-camera-qa")

# Scene 20's bounded selector pair 2+2 resolves the ROM security-guard event
# at 0x20FEC and verifies the weighted outcome reaches its Lua dialogue task.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_security_guard_weighted_event_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-security-guard-weighted-event-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-security-guard-weighted-event-qa")

# Scene 3's sum-1 selector opens the distinct Company Man confrontation at
# 0x20F5A. Check its Lua-owned prompt, source labels, and frame dump.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_company_man_confrontation_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-company-man-confrontation-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-company-man-confrontation-qa")

# Scene 3's sum-4 selector opens the shared Lone Star patrol prompt at 0x20F12.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_lone_star_patrol_stop_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-lone-star-patrol-stop-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-lone-star-patrol-stop-qa")

# Exercise the other two shared Run result bands in fresh field runtimes so
# their actor lists and no-actor escape path cannot inherit prior sequences.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_lone_star_patrol_run_partial_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-lone-star-patrol-run-partial-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-lone-star-patrol-run-partial-qa")
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_lone_star_patrol_run_escape_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-lone-star-patrol-run-escape-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-lone-star-patrol-run-escape-qa")

# Scene 26's sum-1 selector opens the Company Man event. Confirm the Insult
# reply displays the resource-variant clue and returns through the saved scene.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_company_man_toothpick_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-company-man-toothpick-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-company-man-toothpick-qa")

# Exercise the Watcher refusal through the source sum-8 encounter, B response,
# terminal text, and the common same-map field return.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_phantasmal_watcher_refusal_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-phantasmal-watcher-refusal-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-phantasmal-watcher-refusal-qa")

# Exercise the accepted Watcher action's two combat lists and its no-combat
# reward result through ordinary A input and the same-map return.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_phantasmal_watcher_accept_zero_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-phantasmal-watcher-accept-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-phantasmal-watcher-accept-zero-qa"
    0)
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_phantasmal_watcher_accept_one_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-phantasmal-watcher-accept-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-phantasmal-watcher-accept-one-qa"
    1)
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_phantasmal_watcher_accept_reward_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-phantasmal-watcher-accept-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-phantasmal-watcher-accept-reward-qa"
    2)
set_tests_properties(
    shadowrun_ghidra_conversion_qt_field_phantasmal_watcher_accept_zero_qa
    shadowrun_ghidra_conversion_qt_field_phantasmal_watcher_accept_one_qa
    shadowrun_ghidra_conversion_qt_field_phantasmal_watcher_accept_reward_qa
    PROPERTIES LABELS "field;hill" TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

# Run each mutually exclusive faction list in a fresh runtime so the first
# encounter's active actors do not consume slots in the second source branch.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_faction_mafia_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-hidden-camera-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-faction-mafia-qa"
                 --field-faction-route mafia_eye_fivers)
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_faction_halloweeners_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-hidden-camera-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-faction-halloweeners-qa"
                 --field-faction-route halloweeners)

# The ROM enables this handler in Scenes 1 and 3 as well as Scene 0. These
# cases use each scene's weighted-selector ticket and retain separate
# runtimes for the mutually exclusive faction lists.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_faction_scene1_mafia_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-hidden-camera-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-faction-scene1-mafia-qa"
                 --field-faction-route mafia_eye_fivers
                 --field-faction-scene 1)
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_faction_scene1_halloweeners_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-hidden-camera-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-faction-scene1-halloweeners-qa"
                 --field-faction-route halloweeners
                 --field-faction-scene 1)
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_faction_scene3_mafia_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-hidden-camera-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-faction-scene3-mafia-qa"
                 --field-faction-route mafia_eye_fivers
                 --field-faction-scene 3)
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_faction_scene3_halloweeners_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-hidden-camera-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-faction-scene3-halloweeners-qa"
                 --field-faction-route halloweeners
                 --field-faction-scene 3)

# Resolve Scene 2's source sum-8 Weenr row, allow its Lua AI to approach the
# runner, and observe the connected 0x1514E spawn, ammo, sound, and 0xB39A/C042
# presentation in full-screen captures.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_npc_item_action_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-npc-item-action-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-npc-item-action-qa")

# Exercise the matched default-list corp-guard template through the shared
# item spawn, ammo, audio, C042 pose, and full-screen renderer paths.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_default_guard_item_action_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-default-guard-item-action-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-default-guard-item-action-qa")

# Force Scene 0's ROM sum-0 encounter list, place its source Hell Hound inside
# the close-target band, and review the complete screen through phase 4 release.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_hound_close_effect_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-hound-close-effect-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-hound-close-effect-qa")

# Render all four ROM spell-effect phase sets over Scene 1's loaded map, HUD,
# runner, and ROM-selected Lone Star mage. Lua timing and target effect ownership
# are asserted separately by shadowrun_gameplay_script_runtime_qa.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_spell_effect_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-spell-effect-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-spell-effect-qa")

# Follow the live Gator Shaman Mana Zap input through B target selection,
# delayed impact, E0 spell death, and retirement of Scene 20's static slot-5 guard.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_player_spell_static_guard_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-player-spell-static-guard-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-player-spell-static-guard-qa"
                 --field-archetype gator)

# Cast both source Barrier action codes with the normal Lua player-action path,
# then verify the five-cell collision overlay, recast, expiry, and scene reset.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_barrier_collision_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-barrier-collision-qa)

# Draw the 0x4ADC barrier sprite: four-frame loop, two of five segments per
# frame rotating with the lifetime; writes an eight-frame contact sheet.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_barrier_sprite_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-barrier-sprite-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-barrier-sprite-qa")

# Start one cell south of the ROM's Jump House trigger, walk into record 85
# using normal movement, dismiss its Lua-owned entry narration with A, verify
# the retained scene-13 route, then walk south into its null-table event-0
# transition and confirm the source-selected scene-0 destination.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_building_exit_timing_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-building-exit-timing-qa
    "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/map_coverage/rows.tsv"
    "${CMAKE_CURRENT_BINARY_DIR}/building-exit-timing-qa.tsv")

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_jump_house_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-jump-house-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-jump-house-entry-qa")

# Run Boris' Scene-2/event-6 indexed service through the production Lua task
# bridge, purchase the Visa and exact-balance rating-2 passkey, and verify the
# flags and runner inventory survive save restore.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_building_service_exit_sweep_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-building-service-exit-sweep-qa)

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_boris_greenhouse_dialogue_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-boris-greenhouse-dialogue-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-boris-greenhouse-dialogue-qa")

# Reach command 0x2E from a paid-story repeat visit. These independent field
# starts verify the ROM's slot-before-wallet rejection order and both failure
# messages, with a clean return to Scene 2.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_boris_greenhouse_passkey_full_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-boris-greenhouse-passkey-full-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-boris-greenhouse-passkey-full-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_boris_greenhouse_passkey_funds_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-boris-greenhouse-passkey-funds-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-boris-greenhouse-passkey-funds-qa")

# Follow Boris's firearms menu to command 0x2F, buy the Mach 22 into a known
# free runner slot, and verify the wallet, cleared phase byte, and save restore.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_boris_greenhouse_mach22_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-boris-greenhouse-mach22-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-boris-greenhouse-mach22-qa")

# Follow the already-paid David/Brother? branch through command 0x2C, resolve
# both map-placed Strike Team actors, capture the response page, and return to
# Scene 2 with the encounter active.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_boris_greenhouse_strike_team_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-boris-greenhouse-strike-team-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-boris-greenhouse-strike-team-qa")

# Resolve Scene-1 record 73 through Lua, then reach each Scene-14 south-edge
# event-0 rectangle independently with ordinary Down input. The null-table
# route restores the saved Scene-1 doorway anchor and outward heading.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_wanderer_south_exit_record_7_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-wanderer-south-exit-record-7-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-wanderer-south-exit-record-7-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_wanderer_south_exit_record_8_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-wanderer-south-exit-record-8-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-wanderer-south-exit-record-8-qa")

# Enter the Big Rhino booth with ordinary movement and verify the ROM-selected
# Mortimer Reed first-visit page, portrait, and three-choice root.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_big_rhino_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-big-rhino-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-big-rhino-entry-qa")

# Enter the Wanderer after FFFC1E bit 16 and verify its blank-profile,
# no-choice booth-vacated page using ordinary movement into event 30.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_wanderer_vacated_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-wanderer-vacated-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-wanderer-vacated-entry-qa")

# Enter Icarus Descending through its scene-12/event-30 rectangle with normal
# Up input and the ROM access flag, then capture Caleb's first meeting.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_icarus_caleb_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-icarus-caleb-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-icarus-caleb-entry-qa")

# Use the same physical event record with FFFC1E bit 10 clear. The Lua link
# must show the ROM bodyguard rejection and leave the quest state untouched.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_icarus_blocked_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-icarus-blocked-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-icarus-blocked-entry-qa")

# Enter scene-1 record 67 through ordinary movement with the source bit-30
# fixture, then verify service 21's first-entry conversation and field return.
# Scene 54 is selected only by the later, quest-gated tomb-departure choice.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_tarislar_first_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-tarislar-first-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-tarislar-first-entry-qa")

# Seed the completed Ito briefing and Renraku map item, then enter record 67
# by normal movement to defend the ROM-gated repeat-service page and map path.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_tarislar_repeat_service_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-tarislar-repeat-service-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-tarislar-repeat-service-qa")

# Seed the pre-Frosty story state and verify service 21's guarded passage
# returns Joshua to scene 1 without applying the first-entry transition.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_tarislar_guarded_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-tarislar-guarded-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-tarislar-guarded-entry-qa")

# Exercise the ROM's guarded More edge into Harlequin from a fresh field start.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_tarislar_guarded_more_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-tarislar-guarded-more-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-tarislar-guarded-more-qa")

# Exercise both signed FFF0D5 result pages by reaching record 67 with ordinary
# field movement. Each path must remain on scene 1 after its one-page prompt.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_tarislar_positive_alternate_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-tarislar-positive-alternate-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-tarislar-positive-alternate-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_tarislar_negative_alternate_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-tarislar-negative-alternate-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-tarislar-negative-alternate-qa")

# Enter scene-1 record 68 through ordinary Up movement with title service 1's
# source flags, then confirm its Lua-owned intro, choices, same-map leave, and
# clean return without taking the table's numeric scene-53 route.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_tarislar_city_inn_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-tarislar-city-inn-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-tarislar-city-inn-qa")

# Exercise the two price-boundary outcomes and the no-debit refusal through
# ordinary input from the same ROM record: 30 pays, 29 is insufficient, and
# declining keeps the exact-funds wallet unchanged.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_tarislar_city_inn_paid_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-tarislar-city-inn-payment-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-tarislar-city-inn-paid-qa"
                 paid)
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_tarislar_city_inn_insufficient_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-tarislar-city-inn-payment-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-tarislar-city-inn-insufficient-qa"
                 insufficient)
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_tarislar_city_inn_declined_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-tarislar-city-inn-payment-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-tarislar-city-inn-declined-qa"
                 declined)

# Enter Tabatha's service from the field and permute topic order with both
# Recruit and Thanks outcomes, then follow each source profile/page transition
# through David's timed Holopix and the same-map return.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_tarislar_city_inn_tabatha_caleb_recruit_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-tarislar-city-inn-tabatha-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-tarislar-city-inn-tabatha-caleb-recruit-qa"
                 tabatha_caleb_recruit)
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_tarislar_city_inn_tabatha_caleb_thanks_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-tarislar-city-inn-tabatha-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-tarislar-city-inn-tabatha-caleb-thanks-qa"
                 tabatha_caleb_thanks)
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_tarislar_city_inn_tabatha_errascoe_recruit_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-tarislar-city-inn-tabatha-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-tarislar-city-inn-tabatha-errascoe-recruit-qa"
                 tabatha_errascoe_recruit)
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_tarislar_city_inn_tabatha_errascoe_thanks_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-tarislar-city-inn-tabatha-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-tarislar-city-inn-tabatha-errascoe-thanks-qa"
                 tabatha_errascoe_thanks)

# Walk into Wylie's Gala Inn on Scene 3 and exercise the paid room prompt. Its
# ROM event-table value is scene 13, but the dialog consumes that destination
# and opens Hotel Options on the same map after the 50-nuyen payment.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_wylie_gala_inn_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-wylie-gala-inn-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-wylie-gala-inn-qa")

# Exercise every Scene-4 Council Island Inn doorway branch with ordinary
# controller input: signed package results, both Leave edges, and balances
# below, at, and above the ROM's 40-nuyen payment threshold.
foreach(_council_inn_route IN ITEMS
        package-positive package-negative decline-inn decline-room
        insufficient paid-exact paid-excess)
    string(REPLACE "-" "_" _council_inn_route_id
           "${_council_inn_route}")
    add_shadowrun_qt_qa_case(
        shadowrun_ghidra_conversion_qt_field_council_island_inn_${_council_inn_route_id}_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --field-council-island-inn-qa
        "${CMAKE_CURRENT_BINARY_DIR}/field-council-island-inn-qa/${_council_inn_route}"
        "${_council_inn_route}")
endforeach()

# Walk into Club Penumbra and follow the qualifying Mako activity through
# Scene 17's four actor transitions and delayed result callback.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_penumbra_mako_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-penumbra-mako-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-penumbra-mako-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_penumbra_mako_pointblank_probe_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-penumbra-mako-pointblank-probe-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-penumbra-mako-pointblank-probe-qa")
add_test(NAME shadowrun_beat_w7_b11_mako_defeat_expected_fail_WALK_010
    COMMAND ${CMAKE_COMMAND}
        "-DTEST_EXECUTABLE=$<TARGET_FILE:shadowrun_ghidra_conversion_qt_qa>"
        "-DASSET_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        "-DFIELD_QA_FLAG=--field-penumbra-mako-live-combat-qa"
        "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/beat-w7-b11-mako-defeat"
        "-DBUG_ID=WALK-010"
        "-DEXPECTED_FAILURE_PATTERN=Club Penumbra Mako live pad combat failed: result dialogue not reached"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/qa/expect_field_qa_failure.cmake")
set_tests_properties(shadowrun_beat_w7_b11_mako_defeat_expected_fail_WALK_010 PROPERTIES
    LABELS "walkthrough;expected-failure" TIMEOUT 360
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

# Cover the entry choices, reputation and wallet rejections, and the known
# Mako story-gate outcomes, including both lead sources.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_penumbra_reputation_rejection_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-penumbra-reputation-rejection-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-penumbra-reputation-rejection-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_penumbra_insufficient_funds_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-penumbra-insufficient-funds-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-penumbra-insufficient-funds-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_penumbra_story_gate_closed_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-penumbra-story-gate-closed-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-penumbra-story-gate-closed-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_penumbra_doorman_later_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-penumbra-doorman-later-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-penumbra-doorman-later-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_penumbra_fee_later_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-penumbra-fee-later-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-penumbra-fee-later-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_penumbra_mako_defeated_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-penumbra-mako-defeated-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-penumbra-mako-defeated-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_penumbra_mako_lead_missing_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-penumbra-mako-lead-missing-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-penumbra-mako-lead-missing-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_penumbra_mako_mode_flag_lead_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-penumbra-mako-mode-flag-lead-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-penumbra-mako-mode-flag-lead-qa")

# Reach Gates Undersound's source event-3 frontage, exercise gated title
# service 15, and verify the one-page Ogami departure result returns to scene 0.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_gates_undersound_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-gates-undersound-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-gates-undersound-qa")

# Enter Renraku's scene-5/event-6 record through ordinary movement and verify
# the ROM-gated entry page resumes the event table's resource activity 35.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_renraku_offices_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-renraku-offices-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-renraku-offices-qa")

# Exercise Fuchi's conditional maglock frontage and title-service-14 entry to
# resource activity 21 using ordinary field movement.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_fuchi_offices_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-fuchi-offices-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-fuchi-offices-qa")

# Enter the gated Fuchi office, then physically reach its event-31 Main Menu
# and check the ROM-seeded Matrix target for resource scene 21.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_fuchi_matrix_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-fuchi-matrix-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-fuchi-matrix-entry-qa")

# Enter resource scene 26, reach its event-31 menu through ordinary movement,
# and verify the ROM-seeded Matrix system/node survive the Lua handoff.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_resource_matrix_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene26-event31-matrix-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-resource-matrix-entry-qa")

# Contact Penumbra Lone Star through ordinary event 6, verify its desk pages,
# then confirm the site handler cancels the generic scene-41 destination.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_penumbra_lone_star_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-penumbra-lone-star-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-penumbra-lone-star-entry-qa")

# Accept a normal initializer-11 recruitment offer, preserve its generated
# target, contact its Scene-3 doorway, and verify the target page and A800 actor.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_employee_recruitment_target_pedestrian_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-employee-recruitment-target-pedestrian-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-employee-recruitment-target-pedestrian-qa")

# Exercise the other normal initializer-11 target through its Scene-1 doorway
# and into the Scene-26 A800 candidate list.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_employee_recruitment_ares_pedestrian_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-employee-recruitment-ares-pedestrian-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-employee-recruitment-ares-pedestrian-qa")

# Accept initializer 12's fixed Renraku target, contact its Scene-5 doorway,
# and assert the selected Scene-35 A800 outcome against its live ROM gates.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_employee_recruitment_renraku_pedestrian_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-employee-recruitment-renraku-pedestrian-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-employee-recruitment-renraku-pedestrian-qa")

# Accept initializer 5's ordinary Mitsuhama offer, contact Scene 0 record 47,
# and resolve the Scene-30 pedestrian from the live A800 source gates.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_employee_recruitment_initializer5_mitsuhama_pedestrian_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-employee-recruitment-initializer5-mitsuhama-pedestrian-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-employee-recruitment-initializer5-mitsuhama-pedestrian-qa")

# Cover initializer 5's first four-site pool row through Scene 0 record 46,
# retaining the Scene-21 choice-1 candidate through its late index rejection.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_employee_recruitment_initializer5_fuchi_scene0_pedestrian_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-employee-recruitment-initializer5-fuchi-scene0-pedestrian-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-employee-recruitment-initializer5-fuchi-scene0-pedestrian-qa")

# Cover initializer 5's third four-site pool row through Scene 3 record 97,
# retaining the Scene-21 choice-2 candidate through its late index rejection.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_employee_recruitment_initializer5_fuchi_scene3_pedestrian_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-employee-recruitment-initializer5-fuchi-scene3-pedestrian-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-employee-recruitment-initializer5-fuchi-scene3-pedestrian-qa")

# Cover initializer 5's final four-site pool row through Scene 3 record 95,
# retaining the Scene-30 choice-1 candidate through its late index rejection.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_employee_recruitment_initializer5_mitsuhama_scene3_pedestrian_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-employee-recruitment-initializer5-mitsuhama-scene3-pedestrian-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-employee-recruitment-initializer5-mitsuhama-scene3-pedestrian-qa")

# Seed the ROM's completed Harlequin/Ito/map gates, walk into record 67 with
# ordinary Up input, accept the Yes prompt, and verify the three travel pages
# before the route enters scene 54.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_tarislar_tomb_departure_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-tarislar-tomb-departure-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-tarislar-tomb-departure-qa")

# Select No on the same ROM gate set and prove the task-result guard keeps the
# retained scene-1 route instead of loading scene 54.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_tarislar_tomb_decline_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-tarislar-tomb-decline-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-tarislar-tomb-decline-qa")

# The completed New Game opening starts the source heading-zero automatic walk
# from the scene-2 spawn. It reaches the motel doorway's source C2 collision,
# event 2, and indexed Stoker title service without controller input. A opens
# the manager's three-choice Michael-package offer, C opens the debt question,
# B opens the Jump House referral, and A returns to a freshly drawn field.
# Every checkpoint is a complete 320x224 screen dump for visual review.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_stoker_collision_to_dialogue_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-stoker-collision-to-dialogue-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-stoker-collision-to-dialogue-qa")

# The completed 0x59C5E New Game opening must carry its one-shot automatic
# field movement marker into the real field-ready handoff. This source-level
# integration check complements the Qt route QA, which follows the marker
# through scene-2 movement, collision, dialogue, and clean return.
add_executable(shadowrun_ghidra_conversion_qt_startup_integration_test
    ../tests/integration/startup_integration_conversion_test.cpp)
target_link_libraries(shadowrun_ghidra_conversion_qt_startup_integration_test PRIVATE shadowrun_ghidra_conversion_runtime shadowrun_gameplay_script_runtime)
target_include_directories(shadowrun_ghidra_conversion_qt_startup_integration_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/app")
target_compile_definitions(shadowrun_ghidra_conversion_qt_startup_integration_test PRIVATE SHADOWRUN_CONVERSION_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets" SHADOWRUN_GAMEPLAY_SCRIPT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/scripts")
add_test(NAME shadowrun_ghidra_conversion_qt_startup_integration_qa
         COMMAND shadowrun_ghidra_conversion_qt_startup_integration_test)

# The startup Options selector must retain the ROM New Game/Load Game input
# behavior after the port-only B policy moves into the Pocket Secretary.
add_executable(shadowrun_ghidra_conversion_qt_startup_menu_conversion_test
    ../tests/menus/startup_menu_conversion_test.cpp)
target_link_libraries(
    shadowrun_ghidra_conversion_qt_startup_menu_conversion_test
    PRIVATE shadowrun_ghidra_conversion_modules)
add_test(NAME shadowrun_ghidra_conversion_qt_startup_menu_conversion
         COMMAND shadowrun_ghidra_conversion_qt_startup_menu_conversion_test)

# Ordinary Right/Up input from the New Game spawn contacts scene-2 record 92
# (the physical Ares entrance), publishes event 11, waits through the source
# fade and generic prompt, enters the shop with A, then verifies a clean field
# redraw after Start. No mode/event tuple is injected.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_ares_collision_shop_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-ares-collision-shop-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-ares-collision-shop-qa")

# Scene-5 storefronts are intercepted by 0x1FA78. Verify their ROM-backed
# entry text/profile sprites, Lua service IDs, mode-0 Weapon's World and
# mode-5 Merlin's Lore menus, plus boundaries for the two catalogs still open.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene5_store_service_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene5-store-service-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene5-store-service-entry-qa")

# Wire-Masters mode 7 uses a direct eight-item cyberware selector and its own
# ROM cost, Essence, tier replacement, and transaction-message paths.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_wire_masters_upgrade_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-wire-masters-upgrade-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-wire-masters-upgrade-qa")

# MicroTronics' deck-present mode-6 result-2 path buys the three ROM model
# rows at 0x1AB196, applying their typed hardware fields and wallet costs.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_microtronics_deck_upgrade_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-microtronics-deck-upgrade-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-microtronics-deck-upgrade-qa")

# Ordinary D-pad input contacts the paired scene-2 C0 doorway records,
# enters scene 0x14, walks to the scene-20 maglock, and opens its source-backed
# choice panel. C/Walk Away returns to a clean field-only redraw. The QA writes
# actual.bmp and clears its dedicated directory before every run.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene20_physical_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene20-physical-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene20-physical-entry-qa")

# Seed the source's FFFC2C scene-entry marker, reach Scene 20 through the
# ordinary Scene-2 doorway, and verify the host consumes bit 26 and schedules
# the same 0x78-frame timeout as ROM 0x1689A/0x1DBAA.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene20_entry_gate_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene20-entry-gate-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene20-entry-gate-qa")

# Seed service 19's ROM story/tip gates, enter through the paired Scene-2
# doorway with ordinary movement, and check that Lua arms transient FFE182
# while the existing route still enters Scene 20.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene20_ilene_prerequisite_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene20-ilene-prerequisite-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene20-ilene-prerequisite-qa")

# Scene 20 record 110 is a source C0/event-0 contact with no event-table row.
# Enter through Scene 2's physical C0 route, then walk around the adjacent
# 0x7F rectangle with ordinary Left and Up input. Keep Up held through the
# following service update, then verify source-context return and retry latch.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene20_c0_exit_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene20-c0-exit-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene20-c0-exit-qa")

# Normal Right then Up+Right input from New Game contacts scene-2 collision
# record 93 (C1/event 1). Without a run, ROM 0x1F830 opens Little Chiba's
# prompt and Hospital Options on the same map; Exit -> Yes returns the lead
# outward (heading 0x8000).
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_little_chiba_hospital_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-little-chiba-hospital-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-little-chiba-hospital-qa")

# The same contact during a type-5 run targeting 2/1 resumes event-table row 1
# (resource scene 0x1A); this captures the complete destination scene after
# the typed world-activity resource selection and scene re-entry.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene26_event1_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene26-event1-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene26-event1-entry-qa")

# Trace the reachable A800 pedestrian on that route, then use the documented
# static profile checkpoint to open its two source maglock gates and walk to
# the candidate through the live collision/contact path.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene26_a800_contact_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene26-a800-contact-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene26-a800-contact-qa")

# Exercise the other reachable 0x0D3A bound-2 result from the same physical
# Scene-2 event-1 route, then follow its Scene-26 candidate contact path.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene26_a800_choice2_contact_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene26-a800-contact-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene26-a800-choice2-contact-qa"
                 --field-scene26-a800-choice 2)

# A ROM-valid type-5 run targeting Little Chiba shows its diversion passage
# before resuming the same event-table transition into resource scene 26.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene26_johnson_run_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene26-johnson-run-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene26-johnson-run-entry-qa")

# The type-4 package-recovery passage uses the same matched-target ordering.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene26_package_recovery_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene26-package-recovery-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene26-package-recovery-entry-qa")

# Scene-2 event 9 is the ROM-valid Halloweeners contract target. Ordinary
# movement must publish event 9, show the ROM response passage, then resume the
# event-table route into resource scene 26.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene2_gang_contract_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene2-gang-contract-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene2-gang-contract-entry-qa")

# ROM gang-contract targets in Puyallup and Penumbra show the same entry
# passage at an exact area/event match; the Scene-2 test covers the third
# tuple. Wrong-target/no-run states use each map's ordinary event-table route.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_gang_contract_target_entry_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-gang-contract-target-entry-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-gang-contract-target-entry-qa")

# Enter the same ROM-listed Eye-Fivers contract party and exercise sustained
# player/NPC firearm services with each distinct New Game starter profile.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_eye_fivers_fight_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-archetype samurai
    --field-eye-fivers-fight-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-eye-fivers-fight-qa")
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_eye_fivers_fight_decker_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-archetype decker
    --field-eye-fivers-fight-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-eye-fivers-fight-decker-qa")
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_eye_fivers_fight_gator_shaman_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-archetype gator_shaman
    --field-eye-fivers-fight-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-eye-fivers-fight-gator-shaman-qa")

# Continue the ordinary-input event-table route into scene 26, cross its ROM
# event-29 elevator trigger, animate the two independently tracked floor
# labels at the 17x8 cadence, then load the selected child scene through its
# extracted profile group. Captures cover the full selector, animation, and
# clean destination field with its HUD.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_elevator_physical_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-elevator-physical-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-elevator-physical-entry-qa")

# Scene 25 is the non-member entry scene for the source child-scene group
# 21/22/23/24. Walk from its descriptor spawn into event 29, visit all four
# floor selections, then ride to scene 22 and inspect every captured frame.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_elevator_scene25_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-elevator-scene25-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-elevator-scene25-entry-qa")

# Start from the Scene-25 descriptor checkpoint and cross its event-31 record
# 124 from the adjacent cell to verify the Lua-seeded Matrix target.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene25_matrix_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene25-matrix-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene25-matrix-entry-qa")

# Start from the Scene-28 descriptor checkpoint and cross its event-31 record
# 135 from the adjacent cell to verify the Lua-seeded Matrix target.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene28_matrix_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene28-matrix-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene28-matrix-entry-qa")

# Start from the Scene-29 descriptor checkpoint and cross its event-31 record
# 135 from the adjacent cell to verify the Lua-seeded Matrix target.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene29_matrix_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene29-matrix-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene29-matrix-entry-qa")

# Exercise the event-31 Main Menu and Lua Matrix targets from fixed ROM
# descriptor checkpoints in resource scenes 30-34.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene30_matrix_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene30-matrix-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene30-matrix-entry-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene31_matrix_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene31-matrix-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene31-matrix-entry-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene32_matrix_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene32-matrix-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene32-matrix-entry-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene33_matrix_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene33-matrix-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene33-matrix-entry-qa")
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene34_matrix_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene34-matrix-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene34-matrix-entry-qa")

function(add_resource_scene_matrix_entry_qa scene_id)
    add_shadowrun_qt_qa_case(
        shadowrun_ghidra_conversion_qt_field_scene${scene_id}_matrix_entry_qa
        --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
        --field-resource-scene-matrix-entry-qa
        "${scene_id}"
        "${CMAKE_CURRENT_BINARY_DIR}/field-scene${scene_id}-matrix-entry-qa")
endfunction()

foreach(scene_id IN ITEMS 36 37 38 39 40 41 42 43)
    add_resource_scene_matrix_entry_qa(${scene_id})
endforeach()

# Enter the 21/22/23/24 group from scene 25, follow source selector handoffs
# through each member-scene event-29 trigger, then test scene 22's event-31
# Matrix route from its adjacent cell.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_elevator_scene25_group_roundtrip_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-elevator-scene25-group-roundtrip-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-elevator-scene25-group-roundtrip-qa")

# Continue the same elevator chain from Scene 22 to Scene 24, then verify its
# separate ROM-seeded Matrix node through Scene 24 record 136.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_elevator_scene24_matrix_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-elevator-scene25-matrix24-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-elevator-scene24-matrix-entry-qa")

# Continue the Fuchi elevator route to Scene 23 and verify its separate
# event-31 Matrix node from ROM record 159.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_elevator_scene23_matrix_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-elevator-scene25-matrix23-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-elevator-scene23-matrix-entry-qa")

# Scene 29 is the non-member entry scene for the source child-scene group
# 26/27/28. Walk from its descriptor spawn into its paired event-29 records,
# verify the group starts at floor index 0, then ride to scene 27 and inspect
# every frame through the clean scene replacement.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_elevator_scene29_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-elevator-scene29-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-elevator-scene29-entry-qa")

# Scene 34 is the non-member entry scene for the source child-scene group
# 30/31/32/33. Walk from its descriptor spawn into event 29, visit all four
# floor selections, then ride to scene 31 and inspect every captured frame.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_elevator_scene34_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-elevator-scene34-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-elevator-scene34-entry-qa")

# Enter the 30/31/32/33 group from scene 34, then follow source selector
# handoffs through each member-scene event-29 trigger and back to scene 31.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_elevator_scene34_group_roundtrip_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-elevator-scene34-group-roundtrip-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-elevator-scene34-group-roundtrip-qa")

# Scene 40 is the non-member entry scene for the source child-scene group
# 35/36/37/38/39. Walk north into event 29, visit every floor, then ride to 36.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_elevator_scene40_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-elevator-scene40-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-elevator-scene40-entry-qa")

# Enter the 35/36/37/38/39 group from scene 40, then follow native selector
# handoffs through each member-scene event-29 trigger and back to scene 36.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_elevator_scene40_group_roundtrip_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-elevator-scene40-group-roundtrip-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-elevator-scene40-group-roundtrip-qa")

# Scene 43 enters the 41/42 group; continue through both member-scene triggers
# to verify the source current-floor index and the complete group round trip.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_elevator_scene43_group_roundtrip_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-elevator-scene43-group-roundtrip-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-elevator-scene43-group-roundtrip-qa")

# Follow the same ordinary-input route, select the visible Frag Grenade option
# with B, and exercise the no-item result and its clean A dismissal. The New
# Game party inventory is checked before the choice; this is not a synthetic
# prompt or injected world event.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene20_grenade_no_item_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene20-grenade-no-item-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene20-grenade-no-item-qa")

# Follow the same physical map route with one QA-only passkey in the active
# runner's live inventory. Ordinary A must disable record 117's lock, request
# sound 0x4B, preserve the item, update the map counter, and return without a
# leftover modal or HUD layer drawn over the field.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene20_passkey_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene20-passkey-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene20-passkey-qa")

# Follow the same physical route with a QA-only quality-1 passkey. ROM 0x21628
# compares key quality with the current selection (2 here), so ordinary A must
# retain the generic three-choice prompt, leave the key and map untouched, and
# request no unlock sound before Walk Away returns to the field.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene20_insufficient_passkey_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene20-insufficient-passkey-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene20-insufficient-passkey-qa")

# The US ROM's Samurai template at 0x7291A has Electronics 0 at +0x8A. Follow
# its normal C0 doorway route; ROM 0x21692 must show the no-skill result
# without running the random trial, changing the map/inventory, or adding a
# sound.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene20_electronics_no_skill_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-archetype samurai
                 --field-scene20-electronics-no-skill-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene20-electronics-no-skill-qa")

# Follow the same physical route with the New Game Decker. Seed 0 yields a
# below-target no-kit trial; ROM 0x21692 must show the klaxon text and arm the
# scene-0x14 timeout without changing selection, inventory, map, or audio.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene20_electronics_alert_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-archetype decker
                 --field-scene20-electronics-alert-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene20-electronics-alert-qa")

# The US Decker template has Electronics 1 and no Electronics Kit. Verify
# one partial no-kit attempt, source collision re-entry resetting selection
# from event 2, then a QA-seeded Electronics Kit trial that opens the lock.
# Pin source PRNG state only at tested action boundaries.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene20_electronics_trials_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-archetype decker
                 --field-scene20-electronics-trials-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene20-electronics-trials-qa")

# Follow ordinary D-pad movement through a scene-2 obstacle edge and collision
# record 2. The source record is a type-2 collision object, not a Stoker
# identity or event code; this QA checks the ROM's side-step fallback, its
# neutral release, and the record's event-0/no-dialogue result.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_stoker_collision_candidate_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-stoker-collision-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-stoker-collision-qa")

# Re-enter Scene 2 after the opening warmup, then check the profile-list
# pedestrian spawns, movement, and rendered actual.bmp checkpoint.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_scene2_pedestrians_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-archetype samurai
    --field-scene2-pedestrians-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-scene2-pedestrians-qa")

# Load Scene 54's six default-list Yakuza through their source combat profile,
# then verify the source action facts, record allocation, target path, and BMP.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_default_yakuza_actors_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-default-yakuza-actors-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-default-yakuza-actors-qa")

# Spawn Scene 55's default Thon and two Yakuza, then exercise Thon's linked
# target selection and directional C082 spell pose.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_scene55_thon_actor_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-scene55-thon-actor-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-scene55-thon-actor-qa")

# Check the three default pedestrian patrols and source-position visibility on
# every regional map, using a fresh field runtime separate from other QA paths.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_region_map_pedestrians_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-region-map-pedestrians-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-region-map-pedestrians-qa")

# Replay new game, the real Stoker interaction, exit, and ordinary field input
# against the independent per-frame GPGX route capture. This route has no
# debug teleport or scene-load shortcut.
find_package(Python3 COMPONENTS Interpreter REQUIRED)
add_test(
    NAME shadowrun_ghidra_conversion_qt_stoker_exit_pedestrian_route_qa
    COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/tools/verify_stoker_exit_pedestrian_route.py"
            "$<TARGET_FILE:shadowrun_ghidra_conversion_qt>"
            "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
            "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/gpgx_stoker_exit_pedestrians"
            "${CMAKE_CURRENT_BINARY_DIR}/stoker-exit-pedestrian-route-qa")
set_tests_properties(
    shadowrun_ghidra_conversion_qt_stoker_exit_pedestrian_route_qa
    PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")

# Continue that same cold-boot route into a real fight and check the leader's
# zero-meter/down/recovery path against independent GPGX RAM and frames.
add_test(
    NAME shadowrun_ghidra_conversion_qt_party_down_real_combat_route_qa
    COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/tools/verify_party_down_real_combat_route.py"
            "$<TARGET_FILE:shadowrun_ghidra_conversion_qt>"
            "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
            "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/gpgx_stoker_exit_party_down"
            "${CMAKE_CURRENT_BINARY_DIR}/party-down-real-combat-route-qa")
set_tests_properties(
    shadowrun_ghidra_conversion_qt_party_down_real_combat_route_qa
    PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")

# Check all reachable A800 candidate rows and physical contact through field
# input without adding these conditional rows to the regional map population.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_pedestrian_scenes_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-pedestrian-scenes-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-pedestrian-scenes-qa")

# Verify the normalized initializer-11 A800 contact in an isolated runtime.
# The contact harness intentionally stops at the 0x1E45E test seam instead of
# claiming automatic FFDF42/0x1E43C continuation.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_scene22_a800_initializer11_contact_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-pedestrian-contact-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-scene22-a800-initializer11-contact-qa")

# Walk through Mitsuhama's Scene-3 record 95 with the source story and lead
# facts, inspect the 0xF4BB4 entry page, then resume event-table row 3 to Scene 30.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_mitsuhama_after_hours_entry_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-mitsuhama-after-hours-entry-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-mitsuhama-after-hours-entry-qa")

# Exercise the production Scene-30 guard prompt through its ordinary MORE,
# no-ID choices, and ROM Attack command. The existing six elevator routes keep
# their original input and outcome expectations.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_security_guard_no_id_attack_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-security-guard-no-id-attack-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-security-guard-no-id-attack-qa")

# Exercise the ROM's slot-0 Charisma Talk check, its terminal success text,
# shared modal return, and ordinary movement resumption.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_security_guard_no_id_talk_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-security-guard-no-id-talk-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-security-guard-no-id-talk-qa")

# Re-run the physical Scene-30/34 route with a quality-1 passkey. Scene-34
# record 90 selects level 2, so ROM 0x21628 must retain the three-action prompt
# and leave the locked map cell, inventory, and action audio unchanged.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_mitsuhama_after_hours_insufficient_passkey_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-mitsuhama-after-hours-insufficient-passkey-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-mitsuhama-after-hours-insufficient-passkey-qa")

# The ordinary New Game Samurai has Electronics 0 in ROM template 0x7291A.
# Reach Scene-34 record 90 and verify ROM 0x21692 takes the no-skill branch
# before rolling, leaving the locked cell and active-party inventory unchanged.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_mitsuhama_after_hours_electronics_no_skill_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-archetype samurai
    --field-mitsuhama-after-hours-electronics-no-skill-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-mitsuhama-after-hours-electronics-no-skill-qa")

# Follow the same record-90 route with the ordinary New Game Decker. Source
# seed 6 yields one face-5 success against target 5, reducing selection 2->1.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_mitsuhama_after_hours_electronics_partial_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-archetype decker
    --field-mitsuhama-after-hours-electronics-partial-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-mitsuhama-after-hours-electronics-partial-qa")

# Keep the ordinary Decker profile and seed only ROM item 0x15 as a QA fixture.
# ROM 0x21692 then uses three dice at target 3; seed 0x0004 yields 4, 2, 4.
# The success sound plays on selection, while record 90 opens only after A.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_mitsuhama_after_hours_electronics_kit_success_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-archetype decker
    --field-mitsuhama-after-hours-electronics-kit-success-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-mitsuhama-after-hours-electronics-kit-success-qa")

# Seed the ordinary New Game Decker's source roll to zero at record 90. QA
# suppresses the separate 0x1DB576 region alarm on walk-in; ROM 0x21692 then
# reaches the fresh Scene-34 0x1E04A path, sound 0x30, and all three 0x1DB518
# guards.
add_shadowrun_qt_qa_case(
    shadowrun_ghidra_conversion_qt_field_mitsuhama_after_hours_electronics_alert_qa
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-archetype decker
    --field-mitsuhama-after-hours-electronics-alert-qa
    "${CMAKE_CURRENT_BINARY_DIR}/field-mitsuhama-after-hours-electronics-alert-qa")

# Follow ordinary New Game movement into the west wall of Stoker's motel,
# hold against the source collision cells, move diagonally along the frontage,
# and retreat. Whole-screen checkpoints and a per-frame coordinate log keep
# the player away from scene-2's C2 doorway event while testing collision.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_scene2_motel_street_collision_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene2-motel-street-collision-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-scene2-motel-street-collision-qa")

# First Aid shares the real item cell/action path, then exercises the active
# party list, CANCEL row, RNG-backed medkit effect, result wait, and inventory
# return against directly extracted source text and HUD assets.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_first_aid_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-archetype samurai
                 --field-first-aid-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-first-aid-qa")

# Automatic-use utility items share the real inventory selector/action loop,
# then wait for a fresh controller edge without changing item/equipment state.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_automatic_use_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-automatic-use-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-automatic-use-qa")

# Item Trade scans the typed active party roster, tests recipient capacity,
# lets the player cycle the source Yes/No choice, then mutates both records.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_inventory_trade_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-inventory-trade-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-inventory-trade-qa")

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_clips_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-clips-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-clips-qa")

# The plain command route is its own QA entry because it is the shared shell
# consumed by the inventory, posture, clips, cyberware, and status pages. A
# test that only enters a nested action can miss a broken base layer.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_command_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-command-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-command-qa.bmp")

# Reproduce the captured Puyallup fare page and no-charge decline, check the
# source cab portrait, then complete the paid Downtown travel route.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_taxi_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-taxi-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-taxi-qa.bmp")

# Follow ordinary field-terminal selections into Sharkey's Lua services,
# charge both source passage prices, acknowledge the results, and run the real
# destination fade/map reload through clean Scene 6 and Scene 9 arrivals. Then
# exercise the production item callback for Smart Goggles success and full
# inventory, including clean terminal redraws.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_vid_phone_passage_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-vid-phone-passage-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-vid-phone-passage-qa")

# Follow the ordinary field terminal through System Search and the ROM
# jack-in wait, then capture complete field-runtime frames for the initial
# Cyberdeck, CyberInfo, Run Info, Deck Stats, and Pull Plug screens. Pull Plug
# is checked against the live deck grid/footer and source-position prompt.
# The full framebuffer checks include the bottom scanline so a text-only or
# cropped artifact cannot be mistaken for a screen capture.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_matrix_cyber_info_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-matrix-cyber-info-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-matrix-cyber-info-qa")

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_cyberdeck_gate_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-cyberdeck-gate-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-cyberdeck-gate-qa")

# Drive the production field terminal, System Search, jack-in, and CyberInfo
# route from ROM Test Deck state, then compare the right-panel pixels and
# source-foreground masks against independent headless GPGX captures. Full RGB
# diffs remain available to show remaining palette-phase/footer differences.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_matrix_gpgx_test_deck_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-matrix-gpgx-test-deck-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-matrix-gpgx-test-deck-qa"
                 "${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/tests_lua/fixtures/gpgx_test_deck")

# Drive the ROM-timed Matrix entry stream from a deterministic System 2 SPU
# state. Full 320x224 captures at each visual anchor protect the model growth,
# bottom footer, and source-derived setup/entry durations.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_matrix_traversal_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-matrix-traversal-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-matrix-traversal-entry-qa")
set_tests_properties(shadowrun_ghidra_conversion_qt_field_matrix_traversal_entry_qa
    PROPERTIES SKIP_RETURN_CODE 77)

# Exercise the second active IC family selected by ROM combo 6 (system 3/node
# 3) through the same VBlank-3/120/239 traversal sprite checkpoints.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_matrix_traversal_entry_mode07_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-matrix-traversal-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-matrix-traversal-entry-mode07-qa"
                 --field-matrix-active-ic-mode-07-qa)
set_tests_properties(shadowrun_ghidra_conversion_qt_field_matrix_traversal_entry_mode07_qa
    PROPERTIES SKIP_RETURN_CODE 77)

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_matrix_persistence_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-matrix-persistence-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-matrix-persistence-qa")

# The runner summary uses the equipped item's Lua-backed name/category before
# its ROM-indexed damage and power rows. Keep that shared menu panel covered by
# a full-frame artifact with the default equipped Model 101T fixture.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_runner_summary_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-command-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-runner-summary-qa.bmp"
                 --field-command-page 2)
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_runner_summary_gator_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-command-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-runner-summary-gator-qa.bmp"
                 --field-command-page 2
                 --field-archetype gator)

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_ricky_contact_state_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-ricky-contact-state-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-ricky-contact-state-qa.bmp")

# Compare the bare-hand command status panel to an independent headless GPGX
# capture made from the Decker ROM template at +0x56/+0x57/+0x76 = 0.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_barehand_status_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-command-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-barehand-status-qa.bmp"
                 --field-command-page 2
                 --field-archetype decker
                 --field-barehand-status-qa
                 --field-barehand-status-emulator-frame
                 "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/command-status-barehand-gpgx.png"
                 --field-barehand-status-real-reference-panel
                 "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/command-status-barehand-real-reference-panel.png")

# Command-menu Attributes/Skills is the view-only Karma page. Its separate
# Hotel route exposes the upgrade preview and spending prompt; keep the
# captures and verification for those distinct screen variants separate.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_attributes_skills_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-attributes-skills-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-attributes-skills-view-only-qa")

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_inventory_selector_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-command-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-inventory-selector-qa.bmp"
                 --field-archetype gator
                 --field-command-page 1)

# All three Joshua archetypes must reach the field HUD with their own
# extracted face/bar/item families. A single-default dump cannot prove that
# Decker or Gator/Shaman propagation works.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_hud_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-hud-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-hud-qa")

# Follow normal New Game field controls from the physical Stoker C2 doorway
# through the first-visit scripted package offer, room payment, Hotel
# status/options, Hotel Karma spending, and checkout. The 223-frame
# whole-screen capture starts at field spawn and includes a 30-frame stable
# field return. The route does not inject dialogue, payment results, or menu
# state.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_hotel_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-hotel-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-hotel-qa")

# Reproduce the Stoker room-choice cancellation through ordinary field and
# dialogue input, then check that the same Scene-2 field context resumes.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_motel_cancel_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-motel-cancel-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-motel-cancel-qa")

# Exercise the Hotel Karma child against every ROM-backed Joshua and recruit
# profile, including the race ceiling table and each visible upgrade preview.
# The base Hotel route continues after this audit with its ordinary checkout
# permutation.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_hotel_profile_permutation_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-hotel-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-hotel-profile-route"
                 --field-hotel-profile-permutation-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-hotel-profile-permutation")

# Compare the live headless routes against independent GPGX frame captures.
# The command frame is the read-only status page; the Hotel frames show the
# focused upgrade preview and the default-Yes confirmation prompt.
add_executable(shadowrun_ghidra_conversion_qt_karma_screen_distinction_qa
    tests/menus/karma_screen_distinction_test.cpp)
target_link_libraries(
    shadowrun_ghidra_conversion_qt_karma_screen_distinction_qa
    PRIVATE Qt6::Gui)
set_target_properties(
    shadowrun_ghidra_conversion_qt_karma_screen_distinction_qa
    PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
add_test(NAME shadowrun_ghidra_conversion_qt_karma_screen_distinction_qa
         COMMAND shadowrun_ghidra_conversion_qt_karma_screen_distinction_qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-profile-attributes-skills/joshua-gator-shaman-actual.bmp"
                 "${CMAKE_CURRENT_BINARY_DIR}/field-hotel-profile-permutation/capture-human-shaman/body2-karma20-preview.bmp"
                 "${CMAKE_CURRENT_BINARY_DIR}/field-hotel-profile-permutation/capture-human-shaman/body2-karma20-held-a.bmp"
                 "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/karma-command-gpgx-frame-08800.png"
                 "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/karma-hotel-gpgx-frame-09030.png"
                 "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/karma-prompt-gpgx-frame-09081.png")
set_tests_properties(
    shadowrun_ghidra_conversion_qt_karma_screen_distinction_qa
    PROPERTIES
        DEPENDS "shadowrun_ghidra_conversion_qt_field_profile_attributes_skills_permutation_qa;shadowrun_ghidra_conversion_qt_field_hotel_profile_permutation_qa")

# The Pocket Secretary route must open from the command overview's sixth
# tab and render its own full-screen composition.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_secretary_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-secretary-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-secretary-qa")

# Dump the source-backed Stoker package prompt as the dialogue hill's named
# actual image. The focused runtime test checks its panel pixels and branches.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_dialogue_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-dialogue-dump manager-package
                 "${CMAKE_CURRENT_BINARY_DIR}/field-dialogue-qa/manager-package/actual.bmp")

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_dialogue_arrival_manager_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-dialogue-dump arrival-manager
                 "${CMAKE_CURRENT_BINARY_DIR}/field-dialogue-qa/arrival-manager/actual.bmp")

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_dialogue_arrival_ambush_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-dialogue-dump arrival-ambush
                 "${CMAKE_CURRENT_BINARY_DIR}/field-dialogue-qa/arrival-ambush/actual.bmp")

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_dialogue_room_paid_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-dialogue-dump room-paid
                 "${CMAKE_CURRENT_BINARY_DIR}/field-dialogue-qa/room-paid/actual.bmp")

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_dialogue_room_insufficient_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-dialogue-dump room-insufficient
                 "${CMAKE_CURRENT_BINARY_DIR}/field-dialogue-qa/room-insufficient/actual.bmp")

# Exercise the Lua Michael quest choice through its native debt/referral
# services and verify those mutations feed the dynamic Notebook row gates.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_dialogue_debt_followup_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-dialogue-dump debt-followup
                 "${CMAKE_CURRENT_BINARY_DIR}/field-dialogue-qa/debt-followup/actual.bmp")

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_dialogue_referral_followup_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-dialogue-dump referral-followup
                 "${CMAKE_CURRENT_BINARY_DIR}/field-dialogue-qa/referral-followup/actual.bmp")

# Run command 0x05 from the debt question with the New Game wallet. The source
# 20-nuyen balance takes the insufficient-funds branch to the Jump House page.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_dialogue_debt_payment_insufficient_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-dialogue-dump debt-payment-insufficient
                 "${CMAKE_CURRENT_BINARY_DIR}/field-dialogue-qa/debt-payment-insufficient/actual.bmp")

# Hospital Options is a ROM field-mode screen hosted by the Lua menu task.
# Save both the three-row menu and its No-default leave confirmation as named
# full-frame artifacts after checking the content and selected-row state.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_hospital_options_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-hospital-menu-dump options
                 "${CMAKE_CURRENT_BINARY_DIR}/field-hospital-qa/options/actual.bmp")

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_hospital_leave_confirmation_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-hospital-menu-dump leave-confirmation
                 "${CMAKE_CURRENT_BINARY_DIR}/field-hospital-qa/leave-confirmation/actual.bmp")

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_hospital_medical_attention_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-hospital-menu-dump medical-attention
                 "${CMAKE_CURRENT_BINARY_DIR}/field-hospital-qa/medical-attention/actual.bmp")

# Exercise the scene-4 hospital location link through a real collision, then
# select Services and verify the Lua-owned Hospital Options screen opens.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_hospital_physical_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-hospital-physical-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-hospital-physical-entry-qa")

# Enter scene-4 record 88 with ordinary Up and verify the ROM-gated Medicine
# Lodge offer and its Lua-owned Running Stream response on the same field map.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_medicine_lodge_physical_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-medicine-lodge-physical-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-medicine-lodge-physical-entry-qa")

# Follow the quest-gated Wise One choice and verify command 0x1F queues its
# ROM-derived scene-entry placement while returning to the same field map.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_medicine_lodge_wise_one_physical_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-medicine-lodge-wise-one-physical-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-medicine-lodge-wise-one-physical-entry-qa")

# Walk into the Spirit Eyes site through scene-4 record 96/event 27 and check
# the first-contact Lua dialogue against the physical ROM collision route.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_spirit_eyes_physical_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-spirit-eyes-physical-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-spirit-eyes-physical-entry-qa")

# Present the five ROM-ordered Tarislar Tomb credit panels through Lua and
# verify that the typed title-return outcome reaches the host restart path.
# The fight trigger and timed closing presentation remain incomplete.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_tarislar_tomb_credits_presenter_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-tarislar-tomb-credits-presenter-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-tarislar-tomb-credits-presenter-qa")

add_shadowrun_qt_qa_case(shadowrun_beat_w8_tomb_ending_presentation
    --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    --field-tarislar-tomb-ending-boundary-qa
    "${CMAKE_CURRENT_BINARY_DIR}/beat-w8-tomb-ending-presentation")
set_tests_properties(shadowrun_beat_w8_tomb_ending_presentation
    PROPERTIES LABELS "walkthrough" TIMEOUT 180
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy;ALSOFT_DRIVERS=null")

# Walk into the Sinsearach village gate through Scene-9 record 230/event 0,
# follow the Lady Gillian/Frosty route, and capture its source-backed pages.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_sinsearach_gate_physical_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-sinsearach-gate-physical-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-sinsearach-gate-physical-entry-qa")

# Sweep the physical question/answer choices, including question-loop return,
# the two source question topics, the Elders fallback, and command 0x39 return.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_sinsearach_gate_questions_physical_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-sinsearach-gate-choice-permutation-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-sinsearach-gate-questions-physical-qa"
                 questions)

# Exercise the hostile bit-18-clear root through ordinary field input. Its
# A/B/C choices share the question/Elders/Later continuations, while the root
# text and source branch remain distinct from the friendly questions route.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_sinsearach_gate_hostile_root_physical_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-sinsearach-gate-choice-permutation-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-sinsearach-gate-hostile-root-physical-qa"
                 hostile-questions)

# Exercise Frosty's unavailable-state self-loop and its separate Elders exit.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_sinsearach_gate_frosty_elders_physical_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-sinsearach-gate-choice-permutation-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-sinsearach-gate-frosty-elders-physical-qa"
                 frosty-elders)

# Exercise Frosty-left's Later edge, fare refusal, guard reply, and same-map return.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_sinsearach_gate_frosty_later_physical_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-sinsearach-gate-choice-permutation-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-sinsearach-gate-frosty-later-physical-qa"
                 frosty-later)

# Start a fresh Scene-9 checkpoint, walk into record 230, and follow the Later
# and Yes choices through the 1,000-nuyen short-wallet result.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_sinsearach_gate_fare_physical_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-sinsearach-gate-fare-physical-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-sinsearach-gate-fare-physical-entry-qa")

# Follow the same gate collision route with exact 1,000-nuyen funds and verify
# the paid flight's typed fade and Scene-6 default-profile arrival.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_sinsearach_gate_paid_physical_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-sinsearach-gate-paid-physical-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-sinsearach-gate-paid-physical-entry-qa")

# Walk into the quest-gated Owlfeather lodge through Scene-6 record 193 and
# verify the ROM title service opens its Lua dialogue and portrait.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_owlfeather_physical_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-owlfeather-physical-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-owlfeather-physical-entry-qa")

# Walk into Owlfeather's lodge after Aragorn is found, verify trigger 4's
# returned-brother dialogue graph, and confirm its same-map trigger tail.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_owlfeather_return_followup_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-owlfeather-return-followup-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-owlfeather-return-followup-qa")

# Exercise Owlfeather's search follow-up after trigger 2, then take the
# ROM's Later choice and verify the two farewell pages return to Scene 6.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_owlfeather_search_followup_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-owlfeather-search-followup-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-owlfeather-search-followup-qa")

# With the Inn clue absent, record 193 must skip Owlfeather's indexed dialogue
# service and follow the ROM event-table destination into scene 13.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_owlfeather_closed_gate_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-owlfeather-closed-gate-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-owlfeather-closed-gate-qa")

# Set Ilene's story flag with no runner marker 7; the Scene-13 selector must
# select its conditional actor-list entry after the field event-table route.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_owlfeather_ilene_gate_script_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-owlfeather-ilene-gate-script-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-owlfeather-ilene-gate-script-qa")

# Check the two information-only choices on Owlfeather's first prompt, including
# their source farewell pages and same-map return without setting story bit 2.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_owlfeather_opening_land_choice_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-owlfeather-opening-land-choice-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-owlfeather-opening-land-choice-qa")

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_owlfeather_opening_council_choice_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-owlfeather-opening-council-choice-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-owlfeather-opening-council-choice-qa")

# Walk into Red Buffalo Woman's lodge through Scene-6 record 194 and verify
# title service 18 gates the gift on story bit 17, then updates its source flags.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_red_buffalo_physical_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-red-buffalo-physical-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-red-buffalo-physical-entry-qa")

# Reach the same Scene-6 collision through ordinary Up with the Ritual of
# Binding gate clear, select More with ordinary B, follow the ROM's first
# Harlequin topic chain, and verify the no-Ito return to the source map.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_red_buffalo_no_gift_more_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-red-buffalo-no-gift-more-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-red-buffalo-no-gift-more-qa")

# Enter the ordinary field terminal through Scene-0 record 62/event 31,
# choose Vid-Phone and Captain Quinton, then verify return to the menu.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_vid_phone_physical_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-vid-phone-physical-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-vid-phone-physical-entry-qa")

# Run Agira Tetsumi's actual repeat-call Lua graph through the production
# FieldSceneRuntime building purchase service for ROM commands 0xEB/0xEC.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_agira_purchase_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-agira-purchase-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-agira-purchase-qa")

# The Ares title-only mode-text prompt is a separate presenter from the
# Stoker/NPC route. This diagnostic dump exercises its source-selected text,
# shared text wells, and no-button composition without fabricating a live
# field-event trigger.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_mode_text_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-mode-text-dump introduction
                 "${CMAKE_CURRENT_BINARY_DIR}/field-mode-text-qa/introduction/actual.bmp")

# Door and Security Terminal object prompts use the shared dialogue frame and
# the same source-timed A/B/C prompt controller as NPC and mode text.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_interaction_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-interaction-dump maglock-choices
                 "${CMAKE_CURRENT_BINARY_DIR}/field-interaction-qa/maglock-choices/actual.bmp")

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_security_terminal_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-interaction-dump security-terminal
                 "${CMAKE_CURRENT_BINARY_DIR}/field-interaction-qa/security-terminal/actual.bmp")

# Scene 26 collision records 124-125 contain the signed event-0x18 Security
# Terminal region. Start at the source-coordinate pre-trigger checkpoint
# (0x1A00,0x0500), approach with ordinary Up input, show both choices, and Walk
# Away. Descriptor-spawn exploration reaches the event-0x1D elevator and then
# the A2/event-2 electromagnetic-lock introduction; its action result and the
# path from there to the D8 terminal remain unverified.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_security_terminal_physical_entry_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-security-terminal-physical-entry-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-security-terminal-physical-entry-qa")

# Enter scene 26 at its real map descriptor spawn, take the event-0x1D elevator
# back to the current floor, use an active-party passkey at both maglocks, and
# follow the collision map with ordinary input to the D8 Security Terminal.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_scene26_maglock_descriptor_route_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene26-maglock-descriptor-route-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/scene26-maglock-descriptor-route-qa")

# Keep one FieldSceneRuntime alive across the normal scene-2 event-1 handoff,
# the physical scene-26 route, and the D8 Security Terminal result. This checks
# that the floor selected at 0x167AE survives traversal into 0x20EC2. Only the
# passkey, Electronics skill, and PRNG result are QA fixtures.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_scene26_event1_terminal_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-scene26-event1-terminal-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/scene26-event1-terminal-qa")

# Ares mode 2/event 11 must pass through the generic 30-frame prompt before
# entering its modal service menu. This captures category/item selection,
# insufficient funds, default-No/Yes confirmation, ordinary and E-coded
# purchases, sale/refund (including equipped-weapon ammo cleanup and a 30-frame
# unarmed HUD hold), protected-item feedback, and full-screen return.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_shop_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-shop-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-shop-ares-template-qa")

# Exercise both ROM 0x11950 branches. The normal field smoke record has bit 0
# set; the explicit empty fixture drives the zero-word branch and NONE text.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_cyberware_populated_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-cyberware-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-cyberware-populated/actual.bmp")

add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_cyberware_empty_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-cyberware-empty-qa
                 --field-cyberware-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-cyberware-empty/actual.bmp")

# ROM 0x119CE posture focus: Up/Down on every command row, Left/Right and
# clamping, 0x25 audio requests, static hold, exact redraw, and field return.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_posture_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-posture-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-posture-qa.bmp")

# Emulator routes e3/e4: root Start keeps the menu through P+2, fades it to
# black at P+15, holds black through P+99, and restores the field at P+112.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_command_overview_close_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-command-overview-close-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-command-overview-close-qa")

# Gator's Mana Zap force/posture action drives the source special-action bar
# path and the C8AE0/D4540 totem modifier. Keep its pixels checked separately
# from the default Samurai posture path.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_spell_combat_bar_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-archetype gator
                 --field-spell-action-bars-qa
                 --field-posture-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-spell-combat-bar-qa/actual.bmp")

# Carry every source Joshua/recruited profile through live command-menu
# posture and Equip inputs. The QA checks formula-backed Atk/Def pixels before
# and after equipping a source weapon, then writes complete host frames.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_profile_combat_bar_permutation_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-profile-combat-bar-permutation-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-profile-combat-bars")

# Render each source class/race preset through the view-only field grid while
# sweeping every cursor cell; compare visible numeric glyphs with the raw
# source record and ensure the command route cannot spend Karma.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_profile_attributes_skills_permutation_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-profile-attributes-skills-permutation-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-profile-attributes-skills")

# The page-5 A route has two source branches. Exercise the fallback with
# Samurai's unmodified source record (class 2, +0x7F = 0); the separate spell
# test uses Gator Shaman's source record. These are runtime regression
# artifacts, not independent Genesis goldens.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_magic_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-archetype samurai
                 --field-magic-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-magic-nonmagic-qa")

# Pixel-check the same fallback with Joshua's Decker template against the
# supplied emulator crop and a headless GPGX frame. The posture row is an
# approved port deviation and is asserted separately by this QA route.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_magic_reference_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-archetype decker
                 --field-magic-reference-qa
                 "${CMAKE_CURRENT_SOURCE_DIR}/tests/qa/fixtures"
                 --field-magic-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-magic-reference-qa")

# Drive every non-caster source profile through the fallback Defense page with
# zero, one, and two other caster records; compare both rendered rows to the
# separate raw-ROM expectation. These are Qt regression captures, not Genesis
# visual goldens.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_magic_defense_profile_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-archetype samurai
                 --field-magic-defense-profile-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-magic-defense-profiles")

# This route preserves the Gator field composition's typed magic gate/table
# and walks the spell panel, live selection, four cursor phases, and return.
# Its snapshots are Qt regression artifacts, not independent Genesis goldens.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_magic_spell_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-archetype gator
                 --field-magic-spell-dump
                 "${CMAKE_CURRENT_BINARY_DIR}/field-magic-spell-qa")

add_executable(shadowrun_ghidra_magic_menu_conversion_test
    ../tests/menus/magic_menu_conversion_test.cpp
)
target_link_libraries(shadowrun_ghidra_magic_menu_conversion_test
    PRIVATE shadowrun_ghidra_conversion_runtime)
add_test(NAME shadowrun_ghidra_magic_menu_conversion
         COMMAND shadowrun_ghidra_magic_menu_conversion_test)

add_executable(shadowrun_ghidra_pocket_secretary_menu_conversion_test
    ../tests/menus/pocket_secretary_menu_conversion_test.cpp
)
target_link_libraries(shadowrun_ghidra_pocket_secretary_menu_conversion_test
    PRIVATE shadowrun_ghidra_conversion_runtime)
add_test(NAME shadowrun_ghidra_pocket_secretary_menu_conversion
         COMMAND shadowrun_ghidra_pocket_secretary_menu_conversion_test)

# Keep the source-state and arithmetic contract in the same CTest suite as
# the executable walk. The Qt QA test proves wiring/pixels; this leaf test
# proves selector wrap, cancellation, equipment/ammo math, discard gates, and
# typed transfer without making the Qt presenter the oracle for the rules.
add_executable(shadowrun_ghidra_inventory_action_conversion_test
    ../tests/menus/inventory_action_conversion_test.cpp
)
target_link_libraries(shadowrun_ghidra_inventory_action_conversion_test
    PRIVATE shadowrun_ghidra_conversion_runtime)
add_test(NAME shadowrun_ghidra_inventory_action_conversion
         COMMAND shadowrun_ghidra_inventory_action_conversion_test)

add_executable(shadowrun_ghidra_first_aid_conversion_test
    ../tests/menus/first_aid_conversion_test.cpp
)
target_link_libraries(shadowrun_ghidra_first_aid_conversion_test
    PRIVATE shadowrun_ghidra_conversion_runtime)
target_compile_definitions(shadowrun_ghidra_first_aid_conversion_test
    PRIVATE
        SHADOWRUN_US_ROM_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../input/shadowrun_genesis_us.bin")
add_test(NAME shadowrun_ghidra_first_aid_conversion
         COMMAND shadowrun_ghidra_first_aid_conversion_test)

add_executable(shadowrun_ghidra_field_clips_menu_runtime_test
    tests/field/field_clips_menu_runtime_test.cpp
    src/field/field_clips_menu_runtime.cpp
)
target_include_directories(shadowrun_ghidra_field_clips_menu_runtime_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
target_link_libraries(shadowrun_ghidra_field_clips_menu_runtime_test
    PRIVATE shadowrun_ghidra_conversion_runtime)
add_test(NAME shadowrun_ghidra_field_clips_menu_runtime
         COMMAND shadowrun_ghidra_field_clips_menu_runtime_test)

add_executable(shadowrun_ghidra_attributes_skills_menu_runtime_test
    tests/menus/attributes_skills_menu_runtime_test.cpp
    src/menus/attributes_skills_menu_runtime.cpp
)
target_include_directories(shadowrun_ghidra_attributes_skills_menu_runtime_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
target_link_libraries(shadowrun_ghidra_attributes_skills_menu_runtime_test
    PRIVATE shadowrun_ghidra_conversion_runtime)
add_test(NAME shadowrun_ghidra_attributes_skills_menu_runtime
         COMMAND shadowrun_ghidra_attributes_skills_menu_runtime_test)

# Keep the ROM-derived selected-cell and cyberware modifier rules in the Qt
# CTest suite as well as the full-screen presenter walk.
add_executable(shadowrun_ghidra_cyberware_detail_conversion_test
    ../tests/menus/cyberware_detail_conversion_test.cpp
)
target_link_libraries(shadowrun_ghidra_cyberware_detail_conversion_test
    PRIVATE shadowrun_ghidra_conversion_runtime)
add_test(NAME shadowrun_ghidra_cyberware_detail_conversion
         COMMAND shadowrun_ghidra_cyberware_detail_conversion_test)

add_executable(shadowrun_ghidra_field_party_roster_runtime_test
    tests/field/field_party_roster_runtime_test.cpp
    src/field/field_party_roster_runtime.cpp
)
target_include_directories(shadowrun_ghidra_field_party_roster_runtime_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
target_link_libraries(shadowrun_ghidra_field_party_roster_runtime_test
    PRIVATE shadowrun_ghidra_conversion_runtime)
add_test(NAME shadowrun_ghidra_field_party_roster_runtime
         COMMAND shadowrun_ghidra_field_party_roster_runtime_test)

add_executable(shadowrun_ghidra_genesis_image_compositor_test
    tests/rendering/genesis_image_compositor_test.cpp
    src/rendering/genesis_image_compositor.cpp
)
target_include_directories(shadowrun_ghidra_genesis_image_compositor_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
set_target_properties(shadowrun_ghidra_genesis_image_compositor_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_link_libraries(shadowrun_ghidra_genesis_image_compositor_test
    PRIVATE Qt6::Gui)
add_test(NAME shadowrun_ghidra_genesis_image_compositor
         COMMAND shadowrun_ghidra_genesis_image_compositor_test)

add_executable(shadowrun_ghidra_vdp_rendering_helpers_test
    tests/rendering/vdp_rendering_helpers_test.cpp
    src/rendering/vdp_sprite_limits.cpp
    src/rendering/vdp_frame_latch.cpp
)
target_include_directories(shadowrun_ghidra_vdp_rendering_helpers_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
set_target_properties(shadowrun_ghidra_vdp_rendering_helpers_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
add_test(NAME shadowrun_ghidra_vdp_rendering_helpers
         COMMAND shadowrun_ghidra_vdp_rendering_helpers_test)

add_executable(shadowrun_ghidra_vdp_model_test
    tests/rendering/vdp_model_test.cpp
    src/rendering/vdp_model.cpp
    src/rendering/genesis_image_compositor.cpp
)
target_include_directories(shadowrun_ghidra_vdp_model_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
set_target_properties(shadowrun_ghidra_vdp_model_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_link_libraries(shadowrun_ghidra_vdp_model_test PRIVATE Qt6::Gui)
add_test(NAME shadowrun_ghidra_vdp_model
         COMMAND shadowrun_ghidra_vdp_model_test)
set_tests_properties(shadowrun_ghidra_vdp_model PROPERTIES
    ENVIRONMENT "SRX_HEADLESS=1;QT_QPA_PLATFORM=offscreen;SDL_AUDIODRIVER=dummy")

add_executable(shadowrun_ghidra_plane_streaming_parity_test
    tests/rendering/plane_streaming_parity_test.cpp
    src/field/field_map_composition.cpp
    src/rendering/genesis_image_compositor.cpp
    src/rendering/vdp_model.cpp
    src/rendering/plane_streamer.cpp
)
target_include_directories(shadowrun_ghidra_plane_streaming_parity_test
    PRIVATE
        ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS}
        "${CMAKE_CURRENT_SOURCE_DIR}/../include")
set_target_properties(shadowrun_ghidra_plane_streaming_parity_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_compile_definitions(shadowrun_ghidra_plane_streaming_parity_test PRIVATE
    SHADOWRUN_FIELD_MAP_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    SHADOWRUN_US_ROM_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../input/shadowrun_genesis_us.bin")
target_link_libraries(shadowrun_ghidra_plane_streaming_parity_test
    PRIVATE shadowrun_ghidra_conversion_runtime Qt6::Gui)
add_test(NAME shadowrun_ghidra_plane_streaming_parity
         COMMAND shadowrun_ghidra_plane_streaming_parity_test)
set_tests_properties(shadowrun_ghidra_plane_streaming_parity PROPERTIES
    ENVIRONMENT "SRX_HEADLESS=1;QT_QPA_PLATFORM=offscreen;SDL_AUDIODRIVER=dummy")

add_executable(shadowrun_ghidra_bmp_alpha_load_test
    tests/rendering/bmp_alpha_load_test.cpp
)
set_target_properties(shadowrun_ghidra_bmp_alpha_load_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_compile_definitions(shadowrun_ghidra_bmp_alpha_load_test PRIVATE
    SHADOWRUN_GHIDRA_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets")
target_link_libraries(shadowrun_ghidra_bmp_alpha_load_test
    PRIVATE Qt6::Gui)
add_test(NAME shadowrun_ghidra_bmp_alpha_load
         COMMAND shadowrun_ghidra_bmp_alpha_load_test)

add_executable(shadowrun_ghidra_field_command_overview_bridge_test
    tests/field/field_command_overview_bridge_test.cpp
    src/field/field_command_overview_bridge.cpp
)
target_include_directories(shadowrun_ghidra_field_command_overview_bridge_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
target_link_libraries(shadowrun_ghidra_field_command_overview_bridge_test
    PRIVATE shadowrun_ghidra_conversion_runtime)
add_test(NAME shadowrun_ghidra_field_command_overview_bridge
         COMMAND shadowrun_ghidra_field_command_overview_bridge_test)

add_executable(shadowrun_ghidra_field_menu_text_catalog_test
    tests/field/field_menu_text_catalog_test.cpp
    src/field/field_menu_text_catalog.cpp
)
target_include_directories(shadowrun_ghidra_field_menu_text_catalog_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
target_compile_definitions(shadowrun_ghidra_field_menu_text_catalog_test PRIVATE
    SHADOWRUN_GHIDRA_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    SHADOWRUN_GAMEPLAY_SCRIPT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/scripts")
target_link_libraries(shadowrun_ghidra_field_menu_text_catalog_test
    PRIVATE shadowrun_gameplay_script_runtime
            shadowrun_ghidra_conversion_runtime)
add_test(NAME shadowrun_ghidra_field_menu_text_catalog
         COMMAND shadowrun_ghidra_field_menu_text_catalog_test)

add_executable(shadowrun_ghidra_dialogue_panel_test
    tests/dialogue/dialogue_panel_test.cpp
    src/dialogue/dialogue_panel.cpp
    src/dialogue/dialogue_panel_presenter.cpp
    src/rendering/genesis_image_compositor.cpp
)
set_target_properties(shadowrun_ghidra_dialogue_panel_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_include_directories(shadowrun_ghidra_dialogue_panel_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
target_compile_definitions(shadowrun_ghidra_dialogue_panel_test PRIVATE
    SHADOWRUN_GHIDRA_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    SHADOWRUN_GAMEPLAY_SCRIPT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/scripts")
target_link_libraries(shadowrun_ghidra_dialogue_panel_test
    PRIVATE shadowrun_gameplay_script_runtime
            shadowrun_ghidra_conversion_runtime
            Qt6::Gui)
add_test(NAME shadowrun_ghidra_dialogue_panel
         COMMAND shadowrun_ghidra_dialogue_panel_test)

add_executable(shadowrun_ghidra_field_dialogue_runtime_test
    tests/dialogue/field_dialogue_runtime_test.cpp
    src/dialogue/field_dialogue_runtime.cpp
    src/dialogue/dialogue_panel_presenter.cpp
    src/dialogue/dialogue_panel.cpp
    src/rendering/genesis_image_compositor.cpp
)
target_include_directories(shadowrun_ghidra_field_dialogue_runtime_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
set_target_properties(shadowrun_ghidra_field_dialogue_runtime_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_compile_definitions(shadowrun_ghidra_field_dialogue_runtime_test PRIVATE
    SHADOWRUN_QT_QA_DRIVER=1
    SHADOWRUN_GHIDRA_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    SHADOWRUN_GAMEPLAY_SCRIPT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/scripts")
target_link_libraries(shadowrun_ghidra_field_dialogue_runtime_test
    PRIVATE shadowrun_gameplay_script_runtime
            shadowrun_ghidra_conversion_runtime Qt6::Gui)
add_test(NAME shadowrun_ghidra_field_dialogue_runtime
         COMMAND shadowrun_ghidra_field_dialogue_runtime_test)

add_executable(shadowrun_vid_phone_visual_test
    tests/dialogue/vid_phone_visual_test.cpp
    src/dialogue/field_dialogue_runtime.cpp
    src/dialogue/dialogue_panel_presenter.cpp
    src/dialogue/dialogue_panel.cpp
    src/rendering/genesis_image_compositor.cpp)
target_include_directories(shadowrun_vid_phone_visual_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
set_target_properties(shadowrun_vid_phone_visual_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_compile_definitions(shadowrun_vid_phone_visual_test PRIVATE
    SHADOWRUN_GHIDRA_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    SHADOWRUN_GAMEPLAY_SCRIPT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/scripts")
target_link_libraries(shadowrun_vid_phone_visual_test
    PRIVATE shadowrun_gameplay_script_runtime
            shadowrun_ghidra_conversion_runtime Qt6::Gui)
add_test(NAME shadowrun_vid_phone_visual_qa
         COMMAND shadowrun_vid_phone_visual_test
                 "${CMAKE_CURRENT_BINARY_DIR}/vid-phone-visual-qa")

add_executable(shadowrun_ghidra_field_mode_text_runtime_test
    tests/field/field_mode_text_runtime_test.cpp
    src/field/field_mode_text_runtime.cpp
    src/dialogue/dialogue_panel_presenter.cpp
    src/dialogue/dialogue_panel.cpp
    src/rendering/genesis_image_compositor.cpp
)
target_include_directories(shadowrun_ghidra_field_mode_text_runtime_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
set_target_properties(shadowrun_ghidra_field_mode_text_runtime_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_compile_definitions(shadowrun_ghidra_field_mode_text_runtime_test PRIVATE
    SHADOWRUN_GHIDRA_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    SHADOWRUN_GAMEPLAY_SCRIPT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/scripts")
target_link_libraries(shadowrun_ghidra_field_mode_text_runtime_test
    PRIVATE shadowrun_ghidra_conversion_runtime
            shadowrun_gameplay_script_runtime Qt6::Gui)
add_test(NAME shadowrun_ghidra_field_mode_text_runtime
         COMMAND shadowrun_ghidra_field_mode_text_runtime_test)

add_executable(shadowrun_ghidra_field_interaction_runtime_test
    tests/field/field_interaction_runtime_test.cpp
    src/field/field_interaction_runtime.cpp
    src/dialogue/dialogue_panel_presenter.cpp
    src/dialogue/dialogue_panel.cpp
    src/rendering/genesis_image_compositor.cpp
)
target_include_directories(shadowrun_ghidra_field_interaction_runtime_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
set_target_properties(shadowrun_ghidra_field_interaction_runtime_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_compile_definitions(shadowrun_ghidra_field_interaction_runtime_test PRIVATE
    SHADOWRUN_QT_QA_DRIVER=1
    SHADOWRUN_GHIDRA_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
    SHADOWRUN_GAMEPLAY_SCRIPT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../gameplay/scripts")
target_link_libraries(shadowrun_ghidra_field_interaction_runtime_test
    PRIVATE shadowrun_gameplay_script_runtime
            shadowrun_ghidra_conversion_runtime Qt6::Gui)
add_test(NAME shadowrun_ghidra_field_interaction_runtime
         COMMAND shadowrun_ghidra_field_interaction_runtime_test)

add_executable(shadowrun_ghidra_field_elevator_selector_runtime_test
    tests/field/elevator_selector_runtime_test.cpp
    src/field/elevator_selector_runtime.cpp
)
target_include_directories(shadowrun_ghidra_field_elevator_selector_runtime_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
set_target_properties(shadowrun_ghidra_field_elevator_selector_runtime_test
    PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
add_test(NAME shadowrun_ghidra_field_elevator_selector_runtime
         COMMAND shadowrun_ghidra_field_elevator_selector_runtime_test)

if (WIN32)
    find_program(SHADOWRUN_GHIDRA_QT_WINDEPLOYQT
        NAMES windeployqt windeployqt.exe
        HINTS "${CMAKE_PREFIX_PATH}/bin")
    if (SHADOWRUN_GHIDRA_QT_WINDEPLOYQT)
        # The installed Qt MinGW kit supplies release Qt libraries and the
        # release qwindows platform plugin even for a Debug application build.
        # CMAKE_BUILD_TYPE describes our symbols, not the Qt ABI selected by
        # find_package(Qt6).
        set(SHADOWRUN_GHIDRA_QT_DEPLOY_CONFIGURATION --release)
        foreach(SHADOWRUN_GHIDRA_QT_DEPLOY_TARGET IN ITEMS
                shadowrun_ghidra_conversion_qt
                shadowrun_ghidra_conversion_qt_qa
                shadowrun_frame_debug_server_test)
            add_custom_command(TARGET ${SHADOWRUN_GHIDRA_QT_DEPLOY_TARGET} POST_BUILD
                COMMAND "${SHADOWRUN_GHIDRA_QT_WINDEPLOYQT}"
                        ${SHADOWRUN_GHIDRA_QT_DEPLOY_CONFIGURATION}
                        --no-translations --no-compiler-runtime
                        "$<TARGET_FILE:${SHADOWRUN_GHIDRA_QT_DEPLOY_TARGET}>"
                COMMENT "Deploying Qt 6 ${CMAKE_BUILD_TYPE} runtime beside ${SHADOWRUN_GHIDRA_QT_DEPLOY_TARGET}"
                VERBATIM)
            set(SHADOWRUN_GHIDRA_QT_OFFSCREEN_PLUGIN
                "${CMAKE_PREFIX_PATH}/plugins/platforms/qoffscreen.dll")
            if (EXISTS "${SHADOWRUN_GHIDRA_QT_OFFSCREEN_PLUGIN}")
                add_custom_command(TARGET ${SHADOWRUN_GHIDRA_QT_DEPLOY_TARGET} POST_BUILD
                    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                            "${SHADOWRUN_GHIDRA_QT_OFFSCREEN_PLUGIN}"
                            "$<TARGET_FILE_DIR:${SHADOWRUN_GHIDRA_QT_DEPLOY_TARGET}>/platforms/qoffscreen.dll"
                    COMMENT "Deploying Qt offscreen platform for headless replay"
                    VERBATIM)
            endif()
        endforeach()
    endif()

    get_filename_component(SHADOWRUN_GHIDRA_QT_COMPILER_BIN
        "${CMAKE_CXX_COMPILER}" DIRECTORY)
    foreach(SHADOWRUN_GHIDRA_QT_RUNTIME_DLL
            libstdc++-6.dll libgcc_s_seh-1.dll libwinpthread-1.dll)
        foreach(SHADOWRUN_GHIDRA_QT_DEPLOY_TARGET IN ITEMS
                shadowrun_ghidra_conversion_qt
                shadowrun_ghidra_conversion_qt_qa
                shadowrun_frame_debug_server_test)
            add_custom_command(TARGET ${SHADOWRUN_GHIDRA_QT_DEPLOY_TARGET} POST_BUILD
                COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                        "${SHADOWRUN_GHIDRA_QT_COMPILER_BIN}/${SHADOWRUN_GHIDRA_QT_RUNTIME_DLL}"
                        "$<TARGET_FILE_DIR:${SHADOWRUN_GHIDRA_QT_DEPLOY_TARGET}>/${SHADOWRUN_GHIDRA_QT_RUNTIME_DLL}"
                COMMENT "Deploying matching MSYS2 runtime ${SHADOWRUN_GHIDRA_QT_RUNTIME_DLL}"
                VERBATIM)
        endforeach()
    endforeach()
    # Pre-RUNTIME_OUTPUT_DIRECTORY builds left a copy under qt_runtime/ that
    # ninja no longer updates. Remove it so a rebuild cannot launch the stale
    # binary.
    add_custom_command(TARGET shadowrun_ghidra_conversion_qt POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E rm -f
                "${CMAKE_CURRENT_BINARY_DIR}/shadowrun_ghidra_conversion_qt.exe"
        COMMENT "Removing leftover qt_runtime copy of the conversion frontend"
        VERBATIM)
endif()

add_executable(shadowrun_ghidra_shop_menu_runtime_test
    tests/menus/shop_menu_runtime_test.cpp
    src/menus/shop_menu_runtime.cpp
)
target_include_directories(shadowrun_ghidra_shop_menu_runtime_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
target_link_libraries(shadowrun_ghidra_shop_menu_runtime_test
    PRIVATE shadowrun_ghidra_conversion_runtime)
add_test(NAME shadowrun_ghidra_shop_menu_runtime
         COMMAND shadowrun_ghidra_shop_menu_runtime_test)

# Keep the native ammo/spawn contracts in the Qt CTest suite too. The field
# action dump proves the live A-button wiring; these tests guard the typed
# source tables and ammo/paired-slot ordering independently of the presenter.
foreach(SHADOWRUN_GHIDRA_ENTITY_TEST IN ITEMS
        entity_combat entity_service_target entity_transition
        entity_animation_spawn_probe entity_animation_player_action
        entity_delay entity_proximity_collision movement_metric)
    add_executable(shadowrun_ghidra_${SHADOWRUN_GHIDRA_ENTITY_TEST}_test
        ../tests/entities/${SHADOWRUN_GHIDRA_ENTITY_TEST}_conversion_test.cpp
    )
    if(SHADOWRUN_GHIDRA_ENTITY_TEST STREQUAL "entity_combat")
        target_link_libraries(
            shadowrun_ghidra_${SHADOWRUN_GHIDRA_ENTITY_TEST}_test
            PRIVATE shadowrun_gameplay_script_runtime)
    else()
        target_link_libraries(
            shadowrun_ghidra_${SHADOWRUN_GHIDRA_ENTITY_TEST}_test
            PRIVATE shadowrun_ghidra_conversion_modules)
    endif()
    if(SHADOWRUN_GHIDRA_ENTITY_TEST STREQUAL "movement_metric")
        target_compile_definitions(
            shadowrun_ghidra_${SHADOWRUN_GHIDRA_ENTITY_TEST}_test
            PRIVATE SHADOWRUN_GHIDRA_ASSET_ROOT="${CMAKE_SOURCE_DIR}/../assets")
    endif()
    add_test(NAME shadowrun_ghidra_${SHADOWRUN_GHIDRA_ENTITY_TEST}
             COMMAND shadowrun_ghidra_${SHADOWRUN_GHIDRA_ENTITY_TEST}_test)
endforeach()

# ROM 0x5A62 defines the entity projection culling window.
add_executable(shadowrun_ghidra_entity_projection_conversion_test
    ../tests/entities/entity_projection_conversion_test.cpp
)
target_link_libraries(shadowrun_ghidra_entity_projection_conversion_test
    PRIVATE shadowrun_ghidra_conversion_modules)
add_test(NAME shadowrun_ghidra_entity_projection_conversion
         COMMAND shadowrun_ghidra_entity_projection_conversion_test)

add_executable(shadowrun_ghidra_movement_mode_transition_test
    ../tests/entities/movement_mode_transition_conversion_test.cpp
)
target_link_libraries(shadowrun_ghidra_movement_mode_transition_test
    PRIVATE shadowrun_ghidra_conversion_modules)
add_test(NAME shadowrun_ghidra_movement_mode_transition
         COMMAND shadowrun_ghidra_movement_mode_transition_test)

# Verify source field, menu, combat, and spell events reach their extracted
# assets, the FLAC decoder loads them, and mapped events start on the host
# output. Unknown, silent, or lifecycle-unresolved commands stay unmapped.
add_executable(shadowrun_ghidra_audio_playback_test
    tests/audio/audio_playback_test.cpp
    src/audio/audio_playback.cpp
    src/audio/qt_audio_sink.cpp
    ${SHADOWRUN_GHIDRA_AUDIO_CORE_SOURCES}
)
target_include_directories(shadowrun_ghidra_audio_playback_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS})
set_target_properties(shadowrun_ghidra_audio_playback_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_compile_definitions(shadowrun_ghidra_audio_playback_test PRIVATE
    SHADOWRUN_GHIDRA_AUDIO_MENU_RESOURCE_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/menu/menu-024.flac"
    SHADOWRUN_GHIDRA_AUDIO_FIELD_EFFECT_016_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/field/effect-016.flac"
    SHADOWRUN_GHIDRA_AUDIO_RESOURCE_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/sound-effects/resource-037.flac"
    SHADOWRUN_GHIDRA_AUDIO_SPELL_EVENT_32_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/sound-effects/resource-050.flac"
    SHADOWRUN_GHIDRA_AUDIO_SPELL_EVENT_34_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/sound-effects/resource-052.flac"
    SHADOWRUN_GHIDRA_AUDIO_SPELL_EVENT_35_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/sound-effects/resource-053.flac"
    SHADOWRUN_GHIDRA_AUDIO_SPELL_EVENT_37_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/sound-effects/resource-055.flac"
    SHADOWRUN_GHIDRA_AUDIO_SPELL_EVENT_3A_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/sound-effects/resource-058.flac"
    SHADOWRUN_GHIDRA_AUDIO_PASSKEY_RESOURCE_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/sound-effects/resource-075.flac"
    SHADOWRUN_GHIDRA_AUDIO_ACTION_RESOURCE_076_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/sound-effects/resource-076.flac"
    SHADOWRUN_GHIDRA_AUDIO_TARGET_RESOURCE_077_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/sound-effects/resource-077.flac"
    SHADOWRUN_GHIDRA_AUDIO_TARGET_RESOURCE_078_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/sound-effects/resource-078.flac"
    SHADOWRUN_GHIDRA_AUDIO_SPAWN_RESOURCE_028_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/sound-effects/resource-028.flac"
    SHADOWRUN_GHIDRA_AUDIO_SPAWN_RESOURCE_029_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/sound-effects/resource-029.flac"
    SHADOWRUN_GHIDRA_AUDIO_SPAWN_RESOURCE_030_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/sound-effects/resource-030.flac"
    SHADOWRUN_GHIDRA_AUDIO_SPAWN_RESOURCE_063_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/sound-effects/resource-063.flac"
    SHADOWRUN_GHIDRA_AUDIO_SPAWN_RESOURCE_074_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/sound-effects/resource-074.flac"
    SHADOWRUN_GHIDRA_AUDIO_SPAWN_RESOURCE_081_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/sound-effects/resource-081.flac"
    SHADOWRUN_GHIDRA_AUDIO_BOOT_SHOCK_SEQUENCE_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/intro/sega-logo-shock-sequence.flac"
    SHADOWRUN_GHIDRA_AUDIO_TITLE_LOGO_SEQUENCE_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/intro/shadowrun-logo-reveal-sequence.flac"
    SHADOWRUN_GHIDRA_AUDIO_TITLE_THEME_RESOURCE_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/music/resource-000.flac"
    SHADOWRUN_GHIDRA_AUDIO_INTRO_STAGE_1_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/intro/title-stage-1.flac"
    SHADOWRUN_GHIDRA_AUDIO_INTRO_STAGE_3_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../../assets/audio/intro/title-stage-3.flac")
target_compile_definitions(shadowrun_ghidra_audio_playback_test PRIVATE
    SHADOWRUN_GHIDRA_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets")
target_link_libraries(shadowrun_ghidra_audio_playback_test
    PRIVATE shadowrun_ghidra_conversion_runtime Qt6::Core Qt6::Multimedia)
# Runs headless through the null and WAV sinks; no audio device needed.
add_test(NAME shadowrun_ghidra_audio_playback
         COMMAND shadowrun_ghidra_audio_playback_test)

# Mixer / GEMS-layer unit tests: determinism, 735-sample frames, loop points,
# release ramp, voice stealing, 0x53126 fade timeline, gates.
add_executable(shadowrun_ghidra_audio_mixer_test
    tests/audio/audio_mixer_test.cpp
    ${SHADOWRUN_GHIDRA_AUDIO_CORE_SOURCES}
    ../src/core/timing_conversion.cpp)
target_include_directories(shadowrun_ghidra_audio_mixer_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS}
            "${CMAKE_CURRENT_SOURCE_DIR}/../include")
set_target_properties(shadowrun_ghidra_audio_mixer_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_compile_definitions(shadowrun_ghidra_audio_mixer_test PRIVATE
    SHADOWRUN_GHIDRA_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets")
add_test(NAME shadowrun_ghidra_audio_mixer
         COMMAND shadowrun_ghidra_audio_mixer_test)

# Live output core (LiveAudioSink: PcmQueue + push-mode flush + op 0x16
# discard) driven by a device model of Qt 6.9's WASAPI push sink: a ring
# buffer sized by setBufferSize, drained by a render clock, stop() that
# drains in the background, reset() that joins the render thread. Verifies
# what the listener hears across an opening Start skip.
add_executable(shadowrun_ghidra_live_audio_sink_test
    tests/audio/live_audio_sink_test.cpp
    ${SHADOWRUN_GHIDRA_AUDIO_CORE_SOURCES}
    ../src/core/timing_conversion.cpp)
target_include_directories(shadowrun_ghidra_live_audio_sink_test
    PRIVATE ${SHADOWRUN_GHIDRA_QT_RUNTIME_INCLUDE_DIRS}
            "${CMAKE_CURRENT_SOURCE_DIR}/../include")
set_target_properties(shadowrun_ghidra_live_audio_sink_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_compile_definitions(shadowrun_ghidra_live_audio_sink_test PRIVATE
    SHADOWRUN_GHIDRA_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../../assets")
add_test(NAME shadowrun_ghidra_live_audio_sink
         COMMAND shadowrun_ghidra_live_audio_sink_test)

# QA-seed FFFC34 bit 13, which the source E7 dialogue action normally writes,
# then enter scene-2/event-7 with ordinary controller movement. This verifies
# the downstream service; it does not exercise the still-unwired E7 dialogue
# route. Capture each modal page, idle hold, one-shot award and clean return.
add_shadowrun_qt_qa_case(shadowrun_ghidra_conversion_qt_field_redmond_vigore_search_qa
                 --assets "${CMAKE_CURRENT_SOURCE_DIR}/../../assets"
                 --field-redmond-vigore-search-qa
                 "${CMAKE_CURRENT_BINARY_DIR}/field-redmond-vigore-search-qa")
