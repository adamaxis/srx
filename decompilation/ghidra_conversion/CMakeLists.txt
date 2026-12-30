cmake_minimum_required(VERSION 3.20)
project(shadowrun_ghidra_conversion LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SHADOWRUN_GHIDRA_QT_FRONTEND
       "Build the separate Qt frontend for the Ghidra conversion project" OFF)

enable_testing()

find_package(Python3 REQUIRED COMPONENTS Interpreter)

# This is an offline source-understanding library, not a game-runtime
# dependency. The leaf contracts remain traceable, but they are built through
# the reviewed behavioral modules in conversion_modules.cmake rather than as
# one undifferentiated export-shaped target.
include(conversion_modules.cmake)

# Pinned, upstream Lua 5.4 source is built as a static C library so both the
# Qt conversion runtime and script-content QA work without a machine-installed
# Lua DLL or a configure-time network dependency.
add_library(shadowrun_lua_5_4_9 STATIC
    third_party/lua-5.4.9/src/lapi.c
    third_party/lua-5.4.9/src/lcode.c
    third_party/lua-5.4.9/src/lctype.c
    third_party/lua-5.4.9/src/ldebug.c
    third_party/lua-5.4.9/src/ldo.c
    third_party/lua-5.4.9/src/ldump.c
    third_party/lua-5.4.9/src/lfunc.c
    third_party/lua-5.4.9/src/lgc.c
    third_party/lua-5.4.9/src/llex.c
    third_party/lua-5.4.9/src/lmem.c
    third_party/lua-5.4.9/src/lobject.c
    third_party/lua-5.4.9/src/lopcodes.c
    third_party/lua-5.4.9/src/lparser.c
    third_party/lua-5.4.9/src/lstate.c
    third_party/lua-5.4.9/src/lstring.c
    third_party/lua-5.4.9/src/ltable.c
    third_party/lua-5.4.9/src/ltm.c
    third_party/lua-5.4.9/src/lundump.c
    third_party/lua-5.4.9/src/lvm.c
    third_party/lua-5.4.9/src/lzio.c
    third_party/lua-5.4.9/src/lauxlib.c
    third_party/lua-5.4.9/src/lbaselib.c
    third_party/lua-5.4.9/src/lmathlib.c
    third_party/lua-5.4.9/src/lstrlib.c
    third_party/lua-5.4.9/src/ltablib.c
    third_party/lua-5.4.9/src/lutf8lib.c
)
target_include_directories(shadowrun_lua_5_4_9 PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua-5.4.9/src")
set_target_properties(shadowrun_lua_5_4_9 PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF)
if (UNIX)
    target_link_libraries(shadowrun_lua_5_4_9 PUBLIC m)
endif()

add_library(shadowrun_gameplay_script_runtime STATIC
    src/scripting/game_script_runtime.cpp
    src/scripting/console_lua_executor.cpp
    src/scripting/cyberdeck_menu_bindings.cpp
    src/scripting/world_content_tsv_loader.cpp)
target_include_directories(shadowrun_gameplay_script_runtime PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/qt_runtime/src/srx_refactor")
target_link_libraries(shadowrun_gameplay_script_runtime
    PUBLIC shadowrun_ghidra_conversion_modules shadowrun_lua_5_4_9)

# This is the Ghidra-conversion runtime composition layer. Its implementation
# stays in src/integration/, but the runner and any future conversion-runtime
# clients link this target directly. It remains outside the native-port CMake
# graph and does not own native game runtime state.
add_library(shadowrun_ghidra_conversion_runtime STATIC
    src/integration/field_session_bootstrap_conversion.cpp
    src/integration/field_session_source_assets_conversion.cpp
    src/integration/field_runtime_coordinator_conversion.cpp
    src/integration/opening_intro_conversion.cpp
    src/integration/recruited_runner_conversation_conversion.cpp
    src/integration/startup_integration_conversion.cpp
)
target_include_directories(shadowrun_ghidra_conversion_runtime PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(shadowrun_ghidra_conversion_runtime
    PUBLIC shadowrun_ghidra_conversion_modules)

# Keep the previous target names as compatibility aliases. The source files
# remain physically separate from the domain conversion sources.
add_library(shadowrun_ghidra_conversion_integration ALIAS
    shadowrun_ghidra_conversion_runtime)
add_library(shadowrun_ghidra_conversion_workbench ALIAS
    shadowrun_ghidra_conversion_runtime)

# Keep the authoritative Lua gameplay and combat suites in CTest alongside
# the native conversion checks. The shell runner supplies Lua paths and the
# required headless/null-audio environment.
if (WIN32)
    # Prefer an installed POSIX environment over Windows' bash app alias. The
    # latter resolves to the WSL launcher on some hosts and exits with
    # "The process has no package identity" when CTest starts it.
    find_program(SRX_LUA_SUITES_BASH_EXECUTABLE
        NAMES bash.exe
        HINTS
            "$ENV{ProgramFiles}/Git/bin"
            "$ENV{ProgramFiles}/Git/usr/bin"
            "C:/Program Files (x86)/Git/bin"
            "C:/msys64/usr/bin"
        NO_DEFAULT_PATH)
endif()
if (NOT SRX_LUA_SUITES_BASH_EXECUTABLE)
    find_program(SRX_LUA_SUITES_BASH_EXECUTABLE NAMES bash bash.exe)
endif()
if (NOT SRX_LUA_SUITES_BASH_EXECUTABLE)
    message(FATAL_ERROR "A Bash executable is required for the Lua gameplay CTest")
endif()
add_test(NAME shadowrun_gameplay_lua_suites
         COMMAND "${SRX_LUA_SUITES_BASH_EXECUTABLE}"
                 "${CMAKE_CURRENT_SOURCE_DIR}/../gameplay/tests_lua/run_lua_suites.sh")
set_tests_properties(shadowrun_gameplay_lua_suites PROPERTIES
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../.."
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SRX_HEADLESS=1;SDL_AUDIODRIVER=dummy")

# Line budgets per area (docs/ARCHITECTURE.md rules 2 and 9): fails when
# shipping or test code grows, or a code file passes 400 lines.
add_test(NAME shadowrun_size_budget
         COMMAND "${Python3_EXECUTABLE}"
                 "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/size_budget.py" --check)

# Structural source coverage is deliberately separate from behavioral QA. The
# checker guards only the committed mapped-routine baseline; the current
# unmapped backlog remains reportable without making the build fail.
add_test(NAME shadowrun_rom_coverage
         COMMAND "${Python3_EXECUTABLE}"
                 "${CMAKE_CURRENT_SOURCE_DIR}/tools/rom_coverage.py"
                 --check)
add_test(NAME shadowrun_rom_coverage_baseline_semantics
         COMMAND "${Python3_EXECUTABLE}"
                 "${CMAKE_CURRENT_SOURCE_DIR}/tests/rom_coverage_test.py")
# The byte-level forensic tool is optional for normal builds and uses the
# Python Capstone package. Register its report and fixture checks when present.
execute_process(
    COMMAND "${Python3_EXECUTABLE}" -c "import capstone"
    RESULT_VARIABLE SRX_CAPSTONE_IMPORT_RESULT
    OUTPUT_QUIET
    ERROR_QUIET
)
if(SRX_CAPSTONE_IMPORT_RESULT EQUAL 0)
    add_test(NAME shadowrun_rom_byte_reachability
             COMMAND "${Python3_EXECUTABLE}"
                     "${CMAKE_CURRENT_SOURCE_DIR}/tools/rom_reachability.py"
                     --check)
    add_test(NAME shadowrun_rom_byte_reachability_semantics
             COMMAND "${Python3_EXECUTABLE}"
                     "${CMAKE_CURRENT_SOURCE_DIR}/tests/rom_reachability_test.py")
    add_test(NAME shadowrun_b3_outside_range_triage_check
             COMMAND "${Python3_EXECUTABLE}"
                     "${CMAKE_CURRENT_SOURCE_DIR}/tests/b3_outside_range_triage_check.py"
                     --check)
endif()

# Research tools, the Ghidra export and notes live in research/. Only the asset
# extractor (needed by SRX_AUTO_EXTRACT_ASSETS) builds by default; none of it
# links into the game. SRX_RESEARCH=ON adds the offline research tools.
option(SRX_RESEARCH "Also build the offline ROM research tools in research/" OFF)
set(SRX_RESEARCH_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../research")
if(SRX_RESEARCH)
    add_executable(shadowrun_ghidra_startup_record_extract
        "${SRX_RESEARCH_ROOT}/tools/extract_startup_record_assets.cpp")
endif()
find_package(ZLIB REQUIRED)
set(SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT
    "${SRX_RESEARCH_ROOT}/asset_import")
add_library(shadowrun_ghidra_asset_import_support STATIC
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/title_intro/boot.cpp"
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/core/compression.cpp"
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/entities/entity_projection.cpp"
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/entities/entity_state.cpp"
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/rendering/graphics_runtime.cpp"
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/title_intro/intro_scene.cpp"
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/core/memory_bus.cpp"
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/core/native_input.cpp"
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/field/native_port.cpp"
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/entities/object_mask.cpp"
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/entities/object_list.cpp"
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/entities/object_update.cpp"
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/rendering/palette.cpp"
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/session/resource_setup.cpp"
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/core/runtime.cpp"
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/session/session.cpp"
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/field/terrain.cpp"
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/audio/z80_transport.cpp"
)
target_include_directories(shadowrun_ghidra_asset_import_support PUBLIC
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/include")
target_link_libraries(shadowrun_ghidra_asset_import_support PRIVATE ZLIB::ZLIB)

add_library(shadowrun_ghidra_asset_import STATIC
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/src/rendering/graphics_import.cpp")
target_include_directories(shadowrun_ghidra_asset_import PUBLIC
    "${SHADOWRUN_ARCHIVED_ASSET_SOURCE_ROOT}/include")
target_link_libraries(shadowrun_ghidra_asset_import
    PUBLIC shadowrun_ghidra_asset_import_support ZLIB::ZLIB)

add_executable(shadowrun_graphics_extract
    "${SRX_RESEARCH_ROOT}/tools/rom_research/graphics_extract.cpp"
    "${SRX_RESEARCH_ROOT}/tools/rom_research/field_mode_profile_import.cpp")
target_include_directories(shadowrun_graphics_extract PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/qt_runtime/src/srx_refactor")
target_compile_definitions(shadowrun_graphics_extract PRIVATE
    SHADOWRUN_MATRIX_APPROACH_FIXTURE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/../gameplay/tests_lua/fixtures/matrix_approach")
target_link_libraries(shadowrun_graphics_extract PRIVATE
    shadowrun_ghidra_asset_import shadowrun_ghidra_asset_import_support
    ZLIB::ZLIB)
add_test(NAME shadowrun_graphics_extract_aircraft_tail_rotor
         COMMAND "${Python3_EXECUTABLE}"
                 "${CMAKE_CURRENT_SOURCE_DIR}/tests/graphics_extract_aircraft_tail_rotor_test.py"
                 "$<TARGET_FILE:shadowrun_graphics_extract>"
                 "${CMAKE_CURRENT_SOURCE_DIR}/../input/shadowrun_genesis_us.bin"
                 "${CMAKE_CURRENT_SOURCE_DIR}/../assets")
add_test(NAME shadowrun_graphics_extract_matrix_approach
         COMMAND "${Python3_EXECUTABLE}"
                 "${SRX_RESEARCH_ROOT}/tools/rom_research/tests/graphics_extract_matrix_approach_test.py"
                 "$<TARGET_FILE:shadowrun_graphics_extract>"
                 "${CMAKE_CURRENT_SOURCE_DIR}/../input/shadowrun_genesis_us.bin"
                 "${CMAKE_CURRENT_SOURCE_DIR}/../gameplay/tests_lua/fixtures/matrix_approach")
add_test(NAME shadowrun_graphics_extract_microtronics_upgrade_palette
         COMMAND "${Python3_EXECUTABLE}"
                 "${SRX_RESEARCH_ROOT}/tools/rom_research/tests/graphics_extract_microtronics_upgrade_palette_test.py"
                 "$<TARGET_FILE:shadowrun_graphics_extract>"
                 "${CMAKE_CURRENT_SOURCE_DIR}/../input/shadowrun_genesis_us.bin")

add_executable(shadowrun_genesis_1728_sprite_test
    "${SRX_RESEARCH_ROOT}/tools/rom_research/tests/field_mode_profile_import_test.cpp"
    "${SRX_RESEARCH_ROOT}/tools/rom_research/field_mode_profile_import.cpp")
target_link_libraries(shadowrun_genesis_1728_sprite_test PRIVATE
    shadowrun_ghidra_asset_import)
add_test(NAME shadowrun_genesis_1728_sprite
         COMMAND shadowrun_genesis_1728_sprite_test)

# Qt presets exist to link the host binary. The workbench presets own the
# per-contract test executables; building those 280 targets here makes a
# "Rebuild All" look finished while shadowrun_ghidra_conversion_qt.exe stays
# stale, and CONFIGURE_DEPENDS re-runs CMake on every ninja invocation.
if (NOT SHADOWRUN_GHIDRA_QT_FRONTEND)
    file(GLOB_RECURSE SHADOWRUN_CONVERSION_TEST_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/*_test.cpp"
    )

    set(shadowrun_ghidra_rom_path_tests
        attributes_skills_profile_permutation
        field_hud_ammo_permutation
        magic_defense_party_permutation
        first_aid)
    foreach(test_source IN LISTS SHADOWRUN_CONVERSION_TEST_SOURCES)
        get_filename_component(test_stem "${test_source}" NAME_WE)
        string(REGEX REPLACE "_conversion_test$" "" test_name "${test_stem}")

        # Preserve the historical target/CTest name for the original title-loop
        # harness, whose first target predates the normal naming convention.
        if(test_name STREQUAL "title_loop")
            set(test_name "conversion")
        endif()

        set(test_target "shadowrun_ghidra_${test_name}_test")
        add_executable(${test_target} "${test_source}")
        # Generated srx:: enums (enums.hpp) are header-only; any test may name them.
        target_include_directories(${test_target} PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/qt_runtime/src/srx_refactor")
        if(test_name STREQUAL "gameplay_script_menu_route" OR test_name STREQUAL "matrix_lua_rules" OR test_name STREQUAL "entity_combat" OR test_name STREQUAL "boot_sequence")
            target_link_libraries(${test_target}
                PRIVATE shadowrun_gameplay_script_runtime)
        elseif(test_name STREQUAL "conversion_workbench" OR
           test_name STREQUAL "field_session_bootstrap" OR
           test_name STREQUAL "field_runtime_coordinator" OR
           test_name STREQUAL "field_session_source_assets" OR
           test_name STREQUAL "recruited_runner_conversation" OR
           test_name STREQUAL "first_aid" OR
           test_name STREQUAL "startup_integration" OR
           test_name STREQUAL "title_intro_late")
            target_link_libraries(${test_target}
                PRIVATE shadowrun_ghidra_conversion_runtime)
        else()
            target_link_libraries(${test_target}
                PRIVATE shadowrun_ghidra_conversion_modules)
        endif()
        if(test_name STREQUAL "equipment_combat_bar" OR
           test_name STREQUAL "attributes_skills_profile_permutation" OR
           test_name STREQUAL "startup_integration" OR
           test_name STREQUAL "field_session_source_assets")
            target_compile_definitions(${test_target} PRIVATE
                SHADOWRUN_CONVERSION_ASSET_ROOT=\"${CMAKE_CURRENT_SOURCE_DIR}/../assets\")
        endif()
        # Tests that read authoritative ROM bytes. Keep this one list in
        # step with the Qt test list (qt_runtime/CMakeLists.txt) so the
        # Qt-off configuration compiles the same sources.
        if(test_name IN_LIST shadowrun_ghidra_rom_path_tests)
            target_compile_definitions(${test_target} PRIVATE
                SHADOWRUN_US_ROM_PATH=\"${CMAKE_CURRENT_SOURCE_DIR}/../input/shadowrun_genesis_us.bin\")
        endif()
        if(test_name STREQUAL "gameplay_script_menu_route" OR
           test_name STREQUAL "matrix_lua_rules" OR test_name STREQUAL "boot_sequence")
            target_compile_definitions(${test_target} PRIVATE
                SHADOWRUN_GAMEPLAY_SCRIPT_ROOT=\"${CMAKE_CURRENT_SOURCE_DIR}/../gameplay/scripts\")
        endif()
        if(test_name STREQUAL "movement_metric")
            target_compile_definitions(${test_target} PRIVATE
                SHADOWRUN_GHIDRA_ASSET_ROOT=\"${CMAKE_CURRENT_SOURCE_DIR}/../assets\")
        endif()
        add_test(NAME "shadowrun_ghidra_${test_name}"
                 COMMAND ${test_target})
    endforeach()
endif()

# Extract named runtime assets during normal builds so newly required,
# gitignored assets are generated from the US ROM. Set
# SRX_AUTO_EXTRACT_ASSETS=OFF to skip extraction. When the ROM is unavailable,
# configuration warns and omits the extraction target.
option(SRX_AUTO_EXTRACT_ASSETS
       "Run shadowrun_graphics_extract --all-assets as part of the build" ON)
set(SHADOWRUN_US_ROM "${CMAKE_CURRENT_SOURCE_DIR}/../input/shadowrun_genesis_us.bin"
    CACHE FILEPATH "US Shadowrun Genesis ROM used for asset extraction")
set(SHADOWRUN_ASSET_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../assets"
    CACHE PATH "Asset directory the build-time extraction writes into")
set(SHADOWRUN_SOURCE_ASSET_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../assets")
if(NOT SHADOWRUN_ASSET_DIR STREQUAL SHADOWRUN_SOURCE_ASSET_DIR)
    file(MAKE_DIRECTORY "${SHADOWRUN_ASSET_DIR}")
    configure_file("${SHADOWRUN_SOURCE_ASSET_DIR}/catalog.tsv"
                   "${SHADOWRUN_ASSET_DIR}/catalog.tsv" COPYONLY)
    configure_file("${SHADOWRUN_SOURCE_ASSET_DIR}/resources.tsv"
                   "${SHADOWRUN_ASSET_DIR}/resources.tsv" COPYONLY)
endif()
set(srx_extract_assets_enabled FALSE)
if(SRX_AUTO_EXTRACT_ASSETS)
    if(EXISTS "${SHADOWRUN_US_ROM}")
        find_package(Git QUIET)
        set(srx_assets_stamp "${CMAKE_CURRENT_BINARY_DIR}/srx_assets_extracted.stamp")
        add_custom_command(
            OUTPUT "${srx_assets_stamp}"
            COMMAND "${CMAKE_COMMAND}"
                "-DEXTRACTOR=$<TARGET_FILE:shadowrun_graphics_extract>"
                "-DROM=${SHADOWRUN_US_ROM}"
                "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/srx_assets_staging"
                "-DDEST=${SHADOWRUN_ASSET_DIR}"
                "-DSTAMP=${srx_assets_stamp}"
                "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/srx_extract_assets.cmake"
            DEPENDS shadowrun_graphics_extract
                    "$<TARGET_FILE:shadowrun_graphics_extract>"
                    "${SHADOWRUN_US_ROM}"
                    "${SHADOWRUN_ASSET_DIR}/resources.tsv"
                    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/srx_extract_assets.cmake"
            COMMENT "Extracting game assets (shadowrun_graphics_extract --all-assets)"
            USES_TERMINAL
            VERBATIM)
        add_custom_target(srx_extract_assets ALL DEPENDS "${srx_assets_stamp}")
        # A clean checkout must start: every resources.tsv path is either
        # git-tracked or written by the extractor (tools/assets_required_check.py).
        add_test(NAME shadowrun_assets_required_tracked
                 COMMAND "${Python3_EXECUTABLE}"
                         "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/assets_required_check.py"
                         "${srx_assets_stamp}.list")
        set(srx_extract_assets_enabled TRUE)
    else()
        message(WARNING
            "SRX_AUTO_EXTRACT_ASSETS: ROM not found at '${SHADOWRUN_US_ROM}'; "
            "skipping asset extraction. Set -DSHADOWRUN_US_ROM=<path> or run "
            "shadowrun_graphics_extract <rom> <assets> --all-assets manually.")
    endif()
endif()

if (SHADOWRUN_GHIDRA_QT_FRONTEND)
    add_subdirectory(qt_runtime)
endif()

if(srx_extract_assets_enabled)
    foreach(srx_asset_consumer shadowrun_ghidra_conversion_qt
                               shadowrun_ghidra_conversion_qt_qa)
        if(TARGET ${srx_asset_consumer})
            add_dependencies(${srx_asset_consumer} srx_extract_assets)
        endif()
    endforeach()
endif()
