#include "field_dialogue_runtime.hpp"
#include "field_inventory_source.hpp"

#include "shadowrun_ghidra/core/asset_catalog_conversion.hpp"
#include "shadowrun_ghidra/field/vid_phone_service_conversion.hpp"

#include <QImage>
#include <QPainter>

#include <array>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace {

using namespace shadowrun::ghidra_conversion;
using namespace shadowrun::ghidra_conversion::qt_runtime;

constexpr std::array<std::string_view, 13> kContactIds{{
    "capt_quinton_jaymes", "alesandro_hobbs", "sharkey", "kipp_david",
    "wilma_temmenhoff", "macklemann", "gregory_wilns",
    "mr_faradouchi", "agira_tetsumi", "henry_j_culver", "max",
    "chillicut", "professor_jefferson",
}};

bool expect(const bool condition, const std::string_view message) {
    if (!condition) {
        std::cerr << message << '\n';
    }
    return condition;
}

bool save_panel(FieldDialogueRuntime& runtime,
                const std::filesystem::path& root,
                const std::string_view name) {
    const auto directory = root / name;
    std::filesystem::create_directories(directory);
    QImage image(320, 224, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::black);
    QPainter painter(&image);
    runtime.paint(painter);
    painter.end();
    return image.save(QString::fromStdWString(
                          (directory / "actual.bmp").wstring()),
                      "BMP");
}

QImage render_panel(FieldDialogueRuntime& runtime) {
    QImage image(320, 224, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::black);
    QPainter painter(&image);
    runtime.paint(painter);
    painter.end();
    return image;
}

bool contact_cursor_is_visible(FieldDialogueRuntime& runtime) {
    QImage image(320, 224, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::black);
    QPainter painter(&image);
    runtime.paint(painter);
    painter.end();

    for (int y = 16; y < 24; ++y) {
        for (int x = 80; x < 88; ++x) {
            const auto pixel = image.pixelColor(x, y);
            if (pixel.green() > 180 && pixel.red() < 80 &&
                pixel.blue() < 100) {
                return true;
            }
        }
    }
    return false;
}

bool advance(FieldDialogueRuntime& runtime, const std::uint16_t input,
             const std::string_view expected_message) {
    const auto result = runtime.advance_controller_events(input);
    if (result != FieldDialogueAdvanceResult::prompt_advanced) {
        std::cerr << expected_message << " (result="
                  << static_cast<unsigned>(result)
                  << ", options=" << runtime.panel().option_count
                  << ", selected=" << runtime.panel().selected_option << ")\n";
        return false;
    }
    return true;
}

bool select_phone_option(FieldDialogueRuntime& runtime) {
    for (std::size_t attempt = 0U; attempt < 4U; ++attempt) {
        if (runtime.panel().selected_option == 1U) {
            return true;
        }
        if (runtime.advance_controller_events(0x0200U) !=
            FieldDialogueAdvanceResult::prompt_advanced) {
            return false;
        }
    }
    return runtime.panel().selected_option == 1U;
}

bool panel_contains_text(FieldDialogueRuntime& runtime,
                         const std::string_view text) {
    const auto& panel = runtime.panel();
    for (std::size_t index = 0U; index < panel.text_segment_count; ++index) {
        if (panel.text_segments[index].find(text) != std::string_view::npos) {
            return true;
        }
    }
    return false;
}

void report_failure(FieldDialogueRuntime& runtime,
                    const std::string_view source_boundary = {}) {
    report_failure(runtime, source_boundary);
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: shadowrun_vid_phone_visual_test output-directory\n";
        return 64;
    }
    const std::filesystem::path output_root(argv[1]);
    std::filesystem::remove_all(output_root);
    std::filesystem::create_directories(output_root);

    const auto assets = load_conversion_asset_catalog(
        std::filesystem::path(SHADOWRUN_GHIDRA_ASSET_ROOT));
    if (!expect(assets.complete(), "Vid-Phone asset catalog is incomplete")) {
        for (const auto& error : assets.errors) {
            std::cerr << error << '\n';
        }
        return 1;
    }
    const auto* frag_item =
        find_us_item_definition(UsItemCode::frag_grenade);
    const auto* hk227_item =
        find_us_item_definition(UsItemCode::hk227_s_smg);
    const auto hk227_offer = vid_phone_supply_offer(
        VidPhoneServiceAction::purchase_hk227_s);
    if (!expect(frag_item != nullptr && hk227_item != nullptr &&
                    hk227_offer.has_value(),
                "Quinton service items did not resolve from the US catalog")) {
        return 1;
    }

    std::string source_boundary;
    std::optional<std::uint32_t> phone_funds = 3200U;
    std::optional<std::uint32_t> phone_contacts_flags = 0U;
    std::optional<std::uint8_t> phone_feature_flags = 0U;
    std::int8_t phone_archetype_status = 0;
    std::optional<std::uint16_t> phone_pending_destination;
    std::optional<CyberdeckRecord> phone_deck;
    std::array<std::uint8_t, 8> phone_item_codes{};
    std::array<std::uint8_t, 8> phone_item_phases{};
    scripting::GameScriptRuntime scripts;
    if (!expect(scripts.load_package(
                    SHADOWRUN_GAMEPLAY_SCRIPT_ROOT,
                    std::filesystem::path(SHADOWRUN_GHIDRA_ASSET_ROOT) /
                        "dialogue" / "script-text.json"),
                "Vid-Phone Lua package did not load")) {
        std::cerr << scripts.failure() << '\n';
        return 2;
    }
    FieldDialogueRuntime runtime(
        [&source_boundary](const std::string_view reason) {
            source_boundary.assign(reason);
        });
    runtime.set_native_script_service_callback(
        [&phone_funds, &phone_contacts_flags, &phone_item_codes,
         &phone_item_phases, &phone_pending_destination, &phone_deck,
         &phone_feature_flags, &phone_archetype_status, &scripts](
            const std::string_view service_id)
            -> std::optional<std::string> {
            if (service_id.rfind("dialogue_exit.", 0U) == 0U) {
                return "applied";
            }
            const auto deck_action = vid_phone_deck_action_for_id(service_id);
            if (deck_action.has_value()) {
                const auto result = apply_vid_phone_deck_service(
                    *deck_action, phone_funds, phone_deck);
                const auto script_result = vid_phone_deck_script_result(result);
                return script_result.has_value()
                           ? std::optional<std::string>{
                                 std::string(*script_result)}
                           : std::nullopt;
            }
            const auto passage_request =
                parse_vid_phone_passage_request(service_id);
            if (passage_request.has_value()) {
                const auto result = apply_vid_phone_passage_fare(
                    passage_request->price, phone_funds);
                if (result == VidPhonePassageResult::passage_requested) {
                    phone_pending_destination =
                        passage_request->destination_scene;
                }
                const auto script_result =
                    vid_phone_passage_script_result(result);
                return script_result.has_value()
                           ? std::optional<std::string>{
                                 std::string(*script_result)}
                           : std::nullopt;
            }
            const auto action = vid_phone_service_action_for_id(service_id);
            if (!action.has_value()) {
                return std::nullopt;
            }
            auto result = apply_vid_phone_service(
                *action, phone_funds, phone_item_codes, phone_item_phases,
                phone_contacts_flags, &phone_feature_flags,
                phone_archetype_status);
            if (result == VidPhoneServiceResult::inventory_api_required) {
                const auto offer = vid_phone_supply_offer(*action);
                if (offer.has_value()) {
                    RunnerRecordFields runner;
                    runner.inventory_item_codes = phone_item_codes;
                    const auto purchase = request_inventory_source_purchase(
                        scripts, runner, phone_funds,
                        static_cast<std::uint8_t>(offer->item_code),
                        offer->item_phase, offer->price);
                    if (!purchase.has_value() || purchase->empty()) {
                        result = VidPhoneServiceResult::unavailable;
                    } else if (purchase->at(0U) == 1U &&
                               purchase->size() == 4U &&
                               purchase->at(2U) >= 0 &&
                               purchase->at(2U) < 8) {
                        const auto slot = static_cast<std::size_t>(
                            purchase->at(2U));
                        phone_item_codes[slot] =
                            static_cast<std::uint8_t>(offer->item_code);
                        phone_item_phases[slot] = offer->item_phase;
                        phone_funds = static_cast<std::uint32_t>(
                            purchase->at(1U));
                        result = VidPhoneServiceResult::purchased;
                    } else if (purchase->at(0U) == 2U) {
                        result = VidPhoneServiceResult::insufficient_funds;
                    } else if (purchase->at(0U) == 3U) {
                        result = VidPhoneServiceResult::inventory_full;
                    } else {
                        result = VidPhoneServiceResult::unavailable;
                    }
                } else {
                    result = VidPhoneServiceResult::unavailable;
                }
            }
            const auto script_result = vid_phone_service_script_result(result);
            return script_result.has_value()
                       ? std::optional<std::string>{
                             std::string(*script_result)}
                       : std::nullopt;
        });
    for (const auto contact_id : kContactIds) {
        const auto profile = scripts.speaker_profile(
            "vid_phone_" + std::string(contact_id));
        if (!expect(profile.has_value(),
                    "Vid-Phone contact has no speaker profile") ||
            !expect(assets.catalog.find(profile->portrait_alias) != nullptr,
                    "Vid-Phone contact portrait is missing from the asset catalog")) {
            return 11;
        }
    }
    runtime.set_script_runtime(&scripts);
    if (!expect(runtime.load_assets(assets.catalog),
                "Vid-Phone panel assets did not load")) {
        report_failure(runtime);
        return 3;
    }

    scripts.set_location_context(
        "field_map", "scene_2", "field.main_menu", "");
    scripts.set_story_state({{"vid_phone_contacts_resolved", true}});
    if (!expect(runtime.open_gameplay_task(
                    scripting::ScriptDialogueSource::field_menu,
                    "field_activities", "ordinary_field_terminal"),
                "ordinary field terminal did not open") ||
        !expect(runtime.panel().option_count == 4U,
                "ordinary field terminal does not show its four choices") ||
        !expect(save_panel(runtime, output_root, "01-field-menu"),
                "could not save ordinary terminal screen")) {
        report_failure(runtime);
        return 4;
    }

    if (!advance(runtime, 0x0200U,
                 "Down did not select the Vid-Phone row") ||
        !expect(runtime.panel().selected_option == 1U,
                "Vid-Phone row selection is not visible") ||
        !expect(save_panel(runtime, output_root,
                           "02-field-menu-vid-phone-selected"),
                "could not save selected terminal row") ||
        !advance(runtime, 0x4000U,
                 "A did not open the Vid-Phone choice") ||
        !expect(runtime.panel().text_segment_count != 0U,
                "empty phonebook did not display its source text") ||
        !expect(save_panel(runtime, output_root, "03-no-contacts"),
                "could not save empty contact list screen") ||
        !advance(runtime, 0x4000U,
                 "A did not return from the no-contact message")) {
        report_failure(runtime);
        return 5;
    }

    scripting::StoryFacts contact_state{
        {"vid_phone_contacts_resolved", true},
    };
    for (unsigned index = 0U; index < 13U; ++index) {
        contact_state.emplace("vid_phone_contact_" + std::to_string(index),
                              true);
        contact_state.emplace("vid_phone_called_" + std::to_string(index),
                              false);
    }
    scripts.set_story_state(std::move(contact_state));
    if (!advance(runtime, 0x0200U,
                 "Down did not return selection to Vid-Phone") ||
        !advance(runtime, 0x4000U,
                 "A did not open contact list page one") ||
        !expect(runtime.panel().compact_cursor_list,
                "contact list did not use its compact cursor layout") ||
        !expect(contact_cursor_is_visible(runtime),
                "selected contact cursor is hidden behind the panel border") ||
        !expect(runtime.panel().option_count == 8U,
                "contact page one does not show seven contacts and Next") ||
        !expect(save_panel(runtime, output_root, "04-contact-page-1"),
                "could not save contact page one")) {
        report_failure(runtime);
        return 6;
    }
    if (!expect(runtime.advance_controller_events(0x2000U) ==
                    FieldDialogueAdvanceResult::waiting_for_controller,
                "C incorrectly changed the contact list page") ||
        !expect(runtime.panel().option_count == 8U,
                "ignored C input changed the contact list choices")) {
        report_failure(runtime);
        return 6;
    }
    for (unsigned row = 0U; row < 7U; ++row) {
        if (!advance(runtime, 0x0200U,
                     "Down did not select the Next Screen row")) {
        report_failure(runtime);
            return 6;
        }
    }
    if (!advance(runtime, 0x1000U,
                 "B did not activate the Next Screen row") ||
        !expect(runtime.panel().option_count == 7U,
                "contact page two does not show six contacts and Prior") ||
        !expect(runtime.panel().selected_option == 0U,
                "contact page two cursor did not reset to its first row") ||
        !expect(contact_cursor_is_visible(runtime),
                "page two selected contact cursor is not visible") ||
        !expect(save_panel(runtime, output_root, "05-contact-page-2"),
                "could not save contact page two")) {
        report_failure(runtime);
        return 6;
    }

    if (!advance(runtime, 0x0200U, "Down did not select Agira") ||
        !advance(runtime, 0x0200U, "Down did not select Henry") ||
        !advance(runtime, 0x4000U, "A did not open Henry's first call") ||
        !expect(runtime.panel().portrait_alias ==
                    "dialogue.portraits.vid.phone.henry.j.culver",
                "Henry call did not select his source portrait") ||
        !expect(runtime.panel().option_count == 2U,
                "Henry call did not show Services and Goodbye") ||
        !expect(save_panel(runtime, output_root, "06-henry-first-call"),
                "could not save Henry call screen")) {
        report_failure(runtime);
        return 7;
    }
    const auto henry_call_screen = render_panel(runtime);
    const auto henry_portrait_sample = henry_call_screen.pixelColor(40, 56);
    if (!expect(henry_portrait_sample.red() > 80 &&
                    henry_portrait_sample.green() < 60 &&
                    henry_portrait_sample.blue() < 40,
                "Henry's recovered portrait pixels are absent from the call screen")) {
        return 7;
    }

    if (!advance(runtime, 0x4000U,
                 "A did not open Henry's Services menu") ||
        !expect(runtime.panel().option_count == 3U &&
                    runtime.panel().actor_name == "Henry J. Culver",
                "Henry Services did not show the three ROM options") ||
        !expect(save_panel(runtime, output_root, "07-henry-services"),
                "could not save Henry's Services menu") ||
        !advance(runtime, 0x4000U,
                 "A did not open Henry's criminal-record offer") ||
        !expect(runtime.panel().option_count == 2U &&
                    panel_contains_text(runtime, "2,500"),
                "Henry's record offer did not show its source price") ||
        !expect(save_panel(runtime, output_root, "08-henry-record-offer"),
                "could not save Henry's record offer") ||
        !advance(runtime, 0x1000U,
                 "B did not decline to Henry's call options") ||
        !expect(runtime.panel().option_count == 2U &&
                    panel_contains_text(runtime, "How may I help you?"),
                "declining Henry's service did not return to call options") ||
        !expect(save_panel(runtime, output_root, "09-henry-service-return"),
                "could not save Henry's return options") ||
        !advance(runtime, 0x1000U,
                 "B did not open Henry's Goodbye page") ||
        !expect(runtime.panel().actor_name == "Henry J. Culver",
                "Henry's Goodbye page lost its speaker profile") ||
        !expect(save_panel(runtime, output_root, "10-henry-goodbye"),
                "could not save Henry's Goodbye page") ||
        !advance(runtime, 0x4000U,
                 "A did not close Henry's Goodbye page") ||
        !expect(runtime.panel().option_count == 4U,
                "ending the call did not restore the four field choices") ||
        !expect(save_panel(runtime, output_root, "11-return-to-field-menu"),
                "could not save the field terminal after the call")) {
        report_failure(runtime, source_boundary);
        return 8;
    }

    if (!select_phone_option(runtime)) {
        std::cerr << "could not select Vid-Phone from the field terminal\n";
        return 9;
    }
    if (!advance(runtime, 0x4000U,
                 "A did not reopen the phone contact list") ||
        !advance(runtime, 0x4000U,
                 "A did not open Captain Quinton's call") ||
        !expect(runtime.panel().actor_name == "Capt Quinton Jaymes" &&
                    runtime.panel().option_count == 2U,
                "Captain Quinton call screen has the wrong speaker or choices") ||
        !save_panel(runtime, output_root, "08-quinton-first-call")) {
        report_failure(runtime);
        return 9;
    }
    if (!advance(runtime, 0x4000U,
                 "A did not open Captain Quinton's Services menu") ||
        !expect(runtime.panel().option_count == 3U &&
                    runtime.panel().actor_name == "Capt Quinton Jaymes" &&
                    runtime.panel().portrait_alias ==
                        "dialogue.portraits.vid.phone.capt.quinton.jaymes",
                "Quinton Services menu did not redraw with his profile") ||
        !save_panel(runtime, output_root, "09-quinton-services")) {
        report_failure(runtime, source_boundary);
        return 10;
    }

    if (!advance(runtime, 0x4000U,
                 "A did not open Quinton's Hollywood information") ||
        !expect(runtime.panel().text_segment_count > 0U &&
                    runtime.panel().option_count == 1U,
                "Hollywood introduction did not replace the Services panel") ||
        !save_panel(runtime, output_root, "10-quinton-hollywood-intro") ||
        !advance(runtime, 0x4000U,
                 "A did not open Quinton's Hollywood topics") ||
        !expect(runtime.panel().option_count == 3U,
                "Hollywood topic menu did not show its three source choices") ||
        !save_panel(runtime, output_root, "11-quinton-hollywood-topics") ||
        !advance(runtime, 0x4000U,
                 "A did not open Quinton's Weller information") ||
        !expect(runtime.panel().text_segment_count > 0U &&
                    runtime.panel().option_count == 1U,
                "Weller introduction did not replace the topic menu") ||
        !save_panel(runtime, output_root, "12-quinton-weller-intro") ||
        !advance(runtime, 0x4000U,
                 "A did not open Quinton's Weller advice") ||
        !expect(runtime.panel().text_segment_count > 0U &&
                    runtime.panel().option_count == 2U,
                "Weller advice did not show Services and Goodbye") ||
        !save_panel(runtime, output_root, "13-quinton-weller-advice") ||
        !advance(runtime, 0x4000U,
                 "A did not return to Quinton's Services menu")) {
        report_failure(runtime);
        return 11;
    }

    if (!advance(runtime, 0x1000U,
                 "B did not open Quinton's firepower information") ||
        !expect(runtime.panel().text_segment_count > 0U &&
                    runtime.panel().option_count == 1U,
                "firepower introduction did not replace the Services panel") ||
        !save_panel(runtime, output_root, "14-quinton-firepower-intro") ||
        !advance(runtime, 0x4000U,
                 "A did not advance to the firepower choices") ||
        !expect(runtime.panel().text_segment_count > 0U &&
                    runtime.panel().option_count == 3U,
                "firepower choices did not replace the introduction panel") ||
        !save_panel(runtime, output_root, "15-quinton-firepower-choices") ||
        !advance(runtime, 0x4000U,
                 "A did not purchase the Frag Grenades") ||
        !expect(runtime.panel().option_count == 2U &&
                    runtime.panel().text_segments[0].find("pick a target") !=
                        std::string_view::npos &&
                    phone_funds == 2800U && phone_item_codes[0] ==
                        frag_item->item_code &&
                    phone_item_phases[0] == 6U,
                "grenade purchase did not update state and show its success panel") ||
        !save_panel(runtime, output_root, "16-quinton-purchase-result")) {
        report_failure(runtime, source_boundary);
        return 11;
    }

    if (!advance(runtime, 0x4000U,
                 "A did not return to Quinton's Services after purchase") ||
        !advance(runtime, 0x2000U,
                 "C did not open Quinton's contacts offer") ||
        !expect(runtime.panel().option_count == 2U &&
                    runtime.panel().text_segments[0].find("Rigger") !=
                        std::string_view::npos,
                "rigger offer did not replace the Services menu") ||
        !save_panel(runtime, output_root, "17-quinton-rigger-offer") ||
        !advance(runtime, 0x4000U,
                 "A did not buy Quinton's rigger contact") ||
        !expect(runtime.panel().option_count == 2U &&
                    runtime.panel().text_segments[0].find("Sharkey") !=
                        std::string_view::npos &&
                    phone_funds == 0U && phone_contacts_flags == 4U,
                "rigger purchase did not add Sharkey or show the result panel") ||
        !save_panel(runtime, output_root, "18-quinton-sharkey-result") ||
        !advance(runtime, 0x1000U,
                 "B did not leave the Quinton call") ||
        !expect(runtime.panel().option_count == 4U &&
                    runtime.panel().portrait_alias.empty() &&
                    runtime.panel().actor_name.empty(),
                "the field menu retained Quinton's call portrait or buttons") ||
        !save_panel(runtime, output_root, "19-return-to-field-menu")) {
        report_failure(runtime, source_boundary);
        return 12;
    }

    if (!select_phone_option(runtime) ||
        !advance(runtime, 0x4000U,
                 "A did not reopen the phone for low-funds QA") ||
        !advance(runtime, 0x4000U,
                 "A did not select Quinton for low-funds QA") ||
        !advance(runtime, 0x4000U,
                 "A did not reopen Quinton's services") ||
        !advance(runtime, 0x1000U,
                 "B did not open firepower for low-funds QA") ||
        !advance(runtime, 0x4000U,
                 "A did not open firepower choices for low-funds QA") ||
        !advance(runtime, 0x1000U,
                 "B did not request the HK227-S") ||
        !expect(runtime.panel().option_count == 0U &&
                    runtime.panel().text_segments[0].find("can't pay") !=
                        std::string_view::npos &&
                    phone_funds == 0U,
                "low funds did not show the source denial without a charge") ||
        !save_panel(runtime, output_root, "20-quinton-insufficient-funds") ||
        !advance(runtime, 0x4000U,
                 "A did not dismiss the low-funds response")) {
        report_failure(runtime, source_boundary);
        return 14;
    }

    phone_item_codes.fill(1U);
    phone_item_phases.fill(1U);
    if (!select_phone_option(runtime) ||
        !advance(runtime, 0x4000U,
                 "A did not reopen the phone for full-inventory QA") ||
        !advance(runtime, 0x4000U,
                 "A did not select Quinton for full-inventory QA") ||
        !advance(runtime, 0x4000U,
                 "A did not reopen Quinton's services for full-inventory QA") ||
        !advance(runtime, 0x1000U,
                 "B did not open firepower for full-inventory QA") ||
        !advance(runtime, 0x4000U,
                 "A did not open firepower choices for full-inventory QA") ||
        !advance(runtime, 0x4000U,
                 "A did not request Frag Grenades with a full inventory") ||
        !expect(runtime.panel().option_count == 0U &&
                    runtime.panel().text_segments[0].find("outta' stock") !=
                        std::string_view::npos &&
                    phone_funds == 0U,
                "full inventory did not show the source stock denial cleanly") ||
        !save_panel(runtime, output_root, "21-quinton-out-of-stock") ||
        !advance(runtime, 0x4000U,
                 "A did not dismiss the out-of-stock response") ||
        !expect(runtime.panel().option_count == 4U &&
                    runtime.panel().portrait_alias.empty() &&
                    runtime.panel().actor_name.empty(),
                "return after failed purchase retained dialogue graphics") ||
        !save_panel(runtime, output_root, "22-return-after-failed-purchase")) {
        report_failure(runtime, source_boundary);
        return 15;
    }

    phone_funds = 1000U;
    phone_item_codes = {};
    phone_item_phases = {};
    if (!select_phone_option(runtime) ||
        !advance(runtime, 0x4000U,
                 "A did not reopen the phone for the HK227-S purchase") ||
        !advance(runtime, 0x4000U,
                 "A did not select Quinton for the HK227-S purchase") ||
        !advance(runtime, 0x4000U,
                 "A did not reopen Quinton's services for the HK227-S purchase") ||
        !advance(runtime, 0x1000U,
                 "B did not select Quinton's firepower service") ||
        !advance(runtime, 0x4000U,
                 "A did not open Quinton's firepower offers") ||
        !advance(runtime, 0x1000U,
                 "B did not select the HK227-S offer") ||
        !expect(runtime.panel().option_count == 2U &&
                    runtime.panel().text_segments[0].find("pick a target") !=
                        std::string_view::npos &&
                    phone_funds == 0U &&
                    phone_item_codes[0] == hk227_item->item_code &&
                    phone_item_phases[0] == hk227_offer->item_phase,
                "HK227-S transaction did not write the catalog item and "
                "source accessory phase" ) ||
        !save_panel(runtime, output_root, "23-quinton-hk227-purchase-result") ||
        !advance(runtime, 0x1000U,
                 "B did not select Goodbye after the HK227-S purchase") ||
        !expect(runtime.panel().option_count == 4U &&
                    runtime.panel().portrait_alias.empty() &&
                    runtime.panel().actor_name.empty(),
                "the field menu retained Quinton UI after the HK227-S purchase") ||
        !save_panel(runtime, output_root, "24-hk227-return-to-field-menu")) {
        report_failure(runtime, source_boundary);
        return 16;
    }

    phone_funds = 50000U;
    phone_item_codes = {};
    phone_item_phases = {};
    if (!select_phone_option(runtime) ||
        !advance(runtime, 0x4000U,
                 "A did not reopen the phone for Alesandro QA") ||
        !advance(runtime, 0x0200U,
                 "Down did not select Alesandro") ||
        !advance(runtime, 0x4000U,
                 "A did not open Alesandro's call") ||
        !expect(runtime.panel().actor_name == "Alesandro Hobbs" &&
                    runtime.panel().portrait_alias ==
                        "dialogue.portraits.vid.phone.alesandro.hobbs" &&
                    runtime.panel().option_count == 2U,
                "Alesandro call did not use his ROM portrait and choices") ||
        !save_panel(runtime, output_root, "25-alesandro-first-call") ||
        !advance(runtime, 0x4000U,
                 "A did not open Alesandro's Services") ||
        !expect(runtime.panel().option_count == 3U &&
                    runtime.panel().actor_name == "Alesandro Hobbs",
                "Alesandro Services did not replace the call panel") ||
        !save_panel(runtime, output_root, "26-alesandro-services") ||
        !advance(runtime, 0x4000U,
                 "A did not open corporate security information") ||
        !expect(runtime.panel().option_count == 3U &&
                    runtime.panel().text_segment_count > 0U,
                "corporate information did not open the topic panel") ||
        !save_panel(runtime, output_root, "27-alesandro-security-topics") ||
        !advance(runtime, 0x1000U,
                 "B did not select the second security type") ||
        !expect(panel_contains_text(runtime, "Technological") &&
                    panel_contains_text(runtime, "Maglock"),
                "second security response did not show the full ROM text") ||
        !save_panel(runtime, output_root, "28-alesandro-technological-security") ||
        !advance(runtime, 0x4000U,
                 "A did not return to Alesandro's Services") ||
        !advance(runtime, 0x1000U,
                 "B did not open Alesandro's passkey offer") ||
        !expect(runtime.panel().option_count == 3U &&
                    panel_contains_text(runtime, "10,000") &&
                    panel_contains_text(runtime, "20,000"),
                "passkey offer did not show the ROM prices") ||
        !save_panel(runtime, output_root, "29-alesandro-passkey-offer") ||
        !advance(runtime, 0x4000U,
                 "A did not purchase the level-3 passkey") ||
        !expect(runtime.panel().option_count == 2U &&
                    panel_contains_text(runtime, "delivery boy") &&
                    phone_funds == 40000U &&
                    phone_item_codes[0] == static_cast<std::uint8_t>(
                        UsItemCode::maglock_passkey) &&
                    phone_item_phases[0] == 3U,
                "level-3 purchase did not update inventory and show delivery") ||
        !save_panel(runtime, output_root, "30-alesandro-level-3-result") ||
        !advance(runtime, 0x4000U,
                 "A did not return to Alesandro's Services") ||
        !advance(runtime, 0x1000U,
                 "B did not reopen the passkey offer") ||
        !advance(runtime, 0x1000U,
                 "B did not select the level-5 passkey") ||
        !expect(runtime.panel().option_count == 2U && phone_funds == 20000U &&
                    phone_item_codes[1] == static_cast<std::uint8_t>(
                        UsItemCode::maglock_passkey) &&
                    phone_item_phases[1] == 5U,
                "level-5 purchase did not use phase 5 in a second slot") ||
        !save_panel(runtime, output_root, "31-alesandro-level-5-result") ||
        !advance(runtime, 0x4000U,
                 "A did not return from the level-5 result") ||
        !advance(runtime, 0x2000U,
                 "C did not select the Seattle official offer") ||
        !expect(runtime.panel().option_count == 2U &&
                    panel_contains_text(runtime, "public servant") &&
                    panel_contains_text(runtime, "8,000"),
                "official offer did not show the source text and two choices") ||
        !save_panel(runtime, output_root, "32-alesandro-official-offer") ||
        !advance(runtime, 0x4000U,
                 "A did not pay for Sgt. Macklemann") ||
        !expect(runtime.panel().option_count == 2U &&
                    runtime.panel().text_segments[0].find("Mackelmann") !=
                        std::string_view::npos &&
                    phone_funds == 12000U && phone_contacts_flags == 36U,
                "Macklemann purchase did not charge 8,000 and set bit 5") ||
        !save_panel(runtime, output_root, "33-alesandro-macklemann-result") ||
        !advance(runtime, 0x1000U,
                 "B did not leave Alesandro's call") ||
        !expect(runtime.panel().option_count == 4U &&
                    runtime.panel().portrait_alias.empty() &&
                    runtime.panel().actor_name.empty(),
                "Alesandro graphics remained after returning to the field") ||
        !save_panel(runtime, output_root, "34-alesandro-return-to-field-menu")) {
        report_failure(runtime, source_boundary);
        return 17;
    }

    const auto phone_exit_result = runtime.advance_controller_events(0x8000U);
    if (!expect(phone_exit_result ==
                    FieldDialogueAdvanceResult::returned_to_field,
                "Start did not leave the field terminal after the phone call") ||
        !expect(!runtime.open(), "Vid-Phone panel did not clear on exit")) {
        report_failure(runtime);
        return 13;
    }

    if (!expect(runtime.open_gameplay_task(
                    scripting::ScriptDialogueSource::vid_phone,
                    "field_activities", "vid_phone"),
                "could not reopen the phonebook for Sharkey QA")) {
        report_failure(runtime);
        return 18;
    }
    if (!advance(runtime, 0x0200U, "Down did not select Alesandro") ||
        !advance(runtime, 0x0200U, "Down did not select Sharkey") ||
        !advance(runtime, 0x4000U, "A did not open Sharkey's call") ||
        !expect(runtime.panel().actor_name == "Sharkey" &&
                    runtime.panel().option_count == 2U &&
                    runtime.panel().portrait_alias ==
                        "dialogue.portraits.vid.phone.sharkey",
                "Sharkey call did not use her contact name, portrait, and rows") ||
        !save_panel(runtime, output_root, "35-sharkey-first-call") ||
        !advance(runtime, 0x4000U,
                 "A did not open Sharkey's three service choices") ||
        !expect(runtime.panel().option_count == 3U &&
                    panel_contains_text(runtime, "Salish-Shidhe") &&
                    runtime.panel().portrait_alias ==
                        "dialogue.portraits.vid.phone.sharkey",
                "Sharkey Services did not replace her call panel cleanly") ||
        !save_panel(runtime, output_root, "36-sharkey-services") ||
        !advance(runtime, 0x4000U,
                 "A did not open Sharkey's Salish-Shidhe passage offer") ||
        !expect(runtime.panel().option_count == 3U &&
                    panel_contains_text(runtime, "3,000 large"),
                "Salish passage screen did not show its price and three choices") ||
        !save_panel(runtime, output_root, "37-sharkey-salish-offer") ||
        !advance(runtime, 0x4000U,
                 "A did not pay for Sharkey's Salish passage") ||
        !expect(runtime.panel().option_count == 0U &&
                    panel_contains_text(runtime, "wilderness") &&
                    phone_funds == 9000U && phone_pending_destination == 6U,
                "Salish payment did not show arrival text and select scene 6; funds=" +
                    std::to_string(phone_funds.value_or(0U)) +
                    ", destination=" +
                    (phone_pending_destination.has_value()
                         ? std::to_string(*phone_pending_destination)
                         : std::string("unset")) +
                    ", options=" +
                    std::to_string(runtime.panel().option_count) +
                    ", text=" +
                    (runtime.panel().text_segment_count > 0U
                         ? std::string(runtime.panel().text_segments[0])
                         : std::string("empty"))) ||
        !save_panel(runtime, output_root, "38-sharkey-salish-result")) {
        report_failure(runtime, source_boundary);
        return 19;
    }
    const auto passage_advance = runtime.advance_controller_events(0x4000U);
    const auto passage_outcome = runtime.take_gameplay_task_outcome();
    const auto* passage = passage_outcome.has_value()
        ? std::get_if<scripting::EnterFieldSceneOutcome>(
              &*passage_outcome)
        : nullptr;
    if (passage_advance !=
            FieldDialogueAdvanceResult::typed_outcome_requested ||
        !expect(passage_outcome.has_value() &&
                    passage != nullptr && passage->scene_id == 6U &&
                    passage->arrival_id == "rom_default",
                "passage acknowledgement lost its typed scene-6 destination") ||
        !expect(!runtime.open(),
                "passage acknowledgement left Sharkey's old panel on screen")) {
        report_failure(runtime);
        return 20;
    }

    if (!expect(runtime.open_gameplay_task(
                    scripting::ScriptDialogueSource::field_menu,
                    "field_activities", "ordinary_field_terminal"),
                "could not restore the field terminal after travel QA")) {
        report_failure(runtime);
        return 21;
    }
    if (!advance(runtime, 0x0200U,
                 "Down did not select Vid-Phone after travel QA") ||
        !advance(runtime, 0x4000U,
                 "A did not reopen the phonebook for Smart Goggles QA") ||
        !advance(runtime, 0x0200U, "Down did not select Alesandro") ||
        !advance(runtime, 0x0200U, "Down did not select Sharkey again") ||
        !advance(runtime, 0x4000U, "A did not open Sharkey's repeat call") ||
        !advance(runtime, 0x4000U,
                 "A did not open Sharkey's repeat Services") ||
        !advance(runtime, 0x2000U,
                 "C did not select Sharkey's Smart Goggles service") ||
        !expect(runtime.panel().option_count == 3U &&
                    panel_contains_text(runtime, "Smart Goggles") &&
                    panel_contains_text(runtime, "3,000"),
                "Smart Goggles screen did not replace the passage options; options=" +
                    std::to_string(runtime.panel().option_count) +
                    ", actor=" + std::string(runtime.panel().actor_name) +
                    ", text=" +
                    (runtime.panel().text_segment_count > 0U
                         ? std::string(runtime.panel().text_segments[0])
                         : std::string("empty"))) ||
        !save_panel(runtime, output_root, "39-sharkey-smart-goggles-offer") ||
        !advance(runtime, 0x4000U,
                 "A did not buy the Smart Goggles") ||
        !expect(runtime.panel().option_count == 0U &&
                    panel_contains_text(runtime, "dropped there ASAP") &&
                    phone_funds == 6000U &&
                    phone_item_codes[2] == static_cast<std::uint8_t>(
                        UsItemCode::smart_goggles) &&
                    phone_item_phases[2] == 0U,
                "Smart Goggles purchase did not charge 3,000 or add item 22") ||
        !save_panel(runtime, output_root, "40-sharkey-smart-goggles-result") ||
        !advance(runtime, 0x4000U,
                 "A did not return to Sharkey's Services")) {
        report_failure(runtime, source_boundary);
        return 22;
    }

    phone_item_codes.fill(1U);
    phone_item_phases.fill(7U);
    if (!advance(runtime, 0x2000U,
                 "C did not select Smart Goggles with a full inventory") ||
        !advance(runtime, 0x4000U,
                 "A did not confirm the full-inventory purchase") ||
        !expect(runtime.panel().option_count == 0U &&
                    panel_contains_text(runtime, "out of those") &&
                    phone_funds == 6000U && phone_item_codes[0] == 1U &&
                    phone_item_phases[0] == 7U,
                "full inventory did not preserve credits/items and show ROM copy") ||
        !save_panel(runtime, output_root,
                    "41-sharkey-goggles-inventory-full") ||
        !advance(runtime, 0x4000U,
                 "A did not redraw Sharkey's Services after the failure") ||
        !advance(runtime, 0x4000U,
                 "A did not reopen the passage menu for call exit") ||
        !expect(runtime.advance_controller_events(0x2000U) ==
                    FieldDialogueAdvanceResult::prompt_advanced &&
                    runtime.panel().option_count == 4U &&
                    runtime.panel().portrait_alias.empty() &&
                    runtime.panel().actor_name.empty(),
                "Other Subject did not clear Sharkey and restore field menu") ||
        !save_panel(runtime, output_root,
                    "42-sharkey-return-to-field-menu")) {
        report_failure(runtime, source_boundary);
        return 23;
    }

    phone_funds = 185000U;
    if (!expect(select_phone_option(runtime),
                "Vid-Phone row was not selected for Kipp") ||
        !advance(runtime, 0x4000U, "A did not reopen the phonebook for Kipp") ||
        !advance(runtime, 0x0200U, "Down did not pass Quinton") ||
        !advance(runtime, 0x0200U, "Down did not pass Alesandro") ||
        !advance(runtime, 0x0200U, "Down did not select Kipp") ||
        !advance(runtime, 0x4000U, "A did not open Kipp's call") ||
        !expect(runtime.panel().actor_name == "Kipp David" &&
                    runtime.panel().option_count == 2U &&
                    runtime.panel().portrait_alias ==
                        "dialogue.portraits.vid.phone.kipp.david",
                "Kipp call did not use his contact name and portrait") ||
        !save_panel(runtime, output_root, "43-kipp-first-call") ||
        !advance(runtime, 0x4000U, "A did not open Kipp's sigh page") ||
        !advance(runtime, 0x4000U, "A did not pass Kipp's sigh page") ||
        !expect(runtime.panel().option_count == 3U &&
                    panel_contains_text(runtime, "cyberdeck"),
                "Kipp's service menu did not show the cyberdeck choice") ||
        !save_panel(runtime, output_root, "44-kipp-services") ||
        !advance(runtime, 0x2000U, "C did not select Kipp's cyberdeck") ||
        !expect(runtime.panel().option_count == 2U &&
                    panel_contains_text(runtime, "185,000"),
                "Excalibur offer did not show its ROM price and two choices") ||
        !save_panel(runtime, output_root, "45-kipp-deck-offer") ||
        !advance(runtime, 0x4000U, "A did not pay for the Excalibur") ||
        !expect(runtime.panel().option_count == 0U &&
                    panel_contains_text(runtime, "disconnected") &&
                    phone_funds == 0U && phone_deck.has_value() &&
                    phone_deck->model_index == 4 &&
                    phone_deck->mpcp == 12U &&
                    phone_deck->hardening == 5U &&
                    phone_deck->memory_megapulses == 500U &&
                    phone_deck->storage_megapulses == 1000U &&
                    phone_deck->load_io_speed == 100U &&
                    phone_deck->response == 3U &&
                    !phone_deck->program_ratings.has_value(),
                "Excalibur payment did not install ROM 0x22A74's deck bytes") ||
        !save_panel(runtime, output_root, "46-kipp-deck-disconnect") ||
        !expect(runtime.advance_controller_events(0x4000U) ==
                    FieldDialogueAdvanceResult::prompt_advanced &&
                    runtime.panel().option_count == 4U &&
                    runtime.panel().portrait_alias.empty(),
                "Excalibur disconnect did not return to the field menu")) {
        report_failure(runtime, source_boundary);
        return 24;
    }

    phone_funds = 5000U;
    if (!expect(select_phone_option(runtime),
                "Vid-Phone row was not selected for Wilma") ||
        !advance(runtime, 0x4000U, "A did not reopen the phonebook for Wilma") ||
        !advance(runtime, 0x0200U, "Down did not pass Quinton for Wilma") ||
        !advance(runtime, 0x0200U, "Down did not pass Alesandro for Wilma") ||
        !advance(runtime, 0x0200U, "Down did not pass Sharkey for Wilma") ||
        !advance(runtime, 0x0200U, "Down did not select Wilma") ||
        !advance(runtime, 0x4000U, "A did not open Wilma's call") ||
        !expect(runtime.panel().actor_name == "Wilma Temmenhoff" &&
                    runtime.panel().option_count == 2U,
                "Wilma call did not use her contact name and two choices") ||
        !save_panel(runtime, output_root, "47-wilma-first-call") ||
        !advance(runtime, 0x4000U, "A did not open Wilma's credstick page") ||
        !expect(runtime.panel().option_count == 1U &&
                    panel_contains_text(runtime, "credstick"),
                "Wilma's credstick page did not show the ROM copy") ||
        !save_panel(runtime, output_root, "48-wilma-credstick") ||
        !advance(runtime, 0x4000U, "A did not open Wilma's service menu") ||
        !expect(runtime.panel().option_count == 3U &&
                    panel_contains_text(runtime, "experimental software"),
                "Wilma's service menu did not show the program choice") ||
        !save_panel(runtime, output_root, "49-wilma-services") ||
        !advance(runtime, 0x1000U, "B did not open Wilma's programs") ||
        !advance(runtime, 0x4000U, "A did not pass Wilma's Rebound page") ||
        !advance(runtime, 0x4000U, "A did not open Wilma's 5,000 offer") ||
        !expect(runtime.panel().option_count == 3U &&
                    panel_contains_text(runtime, "5,000"),
                "Wilma's program offer did not show its ROM price") ||
        !save_panel(runtime, output_root, "50-wilma-program-offer") ||
        !advance(runtime, 0x4000U, "A did not buy Wilma's Rebound") ||
        !expect(runtime.panel().option_count == 2U &&
                    panel_contains_text(runtime, "transferred") &&
                    phone_funds == 0U && phone_deck.has_value() &&
                    phone_deck->program_ratings.has_value() &&
                    (*phone_deck->program_ratings)[3] == 3U,
                "Wilma Rebound did not charge 5,000 and store rating 3") ||
        !save_panel(runtime, output_root, "51-wilma-program-result") ||
        !advance(runtime, 0x1000U,
                 "B did not take the ROM Goodbye back to Wilma's menu") ||
        !expect(runtime.panel().option_count == 3U &&
                    runtime.panel().actor_name == "Wilma Temmenhoff",
                "program-result Goodbye did not return to Wilma's service menu") ||
        !save_panel(runtime, output_root, "52-wilma-services-after-goodbye") ||
        !advance(runtime, 0x2000U, "C did not leave Wilma's service menu") ||
        !expect(runtime.panel().option_count == 0U &&
                    panel_contains_text(runtime, "Chat with you later"),
                "service-menu Goodbye did not show the ROM sign-off") ||
        !save_panel(runtime, output_root, "53-wilma-later") ||
        !expect(runtime.advance_controller_events(0x4000U) ==
                    FieldDialogueAdvanceResult::prompt_advanced &&
                    runtime.panel().option_count == 4U &&
                    runtime.panel().portrait_alias.empty(),
                "Wilma's sign-off did not return to the field menu")) {
        report_failure(runtime, source_boundary);
        return 25;
    }

    phone_funds = 5000U;
    if (!expect(select_phone_option(runtime),
                "Vid-Phone row was not selected for Macklemann") ||
        !advance(runtime, 0x4000U,
                 "A did not reopen the phonebook for Macklemann") ||
        !advance(runtime, 0x0200U, "Down did not pass Quinton for Macklemann") ||
        !advance(runtime, 0x0200U, "Down did not pass Alesandro for Macklemann") ||
        !advance(runtime, 0x0200U, "Down did not pass Sharkey for Macklemann") ||
        !advance(runtime, 0x0200U, "Down did not pass Kipp for Macklemann") ||
        !advance(runtime, 0x0200U, "Down did not select Macklemann") ||
        !advance(runtime, 0x4000U, "A did not open Macklemann's call") ||
        !expect(runtime.panel().actor_name == "Sgt. Macklemann" &&
                    runtime.panel().option_count == 2U &&
                    runtime.panel().portrait_alias ==
                        "dialogue.portraits.vid.phone.macklemann",
                "Macklemann call did not use his contact name and portrait") ||
        !save_panel(runtime, output_root, "54-macklemann-first-call") ||
        !advance(runtime, 0x4000U, "A did not open Macklemann's services") ||
        !expect(runtime.panel().option_count == 3U &&
                    panel_contains_text(runtime, "found out"),
                "Macklemann's service menu did not show the ROM copy") ||
        !save_panel(runtime, output_root, "55-macklemann-services") ||
        !advance(runtime, 0x2000U, "C did not open the Hollywood badge offer") ||
        !expect(runtime.panel().option_count == 2U &&
                    panel_contains_text(runtime, "5,000"),
                "Hollywood offer did not show its ROM price and two choices") ||
        !save_panel(runtime, output_root, "56-macklemann-hollywood-offer") ||
        !advance(runtime, 0x4000U, "A did not pay for the Hollywood badge") ||
        !expect(runtime.panel().option_count == 0U &&
                    panel_contains_text(runtime, "Meet me at the gate") &&
                    phone_funds == 0U &&
                    phone_contacts_flags == ((1U << 2U) | (1U << 5U) |
                                             (1U << 28U)),
                "badge payment did not charge 5,000 and set FFFC2C bit 28") ||
        !save_panel(runtime, output_root, "57-macklemann-gate") ||
        !expect(runtime.advance_controller_events(0x4000U) ==
                    FieldDialogueAdvanceResult::prompt_advanced &&
                    runtime.panel().option_count == 4U &&
                    runtime.panel().portrait_alias.empty(),
                "Macklemann's gate line did not return to the field menu")) {
        report_failure(runtime, source_boundary);
        return 26;
    }

    const auto returned_screen = render_panel(runtime);
    const auto stale_portrait_sample = returned_screen.pixelColor(40, 56);
    if (!expect(stale_portrait_sample.red() == 0 &&
                    stale_portrait_sample.green() == 0 &&
                    stale_portrait_sample.blue() == 0,
                "the old phone portrait remained over the field menu")) {
        return 8;
    }

    const auto enter_gregory_services = [&runtime]() {
        if (!select_phone_option(runtime) ||
            !advance(runtime, 0x4000U,
                     "A did not open the phonebook for Gregory")) {
            return false;
        }
        for (unsigned row = 0U; row < 6U; ++row) {
            if (!advance(runtime, 0x0200U,
                         "Down did not select Gregory Wilns")) {
                return false;
            }
        }
        return advance(runtime, 0x4000U,
                       "A did not open Gregory's call") &&
               advance(runtime, 0x4000U,
                       "A did not open Gregory's Services");
    };

    phone_funds = 50000U;
    phone_feature_flags = 0x05U;
    phone_archetype_status = 0;
    if (!enter_gregory_services() ||
        !expect(runtime.panel().actor_name == "Gregory Wilns" &&
                    runtime.panel().option_count == 3U &&
                    panel_contains_text(runtime, "paranormal creatures"),
                "Gregory Services did not use his source copy and portrait") ||
        !save_panel(runtime, output_root, "58-gregory-services")) {
        report_failure(runtime);
        return 27;
    }
    if (!advance(runtime, 0x4000U,
                 "A did not open Gregory's creature lesson") ||
        !expect(runtime.panel().option_count == 1U &&
                    panel_contains_text(runtime, "Corporations are training"),
                "creature lesson page one did not show the ROM text") ||
        !save_panel(runtime, output_root, "59-gregory-creature-page-1") ||
        !advance(runtime, 0x4000U,
                 "A did not advance creature lesson page one") ||
        !expect(panel_contains_text(runtime, "Hell hounds are most common"),
                "creature lesson page two did not show the ROM text") ||
        !save_panel(runtime, output_root, "60-gregory-creature-page-2") ||
        !advance(runtime, 0x4000U,
                 "A did not advance creature lesson page two") ||
        !expect(panel_contains_text(runtime, "They also breathe fire"),
                "creature lesson page three did not show the ROM text") ||
        !save_panel(runtime, output_root, "61-gregory-creature-page-3") ||
        !advance(runtime, 0x4000U,
                 "A did not advance creature lesson page three") ||
        !expect(runtime.panel().option_count == 2U &&
                    panel_contains_text(runtime, "blasted Deckers"),
                "creature lesson conclusion did not show its source return menu") ||
        !save_panel(runtime, output_root, "62-gregory-creature-page-4") ||
        !advance(runtime, 0x4000U,
                 "A did not return from the creature lesson to Services")) {
        report_failure(runtime);
        return 28;
    }

    if (!advance(runtime, 0x2000U,
                 "C did not select the discount service")) {
        report_failure(runtime);
        return 29;
    }
    if (!save_panel(runtime, output_root, "63-gregory-discount-offer") ||
        !expect(runtime.panel().option_count == 3U &&
                    panel_contains_text(runtime, "Merlin's Lore") &&
                    panel_contains_text(runtime, "4,000"),
                "discount offer did not show the source company and price")) {
        for (std::size_t index = 0U;
             index < runtime.panel().text_segment_count; ++index) {
            std::cerr << "Gregory offer text: "
                      << runtime.panel().text_segments[index] << '\n';
        }
        return 29;
    }
    if (!advance(runtime, 0x1000U,
                 "B did not decline the discount offer") ||
        !expect(runtime.panel().option_count == 3U,
                "declining the discount did not return to Gregory's Services") ||
        !advance(runtime, 0x2000U,
                 "C did not reselect the discount service")) {
        report_failure(runtime);
        return 30;
    }
    phone_funds = 3999U;
    if (!advance(runtime, 0x4000U,
                 "A did not confirm the low-funds discount offer") ||
        !expect(runtime.panel().option_count == 0U &&
                    panel_contains_text(runtime, "examines your balance") &&
                    phone_funds == 3999U && phone_feature_flags == 0x05U,
                "short discount funds changed state or skipped Gregory's refusal") ||
        !save_panel(runtime, output_root,
                    "64-gregory-discount-insufficient-funds") ||
        !advance(runtime, 0x4000U,
                 "A did not dismiss Gregory's discount refusal")) {
        report_failure(runtime);
        return 31;
    }

    phone_funds = 4000U;
    if (!enter_gregory_services() ||
        !advance(runtime, 0x2000U,
                 "C did not select Gregory's discount service") ||
        !advance(runtime, 0x4000U,
                 "A did not purchase the Merlin's Lore discount") ||
        !expect(runtime.panel().option_count == 2U &&
                    panel_contains_text(runtime, "You're all set") &&
                    phone_funds == 0U && phone_feature_flags == 0x85U,
                "successful discount did not charge 4,000 and set FF018F bit 7") ||
        !save_panel(runtime, output_root, "65-gregory-discount-result") ||
        !advance(runtime, 0x1000U,
                 "B did not select Goodbye after discount purchase") ||
        !expect(runtime.panel().option_count == 0U &&
                    panel_contains_text(runtime, "Goodbye"),
                "discount result did not show the source Goodbye text") ||
        !save_panel(runtime, output_root, "66-gregory-discount-goodbye") ||
        !advance(runtime, 0x4000U,
                 "A did not return from Gregory's discount call")) {
        report_failure(runtime);
        return 32;
    }

    phone_funds = 50000U;
    phone_item_codes = {};
    phone_item_phases = {};
    phone_archetype_status = 2;
    if (!enter_gregory_services() ||
        !advance(runtime, 0x1000U,
                 "B did not select Gregory's device service") ||
        !expect(runtime.panel().option_count == 3U &&
                    panel_contains_text(runtime, "50,000"),
                "Power Focus offer did not show the ROM price") ||
        !save_panel(runtime, output_root, "67-gregory-power-focus-offer") ||
        !advance(runtime, 0x4000U,
                 "A did not confirm the Power Focus offer") ||
        !expect(runtime.panel().option_count == 0U &&
                    panel_contains_text(runtime, "magically inclined") &&
                    phone_funds == 50000U && phone_item_codes[0] == 0U,
                "ineligible runner was charged or missed Gregory's refusal") ||
        !save_panel(runtime, output_root,
                    "68-gregory-power-focus-ineligible") ||
        !advance(runtime, 0x4000U,
                 "A did not dismiss Gregory's eligibility response")) {
        report_failure(runtime);
        return 33;
    }

    phone_funds = 49999U;
    phone_archetype_status = 0;
    if (!enter_gregory_services() ||
        !advance(runtime, 0x1000U,
                 "B did not select Gregory's device service for funds QA") ||
        !advance(runtime, 0x4000U,
                 "A did not request the Power Focus with short funds") ||
        !expect(runtime.panel().option_count == 0U &&
                    panel_contains_text(runtime, "examines your balance") &&
                    phone_funds == 49999U,
                "low Power Focus funds changed the wallet or skipped refusal") ||
        !save_panel(runtime, output_root,
                    "69-gregory-power-focus-insufficient-funds") ||
        !advance(runtime, 0x4000U,
                 "A did not dismiss the Power Focus balance response")) {
        report_failure(runtime);
        return 34;
    }

    phone_funds = 50000U;
    phone_item_codes.fill(1U);
    phone_item_phases.fill(7U);
    if (!enter_gregory_services() ||
        !advance(runtime, 0x1000U,
                 "B did not select the device service for inventory QA") ||
        !advance(runtime, 0x4000U,
                 "A did not request the Power Focus with full inventory") ||
        !expect(runtime.panel().option_count == 0U &&
                    panel_contains_text(runtime, "lost its charge") &&
                    phone_funds == 50000U && phone_item_codes[0] == 1U &&
                    phone_item_phases[0] == 7U,
                "full inventory changed state or skipped Gregory's warning") ||
        !save_panel(runtime, output_root,
                    "70-gregory-power-focus-inventory-full") ||
        !advance(runtime, 0x4000U,
                 "A did not dismiss Gregory's inventory warning")) {
        report_failure(runtime);
        return 35;
    }

    phone_funds = 50000U;
    phone_item_codes = {};
    phone_item_phases = {};
    if (!enter_gregory_services() ||
        !advance(runtime, 0x1000U,
                 "B did not select the device service for purchase") ||
        !advance(runtime, 0x4000U,
                 "A did not buy the Power Focus") ||
        !expect(runtime.panel().option_count == 2U &&
                    panel_contains_text(runtime, "riggers fly this out") &&
                    phone_funds == 0U && phone_item_codes[0] == 24U &&
                    phone_item_phases[0] == 2U,
                "Power Focus purchase did not charge, write item 24/phase 2, and show success") ||
        !save_panel(runtime, output_root,
                    "71-gregory-power-focus-purchase-result") ||
        !advance(runtime, 0x1000U,
                 "B did not select Goodbye after Power Focus purchase") ||
        !save_panel(runtime, output_root,
                    "72-gregory-power-focus-goodbye") ||
        !advance(runtime, 0x4000U,
                 "A did not return to the field menu after Power Focus")) {
        report_failure(runtime, source_boundary);
        return 36;
    }

    const auto select_later_contact =
        [&runtime, &output_root](const unsigned row_on_page_two,
                                 const std::string_view portrait_alias,
                                 const std::string_view artifact_name) {
            if (!select_phone_option(runtime)) {
                std::cerr << "Could not select Vid-Phone for "
                          << artifact_name << " (options="
                          << runtime.panel().option_count << ", selected="
                          << runtime.panel().selected_option << ", compact="
                          << runtime.panel().compact_cursor_list << ", actor="
                          << runtime.panel().actor_name << ")\n";
                return false;
            }
            if (!advance(runtime, 0x4000U,
                         "A did not reopen the contact list")) {
                return false;
            }
            for (unsigned row = 0U; row < 7U; ++row) {
                if (!advance(runtime, 0x0200U,
                             "Down did not select Next Screen")) {
                    return false;
                }
            }
            if (!advance(runtime, 0x1000U,
                         "B did not open contact page two")) {
                return false;
            }
            for (unsigned row = 0U; row < row_on_page_two; ++row) {
                if (!advance(runtime, 0x0200U,
                             "Down did not select the requested contact")) {
                    return false;
                }
            }
            if (!advance(runtime, 0x4000U,
                         "A did not open the requested contact") ||
                !expect(runtime.panel().portrait_alias == portrait_alias &&
                            runtime.panel().option_count == 2U,
                        "contact call did not resolve its portrait and choices") ||
                !save_panel(runtime, output_root, artifact_name)) {
                std::cerr << "Could not save or select contact "
                          << artifact_name << '\n';
                return false;
            }
            return true;
        };

    // These are host regression dumps. The reviewed longplay provides panel
    // and portrait references, not complete phone-call images for either
    // contact.
    phone_funds = 100000U;
    phone_item_codes.fill(0U);
    phone_item_phases.fill(0U);
    if (!select_later_contact(
            3U, "dialogue.portraits.vid.phone.max", "73-max-first-call") ||
        !advance(runtime, 0x4000U, "A did not open Max's Services menu") ||
        !expect(runtime.panel().actor_name == "Max" &&
                    runtime.panel().option_count == 2U,
                "Max Services did not render both ROM choices") ||
        !save_panel(runtime, output_root, "74-max-services") ||
        !advance(runtime, 0x1000U,
                 "B did not select Max's hardware service") ||
        !save_panel(runtime, output_root, "75-max-hardware-intro") ||
        !advance(runtime, 0x4000U,
                 "A did not open Max's hardware categories") ||
        !expect(runtime.panel().option_count == 3U,
                "Max hardware category count differs from its ROM menu") ||
        !save_panel(runtime, output_root, "76-max-hardware-categories") ||
        !advance(runtime, 0x4000U,
                 "A did not open Max's SMG choices") ||
        !expect(runtime.panel().option_count == 3U,
                "Max SMG menu does not show the two items and return choice") ||
        !save_panel(runtime, output_root, "77-max-smg-choices") ||
        !advance(runtime, 0x4000U,
                 "A did not purchase Max's HK227-S") ||
        !expect(phone_item_codes[0] == 9U && phone_funds == 98500U,
                "Max's HK227-S transaction did not apply its ROM item/price") ||
        !expect(runtime.panel().option_count == 2U,
                "Max purchase result does not show Services and Goodbye") ||
        !save_panel(runtime, output_root, "78-max-purchase-result") ||
        !advance(runtime, 0x1000U,
                 "B did not select Goodbye after Max's purchase") ||
        !save_panel(runtime, output_root, "79-max-goodbye") ||
        !advance(runtime, 0x4000U,
                 "A did not return to the field menu after Max")) {
        report_failure(runtime, source_boundary);
        return 37;
    }

    phone_funds = 100000U;
    if (!select_later_contact(
            5U, "dialogue.portraits.vid.phone.professor.jefferson",
            "80-professor-first-call") ||
        !advance(runtime, 0x4000U,
                 "A did not open Professor Jefferson's Services") ||
        !advance(runtime, 0x4000U,
                 "A did not open the paranormal lesson") ||
        !save_panel(runtime, output_root, "81-professor-creature-page-1") ||
        !advance(runtime, 0x4000U,
                 "A did not advance Professor lesson page two") ||
        !save_panel(runtime, output_root, "82-professor-creature-page-2") ||
        !advance(runtime, 0x4000U,
                 "A did not advance Professor lesson conclusion") ||
        !expect(runtime.panel().option_count == 2U,
                "Professor lesson conclusion does not show Services/Goodbye") ||
        !save_panel(runtime, output_root, "83-professor-creature-page-3") ||
        !advance(runtime, 0x4000U,
                 "A did not return to Professor Services") ||
        !advance(runtime, 0x1000U,
                 "B did not select Professor's club information") ||
        !expect(panel_contains_text(runtime, "choice group") &&
                    runtime.panel().option_count == 1U,
                "Professor's club information page did not resolve") ||
        !save_panel(runtime, output_root, "84-professor-club-information") ||
        !advance(runtime, 0x4000U,
                 "A did not open Professor's club offer") ||
        !expect(panel_contains_text(runtime, "1,500") &&
                    runtime.panel().option_count == 3U,
                "Professor's club offer did not show its price and three choices") ||
        !save_panel(runtime, output_root, "85-professor-club-offer") ||
        !advance(runtime, 0x4000U,
                 "A did not accept Professor's club offer") ||
        !expect(phone_funds == 98500U &&
                    (phone_feature_flags.value_or(0U) & (1U << 6U)) != 0U,
                "Professor's discount transaction did not charge or set its ROM flag") ||
        !save_panel(runtime, output_root, "86-professor-club-success") ||
        !advance(runtime, 0x4000U,
                 "A did not return to the field terminal after Professor") ||
        !expect(runtime.panel().option_count == 4U,
                "Professor call did not restore the ordinary field terminal") ||
        !save_panel(runtime, output_root, "87-professor-field-terminal")) {
        report_failure(runtime, source_boundary);
        return 38;
    }
    return 0;
}
