
std::optional<StokerMotelPromptId> parse_stoker_dialogue_prompt(
    const std::string_view name) {
    if (name == "arrival") {
        return StokerMotelPromptId::arrival;
    }
    if (name == "manager") {
        return StokerMotelPromptId::manager_greeting;
    }
    if (name == "manager-package") {
        return StokerMotelPromptId::manager_greeting_with_package;
    }
    if (name == "room") {
        return StokerMotelPromptId::room_offer;
    }
    if (name == "debt") {
        return StokerMotelPromptId::debt_question;
    }
    if (name == "leave") {
        return StokerMotelPromptId::leave_notice;
    }
    if (name == "package-question") {
        return StokerMotelPromptId::package_question;
    }
    if (name == "package-handoff") {
        return StokerMotelPromptId::package_handoff;
    }
    if (name == "paid") {
        return StokerMotelPromptId::room_paid;
    }
    if (name == "insufficient") {
        return StokerMotelPromptId::room_insufficient;
    }
    if (name == "jump-house") {
        return StokerMotelPromptId::jump_house_referral;
    }
    if (name == "ambush") {
        return StokerMotelPromptId::street_ambush;
    }
    return std::nullopt;
}

std::optional<std::uint8_t> parse_field_archetype(
    const std::string_view name) {
    if (name == "0" || name == "samurai") {
        return 0U;
    }
    if (name == "1" || name == "decker") {
        return 1U;
    }
    if (name == "2" || name == "gator" || name == "gator_shaman") {
        return 2U;
    }
    return std::nullopt;
}


int count_playfield_lit(const QImage& scene) {
    int lit = 0;
    for (int y = 80; y < 160; ++y) {
        for (int x = 80; x < 240; ++x) {
            const auto pixel = scene.pixelColor(x, y);
            if ((pixel.red() | pixel.green() | pixel.blue()) != 0) {
                ++lit;
            }
        }
    }
    return lit;
}

bool source_shell_pixels_survive(const QImage& scene, const QImage& shell,
                                 const std::initializer_list<QPoint>& points) {
    if (shell.isNull() || scene.size() != shell.size()) {
        return false;
    }
    const auto normalized_shell =
        convert_legacy_expanded_genesis_image_to_gpgx_rgb565(shell);
    for (const auto& point : points) {
        if (!scene.rect().contains(point) ||
            scene.pixel(point) != normalized_shell.pixel(point)) {
            return false;
        }
    }
    return true;
}

bool field_command_shell_survives(const QImage& scene,
                                  const std::filesystem::path& asset_root) {
    const QImage shell(QString::fromStdWString(
        (asset_root / "menu" / "field" / "background.bmp").wstring()));
    return source_shell_pixels_survive(
        scene, shell,
        {QPoint(10, 10), QPoint(100, 0), QPoint(120, 0),
         QPoint(10, 100)});
}

bool field_command_shell_survives(
    const QImage& scene, const std::filesystem::path& asset_root,
    const std::string& background_file) {
    const QImage shell(QString::fromStdWString(
        (asset_root / "menu" / "field" / background_file).wstring()));
    return source_shell_pixels_survive(
        scene, shell,
        {QPoint(10, 10), QPoint(100, 0), QPoint(120, 0),
         QPoint(10, 100)});
}

bool field_inventory_selector_survives(const QImage& scene,
                                       const std::uint8_t primary,
                                       const std::uint8_t secondary) {
    // Emulator e6 8710/8748/8830: the gold ring is 28x20 at
    // (14 + col*40, 118 + row*24), two pixels inside the 32x24 sprite [C].
    constexpr int kItemXOrigin = 14;
    constexpr int kItemYOrigin = 118;
    constexpr int kCellWidth = 40;
    constexpr int kCellHeight = 24;
    constexpr int kOutlineWidth = 28;
    constexpr int kOutlineHeight = 20;
    const QColor gold(238, 206, 0);
    const auto x = kItemXOrigin + static_cast<int>(primary) * kCellWidth;
    const auto y = kItemYOrigin + static_cast<int>(secondary) * kCellHeight;
    if (x < 0 || y < 0 || x + kOutlineWidth > scene.width() ||
        y + kOutlineHeight > scene.height()) {
        return false;
    }

    // Reject a wider rectangle at the upper-left and lower-right.
    if (scene.pixelColor(x - 2, y - 2) == gold ||
        scene.pixelColor(x + kOutlineWidth + 1,
                         y + kOutlineHeight + 1) == gold) {
        return false;
    }
    for (int offset = 0; offset < kOutlineWidth; ++offset) {
        if (scene.pixelColor(x + offset, y) != gold ||
            scene.pixelColor(x + offset, y + kOutlineHeight - 1) != gold) {
            return false;
        }
    }
    for (int offset = 0; offset < kOutlineHeight; ++offset) {
        if (scene.pixelColor(x, y + offset) != gold ||
            scene.pixelColor(x + kOutlineWidth - 1, y + offset) != gold) {
            return false;
        }
    }
    for (int inner_y = y + 1; inner_y < y + kOutlineHeight - 1; ++inner_y) {
        for (int inner_x = x + 1; inner_x < x + kOutlineWidth - 1;
             ++inner_x) {
            if (scene.pixelColor(inner_x, inner_y) == gold) {
                return false;
            }
        }
    }

    // A populated item remains visible inside the focus frame; the 24x16
    // glyph in this QA record has opaque dark ink at more than its outline.
    int item_ink_pixels = 0;
    for (int item_y = y + 2; item_y < y + 18; ++item_y) {
        for (int item_x = x + 2; item_x < x + 26; ++item_x) {
            const auto pixel = scene.pixelColor(item_x, item_y);
            if (pixel.red() < 48 && pixel.green() < 48 && pixel.blue() < 48) {
                ++item_ink_pixels;
            }
        }
    }
    return item_ink_pixels >= 8;
}

bool reset_qa_capture_directory(const std::filesystem::path& output,
                                const std::string_view failure_prefix,
                                const std::string_view clear_failure =
                                    "could not clear captures",
                                const std::string_view create_failure =
                                    "could not create captures",
                                const bool report_create_failure = true,
                                const bool report_clear_failure = true,
                                bool* clear_failed = nullptr) {
    if (clear_failed != nullptr) *clear_failed = true;
    std::error_code output_error;
    std::filesystem::remove_all(output, output_error);
    if (output_error) {
        if (report_clear_failure) {
            std::cerr << failure_prefix << ": " << clear_failure << ": "
                      << output_error.message() << '\n';
        }
        return false;
    }
    if (clear_failed != nullptr) *clear_failed = false;
    std::filesystem::create_directories(output, output_error);
    if (output_error) {
        if (report_create_failure) {
            std::cerr << failure_prefix << ": " << create_failure << ": "
                      << output_error.message() << '\n';
        }
        return false;
    }
    return true;
}

// ROM record 87, the scene-2 Boris frontage (x=1312..1343, y=64..95), faces
// south: start at y=96, let the 65-frame entry fade pass with the pad
// released, then hold ordinary Up until the event-6 dialogue opens.
bool approach_boris_frontage_qa(FieldSceneRuntime& field_scene) {
    field_scene.set_field_entity_world_position_for_dump(0x5300U, 0x0600U);
    field_scene.set_field_camera_world_position_for_dump(0x4900U, 0U);
    field_scene.set_controller_nibble(0U);
    for (int settle = 0; settle < 65; ++settle) field_scene.advance_frame();
    field_scene.set_controller_nibble(0x01U);
    bool opened = false;
    for (int tick = 0; tick < 80 && !opened; ++tick) {
        field_scene.advance_frame();
        opened = field_scene.dialogue_open();
    }
    field_scene.set_controller_nibble(0U);
    return opened;
}

// Resource-scene event 0x1F terminal: from the adjacent cell (map pixels),
// hold ordinary Up until event 31 fires, then let the two-choice Main Menu
// (Cyberspace / Exit) open with the pad released.
bool open_resource_main_menu_qa(FieldSceneRuntime& field_scene,
                                const std::uint16_t x, const std::uint16_t y) {
    field_scene.set_field_entity_world_position_for_dump(
        static_cast<std::uint16_t>(x << 4U),
        static_cast<std::uint16_t>(y << 4U));
    for (int frame = 0; frame < 48 && !field_scene.dialogue_open(); ++frame) {
        field_scene.set_controller_nibble(0x01U);
        field_scene.advance_frame();
        if (field_scene.last_field_movement_transition_for_dump().event_code ==
            FieldCollisionEventCode::event_31) {
            break;
        }
    }
    field_scene.set_controller_nibble(0U);
    for (int frame = 0; frame < 5 && !field_scene.dialogue_open(); ++frame) {
        field_scene.set_controller_port_byte(0U);
        field_scene.advance_frame();
    }
    const auto& menu = field_scene.dialogue_panel();
    return field_scene.dialogue_open() && menu.cursor_selection &&
           menu.text_segment_count != 0U &&
           menu.text_segments[0] == "Main Menu" && menu.option_count == 2U &&
           menu.options[0].source_label == "Cyberspace" &&
           menu.options[1].source_label == "Exit";
}

// Field-barrier QA caster: one-trial typed runner setup (no skill, aux,
// cyberware or items; Force 1), as the 0xAD86 cast tests expect [C].
void seed_barrier_caster_qa(RunnerRecordFields& runner) {
    runner.flags = 0x0300U;
    runner.equipped_inventory_slot = -1;
    runner.delay_meter = runner.behavior_meter = 10U;
    runner.posture = 0U;
    runner.skills[0U] = runner.auxiliary[0U] = 0U;
    runner.magic_force = 1U;
    runner.cyberware_flags = runner.action_profile_modifier_flags = 0U;
    runner.inventory_item_codes.fill(0U);
    runner.inventory_phase_bytes.fill(0U);
}

// Party on the scene's initial field records, leader at the camera, and the
// New Game Joshua record active: the shared entry-QA checkpoint seed.
template <typename SceneInput, typename Record>
void seed_joshua_checkpoint_qa(SaveFieldRestoreState& checkpoint,
                               const SceneInput& scene, const Record& joshua) {
    for (std::size_t slot = 0U; slot < checkpoint.runner_positions.size(); ++slot) {
        const auto& spawn = scene.source_metadata.initial_field_records[slot];
        checkpoint.runner_positions[slot] = RestoredRunnerPosition{spawn.x, spawn.y};
    }
    checkpoint.runner_positions[0U] =
        RestoredRunnerPosition{checkpoint.camera_x, checkpoint.camera_y};
    checkpoint.roster.default_record.bytes = joshua;
    checkpoint.active_runner_slot = 0U;
}

// True when any visible dialogue text segment contains needle.
inline bool qa_panel_text_contains(FieldSceneRuntime& field_scene,
                                   const std::string_view needle) {
    const auto& panel = field_scene.dialogue_panel();
    for (std::size_t index = 0U; index < panel.text_segment_count; ++index) {
        if (panel.text_segments[index].find(needle) != std::string_view::npos) return true;
    }
    return false;
}

bool qa_opaque_layer_matches(
    const QImage& actual, const QImage& expected,
    const QImage* later_overlay) {
    if (actual.size() != expected.size() ||
        actual.size() != QSize(kSceneWidth, kSceneHeight)) {
        return false;
    }
    int compared = 0;
    for (int y = 0; y < actual.height(); ++y) {
        for (int x = 0; x < actual.width(); ++x) {
            if (expected.pixelColor(x, y).alpha() != 255 ||
                (later_overlay != nullptr &&
                 later_overlay->pixelColor(x, y).alpha() != 0)) {
                continue;
            }
            ++compared;
            if (actual.pixelColor(x, y) !=
                expected.pixelColor(x, y)) {
                return false;
            }
        }
    }
    return compared > 0;
}
