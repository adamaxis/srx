bool field_hud_chrome_survives(const QImage& scene,
                               const std::filesystem::path& asset_root) {
    const QImage shell(QString::fromStdWString(
        (asset_root / "field" / "hud" / "background.bmp").wstring()));
    return source_shell_pixels_survive(
        scene, shell,
        {QPoint(272, 0), QPoint(300, 0), QPoint(319, 0),
         QPoint(319, 32), QPoint(319, 80), QPoint(319, 160),
         QPoint(272, 223), QPoint(300, 223), QPoint(319, 223)});
}
bool vid_phone_underline_matches_rom(const QImage& image) {
    const auto ink = genesis_cram_word_to_color(0x02C2U);
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 96; ++x) {
            const bool expected = ((y == 2 || y == 4) && x > 0) ||
                (y == 3 && (x & 1) != 0) || (y == 5 && x >= 2 && (x & 1) == 0);
            if (image.pixelColor(80 + x, 56 + y) !=
                (expected ? ink : QColor(0, 0, 0))) return false;
        }
    }
    return true;
}
bool save_qa_field_capture(
    FieldSceneRuntime& field_scene,
    const std::filesystem::path& asset_root,
    const std::filesystem::path& output,
    const std::string_view failure_prefix,
    const std::string_view name,
    const std::optional<bool> expect_field_hud,
    const std::optional<std::size_t> minimum_playfield_lit = std::nullopt,
    const std::string_view failure_reason =
        "full-frame capture failed for",
    const std::optional<bool> expect_dialogue_open = std::nullopt,
    const bool report_failure = true,
    const bool scene_only = false) {
    const auto image = render_qa_field(field_scene, scene_only);
    if (image.size() != QSize(kSceneWidth, kSceneHeight) ||
        (expect_dialogue_open.has_value() &&
         field_scene.dialogue_open() != *expect_dialogue_open) ||
        (expect_field_hud.has_value() &&
         field_hud_chrome_survives(image, asset_root) !=
             *expect_field_hud) ||
        (minimum_playfield_lit.has_value() &&
         expect_field_hud == std::optional<bool>{true} &&
         count_playfield_lit(image) < *minimum_playfield_lit) ||
        !image.save(QString::fromStdWString(
            (output / (std::string(name) + ".bmp")).wstring()))) {
        if (report_failure) {
            std::cerr << failure_prefix << ": " << failure_reason << " "
                      << name << '\n';
        }
        return false;
    }
    return true;
}
auto qa_field_capture_saver(
    FieldSceneRuntime& field_scene,
    const std::filesystem::path& asset_root,
    const std::filesystem::path& output,
    const std::string_view failure_prefix,
    const std::optional<std::size_t> minimum_playfield_lit = std::nullopt,
    const std::string_view failure_reason = "full-frame capture failed for",
    const std::optional<bool> expect_dialogue_open = std::nullopt,
    const bool report_failure = true) {
    return [&field_scene, asset_root, output, failure_prefix,
            minimum_playfield_lit, failure_reason, expect_dialogue_open,
            report_failure](
               const std::string_view name,
               const std::optional<bool> expect_field_hud = std::nullopt) {
        return save_qa_field_capture(
            field_scene, asset_root, output, failure_prefix, name,
            expect_field_hud, minimum_playfield_lit, failure_reason,
            expect_dialogue_open, report_failure);
    };
}
bool qa_field_dialogue_contains(
    FieldSceneRuntime& field_scene, const std::string_view needle) {
    const auto& panel = field_scene.dialogue_panel();
    for (std::size_t index = 0U; index < panel.text_segment_count; ++index) {
        if (panel.text_segments[index].find(needle) != std::string_view::npos) {
            return true;
        }
    }
    return false;
}
auto qa_field_dialogue_matcher(FieldSceneRuntime& field_scene) {
    return [&field_scene](const std::string_view needle) {
        return qa_field_dialogue_contains(field_scene, needle);
    };
}
template <typename SceneReference>
void settle_qa_field_dialogue(
    FieldSceneRuntime& field_scene, const SceneReference source_scene,
    const std::uint32_t frame_limit) {
    for (std::uint8_t settle = 0U;
         settle < frame_limit && !field_scene.dialogue_open() &&
         field_scene.field_scene_reference_for_dump() == source_scene;
         ++settle) {
        field_scene.advance_frame();
    }
}
std::uint16_t walk_qa_field_to_entry_transition(
    FieldSceneRuntime& field_scene,
    const std::uint16_t source_scene,
    const bool stop_on_interaction_transition = true,
    const std::uint16_t movement_limit = 80U,
    const bool only_stop_on_dialogue = false) {
    std::uint16_t movement_ticks = 0U;
    for (; movement_ticks < movement_limit; ++movement_ticks) {
        field_scene.set_controller_nibble(0x01U);
        field_scene.advance_frame();
        const bool reached_target = only_stop_on_dialogue
            ? field_scene.dialogue_open()
            : ((stop_on_interaction_transition &&
                field_scene.field_interaction_transition_active_for_dump()) ||
               field_scene.field_transition_pending_for_dump() ||
               field_scene.dialogue_open() ||
               field_scene.field_scene_reference_for_dump() != source_scene);
        if (reached_target) {
            ++movement_ticks;
            break;
        }
    }
    field_scene.set_controller_nibble(0U);
    return movement_ticks;
}
std::array<int, 4> target_marker_corner_pixel_matches(
    const QImage& scene, const QImage& tile,
    const FieldTargetMarkerDebugState& marker) {
    struct Corner {
        int x;
        int y;
        bool flip_x;
        bool flip_y;
    };
    constexpr std::array<Corner, 4> kCorners{{
        {-14, -16, false, true}, {8, -16, true, true},
        {-14, 12, false, false}, {8, 12, true, false},
    }};
    constexpr int kGenesisSpriteOrigin = 0x80;
    std::array<int, 4> matches{};
    const auto normalized_tile =
        convert_legacy_expanded_genesis_image_to_gpgx_rgb565(tile);
    if (normalized_tile.size() != QSize(8, 8) ||
        !normalized_tile.hasAlphaChannel()) {
        return matches;
    }
    const int anchor_x =
        static_cast<int>(marker.projected_x) - kGenesisSpriteOrigin;
    const int anchor_y =
        static_cast<int>(marker.projected_y) - kGenesisSpriteOrigin -
                         (marker.entity_kind == 0x0FU ? 0x20 : 0x0C);
    for (std::size_t corner_index = 0U;
         corner_index < kCorners.size(); ++corner_index) {
        const auto& corner = kCorners[corner_index];
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 8; ++x) {
                const auto source = normalized_tile.pixelColor(
                    corner.flip_x ? 7 - x : x,
                    corner.flip_y ? 7 - y : y);
                if (source.alpha() == 0) {
                    continue;
                }
                const int destination_x = anchor_x + corner.x + x;
                const int destination_y = anchor_y + corner.y + y;
                if (destination_x < 0 || destination_y < 0 ||
                    destination_x >= scene.width() ||
                    destination_y >= scene.height()) {
                    continue;
                }
                const auto actual =
                    scene.pixelColor(destination_x, destination_y);
                if (actual.red() == source.red() &&
                    actual.green() == source.green() &&
                    actual.blue() == source.blue()) {
                    ++matches[corner_index];
                }
            }
        }
    }
    return matches;
}
bool dialogue_more_delimiters_are_mirrored(const QImage& scene) {
    if (scene.size() != QSize(kSceneWidth, kSceneHeight)) {
        return false;
    }
    // The source label is "          < MORE >" at (48,159). ROM character
    // table word 0xC135C reuses the '<' tile with HFlip for the final '>'.
    constexpr int kLeftDelimiterX = 128;
    constexpr int kRightDelimiterX = 184;
    constexpr int kDelimiterY = 159;
    auto has_ink = false;
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            const auto left = scene.pixelColor(
                kLeftDelimiterX + x, kDelimiterY + y);
            const auto right = scene.pixelColor(
                kRightDelimiterX + (7 - x), kDelimiterY + y);
            has_ink = has_ink || left != QColor(Qt::black);
            if (left != right) {
                return false;
            }
        }
    }
    return has_ink;
}
bool field_hud_face_family_survives(const QImage& scene,
                                    const std::filesystem::path& asset_root,
                                    const std::size_t archetype_index) {
    // This family-presence check has no live record argument, so any of the
    // three +0x2C palette assets may be the source-selected face. Record-level
    // selection is asserted by field_hud_conversion_test and field-hud QA.
    for (std::size_t palette = 0;
         palette < kFieldHudPortraitPaletteVariantCount; ++palette) {
        const QImage face = convert_legacy_expanded_genesis_image_to_gpgx_rgb565(
            QImage(QString::fromStdWString(
                (asset_root / "field" / "hud" / "party" /
                 ("face-" + std::to_string(archetype_index) + "-palette-" +
                  std::to_string(palette) + ".bmp")).wstring())));
        if (face.isNull() || face.size() != QSize(32, 32)) {
            continue;
        }
        bool matches = true;
        int opaque = 0;
        for (int y = 0; y < 32 && matches; ++y) {
            for (int x = 0; x < 32; ++x) {
                const auto source = face.pixelColor(x, y);
                if (source.alpha() == 0) {
                    continue;
                }
                ++opaque;
                if (scene.pixelColor(280 + x, 24 + y) != source) {
                    matches = false;
                    break;
                }
            }
        }
        if (matches && opaque > 64) {
            return true;
        }
    }
    return false;
}
bool field_hud_party_slot_asset_survives(
    const QImage& scene, const std::filesystem::path& asset_root,
    const std::string& relative_path, const int x, const int y,
    const QSize expected_size) {
    const QImage asset = convert_legacy_expanded_genesis_image_to_gpgx_rgb565(
        QImage(QString::fromStdWString(
            (asset_root / std::filesystem::path(relative_path)).wstring())));
    if (asset.isNull() || asset.size() != expected_size) {
        return false;
    }
    std::size_t opaque = 0U;
    for (int row = 0; row < asset.height(); ++row) {
        for (int column = 0; column < asset.width(); ++column) {
            const auto source = asset.pixelColor(column, row);
            if (source.alpha() == 0) {
                continue;
            }
            ++opaque;
            if (scene.pixelColor(x + column, y + row) != source) {
                return false;
            }
        }
    }
    return opaque > 8U;
}
bool field_hud_meter_assets_survive(const QImage& scene,
                                    const std::filesystem::path& asset_root,
                                    const std::uint8_t delay_meter,
                                    const std::uint8_t behavior_meter,
                                    const bool primary_runner) {
    const auto delay_index = std::min<std::uint8_t>(delay_meter, 10U);
    const auto behavior_index = std::min<std::uint8_t>(behavior_meter, 10U);
    const auto delay = convert_legacy_expanded_genesis_image_to_gpgx_rgb565(
        QImage(QString::fromStdWString(
        (asset_root / "field" / "hud" /
         ("delay-meter-" + std::to_string(delay_index) + ".bmp"))
            .wstring())));
    const auto behavior = convert_legacy_expanded_genesis_image_to_gpgx_rgb565(
        QImage(QString::fromStdWString(
        (asset_root / "field" / "hud" /
         ((primary_runner ? "behavior-meter-primary-"
                          : "behavior-meter-companion-") +
          std::to_string(behavior_index) + ".bmp"))
            .wstring())));
    if (delay.size() != QSize(8, 32) || behavior.size() != QSize(32, 8) ||
        scene.width() < 312 || scene.height() < 64) {
        return false;
    }
    const auto matches_at = [&scene](const QImage& asset, const int x,
                                     const int y) {
        std::size_t checked = 0U;
        for (int row = 0; row < asset.height(); ++row) {
            for (int column = 0; column < asset.width(); ++column) {
                const auto pixel = asset.pixelColor(column, row);
                if (pixel.alpha() == 0) {
                    continue;
                }
                if (scene.pixelColor(x + column, y + row) != pixel) {
                    return false;
                }
                ++checked;
            }
        }
        return checked > 0U;
    };
    return matches_at(delay, 272, 24) && matches_at(behavior, 280, 56);
}
bool save_matrix_attack_contact_sheet(
    const std::filesystem::path& output,
    const std::filesystem::path& fixture_directory) {
    constexpr std::array<const char*, 6U> kCaptures{{"attack_start.png", "matrix-attack-f001.bmp", "attack_pose_plus17.png", "matrix-attack-f018.bmp", "attack_result_plus63.png", "matrix-attack-f064.bmp"}};
    QImage contact(kSceneWidth * 2, kSceneHeight * 3, QImage::Format_RGB32); contact.fill(Qt::black); QPainter painter(&contact);
    for (std::size_t index = 0U; index < kCaptures.size(); ++index) {
        const auto& root = index % 2U == 0U ? fixture_directory : output; const QImage image(QString::fromStdString((root / kCaptures[index]).string()));
        if (image.size() != QSize(kSceneWidth, kSceneHeight)) return false;
        painter.drawImage(QPoint(static_cast<int>(index % 2U) * kSceneWidth, static_cast<int>(index / 2U) * kSceneHeight), image);
    }
    painter.end(); return contact.save(QString::fromStdString((output / "matrix-attack-rom-port-contact.png").string()));
}

bool capture_matrix_attack_timeline(FieldSceneRuntime& field_scene, const std::filesystem::path& output, const std::filesystem::path& fixture_directory, const std::uint8_t pad_confirm, const std::uint8_t pad_commit, const std::uint8_t pad_start) {
    constexpr int kFirstFrame = 1, kPoseFrame = 17, kResultFrame = 63, kRefreshStageFrame = 202, kRefreshReadyFrame = 203, kAttackBeamReturnStep = 1, kEntryFlashFrames = 7, kMaximumFollowupAttacks = 8, kRefreshWaitFrames = 140, kCrashAssetMode = 9, kCrashAssetFrames = 36, kCrashFrameTicks = 6, kNodeTransitionFrames = 700, kSanNode = 0, kCpuNode = 4; constexpr std::uint16_t kNodeActionSeed = 0x1234U; constexpr std::size_t kComputerSkill = static_cast<std::size_t>(RunnerSkillIndex::computer); constexpr std::uint8_t kNavigationComputerSkill = 10U; field_scene.set_source_random_seed_for_dump(0x5A31U);
    for (int frame = 0; frame < kEntryFlashFrames; ++frame) field_scene.advance_frame(); tap_qa_controller_button(field_scene, pad_confirm);
    auto route = field_scene.field_menu_route_snapshot_for_dump(); const auto attack_frame = [&]() { route = field_scene.field_menu_route_snapshot_for_dump(); return route.top_matrix_traversal_view ? route.top_matrix_traversal_view->program_attack_frame : -1; };
    const auto wait_for_node_menu = [&](const int node) { bool entry_seen = false; for (int frame = 0; frame < kNodeTransitionFrames; ++frame) { route = field_scene.field_menu_route_snapshot_for_dump(); if (route.top_matrix_node == node && route.top_matrix_phase == "node") { entry_seen = entry_seen || route.top_matrix_traversal_view.has_value(); if (entry_seen && !route.top_matrix_traversal_view) return true; } field_scene.advance_frame(); } route = field_scene.field_menu_route_snapshot_for_dump(); return entry_seen && route.top_matrix_node == node && route.top_matrix_phase == "node" && !route.top_matrix_traversal_view; };
    const auto wait_for_live_node = [&](const int node) { for (int frame = 0; frame < kNodeTransitionFrames; ++frame) { route = field_scene.field_menu_route_snapshot_for_dump(); const auto& view = route.top_matrix_traversal_view; if (route.top_matrix_node == node && route.top_matrix_phase == "node" && view && view->ic_visible && view->world_entry_phase == 2 && view->world_entry_sequence_vblanks >= view->world_entry_sequence_duration) return true; field_scene.advance_frame(); } return false; };
    const auto save = [&](const char* name) { return save_qa_image(output, name, render_qa_field(field_scene)); }; const auto run_attack = [&](const bool capture) {
        if (attack_frame() != kFirstFrame || !route.top_matrix_traversal_view || route.top_matrix_traversal_view->active_program_status_label != "Attacking... ") { std::cerr << "Matrix GPGX Test Deck QA: " << (capture ? "Attack did not start at +1" : "second Attack did not start after refresh +203") << '\n'; return false; }
        if (capture && !save("matrix-attack-f001.bmp")) return false; for (int frame = 2; frame <= kResultFrame; ++frame) {
            field_scene.advance_frame(); const int observed = attack_frame(); if ((frame < kResultFrame && observed != frame) || (frame == kResultFrame && (observed != -1 || !route.top_matrix_traversal_view || route.top_matrix_traversal_view->program_attack_beam_step != kAttackBeamReturnStep || route.top_matrix_traversal_view->active_program_status_label != "   HIT!!!    "))) { std::cerr << "Matrix GPGX Test Deck QA: " << (capture ? "Attack timeline differs at +" : "second Attack timeline differs at +") << frame << '\n'; return false; }
            if (capture && ((frame == kPoseFrame && !save("matrix-attack-f018.bmp")) || (frame == kResultFrame && !save("matrix-attack-f064.bmp")))) return false;
        } return true; };
    if (!run_attack(true)) return false; for (int frame = kResultFrame + 1; frame <= kRefreshReadyFrame; ++frame) {
        field_scene.advance_frame(); const int observed = attack_frame(); if ((frame == kRefreshStageFrame || frame == kRefreshReadyFrame) && (observed != -1 || !route.top_matrix_traversal_view || route.top_matrix_traversal_view->program_refresh_stage != 12 || !save(frame == kRefreshStageFrame ? "matrix-refresh-f202.bmp" : "matrix-refresh-f203.bmp"))) { std::cerr << "Matrix GPGX Test Deck QA: " << (frame == kRefreshStageFrame ? "refresh stage differs at +" : "refresh readiness boundary differs at +") << frame << '\n'; return false; }
    } tap_qa_controller_button(field_scene, pad_confirm);
    bool crash_seen = false; int crash_asset_frames = 0; if (!run_attack(false)) return false;
    for (int attempt = 0; attempt <= kMaximumFollowupAttacks; ++attempt) {
        for (int frame = 0; frame < kRefreshWaitFrames; ++frame) {
            field_scene.advance_frame(); (void)attack_frame();
            const auto* view = route.top_matrix_traversal_view ? &*route.top_matrix_traversal_view : nullptr;
            if (!crash_seen && view && view->ic_asset_mode == kCrashAssetMode) { crash_seen = true; crash_asset_frames = 1; if (!view->ic_visible || view->ic_asset_frame != 0 || !save("matrix-crash-ic-f010.bmp")) { std::cerr << "Matrix GPGX Test Deck QA: crash effect did not start at f+10\n"; return false; } } else if (crash_seen && crash_asset_frames < kCrashAssetFrames) { ++crash_asset_frames; if (!view || !view->ic_visible || view->ic_asset_mode != kCrashAssetMode || view->ic_asset_frame != (crash_asset_frames - 1) / kCrashFrameTicks) { std::cerr << "Matrix GPGX Test Deck QA: crash sprite cadence differs at f+" << 9 + crash_asset_frames << '\n'; return false; } if (crash_asset_frames == kCrashAssetFrames && !save("matrix-crash-ic-f045.bmp")) return false; } else if (crash_seen && crash_asset_frames == kCrashAssetFrames) { ++crash_asset_frames; if (!view || view->ic_visible || view->ic_asset_mode == kCrashAssetMode || !save("matrix-crash-ic-f046.bmp")) { std::cerr << "Matrix GPGX Test Deck QA: crash sprite remained after f+45\n"; return false; } }
        }
        if (!route.top_matrix_traversal_view || !route.top_matrix_traversal_view->ic_visible) break;
        if (attempt == kMaximumFollowupAttacks || route.top_matrix_traversal_view->program_refresh_stage != 12) { std::cerr << "Matrix GPGX Test Deck QA: Attack did not crash CPU IC after refresh: attempt=" << attempt << " refresh=" << static_cast<int>(route.top_matrix_traversal_view->program_refresh_stage) << " action=" << static_cast<int>(route.top_matrix_traversal_view->ic_action_phase) << " status=" << route.top_matrix_traversal_view->active_program_status_label << '\n'; return false; }
        tap_qa_controller_button(field_scene, pad_confirm); if (!run_attack(false)) return false;
    }
    for (int frame = 0; frame < 300 && route.top_matrix_traversal_view; ++frame) { field_scene.advance_frame(); (void)attack_frame(); }
    if (!crash_seen || crash_asset_frames != kCrashAssetFrames + 1 || route.top_matrix_traversal_view || !route.top_matrix_node_status) { std::cerr << "Matrix GPGX Test Deck QA: CPU crash did not finish its 46-frame exit transition\n"; return false; }
    field_scene.active_runner_record().skills[kComputerSkill] = kNavigationComputerSkill; field_scene.set_source_random_seed_for_dump(kNodeActionSeed); tap_qa_controller_button(field_scene, pad_confirm); route = field_scene.field_menu_route_snapshot_for_dump();
    if (route.top_matrix_phase != "goto" || route.top_matrix_pending_action != "go_to_node") { std::cerr << "Matrix GPGX Test Deck QA: crashed CPU did not select Go To Node: phase=" << route.top_matrix_phase << " text=" << route.top_text << '\n'; return false; }
    tap_qa_controller_button(field_scene, pad_commit); if (!wait_for_node_menu(kSanNode) || route.top_matrix_previous_node != kCpuNode || !save("matrix-crash-return-san.bmp")) { std::cerr << "Matrix GPGX Test Deck QA: Go To Node did not return to SAN\n"; return false; }
    tap_qa_controller_button(field_scene, pad_confirm); route = field_scene.field_menu_route_snapshot_for_dump(); if (route.top_matrix_phase != "link_select" || route.top_matrix_pending_action != "enter_system") { std::cerr << "Matrix GPGX Test Deck QA: SAN did not select Enter System\n"; return false; }
    tap_qa_controller_button(field_scene, pad_commit); if (!wait_for_live_node(kCpuNode) || route.top_matrix_previous_node != kSanNode || !route.top_matrix_traversal_view || route.top_matrix_traversal_view->ic_action_phase != scripting::ScriptMatrixIcActionPhase::idle || !route.top_matrix_node_status || !route.top_option_labels.empty() || !save("matrix-cpu-reentry-live-ic.bmp")) { std::cerr << "Matrix GPGX Test Deck QA: re-entered CPU did not settle with a fresh visible ICE combat view\n"; return false; }
    return save_matrix_attack_contact_sheet(output, fixture_directory) &&
        capture_matrix_killer_damage_after_reentry(field_scene, output,
            fixture_directory, pad_confirm, pad_start);
}
