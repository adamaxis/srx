    // ROM 0x07DA runs the 0x131C archetype fade before 0x59C5E. QA drivers
    // that jump straight to the opening pump those source frames here so
    // their opening-relative frame anchors stay unchanged.
    void qa_finish_archetype_exit_fade() {
        while (state_.phase ==
               StartupIntegrationPhase::joshua_archetype_exit_fade) {
            advance_startup_archetype_exit_fade_frame(state_,
                                                      startup_callbacks_);
            if (opening_tail_rotor_source_clock_override_.has_value()) {
                ++*opening_tail_rotor_source_clock_override_;
            }
        }
    }

    bool qa_finish_command_overview_field_return() {
        // ROM 0xB62 -> 0x10D30 returns through 0x2BD2/0x131C; keep this
        // re-entry QA behind the emulator's P+112 field-live frame.
        for (std::uint16_t frame = 0U; frame < 113U; ++frame) {
            const auto route =
                field_scene_runtime_.field_menu_route_snapshot_for_dump();
            if (!route.field_return_transition_active) {
                return route.field_return_transition_phase ==
                       scripting::ScriptFieldReturnTransitionPhase::complete;
            }
            field_scene_runtime_.set_controller_port_byte(0U);
            field_scene_runtime_.advance_frame();
        }
        return !field_scene_runtime_.field_menu_route_snapshot_for_dump()
                    .field_return_transition_active;
    }

    bool startup_shell_survives(const QImage& scene) const {
        const auto shell = draw_asset_cache_.find("menu.startup.background");
        if (shell == draw_asset_cache_.end()) {
            return false;
        }
        return source_shell_pixels_survive(
            scene, shell->second,
            {QPoint(30, 30), QPoint(45, 20), QPoint(250, 20),
             QPoint(36, 100), QPoint(282, 100), QPoint(30, 190),
             QPoint(250, 190)});
    }

    bool startup_shell_only(const QImage& scene) const {
        if (draw_asset_cache_.find("menu.startup.background") ==
            draw_asset_cache_.end()) {
            return false;
        }
        QImage expected(scene.size(), QImage::Format_RGB32);
        expected.fill(Qt::black);
        QPainter painter(&expected);
        draw_alias(painter, "menu.startup.background");
        painter.end();
        return scene.convertToFormat(QImage::Format_RGB32) == expected;
    }

    int write_startup_dump_image(
        const std::string_view scene_name, const std::uint32_t selection,
        const std::uint32_t target_frame,
        const std::filesystem::path& output_path) {
        const auto scene = render_scene();
        const auto is_startup_menu =
            state_.phase == StartupIntegrationPhase::start_options_shell ||
            state_.phase == StartupIntegrationPhase::start_options ||
            state_.phase == StartupIntegrationPhase::save_load ||
            state_.phase == StartupIntegrationPhase::joshua_archetype;
        if (is_startup_menu &&
            (!startup_shell_survives(scene) ||
             (state_.phase == StartupIntegrationPhase::start_options_shell &&
              !startup_shell_only(scene)))) {
            std::cerr << "startup dump: startup shell was not cleanly "
                         "present for "
                      << scene_name << '\n';
            return 3;
        }
        if (!scene.save(QString::fromStdWString(output_path.wstring()))) {
            std::cerr << "startup dump: could not write "
                      << output_path.string() << '\n';
            return 3;
        }
        std::cout << "startup_dump=written stage=" << scene_name
                  << " selection=" << selection
                  << " frame=" << target_frame
                  << " path=" << output_path.string() << '\n';
        return 0;
    }

    void note_presentation_boundary(const std::string_view boundary) {
        presentation_boundaries_.emplace_back(boundary);
    }

    template <typename Callback, typename Observer>
    void observe_qa_callback(Callback& callback, Observer observer) {
        if (!callback) {
            return;
        }
        auto implementation = std::move(callback);
        callback = [implementation = std::move(implementation),
                    observer = std::move(observer)](auto&&... arguments) mutable {
            using Result = decltype(implementation(
                std::forward<decltype(arguments)>(arguments)...));
            if constexpr (std::is_void_v<Result>) {
                implementation(
                    std::forward<decltype(arguments)>(arguments)...);
                observer(arguments...);
            } else {
                auto result = implementation(
                    std::forward<decltype(arguments)>(arguments)...);
                observer(arguments...);
                return result;
            }
        };
    }

    template <typename Callback>
    void record_qa_boundary(Callback& callback,
                            const std::string_view boundary) {
        observe_qa_callback(callback, [this, boundary](auto&&...) {
            note_presentation_boundary(boundary);
        });
    }

    void install_qa_startup_observers() {
        observe_qa_callback(startup_callbacks_.initialize_display,
                            [this] { display_initialized_ = true; });
        observe_qa_callback(startup_callbacks_.vdp_ready.warmup_delay,
                            [this](const std::uint32_t delay) {
                                last_source_delay_ = delay;
                            });
        observe_qa_callback(startup_callbacks_.vdp_ready.wait_until_ready,
                            [this] { display_ready_ = true; });
        observe_qa_callback(startup_callbacks_.vdp_ready.settle_delay,
                            [this](const std::uint32_t delay) {
                                last_source_delay_ = delay;
                            });

        auto& resources = startup_callbacks_.pre_title.resources;
        record_qa_boundary(resources.clear_plane_a,
                           "pre_title.clear_plane_a");
        record_qa_boundary(resources.clear_plane_b,
                           "pre_title.clear_plane_b");
        record_qa_boundary(resources.prepare_title_resources,
                           "pre_title.prepare_title_resources");
        record_qa_boundary(resources.write_resource_stream,
                           "pre_title.write_resource_stream");
        record_qa_boundary(resources.refresh_field_resource_streams,
                           "pre_title.refresh_field_resource_streams");
        record_qa_boundary(resources.decode_and_upload_source_stream,
                           "pre_title.decode_and_upload_source_stream");
        record_qa_boundary(resources.advance_title_palette_fade,
                           "pre_title.advance_title_palette_fade");
        observe_qa_callback(resources.write_pre_title_grid,
                            [this](const PreTitleGridWriteRequest& request) {
                                note_presentation_boundary(
                                    request.purpose ==
                                            PreTitleGridPurpose::resource_setup
                                        ? "pre_title.write_resource_grid"
                                        : "pre_title.write_final_grid");
                            });
        record_qa_boundary(resources.reset_vdp_upload_state,
                           "pre_title.reset_vdp_upload_state");

        auto& animation = startup_callbacks_.pre_title.animation;
        observe_qa_callback(animation.publish_sprite_batch,
                            [this](const PreTitleSpriteBatch&) {
                                ++title_sprite_record_builds_;
                                note_presentation_boundary(
                                    "pre_title.publish_sprite_batch");
                            });
        record_qa_boundary(animation.clear_last_sprite_sequence,
                           "pre_title.clear_last_sprite_sequence");
        record_qa_boundary(animation.publish_logo_strobe_palette,
                           "pre_title.publish_logo_strobe_palette");
        record_qa_boundary(animation.step_entity_color_words,
                           "pre_title.step_entity_color_words");
        record_qa_boundary(startup_callbacks_.pre_title.sample_controller,
                           "pre_title.sample_controller");
        record_qa_boundary(
            startup_callbacks_.pre_title.latch_controller_events,
            "pre_title.latch_controller_events");
        record_qa_boundary(
            startup_callbacks_.pre_title.step_palette_transition,
            "pre_title.step_palette_transition");
        observe_qa_callback(
            startup_callbacks_.pre_title.publish_audio_request,
            [this](const PreTitleAudioRequest& request) {
                pre_title_audio_requests_.push_back(request);
                note_presentation_boundary(
                    request.service_path ==
                            PreTitleAudioServicePath::
                                enabled_variant_transaction
                        ? "pre_title.service_logo_effect_variant_audio"
                        : "pre_title.service_logo_effect_audio");
            });

        auto& setup = startup_callbacks_.title_setup;
        record_qa_boundary(setup.prepare_scene_resources,
                           "title.prepare_scene_resources");
        record_qa_boundary(setup.load_title_resources,
                           "title.load_title_resources");
        record_qa_boundary(setup.load_title_font, "title.load_title_font");
        record_qa_boundary(setup.advance_palette_frames,
                           "title.advance_palette_frames");

        auto& start_options = startup_callbacks_.start_options;
        record_qa_boundary(start_options.copy_start_options_resource_metadata,
                           "start_options.copy_resource_metadata");
        record_qa_boundary(
            start_options.refresh_start_options_resource_metadata,
            "start_options.refresh_resource_metadata");
        record_qa_boundary(start_options.transfer_start_options_menu_tiles,
                           "start_options.transfer_menu_tiles");
        record_qa_boundary(start_options.load_startup_menu_font,
                           "start_options.load_menu_font");
        record_qa_boundary(start_options.draw_new_game_load_game_grid,
                           "start_options.draw_new_load_grid");
        record_qa_boundary(start_options.draw_start_options_title,
                           "start_options.draw_title");
        record_qa_boundary(start_options.draw_start_options_cursor,
                           "start_options.draw_cursor");

        auto& save_load = startup_callbacks_.save_load;
        record_qa_boundary(save_load.draw_save_load_grid,
                           "save_load.draw_grid");
        record_qa_boundary(save_load.draw_save_load_title,
                           "save_load.draw_title");
        record_qa_boundary(save_load.draw_save_load_cursor,
                           "save_load.draw_cursor");
        record_qa_boundary(save_load.draw_save_load_message,
                           "save_load.draw_message");
        record_qa_boundary(save_load.wait_for_controller_event,
                           "save_load.wait_for_controller_event");

        auto& archetype = startup_callbacks_.joshua_archetype;
        record_qa_boundary(archetype.draw_joshua_archetype_grid,
                           "archetype.draw_grid");
        record_qa_boundary(archetype.draw_joshua_archetype_title,
                           "archetype.draw_title");
        record_qa_boundary(archetype.draw_joshua_archetype_cursor,
                           "archetype.draw_cursor");
        record_qa_boundary(archetype.preview_joshua_archetype_resources,
                           "archetype.preview_resources");
        record_qa_boundary(archetype.initialize_joshua_archetype,
                           "archetype.initialize_joshua_record");

        auto& opening = startup_callbacks_.opening_intro;
        record_qa_boundary(opening.sample_controller,
                           "opening.sample_controller");
        record_qa_boundary(opening.latch_controller_events,
                           "opening.latch_controller_events");
        record_qa_boundary(opening.prepare_mode_entry,
                           "opening.prepare_mode_entry");
        record_qa_boundary(opening.play_music, "opening.play_music");
        record_qa_boundary(opening.play_sound_effect,
                           "opening.play_sound_effect");
        record_qa_boundary(opening.service_audio, "opening.service_audio");
        record_qa_boundary(opening.fade_palette_to_black,
                           "opening.fade_palette_to_black");
        record_qa_boundary(opening.advance_palette_fade,
                           "opening.advance_palette_fade");
        record_qa_boundary(opening.enter_post_intro_mode,
                           "opening.enter_post_intro_mode");
        record_qa_boundary(opening.clear_presentation,
                           "opening.clear_presentation");
        record_qa_boundary(opening.stage_changed, "opening.stage_changed");
        record_qa_boundary(opening.scene_changed, "opening.scene_changed");
        record_qa_boundary(opening.clear_wilderness_right_map,
                           "opening.clear_wilderness_right_map");
        record_qa_boundary(opening.clear_wilderness_center_map,
                           "opening.clear_wilderness_center_map");
        record_qa_boundary(opening.clear_wilderness_left_region,
                           "opening.clear_wilderness_left_region");
        record_qa_boundary(opening.clear_stop_request,
                           "opening.clear_intro_stop_marker");
        observe_qa_callback(opening.source_boundary,
                            [this](const std::string_view boundary) {
                                note_presentation_boundary(boundary);
                            });
    }

    void install_qa_title_observers() {
        observe_qa_callback(title_loop_callbacks_.wait_for_vblank, [this] {
            ++title_vblanks_;
        });
        observe_qa_callback(title_loop_callbacks_.request_audio_command,
                            [this](const TitleAudioCommand command) {
                                if (command == TitleAudioCommand::LogoReveal) {
                                    note_presentation_boundary(
                                        "title.logo_reveal.audio_command_5d");
                                } else if (command ==
                                           TitleAudioCommand::ThemeStart) {
                                    note_presentation_boundary(
                                        "title.theme.audio_command_00");
                                } else {
                                    note_presentation_boundary(
                                        "title.audio_command_unmapped");
                                }
                            });
        record_qa_boundary(title_loop_callbacks_.publish_animation_offset,
                           "title.circuit_background_scroll_advanced");
        record_qa_boundary(title_loop_callbacks_.reset_vdp_upload_state,
                           "title.reset_vdp_upload_state");
        record_qa_boundary(
            title_loop_callbacks_.latch_palette_transition_events,
            "title.latch_palette_transition_events");
        observe_qa_callback(title_loop_callbacks_.step_palette_transition,
                            [this] { ++title_exit_palette_steps_; });

        observe_qa_callback(title_mode_entry_callbacks_.wait_for_vblank,
                            [this] {
                                ++title_mode_entry_vblanks_;
                                note_presentation_boundary(
                                    "title.mode_entry.wait_for_vblank");
                            });
        observe_qa_callback(
            title_mode_entry_callbacks_.run_audio_transaction,
            [this](const std::uint8_t command) {
                ++title_mode_entry_transactions_;
                note_presentation_boundary(
                    command == kTitleModeEntryAudioCommand
                        ? "title.mode_entry.audio_command_14"
                        : "title.mode_entry.audio_command_unresolved");
            });
        observe_qa_callback(title_mode_entry_callbacks_.flush_audio_bus,
                            [this] {
                                ++title_mode_entry_flushes_;
                                note_presentation_boundary(
                                    "title.mode_entry.flush_audio_bus");
                            });
        observe_qa_callback(title_mode_entry_callbacks_.service_audio_tick,
                            [this] {
                                ++title_mode_entry_audio_ticks_;
                                note_presentation_boundary(
                                    "title.mode_entry.service_audio_tick");
                            });
    }

    int dump_boot_frame(const std::uint32_t target_frame,
                        const std::filesystem::path& output_path) {
        host_frame_timer_.stop();
        for (std::uint32_t frame = 0; frame < target_frame; ++frame) {
            if (state_.phase != StartupIntegrationPhase::pre_title) {
                std::cerr << "boot dump: source frame passed title handoff\n";
                return 3;
            }
            advance_one_source_frame();
        }
        if (state_.phase != StartupIntegrationPhase::pre_title) {
            std::cerr << "boot dump: source frame passed title handoff\n";
            return 3;
        }

        const auto scene = render_scene();
        if (!scene.save(QString::fromStdWString(output_path.wstring()))) {
            std::cerr << "boot dump: could not write "
                      << output_path.string() << '\n';
            return 3;
        }
        std::cout << "boot_dump=written frame=" << target_frame
                  << " stage="
                  << static_cast<int>(state_.pre_title.presentation_stage)
                  << " path=" << output_path.string() << '\n';
        return 0;
    }

    int run_boot_fasa_qa(const std::filesystem::path& output_directory) {
        host_frame_timer_.stop();
        // Frame-indexed: the Lua presentation holds are verified separately.
        opening_presentation_holds_enabled_ = false;
        std::filesystem::create_directories(output_directory);
        std::ofstream trace(output_directory / "boot-fasa-qa.tsv");
        if (!trace) {
            std::cerr << "boot FASA QA: could not open trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        trace << "label\tframe\tstage\tpalette_pass\tvblank_phase\t"
                 "hold_remaining\tfigure_fade_steps\tlightning_batches\n";

        const auto fail = [](const std::string& message) {
            std::cerr << "boot FASA QA: " << message << '\n';
            return 3;
        };
        const auto stage = [this] {
            return state_.pre_title.presentation_stage;
        };
        const auto save_snapshot = [&](const std::string& label,
                                       const std::string& filename) {
            const auto scene = render_scene();
            const auto path = output_directory / filename;
            if (scene.size() != QSize(kSceneWidth, kSceneHeight) ||
                !scene.save(QString::fromStdWString(path.wstring()))) {
                return false;
            }
            trace << label << '\t' << state_.frame.frame_count << '\t'
                  << static_cast<unsigned>(stage()) << '\t'
                  << static_cast<unsigned>(state_.pre_title
                                               .palette_transition_passes_completed)
                  << '\t'
                  << static_cast<unsigned>(state_.pre_title
                                               .palette_transition_vblank_phase)
                  << '\t' << state_.pre_title.fasa_hold_frames << '\t'
                  << static_cast<unsigned>(state_.pre_title
                                               .figure_palette_fade_steps)
                  << '\t'
                  << (state_.pre_title.sega_lightning_batches_active ? 1 : 0)
                  << '\n';
            return true;
        };
        const auto is_black = [](const QImage& scene) {
            for (int y = 0; y < scene.height(); ++y) {
                for (int x = 0; x < scene.width(); ++x) {
                    const auto pixel = scene.pixelColor(x, y);
                    if (pixel.red() != 0 || pixel.green() != 0 ||
                        pixel.blue() != 0) {
                        return false;
                    }
                }
            }
            return true;
        };
        constexpr std::uint32_t kMaximumSourceFrames = 700U;
        std::uint32_t advanced_frames = 0U;
        const auto advance_until = [&](const auto& predicate) {
            while (!predicate()) {
                if (state_.phase != StartupIntegrationPhase::pre_title ||
                    advanced_frames >= kMaximumSourceFrames) {
                    return false;
                }
                advance_one_source_frame();
                ++advanced_frames;
            }
            return true;
        };
        if (state_.phase != StartupIntegrationPhase::pre_title ||
            !advance_until([&] {
                return stage() ==
                    PreTitleSequenceState::PresentationStage::sega_shock;
            }) ||
            !save_snapshot("sega_shock_start", "sega-shock-start.bmp")) {
            return fail("did not reach the SEGA shock phase");
        }
        if (!advance_until([&] {
                return state_.pre_title.sega_lightning_batches_active;
            }) ||
            !save_snapshot("sega_shock_lightning",
                           "sega-shock-lightning.bmp")) {
            return fail("0x5D996 did not publish the shock lightning batches");
        }
        if (!advance_until([&] {
                return stage() ==
                    PreTitleSequenceState::PresentationStage::sega_strobe;
            })) {
            return fail("did not reach the ROM SEGA logo strobe");
        }
        if (!state_.pre_title.sega_lightning_batches_active ||
            state_.pre_title.figure_palette_fade_steps != 0U ||
            !save_snapshot("sega_strobe_start", "sega-strobe-start.bmp")) {
            return fail("strobe activation lost the source-built lightning or figure");
        }
        advance_one_source_frame();
        if (stage() !=
                PreTitleSequenceState::PresentationStage::sega_strobe ||
            state_.pre_title.sega_lightning_batches_active ||
            !save_snapshot("sega_strobe_lightning_cleared",
                           "sega-strobe-lightning-cleared.bmp")) {
            return fail("stale lightning survived the source strobe handoff");
        }
        if (!advance_until([&] {
                return state_.pre_title.figure_palette_fade_steps == 1U;
            }) ||
            !save_snapshot("sega_figure_fade_step_1",
                           "sega-figure-fade-step-1.bmp")) {
            return fail("first figure CRAM fade step did not arrive");
        }
        if (!advance_until([&] {
                return state_.pre_title.figure_palette_fade_steps ==
                       kPreTitleFigurePaletteLevelsToBlack;
            }) ||
            stage() != PreTitleSequenceState::PresentationStage::sega_strobe) {
            return fail("figure palette did not reach black during the strobe");
        }
        const auto resolved_sega = render_scene();
        QImage expected_sega(kSceneWidth, kSceneHeight, QImage::Format_RGB32);
        expected_sega.fill(Qt::black);
        {
            QPainter painter(&expected_sega);
            draw_boot_snow(painter);
            draw_alias(
                painter,
                "boot.sega.strobe." +
                    std::to_string(state_.pre_title.strobe_phase % 8U));
        }
        if (resolved_sega != expected_sega ||
            !save_snapshot("sega_resolved", "sega-resolved.bmp")) {
            return fail("resolved SEGA frame retained the figure or lightning");
        }
        if (!advance_until([&] {
                return stage() ==
                    PreTitleSequenceState::PresentationStage::fasa_fade_in;
            })) {
            return fail("did not reach the ROM FASA fade-in stage");
        }
        if (state_.pre_title.palette_transition_passes_completed != 0U ||
            state_.pre_title.palette_transition_vblank_phase != 0U ||
            !save_snapshot("fasa_fade_in_start", "fade-in-start.bmp")) {
            return fail("fade-in did not begin from a clean zero-pass state");
        }
        if (!is_black(render_scene())) {
            return fail("FASA fade-in must start from black");
        }

        advance_one_source_frame();
        advance_one_source_frame();
        if (state_.pre_title.palette_transition_passes_completed != 1U ||
            state_.pre_title.palette_transition_vblank_phase != 0U ||
            !save_snapshot("fasa_fade_in_pass_1", "fade-in-pass-1.bmp")) {
            return fail("first fade-in palette pass did not take two VBlanks");
        }
        const auto first_fade_in = render_scene();
        if (is_black(first_fade_in)) {
            return fail("first FASA fade-in pass did not reveal color");
        }
        if (!advance_until([&] {
                return stage() ==
                    PreTitleSequenceState::PresentationStage::fasa_hold;
            })) {
            return fail("FASA fade-in did not reach its hold stage");
        }
        if (state_.pre_title.fasa_hold_frames != 0x0079U ||
            state_.pre_title.palette_transition_passes_completed !=
                kPreTitlePaletteTransitionPasses) {
            return fail("FASA fade-in or source hold length is incorrect");
        }
        const auto fasa_full = render_scene();
        const auto* fasa_record =
            state_.asset_catalog.catalog.find("boot.fasa");
        if (fasa_record == nullptr) {
            return fail("boot.fasa is absent from the direct asset catalog");
        }
        QImage fasa_image(
            QString::fromStdWString(fasa_record->absolute_path.wstring()));
        if (fasa_image.isNull()) {
            return fail("could not load the named boot.fasa asset");
        }
        fasa_image = convert_legacy_expanded_genesis_image_to_gpgx_rgb565(
            fasa_image);
        QImage expected_fasa(kSceneWidth, kSceneHeight, QImage::Format_RGB32);
        expected_fasa.fill(Qt::black);
        {
            QPainter painter(&expected_fasa);
            painter.drawImage(fasa_record->origin_x, fasa_record->origin_y,
                              fasa_image);
        }
        if (expected_fasa != fasa_full) {
            return fail("FASA screen contains stale Sega graphics or controls");
        }
        if (!save_snapshot("fasa_full_hold", "actual.bmp")) {
            return fail("could not write the required actual.bmp image");
        }

        for (std::uint32_t frame = 0; frame < 120U; ++frame) {
            advance_one_source_frame();
        }
        if (stage() != PreTitleSequenceState::PresentationStage::fasa_hold ||
            state_.pre_title.fasa_hold_frames != 1U ||
            render_scene() != fasa_full ||
            !save_snapshot("fasa_hold_last", "hold-last.bmp")) {
            return fail("FASA hold must stay visually stable for 121 VBlanks");
        }
        advance_one_source_frame();
        if (stage() !=
                PreTitleSequenceState::PresentationStage::fasa_fade_out ||
            state_.pre_title.fasa_hold_frames != 0U ||
            state_.pre_title.palette_transition_passes_completed != 0U ||
            render_scene() != fasa_full ||
            !save_snapshot("fasa_fade_out_start", "fade-out-start.bmp")) {
            return fail("FASA fade-out must begin after the full hold");
        }

        advance_one_source_frame();
        advance_one_source_frame();
        if (state_.pre_title.palette_transition_passes_completed != 1U ||
            state_.pre_title.palette_transition_vblank_phase != 0U ||
            !save_snapshot("fasa_fade_out_pass_1", "fade-out-pass-1.bmp") ||
            render_scene() == fasa_full) {
            return fail("first fade-out palette pass did not darken FASA");
        }
        if (!advance_until([&] {
                return stage() ==
                           PreTitleSequenceState::PresentationStage::fasa_fade_out &&
                       state_.pre_title.palette_transition_passes_completed ==
                           16U &&
                       state_.pre_title.palette_transition_vblank_phase == 0U;
            })) {
            return fail("FASA fade-out did not reach its final black hold");
        }
        const auto fasa_black = render_scene();
        if (!is_black(fasa_black) ||
            !save_snapshot("fasa_fade_out_black", "fade-out-black.bmp")) {
            return fail("FASA must be fully black before title handoff");
        }
        for (std::uint32_t handoff_frame = 1U; handoff_frame <= 2U;
             ++handoff_frame) {
            advance_one_source_frame();
            if (!is_black(render_scene())) {
                return fail(
                    "the post-FASA handoff must stay fully black before "
                    "title setup completes");
            }
            const auto label = handoff_frame == 1U
                ? "post_fasa_black_frame_1"
                : "post_fasa_black_frame_2";
            const auto filename = handoff_frame == 1U
                ? "pre-title-black-frame-1.bmp"
                : "pre-title-black-frame-2.bmp";
            if (!save_snapshot(label, filename)) {
                return fail("could not save the post-FASA black handoff frame");
            }
        }
        if (state_.phase != StartupIntegrationPhase::title_ready ||
            !state_.pre_title_complete || state_.frame.frame_count != 560U ||
            !save_snapshot("title_handoff", "title-handoff.bmp")) {
            return fail("title handoff must follow the complete 560-VBlank sequence");
        }
        const auto title_handoff = render_scene();
        if (title_handoff == fasa_full || !is_black(title_handoff) ||
            title_loop_.logo_reveal_delay != 0x5AU ||
            title_loop_.logo.columns_revealed != 0U ||
            title_loop_.text.palette_steps != 0U) {
            return fail(
                "title handoff must replace FASA with a clean black hold");
        }

        std::ofstream logo_roll_trace(
            output_directory / "title-black-interval.tsv");
        if (!logo_roll_trace) {
            return fail("could not open the title black interval trace");
        }
        logo_roll_trace
            << "title_frame\tlogo_delay\tlogo_columns\tcircuit_palette_steps\t"
               "sprite_visible\tfull_screen_black\n";
        const auto save_title_checkpoint = [&](const char* label,
                                                const char* filename,
                                                const std::uint32_t title_frame) {
            const auto scene = render_scene();
            const auto path = output_directory / filename;
            if (scene.size() != QSize(kSceneWidth, kSceneHeight) ||
                !scene.save(QString::fromStdWString(path.wstring()))) {
                return false;
            }
            std::cout << "boot_title_checkpoint=" << label
                      << " frame=" << title_frame
                      << " path=" << path.string() << '\n';
            return true;
        };
        const auto record_title_state = [&](const std::uint32_t title_frame,
                                             const QImage& scene) {
            logo_roll_trace << title_frame << '\t'
                            << title_loop_.logo_reveal_delay << '\t'
                            << title_loop_.logo.columns_revealed << '\t'
                            << static_cast<unsigned>(
                                   title_loop_.text.palette_steps)
                            << '\t'
                            << (title_loop_.sprite.projection_visible ? 1 : 0)
                            << '\t' << (is_black(scene) ? 1 : 0) << '\n';
        };
        if (!save_title_checkpoint("black_start", "title-black-start.bmp",
                                   0U)) {
            return fail("could not save the first black title frame");
        }
        record_title_state(0U, title_handoff);
        for (std::uint32_t title_frame = 1U; title_frame <= 0x5AU;
             ++title_frame) {
            advance_one_source_frame();
            const auto scene = render_scene();
            const auto expected_delay = static_cast<std::int16_t>(
                static_cast<std::int16_t>(0x5AU) -
                static_cast<std::int16_t>(title_frame));
            if (state_.phase != StartupIntegrationPhase::title_ready ||
                title_loop_.logo_reveal_delay != expected_delay ||
                title_loop_.logo.columns_revealed != 0U ||
                title_loop_.text.palette_steps != 0U ||
                title_loop_.sprite.projection_visible || !is_black(scene)) {
                return fail(
                    "the screen must remain fully black for all 90 "
                    "title-delay frames");
            }
            record_title_state(title_frame, scene);
            if (title_frame == 1U || title_frame == 0x2DU ||
                title_frame == 0x5AU) {
                const auto filename = title_frame == 1U
                    ? "title-black-frame-1.bmp"
                    : title_frame == 0x2DU
                        ? "title-black-frame-45.bmp"
                        : "title-black-frame-90.bmp";
                if (!save_title_checkpoint("black_hold", filename,
                                           title_frame)) {
                    return fail(
                        "could not save a black title-delay checkpoint");
                }
            }
        }
        if (title_loop_.logo_reveal_delay != 0 ||
            title_loop_.logo.columns_revealed != 0U ||
            !is_black(render_scene())) {
            return fail("the logo must remain hidden while the source delay is zero");
        }
        advance_one_source_frame();
        const auto first_logo_column = render_scene();
        if (state_.phase != StartupIntegrationPhase::title_ready ||
            title_loop_.logo_reveal_delay != -1 ||
            title_loop_.logo.columns_revealed != 1U ||
            title_loop_.text.palette_steps != 0U ||
            !title_loop_.sprite.projection_visible ||
            is_black(first_logo_column) ||
            !save_title_checkpoint("first_logo_column",
                                   "title-logo-first-column.bmp",
                                   0x5BU)) {
            return fail(
                "the first logo column must appear after the 90-frame "
                "black delay");
        }
        record_title_state(0x5BU, first_logo_column);
        logo_roll_trace.flush();
        const auto frame_dump_path =
            output_directory / "boot-dump-frame-373.bmp";
        {
            // This widget embeds the converted startup and field source state.
            // Keep the nested QA-only instance off the stack: the outer window
            // and the asset loader's typed scene records are still live here.
            const auto frame_dump_window =
                std::make_unique<GhidraConversionWindow>(asset_root_);
            if (frame_dump_window->dump_boot_frame(373U, frame_dump_path) !=
                0) {
                return fail("--boot-dump-frame could not render frame 373");
            }
        }
        const QImage dumped_fade_frame(
            QString::fromStdWString(frame_dump_path.wstring()));
        if (dumped_fade_frame.convertToFormat(QImage::Format_RGB32) !=
            first_fade_in) {
            return fail("--boot-dump-frame skipped the FASA palette fade");
        }
        std::cout << "boot_fasa_qa=passed source_frames="
                  << state_.frame.frame_count
                  << " fade_passes="
                  << static_cast<unsigned>(kPreTitlePaletteTransitionPasses)
                  << " hold=" << 0x0079U << " actual="
                  << (output_directory / "actual.bmp").string() << '\n';
        return 0;
    }

    int run_sega_shock_qa(
        const std::filesystem::path& output_directory) {
        host_frame_timer_.stop();
        std::filesystem::create_directories(output_directory);
        std::ofstream trace(output_directory / "sega-shock-qa.tsv");
        if (!trace) {
            std::cerr << "Sega shock QA: could not open trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        trace << "label\tsource_updates\tfigure_y\tphase_delay\tphase\t"
                 "phase_countdown\tlightning\tblue_dark\tblue_light\t"
                 "white\tpixel_differences\timage\n";

        const auto fail = [](const std::string& message) {
            std::cerr << "Sega shock QA: " << message << '\n';
            return 3;
        };
        using PresentationStage =
            PreTitleSequenceState::PresentationStage;
        constexpr std::uint32_t kMaximumSourceUpdates = 700U;
        constexpr std::uint32_t kRomPhaseCadence = 4U;
        std::uint32_t source_updates = 0U;
        const auto advance_one = [&] {
            if (state_.phase != StartupIntegrationPhase::pre_title ||
                source_updates >= kMaximumSourceUpdates) {
                return false;
            }
            advance_one_source_frame();
            ++source_updates;
            return state_.phase == StartupIntegrationPhase::pre_title;
        };
        const auto advance_until = [&](const auto& predicate) {
            while (!predicate()) {
                if (!advance_one()) {
                    return false;
                }
            }
            return true;
        };
        if (state_.phase != StartupIntegrationPhase::pre_title ||
            !advance_until([&] {
                return state_.pre_title.figure_y == 0x0160 &&
                       state_.pre_title.sega_phase_delay == 0x0014;
            })) {
            return fail("boot did not reach the ROM Sega delay setup");
        }
        const auto delay_start_update = source_updates;
        if (!advance_until([&] {
                return state_.pre_title.presentation_stage ==
                       PresentationStage::sega_shock;
            }) ||
            source_updates - delay_start_update != 21U ||
            state_.pre_title.sega_phase_delay != -1 ||
            state_.pre_title.sega_lightning_batches_active) {
            return fail("the 0x5D746 delay did not reach the pre-shock frame");
        }

        const auto* lightning_record =
            state_.asset_catalog.catalog.find("boot.sega.lightning.0");
        const auto lightning_image =
            draw_asset_cache_.find("boot.sega.lightning.0");
        if (lightning_record == nullptr ||
            lightning_image == draw_asset_cache_.end() ||
            lightning_image->second.isNull() ||
            lightning_image->second.height() <= 4) {
            return fail("the named ROM lightning asset is unavailable");
        }
        // Leave the four rows where the figure's hands overlap the arc art out
        // of the pixel oracle; the lightning list itself is the 0x5DA20/38
        // composition drawn at 0x0158/0x00D8, Y=$0120.
        const QRect shock_region(
            lightning_record->origin_x, lightning_record->origin_y,
            lightning_image->second.width(), lightning_image->second.height() - 4);
        if (!QRect(0, 0, kSceneWidth, kSceneHeight).contains(shock_region)) {
            return fail("the lightning asset lies outside the composed frame");
        }

        // Palette line 1 at ROM 0x5DC66 uses CRAM words $0A60, $0C82, $0EEE
        // for sprite indices 13..15 (words at 0x5DCA0..0x5DCA4).
        const std::array<QRgb, 3> shock_palette{{
            genesis_cram_word_to_color(0x0A60U).rgb(),
            genesis_cram_word_to_color(0x0C82U).rgb(),
            genesis_cram_word_to_color(0x0EEEU).rgb()}};
        const auto palette_counts = [&](const QImage& image) {
            std::array<std::uint32_t, 3> counts{};
            for (int y = shock_region.top(); y <= shock_region.bottom(); ++y) {
                for (int x = shock_region.left(); x <= shock_region.right(); ++x) {
                    const auto pixel = image.pixel(x, y) & 0x00FFFFFFU;
                    for (std::size_t color = 0; color < shock_palette.size();
                         ++color) {
                        if (pixel == (shock_palette[color] & 0x00FFFFFFU)) {
                            ++counts[color];
                        }
                    }
                }
            }
            return counts;
        };
        const auto pixel_difference_count = [&](const QImage& first,
                                                const QImage& second) {
            std::uint32_t differences = 0U;
            for (int y = shock_region.top(); y <= shock_region.bottom(); ++y) {
                for (int x = shock_region.left(); x <= shock_region.right(); ++x) {
                    if ((first.pixel(x, y) & 0x00FFFFFFU) !=
                        (second.pixel(x, y) & 0x00FFFFFFU)) {
                        ++differences;
                    }
                }
            }
            return differences;
        };
        const auto save_frame = [&](const std::string& label,
                                    const std::string& filename,
                                    const QImage& image,
                                    const std::uint32_t differences) {
            const auto path = output_directory / filename;
            if (image.size() != QSize(kSceneWidth, kSceneHeight) ||
                !image.save(QString::fromStdWString(path.wstring()), "PNG")) {
                return false;
            }
            const auto counts = palette_counts(image);
            trace << label << '\t' << source_updates << '\t'
                  << state_.pre_title.figure_y << '\t'
                  << state_.pre_title.sega_phase_delay << '\t'
                  << state_.pre_title.sega_lightning_phase << '\t'
                  << state_.pre_title.logo_phase_countdown << '\t'
                  << (state_.pre_title.sega_lightning_batches_active ? 1 : 0)
                  << '\t' << counts[0] << '\t' << counts[1] << '\t'
                  << counts[2] << '\t' << differences << '\t' << filename
                  << '\n';
            return true;
        };
        const auto shock_before = render_scene();
        const auto before_counts = palette_counts(shock_before);
        if (!save_frame("pre_shock", "shock-before.png", shock_before, 0U) ||
            before_counts[0] != 0U || before_counts[1] != 0U ||
            before_counts[2] != 0U) {
            return fail("the pre-shock frame already contains Sega lightning");
        }

        std::array<std::uint16_t, 3> sampled_phases{};
        std::array<QImage, 3> sampled_images{};
        for (std::size_t sample = 0U; sample < sampled_phases.size(); ++sample) {
            if (sample == 0U) {
                if (!advance_one()) {
                    return fail("runtime ended before the first lightning frame");
                }
            } else {
                const auto previous_phase = sampled_phases[sample - 1U];
                const auto previous_update = source_updates;
                while (state_.pre_title.sega_lightning_phase == previous_phase) {
                    if (!advance_one() ||
                        state_.pre_title.presentation_stage !=
                            PresentationStage::sega_shock ||
                        !state_.pre_title.sega_lightning_batches_active) {
                        return fail("the ROM lightning phase ended before its next step");
                    }
                }
                const auto phase_delta = static_cast<std::uint16_t>(
                    (state_.pre_title.sega_lightning_phase + 6U -
                     previous_phase) % 6U);
                if (source_updates - previous_update != kRomPhaseCadence ||
                    phase_delta != 1U) {
                    return fail("0x5D996 phase did not advance one step every four source frames");
                }
            }
            if (state_.pre_title.presentation_stage !=
                    PresentationStage::sega_shock ||
                !state_.pre_title.sega_lightning_batches_active) {
                return fail("0x5D996 did not publish an active shock frame");
            }
            sampled_phases[sample] =
                state_.pre_title.sega_lightning_phase;
            sampled_images[sample] = render_scene();
            const auto differences =
                pixel_difference_count(shock_before, sampled_images[sample]);
            const auto counts = palette_counts(sampled_images[sample]);
            const auto palette_pixels = counts[0] + counts[1] + counts[2];
            if (differences < 500U || counts[0] < 100U || counts[1] < 100U ||
                counts[2] < 100U || differences < palette_pixels) {
                return fail("composed shock frame lacks ROM-colored lightning pixels");
            }
            const auto filename = "shock-phase-" +
                                  std::to_string(sampled_phases[sample]) +
                                  ".png";
            if (!save_frame("lightning_phase_" +
                                std::to_string(sampled_phases[sample]),
                            filename, sampled_images[sample], differences)) {
                return fail("could not save a composed lightning PNG");
            }
            if (sample > 0U &&
                pixel_difference_count(sampled_images[sample - 1U],
                                       sampled_images[sample]) == 0U) {
                return fail("later ROM lightning phase has identical pixels");
            }
        }

        const auto actual_path = output_directory / "actual.bmp";
        if (!sampled_images[0].save(
                QString::fromStdWString(actual_path.wstring()), "BMP") ||
            QImage(QString::fromStdWString(actual_path.wstring()))
                    .convertToFormat(QImage::Format_RGB32) !=
                sampled_images[0]) {
            return fail("could not write the representative actual.bmp frame");
        }

        if (!advance_until([&] {
                return state_.pre_title.presentation_stage ==
                           PresentationStage::sega_strobe &&
                       state_.pre_title.sega_lightning_batches_active;
            })) {
            return fail("the ROM did not reach its lightning-to-strobe handoff");
        }
        const auto strobe_handoff = render_scene();
        const auto handoff_differences =
            pixel_difference_count(shock_before, strobe_handoff);
        const auto handoff_counts = palette_counts(strobe_handoff);
        const auto handoff_palette_pixels =
            handoff_counts[0] + handoff_counts[1] + handoff_counts[2];
        if (handoff_differences < 500U || handoff_counts[0] < 100U ||
            handoff_counts[1] < 100U || handoff_counts[2] < 100U ||
            handoff_differences < handoff_palette_pixels ||
            !save_frame("strobe_handoff", "shock-strobe-handoff.png",
                        strobe_handoff, handoff_differences)) {
            return fail("the final source-built lightning frame is not visible");
        }
        if (!advance_one() ||
            state_.pre_title.presentation_stage !=
                PresentationStage::sega_strobe ||
            state_.pre_title.sega_lightning_batches_active) {
            return fail("0x5D996 lightning survived the ROM strobe handoff");
        }
        const auto shock_ended = render_scene();
        const auto ended_counts = palette_counts(shock_ended);
        const auto ended_differences =
            pixel_difference_count(strobe_handoff, shock_ended);
        if (ended_counts[0] != 0U || ended_counts[1] != 0U ||
            ended_counts[2] != 0U ||
            ended_differences < handoff_palette_pixels ||
            !save_frame("lightning_cleared", "shock-ended.png", shock_ended,
                        ended_differences)) {
            return fail("ROM-ended shock left blue lightning pixels in the frame");
        }

        std::cout << "sega_shock_qa=passed delay_frames=21 phase_cadence="
                  << kRomPhaseCadence << " phases=" << sampled_phases[0]
                  << ',' << sampled_phases[1] << ',' << sampled_phases[2]
                  << " clear_update=" << source_updates << " captures="
                  << output_directory.string() << '\n';
        return 0;
    }

    int run_sega_logo_reveal_qa(
        const std::filesystem::path& reference_directory,
        const std::filesystem::path& output_directory) {
        host_frame_timer_.stop();
        std::filesystem::create_directories(output_directory);
        std::ofstream trace(output_directory / "sega-logo-reveal-qa.tsv");
        std::ofstream timing(output_directory / "timing.tsv");
        if (!trace || !timing) {
            std::cerr << "SEGA logo reveal QA: could not open trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        trace << "longplay_frame\trom_frame\teffect_counter\t"
                 "source_phase\tport_phase\tport_counter\tport_elapsed\t"
                 "source_pixels\tport_pixels\tmask_iou\timage\n";
        timing << "source_vblank\tcounter_eligible\tcounter_stepped\t"
                  "effect_counter\teligible_vblanks\tcounter_steps\t"
                  "visible_rows\tedge_row\n";

        struct Sample {
            std::int16_t effect_counter;
            std::uint16_t longplay_frame;
            std::uint16_t rom_frame;
            std::uint8_t logo_phase;
            std::int16_t logo_phase_countdown;
            const char* reference;
            std::uint32_t expected_pixels;
        };
        // These independently captured GPGX screenshots pair with longplay
        // section 00 frames using e = 240 + 2*(f - 80). Totals guard the
        // reference capture; the implementation is judged by foreground-mask
        // overlap because #35d intentionally uses a practical line reveal.
        constexpr std::array<Sample, 14> kSamples{{
            {54, 80, 240, 0U, 2, "e_00240.png", 318U},
            {50, 84, 248, 2U, 2, "e_00248.png", 556U},
            {46, 88, 256, 4U, 2, "e_00256.png", 857U},
            {44, 90, 260, 5U, 2, "e_00260.png", 1017U},
            {42, 92, 264, 0U, 2, "e_00264.png", 1173U},
            {38, 96, 272, 2U, 2, "e_00272.png", 1540U},
            {34, 100, 280, 4U, 2, "e_00280.png", 1888U},
            {30, 104, 288, 0U, 2, "e_00288.png", 2212U},
            {26, 108, 296, 2U, 2, "e_00296.png", 2500U},
            {24, 110, 300, 3U, 2, "e_00300.png", 2545U},
            {22, 112, 304, 4U, 2, "e_00304.png", 2661U},
            {18, 116, 312, 0U, 2, "e_00312.png", 2728U},
            {17, 117, 314, 0U, 0, "e_00314.png", 2737U},
            {14, 120, 320, 2U, 2, "e_00320.png", 2755U},
        }};
        const QRect logo_region(100, 75, 110, 41);
        constexpr double kMinimumCheckpointIou = 0.30;
        constexpr double kMinimumMeanIou = 0.45;
        const auto fail = [](const std::string& message) {
            std::cerr << "SEGA logo reveal QA: " << message << '\n';
            return 3;
        };
        const auto row_pixels = [&logo_region](const QImage& image) {
            std::array<std::uint32_t, 41> counts{};
            if (image.size() != QSize(kSceneWidth, kSceneHeight)) {
                return counts;
            }
            for (int row = 0; row < logo_region.height(); ++row) {
                for (int column = 0; column < logo_region.width(); ++column) {
                    if ((image.pixel(logo_region.x() + column,
                                     logo_region.y() + row) & 0x00FFFFFFU) !=
                        0U) {
                        ++counts[static_cast<std::size_t>(row)];
                    }
                }
            }
            return counts;
        };
        const auto total_pixels = [](const auto& rows) {
            return std::accumulate(rows.begin(), rows.end(), std::uint32_t{0});
        };
        const auto mask_iou = [&logo_region](const QImage& source,
                                             const QImage& port) {
            std::uint32_t intersection = 0U;
            std::uint32_t union_count = 0U;
            for (int y = logo_region.top(); y <= logo_region.bottom(); ++y) {
                for (int x = logo_region.left(); x <= logo_region.right(); ++x) {
                    const bool source_pixel =
                        (source.pixel(x, y) & 0x00FFFFFFU) != 0U;
                    const bool port_pixel =
                        (port.pixel(x, y) & 0x00FFFFFFU) != 0U;
                    intersection += source_pixel && port_pixel ? 1U : 0U;
                    union_count += source_pixel || port_pixel ? 1U : 0U;
                }
            }
            return union_count == 0U ? 1.0 :
                static_cast<double>(intersection) / union_count;
        };

        constexpr std::uint32_t kDurationVBlanks = 337U;
        std::uint32_t source_updates = 0U;
        bool timing_valid = true;
        const auto advance_one = [&] {
            if (state_.phase != StartupIntegrationPhase::pre_title ||
                source_updates >= kDurationVBlanks) {
                return false;
            }
            const auto before = state_.pre_title.logo_reveal;
            const bool counter_eligible =
                state_.pre_title.figure_y == 0x0160 &&
                state_.pre_title.sega_phase_delay <= 0;
            const auto expected_eligible = static_cast<std::uint16_t>(
                before.eligible_vblanks + (counter_eligible ? 1U : 0U));
            const bool expected_step = counter_eligible &&
                (expected_eligible % 2U) == 0U;
            const auto expected_counter = static_cast<std::int16_t>(
                before.effect_counter - (expected_step ? 1 : 0));

            advance_one_source_frame();
            ++source_updates;
            const auto& after = state_.pre_title.logo_reveal;
            if (after.elapsed_vblanks != source_updates ||
                after.eligible_vblanks != expected_eligible ||
                after.counter_stepped != expected_step ||
                after.effect_counter != expected_counter ||
                after.counter_step_count != static_cast<std::uint16_t>(
                    before.counter_step_count + (expected_step ? 1U : 0U))) {
                timing_valid = false;
            }
            timing << source_updates << '\t' << (counter_eligible ? 1 : 0)
                   << '\t' << (after.counter_stepped ? 1 : 0) << '\t'
                   << after.effect_counter << '\t' << after.eligible_vblanks
                   << '\t' << after.counter_step_count << '\t'
                   << static_cast<unsigned>(after.visible_rows) << '\t'
                   << static_cast<int>(after.edge_row) << '\n';
            return state_.phase == StartupIntegrationPhase::pre_title;
        };
        const auto advance_until = [&](const auto& predicate) {
            while (!predicate()) {
                if (!advance_one()) {
                    return false;
                }
            }
            return true;
        };
        if (state_.phase != StartupIntegrationPhase::pre_title ||
            state_.pre_title.logo_effect_counter != 0x0041 ||
            state_.pre_title.logo_reveal.elapsed_vblanks != 0U ||
            state_.pre_title.logo_reveal.stage !=
                PreTitleLogoRevealStage::hidden) {
            return fail("effect did not start hidden at FFDD2A=$41 before its first VBlank");
        }

        double iou_sum = 0.0;
        double minimum_iou = 1.0;
        bool all_samples_match = true;
        QImage final_image;
        for (const auto& sample : kSamples) {
            const auto reference_path = reference_directory / sample.reference;
            const QImage reference(QString::fromStdWString(
                reference_path.wstring()));
            if (reference.size() != QSize(kSceneWidth, kSceneHeight) ||
                !advance_until([&] {
                    return state_.pre_title.logo_effect_counter ==
                               sample.effect_counter &&
                           state_.pre_title.logo_phase == sample.logo_phase &&
                           state_.pre_title.logo_phase_countdown ==
                               sample.logo_phase_countdown;
                })) {
                return fail("could not load a source frame or reach counter " +
                            std::to_string(sample.effect_counter));
            }

            const auto source_rows = row_pixels(reference);
            const auto expected_pixels = total_pixels(source_rows);
            if (expected_pixels != sample.expected_pixels) {
                return fail("source reference pixel count changed for " +
                            std::string(sample.reference));
            }
            const auto actual = render_scene();
            const auto actual_pixels = total_pixels(row_pixels(actual));
            const auto similarity = mask_iou(reference, actual);
            const bool phase_matches =
                state_.pre_title.logo_phase == sample.logo_phase &&
                state_.pre_title.sega_lightning_phase == sample.logo_phase &&
                state_.pre_title.logo_phase_countdown ==
                    sample.logo_phase_countdown;
            all_samples_match = all_samples_match && phase_matches &&
                similarity >= kMinimumCheckpointIou;
            iou_sum += similarity;
            minimum_iou = std::min(minimum_iou, similarity);

            const auto filename = "counter-" +
                                  std::to_string(sample.effect_counter) +
                                  ".png";
            const auto image_path = output_directory / filename;
            if (!actual.save(QString::fromStdWString(image_path.wstring()))) {
                return fail("could not save " + image_path.string());
            }
            trace << sample.longplay_frame << '\t' << sample.rom_frame << '\t'
                  << sample.effect_counter << '\t'
                  << static_cast<unsigned>(sample.logo_phase) << '\t'
                  << static_cast<unsigned>(state_.pre_title.logo_phase) << '\t'
                  << state_.pre_title.logo_effect_counter << '\t'
                  << state_.pre_title.logo_reveal.elapsed_vblanks << '\t'
                  << expected_pixels << '\t' << actual_pixels << '\t'
                  << similarity << '\t' << filename << '\n';
            if (!phase_matches || similarity < kMinimumCheckpointIou) {
                std::cerr << "SEGA logo reveal QA mismatch at counter "
                          << sample.effect_counter << " source="
                          << expected_pixels << " port=" << actual_pixels
                          << " mask_iou=" << similarity << " phase="
                          << static_cast<unsigned>(state_.pre_title.logo_phase)
                          << '/' << state_.pre_title.logo_phase_countdown
                          << " expected="
                          << static_cast<unsigned>(sample.logo_phase) << '/'
                          << sample.logo_phase_countdown << '\n';
            }
            final_image = actual;
        }

        while (state_.pre_title.logo_reveal.elapsed_vblanks <
               kDurationVBlanks) {
            if (!advance_one()) {
                return fail("the 337-VBlank effect ended before its final update");
            }
        }
        if (!timing_valid || source_updates != kDurationVBlanks ||
            state_.pre_title.logo_reveal.elapsed_vblanks != 337U ||
            state_.pre_title.logo_reveal.effect_counter != -57 ||
            state_.pre_title.logo_reveal.eligible_vblanks != 245U ||
            state_.pre_title.logo_reveal.counter_step_count != 122U) {
            return fail("start, 337-VBlank duration, or every-other eligible counter cadence changed");
        }
        const double mean_iou = iou_sum / static_cast<double>(kSamples.size());
        if (mean_iou < kMinimumMeanIou) {
            all_samples_match = false;
        }
        const auto actual_path = output_directory / "actual.bmp";
        if (!final_image.save(QString::fromStdWString(actual_path.wstring()),
                              "BMP")) {
            return fail("could not save the completed-logo actual.bmp");
        }
        if (!all_samples_match) {
            return fail("phase cadence or GPGX foreground-mask similarity fell below its documented floor");
        }
        std::cout << "sega_logo_reveal_qa=passed samples=" << kSamples.size()
                  << " duration_vblanks=" << source_updates
                  << " eligible_vblanks="
                  << state_.pre_title.logo_reveal.eligible_vblanks
                  << " counter_steps="
                  << state_.pre_title.logo_reveal.counter_step_count
                  << " final_counter="
                  << state_.pre_title.logo_reveal.effect_counter
                  << " mean_mask_iou=" << mean_iou
                  << " min_mask_iou=" << minimum_iou
                  << " actual=" << output_directory.string() << '\n';
        return 0;
    }

    // Deterministic visual-audit entry point. The phase transitions and
    // opening frames are still driven by the converted source contracts;
    // this only exposes their existing Qt presentation as an image dump.
    int prepare_opening_dump(const std::uint32_t selection,
                             const bool use_source_timed_handoff = false) {
        host_frame_timer_.stop();
        opening_presentation_holds_enabled_ = false;
        if (selection > 2U) {
            std::cerr << "startup dump: selection must be 0, 1, or 2\n";
            return 3;
        }
        const auto advance_menu_input = [this](const std::uint8_t input) {
            advance_startup_integration(state_, input, startup_callbacks_);
            if (opening_tail_rotor_source_clock_override_.has_value()) {
                ++*opening_tail_rotor_source_clock_override_;
            }
        };
        constexpr std::uint32_t kMaxSetupFrames = 10000U;
        std::uint32_t setup_frames = 0U;
        while (state_.phase == StartupIntegrationPhase::pre_title) {
            if (setup_frames++ >= kMaxSetupFrames) {
                std::cerr << "startup dump: boot did not reach title\n";
                return 3;
            }
            advance_one_source_frame();
        }
        if (state_.phase != StartupIntegrationPhase::title_ready) {
            std::cerr << "startup dump: phase after boot="
                      << startup_integration_phase_name(state_.phase) << '\n';
            return 3;
        }

        while (state_.phase == StartupIntegrationPhase::title_ready) {
            if (setup_frames++ >= kMaxSetupFrames) {
                std::cerr << "startup dump: title did not accept Start\n";
                return 3;
            }
            pending_title_controller_word_ = static_cast<std::uint16_t>(
                static_cast<std::uint16_t>(kTitleStartButton) << 8U);
            advance_one_source_frame();
        }
        if (state_.phase != StartupIntegrationPhase::start_options_shell) {
            std::cerr << "startup dump: phase after title="
                      << startup_integration_phase_name(state_.phase) << '\n';
            return 3;
        }

        advance_menu_input(kStartupMenuA);
        if (state_.phase != StartupIntegrationPhase::joshua_archetype) {
            std::cerr << "startup dump: New Game did not reach archetype menu\n";
            return 3;
        }
        for (std::uint32_t index = 0U; index < selection; ++index) {
            advance_menu_input(kStartupMenuDown);
        }
        advance_menu_input(kStartupMenuA);
        if (use_source_timed_handoff) {
            opening_presentation_holds_enabled_ = true;
            while (state_.phase ==
                   StartupIntegrationPhase::joshua_archetype_exit_fade) {
                advance_one_source_frame();
            }
        } else {
            qa_finish_archetype_exit_fade();
        }
        if (state_.phase != StartupIntegrationPhase::opening_intro) {
            std::cerr << "startup dump: archetype did not start opening\n";
            return 3;
        }
        return 0;
    }

    int prepare_startup_menu_dump(const std::uint32_t selection,
                                  const bool leave_at_shell = false) {
        host_frame_timer_.stop();
        if (selection > 2U) {
            std::cerr << "startup dump: selection must be 0, 1, or 2\n";
            return 3;
        }
        constexpr std::uint32_t kMaxSetupFrames = 10000U;
        std::uint32_t setup_frames = 0U;
        while (state_.phase == StartupIntegrationPhase::pre_title) {
            if (setup_frames++ >= kMaxSetupFrames) {
                std::cerr << "startup dump: boot did not reach title\n";
                return 3;
            }
            advance_one_source_frame();
        }
        if (state_.phase != StartupIntegrationPhase::title_ready) {
            std::cerr << "startup dump: phase after boot="
                      << startup_integration_phase_name(state_.phase) << '\n';
            return 3;
        }
        while (state_.phase == StartupIntegrationPhase::title_ready) {
            if (setup_frames++ >= kMaxSetupFrames) {
                std::cerr << "startup dump: title did not accept Start\n";
                return 3;
            }
            pending_title_controller_word_ = static_cast<std::uint16_t>(
                static_cast<std::uint16_t>(kTitleStartButton) << 8U);
            advance_one_source_frame();
        }
        if (state_.phase != StartupIntegrationPhase::start_options_shell) {
            std::cerr << "startup dump: phase after title="
                      << startup_integration_phase_name(state_.phase) << '\n';
            return 3;
        }
        if (leave_at_shell) {
            if (selection != 0U) {
                std::cerr << "startup dump: shell stage only supports "
                             "selection 0\n";
                return 3;
            }
            return 0;
        }
        if (selection == 0U) {
            advance_one_source_frame();
            if (state_.phase != StartupIntegrationPhase::start_options) {
                std::cerr << "startup dump: Start Options did not reveal after "
                             "its source VBlank\n";
                return 3;
            }
            return 0;
        }
        advance_startup_integration(state_, kStartupMenuA, startup_callbacks_);
        if (state_.phase != StartupIntegrationPhase::joshua_archetype) {
            std::cerr << "startup dump: New Game did not reach archetype menu\n";
            return 3;
        }
        for (std::uint32_t index = 0U; index + 1U < selection; ++index) {
            advance_startup_integration(
                state_, kStartupMenuDown, startup_callbacks_);
        }
        return 0;
    }

    int dump_startup_scene(const std::string_view scene_name,
                           const std::uint32_t selection,
                           const std::uint32_t target_frame,
                           const std::filesystem::path& output_path) {
        if (scene_name != "start_options" &&
            scene_name != "start_options_shell" &&
            scene_name != "archetype" && scene_name != "opening") {
            std::cerr << "startup dump: unknown stage " << scene_name
                      << " (expected start_options, start_options_shell, "
                         "archetype, or opening)\n";
            return 3;
        }
        if (scene_name == "start_options" ||
            scene_name == "start_options_shell") {
            if (prepare_startup_menu_dump(
                    0U, scene_name == "start_options_shell") != 0) {
                return 3;
            }
            return write_startup_dump_image(
                scene_name, selection, target_frame, output_path);
        }
        if (scene_name == "archetype") {
            if (prepare_startup_menu_dump(selection + 1U) != 0) {
                return 3;
            }
            return write_startup_dump_image(
                scene_name, selection, target_frame, output_path);
        }
        if (prepare_opening_dump(selection) != 0) {
            return 3;
        }
        for (std::uint32_t frame = 0U; frame < target_frame; ++frame) {
            if (state_.phase != StartupIntegrationPhase::opening_intro) {
                std::cerr << "startup dump: opening ended before frame "
                          << target_frame << '\n';
                return 3;
            }
            advance_one_source_frame();
        }
        return write_startup_dump_image(
            scene_name, selection, target_frame, output_path);
    }

    // Render every opening frame from start to end-1 into one directory so
    // the conversion can be compared frame-by-frame against the 30fps
    // longplay dump instead of one frame at a time.
    int dump_opening_range(const std::uint32_t selection,
                           const std::uint32_t start, const std::uint32_t end,
                           const std::filesystem::path& output_directory) {
        if (prepare_opening_dump(selection) != 0) {
            return 3;
        }
        std::filesystem::create_directories(output_directory);
        std::ofstream boundary_log(output_directory / "boundaries.tsv");
        std::size_t next_boundary = 0U;
        for (std::uint32_t frame = 0U; frame < end; ++frame) {
            if (state_.phase != StartupIntegrationPhase::opening_intro) {
                std::cerr << "startup range dump: opening ended at frame "
                          << frame << '\n';
                return 3;
            }
            while (next_boundary < presentation_boundaries_.size()) {
                boundary_log << frame << '\t'
                             << presentation_boundaries_[next_boundary++]
                             << '\n';
            }
            if (frame >= start) {
                const auto scene = render_scene();
                const auto path = output_directory /
                                  ("frame-" + std::to_string(frame) + ".bmp");
                if (!scene.save(QString::fromStdWString(path.wstring()))) {
                    std::cerr << "startup range dump: could not write "
                              << path.string() << '\n';
                    return 3;
                }
            }
            advance_one_source_frame();
        }
        std::cout << "startup_range_dump=complete selection=" << selection
                  << " frames=" << start << '-' << end << " path="
                  << output_directory.string() << '\n';
        return 0;
    }

    // Full temporal capture for visual audits. This follows the ordinary
    // title -> Start Options -> New Game -> archetype -> opening -> field
    // route, retaining every complete 320x224 source frame in sequence.
    int dump_full_intro_capture(
        const std::uint32_t selection,
        const std::uint32_t title_idle_frames,
        const std::filesystem::path& output_directory) {
        host_frame_timer_.stop();
        if (selection > 2U || title_idle_frames > 10000U) {
            std::cerr << "full intro capture: archetype must be 0..2 and "
                         "title idle frames must be at most 10000\n";
            return 2;
        }

        std::filesystem::create_directories(output_directory);
        std::ofstream manifest(output_directory / "frames.tsv");
        std::ofstream boundaries(output_directory / "boundaries.tsv");
        if (!manifest || !boundaries) {
            std::cerr << "full intro capture: could not write audit logs in "
                      << output_directory.string() << '\n';
            return 3;
        }
        manifest << "clip_frame\tfile\tevent\tphase\tstartup_frame\t"
                    "title_scroll\tcircuit_phase\topening_frame\tstage\t"
                    "scene\tpalette_weight\tboundary_count\n";
        boundaries << "clip_frame\tboundary\n";

        std::uint32_t clip_frame = 0U;
        std::size_t next_boundary = 0U;
        const auto capture = [&](const std::string_view event) {
            const auto scene = render_scene();
            if (scene.size() != QSize(kSceneWidth, kSceneHeight)) {
                std::cerr << "full intro capture: non-full-screen image at "
                          << clip_frame << '\n';
                return false;
            }
            auto frame_name = std::to_string(clip_frame);
            if (frame_name.size() < 6U) {
                frame_name.insert(0U, 6U - frame_name.size(), '0');
            }
            const auto filename = "frame-" + frame_name + ".png";
            const auto path = output_directory / filename;
            if (!scene.save(QString::fromStdWString(path.wstring()))) {
                std::cerr << "full intro capture: could not write "
                          << path.string() << '\n';
                return false;
            }
            manifest << clip_frame << '\t' << filename << '\t' << event
                     << '\t' << startup_integration_phase_name(state_.phase)
                     << '\t' << state_.frame.frame_count << '\t'
                     << title_loop_.animation_timer.animation_offset << '\t'
                     << static_cast<unsigned>(title_loop_.circuit_lights.phase)
                     << '\t' << state_.opening_intro.source_frame << '\t'
                     << opening_intro_stage_name(state_.opening_intro.stage)
                     << '\t'
                     << opening_intro_scene_name(state_.opening_intro.scene)
                     << '\t'
                     << static_cast<unsigned>(
                            state_.opening_intro.scene_palette_weight)
                     << '\t' << presentation_boundaries_.size() << '\n';
            while (next_boundary < presentation_boundaries_.size()) {
                boundaries << clip_frame << '\t'
                           << presentation_boundaries_[next_boundary++] << '\n';
            }
            ++clip_frame;
            return static_cast<bool>(manifest) &&
                   static_cast<bool>(boundaries);
        };
        const auto fail = [&](const std::string_view reason) {
            std::cerr << "full intro capture: " << reason << '\n';
            return 3;
        };
        const auto hold = [&](const std::string_view event,
                              const std::uint32_t frame_count) {
            for (std::uint32_t frame = 0U; frame < frame_count; ++frame) {
                if (!capture(event)) {
                    return false;
                }
                advance_one_source_frame();
            }
            return true;
        };

        std::uint32_t boot_frames = 0U;
        while (state_.phase == StartupIntegrationPhase::pre_title) {
            if (boot_frames++ >= 10000U || !hold("pre_title", 1U)) {
                return fail("pre-title sequence did not reach the title");
            }
        }
        if (state_.phase != StartupIntegrationPhase::title_ready) {
            return fail("pre-title sequence reached an unexpected state");
        }

        if (!hold("title_idle", title_idle_frames)) {
            return fail("title did not remain active for the requested hold");
        }
        if (state_.phase != StartupIntegrationPhase::title_ready) {
            return fail("title left its interactive state before Start");
        }

        pending_title_controller_word_ = static_cast<std::uint16_t>(
            static_cast<std::uint16_t>(kTitleStartButton) << 8U);
        if (!capture("title_start_edge")) {
            return fail("could not capture the Start input frame");
        }
        advance_one_source_frame();
        std::uint32_t title_transition_frames = 0U;
        while (state_.phase == StartupIntegrationPhase::title_ready) {
            if (title_transition_frames++ >= 1000U ||
                !hold("title_start_transition", 1U)) {
                return fail("title transition did not reach Start Options");
            }
        }
        if (state_.phase != StartupIntegrationPhase::start_options_shell ||
            !capture("start_options_shell")) {
            return fail("title did not produce a clean Start Options shell");
        }
        advance_one_source_frame();
        if (state_.phase != StartupIntegrationPhase::start_options ||
            !hold("start_options_new_game", 30U)) {
            return fail("Start Options did not reveal the New Game row");
        }

        advance_startup_integration(state_, kStartupMenuA, startup_callbacks_);
        if (state_.phase != StartupIntegrationPhase::joshua_archetype) {
            return fail("New Game did not open archetype selection");
        }
        constexpr std::array<std::string_view, 3> kArchetypeNames{{
            "samurai", "decker", "gator_shaman"}};
        if (!hold("archetype_samurai", 30U)) {
            return fail("could not capture Samurai selection");
        }
        for (std::uint32_t index = 0U; index < selection; ++index) {
            advance_startup_integration(
                state_, kStartupMenuDown, startup_callbacks_);
            if (!hold(std::string("archetype_") +
                          std::string(kArchetypeNames[index + 1U]),
                      30U)) {
                return fail("could not capture archetype cursor movement");
            }
        }
        advance_startup_integration(state_, kStartupMenuA, startup_callbacks_);
        qa_finish_archetype_exit_fade();
        if (state_.phase != StartupIntegrationPhase::opening_intro) {
            return fail("selected archetype did not start the opening");
        }

        std::uint32_t opening_frames = 0U;
        while (state_.phase == StartupIntegrationPhase::opening_intro) {
            if (opening_frames++ >= 10000U || !hold("opening", 1U)) {
                return fail("opening did not reach the field handoff");
            }
        }
        if (state_.phase != StartupIntegrationPhase::field_ready ||
            !field_scene_runtime_.ready()) {
            return fail("opening did not publish a ready field session");
        }
        if (!hold("field_stable_hold", 120U)) {
            return fail("field did not survive the two-second post-intro hold");
        }

        manifest.flush();
        boundaries.flush();
        std::cout << "full_intro_capture=complete archetype="
                  << kArchetypeNames[selection]
                  << " opening_frames=" << state_.opening_intro.source_frame
                  << " captured_frames=" << clip_frame
                  << " path=" << output_directory.string() << '\n';
        return 0;
    }

    int run_opening_rotor_qa(
        const std::filesystem::path& output_directory) {
        constexpr std::uint32_t kSelection = 2U;
        constexpr std::uint32_t kFirstSampleFrame = 1827U;
        constexpr std::uint32_t kSampleInterval = 6U;
        constexpr std::size_t kPhaseCount = integration::kOpeningIntroPulsePhaseCount;
        constexpr std::size_t kSampleCount = kPhaseCount + 1U;
        constexpr auto kLastSampleFrame =
            kFirstSampleFrame +
            static_cast<std::uint32_t>(kPhaseCount) * kSampleInterval;

        if (prepare_opening_dump(kSelection) != 0) {
            return 3;
        }
        std::filesystem::create_directories(output_directory);
        std::ofstream trace(output_directory / "opening-rotor-qa.tsv");
        if (!trace) {
            std::cerr << "opening rotor QA: could not write trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        trace << "sample\topening_frame\tstage_frame\tphase\tdescriptor\t"
                 "scroll_x\tpulse_x\timage\n";

        std::array<QImage, kSampleCount> images{};
        std::array<std::uint32_t, kSampleCount> descriptors{};
        std::array<std::uint16_t, kSampleCount> phases{};
        std::array<std::int16_t, kSampleCount> scroll_offsets{};
        std::array<std::uint16_t, kSampleCount> pulse_frames{};
        std::size_t sample_index = 0U;
        const auto fail = [](const std::string_view reason) {
            std::cerr << "opening rotor QA: " << reason << '\n';
            return 3;
        };

        for (std::uint32_t frame = 0U; frame <= kLastSampleFrame; ++frame) {
            if (state_.phase != StartupIntegrationPhase::opening_intro) {
                return fail("opening ended before all rotor samples were captured");
            }
            if (sample_index < kSampleCount &&
                frame == kFirstSampleFrame +
                             static_cast<std::uint32_t>(sample_index) *
                                 kSampleInterval) {
                if (state_.opening_intro.scene != OpeningIntroScene::airport ||
                    state_.opening_intro.stage !=
                        OpeningIntroStage::stage_loop) {
                    std::cerr << "opening rotor QA: frame=" << frame
                              << " scene=" << opening_intro_scene_name(
                                     state_.opening_intro.scene)
                              << " stage=" << opening_intro_stage_name(
                                     state_.opening_intro.stage)
                              << " opening_frame="
                              << state_.opening_intro.source_frame << '\n';
                    return fail("rotor sample is outside the airport stage loop");
                }
                const auto& opening = state_.opening_intro;
                const auto& pulse = opening.stage_loop.pulse;
                const auto scene = render_scene();
                if (scene.size() != QSize(kSceneWidth, kSceneHeight)) {
                    return fail("renderer did not produce a full 320x224 frame");
                }
                const auto filename =
                    "rotor-phase-" + std::to_string(sample_index) + ".bmp";
                const auto path = output_directory / filename;
                if (!scene.save(QString::fromStdWString(path.wstring()))) {
                    return fail("could not save a full-screen phase image");
                }
                images[sample_index] = scene;
                descriptors[sample_index] = pulse.sprite_descriptor;
                phases[sample_index] = pulse.phase;
                scroll_offsets[sample_index] = opening.stage_loop.scroll.x_offset;
                pulse_frames[sample_index] = pulse.current_frame;
                trace << sample_index << '\t' << frame << '\t'
                      << opening.stage_loop.current_frame << '\t'
                      << pulse.phase << '\t' << pulse.sprite_descriptor << '\t'
                      << opening.stage_loop.scroll.x_offset << '\t'
                      << pulse.x_offset << '\t' << filename << '\n';
                ++sample_index;
            }
            if (frame < kLastSampleFrame) {
                advance_one_source_frame();
            }
        }
        if (sample_index != kSampleCount) {
            return fail("did not capture all seven cycle checkpoints");
        }
        const auto actual_path = output_directory / "actual.bmp";
        if (!images[0].save(QString::fromStdWString(actual_path.wstring())) ||
            QImage(QString::fromStdWString(actual_path.wstring())) != images[0]) {
            return fail("could not write the representative actual.bmp scene dump");
        }

        const auto& expected_descriptors =
            opening_intro_source_plan().pulse_descriptors;
        std::size_t first_phase = kPhaseCount;
        for (std::size_t phase = 0U; phase < kPhaseCount; ++phase) {
            if (expected_descriptors[phase] == descriptors[0]) {
                first_phase = phase;
                break;
            }
        }
        if (first_phase == kPhaseCount) {
            return fail("active sprite is not one of the six ROM phase assets");
        }
        for (std::size_t sample = 0U; sample < kSampleCount; ++sample) {
            const auto expected_phase = (first_phase + sample) % kPhaseCount;
            if (descriptors[sample] != expected_descriptors[expected_phase] ||
                phases[sample] !=
                    static_cast<std::uint16_t>((phases[0] + sample) %
                                               kPhaseCount) ||
                scroll_offsets[sample] != static_cast<std::int16_t>(
                    scroll_offsets[0] - static_cast<std::int16_t>(
                                            sample * kSampleInterval * 2U)) ||
                (sample != 0U && pulse_frames[sample] !=
                    static_cast<std::uint16_t>(pulse_frames[0] +
                                               sample * kSampleInterval))) {
                return fail("six-frame descriptor or two-pixel scroll cadence regressed");
            }
            if (sample > 0U && sample < kPhaseCount &&
                descriptors[sample] == descriptors[sample - 1U]) {
                return fail("two adjacent samples repeated a rotor phase");
            }
        }

        const auto shifted_difference_count =
            [](const QImage& first, const QImage& later, const int y_begin,
               const int y_end, const int left_shift) {
                int differences = 0;
                for (int y = y_begin; y < y_end; ++y) {
                    for (int x = left_shift; x < first.width(); ++x) {
                        if (first.pixel(x, y) != later.pixel(x - left_shift, y)) {
                            ++differences;
                        }
                    }
                }
                return differences;
            };
        for (std::size_t sample = 1U; sample < kPhaseCount; ++sample) {
            const auto rotor_differences = shifted_difference_count(
                images[sample - 1U], images[sample], 100, 112, 12);
            const auto body_differences = shifted_difference_count(
                images[sample - 1U], images[sample], 112, 176, 12);
            if (rotor_differences == 0 || body_differences != 0) {
                return fail("rotor strip did not change cleanly over a stable plane body");
            }
        }
        if (shifted_difference_count(images[0], images[kPhaseCount],
                                     100, 176, 72) != 0) {
            return fail("rotor and plane did not return to the same appearance after 36 frames");
        }

        trace << "result\t6 distinct ROM phases\t6-frame cadence\t"
                 "36-frame repeat\tplane body stable\n";
        std::cout << "opening_rotor_qa=passed phases=" << kPhaseCount
                  << " cadence=" << kSampleInterval
                  << " cycle=" << kPhaseCount * kSampleInterval
                  << " actual="
                  << actual_path.string()
                  << '\n';
        return 0;
    }

    int run_opening_tail_rotor_qa(
        const std::filesystem::path& output_directory) {
        constexpr std::uint32_t kSelection = 2U;
        constexpr int kTailWidth = 20;
        constexpr int kTailHeight = 17;
        constexpr int kTailImageX = 182;
        constexpr int kTailImageY = 30;
        constexpr int kDynamicPixels = 104;
        constexpr std::size_t kSamples = 5U;

        opening_tail_rotor_source_clock_override_ = source_frame_index_;
        if (prepare_opening_dump(kSelection) != 0) {
            return 3;
        }
        const auto fail = [](const std::string_view reason) {
            std::cerr << "opening tail rotor QA: " << reason << '\n';
            return 3;
        };
        std::uint32_t setup_frames = 0U;
        while (state_.phase == StartupIntegrationPhase::opening_intro &&
               (state_.opening_intro.scene != OpeningIntroScene::airport ||
                state_.opening_intro.stage != OpeningIntroStage::stage_loop)) {
            if (setup_frames++ >= 10000U) {
                return fail("airport stage loop did not begin");
            }
            advance_one_source_frame();
        }
        if (state_.phase != StartupIntegrationPhase::opening_intro ||
            state_.opening_intro.scene != OpeningIntroScene::airport ||
            state_.opening_intro.stage != OpeningIntroStage::stage_loop) {
            return fail("tail rotor QA did not reach the airport stage loop");
        }

        std::filesystem::create_directories(output_directory);
        std::ofstream trace(output_directory / "opening-tail-rotor-qa.tsv");
        if (!trace) {
            return fail("could not write the frame trace");
        }
        trace << "sample\tglobal_source_frame\topening_source_frame\t"
                 "phase\tscroll_x\troi_x\troi_y\tchanged_pixels\timage\n";

        struct Sample {
            QImage image;
            std::uint32_t source_frame = 0U;
            std::uint64_t global_source_frame = 0U;
            std::uint8_t phase = 0U;
            std::int16_t scroll_x = 0;
            int roi_x = 0;
            int roi_y = 0;
            std::string filename;
        };
        std::array<Sample, kSamples> samples{};
        const auto* plane_record =
            state_.asset_catalog.catalog.find("intro.aircraft.plane.a");
        if (plane_record == nullptr) {
            return fail("Plane-A catalog origin is missing");
        }
        constexpr std::array<QRgb, 3U> kTailPaletteColors{{
            qRgb(0, 0, 0), qRgb(0, 0, 65), qRgb(0, 0, 32)}};
        constexpr std::array<std::array<int, 3U>, 3U> kPhaseColorCounts{{
            {{42, 30, 32}}, {{32, 42, 30}}, {{30, 32, 42}}}};
        for (std::size_t phase = 0U;
             phase < kOpeningTailRotorPalettePhaseCount; ++phase) {
            const auto alias = "intro.aircraft.tail_rotor.phase." +
                               std::to_string(phase);
            const auto asset = draw_asset_cache_.find(alias);
            if (asset == draw_asset_cache_.end() ||
                asset->second.size() != QSize(kTailWidth, kTailHeight)) {
                return fail("a named 20x17 tail-fan phase asset is missing");
            }
            std::array<int, 3U> color_counts{};
            int opaque_pixels = 0;
            for (int y = 0; y < kTailHeight; ++y) {
                for (int x = 0; x < kTailWidth; ++x) {
                    const auto pixel = asset->second.pixel(x, y);
                    if (qAlpha(pixel) == 0) {
                        continue;
                    }
                    ++opaque_pixels;
                    const auto color = qRgb(qRed(pixel), qGreen(pixel),
                                            qBlue(pixel));
                    const auto found = std::find(kTailPaletteColors.begin(),
                                                 kTailPaletteColors.end(),
                                                 color);
                    if (found == kTailPaletteColors.end()) {
                        return fail("tail-fan asset color is outside ROM CRAM words 17..19");
                    }
                    ++color_counts[static_cast<std::size_t>(
                        found - kTailPaletteColors.begin())];
                }
            }
            if (opaque_pixels != kDynamicPixels ||
                color_counts != kPhaseColorCounts[phase]) {
                return fail("tail-fan asset pixels do not match the ROM palette phase");
            }
        }
        const auto tail_roi_on_screen = [&] {
            const auto point = opening_intro_aircraft_plane_draw_point(
                state_.opening_intro.stage_loop.scroll.x_offset);
            const auto left = point.x + plane_record->origin_x + kTailImageX;
            const auto top = point.y + plane_record->origin_y + kTailImageY;
            return left >= 0 && top >= 0 && left + kTailWidth <= kSceneWidth &&
                   top + kTailHeight <= kSceneHeight;
        };
        setup_frames = 0U;
        while (!tail_roi_on_screen()) {
            if (setup_frames++ >= 1000U ||
                state_.phase != StartupIntegrationPhase::opening_intro ||
                state_.opening_intro.scene != OpeningIntroScene::airport ||
                state_.opening_intro.stage != OpeningIntroStage::stage_loop) {
                const auto point = opening_intro_aircraft_plane_draw_point(
                    state_.opening_intro.stage_loop.scroll.x_offset);
                std::cerr << "opening tail rotor QA: source_frame="
                          << state_.opening_intro.source_frame
                          << " stage_frame=" << state_.opening_intro.stage_loop_frame
                          << " scroll_x="
                          << state_.opening_intro.stage_loop.scroll.x_offset
                          << " fan_left="
                          << point.x + plane_record->origin_x + kTailImageX
                          << '\n';
                return fail("tail-fan crop did not enter the viewport");
            }
            advance_one_source_frame();
        }
        const auto initial_phase = state_.opening_intro.stage_loop
                                       .tail_rotor_palette_phase;
        const auto capture = [&](const std::size_t index,
                                 const std::string& filename) {
            auto& sample = samples[index];
            sample.image = render_scene();
            if (sample.image.size() != QSize(kSceneWidth, kSceneHeight)) {
                return false;
            }
            const auto& opening = state_.opening_intro;
            const auto plane = opening_intro_aircraft_plane_draw_point(
                opening.stage_loop.scroll.x_offset);
            sample.source_frame = opening.source_frame;
            sample.global_source_frame =
                opening_tail_rotor_source_clock_override_.value_or(
                    source_frame_index_);
            sample.phase =
                opening.stage_loop.tail_rotor_palette_phase;
            sample.scroll_x = opening.stage_loop.scroll.x_offset;
            sample.roi_x = plane.x + plane_record->origin_x + kTailImageX;
            sample.roi_y = plane.y + plane_record->origin_y + kTailImageY;
            sample.filename = filename;
            if (sample.roi_x < 0 || sample.roi_y < 0 ||
                sample.roi_x + kTailWidth > sample.image.width() ||
                sample.roi_y + kTailHeight > sample.image.height()) {
                return false;
            }
            const auto path = output_directory / filename;
            return sample.image.save(
                QString::fromStdWString(path.wstring()));
        };
        const auto initial_filename =
            "tail-phase-" + std::to_string(initial_phase) + "-entry.bmp";
        if (!capture(0U, initial_filename)) {
            return fail("could not capture a full-screen tail-fan phase");
        }

        std::array<std::uint64_t, 4U> transition_frames{};
        for (std::size_t transition = 0U; transition < 4U; ++transition) {
            const auto prior_phase = state_.opening_intro.stage_loop
                                         .tail_rotor_palette_phase;
            const auto expected_phase = static_cast<std::uint8_t>(
                (prior_phase + 1U) % kOpeningTailRotorPalettePhaseCount);
            bool advanced = false;
            for (std::uint32_t elapsed = 0U; elapsed < 8U; ++elapsed) {
                advance_one_source_frame();
                if (state_.phase != StartupIntegrationPhase::opening_intro ||
                    state_.opening_intro.scene != OpeningIntroScene::airport ||
                    state_.opening_intro.stage != OpeningIntroStage::stage_loop) {
                    return fail("airport stage ended before a full palette cycle");
                }
                if (state_.opening_intro.stage_loop.tail_rotor_palette_phase !=
                    prior_phase) {
                    advanced = true;
                    break;
                }
            }
            if (!advanced || state_.opening_intro.stage_loop
                                 .tail_rotor_palette_phase != expected_phase) {
                return fail("Lua phase did not advance within eight source frames");
            }
            const auto source_frame =
                opening_tail_rotor_source_clock_override_.value_or(
                    source_frame_index_);
            if ((source_frame & 7U) != 0U) {
                return fail("palette phase changed away from FFDF88 & 7 == 0");
            }
            transition_frames[transition] = source_frame;
            if (transition > 0U &&
                transition_frames[transition] -
                        transition_frames[transition - 1U] != 8U) {
                return fail("three-color phases did not hold for eight VBlanks");
            }
            const auto name = "tail-phase-" +
                              std::to_string(expected_phase) + "-transition-" +
                              std::to_string(transition + 1U) + ".bmp";
            if (!capture(transition + 1U, name)) {
                return fail("could not save a full-screen palette checkpoint");
            }
        }
        if (transition_frames[3] - transition_frames[0] != 24U ||
            samples[0].phase != initial_phase ||
            samples[1].phase != static_cast<std::uint8_t>(
                (initial_phase + 1U) % kOpeningTailRotorPalettePhaseCount) ||
            samples[2].phase != static_cast<std::uint8_t>(
                (initial_phase + 2U) % kOpeningTailRotorPalettePhaseCount) ||
            samples[3].phase != initial_phase ||
            samples[4].phase != samples[1].phase) {
            return fail("three palette phases did not repeat after 24 VBlanks");
        }

        const auto roi_differences = [&](const Sample& first,
                                         const Sample& later) {
            int differences = 0;
            for (int y = 0; y < kTailHeight; ++y) {
                for (int x = 0; x < kTailWidth; ++x) {
                    if (first.image.pixel(first.roi_x + x,
                                          first.roi_y + y) !=
                        later.image.pixel(later.roi_x + x,
                                          later.roi_y + y)) {
                        ++differences;
                    }
                }
            }
            return differences;
        };
        for (std::size_t index = 1U; index < kSamples; ++index) {
            const auto changed = roi_differences(samples[index - 1U],
                                                 samples[index]);
            trace << index << '\t' << samples[index].global_source_frame
                  << '\t' << samples[index].source_frame << '\t'
                  << static_cast<unsigned>(samples[index].phase) << '\t'
                  << samples[index].scroll_x << '\t' << samples[index].roi_x
                  << '\t' << samples[index].roi_y << '\t' << changed << '\t'
                  << samples[index].filename << '\n';
            if (changed != kDynamicPixels) {
                return fail("each palette step must change exactly 104 fan pixels");
            }
        }
        if (roi_differences(samples[0], samples[3]) != 0 ||
            roi_differences(samples[1], samples[4]) != 0) {
            return fail("tail-fan pixels did not return exactly with their phase");
        }
        trace << "0\t" << samples[0].global_source_frame << '\t'
              << samples[0].source_frame << '\t'
              << static_cast<unsigned>(samples[0].phase) << '\t'
              << samples[0].scroll_x << '\t' << samples[0].roi_x << '\t'
              << samples[0].roi_y << "\t0\t" << samples[0].filename << '\n';

        const auto actual_path = output_directory / "actual.bmp";
        if (!samples[0].image.save(
                QString::fromStdWString(actual_path.wstring())) ||
            QImage(QString::fromStdWString(actual_path.wstring())) !=
                samples[0].image) {
            return fail("could not write the representative actual.bmp scene dump");
        }
        std::cout << "opening_tail_rotor_qa=passed phases=3 cadence=8"
                     " cycle=24 changed_pixels=104 actual="
                  << actual_path.string() << '\n';
        return 0;
    }

    int run_opening_landing_qa(
        const std::filesystem::path& output_directory) {
        constexpr std::uint32_t kSelection = 2U;
        // The scripted QA advances the opening state directly, so supply the
        // same deterministic source clock used by the rotor QA instead of
        // leaving the host's live-window frame counter frozen at zero.
        opening_tail_rotor_source_clock_override_ = source_frame_index_;
        constexpr std::array<std::uint16_t, 20> kElapsedCheckpoints{{
            225U, 549U, 550U, 585U, 586U, 612U, 675U, 676U, 732U, 747U,
            748U, 765U, 766U, 792U, 801U, 802U, 819U, 820U, 821U, 852U}};

        if (prepare_opening_dump(kSelection) != 0) {
            return 3;
        }
        std::filesystem::create_directories(output_directory);
        std::ofstream trace(output_directory / "opening-landing-qa.tsv");
        if (!trace) {
            std::cerr << "opening landing QA: could not write trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        trace << "elapsed\topening_frame\tstage_loop_frame\tphase\t"
                 "next_event\tx_accumulator\ty_accumulator\tscreen_y\t"
                 "descriptor_variant\trequest_x\trequest_y\timage\n";

        std::array<QImage, kElapsedCheckpoints.size()> images{};
        std::array<OpeningIntroSpriteRequest, kElapsedCheckpoints.size()>
            requests{};
        std::array<bool, kElapsedCheckpoints.size()> has_request{};
        std::size_t sample_index = 0U;
        const auto fail = [](const std::string_view reason) {
            std::cerr << "opening landing QA: " << reason << '\n';
            return 3;
        };
        constexpr std::uint32_t kMaxFramesAfterSelection = 10000U;
        for (std::uint32_t frame = 0U;
             frame < kMaxFramesAfterSelection &&
             sample_index < kElapsedCheckpoints.size(); ++frame) {
            if (state_.phase != StartupIntegrationPhase::opening_intro) {
                return fail("opening ended before all landing checkpoints");
            }
            const auto& opening = state_.opening_intro;
            if (opening.scene == OpeningIntroScene::airport &&
                opening.stage == OpeningIntroStage::stage_loop) {
                const auto& landing = opening.stage_loop.landing;
                const auto elapsed = static_cast<std::uint16_t>(
                    landing.current_frame - landing.animation_start_frame);
                if (elapsed == kElapsedCheckpoints[sample_index]) {
                    const auto scene = render_scene();
                    if (scene.size() != QSize(kSceneWidth, kSceneHeight)) {
                        return fail("renderer did not produce a full 320x224 frame");
                    }
                    const auto filename = "landing-elapsed-" +
                                          std::to_string(elapsed) + ".bmp";
                    const auto path = output_directory / filename;
                    if (!scene.save(QString::fromStdWString(path.wstring()))) {
                        return fail("could not save a full-screen landing frame");
                    }
                    images[sample_index] = scene;
                    const auto movement = std::find_if(
                        opening_sprites_.rbegin(), opening_sprites_.rend(),
                        [](const OpeningIntroSpriteRequest& request) {
                            return opening_intro_sprite_group(
                                       request.sprite_descriptor)
                                       .family ==
                                   OpeningIntroSpriteFamily::aircraft_movement;
                        });
                    if (movement != opening_sprites_.rend()) {
                        requests[sample_index] = *movement;
                        has_request[sample_index] = true;
                    }
                    const auto base_y = static_cast<std::uint16_t>(
                        landing.y_accumulator >> 8U);
                    const auto screen_y = static_cast<std::uint16_t>(
                        base_y + 0x28U);
                    const auto variant = has_request[sample_index]
                        ? opening_intro_sprite_group(
                              requests[sample_index].sprite_descriptor)
                              .variant
                        : 0xFFU;
                    trace << elapsed << '\t' << opening.source_frame << '\t'
                          << opening.stage_loop_frame << '\t'
                          << landing.phase << '\t' << landing.next_event_frame
                          << '\t' << landing.x_accumulator << '\t'
                          << landing.y_accumulator << '\t' << screen_y << '\t'
                          << static_cast<unsigned>(variant) << '\t'
                          << (has_request[sample_index]
                                  ? requests[sample_index].x
                                  : 0xFFFFU)
                          << '\t'
                          << (has_request[sample_index]
                                  ? requests[sample_index].y
                                  : 0xFFFFU)
                          << '\t' << filename << '\n';
                    ++sample_index;
                }
            }
            if (sample_index < kElapsedCheckpoints.size()) {
                advance_one_source_frame();
            }
        }
        if (sample_index != kElapsedCheckpoints.size()) {
            return fail("did not capture every event and threshold checkpoint");
        }

        constexpr std::array<std::uint8_t, 5> kExpectedVariants{{
            0U, 0U, 0U, 1U, 0U}};
        constexpr std::array<std::size_t, 5> kVariantSampleIndices{{
            2U, 5U, 8U, 13U, 19U}};
        for (std::size_t sample = 0U;
             sample < kVariantSampleIndices.size(); ++sample) {
            const auto index = kVariantSampleIndices[sample];
            if (!has_request[index]) {
                return fail("landing sprite is absent at an active checkpoint");
            }
            const auto group = opening_intro_sprite_group(
                requests[index].sprite_descriptor);
            if (group.family != OpeningIntroSpriteFamily::aircraft_movement ||
                group.variant != kExpectedVariants[sample]) {
                return fail("sprite selection does not follow the ROM Y window");
            }
        }
        if (has_request[0] || has_request[1] ||
            !images.back().save(QString::fromStdWString(
                (output_directory / "actual.bmp").wstring())) ||
            QImage(QString::fromStdWString(
                (output_directory / "actual.bmp").wstring())) != images.back()) {
            return fail("lead-in clearing or actual.bmp verification failed");
        }

        // [C] 0x5B08E keeps rotating CRAM entries 17..19 every eight VBlanks;
        // 0x5B1B6 continues to draw the landed 0x1DF3F4 sprite with palette
        // line 1 (0x2000). Its 24x8 base art uses entries 18/19 in 15 top-row
        // rotor pixels (nine blue-73 and six blue-36), so all 15 must change
        // at each phase boundary while the landed body stays in place.
        constexpr int kRooftopRotorWidth = 24;
        constexpr int kRooftopRotorHeight = 8;
        constexpr int kRooftopRotorDynamicPixels = 15;
        constexpr std::uint32_t kRooftopRotorFramesPerPalettePhase = 8U;
        const auto* base_movement_record =
            state_.asset_catalog.catalog.find(
                "intro.sprites.aircraft.movement.0.0");
        const auto base_movement_asset = draw_asset_cache_.find(
            "intro.sprites.aircraft.movement.0.0");
        const auto& landed_request = requests.back();
        if (!has_request.back() || base_movement_record == nullptr ||
            base_movement_asset == draw_asset_cache_.end() ||
            base_movement_asset->second.size() !=
                QSize(kRooftopRotorWidth, kRooftopRotorHeight)) {
            return fail("settled rooftop movement sprite asset is unavailable");
        }
        const auto movement_group = opening_intro_sprite_group(
            landed_request.sprite_descriptor);
        if (movement_group.family !=
                OpeningIntroSpriteFamily::aircraft_movement ||
            movement_group.variant != 0U) {
            return fail("settled rooftop sprite did not retain the ROM base art");
        }
        const auto movement_point = opening_intro_sat_draw_point(
            landed_request.x, landed_request.y,
            base_movement_record->origin_x,
            base_movement_record->origin_y);
        if (movement_point.x < 0 || movement_point.y < 0 ||
            movement_point.x + kRooftopRotorWidth > images.back().width() ||
            movement_point.y + kRooftopRotorHeight > images.back().height()) {
            return fail("settled rooftop sprite is outside the captured scene");
        }
        constexpr std::array<QRgb, 2U> kSourceRotorColors{{
            qRgb(0, 0, 65), qRgb(0, 0, 32)}};
        std::array<int, kSourceRotorColors.size()> rotor_color_counts{};
        for (int y = 0; y < kRooftopRotorHeight; ++y) {
            for (int x = 0; x < kRooftopRotorWidth; ++x) {
                const auto color = qRgb(
                    qRed(base_movement_asset->second.pixel(x, y)),
                    qGreen(base_movement_asset->second.pixel(x, y)),
                    qBlue(base_movement_asset->second.pixel(x, y)));
                const auto found = std::find(kSourceRotorColors.begin(),
                                             kSourceRotorColors.end(), color);
                if (found != kSourceRotorColors.end()) {
                    ++rotor_color_counts[static_cast<std::size_t>(
                        found - kSourceRotorColors.begin())];
                }
            }
        }
        if (rotor_color_counts != std::array<int, 2U>{{9, 6}}) {
            return fail("base rooftop rotor pixels do not match ROM CRAM entries 18/19");
        }
        const auto rooftop_palette_matches =
            [&](const QImage& image, const std::uint8_t phase) {
                int checked_pixels = 0;
                for (int y = 0; y < kRooftopRotorHeight; ++y) {
                    for (int x = 0; x < kRooftopRotorWidth; ++x) {
                        const auto asset_pixel =
                            base_movement_asset->second.pixel(x, y);
                        const auto source_color = qRgb(
                            qRed(asset_pixel), qGreen(asset_pixel),
                            qBlue(asset_pixel));
                        QRgb expected_color = source_color;
                        if (source_color == kSourceRotorColors[0]) {
                            expected_color = phase == 0U
                                ? kSourceRotorColors[0]
                                : (phase == 1U ? kSourceRotorColors[1]
                                               : qRgb(0, 0, 0));
                        } else if (source_color == kSourceRotorColors[1]) {
                            expected_color = phase == 0U
                                ? kSourceRotorColors[1]
                                : (phase == 1U ? qRgb(0, 0, 0)
                                               : kSourceRotorColors[0]);
                        } else {
                            continue;
                        }
                        ++checked_pixels;
                        const auto actual_color = qRgb(
                            qRed(image.pixel(movement_point.x + x,
                                             movement_point.y + y)),
                            qGreen(image.pixel(movement_point.x + x,
                                               movement_point.y + y)),
                            qBlue(image.pixel(movement_point.x + x,
                                              movement_point.y + y)));
                        if (actual_color != expected_color) {
                            std::cerr << "opening landing rotor pixel mismatch: phase="
                                      << static_cast<unsigned>(phase)
                                      << " local=" << x << ',' << y
                                      << " source=0x" << std::hex
                                      << source_color << " expected=0x"
                                      << expected_color << " actual=0x"
                                      << actual_color << std::dec << '\n';
                            return false;
                        }
                    }
                }
                return checked_pixels == kRooftopRotorDynamicPixels;
            };

        std::ofstream rotor_trace(
            output_directory / "opening-rooftop-rotor-qa.tsv");
        if (!rotor_trace) {
            return fail("could not write the rooftop rotor phase trace");
        }
        rotor_trace << "global_source_frame\tphase\tchanged_pixels\timage\n";
        const auto source_clock = [this] {
            return opening_tail_rotor_source_clock_override_.value_or(
                source_frame_index_);
        };
        const auto initial_phase = state_.opening_intro.stage_loop
                                       .tail_rotor_palette_phase;
        const auto capture_rooftop_rotor_phase =
            [&](const std::uint8_t phase, QImage& image,
                std::string& filename) {
                image = render_scene();
                filename = "rooftop-rotor-phase-" +
                           std::to_string(phase) + ".bmp";
                return image.size() == QSize(kSceneWidth, kSceneHeight) &&
                       image.save(QString::fromStdWString(
                           (output_directory / filename).wstring()));
            };
        QImage first_rooftop_phase;
        std::string first_rooftop_filename;
        if (!capture_rooftop_rotor_phase(
                initial_phase, first_rooftop_phase,
                first_rooftop_filename)) {
            return fail("could not capture the landed rooftop rotor phase");
        }
        if (!rooftop_palette_matches(first_rooftop_phase, initial_phase)) {
            return fail("initial rooftop rotor colors do not match the Lua palette phase");
        }
        rotor_trace << source_clock() << '\t'
                    << static_cast<unsigned>(initial_phase) << "\t0\t"
                    << first_rooftop_filename << '\n';

        auto prior_phase = initial_phase;
        auto prior_source_frame = source_clock();
        auto prior_image = first_rooftop_phase;
        for (std::size_t transition = 0U; transition <
             kOpeningTailRotorPalettePhaseCount; ++transition) {
            bool advanced = false;
            for (std::uint32_t elapsed = 0U; elapsed <
                 kRooftopRotorFramesPerPalettePhase; ++elapsed) {
                advance_one_source_frame();
                if (state_.phase != StartupIntegrationPhase::opening_intro ||
                    state_.opening_intro.scene != OpeningIntroScene::airport ||
                    state_.opening_intro.stage != OpeningIntroStage::stage_loop) {
                    return fail("airport scene ended before the rooftop rotor cycle");
                }
                if (state_.opening_intro.stage_loop.tail_rotor_palette_phase !=
                    prior_phase) {
                    advanced = true;
                    break;
                }
            }
            const auto phase = state_.opening_intro.stage_loop
                                   .tail_rotor_palette_phase;
            const auto source_frame = source_clock();
            const auto expected_interval = transition == 0U
                ? kRooftopRotorFramesPerPalettePhase -
                      static_cast<std::uint32_t>(
                          prior_source_frame %
                          kRooftopRotorFramesPerPalettePhase)
                : kRooftopRotorFramesPerPalettePhase;
            if (!advanced || phase != static_cast<std::uint8_t>(
                    (prior_phase + 1U) %
                    kOpeningTailRotorPalettePhaseCount) ||
                source_frame - prior_source_frame !=
                    expected_interval) {
                return fail("landed rotor phase did not advance every eight source frames");
            }
            const auto current_request = std::find_if(
                opening_sprites_.rbegin(), opening_sprites_.rend(),
                [](const OpeningIntroSpriteRequest& request) {
                    return opening_intro_sprite_group(
                               request.sprite_descriptor)
                               .family ==
                           OpeningIntroSpriteFamily::aircraft_movement;
                });
            if (current_request == opening_sprites_.rend() ||
                current_request->x != landed_request.x ||
                current_request->y != landed_request.y) {
                return fail("landed helicopter moved during its rotor cycle");
            }
            QImage current_image;
            std::string filename;
            if (!capture_rooftop_rotor_phase(phase, current_image,
                                             filename)) {
                return fail("could not capture a rooftop rotor phase image");
            }
            if (!rooftop_palette_matches(current_image, phase)) {
                return fail("rooftop blade colors do not match the rotated ROM CRAM entries");
            }
            int changed_pixels = 0;
            for (int y = 0; y < kRooftopRotorHeight; ++y) {
                for (int x = 0; x < kRooftopRotorWidth; ++x) {
                    if (prior_image.pixel(movement_point.x + x,
                                          movement_point.y + y) !=
                        current_image.pixel(movement_point.x + x,
                                            movement_point.y + y)) {
                        ++changed_pixels;
                    }
                }
            }
            rotor_trace << source_frame << '\t'
                        << static_cast<unsigned>(phase) << '\t'
                        << changed_pixels << '\t' << filename << '\n';
            if (changed_pixels != kRooftopRotorDynamicPixels) {
                return fail("each CRAM phase must rotate exactly 15 landed-rotor pixels");
            }
            if (transition + 1U ==
                kOpeningTailRotorPalettePhaseCount &&
                (phase != initial_phase ||
                 current_image.copy(movement_point.x, movement_point.y,
                                    kRooftopRotorWidth,
                                    kRooftopRotorHeight) !=
                     first_rooftop_phase.copy(
                         movement_point.x, movement_point.y,
                         kRooftopRotorWidth, kRooftopRotorHeight))) {
                return fail("landed rotor artwork did not repeat after 24 VBlanks");
            }
            prior_phase = phase;
            prior_source_frame = source_frame;
            prior_image = std::move(current_image);
        }
        trace << "result\t20 full-screen checkpoints\tROM Y-window variants\t"
                 "lead-in clear\tactual.bmp readback\t"
                 "rooftop rotor: 15 pixels/eight VBlanks/24-frame repeat\n";
        std::cout << "opening_landing_qa=passed checkpoints="
                  << kElapsedCheckpoints.size() << " actual="
                  << (output_directory / "actual.bmp").string()
                  << " rooftop_rotor_pixels="
                  << kRooftopRotorDynamicPixels << " rotor_trace="
                  << (output_directory / "opening-rooftop-rotor-qa.tsv").string()
                  << '\n';
        return 0;
    }

    int run_opening_wilderness_pan_qa(
        const std::filesystem::path& output_directory) {
        constexpr std::uint32_t kSelection = 2U;
        constexpr std::uint16_t kPanFrames = 0x0040U;
        constexpr std::size_t kMinimumBodyPixelMatches = 1400U;
        constexpr std::string_view kMapRightAlias =
            "intro.sprites.ambush.map.right.2.0";

        if (prepare_opening_dump(kSelection) != 0) {
            return 3;
        }
        std::filesystem::create_directories(output_directory);
        std::ofstream trace(output_directory / "opening-wilderness-pan-qa.tsv");
        if (!trace) {
            std::cerr << "opening wilderness pan QA: could not write trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        trace << "sample\tpan_frame\topening_frame\tx_scroll\ty_scroll\t"
                 "head_x\thead_y\tx_relative\ty_relative\t"
                 "body_pixel_matches\timage\n";

        const auto fail = [](const std::string_view reason) {
            std::cerr << "opening wilderness pan QA: " << reason << '\n';
            return 3;
        };
        constexpr std::uint32_t kMaxFramesToPan = 4000U;
        std::uint32_t frames_to_pan = 0U;
        while (state_.phase == StartupIntegrationPhase::opening_intro &&
               (state_.opening_intro.scene != OpeningIntroScene::wilderness ||
                state_.opening_intro.stage !=
                    OpeningIntroStage::stage2_first_loop)) {
            if (frames_to_pan++ >= kMaxFramesToPan) {
                return fail("did not reach the source wilderness pan loop");
            }
            advance_one_source_frame();
        }
        if (state_.phase != StartupIntegrationPhase::opening_intro ||
            state_.opening_intro.scene != OpeningIntroScene::wilderness ||
            state_.opening_intro.stage !=
                OpeningIntroStage::stage2_first_loop) {
            return fail("opening ended before the wilderness pan loop");
        }

        const auto* map_record =
            state_.asset_catalog.catalog.find(std::string(kMapRightAlias));
        const auto map_image = draw_asset_cache_.find(std::string(kMapRightAlias));
        if (map_record == nullptr || map_image == draw_asset_cache_.end() ||
            map_image->second.isNull()) {
            return fail("the named wilderness body asset is missing");
        }
        std::size_t colored_body_pixels = 0U;
        for (int y = 0; y < map_image->second.height(); ++y) {
            for (int x = 0; x < map_image->second.width(); ++x) {
                const auto color = map_image->second.pixelColor(x, y);
                if (color.alpha() != 0 &&
                    (color.red() != 0 || color.green() != 0 ||
                     color.blue() != 0)) {
                    ++colored_body_pixels;
                }
            }
        }
        // The persistent sequence at 0x5A252 first consumes its four records
        // from 0x5A398; only its stage-4 event at 0x5A2D0 writes line 1 to
        // 0xEEE. This first-loop pan check precedes that event, so validate
        // the source body pixels here and leave hit-palette timing to the
        // dedicated ambush-flash QA [C].
        if (colored_body_pixels < kMinimumBodyPixelMatches) {
            return fail("the source body art is not fully visible for pixel checks");
        }

        constexpr std::array<std::uint16_t, 3> kSamples{{0U, 32U, 64U}};
        constexpr std::array<std::string_view, 3> kNames{{
            "pan-start", "pan-midpoint", "pan-settled"}};
        for (std::size_t sample = 0U; sample < kSamples.size(); ++sample) {
            const auto pan_frame = kSamples[sample];
            if (sample != 0U) {
                const auto previous_frame = kSamples[sample - 1U];
                for (auto frame = previous_frame; frame < pan_frame; ++frame) {
                    advance_one_source_frame();
                    if (state_.phase !=
                            StartupIntegrationPhase::opening_intro ||
                        state_.opening_intro.scene !=
                            OpeningIntroScene::wilderness ||
                        state_.opening_intro.stage !=
                            OpeningIntroStage::stage2_first_loop) {
                        return fail("wilderness pan left its source loop early");
                    }
                }
            }

            const auto& opening = state_.opening_intro;
            const auto x_relative =
                static_cast<std::int32_t>(opening.stage2.x_phase) -
                static_cast<std::int32_t>(opening.stage2.x_offset);
            const auto y_relative =
                static_cast<std::int32_t>(opening.stage2.y_phase) +
                static_cast<std::int32_t>(opening.stage2.y_offset);
            if (x_relative != 0x0178 || y_relative != 0x00D1 ||
                opening.stage2.x_offset !=
                    static_cast<std::int16_t>(-0x0040 + pan_frame) ||
                opening.stage2.x_phase !=
                    static_cast<std::uint16_t>(0x0138U + pan_frame)) {
                return fail("plane scroll and head SAT coordinates diverged from the ROM pan");
            }

            const auto scene = render_scene();
            if (scene.size() != QSize(kSceneWidth, kSceneHeight)) {
                return fail("renderer did not produce a full 320x224 frame");
            }
            std::size_t body_matches = 0U;
            const auto body_x = map_record->origin_x +
                                opening.stage2.x_offset;
            const auto body_y = map_record->origin_y -
                                opening.stage2.y_offset;
            for (int y = 0; y < map_image->second.height(); ++y) {
                for (int x = 0; x < map_image->second.width(); ++x) {
                    const auto expected = map_image->second.pixelColor(x, y);
                    if (expected.alpha() == 0 ||
                        (expected.red() == 0 && expected.green() == 0 &&
                         expected.blue() == 0)) {
                        continue;
                    }
                    const auto screen_x = body_x + x;
                    const auto screen_y = body_y + y;
                    if (screen_x >= 0 && screen_x < scene.width() &&
                        screen_y >= 0 && screen_y < scene.height() &&
                        scene.pixelColor(screen_x, screen_y) == expected) {
                        ++body_matches;
                    }
                }
            }
            if (body_matches < kMinimumBodyPixelMatches) {
                std::cerr << "opening wilderness pan QA: sample="
                          << kNames[sample] << " scroll="
                          << opening.stage2.x_offset << ','
                          << opening.stage2.y_offset << " body matches="
                          << body_matches << '/' << colored_body_pixels << '\n';
                return fail("name-table body pixels did not follow the source scroll");
            }

            const auto filename = std::string(kNames[sample]) + ".bmp";
            if (!scene.save(QString::fromStdWString(
                    (output_directory / filename).wstring()))) {
                return fail("could not save a full-screen pan checkpoint");
            }
            trace << kNames[sample] << '\t' << pan_frame << '\t'
                  << opening.source_frame << '\t'
                  << opening.stage2.x_offset << '\t'
                  << opening.stage2.y_offset << '\t'
                  << opening.stage2.x_phase << '\t'
                  << opening.stage2.y_phase << '\t' << x_relative << '\t'
                  << y_relative << '\t' << body_matches << '\t'
                  << filename << '\n';
            if (sample + 1U == kSamples.size() &&
                (!scene.save(QString::fromStdWString(
                     (output_directory / "actual.bmp").wstring())) ||
                 QImage(QString::fromStdWString(
                     (output_directory / "actual.bmp").wstring())) != scene)) {
                return fail("settled whole-screen actual.bmp readback failed");
            }
        }

        std::cout << "opening_wilderness_pan_qa=passed checkpoints="
                  << kSamples.size() << " body_pixels=" << colored_body_pixels
                  << " actual="
                  << (output_directory / "actual.bmp").string() << '\n';
        return 0;
    }

    int run_opening_ambush_flash_qa(
        const std::filesystem::path& output_directory) {
        constexpr std::uint32_t kSelection = 2U;
        constexpr std::uint32_t kMaximumFrames = 4000U;
        constexpr std::string_view kMapRightAlias =
            "intro.sprites.ambush.map.right.2.0";

        if (prepare_opening_dump(kSelection) != 0) {
            return 3;
        }
        std::filesystem::create_directories(output_directory);
        std::ofstream trace(output_directory / "opening-ambush-flash-qa.tsv");
        if (!trace) {
            std::cerr << "opening ambush flash QA: could not write trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        trace << "sample\topening_frame\tpersistent_stage\ttimed_stage\t"
                 "palette_word\timage\n";
        const auto fail = [](const std::string_view reason) {
            std::cerr << "opening ambush flash QA: " << reason << '\n';
            return 3;
        };
        const auto save_frame = [&](const std::string& name,
                                    const QImage& scene) {
            if (scene.size() != QSize(kSceneWidth, kSceneHeight) ||
                !scene.save(QString::fromStdWString(
                    (output_directory / name).wstring()))) {
                return false;
            }
            const auto& opening = state_.opening_intro;
            trace << name << '\t' << opening.source_frame << '\t'
                  << opening.persistent.stage << '\t'
                  << opening.timed.descriptor_index << '\t' << std::hex
                  << opening.entity_colors.words[1U][0U] << std::dec << '\t'
                  << name << '\n';
            return true;
        };
        const auto has_magic_flash_sprite = [this] {
            return std::any_of(
                opening_sprites_.begin(), opening_sprites_.end(),
                [](const OpeningIntroSpriteRequest& request) {
                    return opening_intro_sprite_group(request.sprite_descriptor)
                               .family == OpeningIntroSpriteFamily::ambush_flash;
                });
        };

        std::uint32_t frames = 0U;
        while (state_.phase == StartupIntegrationPhase::opening_intro &&
               (state_.opening_intro.scene != OpeningIntroScene::wilderness ||
                state_.opening_intro.stage !=
                    OpeningIntroStage::stage2_second_loop)) {
            if (frames++ >= kMaximumFrames) {
                return fail("did not reach the connected wilderness animation loop");
            }
            advance_one_source_frame();
        }
        bool saw_magic_flash_before_death = false;
        bool saw_magic_flash_advance = false;
        std::uint32_t first_magic_descriptor = 0U;
        while (state_.phase == StartupIntegrationPhase::opening_intro &&
               state_.opening_intro.persistent.stage < 4U) {
            if (frames++ >= kMaximumFrames) {
                return fail("did not reach the source hit-flash transition");
            }
            advance_one_source_frame();
            const auto& opening = state_.opening_intro;
            const auto magic_count = std::count_if(
                opening_sprites_.begin(), opening_sprites_.end(),
                [](const OpeningIntroSpriteRequest& request) {
                    return opening_intro_sprite_group(request.sprite_descriptor)
                               .family == OpeningIntroSpriteFamily::ambush_flash;
                });
            if (opening.dual.active && magic_count == 2) {
                saw_magic_flash_before_death = true;
                if (first_magic_descriptor == 0U) {
                    first_magic_descriptor =
                        opening.dual.left_sprite_descriptor;
                    if (!save_frame("magic-before-death-0.bmp",
                                    render_scene())) {
                        return fail("could not save the live magic effect");
                    }
                } else if (!saw_magic_flash_advance &&
                           opening.dual.left_sprite_descriptor !=
                               first_magic_descriptor) {
                    saw_magic_flash_advance = true;
                    if (!save_frame("magic-before-death-1.bmp",
                                    render_scene())) {
                        return fail("could not save the advancing magic effect");
                    }
                }
            }
        }
        if (state_.phase != StartupIntegrationPhase::opening_intro ||
            state_.opening_intro.scene != OpeningIntroScene::wilderness ||
            state_.opening_intro.persistent.stage != 4U ||
            !saw_magic_flash_before_death || !saw_magic_flash_advance ||
            !state_.opening_intro.dual.active || !has_magic_flash_sprite()) {
            return fail("source persistent stage 4 was skipped");
        }

        const auto* map_record =
            state_.asset_catalog.catalog.find(std::string(kMapRightAlias));
        const auto map_image =
            draw_asset_cache_.find(std::string(kMapRightAlias));
        if (map_record == nullptr || map_image == draw_asset_cache_.end() ||
            map_image->second.isNull()) {
            return fail("the named ambush actor layer is missing");
        }
        const auto before_flash = render_scene();
        if (opening_ambush_palette_flash_active() ||
            !save_frame("actor-before-flash.bmp", before_flash)) {
            return fail("the pre-hit actor state was not saved cleanly");
        }
        // The right actor plate shares line 1 with the separately submitted
        // head, but ROM 0x5A2D0 does not install its white hit palette until
        // persistent stage 4. Before that event, keep enough of the named
        // sprite's original pixels visible to catch a stuck/early white fill.
        // ROM palette entry $EEE displays as RGB565-expanded 238 white.
        const QColor white(238, 238, 238);
        const auto pre_hit_body_x = map_record->origin_x +
                                    state_.opening_intro.stage2.x_offset;
        const auto pre_hit_body_y = map_record->origin_y -
                                    state_.opening_intro.stage2.y_offset;
        std::size_t normal_body_pixels = 0U;
        for (int y = 0; y < map_image->second.height(); ++y) {
            for (int x = 0; x < map_image->second.width(); ++x) {
                if (map_image->second.pixelColor(x, y).alpha() == 0) {
                    continue;
                }
                const auto screen_x = pre_hit_body_x + x;
                const auto screen_y = pre_hit_body_y + y;
                if (screen_x >= 0 && screen_x < before_flash.width() &&
                    screen_y >= 0 && screen_y < before_flash.height() &&
                    before_flash.pixelColor(screen_x, screen_y) != white) {
                    ++normal_body_pixels;
                }
            }
        }
        if (normal_body_pixels < 500U) {
            return fail("the pre-hit orc plate rendered as a white silhouette");
        }

        frames = 0U;
        while (state_.phase == StartupIntegrationPhase::opening_intro &&
               state_.opening_intro.persistent.stage < 5U) {
            if (frames++ >= 32U) {
                return fail("the stage-4 palette event did not fire on schedule");
            }
            advance_one_source_frame();
        }
        if (state_.phase != StartupIntegrationPhase::opening_intro ||
            state_.opening_intro.persistent.stage != 5U ||
            !opening_ambush_palette_flash_active() ||
            state_.opening_intro.dual.active || has_magic_flash_sprite() ||
            !opening_wilderness_map_right_ ||
            opening_wilderness_map_center_) {
            return fail("the source white-hit state did not stop the magic sprites and connect to the renderer");
        }
        const auto& flash_palette =
            state_.opening_intro.entity_colors.words[1U];
        if (!std::all_of(flash_palette.begin(), flash_palette.end(),
                         [](const std::uint16_t word) {
                             return word == 0x0EEEU;
                         })) {
            return fail("ROM 0x5A2D0 did not publish fifteen white entries");
        }

        const auto hit_flash = render_scene();
        if (!save_frame("actor-hit-flash.bmp", hit_flash)) {
            return fail("could not save the full-screen hit-flash frame");
        }
        const auto hit_group = opening_intro_sprite_group(
            state_.opening_intro.persistent.current_sprite_descriptor);
        if (hit_group.family != OpeningIntroSpriteFamily::ambush_actor) {
            return fail("the active persistent actor handle is not the head layer");
        }
        std::size_t head_opaque_pixels = 0U;
        std::size_t white_head_pixels = 0U;
        std::size_t normal_head_pixels = 0U;
        const auto head_prefix = opening_intro_sprite_alias_prefix(hit_group);
        for (const auto& record : state_.asset_catalog.catalog.records) {
            if (record.alias.rfind(head_prefix, 0) != 0) {
                continue;
            }
            const auto image = draw_asset_cache_.find(record.alias);
            if (image == draw_asset_cache_.end()) {
                continue;
            }
            const auto point = opening_intro_sat_draw_point(
                0x0178U, 0x00D1U, record.origin_x, record.origin_y);
            for (int y = 0; y < image->second.height(); ++y) {
                for (int x = 0; x < image->second.width(); ++x) {
                    if (image->second.pixelColor(x, y).alpha() == 0) {
                        continue;
                    }
                    const auto screen_x = point.x + x;
                    const auto screen_y = point.y + y;
                    if (screen_x < 0 || screen_x >= hit_flash.width() ||
                        screen_y < 0 || screen_y >= hit_flash.height()) {
                        continue;
                    }
                    ++head_opaque_pixels;
                    const auto color = hit_flash.pixelColor(screen_x, screen_y);
                    if (color == white) {
                        ++white_head_pixels;
                    }
                    if (before_flash.pixelColor(screen_x, screen_y) != white) {
                        ++normal_head_pixels;
                    }
                }
            }
        }

        std::size_t white_body_pixels = 0U;
        const auto body_x = map_record->origin_x +
                            state_.opening_intro.stage2.x_offset;
        const auto body_y = map_record->origin_y -
                            state_.opening_intro.stage2.y_offset;
        for (int y = 0; y < map_image->second.height(); ++y) {
            for (int x = 0; x < map_image->second.width(); ++x) {
                if (map_image->second.pixelColor(x, y).alpha() == 0) {
                    continue;
                }
                const auto screen_x = body_x + x;
                const auto screen_y = body_y + y;
                if (screen_x >= 0 && screen_x < hit_flash.width() &&
                    screen_y >= 0 && screen_y < hit_flash.height() &&
                    hit_flash.pixelColor(screen_x, screen_y) == white) {
                    ++white_body_pixels;
                }
            }
        }
        if (head_opaque_pixels < 20U || white_head_pixels < 20U ||
            normal_head_pixels < 20U || white_body_pixels < 500U) {
            const auto map_group = opening_wilderness_map_right_
                                       ? opening_intro_sprite_group(
                                             opening_wilderness_map_right_->sprite_descriptor)
                                       : OpeningIntroSpriteGroup{};
            std::cerr << "opening ambush flash QA: head white="
                      << white_head_pixels << '/' << head_opaque_pixels
                      << " pre-flash colored=" << normal_head_pixels
                      << " body white=" << white_body_pixels
                      << " map_family=" << static_cast<unsigned>(map_group.family)
                      << " map_origin=" << map_record->origin_x << ','
                      << map_record->origin_y << " scroll="
                      << state_.opening_intro.stage2.x_offset << ','
                      << state_.opening_intro.stage2.y_offset << '\n';
            return fail("the head and actor plate did not flash together");
        }
        if (!hit_flash.save(QString::fromStdWString(
                (output_directory / "actual.bmp").wstring()))) {
            return fail("could not save the full-screen hit-flash frame");
        }
        const QImage actual_readback(QString::fromStdWString(
            (output_directory / "actual.bmp").wstring()));
        if (actual_readback.convertToFormat(QImage::Format_RGB32) !=
            hit_flash.convertToFormat(QImage::Format_RGB32)) {
            return fail("actual.bmp did not read back as the hit-flash scene");
        }

        frames = 0U;
        while (state_.phase == StartupIntegrationPhase::opening_intro &&
               state_.opening_intro.entity_colors.words[1U][0U] == 0x0EEEU) {
            if (frames++ >= 10U) {
                return fail("the first nine-frame CRAM step did not occur");
            }
            advance_one_source_frame();
        }
        const auto& stepped_palette =
            state_.opening_intro.entity_colors.words[1U];
        if (state_.phase != StartupIntegrationPhase::opening_intro ||
            !std::all_of(stepped_palette.begin(), stepped_palette.end(),
                         [](const std::uint16_t word) {
                             return word == 0x0CCCU;
                         }) ||
            !save_frame("actor-flash-step-1.bmp", render_scene())) {
            return fail("the first palette step was not a uniform 0xCCC gray");
        }

        frames = 0U;
        while (state_.phase == StartupIntegrationPhase::opening_intro &&
               state_.opening_intro.persistent.stage < 9U) {
            if (frames++ >= 40U) {
                return fail("the timed body effect did not start at stage 9");
            }
            advance_one_source_frame();
        }
        if (state_.phase != StartupIntegrationPhase::opening_intro ||
            state_.opening_intro.persistent.stage != 9U) {
            return fail("the source timed body anchor was skipped");
        }

        std::array<bool, kOpeningIntroTimedSpriteCount> effect_frames{};
        std::array<std::uint32_t, kOpeningIntroTimedSpriteCount> effect_source_frames{};
        std::uint32_t effect_updates = 0U;
        bool final_head_fade_saved = false;
        while (std::any_of(effect_frames.begin(), effect_frames.end(),
                           [](const bool seen) { return !seen; }) &&
               effect_updates++ < 64U) {
            const auto group = opening_intro_sprite_group(
                state_.opening_intro.timed.current_sprite_descriptor);
            if (group.family == OpeningIntroSpriteFamily::ambush_body &&
                group.variant < effect_frames.size() &&
                !effect_frames[group.variant]) {
                const auto scene = render_scene();
                const auto name = "ambush-effect-" +
                                  std::to_string(group.variant) + ".bmp";
                if (!save_frame(name, scene)) {
                    return fail("could not save a timed body-effect frame");
                }
                effect_frames[group.variant] = true;
                effect_source_frames[group.variant] =
                    state_.opening_intro.source_frame;
            }
            advance_one_source_frame();
            if (!final_head_fade_saved &&
                state_.opening_intro.persistent.stage == 12U) {
                const auto final_head = std::find_if(
                    opening_sprites_.begin(), opening_sprites_.end(),
                    [](const OpeningIntroSpriteRequest& request) {
                        return opening_intro_sprite_group(
                                   request.sprite_descriptor)
                                   .family ==
                               OpeningIntroSpriteFamily::ambush_actor;
                    });
                const auto& final_palette =
                    state_.opening_intro.entity_colors.words[1U];
                if (final_head == opening_sprites_.end() ||
                    !opening_ambush_palette_flash_active() ||
                    !std::all_of(final_palette.begin(), final_palette.end(),
                                 [](const std::uint16_t word) {
                                     return word == 0U;
                                 }) ||
                    !save_frame("actor-final-head-fade.bmp",
                                render_scene())) {
                    return fail("stage 12 did not draw the head with its final black palette before returning");
                }
                final_head_fade_saved = true;
            }
        }
        if (!std::all_of(effect_frames.begin(), effect_frames.end(),
                         [](const bool seen) { return seen; }) ||
            !final_head_fade_saved) {
            return fail("the six source explosion/smoke descriptors were incomplete");
        }
        for (std::size_t index = 1U; index < effect_source_frames.size();
             ++index) {
            if (effect_source_frames[index] - effect_source_frames[index - 1U] !=
                8U) {
                return fail("timed explosion/smoke frames did not keep the eight-frame cadence");
            }
        }

        frames = 0U;
        while (state_.phase == StartupIntegrationPhase::opening_intro &&
               state_.opening_intro.persistent.stage < 12U) {
            if (frames++ >= 40U) {
                return fail("the persistent actor did not reach its clear event");
            }
            advance_one_source_frame();
        }
        if (state_.phase != StartupIntegrationPhase::opening_intro ||
            state_.opening_intro.persistent.stage != 12U ||
            opening_wilderness_map_right_ ||
            opening_wilderness_map_center_ ||
            std::any_of(opening_sprites_.begin(), opening_sprites_.end(),
                        [](const OpeningIntroSpriteRequest& request) {
                            return opening_intro_sprite_group(request.sprite_descriptor)
                                       .family == OpeningIntroSpriteFamily::ambush_actor;
                        })) {
            return fail("the source right-map and head layers were not cleanly retired");
        }
        const auto cleared = render_scene();
        if (!save_frame("actor-after-clear.bmp", cleared)) {
            return fail("could not save the complete post-hit frame");
        }
        std::cout << "opening_ambush_flash_qa=passed head_pixels="
                  << white_head_pixels << '/' << head_opaque_pixels
                  << " pre_hit_actor_nonwhite_pixels=" << normal_body_pixels
                  << " body_white_pixels=" << white_body_pixels
                  << " effect_frames=" << effect_frames.size() << " actual="
                  << (output_directory / "actual.bmp").string() << '\n';
        return 0;
    }

    int run_opening_orc_timeline_qa(
        const std::filesystem::path& output_directory) {
        constexpr std::uint32_t kSelection = 2U;
        constexpr std::uint32_t kMaximumFrames = 4000U;
        constexpr std::string_view kCenterAlias =
            "intro.sprites.ambush.map.center.1.0";
        constexpr std::array<std::uint16_t, 5> kStageOffsets{{
            0U, 12U, 36U, 96U, 108U,
        }};
        constexpr std::array<std::uint16_t, 5> kExpectedStages{{
            1U, 2U, 3U, 4U, 5U,
        }};
        constexpr std::array<std::uint8_t, 5> kPatchVariants{{
            0U, 1U, 2U, 3U, 3U,
        }};
        constexpr std::array<std::string_view, 5> kCheckpointNames{{
            "orc-patch-0.bmp", "orc-patch-1.bmp", "orc-patch-2.bmp",
            "orc-patch-3.bmp", "orc-hit-white.bmp",
        }};

        if (prepare_opening_dump(kSelection) != 0) {
            return 3;
        }
        std::filesystem::create_directories(output_directory);
        std::ofstream trace(output_directory / "opening-orc-timeline-qa.tsv");
        if (!trace) {
            std::cerr << "opening orc timeline QA: could not write trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        trace << "checkpoint\tsource_frame\tsequence_stage\tpatch_variant\t"
                 "palette_word\tbody_variant\tbody_x\tbody_y\n";
        const auto fail = [](const std::string_view reason) {
            std::cerr << "opening orc timeline QA: " << reason << '\n';
            return 3;
        };
        const auto record = [&](const std::string_view checkpoint) {
            const auto& opening = state_.opening_intro;
            const auto patch = opening_wilderness_patch_
                                   ? opening_intro_sprite_group(
                                         opening_wilderness_patch_->sprite_descriptor)
                                   : OpeningIntroSpriteGroup{};
            const auto body = opening.timed.current_sprite_descriptor != 0U
                                  ? opening_intro_sprite_group(
                                        opening.timed.current_sprite_descriptor)
                                  : OpeningIntroSpriteGroup{};
            trace << checkpoint << '\t' << opening.sequence.current_frame
                  << '\t' << opening.sequence.stage << '\t'
                  << (patch.family ==
                              OpeningIntroSpriteFamily::background_patch
                          ? static_cast<unsigned>(patch.variant)
                          : -1)
                  << '\t' << std::hex
                  << opening.entity_colors.words[0U][0U] << std::dec << '\t'
                  << (body.family == OpeningIntroSpriteFamily::ambush_body
                          ? static_cast<unsigned>(body.variant)
                          : -1)
                  << '\t' << opening.timed.x << '\t' << opening.timed.y
                  << '\n';
        };
        const auto save_checkpoint = [&](const std::string_view name) {
            const auto scene = render_scene();
            if (scene.size() != QSize(kSceneWidth, kSceneHeight) ||
                !scene.save(QString::fromStdWString(
                    (output_directory / std::string(name)).wstring()))) {
                return false;
            }
            record(name);
            return true;
        };

        std::uint32_t frames = 0U;
        while (state_.phase == StartupIntegrationPhase::opening_intro &&
               (state_.opening_intro.scene != OpeningIntroScene::wilderness ||
                state_.opening_intro.stage !=
                    OpeningIntroStage::stage2_first_loop)) {
            if (frames++ >= kMaximumFrames) {
                return fail("did not reach the first wilderness loop");
            }
            advance_one_source_frame();
        }
        const auto* center_record = state_.asset_catalog.catalog.find(
            std::string(kCenterAlias));
        const auto center_image =
            draw_asset_cache_.find(std::string(kCenterAlias));
        if (state_.phase != StartupIntegrationPhase::opening_intro ||
            center_record == nullptr || center_image == draw_asset_cache_.end() ||
            center_image->second.isNull() || !opening_wilderness_map_center_ ||
            opening_intro_sprite_group(
                opening_wilderness_map_center_->sprite_descriptor)
                    .family != OpeningIntroSpriteFamily::wilderness_map_center ||
            opening_orc_palette_mode() != OpeningOrcPaletteMode::source) {
            return fail("the first-loop source map layer or palette state is missing");
        }

        const auto initial_scene = render_scene();
        const int center_x = center_record->origin_x +
                             state_.opening_intro.stage2.x_offset;
        const int center_y = center_record->origin_y -
                             state_.opening_intro.stage2.y_offset;
        std::size_t source_colored_pixels = 0U;
        std::size_t source_color_matches = 0U;
        for (int y = 0; y < center_image->second.height(); ++y) {
            for (int x = 0; x < center_image->second.width(); ++x) {
                const auto source = center_image->second.pixelColor(x, y);
                if (source.alpha() == 0 ||
                    (source.red() == 0 && source.green() == 0 &&
                     source.blue() == 0)) {
                    continue;
                }
                const int screen_x = center_x + x;
                const int screen_y = center_y + y;
                if (screen_x < 0 || screen_x >= initial_scene.width() ||
                    screen_y < 0 || screen_y >= initial_scene.height()) {
                    continue;
                }
                ++source_colored_pixels;
                if (initial_scene.pixelColor(screen_x, screen_y) == source) {
                    ++source_color_matches;
                }
            }
        }
        if (!initial_scene.save(QString::fromStdWString(
                (output_directory / "orc-initial-source-palette.bmp")
                    .wstring()))) {
            return fail("could not save the first source-palette frame");
        }
        record("first-loop-source-palette");
        if (source_colored_pixels < 1000U || source_color_matches < 1000U) {
            std::cerr << "opening orc timeline QA: source color matches="
                      << source_color_matches << '/' << source_colored_pixels
                      << " map origin=" << center_x << ',' << center_y << '\n';
            return fail("the initial orc map lost its source palette");
        }

        while (state_.phase == StartupIntegrationPhase::opening_intro &&
               state_.opening_intro.stage !=
                   OpeningIntroStage::stage2_second_loop) {
            if (frames++ >= kMaximumFrames) {
                return fail("did not reach the second wilderness loop");
            }
            advance_one_source_frame();
        }
        while (state_.phase == StartupIntegrationPhase::opening_intro &&
               state_.opening_intro.sequence.stage < 1U) {
            if (frames++ >= kMaximumFrames) {
                return fail("the first orc patch did not start");
            }
            advance_one_source_frame();
        }
        if (state_.phase != StartupIntegrationPhase::opening_intro ||
            state_.opening_intro.sequence.stage != 1U ||
            !opening_wilderness_patch_ ||
            opening_intro_sprite_group(
                opening_wilderness_patch_->sprite_descriptor).variant != 0U) {
            return fail("the source patch 0 was not selected first");
        }
        const auto first_patch_frame =
            state_.opening_intro.sequence.current_frame;

        for (std::size_t index = 0U; index < kExpectedStages.size(); ++index) {
            while (state_.phase == StartupIntegrationPhase::opening_intro &&
                   state_.opening_intro.sequence.stage <
                       kExpectedStages[index]) {
                if (frames++ >= kMaximumFrames) {
                    return fail("the orc patch/palette sequence stalled");
                }
                advance_one_source_frame();
            }
            const auto& opening = state_.opening_intro;
            const auto expected_frame = static_cast<std::uint16_t>(
                first_patch_frame + kStageOffsets[index]);
            if (state_.phase != StartupIntegrationPhase::opening_intro ||
                opening.sequence.stage != kExpectedStages[index] ||
                opening.sequence.current_frame != expected_frame ||
                !opening_wilderness_patch_ ||
                opening_intro_sprite_group(
                    opening_wilderness_patch_->sprite_descriptor)
                        .variant != kPatchVariants[index]) {
                return fail("patch or palette event missed its ROM update deadline");
            }
            if (index < 4U) {
                if (opening_orc_palette_mode() !=
                        OpeningOrcPaletteMode::source ||
                    !save_checkpoint(kCheckpointNames[index])) {
                    return fail("a pre-hit patch lost the source palette");
                }
            } else {
                const auto& colors = opening.entity_colors.words[0U];
                if (opening_orc_palette_mode() !=
                        OpeningOrcPaletteMode::hit_white ||
                    !opening_entity_palette_flash_active(0U) ||
                    !std::all_of(colors.begin(), colors.end(),
                                 [](const std::uint16_t word) {
                                     return word == 0x0EEEU;
                                 }) ||
                    !save_checkpoint(kCheckpointNames[index]) ||
                    !save_checkpoint("actual.bmp")) {
                    return fail("0x5A146 did not begin the uniform 0xEEE hit flash");
                }
            }
        }

        const auto advance_to_stage = [&](const std::uint16_t stage,
                                          const std::uint16_t expected_offset) {
            while (state_.phase == StartupIntegrationPhase::opening_intro &&
                   state_.opening_intro.sequence.stage < stage) {
                if (frames++ >= kMaximumFrames) {
                    return false;
                }
                advance_one_source_frame();
            }
            const auto& opening = state_.opening_intro;
            return state_.phase == StartupIntegrationPhase::opening_intro &&
                   opening.sequence.stage == stage &&
                   opening.sequence.current_frame ==
                       static_cast<std::uint16_t>(first_patch_frame +
                                                  expected_offset);
        };
        if (!advance_to_stage(6U, 117U) ||
            opening_orc_palette_mode() != OpeningOrcPaletteMode::fade ||
            !std::all_of(state_.opening_intro.entity_colors.words[0U].begin(),
                         state_.opening_intro.entity_colors.words[0U].end(),
                         [](const std::uint16_t word) {
                             return word == 0x0CCCU;
                         }) ||
            !save_checkpoint("orc-hit-fade-step-1.bmp")) {
            return fail("the first nine-update fade step was not 0xCCC");
        }
        if (!advance_to_stage(9U, 144U) ||
            !std::all_of(state_.opening_intro.entity_colors.words[0U].begin(),
                         state_.opening_intro.entity_colors.words[0U].end(),
                         [](const std::uint16_t word) {
                             return word == 0x0666U;
                         }) ||
            opening_intro_sprite_group(
                state_.opening_intro.timed.current_sprite_descriptor)
                    .family != OpeningIntroSpriteFamily::ambush_body ||
            opening_intro_sprite_group(
                state_.opening_intro.timed.current_sprite_descriptor)
                    .variant != 0U ||
            state_.opening_intro.timed.x != 0x013DU ||
            state_.opening_intro.timed.y != 0x0139U ||
            !save_checkpoint("orc-timed-body-0.bmp")) {
            return fail("stage 9 did not start the first timed body metasprite at 0x13D/0x139");
        }
        const auto first_body_frame = state_.opening_intro.timed.current_frame;
        frames = 0U;
        while (state_.phase == StartupIntegrationPhase::opening_intro &&
               state_.opening_intro.timed.descriptor_index < 2U) {
            if (frames++ >= 16U) {
                return fail("the second timed body metasprite did not appear");
            }
            advance_one_source_frame();
        }
        if (state_.phase != StartupIntegrationPhase::opening_intro ||
            state_.opening_intro.timed.descriptor_index != 2U ||
            static_cast<std::uint16_t>(
                state_.opening_intro.timed.current_frame - first_body_frame) !=
                8U ||
            opening_intro_sprite_group(
                state_.opening_intro.timed.current_sprite_descriptor)
                    .variant != 1U ||
            !save_checkpoint("orc-timed-body-1.bmp")) {
            return fail("timed body metasprites did not keep the eight-update cadence");
        }

        if (!advance_to_stage(12U, 171U) ||
            opening_orc_palette_mode() != OpeningOrcPaletteMode::cleared ||
            opening_wilderness_map_center_ || opening_wilderness_patch_ ||
            !std::all_of(state_.opening_intro.entity_colors.words[0U].begin(),
                         state_.opening_intro.entity_colors.words[0U].end(),
                         [](const std::uint16_t word) { return word == 0U; }) ||
            !save_checkpoint("orc-after-center-clear.bmp")) {
            return fail("the stage-12 center clear or terminal palette was missed");
        }
        std::cout << "opening_orc_timeline_qa=passed source_matches="
                  << source_color_matches << '/' << source_colored_pixels
                  << " patch_offsets=0,12,36,96 hit=108 fade=9 clear=171"
                  << " actual=" << (output_directory / "actual.bmp").string()
                  << '\n';
        return 0;
    }

    int run_opening_death_layer_qa(
        const std::filesystem::path& output_directory) {
        constexpr std::uint32_t kSelection = 2U;
        constexpr std::uint32_t kDeathOverlayFrame = 1209U;
        // 0x5AA96 has no fade-out, so the tri-vid replaces the wilderness
        // right after the ambush loop (no checkpoints inside a fade).
        constexpr std::array<std::uint16_t, 10> kCheckpoints{{
            688U, 752U, 850U, 1021U, 1093U, 1208U,
            1209U, 1210U, 1211U, 1266U}};

        if (prepare_opening_dump(kSelection) != 0) {
            return 3;
        }
        std::filesystem::create_directories(output_directory);
        std::ofstream trace(output_directory / "opening-death-layer-qa.tsv");
        if (!trace) {
            std::cerr << "opening death-layer QA: could not write trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        trace << "opening_frame\tstage\tscene\tmap_left\toverlay_variant\t"
                 "final_overlay\tleft_edge_pixels\timage\n";

        const auto fail = [](const std::string_view reason) {
            std::cerr << "opening death-layer QA: " << reason << '\n';
            return 3;
        };
        const auto left_edge_pixel_count = [](const QImage& scene) {
            std::size_t count = 0U;
            for (int y = 0; y < scene.height(); ++y) {
                for (int x = 0; x < 24; ++x) {
                    const auto color = scene.pixelColor(x, y);
                    if (color.red() != 0 || color.green() != 0 ||
                        color.blue() != 0) {
                        ++count;
                    }
                }
            }
            return count;
        };
        const auto save_frame = [&](const QImage& scene,
                                    const std::string& name) {
            return scene.save(QString::fromStdWString(
                (output_directory / name).wstring()));
        };

        std::size_t next_checkpoint = 0U;
        std::size_t checked_death_frames = 0U;
        bool saw_death_overlay = false;
        bool saw_clean_trivid_entry = false;
        constexpr std::uint32_t kMaximumOpeningFrames = 3000U;
        for (std::uint32_t frame = 0U; frame < kMaximumOpeningFrames; ++frame) {
            if (state_.phase != StartupIntegrationPhase::opening_intro) {
                return fail("opening ended before the cockpit handoff");
            }

            const auto& opening = state_.opening_intro;
            if (opening.scene == OpeningIntroScene::trivid) {
                if (!saw_death_overlay || opening_wilderness_map_left_ ||
                    opening_wilderness_map_center_ ||
                    opening_wilderness_map_right_ ||
                    opening_wilderness_overlay_ || opening_wilderness_patch_ ||
                    opening_wilderness_final_overlay_) {
                    return fail("wilderness art survived the cockpit scene replacement");
                }
                const auto scene = render_scene();
                if (scene.size() != QSize(kSceneWidth, kSceneHeight) ||
                    !save_frame(scene, "trivid-entry.bmp")) {
                    return fail("could not save a full-screen cockpit entry frame");
                }
                trace << opening.source_frame << '\t'
                      << opening_intro_stage_name(opening.stage) << '\t'
                      << opening_intro_scene_name(opening.scene)
                      << "\tcleared\t-\tno\t"
                      << left_edge_pixel_count(scene)
                      << "\ttrivid-entry.bmp\n";
                saw_clean_trivid_entry = true;
                break;
            }

            if (opening.scene == OpeningIntroScene::wilderness &&
                opening.source_frame >= kDeathOverlayFrame &&
                opening_wilderness_final_overlay_) {
                if (opening.persistent.stage >= 5U &&
                    (opening.dual.active ||
                     std::any_of(
                         opening_sprites_.begin(), opening_sprites_.end(),
                         [](const OpeningIntroSpriteRequest& request) {
                             return opening_intro_sprite_group(
                                        request.sprite_descriptor)
                                        .family ==
                                    OpeningIntroSpriteFamily::ambush_flash;
                         }))) {
                    return fail("magic sprites continued after the hit/death transition");
                }
                if (opening_wilderness_map_left_ ||
                    opening_wilderness_overlay_) {
                    return fail("the source-cleared left actor plate was reintroduced during the death pose");
                }
                ++checked_death_frames;

                if (opening.source_frame == kDeathOverlayFrame) {
                    const auto scene = render_scene();
                    if (scene.size() != QSize(kSceneWidth, kSceneHeight)) {
                        return fail("renderer did not produce a full 320x224 frame");
                    }
                    const auto stray_pixels = left_edge_pixel_count(scene);
                    if (stray_pixels != 0U) {
                        std::cerr << "opening death-layer QA: opening_frame="
                                  << opening.source_frame
                                  << " stray_left_edge_pixels=" << stray_pixels
                                  << '\n';
                        return fail("the left actor plate remains visible on the frame the ROM clears it");
                    }
                    const auto final_group = opening_intro_sprite_group(
                        opening_wilderness_final_overlay_->sprite_descriptor);
                    std::size_t death_pose_pixels = 0U;
                    for (int y = 120; y < scene.height(); ++y) {
                        for (int x = 24; x < 184; ++x) {
                            const auto color = scene.pixelColor(x, y);
                            if (color.red() != 0 || color.green() != 0 ||
                                color.blue() != 0) {
                                ++death_pose_pixels;
                            }
                        }
                    }
                    if (opening.stage !=
                            OpeningIntroStage::stage2_second_loop ||
                        opening_wilderness_map_left_ ||
                        opening_wilderness_overlay_ ||
                        final_group.family !=
                            OpeningIntroSpriteFamily::wilderness_final_overlay ||
                        death_pose_pixels < 100U) {
                        return fail("typed overlay state or death-pose pixels do not match the ROM event");
                    }
                    const auto actual_path = output_directory / "actual.bmp";
                    if (!scene.save(QString::fromStdWString(
                            actual_path.wstring())) ||
                        QImage(QString::fromStdWString(
                            actual_path.wstring())) != scene) {
                        return fail("death-pose actual.bmp readback failed");
                    }
                    saw_death_overlay = true;
                }
            }

            while (next_checkpoint < kCheckpoints.size() &&
                   opening.source_frame == kCheckpoints[next_checkpoint]) {
                const auto scene = render_scene();
                if (scene.size() != QSize(kSceneWidth, kSceneHeight)) {
                    return fail("checkpoint is not a full 320x224 screen");
                }
                const auto name = "opening-" +
                    std::to_string(opening.source_frame) + ".bmp";
                if (!save_frame(scene, name)) {
                    return fail("could not save a full-screen event checkpoint");
                }
                const auto left_pixels = left_edge_pixel_count(scene);
                const auto overlay_group = opening_wilderness_overlay_
                    ? opening_intro_sprite_group(
                          opening_wilderness_overlay_->sprite_descriptor)
                    : OpeningIntroSpriteGroup{};
                trace << opening.source_frame << '\t'
                      << opening_intro_stage_name(opening.stage) << '\t'
                      << opening_intro_scene_name(opening.scene) << '\t'
                      << (opening_wilderness_map_left_ ? "present" : "cleared")
                      << '\t'
                      << (overlay_group.family ==
                                  OpeningIntroSpriteFamily::wilderness_overlay
                              ? std::to_string(overlay_group.variant)
                              : "-")
                      << '\t'
                      << (opening_wilderness_final_overlay_ ? "yes" : "no")
                      << '\t' << left_pixels << '\t' << name << '\n';
                ++next_checkpoint;
            }

            advance_one_source_frame();
        }

        if (!saw_death_overlay || !saw_clean_trivid_entry ||
            checked_death_frames == 0U ||
            next_checkpoint != kCheckpoints.size()) {
            return fail("did not cover the death pose, its full lifetime, and cockpit replacement");
        }
        std::cout << "opening_death_layer_qa=passed checkpoints="
                  << kCheckpoints.size()
                  << " death_frames=" << checked_death_frames
                  << " actual="
                  << (output_directory / "actual.bmp").string() << '\n';
        return 0;
    }

    int run_opening_trivid_layer_qa(
        const std::filesystem::path& output_directory) {
        constexpr std::uint32_t kSelection = 2U;
        constexpr std::uint16_t kStageExitLoopFrame = 0x0114U;
        constexpr std::uint16_t kMovingMidpointLoopFrame = 0x0080U;

        if (prepare_opening_dump(kSelection) != 0) {
            return 3;
        }
        std::filesystem::create_directories(output_directory);
        std::ofstream trace(output_directory / "opening-trivid-layer-qa.tsv");
        if (!trace) {
            std::cerr << "opening trivid layer QA: could not write trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        trace << "sample\tloop_frame\topening_frame\ttimed_phase\ttimed_x\t"
                 "timed_y\tprojection_x\tprojection_y\tlow_plane_pixels\t"
                 "low_hole_pixels\thigh_sprite_pixels\timage\n";

        const auto fail = [](const std::string_view reason) {
            std::cerr << "opening trivid layer QA: " << reason << '\n';
            return 3;
        };
        constexpr std::uint32_t kMaxFramesToTrivid = 5000U;
        std::uint32_t frames_to_trivid = 0U;
        while (state_.phase == StartupIntegrationPhase::opening_intro &&
               (state_.opening_intro.scene != OpeningIntroScene::trivid ||
                state_.opening_intro.stage !=
                    OpeningIntroStage::orchestrator_loop)) {
            if (frames_to_trivid++ >= kMaxFramesToTrivid) {
                return fail("did not reach the stable trivid orchestrator loop");
            }
            advance_one_source_frame();
        }
        if (state_.phase != StartupIntegrationPhase::opening_intro ||
            state_.opening_intro.scene != OpeningIntroScene::trivid ||
            state_.opening_intro.stage !=
                OpeningIntroStage::orchestrator_loop) {
            return fail("opening ended before the stable trivid loop");
        }
        // The palette-fade completion changes the typed stage before the
        // first per-frame SAT batch is emitted. Capture the first completed
        // orchestrator pass, after its source requests have been published.
        advance_one_source_frame();
        if (state_.phase != StartupIntegrationPhase::opening_intro ||
            state_.opening_intro.scene != OpeningIntroScene::trivid ||
            state_.opening_intro.stage !=
                OpeningIntroStage::orchestrator_loop) {
            return fail("trivid ended before its first published SAT batch");
        }

        const auto* background_record = state_.asset_catalog.catalog.find(
            "intro.trivid.background");
        const auto background =
            draw_asset_cache_.find("intro.trivid.background");
        if (background_record == nullptr ||
            background == draw_asset_cache_.end() ||
            background->second.size() != QSize(kSceneWidth, kSceneHeight)) {
            return fail("the named 320x224 cockpit plane is missing");
        }

        const auto audit_priority_pixels = [this, &background](
            const QImage& scene) {
            const auto pixel_count = static_cast<std::size_t>(scene.width()) *
                                     static_cast<std::size_t>(scene.height());
            std::vector<bool> low_priority_coverage(pixel_count, false);
            std::vector<QColor> low_priority_colors(pixel_count);
            std::vector<QColor> high_priority_colors(pixel_count);
            std::vector<bool> high_priority_coverage(pixel_count, false);

            for (const auto& request : opening_sprites_) {
                const auto group = opening_intro_sprite_group(
                    request.sprite_descriptor);
                if (group.family != OpeningIntroSpriteFamily::trivid_left &&
                    group.family != OpeningIntroSpriteFamily::trivid_right &&
                    group.family != OpeningIntroSpriteFamily::trivid_timed) {
                    continue;
                }
                const bool high_priority =
                    (request.palette_flags & 0x8000U) != 0U;
                const auto prefix = opening_intro_sprite_alias_prefix(group);
                for (const auto& record :
                     state_.asset_catalog.catalog.records) {
                    if (record.alias.rfind(prefix, 0U) != 0U) {
                        continue;
                    }
                    const auto image = draw_asset_cache_.find(record.alias);
                    if (image == draw_asset_cache_.end()) {
                        continue;
                    }
                    const auto point = opening_intro_sat_draw_point(
                        request.x, request.y, record.origin_x,
                        record.origin_y);
                    for (int y = 0; y < image->second.height(); ++y) {
                        for (int x = 0; x < image->second.width(); ++x) {
                            const auto color =
                                image->second.pixelColor(x, y);
                            if (color.alpha() == 0) {
                                continue;
                            }
                            const auto screen_x = point.x + x;
                            const auto screen_y = point.y + y;
                            if (screen_x < 0 || screen_x >= scene.width() ||
                                screen_y < 0 || screen_y >= scene.height()) {
                                continue;
                            }
                            const auto index =
                                static_cast<std::size_t>(screen_y) *
                                    static_cast<std::size_t>(scene.width()) +
                                static_cast<std::size_t>(screen_x);
                            if (high_priority) {
                                high_priority_coverage[index] = true;
                                high_priority_colors[index] = color;
                            } else {
                                low_priority_coverage[index] = true;
                                low_priority_colors[index] = color;
                            }
                        }
                    }
                }
            }

            QImage text_coverage(scene.size(), QImage::Format_ARGB32);
            text_coverage.fill(Qt::transparent);
            QPainter text_painter(&text_coverage);
            for (const auto& request : opening_text_) {
                draw_opening_text(text_painter, request);
            }
            text_painter.end();

            std::size_t low_plane_pixels = 0U;
            std::size_t low_hole_pixels = 0U;
            std::size_t high_sprite_pixels = 0U;
            for (int y = 0; y < scene.height(); ++y) {
                for (int x = 0; x < scene.width(); ++x) {
                    const auto background_color =
                        background->second.pixelColor(x, y);
                    if (text_coverage.pixelColor(x, y).alpha() != 0 ||
                        (background_color.alpha() != 0 &&
                         background_color.alpha() != 255)) {
                        continue;
                    }
                    const auto index = static_cast<std::size_t>(y) *
                                           static_cast<std::size_t>(
                                               scene.width()) +
                                       static_cast<std::size_t>(x);
                    const auto actual = scene.pixelColor(x, y);
                    if (low_priority_coverage[index] &&
                        !high_priority_coverage[index]) {
                        if (background_color.alpha() == 255) {
                            if (actual != background_color) {
                                return std::array<std::size_t, 3>{0U, 0U, 0U};
                            }
                            ++low_plane_pixels;
                        } else {
                            if (actual != low_priority_colors[index]) {
                                return std::array<std::size_t, 3>{0U, 0U, 0U};
                            }
                            ++low_hole_pixels;
                        }
                    }
                    if (high_priority_coverage[index]) {
                        if (actual != high_priority_colors[index]) {
                            return std::array<std::size_t, 3>{0U, 0U, 0U};
                        }
                        ++high_sprite_pixels;
                    }
                }
            }
            return std::array<std::size_t, 3>{low_plane_pixels,
                                              low_hole_pixels,
                                              high_sprite_pixels};
        };

        bool saw_low_priority = false;
        bool saw_high_priority = false;
        bool saw_timed_phase[4] = {false, false, false, false};
        const auto capture = [&](const std::string_view sample) {
            const auto& opening = state_.opening_intro;
            bool low_request = false;
            bool high_request = false;
            bool timed_request = false;
            for (const auto& request : opening_sprites_) {
                const auto group = opening_intro_sprite_group(
                    request.sprite_descriptor);
                if (group.family != OpeningIntroSpriteFamily::trivid_left &&
                    group.family != OpeningIntroSpriteFamily::trivid_right &&
                    group.family != OpeningIntroSpriteFamily::trivid_timed) {
                    return fail("unexpected sprite family reached the trivid scene");
                }
                const bool high_priority =
                    (request.palette_flags & 0x8000U) != 0U;
                const bool expected_high_priority =
                    group.family != OpeningIntroSpriteFamily::trivid_right;
                if (high_priority != expected_high_priority) {
                    return fail("ROM sprite priority flags disagree with the SAT family");
                }
                high_request = high_request || high_priority;
                low_request = low_request || !high_priority;
                timed_request = timed_request ||
                    group.family == OpeningIntroSpriteFamily::trivid_timed;
            }
            if (!low_request || !high_request ||
                (opening.trivid_animation.timed_state.phase > 0U &&
                 !timed_request)) {
                return fail("expected high, low, and timed source SAT requests are missing");
            }
            saw_low_priority = true;
            saw_high_priority = true;

            const auto scene = render_scene();
            if (scene.size() != QSize(kSceneWidth, kSceneHeight)) {
                return fail("renderer did not produce a full 320x224 screen");
            }
            const auto pixel_counts = audit_priority_pixels(scene);
            // 0x5AB96 darkens palette lines 0-3 one CRAM level per step after
            // loop frame 0xB4; by the pre-exit sample the ROM screen is black,
            // so priority is only auditable before full darkening.
            const bool darkened_to_black =
                opening.trivid_color_steps >= kTrividColorStepsToBlack;
            if (darkened_to_black) {
                if (pixel_counts[0] != 0U || pixel_counts[1] != 0U ||
                    pixel_counts[2] != 0U) {
                    return fail("tri-vid stayed lit after the ROM darkened it to black");
                }
            } else if (pixel_counts[0] < 8U || pixel_counts[1] < 8U ||
                pixel_counts[2] < 8U) {
                std::cerr << "opening trivid layer QA: sample=" << sample
                          << " low-plane pixels=" << pixel_counts[0]
                          << " low-hole pixels=" << pixel_counts[1]
                          << " high-sprite pixels=" << pixel_counts[2]
                          << '\n';
                scene.save(QString::fromStdWString(
                    (output_directory / "priority-diagnostic.bmp").wstring()));
                return fail("source priority was not visible at enough full-screen overlap pixels");
            }

            const auto timed_phase = opening.trivid_animation.timed_state.phase;
            const auto filename = std::string(sample) + ".bmp";
            if (!scene.save(QString::fromStdWString(
                    (output_directory / filename).wstring()))) {
                return fail("could not save a full-screen trivid checkpoint");
            }
            trace << sample << '\t' << opening.trivid_animation_loop_frame << '\t'
                  << opening.source_frame << '\t' << timed_phase << '\t'
                  << opening.trivid_animation.timed_state.x << '\t'
                  << opening.trivid_animation.timed_state.y << '\t'
                  << opening.trivid_animation.projection_state.x_accumulator
                  << '\t'
                  << opening.trivid_animation.projection_state.y_accumulator
                  << '\t' << pixel_counts[0] << '\t' << pixel_counts[1]
                  << '\t' << pixel_counts[2] << '\t' << filename << '\n';
            if (timed_phase < 4U) {
                saw_timed_phase[timed_phase] = true;
            }
            if (sample == "pre-exit" &&
                (!scene.save(QString::fromStdWString(
                     (output_directory / "actual.bmp").wstring())) ||
                 QImage(QString::fromStdWString(
                     (output_directory / "actual.bmp").wstring())) != scene)) {
                return fail("pre-exit whole-screen actual.bmp readback failed");
            }
            return 0;
        };

        if (capture("stage-entry") != 0) {
            return 3;
        }
        bool saw_midpoint = false;
        bool saw_pre_exit = false;
        while (state_.phase == StartupIntegrationPhase::opening_intro &&
               state_.opening_intro.scene == OpeningIntroScene::trivid &&
               state_.opening_intro.stage ==
                   OpeningIntroStage::orchestrator_loop) {
            const auto& opening = state_.opening_intro;
            const auto loop_frame = opening.trivid_animation_loop_frame;
            if (loop_frame == kMovingMidpointLoopFrame && !saw_midpoint) {
                if (capture("moving-midpoint") != 0) {
                    return 3;
                }
                saw_midpoint = true;
            }
            if (opening.trivid_animation.timed_state.phase > 0U &&
                opening.trivid_animation.timed_state.phase <= 3U &&
                !saw_timed_phase[opening.trivid_animation.timed_state.phase]) {
                const auto label = "timed-phase-" + std::to_string(
                    opening.trivid_animation.timed_state.phase);
                if (capture(label) != 0) {
                    return 3;
                }
            }
            if (loop_frame == kStageExitLoopFrame && !saw_pre_exit) {
                if (capture("pre-exit") != 0) {
                    return 3;
                }
                saw_pre_exit = true;
            }
            advance_one_source_frame();
        }
        if (!saw_low_priority || !saw_high_priority || !saw_midpoint ||
            !saw_pre_exit || !saw_timed_phase[1] || !saw_timed_phase[2] ||
            !saw_timed_phase[3]) {
            return fail("the full source loop did not visit every expected priority/timing checkpoint");
        }

        std::cout << "opening_trivid_layer_qa=passed samples=6"
                  << " source_priority=verified"
                  << " actual="
                  << (output_directory / "actual.bmp").string() << '\n';
        return 0;
    }

    int run_intro_to_field_smoke() {
        host_frame_timer_.stop();
        constexpr int kMaxFrames = 8000;
        int frames = 0;
        const auto pump = [this, &frames] {
            if (frames >= kMaxFrames) {
                return false;
            }
            advance_one_source_frame();
            ++frames;
            return true;
        };

        while (state_.phase == StartupIntegrationPhase::pre_title) {
            if (!pump()) {
                std::cerr << "intro-to-field: boot did not reach title\n";
                return 3;
            }
        }
        if (state_.phase != StartupIntegrationPhase::title_ready) {
            std::cerr << "intro-to-field: phase after boot="
                      << startup_integration_phase_name(state_.phase) << '\n';
            return 3;
        }

        while (state_.phase == StartupIntegrationPhase::title_ready) {
            pending_title_controller_word_ = static_cast<std::uint16_t>(
                static_cast<std::uint16_t>(kTitleStartButton) << 8U);
            if (!pump()) {
                std::cerr << "intro-to-field: title did not accept Start\n";
                return 3;
            }
        }
        if (state_.phase != StartupIntegrationPhase::start_options_shell ||
            !pump() ||
            state_.phase != StartupIntegrationPhase::start_options) {
            std::cerr << "intro-to-field: phase after title="
                      << startup_integration_phase_name(state_.phase) << '\n';
            return 3;
        }

        advance_startup_integration(
            state_, kStartupMenuA, startup_callbacks_);
        if (state_.phase != StartupIntegrationPhase::joshua_archetype) {
            std::cerr << "intro-to-field: New Game did not reach Joshua\n";
            return 3;
        }
        advance_startup_integration(
            state_, kStartupMenuA, startup_callbacks_);
        qa_finish_archetype_exit_fade();
        if (state_.phase != StartupIntegrationPhase::opening_intro) {
            std::cerr << "intro-to-field: Joshua did not start opening\n";
            return 3;
        }
        while (state_.phase == StartupIntegrationPhase::opening_intro) {
            if (!pump()) {
                std::cerr << "intro-to-field: opening did not complete\n";
                return 3;
            }
        }
        if (state_.phase != StartupIntegrationPhase::field_ready ||
            !field_scene_runtime_.ready()) {
            std::cerr << "intro-to-field: field not ready phase="
                      << startup_integration_phase_name(state_.phase)
                      << " bootstrap=" << field_scene_runtime_.failure()
                      << '\n';
            return 3;
        }

        QImage scene(kSceneWidth, kSceneHeight, QImage::Format_RGB32);
        scene.fill(Qt::black);
        QPainter painter(&scene);
        field_scene_runtime_.paint(painter);
        painter.end();
        if (count_playfield_lit(scene) < 100) {
            std::cerr << "intro-to-field: playfield buried under opaque HUD\n";
            return 3;
        }
        if (!field_hud_chrome_survives(scene, asset_root_)) {
            std::cerr << "intro-to-field: field HUD chrome was not preserved\n";
            return 3;
        }
        const auto& buffers = field_scene_runtime_.state().field_scene_buffers;
        std::cout << "intro_to_field=ready scene_reference="
                  << buffers.scene_reference << " camera="
                  << buffers.camera_x << ',' << buffers.camera_y
                  << " field_position="
                  << field_scene_runtime_.field_entity_world_position().x
                  << ','
                  << field_scene_runtime_.field_entity_world_position().y
                  << " entity_visible="
                  << (field_scene_runtime_.field_entity_visible() ? 1 : 0)
                  << " opening_frames=" << frames << '\n';
        return 0;
    }

    int run_opening_start_skip_qa(
        const std::filesystem::path& output_directory,
        const std::uint32_t frames_before_a,
        const std::string& expected_start_stage) {
        constexpr std::uint16_t kFieldProfileSongId = 15U;
        constexpr std::uint16_t kIntroStage2MusicId = 17U;
        constexpr std::uint16_t kFirstSoundEffectId = 20U;
        constexpr std::uint32_t kMaxChopperHandoffFrames = 5000U;
        constexpr std::uint32_t kNormalSkipHandoffFrames = 35U;
        constexpr std::uint32_t kStage2FirstLoopExtraFrame = 1U;
        host_frame_timer_.stop();
        std::filesystem::create_directories(output_directory);
        const auto audio_wav_path =
            output_directory / "opening-start-skip-audio.wav";
        set_audio_wav_output(audio_wav_path);
        if (prepare_opening_dump(0U, true) != 0) {
            return 3;
        }
        const auto intro_stage2_status =
            audio_playback_->playback_status_for_event(kIntroStage2MusicId);
        if (!intro_stage2_status.mapped || !intro_stage2_status.audio_available ||
            audio_playback_->alias_for_event(kIntroStage2MusicId) !=
                "audio.intro.title.stage-2") {
            std::cerr << "opening Start-skip QA: intro page 2 audio is not "
                         "mapped to its rendered Timer-A track\n";
            return 3;
        }

        // Restore source-timed presentation holds before selecting an input
        // frame. This advances the actual intro stages and blocking calls.
        opening_presentation_holds_enabled_ = true;
        for (std::uint32_t frame = 0U; frame < frames_before_a; ++frame) {
            advance_one_source_frame();
        }
        QKeyEvent a_press(QEvent::KeyPress, Qt::Key_Z, Qt::NoModifier);
        keyPressEvent(&a_press);
        advance_one_source_frame();
        if (state_.phase != StartupIntegrationPhase::opening_intro) {
            std::cerr << "opening Start-skip QA: A incorrectly skipped the "
                         "opening\n";
            return 3;
        }

        // The ROM only latches Start as the skip edge; A must not leave this
        // scene. The trace position below is the input's sampled stage.
        const auto start_input_stage =
            opening_intro_stage_name(state_.opening_intro.stage);
        if (start_input_stage != expected_start_stage) {
            std::cerr << "opening Start-skip QA: input at frame "
                      << frames_before_a + 1U << " reached stage "
                      << start_input_stage << "; expected "
                      << expected_start_stage << '\n';
            return 3;
        }
        const bool route_has_reached_intro_stage2 =
            expected_start_stage != "schedule";
        if (route_has_reached_intro_stage2 &&
            std::none_of(audio_playback_->events().begin(),
                         audio_playback_->events().end(),
                         [](const AudioEvent& event) {
                             return event.op == AudioOp::start &&
                                    event.id == kIntroStage2MusicId;
                         })) {
            std::cerr << "opening Start-skip QA: the source 0x11 page-2 "
                         "music request did not start its mapped track\n";
            return 3;
        }
        const auto start_audio_event = audio_playback_->events().size();
        const auto start_mixer_frame = audio_playback_->mixer().frame();
        QKeyEvent start_press(QEvent::KeyPress, Qt::Key_Space,
                              Qt::NoModifier);
        const auto boundary_start = presentation_boundaries_.size();
        keyPressEvent(&start_press);
        std::uint32_t skip_frames = 0U;
        const bool start_during_chopper =
            expected_start_stage == "stage_loop";
        const bool start_during_stage2_first_loop =
            expected_start_stage == "stage2_first_loop";
        if (start_during_chopper) {
            // The airport loop clears the Start marker before its cab mode;
            // the ROM continues into New Game instead of taking 0x59CFE yet.
            while (state_.phase == StartupIntegrationPhase::opening_intro &&
                   skip_frames < kMaxChopperHandoffFrames) {
                advance_one_source_frame();
                ++skip_frames;
            }
            if (state_.phase != StartupIntegrationPhase::field_ready ||
                state_.opening_intro.stage == OpeningIntroStage::interrupted ||
                skip_frames < 64U) {
                std::cerr << "opening Start-skip QA: chopper Start did not "
                             "continue through the ROM cab handoff; phase="
                          << startup_integration_phase_name(state_.phase)
                          << " stage="
                          << opening_intro_stage_name(state_.opening_intro.stage)
                          << " frames=" << skip_frames << '\n';
                return 3;
            }
        } else {
            // 0x59CFE's 0x131C fades the scene for 34 VBlanks before the field.
            const auto expected_handoff_frames =
                kNormalSkipHandoffFrames +
                (start_during_stage2_first_loop
                     ? kStage2FirstLoopExtraFrame
                     : 0U);
            do {
                advance_one_source_frame();
                ++skip_frames;
            } while (state_.phase == StartupIntegrationPhase::opening_intro &&
                     skip_frames < 64U);
            if (skip_frames != expected_handoff_frames) {
                std::cerr << "opening Start-skip QA: palette exit fade took "
                          << skip_frames << " frames\n";
                return 3;
            }
        }
        if (state_.phase != StartupIntegrationPhase::field_ready ||
            (!start_during_chopper &&
             state_.opening_intro.stage != OpeningIntroStage::interrupted) ||
            !state_.new_game_opening_completed ||
            !field_scene_runtime_.ready() ||
            !field_scene_runtime_.opening_auto_walk_active_for_dump()) {
            std::cerr << "opening Start-skip QA: Start did not return to the "
                         "New Game field setup and arm its Lua event; phase="
                      << startup_integration_phase_name(state_.phase)
                      << " field=" << field_scene_runtime_.failure() << '\n';
            return 3;
        }
        const auto start_sample = std::find(
            presentation_boundaries_.begin() +
                static_cast<std::ptrdiff_t>(boundary_start),
            presentation_boundaries_.end(), "opening.sample_controller");
        const auto start_latch = std::find(
            presentation_boundaries_.begin() +
                static_cast<std::ptrdiff_t>(boundary_start),
            presentation_boundaries_.end(), "opening.latch_controller_events");
        const auto exit_sample = std::find(
            presentation_boundaries_.begin() +
                static_cast<std::ptrdiff_t>(boundary_start),
            presentation_boundaries_.end(),
            "0x59CFE.sample_controller_input");
        if (start_sample == presentation_boundaries_.end() ||
            start_latch == presentation_boundaries_.end() ||
            exit_sample == presentation_boundaries_.end() ||
            !(start_sample < start_latch) || !(start_latch < exit_sample)) {
            std::cerr << "opening Start-skip QA: source sample/latch/exit "
                         "order was not preserved\n";
            return 3;
        }

        QImage actual(kSceneWidth, kSceneHeight, QImage::Format_RGB32);
        actual.fill(Qt::black);
        QPainter painter(&actual);
        field_scene_runtime_.paint(painter);
        painter.end();
        if (count_playfield_lit(actual) < 100 ||
            !field_hud_chrome_survives(actual, asset_root_)) {
            std::cerr << "opening Start-skip QA: field frame is not a clean "
                         "playable screen\n";
            return 3;
        }
        const auto actual_path = output_directory / "actual.bmp";
        if (!actual.save(QString::fromStdWString(actual_path.wstring())) ||
            QImage(QString::fromStdWString(actual_path.wstring())) != actual) {
            std::cerr << "opening Start-skip QA: field actual.bmp failed "
                         "round-trip validation\n";
            return 3;
        }
        const auto field_start_position =
            field_scene_runtime_.field_entity_world_position();

        // Drive the real Qt source-frame loop through the field audio handoff,
        // PCM output, opening walk, motel-sign fade, and Stoker's dialogue.
        constexpr std::uint32_t kPostSkipAudioFrames = 200U;
        std::optional<std::uint32_t> arrival_frame;
        // First mixer frame rendered under the 0x12F6 field fade-in hold.
        std::optional<std::uint64_t> field_visible_frame;
        const auto note_field_visible = [this, &field_visible_frame] {
            if (!field_visible_frame && !opening_presentation_holds_.empty() &&
                opening_presentation_holds_.front().kind ==
                    OpeningPresentationHoldKind::fade_in) {
                field_visible_frame = audio_playback_->mixer().frame();
            }
        };
        for (std::uint32_t frame = 0U; frame < kPostSkipAudioFrames; ++frame) {
            advance_one_source_frame();
            note_field_visible();
            if (!arrival_frame && field_scene_runtime_.dialogue_open()) {
                arrival_frame = frame + 1U;
            }
        }
        // The opening presentation may hold the field black while the source
        // scene and audio services finish their blocking work. Keep driving
        // the same production loop until its existing Stoker-arrival check is
        // reached; the first 200 frames above remain the required PCM window.
        for (std::uint32_t frame = 0U;
             frame < 256U && !arrival_frame.has_value(); ++frame) {
            advance_one_source_frame();
            note_field_visible();
            if (field_scene_runtime_.dialogue_open()) {
                arrival_frame = kPostSkipAudioFrames + frame + 1U;
            }
        }
        audio_playback_->finish_output();
        if (!arrival_frame.has_value()) {
            std::cerr << "opening Start-skip QA: Stoker's dialogue did not "
                         "open within the 200-frame audio capture\n";
            return 3;
        }
        const auto arrival_frames = *arrival_frame;

        // 0x07F0 setup between its 0x53126 and the 0x2900 song request
        // (emulator: fade end 3554, song 3562).
        constexpr std::uint64_t kFieldSongSetupFrames = 8U;
        constexpr std::uint64_t kAudioFadeFrames =
            static_cast<std::uint64_t>(kGemsFadeSteps) * kGemsFadeStepFrames;
        // 0x59CFE's 0x131C: 17 passes x two VBlanks over the movie.
        constexpr std::uint64_t kStartExitPaletteFrames = 34U;
        // Emulator ground truth, Start at +300: song 0x0F at 378 (0x131C,
        // 0x59D0A's 0x53126, 0x07F0's 0x53126, then the 8-frame setup) and
        // the field's first visible picture at 444.
        constexpr std::uint64_t kStartToFieldSongFrames =
            kStartExitPaletteFrames + 2U * kAudioFadeFrames +
            kFieldSongSetupFrames;
        constexpr std::uint64_t kStartToFieldVisibleFrames = 444U - 300U;
        static_assert(kStartToFieldSongFrames == 378U - 300U);
        const auto expected_start_to_field_song_frames =
            kStartToFieldSongFrames +
            (start_during_stage2_first_loop
                 ? kStage2FirstLoopExtraFrame
                 : 0U);
        const auto expected_start_to_field_visible_frames =
            kStartToFieldVisibleFrames +
            (start_during_stage2_first_loop
                 ? kStage2FirstLoopExtraFrame
                 : 0U);

        const auto& audio_events = audio_playback_->events();
        const auto audio_begin = audio_events.begin() +
            static_cast<std::ptrdiff_t>(start_audio_event);
        const auto field_music = std::find_if(
            audio_begin, audio_events.end(), [](const AudioEvent& event) {
                return event.op == AudioOp::start &&
                       event.id == kFieldProfileSongId;
            });
        if (field_music == audio_events.end()) {
            std::cerr << "opening Start-skip QA: field profile song did not "
                         "start\n";
            return 3;
        }
        std::vector<const AudioEvent*> music_starts;
        for (auto event = audio_begin; event != audio_events.end(); ++event) {
            if (event->op == AudioOp::start &&
                event->id < kFirstSoundEffectId) {
                music_starts.push_back(&*event);
                if (event->id != kFieldProfileSongId) {
                    std::cerr << "opening Start-skip QA: unexpected music "
                                 "id " << event->id
                              << " started after the Start edge\n";
                    return 3;
                }
            }
        }
        if (music_starts.size() != 1U || music_starts.front() != &*field_music) {
            std::cerr << "opening Start-skip QA: expected one post-Start song "
                         "start for the field profile, got "
                      << music_starts.size() << '\n';
            return 3;
        }
        const auto field_song_stop = std::find_if(
            audio_begin, field_music, [](const AudioEvent& event) {
                return event.op == AudioOp::stop &&
                       event.id == kFieldProfileSongId;
            });
        if (field_song_stop == field_music ||
            field_song_stop->frame != field_music->frame) {
            std::cerr << "opening Start-skip QA: field profile did not issue "
                         "same-frame stop then start\n";
            return 3;
        }
        std::vector<std::uint64_t> fade_end_frames;
        for (auto event = audio_begin; event != field_music; ++event) {
            if (event->op == AudioOp::stop_all) {
                fade_end_frames.push_back(event->frame);
            }
        }
        if (fade_end_frames.size() != 2U) {
            std::cerr << "opening Start-skip QA: expected exactly two "
                         "source fades before the field song, got "
                      << fade_end_frames.size() << '\n';
            return 3;
        }
        if (field_music->frame !=
            fade_end_frames.back() + kFieldSongSetupFrames) {
            std::cerr << "opening Start-skip QA: field song started "
                      << (field_music->frame - fade_end_frames.back())
                      << " frames after the second fade; expected "
                      << kFieldSongSetupFrames << '\n';
            return 3;
        }
        if (!start_during_chopper &&
            field_music->frame - start_mixer_frame !=
                expected_start_to_field_song_frames) {
            std::cerr << "opening Start-skip QA: field song started "
                      << (field_music->frame - start_mixer_frame)
                      << " frames after Start; ROM route expects "
                      << expected_start_to_field_song_frames << '\n';
            return 3;
        }
        if (!field_visible_frame.has_value() ||
            (!start_during_chopper &&
             *field_visible_frame - start_mixer_frame !=
                 expected_start_to_field_visible_frames) ||
            (start_during_chopper &&
             *field_visible_frame - field_music->frame !=
                 kStartToFieldVisibleFrames - kStartToFieldSongFrames)) {
            std::cerr << "opening Start-skip QA: field became visible "
                      << (field_visible_frame.has_value()
                              ? static_cast<std::int64_t>(
                                    *field_visible_frame - start_mixer_frame)
                              : -1)
                      << " frames after Start; source route expects "
                      << expected_start_to_field_visible_frames << '\n';
            return 3;
        }

        std::ifstream wav(audio_wav_path, std::ios::binary);
        wav.seekg(44, std::ios::beg);
        if (!wav) {
            std::cerr << "opening Start-skip QA: could not read rendered PCM\n";
            return 3;
        }
        std::vector<std::int16_t> pcm;
        std::int16_t sample = 0;
        while (wav.read(reinterpret_cast<char*>(&sample), sizeof(sample))) {
            pcm.push_back(sample);
        }
        const auto frame_count =
            pcm.size() / (2U * kAudioSamplesPerFrame);
        std::vector<std::int32_t> frame_peaks(frame_count, 0);
        for (std::size_t frame = 0U; frame < frame_count; ++frame) {
            for (std::size_t sample_index = 0U;
                 sample_index < 2U * kAudioSamplesPerFrame; ++sample_index) {
                const auto value = std::abs(static_cast<std::int32_t>(
                    pcm[frame * 2U * kAudioSamplesPerFrame + sample_index]));
                frame_peaks[frame] = std::max(frame_peaks[frame], value);
            }
        }
        std::vector<std::uint64_t> fade_start_frames;
        for (auto event = audio_begin; event != audio_events.end(); ++event) {
            if (event->op == AudioOp::attenuate &&
                event->id == kGemsFadeStep) {
                fade_start_frames.push_back(event->frame);
            }
        }
        if (fade_start_frames.size() < 3U) {
            std::cerr << "opening Start-skip QA: motel-sign audio fade was "
                         "not observed\n";
            return 3;
        }
        const auto second_fade_end = fade_end_frames.back();
        if (second_fade_end >= frame_peaks.size()) {
            std::cerr << "opening Start-skip QA: rendered PCM ended before "
                         "the second fade\n";
            return 3;
        }
        // Stage 2 is a changing YM DAC waveform, so its mixed PCM peak can
        // rise while the source gain steps down. Verify the ROM's exact
        // command ramp here; audio_mixer_test separately checks the rendered
        // release tail at 0x78 and that the same-frame restore cannot raise it.
        const auto has_audio_event = [&audio_begin, &audio_events](
                                         const AudioOp op,
                                         const std::uint16_t id,
                                         const std::uint64_t frame) {
            return std::any_of(audio_begin, audio_events.end(),
                               [op, id, frame](const AudioEvent& event) {
                                   return event.op == op && event.id == id &&
                                          event.frame == frame;
                               });
        };
        for (std::size_t fade_index = 0U; fade_index < 2U; ++fade_index) {
            const auto fade_start = fade_start_frames[fade_index];
            for (std::uint32_t step = 1U; step <= kGemsFadeSteps; ++step) {
                const auto frame = fade_start +
                    static_cast<std::uint64_t>(step - 1U) *
                        kGemsFadeStepFrames;
                const auto level = static_cast<std::uint16_t>(
                    step * kGemsFadeStep);
                if (!has_audio_event(AudioOp::attenuate, level, frame)) {
                    std::cerr << "opening Start-skip QA: ROM fade level "
                              << level << " was not issued at mixer frame "
                              << frame << '\n';
                    return 3;
                }
            }
            const auto fade_end = fade_start +
                static_cast<std::uint64_t>(kGemsFadeSteps) *
                    kGemsFadeStepFrames;
            if (!has_audio_event(AudioOp::stop_all, 0U, fade_end) ||
                !has_audio_event(AudioOp::attenuate, 0U, fade_end)) {
                std::cerr << "opening Start-skip QA: ROM fade did not stop "
                             "and restore gain at mixer frame "
                          << fade_end << '\n';
                return 3;
            }
        }
        const auto motel_fade = fade_start_frames[2U];
        const auto motel_delay = motel_fade > field_music->frame
            ? motel_fade - field_music->frame
            : 0U;
        if (motel_delay < 30U) {
            std::cerr << "opening Start-skip QA: motel-sign fade started "
                      << motel_delay
                      << " frames after 0x0F; expected at least 30\n";
            return 3;
        }
        bool full_level = false;
        for (auto event = audio_begin; event != audio_events.end() &&
             event->frame < motel_fade; ++event) {
            if (event->op == AudioOp::attenuate) {
                full_level = event->id == 0U;
            }
        }
        bool field_song_audible = false;
        for (auto frame = field_music->frame;
             frame < motel_fade && frame < frame_peaks.size(); ++frame) {
            field_song_audible = field_song_audible || frame_peaks[frame] > 0;
        }
        if (!full_level || !field_song_audible) {
            std::cerr << "opening Start-skip QA: 0x0F was not audible at "
                         "attenuation 0 before the motel-sign fade\n";
            return 3;
        }

        // The skip must leave no intro audio behind. ROM 0x59CFE runs two
        // 0x53126 fades (each ends with op 0x16 stop-all, 0x52FA0) before
        // play_music 0x0F; nothing from the opening is restarted. Intro
        // audio is only the 0x10/0x11/0x12 page songs and the 0x5C/0x5D
        // logo sequences; the ROM's audio table has no separate voice or
        // narration stream.
        constexpr std::array<std::uint16_t, 5> kIntroOwnedAudioIds{
            static_cast<std::uint16_t>(srx::MusicId::INTRO_PAGE_1),  // 0x10
            static_cast<std::uint16_t>(srx::MusicId::INTRO_PAGE_2),  // 0x11
            static_cast<std::uint16_t>(srx::MusicId::INTRO_PAGE_3),  // 0x12
            static_cast<std::uint16_t>(srx::SoundId::SEGA_LOGO_SHOCK),  // 0x5C
            static_cast<std::uint16_t>(
                srx::SoundId::SHADOWRUN_LOGO_REVEAL),  // 0x5D
        };
        const auto is_intro_owned = [&kIntroOwnedAudioIds](
                                        const std::uint16_t id) {
            return std::find(kIntroOwnedAudioIds.begin(),
                             kIntroOwnedAudioIds.end(),
                             id) != kIntroOwnedAudioIds.end();
        };
        for (auto event = audio_begin; event != audio_events.end(); ++event) {
            if (event->op != AudioOp::start) {
                continue;
            }
            if (is_intro_owned(event->id) ||
                (event < field_music && event->id != kFieldProfileSongId)) {
                std::cerr << "opening Start-skip QA: resource " << event->id
                          << " started at mixer frame " << event->frame
                          << " after the Start edge\n";
                return 3;
            }
        }
        for (const auto id : kIntroOwnedAudioIds) {
            if (audio_playback_->mixer().playing(id)) {
                std::cerr << "opening Start-skip QA: intro resource " << id
                          << " is still playing at Stoker's arrival\n";
                return 3;
            }
        }
        // After the second fade's stop-all, only the key-off release tail
        // may sound until 0x0F starts; the rendered PCM must then be silent.
        constexpr std::uint64_t kReleaseTailFrames =
            (kAudioReleaseSamples + kAudioSamplesPerFrame - 1U) /
            kAudioSamplesPerFrame;
        auto silent_from = second_fade_end + kReleaseTailFrames;
        if (!start_during_chopper) {
            // The user's requirement: a 0x59CFE Start skip cuts the intro
            // sound cleanly. The host fades the voices sounding at the Start
            // edge over kSceneSkipAudioFadeFrames, so the PCM is silent from
            // there, not only after the ROM's two 0x53126 fades.
            const auto skip_fade = std::find_if(
                audio_begin, field_music, [](const AudioEvent& event) {
                    return event.op == AudioOp::host_voice_fade;
                });
            if (skip_fade == field_music ||
                skip_fade->id != kSceneSkipAudioFadeFrames ||
                skip_fade->frame > start_mixer_frame + 2U) {
                std::cerr << "opening Start-skip QA: the Start edge did not "
                             "fade the interrupted scene's audio\n";
                return 3;
            }
            silent_from = skip_fade->frame + kSceneSkipAudioFadeFrames;
        }
        for (auto frame = silent_from;
             frame < field_music->frame && frame < frame_peaks.size();
             ++frame) {
            if (frame_peaks[frame] != 0) {
                std::cerr << "opening Start-skip QA: rendered audio peak "
                          << frame_peaks[frame] << " at mixer frame " << frame
                          << " between the skip and 0x0F\n";
                return 3;
            }
        }

        const auto& arrival = field_scene_runtime_.dialogue_panel();
        const auto field_arrival_position =
            field_scene_runtime_.field_entity_world_position();
        if (!field_scene_runtime_.dialogue_open() ||
            field_scene_runtime_.opening_auto_walk_active_for_dump() ||
            (field_start_position.x == field_arrival_position.x &&
             field_start_position.y == field_arrival_position.y) ||
            arrival.actor_name != "Stoker" || arrival.option_count != 1U) {
            std::cerr << "opening Start-skip QA: scripted field entry did not "
                         "move the runner into Stoker's arrival dialogue\n";
            return 3;
        }
        QImage arrival_image(kSceneWidth, kSceneHeight, QImage::Format_RGB32);
        arrival_image.fill(Qt::black);
        QPainter arrival_painter(&arrival_image);
        field_scene_runtime_.paint(arrival_painter);
        arrival_painter.end();
        if (!dialogue_more_delimiters_are_mirrored(arrival_image)) {
            std::cerr << "opening Start-skip QA: Stoker < MORE > markers "
                         "do not face outward\n";
            return 3;
        }
        const auto arrival_path = output_directory / "stoker-arrival.bmp";
        if (!arrival_image.save(
                QString::fromStdWString(arrival_path.wstring())) ||
            QImage(QString::fromStdWString(arrival_path.wstring())) !=
                arrival_image) {
            std::cerr << "opening Start-skip QA: Stoker arrival BMP failed "
                         "round-trip validation\n";
            return 3;
        }
        std::ofstream trace(output_directory / "opening-start-skip-qa.tsv");
        if (!trace) {
            std::cerr << "opening Start-skip QA: could not write trace\n";
            return 3;
        }
        trace << "result\topening_stage\topening_frame\tinput_frame\t"
                 "input_stage\tfield_scene\t"
                 "arrival_frames\tstart_x\tstart_y\tarrival_x\tarrival_y\t"
                 "arrival_speaker\timage\tarrival_image\n"
              << "start_skipped\t"
              << opening_intro_stage_name(state_.opening_intro.stage) << '\t'
              << state_.opening_intro.source_frame << '\t'
              << frames_before_a + 1U << '\t' << start_input_stage << '\t'
              << field_scene_runtime_.state().field_scene_buffers
                     .scene_reference
              << '\t' << arrival_frames << '\t' << field_start_position.x
              << '\t' << field_start_position.y << '\t'
              << field_arrival_position.x << '\t'
              << field_arrival_position.y << '\t' << arrival.actor_name
              << '\t' << actual_path.string() << '\t' << arrival_path.string()
              << '\n';
        trace.close();
        if (!trace) {
            std::cerr << "opening Start-skip QA: trace write failed\n";
            return 3;
        }
        std::ofstream audio_trace(output_directory / "audio-events.tsv");
        if (!audio_trace) {
            std::cerr << "opening Start-skip QA: could not write audio trace\n";
            return 3;
        }
        audio_trace << "mixer_frame\trelative_to_start\tcommand\tkind\tid\n";
        for (const auto& event : audio_events) {
            const auto relative = static_cast<std::int64_t>(event.frame) -
                                  static_cast<std::int64_t>(start_mixer_frame);
            const char* command = "unknown";
            const char* kind = "resource";
            switch (event.op) {
            case AudioOp::start:
                command = "start";
                kind = event.id < kFirstSoundEffectId ? "music" : "effect";
                break;
            case AudioOp::stop:
                command = "stop";
                kind = event.id < kFirstSoundEffectId ? "music" : "effect";
                break;
            case AudioOp::stop_all:
                command = "stop_all";
                kind = "all";
                break;
            case AudioOp::attenuate:
                command = "fade";
                kind = "level";
                break;
            }
            audio_trace << event.frame << '\t' << relative << '\t' << command
                        << '\t' << kind << '\t' << event.id << '\n';
        }
        audio_trace.close();
        if (!audio_trace) {
            std::cerr << "opening Start-skip QA: audio trace write failed\n";
            return 3;
        }
        std::cout << "opening_start_skip_qa=passed opening_frame="
                  << state_.opening_intro.source_frame << " scene="
                  << field_scene_runtime_.state().field_scene_buffers
                         .scene_reference
                  << " input_frame=" << frames_before_a + 1U
                  << " input_stage=" << start_input_stage
                  << " handoff_frames=" << skip_frames
                  << " arrival_frames=" << arrival_frames
                  << " music_frame=" << field_music->frame
                  << " motel_fade_frame=" << motel_fade
                  << " actual=" << actual_path.string()
                  << " stoker_arrival=" << arrival_path.string() << '\n';
        return 0;
    }

    int run_startup_qa(const std::filesystem::path& output_directory) {
        host_frame_timer_.stop();
        opening_presentation_holds_enabled_ = false;
        std::filesystem::create_directories(output_directory);
        std::ofstream trace(output_directory / "startup-qa.tsv");
        if (!trace) {
            std::cerr << "startup qa: could not open trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        trace << "label\tphase\tboot_frame\topening_frame\tstage\tscene"
                 "\tpalette_weight\n";

        std::ofstream title_scroll_trace(
            output_directory / "title-scroll-qa.tsv");
        if (!title_scroll_trace) {
            std::cerr << "startup qa: could not open title scroll trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        title_scroll_trace
            << "label\ttitle_frame\tbackground_scroll\tcircuit_phase\n";

        std::ofstream title_shimmer_trace(
            output_directory / "title-shimmer-qa.tsv");
        if (!title_shimmer_trace) {
            std::cerr << "startup qa: could not open title shimmer trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        title_shimmer_trace
            << "title_frame\tpaired_video_frame_30fps\tcompletion_state\t"
               "light_countdown\tlight_phase\trom_countdown\trom_phase\t"
               "matches\n";

        std::ofstream title_circuit_palette_trace(
            output_directory / "title-circuit-palette-qa.tsv");
        if (!title_circuit_palette_trace) {
            std::cerr << "startup qa: could not open title circuit palette "
                         "trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        title_circuit_palette_trace
            << "label\ttitle_frame\tlogo_columns\tcompletion_state\t"
               "palette_countdown\tpalette_steps\tcorner_ink_pixels\n";

        std::ofstream title_sprite_trace(
            output_directory / "title-sprite-lifetime-qa.tsv");
        if (!title_sprite_trace) {
            std::cerr << "startup qa: could not open title sprite trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        title_sprite_trace
            << "label\ttitle_frame\tlogo_columns\tsprite_phase\tsprite_x\t"
               "projection_visible\tright_edge_overlay_pixels\n";

        std::ofstream title_prompt_trace(
            output_directory / "title-prompt-qa.tsv");
        if (!title_prompt_trace) {
            std::cerr << "startup qa: could not open title prompt trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        title_prompt_trace
            << "label\ttitle_frame\tframes_remaining\tvariant\tvisible\t"
               "prompt_foreground_pixels\tprompt_exact_matches\t"
               "copyright_foreground_pixels\tcopyright_exact_matches\n";

        std::ofstream title_exit_trace(
            output_directory / "title-exit-fade-qa.tsv");
        if (!title_exit_trace) {
            std::cerr << "startup qa: could not open title exit trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        title_exit_trace
            << "label\tframe\tfade_vblank\tpalette_pass\t"
               "vblanks_in_pass\tactive\tcomplete\tpalette_steps\t"
               "phase\n";

        std::ofstream title_mode_entry_trace(
            output_directory / "title-mode-entry-qa.tsv");
        if (!title_mode_entry_trace) {
            std::cerr << "startup qa: could not open title mode-entry trace in "
                      << output_directory.string() << '\n';
            return 3;
        }
        title_mode_entry_trace
            << "label\tframe\tvblank\ttransactions_started\t"
               "vblanks_in_transaction\tactive\tcomplete\tflushes\t"
               "audio_ticks\tphase\n";

        const auto title_background_matches =
            [this](const QImage& scene, const bool full_background) {
                const auto phase = static_cast<std::size_t>(
                    title_loop_.circuit_lights.phase %
                    kTitleCircuitPhaseCount);
                const auto passes = std::min<std::size_t>(
                    title_loop_.text.palette_steps,
                    kTitleCircuitPaletteRevealPassCount);
                const auto& background =
                    title_circuit_transition_cache_[phase][passes];
                if (background.isNull()) {
                    return false;
                }

                // Current title assets are screen-sized and start at (0,0).
                // Use the catalog origin and phase alias to compare only the
                // background-only band once foreground layers are present.
                const auto actual_alias = "title.circuit.background." +
                                          std::to_string(phase);
                const auto* record =
                    state_.asset_catalog.catalog.find(actual_alias);
                if (record == nullptr || background.height() <= 0) {
                    return false;
                }

                const auto& source = background;
                const auto height = source.height();
                const auto scroll = static_cast<int>(
                    title_loop_.animation_timer.animation_offset %
                    static_cast<std::uint16_t>(height));
                const auto first_y = full_background
                                         ? 0
                                         : std::max(0, record->origin_y);
                const auto last_y = full_background
                                        ? scene.height()
                                        : std::min(
                                              scene.height(),
                                              record->origin_y +
                                                  std::min(16, height));
                bool any_pixel_moved = false;
                for (int y = first_y; y < last_y; ++y) {
                    for (int x = 0; x < scene.width(); ++x) {
                        const auto source_x = x - record->origin_x;
                        const auto source_y = y - record->origin_y;
                        if (source_x < 0 || source_x >= source.width() ||
                            source_y < 0 || source_y >= height) {
                            continue;
                        }
                        const auto expected_y = (source_y + scroll) % height;
                        const auto expected =
                            source.pixelColor(source_x, expected_y);
                        const auto actual = scene.pixelColor(x, y);
                        if (actual.red() != expected.red() ||
                            actual.green() != expected.green() ||
                            actual.blue() != expected.blue()) {
                            std::cerr << "startup qa: title pixel mismatch at "
                                      << x << ',' << y << " phase="
                                      << static_cast<unsigned>(
                                             title_loop_.circuit_lights.phase)
                                      << " offset="
                                      << title_loop_.animation_timer
                                             .animation_offset
                                      << " source=" << expected.red() << ','
                                      << expected.green() << ','
                                      << expected.blue() << " actual="
                                      << actual.red() << ',' << actual.green()
                                      << ',' << actual.blue() << '\n';
                            return false;
                        }
                        any_pixel_moved = any_pixel_moved ||
                            expected != source.pixelColor(source_x, source_y);
                    }
                }
                return scroll == 0 || !full_background || any_pixel_moved;
            };

        const auto write_snapshot = [&](const std::string& name) {
            const auto path = output_directory / (name + ".bmp");
            const auto scene = render_scene();
            if (state_.phase == StartupIntegrationPhase::title_ready &&
                !title_background_matches(scene, false)) {
                std::cerr << "startup qa: title background did not follow the "
                             "source vertical scroll for "
                          << name << '\n';
                return false;
            }
            if (state_.phase == StartupIntegrationPhase::opening_intro &&
                state_.opening_intro.seattle_outline_frame != 0U &&
                state_.opening_intro.stage == OpeningIntroStage::schedule &&
                opening_scene_ == OpeningIntroScene::seattle) {
                const auto phase = static_cast<std::uint8_t>(std::min<
                    std::uint16_t>(
                        (state_.opening_intro.seattle_outline_frame - 1U) /
                            2U,
                        4U));
                const auto outline =
                    opening_intro_seattle_outline_plan(phase);
                const auto bottom_midpoint =
                    QPoint(outline.x + outline.width / 2,
                           outline.y + outline.height - 1);
                // CRAM levels (7,5,0) [C: emulator pixel 238,170,0].
                if (scene.pixelColor(bottom_midpoint) !=
                    QColor(238, 170, 0)) {
                    std::cerr
                        << "startup qa: Seattle focus box was not a fine "
                           "amber outline in phase "
                        << static_cast<unsigned>(phase) << '\n';
                    return false;
                }
            }
            if (state_.phase == StartupIntegrationPhase::opening_intro &&
                state_.opening_intro.scene_palette_weight == 0U) {
                for (int y = 0; y < scene.height(); ++y) {
                    for (int x = 0; x < scene.width(); ++x) {
                        if (scene.pixelColor(x, y) != QColor(Qt::black)) {
                            std::cerr
                                << "startup qa: zero-weight scene palette "
                                   "did not render black\n";
                            return false;
                        }
                    }
                }
            }
            const auto is_startup_menu =
                state_.phase == StartupIntegrationPhase::start_options_shell ||
                state_.phase == StartupIntegrationPhase::start_options ||
                state_.phase == StartupIntegrationPhase::save_load ||
                state_.phase == StartupIntegrationPhase::joshua_archetype;
            if (is_startup_menu &&
                (!startup_shell_survives(scene) ||
                 (state_.phase ==
                      StartupIntegrationPhase::start_options_shell &&
                  !startup_shell_only(scene)))) {
                std::cerr << "startup qa: startup bezel/decal layer was "
                             "not preserved or shell phase was not clean for "
                          << name << '\n';
                return false;
            }
            if (state_.phase == StartupIntegrationPhase::field_ready) {
                if (field_scene_runtime_.dialogue_open()) {
                    if (field_hud_chrome_survives(scene, asset_root_) ||
                        !image_has_green_ink(scene, 88, 16, 216, 120)) {
                        std::cerr << "startup qa: dialogue did not replace the "
                                     "field HUD with visible text for "
                                  << name << '\n';
                        return false;
                    }
                } else if (!field_hud_chrome_survives(scene, asset_root_)) {
                    std::cerr << "startup qa: field HUD chrome was not preserved "
                                 "for "
                              << name << '\n';
                    return false;
                }
            }
            if (state_.phase == StartupIntegrationPhase::opening_intro &&
                state_.opening_intro.scene == OpeningIntroScene::cab_map) {
                const auto cursor = cab_mode_selection_plan(
                    state_.opening_intro.post_intro_mode,
                    state_.opening_intro.post_intro_phase);
                struct CabCursorTileSample {
                    std::string_view name;
                    int x_offset;
                    int y_offset;
                };
                const std::array<CabCursorTileSample, 8> cursor_tiles{{
                    {"top.left", 0, 0},
                    {"top.middle", 8, 0},
                    {"top.right", cursor.cursor_width - 8, 0},
                    {"left", 0, 8},
                    {"right", cursor.cursor_width - 8, 8},
                    {"bottom.left", 0, cursor.cursor_height - 8},
                    {"bottom.middle", 8, cursor.cursor_height - 8},
                    {"bottom.right", cursor.cursor_width - 8,
                     cursor.cursor_height - 8},
                }};
                for (const auto& sample : cursor_tiles) {
                    const auto alias = std::string("intro.cab.cursor.") +
                                       std::string(sample.name);
                    const auto tile = draw_asset_cache_.find(alias);
                    if (tile == draw_asset_cache_.end() ||
                        tile->second.size() != QSize(8, 8)) {
                        std::cerr << "startup qa: cab cursor asset missing: "
                                  << alias << '\n';
                        return false;
                    }
                    int compared_pixels = 0;
                    for (int tile_y = 0; tile_y < 8; ++tile_y) {
                        for (int tile_x = 0; tile_x < 8; ++tile_x) {
                            const auto source =
                                tile->second.pixelColor(tile_x, tile_y);
                            if (source.alpha() == 0) {
                                continue;
                            }
                            const auto screen_x = cursor.cursor_x +
                                                  sample.x_offset + tile_x;
                            const auto screen_y = cursor.cursor_y +
                                                  sample.y_offset + tile_y;
                            if (screen_x < 0 || screen_x >= scene.width() ||
                                screen_y < 0 || screen_y >= scene.height() ||
                                scene.pixelColor(screen_x, screen_y) != source) {
                                std::cerr << "startup qa: cab cursor tile "
                                             "did not render at its ROM "
                                             "Plane-A position: "
                                          << alias << " in " << name << '\n';
                                return false;
                            }
                            ++compared_pixels;
                        }
                    }
                    if (compared_pixels == 0) {
                        std::cerr << "startup qa: cab cursor tile is empty: "
                                  << alias << '\n';
                        return false;
                    }
                }
            }
            if (state_.phase == StartupIntegrationPhase::opening_intro &&
                state_.opening_intro.scene == OpeningIntroScene::cab_map &&
                state_.opening_intro.post_intro_mode == 2U &&
                state_.opening_intro.post_intro_caption_visible) {
                const auto caption = cab_mode_selection_plan(
                    state_.opening_intro.post_intro_mode,
                    state_.opening_intro.post_intro_phase);
                const auto font = draw_asset_cache_.find("menu.startup.font");
                constexpr int kRedmondLeadingSpaces = 2;
                constexpr char kRedmondFirstLetter = 'R';
                const auto glyph = static_cast<int>(
                    static_cast<unsigned char>(kRedmondFirstLetter) - 0x20U);
                const auto glyph_x = (glyph % 16) * 8;
                const auto glyph_y = (glyph / 16) * 8;
                bool first_letter_is_white = false;
                if (font != draw_asset_cache_.end()) {
                    for (int y = 0; y < 8; ++y) {
                        for (int x = 0; x < 8; ++x) {
                            const auto source = font->second.pixelColor(
                                glyph_x + x, glyph_y + y);
                            const auto coverage = std::max(
                                {source.red(), source.green(), source.blue()});
                            if (source.alpha() == 0 || coverage == 0) {
                                continue;
                            }
                            const auto pixel = scene.pixelColor(
                                caption.caption_x +
                                    kRedmondLeadingSpaces * 8 + x,
                                caption.caption_y + y);
                            if (pixel.red() < 200 || pixel.green() < 200 ||
                                pixel.blue() < 200) {
                                std::cerr << "startup qa: Redmond cab caption "
                                             "was not rendered white\n";
                                return false;
                            }
                            first_letter_is_white = true;
                        }
                    }
                }
                if (!first_letter_is_white) {
                    std::cerr << "startup qa: Redmond cab caption glyph was "
                                 "not found\n";
                    return false;
                }
                // ROM 0x134D2 overlays 0xD4298 at Plane-A VRAM 0xE208;
                // 0x13726 writes the 18-cell caption at 0xEA10. Longplay
                // frame min_001/f_1650 shows a black strip behind the white
                // text. Redmond's first two and final cells are spaces.
                for (const auto x : {
                         caption.caption_x,
                         caption.caption_x + 8,
                         caption.caption_x +
                             static_cast<int>(caption.caption.size() - 1U) * 8}) {
                    for (int y = 0; y < 8; ++y) {
                        if (scene.pixelColor(x, caption.caption_y + y) !=
                            QColor(Qt::black)) {
                            std::cerr << "startup qa: cab caption backing was "
                                         "not black in " << name << '\n';
                            return false;
                        }
                    }
                }
            }
            if (!scene.save(QString::fromStdWString(path.wstring()))) {
                std::cerr << "startup qa: could not write " << path.string()
                          << '\n';
                return false;
            }
            return true;
        };
        const auto record = [&](const std::string& label) {
            trace << label << '\t'
                  << startup_integration_phase_name(state_.phase) << '\t'
                  << state_.frame.frame_count << '\t'
                  << state_.opening_intro.source_frame << '\t'
                  << opening_intro_stage_name(opening_stage_) << '\t'
                  << opening_intro_scene_name(opening_scene_) << '\t'
                  << static_cast<unsigned>(
                         state_.opening_intro.scene_palette_weight)
                  << '\n';
        };
        const auto fail = [&](const std::string_view message) {
            std::cerr << "startup qa: " << message << '\n';
            return 3;
        };

        record("boot.initial");
        if (!write_snapshot("00_boot_initial")) {
            return 3;
        }

        constexpr int kMaxFrames = 10000;
        int frames = 0;
        const auto pump = [&] {
            if (frames >= kMaxFrames) {
                return false;
            }
            advance_one_source_frame();
            ++frames;
            return true;
        };

        while (state_.phase == StartupIntegrationPhase::pre_title) {
            if (!pump()) {
                return fail("boot did not reach title");
            }
        }
        if (state_.phase != StartupIntegrationPhase::title_ready) {
            return fail("boot reached an unexpected phase");
        }
        record("title.ready");
        if (!write_snapshot("01_title_ready")) {
            return 3;
        }

        int title_frame = 0;
        const auto title_right_edge_overlay_pixels =
            [this](const QImage& scene) {
                const auto phase = static_cast<std::size_t>(
                    title_loop_.circuit_lights.phase %
                    kTitleCircuitPhaseCount);
                const auto background_alias =
                    "title.circuit.background." + std::to_string(phase);
                const auto passes = std::min<std::size_t>(
                    title_loop_.text.palette_steps,
                    kTitleCircuitPaletteRevealPassCount);
                const auto& background =
                    title_circuit_transition_cache_[phase][passes];
                const auto* background_record =
                    state_.asset_catalog.catalog.find(background_alias);
                const auto* logo_record =
                    state_.asset_catalog.catalog.find("title.logo");
                const auto logo_image = draw_asset_cache_.find("title.logo");
                const auto sprite_alias =
                    "title.sprite." + std::to_string(
                        title_loop_.sprite.phase % 6U);
                const auto* sprite_record =
                    state_.asset_catalog.catalog.find(sprite_alias);
                const auto sprite_image =
                    draw_asset_cache_.find(sprite_alias);
                if (background.isNull() || background_record == nullptr ||
                    logo_record == nullptr ||
                    logo_image == draw_asset_cache_.end() ||
                    sprite_record == nullptr ||
                    sprite_image == draw_asset_cache_.end() ||
                    background.height() <= 0) {
                    return -1;
                }

                // The extracted logo ends at x=309. Its transient flame can
                // travel beyond it, so compare that strip with the current
                // scrolled circuit pixels to prove the projection appears
                // before retirement and disappears afterward.
                const auto& source = background;
                const auto scroll = static_cast<int>(
                    title_loop_.animation_timer.animation_offset %
                    static_cast<std::uint16_t>(source.height()));
                const auto first_x = std::min(
                    scene.width(), std::max(
                                       0, logo_record->origin_x +
                                              logo_image->second.width()));
                const auto first_y = std::max(0, sprite_record->origin_y);
                const auto last_y = std::min(
                    scene.height(), sprite_record->origin_y +
                                        sprite_image->second.height());
                int differing_pixels = 0;
                for (int y = first_y; y < last_y; ++y) {
                    for (int x = first_x; x < scene.width(); ++x) {
                        const auto source_x = x - background_record->origin_x;
                        const auto source_y = y - background_record->origin_y;
                        if (source_x < 0 || source_x >= source.width() ||
                            source_y < 0 || source_y >= source.height()) {
                            continue;
                        }
                        const auto expected_y =
                            (source_y + scroll) % source.height();
                        const auto expected =
                            source.pixelColor(source_x, expected_y);
                        const auto actual = scene.pixelColor(x, y);
                        if (actual.red() != expected.red() ||
                            actual.green() != expected.green() ||
                            actual.blue() != expected.blue()) {
                            ++differing_pixels;
                        }
                    }
                }
                return differing_pixels;
            };

        const auto title_text_foreground_matches =
            [this](const QImage& scene, const int first_source_row,
                   const int last_source_row) {
                struct PixelMatches {
                    int foreground = 0;
                    int exact = 0;
                };
                PixelMatches matches;
                const auto* record =
                    state_.asset_catalog.catalog.find("title.text");
                const auto image = draw_asset_cache_.find("title.text");
                if (record == nullptr || image == draw_asset_cache_.end()) {
                    return matches;
                }

                const auto& source = image->second;
                for (int y = std::max(0, first_source_row);
                     y < std::min(last_source_row, source.height()); ++y) {
                    for (int x = 0; x < source.width(); ++x) {
                        const auto source_color = source.pixelColor(x, y);
                        if (source_color.red() == 0 &&
                            source_color.green() == 0 &&
                            source_color.blue() == 0) {
                            continue;
                        }
                        ++matches.foreground;
                        const auto scene_x = record->origin_x + x;
                        const auto scene_y = record->origin_y + y;
                        if (scene_x >= 0 && scene_x < scene.width() &&
                            scene_y >= 0 && scene_y < scene.height() &&
                            scene.pixelColor(scene_x, scene_y).rgb() ==
                                source_color.rgb()) {
                            ++matches.exact;
                        }
                    }
                }
                return matches;
            };
        const auto save_title_prompt_checkpoint =
            [this, &output_directory, &title_prompt_trace,
             &title_text_foreground_matches,
             &title_frame](const char* label,
                           const TitlePromptVariant expected_variant,
                           const std::uint16_t expected_frames_remaining) {
                const auto expected_visible =
                    expected_variant == TitlePromptVariant::VariantA;
                if (title_loop_.prompt.frames_remaining !=
                        expected_frames_remaining ||
                    title_prompt_variant_ != expected_variant ||
                    title_prompt_visible_ != expected_visible ||
                    !title_copyright_visible_) {
                    std::cerr << "startup qa: title prompt state mismatch at "
                              << label << " frame=" << title_frame
                              << " remaining="
                              << title_loop_.prompt.frames_remaining
                              << " visible=" << title_prompt_visible_ << '\n';
                    return false;
                }

                const auto scene = render_scene();
                const auto prompt =
                    title_text_foreground_matches(scene, 0, 7);
                const auto copyright = title_text_foreground_matches(
                    scene, 8, std::numeric_limits<int>::max());
                const auto prompt_pixels_correct = expected_visible
                    ? prompt.foreground > 0 &&
                          prompt.exact == prompt.foreground
                    : prompt.foreground > 0 && prompt.exact == 0;
                if (!prompt_pixels_correct || copyright.foreground == 0 ||
                    copyright.exact != copyright.foreground) {
                    std::cerr << "startup qa: title prompt pixels mismatch at "
                              << label << " frame=" << title_frame
                              << " expected_visible=" << expected_visible
                              << " prompt_exact=" << prompt.exact << '/'
                              << prompt.foreground << " copyright_exact="
                              << copyright.exact << '/'
                              << copyright.foreground << '\n';
                    return false;
                }

                const auto path =
                    output_directory / (std::string(label) + ".bmp");
                if (!scene.save(QString::fromStdWString(path.wstring()))) {
                    std::cerr << "startup qa: could not write "
                              << path.string() << '\n';
                    return false;
                }
                title_prompt_trace
                    << label << '\t' << title_frame << '\t'
                    << title_loop_.prompt.frames_remaining << '\t'
                    << (expected_variant == TitlePromptVariant::VariantA
                            ? 'A'
                            : 'B')
                    << '\t' << title_prompt_visible_ << '\t'
                    << prompt.foreground << '\t' << prompt.exact << '\t'
                    << copyright.foreground << '\t' << copyright.exact << '\n';
                return true;
            };
        const auto save_title_sprite_checkpoint =
            [this, &output_directory, &title_sprite_trace,
             &title_right_edge_overlay_pixels,
             &title_frame](const char* label, const bool expected_visible) {
                const auto scene = render_scene();
                const auto overlay_pixels =
                    title_right_edge_overlay_pixels(scene);
                const auto visible = title_loop_.sprite.projection_visible;
                if (visible != expected_visible || overlay_pixels < 0 ||
                    (expected_visible && overlay_pixels == 0) ||
                    (!expected_visible && overlay_pixels != 0)) {
                    std::cerr << "startup qa: title sprite lifetime mismatch at "
                              << label << " columns="
                              << title_loop_.logo.columns_revealed
                              << " x=" << title_loop_.sprite.x
                              << " visible=" << visible
                              << " right_edge_pixels=" << overlay_pixels
                              << '\n';
                    return false;
                }
                const auto path =
                    output_directory / (std::string(label) + ".bmp");
                if (!scene.save(QString::fromStdWString(path.wstring()))) {
                    std::cerr << "startup qa: could not write "
                              << path.string() << '\n';
                    return false;
                }
                title_sprite_trace
                    << label << '\t' << title_frame << '\t'
                    << title_loop_.logo.columns_revealed << '\t'
                    << title_loop_.sprite.phase << '\t'
                    << title_loop_.sprite.x << '\t' << visible << '\t'
                    << overlay_pixels << '\n';
                return true;
            };
        const auto save_title_scroll_checkpoint =
            [&](const std::string& name, const bool full_background) {
                const auto scene = render_scene();
                if (!title_background_matches(scene, full_background)) {
                    std::cerr << "startup qa: circuit-plane pixels disagree "
                                 "with the typed scroll at "
                              << name << " (offset="
                              << title_loop_.animation_timer.animation_offset
                              << ")\n";
                    return false;
                }
                const auto path = output_directory / (name + ".bmp");
                if (!scene.save(QString::fromStdWString(path.wstring()))) {
                    std::cerr << "startup qa: could not write "
                              << path.string() << '\n';
                    return false;
                }
                title_scroll_trace
                    << name << '\t' << title_frame << '\t'
                    << title_loop_.animation_timer.animation_offset << '\t'
                    << static_cast<unsigned>(
                           title_loop_.circuit_lights.phase)
                    << '\n';
                return true;
            };
        // The US ROM trace at 0x1D7A leaves FFDF90=2 / FFDF92=6 for the
        // circuit title. 0x2634 is gated by DD5A=2: runtime frames 1043..1045
        // measure (countdown, phase) (1,6), (0,6), (4,0), then the phase
        // advances once every five 60 Hz updates.
        const auto verify_title_shimmer_frame = [&] {
            int rom_countdown = 2;
            int rom_phase = 6;
            int expected_completion = 1;
            if (title_frame >= 254) {
                expected_completion = 2;
                if (title_frame < 256) {
                    rom_countdown = 255 - title_frame;
                } else {
                    const auto elapsed = title_frame - 256;
                    rom_phase = (elapsed / 5) % 7;
                    rom_countdown = 4 - (elapsed % 5);
                }
            }
            const bool matches =
                title_loop_.text.completion_state == expected_completion &&
                title_loop_.circuit_lights.countdown == rom_countdown &&
                title_loop_.circuit_lights.phase == rom_phase;
            const int paired_video_frame =
                title_frame >= 198 && (title_frame - 198) % 2 == 0
                    ? 390 + (title_frame - 198) / 2
                    : -1;
            title_shimmer_trace
                << title_frame << '\t' << paired_video_frame << '\t'
                << title_loop_.text.completion_state << '\t'
                << title_loop_.circuit_lights.countdown << '\t'
                << static_cast<unsigned>(title_loop_.circuit_lights.phase)
                << '\t' << rom_countdown << '\t' << rom_phase << '\t'
                << (matches ? "yes" : "no") << '\n';
            if (!matches) {
                std::cerr << "startup qa: ROM title shimmer mismatch at "
                          << "title frame " << title_frame
                          << " (completion="
                          << title_loop_.text.completion_state
                          << ", countdown="
                          << title_loop_.circuit_lights.countdown
                          << ", phase="
                          << static_cast<unsigned>(
                                 title_loop_.circuit_lights.phase)
                          << "; expected completion=" << expected_completion
                          << ", countdown=" << rom_countdown
                          << ", phase=" << rom_phase << ")\n";
                return false;
            }
            return true;
        };
        const auto save_title_circuit_palette_checkpoint =
            [&](const std::string& name, const int expected_palette_steps,
                const std::int16_t expected_countdown) {
                const auto scene = render_scene();
                std::size_t corner_ink_pixels = 0;
                for (int y = 0; y < scene.height(); ++y) {
                    for (int x = 0; x < 13; ++x) {
                        if (scene.pixelColor(x, y) != QColor(Qt::black)) {
                            ++corner_ink_pixels;
                        }
                    }
                }
                const bool has_circuit_ink = corner_ink_pixels > 0U;
                const bool expected_circuit_ink =
                    expected_palette_steps > 0;
                if (title_loop_.logo.columns_revealed !=
                        kTitleLogoColumnLimit ||
                    title_loop_.text.completion_state != 1U ||
                    title_loop_.text.countdown != expected_countdown ||
                    title_loop_.text.palette_steps !=
                        expected_palette_steps ||
                    has_circuit_ink != expected_circuit_ink ||
                    !title_background_matches(scene, false)) {
                    std::cerr << "startup qa: circuit reveal did not match "
                                 "logo completion and source palette step at "
                              << name << " frame=" << title_frame
                              << " logo_columns="
                              << title_loop_.logo.columns_revealed
                              << " completion="
                              << title_loop_.text.completion_state
                              << " countdown="
                              << title_loop_.text.countdown
                              << " palette_steps="
                              << static_cast<unsigned>(
                                     title_loop_.text.palette_steps)
                              << " corner_ink_pixels="
                              << corner_ink_pixels << '\n';
                    return false;
                }
                const auto path = output_directory / (name + ".bmp");
                if (!scene.save(QString::fromStdWString(path.wstring()))) {
                    std::cerr << "startup qa: could not write "
                              << path.string() << '\n';
                    return false;
                }
                title_circuit_palette_trace
                    << name << '\t' << title_frame << '\t'
                    << title_loop_.logo.columns_revealed << '\t'
                    << title_loop_.text.completion_state << '\t'
                    << title_loop_.text.countdown << '\t'
                    << static_cast<unsigned>(
                           title_loop_.text.palette_steps)
                    << '\t' << corner_ink_pixels << '\n';
                return true;
            };

        if (title_loop_.animation_timer.animation_offset != 0U ||
            !save_title_scroll_checkpoint("title-scroll-00", true)) {
            return fail("title setup did not start with a clear circuit scroll");
        }
        constexpr std::array<std::pair<int, const char*>, 3>
            kTitleScrollCheckpoints{{{1, "title-scroll-01"},
                                     {6, "title-scroll-02"},
                                     {116, "title-scroll-24"}}};
        for (const auto& checkpoint : kTitleScrollCheckpoints) {
            while (title_frame < checkpoint.first &&
                   state_.phase == StartupIntegrationPhase::title_ready) {
                if (!pump()) {
                    return fail("title scroll did not advance");
                }
                ++title_frame;
            }
            const auto expected_scroll = static_cast<std::uint16_t>(
                ((checkpoint.first - 1) / 5) + 1);
            if (title_loop_.animation_timer.animation_offset !=
                    expected_scroll ||
                !save_title_scroll_checkpoint(checkpoint.second,
                                              checkpoint.first <= 6)) {
                return fail("title background scroll cadence diverged from "
                            "the five-VBlank source timer");
            }
            record(std::string("title.") + checkpoint.second);
        }

        // 0x1A9E rebuilds the moving title-flame projection through the pass
        // that emits column 0x25, then takes its 0x0E34 reset path after the
        // reveal state reaches 0x26. Capture both sides of that boundary.
        constexpr int kFinalRevealFrame = 165;
        while (title_frame < kFinalRevealFrame &&
               state_.phase == StartupIntegrationPhase::title_ready) {
            if (!pump()) {
                return fail("title sprite reveal did not reach final column");
            }
            ++title_frame;
        }
        if (title_loop_.logo.columns_revealed != kTitleLogoColumnLimit ||
            !save_title_sprite_checkpoint("title-sprite-last-active", true)) {
            return fail("title sprite projection did not remain through the "
                        "final logo column");
        }
        record("title.sprite.last_active");
        if (!pump()) {
            return fail("title sprite retirement frame did not advance");
        }
        ++title_frame;
        if (title_frame != kFinalRevealFrame + 1 ||
            !save_title_sprite_checkpoint("title-sprite-first-hidden", false)) {
            return fail("title sprite projection remained after the reveal "
                        "branch stopped");
        }
        record("title.sprite.first_hidden");

        constexpr std::array<std::pair<int, const char*>, 2>
            kTitleCircuitPaletteCheckpoints{{
                {188, "title-circuit-logo-complete-before-palette"},
                {189, "title-circuit-first-palette-step"},
            }};
        for (const auto& checkpoint : kTitleCircuitPaletteCheckpoints) {
            while (title_frame < checkpoint.first &&
                   state_.phase == StartupIntegrationPhase::title_ready) {
                if (!pump()) {
                    return fail("title circuit reveal checkpoint did not "
                                "advance");
                }
                ++title_frame;
            }
            const auto has_palette_step = checkpoint.first == 189;
            if (title_frame != checkpoint.first ||
                !save_title_circuit_palette_checkpoint(
                    checkpoint.second, has_palette_step ? 1 : 0,
                    has_palette_step ? 64 : 65)) {
                return fail("title circuit appeared outside the source "
                            "palette transition");
            }
            record(std::string("title.") + checkpoint.second);
        }

        // Keep title screenshots tied to their real source frame. In the
        // independent section-01 capture, copyright first appears at video
        // frame 418; the ROM draws it on title frame 254. That observed event
        // anchors the 30-Hz reference samples to candidate 60-Hz title frames
        // without treating the video file's frame zero as a ROM VBlank.
        // Capture these before prompt checkpoints advance to frame 530, so a
        // later frame cannot be mislabeled as title_300.
        constexpr std::array<int, 12> kTitleReferenceCheckpoints{
            198, 210, 253, 254, 258, 260, 262, 264, 266, 268, 300, 318};
        for (const auto checkpoint : kTitleReferenceCheckpoints) {
            while (title_frame < checkpoint &&
                   state_.phase == StartupIntegrationPhase::title_ready) {
                if (!pump()) {
                    return fail("title reference checkpoint did not advance");
                }
                ++title_frame;
                if (title_frame >= 198 && title_frame <= 318 &&
                    !verify_title_shimmer_frame()) {
                    return fail("post-circuit shimmer diverged from the ROM "
                                "phase/countdown timeline");
                }
            }
            if (state_.phase != StartupIntegrationPhase::title_ready ||
                title_frame != checkpoint) {
                return fail("title reference screenshot frame was mislabeled");
            }
            if (checkpoint == 253 || checkpoint == 254) {
                const auto scene = render_scene();
                const auto copyright = title_text_foreground_matches(
                    scene, 8, std::numeric_limits<int>::max());
                const auto expected_visible = checkpoint == 254;
                if (title_copyright_visible_ != expected_visible ||
                    (expected_visible &&
                     (copyright.foreground == 0 ||
                      copyright.exact != copyright.foreground)) ||
                    (!expected_visible && copyright.exact != 0)) {
                    return fail("title copyright did not match its traced "
                                "frame-254 draw boundary");
                }
            }
            const auto label = checkpoint == 300
                ? std::string("title_300")
                : std::string("title-frame-") +
                      std::to_string(checkpoint);
            if (!save_title_scroll_checkpoint(label, false)) {
                return fail("title reference screenshot disagrees with its "
                            "typed scroll and light phase");
            }
            if (checkpoint == 300 &&
                !render_scene().save(QString::fromStdWString(
                    (output_directory / "actual.bmp").wstring()))) {
                return fail("could not write the full-screen title actual.bmp");
            }
            record("title.reference." + std::to_string(checkpoint));
        }

        while (title_frame < 421 &&
               state_.phase == StartupIntegrationPhase::title_ready) {
            if (!pump()) {
                return fail("title shimmer did not reach the copyright cycle");
            }
            ++title_frame;
            if (!verify_title_shimmer_frame()) {
                return fail("post-circuit shimmer diverged from the ROM "
                            "phase/countdown timeline");
            }
        }

        // The prompt record is selected from the low six bits of D7 after
        // the initial 0x0E10 countdown crosses 0x0C6C. Variant B is the blank
        // record for ten VBlanks; A remains visible for the rest of each
        // 64-VBlank cycle. Save full-screen samples from two complete cycles.
        struct TitlePromptCheckpoint {
            int frame;
            const char* label;
            TitlePromptVariant variant;
            std::uint16_t frames_remaining;
        };
        constexpr std::array<TitlePromptCheckpoint, 5>
            kTitlePromptCheckpoints{{
                {422, "title-prompt-visible-first",
                 TitlePromptVariant::VariantA, 3178},
                {456, "title-prompt-hidden-first",
                 TitlePromptVariant::VariantB, 3144},
                {466, "title-prompt-visible-second",
                 TitlePromptVariant::VariantA, 3134},
                {520, "title-prompt-hidden-second",
                 TitlePromptVariant::VariantB, 3080},
                {530, "title-prompt-visible-third",
                 TitlePromptVariant::VariantA, 3070},
            }};
        for (const auto& checkpoint : kTitlePromptCheckpoints) {
            while (title_frame < checkpoint.frame &&
                   state_.phase == StartupIntegrationPhase::title_ready) {
                if (!pump()) {
                    return fail("title prompt schedule did not advance");
                }
                ++title_frame;
                if (!verify_title_shimmer_frame()) {
                    return fail("title shimmer drifted while the prompt "
                                "continued to animate");
                }
            }
            if (state_.phase != StartupIntegrationPhase::title_ready ||
                title_frame != checkpoint.frame ||
                !save_title_prompt_checkpoint(
                    checkpoint.label, checkpoint.variant,
                    checkpoint.frames_remaining)) {
                return fail("title prompt visibility or cadence mismatch");
            }
        }

        while (title_frame < 618 &&
               state_.phase == StartupIntegrationPhase::title_ready) {
            if (!pump()) {
                return fail("title shimmer did not reach the frame-600 sample");
            }
            ++title_frame;
            if (!verify_title_shimmer_frame()) {
                return fail("title shimmer drifted after the prompt appeared");
            }
        }

        // The source title loop is interactive, but its complete logo/text
        // presentation is time-driven. Continue the long-hold captures after
        // the earlier frame-300 and matched-reference snapshots.
        constexpr std::array<int, 3> kTitleCheckpoints{900, 1500, 3000};
        for (const auto checkpoint : kTitleCheckpoints) {
            while (title_frame < checkpoint &&
                   state_.phase == StartupIntegrationPhase::title_ready) {
                if (!pump()) {
                    return fail("title presentation did not advance");
                }
                ++title_frame;
            }
            if (state_.phase != StartupIntegrationPhase::title_ready) {
                return fail("title presentation left title-ready early");
            }
            record("title.checkpoint." + std::to_string(checkpoint));
            if (!write_snapshot("title_" + std::to_string(checkpoint))) {
                return 3;
            }
            if (checkpoint == 900 &&
                !save_title_sprite_checkpoint(
                    "title-sprite-settled-900", false)) {
                return fail("title sprite projection reappeared in the "
                            "settled title");
            }
            if (checkpoint == 900) {
                record("title.sprite.settled_900");
            }
        }

        const auto save_title_exit_snapshot =
            [&](const std::string& label, const std::uint32_t fade_vblank) {
                const auto scene = render_scene();
                const auto path = output_directory / (label + ".bmp");
                if (scene.size() != QSize(kSceneWidth, kSceneHeight) ||
                    !scene.save(QString::fromStdWString(path.wstring()))) {
                    return false;
                }
                title_exit_trace
                    << label << '\t' << frames << '\t' << fade_vblank << '\t'
                    << static_cast<unsigned>(title_loop_.exit_palette_fade
                                                 .passes_completed)
                    << '\t'
                    << static_cast<unsigned>(title_loop_.exit_palette_fade
                                                 .vblanks_in_pass)
                    << '\t'
                    << (title_loop_.exit_palette_fade.active ? 1 : 0) << '\t'
                    << (title_loop_.exit_palette_fade.complete ? 1 : 0)
                    << '\t' << title_exit_palette_steps_ << '\t'
                    << startup_integration_phase_name(state_.phase) << '\n';
                return true;
            };
        const auto image_is_black = [](const QImage& image) {
            for (int y = 0; y < image.height(); ++y) {
                for (int x = 0; x < image.width(); ++x) {
                    if (image.pixelColor(x, y) != QColor(Qt::black)) {
                        return false;
                    }
                }
            }
            return true;
        };

        if (sampled_title_byte(Qt::Key_Space) != kTitleStartButton ||
            sampled_title_byte(Qt::Key_Return) != kTitleStartButton ||
            sampled_title_byte(Qt::Key_Enter) != kTitleStartButton ||
            sampled_title_byte(Qt::Key_A) != kStartupMenuA ||
            sampled_title_byte(Qt::Key_Z) != kStartupMenuA ||
            sampled_title_byte(Qt::Key_X) != kStartupMenuB ||
            sampled_field_button_byte(Qt::Key_A) != kStartupMenuA ||
            sampled_field_button_byte(Qt::Key_Z) != kStartupMenuA) {
            return fail("A keys did not map to Genesis A while Start stayed distinct");
        }
        pending_title_controller_word_ = static_cast<std::uint16_t>(
            static_cast<std::uint16_t>(kTitleStartButton) << 8U);
        if (!pump() || state_.phase != StartupIntegrationPhase::title_ready ||
            !title_loop_.exit_palette_fade.active ||
            title_loop_.exit_palette_fade.passes_completed != 0U ||
            title_exit_palette_steps_ != 0U ||
            title_mode_entry_service_.active ||
            title_mode_entry_service_.complete ||
            !save_title_exit_snapshot("title-exit-fade-start", 0U)) {
            return fail("Start did not begin a zero-pass title fade");
        }
        record("title.exit.start_requested");

        const auto frozen_logo_columns = title_loop_.logo.columns_revealed;
        const auto frozen_sprite_phase = title_loop_.sprite.phase;
        const auto frozen_sprite_x = title_loop_.sprite.x;
        const auto frozen_animation_offset =
            title_loop_.animation_timer.animation_offset;
        const auto frozen_circuit_phase = title_loop_.circuit_lights.phase;
        const auto frozen_prompt_frames = title_loop_.prompt.frames_remaining;
        auto previous_fade_pass = render_scene();
        constexpr auto kExitFadeVblankCount = static_cast<std::uint32_t>(
            kTitleExitPalettePasses * kTitleExitVblanksPerPalettePass);
        for (std::uint32_t vblank = 1U; vblank <= kExitFadeVblankCount;
             ++vblank) {
            if (!pump()) {
                return fail("title exit fade stopped before pass 17");
            }
            const auto expected_passes = static_cast<std::uint8_t>(
                vblank / kTitleExitVblanksPerPalettePass);
            const auto expected_vblanks_in_pass = static_cast<std::uint8_t>(
                vblank % kTitleExitVblanksPerPalettePass);
            const bool final_vblank = vblank == kExitFadeVblankCount;
            if (state_.phase != StartupIntegrationPhase::title_ready ||
                title_loop_.exit_palette_fade.passes_completed !=
                    expected_passes ||
                title_loop_.exit_palette_fade.vblanks_in_pass !=
                    expected_vblanks_in_pass ||
                title_loop_.exit_palette_fade.active == final_vblank ||
                title_loop_.exit_palette_fade.complete != final_vblank ||
                title_exit_palette_steps_ != expected_passes ||
                title_loop_.logo.columns_revealed != frozen_logo_columns ||
                title_loop_.sprite.phase != frozen_sprite_phase ||
                title_loop_.sprite.x != frozen_sprite_x ||
                title_loop_.animation_timer.animation_offset !=
                    frozen_animation_offset ||
                title_loop_.circuit_lights.phase != frozen_circuit_phase ||
                title_loop_.prompt.frames_remaining != frozen_prompt_frames) {
                return fail("title state or palette cadence advanced during "
                            "the exit fade");
            }

            const auto scene = render_scene();
            if ((vblank & 1U) != 0U) {
                if (scene != previous_fade_pass) {
                    return fail("title fade changed pixels before the second "
                                "VBlank of a palette pass");
                }
                title_exit_trace
                    << "vblank" << vblank << '\t' << frames << '\t' << vblank
                    << '\t' << static_cast<unsigned>(expected_passes) << '\t'
                    << static_cast<unsigned>(expected_vblanks_in_pass) << '\t'
                    << (title_loop_.exit_palette_fade.active ? 1 : 0) << '\t'
                    << (title_loop_.exit_palette_fade.complete ? 1 : 0)
                    << '\t' << title_exit_palette_steps_ << '\t'
                    << startup_integration_phase_name(state_.phase) << '\n';
                continue;
            }

            if (!save_title_exit_snapshot(
                    "title-exit-fade-pass-" +
                        (expected_passes < 10U ? std::string("0")
                                               : std::string()) +
                        std::to_string(expected_passes),
                    vblank)) {
                return fail("could not save a full-screen title fade phase");
            }
            if (expected_passes < 7U && scene == previous_fade_pass) {
                return fail("a source-visible palette pass did not darken "
                            "the title image");
            }
            if (image_is_black(scene) != (expected_passes >= 7U)) {
                return fail("title image did not reach and retain black at "
                            "the source palette level");
            }
            previous_fade_pass = scene;
        }
        if (!title_mode_entry_service_.active ||
            title_mode_entry_service_.transactions_started != 1U ||
            title_mode_entry_service_.vblanks_in_transaction != 0U ||
            title_mode_entry_transactions_ != 1U ||
            !save_title_exit_snapshot("title-exit-fade-complete", 34U) ||
            !image_is_black(render_scene())) {
            return fail("completed 17-pass title fade did not hold full black");
        }
        record("title.exit.palette_transition_complete");

        const auto save_title_mode_entry_snapshot =
            [&](const std::string& label, const std::uint32_t vblank) {
                const auto scene = render_scene();
                const auto path = output_directory / (label + ".bmp");
                if (scene.size() != QSize(kSceneWidth, kSceneHeight) ||
                    !scene.save(QString::fromStdWString(path.wstring()))) {
                    return false;
                }
                title_mode_entry_trace
                    << label << '\t' << frames << '\t' << vblank << '\t'
                    << static_cast<unsigned>(title_mode_entry_service_
                                                 .transactions_started)
                    << '\t'
                    << static_cast<unsigned>(title_mode_entry_service_
                                                 .vblanks_in_transaction)
                    << '\t'
                    << (title_mode_entry_service_.active ? 1 : 0) << '\t'
                    << (title_mode_entry_service_.complete ? 1 : 0) << '\t'
                    << title_mode_entry_flushes_ << '\t'
                    << title_mode_entry_audio_ticks_ << '\t'
                    << startup_integration_phase_name(state_.phase) << '\n';
                return true;
            };
        for (std::uint32_t vblank = 1U; vblank <= 18U; ++vblank) {
            if (!pump()) {
                return fail("title mode-entry service stopped before 18 VBlanks");
            }
            const auto expected_transactions = static_cast<std::uint8_t>(
                std::min<std::uint32_t>(
                    1U + vblank / kTitleModeEntryVblanksPerTransaction,
                    kTitleModeEntryAudioTransactions));
            const auto expected_vblanks_in_transaction =
                static_cast<std::uint8_t>(
                    vblank % kTitleModeEntryVblanksPerTransaction);
            const bool final_vblank = vblank == 18U;
            const auto expected_phase = final_vblank
                ? StartupIntegrationPhase::start_options_shell
                : StartupIntegrationPhase::title_ready;
            if (state_.phase != expected_phase ||
                title_mode_entry_service_.transactions_started !=
                    expected_transactions ||
                title_mode_entry_service_.vblanks_in_transaction !=
                    expected_vblanks_in_transaction ||
                title_mode_entry_service_.active == final_vblank ||
                title_mode_entry_service_.complete != final_vblank ||
                title_mode_entry_transactions_ != expected_transactions ||
                title_mode_entry_vblanks_ != vblank ||
                title_mode_entry_flushes_ != (final_vblank ? 1U : 0U) ||
                title_mode_entry_audio_ticks_ != (final_vblank ? 1U : 0U)) {
                return fail("title mode-entry command/VBlank cadence diverged "
                            "from the source transaction sequence");
            }
            const auto label = final_vblank
                ? std::string("title-mode-entry-vblank-18-start-options-shell")
                : std::string("title-mode-entry-vblank-") +
                      (vblank < 10U ? std::string("0") : std::string()) +
                      std::to_string(vblank);
            const auto scene = render_scene();
            if (!save_title_mode_entry_snapshot(label, vblank) ||
                (final_vblank
                     ? image_is_black(scene) ||
                           !startup_shell_survives(scene)
                     : !image_is_black(scene))) {
                return fail("mode-entry hold or clean Start Options redraw "
                            "failed full-screen review checks");
            }
        }

        advance_one_source_frame();
        if (state_.phase != StartupIntegrationPhase::start_options) {
            return fail("Start Options did not reveal after its shell VBlank");
        }

        const auto start_options_destination = render_scene();
        if (state_.start_options.selected != StartOptionsChoice::new_game ||
            image_is_black(start_options_destination) ||
            !startup_shell_survives(start_options_destination) ||
            !image_region_differs(start_options_destination, previous_fade_pass,
                                  0, 0, kSceneWidth, kSceneHeight) ||
            !write_snapshot("title-exit-destination-start-options")) {
            return fail("Start Options did not cleanly replace the faded title");
        }
        record("title.exit.destination_start_options");
        record("menu.start_options.new_game");
        if (!write_snapshot("02_start_options_new_game")) {
            return 3;
        }

        // Exercise the Load Game branch and its source-visible empty-slot
        // message before starting New Game. This is the path the old smoke
        // test skipped entirely.
        advance_startup_integration(
            state_, kStartupMenuDown, startup_callbacks_);
        if (state_.phase != StartupIntegrationPhase::start_options ||
            state_.start_options.selected != StartOptionsChoice::load_game) {
            return fail("Start Options did not select Load Game");
        }
        record("menu.start_options.load_game");
        if (!write_snapshot("03_start_options_load_game")) {
            return 3;
        }
        advance_startup_integration(state_, kStartupMenuA, startup_callbacks_);
        if (state_.phase != StartupIntegrationPhase::save_load) {
            return fail("Load Game did not enter Save/Load");
        }
        record("menu.save_load.slot_one");
        if (!write_snapshot("04_save_load_slot_one")) {
            return 3;
        }
        advance_startup_integration(state_, kStartupMenuA, startup_callbacks_);
        if (state_.phase != StartupIntegrationPhase::save_load ||
            state_.save_load.message != SaveLoadMessage::no_save_data) {
            return fail("empty Save/Load slot did not publish no-save message");
        }
        record("menu.save_load.no_save_message");
        if (!write_snapshot("05_save_load_no_save_message")) {
            return 3;
        }
        advance_startup_integration(state_, kStartupMenuA, startup_callbacks_);
        if (state_.phase != StartupIntegrationPhase::start_options_shell) {
            return fail("no-save message did not return to Start Options");
        }
        record("menu.start_options.return_shell_from_load");
        if (!write_snapshot("06_start_options_shell_return_from_load")) {
            return 3;
        }
        advance_one_source_frame();
        if (state_.phase != StartupIntegrationPhase::start_options) {
            return fail("Start Options shell did not reveal after Load return");
        }
        record("menu.start_options.returned_from_load");
        if (!write_snapshot("07_start_options_returned_from_load")) {
            return 3;
        }

        advance_startup_integration(state_, kStartupMenuA, startup_callbacks_);
        if (state_.phase != StartupIntegrationPhase::joshua_archetype) {
            return fail("New Game did not enter archetype selection");
        }
        record("menu.archetype.samurai");
        if (!write_snapshot("08_archetype_samurai")) {
            return 3;
        }
        advance_startup_integration(
            state_, kStartupMenuDown, startup_callbacks_);
        if (state_.joshua_archetype.selected !=
            JoshuaArchetypeChoice::decker) {
            return fail("archetype selector did not reach Decker");
        }
        record("menu.archetype.decker");
        if (!write_snapshot("09_archetype_decker")) {
            return 3;
        }
        advance_startup_integration(
            state_, kStartupMenuDown, startup_callbacks_);
        if (state_.joshua_archetype.selected !=
            JoshuaArchetypeChoice::gator_shaman) {
            return fail("archetype selector did not reach Gator Shaman");
        }
        record("menu.archetype.gator_shaman");
        if (!write_snapshot("10_archetype_gator_shaman")) {
            return 3;
        }
        advance_startup_integration(state_, kStartupMenuA, startup_callbacks_);
        qa_finish_archetype_exit_fade();
        if (state_.phase != StartupIntegrationPhase::opening_intro) {
            return fail("Gator Shaman did not start opening intro");
        }
        record("opening.initial");
        if (!write_snapshot("11_opening_initial")) {
            return 3;
        }

        constexpr std::array<std::uint32_t, 23> kOpeningCheckpoints{
            300U, 600U, 604U, 606U, 608U, 610U, 612U, 614U,
            620U, 628U, 630U, 648U, 654U, 662U, 682U, 900U,
            1200U, 1500U, 1800U, 2100U, 2400U, 2700U, 3000U};
        std::size_t next_checkpoint = 0U;
        struct CabCursorCheckpoint {
            std::uint16_t post_intro_frame;
            const char* label;
        };
        constexpr std::array<CabCursorCheckpoint, 12> kCabCursorCheckpoints{{
            {0U, "mode4_phase0"},
            {2U, "mode4_phase1"},
            {4U, "mode4_phase2"},
            {6U, "mode4_phase3"},
            {8U, "mode4_phase4"},
            {10U, "mode4_settled"},
            {75U, "mode2_phase0"},
            {77U, "mode2_phase1"},
            {79U, "mode2_phase2"},
            {81U, "mode2_phase3"},
            {83U, "mode2_phase4"},
            {85U, "mode2_settled"},
        }};
        std::size_t next_cab_cursor_checkpoint = 0U;
        auto previous_stage = opening_stage_;
        auto previous_scene = opening_scene_;
        while (state_.phase == StartupIntegrationPhase::opening_intro) {
            if (!pump()) {
                return fail("opening did not complete");
            }
            const auto opening_frame = state_.opening_intro.source_frame;
            if (next_checkpoint < kOpeningCheckpoints.size() &&
                opening_frame == kOpeningCheckpoints[next_checkpoint]) {
                const auto label = "opening.checkpoint." +
                                   std::to_string(opening_frame);
                record(label);
                if (!write_snapshot("opening_" +
                                    std::to_string(opening_frame))) {
                    return 3;
                }
                ++next_checkpoint;
            }
            if (opening_stage_ != previous_stage ||
                opening_scene_ != previous_scene) {
                const auto label =
                    "opening.transition." + std::to_string(opening_frame);
                record(label);
                const auto name =
                    "opening_transition_" + std::to_string(opening_frame) +
                    "_" + opening_intro_stage_name(opening_stage_) + "_" +
                    opening_intro_scene_name(opening_scene_);
                if (!write_snapshot(name)) {
                    return 3;
                }
                previous_stage = opening_stage_;
                previous_scene = opening_scene_;
            }
            if (state_.phase == StartupIntegrationPhase::opening_intro &&
                state_.opening_intro.scene == OpeningIntroScene::cab_map &&
                next_cab_cursor_checkpoint < kCabCursorCheckpoints.size() &&
                state_.opening_intro.post_intro_frame ==
                    kCabCursorCheckpoints[next_cab_cursor_checkpoint]
                        .post_intro_frame) {
                const auto& checkpoint =
                    kCabCursorCheckpoints[next_cab_cursor_checkpoint];
                record(std::string("opening.cab_cursor.") + checkpoint.label);
                if (!write_snapshot(std::string("cab_cursor_") +
                                    checkpoint.label)) {
                    return 3;
                }
                ++next_cab_cursor_checkpoint;
            }
        }
        if (next_cab_cursor_checkpoint != kCabCursorCheckpoints.size()) {
            return fail("cab cursor shrink/hold checkpoints were incomplete");
        }
        if (state_.phase != StartupIntegrationPhase::field_ready ||
            !field_scene_runtime_.ready()) {
            return fail("opening did not publish a ready field session");
        }
        record("field.ready");
        if (!write_snapshot("99_field_ready")) {
            return 3;
        }

        // New Game enters the map-event scope at the scene-2 spawn. Let the
        // content-authored one-shot event run through normal field frames,
        // then dismiss Stoker's initial offer before checking field menus.
        if (!field_scene_runtime_.opening_auto_walk_active_for_dump()) {
            return fail("New Game did not arm the scripted Stoker opening event");
        }
        for (std::uint32_t frame = 0U;
             frame < 256U && !field_scene_runtime_.dialogue_open(); ++frame) {
            field_scene_runtime_.advance_frame();
        }
        const auto& opening_arrival = field_scene_runtime_.dialogue_panel();
        if (!field_scene_runtime_.dialogue_open() ||
            field_scene_runtime_.opening_auto_walk_active_for_dump() ||
            opening_arrival.actor_name != "Stoker" ||
            opening_arrival.option_count != 1U ||
            !write_snapshot("opening_stoker_arrival")) {
            return fail("scripted Stoker opening did not reach its arrival dialogue");
        }
        record("field.map_event.stoker_opening_arrival");
        const auto press_field_button = [this](const std::uint8_t button) {
            settle_qa_dialogue_input(field_scene_runtime_);
            field_scene_runtime_.set_controller_port_byte(button);
            field_scene_runtime_.advance_frame();
            field_scene_runtime_.set_controller_port_byte(0U);
            field_scene_runtime_.advance_frame();
        };
        press_field_button(0x40U); // A: open the scripted first-visit menu.
        const auto& opening_offer = field_scene_runtime_.dialogue_panel();
        if (!field_scene_runtime_.dialogue_open() ||
            opening_offer.actor_name != "Stoker" ||
            opening_offer.option_count != 3U ||
            opening_offer.options[2].source_label.find("Michael's stuff") ==
                std::string_view::npos ||
            !write_snapshot("opening_stoker_package_offer")) {
            return fail("first-visit Stoker menu did not expose Michael's package choice");
        }
        record("field.script_menu.stoker_first_visit");
        press_field_button(0x10U); // B: choose the scripted leave option.
        if (!field_scene_runtime_.dialogue_open() ||
            field_scene_runtime_.dialogue_panel().option_count != 0U ||
            !write_snapshot("opening_stoker_leave_notice")) {
            return fail("Stoker leave choice did not replace the menu with its notice");
        }
        press_field_button(0x40U); // A: dismiss the notice.
        if (!finish_field_modal_return_transition(field_scene_runtime_) ||
            field_scene_runtime_.dialogue_open() ||
            field_scene_runtime_.opening_auto_walk_active_for_dump() ||
            !write_snapshot("opening_stoker_returned_to_field")) {
            return fail("Stoker dialogue did not cleanly return to the field");
        }
        record("field.map_event.stoker_opening_returned_to_field");

        // The command overview must be a re-enterable field service, not a
        // one-shot presentation. Drive the same typed controller path as the
        // Qt window and retain both open frames as QA artifacts.
        if (!field_scene_runtime_.open_command_overview_for_dump()) {
            return fail("first field command overview open failed");
        }
        record("field.command_overview.open_1");
        if (!write_snapshot("100_field_command_open_1")) {
            return 3;
        }
        field_scene_runtime_.set_controller_port_byte(0U);
        field_scene_runtime_.advance_frame();
        field_scene_runtime_.set_controller_port_byte(0x80U);
        field_scene_runtime_.advance_frame();
        if (field_scene_runtime_.command_overview_open()) {
            return fail("field command overview did not close on Start");
        }
        record("field.command_overview.returned_to_field");
        if (!write_snapshot("101_field_after_command_close")) {
            return 3;
        }
        if (!qa_finish_command_overview_field_return()) {
            return fail("field command overview return did not finish at P+112");
        }
        field_scene_runtime_.set_controller_port_byte(0U);
        field_scene_runtime_.advance_frame();
        if (!field_scene_runtime_.open_command_overview_for_dump()) {
            return fail("second field command overview open failed");
        }
        record("field.command_overview.open_2");
        if (!write_snapshot("102_field_command_open_2")) {
            return 3;
        }

        std::ofstream events(output_directory / "event-log.txt");
        for (const auto& event : state_.event_log) {
            events << event << '\n';
        }
        std::ofstream boundaries(output_directory / "presentation-boundaries.log");
        for (const auto& boundary : presentation_boundaries_) {
            boundaries << boundary << '\n';
        }
        std::cout << "startup_qa=passed output="
                  << output_directory.string() << " opening_frames="
                  << state_.opening_intro.source_frame << '\n';
        return 0;
    }

    int run_title_idle_restart_qa(
        const std::filesystem::path& output_directory) {
        host_frame_timer_.stop();
        // Frame-indexed: the Lua presentation holds are verified separately.
        opening_presentation_holds_enabled_ = false;
        std::filesystem::create_directories(output_directory);
        const auto save = [&output_directory](const std::string_view name,
                                              const QImage& image) {
            return image.save(QString::fromStdWString(
                (output_directory / std::string(name)).wstring()));
        };
        const auto is_black = [](const QImage& image) {
            for (int y = 0; y < image.height(); ++y) {
                for (int x = 0; x < image.width(); ++x) {
                    if (image.pixelColor(x, y) != QColor(0, 0, 0)) {
                        return false;
                    }
                }
            }
            return true;
        };
        std::ofstream trace(output_directory / "title-idle-restart.tsv");
        if (!trace) {
            std::cerr << "title idle restart QA: could not write trace\n";
            return 3;
        }
        trace << "label\tphase\tframe\tactivity_timer\t"
                 "title_palette_passes\tmode_entry_vblanks\t"
                 "restart_palette_passes\n";

        if (state_.phase != StartupIntegrationPhase::pre_title ||
            state_.pre_title.presentation_stage !=
                PreTitleSequenceState::PresentationStage::sega_entry) {
            std::cerr << "title idle restart QA: initial pre-title state "
                         "was not clean\n";
            return 3;
        }
        const auto fresh_boot = render_scene();
        if (!save("fresh-boot.bmp", fresh_boot)) {
            std::cerr << "title idle restart QA: fresh boot dump failed\n";
            return 3;
        }

        std::uint32_t first_boot_frames = 0U;
        while (state_.phase == StartupIntegrationPhase::pre_title &&
               first_boot_frames < 1200U) {
            advance_one_source_frame();
            ++first_boot_frames;
        }
        if (state_.phase != StartupIntegrationPhase::title_ready ||
            title_loop_.prompt.frames_remaining !=
                TitlePromptSchedule::kInitialFrames ||
            title_loop_.controller_events.activity_timer != 0) {
            std::cerr << "title idle restart QA: first title did not start "
                         "with a clean idle timer\n";
            return 3;
        }
        const auto first_title = render_scene();
        if (!save("first-title.bmp", first_title)) {
            std::cerr << "title idle restart QA: first title dump failed\n";
            return 3;
        }
        trace << "first_title\t"
              << startup_integration_phase_name(state_.phase) << '\t'
              << first_boot_frames << '\t'
              << title_loop_.controller_events.activity_timer << '\t'
              << static_cast<unsigned>(
                     title_loop_.exit_palette_fade.passes_completed)
              << '\t' << title_mode_entry_vblanks_ << '\t'
              << static_cast<unsigned>(
                     title_idle_restart_fade_.passes_completed)
              << '\n';

        // ROM uVar1 begins at 0xE10 and exits after the final zero-count
        // iteration, so 3,601 title updates elapse before the caller path.
        constexpr auto kNoInputTitleUpdates =
            TitlePromptSchedule::kInitialFrames + 1U;
        for (std::uint32_t frame = 0U; frame < kNoInputTitleUpdates - 1U;
             ++frame) {
            advance_one_source_frame();
        }
        if (state_.phase != StartupIntegrationPhase::title_ready ||
            title_loop_.prompt.finished ||
            title_loop_.controller_events.activity_timer != 0) {
            std::cerr << "title idle restart QA: title ended before its "
                         "source countdown\n";
            return 3;
        }
        if (!save("title-before-timeout.bmp", render_scene())) {
            std::cerr << "title idle restart QA: pre-timeout dump failed\n";
            return 3;
        }
        advance_one_source_frame();
        if (state_.phase != StartupIntegrationPhase::title_ready ||
            !title_loop_.prompt.finished ||
            !title_loop_.exit_palette_fade.active ||
            title_loop_.controller_events.activity_timer != 0) {
            std::cerr << "title idle restart QA: no-input timeout did not "
                         "start the source fade\n";
            return 3;
        }
        if (!save("title-timeout-edge.bmp", render_scene())) {
            std::cerr << "title idle restart QA: timeout edge dump failed\n";
            return 3;
        }

        std::uint32_t title_fade_frames = 0U;
        while (!title_mode_entry_service_.active &&
               state_.phase == StartupIntegrationPhase::title_ready &&
               title_fade_frames < 40U) {
            advance_one_source_frame();
            ++title_fade_frames;
        }
        if (!title_mode_entry_service_.active || title_fade_frames != 34U) {
            std::cerr << "title idle restart QA: initial fade was not 34 "
                         "VBlanks\n";
            return 3;
        }
        const auto black = render_scene();
        if (!save("title-black-service-start.bmp", black)) {
            std::cerr << "title idle restart QA: black hold dump failed\n";
            return 3;
        }
        if (!is_black(black)) {
            std::cerr << "title idle restart QA: source fade did not leave "
                         "a full-screen black hold\n";
            return 3;
        }

        const auto mode_entry_vblanks_before = title_mode_entry_vblanks_;
        for (std::uint8_t frame = 0U; frame < 18U; ++frame) {
            advance_one_source_frame();
        }
        if (state_.phase != StartupIntegrationPhase::title_ready ||
            title_mode_entry_vblanks_ - mode_entry_vblanks_before != 18U ||
            !title_idle_restart_fade_.active ||
            !title_mode_entry_service_.complete) {
            std::cerr << "title idle restart QA: idle caller did not begin "
                         "its restart transition after 18 VBlanks\n";
            return 3;
        }
        if (!save("title-black-after-audio-service.bmp", render_scene())) {
            std::cerr << "title idle restart QA: post-service dump failed\n";
            return 3;
        }

        const auto restart_vblanks_before = title_vblanks_;
        const auto restart_palette_steps_before = title_exit_palette_steps_;
        for (std::uint8_t frame = 1U; frame <= 34U; ++frame) {
            advance_one_source_frame();
            if (frame < 34U &&
                state_.phase != StartupIntegrationPhase::title_ready) {
                std::cerr << "title idle restart QA: boot restarted before "
                             "the second 17-pass transition completed\n";
                return 3;
            }
        }
        if (state_.phase != StartupIntegrationPhase::pre_title ||
            state_.pre_title.presentation_stage !=
                PreTitleSequenceState::PresentationStage::sega_entry ||
            title_vblanks_ - restart_vblanks_before != 34U ||
            title_exit_palette_steps_ - restart_palette_steps_before != 17U ||
            !state_.asset_catalog.complete()) {
            std::cerr << "title idle restart QA: second fade did not restart "
                         "the source pre-title state\n";
            return 3;
        }
        const auto restarted_boot = render_scene();
        if (restarted_boot.convertToFormat(QImage::Format_RGB32) !=
                fresh_boot.convertToFormat(QImage::Format_RGB32) ||
            !save("actual.bmp", restarted_boot)) {
            std::cerr << "title idle restart QA: replay boot retained stale "
                         "pixels or could not write actual.bmp\n";
            return 3;
        }
        trace << "boot_restarted\t"
              << startup_integration_phase_name(state_.phase) << '\t'
              << (kNoInputTitleUpdates + title_fade_frames + 18U + 34U)
              << '\t' << title_loop_.controller_events.activity_timer << '\t'
              << static_cast<unsigned>(
                     title_loop_.exit_palette_fade.passes_completed)
              << '\t' << title_mode_entry_vblanks_ - mode_entry_vblanks_before
              << '\t'
              << static_cast<unsigned>(
                     title_idle_restart_fade_.passes_completed)
              << '\n';

        bool replayed_shock_captured = false;
        std::uint32_t replay_boot_frames = 0U;
        while (state_.phase == StartupIntegrationPhase::pre_title &&
               replay_boot_frames < 1200U) {
            advance_one_source_frame();
            ++replay_boot_frames;
            if (!replayed_shock_captured &&
                state_.pre_title.presentation_stage ==
                    PreTitleSequenceState::PresentationStage::sega_shock) {
                if (!save("replayed-sega-shock.bmp", render_scene())) {
                    std::cerr << "title idle restart QA: replayed shock "
                                 "dump failed\n";
                    return 3;
                }
                replayed_shock_captured = true;
            }
        }
        const auto replayed_shock_sound = std::any_of(
            pre_title_audio_requests_.begin(), pre_title_audio_requests_.end(),
            [](const PreTitleAudioRequest& request) {
                return request.command == 0x5CU;
            });
        if (state_.phase != StartupIntegrationPhase::title_ready ||
            !replayed_shock_captured || !replayed_shock_sound ||
            title_loop_.prompt.frames_remaining !=
                TitlePromptSchedule::kInitialFrames ||
            title_loop_.logo.columns_revealed != 0U) {
            std::cerr << "title idle restart QA: replay did not reach a clean "
                         "title with its source shock request\n";
            return 3;
        }
        const auto restarted_title = render_scene();
        if (restarted_title.convertToFormat(QImage::Format_RGB32) !=
                first_title.convertToFormat(QImage::Format_RGB32) ||
            !save("restarted-title.bmp", restarted_title)) {
            std::cerr << "title idle restart QA: replayed title differs from "
                         "the first title or could not be dumped\n";
            return 3;
        }
        for (std::uint8_t frame = 0U; frame < 90U; ++frame) {
            advance_one_source_frame();
        }
        const auto restarted_title_delay = render_scene();
        if (!is_black(restarted_title_delay) ||
            !save("replayed-title-black-frame-90.bmp",
                  restarted_title_delay)) {
            std::cerr << "title idle restart QA: replayed logo delay did "
                         "not preserve its full-screen black phase\n";
            return 3;
        }
        advance_one_source_frame();
        const auto restarted_first_logo_column = render_scene();
        if (is_black(restarted_first_logo_column) ||
            !save("replayed-title-first-logo-column.bmp",
                  restarted_first_logo_column)) {
            std::cerr << "title idle restart QA: logo did not emerge after "
                         "the source black delay\n";
            return 3;
        }
        trace << "restarted_title\t"
              << startup_integration_phase_name(state_.phase) << '\t'
              << replay_boot_frames << '\t'
              << title_loop_.controller_events.activity_timer << '\t'
              << static_cast<unsigned>(
                     title_loop_.exit_palette_fade.passes_completed)
              << '\t' << title_mode_entry_vblanks_ << '\t'
              << static_cast<unsigned>(
                     title_idle_restart_fade_.passes_completed)
              << '\n';

        std::cout << "title_idle_restart_qa=passed output="
                  << output_directory.string() << " initial_boot_frames="
                  << first_boot_frames << " replay_boot_frames="
                  << replay_boot_frames << " title_fade_frames="
                  << title_fade_frames << " idle_restart_fade_vblanks=34\n";
        return 0;
    }
