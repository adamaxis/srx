#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"
#include "shadowrun_ghidra/scripting/cyberdeck_menu_bindings.hpp"
#include "shadowrun_ghidra/world/post_intro_mode_conversion.hpp"
extern "C" {
#include <lauxlib.h>
#include <lua.h>
}
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
#include "matrix_datastore_facts.hpp"
#include "matrix_map_presenter.hpp"
#include <QColor>
#include <QImage>
#include <QPainter>
#include <QRegion>
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using shadowrun::ghidra_conversion::scripting::GameScriptRuntime;
using shadowrun::ghidra_conversion::scripting::ScriptFieldRegion;
using shadowrun::ghidra_conversion::scripting::script_field_region_from_source_value;
using shadowrun::ghidra_conversion::scripting::script_field_region_id;
using shadowrun::ghidra_conversion::menus::CommandSection;
using shadowrun::ghidra_conversion::scripting::ScriptNotebookBoundary;
using shadowrun::ghidra_conversion::scripting::ScriptNotebookFacts;
using shadowrun::ghidra_conversion::scripting::ScriptCyberdeckRecord;
using shadowrun::ghidra_conversion::scripting::ScriptCyberdeckProgramSlot;
using shadowrun::ghidra_conversion::scripting::ScriptCyberdeckProgramId;
using shadowrun::ghidra_conversion::scripting::ScriptMenuRouteGame;
using shadowrun::ghidra_conversion::scripting::ScriptMenuPartyMember;
using shadowrun::ghidra_conversion::scripting::ScriptMenuRouteBindings;
using shadowrun::ghidra_conversion::scripting::ScriptMenuRouteStartArguments;
using shadowrun::ghidra_conversion::scripting::ScriptPersistentValue;
using shadowrun::ghidra_conversion::cab_mode_selection_plan;
using shadowrun::ghidra_conversion::scripting::ScriptMatrixRunState;
using shadowrun::ghidra_conversion::scripting::ScriptMatrixRunStatus;
using shadowrun::ghidra_conversion::scripting::ScriptMatrixRunInfoKind;
using shadowrun::ghidra_conversion::scripting::ScriptMatrixRunNode;
using shadowrun::ghidra_conversion::scripting::ScriptMatrixRunAction;
using shadowrun::ghidra_conversion::scripting::ScriptMatrixRunObjective;
using shadowrun::ghidra_conversion::scripting::ScriptMatrixDatastoreFacts;
using shadowrun::ghidra_conversion::scripting::ScriptActorRoleFacts;
using shadowrun::ghidra_conversion::scripting::
    ScriptMatrixLogoutVisualPhase;
using shadowrun::ghidra_conversion::scripting::ScriptMatrixWorldState;
using shadowrun::ghidra_conversion::scripting::CyberdeckMenuBinding;
using shadowrun::ghidra_conversion::scripting::dispatch_cyberdeck_menu_binding;
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
using shadowrun::ghidra_conversion::qt_runtime::
    apply_matrix_datastore_facts;
using shadowrun::ghidra_conversion::qt_runtime::
    make_matrix_datastore_facts;
using shadowrun::ghidra_conversion::qt_runtime::paint_matrix_system_map;
using shadowrun::ghidra_conversion::qt_runtime::paint_matrix_node_action_panel;
using shadowrun::ghidra_conversion::qt_runtime::paint_matrix_traversal_view;
using shadowrun::ghidra_conversion::qt_runtime::paint_matrix_run_info_text;
using shadowrun::ghidra_conversion::qt_runtime::paint_matrix_deck_stats_text;
#endif

namespace {

void advance_menu_frames(GameScriptRuntime& runtime, const int count) {
    for (int frame = 0; frame < count; ++frame) {
        runtime.advance_menu_route(0U);
    }
}

ScriptMatrixRunState matrix_run(
    const ScriptMatrixRunStatus status, const ScriptMatrixRunNode node,
    const ScriptMatrixRunAction action, std::string file_class,
    const std::optional<int> file_id, const int file_size,
    const bool completion_marker_present,
    const std::optional<int> target_system_id = std::nullopt) {
    ScriptMatrixRunState run;
    run.status = status;
    run.objective = ScriptMatrixRunObjective{
        node, action, std::move(file_class), file_id};
    run.file_size = file_size;
    run.completion_marker_present = completion_marker_present;
    run.target_system_id = target_system_id;
    return run;
}

constexpr std::uint16_t kCommand = 1U;
constexpr std::uint16_t kPosture = 2U;
constexpr std::uint16_t kAttributes = 5U;
constexpr std::uint16_t kCyberware = 6U;
constexpr std::uint16_t kPocketSecretary = 9U;
constexpr std::uint16_t kCyberdeck = 18U;
constexpr std::uint16_t kDebugMenu = 27U;
constexpr std::uint16_t kDebugPickSystem = 28U;
constexpr std::uint16_t kDeckMap = 34U;
constexpr std::uint16_t kMatrixNodeAction = 37U;
constexpr std::uint16_t kMatrixEntry = 38U;
constexpr std::uint16_t kPadDown = 0x0200U;
constexpr std::uint16_t kPadConfirm = 0x4000U;
constexpr std::uint16_t kMatrixSearch = 39U;
constexpr std::uint16_t kDeckCyberInfo = 32U;
constexpr std::uint16_t kTaxiSelector = 40U;
constexpr std::uint16_t kNotebookCurrentRun = 41U;
constexpr std::array<std::uint8_t, 8> kMatrixLogoutSparkleRows{{
    0x08U, 0x2AU, 0x1CU, 0xFFU, 0x1CU, 0x2AU, 0x08U, 0x08U}};
constexpr std::uint16_t kNotebook = 10U;
constexpr std::uint16_t kNotebookTips = 21U;
constexpr std::uint16_t kMrJohnsons = 20U;
constexpr std::uint16_t kNotebookContacts = 35U;
constexpr std::uint16_t kGroupItems = 17U;
constexpr std::uint16_t kDismissRunner = 11U;
constexpr std::uint16_t kClips = 4U;
constexpr std::uint16_t kClipTrade = 22U;
constexpr std::uint16_t kReloadConfirm = 23U;
constexpr std::uint16_t kMessage = 19U;
constexpr int kNoCyberdeck = 17;
constexpr std::uint16_t kItemAction = 3U;
constexpr std::uint16_t kFirstAid = 12U;
constexpr std::uint16_t kInventoryTrade = 14U;
constexpr std::uint16_t kDiscardConfirm = 15U;
constexpr std::uint16_t kMoveSound = 0x25U;
constexpr std::uint16_t kSelectSound = 0x24U;
constexpr std::uint16_t kSidebarWindow = 0x9191U;
constexpr std::uint16_t kHiddenWindow = 0x9100U;

void check(const bool condition, const char* message, int& failures) {
    if (!condition) {
        ++failures;
        std::cerr << "FAIL: " << message << '\n';
    }
}

void check(const bool condition, const std::string& message, int& failures) {
    check(condition, message.c_str(), failures);
}

ScriptPersistentValue persistent_integer(const std::int64_t value) {
    ScriptPersistentValue result;
    result.value = value;
    return result;
}

ScriptPersistentValue persistent_string(std::string value) {
    ScriptPersistentValue result;
    result.value = std::move(value);
    return result;
}

ScriptPersistentValue persistent_object(
    ScriptPersistentValue::Object value) {
    ScriptPersistentValue result;
    result.value = std::move(value);
    return result;
}

ScriptPersistentValue current_package_run_state() {
    using Object = ScriptPersistentValue::Object;
    Object origin;
    origin.emplace("area_id", persistent_integer(2));
    origin.emplace("location_id", persistent_integer(2));
    Object destination;
    destination.emplace("area_id", persistent_integer(2));
    destination.emplace("location_id", persistent_integer(4));
    Object route;
    route.emplace("origin", persistent_object(std::move(origin)));
    route.emplace("destination", persistent_object(std::move(destination)));
    Object payment;
    payment.emplace("base_amount", persistent_integer(40));
    payment.emplace("negotiated_amount", persistent_integer(55));
    payment.emplace("negotiation_skill", persistent_integer(3));
    payment.emplace("negotiation_bound", persistent_integer(4));
    payment.emplace("negotiation_roll", persistent_integer(3));
    Object offer;
    offer.emplace("id", persistent_string("package_delivery"));
    offer.emplace("category", persistent_string("courier"));
    offer.emplace("objective",
                  persistent_string("deliver_package_to_destination"));
    offer.emplace("completion_condition",
                  persistent_string("package_delivered_safely"));
    offer.emplace("runner_progress_delta", persistent_integer(1));
    offer.emplace("offer_variant_id", persistent_string("package_delivery"));
    offer.emplace("contact_id", persistent_string("jump_house"));
    offer.emplace("context", persistent_string("jump_house"));
    offer.emplace("route", persistent_object(std::move(route)));
    offer.emplace("payment", persistent_object(std::move(payment)));
    Object saved;
    saved.emplace("schema_version", persistent_integer(1));
    saved.emplace("current_offer", ScriptPersistentValue{});
    saved.emplace("active_offer", persistent_object(std::move(offer)));
    saved.emplace("last_completed_offer", ScriptPersistentValue{});
    saved.emplace("last_offer_result", persistent_string("accepted"));
    return persistent_object(std::move(saved));
}

void verify_cyberdeck_file_value_bridge(int& failures) {
    using namespace shadowrun::ghidra_conversion::scripting;
    lua_State* const lua = luaL_newstate();
    if (lua == nullptr) {
        check(false, "create Lua state for Cyberdeck file-value bridge", failures);
        return;
    }

    ScriptMenuRouteGame game;
    ScriptCyberdeckRecord source;
    source.files[0] = {4, 20, -1};
    source.files[1] = {9, 30, 12};
    game.deck_record = [&source] { return source; };
    game.world_effect_gate_negative = [] { return true; };
    std::array<ScriptCyberdeckProgramSlot, 5> source_slots{};
    source_slots[0] = {2U, 33U, 4U};
    game.deck_slots = [&source_slots] { return source_slots; };
    ScriptCyberdeckRecord committed;
    std::array<ScriptCyberdeckProgramSlot, 5> committed_slots{};
    bool did_commit = false;
    game.deck_commit = [&committed, &committed_slots, &did_commit](
                           const ScriptCyberdeckRecord& record,
                           const std::array<ScriptCyberdeckProgramSlot, 5>& slot_records) {
        committed = record;
        committed_slots = slot_records;
        did_commit = true;
    };

    dispatch_cyberdeck_menu_binding(lua, game, CyberdeckMenuBinding::record);
    lua_getfield(lua, -1, "files");
    lua_rawgeti(lua, -1, 0);
    lua_getfield(lua, -1, "run_objective");
    const bool is_run_objective = lua_isboolean(lua, -1) != 0 &&
                                  lua_toboolean(lua, -1) != 0;
    check(is_run_objective,
          "Lua receives the Cyberdeck run marker as a named fact",
          failures);
    lua_settop(lua, 0);

    dispatch_cyberdeck_menu_binding(
        lua, game, CyberdeckMenuBinding::world_effect_gate_negative);
    check(lua_isboolean(lua, -1) != 0 && lua_toboolean(lua, -1) != 0,
          "Lua receives the signed FFDF84 gate as a separate world fact",
          failures);
    lua_settop(lua, 0);

    dispatch_cyberdeck_menu_binding(
        lua, game, CyberdeckMenuBinding::program_slots);
    lua_rawgeti(lua, -1, 0);
    lua_getfield(lua, -1, "status");
    int slot_status_is_integer = 0;
    const auto slot_status = lua_tointegerx(lua, -1, &slot_status_is_integer);
    lua_settop(lua, 0);
    check(slot_status_is_integer != 0 && slot_status == 2,
          "Lua receives typed program slot records at zero-based indexes",
          failures);

    lua_createtable(lua, 0, 1); // record
    lua_createtable(lua, 1, 0); // files
    lua_createtable(lua, 0, 4); // file 0
    lua_pushinteger(lua, 12);
    lua_setfield(lua, -2, "id");
    lua_pushinteger(lua, 40);
    lua_setfield(lua, -2, "size");
    lua_pushboolean(lua, 0);
    lua_setfield(lua, -2, "run_objective");
    lua_pushinteger(lua, -7);
    lua_setfield(lua, -2, "data_value");
    lua_rawseti(lua, -2, 0);
    lua_setfield(lua, -2, "files");
    lua_createtable(lua, 5, 0); // program slot records
    lua_createtable(lua, 0, 3); // slot 0
    lua_pushinteger(lua, 3);
    lua_setfield(lua, -2, "status");
    lua_pushinteger(lua, 27);
    lua_setfield(lua, -2, "timer");
    lua_pushinteger(lua, 1);
    lua_setfield(lua, -2, "phase");
    lua_rawseti(lua, -2, 0);
    dispatch_cyberdeck_menu_binding(lua, game, CyberdeckMenuBinding::commit);
    check(did_commit && committed.files[0].id == 12 &&
              committed.files[0].size == 40 &&
              committed.files[0].value == -7 &&
              committed_slots[0].status == 3U &&
              committed_slots[0].timer == 27U &&
              committed_slots[0].phase == 1U,
          "Lua commit preserves Cyberdeck files and typed program slots",
          failures);
    lua_close(lua);
}

#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
std::filesystem::path node_artifact_path(const std::filesystem::path& filename) {
    return std::filesystem::path(SHADOWRUN_MATRIX_NODE_ACTION_ARTIFACT_DIR) / filename;
}
bool has_pixel_color(const QImage& image, const int left, const int top,
                     const int right, const int bottom, const QColor& color) {
    for (int y = top; y < bottom; ++y) for (int x = left; x < right; ++x) {
        if (image.pixelColor(x, y) == color) return true;
    }
    return false;
}
void verify_matrix_datastore_field_projection(int& failures) {
    const std::array<std::uint32_t, 3> notebook_tips{
        0x01020304U, 0x11223344U, 0x55667788U};
    const auto facts = make_matrix_datastore_facts(
        notebook_tips, true,
        std::optional<std::uint32_t>{0x6023U},
        std::optional<std::uint32_t>{0x12345678U},
        std::optional<std::uint8_t>{0x08U});
    check(facts.renraku_map_overlay_collected == false &&
              facts.johnson_contact_recorded == true &&
              facts.nuyen == 0x12345678U,
          "Matrix adapter supplies named item/contact facts and the live wallet",
          failures);
    check(facts.ucas_virology_research_complete == false &&
              facts.ucas_virology_report_collected == false,
          "Matrix adapter presents UCAS research and report as named facts",
          failures);
    // ROM 0x55088..0x550EA maps Ito reports to FFFC34 bits 28..31.
    check(facts.ito_project_file_collected == true &&
              facts.ito_confidential_file_collected == false &&
              facts.ito_financial_file_collected == false &&
              facts.ito_management_file_collected == false,
          "Matrix adapter projects Ito reports as named collection facts",
          failures);

    const auto all_ito_reports = make_matrix_datastore_facts(
        {0U, 0xF0000000U, 0U}, true, std::nullopt, std::nullopt,
        std::nullopt);
    check(all_ito_reports.ito_project_file_collected == true &&
              all_ito_reports.ito_confidential_file_collected == true &&
              all_ito_reports.ito_financial_file_collected == true &&
              all_ito_reports.ito_management_file_collected == true,
          "Ito report facts project all four independent collection states",
          failures);

    // ROM 0x55204..0x55220 maps Mitsuhama Security Files to FFFC38 bit 4.
    const auto mitsuhama_security = make_matrix_datastore_facts(
        {0U, 0U, 1U << 4U}, true, std::nullopt, std::nullopt,
        std::nullopt);
    check(mitsuhama_security.mitsuhama_security_file_collected == true,
          "Matrix adapter projects the Mitsuhama security outcome by name",
          failures);

    auto newly_collected_report = make_matrix_datastore_facts(
        {0U, 0x01234567U, 0U}, true, std::nullopt, std::nullopt,
        std::nullopt);
    newly_collected_report.ito_project_file_collected = true;
    auto ito_tips = std::array<std::uint32_t, 3>{11U, 0x01234567U, 13U};
    bool ito_tips_resolved = true;
    std::optional<std::uint32_t> ito_nuyen;
    apply_matrix_datastore_facts(
        newly_collected_report, ito_tips, ito_tips_resolved, ito_nuyen);
    check(ito_tips[1] == 0x11234567U && ito_tips[0] == 11U,
          "named Ito outcome merges into Notebook state without replacing unrelated progress",
          failures);

    const auto completed_research = make_matrix_datastore_facts(
        {0U, 0U, 0x7C123456U}, true, std::nullopt, std::nullopt,
        std::nullopt);
    check(completed_research.ucas_virology_research_complete == true &&
              completed_research.ucas_virology_report_collected == false,
          "UCAS report gate derives completion from its five research notices",
          failures);
    auto report_collected = completed_research;
    report_collected.ucas_virology_report_collected = true;
    auto virology_tips = std::array<std::uint32_t, 3>{0U, 0U,
                                                       0x7C123456U};
    bool virology_tips_resolved = true;
    std::optional<std::uint32_t> virology_nuyen;
    apply_matrix_datastore_facts(
        report_collected, virology_tips, virology_tips_resolved,
        virology_nuyen);
    check(virology_tips[2] == 0xFC123456U,
          "named report outcome updates Notebook state without changing unrelated clues",
          failures);

    const auto unresolved = make_matrix_datastore_facts(
        notebook_tips, false, std::nullopt, std::nullopt, std::nullopt);
    check(!unresolved.ucas_virology_research_complete.has_value() &&
              !unresolved.ucas_virology_report_collected.has_value() &&
              !unresolved.renraku_map_overlay_collected.has_value() &&
              !unresolved.johnson_contact_recorded.has_value() &&
              !unresolved.ito_project_file_collected.has_value() &&
              !unresolved.gates_financial_file_collected.has_value() &&
              !unresolved.mitsuhama_security_file_collected.has_value(),
          "unrestored Notebook flags remain unknown to Matrix story dispatch",
          failures);

    auto committed_tips = notebook_tips;
    bool tips_resolved = false;
    std::optional<std::uint32_t> committed_nuyen;
    apply_matrix_datastore_facts(
        facts, committed_tips, tips_resolved, committed_nuyen);
    check(tips_resolved && committed_tips == notebook_tips,
          "Matrix story projection exposes named facts without rewriting loaded Notebook outcomes",
          failures);
    check(committed_nuyen == 0x12345678U,
          "Matrix story updates preserve the wallet fact",
          failures);
}
#endif

} // namespace

int main(const int argc, char** argv) {
#ifndef SHADOWRUN_GAMEPLAY_SCRIPT_ROOT
#error SHADOWRUN_GAMEPLAY_SCRIPT_ROOT must point at gameplay/scripts
#endif

    const bool node_menu_render_only =
        argc == 2 && std::string_view(argv[1]) == "--matrix-node-menu-render";
    int failures = 0;
    [[maybe_unused]] bool longplay_reference_missing = false;
    using shadowrun::ghidra_conversion::qt_runtime::
        MatrixProgramAttackBeamTable;
    using shadowrun::ghidra_conversion::qt_runtime::
        select_matrix_program_attack_beam_table;
    check(select_matrix_program_attack_beam_table(0x011FU, false) ==
              MatrixProgramAttackBeamTable::table_1c956 &&
              select_matrix_program_attack_beam_table(0x0120U, false) ==
                  MatrixProgramAttackBeamTable::table_1c926 &&
              select_matrix_program_attack_beam_table(0x011FU, true) ==
                  MatrixProgramAttackBeamTable::table_1c926 &&
              select_matrix_program_attack_beam_table(0x0120U, true) ==
                  MatrixProgramAttackBeamTable::table_1c956 &&
              select_matrix_program_attack_beam_table(0x010CU, false) ==
                  MatrixProgramAttackBeamTable::table_1c956 &&
              select_matrix_program_attack_beam_table(0x0134U, false) ==
                  MatrixProgramAttackBeamTable::table_1c926 &&
              select_matrix_program_attack_beam_table(0x010CU, true) ==
                  MatrixProgramAttackBeamTable::table_1c926 &&
              select_matrix_program_attack_beam_table(0x0134U, true) ==
                  MatrixProgramAttackBeamTable::table_1c956,
          "ROM 0x1C8D2 selects the attack-beam SAT table from the origin threshold and side flag",
          failures);
    verify_cyberdeck_file_value_bridge(failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    verify_matrix_datastore_field_projection(failures);
#endif
    GameScriptRuntime runtime;
    if (!runtime.load_package(
            std::filesystem::path(SHADOWRUN_GAMEPLAY_SCRIPT_ROOT))) {
        std::cerr << "could not load gameplay scripts: " << runtime.failure()
                  << '\n';
        return 1;
    }

    std::vector<std::uint16_t> sounds;
    std::vector<std::uint16_t> stopped_sounds;
    std::vector<std::uint16_t> windows;
    std::vector<std::uint16_t> legacy_screens;
    std::vector<std::uint16_t> blank_modes;
    int posture = 2;
    int reselect_count = 0;
    int closed_count = 0;
    int completed_matrix_logout_count = 0;
    int debug_unlock_consumptions = 0;
    int deck_enter_count = 0;
    int deck_leave_count = 0;
    int deck_mode = 0;
    // Out-of-range sentinel suppresses alerts during this broad route test;
    // the dedicated alert path below switches to valid ROM rolls.
    int matrix_alert_roll_value = 0xFFFF;
    std::vector<int> matrix_alert_roll_bounds;
    ScriptMatrixWorldState matrix_world_state;
    matrix_world_state.karma_counter = 1;
    matrix_world_state.passive_ic_counter = -3;
    matrix_world_state.run = matrix_run(
        ScriptMatrixRunStatus::active, ScriptMatrixRunNode::cpu,
        ScriptMatrixRunAction::crash_system, {}, std::nullopt, 0, true);
    ScriptMatrixDatastoreFacts matrix_datastore;
    matrix_datastore.nuyen = 0x12345678U;
    matrix_datastore.renraku_map_overlay_collected = false;
    matrix_datastore.johnson_contact_recorded = true;
    matrix_datastore.ucas_virology_research_complete = true;
    matrix_datastore.ucas_virology_report_collected = false;
    matrix_datastore.ito_project_file_collected = false;
    matrix_datastore.ito_confidential_file_collected = false;
    matrix_datastore.ito_financial_file_collected = true;
    matrix_datastore.ito_management_file_collected = true;
    matrix_datastore.mitsuhama_security_file_collected = false;
    matrix_world_state.datastore = matrix_datastore;
    matrix_world_state.field.alarm = true;
    matrix_world_state.field.security_off = false;
    matrix_world_state.field.maglocks_off = false;
    shadowrun::ghidra_conversion::scripting::ScriptMatrixMapKnowledge
        matrix_map_knowledge;
    matrix_map_knowledge.system_id = 0U;
    // System 0/node 0 is at coordinate (7,6). Its analysis and color facts
    // exercise the coordinate-based model through the production Lua bridge.
    matrix_map_knowledge.rows[6][7].analysis_level = 2U;
    matrix_map_knowledge.rows[6][7].security_color =
        shadowrun::ghidra_conversion::scripting::ScriptMatrixSecurityColor::blue;
    matrix_map_knowledge.rows[0][0].revealed = true;
    matrix_world_state.map_knowledge = matrix_map_knowledge;
    matrix_world_state.actors = {
        {"fixture-armed", ScriptActorRoleFacts{
             false, true, false, false, false, false, false}},
        {"fixture-other", ScriptActorRoleFacts{
             false, false, true, false, false, false, false}},
    };
    ScriptCyberdeckRecord matrix_deck;
    matrix_deck.mpcp = 6U;
    matrix_deck.storage = 1000U;
    matrix_deck.memory = 128U;
    matrix_deck.load_io = 2U;
    matrix_deck.response = 2U;
    matrix_deck.persona = {2U, 2U, 2U, 5U};
    matrix_deck.ratings[11] = 4U;
    std::array<ScriptCyberdeckProgramSlot, 5> matrix_deck_slots{};
    int matrix_deck_commits = 0;
    std::optional<ScriptFieldRegion> taxi_destination;
    bool pocket_extra_row = false;
    std::vector<int> random_bounds;
    bool random_high_branch = false;
    bool matrix_search_miss = false;
    int dismissed_slot = -1;
    bool legacy_active = false;
    std::vector<ScriptNotebookBoundary> notebook_boundaries;
    ScriptNotebookFacts notebook_facts;
    notebook_facts.current_run_available = false;
    notebook_facts.event_gates = std::array<bool, 3>{true, true, false};
    notebook_facts.tip_ids = std::vector<int>{0, 2, 32};
    notebook_facts.referral_ids = std::vector<int>{0, 2, 4};
    std::array<ScriptMenuPartyMember, 3> party{{
        {1U, 3U, 20U, 0, 2U},
        {3U, 5U, 0U, 0, 2U},
        {0U, 0U, 0U, -1, 0U},
    }};
    std::vector<std::array<int, 3>> ammo_commits;
    ScriptMenuRouteBindings bindings;
    bindings.host.play_sound = [&sounds](const std::uint16_t sound) {
        sounds.push_back(sound);
    };
    bindings.host.stop_sound = [&stopped_sounds](const std::uint16_t sound) {
        stopped_sounds.push_back(sound);
    };
    bindings.host.redraw = [](std::uint32_t) {};
    bindings.host.blank = [&blank_modes](const std::uint16_t mode,
                                         std::uint16_t, std::uint16_t) {
        blank_modes.push_back(mode);
    };
    bindings.host.set_window = [&windows](const std::uint16_t window) {
        windows.push_back(window);
    };
    bindings.host.set_screen = [](std::uint16_t) {};
    bindings.host.menu_closed =
        [&closed_count, &completed_matrix_logout_count](
            const bool matrix_logout_transition_complete, const bool) {
            ++closed_count;
            if (matrix_logout_transition_complete) {
                ++completed_matrix_logout_count;
            }
        };
    bindings.host.legacy_open =
        [&legacy_screens, &legacy_active](
            const std::uint16_t screen,
            const shadowrun::ghidra_conversion::scripting::
                ScriptMenuRouteArgs&) {
            legacy_screens.push_back(screen);
            legacy_active = true;
        };
    bindings.host.legacy_advance =
        [&legacy_active](std::uint16_t, std::uint16_t) {
            return std::pair<bool, bool>{legacy_active, false};
        };
    bindings.host.notebook_boundary =
        [&notebook_boundaries](const ScriptNotebookBoundary boundary) {
            notebook_boundaries.push_back(boundary);
        };
    bindings.game.reselect_leader = [&reselect_count] { ++reselect_count; };
    bindings.game.leader_posture = [&posture] { return posture; };
    bindings.game.set_leader_posture = [&posture](const int value) {
        posture = value;
    };
    bindings.game.begin_taxi_cabbie =
        [&taxi_destination](const ScriptFieldRegion destination) {
            taxi_destination = destination;
            return true;
        };
    bindings.game.leader_class = [] {
        return shadowrun::ghidra_conversion::scripting::
            ScriptRunnerClass::decker;
    };
    bindings.game.party = [&party] { return party; };
    bindings.game.deck_record = [&matrix_deck] { return matrix_deck; };
    bindings.game.deck_slots = [&matrix_deck_slots] {
        return matrix_deck_slots;
    };
    bindings.game.deck_commit = [&matrix_deck, &matrix_deck_slots,
                                 &matrix_deck_commits](
                                    const ScriptCyberdeckRecord& record,
                                    const std::array<shadowrun::ghidra_conversion::
                                                         scripting::
                                                             ScriptCyberdeckProgramSlot,
                                                     5>& slot_records) {
        matrix_deck = record;
        matrix_deck_slots = slot_records;
        ++matrix_deck_commits;
    };
    bindings.game.active_slot = [] { return 0; };
    bindings.game.magazine_capacity = [](int code) {
        return code == 2 ? 30 : (code == 3 ? 12 : 0);
    };
    bindings.game.set_runner_ammo =
        [&party, &ammo_commits](const int slot, const int clips,
                               const int rounds) {
            if (slot < 0 || slot >= static_cast<int>(party.size())) return;
            party[static_cast<std::size_t>(slot)].clips =
                static_cast<std::uint8_t>(clips);
            party[static_cast<std::size_t>(slot)].rounds =
                static_cast<std::uint8_t>(rounds);
            ammo_commits.push_back({slot, clips, rounds});
        };
    bindings.game.slot_active_set = [&party] {
        return std::array<bool, 3>{
            (party[0].status & 1U) != 0U,
            (party[1].status & 1U) != 0U,
            (party[2].status & 1U) != 0U};
    };
    int inventory_commits = 0;
    bindings.game.commit_party = [&party, &inventory_commits](
                                    const std::array<ScriptMenuPartyMember,
                                                     3>& next) {
        party = next;
        ++inventory_commits;
    };
    std::array<int, 2> first_aid_roll{};
    int forced_roll_successes = 2;
    std::vector<std::array<int, 2>> action_rolls;
    bindings.game.roll_successes = [&first_aid_roll, &forced_roll_successes,
                                    &action_rolls](const int count,
                                                   const int threshold) {
        first_aid_roll = {count, threshold};
        action_rolls.push_back({count, threshold});
        return forced_roll_successes;
    };
    bindings.game.pocket_extra_row = [&pocket_extra_row] {
        return pocket_extra_row;
    };
    bindings.game.source_random_bound = [&random_bounds,
                                         &random_high_branch,
                                         &matrix_search_miss](const int bound) {
        random_bounds.push_back(bound);
        if (matrix_search_miss && bound == 10) return bound - 1;
        if (random_high_branch) {
            return bound == 2 ? 1 : (bound == 4 ? 3 : 0);
        }
        return 0;
    };
    bindings.game.matrix_alert_random_bound =
        [&matrix_alert_roll_value, &matrix_alert_roll_bounds](
            const int bound) {
            matrix_alert_roll_bounds.push_back(bound);
            return matrix_alert_roll_value;
        };
    bindings.game.dismiss_runner = [&dismissed_slot](const int slot) {
        dismissed_slot = slot;
    };
    bindings.game.group_item_ids = [] {
        return std::optional<std::vector<int>>{
            std::vector<int>{14, 1, 0}};
    };
    bindings.game.notebook_facts = [&notebook_facts] {
        return std::optional<ScriptNotebookFacts>{notebook_facts};
    };
    std::optional<bool> cyberdeck_available = false;
    bindings.game.cyberdeck_available = [&cyberdeck_available] {
        return cyberdeck_available;
    };
    bindings.game.consume_debug_unlock = [&debug_unlock_consumptions] {
        ++debug_unlock_consumptions;
    };
    bindings.game.deck_enter = [&deck_enter_count] {
        ++deck_enter_count;
        return 0;
    };
    bindings.game.deck_leave = [&deck_leave_count](int) {
        ++deck_leave_count;
    };
    bindings.game.set_deck_mode = [&deck_mode](const int value) {
        deck_mode = value;
    };
    bindings.game.matrix_world_state = [&matrix_world_state] {
        return matrix_world_state;
    };
    bindings.game.commit_matrix_world_state = [&matrix_world_state](
        const ScriptMatrixWorldState& update) {
        if (update.karma_counter.has_value()) {
            matrix_world_state.karma_counter = update.karma_counter;
        }
        if (update.passive_ic_counter.has_value()) {
            matrix_world_state.passive_ic_counter =
                update.passive_ic_counter;
        }
        if (update.map_knowledge.has_value()) {
            matrix_world_state.map_knowledge = update.map_knowledge;
        }
        if (update.run.has_value()) {
            matrix_world_state.run = update.run;
        }
        if (update.field.alarm.has_value()) {
            matrix_world_state.field.alarm = update.field.alarm;
        }
        if (update.field.security_off.has_value()) {
            matrix_world_state.field.security_off = update.field.security_off;
        }
        if (update.field.maglocks_off.has_value()) {
            matrix_world_state.field.maglocks_off = update.field.maglocks_off;
        }
        if (update.datastore.has_value()) {
            matrix_world_state.datastore = update.datastore;
        }
        for (const auto& actor : update.actors) {
            const auto current = std::find_if(
                matrix_world_state.actors.begin(),
                matrix_world_state.actors.end(),
                [&actor](const auto& candidate) {
                    return candidate.actor_id == actor.actor_id;
                });
            if (current != matrix_world_state.actors.end()) {
                current->roles = actor.roles;
            }
        }
    };
    const auto matrix_visual_bindings = bindings;
    runtime.set_menu_route_bindings(std::move(bindings));

    const auto opened = runtime.open_menu_route(kCommand);
    if (!opened) {
        std::cerr << "menu route error: " << runtime.failure() << '\n';
    }
    check(opened, "open command route", failures);
    auto route = runtime.menu_route_snapshot();
    check(route.open && route.top_screen == kCommand,
          "command is active route root", failures);
    check(route.command_section == CommandSection::pocket_secretary &&
              route.selected_inventory_row == 0,
          "command initializes to Pocket Secretary and inventory row zero",
          failures);
    check(sounds.size() == 1U && sounds.front() == kMoveSound,
          "opening the command screen plays move sound", failures);
    check(blank_modes.size() == 2U && blank_modes.front() == 0x8134U &&
              blank_modes.back() == 0x8174U,
          "full command entry brackets its draw with blank modes", failures);

    runtime.advance_menu_route(0x0100U); // Up: command -> posture.
    route = runtime.menu_route_snapshot();
    check(route.open && route.top_screen == kPosture,
          "Up pushes posture focus", failures);
    runtime.advance_menu_route(0x0800U); // Right: posture 2 -> 3.
    check(posture == 3 && sounds.back() == kMoveSound,
          "posture adjustment updates the live game service", failures);
    runtime.advance_menu_route(0x0800U);
    runtime.advance_menu_route(0x0800U);
    check(posture == 4, "posture clamps at full offense", failures);
    runtime.advance_menu_route(0x0200U | 0x0004U | 0x0400U);
    route = runtime.menu_route_snapshot();
    check(posture == 3 && route.top_screen == kPosture,
          "Down with held Left adjusts posture without closing", failures);
    const auto sounds_before_deselect = sounds.size();
    runtime.advance_menu_route(0x0200U);
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kCommand,
          "Down returns from posture focus to command", failures);
    check(sounds.size() == sounds_before_deselect,
          "Down returns from posture focus without requesting a sound",
          failures);
    runtime.advance_menu_route(0x0100U | 0x0008U);
    check(runtime.menu_route_snapshot().top_screen == kCommand,
          "held Right blocks posture focus", failures);
    runtime.advance_menu_route(0x0100U);
    const auto sounds_before_start = sounds.size();
    runtime.advance_menu_route(0x8000U);
    route = runtime.menu_route_snapshot();
    check(!route.open && closed_count == 1,
          "Start in posture exits the complete menu route", failures);
    check(sounds.size() == sounds_before_start,
          "Start in posture exits without requesting a sound", failures);

    check(runtime.open_menu_route(kCommand), "reopen command route", failures);
    const auto legacy_count_before_secretary = legacy_screens.size();
    runtime.advance_menu_route(0x4000U); // A: Pocket Secretary child.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kPocketSecretary &&
              route.command_section == CommandSection::pocket_secretary &&
              route.top_row == 0,
          "A opens the Lua Pocket Secretary root at row zero", failures);
    check(legacy_screens.size() == legacy_count_before_secretary,
          "Pocket Secretary root no longer opens through the legacy adapter",
          failures);
    const auto sounds_before_secretary = sounds.size();
    runtime.advance_menu_route(0x1000U); // B: no-op at 0xC2A6.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kPocketSecretary && route.top_row == 0 &&
              sounds.size() == sounds_before_secretary,
          "Pocket Secretary ignores B without moving or playing a sound",
          failures);
    runtime.advance_menu_route(0x0200U); // Down: row zero -> Group Items.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kPocketSecretary && route.top_row == 1 &&
              sounds.size() == sounds_before_secretary &&
              random_bounds == std::vector<int>{2, 8, 3, 2, 8, 3} &&
              route.top_grid_cells_present && route.top_grid_cells[0] == 0 &&
              route.top_grid_effect_frames == 2,
          "Pocket Secretary Lua owns silent row movement and its three-draw shared-frame effect",
          failures);
    runtime.advance_menu_route(0x4000U); // A dispatches Group Items.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kGroupItems &&
              route.top_visible_item_ids == std::vector<int>{14, 1, 0} &&
              legacy_screens.size() == legacy_count_before_secretary,
          "Lua Group Items derives the populated descending-bit rows without the legacy adapter",
          failures);
    runtime.advance_menu_route(0x1000U); // Any fresh button dismisses F312.
    route = runtime.menu_route_snapshot();
    // 0xC2C8 clears FFF0DC before the C2AA rebuild, so every direct child
    // returns to row zero [C ROM; e3 9020/9240].
    check(route.top_screen == kPocketSecretary && route.top_row == 0 &&
              route.top_grid_effect_frames == 4 &&
              random_bounds.size() == 12U,
          "Group Items returns to Pocket Secretary row zero after its shared grid frame advances",
          failures);
    runtime.advance_menu_route(0x0200U); // Down to Group Items.
    runtime.advance_menu_route(0x0200U); // Down to Cyberdeck.
    runtime.advance_menu_route(0x4000U); // A: no-deck branch is a Lua message.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMessage &&
              route.top_message == kNoCyberdeck &&
              route.top_grid_cells_present &&
              legacy_screens.size() == legacy_count_before_secretary,
          "Pocket Secretary routes the source no-cyberdeck response through Lua MESSAGE",
          failures);
    const auto no_deck_message_frames = route.top_grid_effect_frames;
    const auto no_deck_random_draws = random_bounds.size();
    runtime.advance_menu_route(0U); // The 0xC2A6 wait still advances E660.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMessage &&
              route.top_grid_effect_frames ==
                  no_deck_message_frames.value_or(0) + 1 &&
              random_bounds.size() == no_deck_random_draws + 3U,
          "no-cyberdeck wait advances the shared bezel animation each frame",
          failures);
    runtime.advance_menu_route(0x1000U); // B: dismiss the response.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kPocketSecretary && route.top_row == 0,
          "no-cyberdeck message returns to Pocket Secretary row zero (0xC2C8)",
          failures);
    cyberdeck_available.reset();
    runtime.advance_menu_route(0x0200U); // Down to Group Items.
    runtime.advance_menu_route(0x0200U); // Down to Cyberdeck.
    runtime.advance_menu_route(0x4000U); // Unknown restored flag uses adapter.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kCyberdeck &&
              legacy_screens.size() == legacy_count_before_secretary + 1U &&
              legacy_screens.back() == kCyberdeck,
          "unresolved saved cyberdeck state remains an explicit adapter boundary",
          failures);
    legacy_active = false;
    runtime.advance_menu_route(0U); // Host reports the unresolved child closed.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kPocketSecretary && route.top_row == 0,
          "legacy cyberdeck boundary returns to Pocket Secretary row zero (0xC2C8)",
          failures);
    const auto legacy_count_after_cyberdeck_boundary = legacy_screens.size();
    runtime.advance_menu_route(0x4000U); // Open Notebook through Lua.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kNotebook && route.top_row == 0 &&
              route.top_visible_option_ids == std::vector<int>{0, 1, 2, 3} &&
              legacy_screens.size() ==
                  legacy_count_after_cyberdeck_boundary,
          "Lua Notebook builds the ROM-order rows from typed story gates",
          failures);
    const auto notebook_draw_count = random_bounds.size();
    runtime.advance_menu_route(0U); // F236 services E660 once per frame.
    check(random_bounds.size() == notebook_draw_count + 3U,
          "Lua Notebook advances the shared bezel effect once per VBlank",
          failures);
    runtime.advance_menu_route(0x4000U); // Current Run, no run is available.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMessage && route.top_message == 16 &&
              route.top_grid_cells_present,
          "Notebook Current Run shows its source no-run response and keeps E660 active",
          failures);
    runtime.advance_menu_route(0x1000U); // B dismisses the no-run response.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kNotebook && route.top_row == 0,
          "Notebook no-run response returns to the selected row", failures);
    const auto saved_package_run = current_package_run_state();
    auto legacy_package_run = saved_package_run;
    auto* legacy_registry =
        std::get_if<ScriptPersistentValue::Object>(
            &legacy_package_run.value);
    const auto legacy_active_offer = legacy_registry->find("active_offer");
    auto* legacy_offer = std::get_if<ScriptPersistentValue::Object>(
        &legacy_active_offer->second.value);
    legacy_offer->erase("offer_variant_id");
    legacy_offer->emplace("source_initializer", persistent_integer(2));
    legacy_offer->emplace("source_offer_type", persistent_integer(2));
    check(runtime.validate_run_registry_state(legacy_package_run),
          "validate a legacy save after translating its offer selector",
          failures);
    check(runtime.restore_run_registry_state(legacy_package_run),
          "restore a legacy offer as its semantic gameplay variant", failures);
    check(runtime.active_run_offer_variant_id() ==
              std::optional<std::string>{"package_delivery"},
          "Lua receives the named Courier variant from save migration",
          failures);
    const auto migrated_package_run = runtime.save_run_registry_state();
    bool migrated_save_is_semantic = false;
    if (migrated_package_run.has_value()) {
        const auto* migrated_registry =
            std::get_if<ScriptPersistentValue::Object>(
                &migrated_package_run->value);
        if (migrated_registry != nullptr) {
            const auto migrated_active =
                migrated_registry->find("active_offer");
            if (migrated_active != migrated_registry->end()) {
                const auto* migrated_offer =
                    std::get_if<ScriptPersistentValue::Object>(
                        &migrated_active->second.value);
                if (migrated_offer != nullptr) {
                    const auto variant =
                        migrated_offer->find("offer_variant_id");
                    const auto* variant_id = variant == migrated_offer->end()
                        ? nullptr
                        : std::get_if<std::string>(&variant->second.value);
                    migrated_save_is_semantic = variant_id != nullptr &&
                        *variant_id == "package_delivery" &&
                        migrated_offer->find("source_initializer") ==
                            migrated_offer->end() &&
                        migrated_offer->find("source_offer_type") ==
                            migrated_offer->end();
                }
            }
        }
    }
    check(migrated_save_is_semantic,
          "saving a migrated run removes the ROM selector fields",
          failures);
    check(runtime.restore_run_registry_state(saved_package_run),
          "restore a semantic accepted Courier offer", failures);
    if (!runtime.failure().empty()) {
        std::cerr << "Current Run test restore error: " << runtime.failure()
                  << '\n';
    }
    runtime.advance_menu_route(0x4000U); // Open the accepted Current Run.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kNotebookCurrentRun &&
              route.top_notebook_current_run.has_value() &&
              route.top_notebook_current_run->offer_variant_id ==
                  "package_delivery" &&
              route.top_notebook_current_run->contact_id == "jump_house" &&
              route.top_notebook_current_run->run_id == "package_delivery" &&
              route.top_notebook_current_run->johnson_name ==
                  "Mr. Gunderson" &&
              route.top_notebook_current_run->run_type_name == "Courier" &&
              route.top_notebook_current_run->payment_amount == 55 &&
              !route.top_notebook_current_run->body_lines.empty(),
          "accepted offer maps semantic identities into the Current Run view",
          failures);
    if (route.top_notebook_current_run.has_value()) {
        std::string body;
        for (const auto& line :
             route.top_notebook_current_run->body_lines) {
            check(line.size() <= 27U,
                  "Current Run body line respects the source width", failures);
            body += line;
            body.push_back(' ');
        }
        check(body.find("Stoker's Coffin Motel") != std::string::npos &&
                  body.find("the Jump House") != std::string::npos &&
                  body.find("package.") != std::string::npos,
              "Courier details resolve the accepted route and fixed text",
              failures);
    }
    const auto current_run_frames = route.top_grid_effect_frames.value_or(0);
    const auto current_run_draws = random_bounds.size();
    runtime.advance_menu_route(0U); // F312 zero-edge hold.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kNotebookCurrentRun &&
              route.top_grid_effect_frames == current_run_frames + 1 &&
              random_bounds.size() == current_run_draws + 3U,
          "positive Current Run holds on zero input and advances E660",
          failures);
    runtime.advance_menu_route(0x1000U); // B: return to Notebook.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kNotebook && route.top_row == 0,
          "positive Current Run returns to Notebook row zero", failures);
    for (std::uint16_t mask = 1U; mask <= 0x00FFU; ++mask) {
        runtime.advance_menu_route(0x4000U); // Reopen Current Run.
        auto positive = runtime.menu_route_snapshot();
        check(positive.top_screen == kNotebookCurrentRun &&
                  positive.top_notebook_current_run.has_value(),
              "positive Current Run reopens after a prior controller mask",
              failures);
        const auto held_frames = positive.top_grid_effect_frames.value_or(0);
        const auto held_draws = random_bounds.size();
        runtime.advance_menu_route(0U);
        positive = runtime.menu_route_snapshot();
        check(positive.top_screen == kNotebookCurrentRun &&
                  positive.top_grid_effect_frames == held_frames + 1 &&
                  random_bounds.size() == held_draws + 3U,
              "each positive Current Run route holds on zero input", failures);
        runtime.advance_menu_route(static_cast<std::uint16_t>(mask << 8U));
        route = runtime.menu_route_snapshot();
        check(route.top_screen == kNotebook && route.top_row == 0 &&
                  !route.top_notebook_current_run.has_value(),
              "every nonzero controller mask dismisses and redraws Current Run",
              failures);
    }
    runtime.advance_menu_route(0x0200U); // Tips & Clues.
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kNotebookTips && route.top_page == 0 &&
              route.top_visible_entry_ids == std::vector<int>{0, 2, 32},
          "Tips & Clues presents the ordered content IDs supplied by its host",
          failures);
    runtime.advance_menu_route(0x0400U); // Left clamps at zero.
    runtime.advance_menu_route(0x0800U); // Right to second unlocked tip.
    runtime.advance_menu_route(0x0800U); // Right to third unlocked tip.
    runtime.advance_menu_route(0x0800U); // Right clamps at the last tip.
    check(runtime.menu_route_snapshot().top_page == 2,
          "Tips & Clues page selection clamps to its unlocked records",
          failures);
    runtime.advance_menu_route(0x4000U); // A returns to Notebook.
    route = runtime.menu_route_snapshot();
    // 0xF236 rebuild clears FFF0DC, so Notebook children return to row zero
    // [C ROM; e3 9240].
    check(route.top_screen == kNotebook && route.top_row == 0,
          "Tips & Clues returns to Notebook row zero (0xF236)", failures);
    // ROM 0xF840 uses the shared 0xF5F4 record list. The host supplies
    // available content IDs; the Lua screen inserts the two page rows.
    notebook_facts.contact_ids =
        std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    runtime.advance_menu_route(0x0200U); // Tips & Clues.
    runtime.advance_menu_route(0x0200U); // Contacts.
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kNotebookContacts &&
              route.top_visible_entry_ids ==
                  std::vector<int>{0, 1, 2, 3, 4, 5, 6, 13},
          "Contacts presents its ordered entries and page-forward choice",
          failures);
    for (int index = 0; index < 7; ++index) {
        runtime.advance_menu_route(0x0200U);
    }
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kNotebookContacts && route.top_page == 1 &&
              route.top_visible_entry_ids == std::vector<int>{7, 8, 9, 14},
          "Contacts continuation page presents its entries and return choice",
          failures);
    for (int index = 0; index < 3; ++index) {
        runtime.advance_menu_route(0x0200U);
    }
    runtime.advance_menu_route(0x4000U);
    check(runtime.menu_route_snapshot().top_screen == kNotebookContacts &&
              runtime.menu_route_snapshot().top_page == 0,
          "Contacts return choice restores the first page", failures);
    runtime.advance_menu_route(0x8000U); // Start returns to Notebook.

    notebook_facts.contact_ids.reset();
    runtime.advance_menu_route(0x0200U); // Tips & Clues.
    runtime.advance_menu_route(0x0200U); // Contacts.
    runtime.advance_menu_route(0x4000U); // Explicit unresolved page boundary.
    check(runtime.menu_route_snapshot().top_screen == kNotebook &&
              notebook_boundaries.back() ==
                  ScriptNotebookBoundary::contacts_unresolved,
          "Contacts reports an unavailable host entry list",
          failures);
    runtime.advance_menu_route(0x0200U); // Mr. Johnsons.
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMrJohnsons && route.top_row == 0 &&
              route.top_visible_entry_ids == std::vector<int>{0, 2, 4},
          "Mr. Johnsons presents the available referral content IDs",
          failures);
    runtime.advance_menu_route(0x0100U); // Up wraps to the final visible row.
    runtime.advance_menu_route(0x1000U); // B opens the selected detail.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMessage && route.top_message == 19 &&
              route.top_detail_entry_id == 4 && route.top_detail_row == 2 &&
              route.top_visible_entry_ids == std::vector<int>{0, 2, 4},
          "Mr. Johnson detail carries its entry ID and selected row to the presenter",
          failures);
    runtime.advance_menu_route(0x1000U); // Dismiss detail, preserving selection.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMrJohnsons && route.top_row == 2,
          "Mr. Johnson detail wait returns to the same selected list row",
          failures);
    const auto notebook_reselects_before_johnsons = reselect_count;
    runtime.advance_menu_route(0x2000U); // C: mode action stays on the list.
    check(runtime.menu_route_snapshot().top_screen == kMrJohnsons &&
              reselect_count == notebook_reselects_before_johnsons + 1,
          "Mr. Johnsons C action reselects without leaving the page", failures);
    runtime.advance_menu_route(0x8000U); // Start returns to Notebook.
    check(runtime.menu_route_snapshot().top_screen == kNotebook &&
              runtime.menu_route_snapshot().top_row == 0,
          "Start returns from Mr. Johnsons to Notebook row zero (0xF236)",
          failures);
    runtime.advance_menu_route(0x8000U); // Start returns to Pocket Secretary.
    check(runtime.menu_route_snapshot().top_screen == kPocketSecretary &&
              runtime.menu_route_snapshot().top_row == 0,
          "Start returns from Notebook to the Pocket Secretary", failures);
    runtime.advance_menu_route(0x8000U); // Start returns to Command.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kCommand &&
              route.command_section == CommandSection::pocket_secretary,
          "Start returns from the Lua Pocket Secretary to command page six",
          failures);

    runtime.advance_menu_route(0x4000U); // Open Pocket Secretary again.
    runtime.advance_menu_route(0x0200U); // Group Items.
    runtime.advance_menu_route(0x0200U); // Cyberdeck.
    runtime.advance_menu_route(0x0200U); // Dismiss Runner.
    runtime.advance_menu_route(0x4000U); // Open Lua Dismiss Runner.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kDismissRunner && route.top_row == 0 &&
              route.top_grid_effect_frames == 4 &&
              route.top_grid_cells_present && route.top_grid_cells[0] == 0 &&
              legacy_screens.size() ==
                  legacy_count_after_cyberdeck_boundary,
          "Dismiss Runner keeps the parent's lower-bezel state on entry",
          failures);
    random_high_branch = true;
    runtime.advance_menu_route(0x0100U); // Select slot 1 below Abort.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kDismissRunner && route.top_row == 1 &&
              sounds.back() == kMoveSound && route.top_grid_cells_present &&
              route.top_grid_cells[0] == 0 && route.top_grid_cells[11] == 6,
          "Lua Dismiss Runner selects a candidate and applies the alternate ROM grid branch",
          failures);
    runtime.advance_menu_route(0x4000U); // Dismiss slot 1.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kPocketSecretary && route.top_row == 0 &&
              route.top_grid_effect_frames == 6 &&
              route.top_grid_cells_present && route.top_grid_cells[0] == 0 &&
              route.top_grid_cells[11] == 6 && dismissed_slot == 1,
          "Dismiss Runner returns without clearing lower-bezel E660 writes",
          failures);
    runtime.close_menu_route();
    runtime.open_menu_route(kCommand);

    runtime.advance_menu_route(0x0400U); // page 6 -> 5
    runtime.advance_menu_route(0x0400U); // page 5 -> 4
    runtime.advance_menu_route(0x0400U); // page 4 -> 3
    check(runtime.menu_route_snapshot().command_section ==
              CommandSection::attributes_and_skills,
          "command page navigation reaches Attributes/Skills", failures);
    const auto legacy_count_before_attributes = legacy_screens.size();
    runtime.advance_menu_route(0x1000U);
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kAttributes && !windows.empty() &&
              windows.back() == kHiddenWindow &&
              route.top_column == 0 && route.top_row == 0,
          "Lua Attributes/Skills opens with its first cell focused and "
          "hides the sidebar window",
          failures);
    runtime.advance_menu_route(0x0200U); // Down moves its row.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kAttributes && route.top_column == 0 &&
              route.top_row == 1,
          "Lua Attributes/Skills owns its visible row selection", failures);
    runtime.advance_menu_route(0x0800U); // Right moves its column.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kAttributes && route.top_column == 1 &&
              route.top_row == 1,
          "Lua Attributes/Skills owns its visible column selection", failures);
    runtime.advance_menu_route(0x1000U); // View-only A leaves the page.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kCommand &&
              route.command_section == CommandSection::pocket_secretary &&
              windows.back() == kSidebarWindow && sounds.back() == kMoveSound &&
              legacy_screens.size() == legacy_count_before_attributes,
          "view-only Attributes return fully reinitializes page six without "
          "entering the C++ legacy adapter",
          failures);

    const auto command_reselect_count = reselect_count;
    runtime.advance_menu_route(0x2000U); // C: reselect and refresh.
    route = runtime.menu_route_snapshot();
    check(route.command_section == CommandSection::pocket_secretary &&
              reselect_count == command_reselect_count + 1,
          "C reselects the leader and returns to page six", failures);
    check(std::find(sounds.begin(), sounds.end(), kSelectSound) !=
              sounds.end(),
          "command action uses the select sound", failures);

    runtime.advance_menu_route(0x0400U); // page 6 -> 5.
    runtime.advance_menu_route(0x0400U); // page 5 -> 4 (Cyberware).
    check(runtime.menu_route_snapshot().command_section ==
              CommandSection::cyberware,
          "command navigation reaches Cyberware", failures);
    const auto legacy_count_before_cyberware = legacy_screens.size();
    runtime.advance_menu_route(0x1000U); // A opens the wait-only screen.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kCyberware &&
              route.command_section == CommandSection::cyberware &&
              legacy_screens.size() == legacy_count_before_cyberware,
          "Cyberware is a Lua wait screen, not a legacy adapter", failures);
    runtime.advance_menu_route(0x0002U); // held input is not a new edge.
    check(runtime.menu_route_snapshot().top_screen == kCyberware,
          "Cyberware waits through held-only input", failures);
    runtime.advance_menu_route(0x0100U); // a fresh Up edge returns.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kCommand &&
              route.command_section == CommandSection::cyberware,
          "any fresh controller edge returns to the selected command page",
          failures);
    // Lua owns Clips selection/prompt/trade/distribution/acknowledgement; host owns typed party/ammo facts and persistence.
    runtime.advance_menu_route(0x0400U); // Cyberware -> Attributes.
    runtime.advance_menu_route(0x0400U); // Attributes -> Clips.
    route = runtime.menu_route_snapshot();
    check(route.command_section == CommandSection::clips,
          "command route reaches the Clips page", failures);
    runtime.advance_menu_route(0x4000U); // open Clips.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kClips &&
              route.command_section == CommandSection::clips &&
              route.top_action_id == "reload",
          "Clips selector opens with Reload selected", failures);
    runtime.advance_menu_route(0x4000U); // enter reload prompt.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kReloadConfirm && route.top_yes == false,
          "reload prompt defaults to No", failures);
    runtime.advance_menu_route(0x1000U); // B is ignored by prompt.
    check(runtime.menu_route_snapshot().top_screen == kReloadConfirm,
          "reload prompt ignores B", failures);
    runtime.advance_menu_route(0x4000U); // No exits silently.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kCommand &&
              route.command_section == CommandSection::clips &&
              party[0].clips == 3U && party[0].rounds == 20U &&
              ammo_commits.empty(),
          "No returns to Command without changing live ammo", failures);
    runtime.advance_menu_route(0x4000U); // reopen Clips.
    party[0].rounds = 0U;
    runtime.advance_menu_route(0x4000U); // direct reload, then message.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMessage && route.top_message == 4 &&
              party[0].clips == 2U && party[0].rounds == 30U &&
              !ammo_commits.empty() && ammo_commits.back() ==
                  std::array<int, 3>{0, 2, 30},
          "direct reload commits one clip and clamps rounds to item capacity",
          failures);
    runtime.advance_menu_route(0x4000U); // acknowledge result.
    check(runtime.menu_route_snapshot().top_screen == kCommand &&
              runtime.menu_route_snapshot().command_section ==
                  CommandSection::clips,
          "reload result returns to the selected Command page", failures);
    // The ROM tests +0x4F as a signed byte. Values 0x80..0xFF take the same
    // empty-reserve path, clear the byte, and then show Function Aborted.
    party[0].clips = 0xFFU;
    const auto commits_before_signed_reserve = ammo_commits.size();
    runtime.advance_menu_route(0x4000U); // open Clips.
    runtime.advance_menu_route(0x4000U); // common signed-byte ammo gate.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMessage && route.top_message == 21 &&
              party[0].clips == 0U &&
              ammo_commits.size() == commits_before_signed_reserve + 1U &&
              ammo_commits.back() == std::array<int, 3>{0, 0, 30},
          "signed-negative reserve clears before Function Aborted", failures);
    runtime.advance_menu_route(0x4000U);
    // Distribute tests the high-byte +0x10 status bits, including the
    // remainder recipient, then verifies every modified record is committed.
    party[0].clips = 2U;
    party[1].clips = 5U;
    runtime.advance_menu_route(0x4000U); // open Clips.
    runtime.advance_menu_route(0x0800U); // Trade.
    runtime.advance_menu_route(0x0800U); // Distribute.
    check(runtime.menu_route_snapshot().top_action_id == "distribute",
          "Clips selector reaches Distribute", failures);
    const auto commits_before_distribution = ammo_commits.size();
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMessage && route.top_message == 5 &&
              party[0].clips == 3U && party[1].clips == 4U &&
              party[2].clips == 3U &&
              ammo_commits.size() == commits_before_distribution + 3U,
          "Distribute writes the quotient to all records and adds remainder",
          failures);
    runtime.advance_menu_route(0x4000U);
    party[1].status = 1U; // clear remainder marker for Trade eligibility.
    party[2].status = 1U; // second eligible recipient for cursor cycling.
    party[2].clips = 3U;
    runtime.advance_menu_route(0x4000U); // open Clips.
    runtime.advance_menu_route(0x0800U); // Trade.
    runtime.advance_menu_route(0x4000U); // open filtered Clip Trade.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kClipTrade &&
              route.top_action_id == "increase" &&
              route.top_quantity == 3 && route.top_recipient == 1,
          "Clip Trade carries Lua-selected recipient and quantity to presenter",
          failures);
    runtime.advance_menu_route(0x0800U); // Decrease Clips.
    runtime.advance_menu_route(0x0800U); // Trade Clips.
    runtime.advance_menu_route(0x0800U); // Change Recipient.
    runtime.advance_menu_route(0x4000U); // Ricky -> third source record.
    check(runtime.menu_route_snapshot().top_recipient == 2,
          "Change Recipient advances through the filtered active roster",
          failures);
    runtime.advance_menu_route(0x4000U); // third record -> Ricky.
    check(runtime.menu_route_snapshot().top_recipient == 1,
          "Change Recipient wraps to the first eligible runner", failures);
    runtime.advance_menu_route(0x0400U); // Trade Clips.
    runtime.advance_menu_route(0x0400U); // Decrease Clips.
    runtime.advance_menu_route(0x4000U); // quantity 3 -> 2.
    runtime.advance_menu_route(0x0800U); // Trade Clips.
    runtime.advance_menu_route(0x4000U); // transfer two.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMessage && route.top_message == 5 &&
              party[0].clips == 1U && party[1].clips == 6U &&
              party[2].clips == 3U,
          "Clip Trade commits source and destination ammunition", failures);
    runtime.advance_menu_route(0x4000U);
    party[2].status = 1U;
    // The ROM accumulates the active reserve with byte addition. If the byte
    // wraps to zero, the division/write loop is skipped and the records stay
    // unchanged, even though the completion message is still displayed.
    party[0].clips = 100U;
    party[1].clips = 100U;
    party[2].clips = 56U;
    party[0].status = 1U;
    party[1].status = 1U;
    const auto commits_before_wrapped_distribution = ammo_commits.size();
    runtime.advance_menu_route(0x4000U); // open Clips.
    runtime.advance_menu_route(0x0800U); // Trade.
    runtime.advance_menu_route(0x0800U); // Distribute.
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMessage && route.top_message == 5 &&
              party[0].clips == 100U && party[1].clips == 100U &&
              party[2].clips == 56U &&
              ammo_commits.size() == commits_before_wrapped_distribution,
          "Distribute preserves records when the source byte total wraps to zero",
          failures);
    runtime.advance_menu_route(0x4000U);
    // A lone active runner has no Trade recipient; zero reserve takes the
    // ROM common-gate abort route before the selected command is dispatched.
    party[2].status = 0U;
    party[1].status = 0U;
    runtime.advance_menu_route(0x4000U); // open Clips.
    runtime.advance_menu_route(0x0800U); // Trade.
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMessage && route.top_message == 3,
          "Trade with no eligible teammate displays the source no-party result",
          failures);
    runtime.advance_menu_route(0x4000U);
    party[0].clips = 0U;
    runtime.advance_menu_route(0x4000U); // open Clips.
    runtime.advance_menu_route(0x4000U); // common ammo gate.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMessage && route.top_message == 21,
          "zero reserve follows the source Function Aborted exit", failures);
    runtime.advance_menu_route(0x4000U);
    party[0].clips = 3U;
    party[1].status = 1U;
    runtime.advance_menu_route(0x4000U); // open Clips.
    runtime.advance_menu_route(0x0400U); // wrap from Reload to Cancel.
    check(runtime.menu_route_snapshot().top_action_id == "cancel",
          "Left wraps the Clips selector from Reload to Cancel", failures);
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMessage && route.top_message == 21,
          "Cancel displays the ROM Function Aborted message", failures);
    runtime.advance_menu_route(0x4000U);
    check(runtime.menu_route_snapshot().top_screen == kCommand &&
              runtime.menu_route_snapshot().command_section ==
                  CommandSection::clips,
          "message acknowledgement restores the Clips command page", failures);

    // Lua owns inventory selector/discard/trade/First Aid inputs; host exposes typed records and commits.
    party[0].inventory[1] = 3U;
    party[0].phase[1] = 0U;
    party[0].weapon_slot = 0;
    party[0].weapon_code = 2U;
    party[0].rounds = 30U;
    runtime.advance_menu_route(0x0400U); // Clips -> inventory right.
    runtime.advance_menu_route(0x4000U); // Open selected item.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kItemAction &&
              route.top_action_id == "equip_or_use" &&
              route.top_item_slot == 1 && route.top_item_code == 3,
          "Lua item-action route opens with the selected template item",
          failures);
    runtime.advance_menu_route(0x0C00U); // Simultaneous Left+Right: ROM checks Left first.
    check(runtime.menu_route_snapshot().top_action_id == "cancel",
          "simultaneous item-action directions follow ROM Left priority",
          failures);
    runtime.advance_menu_route(0x0800U); // Right wraps Cancel to Equip/Use.
    runtime.advance_menu_route(0x4000U); // Equip the L36.
    route = runtime.menu_route_snapshot();
    if (!(route.top_screen == kCommand &&
          route.command_section == CommandSection::inventory_right &&
          party[0].weapon_slot == 1 && party[0].weapon_code == 3U &&
          party[0].rounds == 12U && inventory_commits == 1)) {
        std::cerr << "inventory equipment debug: screen=" << route.top_screen
                  << " command_section_present="
                  << route.command_section.has_value()
                  << " slot=" << party[0].weapon_slot
                  << " code=" << static_cast<int>(party[0].weapon_code)
                  << " rounds=" << static_cast<int>(party[0].rounds)
                  << " commits=" << inventory_commits << '\n';
    }
    check(route.top_screen == kCommand &&
              route.command_section == CommandSection::inventory_right &&
              party[0].weapon_slot == 1 && party[0].weapon_code == 3U &&
              party[0].rounds == 12U && inventory_commits == 1,
          "Lua equipment action writes the selected weapon and its capacity",
          failures);

    runtime.advance_menu_route(0x4000U); // Open the L36 action row.
    runtime.advance_menu_route(0x0800U); // Discard.
    runtime.advance_menu_route(0x0800U); // Trade.
    runtime.advance_menu_route(0x4000U); // Open recipient prompt.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kInventoryTrade && route.top_recipient == 1 &&
              route.top_destination_slot == 0 &&
              route.top_recipient_full == false && route.top_yes == false,
          "Lua Trade starts with the first active recipient and No selected",
          failures);
    runtime.advance_menu_route(0x0800U); // Yes.
    runtime.advance_menu_route(0x4000U); // Transfer.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kCommand &&
              route.command_section == CommandSection::inventory_right &&
              party[0].inventory[1] == 0U && party[0].weapon_slot == -1 &&
              party[0].rounds == 12U && party[1].inventory[0] == 3U &&
              inventory_commits == 2,
          "Lua Trade clears source equipment but preserves loaded rounds",
          failures);

    party[0].inventory[2] = 2U;
    runtime.advance_menu_route(0x0400U); // Inventory left.
    runtime.advance_menu_route(0x0200U); // Row one.
    runtime.advance_menu_route(0x4000U); // Open item actions.
    runtime.advance_menu_route(0x0800U); // Discard.
    runtime.advance_menu_route(0x4000U); // Confirmation starts at No.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kDiscardConfirm && route.top_yes == false &&
              route.top_item_slot == 2,
          "Lua discard confirmation starts at No for the selected cell",
          failures);
    runtime.advance_menu_route(0x0800U); // Yes.
    runtime.advance_menu_route(0x2000U); // C confirms discard (ROM 0x12750).
    check(runtime.menu_route_snapshot().top_screen == kCommand &&
              party[0].inventory[2] == 0U && inventory_commits == 3,
          "Lua discard commits the cell removal and returns to inventory",
          failures);

    party[0].inventory[4] = 0x10U;
    party[0].phase[4] = 1U;
    party[0].skills.biotech = 4;
    party[0].attributes.body = 9;
    runtime.advance_menu_route(0x0200U); // Row two.
    runtime.advance_menu_route(0x4000U); // Open actions.
    runtime.advance_menu_route(0x4000U); // First Aid.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kFirstAid && route.top_row == 0 &&
              route.top_targets == std::vector<int>{0, 1},
          "Lua First Aid builds the ROM-order active-party target list",
          failures);
    runtime.advance_menu_route(0x1000U); // B confirms; ROM shares A/B/C target path.
    route = runtime.menu_route_snapshot();
    if (!(route.top_screen == kMessage && route.top_message == 9 &&
          route.top_target == 0 && party[0].inventory[4] == 0U &&
          party[0].physical == 2U && party[0].stun == 2U &&
          party[0].state_function == 0xB45CU && inventory_commits == 4 &&
          first_aid_roll == std::array<int, 2>{4, 5})) {
        std::cerr << "inventory first aid debug: screen=" << route.top_screen
                  << " message=" << route.top_message.value_or(-1)
                  << " target=" << route.top_target.value_or(-1)
                  << " item=" << static_cast<int>(party[0].inventory[4])
                  << " physical=" << static_cast<int>(party[0].physical)
                  << " stun=" << static_cast<int>(party[0].stun)
                  << " continuation=" << party[0].state_function
                  << " commits=" << inventory_commits
                  << " roll=" << first_aid_roll[0] << ','
                  << first_aid_roll[1] << '\n';
    }
    check(route.top_screen == kMessage && route.top_message == 9 &&
              route.top_target == 0 && party[0].inventory[4] == 0U &&
              party[0].physical == 2U && party[0].stun == 2U &&
              party[0].state_function == 0xB45CU && inventory_commits == 4 &&
              first_aid_roll == std::array<int, 2>{4, 5},
          "B-confirmed Lua medkit commits meter, item, continuation, and ROM roll inputs",
          failures);
    runtime.advance_menu_route(0x4000U);
    check(runtime.menu_route_snapshot().top_screen == kCommand &&
              runtime.menu_route_snapshot().command_section ==
                  CommandSection::inventory_left,
          "First Aid result returns to the inventory grid", failures);

    party[0].inventory[4] = 0x11U;
    party[0].phase[4] = 1U;
    runtime.advance_menu_route(0x4000U); // Reopen the selected cell.
    runtime.advance_menu_route(0x4000U); // Equip/Use opens First Aid.
    check(runtime.menu_route_snapshot().top_screen == kFirstAid,
          "slap patch reopens the Lua First Aid target screen", failures);
    runtime.advance_menu_route(0x2000U); // C confirms through ROM 0x1251C.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMessage && route.top_message == 10 &&
              route.top_target == 0 && party[0].inventory[4] == 0U &&
              party[0].stun == 4U && inventory_commits == 5,
          "C-confirmed slap patch applies the ROM target effect and consumes one item",
          failures);

    runtime.close_menu_route();
    check(!runtime.menu_route_snapshot().open && closed_count == 3,
          "host scene transition closes the complete route", failures);

    // The native menu bridge should expose runner state as named facts and
    // merge those facts back into +0x10 without dropping bits it does not own.
    // Heal All at ROM 0x59BCC clears dead/downed and fills +0x4C/+0x9C.
    const auto party_before_semantic_route = party;
    const auto unlocks_before_semantic_route = debug_unlock_consumptions;
    const auto closes_before_semantic_route = closed_count;
    party[0].status = 0xD1U; // active, down, dead, plus preserved unknown bit.
    party[1].status = 0xA3U; // active, remainder marker, two unknown bits.
    party[2].status = 0x48U; // dead plus an unknown bit.
    pocket_extra_row = true;
    check(runtime.open_menu_route(kCommand),
          "open command for semantic runner-fact route", failures);
    runtime.advance_menu_route(0x4000U); // Pocket Secretary.
    for (int row = 0; row < 6; ++row) {
        runtime.advance_menu_route(0x0200U);
    }
    runtime.advance_menu_route(0x4000U); // Debug menu.
    for (int row = 0; row < 4; ++row) {
        runtime.advance_menu_route(0x0200U);
    }
    runtime.advance_menu_route(0x4000U); // Heal All.
    check(party[0].status == 0x81U && party[1].status == 0xA3U &&
              party[2].status == 0x08U && party[0].physical == 10U &&
              party[0].stun == 10U,
          "semantic runner facts clear only down/dead and preserve unrelated status bits",
          failures);
    runtime.close_menu_route();
    party = party_before_semantic_route;
    debug_unlock_consumptions = unlocks_before_semantic_route;
    closed_count = closes_before_semantic_route;

    party[0].attributes.quickness = 12;
    party[0].attributes.intelligence = 12;
    party[0].skills.computer = 12;
    matrix_world_state.field.alarm = false;
    action_rolls.clear();
    forced_roll_successes = 2;
    pocket_extra_row = true;
    check(runtime.open_menu_route(kCommand),
          "open command for Matrix debug route", failures);
    runtime.advance_menu_route(0x4000U); // Pocket Secretary.
    for (int row = 0; row < 6; ++row) {
        runtime.advance_menu_route(0x0200U);
    }
    runtime.advance_menu_route(0x4000U); // Debug menu.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kDebugMenu,
          "development debug menu remains reachable", failures);
    for (int row = 0; row < 3; ++row) {
        runtime.advance_menu_route(0x0200U);
    }
    runtime.advance_menu_route(0x4000U); // Pick System.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kDebugPickSystem && route.top_text == "00",
          "Pick System opens at ROM system zero", failures);
    for (int system = 0; system < 25; ++system) {
        runtime.advance_menu_route(0x0200U);
    }
    route = runtime.menu_route_snapshot();
    check(route.top_text == "24",
          "Pick System clamps at the 25th ROM system", failures);
    runtime.advance_menu_route(0x0200U);
    check(runtime.menu_route_snapshot().top_text == "24",
          "Pick System does not step past the last ROM system", failures);
    for (int system = 0; system < 24; ++system) {
        runtime.advance_menu_route(0x0100U);
    }
    check(runtime.menu_route_snapshot().top_text == "00",
          "Pick System returns to system zero", failures);
    matrix_world_state.run = matrix_run(
        ScriptMatrixRunStatus::active, ScriptMatrixRunNode::datastore,
        ScriptMatrixRunAction::delete_file, "Dead Projects", 0, 30, true,
        1);
    runtime.advance_menu_route(0x4000U); // Jack in.
    check(runtime.menu_route_snapshot().top_screen == kMatrixEntry &&
              sounds.back() == 0x1AU && debug_unlock_consumptions == 1,
          "Matrix entry plays the ROM jack-in effect and consumes the title unlock",
          failures);
    advance_menu_frames(runtime, 20);
    check(runtime.menu_route_snapshot().top_screen == kMatrixEntry,
          "Matrix entry keeps the source 21-VBlank transition (0xC24 d5=0x14)", failures);
    runtime.advance_menu_route(0U);
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kCyberdeck &&
              route.top_option_labels.size() == 16U &&
              route.top_matrix_state_present &&
              route.top_matrix_system_id == 0 && route.top_matrix_node == 0 &&
              matrix_world_state.run.has_value() &&
              matrix_world_state.run->status ==
                  ScriptMatrixRunStatus::inactive &&
              matrix_world_state.run->target_system_id ==
                  std::optional<int>{1} &&
              matrix_world_state.map_knowledge.has_value() &&
              matrix_world_state.map_knowledge->system_id == 0U &&
              matrix_world_state.map_knowledge->rows[6][7].analysis_level == 2U &&
              matrix_world_state.map_knowledge->rows[6][7].security_color ==
                  shadowrun::ghidra_conversion::scripting::ScriptMatrixSecurityColor::blue &&
              matrix_world_state.map_knowledge->rows[0][0].revealed &&
              deck_enter_count == 1,
          "jack-in enters the source Cyberdeck and keeps an off-target objective inactive",
          failures);
    runtime.close_menu_route();
    runtime = GameScriptRuntime{};
    const bool matrix_action_package_loaded = runtime.load_package(
        std::filesystem::path(SHADOWRUN_GAMEPLAY_SCRIPT_ROOT));
    check(matrix_action_package_loaded,
          "reload gameplay Lua for an independent no-IC Matrix fixture",
          failures);
    runtime.set_menu_route_bindings(matrix_visual_bindings);
    ScriptMenuRouteStartArguments node_route_arguments{};
    node_route_arguments.matrix_system_id = 0U;
    node_route_arguments.matrix_node_id = 4U;
    node_route_arguments.matrix_previous_node_id = 0U;
    node_route_arguments.matrix_node_ic_condition = 0U;
    node_route_arguments.matrix_node_analysis_level = 0U;
    const bool node_route_opened =
        runtime.open_menu_route(kMatrixNodeAction, node_route_arguments);
    route = runtime.menu_route_snapshot();
    if (!node_route_opened || route.top_matrix_previous_node != 0 ||
        !route.top_matrix_node_status.has_value()) {
        std::cerr << "no-IC CPU route diagnostic: opened="
                  << node_route_opened << " failure=\"" << runtime.failure()
                  << "\" screen=" << route.top_screen
                  << " system=" << route.top_matrix_system_id.value_or(-1)
                  << " node=" << route.top_matrix_node.value_or(-1)
                  << " previous="
                  << route.top_matrix_previous_node.value_or(-1)
                  << " title=\"" << route.top_title << "\" phase=\""
                  << route.top_matrix_phase << "\" options="
                  << route.top_option_labels.size() << '\n';
    }
    check(node_route_opened && route.top_screen == kMatrixNodeAction &&
              route.top_option_labels == std::vector<std::string>{
                  "Go To Node", "Cancel Alert", "Crash System"} &&
              route.top_matrix_state_present && route.top_matrix_node == 4 &&
              route.top_matrix_previous_node == 0 &&
              route.top_matrix_phase == "node" &&
              !route.top_matrix_traversal_view.has_value() &&
              route.top_matrix_world_effect_gate_negative ==
                  std::optional<bool>{false},
          "the no-IC CPU fixture opens the Lua node-action menu",
          failures);
    check(matrix_world_state.map_knowledge.has_value() &&
              matrix_world_state.map_knowledge->rows[4][7].analysis_level == 0U &&
              matrix_world_state.map_knowledge->rows[6][7].analysis_level == 2U &&
              matrix_world_state.map_knowledge->rows[6][7].security_color ==
                  shadowrun::ghidra_conversion::scripting::ScriptMatrixSecurityColor::blue,
          "CPU entry records analysis without changing SAN knowledge or color",
          failures);
    if (route.top_matrix_node_status.has_value()) {
        const auto& node_status = *route.top_matrix_node_status;
        if (!node_status.file_class_label.empty() ||
            node_status.alert_band_label != "  ???  " ||
            node_status.action_difficulty != -1 ||
            node_status.world_model_id !=
                shadowrun::ghidra_conversion::scripting::
                    ScriptMatrixWorldModelId::central_processing_unit) {
            std::cerr << "no-IC CPU status diagnostic: class=\""
                      << node_status.file_class_label
                      << "\" band=\"" << node_status.alert_band_label
                      << "\" difficulty=" << node_status.action_difficulty
                      << " model=" << static_cast<int>(node_status.world_model_id)
                      << '\n';
        }
    }
    check(route.top_matrix_node_status.has_value() &&
              route.top_matrix_node_status->file_class_label.empty() &&
              route.top_matrix_node_status->alert_band_label == "  ???  " &&
              route.top_matrix_node_status->action_difficulty == -1 &&
              route.top_matrix_node_status->world_model_id ==
                  shadowrun::ghidra_conversion::scripting::
                      ScriptMatrixWorldModelId::central_processing_unit,
          "Lua preserves hidden node details and the ROM-selected world model as typed values",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    QImage node_actual;
    const std::filesystem::path node_assets(SHADOWRUN_MATRIX_MAP_ASSET_ROOT);
    const QImage node_font = QImage(QString::fromStdString(
        (node_assets / "cyberspace/matrix/system-map-font.bmp").string()));
    const auto changed_pixels = [](const QImage& left, const QImage& right, const QRect& bounds) {
        std::size_t count = 0;
        for (int y = bounds.top(); y <= bounds.bottom(); ++y) for (int x = bounds.left(); x <= bounds.right(); ++x)
            if (left.pixelColor(x, y) != right.pixelColor(x, y)) ++count;
        return count;
    };
    const auto node_background_for = [&node_assets](const auto& snapshot) {
        const auto& status = snapshot.top_matrix_node_status;
        const auto profile = status.has_value()
            ? std::clamp(status->background_profile, 0, 4)
            : 0;
        const auto theme = status.has_value()
            ? std::clamp(status->palette_theme, 1, 4)
            : 1;
        const auto alias = "cyberspace/matrix/node-background-profile-" +
            std::to_string(profile) + "-color-" +
            std::to_string(theme) + ".bmp";
        return QImage(QString::fromStdString((node_assets / alias).string()));
    };
    const auto node_cursor_for = [&node_assets](const auto& snapshot) {
        const auto& status = snapshot.top_matrix_node_status;
        const auto theme = status.has_value()
            ? std::clamp(status->palette_theme, 1, 4)
            : 1;
        const auto alias = "cyberspace/matrix/node-action-cursor-color-" +
            std::to_string(theme) + ".bmp";
        return QImage(QString::fromStdString((node_assets / alias).string()));
    };
    const auto render_node_panel = [&node_cursor_for](QImage& image, const QImage& font,
                                                     const QImage& background, const auto& snapshot) {
        image = QImage(320, 224, QImage::Format_ARGB32);
        image.fill(QColor(255, 0, 255));
        QPainter painter(&image);
        return paint_matrix_node_action_panel(painter, font, background, node_cursor_for(snapshot), snapshot);
    };
    const bool node_painted = render_node_panel(node_actual, node_font, node_background_for(route), route);
    check(node_painted,
          "no-IC Lua node-action state reaches the Qt panel presenter", failures);
    const bool node_stale_pixel = has_pixel_color(node_actual, 0, 0, node_actual.width(), node_actual.height(), QColor(255, 0, 255));
    check(!node_stale_pixel,
          "node-action redraw clears all graphics from the previous screen",
          failures);
    const auto has_green_text = [&node_actual](int left, int top, int right, int bottom) {
        return has_pixel_color(node_actual, left, top, right, bottom, QColor(36, 219, 36));
    };
    // 0x1664D8's CPU stream starts "    Central" at $C418, so its first
    // glyph is four cells right of the stream origin (x=128).
    const bool hidden_node_status_matches_rom_rows =
        has_green_text(128, 64, 216, 72) &&
        !has_green_text(104, 56, 232, 64) &&
        has_green_text(120, 80, 176, 88) &&
        has_green_text(176, 80, 192, 88);
    check(hidden_node_status_matches_rom_rows,
          "Matrix keeps unknown status rows at ROM positions and hides the file class",
          failures);
    const bool no_labels_at_panel_header = !has_pixel_color(node_actual, 24, 20, 88, 72, QColor(36, 219, 36));
    check(no_labels_at_panel_header,
          "Matrix node status no longer stacks under the panel header",
          failures);
    bool node_labels_have_separate_rows = true;
    constexpr std::array<int, 3> kNodeActionRows{104, 120, 136};
    for (const auto y0 : kNodeActionRows) {
        const bool row_has_text = has_pixel_color(node_actual, 120, y0, 300, y0 + 10, QColor(36, 219, 36));
        node_labels_have_separate_rows = node_labels_have_separate_rows &&
                                         row_has_text;
    }
    check(node_labels_have_separate_rows,
          "Matrix node actions render below status fields on three distinct rows",
          failures);
    const auto node_artifact = node_artifact_path("node-entry-screen.bmp");
    std::filesystem::create_directories(node_artifact.parent_path());
    check(node_actual.save(QString::fromStdString(node_artifact.string()), "BMP"),
          "write live Matrix node-entry-screen.bmp artifact", failures);
    if (node_menu_render_only) {
        const auto open_node_fixture = [&](auto& fixture, const auto& arguments) {
            (void)fixture.load_package(std::filesystem::path(SHADOWRUN_GAMEPLAY_SCRIPT_ROOT));
            fixture.set_menu_route_bindings(matrix_visual_bindings);
            return fixture.open_menu_route(kMatrixNodeAction, arguments);
        };
        constexpr auto kAttackProgram = ScriptCyberdeckProgramId::attack;
        const auto attack_program_id = static_cast<std::int8_t>(kAttackProgram);
        matrix_deck.active_programs[0] = attack_program_id;
        matrix_deck.ratings[static_cast<std::size_t>(kAttackProgram)] = 4U;

        GameScriptRuntime san_runtime;
        const bool san_package_loaded = san_runtime.load_package(
            std::filesystem::path(SHADOWRUN_GAMEPLAY_SCRIPT_ROOT));
        check(san_package_loaded,
              "load gameplay Lua for the SAN no-IC input fixture", failures);
        san_runtime.set_menu_route_bindings(matrix_visual_bindings);
        ScriptMenuRouteStartArguments san_arguments{};
        san_arguments.matrix_system_id = 0U;
        san_arguments.matrix_node_id = 0U;
        san_arguments.matrix_node_ic_condition = 0U;
        san_arguments.matrix_node_analysis_level = 0U;
        const bool san_opened = san_package_loaded && san_runtime.open_menu_route(
            kMatrixNodeAction, san_arguments);
        auto san_route = san_runtime.menu_route_snapshot();
        check(san_opened && san_route.top_matrix_node == 0 &&
                  san_route.top_matrix_phase == "node" &&
                  san_route.top_option_labels ==
                      std::vector<std::string>{"Enter System"} &&
                  san_route.top_row == 0,
              "no-IC SAN opens with Enter System selected", failures);
        check(matrix_deck.active_programs[0] == attack_program_id,
              "SAN fixture keeps Attack loaded in the active program slot",
              failures);

        QImage san_actual;
        const auto san_background = node_background_for(san_route);
        const bool san_painted = render_node_panel(san_actual, node_font, san_background, san_route);
        check(san_painted,
              "no-IC SAN node menu reaches the Qt panel presenter", failures);
        const bool san_enter_system_text_at_rom_row = has_pixel_color(san_actual, 120, 104, 224, 114, QColor(36, 219, 36));
        bool san_cursor_at_rom_row = false;
        for (int y = 104; y < 112; ++y) {
            for (int x = 96; x < 104; ++x) {
                san_cursor_at_rom_row = san_cursor_at_rom_row ||
                    san_actual.pixelColor(x, y) !=
                        san_background.pixelColor(x, y);
            }
        }
        check(san_enter_system_text_at_rom_row && san_cursor_at_rom_row,
              "SAN renders the selected Enter System row and cursor at ROM coordinates",
              failures);
        const auto san_artifact = node_artifact_path("san-enter-system-no-ic.bmp");
        check(san_actual.save(QString::fromStdString(san_artifact.string()),
                              "BMP"),
              "write SAN no-IC node menu capture", failures);

        const auto san_gate_count_before = action_rolls.size();
        const auto san_deck_commits_before = matrix_deck_commits;
        const auto attack_phase_before = matrix_deck_slots[0].phase;
        forced_roll_successes = 2;
        san_runtime.advance_menu_route(kPadConfirm);
        san_route = san_runtime.menu_route_snapshot();
        check(san_route.top_matrix_phase == "link_select" &&
                  san_route.top_matrix_pending_action == "enter_system",
              "A selects Enter System while an Attack program is slotted",
              failures);
        check(action_rolls.size() == san_gate_count_before + 1U &&
                  matrix_deck_commits == san_deck_commits_before &&
                  matrix_deck_slots[0].phase == attack_phase_before,
              "SAN Enter System uses its action gate without firing Attack",
              failures);

        GameScriptRuntime live_ic_runtime;
        const bool live_ic_package_loaded = live_ic_runtime.load_package(
            std::filesystem::path(SHADOWRUN_GAMEPLAY_SCRIPT_ROOT));
        check(live_ic_package_loaded,
              "load gameplay Lua for the live-IC input fixture", failures);
        live_ic_runtime.set_menu_route_bindings(matrix_visual_bindings);
        ScriptMenuRouteStartArguments live_ic_arguments{};
        live_ic_arguments.matrix_system_id = 0U;
        live_ic_arguments.matrix_node_id = 4U;
        live_ic_arguments.matrix_previous_node_id = 0U;
        live_ic_arguments.matrix_node_ic_condition = 1U;
        live_ic_arguments.matrix_node_analysis_level = 0U;
        const bool live_ic_opened = live_ic_package_loaded &&
            live_ic_runtime.open_menu_route(kMatrixNodeAction,
                                            live_ic_arguments);
        auto live_ic_route = live_ic_runtime.menu_route_snapshot();
        check(live_ic_opened && live_ic_route.top_matrix_node == 4 &&
                  live_ic_route.top_matrix_phase == "node",
              "live-IC CPU opens in the combat node phase", failures);
        const auto live_ic_gate_count_before = action_rolls.size();
        const auto live_ic_deck_commits_before = matrix_deck_commits;
        const auto live_ic_attack_phase_before = matrix_deck_slots[0].phase;
        live_ic_runtime.advance_menu_route(kPadDown);
        live_ic_route = live_ic_runtime.menu_route_snapshot();
        check(live_ic_route.top_matrix_phase == "node" &&
                  live_ic_route.top_matrix_pending_action.empty() &&
                  live_ic_route.top_row == 0 &&
                  action_rolls.size() == live_ic_gate_count_before,
              "live IC ignores node-menu cursor input", failures);
        live_ic_runtime.advance_menu_route(kPadConfirm);
        live_ic_route = live_ic_runtime.menu_route_snapshot();
        check(live_ic_route.top_matrix_phase == "node" &&
                  live_ic_route.top_matrix_pending_action.empty() &&
                  action_rolls.size() == live_ic_gate_count_before &&
                  matrix_deck_commits == live_ic_deck_commits_before + 1 &&
                  matrix_deck_slots[0].phase != live_ic_attack_phase_before,
              "live-IC A fires the slotted Attack program without entering a node action",
              failures);
        check(live_ic_route.top_option_labels.empty(),
              "live IC publishes no node-menu options", failures);
        {
            GameScriptRuntime arrival_runtime;
            ScriptMenuRouteStartArguments arrival_arguments{};
            arrival_arguments.matrix_system_id = 0U;
            arrival_arguments.matrix_node_id = 4U;
            arrival_arguments.matrix_previous_node_id = 0U;
            arrival_arguments.matrix_node_ic_condition = 0U;
            arrival_arguments.matrix_node_analysis_level = 0U;
            (void)open_node_fixture(arrival_runtime, arrival_arguments);
            forced_roll_successes = 2;
            arrival_runtime.advance_menu_route(kPadConfirm); // Go To Node.
            for (int step = 0; step < 6; ++step) {
                arrival_runtime.advance_menu_route(static_cast<std::uint16_t>(0x0800U));
                if (arrival_runtime.menu_route_snapshot()
                        .top_matrix_map_cursor_cell ==
                    std::optional<std::array<int, 2>>{
                        std::array<int, 2>{6, 3}}) {
                    break;
                }
            }
            arrival_runtime.advance_menu_route(kPadConfirm);
            const auto arrival = arrival_runtime.menu_route_snapshot();
            check(arrival.top_matrix_node == 1 &&
                      arrival.top_matrix_phase == "node" &&
                      arrival.top_option_labels.empty(),
                  "Go To arrival at a live-IC node shows only the combat view",
                  failures);
        }
        {
            const auto saved_slots = matrix_deck_slots;
            const auto saved_active = matrix_deck.active_programs;
            matrix_deck.active_programs =
                std::array<std::int8_t, 5U>{-1, -1, -1, -1, -1};
            GameScriptRuntime empty_slot_runtime;
            const bool empty_opened = open_node_fixture(empty_slot_runtime, live_ic_arguments);
            const auto rolls = action_rolls.size();
            const auto commits = matrix_deck_commits;
            forced_roll_successes = 2;
            empty_slot_runtime.advance_menu_route(kPadConfirm);
            const auto empty_route = empty_slot_runtime.menu_route_snapshot();
            check(empty_opened && empty_route.top_matrix_phase == "node" &&
                      empty_route.top_matrix_pending_action.empty() &&
                      empty_route.top_title != "Matrix Message" &&
                      empty_route.top_option_labels.empty() &&
                      action_rolls.size() == rolls &&
                      matrix_deck_commits == commits,
                  "live-IC A on an empty slot never reaches a node action",
                  failures);
            matrix_deck.active_programs = saved_active;
            matrix_deck_slots = saved_slots;
        }

        const std::filesystem::path flow_references(
            SHADOWRUN_MATRIX_FLOW_REFERENCE_DIR);
        struct RomNodeMenuFixture {
            const char* name;
            const char* reference;
            std::uint8_t node;
            bool alarm;
            std::vector<std::string> options;
        };
        const std::array<RomNodeMenuFixture, 4> rom_node_menus{{
            {"SAN", "rom_map_f00001_san_node_menu.png", 0U, false,
             {"Enter System"}},
            {"IOP", "rom_map_f00860_iop_node_menu.png", 6U, false,
             {"Leave Node", "Lockout"}},
            {"CPU", "rom_ds1_f00001_cpu_node_menu.png", 4U, true,
             {"Go To Node", "Cancel Alert", "Crash System"}},
            {"DS", "rom_ds2_f00001_ds_node_menu.png", 5U, true,
             {"Leave Node", "Transfer Data", "Erase"}},
        }};
        const auto cram_level_image = [](const QImage& image) { // Normalize both RGB scales to 3-bit CRAM levels.
            std::vector<int> levels;
            const auto rgb = image.convertToFormat(QImage::Format_RGB32);
            levels.reserve(static_cast<std::size_t>(320 * 224 * 3));
            for (int y = 0; y < 224; ++y) {
                for (int x = 0; x < 320; ++x) {
                    const auto pixel = rgb.pixel(x, y);
                    levels.push_back(qRed(pixel) / 32);
                    levels.push_back(qGreen(pixel) / 32);
                    levels.push_back(qBlue(pixel) / 32);
                }
            }
            return levels;
        };
        const auto count_cram_differences = [&](const QImage& actual, const QImage& reference) {
            const auto a = cram_level_image(actual);
            const auto b = cram_level_image(reference);
            int differing = 0;
            for (std::size_t pixel = 0U; pixel < a.size(); pixel += 3U) {
                differing += (a[pixel] != b[pixel] || a[pixel + 1U] != b[pixel + 1U] ||
                              a[pixel + 2U] != b[pixel + 2U]) ? 1 : 0;
            }
            return differing;
        };
        for (const auto& fixture : rom_node_menus) {
            const QImage reference(QString::fromStdString(
                (flow_references / fixture.reference).string()));
            check(reference.size() == QSize(320, 224),
                  std::string("load ROM ") + fixture.name +
                      " node-menu capture",
                  failures);
            if (reference.size() != QSize(320, 224)) continue;
            matrix_world_state.field.alarm = fixture.alarm;
            GameScriptRuntime rom_runtime;
            const bool rom_loaded = rom_runtime.load_package(
                std::filesystem::path(SHADOWRUN_GAMEPLAY_SCRIPT_ROOT));
            rom_runtime.set_menu_route_bindings(matrix_visual_bindings);
            ScriptMenuRouteStartArguments rom_arguments{};
            rom_arguments.matrix_system_id = 0U;
            rom_arguments.matrix_node_id = fixture.node;
            rom_arguments.matrix_node_ic_condition = 0U;
            // 0x54662 ORs analysis level 4 into FFFB30 before drawing.
            rom_arguments.matrix_node_analysis_level = 4U;
            const bool rom_opened = rom_loaded &&
                rom_runtime.open_menu_route(kMatrixNodeAction, rom_arguments);
            const auto rom_route = rom_runtime.menu_route_snapshot();
            check(rom_opened && rom_route.top_matrix_node == fixture.node &&
                      rom_route.top_option_labels == fixture.options &&
                      rom_route.top_matrix_node_status.has_value() &&
                      !rom_route.top_matrix_traversal_view.has_value(),
                  std::string("no-IC ") + fixture.name +
                      " opens the ROM node menu without the 3D view",
                  failures);
            if (!rom_route.top_matrix_node_status.has_value()) continue;
            QImage rom_actual;
            const bool rom_painted = render_node_panel(rom_actual, node_font, node_background_for(rom_route), rom_route);
            const auto differing_pixels = count_cram_differences(rom_actual, reference);
            if (differing_pixels != 0) {
                std::cerr << fixture.name << " node menu differs from "
                          << fixture.reference << " in " << differing_pixels
                          << " pixels\n";
            }
            check(rom_painted && differing_pixels == 0,
                  std::string(fixture.name) +
                      " node menu matches the ROM capture pixel-for-pixel",
                  failures);
            const auto rom_artifact = node_artifact_path(std::string("rom-node-menu-") + fixture.name + ".png");
            (void)rom_actual.save(QString::fromStdString(rom_artifact.string()),
                                  "PNG");
        }
        matrix_world_state.field.alarm = false;

        const auto map_image = [&node_assets](const std::string& relative) {
            return QImage(QString::fromStdString(
                (node_assets / relative).string()));
        };
        const auto link_map_background =
            map_image("cyberspace/matrix/system-map-background.bmp");
        std::array<QImage, 4> link_map_atlases{};
        for (std::size_t palette = 1U; palette <= 3U; ++palette) {
            link_map_atlases[palette] = map_image(
                "cyberspace/matrix/map-tiles-palette-" +
                std::to_string(palette) + ".bmp");
        }
        const auto persona_icon =
            map_image("cyberspace/matrix/map-persona-icon.png");
        const auto link_cursor =
            map_image("cyberspace/matrix/map-link-cursor.png");
        check(persona_icon.size() == QSize(16, 16) &&
                  link_cursor.size() == QSize(16, 16),
              "0x15FBFA/0x15FC04 map sprites are extracted", failures);
        constexpr std::uint16_t kPadRight = 0x0800U;
        constexpr std::uint16_t kPadLeft = 0x0400U;
        constexpr std::uint16_t kPadStart = 0x8000U;
        struct RomLinkMapFixture {
            const char* name;
            const char* reference;
            std::uint8_t node;
            std::optional<std::uint8_t> previous;
            bool alarm;
            std::vector<std::uint16_t> steps;
            std::string phase;
            std::array<int, 2> persona;
            std::array<int, 2> cursor;
        };
        const std::array<RomLinkMapFixture, 3> rom_link_maps{{
            // rom_map: SAN Enter System, link 0 = CPU (A at f34, map f38).
            {"SAN-link-CPU", "rom_map_f00062_san_link_cpu.png", 0U,
             std::nullopt, false, {}, "link_select", {7, 6}, {7, 4}},
            // rom_map: Right steps to link 1 = I/O Port (f190..f204).
            {"SAN-link-IOP", "rom_map_f00204_san_link_iop.png", 0U,
             std::nullopt, false, {kPadRight}, "link_select", {7, 6},
             {5, 5}},
            // rom_ds1: CPU Go To Node starts on node 0 (SAN), f61.
            {"CPU-goto-SAN", "rom_ds1_f00061_cpu_goto_san.png", 4U,
             std::uint8_t{0U}, true, {}, "goto", {7, 4}, {7, 6}},
        }};
        for (const auto& fixture : rom_link_maps) {
            const QImage reference(QString::fromStdString(
                (flow_references / fixture.reference).string()));
            check(reference.size() == QSize(320, 224),
                  std::string("load ROM ") + fixture.name + " map capture",
                  failures);
            if (reference.size() != QSize(320, 224)) continue;
            matrix_world_state.field.alarm = fixture.alarm;
            // Each capture starts from a fresh System 0 jack-in at the SAN.
            matrix_world_state.map_knowledge.reset();
            if (fixture.previous.has_value()) {
                // rom_ds1 reached the CPU from the SAN over link 0; take the
                // same route so the map knowledge matches (0x53782 commit).
                GameScriptRuntime prelude;
                ScriptMenuRouteStartArguments prelude_arguments{};
                prelude_arguments.matrix_system_id = 0U;
                prelude_arguments.matrix_node_id = *fixture.previous;
                prelude_arguments.matrix_node_ic_condition = 0U;
                prelude_arguments.matrix_node_analysis_level = 4U;
                (void)open_node_fixture(prelude, prelude_arguments);
                forced_roll_successes = 2;
                prelude.advance_menu_route(kPadConfirm);
                prelude.advance_menu_route(kPadConfirm);
                check(prelude.menu_route_snapshot().top_matrix_node ==
                          fixture.node,
                      std::string(fixture.name) +
                          " prelude follows SAN link 0 to the CPU",
                      failures);
            }
            GameScriptRuntime map_runtime;
            const bool map_loaded = map_runtime.load_package(
                std::filesystem::path(SHADOWRUN_GAMEPLAY_SCRIPT_ROOT));
            map_runtime.set_menu_route_bindings(matrix_visual_bindings);
            ScriptMenuRouteStartArguments map_arguments{};
            map_arguments.matrix_system_id = 0U;
            map_arguments.matrix_node_id = fixture.node;
            map_arguments.matrix_previous_node_id = fixture.previous;
            map_arguments.matrix_node_ic_condition = 0U;
            map_arguments.matrix_node_analysis_level = 4U;
            const bool map_opened = map_loaded &&
                map_runtime.open_menu_route(kMatrixNodeAction, map_arguments);
            forced_roll_successes = 2;
            map_runtime.advance_menu_route(kPadConfirm);
            for (const auto step : fixture.steps) {
                map_runtime.advance_menu_route(step);
            }
            const auto map_route = map_runtime.menu_route_snapshot();
            check(map_opened && map_route.top_matrix_phase == fixture.phase &&
                      map_route.top_matrix_map_cells_present &&
                      map_route.top_matrix_map_persona_cell ==
                          std::optional<std::array<int, 2>>{fixture.persona} &&
                      map_route.top_matrix_map_cursor_cell ==
                          std::optional<std::array<int, 2>>{fixture.cursor},
                  std::string(fixture.name) +
                      " opens the system map with persona and cursor cells",
                  failures);
            QImage map_actual(320, 224, QImage::Format_ARGB32);
            map_actual.fill(QColor(255, 0, 255));
            QPainter map_painter(&map_actual);
            const bool map_painted = shadowrun::ghidra_conversion::qt_runtime::paint_matrix_link_map(
                map_painter, link_map_background, node_font,
                link_map_atlases, persona_icon, link_cursor, map_route);
            map_painter.end();
            const auto differing_pixels = count_cram_differences(map_actual, reference);
            if (differing_pixels != 0) {
                std::cerr << fixture.name << " map differs from "
                          << fixture.reference << " in " << differing_pixels
                          << " pixels\n";
            }
            check(map_painted && differing_pixels == 0,
                  std::string(fixture.name) +
                      " system map matches the ROM capture pixel-for-pixel",
                  failures);
            (void)map_actual.save(QString::fromStdString(node_artifact_path(std::string("rom-map-") + fixture.name + ".png").string()), "PNG");
            if (fixture.phase == "link_select") {
                // 0x537FA: Left from link 0 scans links 7..1 for the last
                // valid one; Start (FFF0A9 clear) returns to the node menu.
                map_runtime.advance_menu_route(kPadLeft);
                map_runtime.advance_menu_route(kPadStart);
                const auto cancelled = map_runtime.menu_route_snapshot();
                check(cancelled.top_matrix_phase == "node" &&
                          !cancelled.top_matrix_map_cells_present &&
                          cancelled.top_matrix_node == fixture.node,
                      std::string(fixture.name) +
                          " Start cancels the map back to the node menu",
                      failures);
            }
        }
        matrix_world_state.field.alarm = false;

        {
            const QImage ds_reference(QString::fromStdString(
                (flow_references / "rom_ds2_f00019_ds_transfer_row.png")
                    .string()));
            check(ds_reference.size() == QSize(320, 224),
                  "load ROM DS Transfer Data cursor capture", failures);
            matrix_world_state.field.alarm = true;
            matrix_world_state.map_knowledge.reset();
            GameScriptRuntime ds_runtime;
            const bool ds_loaded = ds_runtime.load_package(
                std::filesystem::path(SHADOWRUN_GAMEPLAY_SCRIPT_ROOT));
            ds_runtime.set_menu_route_bindings(matrix_visual_bindings);
            ScriptMenuRouteStartArguments ds_arguments{};
            ds_arguments.matrix_system_id = 0U;
            ds_arguments.matrix_node_id = 5U;
            ds_arguments.matrix_node_ic_condition = 0U;
            ds_arguments.matrix_node_analysis_level = 4U;
            const bool ds_opened = ds_loaded &&
                ds_runtime.open_menu_route(kMatrixNodeAction, ds_arguments);
            const auto slot_before = matrix_deck_slots;
            const auto commits_before = matrix_deck_commits;
            const auto rolls_before = action_rolls.size();
            ds_runtime.advance_menu_route(kPadRight);
            ds_runtime.advance_menu_route(kPadLeft);
            auto ds_route = ds_runtime.menu_route_snapshot();
            check(ds_opened && ds_route.top_matrix_phase == "node" &&
                      ds_route.top_row == std::optional<int>{0} &&
                      matrix_deck_commits == commits_before &&
                      action_rolls.size() == rolls_before,
                  "no-IC node menu ignores Left/Right (no program slot step)",
                  failures);
            ds_runtime.advance_menu_route(kPadDown);
            ds_route = ds_runtime.menu_route_snapshot();
            QImage ds_actual;
            const bool ds_painted = render_node_panel(ds_actual, node_font, node_background_for(ds_route), ds_route);
            int ds_differing = 0;
            if (ds_reference.size() == QSize(320, 224)) {
                ds_differing = count_cram_differences(ds_actual, ds_reference);
            }
            if (ds_differing != 0) {
                std::cerr << "DS Transfer Data cursor differs from ROM f19 in "
                          << ds_differing << " pixels\n";
            }
            check(ds_painted && ds_route.top_row == std::optional<int>{1} &&
                      ds_differing == 0,
                  "Down puts the cursor on Transfer Data exactly as ROM f19",
                  failures);
            (void)ds_actual.save(QString::fromStdString(
                (node_artifact_path("rom-node-menu-DS-transfer-row.png")).string()), "PNG");
            forced_roll_successes = 2;
            ds_runtime.advance_menu_route(kPadConfirm);
            ds_route = ds_runtime.menu_route_snapshot();
            bool slots_unchanged = true;
            for (std::size_t slot = 0U; slot < slot_before.size(); ++slot) {
                slots_unchanged = slots_unchanged &&
                    matrix_deck_slots[slot].phase == slot_before[slot].phase;
            }
            check(ds_route.top_matrix_phase == "node" &&
                      action_rolls.size() == rolls_before + 1U &&
                      matrix_deck_commits == commits_before &&
                      slots_unchanged &&
                      ds_route.top_title == "Matrix Message" &&
                      !ds_route.top_matrix_traversal_view.has_value(),
                  "A at a no-IC DS runs Transfer Data (0x54D3A search), "
                  "not the slotted program",
                  failures);
            // 0x54D26 prints the search stream at $C416 inside the same
            // node window (rom_ds2 f42, before the first 0x54D3A dot).
            const QImage search_reference(QString::fromStdString(
                (flow_references / "rom_ds2_f00042_ds_search.png").string()));
            QImage search_actual;
            const bool search_painted = render_node_panel(search_actual, node_font, node_background_for(ds_route), ds_route);
            int search_differing = -1;
            if (search_reference.size() == QSize(320, 224)) {
                search_differing = 0;
                search_differing = count_cram_differences(search_actual, search_reference);
            }
            if (search_differing != 0) {
                std::cerr << "DS search window differs from ROM f42 in "
                          << search_differing << " pixels\n";
            }
            check(search_painted && search_differing == 0,
                  "Transfer Data search window matches ROM f42", failures);
            (void)search_actual.save(QString::fromStdString(
                (node_artifact_path("rom-node-menu-DS-search.png")).string()), "PNG");
            matrix_world_state.field.alarm = false;
            GameScriptRuntime iop_runtime;
            ScriptMenuRouteStartArguments iop_arguments = ds_arguments;
            iop_arguments.matrix_node_id = 6U;
            const bool iop_opened =
                open_node_fixture(iop_runtime, iop_arguments);
            const auto iop_commits = matrix_deck_commits;
            iop_runtime.advance_menu_route(kPadDown);
            forced_roll_successes = 2;
            iop_runtime.advance_menu_route(kPadConfirm);
            const auto iop_route = iop_runtime.menu_route_snapshot();
            check(iop_opened && iop_route.top_matrix_phase == "node" &&
                      iop_route.top_title == "Matrix Message" &&
                      matrix_deck_commits == iop_commits,
                  "A at a no-IC IOP runs the highlighted Lockout",
                  failures);
            GameScriptRuntime leave_runtime;
            (void)open_node_fixture(leave_runtime, iop_arguments);
            forced_roll_successes = 2;
            leave_runtime.advance_menu_route(kPadConfirm);
            const auto leave_route = leave_runtime.menu_route_snapshot();
            check(leave_route.top_matrix_phase == "link_select" &&
                      leave_route.top_matrix_pending_action == "leave_node" &&
                      leave_route.top_matrix_map_cells_present,
                  "A on Leave Node opens the system map", failures);
        }
        QImage isolated_layer(320, 224, QImage::Format_ARGB32), isolated_hud(320, 384, QImage::Format_ARGB32), empty_icon(24, 16, QImage::Format_ARGB32);
        isolated_layer.fill(Qt::transparent); isolated_hud.fill(Qt::transparent); empty_icon.fill(Qt::transparent);
        std::array<QImage, 4> approach_backgrounds{};
        approach_backgrounds[0] = isolated_layer; approach_backgrounds[0].fill(Qt::black);
        std::array<std::array<QImage, 5>, 6> approach_models{};
        approach_models[1][0] = QImage(QString::fromStdString(
            (node_assets / "cyberspace/matrix/world-model-1-security-color-0.png").string()));
        auto approach = route;
        auto& approach_view = approach.top_matrix_traversal_view.emplace();
        approach_view.world_model_id = shadowrun::ghidra_conversion::scripting::ScriptMatrixWorldModelId::central_processing_unit;
        approach_view.world_entry_phase = 1; approach_view.hud_visible = false; approach_view.ic_visible = false;
        const auto nonblack_bounds = [](const QImage& image) { QRect bounds; for (int y = 0; y < image.height(); ++y) for (int x = 0; x < image.width(); ++x) if ((image.pixel(x, y) & 0xFFFFFFU) != 0U) bounds |= QRect(x, y, 1, 1); return bounds; };
        std::vector<QImage> approach_render_frames(76);
        const auto approach_fixture = std::filesystem::path(SHADOWRUN_GAMEPLAY_SCRIPT_ROOT).parent_path() /
            "tests_lua/fixtures/matrix_approach";
        struct ApproachCapture { int frame; const char* image; QPoint origin; QRect canvas; };
        for (const auto& capture : std::array<ApproachCapture, 3>{{{4, "04", {157, 99}, {158, 99, 4, 5}}, {33, "33", {138, 70}, {138, 70, 43, 43}}, {75, "75", {110, 28}, {110, 28, 96, 80}}}}) {
            approach_view.model_canvas_x = capture.canvas.x(); approach_view.model_canvas_y = capture.canvas.y();
            approach_view.model_canvas_width = capture.canvas.width(); approach_view.model_canvas_height = capture.canvas.height();
            approach_view.model_approach_sprite_frame = capture.frame;
            const auto reference = approach_fixture / (std::string("approach_render_") + capture.image + ".png");
            const QImage independent(QString::fromStdString(reference.string()));
            auto& sprite = approach_render_frames[static_cast<std::size_t>(capture.frame)];
            sprite = independent.convertToFormat(QImage::Format_ARGB32);
            sprite.setAlphaChannel(sprite.createMaskFromColor(Qt::black, Qt::MaskOutColor));
            sprite = sprite.copy(QRegion(QBitmap::fromImage(sprite.createAlphaMask())).boundingRect());
            QImage actual(320, 224, QImage::Format_ARGB32); actual.fill(Qt::black);
            QPainter painter(&actual);
            const auto painted = paint_matrix_traversal_view(painter, approach_backgrounds, approach_models, {}, {}, {},
                isolated_hud, isolated_layer, {}, {}, {}, {}, node_font, {}, empty_icon, {}, approach,
                {}, {}, {}, approach_render_frames);
            painter.end();
            QImage expected(320, 224, QImage::Format_ARGB32); expected.fill(Qt::black);
            QPainter reference_painter(&expected); reference_painter.drawImage(capture.origin, independent); reference_painter.end();
            (void)actual.save(QString::fromStdString((std::filesystem::path(SHADOWRUN_MATRIX_NODE_ACTION_ARTIFACT_DIR) / ("approach-" + std::string(capture.image) + ".png")).string()), "PNG");
            check(painted && independent.size() == QSize(96, 80) &&
                      actual == expected,
                  "Matrix approach CPU pixels match independent ROM frames 150/250/377", failures); if (painted && independent.size() == QSize(96, 80) && actual == expected) std::cout << "PASS Matrix approach GPGX frame " << capture.frame << " exact pixels\n";
        }
        // Independent GPGX IC pixels; Trace crops exclude separately timed effect SAT entries.
        struct IcCapture { const char* file; int mode, phase, x, y, crop_y; };
        const std::array<IcCapture, 40> ic_captures{{
            {"ic_unknown_00.png", -1, 1, 144, 62, 0}, {"ic_unknown_01.png", -1, 2, 144, 62, 0}, {"ic_unknown_02.png", -1, 3, 145, 63, 0},
            {"ic_unknown_03.png", -1, 4, 146, 65, 0}, {"ic_unknown_04.png", -1, 5, 146, 66, 0}, {"ic_unknown_05.png", -1, 0, 144, 65, 0},
            {"ic_barrier_02.png", 1, 3, 145, 65, 0}, {"ic_barrier_03.png", 1, 0, 145, 65, 0}, {"ic_barrier_04.png", 1, 1, 145, 65, 0},
            {"ic_barrier_05.png", 1, 2, 145, 66, 0}, {"ic_killer_01.png", 2, 2, 145, 65, 0}, {"ic_killer_02.png", 2, 3, 145, 65, 0},
            {"ic_killer_03.png", 2, 4, 144, 65, 0}, {"ic_killer_04.png", 2, 5, 146, 65, 0}, {"ic_killer_05.png", 2, 0, 145, 65, 0},
            {"ic_killer_06.png", 2, 1, 145, 65, 0}, {"ic_blaster_02.png", 3, 2, 146, 63, 0}, {"ic_blaster_03.png", 3, 3, 145, 64, 0},
            {"ic_blaster_04.png", 3, 4, 146, 63, 0}, {"ic_blaster_05.png", 3, 5, 145, 64, 0}, {"ic_blaster_06.png", 3, 0, 145, 63, 0},
            {"ic_blaster_07.png", 3, 1, 146, 63, 0}, {"ic_access_01.png", 0, 4, 145, 65, 0}, {"ic_access_02.png", 0, 5, 145, 65, 0},
            {"ic_access_03.png", 0, 6, 145, 65, 0}, {"ic_access_04.png", 0, 9, 145, 65, 0}, {"ic_black_ice_02.png", 8, 8, 143, 66, 0},
            {"ic_black_ice_03.png", 8, 9, 145, 66, 0}, {"ic_black_ice_04.png", 8, 25, 146, 66, 0}, {"ic_black_ice_05.png", 8, 24, 146, 66, 0},
            {"ic_black_ice_06.png", 8, 23, 145, 67, 0}, {"ic_black_ice_07.png", 8, 22, 144, 67, 0}, {"ic_trace_dump_03.png", 6, 3, 147, 66, 36},
            {"ic_trace_dump_04.png", 6, 0, 147, 66, 36}, {"ic_trace_dump_05.png", 6, 1, 147, 66, 36}, {"ic_trace_dump_07.png", 6, 2, 147, 66, 36},
            {"ic_trace_burn_02.png", 7, 3, 147, 66, 25}, {"ic_trace_burn_03.png", 7, 0, 147, 66, 22}, {"ic_trace_burn_04.png", 7, 1, 147, 66, 22},
            {"ic_trace_burn_05.png", 7, 2, 147, 66, 22},
        }};
        std::array<std::vector<QImage>, 10> ic_modes{};
        std::vector<QImage> ic_unknown;
        approach_view.model_canvas_width = approach_view.model_canvas_height = 0;
        approach_view.ic_visible = true;
        for (const auto& capture : ic_captures) {
            auto& frames = capture.mode < 0 ? ic_unknown : ic_modes[static_cast<std::size_t>(capture.mode)];
            if (frames.size() <= static_cast<std::size_t>(capture.phase)) frames.resize(static_cast<std::size_t>(capture.phase + 1));
            const auto asset = std::string("traversal-world-effect-") + (capture.mode < 0 ? "default" : "mode-" + std::to_string(capture.mode)) + "-phase-" + std::to_string(capture.phase) + ".png";
            frames[static_cast<std::size_t>(capture.phase)] = QImage(QString::fromStdString((node_assets / "cyberspace/matrix" / asset).string()));
            approach_view.ic_asset_mode = capture.mode; approach_view.ic_asset_frame = capture.phase;
            approach_view.ic_offset_x = approach_view.ic_offset_y = 0;
            QImage actual(320, 224, QImage::Format_ARGB32); actual.fill(Qt::black);
            QPainter painter(&actual);
            const auto painted = paint_matrix_traversal_view(painter, approach_backgrounds, approach_models, ic_modes, ic_unknown, {},
                isolated_hud, isolated_layer, {}, {}, {}, {}, node_font, {}, empty_icon, {}, approach);
            painter.end();
            QImage reference(QString::fromStdString((std::filesystem::path(SHADOWRUN_GAMEPLAY_SCRIPT_ROOT).parent_path() / "tests_lua/fixtures/matrix_ic_render" / capture.file).string()));
            if (capture.crop_y > 0) reference = reference.copy(0, capture.crop_y, 32, 32);
            const auto expected_bounds = nonblack_bounds(reference), actual_bounds = nonblack_bounds(actual.copy(0, 0, 320, 176));
            const auto expected = reference.copy(expected_bounds), rendered = actual.copy(actual_bounds);
            bool pixels_match = !reference.isNull() && expected.size() == rendered.size();
            for (int y = 0; pixels_match && y < expected.height(); ++y) for (int x = 0; x < expected.width(); ++x) {
                const auto a = rendered.pixelColor(x, y), b = expected.pixelColor(x, y);
                pixels_match = pixels_match && ((a.rgb() & 0xFFFFFFU) != 0U) == ((b.rgb() & 0xFFFFFFU) != 0U) &&
                    std::abs(a.red() - b.red()) <= 3 && std::abs(a.green() - b.green()) <= 3 && std::abs(a.blue() - b.blue()) <= 3;
            }
            check(painted && actual_bounds == expected_bounds.translated(capture.x, capture.y) && pixels_match,
                  std::string("Matrix IC pixels and origin match GPGX ") + capture.file, failures);
            (void)actual.save(QString::fromStdString((std::filesystem::path(SHADOWRUN_MATRIX_NODE_ACTION_ARTIFACT_DIR) / capture.file).string()), "PNG");
        }
        approach_backgrounds[0].fill(Qt::green);
        ic_modes[8].resize(15); ic_modes[8][14] = QImage(QString::fromStdString((node_assets / "cyberspace/matrix/traversal-world-effect-mode-8-phase-14.png").string()));
        approach_view.ic_asset_mode = 8; approach_view.ic_asset_frame = 14;
        QImage black_pause(320, 224, QImage::Format_ARGB32); black_pause.fill(Qt::green);
        QPainter pause_painter(&black_pause);
        check(paint_matrix_traversal_view(pause_painter, approach_backgrounds, approach_models, ic_modes, ic_unknown, {},
            isolated_hud, isolated_layer, {}, {}, {}, {}, node_font, {}, empty_icon, {}, approach), "Black IC pause reaches the presenter", failures);
        pause_painter.end();
        int opaque_black = 0;
        for (int y = 0; y < 176; ++y) for (int x = 0; x < 320; ++x) {
            const auto pixel = ic_modes[8][14].pixelColor(x, y);
            if (pixel.alpha() == 255 && pixel.red() == 0 && pixel.green() == 0 && pixel.blue() == 0 &&
                (black_pause.pixel(x, y) & 0xFFFFFFU) == 0U) ++opaque_black;
        }
        check(opaque_black == 675, "Black IC pause retains all 675 opaque ROM pixels over the world", failures);
        approach_view.deck_portrait_visible = true; approach_view.deck_portrait_x = 16; approach_view.deck_portrait_y = 184;
        const QImage human(QString::fromStdString((node_assets / "field/hud/face-0.bmp").string()));
        QImage portrait_actual(320, 224, QImage::Format_ARGB32); portrait_actual.fill(Qt::black);
        QPainter portrait_painter(&portrait_actual);
        check(paint_matrix_traversal_view(portrait_painter, approach_backgrounds, approach_models, ic_modes, ic_unknown, {},
            isolated_hud, isolated_layer, {}, {}, {}, {}, node_font, {}, empty_icon, {}, approach, human), "Black IC portrait reaches the presenter", failures);
        portrait_painter.end();
        const QImage portrait_expected(QString::fromStdString((std::filesystem::path(SHADOWRUN_GAMEPLAY_SCRIPT_ROOT).parent_path() / "tests_lua/fixtures/matrix_ic_render/black_human_portrait.png").string()));
        bool portrait_matches = portrait_expected.size() == QSize(32, 32);
        for (int y = 0; portrait_matches && y < 32; ++y) for (int x = 0; x < 32; ++x) {
            const auto actual = portrait_actual.pixelColor(x + 16, y + 184), expected = portrait_expected.pixelColor(x, y);
            // Compare exact 3-bit palette indices: GPGX frame 700 expands them to 0..238, assets to 0..255.
            portrait_matches = portrait_matches && (actual.red() * 7 + 127) / 255 == (expected.red() * 7 + 119) / 238 &&
                (actual.green() * 7 + 127) / 255 == (expected.green() * 7 + 119) / 238 && (actual.blue() * 7 + 127) / 255 == (expected.blue() * 7 + 119) / 238;
        }
        check(portrait_matches, "Black IC human portrait matches GPGX frame 700 after Genesis palette expansion", failures);
        approach_backgrounds[0].fill(Qt::black); ic_modes[9].resize(6);
        for (int phase = 0; phase < 6; ++phase) {
            ic_modes[9][phase] = QImage(QString::fromStdString((node_assets / ("cyberspace/matrix/traversal-world-effect-mode-9-phase-" + std::to_string(phase) + ".png")).string()));
            approach_view.ic_asset_mode = 9; approach_view.ic_asset_frame = phase;
            QImage actual(320, 224, QImage::Format_ARGB32); actual.fill(Qt::black); QPainter painter(&actual);
            const bool painted = paint_matrix_traversal_view(painter, approach_backgrounds, approach_models, ic_modes, ic_unknown, {},
                isolated_hud, isolated_layer, {}, {}, {}, {}, node_font, {}, empty_icon, {}, approach); painter.end();
            const QImage expected(QString::fromStdString((std::filesystem::path(SHADOWRUN_GAMEPLAY_SCRIPT_ROOT).parent_path() / "tests_lua/fixtures/matrix_ic_render" / ("ic_crash_" + std::to_string(phase) + ".png")).string()));
            bool matches = expected.size() == QSize(320, 224) && !ic_modes[9][phase].isNull(); int pixels = 0;
            for (int y = 0; matches && y < 176; ++y) for (int x = 0; x < 320; ++x) {
                const auto source = ic_modes[9][phase].pixelColor(x, y), a = actual.pixelColor(x, y), b = expected.pixelColor(x, y);
                if (source.alpha() == 0) { matches = matches && (a.rgb() & 0xFFFFFFU) == 0U; continue; } ++pixels;
                matches = matches && a == source && std::abs(a.red() * 14 / 15 - b.red()) <= 3 && std::abs(a.green() * 14 / 15 - b.green()) <= 3 && std::abs(a.blue() * 14 / 15 - b.blue()) <= 3;
            }
            check(painted && matches && pixels == std::array<int, 6>{748, 827, 1259, 1783, 1476, 913}[phase], "IC crash sprite pixels match GPGX frames 289/295/301/307/313/319", failures);
        }
        // Each sprite is rendered through the presenter and checked against independent GPGX pixels.
        struct PersonaCapture { const char* file; int asset, x, y, pixels; };
        const std::array<PersonaCapture, 7> poses{{
            {"attack_step_1.png", 0, 113, 116, 2361}, {"attack_step_2.png", 1, 124, 116, 2256},
            {"attack_step_3.png", 2, 129, 116, 2199}, {"slow_throw_start.png", 21, 129, 116, 2340},
            {"medic_glow_start.png", 8, 90, 107, 3274}, {"dive_start.png", 13, 74, 102, 3012},
            {"hit_recoil.png", static_cast<int>(
                shadowrun::ghidra_conversion::scripting::
                    ScriptMatrixPersonaAsset::hit_recoil),
             129, 116, 2270}}};
        std::vector<QImage> poses_assets(97), impact_assets(7);
        approach_view.ic_visible = false; approach_view.deck_portrait_visible = false;
        for (const auto& sample : poses) {
            poses_assets[sample.asset] = QImage(QString::fromStdString((node_assets / ("cyberspace/matrix/matrix-persona-" + std::to_string(sample.asset) + ".png")).string()));
            approach_view.persona_asset_frame = sample.asset; approach_view.persona_x = sample.x; approach_view.persona_y = sample.y;
            QImage actual(320, 224, QImage::Format_ARGB32); actual.fill(Qt::black); QPainter painter(&actual);
            const bool painted = paint_matrix_traversal_view(painter, approach_backgrounds, approach_models, {}, {}, {}, isolated_hud, isolated_layer,
                {}, {}, {}, {}, node_font, {}, empty_icon, {}, approach, {}, poses_assets); painter.end();
            const QImage expected(QString::fromStdString((std::filesystem::path(SHADOWRUN_GAMEPLAY_SCRIPT_ROOT).parent_path() / "tests_lua/fixtures/matrix_program_render" / sample.file).string()));
            bool matches = expected.size() == QSize(320, 224) && !poses_assets[sample.asset].isNull(); int pixels = 0;
            for (int y = 0; matches && y < poses_assets[sample.asset].height(); ++y) for (int x = 0; x < poses_assets[sample.asset].width(); ++x) {
                const auto source = poses_assets[sample.asset].pixelColor(x, y), a = actual.pixelColor(x + sample.x, y + sample.y), b = expected.pixelColor(x + sample.x, y + sample.y);
                if (source.alpha() == 0) { matches = matches && (a.rgb() & 0xFFFFFFU) == 0U; continue; } ++pixels;
                matches = matches && a == source && std::abs(a.red() * 14 / 15 - b.red()) <= 3 && std::abs(a.green() * 14 / 15 - b.green()) <= 3 && std::abs(a.blue() * 14 / 15 - b.blue()) <= 3;
            }
            check(painted && matches && pixels == sample.pixels, std::string("Matrix persona pixels match GPGX ") + sample.file, failures);
            (void)actual.save(QString::fromStdString(node_artifact_path(sample.file).string()), "PNG");
        }
        approach_view.persona_asset_frame = -1;
        // Beam references are independent GPGX SAT/VRAM captures at frames 18, 21, 25 and 29.
        for (int phase = 0; phase < 7; ++phase) {
            const std::array<QPoint, 7> origins{{{153,75}, {143,69}, {134,60}, {110,75}, {132,75}, {128,72}, {103,72}}};
            impact_assets[phase] = QImage(QString::fromStdString((node_assets / ("cyberspace/matrix/matrix-effect-" + std::to_string(phase) + ".png")).string()));
            approach_view.program_effect_frame = phase; approach_view.program_effect_x = origins[phase].x(); approach_view.program_effect_y = origins[phase].y();
            QImage actual(320, 224, QImage::Format_ARGB32); actual.fill(Qt::black); QPainter painter(&actual);
            const bool painted = paint_matrix_traversal_view(painter, approach_backgrounds, approach_models, {}, {}, {}, isolated_hud, isolated_layer,
                {}, {}, {}, {}, node_font, {}, empty_icon, {}, approach, {}, poses_assets, impact_assets); painter.end();
            const QImage expected(QString::fromStdString((std::filesystem::path(SHADOWRUN_GAMEPLAY_SCRIPT_ROOT).parent_path() / "tests_lua/fixtures/matrix_program_render" / (phase < 3 ? "attack_burst_" + std::to_string(phase) + ".png" : "beam_" + std::to_string(phase - 3) + ".png")).string()));
            bool matches = expected.size() == QSize(320, 224) && !impact_assets[phase].isNull(); int pixels = 0;
            for (int y = 0; matches && y < impact_assets[phase].height(); ++y) for (int x = 0; x < impact_assets[phase].width(); ++x) {
                const auto source = impact_assets[phase].pixelColor(x, y), a = actual.pixelColor(x + origins[phase].x(), y + origins[phase].y()), b = expected.pixelColor(x + origins[phase].x(), y + origins[phase].y());
                if (source.alpha() == 0) { matches = matches && (a.rgb() & 0xFFFFFFU) == 0U; continue; } ++pixels;
                matches = matches && a == source && (phase < 3 || b.alpha() == 255) && std::abs(a.red() * 14 / 15 - b.red()) <= 3 && std::abs(a.green() * 14 / 15 - b.green()) <= 3 && std::abs(a.blue() * 14 / 15 - b.blue()) <= 3;
            }
            check(painted && matches && pixels == std::array<int, 7>{31,119,164,612,479,698,791}[phase], phase < 3 ? "Attack burst pixels match independent GPGX capture" : "Attack beam pixels match independent GPGX SAT/VRAM capture", failures);
        }
        matrix_world_state.field.alarm = false;
        return failures == 0 ? 0 : 1;
    }
    // Longplay Section 21 f004620: known System 2/node 1 Datastore, Dead Projects / Green-3.
    // The original System 0 CPU fixture covers hidden status, not this independent visual reference.
    GameScriptRuntime matrix_visual_runtime;
    const bool matrix_visual_package_loaded = matrix_visual_runtime.load_package(
        std::filesystem::path(SHADOWRUN_GAMEPLAY_SCRIPT_ROOT));
    check(matrix_visual_package_loaded,
          "load gameplay Lua for the source-matched Matrix visual route",
          failures);
    matrix_visual_runtime.set_menu_route_bindings(matrix_visual_bindings);
    ScriptMenuRouteStartArguments datastore_arguments{};
    datastore_arguments.matrix_system_id = 2U;
    datastore_arguments.matrix_node_id = 1U;
    // The longplay frame shows the 0x54662 node menu, which the ROM only
    // draws once the node's IC is gone (0x1AE84 owns live-IC nodes).
    datastore_arguments.matrix_node_ic_condition = 0U;
    const bool datastore_route_opened = matrix_visual_package_loaded &&
        matrix_visual_runtime.open_menu_route(kMatrixNodeAction,
                                              datastore_arguments);
    const auto datastore_route = matrix_visual_runtime.menu_route_snapshot();
    const bool datastore_rom_state_matches = datastore_route_opened &&
        datastore_route.top_screen == kMatrixNodeAction &&
        datastore_route.top_matrix_system_id == 2 &&
        datastore_route.top_matrix_node == 1 &&
        datastore_route.top_title == "Datastore" &&
        datastore_route.top_option_labels == std::vector<std::string>{
            "Leave Node", "Transfer Data", "Erase"} &&
        datastore_route.top_matrix_node_status.has_value() &&
        datastore_route.top_matrix_node_status->file_class_label ==
            "Dead Projects " &&
        datastore_route.top_matrix_node_status->alert_band_label ==
            " Green-" &&
        datastore_route.top_matrix_node_status->action_difficulty == 3 &&
        datastore_route.top_matrix_node_status->background_profile == 3 &&
        datastore_route.top_matrix_node_status->palette_theme == 2 &&
        datastore_route.top_matrix_node_status->world_model_id ==
            shadowrun::ghidra_conversion::scripting::
                ScriptMatrixWorldModelId::datastore;
    if (!datastore_rom_state_matches) {
        std::cerr << "System 2 Datastore fixture: opened="
                  << datastore_route_opened
                  << " failure=\"" << matrix_visual_runtime.failure()
                  << "\""
                  << " screen=" << datastore_route.top_screen
                  << " system="
                  << datastore_route.top_matrix_system_id.value_or(-1)
                  << " node=" << datastore_route.top_matrix_node.value_or(-1)
                  << " title=\"" << datastore_route.top_title << "\"";
        for (const auto& label : datastore_route.top_option_labels) {
            std::cerr << " option=\"" << label << "\"";
        }
        if (datastore_route.top_matrix_node_status.has_value()) {
            const auto& status = *datastore_route.top_matrix_node_status;
            std::cerr << " class=\"" << status.file_class_label
                      << "\" band=\"" << status.alert_band_label
                      << "\" difficulty=" << status.action_difficulty
                      << " profile=" << status.background_profile
                      << " palette=" << status.palette_theme;
        }
        std::cerr << '\n';
    }
    check(datastore_rom_state_matches,
          "Matrix node seed selects the source System 2 Dead Projects Datastore record",
          failures);
    if (datastore_rom_state_matches) {
        QImage datastore_actual;
        const auto datastore_background = node_background_for(datastore_route);
        const bool datastore_painted = render_node_panel(datastore_actual, node_font, datastore_background, datastore_route);
        check(datastore_painted,
              "source-matched Matrix Datastore frame reaches the Qt presenter",
              failures);
        const auto datastore_artifact = node_artifact_path("system-2-dead-projects-datastore.bmp");
        std::filesystem::create_directories(
            datastore_artifact.parent_path());
        check(datastore_actual.save(
                  QString::fromStdString(datastore_artifact.string()), "BMP"),
              "write full-frame System 2 Datastore Matrix capture", failures);
    }
#endif
    runtime.close_menu_route();
    runtime = GameScriptRuntime{};
    const bool matrix_action_package_reloaded = runtime.load_package(
        std::filesystem::path(SHADOWRUN_GAMEPLAY_SCRIPT_ROOT));
    check(matrix_action_package_reloaded,
          "reload gameplay Lua after the no-IC CPU render fixture", failures);
    runtime.set_menu_route_bindings(matrix_visual_bindings);
    // This route walks the slave module (1) and datastore (2) node menus.
    // The ROM only offers 0x54662 menus once a node's IC is crashed, so the
    // snapshot carries those two nodes as already crashed (FF1100 +0x0F).
    auto action_route_arguments = node_route_arguments;
    action_route_arguments.matrix_crashed_ic_nodes = {1U, 2U};
    check(matrix_action_package_reloaded &&
              runtime.open_menu_route(kMatrixNodeAction, action_route_arguments),
          "open an independent no-IC CPU route for action coverage", failures);
    forced_roll_successes = 0;
    runtime.advance_menu_route(0x0200U); // Cancel Alert.
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMatrixNodeAction &&
              route.top_title == "Matrix Message" &&
              route.top_text.find("You fail to") != std::string::npos &&
              route.top_matrix_alert == -1,
          "failed Matrix action shows ROM text without changing alert state",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    // ROM node-window messages print with 0xC0DA at their own name-table
    // address; each 0x80 starts the next 8-pixel row. Collect the 8-pixel
    // bands holding glyph pixels inside the 0x549E4-cleared window.
    const auto window_text_bands = [](const QImage& image) {
        std::vector<int> bands;
        for (int band = 48; band < 176; band += 8) {
            bool ink = false;
            for (int y = band; y < band + 8 && !ink; ++y) {
                for (int x = 72; x < 248 && !ink; ++x) {
                    ink = image.pixelColor(x, y) == QColor(36, 219, 36);
                }
            }
            if (ink) bands.push_back(band);
        }
        return bands;
    };
    QImage action_failed_actual;
    const bool action_failed_painted = render_node_panel(action_failed_actual, node_font, node_background_for(route), route);
    check(action_failed_painted,
          "failed Matrix action message reaches the Qt panel presenter",
          failures);
    // 0x54918: 0x166AA5 at $C598 (x96, y88), three rows. The old Cancel
    // Alert/Crash System labels must not survive the 0x549E4 clear.
    check(window_text_bands(action_failed_actual) ==
              std::vector<int>{88, 96, 104},
          "failed Matrix action message uses separate source text rows",
          failures);
    check(route.top_option_labels.empty(),
          "failed Matrix action message clears the previous action row", failures);
    const auto action_failed_artifact = node_artifact_path("action-failed-message.bmp");
    std::filesystem::create_directories(action_failed_artifact.parent_path());
    check(action_failed_actual.save(
              QString::fromStdString(action_failed_artifact.string()), "BMP"),
          "write failed Matrix action message image artifact", failures);
#endif
    runtime.advance_menu_route(0x4000U); // ROM D94 any-edge wait.
    runtime.advance_menu_route(0x0200U); // The redraw selects row zero again.
    forced_roll_successes = 2;
    runtime.advance_menu_route(0x4000U); // Retry Cancel Alert successfully.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMatrixNodeAction &&
              route.top_title == "Matrix Message" &&
              route.top_text.find("NO ALERTS ARE") != std::string::npos &&
              route.top_matrix_alert == -1,
          "successful Cancel Alert preserves no-alert state and shows ROM text",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    QImage alert_message_actual;
    const bool alert_message_painted = render_node_panel(alert_message_actual, node_font, node_background_for(route), route);
    check(alert_message_painted,
          "Cancel Alert message reaches the Qt panel presenter", failures);
    // 0x54B22: 0x1666DD at $C518 (x96, y80); rows 0, 2, 5 and 7 carry text.
    check(window_text_bands(alert_message_actual) ==
              std::vector<int>{80, 96, 120, 136},
          "Cancel Alert ROM message rows render at distinct positions", failures);
    check(route.top_option_labels.empty(),
          "Cancel Alert redraw removes the prior node action buttons", failures);
    const auto alert_message_artifact = node_artifact_path("cancel-alert-message.bmp");
    std::filesystem::create_directories(alert_message_artifact.parent_path());
    check(alert_message_actual.save(
              QString::fromStdString(alert_message_artifact.string()), "BMP"),
          "write Cancel Alert message image artifact", failures);
#endif
    runtime.advance_menu_route(0x4000U); // ROM D94 any-edge wait.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMatrixNodeAction && route.top_title == "CPU" &&
              route.top_option_labels.size() == 3U && route.top_row == 0,
          "Cancel Alert message returns to the same node action list", failures);
    runtime.advance_menu_route(0x4000U); // Go To Node, with shared action gate.
    check(runtime.menu_route_snapshot().top_title == "Go To Node",
          "CPU Go To Node enters destination selection", failures);
    for (int node = 0; node < 5; ++node) {
        runtime.advance_menu_route(0x0800U);
    }
    runtime.advance_menu_route(0x4000U); // I/O Port, node 6.
    route = runtime.menu_route_snapshot();
    check(route.top_matrix_node == 6 && route.top_title == "I/O Port" &&
              route.top_option_labels ==
                  std::vector<std::string>{"Leave Node", "Lockout"},
          "Go To Node reaches ROM I/O Port node and its Lockout action", failures);
    runtime.advance_menu_route(0x0200U); // Select Lockout.
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMatrixNodeAction &&
              route.top_title == "Matrix Message" &&
              route.top_text.find("NODE ACCESS LOCKED") != std::string::npos &&
              route.top_text.find("DISABLED") != std::string::npos &&
              route.top_option_labels.empty(),
          "Lockout displays all ROM message lines and clears action buttons",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    QImage lockout_actual;
    const bool lockout_painted = render_node_panel(lockout_actual, node_font, node_background_for(route), route);
    check(lockout_painted,
          "Lockout message reaches the Qt panel presenter", failures);
    // 0x55634: 0x1669A2 at $C516 (x88, y80); rows 0, 3, 6 and 8 carry text.
    check(window_text_bands(lockout_actual) ==
              std::vector<int>{80, 104, 128, 144},
          "Lockout's four text groups render on separated rows", failures);
    check(route.top_option_labels.empty(),
          "Lockout redraw does not leave its old action label underneath",
          failures);
    const auto lockout_artifact = node_artifact_path("lockout-message.bmp");
    std::filesystem::create_directories(lockout_artifact.parent_path());
    check(lockout_actual.save(QString::fromStdString(lockout_artifact.string()),
                              "BMP"),
          "write Lockout message image artifact", failures);
#endif
    runtime.advance_menu_route(0x4000U); // ROM D94 any-edge wait.
    route = runtime.menu_route_snapshot();
    check(route.top_title == "I/O Port" && route.top_row == 0 &&
              route.top_option_labels ==
                  std::vector<std::string>{"Leave Node", "Lockout"},
          "Lockout return redraw resets the I/O Port cursor to Leave Node",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    QImage lockout_return_actual;
    const bool lockout_return_painted = render_node_panel(lockout_return_actual, node_font, node_background_for(route), route);
    check(lockout_return_painted,
          "Lockout return node reaches the Qt panel presenter", failures);
    const auto lockout_return_artifact = node_artifact_path("lockout-return.bmp");
    check(lockout_return_actual.save(QString::fromStdString(
              lockout_return_artifact.string()), "BMP"),
          "write Lockout return screen image artifact", failures);
#endif
    runtime.advance_menu_route(0x4000U); // Leave Node is selected by default.
    runtime.advance_menu_route(0x4000U); // Follow the first link back to CPU.
    route = runtime.menu_route_snapshot();
    check(route.top_title == "CPU" && route.top_matrix_node == 4,
          "I/O Port Leave Node follows its ROM link back to CPU", failures);
    runtime.advance_menu_route(0x4000U); // CPU Go To Node again.
    check(runtime.menu_route_snapshot().top_title == "Go To Node",
          "CPU action gate remains usable after Lockout returns", failures);
    if (action_rolls.size() != 7U) {
        const auto gate_route = runtime.menu_route_snapshot();
        std::cerr << "Matrix gate diagnostic: rolls=" << action_rolls.size()
                  << " screen=" << gate_route.top_screen
                  << " title=\"" << gate_route.top_title << "\" node="
                  << gate_route.top_matrix_node.value_or(-1)
                  << " previous="
                  << gate_route.top_matrix_previous_node.value_or(-1)
                  << " row=" << gate_route.top_row.value_or(-1)
                  << " failure=\""
                  << runtime.failure() << "\"\n";
    }
    check(action_rolls.size() == 7U,
          "all seven wired Matrix action attempts use the shared ROM gate",
          failures);
    runtime.advance_menu_route(0x0800U); // Next node.
    runtime.advance_menu_route(0x4000U); // Confirm destination.
    route = runtime.menu_route_snapshot();
    check(route.top_matrix_node == 1,
          "Go To Node commits the highlighted catalog node", failures);
    check(route.top_option_labels ==
              std::vector<std::string>{"Leave Node", "Turn Off Node"},
          "ROM node class 0x29 selects the Turn Off Node action row", failures);
    runtime.advance_menu_route(0x0200U); // Turn Off Node.
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_title == "Matrix Message" &&
              route.top_text == "NODE IS OFFLINE" &&
              route.top_option_labels.empty() &&
              matrix_world_state.field.maglocks_off ==
                  std::optional<bool>{true} && stopped_sounds.empty(),
          "Turn Off Node class 0x29 commits maglocks and displays ROM text",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    QImage offline_actual;
    const bool offline_painted = render_node_panel(offline_actual, node_font, node_background_for(route), route);
    bool old_node_action_pixels = false;
    for (const int row_y : {85, 107, 129}) {
        old_node_action_pixels = old_node_action_pixels || has_pixel_color(offline_actual, 24, row_y, 200, row_y + 10, QColor(36, 219, 36));
    }
    check(offline_painted && !old_node_action_pixels,
          "Turn Off Node message redraw clears prior menu labels", failures);
    const auto offline_artifact = node_artifact_path("turn-off-node-message.bmp");
    std::filesystem::create_directories(offline_artifact.parent_path());
    check(offline_actual.save(QString::fromStdString(offline_artifact.string()),
                              "BMP"),
          "write Turn Off Node ROM message artifact", failures);
#endif
    runtime.advance_menu_route(0x4000U); // ROM D94 wait returns to node.
    route = runtime.menu_route_snapshot();
    check(route.top_title == "Slave Module" &&
              route.top_option_labels ==
                  std::vector<std::string>{"Leave Node", "Turn Off Node"},
          "Turn Off Node message returns to the same slave-module node",
          failures);
    // The outer node redraw clears the selected Turn Off Node row.
    runtime.advance_menu_route(0x4000U); // Open its ROM links.
    runtime.advance_menu_route(0x4000U); // Enter the first linked datastore.
    route = runtime.menu_route_snapshot();
    check(route.top_matrix_node == 2 && route.top_title == "Datastore" &&
              route.top_option_labels == std::vector<std::string>{
                  "Leave Node", "Transfer Data", "Erase"},
          "ROM node navigation exposes Erase on a datastore",
          failures);
    // Transfer Data runs the source search cadence before presenting the ROM
    // file name and Yes/No choice. The typed runner/deck fields here are the
    // same +0x7B, +0x88, and deck +0x0B inputs read by 0x54D6A.
    party[0].attributes.quickness = 6;
    party[0].attributes.intelligence = 6;
    party[0].skills.computer = 6;
    forced_roll_successes = 2;
    runtime.advance_menu_route(0x0200U); // Select Transfer Data.
    const auto transfer_gate_count = action_rolls.size();
    const auto transfer_rng_count = random_bounds.size();
    runtime.advance_menu_route(0x4000U); // A passes the shared node gate.
    route = runtime.menu_route_snapshot();
    check(route.top_title == "Matrix Message" &&
              route.top_text == "   Browsing the|datastore you find|" &&
              route.top_option_labels.empty() &&
              action_rolls.size() == transfer_gate_count + 1U &&
              random_bounds.size() == transfer_rng_count,
          "Transfer Data begins the ROM search without rolling before its first wait",
          failures);
    advance_menu_frames(runtime, 20);
    check(runtime.menu_route_snapshot().top_text ==
              "   Browsing the|datastore you find|",
          "the first search dot waits a full 21 VBlanks", failures);
    runtime.advance_menu_route(0U);
    route = runtime.menu_route_snapshot();
    check(route.top_text == "   Browsing the|datastore you find|.",
          "the first source dot appears on frame 21", failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    const auto save_transfer_frame = [&failures, &render_node_panel, &node_background_for, &node_font](
                                         const std::string& filename,
                                         const auto& snapshot) {
        QImage image;
        const auto& font = node_font;
        const bool painted = render_node_panel(image, font, node_background_for(snapshot), snapshot);
        const bool stale_pixels = has_pixel_color(image, 0, 0, image.width(), image.height(), QColor(255, 0, 255));
        check(painted && !stale_pixels,
              "Transfer Data frame fully redraws without old-menu pixels",
              failures);
        const auto artifact = node_artifact_path(filename);
        std::filesystem::create_directories(artifact.parent_path());
        check(image.save(QString::fromStdString(artifact.string()), "BMP"),
              "write Transfer Data route frame", failures);
    };
    const auto replaces_previous_frame =
        [&node_font, &node_background_for, &node_cursor_for](
                                             const auto& previous,
                                             const auto& current) {
        const auto& font = node_font;
        QImage reused(320, 224, QImage::Format_ARGB32);
        reused.fill(QColor(255, 0, 255));
        {
            QPainter painter(&reused);
            const bool previous_painted =
                paint_matrix_node_action_panel(
                    painter, font, node_background_for(previous),
                    node_cursor_for(previous), previous);
            const bool current_painted =
                paint_matrix_node_action_panel(
                    painter, font, node_background_for(current),
                    node_cursor_for(current), current);
            if (!previous_painted || !current_painted) return false;
        }
        QImage fresh(320, 224, QImage::Format_ARGB32);
        fresh.fill(QColor(255, 0, 255));
        {
            QPainter painter(&fresh);
            if (!paint_matrix_node_action_panel(
                    painter, font, node_background_for(current),
                    node_cursor_for(current), current)) {
                return false;
            }
        }
        return reused == fresh;
    };
    save_transfer_frame("transfer-search-first-dot.bmp", route);
#endif
    for (int dot = 2; dot <= 4; ++dot) {
        advance_menu_frames(runtime, 21);
        route = runtime.menu_route_snapshot();
        check(route.top_text ==
                  "   Browsing the|datastore you find|" +
                      std::string(static_cast<std::size_t>(dot), '.'),
              "search dots retain the ROM's 21-VBlank cadence", failures);
    }
    advance_menu_frames(runtime, 10);
    route = runtime.menu_route_snapshot();
    check(route.top_title == "Download File?" &&
              route.top_text ==
                  "Bank Acct. Numbers|     . . . . . . Mp 20" &&
              route.top_option_labels ==
                  std::vector<std::string>{"Yes", "No"} &&
              route.top_row == 0 &&
              random_bounds.size() == transfer_rng_count + 3U,
          "successful search previews the ROM file after the final 10-VBlank pause",
          failures);
    const auto transfer_file_prompt = route;
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    save_transfer_frame("actual.bmp", route);
#endif
    runtime.advance_menu_route(0x0200U); // Down selects No.
    route = runtime.menu_route_snapshot();
    check(route.top_row == 1 && route.top_option_labels ==
              std::vector<std::string>{"Yes", "No"},
          "Transfer Data selection moves between Yes and No", failures);
    runtime.advance_menu_route(0x2000U); // B is ignored by the ROM prompt.
    check(runtime.menu_route_snapshot().top_title == "Download File?" &&
              matrix_deck_commits == 0,
          "download confirmation accepts A only", failures);
    runtime.advance_menu_route(0x4000U); // A cancels.
    route = runtime.menu_route_snapshot();
    check(route.top_title == "Matrix Message" &&
              route.top_text == "Download Cancelled." &&
              matrix_deck_commits == 0,
          "No prints the ROM cancellation text without changing the deck",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    check(replaces_previous_frame(transfer_file_prompt, route),
          "Transfer Data message redraw removes the prior Yes/No panel",
          failures);
    save_transfer_frame("transfer-download-cancelled.bmp", route);
#endif
    runtime.advance_menu_route(0x2000U); // Any edge dismisses the message.
    check(runtime.menu_route_snapshot().top_title == "Datastore",
          "canceled download returns to the same datastore", failures);
    runtime.advance_menu_route(0x0200U); // Redraw reset to Leave Node; select Transfer Data.
    runtime.advance_menu_route(0x4000U); // Retry Transfer Data; Yes is default.
    advance_menu_frames(runtime, 94);
    route = runtime.menu_route_snapshot();
    check(route.top_title == "Download File?" && route.top_row == 0,
          "a new transfer resets the prompt to Yes", failures);
    runtime.advance_menu_route(0x4000U); // A downloads the file.
    route = runtime.menu_route_snapshot();
    check(route.top_title == "Matrix Message" &&
              route.top_text == "File Download|  Complete." &&
              matrix_deck_commits == 1 && matrix_deck.files[0].id == 45 &&
              matrix_deck.files[0].size == 20 &&
              random_bounds.size() == transfer_rng_count + 8U,
          "Yes writes the discovered file through the typed deck commit",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    save_transfer_frame("transfer-download-complete.bmp", route);
#endif
    runtime.advance_menu_route(0x2000U);
    matrix_world_state.run = matrix_run(
        ScriptMatrixRunStatus::inactive, ScriptMatrixRunNode::datastore,
        ScriptMatrixRunAction::delete_file, "Outdated Files", 0, 0, true);
    matrix_search_miss = true;
    runtime.advance_menu_route(0x0200U); // Select Transfer Data after the redraw reset.
    runtime.advance_menu_route(0x4000U); // Search again with a forced miss.
    advance_menu_frames(runtime, 94);
    matrix_search_miss = false;
    route = runtime.menu_route_snapshot();
    check(route.top_title == "Matrix Message" &&
              route.top_text == "nothing of interest." &&
              matrix_deck_commits == 1,
          "failed detection prints the ROM no-interest text without a write",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    save_transfer_frame("transfer-no-result.bmp", route);
#endif
    runtime.advance_menu_route(0x2000U);
    matrix_deck.storage = 20U; // The first 20 Mp file consumes all storage.
    runtime.advance_menu_route(0x0200U); // Select Transfer Data after the redraw reset.
    runtime.advance_menu_route(0x4000U);
    advance_menu_frames(runtime, 94);
    runtime.advance_menu_route(0x4000U); // Yes reaches the storage check.
    route = runtime.menu_route_snapshot();
    check(route.top_title == "Matrix Message" &&
              route.top_text == "No available|storage!" &&
              matrix_deck_commits == 1,
          "insufficient storage uses the ROM two-line message without a write",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    save_transfer_frame("transfer-no-storage.bmp", route);
#endif
    matrix_deck.storage = 1000U;
    runtime.advance_menu_route(0x2000U);
    check(runtime.menu_route_snapshot().top_row == 0,
          "returning from Transfer Data restores node action selection",
          failures);
    matrix_world_state.run = matrix_run(
        ScriptMatrixRunStatus::active, ScriptMatrixRunNode::datastore,
        ScriptMatrixRunAction::download_file, "Financial Data", 12, 30,
        true, 0);
    runtime.advance_menu_route(0x0200U);
    const auto objective_rng_count = random_bounds.size();
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_title == "Download File?" &&
              route.top_text ==
                  "Personnel Dossiers|     . . . . . . Mp 30" &&
              random_bounds.size() == objective_rng_count,
          "matching run objective skips search dots and previews its selected file",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    save_transfer_frame("transfer-objective-preview.bmp", route);
#endif
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_text ==
              "  Shadowrun|Accomplished!||File Download|  Complete." &&
              matrix_deck_commits == 2 && matrix_deck.files[1].id == 12 &&
              matrix_deck.files[1].size == 30 &&
              matrix_deck.files[1].value == -1 &&
              matrix_world_state.run.has_value() &&
              matrix_world_state.run->status ==
                  ScriptMatrixRunStatus::completed &&
              matrix_world_state.run->target_system_id ==
                  std::optional<int>{0},
          "objective download stores the ROM marker and completes the run",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    save_transfer_frame("transfer-objective-complete.bmp", route);
#endif
    runtime.advance_menu_route(0x2000U);
    matrix_world_state.run = matrix_run(
        ScriptMatrixRunStatus::active, ScriptMatrixRunNode::datastore,
        ScriptMatrixRunAction::upload_file, "Financial Data", std::nullopt,
        30, true);
    const auto upload_rng_count = random_bounds.size();
    runtime.advance_menu_route(0x0200U); // Select Transfer Data after the redraw reset.
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_title == "Matrix Message" &&
              route.top_text ==
                  "You upload the file| to the datastore.|| Run accomplished!" &&
              matrix_world_state.run->status ==
                  ScriptMatrixRunStatus::completed &&
              matrix_deck_commits == 2 &&
              random_bounds.size() == upload_rng_count,
          "upload objective completes immediately without a datafile",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    save_transfer_frame("transfer-upload-complete.bmp", route);
#endif
    runtime.advance_menu_route(0x2000U);
    matrix_world_state.run = matrix_run(
        ScriptMatrixRunStatus::active, ScriptMatrixRunNode::datastore,
        ScriptMatrixRunAction::delete_file, "Financial Data", 0, 30, true);
    forced_roll_successes = 2;
    runtime.advance_menu_route(0x0200U); // Transfer Data.
    runtime.advance_menu_route(0x0200U); // Erase.
    const auto erase_gate_count = action_rolls.size();
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_title == "Matrix Message" &&
              route.top_text ==
                  "  The recog-code| rapidly finds the|data and zaps it to| electron heaven!!|| Run accomplished!" &&
              route.top_option_labels.empty() &&
              matrix_world_state.run.has_value() &&
              matrix_world_state.run->status ==
                  ScriptMatrixRunStatus::completed &&
              !matrix_world_state.run->completion_marker_present &&
              action_rolls.size() == erase_gate_count + 1U,
          "objective Erase uses the shared gate, named category/action checks, and completes the run",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    const auto save_erase_message = [&](const std::string& filename) {
        QImage image;
        const auto& font = node_font;
        const bool painted = render_node_panel(image, font, node_background_for(route), route);
        const bool stale_pixels = has_pixel_color(image, 0, 0, image.width(), image.height(), QColor(255, 0, 255));
        check(painted && !stale_pixels && route.top_option_labels.empty(),
              "Erase message replaces the prior datastore buttons cleanly",
              failures);
        const auto artifact = node_artifact_path(filename);
        std::filesystem::create_directories(artifact.parent_path());
        check(image.save(QString::fromStdString(artifact.string()), "BMP"),
              "write Erase ROM message image artifact", failures);
    };
    save_erase_message("erase-objective-message.bmp");
#endif
    runtime.advance_menu_route(0x4000U); // ROM D94 wait returns to datastore.
    runtime.advance_menu_route(0x4000U); // Open Leave Node links.
    runtime.advance_menu_route(0x0800U); // Choose the second link to Slave Module.
    runtime.advance_menu_route(0x4000U);
    check(runtime.menu_route_snapshot().top_matrix_node == 1,
          "datastore link navigation returns to the slave module",
          failures);
    runtime.advance_menu_route(0x4000U); // Leave Node from the slave module.
    runtime.advance_menu_route(0x4000U); // First link returns to datastore.
    route = runtime.menu_route_snapshot();
    matrix_world_state.run = matrix_run(
        ScriptMatrixRunStatus::active, ScriptMatrixRunNode::datastore,
        ScriptMatrixRunAction::delete_file, "Dead Projects", 0, 30, true);
    forced_roll_successes = 2;
    runtime.advance_menu_route(0x0200U); // Transfer Data.
    runtime.advance_menu_route(0x0200U); // Erase.
    const auto ordinary_erase_gate_count = action_rolls.size();
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_title == "Matrix Message" &&
              route.top_text ==
                  "You find a file that| appears important| and obliterate it|  from memory!!!|| Score one for the|downtrodden hacker!" &&
              route.top_option_labels.empty() &&
              matrix_world_state.run.has_value() &&
              matrix_world_state.run->status ==
                  ScriptMatrixRunStatus::active &&
              action_rolls.size() == ordinary_erase_gate_count + 1U,
          "ordinary Erase uses the shared gate without completing another run",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    save_erase_message("erase-file-message.bmp");
#endif
    runtime.advance_menu_route(0x4000U); // ROM D94 wait returns to datastore.
    runtime.advance_menu_route(0x4000U); // Open Leave Node links.
    runtime.advance_menu_route(0x0800U); // Choose Slave Module.
    runtime.advance_menu_route(0x4000U);
    check(runtime.menu_route_snapshot().top_matrix_node == 1,
          "ordinary Erase returns to the original slave module",
          failures);
    runtime.advance_menu_route(0x4000U); // Leave Node from the Slave Module.
    runtime.advance_menu_route(0x0800U); // Choose its CPU link.
    runtime.advance_menu_route(0x4000U);
    check(runtime.menu_route_snapshot().top_matrix_node == 4,
          "the erase route can return through the ROM CPU node", failures);
    runtime.advance_menu_route(0x4000U); // CPU Go To Node.
    runtime.advance_menu_route(0x0800U); // Select Slave Module.
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_matrix_node == 1 &&
              route.top_matrix_previous_node == 4,
          "erase route restores the prior-node relationship used by Retreat",
          failures);
    matrix_world_state.run = matrix_run(
        ScriptMatrixRunStatus::active, ScriptMatrixRunNode::cpu,
        ScriptMatrixRunAction::crash_system, {}, std::nullopt, 0, true);
    runtime.advance_menu_route(0x8000U); // Start enters the deck loop.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kCyberdeck &&
              route.top_option_labels.size() == 16U &&
              route.top_matrix_state_present && route.top_matrix_node == 1 &&
              route.top_matrix_deck_detail_labels_present &&
              route.top_matrix_deck_detail_labels ==
                  std::array<std::string, 3>{
                      "Size. . . . . .  Mp",
                      "Free Memory . .  Mp",
                      "Load Time . .  Secs"} &&
              deck_enter_count == 2,
          "Start enters the Cyberdeck with ROM detail labels and preserves the selected node",
          failures);
    // Exhaust FFDD22's eight independent edge bits at the CyberInfo cell.
    // ROM 0x1833C..0x1866C gives Up/Down/Left/Right priority, then A/B/C,
    // then Start; this catches combined command-plus-Start regressions.
    constexpr std::array<std::uint16_t, 8> kDeckInputEdges{{
        0x0100U, 0x0200U, 0x0400U, 0x0800U,
        0x4000U, 0x1000U, 0x2000U, 0x8000U}};
    int deck_column = 0;
    int deck_row = 0;
    for (unsigned mask = 0U; mask <= 0xFFU; ++mask) {
        while (deck_row != 3) {
            runtime.advance_menu_route(0x0100U);
            deck_row = (deck_row + 3) & 3;
        }
        while (deck_column != 0) {
            runtime.advance_menu_route(0x0400U);
            deck_column = (deck_column + 3) & 3;
        }
        std::uint16_t events = 0U;
        for (unsigned bit = 0U; bit < kDeckInputEdges.size(); ++bit) {
            if ((mask & (1U << bit)) != 0U) {
                events |= kDeckInputEdges[bit];
            }
        }
        const auto prior_deck_mode = deck_mode;
        auto expected_screen = kCyberdeck;
        std::optional<int> expected_mode;
        bool expected_exit = false;
        if ((events & 0x0100U) != 0U) {
            deck_row = (deck_row + 3) & 3;
        } else if ((events & 0x0200U) != 0U) {
            deck_row = (deck_row + 1) & 3;
        } else if ((events & 0x0400U) != 0U) {
            deck_column = (deck_column + 3) & 3;
        } else if ((events & 0x0800U) != 0U) {
            deck_column = (deck_column + 1) & 3;
        } else if ((events & 0x4000U) != 0U) {
            expected_mode = -1;
            expected_screen = kDeckCyberInfo;
        } else if ((events & 0x1000U) != 0U) {
            expected_mode = 0;
            expected_screen = kDeckCyberInfo;
        } else if ((events & 0x2000U) != 0U) {
            expected_mode = 1;
            expected_screen = kDeckCyberInfo;
        } else if ((events & 0x8000U) != 0U) {
            expected_screen = kMatrixNodeAction;
            expected_exit = true;
        }
        const auto leaves_before = deck_leave_count;
        runtime.advance_menu_route(events);
        route = runtime.menu_route_snapshot();
        bool input_state_matches = route.top_screen == expected_screen;
        if (expected_screen == kCyberdeck) {
            input_state_matches = input_state_matches &&
                route.top_column == deck_column && route.top_row == deck_row;
        } else if (expected_screen == kDeckCyberInfo) {
            input_state_matches = input_state_matches &&
                route.top_matrix_deck_parent_column == 0 &&
                route.top_matrix_deck_parent_row == 3;
        }
        const auto expected_deck_mode = expected_mode.has_value()
            ? *expected_mode
            : prior_deck_mode;
        const auto mask_label =
            std::string("Cyberdeck FFDD22 priority mask ") +
            std::to_string(mask);
        check(input_state_matches && deck_mode == expected_deck_mode &&
                  (!expected_exit || deck_leave_count == leaves_before + 1),
              mask_label.c_str(), failures);
        if (expected_screen == kDeckCyberInfo) {
            runtime.advance_menu_route(0x8000U);
            route = runtime.menu_route_snapshot();
            check(route.top_screen == kCyberdeck && route.top_column == 0 &&
                      route.top_row == 3,
                  (std::string("CyberInfo Start returns to selected parent after mask ") +
                   std::to_string(mask)).c_str(),
                  failures);
        } else if (expected_exit) {
            runtime.advance_menu_route(0x8000U);
            route = runtime.menu_route_snapshot();
            check(route.top_screen == kCyberdeck,
                  (std::string("Start re-enters deck after mask ") +
                   std::to_string(mask)).c_str(),
                  failures);
            deck_column = 0;
            deck_row = 0;
        }
    }
    while (deck_row != 0) {
        runtime.advance_menu_route(0x0200U);
        deck_row = (deck_row + 1) & 3;
    }
    while (deck_column != 0) {
        runtime.advance_menu_route(0x0400U);
        deck_column = (deck_column + 3) & 3;
    }
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kCyberdeck && route.top_column == 0 &&
              route.top_row == 0,
          "restore initial deck cursor after FFDD22 mask sweep", failures);
    const auto matrix_route_deck_leave_baseline = deck_leave_count;
    runtime.advance_menu_route(0x0100U); // Up wraps to Map row 3.
    runtime.advance_menu_route(0x0800U);
    runtime.advance_menu_route(0x0800U); // Column 2: Map.
    runtime.advance_menu_route(0x4000U); // Map utility.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kDeckMap && route.top_option_labels.size() == 2U &&
              route.top_matrix_state_present && route.top_matrix_system_id == 0,
          "online Matrix session opens the Map and Retreat utility",
          failures);
    check(route.top_matrix_deck_palette_phase.has_value() &&
              *route.top_matrix_deck_palette_phase >= 0 &&
              *route.top_matrix_deck_palette_phase < 4,
          "deck palette phase is exposed from the active Lua screen state",
          failures);
    check(deck_mode == -1,
          "A selects the signed host attack mode before opening the Map utility",
          failures);
    runtime.advance_menu_route(0x4000U); // Show map.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kDeckMap &&
              route.top_matrix_map_cells_present &&
              route.top_matrix_map_labels_present &&
              route.top_matrix_map_labels ==
                  std::array<std::string, 6>{"CPU", "SPU", "IOP", "SAN", "SM", "DS"} &&
              std::all_of(
                  route.top_matrix_map_cells.begin(),
                  route.top_matrix_map_cells.end(), [](const auto& cell) {
                      return std::all_of(
                          cell.tile_words.begin(), cell.tile_words.end(),
                          [](const auto word) {
                              const auto pattern = word & 0x07FFU;
                              const auto palette = word & 0x6000U;
                              return pattern >= 0x00BFU &&
                                     pattern <= 0x00D8U &&
                                     palette >= 0x2000U &&
                                     palette <= 0x6000U;
                          });
                  }),
          "Matrix map exports all 140 source tiles and six source labels", failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    const std::filesystem::path matrix_assets(SHADOWRUN_MATRIX_MAP_ASSET_ROOT);
    const auto load_matrix_image = [&matrix_assets](const std::string& relative) {
        return QImage(QString::fromStdString(
            (matrix_assets / relative).string()));
    };
    const auto map_background = load_matrix_image(
        "cyberspace/matrix/system-map-background.bmp");
    const auto map_font = load_matrix_image(
        "cyberspace/matrix/system-map-font.bmp");
    std::array<QImage, 4> map_tile_atlases{};
    for (std::size_t palette = 1U; palette <= 3U; ++palette) {
        map_tile_atlases[palette] = load_matrix_image(
            "cyberspace/matrix/map-tiles-palette-" +
            std::to_string(palette) + ".bmp");
    }
    QImage map_actual(320, 224, QImage::Format_ARGB32);
    map_actual.fill(QColor(255, 0, 255));
    QPainter map_painter(&map_actual);
    const bool map_painted = paint_matrix_system_map(
        map_painter, map_background, map_font, map_tile_atlases, route);
    map_painter.end();
    check(map_painted,
          "live Lua Matrix map snapshot reaches the Qt map presenter", failures);
    bool stale_menu_pixel = false;
    bool green_label_pixel = false;
    for (int y = 0; y < map_actual.height(); ++y) {
        for (int x = 0; x < map_actual.width(); ++x) {
            if (map_actual.pixelColor(x, y) == QColor(255, 0, 255)) {
                stale_menu_pixel = true;
            }
            if (y >= 32 && y < 40 && x >= 16 && x < 40) {
                const auto pixel = map_actual.pixelColor(x, y);
                green_label_pixel = green_label_pixel ||
                    (pixel.green() > pixel.red() &&
                     pixel.green() > pixel.blue());
            }
        }
    }
    check(!stale_menu_pixel,
          "Matrix map redraw clears previous-screen graphics", failures);
    check(green_label_pixel,
          "Matrix map uses its source text palette", failures);
    constexpr std::array<int, 6> kMapLabelRows{32, 64, 96, 128, 160, 192};
    bool source_palette_label_pixel = true;
    for (const auto row : kMapLabelRows) {
        bool label_at_source_row = false;
        for (int y = row; y < row + 8; ++y) {
            for (int x = 16; x < 48; ++x) {
                const auto pixel = map_actual.pixelColor(x, y);
                if (pixel == QColor(36, 219, 36) &&
                    pixel != map_background.pixelColor(x, y)) {
                    label_at_source_row = true;
                }
            }
        }
        source_palette_label_pixel =
            source_palette_label_pixel && label_at_source_row;
    }
    check(source_palette_label_pixel,
          "all six Matrix labels use the ROM 0x2000 palette and 32-pixel row spacing",
          failures);
    bool labels_stacked_in_top_rows = false;
    for (int y = 40; y < 64; ++y) {
        for (int x = 16; x < 48; ++x) {
            const auto pixel = map_actual.pixelColor(x, y);
            labels_stacked_in_top_rows = labels_stacked_in_top_rows ||
                (pixel == QColor(36, 219, 36) &&
                 pixel != map_background.pixelColor(x, y));
        }
    }
    check(!labels_stacked_in_top_rows,
          "Matrix labels do not stack in the top rows", failures);
    check(map_actual.pixelColor(16, 32) ==
              map_background.pixelColor(16, 32),
          "transparent map glyph pixels preserve the backdrop", failures);
    bool blank_cell_preserves_grid = false;
    for (std::size_t cell = 0U;
         cell < route.top_matrix_map_cells.size(); ++cell) {
        const auto& visual = route.top_matrix_map_cells[cell];
        const bool blank = std::all_of(
            visual.tile_words.begin(), visual.tile_words.end(),
            [](const auto word) { return (word & 0x07FFU) == 0x00BFU; });
        if (!blank) {
            continue;
        }
        const auto x = 64 + static_cast<int>(cell % 14U) * 16 + 3;
        const auto y = 24 + static_cast<int>(cell / 14U) * 16 + 3;
        blank_cell_preserves_grid = map_actual.pixelColor(x, y) ==
                                    map_background.pixelColor(x, y);
        break;
    }
    check(blank_cell_preserves_grid,
          "unknown map cells leave the plane-B grid visible", failures);
    const auto map_artifact = std::filesystem::path(
        SHADOWRUN_MATRIX_MAP_ARTIFACT_DIR) / "actual.bmp";
    std::filesystem::create_directories(map_artifact.parent_path());
    check(map_actual.save(QString::fromStdString(map_artifact.string()), "BMP"),
          "write live Matrix map actual.bmp artifact", failures);
#endif
    runtime.advance_menu_route(0x8000U); // Return to deck grid.
    check(runtime.menu_route_snapshot().top_screen == kCyberdeck,
          "Matrix map returns to the active deck screen", failures);
    runtime.advance_menu_route(0x8000U); // Return to node-action loop.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMatrixNodeAction && route.top_matrix_node == 1 &&
              deck_leave_count == matrix_route_deck_leave_baseline + 1,
          "deck return resumes the same Lua Matrix node", failures);
    runtime.advance_menu_route(0x8000U); // Re-enter the deck loop.
    runtime.advance_menu_route(0x0100U); // Up wraps to row 3.
    runtime.advance_menu_route(0x0800U);
    runtime.advance_menu_route(0x0800U); // Select Map.
    runtime.advance_menu_route(0x4000U); // Open Map/Retreat.
    runtime.advance_menu_route(0x0200U); // Select Retreat.
    runtime.advance_menu_route(0x4000U); // Confirm source retreat action.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMatrixNodeAction && route.top_matrix_node == 4 &&
              route.top_matrix_previous_node == 1 &&
              deck_leave_count == matrix_route_deck_leave_baseline + 2,
          "confirmed retreat returns to the prior node-action loop", failures);
    runtime.advance_menu_route(0x8000U); // Re-enter deck to pull the plug.
    for (int row = 0; row < 3; ++row) runtime.advance_menu_route(0x0200U);
    for (int column = 0; column < 3; ++column) runtime.advance_menu_route(0x0800U);
    runtime.advance_menu_route(0x4000U); // Pull Plug prompt.
    check(runtime.menu_route_snapshot().top_screen == 30U,
          "Matrix logout reaches the ROM Pull Plug confirmation", failures);
    runtime.advance_menu_route(0x0100U); // Change from No to Yes.
    const auto sounds_before_pull_plug = sounds.size();
    runtime.advance_menu_route(0x4000U); // Confirm logout.
    route = runtime.menu_route_snapshot();
    check(route.open && route.top_screen == 30U &&
              route.top_matrix_transition_fade_step == 0 &&
              route.top_matrix_logout_visual.has_value() &&
              route.top_matrix_logout_visual->phase ==
                  ScriptMatrixLogoutVisualPhase::FADE &&
              deck_leave_count == matrix_route_deck_leave_baseline + 2 &&
              closed_count == 4,
          "Pull Plug starts its source logout sequence before leaving the deck",
          failures);
    advance_menu_frames(runtime, 9);
    check(runtime.menu_route_snapshot().top_matrix_transition_fade_step == 4 &&
              sounds.size() == sounds_before_pull_plug,
          "Pull Plug waits through four two-VBlank palette fade steps",
          failures);
    runtime.advance_menu_route(0U);
    route = runtime.menu_route_snapshot();
    check(route.top_matrix_transition_fade_step == 5 &&
              route.top_matrix_logout_visual.has_value() &&
              route.top_matrix_logout_visual->phase ==
                  ScriptMatrixLogoutVisualPhase::CROSS &&
              sounds.size() == sounds_before_pull_plug + 1U &&
              sounds.back() == 0x29U,
          "Pull Plug starts the cross animation and sound after ten VBlanks",
          failures);
    advance_menu_frames(runtime, 53);
    check(runtime.menu_route_snapshot().open &&
              runtime.menu_route_snapshot().top_screen == 30U &&
              runtime.menu_route_snapshot().top_matrix_transition_fade_step == 5 &&
              runtime.menu_route_snapshot().top_matrix_logout_visual.has_value() &&
              runtime.menu_route_snapshot().top_matrix_logout_visual->phase ==
                  ScriptMatrixLogoutVisualPhase::BLACK,
          "Pull Plug reaches the final black phase at VBlank 63",
          failures);
    runtime.advance_menu_route(0U);
    route = runtime.menu_route_snapshot();
    check(route.open && route.top_screen == kCommand &&
              route.command_section == CommandSection::pocket_secretary &&
              deck_leave_count == matrix_route_deck_leave_baseline + 3 &&
              closed_count == 4,
          "Pull Plug rebuilds Command after its 64-frame source logout",
          failures);
    runtime.advance_menu_route(0x4000U); // Reopen Pocket Secretary.
    for (int row = 0; row < 6; ++row) {
        runtime.advance_menu_route(0x0200U);
    }
    runtime.advance_menu_route(0x4000U); // Debug row is still unlocked.
    check(runtime.menu_route_snapshot().top_screen == kDebugMenu,
          "debug menu remains unlocked after the Matrix return",
          failures);
    // Rebuilding Matrix actions checks random alerts: two attempts raise passive/active, each waits 25 frames; active has its own SFX.
    matrix_world_state.field.alarm = false;
    runtime.close_menu_route(); // End the debug-unlock route.
    ScriptMenuRouteStartArguments alert_route_arguments{};
    alert_route_arguments.matrix_system_id = 0U;
    check(runtime.open_menu_route(kMatrixNodeAction, alert_route_arguments),
          "open the independent Matrix alert-action route", failures);
    runtime.advance_menu_route(0x4000U); // Enter System.
    runtime.advance_menu_route(0x4000U); // First link enters CPU.
    check(runtime.menu_route_snapshot().top_matrix_alert == -1,
          "quiet field starts a Matrix session with no alert", failures);
    check(matrix_alert_roll_bounds.size() >= 2U &&
              matrix_alert_roll_bounds[0] == 10 &&
              matrix_alert_roll_bounds[1] == 10,
          "each rebuilt Matrix action view consumes a rand(10) alert draw",
          failures);
    matrix_alert_roll_value = 0;
    runtime.advance_menu_route(0x4000U); // Go To Node.
    for (int node = 0; node < 5; ++node) runtime.advance_menu_route(0x0800U);
    runtime.advance_menu_route(0x4000U); // Enter I/O Port.
    route = runtime.menu_route_snapshot();
    check(route.top_title == "Matrix Message" &&
              route.top_text ==
                  " Your actions have|been noticed by the|      system!||All precautions are|  now enforced!!!" &&
              route.top_matrix_alert == 0 && sounds.back() == 0x53U,
          "first random alert shows its ROM notice and passive-alert sound",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    save_transfer_frame("system-alert-message.bmp", route);
#endif
    runtime.advance_menu_route(0x4000U);
    check(runtime.menu_route_snapshot().top_title == "Matrix Message",
          "system alert ignores input during its 25-frame wait", failures);
    for (int frame = 0; frame < 25; ++frame) runtime.advance_menu_route(0U);
    check(runtime.menu_route_snapshot().top_title == "Matrix Message",
          "system alert remains visible for the full source wait", failures);
    runtime.advance_menu_route(0U); // Complete frame 25 of the notice delay.
    runtime.advance_menu_route(0x4000U); // D94 any-edge wait.
    check(runtime.menu_route_snapshot().top_title == "I/O Port" &&
              runtime.menu_route_snapshot().top_matrix_alert == 0,
          "dismissing the passive alert restores the node screen", failures);
    runtime.advance_menu_route(0x0200U); // Select Lockout.
    runtime.advance_menu_route(0x4000U);
    check(runtime.menu_route_snapshot().top_title == "Matrix Message" &&
              runtime.menu_route_snapshot().top_text.find("NODE ACCESS LOCKED") !=
                  std::string::npos,
          "second Matrix action returns through its ordinary ROM message",
          failures);
    runtime.advance_menu_route(0x4000U); // Dismiss Lockout; random event follows.
    route = runtime.menu_route_snapshot();
    check(route.top_title == "Matrix Message" &&
              route.top_matrix_alert == 1 && sounds.back() == 0x52U,
          "second random alert raises active status and plays its sound",
          failures);
    for (int frame = 0; frame < 26; ++frame) runtime.advance_menu_route(0U);
    runtime.advance_menu_route(0x4000U); // Dismiss active-alert notice.
    matrix_alert_roll_value = 0xFFFF;
    route = runtime.menu_route_snapshot();
    check(route.top_title == "I/O Port" && route.top_row == 0,
          "post-action alert returns to the source-reset first row", failures);
    runtime.advance_menu_route(0x4000U); // Leave Node is selected by default.
    runtime.advance_menu_route(0x4000U); // Return to CPU.
    check(runtime.menu_route_snapshot().top_title == "CPU",
          "Matrix link traversal resumes after the alert notice", failures);
    // Crash System is an automatic source countdown, not a dismissible
    // message: 3, 2, 1, 0 each remain for 60 VBlank frames before logout.
    matrix_world_state.field.alarm = true;
    runtime.advance_menu_route(0x0200U);
    runtime.advance_menu_route(0x0200U); // Crash System row.
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.open && route.top_screen == kMatrixNodeAction &&
              route.top_title == "Matrix Message" &&
              route.top_text ==
                  "  INITIATING||SYSTEM  SHUTDOWN|| IN - - SECONDS" &&
              route.top_matrix_countdown == 3 &&
              route.top_option_labels.empty(),
          "Crash System shows its ROM message and starts at three", failures);
    check(matrix_world_state.run.has_value() &&
              matrix_world_state.run->status ==
                  ScriptMatrixRunStatus::completed &&
              !matrix_world_state.run->completion_marker_present &&
              matrix_world_state.field.alarm == std::optional<bool>{false} &&
              matrix_world_state.field.security_off ==
                  std::optional<bool>{true} &&
              matrix_world_state.field.maglocks_off ==
                  std::optional<bool>{true},
          "Crash System commits its source run-completion and field flags through the host", failures);
    check(matrix_world_state.karma_counter == std::optional<std::int8_t>{1},
          "FFF0CE signed counter survives the Lua world-state host round trip",
          failures);
    check(matrix_world_state.passive_ic_counter ==
              std::optional<std::int8_t>{-3},
          "FFF0A3 signed counter survives the Lua world-state host round trip",
          failures);
    check(matrix_world_state.datastore.has_value() &&
              matrix_world_state.datastore->ucas_virology_research_complete ==
                  true &&
              matrix_world_state.datastore->ucas_virology_report_collected ==
                  false &&
              matrix_world_state.datastore->ito_project_file_collected ==
                  false &&
              matrix_world_state.datastore->ito_confidential_file_collected ==
                  false &&
              matrix_world_state.datastore->ito_financial_file_collected ==
                  true &&
              matrix_world_state.datastore->ito_management_file_collected ==
                  true &&
              matrix_world_state.datastore->mitsuhama_security_file_collected ==
                  false &&
              matrix_world_state.datastore->renraku_map_overlay_collected ==
                  false &&
              matrix_world_state.datastore->johnson_contact_recorded ==
                  true &&
              matrix_world_state.datastore->nuyen ==
                  std::optional<std::uint32_t>{0x12345678U},
          "Matrix datastore semantic facts survive the Lua-to-host transaction",
          failures);
    check(matrix_world_state.actors.size() == 2U &&
              matrix_world_state.actors[0].roles.reinforcement &&
              matrix_world_state.actors[0].roles.despawn_offscreen &&
              matrix_world_state.actors[1].roles.despawn_offscreen &&
              stopped_sounds == std::vector<std::uint16_t>{0x30U},
          "alarm-off applies the ROM actor flag change and stops sound 0x30",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    const auto capture_shutdown_frame = [&](const int expected_countdown) {
        const auto frame = runtime.menu_route_snapshot();
        QImage image;
        const bool painted = render_node_panel(image, node_font, node_background_for(frame), frame);
        bool rows_visible = true;
        for (const int row_y : {80, 96, 112}) {
            rows_visible = rows_visible && has_pixel_color(image, 96, row_y, 240, row_y + 8, QColor(36, 219, 36));
        }
        const bool digit_visible = has_pixel_color(image, 136, 112, 144, 120, QColor(36, 219, 36));
        const bool stale_button_visible = has_pixel_color(image, 24, 48, 88, 160, QColor(36, 219, 36));
        const bool selector_visible = has_pixel_color(image, 20, 40, 300, 200, QColor(196, 190, 39));
        check(painted && frame.top_matrix_countdown == expected_countdown &&
                  rows_visible && digit_visible,
              "Crash System countdown frame has its ROM rows and digit",
              failures);
        check(!stale_button_visible && !selector_visible,
              "Crash System redraw removes old buttons and selector", failures);
        const auto artifact = node_artifact_path("shutdown-countdown-" + std::to_string(expected_countdown) + ".bmp");
        check(image.save(QString::fromStdString(artifact.string()), "BMP"),
              "write Crash System countdown image artifact", failures);
    };
    capture_shutdown_frame(3);
#endif
    for (int frame = 0; frame < 60; ++frame) runtime.advance_menu_route(0U);
    check(runtime.menu_route_snapshot().top_matrix_countdown == 3,
          "Crash System holds each count for 61 VBlanks", failures);
    runtime.advance_menu_route(0U);
    check(runtime.menu_route_snapshot().top_matrix_countdown == 2,
          "Crash System changes from three to two after 61 VBlanks", failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    capture_shutdown_frame(2);
#endif
    for (const int expected : {2, 1, 0}) {
        advance_menu_frames(runtime, 61);
        if (expected > 0) {
            check(runtime.menu_route_snapshot().top_matrix_countdown ==
                      expected - 1,
                  "Crash System follows its source countdown sequence", failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
            capture_shutdown_frame(expected - 1);
#endif
        }
    }
    route = runtime.menu_route_snapshot();
    check(route.open && route.top_matrix_countdown == 0 &&
              route.top_matrix_transition_fade_step == 0 &&
              route.top_matrix_logout_visual.has_value() &&
              route.top_matrix_logout_visual->phase ==
                  ScriptMatrixLogoutVisualPhase::FADE,
          "Crash System starts its logout transition after the final zero", failures);
    const auto sounds_before_crash_logout = sounds.size();
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    save_transfer_frame("shutdown-logout-fade-start.bmp", route);
#endif
    for (int fade_step = 1; fade_step <= 5; ++fade_step) {
        runtime.advance_menu_route(0U);
        check(runtime.menu_route_snapshot().top_matrix_transition_fade_step ==
                  fade_step - 1,
              "Crash System fade advances only after two VBlanks", failures);
        runtime.advance_menu_route(0U);
        route = runtime.menu_route_snapshot();
        check(route.top_matrix_transition_fade_step == fade_step &&
                  route.top_matrix_countdown == 0,
              "Crash System completes each two-VBlank fade step", failures);
    }
    check(route.open && route.top_matrix_transition_fade_step == 5 &&
              route.top_matrix_logout_visual.has_value() &&
              route.top_matrix_logout_visual->phase ==
                  ScriptMatrixLogoutVisualPhase::CROSS,
          "Crash System begins the source cross after the final fade", failures);
    check(sounds.size() == sounds_before_crash_logout + 1U &&
              sounds.back() == 0x29U,
          "Crash System plays the logout sound when the display handoff begins",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    save_transfer_frame("shutdown-logout-cross-full.bmp", route);
    {
        QImage image;
        const bool painted = render_node_panel(image, node_font, node_background_for(route), route);
        bool full_cross = painted;
        std::size_t white_pixels = 0U;
        for (int y = 0; y < image.height() && full_cross; ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const bool source_sparkle =
                    x >= 160 && x < 168 && y >= 112 && y < 120 &&
                    (kMatrixLogoutSparkleRows[
                         static_cast<std::size_t>(y - 112)] &
                     (1U << static_cast<unsigned int>(x - 160))) != 0U;
                const bool cross_pixel =
                    (y == 115 && x >= 8) || (x == 163 && y >= 8) ||
                    source_sparkle;
                const auto pixel = image.pixelColor(x, y);
                if (cross_pixel) {
                    if (pixel != QColor(255, 255, 255)) {
                        full_cross = false;
                    }
                    ++white_pixels;
                } else if (pixel != QColor(0, 0, 0)) {
                    full_cross = false;
                    break;
                }
            }
        }
        check(full_cross && white_pixels == 535U,
              "Crash System replaces its countdown with the full source cross",
              failures);
    }
#endif
    advance_menu_frames(runtime, 53);
    check(runtime.menu_route_snapshot().open &&
              runtime.menu_route_snapshot().top_matrix_transition_fade_step == 5,
          "Crash System keeps the logout handoff for 54 total frames", failures);
    runtime.advance_menu_route(0U);
    route = runtime.menu_route_snapshot();
    check(!route.open && closed_count == 6,
          "Crash System exits after the 10-frame fade and 54-frame handoff",
          failures);
    check(completed_matrix_logout_count == 1,
          "Crash System marks its completed source logout for the field host",
          failures);
    check(runtime.open_menu_route(kCommand),
          "reopen command after Matrix Crash System logout", failures);
    runtime.advance_menu_route(0x4000U); // Pocket Secretary.
    for (int row = 0; row < 6; ++row) runtime.advance_menu_route(0x0200U);
    runtime.advance_menu_route(0x4000U); // Debug menu remains unlocked.
    check(runtime.menu_route_snapshot().top_screen == kDebugMenu,
          "Crash System logout preserves the unlocked debug menu", failures);
    // ROM 0x1989A must complete the 10-frame 0x18776 fade and 54-frame
    // 0x26A00 display transition before it draws the overload message.
    // Recreate two alerts, then perform one more successful action while the
    // active alert is set to take the armed-overload path.
    matrix_alert_roll_value = 0xFFFF;
    runtime.close_menu_route(); // End the debug-unlock route.
    ScriptMenuRouteStartArguments overload_route_arguments{};
    overload_route_arguments.matrix_system_id = 0U;
    check(runtime.open_menu_route(kMatrixNodeAction,
                                  overload_route_arguments),
          "open the independent Matrix overload-action route", failures);
    runtime.advance_menu_route(0x4000U); // Enter System.
    runtime.advance_menu_route(0x4000U); // First link enters CPU.
    matrix_alert_roll_value = 0;
    runtime.advance_menu_route(0x4000U); // Go To Node.
    for (int node = 0; node < 5; ++node) runtime.advance_menu_route(0x0800U);
    runtime.advance_menu_route(0x4000U); // Enter I/O Port.
    route = runtime.menu_route_snapshot();
    check(route.top_title == "Matrix Message" &&
              route.top_matrix_alert == 0,
          "overload QA first reaches the passive alert state", failures);
    for (int frame = 0; frame < 26; ++frame) runtime.advance_menu_route(0U);
    runtime.advance_menu_route(0x4000U); // Dismiss passive alert.
    runtime.advance_menu_route(0x0200U); // Select Lockout.
    runtime.advance_menu_route(0x4000U); // Run Lockout.
    check(runtime.menu_route_snapshot().top_text.find(
              "NODE ACCESS LOCKED") != std::string::npos,
          "overload QA completes a second action at I/O Port", failures);
    runtime.advance_menu_route(0x4000U); // Dismiss: alert rises to active.
    route = runtime.menu_route_snapshot();
    check(route.top_title == "Matrix Message" &&
              route.top_matrix_alert == 1,
          "overload QA reaches the active alert state", failures);
    for (int frame = 0; frame < 26; ++frame) runtime.advance_menu_route(0U);
    runtime.advance_menu_route(0x4000U); // Dismiss active alert.
    // The ROM redraw after each action leaves Leave Node selected.
    const auto sounds_before_overload = sounds.size();
    runtime.advance_menu_route(0x0200U); // Select Lockout from row zero.
    runtime.advance_menu_route(0x4000U); // Successful action increments attempts.
    runtime.advance_menu_route(0x4000U); // Dismiss: this roll overloads.
    route = runtime.menu_route_snapshot();
    check(route.open &&
              route.top_matrix_transition_fade_step == 0 &&
              route.top_text.find("SYSTEM OVERLOAD") == std::string::npos &&
              route.top_matrix_alert == 1 &&
              sounds.size() == sounds_before_overload,
          "armed overload starts transition before the overload text", failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    save_transfer_frame("system-overload-fade-start.bmp", route);
#endif
    for (int fade_step = 1; fade_step <= 5; ++fade_step) {
        runtime.advance_menu_route(0U);
        check(runtime.menu_route_snapshot().top_matrix_transition_fade_step ==
                  fade_step - 1,
              "Matrix overload fade advances only after two VBlanks", failures);
        runtime.advance_menu_route(0U);
        check(runtime.menu_route_snapshot().top_matrix_transition_fade_step ==
                  fade_step,
              "Matrix overload completes each two-VBlank fade step", failures);
    }
    route = runtime.menu_route_snapshot();
    check(route.top_matrix_transition_fade_step == 5 &&
              route.top_text.find("SYSTEM OVERLOAD") == std::string::npos,
          "five fade steps each follow two source VBlanks", failures);
    check(sounds.size() == sounds_before_overload + 1U &&
              sounds.back() == 0x29U,
          "Matrix overload plays the logout sound at the handoff boundary",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    save_transfer_frame("system-overload-cross-full.bmp", route);
    {
        QImage image;
        const auto& font = node_font;
        const bool painted = render_node_panel(image, font, node_background_for(route), route);
        bool full_cross = painted;
        std::size_t white_pixels = 0U;
        for (int y = 0; y < image.height() && full_cross; ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const bool source_sparkle =
                    x >= 160 && x < 168 && y >= 112 && y < 120 &&
                    (kMatrixLogoutSparkleRows[
                         static_cast<std::size_t>(y - 112)] &
                     (1U << static_cast<unsigned int>(x - 160))) != 0U;
                const bool cross_pixel =
                    (y == 115 && x >= 8) || (x == 163 && y >= 8) ||
                    source_sparkle;
                const auto pixel = image.pixelColor(x, y);
                if (cross_pixel) {
                    if (pixel != QColor(255, 255, 255)) {
                        full_cross = false;
                    }
                    ++white_pixels;
                } else if (pixel != QColor(0, 0, 0)) {
                    full_cross = false;
                    break;
                }
            }
        }
        check(full_cross && white_pixels == 535U,
              "Matrix overload replaces its panel with the source cross",
              failures);
    }
#endif
    advance_menu_frames(runtime, 53);
    check(runtime.menu_route_snapshot().top_matrix_transition_fade_step == 5 &&
              runtime.menu_route_snapshot().top_text.find("SYSTEM OVERLOAD") ==
                  std::string::npos,
          "Matrix display transition lasts 54 VBlanks after the fade",
          failures);
    runtime.advance_menu_route(0U);
    route = runtime.menu_route_snapshot();
    check(!route.top_matrix_transition_fade_step.has_value() &&
              route.top_title == "Matrix Message" &&
              route.top_text == "SYSTEM OVERLOAD!!||   LOGGING OUT|    ALL USERS",
          "overload text appears after the full source transition", failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    save_transfer_frame("system-overload-message.bmp", route);
#endif
    for (int frame = 0; frame < 30; ++frame) runtime.advance_menu_route(0U);
    runtime.advance_menu_route(0x4000U); // Input during the 31-VBlank wait (d5=0x1E).
    check(runtime.menu_route_snapshot().open &&
              runtime.menu_route_snapshot().top_title == "Matrix Message",
          "overload message cannot be dismissed before its 31-VBlank wait",
          failures);
    runtime.advance_menu_route(0x4000U); // 0xD94 any-edge wait after 31 VBlanks.
    check(!runtime.menu_route_snapshot().open && closed_count == 8,
          "overload exits the Matrix route after message and input waits",
          failures);
    check(completed_matrix_logout_count == 2,
          "overload preserves the completed logout marker through its message",
          failures);
    runtime.close_menu_route();
    check(!runtime.menu_route_snapshot().open && closed_count == 8,
          "Matrix overload leaves the debug route closed", failures);
    // Production event-31 System Search runs the ROM permutation cadence,
    // selects from its 14-system table, then shares the same 20-frame entry.
    matrix_search_miss = false;
    random_high_branch = false;
    matrix_world_state.run = matrix_run(
        ScriptMatrixRunStatus::active, ScriptMatrixRunNode::cpu,
        ScriptMatrixRunAction::crash_system, {}, std::nullopt, 0, false);
    ScriptMenuRouteStartArguments field_matrix_arguments{};
    field_matrix_arguments.return_to_field = true;
    check(runtime.open_menu_route(kMatrixSearch, field_matrix_arguments),
          "field Cyberspace opens the Lua System Search screen", failures);
    route = runtime.menu_route_snapshot();
    check(route.open && route.top_screen == kMatrixSearch &&
              route.top_text.find("SYSTEM SEARCH IN PROGRESS...") == 0U &&
              route.top_text.find("RUNNING PERMUTATIONS") != std::string::npos &&
              sounds.back() == 0x36U,
          "System Search shows its ROM text and feedback sound", failures);
    // 0xE248/0xE292: d6 = rand(11)+10 drives DBRA, so each round shows
    // d6+1 digits; with this fixture's zero draws 11 x 11 x 2 VBlanks = 242.
    advance_menu_frames(runtime, 241);
    check(runtime.menu_route_snapshot().top_screen == kMatrixSearch,
          "System Search does not skip the 11-round permutation wait", failures);
    runtime.advance_menu_route(0U);
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kMatrixEntry,
          "System Search selects a system and enters the shared jack-in phase",
          failures);
    check(sounds.back() == 0x1AU,
          "System Search plays the source jack-in sound after selection", failures);
    advance_menu_frames(runtime, 20);
    check(runtime.menu_route_snapshot().top_screen == kMatrixEntry,
          "field Matrix entry waits 21 VBlanks before building a session", failures);
    runtime.advance_menu_route(0U);
    route = runtime.menu_route_snapshot();
    check(route.open && route.top_screen == kCyberdeck &&
              route.top_matrix_state_present && route.top_matrix_system_id == 0,
          "the field route enters the source Cyberdeck after jack-in", failures);
    const int commits_before_program_load = matrix_deck_commits;
    // ROM 0x19238: exercise program installation through the real C++/Lua typed-slot bridge, beyond the Lua-only fixture.
    for (int step = 0; step < 3; ++step) {
        runtime.advance_menu_route(0x0800U); // Right, col 0 -> 3.
    }
    for (int step = 0; step < 2; ++step) {
        runtime.advance_menu_route(0x0200U); // Down, row 0 -> 2 (Analyze).
    }
    runtime.advance_menu_route(0x4000U); // Load Analyze-4.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kCyberdeck &&
              route.top_matrix_deck_active_programs_present &&
              route.top_matrix_deck_active_programs[0] == 11 &&
              matrix_deck.active_programs[0] == 11 &&
              matrix_deck_slots[0].status == 0U &&
              matrix_deck_slots[0].phase == 0U &&
              matrix_deck_slots[0].timer > 0U &&
              matrix_deck_commits == commits_before_program_load + 1 &&
              runtime.failure().empty(),
          "program entry commits typed slot state and returns to Cyberdeck",
          failures);
    // ROM 0x18694/0x19788: seed 60 VBlanks, decrement before stage advance and reload; six footer stages reach Ready on call 366.
    advance_menu_frames(runtime, 365);
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kCyberdeck,
          "ROM-timed Lua loader keeps the deck route active", failures);
    check(matrix_deck_slots[0].status == 5U,
          "ROM-timed Lua loader holds the final stage until service call 366",
          failures);
    runtime.advance_menu_route(0U);
    route = runtime.menu_route_snapshot();
    check(matrix_deck_slots[0].status == 6U,
          "ROM-timed Lua loader completes the first footer slot", failures);
    check(matrix_deck_slots[0].phase == 1U,
          "ROM-timed Lua loader publishes Ready in the footer record", failures);
    check(matrix_deck_commits > commits_before_program_load + 1 &&
              runtime.failure().empty(),
          "ROM-timed Lua loader commits source steps through the typed bridge",
          failures);
    for (int step = 0; step < 2; ++step) {
        runtime.advance_menu_route(0x0100U); // Up, row 2 -> 0.
    }
    for (int step = 0; step < 3; ++step) {
        runtime.advance_menu_route(0x0400U); // Left, col 3 -> 0.
    }
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kCyberdeck && route.top_column == 0 &&
              route.top_row == 0,
          "the program grid cursor returns to its initial cell", failures);
    for (int step = 0; step < 3; ++step) runtime.advance_menu_route(0x0200U);
    runtime.advance_menu_route(0x4000U); // Open CyberInfo.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kDeckCyberInfo &&
              route.top_title == "  CyberInfo" &&
              route.top_option_labels ==
                  std::vector<std::string>{"  Deck Stats", "  Run Info"},
          "CyberInfo matches the GPGX selector title and ROM choices", failures);
    matrix_deck.model = 0;
    matrix_deck.hardening = 3U;
    runtime.advance_menu_route(0x4000U); // Deck Stats.
    route = runtime.menu_route_snapshot();
    check(route.top_screen == kCyberdeck &&
              route.top_matrix_deck_stats.has_value() &&
              route.top_matrix_deck_stats->manufacturer == "Cyber Shack" &&
              route.top_matrix_deck_stats->model == "PCD-500" &&
              route.top_matrix_deck_stats->values ==
                  std::array<unsigned int, 10>{6U, 3U, 128U, 1000U, 2U,
                                               2U, 2U, 2U, 2U, 5U},
          "Deck Stats returns live Lua Cyberdeck values and source model text",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    QImage deck_stats_actual(320, 224, QImage::Format_ARGB32);
    deck_stats_actual.fill(QColor(0, 0, 0));
    QPainter deck_stats_painter(&deck_stats_actual);
    const bool deck_stats_painted = paint_matrix_deck_stats_text(
        deck_stats_painter, map_font, route);
    deck_stats_painter.end();
    const auto has_deck_stats_ink = [&deck_stats_actual](const int left,
                                                         const int top,
                                                         const int width) {
        for (int y = top; y < top + 8; ++y) {
            for (int x = left; x < left + width; ++x) {
                if (deck_stats_actual.pixelColor(x, y) != QColor(0, 0, 0)) {
                    return true;
                }
            }
        }
        return false;
    };
    check(deck_stats_painted && has_deck_stats_ink(184, 24, 88) &&
              has_deck_stats_ink(208, 32, 56) &&
              has_deck_stats_ink(160, 40, 128) &&
              has_deck_stats_ink(160, 48, 112) &&
              has_deck_stats_ink(280, 48, 8) &&
              has_deck_stats_ink(160, 56, 112) &&
              has_deck_stats_ink(160, 72, 144) &&
              has_deck_stats_ink(248, 72, 40) &&
              has_deck_stats_ink(160, 80, 144) &&
              has_deck_stats_ink(160, 88, 144) &&
              has_deck_stats_ink(160, 104, 128) &&
              has_deck_stats_ink(160, 120, 128) &&
              has_deck_stats_ink(160, 128, 128) &&
              has_deck_stats_ink(160, 136, 128) &&
              has_deck_stats_ink(160, 144, 128),
          "Deck Stats text occupies ROM model and value-row positions",
          failures);
    const auto matches_matrix_glyph_sequence =
        [&map_font](const QImage& actual, const int x, const int y,
                    const std::string& text) {
            for (std::size_t index = 0U; index < text.size(); ++index) {
                const auto code =
                    static_cast<unsigned char>(text[index]);
                if (code < 0x20U || code > 0x7EU) return false;
                const auto glyph = static_cast<int>(code - 0x20U);
                const auto source_x = (glyph % 16) * 8;
                const auto source_y = (glyph / 16) * 8;
                for (int dy = 0; dy < 8; ++dy) {
                    for (int dx = 0; dx < 8; ++dx) {
                        const auto actual_color = actual.pixelColor(
                            x + static_cast<int>(index) * 8 + dx, y + dy);
                        const auto source_color = map_font.pixelColor(
                            source_x + dx, source_y + dy);
                        if (actual_color.rgb() != source_color.rgb()) {
                            std::cerr << "Matrix text glyph mismatch: text='"
                                      << text << "' glyph=" << index
                                      << " char='" << text[index]
                                      << "' at ("
                                      << x + static_cast<int>(index) * 8
                                      << ',' << y << ") pixel=" << dx << ','
                                      << dy << " actual="
                                      << actual_color.name(QColor::HexRgb)
                                             .toStdString()
                                      << " source="
                                      << source_color.name(QColor::HexRgb)
                                             .toStdString()
                                      << "\n";
                            return false;
                        }
                    }
                }
            }
            return true;
        };
    bool deck_stats_numbers_match = deck_stats_painted &&
        matches_matrix_glyph_sequence(deck_stats_actual, 184, 24,
                                      "Cyber Shack") &&
        // [C] ROM 0x18BA2 starts the maker/model stream at $C1AE; the source
        // row at 0x1AB100 places the model at x=208 on y=32.
        matches_matrix_glyph_sequence(deck_stats_actual, 208, 32,
                                      "PCD-500") &&
        matches_matrix_glyph_sequence(deck_stats_actual, 288, 72, "Mp") &&
        matches_matrix_glyph_sequence(deck_stats_actual, 288, 80, "Mp") &&
        matches_matrix_glyph_sequence(deck_stats_actual, 288, 88, "Mp");
    const std::array<int, 10> deck_stats_value_rows{
        48, 56, 72, 80, 88, 104, 120, 128, 136, 144};
    const std::array<std::string, 10> expected_deck_stats_numbers{
        "6", "3", "128", "1,000", "2", "2", "2", "2", "2", "5"};
    for (std::size_t index = 0U;
         deck_stats_numbers_match &&
         index < expected_deck_stats_numbers.size(); ++index) {
        const auto& text = expected_deck_stats_numbers[index];
        const auto x = 280 - static_cast<int>(text.size() - 1U) * 8;
        deck_stats_numbers_match = matches_matrix_glyph_sequence(
            deck_stats_actual, x, deck_stats_value_rows[index], text);
    }
    check(deck_stats_numbers_match,
          "Deck Stats shows each source record value at its ROM right edge with grouped thousands",
          failures);
    const std::filesystem::path deck_stats_artifact_dir(
        SHADOWRUN_MATRIX_CYBER_INFO_ARTIFACT_DIR);
    std::filesystem::create_directories(deck_stats_artifact_dir);
    check(deck_stats_actual.save(QString::fromStdString(
              (deck_stats_artifact_dir / "deck-stats-text-layer.bmp").string())),
          "Deck Stats source-position text layer is written", failures);
#endif
    runtime.advance_menu_route(0x4000U); // Reopen CyberInfo.
    runtime.advance_menu_route(0x0200U); // Run Info.
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(!route.top_matrix_deck_stats.has_value(),
          "switching to Run Info clears the prior Deck Stats view", failures);
    check(route.top_screen == kCyberdeck &&
              route.top_matrix_run_info.has_value() &&
              route.top_matrix_run_info->kind ==
                  shadowrun::ghidra_conversion::scripting::
                      ScriptMatrixRunInfoKind::active &&
              route.top_matrix_run_info->node == "CPU" &&
              route.top_matrix_run_info->node_function ==
                  "Cntrl Processor" &&
              route.top_matrix_run_info->action == "Crash System",
          "Run Info returns typed CPU details to the active Lua Matrix grid",
          failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    QImage run_info_actual(320, 224, QImage::Format_ARGB32);
    run_info_actual.fill(QColor(0, 0, 0));
    QPainter run_info_painter(&run_info_actual);
    const bool run_info_painted = paint_matrix_run_info_text(
        run_info_painter, map_font, route);
    run_info_painter.end();
    check(run_info_painted,
          "typed Lua Run Info reaches the ROM-positioned text presenter",
          failures);
    const auto has_ink = [&run_info_actual](const int left, const int top,
                                            const int width,
                                            const int height) {
        for (int y = top; y < top + height; ++y) {
            for (int x = left; x < left + width; ++x) {
                if (run_info_actual.pixelColor(x, y).alpha() != 0 &&
                    run_info_actual.pixelColor(x, y) != QColor(0, 0, 0)) {
                    return true;
                }
            }
        }
        return false;
    };
    check(has_ink(160, 48, 48, 8) && has_ink(208, 48, 24, 8) &&
              has_ink(160, 64, 112, 8) && has_ink(176, 72, 120, 8) &&
              has_ink(160, 88, 56, 8) && has_ink(192, 96, 96, 8) &&
              !has_ink(28, 56, 120, 16),
          "Run Info labels and values occupy their ROM name-table positions",
          failures);
    const std::filesystem::path run_info_artifact_dir(
        SHADOWRUN_MATRIX_CYBER_INFO_ARTIFACT_DIR);
    std::filesystem::create_directories(run_info_artifact_dir);
    check(run_info_actual.save(QString::fromStdString(
              (run_info_artifact_dir / "active-text-layer.bmp").string())),
          "Run Info active text layer is written", failures);
#endif
    // ROM 0x18CED selects the Datastore file class from 0xE4060 and
    // 0x18CD4 writes the matching action from 0xE44C8 at its separate row.
    const std::array<std::pair<ScriptMatrixRunAction, std::string_view>, 3>
        datastore_run_actions{{
            {ScriptMatrixRunAction::delete_file, "Delete File"},
            {ScriptMatrixRunAction::upload_file, "Upload File"},
            {ScriptMatrixRunAction::download_file, "Download File"},
        }};
    for (const auto& [action, action_label] : datastore_run_actions) {
        matrix_world_state.run->status = ScriptMatrixRunStatus::active;
        matrix_world_state.run->objective.node =
            ScriptMatrixRunNode::datastore;
        matrix_world_state.run->objective.action = action;
        matrix_world_state.run->objective.file_class = "Retail Control";
        runtime.advance_menu_route(0x4000U); // Reopen CyberInfo.
        runtime.advance_menu_route(0x0200U); // Run Info.
        runtime.advance_menu_route(0x4000U);
        route = runtime.menu_route_snapshot();
        check(route.top_matrix_run_info.has_value() &&
                  route.top_matrix_run_info->kind ==
                      ScriptMatrixRunInfoKind::active &&
                  route.top_matrix_run_info->node == "Datastore" &&
                  route.top_matrix_run_info->node_function ==
                      "Retail Control" &&
                  route.top_matrix_run_info->action ==
                      std::string(action_label),
              "Run Info routes the active Datastore objective through Lua "
                  "with its ROM class and action",
              failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
        if (action == ScriptMatrixRunAction::download_file) {
            QImage datastore_actual(320, 224, QImage::Format_ARGB32);
            datastore_actual.fill(QColor(0, 0, 0));
            QPainter datastore_painter(&datastore_actual);
            const bool datastore_painted = paint_matrix_run_info_text(
                datastore_painter, map_font, route);
            datastore_painter.end();
            bool right_edge_clear = true;
            for (int y = 72; y < 80; ++y) {
                for (int x = 288; x < 320; ++x) {
                    right_edge_clear = right_edge_clear &&
                        datastore_actual.pixelColor(x, y) == QColor(0, 0, 0);
                }
            }
            for (int y = 96; y < 104; ++y) {
                for (int x = 296; x < 320; ++x) {
                    right_edge_clear = right_edge_clear &&
                        datastore_actual.pixelColor(x, y) == QColor(0, 0, 0);
                }
            }
            const bool datastore_glyphs_match =
                matches_matrix_glyph_sequence(
                    datastore_actual, 160, 48, "Node:") &&
                matches_matrix_glyph_sequence(
                    datastore_actual, 208, 48, "Datastore") &&
                matches_matrix_glyph_sequence(
                    datastore_actual, 160, 64, "Node Function:") &&
                matches_matrix_glyph_sequence(
                    datastore_actual, 176, 72, "Retail Control") &&
                matches_matrix_glyph_sequence(
                    datastore_actual, 160, 88, "Action:") &&
                matches_matrix_glyph_sequence(
                    datastore_actual, 192, 96, "Download File");
            check(datastore_painted && datastore_glyphs_match &&
                      right_edge_clear &&
                      datastore_actual.save(QString::fromStdString(
                          (run_info_artifact_dir /
                           "active-datastore-text-layer.bmp").string())),
                  "Run Info renders the longest source file class and all "
                  "Datastore fields at ROM positions without right-edge spill",
                  failures);
        }
#endif
    }
    matrix_world_state.run->status = ScriptMatrixRunStatus::inactive;
    runtime.advance_menu_route(0x4000U); // Reopen CyberInfo.
    runtime.advance_menu_route(0x0200U);
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_matrix_run_info.has_value() &&
              route.top_matrix_run_info->kind ==
                  shadowrun::ghidra_conversion::scripting::
                      ScriptMatrixRunInfoKind::no_run &&
              route.top_matrix_run_info->message ==
                  "You are not on|a matrix run!!",
          "Run Info preserves the signed zero no-run branch", failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    QImage no_run_actual(320, 224, QImage::Format_ARGB32);
    no_run_actual.fill(QColor(0, 0, 0));
    QPainter no_run_painter(&no_run_actual);
    const bool no_run_painted = paint_matrix_run_info_text(
        no_run_painter, map_font, route);
    no_run_painter.end();
    bool no_run_message_pixel = false;
    for (int y = 64; y < 80; ++y) {
        for (int x = 176; x < 320; ++x) {
            no_run_message_pixel = no_run_message_pixel ||
                (no_run_actual.pixelColor(x, y) != QColor(0, 0, 0));
        }
    }
    bool no_run_second_line_pixel = false;
    for (int y = 72; y < 80; ++y) {
        for (int x = 176; x < 296; ++x) {
            no_run_second_line_pixel = no_run_second_line_pixel ||
                (no_run_actual.pixelColor(x, y) != QColor(0, 0, 0));
        }
    }
    bool no_run_overflowed_right = false;
    for (int y = 64; y < 80; ++y) {
        for (int x = 296; x < 320; ++x) {
            no_run_overflowed_right = no_run_overflowed_right ||
                (no_run_actual.pixelColor(x, y) != QColor(0, 0, 0));
        }
    }
    check(no_run_painted && no_run_message_pixel && no_run_second_line_pixel &&
              !no_run_overflowed_right &&
              no_run_actual.save(QString::fromStdString(
                  (run_info_artifact_dir / "no-run-text-layer.bmp").string())),
          "both 0xC42C message rows fit inside the visible screen", failures);
#endif
    matrix_world_state.run->status = ScriptMatrixRunStatus::completed;
    runtime.advance_menu_route(0x4000U); // Reopen CyberInfo.
    runtime.advance_menu_route(0x0200U);
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.top_matrix_run_info.has_value() &&
              route.top_matrix_run_info->kind ==
                  shadowrun::ghidra_conversion::scripting::
                      ScriptMatrixRunInfoKind::complete &&
              route.top_matrix_run_info->message ==
                  "Shadowrun is| complete!!",
          "Run Info preserves the signed positive completion branch", failures);
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    QImage complete_actual(320, 224, QImage::Format_ARGB32);
    complete_actual.fill(QColor(0, 0, 0));
    QPainter complete_painter(&complete_actual);
    const bool complete_painted = paint_matrix_run_info_text(
        complete_painter, map_font, route);
    complete_painter.end();
    bool complete_message_pixel = false;
    for (int y = 64; y < 80; ++y) {
        for (int x = 184; x < 320; ++x) {
            complete_message_pixel = complete_message_pixel ||
                (complete_actual.pixelColor(x, y) != QColor(0, 0, 0));
        }
    }
    bool complete_second_line_pixel = false;
    for (int y = 72; y < 80; ++y) {
        for (int x = 184; x < 272; ++x) {
            complete_second_line_pixel = complete_second_line_pixel ||
                (complete_actual.pixelColor(x, y) != QColor(0, 0, 0));
        }
    }
    bool complete_overflowed_right = false;
    for (int y = 64; y < 80; ++y) {
        // 0x18C66 starts at x=184. "Shadowrun is" occupies twelve 8px
        // cells, so the final glyph ends at x=279; x=280 onward is clear.
        for (int x = 280; x < 320; ++x) {
            complete_overflowed_right = complete_overflowed_right ||
                (complete_actual.pixelColor(x, y) != QColor(0, 0, 0));
        }
    }
    const bool complete_saved = complete_actual.save(QString::fromStdString(
        (run_info_artifact_dir / "complete-text-layer.bmp").string()));
    if (!complete_painted || !complete_message_pixel ||
        !complete_second_line_pixel || complete_overflowed_right) {
        std::cerr << "completion text pixels: painted=" << complete_painted
                  << " first=" << complete_message_pixel
                  << " second=" << complete_second_line_pixel
                  << " overflow=" << complete_overflowed_right << '\n';
    }
    check(complete_painted && complete_message_pixel &&
              complete_second_line_pixel && !complete_overflowed_right &&
              complete_saved,
          "both 0xC42E completion rows fit inside the visible screen", failures);
#endif
    for (int step = 0; step < 3; ++step) runtime.advance_menu_route(0x0800U);
    runtime.advance_menu_route(0x4000U); // Pull Plug.
    check(runtime.menu_route_snapshot().top_title.find("pull the plug") !=
              std::string::npos,
          "the field Matrix exposes the source Pull Plug confirmation", failures);
    runtime.advance_menu_route(0x0100U); // Yes.
    const auto sounds_before_field_pull_plug = sounds.size();
    runtime.advance_menu_route(0x4000U);
    route = runtime.menu_route_snapshot();
    check(route.open && route.top_screen == 30U &&
              route.top_matrix_transition_fade_step == 0 &&
              route.top_matrix_logout_visual.has_value() &&
              route.top_matrix_logout_visual->phase ==
                  ScriptMatrixLogoutVisualPhase::FADE,
          "normal field Matrix logout starts the source transition", failures);
    advance_menu_frames(runtime, 10);
    route = runtime.menu_route_snapshot();
    check(route.open && route.top_matrix_transition_fade_step == 5 &&
              route.top_matrix_logout_visual.has_value() &&
              route.top_matrix_logout_visual->phase ==
                  ScriptMatrixLogoutVisualPhase::CROSS &&
              sounds.size() == sounds_before_field_pull_plug + 1U &&
              sounds.back() == 0x29U,
          "field Pull Plug completes its fade and starts the display handoff",
          failures);
    advance_menu_frames(runtime, 53);
    check(runtime.menu_route_snapshot().open,
          "field Pull Plug keeps the logout handoff active for 63 frames",
          failures);
    runtime.advance_menu_route(0U);
    check(!runtime.menu_route_snapshot().open && closed_count == 9 &&
              completed_matrix_logout_count == 3,
          "field Matrix returns after 64 frames and reports the completed handoff",
          failures);
    // Taxi Lua shares seven ROM destinations/cab outlines with opening; confirm requests cabbie dialogue, travel waits for acceptance.
    const auto taxi_region_id = [](const std::uint8_t source_value) {
        const auto region =
            script_field_region_from_source_value(source_value);
        return region.has_value()
            ? std::string(script_field_region_id(*region))
            : std::string{};
    };
    ScriptMenuRouteStartArguments taxi_arguments{};
    taxi_arguments.taxi_current_region = ScriptFieldRegion::redmond_barrens;
    check(runtime.open_menu_route(kTaxiSelector, taxi_arguments),
          "field terminal opens the Lua taxi selector", failures);
    route = runtime.menu_route_snapshot();
    check(route.open && route.top_screen == kTaxiSelector &&
              route.row == 2 &&
              route.top_selection_id == "redmond_barrens" &&
              route.top_page == 0 &&
              route.top_caption_visible == std::optional<bool>{false},
          "taxi selector starts from the current ROM region", failures);
    advance_menu_frames(runtime, 9);
    route = runtime.menu_route_snapshot();
    check(route.top_page == 4 &&
              route.top_caption_visible == std::optional<bool>{false},
          "taxi outline advances through five two-VBlank sizes before text",
          failures);
    runtime.advance_menu_route(0U);
    route = runtime.menu_route_snapshot();
    check(route.top_caption_visible == std::optional<bool>{true},
          "taxi destination caption appears after the full ten-frame outline",
          failures);
    // ROM 0x195C puts new edges in FFDD22's high byte and held bits in its
    // low byte. The selector's BTST.B instructions read the high-byte edge.
    runtime.advance_menu_route(0x0008U);
    route = runtime.menu_route_snapshot();
    check(route.row == 2 &&
              route.top_selection_id == "redmond_barrens",
          "taxi selector ignores held Right without a fresh edge",
          failures);
    runtime.advance_menu_route(0x0800U); // Right edge: Redmond -> Council Island.
    route = runtime.menu_route_snapshot();
    check(route.row == 1 &&
              route.top_selection_id == "council_island" &&
              route.top_page == 0 &&
              route.top_caption_visible == std::optional<bool>{false},
          "taxi Right follows the ROM decrement branch and destination table",
          failures);
    advance_menu_frames(runtime, 10);
    runtime.advance_menu_route(0x0400U); // Left edge reverses Right.
    route = runtime.menu_route_snapshot();
    check(route.row == 2 &&
              route.top_selection_id == "redmond_barrens",
          "taxi Left follows the ROM increment branch", failures);
    advance_menu_frames(runtime, 10);
    runtime.advance_menu_route(0x4000U); // A edge: request cabbie dialogue.
    check(!runtime.menu_route_snapshot().open &&
              taxi_destination == ScriptFieldRegion::redmond_barrens &&
              closed_count == 10,
          "taxi confirm requests cabbie dialogue for the selected region",
          failures);
    check(runtime.open_menu_route(kTaxiSelector, taxi_arguments),
          "taxi selector can be reopened after a completed selection",
          failures);
    advance_menu_frames(runtime, 10);
    runtime.advance_menu_route(0x8000U); // Start edge takes the 0x10AF0 exit.
    check(!runtime.menu_route_snapshot().open &&
              taxi_destination == ScriptFieldRegion::redmond_barrens &&
              closed_count == 11,
          "taxi Start exits without opening the A/B cabbie route",
          failures);
    check(runtime.open_menu_route(kTaxiSelector, taxi_arguments),
          "taxi selector reopens for direction/confirm ordering", failures);
    advance_menu_frames(runtime, 10);
    runtime.advance_menu_route(0x4800U); // Right edge then A edge.
    check(!runtime.menu_route_snapshot().open &&
              taxi_destination == ScriptFieldRegion::council_island &&
              closed_count == 12,
          "taxi applies direction before confirming the selected destination",
          failures);
    const auto reselect_count_before_taxi_c = reselect_count;
    check(runtime.open_menu_route(kTaxiSelector, taxi_arguments),
          "taxi selector reopens for the C-button field action", failures);
    advance_menu_frames(runtime, 10);
    runtime.advance_menu_route(0x2000U); // C edge calls 0x391A.
    check(runtime.menu_route_snapshot().open &&
              reselect_count == reselect_count_before_taxi_c + 1 &&
              taxi_destination == ScriptFieldRegion::council_island,
          "taxi C invokes runner reselect and stays on the selector", failures);
    runtime.advance_menu_route(0xF000U); // A > B > C > Start in ROM order.
    check(!runtime.menu_route_snapshot().open &&
              taxi_destination == ScriptFieldRegion::redmond_barrens &&
              reselect_count == reselect_count_before_taxi_c + 1,
          "taxi A priority precedes B, C, and Start", failures);
    check(runtime.open_menu_route(kTaxiSelector, taxi_arguments),
          "taxi selector reopens for simultaneous D-pad groups", failures);
    advance_menu_frames(runtime, 10);
    runtime.advance_menu_route(
        0x4A00U); // Right, Down, then A in the ROM's input order.
    route = runtime.menu_route_snapshot();
    check(!route.open &&
              taxi_destination == ScriptFieldRegion::redmond_barrens,
          "taxi applies both opposite direction groups before confirm",
          failures);
    // ROM 0xD4456 initializes the cursor for the current region; 0xD445D
    // maps cursor rows back to destinations. Exercise every current/destination
    // pair and the four D-pad edge controls, then confirm each destination via
    // A and B (0x1360C..0x136DC / 0x20714). Start exits via 0x10AF0.
    constexpr std::array<std::uint8_t, 7> kTaxiCursorToRegion{{
        6U, 4U, 2U, 5U, 0U, 3U, 1U}};
    constexpr std::array<std::uint8_t, 7> kTaxiRegionToCursor{{
        4U, 6U, 2U, 5U, 1U, 3U, 0U}};
    constexpr std::array<std::uint16_t, 2> kTaxiConfirmButtons{{
        0x4000U, 0x1000U}}; // new A and B edges
    const auto settle_taxi_outline = [&runtime] {
        advance_menu_frames(runtime, 10);
    };
    for (std::uint8_t current_region = 0U; current_region < 7U;
         ++current_region) {
        for (std::uint8_t destination_region = 0U; destination_region < 7U;
             ++destination_region) {
            for (std::size_t confirm_index = 0U;
                 confirm_index < kTaxiConfirmButtons.size();
                 ++confirm_index) {
                taxi_arguments.taxi_current_region =
                    script_field_region_from_source_value(current_region);
                const auto closed_before_taxi_matrix = closed_count;
                check(runtime.open_menu_route(kTaxiSelector, taxi_arguments),
                      "taxi selector opens for region matrix", failures);
                route = runtime.menu_route_snapshot();
                check(route.row == kTaxiRegionToCursor[current_region] &&
                          route.top_selection_id ==
                              taxi_region_id(current_region),
                      "taxi initial cursor matches ROM current-region table",
                      failures);
                settle_taxi_outline();
                auto row = kTaxiRegionToCursor[current_region];
                const auto target_row =
                    kTaxiRegionToCursor[destination_region];
                while (row != target_row) {
                    const auto decrement_steps = static_cast<std::uint8_t>(
                        (row + 7U - target_row) % 7U);
                    const auto increment_steps = static_cast<std::uint8_t>(
                        (target_row + 7U - row) % 7U);
                    const bool decrement =
                        decrement_steps < increment_steps;
                    const bool use_first_alias =
                        ((current_region + destination_region + row) & 1U) ==
                        0U;
                    const auto direction_edge = decrement
                        ? (use_first_alias ? std::uint16_t{0x0100U}
                                           : std::uint16_t{0x0800U})
                        : (use_first_alias ? std::uint16_t{0x0200U}
                                           : std::uint16_t{0x0400U});
                    runtime.advance_menu_route(direction_edge);
                    row = decrement
                        ? static_cast<std::uint8_t>((row + 6U) % 7U)
                        : static_cast<std::uint8_t>((row + 1U) % 7U);
                    route = runtime.menu_route_snapshot();
                    check(route.row == row &&
                              route.top_selection_id ==
                                  taxi_region_id(
                                      kTaxiCursorToRegion[row]),
                          "taxi direction edge follows the ROM row table",
                          failures);
                    settle_taxi_outline();
                }
                const auto taxi_row = route.row.value_or(0);
                const auto taxi_map_plan = cab_mode_selection_plan(
                    static_cast<std::uint8_t>(taxi_row), 4U);
                check(route.row.has_value() && taxi_row == target_row &&
                          taxi_map_plan.record_index == destination_region,
                      "taxi outline and caption use each ROM destination record",
                      failures);
                runtime.advance_menu_route(
                    kTaxiConfirmButtons[confirm_index]);
                check(!runtime.menu_route_snapshot().open &&
                          taxi_destination ==
                              script_field_region_from_source_value(
                                  destination_region) &&
                          closed_count == closed_before_taxi_matrix + 1,
                      "taxi A/B confirms every mapped destination",
                      failures);
            }
        }
    }
    // Sweep every subset of the eight ROM edge bits (D-pad, B/C/A/Start).
    // Pair each fresh edge with the same held byte after first exercising the
    // corresponding held-only input and releasing it. This checks every
    // physically reachable button subset and proves the selector reads edges.
    taxi_arguments.taxi_current_region = ScriptFieldRegion::redmond_barrens;
    for (std::uint16_t button_mask = 0U; button_mask < 0x0100U;
         ++button_mask) {
        const auto closed_before_taxi_mask = closed_count;
        const auto taxi_destination_before_mask = taxi_destination;
        const auto reselect_before_mask = reselect_count;
        check(runtime.open_menu_route(kTaxiSelector, taxi_arguments),
              "taxi selector opens for the controller-mask sweep", failures);
        settle_taxi_outline();
        runtime.advance_menu_route(button_mask);
        route = runtime.menu_route_snapshot();
        check(route.open && route.row == 2U &&
                  route.top_selection_id == "redmond_barrens" &&
                  taxi_destination == taxi_destination_before_mask &&
                  reselect_count == reselect_before_mask,
              "taxi ignores every held-only controller mask", failures);
        runtime.advance_menu_route(0U); // Release before generating fresh edges.
        auto expected_row = std::uint8_t{2U};
        if ((button_mask & 0x09U) != 0U) { // Up or Right decrements.
            expected_row = static_cast<std::uint8_t>((expected_row + 6U) % 7U);
        }
        if ((button_mask & 0x06U) != 0U) { // Left or Down increments afterward.
            expected_row = static_cast<std::uint8_t>((expected_row + 1U) % 7U);
        }
        const auto expected_destination = kTaxiCursorToRegion[expected_row];
        const bool has_ab = (button_mask & 0x50U) != 0U;
        const bool has_c = (button_mask & 0x20U) != 0U;
        const bool has_start = (button_mask & 0x80U) != 0U;
        const bool expect_close = has_ab || has_start;
        const bool expect_reselect = has_c && !has_ab;
        const auto fresh_press = static_cast<std::uint16_t>(
            (button_mask << 8U) | button_mask);
        runtime.advance_menu_route(fresh_press);
        route = runtime.menu_route_snapshot();
        check(reselect_count == reselect_before_mask +
                                     (expect_reselect ? 1 : 0),
              "taxi C edge follows A/B priority in every input mask",
              failures);
        if (has_ab) {
            check(!route.open &&
                      taxi_destination ==
                          script_field_region_from_source_value(
                              expected_destination),
                  "taxi A/B edge confirms the post-direction destination",
                  failures);
        } else {
            check(taxi_destination == taxi_destination_before_mask,
                  "taxi C/Start/direction edge does not request cabbie",
                  failures);
        }
        if (expect_close) {
            check(!route.open,
                  "taxi A/B and Start close in every combined input mask",
                  failures);
        } else {
            check(route.open && route.row == expected_row &&
                      route.top_selection_id ==
                          taxi_region_id(expected_destination),
                  "taxi directions and C preserve ROM branch order",
                  failures);
            settle_taxi_outline();
            runtime.advance_menu_route(0x8000U); // Close before next mask.
        }
        check(!runtime.menu_route_snapshot().open &&
                  closed_count == closed_before_taxi_mask + 1,
              "taxi controller-mask route closes exactly once", failures);
    }
#ifdef SHADOWRUN_MATRIX_MAP_QT_TEST
    // The Section 15 longplay shows an unknown System 15/node 13 SPU with
    // the ROM-selected mode-3 center effect during Active Alert. Render that
    // typed traversal state through the production presenter, then compare
    // each source-cadenced phase against the independent full-frame capture.
    {
        const auto traversal_root = matrix_assets / "cyberspace/matrix";
        const auto load_traversal_image = [&traversal_root](
                                               const std::string& relative) {
            return QImage(QString::fromStdString(
                (traversal_root / relative).string()));
        };
        std::array<QImage, 4> traversal_backgrounds{};
        for (std::size_t theme = 0; theme < traversal_backgrounds.size();
             ++theme) {
            traversal_backgrounds[theme] = load_traversal_image(
                "traversal-background-theme-" +
                std::to_string(theme + 1U) + ".bmp");
        }
        std::array<std::array<QImage, 5>, 6> world_models{};
        for (std::size_t model = 0; model < world_models.size(); ++model) {
            for (std::size_t palette = 0;
                 palette < world_models[model].size(); ++palette) {
                world_models[model][palette] = load_traversal_image(
                    "world-model-" + std::to_string(model) +
                    "-security-color-" + std::to_string(palette) +
                    ".png");
            }
        }
        constexpr std::array<std::size_t, 10> effect_phase_counts{
            14U, 4U, 6U, 6U, 4U, 6U, 4U, 4U, 28U, 6U};
        std::array<std::vector<QImage>, 10> world_effect_modes{};
        for (std::size_t mode = 0; mode < world_effect_modes.size(); ++mode) {
            for (std::size_t phase = 0;
                 phase < effect_phase_counts[mode]; ++phase) {
                world_effect_modes[mode].push_back(load_traversal_image(
                    "traversal-world-effect-mode-" + std::to_string(mode) +
                    "-phase-" + std::to_string(phase) + ".png"));
            }
        }
        std::vector<QImage> world_effect_fallback;
        for (std::size_t phase = 0; phase < 6U; ++phase) {
            world_effect_fallback.push_back(load_traversal_image(
                "traversal-world-effect-default-phase-" +
                std::to_string(phase) + ".png"));
        }
        std::array<QImage, 4> analyze_rings{};
        for (std::size_t phase = 0; phase < analyze_rings.size(); ++phase) {
            analyze_rings[phase] = load_traversal_image(
                "traversal-analyze-ring-phase-" +
                std::to_string(phase) + ".png");
        }
        std::array<QImage, 12> attack_beam_frames{};
        const auto load_attack_beam_frame = [](const int phase) {
            const auto path =
                std::filesystem::path(SHADOWRUN_MATRIX_ATTACK_BEAM_ASSET_ROOT) /
                ("traversal-attack-beam-table-1c956-phase-" +
                 std::to_string(phase) + ".png");
            return QImage(QString::fromStdString(path.string()));
        };
        for (std::size_t phase = 0U; phase < attack_beam_frames.size(); ++phase) {
            attack_beam_frames[phase] =
                load_attack_beam_frame(static_cast<int>(phase));
            const auto message = "ROM Attack beam phase " +
                std::to_string(phase) +
                " loads as a full VDP screen layer";
            check(attack_beam_frames[phase].size() == QSize(320, 224),
                  message.c_str(), failures);
        }
        const auto has_visible_rom_beam_pixel = [](
            const QImage& beam, const QImage& rendered) {
            for (int y = 0; y < beam.height(); ++y) {
                for (int x = 0; x < beam.width(); ++x) {
                    const auto expected = beam.pixelColor(x, y);
                    if (expected.alpha() == 255 &&
                        (expected.red() != 0 || expected.green() != 0 ||
                         expected.blue() != 0) &&
                        rendered.pixelColor(x, y) == expected) {
                        return true;
                    }
                }
            }
            return false;
        };
        std::vector<QImage> program_effects(9);
        for (std::size_t i = 0; i < program_effects.size(); ++i) program_effects[i] = load_traversal_image("matrix-effect-" + std::to_string(i) + ".png");
        std::array<QImage, 16> program_icons{};
        for (std::size_t program = 0; program < program_icons.size();
             ++program) {
            program_icons[program] = load_traversal_image(
                "program-icon-" + std::to_string(program) + ".bmp");
        }
        std::array<QImage, 7> slot_status_images{};
        for (std::size_t status = 0; status < slot_status_images.size();
             ++status) {
            slot_status_images[status] = load_traversal_image(
                "cyberdeck-footer-slot-status-" +
                std::to_string(status) + ".bmp");
        }
        shadowrun::ghidra_conversion::scripting::ScriptMenuRouteSnapshot
            active_alert_snapshot{};
        active_alert_snapshot.top_screen = kMatrixNodeAction;
        active_alert_snapshot.top_title = "Sub-Processor Unit";
        active_alert_snapshot.top_matrix_node_status.emplace();
        auto& traversal_view =
            active_alert_snapshot.top_matrix_traversal_view.emplace();
        traversal_view.world_model_id =
            shadowrun::ghidra_conversion::scripting::
                ScriptMatrixWorldModelId::sub_processor_unit;
        traversal_view.palette_theme = 0;
        traversal_view.world_effect_mode = 3;
        traversal_view.world_entry_phase = 2;
        traversal_view.analysis_level = 0;
        traversal_view.function_label = "SPU";
        traversal_view.alert_band_label = "  ???  ";
        traversal_view.ice_label = "Ice Unknown";
        traversal_view.alert_label = "Active Alert";
        traversal_view.active_program_label = "Analyze-2";
        traversal_view.active_program_status_label = "Ready...     ";
        active_alert_snapshot.top_matrix_deck_active_programs_present = true;
        active_alert_snapshot.top_matrix_deck_active_programs =
            std::array<std::int8_t, 5>{{9, 11, -1, -1, -1}};
        active_alert_snapshot.top_matrix_deck_program_slot_status_present = true;
        active_alert_snapshot.top_matrix_deck_program_slot_status =
            std::array<std::uint8_t, 5>{{6, 6, 0, 0, 0}};
        for (std::size_t slot = 0U; slot < 5U; ++slot) {
            const std::array<int, 3> marker = slot == 2U
                ? std::array<int, 3>{{0x0B6, 0x098, 0x0B6}}
                : std::array<int, 3>{{0x0B0, 0x0B0, 0x0B0}};
            std::copy(marker.begin(), marker.end(),
                traversal_view.deck_bar_marker_tiles.begin() + slot * 3U);
        }
        auto attack_beam_snapshot = active_alert_snapshot;
        attack_beam_snapshot.top_matrix_traversal_view->program_attack_frame =
            16;
        attack_beam_snapshot.top_matrix_traversal_view->
            program_attack_beam_step = 0;
        attack_beam_snapshot.top_matrix_traversal_view->program_effect_frame = 3;
        attack_beam_snapshot.top_matrix_traversal_view->program_effect_x = 110;
        attack_beam_snapshot.top_matrix_traversal_view->program_effect_y = 75;
        QImage rendered_attack_beam(320, 224, QImage::Format_ARGB32);
        rendered_attack_beam.fill(Qt::black);
        QPainter attack_beam_painter(&rendered_attack_beam);
        const auto attack_beam_painted = paint_matrix_traversal_view(
            attack_beam_painter, traversal_backgrounds, world_models,
            world_effect_modes, world_effect_fallback, {},
            load_traversal_image("traversal-hud-frame.png"),
            load_traversal_image(
                "traversal-runner-world-sequence-phase-4.png"),
            load_traversal_image("traversal-runner-action-phase-0.png"),
            load_traversal_image("traversal-runner-action-raised.png"),
            load_traversal_image("traversal-runner-idle.png"),
            analyze_rings, map_font, program_icons,
            load_traversal_image("cyberdeck-program-icon-empty.bmp"),
            slot_status_images, attack_beam_snapshot, {}, {}, program_effects);
        attack_beam_painter.end();
        check(attack_beam_painted &&
                  has_visible_rom_beam_pixel(attack_beam_frames[0],
                                             rendered_attack_beam),
              "program Attack draws the ROM 0x1C866 phase-0 beam layer",
              failures);
        auto refresh_snapshot = active_alert_snapshot;
        auto& refresh_view =
            *refresh_snapshot.top_matrix_traversal_view;
        refresh_view.program_attack_frame = -1;
        refresh_view.program_attack_beam_step = -1;
        refresh_view.program_refresh_stage = 7;
        refresh_view.active_program_status_label = "8 Evaded";
        refresh_view.refresh_tiles = {{0x09D, 0x09E, 0x09F, 0x0A0, 0x0A1,
            0x093, 0x095, 0x095, 0x095, 0x096, 0x094, 0x094, 0x093}};
        QImage rendered_refresh(320, 224, QImage::Format_ARGB32);
        rendered_refresh.fill(Qt::black);
        QPainter refresh_painter(&rendered_refresh);
        const auto refresh_painted = paint_matrix_traversal_view(
            refresh_painter, traversal_backgrounds, world_models,
            world_effect_modes, world_effect_fallback, {},
            load_traversal_image("traversal-hud-frame.png"),
            load_traversal_image(
                "traversal-runner-world-sequence-phase-4.png"),
            load_traversal_image("traversal-runner-action-phase-0.png"),
            load_traversal_image("traversal-runner-action-raised.png"),
            load_traversal_image("traversal-runner-idle.png"),
            analyze_rings, map_font, program_icons,
            load_traversal_image("cyberdeck-program-icon-empty.bmp"),
            slot_status_images, refresh_snapshot);
        refresh_painter.end();
        std::array<bool, 5> refresh_glyphs{};
        for (std::size_t glyph = 0U; glyph < refresh_glyphs.size(); ++glyph) {
            for (int y = 24; y < 32; ++y) {
                for (int x = 24 + static_cast<int>(glyph) * 8;
                     x < 32 + static_cast<int>(glyph) * 8; ++x) {
                    refresh_glyphs[glyph] |=
                        rendered_refresh.pixelColor(x, y) !=
                        rendered_attack_beam.pixelColor(x, y);
                }
            }
        }
        check(refresh_painted &&
                  std::all_of(refresh_glyphs.begin(), refresh_glyphs.end(),
                              [](const bool shown) { return shown; }) &&
                  refresh_view.refresh_tiles[0] == 0x09D &&
                  refresh_view.refresh_tiles[4] == 0x0A1 &&
                  refresh_view.refresh_tiles[9] == 0x096,
              "Refresh stage 7 draws its five dedicated glyphs and half cell",
              failures);
        const auto render_marker = [&](const int selected_slot) {
            auto snapshot = active_alert_snapshot;
            auto& marker_view = *snapshot.top_matrix_traversal_view;
            for (std::size_t slot = 0U; slot < 5U; ++slot) {
                const auto marker = selected_slot == static_cast<int>(slot)
                    ? std::array<int, 3>{{0x0B6, 0x098, 0x0B6}}
                    : std::array<int, 3>{{0x0B0, 0x0B0, 0x0B0}};
                std::copy(marker.begin(), marker.end(),
                    marker_view.deck_bar_marker_tiles.begin() + slot * 3U);
            }
            QImage image(320, 224, QImage::Format_ARGB32);
            image.fill(Qt::black);
            QPainter painter(&image);
            const auto painted = paint_matrix_traversal_view(
                painter, traversal_backgrounds, world_models,
                world_effect_modes, world_effect_fallback, {},
                load_traversal_image("traversal-hud-frame.png"),
                load_traversal_image("traversal-runner-world-sequence-phase-4.png"),
                load_traversal_image("traversal-runner-action-phase-0.png"),
                load_traversal_image("traversal-runner-action-raised.png"),
                load_traversal_image("traversal-runner-idle.png"),
                analyze_rings, map_font, program_icons,
                load_traversal_image("cyberdeck-program-icon-empty.bmp"),
                slot_status_images, snapshot);
            painter.end();
            return painted ? image : QImage{};
        };
        const auto blank_marker = render_marker(-1);
        for (int slot = 0; slot < 5; ++slot) {
            const auto image = render_marker(slot);
            bool visible = false;
            for (int y = 200; y < 208; ++y) {
                for (int x = 80 + slot * 48; x < 104 + slot * 48; ++x) {
                    visible |= image.pixelColor(x, y) !=
                               blank_marker.pixelColor(x, y);
                }
            }
            check(visible, "deck marker render for slot " +
                              std::to_string(slot), failures);
        }
        const auto independent_alert_path =
            std::filesystem::weakly_canonical(
                std::filesystem::path(SHADOWRUN_MATRIX_MAP_ASSET_ROOT))
                .parent_path().parent_path() /
            "video analysis" /
            "long_gameplay_video_rest_ffmpeg_30fps_320x224" /
            "section_15_source_2820-3120" / "frame_004800.png";
        const QImage independent_alert(
            QString::fromStdString(independent_alert_path.string()));
        double best_center_error = std::numeric_limits<double>::infinity();
        double best_full_frame_error = std::numeric_limits<double>::infinity();
        double best_bottom_band_error = std::numeric_limits<double>::infinity();
        int best_effect_phase = -1;
        QImage best_alert_frame;
        for (int phase = 0; phase < 6; ++phase) {
            traversal_view.world_effect_phase = phase;
            traversal_view.analyze_runner_phase = 1;
            traversal_view.analyze_effect_phase = 3;
            QImage rendered_alert(320, 224, QImage::Format_ARGB32);
            rendered_alert.fill(QColor(0, 0, 0));
            QPainter traversal_painter(&rendered_alert);
            const auto painted = paint_matrix_traversal_view(
                traversal_painter, traversal_backgrounds, world_models,
                world_effect_modes, world_effect_fallback, {},
                load_traversal_image("traversal-hud-frame.png"),
                load_traversal_image(
                    "traversal-runner-world-sequence-phase-4.png"),
                load_traversal_image("traversal-runner-action-phase-0.png"),
                load_traversal_image("traversal-runner-action-raised.png"),
                load_traversal_image("traversal-runner-idle.png"),
                analyze_rings, map_font, program_icons,
                load_traversal_image("cyberdeck-program-icon-empty.bmp"),
                slot_status_images, active_alert_snapshot);
            traversal_painter.end();
            const auto artifact_path = node_artifact_path("active-alert-mode3-phase-" + std::to_string(phase) + ".bmp");
            std::filesystem::create_directories(artifact_path.parent_path());
            const auto saved = rendered_alert.save(
                QString::fromStdString(artifact_path.string()));
            check(painted && saved && rendered_alert.size() == QSize(320, 224),
                  "mode-3 Active Alert renders a complete 320x224 frame",
                  failures);
            if (painted && independent_alert.size() == QSize(320, 224)) {
                const auto mean_rgb_error = [&rendered_alert,
                                             &independent_alert](
                                                const QRect& bounds) {
                    double absolute_error = 0.0;
                    std::size_t channels = 0U;
                    for (int y = bounds.y();
                         y < bounds.y() + bounds.height(); ++y) {
                        for (int x = bounds.x();
                             x < bounds.x() + bounds.width(); ++x) {
                            const auto actual =
                                rendered_alert.pixelColor(x, y);
                            const auto reference =
                                independent_alert.pixelColor(x, y);
                            absolute_error +=
                                std::abs(actual.red() - reference.red()) +
                                std::abs(actual.green() - reference.green()) +
                                std::abs(actual.blue() - reference.blue());
                            channels += 3U;
                        }
                    }
                    return channels == 0U
                        ? std::numeric_limits<double>::infinity()
                        : absolute_error / static_cast<double>(channels);
                };
                const auto center_error =
                    mean_rgb_error(QRect(112, 28, 96, 84));
                if (center_error < best_center_error) {
                    best_center_error = center_error;
                    best_effect_phase = phase;
                    best_full_frame_error =
                        mean_rgb_error(QRect(0, 0, 320, 224));
                    best_bottom_band_error =
                        mean_rgb_error(QRect(0, 176, 320, 48));
                    best_alert_frame = rendered_alert;
                }
            }
        }
        const auto actual_alert_path =
            node_artifact_path("active-alert-mode3-qa") / "actual.bmp";
        std::filesystem::create_directories(actual_alert_path.parent_path());
        const auto actual_alert_saved = !best_alert_frame.isNull() &&
            best_alert_frame.save(
                QString::fromStdString(actual_alert_path.string()));
        // The longplay reference frames are an untracked local capture. When
        // the file is absent the render checks above still run, and the
        // reference comparison is reported as a ctest skip (exit 77) instead
        // of a failure.
        if (!std::filesystem::exists(independent_alert_path)) {
            longplay_reference_missing = true;
            std::cout << "SKIP: longplay reference frame absent: "
                      << independent_alert_path << '\n';
        } else {
        check(independent_alert.size() == QSize(320, 224),
              "Section 15 Active Alert reference is a complete 320x224 frame",
              failures);
        check(best_effect_phase >= 0 && best_center_error < 18.0 &&
                  best_full_frame_error < 15.0 &&
                  best_bottom_band_error < 15.0 && actual_alert_saved,
              "ROM mode-3 view matches the independent full frame and bottom band",
              failures);
        if (best_effect_phase < 0 || best_center_error >= 18.0 ||
            best_full_frame_error >= 15.0 ||
            best_bottom_band_error >= 15.0 || !actual_alert_saved) {
            std::cerr << "Active Alert effect phase match: phase="
                      << best_effect_phase << " mean RGB error="
                      << best_center_error << " full-frame="
                      << best_full_frame_error << " bottom-band="
                      << best_bottom_band_error << " actual="
                      << actual_alert_path << " reference="
                      << independent_alert_path << '\n';
        } else {
            std::cout << "matrix_active_alert_visual=phase-"
                      << best_effect_phase << " center_mean_rgb_error="
                      << best_center_error << " full_frame_mean_rgb_error="
                      << best_full_frame_error << " bottom_mean_rgb_error="
                      << best_bottom_band_error << " full_frame=320x224\n";
        }
        }
        traversal_view.world_effect_mode = -1;
        traversal_view.world_effect_phase = 0;
        traversal_view.analyze_runner_phase = -1;
        traversal_view.analyze_effect_phase = -1;
        traversal_view.persona_condition = 6;
        traversal_view.ic_attack_effect_frame =
            shadowrun::ghidra_conversion::scripting::
                ScriptMatrixIcAttackEffectFrame::none;
        constexpr std::size_t kMatrixPersonaFrameCount = 98U; std::vector<QImage> persona_frames(kMatrixPersonaFrameCount);
        for (std::size_t i = 0; i < persona_frames.size(); ++i) persona_frames[i] = load_traversal_image("matrix-persona-" + std::to_string(i) + ".png");
        const auto render_ic_phase = [&] (
            const shadowrun::ghidra_conversion::scripting::
                ScriptMatrixIcActionPhase phase,
            const std::string& artifact_name) {
            traversal_view.ic_action_phase = phase;
            QImage rendered(320, 224, QImage::Format_ARGB32);
            rendered.fill(QColor(0, 0, 0));
            QPainter painter(&rendered);
            const auto painted = paint_matrix_traversal_view(
                painter, traversal_backgrounds, world_models,
                world_effect_modes, world_effect_fallback, {},
                load_traversal_image("traversal-hud-frame.png"),
                load_traversal_image(
                    "traversal-runner-world-sequence-phase-4.png"),
                load_traversal_image("traversal-runner-action-phase-0.png"),
                load_traversal_image("traversal-runner-action-raised.png"),
                load_traversal_image("traversal-runner-idle.png"),
                analyze_rings, map_font, program_icons,
                load_traversal_image("cyberdeck-program-icon-empty.bmp"),
                slot_status_images, active_alert_snapshot, {}, persona_frames, program_effects);
            painter.end();
            const auto path = node_artifact_path("ic-" + artifact_name + ".bmp");
            const auto saved = rendered.save(QString::fromStdString(path.string()));
            check(painted && saved,
                  "IC phase produces a headless traversal capture",
                  failures);
            return rendered;
        };
        const auto ic_idle = render_ic_phase(
            shadowrun::ghidra_conversion::scripting::
                ScriptMatrixIcActionPhase::idle, "idle");
        traversal_view.active_program_label = "Attack-1";
        traversal_view.active_program_status_label = "Attacking...";
        constexpr int kAttackCaptureFrame = 30;
        constexpr int kAttackBeamFirstFrame = 16;
        constexpr int kAttackBeamPhaseFrames = 4;
        constexpr int kAttackBeamCapturePhase =
            (kAttackCaptureFrame - kAttackBeamFirstFrame) /
            kAttackBeamPhaseFrames;
        traversal_view.program_attack_frame = kAttackCaptureFrame;
        traversal_view.persona_asset_frame = 2; traversal_view.persona_x = 129; traversal_view.persona_y = 116;
        traversal_view.program_attack_beam_step = kAttackBeamCapturePhase;
        traversal_view.program_effect_frame = 6; traversal_view.program_effect_x = 103; traversal_view.program_effect_y = 72;
        const auto attacking_frame_30 = render_ic_phase(
            shadowrun::ghidra_conversion::scripting::
                ScriptMatrixIcActionPhase::idle, "attacking-frame-30");
        const auto attacking_status_changed_pixels = changed_pixels(attacking_frame_30, ic_idle, QRect(32, 16, 88, 8));
        check(attacking_status_changed_pixels > 0U,
              "frame-30 traversal capture renders the Attacking status",
              failures);
        check(has_visible_rom_beam_pixel(attack_beam_frames[3],
                                         attacking_frame_30),
              "fire+30 capture draws the ROM Attack beam phase",
              failures);
        traversal_view.persona_asset_frame = 0; traversal_view.persona_x = 113; traversal_view.persona_y = 116;
        traversal_view.program_attack_frame = 2;
        traversal_view.program_attack_beam_step = -1; traversal_view.program_effect_frame = -1;
        const auto attack_arm_frame = render_ic_phase(
            shadowrun::ghidra_conversion::scripting::
                ScriptMatrixIcActionPhase::idle, "attack-arm-frame-2");
        const auto attack_arm_changed_pixels = changed_pixels(attack_arm_frame, ic_idle, QRect(80, 96, 160, 96));
        check(attack_arm_changed_pixels > 0U,
              "Attack frame 2 renders the ROM raised-arm pose",
              failures);
        traversal_view.persona_asset_frame = -1;
        traversal_view.program_attack_frame = -1;
        traversal_view.program_attack_beam_step = -1;
        traversal_view.program_refresh_stage = 7;
        traversal_view.refresh_tiles = {{0x09D, 0x09E, 0x09F, 0x0A0, 0x0A1,
            0x093, 0x095, 0x095, 0x095, 0x096, 0x094, 0x094, 0x093}};
        traversal_view.active_program_status_label = "8 Evaded";
        const auto refresh_stage_7 = render_ic_phase(
            shadowrun::ghidra_conversion::scripting::
                ScriptMatrixIcActionPhase::idle, "refresh-stage-7");
        const auto refresh_cells_changed_pixels =
            changed_pixels(refresh_stage_7, ic_idle, QRect(72, 24, 56, 8));
        check(refresh_cells_changed_pixels > 0U &&
                  traversal_view.refresh_tiles[0] == 0x09D &&
                  traversal_view.refresh_tiles[4] == 0x0A1 &&
                  traversal_view.refresh_tiles[9] == 0x096,
              "refresh stage 7 draws dedicated label tiles and ROM half cells",
              failures);
        traversal_view.program_refresh_stage = -1;
        traversal_view.active_program_status_label = "Ready...     ";
        using namespace shadowrun::ghidra_conversion::scripting;
        const auto fixture_root = std::filesystem::path(
            SHADOWRUN_GAMEPLAY_SCRIPT_ROOT).parent_path() /
            "tests_lua/fixtures/matrix_ic_attack_feedback";
        enum class CaptureBrightness { full, dimmed_14_of_15 }; const auto matches_capture = [&](const QImage& actual, std::size_t asset,
                                         int x, int y, bool flip, CaptureBrightness brightness, const char* file) {
            const auto sprite = flip ? program_effects[asset].mirrored(true, false)
                                     : program_effects[asset];
            const QImage rom(QString::fromStdString((fixture_root / file).string()));
            bool matches = rom.size() == QSize(320, 224);
            std::size_t pixels = 0;
            for (int sy = 0; matches && sy < sprite.height(); ++sy)
                for (int sx = 0; sx < sprite.width(); ++sx) {
                    const auto expected = sprite.pixelColor(sx, sy);
                    if (!expected.alpha()) continue;
                    ++pixels;
                    const auto drawn = actual.pixelColor(x + sx, y + sy);
                    const auto captured = rom.pixelColor(x + sx, y + sy);
                    const bool matches_rom = brightness == CaptureBrightness::full ? drawn == captured :
                        (std::abs(drawn.red() * 14 / 15 - captured.red()) <= 3 && std::abs(drawn.green() * 14 / 15 - captured.green()) <= 3 && std::abs(drawn.blue() * 14 / 15 - captured.blue()) <= 3);
                    matches &= drawn == expected && matches_rom;
                }
            return std::pair{matches, pixels};
        };
        struct IcCapture { ScriptMatrixIcActionPhase phase; ScriptMatrixIcAttackEffectFrame effect; int asset, x, y, persona; bool flip; MatrixPersonaPose pose; CaptureBrightness brightness; const char* frame; const char* name; };
        const std::array<IcCapture, 5> captures{{
            {ScriptMatrixIcActionPhase::ic_flash, ScriptMatrixIcAttackEffectFrame::small, 7, 156, 74, -1, false, MatrixPersonaPose::combat, CaptureBrightness::dimmed_14_of_15, "charge_f0698.png", "IC charge pixels match independent GPGX f698"},
            {ScriptMatrixIcActionPhase::projectile, ScriptMatrixIcAttackEffectFrame::small, 7, 166, 72, -1, false, MatrixPersonaPose::combat, CaptureBrightness::full, "projectile_small_f0727.png", "IC projectile small sprite matches independent GPGX f727"},
            {ScriptMatrixIcActionPhase::projectile, ScriptMatrixIcAttackEffectFrame::large, 8, 156, 66, -1, true, MatrixPersonaPose::combat, CaptureBrightness::dimmed_14_of_15, "projectile_large_f0728.png", "IC projectile large flipped sprite matches GPGX f728"},
            {ScriptMatrixIcActionPhase::damage, ScriptMatrixIcAttackEffectFrame::large, 8, 145, 116, -1, true, MatrixPersonaPose::combat, CaptureBrightness::dimmed_14_of_15, "impact_f0757.png", "IC impact sprite matches the damage frame in GPGX f757"},
            {ScriptMatrixIcActionPhase::hit_pose, ScriptMatrixIcAttackEffectFrame::none, 20, 129, 116, 20, false, MatrixPersonaPose::hit_recoil, CaptureBrightness::dimmed_14_of_15, "hit_recoil_f0765.png", "hit recoil persona pixels match independent GPGX frame 765"}}};
        for (const auto& sample : captures) {
            traversal_view.ic_attack_effect_frame = sample.effect;
            traversal_view.ic_attack_effect_x = sample.x;
            traversal_view.ic_attack_effect_y = sample.y;
            traversal_view.ic_attack_effect_flip_x = sample.flip;
            traversal_view.persona_asset_frame = sample.persona;
            traversal_view.persona_pose = sample.pose;
            const auto name = std::string(sample.frame).substr(0, 14);
            const auto rendered = render_ic_phase(sample.phase, name);
            const auto [matches, pixels] = matches_capture(
                rendered, static_cast<std::size_t>(sample.asset), sample.x,
                sample.y, sample.flip, sample.brightness, sample.frame);
            check(matches && (sample.persona < 0 ? pixels > 0U : pixels == 2270U),
                  sample.name, failures);
            if (sample.phase == ScriptMatrixIcActionPhase::projectile &&
                sample.frame == captures[1].frame)
                check(rendered.pixelColor(41, 191) == QColor(48, 208, 232),
                      "persona HUD meter reflects the live condition value", failures);
        }
        traversal_view.persona_dump_phase =
            shadowrun::ghidra_conversion::scripting::
                ScriptMatrixPersonaDumpPhase::static_noise;
        traversal_view.persona_dump_frame = 17;
        const auto dump_static = render_ic_phase(
            shadowrun::ghidra_conversion::scripting::
                ScriptMatrixIcActionPhase::idle, "dump-static-noise");
        std::size_t static_noise_pixels = 0U;
        for (int y = 0; y < 224; ++y) {
            for (int x = 0; x < 320; ++x) {
                if (dump_static.pixelColor(x, y) !=
                    ic_idle.pixelColor(x, y)) {
                    ++static_noise_pixels;
                }
            }
        }
        check(static_noise_pixels > 0U,
              "persona dump presents static noise over the traversal view",
              failures);
        traversal_view.persona_dump_phase =
            shadowrun::ghidra_conversion::scripting::
                ScriptMatrixPersonaDumpPhase::black;
        traversal_view.persona_dump_frame = 0;
        const auto dump_black = render_ic_phase(
            shadowrun::ghidra_conversion::scripting::
                ScriptMatrixIcActionPhase::idle, "dump-black");
        check(dump_black.pixelColor(160, 112) == QColor(0, 0, 0),
              "persona dump holds a fully black traversal frame",
              failures);
    }
#endif
    if (failures != 0) {
        std::cerr << "menu route failures: " << failures << '\n';
        return 1;
    }
    if (longplay_reference_missing) {
        std::cout << "menu route checks passed; longplay reference skipped\n";
        return 77;
    }
    std::cout << "menu route checks passed\n";
    return 0;
}
