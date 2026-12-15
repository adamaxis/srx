bool save_matrix_killer_damage_contact_sheet(
    const std::filesystem::path& output,
    const std::filesystem::path& fixture_directory) {
    constexpr std::array<const char*, 8U> kFrames{{
        "0697", "0727", "0757", "0765", "0781", "1082", "1152", "1153"}};
    QImage sheet(kSceneWidth * 2, kSceneHeight * 8, QImage::Format_RGB32);
    sheet.fill(Qt::black);
    QPainter painter(&sheet);
    for (std::size_t index = 0U; index < kFrames.size(); ++index) {
        const auto frame = kFrames[index];
        const auto read = [](const auto& root, const std::string& name) {
            return QImage(QString::fromStdString((root / name).string()));
        };
        const auto reference = read(fixture_directory,
            std::string("killer-f") + frame + ".png");
        const auto actual = read(output,
            std::string("matrix-killer-f") + frame + ".bmp");
        const auto persona_body_matches = reference.copy(112, 142, 96, 40) == actual.copy(112, 142, 96, 40); const auto damaged_idle_matches = index != 4U || reference.copy(112, 112, 96, 70) == actual.copy(112, 112, 96, 70); const auto foreground_hud_frame_matches = index == 7U ? true : index == 6U ? reference.copy(139, 31, 4, 13) == actual.copy(139, 31, 4, 13) : reference.copy(139, 31, 54, 13) == actual.copy(139, 31, 54, 13); const auto refresh_cap_matches = index == 7U || reference.copy(128, 24, 16, 8) == actual.copy(128, 24, 16, 8);
        if (reference.size() != QSize(kSceneWidth, kSceneHeight) || actual.size() != QSize(kSceneWidth, kSceneHeight) ||
            !persona_body_matches || !damaged_idle_matches || !foreground_hud_frame_matches || !refresh_cap_matches ||
            ((index == 0U && reference.copy(24, 24, 48, 8) != actual.copy(24, 24, 48, 8)) || ((index == 0U || index == 2U || index == 3U || index == 4U) && reference.copy(110, 44, 96, 64) != actual.copy(110, 44, 96, 64)) || ((index == 2U || index == 5U) && reference.copy(145, 116, 30, 24) != actual.copy(145, 116, 30, 24)) || (index == 1U && reference.copy(166, 72, 16, 16) != actual.copy(166, 72, 16, 16)) || (index == 2U && reference.copy(232, 104, 8, 8) != actual.copy(232, 104, 8, 8)) || (index == 5U && reference.copy(216, 16, 40, 8) != actual.copy(216, 16, 40, 8)) || (index >= 2U && reference.copy(50, 186, 4, 28) != actual.copy(50, 186, 4, 28)) || reference.copy(48, 184, 8, 24) != actual.copy(48, 184, 8, 24)) ||
            ((index == 5U || index == 6U || index == 7U) && reference.pixel(41, 16) != actual.pixel(41, 16)) || ((index == 6U || index == 7U) && reference.copy(158, 75, 6, 3) != actual.copy(158, 75, 6, 3)) ||
            (index == 7U && (reference.pixel(160, 70) != actual.pixel(160, 70) || reference.pixel(150, 106) != actual.pixel(150, 106) || reference.copy(80, 200, 24, 8) != actual.copy(80, 200, 24, 8)))) { std::cerr << "Matrix GPGX Test Deck QA: Killer ROM pixel crop mismatch at f" << frame << '\n'; return false; }
        const auto y = static_cast<int>(index) * kSceneHeight; painter.drawImage(QPoint(0, y), reference); painter.drawImage(QPoint(kSceneWidth, y), actual);
    }
    painter.end(); return sheet.save(QString::fromStdString((output / "matrix-killer-damage-rom-port-contact.png").string()));
}

bool prepare_matrix_killer_damage_route(
    FieldSceneRuntime& field_scene, const std::uint8_t pad_start) {
    constexpr std::uint8_t kSystem0 = 0U, kCpuNode = 4U;
    constexpr std::uint8_t kWeakCondition = 10U, kKillerRating = 10U;
    constexpr int kJackInFrames = 21, kTransitionLimit = 700, kRomFramesBeforeFirstPlayerAction = 8; // t_kdmg: IC f384, first input f393.
    if (!field_scene.open_matrix_traversal_for_dump(
            kSystem0, kCpuNode, kWeakCondition, kKillerRating)) {
        std::cerr << "Matrix GPGX Test Deck QA: Killer fixture setup failed after CPU re-entry\n";
        return false;
    }
    field_scene.set_source_random_seed_for_dump(0x5A31U);
    for (int frame = 0; frame < kJackInFrames; ++frame) field_scene.advance_frame();
    if (field_scene.field_menu_route_screen_for_dump() !=
        static_cast<std::uint16_t>(srx::MenuScreen::CYBERDECK)) return false;
    tap_qa_controller_button(field_scene, pad_start);
    auto route = field_scene.field_menu_route_snapshot_for_dump();
    const auto settled = [&route] {
        const auto& view = route.top_matrix_traversal_view;
        return view && view->world_entry_phase == 2 &&
            view->world_entry_sequence_vblanks >= view->world_entry_sequence_duration;
    };
    for (int frame = 0; frame < kTransitionLimit && !settled(); ++frame) {
        field_scene.advance_frame();
        route = field_scene.field_menu_route_snapshot_for_dump();
    }
    if (!settled() || route.top_matrix_node != kCpuNode ||
        !route.top_matrix_traversal_view->ic_visible ||
        route.top_matrix_traversal_view->alert_label != "  No Alert   ") {
        std::cerr << "Matrix GPGX Test Deck QA: Killer CPU entry did not settle with live IC\n";
        return false;
    }
    using ProgramId = scripting::ScriptCyberdeckProgramId;
    constexpr std::array<std::int8_t, 5U> kTestDeckPrograms{{
        static_cast<std::int8_t>(ProgramId::attack), static_cast<std::int8_t>(ProgramId::slow),
        static_cast<std::int8_t>(ProgramId::medic), static_cast<std::int8_t>(ProgramId::deception), -1}};
    if (!route.top_matrix_deck_active_programs_present ||
        route.top_matrix_deck_active_programs != kTestDeckPrograms) {
        std::cerr << "Matrix GPGX Test Deck QA: Killer fixture lost the ROM Test Deck programs\n";
        return false;
    }
    for (int frame = 0; frame < kRomFramesBeforeFirstPlayerAction; ++frame) field_scene.advance_frame(); return true;
}

bool capture_matrix_killer_damage_after_reentry(
    FieldSceneRuntime& field_scene, const std::filesystem::path& output,
    const std::filesystem::path& fixture_directory,
    const std::uint8_t pad_a, const std::uint8_t pad_start) {
    if (!prepare_matrix_killer_damage_route(field_scene, pad_start)) return false;
    shadowrun::ghidra_conversion::set_source_random_trace_enabled(true);
    tap_qa_controller_button(field_scene, pad_a);
    auto route = field_scene.field_menu_route_snapshot_for_dump();
    auto attack_frame = [&route] {
        return route.top_matrix_traversal_view
            ? route.top_matrix_traversal_view->program_attack_frame : -1;
    };
    if (attack_frame() != 1) return false;
    for (int frame = 2; frame <= 63; ++frame) {
        field_scene.advance_frame();
        route = field_scene.field_menu_route_snapshot_for_dump();
        if (frame < 63 && attack_frame() != frame) return false;
    }
    if (!route.top_matrix_traversal_view || attack_frame() != -1 ||
        route.top_matrix_traversal_view->program_attack_beam_step != 1) return false;
    shadowrun::ghidra_conversion::clear_source_random_trace();
    field_scene.set_source_random_seed_for_dump(0x000FU);
    struct Capture {
        int wait, frames;
        const char* name;
        scripting::ScriptMatrixIcActionPhase phase;
        int condition;
        scripting::ScriptMatrixPersonaDumpPhase dump;
        int dump_frame, palette_steps;
        bool hud_visible, reseed;
    };
    constexpr std::array<Capture, 8U> kCaptures{{
        {241, 0, "matrix-killer-f0697.bmp", scripting::ScriptMatrixIcActionPhase::ic_flash, 10, scripting::ScriptMatrixPersonaDumpPhase::none, 0, 0, true, false},
        {0, 30, "matrix-killer-f0727.bmp", scripting::ScriptMatrixIcActionPhase::projectile, 10, scripting::ScriptMatrixPersonaDumpPhase::none, 0, 0, true, false},
        {0, 30, "matrix-killer-f0757.bmp", scripting::ScriptMatrixIcActionPhase::damage, 2, scripting::ScriptMatrixPersonaDumpPhase::none, 0, 0, true, false},
        {0, 8, "matrix-killer-f0765.bmp", scripting::ScriptMatrixIcActionPhase::hit_pose, 2, scripting::ScriptMatrixPersonaDumpPhase::none, 0, 0, true, false},
        {0, 16, "matrix-killer-f0781.bmp", scripting::ScriptMatrixIcActionPhase::idle, 2, scripting::ScriptMatrixPersonaDumpPhase::none, 0, 0, true, false},
        {241, 60, "matrix-killer-f1082.bmp", scripting::ScriptMatrixIcActionPhase::damage, 0, scripting::ScriptMatrixPersonaDumpPhase::static_noise, 0, 0, true, true},
        {0, 70, "matrix-killer-f1152.bmp", scripting::ScriptMatrixIcActionPhase::idle, 0, scripting::ScriptMatrixPersonaDumpPhase::static_hold, 70, 4, true, false},
        {0, 1, "matrix-killer-f1153.bmp", scripting::ScriptMatrixIcActionPhase::idle, 0, scripting::ScriptMatrixPersonaDumpPhase::static_hold, 71, 4, false, false},
    }};
    constexpr std::array<std::uint16_t, 7U> kRomF781NodePulseWindow{{0x0AAAU, 0x0EEEU, 0x0000U, 0x0000U, 0x0222U, 0x0444U, 0x0666U}}; constexpr std::array<std::uint16_t, 7U> kRomF1082NodePulseWindow{{0x0222U, 0x0444U, 0x0666U, 0x0888U, 0x0AAAU, 0x0EEEU, 0x0000U}}; // t_kdmg CRAM line 0, f781/f1082
    for (const auto& capture : kCaptures) {
        for (int frame = 0; frame < capture.wait; ++frame) field_scene.advance_frame();
        if (capture.reseed) field_scene.set_source_random_seed_for_dump(0x000FU);
        for (int frame = 0; frame < capture.frames; ++frame) field_scene.advance_frame();
        route = field_scene.field_menu_route_snapshot_for_dump(); const auto& view = route.top_matrix_traversal_view;
        if (!view || view->ic_action_phase != capture.phase ||
            view->persona_condition != capture.condition ||
            view->persona_dump_phase != capture.dump || view->hud_visible != capture.hud_visible || (capture.name == std::string("matrix-killer-f0781.bmp") && (!view->model_palette_animation_active || view->model_pulse_window != kRomF781NodePulseWindow)) || (capture.name == std::string("matrix-killer-f1082.bmp") && (!view->model_palette_animation_active || view->model_pulse_window != kRomF1082NodePulseWindow)) ||
            view->persona_dump_frame != capture.dump_frame || (capture.dump_frame == 71 && view->persona_dump_palette_steps != 4) ||
            !save_qa_image(output, capture.name, render_qa_field(field_scene))) {
            std::cerr << "Matrix GPGX Test Deck QA: Killer phase mismatch at "
                      << capture.name << " expected_phase="
                      << static_cast<int>(capture.phase) << " actual_phase="
                      << (view ? static_cast<int>(view->ic_action_phase) : -1)
                      << " expected_condition=" << capture.condition
                      << " actual_condition="
                      << (view ? view->persona_condition : -1)
                      << " expected_dump=" << static_cast<int>(capture.dump)
                      << " actual_dump="
                      << (view ? static_cast<int>(view->persona_dump_phase) : -1)
                      << " expected_dump_frame=" << capture.dump_frame
                      << " actual_dump_frame=" << (view ? view->persona_dump_frame : -1)
                      << " expected_hud=" << capture.hud_visible << " actual_hud=" << (view && view->hud_visible)
                      << " attack_frame="
                      << (view ? view->program_attack_frame : -1)
                      << " program="
                      << (view ? view->active_program_label : "")
                      << " program_status="
                      << (view ? view->active_program_status_label : "")
                      << " route_phase=" << route.top_matrix_phase
                      << " route_text=" << route.top_text << " options=";
            for (const auto& label : route.top_option_labels) {
                std::cerr << '[' << label << ']';
            }
            std::cerr << '\n';
            shadowrun::ghidra_conversion::set_source_random_trace_enabled(false);
            return false;
        }
    }
    shadowrun::ghidra_conversion::set_source_random_trace_enabled(false); return save_matrix_killer_damage_contact_sheet(output, fixture_directory);
}
