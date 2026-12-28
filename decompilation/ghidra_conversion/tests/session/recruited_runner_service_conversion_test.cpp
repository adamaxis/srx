#include "shadowrun_ghidra/session/recruited_runner_service_conversion.hpp"

#include <cstdint>
#include <vector>

namespace {

bool expect(const bool condition) {
    return condition;
}

std::uint16_t read_big_endian_word(
    const shadowrun::ghidra_conversion::LiveRunnerRecord& record,
    const std::size_t offset) {
    return static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(record.bytes[offset]) << 8U) |
        record.bytes[offset + 1U]);
}

shadowrun::ghidra_conversion::RecruitedRunnerServiceState make_state(
    const std::size_t template_count = 10U) {
    using namespace shadowrun::ghidra_conversion;

    RecruitedRunnerServiceState state{};
    state.funds = 1000U;
    state.short_term_fee = 250U;
    state.permanent_fee = 700U;
    state.selected_runner_template_index = 1U;
    state.templates.resize(template_count);
    for (std::size_t index = 0; index < state.templates.size(); ++index) {
        state.templates[index].record.fill(
            static_cast<std::uint8_t>(0x20U + index));
    }
    state.compact_records.resize(13U);
    state.service_progress_counters.resize(10U);
    state.selected_entity.present = true;
    state.selected_entity.service_flags = 0x01U;
    state.selected_entity.source_position_y = 0x3456U;
    return state;
}

} // namespace

int main() {
    using namespace shadowrun::ghidra_conversion;

    auto offer_state = make_state();
    const auto prepared = prepare_recruited_runner_service_offer(
        offer_state,
        RecruitedRunnerServiceCostModifiers{10U, 20U, 30U});
    if (!expect(prepared.action ==
                    RecruitedRunnerServiceOfferPreparationAction::prepared &&
                prepared.progress_multiplier == 0x14U &&
                prepared.short_term_fee == 60U &&
                prepared.permanent_fee == 600U &&
                offer_state.short_term_fee == 60U &&
                offer_state.permanent_fee == 600U)) {
        return 1;
    }

    const auto reset_progress_fees = calculate_recruited_runner_service_fees(
        0U, 0xFFU, RecruitedRunnerServiceCostModifiers{});
    if (!expect(reset_progress_fees.action ==
                    RecruitedRunnerServiceOfferPreparationAction::prepared &&
                reset_progress_fees.progress_multiplier == 0x1EU &&
                reset_progress_fees.short_term_fee == 240U &&
                reset_progress_fees.permanent_fee == 2400U)) {
        return 35;
    }

    offer_state.selected_runner_template_index = 9U;
    const auto stark_offer = prepare_recruited_runner_service_offer(
        offer_state, RecruitedRunnerServiceCostModifiers{0U, 0U, 0U});
    if (!expect(stark_offer.action ==
                    RecruitedRunnerServiceOfferPreparationAction::prepared &&
                stark_offer.progress_multiplier == 0x14U &&
                stark_offer.short_term_fee == 0U &&
                stark_offer.permanent_fee == 0U)) {
        return 2;
    }

    offer_state.roster.primary_record.bytes[0x10U] = 0x01U;
    offer_state.roster.secondary_record.bytes[0x10U] = 0x01U;
    const auto full_offer = prepare_recruited_runner_service_offer(
        offer_state, RecruitedRunnerServiceCostModifiers{});
    if (!expect(full_offer.action ==
                    RecruitedRunnerServiceOfferPreparationAction::roster_full &&
                full_offer.prompt == RecruitedRunnerServicePrompt::roster_full)) {
        return 3;
    }

    offer_state.roster.primary_record.bytes[0x10U] = 0U;
    offer_state.roster.secondary_record.bytes[0x10U] = 0U;
    offer_state.selected_runner_template_index = 0U;
    offer_state.service_progress_counters[0U] = 0U;
    const auto neutral_prompt =
        select_recruited_runner_conversation_prompt(offer_state);
    if (!expect(neutral_prompt.action ==
                    RecruitedRunnerConversationAction::selected &&
                neutral_prompt.runner ==
                    RecruitedRunnerConversationRunner::ricky &&
                neutral_prompt.tone ==
                    RecruitedRunnerConversationTone::neutral &&
                neutral_prompt.options[1] ==
                    RecruitedRunnerConversationOption::ask_to_hire_runner)) {
        return 4;
    }
    offer_state.service_progress_counters[0U] = 1U;
    if (!expect(select_recruited_runner_conversation_prompt(offer_state).tone ==
                RecruitedRunnerConversationTone::receptive)) {
        return 5;
    }
    offer_state.service_progress_counters[0U] = 0xFFU;
    if (!expect(select_recruited_runner_conversation_prompt(offer_state).tone ==
                RecruitedRunnerConversationTone::hostile)) {
        return 6;
    }
    offer_state.selected_runner_template_index = 9U;
    const auto stark_prompt =
        select_recruited_runner_conversation_prompt(offer_state);
    if (!expect(stark_prompt.action ==
                    RecruitedRunnerConversationAction::story_runner_special_case &&
                stark_prompt.runner == RecruitedRunnerConversationRunner::stark)) {
        return 7;
    }

    offer_state.selected_runner_template_index = 0U;
    offer_state.runner_information_flags = 0U;
    const auto ricky_information =
        select_recruited_runner_information_prompt(offer_state);
    if (!expect(ricky_information.action ==
                    RecruitedRunnerInformationAction::selected &&
                ricky_information.runner ==
                    RecruitedRunnerConversationRunner::ricky &&
                ricky_information.topic ==
                    RecruitedRunnerInformationTopic::ricky_glow_city_origin &&
                ricky_information.changed_flag == 0x0001U &&
                ricky_information.information_flags == 0x0001U &&
                ricky_information.opening_text.segment_count == 3U &&
                ricky_information.opening_text.content_id ==
                    "information.opening" &&
                ricky_information.continuation_text.segment_count == 3U &&
                ricky_information.continuation_text.content_id ==
                    "information.continuation" &&
                ricky_information.more_content_id ==
                    "shared.more")) {
        return 8;
    }
    const auto repeated_ricky_information =
        select_recruited_runner_information_prompt(offer_state);
    if (!expect(repeated_ricky_information.changed_flag == 0U &&
                repeated_ricky_information.information_flags == 0x0001U)) {
        return 9;
    }

    offer_state.selected_runner_template_index = 9U;
    const auto stark_information =
        select_recruited_runner_information_prompt(offer_state);
    if (!expect(stark_information.action ==
                    RecruitedRunnerInformationAction::selected &&
                stark_information.runner ==
                    RecruitedRunnerConversationRunner::stark &&
                stark_information.topic ==
                    RecruitedRunnerInformationTopic::stark_amerindian_heritage &&
                stark_information.changed_flag == 0x0200U &&
                stark_information.information_flags == 0x0201U &&
                stark_information.opening_text.content_id ==
                    "information.opening")) {
        return 10;
    }

    offer_state.runner_information_flags = 0U;
    const std::array<std::size_t, 10> expected_opening_segment_counts{
        3U, 3U, 4U, 2U, 3U, 3U, 2U, 2U, 4U, 1U};
    const std::array<std::size_t, 10> expected_continuation_segment_counts{
        3U, 3U, 1U, 2U, 2U, 3U, 1U, 3U, 3U, 1U};
    for (std::size_t runner_index = 0U; runner_index < 10U;
         ++runner_index) {
        offer_state.selected_runner_template_index =
            static_cast<std::uint8_t>(runner_index);
        const auto information =
            select_recruited_runner_information_prompt(offer_state);
        const auto expected_flag = static_cast<std::uint16_t>(
            std::uint16_t{1U} << runner_index);
        if (!expect(information.action ==
                        RecruitedRunnerInformationAction::selected &&
                    information.changed_flag == expected_flag &&
                    information.information_flags ==
                        static_cast<std::uint16_t>(expected_flag * 2U - 1U) &&
                    information.opening_text.segment_count ==
                        expected_opening_segment_counts[runner_index] &&
                    information.continuation_text.segment_count ==
                        expected_continuation_segment_counts[runner_index] &&
                    information.more_content_id ==
                        "shared.more")) {
            return 11;
        }
    }

    offer_state.selected_runner_template_index = 10U;
    if (!expect(select_recruited_runner_information_prompt(offer_state).action ==
                RecruitedRunnerInformationAction::runner_index_unavailable)) {
        return 12;
    }

    const auto ricky_subjects = ricky_information_subject_prompt();
    if (!expect(ricky_subjects.title_content_id ==
                    "subject.title" &&
                ricky_subjects.option_content_ids[0] ==
                    "subject.option.shaman_magic" &&
                ricky_subjects.option_content_ids[1] ==
                    "subject.option.local_area" &&
                ricky_subjects.option_content_ids[2] ==
                    "subject.option.johnson")) {
        return 13;
    }
    const auto shaman_response = select_ricky_information_response(
        RickyInformationSubject::shaman_magic);
    if (!expect(shaman_response.action ==
                    RickyInformationResponseAction::selected &&
                shaman_response.page_count == 3U &&
                shaman_response.more_after_page ==
                    std::array<bool, 3>{{true, true, false}} &&
                shaman_response.pages[0].segment_count == 3U &&
                shaman_response.pages[0].content_id ==
                    "subject.shaman_magic.page_0" &&
                shaman_response.pages[1].segment_count == 4U &&
                shaman_response.pages[1].content_id ==
                    "subject.shaman_magic.page_1" &&
                shaman_response.pages[2].segment_count == 3U &&
                shaman_response.pages[2].content_id ==
                    "subject.shaman_magic.page_2" &&
                shaman_response.returns_to_common_conversation)) {
        return 14;
    }
    const auto local_response = select_ricky_information_response(
        RickyInformationSubject::local_area);
    if (!expect(local_response.page_count == 2U &&
                local_response.more_after_page ==
                    std::array<bool, 3>{{true, false, false}} &&
                local_response.pages[0].segment_count == 3U &&
                local_response.pages[0].content_id ==
                    "subject.local_area.page_0" &&
                local_response.pages[1].segment_count == 2U &&
                local_response.pages[1].content_id ==
                    "subject.local_area.page_1")) {
        return 15;
    }
    const auto johnson_response = select_ricky_information_response(
        RickyInformationSubject::johnson_gunderson);
    if (!expect(johnson_response.page_count == 1U &&
                !johnson_response.more_after_page[0] &&
                johnson_response.pages[0].segment_count == 3U &&
                johnson_response.pages[0].content_id ==
                    "subject.johnson_gunderson.page_0")) {
        return 16;
    }
    if (!expect(select_ricky_information_response(
                    static_cast<RickyInformationSubject>(3U))
                    .action == RickyInformationResponseAction::
                                   subject_unavailable)) {
        return 17;
    }

    const auto winston_subjects = winston_information_subject_prompt();
    if (!expect(winston_subjects.title_content_id ==
                    "subject.title" &&
                winston_subjects.option_content_ids[0] ==
                    "subject.option.halloweeners" &&
                winston_subjects.option_content_ids[1] ==
                    "subject.option.lone_star" &&
                winston_subjects.option_content_ids[2] ==
                    "subject.option.troll_origin")) {
        return 25;
    }
    const auto halloweeners_response = select_winston_information_response(
        WinstonInformationSubject::halloweeners);
    if (!expect(halloweeners_response.action ==
                    WinstonInformationResponseAction::selected &&
                halloweeners_response.page_count == 1U &&
                halloweeners_response.more_after_page ==
                    std::array<bool, 2>{{false, false}} &&
                halloweeners_response.pages[0].segment_count == 3U &&
                halloweeners_response.pages[0].content_id ==
                    "subject.halloweeners.page_0" &&
                halloweeners_response.returns_to_common_conversation)) {
        return 26;
    }
    const auto lone_star_response = select_winston_information_response(
        WinstonInformationSubject::lone_star);
    if (!expect(lone_star_response.page_count == 1U &&
                lone_star_response.pages[0].segment_count == 4U &&
                lone_star_response.pages[0].content_id ==
                    "subject.lone_star.page_0")) {
        return 27;
    }
    const auto troll_response = select_winston_information_response(
        WinstonInformationSubject::troll_origin);
    if (!expect(troll_response.page_count == 2U &&
                troll_response.more_after_page ==
                    std::array<bool, 2>{{true, false}} &&
                troll_response.pages[0].segment_count == 2U &&
                troll_response.pages[1].segment_count == 4U &&
                troll_response.pages[0].content_id ==
                    "subject.troll_origin.page_0" &&
                troll_response.pages[1].content_id ==
                    "subject.troll_origin.page_1")) {
        return 28;
    }
    if (!expect(select_winston_information_response(
                    static_cast<WinstonInformationSubject>(3U))
                    .action == WinstonInformationResponseAction::
                                   subject_unavailable)) {
        return 29;
    }

    const auto trent_subjects = trent_information_subject_prompt();
    if (!expect(trent_subjects.title_content_id ==
                    "subject.title" &&
                trent_subjects.option_content_ids[0] ==
                    "subject.option.mages" &&
                trent_subjects.option_content_ids[1] ==
                    "subject.option.contacts" &&
                trent_subjects.option_content_ids[2] ==
                    "subject.option.johnsons")) {
        return 30;
    }
    const auto trent_mages = select_trent_information_response(
        TrentInformationSubject::mages, offer_state);
    if (!expect(trent_mages.action == TrentInformationResponseAction::selected &&
                trent_mages.page_count == 2U &&
                trent_mages.more_after_page ==
                    std::array<bool, 2>{{true, false}} &&
                trent_mages.pages[0].segment_count == 2U &&
                trent_mages.pages[0].content_id ==
                    "subject.mages.page_0" &&
                trent_mages.pages[1].segment_count == 1U &&
                trent_mages.pages[1].content_id ==
                    "subject.mages.page_1" &&
                trent_mages.returns_to_common_conversation)) {
        return 31;
    }
    offer_state.story_flags = 0U;
    const auto trent_contacts = select_trent_information_response(
        TrentInformationSubject::contacts, offer_state);
    if (!expect(trent_contacts.action == TrentInformationResponseAction::selected &&
                trent_contacts.page_count == 1U &&
                trent_contacts.pages[0].segment_count == 3U &&
                trent_contacts.pages[0].content_id ==
                    "subject.contacts.page_0" &&
                offer_state.story_flags == (std::uint32_t{1U} << 12U))) {
        return 32;
    }
    const auto trent_johnsons = select_trent_information_response(
        TrentInformationSubject::johnsons, offer_state);
    if (!expect(trent_johnsons.page_count == 1U &&
                trent_johnsons.pages[0].segment_count == 3U &&
                trent_johnsons.pages[0].content_id ==
                    "subject.johnsons.page_0")) {
        return 33;
    }
    if (!expect(select_trent_information_response(
                    static_cast<TrentInformationSubject>(3U), offer_state)
                    .action == TrentInformationResponseAction::
                                   subject_unavailable)) {
        return 34;
    }

    constexpr std::array<RecruitedRunnerConversationRunner, 6>
        kAddedInformationRunners{{
            RecruitedRunnerConversationRunner::petr_uvehr,
            RecruitedRunnerConversationRunner::walking_bear,
            RecruitedRunnerConversationRunner::phantom,
            RecruitedRunnerConversationRunner::two_fists,
            RecruitedRunnerConversationRunner::freya,
            RecruitedRunnerConversationRunner::rianna,
        }};
    constexpr std::array<std::size_t, 6> kFinalBackgroundSegments{{
        0U, 2U, 4U, 1U, 2U, 2U}};
    auto information_state = offer_state;
    information_state.runner_information_flags = 0U;
    std::uint16_t expected_information_flags = 0U;
    for (std::size_t index = 0U; index < kAddedInformationRunners.size();
         ++index) {
        information_state.selected_runner_template_index =
            static_cast<std::uint8_t>(index + 3U);
        const auto information =
            select_recruited_runner_information_prompt(information_state);
        const auto expected_flag = static_cast<std::uint16_t>(
            std::uint16_t{1U} << static_cast<unsigned>(index + 3U));
        expected_information_flags = static_cast<std::uint16_t>(
            expected_information_flags | expected_flag);
        if (!expect(information.action ==
                        RecruitedRunnerInformationAction::selected &&
                    information.runner == kAddedInformationRunners[index] &&
                    information.changed_flag == expected_flag &&
                    information.information_flags ==
                        expected_information_flags &&
                    information.opening_text.content_id ==
                        "information.opening" &&
                    information.continuation_text.content_id ==
                        "information.continuation" &&
                    information.final_background_text.segment_count ==
                        kFinalBackgroundSegments[index] &&
                    (kFinalBackgroundSegments[index] == 0U
                         ? information.final_background_text.content_id.empty()
                         : information.final_background_text.content_id ==
                               "information.final"))) {
            return 35;
        }
    }

    struct SubjectPromptExpectation {
        RecruitedRunnerConversationRunner runner;
        std::array<std::string_view, 3> option_content_ids;
        std::array<RecruitedRunnerInformationSubject, 3> subjects;
        std::size_t option_count;
    };
    constexpr std::array<SubjectPromptExpectation, 6> kSubjectPrompts{{
        {RecruitedRunnerConversationRunner::petr_uvehr,
         {"subject.option.matrix", "subject.option.dwarf", {}},
         {RecruitedRunnerInformationSubject::petr_matrix,
          RecruitedRunnerInformationSubject::petr_dwarf, {}},
         2U},
        {RecruitedRunnerConversationRunner::walking_bear,
         {"subject.option.shaman_magic",
          "subject.option.david_owlfeather", "subject.option.ork"},
         {RecruitedRunnerInformationSubject::walking_bear_shaman_magic,
          RecruitedRunnerInformationSubject::walking_bear_david_owlfeather,
          RecruitedRunnerInformationSubject::walking_bear_ork},
         3U},
        {RecruitedRunnerConversationRunner::phantom,
         {"subject.option.matrix", "subject.option.cyberdeck_equipment",
          "subject.option.elf"},
         {RecruitedRunnerInformationSubject::phantom_matrix,
          RecruitedRunnerInformationSubject::phantom_cyberdeck_equipment,
          RecruitedRunnerInformationSubject::phantom_elf},
         3U},
        {RecruitedRunnerConversationRunner::two_fists,
         {"subject.option.thon", "subject.option.ellisia", {}},
         {RecruitedRunnerInformationSubject::two_fists_thon,
          RecruitedRunnerInformationSubject::two_fists_ellisia, {}},
         2U},
        {RecruitedRunnerConversationRunner::freya,
         {"subject.option.vigore", "subject.option.local_johnsons", {}},
         {RecruitedRunnerInformationSubject::freya_vigore,
          RecruitedRunnerInformationSubject::freya_local_johnsons, {}},
         2U},
        {RecruitedRunnerConversationRunner::rianna,
         {"subject.option.matrix", "subject.option.corporate_security", {}},
         {RecruitedRunnerInformationSubject::rianna_matrix,
          RecruitedRunnerInformationSubject::rianna_corporate_security, {}},
         2U},
    }};
    for (const auto& expected : kSubjectPrompts) {
        const auto prompt =
            recruited_runner_information_subject_prompt(expected.runner);
        if (!expect(prompt.runner == expected.runner &&
                    prompt.title_content_id == "subject.title" &&
                    prompt.option_content_ids == expected.option_content_ids &&
                    prompt.subjects == expected.subjects &&
                    prompt.option_count == expected.option_count)) {
            return 36;
        }
    }

    struct SubjectResponseExpectation {
        RecruitedRunnerConversationRunner runner;
        RecruitedRunnerInformationSubject subject;
        std::array<std::string_view, 2> page_content_ids;
        std::array<std::size_t, 2> page_segments;
        std::array<bool, 2> more_after_page;
        std::size_t page_count;
    };
    constexpr std::array<SubjectResponseExpectation, 14> kSubjectResponses{{
        {RecruitedRunnerConversationRunner::petr_uvehr,
         RecruitedRunnerInformationSubject::petr_matrix,
         {"subject.matrix.page_0", "subject.matrix.page_1"}, {3U, 1U},
         {true, false}, 2U},
        {RecruitedRunnerConversationRunner::petr_uvehr,
         RecruitedRunnerInformationSubject::petr_dwarf,
         {"subject.dwarf.page_0", "subject.dwarf.page_1"}, {3U, 2U},
         {true, false}, 2U},
        {RecruitedRunnerConversationRunner::walking_bear,
         RecruitedRunnerInformationSubject::walking_bear_shaman_magic,
         {"subject.shaman_magic.page_0", {}}, {4U, 0U}, {false, false}, 1U},
        {RecruitedRunnerConversationRunner::walking_bear,
         RecruitedRunnerInformationSubject::walking_bear_david_owlfeather,
         {"subject.david_owlfeather.page_0", {}}, {2U, 0U},
         {false, false}, 1U},
        {RecruitedRunnerConversationRunner::walking_bear,
         RecruitedRunnerInformationSubject::walking_bear_ork,
         {"subject.ork.page_0", {}}, {4U, 0U}, {false, false}, 1U},
        {RecruitedRunnerConversationRunner::phantom,
         RecruitedRunnerInformationSubject::phantom_matrix,
         {"subject.matrix.page_0", "subject.matrix.page_1"}, {3U, 3U},
         {true, false}, 2U},
        {RecruitedRunnerConversationRunner::phantom,
         RecruitedRunnerInformationSubject::phantom_cyberdeck_equipment,
         {"subject.cyberdeck_equipment.page_0", {}}, {3U, 0U},
         {false, false}, 1U},
        {RecruitedRunnerConversationRunner::phantom,
         RecruitedRunnerInformationSubject::phantom_elf,
         {"subject.elf.page_0", "subject.elf.page_1"}, {3U, 3U},
         {true, false}, 2U},
        {RecruitedRunnerConversationRunner::two_fists,
         RecruitedRunnerInformationSubject::two_fists_thon,
         {"subject.thon.page_0", "subject.thon.page_1"}, {1U, 1U},
         {true, false}, 2U},
        {RecruitedRunnerConversationRunner::two_fists,
         RecruitedRunnerInformationSubject::two_fists_ellisia,
         {"subject.ellisia.page_0", {}}, {2U, 0U}, {false, false}, 1U},
        {RecruitedRunnerConversationRunner::freya,
         RecruitedRunnerInformationSubject::freya_vigore,
         {"subject.vigore.page_0", {}}, {3U, 0U}, {false, false}, 1U},
        {RecruitedRunnerConversationRunner::freya,
         RecruitedRunnerInformationSubject::freya_local_johnsons,
         {"subject.local_johnsons.page_0", {}}, {3U, 0U},
         {false, false}, 1U},
        {RecruitedRunnerConversationRunner::rianna,
         RecruitedRunnerInformationSubject::rianna_matrix,
         {"subject.matrix.page_0", "subject.matrix.page_1"}, {4U, 3U},
         {true, false}, 2U},
        {RecruitedRunnerConversationRunner::rianna,
         RecruitedRunnerInformationSubject::rianna_corporate_security,
         {"subject.corporate_security.page_0",
          "subject.corporate_security.page_1"},
         {2U, 3U}, {true, false}, 2U},
    }};
    for (const auto& expected : kSubjectResponses) {
        const auto response =
            select_recruited_runner_information_subject_response(
                expected.subject);
        if (!expect(response.action ==
                        RecruitedRunnerInformationSubjectResponseAction::selected &&
                    response.runner == expected.runner &&
                    response.subject == expected.subject &&
                    response.page_count == expected.page_count &&
                    response.more_after_page == expected.more_after_page &&
                    response.returns_to_common_conversation)) {
            return 37;
        }
        for (std::size_t page = 0U; page < expected.page_count; ++page) {
            if (!expect(response.pages[page].content_id ==
                            expected.page_content_ids[page] &&
                        response.pages[page].segment_count ==
                            expected.page_segments[page])) {
                return 38;
            }
        }
    }
    if (!expect(select_recruited_runner_information_subject_response(
                    static_cast<RecruitedRunnerInformationSubject>(14U))
                    .action == RecruitedRunnerInformationSubjectResponseAction::
                                   subject_unavailable)) {
        return 39;
    }

    auto state = make_state();
    std::vector<int> callback_order;
    const RecruitedRunnerServiceCallbacks callbacks{
        [&] { callback_order.push_back(0); },
        [&] { callback_order.push_back(1); },
    };
    const auto short_term = resolve_recruited_runner_service_payment(
        state, RecruitedRunnerServiceOffer::short_term_run, callbacks);
    if (!expect(short_term.action == RecruitedRunnerServiceAction::completed &&
                short_term.prompt ==
                    RecruitedRunnerServicePrompt::generic_runner_followup &&
                short_term.charged_amount == 250U && state.funds == 750U &&
                state.roster.primary_marker == 2U &&
                state.timers.primary_delay == 10U &&
                state.timers.primary_behavior == 10U &&
                state.selected_entity.service_flags == 0U &&
                state.roster.primary_record.bytes[0x4CU] == 10U &&
                state.roster.primary_record.bytes[0x9CU] == 10U &&
                read_big_endian_word(state.roster.primary_record, 0x04U) ==
                    0x3456U &&
                state.roster.primary_record.bytes[0x8FU] == 0U &&
                callback_order == std::vector<int>{0, 1})) {
        return 18;
    }

    state = make_state();
    state.selected_runner_template_index = 9U;
    state.roster.primary_record.bytes[0x10U] = 0x01U;
    state.selected_entity.source_position_y = 0x789AU;
    callback_order.clear();
    const auto permanent = resolve_recruited_runner_service_payment(
        state, RecruitedRunnerServiceOffer::permanent_hire, callbacks);
    if (!expect(permanent.action == RecruitedRunnerServiceAction::completed &&
                permanent.prompt == RecruitedRunnerServicePrompt::
                    stark_avenging_michael_followup &&
                permanent.charged_amount == 700U && state.funds == 300U &&
                state.roster.secondary_marker == 10U &&
                state.timers.secondary_delay == 10U &&
                state.timers.secondary_behavior == 10U &&
                state.roster.secondary_record.bytes[0x8FU] == 0xFFU &&
                read_big_endian_word(state.roster.secondary_record, 0x04U) ==
                    0x789AU &&
                state.roster.secondary_record.bytes[0x4CU] == 10U &&
                state.roster.secondary_record.bytes[0x9CU] == 10U &&
                callback_order == std::vector<int>{0, 1})) {
        return 19;
    }

    state = make_state();
    state.permanent_fee = 500U;
    const auto free_hire = resolve_recruited_runner_service_payment(
        state, RecruitedRunnerServiceOffer::free_permanent_hire);
    if (!expect(free_hire.action == RecruitedRunnerServiceAction::completed &&
                free_hire.charged_amount == 0U && state.funds == 1000U &&
                state.permanent_fee == 0U &&
                state.roster.primary_record.bytes[0x8FU] == 0xFFU)) {
        return 20;
    }

    state = make_state();
    state.funds = 249U;
    const auto insufficient = resolve_recruited_runner_service_payment(
        state, RecruitedRunnerServiceOffer::short_term_run);
    if (!expect(insufficient.action ==
                    RecruitedRunnerServiceAction::insufficient_funds &&
                insufficient.prompt ==
                    RecruitedRunnerServicePrompt::insufficient_funds &&
                state.funds == 249U && state.roster.primary_marker == 0xFFU &&
                state.selected_entity.service_flags == 0x01U)) {
        return 21;
    }

    state = make_state();
    state.roster.primary_record.bytes[0x10U] = 0x01U;
    state.roster.secondary_record.bytes[0x10U] = 0x01U;
    if (!expect(recruited_runner_service_availability(state.roster) ==
                RecruitedRunnerServiceAvailability::roster_full)) {
        return 22;
    }
    state.roster.secondary_record.bytes[0x10U] = 0U;
    if (!expect(recruited_runner_service_availability(state.roster) ==
                RecruitedRunnerServiceAvailability::available)) {
        return 23;
    }

    state = make_state(1U);
    const auto invalid = resolve_recruited_runner_service_payment(
        state, RecruitedRunnerServiceOffer::short_term_run);
    if (!expect(invalid.action ==
                    RecruitedRunnerServiceAction::invalid_runner_template &&
                state.funds == 750U)) {
        return 24;
    }

    state = make_state();
    state.selected_runner_template_index = 0U;
    state.roster.primary_marker = 1U;
    auto& dismissed_record = state.roster.primary_record;
    dismissed_record.bytes[0x10U] = 1U;
    dismissed_record.bytes[0x2CU] = 0x41U;
    dismissed_record.bytes[0x56U] = 0x52U;
    dismissed_record.bytes[0x58U] = 0x63U;
    dismissed_record.bytes[0x66U] = 0x74U;
    dismissed_record.bytes[0x76U] = 0x85U;
    dismissed_record.bytes[0x8EU] = 0x96U;
    dismissed_record.bytes[0x9AU] = 0xA7U;
    dismissed_record.bytes[0xA0U] = 0xB8U;
    if (!expect(serialize_runner_record_population(
                    state.roster, state.compact_records).action ==
                RunnerRecordSaveAction::completed)) {
        return 25;
    }
    const auto saved_compact_records = state.compact_records;
    state = make_state();
    state.selected_runner_template_index = 0U;
    state.compact_records = saved_compact_records;
    const auto rehire = resolve_recruited_runner_service_payment(
        state, RecruitedRunnerServiceOffer::short_term_run);
    const auto& restored_runner = state.roster.primary_record;
    if (!expect(rehire.action == RecruitedRunnerServiceAction::completed &&
                restored_runner.bytes[0x2CU] == 0x41U &&
                restored_runner.bytes[0x56U] == 0x52U &&
                restored_runner.bytes[0x58U] == 0x63U &&
                restored_runner.bytes[0x66U] == 0x74U &&
                restored_runner.bytes[0x76U] == 0x85U &&
                restored_runner.bytes[0x8EU] == 0x96U &&
                restored_runner.bytes[0x9AU] == 0xA7U &&
                restored_runner.bytes[0xA0U] == 0xB8U)) {
        return 26;
    }

    return 0;
}
