// Matrix B-button QA, chained from the scene-26 Matrix entry QA. The port
// option "B button: always cancel" must never eject a jacked-in decker: each
// Matrix screen keeps the ROM's own B branch. Deck grid 0x1822C/0x18630
// (Balanced, open the cell), Pull Plug 0xE387E and node menu 0x548A0 (A/B/C
// confirm), map 0x53704/0x53864 (A/B/C commit), IC combat 0x199D6 (B runs the
// slot in Defense mode), Matrix message 0x54A8E (any edge dismisses).

int matrix_b_qa(FieldSceneRuntime& field_scene,
                const std::filesystem::path& output) {
    using Screen = srx::MenuScreen;
    constexpr std::uint8_t kB = 0x10U, kA = 0x40U, kStart = 0x80U, kUp = 0x01U,
                           kDown = 0x02U, kLeft = 0x04U;
    struct Step {  // buttons end in B; computer feeds the 0x55F44 gate
        const char* name; std::vector<std::uint8_t> buttons; int settle;
        Screen screen; const char* phase; int node; const char* title;
        int computer;  // -1 keeps the current Computer skill
    };
    // System 24 deck grid (empty Attack cell), then Pull Plug answered No.
    const std::vector<Step> jacked_in = {
        {"deck-grid-b", {kB}, 2, Screen::CYBERDECK, "", 22, "", -1},
        {"pull-plug-b-no", {kUp, kLeft, kA, kB}, 2, Screen::CYBERDECK, "", 22,
         "", -1},
    };
    // System 2 node 2 (no live IC), then a hop to the Barrier-IC node 0.
    const std::vector<Step> traversal = {
        {"deck-program-b", {kDown, kB}, 2, Screen::DECK_PROGRAM, "", 2, "", -1},
        {"program-prompt-b", {kB}, 2, Screen::CYBERDECK, "", 2, "", -1},
        {"node-menu-b-fail", {kUp, kStart, kB}, 2, Screen::MATRIX_NODE_ACTION,
         "node", 2, "Matrix Message", 0},
        {"message-b-dismiss", {kB}, 2, Screen::MATRIX_NODE_ACTION, "node", 2,
         "Sub-Processor Unit", 6},
        {"node-menu-b-map", {kB}, 30, Screen::MATRIX_NODE_ACTION, "link_select",
         2, "Leave Node", -1},
        {"map-b-hop", {kB}, 360, Screen::MATRIX_NODE_ACTION, "node", 0, "", -1},
        {"ic-combat-b", {kB}, 60, Screen::MATRIX_NODE_ACTION, "node", 0, "", -1},
    };
    auto& computer = field_scene.active_runner_record().skills[
        static_cast<std::size_t>(RunnerSkillIndex::computer)];
    const auto saved_computer = computer;
    std::filesystem::create_directories(output);
    std::ofstream trace(output / "matrix-b-button.tsv");  // step screen phase node title
    const auto run = [&](const std::vector<Step>& steps) {
        for (const auto& step : steps) {
            if (step.computer >= 0) computer = step.computer;
            for (const auto button : step.buttons) {
                tap_qa_controller_button(field_scene, button);
                // Start replays the 239-VBlank world entry before the menu.
                if (button == kStart) {
                    for (int f = 0; f < 360; ++f) field_scene.advance_frame();
                }
            }
            for (int f = 0; f < step.settle; ++f) field_scene.advance_frame();
            const auto r = field_scene.field_menu_route_snapshot_for_dump();
            const auto at = field_scene.field_menu_route_screen_for_dump();
            const int node = r.top_matrix_node.value_or(-1);
            trace << step.name << '\t' << at << '\t' << r.top_matrix_phase
                  << '\t' << node << '\t' << r.top_title << '\n';
            save_qa_field_capture(field_scene, {}, output, "Matrix B QA",
                                  step.name, std::nullopt, std::nullopt,
                                  "capture failed", std::nullopt, false);
            if (at != static_cast<std::uint16_t>(step.screen) ||
                !r.top_matrix_state_present || node != step.node ||
                (*step.phase && r.top_matrix_phase != step.phase) ||
                (*step.title && r.top_title != step.title)) {
                std::cerr << "Matrix B QA: " << step.name << " left screen="
                          << at << " phase=" << r.top_matrix_phase
                          << " node=" << node << " title=" << r.top_title
                          << '\n';
                return false;
            }
        }
        return true;
    };
    field_scene.set_menu_b_policy("always_cancel");
    bool ok = run(jacked_in);
    // Only an explicit Pull Plug Yes leaves the Matrix.
    tap_qa_controller_buttons(field_scene, {kA, kUp, kA});
    for (int f = 0; f < 120; ++f) field_scene.advance_frame();
    ok = ok && field_scene.field_menu_route_screen_for_dump() == 0U &&
         field_scene.open_matrix_traversal_for_dump(2U, 2U);
    for (int f = 0; f < 21; ++f) field_scene.advance_frame();
    ok = ok && run(traversal);
    computer = saved_computer;
    field_scene.set_menu_b_policy("rom");
    if (ok) std::cout << "matrix_b_button_qa=passed policy=always_cancel\n";
    return ok ? 0 : 3;
}
