QImage render_qa_field(FieldSceneRuntime& field_scene,
                       const bool scene_only = false,
                       const QImage::Format format = QImage::Format_RGB32) {
    QImage image(kSceneWidth, kSceneHeight, format);
    image.fill(Qt::black);
    QPainter painter(&image);
    if (scene_only) {
        field_scene.paint_field_scene_for_dump(painter);
    } else {
        field_scene.paint(painter);
    }
    painter.end();
    return image;
}

template <typename Counter, typename Scene, typename Count>
void advance_qa_frames(Scene& scene, const Count count) {
    for (Counter frame = 0; frame < count; ++frame) scene.advance_frame();
}

bool save_qa_image(const std::filesystem::path& output_directory,
                   const std::filesystem::path& relative_path,
                   const QImage& image) {
    return image.save(QString::fromStdWString(
        (output_directory / relative_path).wstring()));
}

// Let the source 0xC24 dialogue page wait elapse before a QA press.
void settle_qa_dialogue_input(FieldSceneRuntime& field_scene) {
    field_scene.set_controller_port_byte(0U);
    if (!field_scene.dialogue_input_locked()) {
        return;
    }
    while (field_scene.dialogue_input_locked()) {
        field_scene.advance_frame();
    }
    // One sampled release, as a player lifts the previous button.
    field_scene.advance_frame();
}

// Lua-timed display-off builds (host.blank holds) drop input and defer their
// sounds; let the emulator-measured black/reveal frames elapse.
void settle_qa_menu_blank(FieldSceneRuntime& field_scene) {
    for (int guard = 0; guard < 64 &&
                        field_scene.menu_display_blank_active_for_dump();
         ++guard) {
        field_scene.advance_frame();
    }
}

void tap_qa_controller_button(FieldSceneRuntime& field_scene,
                              const std::uint8_t port_byte) {
    settle_qa_dialogue_input(field_scene);
    field_scene.set_controller_port_byte(port_byte);
    field_scene.advance_frame();
    field_scene.set_controller_port_byte(0U);
    field_scene.advance_frame();
    settle_qa_menu_blank(field_scene);
}

void tap_qa_controller_buttons(
    FieldSceneRuntime& field_scene,
    const std::initializer_list<std::uint8_t> port_bytes) {
    for (const auto port_byte : port_bytes) {
        tap_qa_controller_button(field_scene, port_byte);
    }
}

struct QaCommandInventorySelection {
    bool active = false;
    std::uint8_t page = 0U;
    std::uint8_t row = 0U;
    std::uint8_t item_code = 0U;
};

QaCommandInventorySelection qa_command_inventory_selection(
    const FieldSceneRuntime& field_scene) {
    if (!field_scene.command_overview_open()) {
        return {};
    }
    const auto& selection = field_scene.command_overview_view().source_state;
    if (selection.primary_page >= 2U || selection.secondary_page >= 4U) {
        return {};
    }
    const auto slot = static_cast<std::size_t>(selection.secondary_page) * 2U +
                      selection.primary_page;
    return {true, selection.primary_page, selection.secondary_page,
            field_scene.active_runner_record().inventory_item_codes[slot]};
}

void settle_qa_command_inventory_item_change(
    FieldSceneRuntime& field_scene,
    const QaCommandInventorySelection& previous) {
    if (!previous.active || !field_scene.command_overview_open()) {
        return;
    }
    const auto current = qa_command_inventory_selection(field_scene);
    if (!current.active ||
        (previous.page == current.page && previous.row == current.row) ||
        previous.item_code == 0U || current.item_code == 0U) {
        return;
    }

    // [C emulator] The source holds the panel for up to eight frames when
    // changing between occupied inventory cells. The tap's release frame
    // already advances Lua's hold once; seven empty frames finish that hold
    // and one more reveals the panel (it completes one frame after the MOVE
    // cue, emulator e6 8748/8789/8828).
    for (std::size_t frame = 0U; frame < 8U; ++frame) {
        field_scene.set_controller_port_byte(0U);
        field_scene.advance_frame();
    }
}

void clear_qa_bitmap_artifacts(const std::filesystem::path& output,
                               std::error_code& error) {
    for (std::filesystem::directory_iterator item(output, error), end;
         !error && item != end; item.increment(error)) {
        if (item->is_regular_file(error) &&
            item->path().extension() == ".bmp") {
            std::filesystem::remove(item->path(), error);
        }
    }
}

struct FieldBuildingTransitionFrameCounts {
    std::uint8_t fade_out = 0U;
    std::uint8_t fade_in = 0U;
};

bool finish_field_building_scene_transition(
    FieldSceneRuntime& field_scene,
    FieldBuildingTransitionFrameCounts* const counts = nullptr) {
    if (counts != nullptr) {
        *counts = FieldBuildingTransitionFrameCounts{};
    }
    const bool transition_started =
        field_scene.building_scene_transition_active_for_dump();
    if (transition_started && counts != nullptr) {
        const auto phase =
            field_scene.building_scene_transition_phase_for_dump();
        const auto elapsed = static_cast<std::uint8_t>(
            field_scene.elevator_scene_transition_palette_step_for_dump() * 2U +
            field_scene.elevator_scene_transition_vblanks_for_dump());
        if (phase == FieldSceneTransitionPhase::fading_to_black) {
            counts->fade_out = elapsed;
        } else if (phase == FieldSceneTransitionPhase::fading_from_black) {
            counts->fade_out =
                shadowrun::ghidra_conversion::kRomBuildingTransitionVBlanks;
            counts->fade_in = elapsed;
        }
    }
    constexpr auto kMaximumTransitionFrames =
        2U * shadowrun::ghidra_conversion::kRomBuildingTransitionVBlanks;
    for (std::uint8_t frame = 0U;
         frame < kMaximumTransitionFrames &&
         field_scene.building_scene_transition_active_for_dump();
         ++frame) {
        const auto phase =
            field_scene.building_scene_transition_phase_for_dump();
        field_scene.set_controller_port_byte(0U);
        field_scene.advance_frame();
        if (counts != nullptr) {
            if (phase == FieldSceneTransitionPhase::fading_to_black) {
                ++counts->fade_out;
            } else if (phase == FieldSceneTransitionPhase::fading_from_black) {
                ++counts->fade_in;
            }
        }
    }
    const bool completed =
        !field_scene.building_scene_transition_active_for_dump() &&
        field_scene.building_scene_transition_phase_for_dump() ==
            FieldSceneTransitionPhase::idle;
    return completed &&
           (!transition_started || counts == nullptr ||
            (counts->fade_out ==
                 shadowrun::ghidra_conversion::kRomBuildingTransitionVBlanks &&
             counts->fade_in ==
                 shadowrun::ghidra_conversion::kRomBuildingTransitionVBlanks));
}

bool finish_field_modal_return_transition(FieldSceneRuntime& field_scene) {
    if (!finish_field_building_scene_transition(field_scene)) {
        return false;
    }
    auto remaining =
        field_scene.field_modal_return_transition_frames_for_dump();
    // Route descriptors may request more than the common 60-frame return.
    // Keep the loop bounded by the descriptor's one-byte duration field.
    std::uint16_t advanced = 0U;
    while (remaining != 0U &&
           advanced < std::numeric_limits<std::uint8_t>::max()) {
        field_scene.set_controller_port_byte(0U);
        field_scene.advance_frame();
        ++advanced;
        remaining =
            field_scene.field_modal_return_transition_frames_for_dump();
    }
    return remaining == 0U &&
           field_scene.field_palette_fade_steps_for_dump() == 0U;
}

bool controller_event_contains_a(const std::uint16_t events) noexcept {
    // The converted scene tests normally observe A's rising edge in the
    // high byte. Some modal return paths expose the held low-byte sample
    // instead; their closed-panel state is checked separately by each route.
    return (events & 0x4000U) != 0U || (events & 0x0040U) != 0U;
}

bool image_has_green_ink(const QImage& image, const int x, const int y,
                         const int width, const int height) {
    const auto right = std::min(image.width(), x + width);
    const auto bottom = std::min(image.height(), y + height);
    for (auto row = std::max(0, y); row < bottom; ++row) {
        for (auto column = std::max(0, x); column < right; ++column) {
            const auto pixel = image.pixelColor(column, row);
            if (pixel.green() > pixel.red() + 24 &&
                pixel.green() > pixel.blue() + 24) {
                return true;
            }
        }
    }
    return false;
}

bool image_region_has_dominant_green_ink(const QImage& image,
                                         const QRect& region) {
    const auto clipped = region.intersected(image.rect());
    for (int y = clipped.top(); y <= clipped.bottom(); ++y) {
        for (int x = clipped.left(); x <= clipped.right(); ++x) {
            const auto pixel = image.pixelColor(x, y);
            if (pixel.green() > 40 &&
                pixel.green() > pixel.red() * 2 &&
                pixel.green() > pixel.blue() * 2) {
                return true;
            }
        }
    }
    return false;
}

bool image_region_matches_rgb32_asset(const QImage& scene,
                                     const QImage& asset,
                                     const int origin_x,
                                     const int origin_y) {
    if (asset.isNull() || origin_x < 0 || origin_y < 0 ||
        origin_x + asset.width() > scene.width() ||
        origin_y + asset.height() > scene.height()) {
        return false;
    }
    const auto normalized =
        convert_legacy_expanded_genesis_image_to_gpgx_rgb565(asset);
    return scene.copy(origin_x, origin_y, normalized.width(),
                      normalized.height()) ==
           normalized.convertToFormat(QImage::Format_RGB32);
}

bool image_cell_matches_black_transparent_pattern(
    const QImage& scene, const QImage& pattern,
    const QImage& backing, const int origin_x, const int origin_y) {
    if (pattern.isNull() || backing.size() != pattern.size() ||
        origin_x < 0 || origin_y < 0 ||
        origin_x + pattern.width() > scene.width() ||
        origin_y + pattern.height() > scene.height()) {
        return false;
    }
    const auto normalized_pattern =
        convert_legacy_expanded_genesis_image_to_gpgx_rgb565(pattern);
    const auto normalized_backing =
        convert_legacy_expanded_genesis_image_to_gpgx_rgb565(backing);
    for (int y = 0; y < pattern.height(); ++y) {
        for (int x = 0; x < pattern.width(); ++x) {
            const auto pattern_pixel = normalized_pattern.pixelColor(x, y);
            const auto expected = pattern_pixel.red() == 0 &&
                                          pattern_pixel.green() == 0 &&
                                          pattern_pixel.blue() == 0
                                      ? normalized_backing.pixelColor(x, y)
                                      : pattern_pixel;
            if (scene.pixelColor(origin_x + x, origin_y + y) != expected) {
                return false;
            }
        }
    }
    return true;
}

bool image_region_differs(const QImage& first, const QImage& second,
                          const int x, const int y, const int width,
                          const int height) {
    if (first.size() != second.size()) {
        return true;
    }
    const auto right = std::min(first.width(), x + width);
    const auto bottom = std::min(first.height(), y + height);
    for (auto row = std::max(0, y); row < bottom; ++row) {
        for (auto column = std::max(0, x); column < right; ++column) {
            if (first.pixel(column, row) != second.pixel(column, row)) {
                return true;
            }
        }
    }
    return false;
}

bool image_region_has_color(const QImage& image, const int x, const int y,
                            const int width, const int height,
                            const QColor& expected) {
    const auto right = std::min(image.width(), x + width);
    const auto bottom = std::min(image.height(), y + height);
    for (auto row = std::max(0, y); row < bottom; ++row) {
        for (auto column = std::max(0, x); column < right; ++column) {
            if (image.pixelColor(column, row) == expected) {
                return true;
            }
        }
    }
    return false;
}

bool field_shop_selector_survives(const QImage& scene, const int x) {
    constexpr int kY = 168;
    constexpr int kWidth = 24;
    constexpr int kHeight = 16;
    const QColor selector(196, 190, 39);
    if (scene.width() != kSceneWidth || scene.height() != kSceneHeight ||
        x < 0 || x + 32 > scene.width() || kY + 24 > scene.height()) {
        return false;
    }
    for (int dx = 0; dx < kWidth; ++dx) {
        if (scene.pixelColor(x + dx, kY) != selector ||
            scene.pixelColor(x + dx, kY + kHeight - 1) != selector) {
            return false;
        }
    }
    for (int dy = 0; dy < kHeight; ++dy) {
        if (scene.pixelColor(x, kY + dy) != selector ||
            scene.pixelColor(x + kWidth - 1, kY + dy) != selector) {
            return false;
        }
    }
    int item_ink = 0;
    for (int dy = 0; dy < 24; ++dy) {
        for (int dx = 0; dx < 32; ++dx) {
            const auto is_border =
                dx < kWidth && dy < kHeight &&
                (dx == 0 || dx == kWidth - 1 || dy == 0 ||
                 dy == kHeight - 1);
            const auto pixel = scene.pixelColor(x + dx, kY + dy);
            if (pixel == selector && !is_border) {
                return false;
            }
            if (dx >= 2 && dx < kWidth - 2 && dy >= 2 &&
                dy < kHeight - 2 && pixel.red() < 48 &&
                pixel.green() < 48 && pixel.blue() < 48) {
                ++item_ink;
            }
        }
    }
    return item_ink >= 8;
}

std::filesystem::path find_asset_root(
    const int argc, char** argv,
    const std::filesystem::path& executable_directory) {
    for (int index = 1; index + 1 < argc; ++index) {
        if (std::string_view(argv[index]) == "--assets") {
            return std::filesystem::path(argv[index + 1]);
        }
    }

    std::vector<std::filesystem::path> candidates{
        "assets", "../assets", "../../assets"};
    for (auto directory = executable_directory; !directory.empty();) {
        candidates.push_back(directory / "assets");
        const auto parent = directory.parent_path();
        if (parent == directory) {
            break;
        }
        directory = parent;
    }
    for (const auto& candidate : candidates) {
        if (std::filesystem::is_regular_file(candidate / "resources.tsv")) {
            return candidate;
        }
    }
    return {};
}
