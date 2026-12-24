#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"
#include "shadowrun_ghidra/scripting/combat_inventory.hpp"
#include "shadowrun_ghidra/world/world_activity_routine_conversion.hpp"
#include "enums.hpp"
#include "shadowrun_ghidra/entities/entity_route_primitives_conversion.hpp"
#include "shadowrun_ghidra/core/item_catalog_conversion.hpp"
#include "shadowrun_ghidra/core/armor_catalog_conversion.hpp"
#include "shadowrun_ghidra/core/magic_spell_catalog_conversion.hpp"
#include "shadowrun_ghidra/scripting/dialogue_outcome_dispatcher.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <tuple>
#include <utility>
#include <vector>

namespace {

template <typename T, typename = void>
struct HasLegacyAnimationSelector : std::false_type {};

template <typename T>
struct HasLegacyAnimationSelector<
    T, std::void_t<decltype(std::declval<T>().animation_selector)>>
    : std::true_type {};

template <typename T, typename = void>
struct HasSourceRecordByte : std::false_type {};

template <typename T>
struct HasSourceRecordByte<
    T, std::void_t<decltype(std::declval<T>().source_record_flags)>>
    : std::true_type {};

static_assert(
    !HasLegacyAnimationSelector<
        shadowrun::ghidra_conversion::scripting::
            ScriptActorBehaviorDecision>::value,
    "Lua actor decisions must use semantic animation state, not ROM selectors");
static_assert(
    !HasSourceRecordByte<
        shadowrun::ghidra_conversion::scripting::
            ScriptActorBehaviorContext>::value &&
        !HasSourceRecordByte<
            shadowrun::ghidra_conversion::scripting::
                ScriptActorBehaviorDecision>::value,
    "actor Lua calls must exchange facts, not serialized record bytes");

using ActorBehaviorContext =
    shadowrun::ghidra_conversion::scripting::ScriptActorBehaviorContext;

bool has_story_fact(
    const shadowrun::ghidra_conversion::scripting::StoryFacts& facts,
    const std::string_view fact_id) {
    return facts.find(std::string(fact_id)) != facts.end();
}

// Test fixtures may start from an extracted record value, then hand the Lua
// runtime named gameplay facts exactly as the native field adapter does.
void set_actor_facts_from_fixture_record(
    ActorBehaviorContext& context, const std::uint8_t lifecycle,
    const std::uint8_t interaction = 0U, const std::uint8_t behavior = 0U,
    const std::uint8_t roles = 0U) {
    context.actor_facts = {
        { (lifecycle & 0x01U) != 0U, (lifecycle & 0x02U) != 0U,
          (lifecycle & 0x08U) != 0U, (lifecycle & 0x10U) != 0U,
          (lifecycle & 0x20U) != 0U, (lifecycle & 0x40U) != 0U },
        { (interaction & 0x01U) != 0U, (interaction & 0x02U) != 0U,
          (interaction & 0x04U) != 0U, (interaction & 0x08U) != 0U,
          (interaction & 0x10U) != 0U, (interaction & 0x20U) != 0U,
          (interaction & 0x40U) != 0U, (interaction & 0x80U) != 0U,
          (interaction & 0x80U) != 0U },
        { (behavior & 0x01U) != 0U, (behavior & 0x02U) != 0U,
          (behavior & 0x04U) != 0U, (behavior & 0x08U) != 0U,
          (behavior & 0x10U) != 0U, (behavior & 0x20U) != 0U,
          (behavior & 0x40U) != 0U, (behavior & 0x80U) != 0U },
        { (roles & 0x01U) != 0U, (roles & 0x02U) != 0U,
          (roles & 0x04U) != 0U, (roles & 0x08U) != 0U,
          (roles & 0x10U) != 0U, (roles & 0x20U) != 0U,
          (roles & 0x40U) != 0U }
    };
}

bool expect(const bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
    }
    return condition;
}

bool verify_weapon_action_policy_translation() {
    using namespace shadowrun::ghidra_conversion::scripting;
    struct Case {
        ScriptWeaponActionId id;
        std::uint8_t source_modifier;
        ScriptWeaponSkillGroup skill_group;
        std::int8_t difficulty_adjustment;
        bool targeting_assist;
    };
    // ROM 0x556C6..0x5573E indexes actor +0x6E by weapon item code - 1.
    // The code-8..10 branch adds three, prefers bit 4 over bit 5, then
    // applies bit 3; bit 0 gates the later Smartlink/goggles adjustment.
    constexpr std::array<Case, 4U> cases{{
        {ScriptWeaponActionId::streetline_special, 0x09U,
         ScriptWeaponSkillGroup::pistols, -1, true},
        {ScriptWeaponActionId::ak_97, 0x39U,
         ScriptWeaponSkillGroup::smgs, 0, true},
        {ScriptWeaponActionId::hk227_s, 0x29U,
         ScriptWeaponSkillGroup::smgs, -1, true},
        {ScriptWeaponActionId::allegiance, 0x01U,
         ScriptWeaponSkillGroup::shotguns, 0, true},
    }};
    for (const auto& test_case : cases) {
        const auto policy = script_weapon_action_policy(
            test_case.id, test_case.source_modifier);
        if (policy.skill_group != test_case.skill_group ||
            policy.difficulty_adjustment !=
                test_case.difficulty_adjustment ||
            policy.benefits_from_targeting_assist !=
                test_case.targeting_assist) {
            return expect(false,
                          "source weapon modifier did not become semantic action policy");
        }
    }
    return true;
}

bool verify_semantic_combat_inventory_translation() {
    using namespace shadowrun::ghidra_conversion::scripting;
    struct Case {
        std::uint8_t source_code;
        std::uint8_t value;
        std::string_view item_id;
        std::string_view property;
    };
    // Actor inventory values at +0x66..+0x75 are decoded by item identity:
    // weapon rounds, consumable uses, focus/talisman modifiers, and equipped
    // armor identity. Lua receives named item facts rather than source values.
    // ROM 0x1D649E gives the Lone Star detective item code 0x14/value 3 [C].
    constexpr std::array<Case, 8U> cases{{
        {8U, 21U, "ak_97", "loaded_rounds"},
        {19U, 10U, "fetish", "uses_remaining"},
        {20U, 3U, "maglock_passkey", "rating"},
        {24U, 2U, "power_focus", "sorcery_bonus"},
        {29U, 3U, "sleep_focus", "spell_action_bonus"},
        {39U, 4U, "protection_talisman", "rating"},
        {40U, 2U, "combat_sense_spell_lock", "command_bonus"},
        {47U, 4U, "vest_with_plates", ""},
    }};
    for (const auto& test_case : cases) {
        const auto item = script_combat_inventory_item(
            3U, test_case.source_code, test_case.value);
        if (!item.has_value() || item->slot != 3U ||
            item->item_id != test_case.item_id ||
            item->value_property != test_case.property ||
            item->value != (test_case.property.empty() ? 0U
                                                       : test_case.value) ||
            script_item_source_code_from_id(test_case.item_id) !=
                test_case.source_code) {
            std::cerr << "inventory mapping code="
                      << static_cast<unsigned>(test_case.source_code)
                      << " expected=" << test_case.item_id << "/"
                      << test_case.property << "/"
                      << static_cast<unsigned>(test_case.value);
            if (item.has_value()) {
                std::cerr << " actual=" << item->item_id << "/"
                          << item->value_property << "/"
                          << static_cast<unsigned>(item->value);
            } else {
                std::cerr << " actual=<invalid>";
            }
            std::cerr << '\n';
            return expect(false,
                          "source inventory state did not become a named item property");
        }
    }
    constexpr std::array<std::string_view, 7U> armor_ids{{
        "armor_vest", "armor_clothing", "armor_jacket",
        "vest_with_plates", "lined_duster", "light_combat_armor",
        "heavy_combat_armor",
    }};
    for (std::size_t index = 0U; index < armor_ids.size(); ++index) {
        const auto source_index = static_cast<std::uint8_t>(index + 1U);
        if (script_armor_item_id_from_source_index(source_index) !=
                armor_ids[index] ||
            script_armor_source_index_from_item_id(armor_ids[index]) !=
                source_index) {
            return expect(false,
                          "equipped armor selector did not resolve to its item identity");
        }
    }
    return expect(!script_combat_inventory_item(1U, 0U, 0U).has_value() &&
                      !script_combat_inventory_item(9U, 1U, 0U).has_value() &&
                      !script_item_source_code_from_id("not_an_item").has_value() &&
                      !script_armor_item_id_from_source_index(0U).has_value() &&
                      !script_armor_item_id_from_source_index(8U).has_value(),
                  "semantic inventory accepted an invalid source item");
}

bool verify_field_scene_mode_translation() {
    using namespace shadowrun::ghidra_conversion::scripting;
    struct Case {
        std::uint16_t source_word;
        ScriptFieldSceneMode scene_mode;
    };
    // ROM field-mode values are named in E.SceneMode. Keep invalid wider
    // words unknown instead of truncating them to a valid mode.
    constexpr std::array<Case, 5U> kCases{{
        {0U, ScriptFieldSceneMode::none},
        {1U, ScriptFieldSceneMode::street},
        {2U, ScriptFieldSceneMode::building},
        {3U, ScriptFieldSceneMode::cave},
        {0x0102U, ScriptFieldSceneMode::unknown},
    }};
    for (const auto& test_case : kCases) {
        if (script_field_scene_mode_from_source_word(test_case.source_word) !=
            test_case.scene_mode) {
            std::cerr << "FFDF40 semantic conversion mismatch for source word "
                      << test_case.source_word << '\n';
            return false;
        }
    }
    return true;
}

bool verify_package_run_status_translation() {
    using namespace shadowrun::ghidra_conversion::scripting;
    struct Case {
        std::int8_t source_result;
        std::string_view status_id;
    };
    constexpr std::array<Case, 5U> kCases{{
        {std::numeric_limits<std::int8_t>::min(), "handoff_due"},
        {-1, "handoff_due"},
        {0, "none"},
        {1, "payment_due"},
        {std::numeric_limits<std::int8_t>::max(), "payment_due"},
    }};
    for (const auto& test_case : kCases) {
        const auto status = script_package_run_status_from_source_result(
            test_case.source_result);
        if (script_package_run_status_id(status) != test_case.status_id) {
            std::cerr << "field result did not map to package-run state\n";
            return false;
        }
    }
    return true;
}

bool verify_actor_behavior_profile_translation() {
    using namespace shadowrun::ghidra_conversion::scripting;
    struct Case {
        std::uint8_t source_posture;
        ScriptActorEngagementPolicy engagement_policy;
        std::optional<ScriptActorApproachBand> approach_band;
    };
    // [C] ROM 0x13EF4/0x13F36/0x13F52 select patrol, runner-watch,
    // thresholded-engage, and engage behavior from +0x4D. ROM 0x13D84 indexes
    // 0x13E58: values 0-2 are far, 3-5 medium, and 6-8 close. Values above 8
    // retain the >4 combat branch but have no range-table entry.
    constexpr std::array<Case, 10U> cases{{
        {0U, ScriptActorEngagementPolicy::patrol,
         ScriptActorApproachBand::far},
        {1U, ScriptActorEngagementPolicy::patrol,
         ScriptActorApproachBand::far},
        {2U, ScriptActorEngagementPolicy::patrol,
         ScriptActorApproachBand::far},
        {3U, ScriptActorEngagementPolicy::watch_nearby_runner,
         ScriptActorApproachBand::medium},
        {4U, ScriptActorEngagementPolicy::engage_within_range,
         ScriptActorApproachBand::medium},
        {5U, ScriptActorEngagementPolicy::engage,
         ScriptActorApproachBand::medium},
        {6U, ScriptActorEngagementPolicy::engage,
         ScriptActorApproachBand::close},
        {7U, ScriptActorEngagementPolicy::engage,
         ScriptActorApproachBand::close},
        {8U, ScriptActorEngagementPolicy::engage,
         ScriptActorApproachBand::close},
        {9U, ScriptActorEngagementPolicy::engage, std::nullopt},
    }};
    for (const auto& test_case : cases) {
        const auto profile =
            script_actor_behavior_profile_from_source_posture(
                test_case.source_posture);
        if (profile.engagement_policy != test_case.engagement_policy ||
            profile.approach_band != test_case.approach_band) {
            std::cerr << "actor behavior conversion mismatch for source posture "
                      << static_cast<unsigned>(test_case.source_posture)
                      << '\n';
            return false;
        }
    }
    return true;
}

bool verify_posture_reduction_percent_translation() {
    using namespace shadowrun::ghidra_conversion::scripting;
    struct Case {
        std::uint8_t source_posture;
        std::uint16_t reduction_percent;
    };
    // [C] ROM 0x55F20 applies 25 percent per posture step. Include the full
    // byte range so the native fact remains arithmetically exact without
    // exposing the source byte to combat Lua.
    constexpr std::array<Case, 8U> cases{{
        {0U, 0U}, {1U, 25U}, {2U, 50U}, {3U, 75U},
        {4U, 100U}, {5U, 125U}, {8U, 200U}, {0xFFU, 6375U},
    }};
    for (const auto& test_case : cases) {
        const auto reduction_percent =
            script_posture_reduction_percent_from_source_value(
                test_case.source_posture);
        const auto restored_source_posture =
            script_source_posture_from_reduction_percent(
                reduction_percent);
        if (reduction_percent != test_case.reduction_percent ||
            restored_source_posture !=
                std::optional<std::uint8_t>{test_case.source_posture}) {
            std::cerr << "posture reduction conversion mismatch for source posture "
                      << static_cast<unsigned>(test_case.source_posture)
                      << '\n';
            return false;
        }
    }
    return expect(
        !script_source_posture_from_reduction_percent(1U).has_value() &&
            !script_source_posture_from_reduction_percent(6400U).has_value(),
        "invalid posture reduction percentage was accepted");
}

bool verify_combat_cyberware_translation() {
    using namespace shadowrun::ghidra_conversion::scripting;
    // ROM 0x55718..0x55726 and 0x55740..0x5574E read the named eye/link
    // capabilities. ROM 0x55D2C..0x55D86 selects the first bit in 5..8 as
    // melee strength bonus; 0x55DA2..0x55DBC selects spurs/razors and the
    // first bit in 9..11 as melee defense bonus. [C]
    for (std::uint32_t raw_flags = 0U; raw_flags <= 0xFFFFU; ++raw_flags) {
        const auto source_flags = static_cast<std::uint16_t>(raw_flags);
        ScriptCombatCyberware expected{};
        expected.cybereyes = (source_flags & 0x0002U) != 0U;
        expected.hand_razors = (source_flags & 0x0004U) != 0U;
        expected.spurs = (source_flags & 0x0008U) != 0U;
        expected.smartlink = (source_flags & 0x0010U) != 0U;
        for (std::uint8_t offset = 0U; offset < 4U; ++offset) {
            if ((source_flags & (std::uint16_t{1U} << (5U + offset))) != 0U) {
                expected.melee_strength_bonus =
                    static_cast<std::uint8_t>(offset + 1U);
                break;
            }
        }
        for (std::uint8_t offset = 0U; offset < 3U; ++offset) {
            if ((source_flags & (std::uint16_t{1U} << (9U + offset))) != 0U) {
                expected.melee_defense_bonus =
                    static_cast<std::uint8_t>(offset + 1U);
                break;
            }
        }
        const auto actual =
            script_combat_cyberware_from_source_flags(source_flags);
        if (actual.cybereyes != expected.cybereyes ||
            actual.hand_razors != expected.hand_razors ||
            actual.spurs != expected.spurs ||
            actual.smartlink != expected.smartlink ||
            actual.melee_strength_bonus != expected.melee_strength_bonus ||
            actual.melee_defense_bonus != expected.melee_defense_bonus) {
            std::cerr << "combat cyberware translation mismatch for source flags "
                      << raw_flags << '\n';
            return false;
        }
    }
    return true;
}

bool verify_combat_profile_trait_translation() {
    using namespace shadowrun::ghidra_conversion::scripting;
    // Combat keeps the exact selector outcomes, but the Lua contract receives
    // named rules. Exhaust every signed +0x9B race/state and unsigned +0x9B
    // class selector to guard the adapter against category drift. [C]
    for (int race = -128; race <= 127; ++race) {
        for (unsigned int class_code = 0U; class_code <= 0xFFU;
             ++class_code) {
            const auto race_value = static_cast<std::int8_t>(race);
            const auto class_value = static_cast<std::uint8_t>(class_code);
            const auto traits = script_combat_traits_from_source_values(
                race_value, class_value);
            const bool signed_class_at_most_one =
                class_code <= 1U || class_code >= 0x80U;
            if (traits.ignores_cover_condition_penalty !=
                    (race == 2 || race == 4) ||
                traits.adds_two_condition_difficulty !=
                    (class_code == 0x16U) ||
                traits.is_special_spell_target != (race == 0x17) ||
                traits.takes_fixed_meter_damage != (race < 0) ||
                traits.qualifies_for_party_support_bonus !=
                    signed_class_at_most_one ||
                traits.is_ghoul_bounty_target != (race == 0x42)) {
                std::cerr << "combat profile trait translation mismatch for race "
                          << race << " and class " << class_code << '\n';
                return false;
            }
        }
    }
    return true;
}

bool verify_spell_death_pose_exception_translation() {
    using shadowrun::ghidra_conversion::scripting::
        script_sprite_type_blocks_spell_death_pose;
    // ROM 0x51C8 compares sprite type +0x0E to 0xF before 0xB0AC. Lua gets
    // the named pose rule; the source selector ends at this adapter [C].
    return expect(
        script_sprite_type_blocks_spell_death_pose(0x000FU) &&
            !script_sprite_type_blocks_spell_death_pose(0x000CU) &&
            !script_sprite_type_blocks_spell_death_pose(0x0005U),
        "spell death pose source kind did not become the named host fact");
}

bool verify_actor_visual_profile_translation() {
    using shadowrun::ghidra_conversion::scripting::
        script_actor_visual_profile_id_from_source_type;
    using shadowrun::ghidra_conversion::scripting::
        script_source_type_from_actor_visual_profile_id;
    const auto profile = [](const std::uint16_t source_type) {
        return script_actor_visual_profile_id_from_source_type(source_type);
    };
    const auto hell_hound = profile(12U);
    const auto hit_spark = profile(1U);
    const bool source_to_named = expect(
        hell_hound.has_value() && *hell_hound == "hell_hound" &&
            hit_spark.has_value() && *hit_spark == "hit_spark" &&
            profile(4U) == "ork_bandersnatch" &&
            profile(15U) == "thon" && !profile(0U).has_value() &&
            !profile(2U).has_value() && !profile(16U).has_value(),
        "source sprite selectors did not resolve to named actor profiles");
    const bool named_to_source = expect(
        script_source_type_from_actor_visual_profile_id("hell_hound") ==
                12U &&
            script_source_type_from_actor_visual_profile_id(
                "pedestrian_rat_shaman") == 11U &&
            !script_source_type_from_actor_visual_profile_id(
                 "source_type_12").has_value(),
        "named actor profiles did not resolve back to native source records");
    return source_to_named && named_to_source;
}

bool verify_action_profile_option_translation() {
    using namespace shadowrun::ghidra_conversion::scripting;
    // ROM 0x55786 tests +0xDF bit 0; 0x557EE/0x55804 test bit 1. Every byte
    // value must become the two named choices seen by Lua. [C]
    for (std::uint32_t raw_flags = 0U; raw_flags <= 0xFFU; ++raw_flags) {
        const auto source_flags = static_cast<std::uint8_t>(raw_flags);
        const auto actual =
            script_combat_action_profile_options_from_source_flags(
                source_flags);
        if (actual.primary != ((raw_flags & 0x01U) != 0U) ||
            actual.secondary != ((raw_flags & 0x02U) != 0U)) {
            std::cerr << "action profile option translation mismatch for flags "
                      << raw_flags << '\n';
            return false;
        }
    }
    return true;
}

bool verify_mode_one_semantic_fact_translation() {
    using namespace shadowrun::ghidra_conversion::scripting;
    const std::array<std::pair<std::uint8_t,
                               ScriptSceneTenActivityVariant>, 5U>
        event_cases{{
            {0U, ScriptSceneTenActivityVariant::standard},
            {5U, ScriptSceneTenActivityVariant::standard},
            {6U, ScriptSceneTenActivityVariant::alternate},
            {7U, ScriptSceneTenActivityVariant::standard},
            {0xFFU, ScriptSceneTenActivityVariant::standard},
        }};
    for (const auto& [source_event, expected_variant] : event_cases) {
        if (script_scene_ten_activity_variant_from_source_event(source_event) !=
            expected_variant) {
            std::cerr << "FFFBF9 Scene-10 event did not become its named variant: "
                      << static_cast<unsigned>(source_event) << '\n';
            return false;
        }
    }

    const auto party_activity_ids =
        script_mode_one_activity_ids_present_from_source_markers(3U, 10U);
    const auto absent_party_activity_ids =
        script_mode_one_activity_ids_present_from_source_markers(0xFFU, 0U);
    return expect(
        party_activity_ids == std::vector<std::string>{
                                  "scene_10_event_6_script",
                                  "scene_15_script"} &&
            absent_party_activity_ids.empty(),
        "compact party markers did not become stable activity identities");
}

bool verify_conditional_actor_selector_permutations(
    shadowrun::ghidra_conversion::scripting::GameScriptRuntime& scripts) {
    using namespace shadowrun::ghidra_conversion::scripting;

    struct EffectIndexPair {
        std::optional<std::uint16_t> active;
        std::optional<std::uint16_t> selected;
    };
    constexpr std::array<std::string_view, 4> kOfferIds{{
        "", "package_recovery", "employee_recruitment", "bodyguard_escort",
    }};
    constexpr std::array<ScriptFieldSceneMode, 5> kSceneModes{{
        ScriptFieldSceneMode::none, ScriptFieldSceneMode::street,
        ScriptFieldSceneMode::building, ScriptFieldSceneMode::cave,
        ScriptFieldSceneMode::unknown,
    }};
    constexpr std::array<EffectIndexPair, 9> kEffectIndexPairs{{
        {std::nullopt, std::nullopt},
        {std::nullopt, std::uint16_t{0U}},
        {std::uint16_t{0U}, std::nullopt},
        {std::uint16_t{0U}, std::uint16_t{0U}},
        {std::uint16_t{0U}, std::uint16_t{1U}},
        {std::uint16_t{4U}, std::uint16_t{4U}},
        {std::uint16_t{4U}, std::uint16_t{0U}},
        {std::uint16_t{0x0100U}, std::uint16_t{0x0100U}},
        {std::uint16_t{0x0100U}, std::uint16_t{0U}},
    }};
    constexpr std::array<bool, 2> kBooleans{{false, true}};
    constexpr std::array<std::uint8_t, 3> kRetainedChoices{{0U, 1U, 2U}};
    constexpr std::array<std::uint16_t, 2> kRandomRolls{{0U, 1U}};

    const auto candidates = scripts.conditional_actor_candidates_for_scene(
        0x15U);
    if (!expect(candidates.has_value() && candidates->size() == 3U,
                "A800 permutation fixture lacks the Scene-21 source rows")) {
        return false;
    }
    std::array<std::string, 2> choice_list_ids{};
    for (std::uint8_t choice = 1U; choice <= 2U; ++choice) {
        const auto row = std::find_if(
            candidates->begin(), candidates->end(),
            [choice](const auto& candidate) {
                return candidate.choice == choice;
            });
        if (row == candidates->end()) {
            return expect(false,
                          "A800 permutation fixture lacks a reachable row");
        }
        choice_list_ids[choice - 1U] = row->candidate_id;
    }

    std::size_t random_calls = 0U;
    std::size_t invalid_random_bounds = 0U;
    const auto random_service = [&](const std::uint16_t roll) {
        return ScriptActorRandomBound{
            [&random_calls, &invalid_random_bounds, roll](
                const std::uint16_t bound) -> std::optional<std::uint16_t> {
                ++random_calls;
                if (bound != 2U) {
                    ++invalid_random_bounds;
                    return std::nullopt;
                }
                return roll;
            }};
    };

    std::size_t permutation_count = 0U;
    const auto variant_for_choice = [](const std::uint8_t choice) {
        using ScriptConditionalActorVariant =
            shadowrun::ghidra_conversion::scripting::ScriptConditionalActorVariant;
        return choice == 1U ? ScriptConditionalActorVariant::first
             : choice == 2U ? ScriptConditionalActorVariant::second
                            : ScriptConditionalActorVariant::none;
    };
    for (const bool world_effect_active : kBooleans) {
        for (const bool pending_world_effect : kBooleans) {
            for (const auto offer_id : kOfferIds) {
                for (const auto scene_mode : kSceneModes) {
                    for (const auto effect_indices : kEffectIndexPairs) {
                        for (const bool player_spawn_pending : kBooleans) {
                            for (const auto retained_choice :
                                 kRetainedChoices) {
                                for (const auto random_roll : kRandomRolls) {
                                    if (!scripts
                                             .reset_conditional_actor_selection()) {
                                        return expect(
                                            false,
                                            "A800 permutation reset failed");
                                    }

                                    if (retained_choice != 0U) {
                                        ScriptConditionalActorSelectionContext
                                            seed_context{};
                                        seed_context.active_offer_id =
                                            "employee_recruitment";
                                        seed_context.scene_mode =
                                            ScriptFieldSceneMode::building;
                                        const auto seeded =
                                            scripts.resolve_conditional_actor_selection(
                                                0x15U, seed_context,
                                                random_service(
                                                    static_cast<std::uint16_t>(
                                                        retained_choice - 1U)));
                                        if (!seeded.has_value() ||
                                            seeded->kind !=
                                                ScriptConditionalActorSelectionKind::none ||
                                            seeded->selection_variant !=
                                                variant_for_choice(
                                                    retained_choice) ||
                                            !seeded->choice_changed) {
                                            std::cerr
                                                << "A800 permutation could not seed retained choice "
                                                << static_cast<unsigned>(
                                                       retained_choice)
                                                << '\n';
                                            return false;
                                        }
                                    }

                                    ScriptConditionalActorSelectionContext
                                        context{};
                                    if (world_effect_active) {
                                        context.activity_state =
                                            effect_indices.active ==
                                                    std::optional<std::uint16_t>{4U}
                                                ? ScriptSceneActivityState::story_interaction_active
                                                : ScriptSceneActivityState::other_activity_active;
                                    } else if (pending_world_effect) {
                                        context.activity_state =
                                            ScriptSceneActivityState::queued_activity;
                                    }
                                    if (!offer_id.empty()) {
                                        context.active_offer_id =
                                            std::string(offer_id);
                                    }
                                    context.scene_mode = scene_mode;
                                    context.recruitment_encounter_ready =
                                        effect_indices.active.has_value() &&
                                        effect_indices.selected.has_value() &&
                                        effect_indices.active ==
                                            effect_indices.selected &&
                                        !player_spawn_pending;

                                    const auto calls_before = random_calls;
                                    const auto selection =
                                        scripts.resolve_conditional_actor_selection(
                                            0x15U, context,
                                            random_service(random_roll));

                                    const bool is_employee_recruitment =
                                        offer_id == "employee_recruitment";
                                    const bool should_sample =
                                        !world_effect_active &&
                                        !pending_world_effect &&
                                        is_employee_recruitment &&
                                        scene_mode ==
                                            ScriptFieldSceneMode::building &&
                                        retained_choice == 0U;
                                    const auto expected_variant =
                                        should_sample
                                            ? variant_for_choice(
                                                  static_cast<std::uint8_t>(
                                                      random_roll + 1U))
                                            : variant_for_choice(retained_choice);

                                    auto expected_kind =
                                        ScriptConditionalActorSelectionKind::none;
                                    std::string expected_list_id;
                                    if (world_effect_active) {
                                        if (effect_indices.active ==
                                            std::optional<std::uint16_t>{4U}) {
                                            expected_kind =
                                                ScriptConditionalActorSelectionKind::story_contact;
                                            expected_list_id =
                                                "scene_34_story_contact";
                                        }
                                    } else if (pending_world_effect) {
                                        expected_kind =
                                            ScriptConditionalActorSelectionKind::pending_world_activity;
                                        expected_list_id =
                                            "scene_20_ilene_activity";
                                    } else if (is_employee_recruitment &&
                                               scene_mode ==
                                                   ScriptFieldSceneMode::building &&
                                               effect_indices.active.has_value() &&
                                               effect_indices.active ==
                                                   effect_indices.selected &&
                                               !player_spawn_pending) {
                                        expected_kind =
                                            ScriptConditionalActorSelectionKind::random_pedestrian;
                                        expected_list_id = choice_list_ids[
                                            static_cast<std::size_t>(
                                                expected_variant ==
                                                        ScriptConditionalActorVariant::second
                                                    ? 1U
                                                    : 0U)];
                                    }

                                    const auto expected_test_random_calls =
                                        should_sample ? 1U : 0U;
                                    ++permutation_count;
                                    if (!selection.has_value() ||
                                        selection->kind != expected_kind ||
                                        selection->selection_id !=
                                            expected_list_id ||
                                        selection->selection_variant !=
                                            expected_variant ||
                                        selection->choice_changed !=
                                            should_sample ||
                                        random_calls - calls_before !=
                                            expected_test_random_calls ||
                                        invalid_random_bounds != 0U) {
                                        std::cerr
                                            << "A800 source-gate permutation failed: active="
                                            << world_effect_active
                                            << " pending="
                                            << pending_world_effect
                                            << " active-offer="
                                            << (offer_id.empty()
                                                    ? "none"
                                                    : std::string(offer_id))
                                            << " scene-mode="
                                            << static_cast<unsigned>(scene_mode)
                                            << " active-index="
                                            << (effect_indices.active.has_value()
                                                    ? std::to_string(
                                                          *effect_indices.active)
                                                    : "nil")
                                            << " selected-index="
                                            << (effect_indices.selected.has_value()
                                                    ? std::to_string(
                                                          *effect_indices.selected)
                                                    : "nil")
                                            << " player-spawn="
                                            << player_spawn_pending
                                            << " retained-choice="
                                            << static_cast<unsigned>(
                                                   retained_choice)
                                            << " roll=" << random_roll << '\n';
                                        return false;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    if (!scripts.reset_conditional_actor_selection()) {
        return expect(false, "A800 permutation final reset failed");
    }
    std::cout << "a800_source_gate_permutations=" << permutation_count
              << " random_calls=" << random_calls << '\n';
    return expect(permutation_count == 8'640U &&
                      invalid_random_bounds == 0U,
                  "A800 source-gate permutation count mismatch");
}

bool verify_mode_one_activities(
    shadowrun::ghidra_conversion::scripting::GameScriptRuntime& scripts) {
    using namespace shadowrun::ghidra_conversion::scripting;

    struct Case {
        std::uint16_t scene;
        std::uint8_t event_code;
        std::uint32_t world_flags;
        std::uint8_t primary_marker;
        std::uint8_t secondary_marker;
        bool pending_activity;
        std::uint16_t source_mode_word;
        std::uint32_t expected_list;
    };
    // US ROM 0x1684C uses 0xEEFE plus one for the runner-marker exclusion,
    // 0x16FD4 for scenes 11-19, and the two direct scene-10 pointers at
    // 0x16912/0x16928. Story gates are FFFC1E bits 19/29 at 0x168CE-0x168EA.
    constexpr std::array<Case, 22U> kCases{{
        {10U, 6U, 0U, 0xFFU, 0xFFU, false, 1U, 0x17018U},
        {10U, 6U, 0U, 3U, 0xFFU, false, 1U, 0U},
        {10U, 6U, 0U, 0xFFU, 3U, false, 1U, 0U},
        {10U, 5U, 0U, 0xFFU, 0xFFU, false, 1U, 0x17034U},
        {10U, 5U, 0U, 5U, 0xFFU, false, 1U, 0U},
        {11U, 0U, 0U, 0xFFU, 0xFFU, false, 1U, 0x17050U},
        {11U, 0U, 0U, 2U, 0xFFU, false, 1U, 0U},
        {12U, 0U, 0U, 0xFFU, 0xFFU, false, 1U, 0U},
        {13U, 0U, 0U, 0xFFU, 0xFFU, false, 1U, 0U},
        {13U, 0U, (1U << 19U), 0xFFU, 0xFFU, false, 1U, 0x1706CU},
        {13U, 0U, (1U << 19U), 7U, 0xFFU, false, 1U, 0U},
        {14U, 0U, 0U, 0xFFU, 0xFFU, false, 1U, 0x17088U},
        {15U, 0U, 0U, 0xFFU, 0xFFU, false, 1U, 0U},
        {15U, 0U, (1U << 29U), 0xFFU, 0xFFU, false, 1U, 0x170A2U},
        {15U, 0U, (1U << 29U), 0xFFU, 10U, false, 1U, 0U},
        {16U, 0U, 0U, 0xFFU, 0xFFU, false, 1U, 0x170BCU},
        {17U, 0U, 0U, 0xFFU, 0xFFU, false, 1U, 0x170D8U},
        {18U, 0U, 0U, 0xFFU, 0xFFU, false, 1U, 0x170F4U},
        {19U, 0U, 0U, 0xFFU, 0xFFU, false, 1U, 0x16FFCU},
        {13U, 0U, (1U << 19U), 0xFFU, 0xFFU, true, 1U, 0U},
        {13U, 0U, (1U << 19U), 0xFFU, 0xFFU, false, 2U, 0U},
        {9U, 0U, 0U, 0xFFU, 0xFFU, false, 1U, 0U},
    }};
    std::size_t random_calls = 0U;
    const ScriptActorRandomBound no_random = [&random_calls](
        const std::uint16_t) -> std::optional<std::uint16_t> {
        ++random_calls;
        return std::nullopt;
    };
    constexpr std::array<std::pair<std::uint32_t, std::string_view>, 10U>
        kListIds{{
            {0x17018U, "scene_10_event_6_script"},
            {0x17034U, "scene_10_default_script"},
            {0x17050U, "scene_11_script"},
            {0x1706CU, "scene_13_ilene_gate_script"},
            {0x17088U, "scene_14_script"},
            {0x170A2U, "scene_15_script"},
            {0x170BCU, "scene_16_script"},
            {0x170D8U, "scene_17_script"},
            {0x170F4U, "scene_18_script"},
            {0x16FFCU, "scene_19_script"},
        }};

    for (const auto& test_case : kCases) {
        ScriptConditionalActorSelectionContext facts{};
        facts.scene_mode = script_field_scene_mode_from_source_word(
            test_case.source_mode_word);
        facts.scene_ten_activity_variant =
            script_scene_ten_activity_variant_from_source_event(
                test_case.event_code);
        if ((test_case.world_flags & (1U << 19U)) != 0U) {
            facts.completed_story_facts.emplace_back("ilene_met");
        }
        if ((test_case.world_flags & (1U << 29U)) != 0U) {
            facts.completed_story_facts.emplace_back("heart_delivered");
        }
        facts.party_present_activity_ids =
            script_mode_one_activity_ids_present_from_source_markers(
                test_case.primary_marker, test_case.secondary_marker);
        if (test_case.pending_activity) {
            facts.activity_state =
                ScriptSceneActivityState::actors_being_installed;
        }
        std::string expected_list_id;
        if (test_case.expected_list != 0U) {
            const auto expected_row = std::find_if(
                kListIds.begin(), kListIds.end(), [&test_case](const auto& row) {
                    return row.first == test_case.expected_list;
                });
            if (expected_row == kListIds.end()) {
                return expect(false,
                              "mode-one expected list lacks a semantic id");
            }
            expected_list_id = expected_row->second;
        }
        const auto selection = scripts.resolve_conditional_actor_selection(
            test_case.scene, facts, no_random);
        const auto expected_kind = test_case.expected_list == 0U
            ? ScriptConditionalActorSelectionKind::none
            : ScriptConditionalActorSelectionKind::mode_one_world_activity;
        if (!expect(selection.has_value() &&
                        selection->kind == expected_kind &&
                        selection->selection_id == expected_list_id &&
                        !selection->choice_changed,
                    "0x1684C mode-one actor-list gate mismatch")) {
            std::cerr << "scene=" << test_case.scene
                      << " event=" << static_cast<unsigned>(
                             test_case.event_code)
                      << " flags=0x" << std::hex << test_case.world_flags
                      << " markers=" << static_cast<unsigned>(
                             test_case.primary_marker)
                      << ',' << static_cast<unsigned>(
                             test_case.secondary_marker)
                      << " pending=" << test_case.pending_activity
                      << " source-mode-word=" << test_case.source_mode_word
                      << " expected_list=0x" << test_case.expected_list
                      << " failure=" << scripts.failure() << std::dec << '\n';
            return false;
        }
        if (test_case.expected_list != 0U) {
            const auto actors = scripts.world_activity_actors_for_activity_id(
                test_case.scene, expected_list_id);
            if (!expect(actors.has_value() && actors->size() == 1U &&
                            actors->front().activity_id == expected_list_id &&
                            actors->front().instance_id.rfind(
                                "field_activity_", 0U) == 0U,
                        "0x16FD4 selected list lacks its extracted actor")) {
                std::cerr << "scene=" << test_case.scene
                          << " list=0x" << std::hex
                          << test_case.expected_list << " failure="
                          << scripts.failure() << std::dec << '\n';
                return false;
            }
        }
    }
    return expect(random_calls == 0U,
                  "0x1684C mode-one selector consumed source randomness");
}

bool verify_dynamic_run_module(const std::filesystem::path& source_directory,
                               const std::filesystem::path& dialogue_text) {
    using namespace shadowrun::ghidra_conversion::scripting;

    std::error_code error;
    const auto unique_suffix = std::chrono::steady_clock::now()
                                   .time_since_epoch()
                                   .count();
    const auto temporary_directory =
        std::filesystem::temp_directory_path(error) /
        ("shadowrun_dynamic_run_" + std::to_string(unique_suffix));
    if (error || !std::filesystem::create_directories(
                     temporary_directory, error) || error) {
        return expect(false, "could not create temporary Lua run package");
    }
    struct RemoveTemporaryDirectory {
        std::filesystem::path path;
        ~RemoveTemporaryDirectory() {
            std::error_code cleanup_error;
            std::filesystem::remove_all(path, cleanup_error);
        }
    } cleanup{temporary_directory};

    for (std::filesystem::recursive_directory_iterator iterator(
             source_directory, error),
         end;
         !error && iterator != end; iterator.increment(error)) {
        if (iterator->is_regular_file(error) &&
            iterator->path().extension() == ".lua") {
            const auto relative_path =
                iterator->path().lexically_relative(source_directory);
            const auto destination = temporary_directory / relative_path;
            std::filesystem::create_directories(destination.parent_path(),
                                                error);
            if (error) {
                return expect(false,
                              "could not create nested Lua module directory");
            }
            std::filesystem::copy_file(
                iterator->path(), destination,
                std::filesystem::copy_options::overwrite_existing, error);
            if (error) {
                return expect(false,
                              "could not copy Lua modules to temporary package");
            }
        }
    }
    if (error) {
        return expect(false, "could not enumerate Lua modules for plugin test");
    }

    std::filesystem::create_directories(temporary_directory / "data", error);
    if (error) {
        return expect(false, "could not create nested Lua probe module");
    }
    {
        std::ofstream module(temporary_directory / "data" / "probe.lua",
                            std::ios::binary);
        module << "local E = require('enums')\n"
                  "local Probe = {}\n"
                  "Probe.__index = Probe\n"
                  "setmetatable(Probe, { __call = function(_, value)\n"
                  "  return setmetatable({ value = value, posture = E.Posture.NEUTRAL }, Probe)\n"
                  "end })\n"
                  "local M = {}\n"
                  "function M.verify()\n"
                  "  local instance = Probe(13)\n"
                  "  return require('data.probe') == M and instance.value == 13 and\n"
                  "         instance.posture == E.Posture.NEUTRAL\n"
                  "end\n"
                  "return M\n";
        if (!module) {
            return expect(false, "could not write nested Lua probe module");
        }
    }
    {
        std::ofstream module(temporary_directory / "data" / "cycle.lua",
                             std::ios::binary);
        module << "return require('data.cycle')\n";
        if (!module) {
            return expect(false, "could not write circular Lua probe module");
        }
    }

    {
        std::ofstream plugin(temporary_directory / "run_dynamic_probe.lua",
                             std::ios::binary);
        // [H] The target-resistance mapping is preserved from the existing
        // gameplay model; only the Lua-facing byte selector is replaced by a
        // semantic attribute. Its source callback remains open for tracing.
        plugin << "local Probe = { new_game_weight = 1,\n"
                  "  new_game_payment = { base_payment = 40, negotiation_scale = 1 } }\n"
                  "function Probe.prepare_offer(contact_id)\n"
                  "  local offer = game.modules.run_support.new_offer(\n"
                  "    'dynamic_probe', 'test', 'probe', 'probe_complete')\n"
                  "  offer.contact_id = contact_id\n"
                  "  game.runs.registry.current_offer = offer\n"
                  "  return offer.id\n"
                  "end\n"
                  "function Probe.present_offer() return 'probe_presented' end\n"
                  "function Probe.module_probe()\n"
                  "  local module_ok = require('data.probe').verify()\n"
                  "  local items = require('items')\n"
                  "  local records = require('data.items').by_id\n"
                  "  local weapons = require('data.weapons')\n"
                  "  local accessories = require('data.accessories').by_id\n"
                  "  local profiles = require('data.actor_profiles').by_id\n"
                  "  local spell_data = require('data.spells').by_id\n"
                  "  local magic = require('magic')\n"
                  "  if weapons.get(6) ~= nil then return 'numeric_weapon_lookup_leaked_into_lua' end\n"
                  "  if items.by_code ~= nil then return 'numeric_item_lookup_leaked_into_lua' end\n"
                  "  for code = 1, 50 do\n"
                  "    local item = items.catalog[code]\n"
                  "    local definition = item and records[item.id] or nil\n"
                  "    local range = item and item.target_motion_range or nil\n"
                  "    if item == nil or definition == nil or item.code ~= nil or\n"
                  "       item.id ~= definition.id or\n"
                  "       item.source_record ~= nil or\n"
                  "       definition.b24 ~= nil or definition.b25 ~= nil or\n"
                  "       definition.b26 ~= nil or definition.b27 ~= nil or\n"
                  "       definition.icon ~= nil or definition.detail_pointer ~= nil or\n"
                  "       type(range) ~= 'table' or\n"
                  "       range.minimum_distance ~= (code == 43 and 1600 or 1280) or\n"
                  "       range.maximum_distance ~= (code == 43 and 2240 or 1600) then return 'semantic_item_catalog_mismatch' end\n"
                  "    if code >= 41 and code <= 43 then\n"
                  "      if item.pricing ~= nil or definition.purchase_base ~= nil or item.spell_action_modifiers ~= definition.totem_spell_modifiers then return 'totem_semantic_record_mismatch' end\n"
                  "    elseif item.pricing == nil or item.pricing.purchase_base ~= definition.purchase_base then return 'item_purchase_price_mismatch' end\n"
                  "    if item.detail ~= nil or definition.detail ~= nil then return 'unverified_static_item_detail_leaked_into_catalog' end\n"
                  "    if code <= 15 then\n"
                  "      local template = weapons.get(item.id)\n"
                  "      if template == nil or template.id ~= item.id or\n"
                  "         template.purchase_base ~= definition.purchase_base then return 'weapon_definition_mismatch' end\n"
                  "      if code <= 12 and (item.weapon == nil or\n"
                  "         item.weapon.magazine_capacity ~= template.magazine_capacity or\n"
                  "         item.weapon.damage_effect ~= template.damage_effect or\n"
                  "         item.weapon.damage_bar_index ~= nil or\n"
                  "         template.damage_bar_index ~= nil or\n"
                  "         template.source_action.effect_table_index ~= nil or\n"
                  "         item.weapon.rounds_per_action ~= template.rounds_per_shot) then return 'firearm_host_view_mismatch' end\n"
                  "    end\n"
                  "    if item.armor ~= nil and\n"
                  "       (definition.armor == nil or\n"
                  "        item.armor.primary_modifier ~= definition.armor.primary_modifier or\n"
                  "        item.armor.secondary_modifier ~= definition.armor.secondary_modifier) then return 'armor_definition_mismatch' end\n"
                  "  end\n"
                  "  local spell_ids = { 'flame_dart', 'flame_bolt', 'hellblast', 'invisibility', 'sleep', 'stink', 'super_barrier', 'mana_zap', 'mana_blast', 'mana_storm', 'rockskin', 'heal_wounds', 'confusion', 'barrier' }\n"
                  "  local focus_ids = { 'flame_dart_focus', 'flame_bolt_focus', 'hellblast_focus', 'invisibility_focus', 'sleep_focus', 'stink_focus', 'supr_barrier_focus', 'mana_zap_focus', 'mana_blast_focus', 'mana_storm_focus', 'rockskin_focus', 'heal_wounds_focus', 'confusion_focus', 'barrier_focus' }\n"
                  "  local target_attributes = { 'body', 'body', 'body', 'body', 'willpower', 'willpower', 'body', 'willpower', 'willpower', 'willpower', 'body', 'body', 'willpower', 'body' }\n"
                  "  local spell_ranges = { flame_dart = { 1280, 1600 }, flame_bolt = { 1280, 1600 }, hellblast = { 1280, 1600 }, invisibility = { 1280, 1600 }, super_barrier = { 1280, 1600 }, rockskin = { 1280, 1600 }, heal_wounds = { 1280, 1600 }, barrier = { 1280, 1600 } }\n"
                  "  for code = 1, 14 do\n"
                  "    local spell_id = spell_ids[code]\n"
                  "    local definition = magic.spell_action_definition(spell_id)\n"
                  "    local motion_range = magic.target_motion_range(spell_id)\n"
                  "    local spell = spell_data[spell_id]\n"
                  "    if definition == nil or spell == nil then return 'spell_definition_missing' end\n"
                  "    if magic.spell_action_definition(code) ~= nil then return 'numeric_spell_lookup_available' end\n"
                  "    if magic.target_motion_range(code) ~= nil then return 'numeric_spell_range_available' end\n"
                  "    local expected_range = spell_ranges[spell_id]\n"
                  "    if expected_range == nil then\n"
                  "      if motion_range ~= nil then return 'unexpected_spell_motion_range' end\n"
                  "    elseif type(motion_range) ~= 'table' or motion_range.minimum_distance ~= expected_range[1] or motion_range.maximum_distance ~= expected_range[2] then return 'spell_motion_range_mismatch' end\n"
                  "    if definition.spell_id ~= spell_id or definition.focus_item_id ~= focus_ids[code] then return 'spell_identity_or_focus_mismatch' end\n"
                  "    if definition.target_resistance_attribute ~= target_attributes[code] then return 'spell_resistance_attribute_mismatch' end\n"
                  "    if definition.attribute_selector ~= nil or definition.effect_table_index ~= nil then return 'spell_source_selector_leaked' end\n"
                  "    if definition.availability ~= nil or definition.row_index ~= nil then return 'spell_source_row_leaked' end\n"
                  "    if type(spell.base_drain) ~= 'number' or type(spell.force_drain_modifier) ~= 'number' then return 'spell_drain_missing' end\n"
                  "    if spell.type ~= nil or spell.uses_damage_profile ~= nil or spell.totem_modifier_applies ~= nil or spell.flag27 ~= nil or spell.totem_category ~= nil or spell.icon ~= nil or spell.description ~= nil then return 'spell_source_fields_leaked' end\n"
                  "    if code == 14 and (definition.spell_id ~= 'barrier' or definition.difficulty_modifier ~= 2 or definition.base_effect ~= 3 or definition.target_effect ~= 0 or definition.target_resistance_attribute ~= 'body') then return 'barrier_semantic_action_profile_mismatch' end\n"
                  "  end\n"
                  "  for id = 0, 5 do\n"
                  "    local accessory = accessories[id]\n"
                  "    if accessory == nil or accessory.id ~= id or\n"
                  "       type(accessory:base_price(0)) ~= 'number' or\n"
                  "       type(accessory:base_price(1)) ~= 'number' or\n"
                  "       type(accessory:base_price(2)) ~= 'number' then return 'accessory_price_record_mismatch' end\n"
                  "  end\n"
                  "  if profiles['corp_guard_k05_item06'] == nil or profiles['corp_guard_k05_item06'].action_code ~= nil or\n"
                  "     profiles['corp_guard_k05_item06']:weapon_record() ~= weapons.get('max_power') then return 'actor_weapon_profile_mismatch' end\n"
                  "  local safe = pcall(require, '..')\n"
                  "  local cycle = pcall(require, 'data.cycle')\n"
                  "  return module_ok and not safe and not cycle and 'module_catalog_ok' or 'module_probe_failed'\n"
                  "end\n"
                  "return Probe\n";
        if (!plugin) {
            return expect(false, "could not write temporary Lua run module");
        }
    }

    GameScriptRuntime extensible_scripts;
    if (!extensible_scripts.load_package(temporary_directory,
                                        dialogue_text,
                                        source_directory.parent_path() /
                                            "dialogue")) {
        std::cerr << extensible_scripts.failure() << '\n';
        return expect(false, "temporary Lua run package did not load");
    }
    const auto run_ids =
        extensible_scripts.string_list("run_registry", "available_run_ids");
    const std::vector<std::string> expected_run_ids{
        "bodyguard_escort", "dynamic_probe", "employee_recruitment",
        "gang_contract", "ghoul_bounty", "matrix_objective",
        "package_delivery", "package_recovery"};
    if (!expect(run_ids.has_value() && *run_ids == expected_run_ids,
                "new run module was not discovered from the Lua package")) {
        return false;
    }

    auto selection = extensible_scripts.start_task(
        "run_registry", "prepare_new_game_offer");
    if (!expect(selection.status ==
                    ScriptTaskStep::Status::awaiting_native_operation &&
                    selection.operation.has_value() &&
                    selection.operation->service_id == "random.bounded_9",
                "Lua extension weight was not added to the offer pool")) {
        return false;
    }
    selection = extensible_scripts.complete_native_service_result("roll_8");
    const auto module_probe = extensible_scripts.call_string(
        "run_dynamic_probe", "module_probe");
    if (!module_probe.has_value() ||
        *module_probe != "module_catalog_ok") {
        std::cerr << "module probe result: "
                  << module_probe.value_or("<no string result>") << "; "
                  << extensible_scripts.failure() << '\n';
    }
    return expect(selection.status == ScriptTaskStep::Status::completed &&
                      selection.result_id ==
                          std::optional<std::string>{"dynamic_probe"} &&
                      extensible_scripts.call_string(
                          "run_registry", "current_offer_id") ==
                          std::optional<std::string>{"dynamic_probe"} &&
                      extensible_scripts.call_string(
                          "run_dynamic_probe", "present_offer") ==
                          std::optional<std::string>{"probe_presented"} &&
                      module_probe == std::optional<std::string>{
                                          "module_catalog_ok"},
                  "new Lua run was not selected and dispatched independently");
}

bool verify_package_delivery_field_events(
    const std::filesystem::path& script_directory,
    const std::filesystem::path& dialogue_text) {
    using namespace shadowrun::ghidra_conversion::scripting;

    GameScriptRuntime scripts;
    if (!scripts.load_package(script_directory, dialogue_text)) {
        std::cerr << scripts.failure() << '\n';
        return expect(false, "run event Lua package did not load");
    }
    scripts.set_location_context(
        "building", "jump_house", "gunderson.jump_house", "gunderson");

    auto task = scripts.start_task("run_registry", "prepare_new_game_offer");
    if (!expect(task.operation.has_value() &&
                    task.operation->service_id == "random.bounded_8",
                "package event fixture did not start from the source offer pool")) {
        return false;
    }
    task = scripts.complete_native_service_result("roll_2");
    if (!expect(task.operation.has_value() &&
                    task.operation->service_id == "runner.negotiation_skill",
                "package offer skipped the source Negotiation lookup")) {
        return false;
    }
    task = scripts.complete_native_service_result("skill_3");
    task = scripts.complete_native_service_result("roll_2");
    if (!expect(task.operation.has_value() &&
                    task.operation->service_id == "random.bounded_10",
                "package offer skipped the source origin-location roll")) {
        return false;
    }
    task = scripts.complete_native_service_result("roll_4");
    if (!expect(task.operation.has_value() &&
                    task.operation->service_id == "random.bounded_12",
                "package offer skipped the source client roll")) {
        return false;
    }
    task = scripts.complete_native_service_result("roll_0");
    if (!expect(task.operation.has_value() &&
                    task.operation->service_id == "random.bounded_10",
                "package offer skipped the source destination-location roll")) {
        return false;
    }
    task = scripts.complete_native_service_result("roll_5");
    const auto route = scripts.string_map(
        "run_registry", "current_route_ids");
    const auto payment = scripts.string_map(
        "run_registry", "current_payment_values");
    if (!expect(task.status == ScriptTaskStep::Status::completed &&
                    task.result_id ==
                        std::optional<std::string>{"package_delivery"} &&
                    !scripts.active_run_offer_variant_id().has_value() &&
                    route.has_value() &&
                    route->at("origin_region") == "redmond_barrens" &&
                    route->at("origin_location") == "jump_house" &&
                    route->at("destination_region") == "redmond_barrens" &&
                    route->at("destination_location") == "jackals_lantern" &&
                    payment.has_value() &&
                    payment->at("negotiated_amount") == "45" &&
                    payment->at("runner_progress_delta") == "1",
                "package event fixture does not match its selected ROM offer")) {
        return false;
    }

    task = scripts.start_task("run_package_delivery", "present_offer");
    if (!expect(task.operation.has_value() &&
                    task.operation->type == ScriptNativeOperation::Type::ui_say,
                "package offer did not present its source-derived description")) {
        return false;
    }
    task = scripts.complete_native_operation(true);
    if (!expect(task.operation.has_value() &&
                    task.operation->type == ScriptNativeOperation::Type::ui_menu,
                "package offer did not open the acceptance prompt")) {
        return false;
    }
    task = scripts.complete_native_menu_choice("yes");
    if (!expect(task.operation.has_value() &&
                    task.operation->type == ScriptNativeOperation::Type::ui_say,
                "accepted package offer did not run its confirmation dialogue")) {
        return false;
    }
    task = scripts.complete_native_operation(true);
    if (!expect(task.status == ScriptTaskStep::Status::completed &&
                    task.result_id == std::optional<std::string>{"accepted"} &&
                    scripts.active_run_id() ==
                        std::optional<std::string>{"package_delivery"},
                "package offer did not become an active run after acceptance")) {
        return false;
    }
    if (!expect(scripts.active_run_offer_variant_id() ==
                    std::optional<std::string>{"package_delivery"},
                "active run did not preserve its semantic offer variant")) {
        return false;
    }

    const auto before_origin =
        scripts.resolve_active_run_field_event("jackals_lantern");
    const auto origin = scripts.resolve_active_run_field_event("jump_house");
    const auto between =
        scripts.resolve_active_run_field_event("boris_greenhouse");
    const auto destination =
        scripts.resolve_active_run_field_event("jackals_lantern");
    const auto after_completion =
        scripts.resolve_active_run_field_event("jackals_lantern");
    return expect(
        before_origin.has_value() &&
            before_origin->action == ScriptRunFieldEventAction::no_action &&
            origin.has_value() &&
            origin->action ==
                ScriptRunFieldEventAction::objective_advanced &&
            origin->run_id == "package_delivery" && between.has_value() &&
            between->action == ScriptRunFieldEventAction::no_action &&
            destination.has_value() &&
            destination->action == ScriptRunFieldEventAction::completed &&
            destination->run_id == "package_delivery" &&
            destination->reward_nuyen == 45U &&
            destination->runner_progress_delta == 1U &&
            after_completion.has_value() &&
            after_completion->action ==
                ScriptRunFieldEventAction::no_action &&
            scripts.call_string("run_registry", "active_run_id") ==
                std::optional<std::string>{"none"} &&
            scripts.call_string(
                "run_registry", "last_completed_offer_id") ==
                std::optional<std::string>{"package_delivery"} &&
            !scripts.active_run_id().has_value() &&
            !scripts.active_run_offer_variant_id().has_value(),
        "package run did not collect at origin, pay once at destination, and clear");
}

bool verify_world_activity_extraction_result_pages(
    shadowrun::ghidra_conversion::scripting::GameScriptRuntime& scripts,
    bool escalation_expected);

bool verify_accepted_employee_offer_variant_reaches_a800(
    const std::filesystem::path& script_directory,
    const std::filesystem::path& dialogue_text,
    const std::string_view location_id,
    const std::string_view text_profile,
    const std::string_view speaker_id,
    const shadowrun::ghidra_conversion::scripting::ScriptFieldModeContext
        field_context,
    const std::string_view first_visit_fact,
    const std::string_view expected_payment_bound,
    const std::optional<std::string_view> expected_target_bound,
    const std::string_view expected_variant_id,
    const std::uint16_t a800_roll) {
    using namespace shadowrun::ghidra_conversion;
    using namespace shadowrun::ghidra_conversion::scripting;

    GameScriptRuntime scripts;
    if (!scripts.load_package(script_directory, dialogue_text)) {
        std::cerr << scripts.failure() << '\n';
        return expect(false,
                      "could not load an Employee Recruitment variant offer");
    }
    scripts.set_story_state({{std::string(first_visit_fact), true}});
    scripts.set_location_context(
        "building", location_id, text_profile, speaker_id);
    scripts.set_field_mode_context(field_context);

    // [C] The selected F3EBC rows use distinct employee target pools. The
    // runtime carries their semantic variant names through A800 policy.
    auto task = scripts.start_task("johnson", "interaction");
    if (!expect(task.operation.has_value() &&
                    task.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    task.operation->menu.has_value() &&
                    task.operation->menu->id == "opening",
                "Employee Recruitment variant did not open Johnson's menu")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    task = scripts.complete_native_menu_choice("work");
    if (!expect(task.operation.has_value() &&
                    task.operation->type == ScriptNativeOperation::Type::ui_say,
                "Johnson work choice skipped the run-offer preamble")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    task = scripts.complete_native_operation(true);
    if (!expect(task.operation.has_value() &&
                    task.operation->service_id == "random.bounded_8",
                "Johnson did not select from the eight source offer rows")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    task = scripts.complete_native_service_result("roll_4");
    if (!expect(task.operation.has_value() &&
                    task.operation->service_id == "runner.negotiation_skill",
                "selected Employee Recruitment row skipped Negotiation")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    task = scripts.complete_native_service_result("skill_3");
    if (!expect(task.operation.has_value() &&
                    task.operation->service_id ==
                        std::string(expected_payment_bound),
                "variant Negotiation bound did not follow its F3EBC row")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    task = scripts.complete_native_service_result("roll_0");
    if (expected_target_bound.has_value()) {
        if (!expect(task.operation.has_value() &&
                        task.operation->service_id ==
                            std::string(*expected_target_bound),
                    "two-site initializer skipped its source target draw")) {
            std::cerr << scripts.failure() << '\n';
            return false;
        }
        task = scripts.complete_native_service_result("roll_0");
    }
    if (!expect(task.operation.has_value() &&
                    task.operation->service_id == "random.bounded_12",
                "Employee Recruitment row skipped its client-name draw")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    task = scripts.complete_native_service_result("roll_0");
    if (!expect(task.operation.has_value() &&
                    task.operation->type == ScriptNativeOperation::Type::ui_say,
                "Employee Recruitment variant did not present its offer")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    task = scripts.complete_native_operation(true);
    const auto active_variant_id = scripts.active_run_offer_variant_id();
    const auto active_run_id = scripts.active_run_id();
    if (!expect(task.status == ScriptTaskStep::Status::completed &&
                    task.result_id == std::optional<std::string>{"accepted"} &&
                    active_variant_id ==
                        std::optional<std::string>{expected_variant_id} &&
                    active_run_id ==
                        std::optional<std::string>{"employee_recruitment"},
                "accepted variant did not preserve its semantic identity")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }

    const auto contact_id =
        scripts.johnson_interaction_contact_id(text_profile);
    auto saved_registry = scripts.save_run_registry_state();
    auto* saved_fields = saved_registry.has_value()
        ? std::get_if<ScriptPersistentValue::Object>(
              &saved_registry->value)
        : nullptr;
    ScriptPersistentValue::Object* active_offer = nullptr;
    if (saved_fields != nullptr) {
        const auto active_offer_field = saved_fields->find("active_offer");
        if (active_offer_field != saved_fields->end()) {
            active_offer = std::get_if<ScriptPersistentValue::Object>(
                &active_offer_field->second.value);
        }
    }
    std::optional<std::int64_t> legacy_contact;
    if (contact_id == std::optional<std::string>{"jump_house"}) {
        legacy_contact = 0;
    } else if (contact_id == std::optional<std::string>{"matchstick"}) {
        legacy_contact = 1;
    } else if (contact_id == std::optional<std::string>{"big_rhino"}) {
        legacy_contact = 2;
    } else if (contact_id == std::optional<std::string>{"wanderer"}) {
        legacy_contact = 3;
    } else if (contact_id ==
               std::optional<std::string>{"icarus_descending"}) {
        legacy_contact = 4;
    }
    const auto employee_field = active_offer == nullptr
        ? ScriptPersistentValue::Object::const_iterator{}
        : active_offer->find("employee_id");
    const auto* employee_id = active_offer != nullptr &&
            employee_field != active_offer->end()
        ? std::get_if<std::string>(&employee_field->second.value)
        : nullptr;
    static constexpr std::array<std::string_view, 12> kLegacyClientIds{
        "mike_nana", "john_worley", "ellis_goodson", "john_van_anthony",
        "dok_whitson", "jase_weese", "heinrich_michaels", "billy_gibson",
        "nero_manser", "alan_turing", "chris_stout", "jorge_kish"};
    std::optional<std::int64_t> legacy_employee;
    if (employee_id != nullptr) {
        const auto employee = std::find(kLegacyClientIds.begin(),
                                        kLegacyClientIds.end(), *employee_id);
        if (employee != kLegacyClientIds.end()) {
            legacy_employee = static_cast<std::int64_t>(
                std::distance(kLegacyClientIds.begin(), employee));
        }
    }
    if (!expect(active_offer != nullptr && legacy_contact.has_value() &&
                    employee_id != nullptr && legacy_employee.has_value(),
                "accepted run did not save semantic contact and employee IDs")) {
        return false;
    }
    const auto expected_employee_id = *employee_id;
    const auto legacy_integer = [](const std::int64_t number) {
        ScriptPersistentValue result{};
        result.value = number;
        return result;
    };
    active_offer->erase("contact_id");
    active_offer->emplace("source_run_type", legacy_integer(5));
    active_offer->emplace("source_offer_context",
                          legacy_integer(*legacy_contact));
    active_offer->emplace("context", legacy_integer(*legacy_contact));
    active_offer->erase("employee_id");
    active_offer->emplace("client_id", legacy_integer(*legacy_employee));
    ScriptPersistentValue legacy_employee_name{};
    legacy_employee_name.value = std::string("legacy display copy");
    active_offer->emplace("employee_name", std::move(legacy_employee_name));
    if (!expect(scripts.validate_run_registry_state(*saved_registry) &&
                    scripts.restore_run_registry_state(*saved_registry) &&
                    scripts.active_run_offer_variant_id() ==
                        std::optional<std::string>{expected_variant_id},
                "legacy run bytes were not migrated to semantic identities "
                "at the native save boundary")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    const auto migrated_registry = scripts.save_run_registry_state();
    const auto* migrated_fields = migrated_registry.has_value()
        ? std::get_if<ScriptPersistentValue::Object>(
              &migrated_registry->value)
        : nullptr;
    const auto migrated_offer_field = migrated_fields == nullptr
        ? ScriptPersistentValue::Object::const_iterator{}
        : migrated_fields->find("active_offer");
    const auto* migrated_offer = migrated_fields != nullptr &&
            migrated_offer_field != migrated_fields->end()
        ? std::get_if<ScriptPersistentValue::Object>(
              &migrated_offer_field->second.value)
        : nullptr;
    const auto saved_string = [migrated_offer](const char* key)
        -> const std::string* {
        if (migrated_offer == nullptr) return nullptr;
        const auto field = migrated_offer->find(key);
        return field == migrated_offer->end()
            ? nullptr
            : std::get_if<std::string>(&field->second.value);
    };
    if (!expect(migrated_offer != nullptr &&
                    saved_string("id") != nullptr &&
                    *saved_string("id") == "employee_recruitment" &&
                    saved_string("contact_id") != nullptr &&
                    *saved_string("contact_id") == *contact_id &&
                    saved_string("employee_id") != nullptr &&
                    *saved_string("employee_id") == expected_employee_id &&
                    migrated_offer->find("client_id") ==
                        migrated_offer->end() &&
                    migrated_offer->find("employee_name") ==
                        migrated_offer->end() &&
                    migrated_offer->find("source_run_type") ==
                        migrated_offer->end() &&
                    migrated_offer->find("source_offer_context") ==
                        migrated_offer->end() &&
                    migrated_offer->find("context") ==
                        migrated_offer->end(),
                "restored run state retained only semantic identity fields")) {
        return false;
    }

    ScriptConditionalActorSelectionContext facts{};
    facts.active_offer_id = *active_run_id;
    facts.scene_mode = ScriptFieldSceneMode::building;
    facts.recruitment_encounter_ready = true;
    std::size_t random_calls = 0U;
    const auto selection = scripts.resolve_conditional_actor_selection(
        0x15U, facts,
        [&random_calls, a800_roll](const std::uint16_t bound)
            -> std::optional<std::uint16_t> {
            ++random_calls;
            if (bound != 2U) return std::nullopt;
            return a800_roll;
        });
    const auto candidates = scripts.conditional_actor_candidates_for_scene(0x15U);
    bool expected_candidate_found = false;
    std::string expected_candidate_id;
    if (candidates.has_value()) {
        const auto expected_candidate = std::find_if(
            candidates->begin(), candidates->end(),
            [a800_roll](const auto& candidate) {
                return candidate.choice == a800_roll + 1U;
            });
        expected_candidate_found = expected_candidate != candidates->end();
        if (expected_candidate_found) {
            expected_candidate_id = expected_candidate->candidate_id;
        }
    }
    const auto consumed_choice =
        scripts.consume_conditional_actor_selection();
    const auto expected_variant = a800_roll == 0U
        ? ScriptConditionalActorVariant::first
        : ScriptConditionalActorVariant::second;
    WorldActivityStartState activity{};
    const auto request_outcome = handle_world_activity_request(
        WorldActivityRequestFacts{consumed_choice.has_value(), true}, activity);
    const bool activity_started = request_outcome.has_value();

    const bool request_path_resolved = expect(
        selection.has_value() &&
            selection->kind ==
                ScriptConditionalActorSelectionKind::random_pedestrian &&
            selection->choice_changed &&
            selection->selection_variant == expected_variant &&
            expected_candidate_found &&
            selection->selection_id == expected_candidate_id &&
            random_calls == 1U &&
            consumed_choice ==
                std::optional<ScriptConditionalActorVariant>{expected_variant} &&
            activity_started && request_outcome->active_escort_present &&
            activity.callback ==
                WorldActivityCallbackKind::extraction_result &&
            activity.timer_frames == 0x3CU,
        "accepted Employee Recruitment variant did not flow through A800 "
        "into the typed 0x1E43C request");
    return request_path_resolved &&
           verify_world_activity_extraction_result_pages(
               scripts,
               expected_variant_id == "employee_recruitment_renraku");
}

bool verify_world_activity_extraction_result_pages(
    shadowrun::ghidra_conversion::scripting::GameScriptRuntime& scripts,
    const bool escalation_expected) {
    using namespace shadowrun::ghidra_conversion::scripting;

    scripts.set_location_context(
        "field_map", "employee_recruitment_contact",
        "big-rhino.mortimer_reed", "mortimer_reed");
    const auto complete_escalation_prelude =
        [&scripts, escalation_expected](ScriptTaskStep& task,
                                        const std::string_view current_counter) {
            if (!escalation_expected) {
                return expect(
                    task.operation.has_value() &&
                        task.operation->type ==
                            ScriptNativeOperation::Type::ui_say,
                    "non-Renraku extraction target advanced FFFBFB");
            }
            if (!expect(task.operation.has_value() &&
                            task.operation->type ==
                                ScriptNativeOperation::Type::service_call &&
                            task.operation->service_id ==
                            "story.get_strike_team_stage",
                        "Renraku type-5 extraction skipped the FFFBFB gate")) {
                return false;
            }
            task = scripts.complete_native_service_result(
                "stage_" + std::string(current_counter));
            if (!expect(task.operation.has_value() &&
                            task.operation->type ==
                                ScriptNativeOperation::Type::service_call &&
                            task.operation->service_id ==
                            "story.set_strike_team_stage_8",
                        "Renraku extraction did not clamp FFFBFB at eight")) {
                return false;
            }
            task = scripts.complete_native_service_result("applied");
            return expect(task.operation.has_value() &&
                              task.operation->type ==
                                  ScriptNativeOperation::Type::ui_say,
                          "extraction result did not resume after FFFBFB");
        };

    auto task = scripts.start_task(
        "field_world_activity_results", "present_extraction_success");
    if (!complete_escalation_prelude(task, "7") ||
        !expect(task.operation->dialogue.has_value() &&
                    task.operation->dialogue->continuation_key ==
                        "shared.more" &&
                    task.operation->dialogue->speaker_id == "mortimer_reed" &&
                    task.operation->dialogue->text_profile ==
                        "big-rhino.mortimer_reed" &&
                    task.operation->dialogue->inline_text ==
                        "<As you exit the building a Northrup PRC-42 Wasp "
                        "descends to land in front of you.\n\nThe typically "
                        "one seated copter has been modified to include a "
                        "second.>",
                "extraction success did not present source page 0xF3A91 with MORE")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    task = scripts.complete_native_operation(true);
    if (!expect(task.operation.has_value() &&
                    task.operation->type == ScriptNativeOperation::Type::ui_say &&
                    task.operation->dialogue.has_value() &&
                    task.operation->dialogue->continuation_key.empty() &&
                    task.operation->dialogue->inline_text ==
                        "<The rigger pilot straps in your man, gives you the "
                        "thumbs-up, and sleekly disappears into the sky.\n\nYou "
                        "calmly, so as not to attract attention, stroll off to "
                        "collect your payment.>",
                "extraction success did not continue to source page 0xF3B2D")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    task = scripts.complete_native_operation(true);
    if (!expect(task.status == ScriptTaskStep::Status::completed &&
                    scripts.active_run_offer_variant_id().has_value(),
                "successful extraction did not retain the active offer")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }

    task = scripts.start_task(
        "field_world_activity_results", "present_extraction_failure");
    if (!complete_escalation_prelude(task, "8") ||
        !expect(task.operation->dialogue.has_value() &&
                    task.operation->dialogue->continuation_key.empty() &&
                    task.operation->dialogue->inline_text ==
                        "<You see a rigger pilot, your pick-up man, swing his "
                        "copter in for a landing.\n\nA look of disappointment "
                        "touches his face as he nullifies your contract on his "
                        "console.\n\nA run that gets fragged all to drek isn't "
                        "going to help your rep much!>",
                "missing extraction record did not present source page 0xF3BE3") ||
        !expect(!scripts.active_run_offer_variant_id().has_value(),
                "failed extraction did not clear the accepted offer")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    task = scripts.complete_native_operation(true);
    return expect(task.status == ScriptTaskStep::Status::completed &&
                      !scripts.active_run_offer_variant_id().has_value(),
                  "extraction cancellation page did not return cleanly");
}

bool verify_employee_recruitment_pedestrian_request(
    const std::filesystem::path& script_directory,
    const std::filesystem::path& dialogue_text) {
    using namespace shadowrun::ghidra_conversion;
    using namespace shadowrun::ghidra_conversion::scripting;

    GameScriptRuntime scripts;
    if (!scripts.load_package(script_directory, dialogue_text)) {
        return expect(false,
                      "could not load the Employee Recruitment source offer");
    }
    scripts.set_story_state({{"mr_johnsons_flag_bit_5", true}});
    scripts.set_location_context(
        "building", "matchstick_strouther_booth",
        "matchstick.julius_strouther", "julius_strouther");
    scripts.set_field_mode_context(ScriptFieldModeContext{1U, 18U, 0});

    auto task = scripts.start_task("johnson", "interaction");
    if (!expect(task.status == ScriptTaskStep::Status::awaiting_native_operation &&
                    task.operation.has_value() &&
                    task.operation->type == ScriptNativeOperation::Type::ui_menu &&
                    task.operation->menu.has_value() &&
                    task.operation->menu->id == "opening",
                "Matchstick's ordinary Johnson interaction did not open its root menu")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    task = scripts.complete_native_menu_choice("work");
    if (!expect(task.operation.has_value() &&
                    task.operation->type == ScriptNativeOperation::Type::ui_say &&
                    task.operation->dialogue.has_value() &&
                    task.operation->dialogue->event_id == "work_opening",
                "Matchstick's work choice skipped the source offer opening")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    task = scripts.complete_native_operation(true);
    if (!expect(task.operation.has_value() &&
                    task.operation->type == ScriptNativeOperation::Type::service_call &&
                    task.operation->service_id == "random.bounded_8",
                "Matchstick's Johnson did not select from the eight ROM offer rows")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }

    // [C] The selected F3EBC context-1 row is the base Employee Recruitment
    // variant. Follow its native
    // negotiation, four-site target, and client draws through the real Lua
    // Johnson/run scripts, then let the script accept its text-only offer.
    task = scripts.complete_native_service_result("roll_2");
    if (!expect(task.operation.has_value() &&
                    task.operation->service_id == "runner.negotiation_skill",
                "base Employee Recruitment skipped Negotiation lookup")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    task = scripts.complete_native_service_result("skill_3");
    if (!expect(task.operation.has_value() &&
                    task.operation->service_id == "random.bounded_16",
                "base Employee Recruitment used the wrong payment bound")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    task = scripts.complete_native_service_result("roll_0");
    if (!expect(task.operation.has_value() &&
                    task.operation->service_id == "random.bounded_4",
                "base Employee Recruitment did not use its four-site pool")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    task = scripts.complete_native_service_result("roll_0");
    if (!expect(task.operation.has_value() &&
                    task.operation->service_id == "random.bounded_12",
                "base Employee Recruitment skipped its client-name draw")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    task = scripts.complete_native_service_result("roll_0");
    if (!expect(task.operation.has_value() &&
                    task.operation->type == ScriptNativeOperation::Type::ui_say,
                "base Employee Recruitment did not present its offer")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }
    task = scripts.complete_native_operation(true);
    const auto active_variant_id = scripts.active_run_offer_variant_id();
    const auto active_run_id = scripts.active_run_id();
    if (!expect(task.status == ScriptTaskStep::Status::completed &&
                    task.result_id == std::optional<std::string>{"accepted"} &&
                    active_variant_id == std::optional<std::string>{
                        "employee_recruitment"} &&
                    active_run_id == std::optional<std::string>{
                        "employee_recruitment"},
                "accepted Matchstick offer did not retain its semantic variant")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }

    ScriptConditionalActorSelectionContext selection_facts{};
    selection_facts.active_offer_id = *active_run_id;
    selection_facts.scene_mode = ScriptFieldSceneMode::building;
    selection_facts.recruitment_encounter_ready = true;
    const auto selection = scripts.resolve_conditional_actor_selection(
        0x15U, selection_facts,
        [](const std::uint16_t bound) -> std::optional<std::uint16_t> {
            return bound == 2U ? std::optional<std::uint16_t>{1U}
                              : std::nullopt;
        });
    const auto consumed_choice =
        scripts.consume_conditional_actor_selection();

    WorldActivityStartState activity{};
    const auto request_outcome = handle_world_activity_request(
        WorldActivityRequestFacts{consumed_choice.has_value(), true}, activity);
    const bool activity_started = request_outcome.has_value();
    const bool base_initializer_reaches_request = expect(
        selection.has_value() &&
            selection->kind ==
                ScriptConditionalActorSelectionKind::random_pedestrian &&
            selection->selection_variant ==
                ScriptConditionalActorVariant::second &&
            selection->choice_changed && consumed_choice ==
                std::optional<ScriptConditionalActorVariant>{
                    ScriptConditionalActorVariant::second} && activity_started &&
            request_outcome->active_escort_present &&
            activity.callback ==
                WorldActivityCallbackKind::extraction_result &&
            activity.timer_frames == 0x3CU,
        "accepted Employee Recruitment did not flow through A800 into 0x1E43C");
    const bool two_site_variant_reaches_request =
        verify_accepted_employee_offer_variant_reaches_a800(
            script_directory, dialogue_text,
            "matchstick_strouther_booth", "matchstick.julius_strouther",
            "julius_strouther", ScriptFieldModeContext{1U, 18U, 0},
            "mr_johnsons_flag_bit_5", "random.bounded_16",
            std::optional<std::string_view>{"random.bounded_2"},
            "employee_recruitment_two_site_pool", 1U);
    const bool renraku_variant_reaches_request =
        verify_accepted_employee_offer_variant_reaches_a800(
            script_directory, dialogue_text, "icarus_descending_booth",
            "icarus-descending.caleb_brightmore", "caleb_brightmore",
            ScriptFieldModeContext{1U, 12U, 30},
            "johnson.caleb_first_meeting_seen", "random.bounded_46", std::nullopt,
            "employee_recruitment_renraku", 0U);
    return base_initializer_reaches_request &&
        two_site_variant_reaches_request && renraku_variant_reaches_request;
}

bool verify_legacy_matrix_save_migration(
    const std::filesystem::path& script_directory,
    const std::filesystem::path& dialogue_text) {
    using namespace shadowrun::ghidra_conversion::scripting;

    GameScriptRuntime scripts;
    if (!scripts.load_package(script_directory, dialogue_text)) {
        std::cerr << scripts.failure() << '\n';
        return expect(false, "Matrix save migration package did not load");
    }

    const auto scalar = [](auto value) {
        ScriptPersistentValue result{};
        result.value = std::move(value);
        return result;
    };
    const auto legacy_offer = [&scalar](const std::int64_t status,
                                        const std::int64_t objective,
                                        const std::int64_t value,
                                        const std::int64_t size,
                                        const std::int64_t completion_flags,
                                        const std::int64_t run_flags,
                                        const std::optional<std::int64_t>
                                            target_system_id) {
        ScriptPersistentValue::Object matrix_state{
            {"state", scalar(status)},
            {"objective", scalar(objective)},
            {"value", scalar(value)},
            {"size", scalar(size)},
            {"fc28", scalar(completion_flags)},
            {"fc1c", scalar(run_flags)},
        };
        if (target_system_id.has_value()) {
            matrix_state.emplace("target_system_id",
                                 scalar(*target_system_id));
        }
        ScriptPersistentValue matrix_state_value{};
        matrix_state_value.value = std::move(matrix_state);
        ScriptPersistentValue::Object offer{
            {"id", scalar(std::string("matrix_objective"))},
            {"category", scalar(std::string("matrix"))},
            {"objective", scalar(std::string("complete_matrix_run"))},
            {"completion_condition",
             scalar(std::string("matrix_objective_complete"))},
            {"runner_progress_delta", scalar(std::int64_t{0})},
            {"matrix_run_state", std::move(matrix_state_value)},
        };
        ScriptPersistentValue result{};
        result.value = std::move(offer);
        return result;
    };

    ScriptPersistentValue::Object save{
        {"schema_version", scalar(std::int64_t{1})},
        {"current_offer", legacy_offer(0, 10, -1, 3, 0, 0, std::nullopt)},
        {"active_offer", legacy_offer(-1, 4, 20, 30, 1, 0, 7)},
        {"last_completed_offer", legacy_offer(1, -1, 0, 0, 0, 0x80,
                                               std::nullopt)},
        {"last_offer_result", scalar(std::string("accepted"))},
    };
    ScriptPersistentValue legacy_save{};
    legacy_save.value = std::move(save);
    if (!expect(scripts.validate_run_registry_state(legacy_save) &&
                    scripts.restore_run_registry_state(legacy_save),
                "native save adapter did not normalize legacy Matrix records")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }

    const auto migrated = scripts.save_run_registry_state();
    const auto* migrated_registry = migrated.has_value()
        ? std::get_if<ScriptPersistentValue::Object>(&migrated->value)
        : nullptr;
    const auto object_field = [](const ScriptPersistentValue::Object* object,
                                 const char* name)
        -> const ScriptPersistentValue::Object* {
        if (object == nullptr) return nullptr;
        const auto field = object->find(name);
        if (field == object->end()) return nullptr;
        return std::get_if<ScriptPersistentValue::Object>(
            &field->second.value);
    };
    const auto value_field = [](const ScriptPersistentValue::Object* object,
                                const char* name)
        -> const ScriptPersistentValue* {
        if (object == nullptr) return nullptr;
        const auto field = object->find(name);
        return field == object->end() ? nullptr : &field->second;
    };
    const auto string_field = [&value_field](
                                  const ScriptPersistentValue::Object* object,
                                  const char* name) -> const std::string* {
        const auto* value = value_field(object, name);
        return value == nullptr ? nullptr
            : std::get_if<std::string>(&value->value);
    };
    const auto integer_field = [&value_field](
                                  const ScriptPersistentValue::Object* object,
                                  const char* name) -> const std::int64_t* {
        const auto* value = value_field(object, name);
        return value == nullptr ? nullptr
            : std::get_if<std::int64_t>(&value->value);
    };
    const auto boolean_field = [&value_field](
                                   const ScriptPersistentValue::Object* object,
                                   const char* name) -> const bool* {
        const auto* value = value_field(object, name);
        return value == nullptr ? nullptr
            : std::get_if<bool>(&value->value);
    };
    const auto matrix_state = [&object_field](
                                  const ScriptPersistentValue::Object* registry,
                                  const char* offer_name) {
        const auto* offer = object_field(registry, offer_name);
        return object_field(offer, "matrix_run_state");
    };

    const auto* current = matrix_state(migrated_registry, "current_offer");
    const auto* current_objective = object_field(current, "objective");
    const auto* active = matrix_state(migrated_registry, "active_offer");
    const auto* active_objective = object_field(active, "objective");
    const auto* completed = matrix_state(migrated_registry,
                                         "last_completed_offer");
    const auto* completed_objective = object_field(completed, "objective");
    const auto target_system_id = integer_field(active, "target_system_id");
    const bool normalized =
        string_field(current, "status") != nullptr &&
        *string_field(current, "status") == "inactive" &&
        string_field(current_objective, "action") != nullptr &&
        *string_field(current_objective, "action") == "upload_file" &&
        string_field(current_objective, "file_class") != nullptr &&
        *string_field(current_objective, "file_class") == "Confidntl Data" &&
        value_field(current_objective, "file_id") == nullptr &&
        string_field(active, "status") != nullptr &&
        *string_field(active, "status") == "active" &&
        string_field(active_objective, "action") != nullptr &&
        *string_field(active_objective, "action") == "download_file" &&
        string_field(active_objective, "file_class") != nullptr &&
        *string_field(active_objective, "file_class") == "Security Files" &&
        integer_field(active_objective, "file_id") != nullptr &&
        *integer_field(active_objective, "file_id") == 20 &&
        integer_field(active, "file_size") != nullptr &&
        *integer_field(active, "file_size") == 30 &&
        boolean_field(active, "completion_marker_present") != nullptr &&
        *boolean_field(active, "completion_marker_present") &&
        boolean_field(active, "completion_recorded") != nullptr &&
        !*boolean_field(active, "completion_recorded") &&
        target_system_id != nullptr && *target_system_id == 7 &&
        string_field(completed, "status") != nullptr &&
        *string_field(completed, "status") == "completed" &&
        string_field(completed_objective, "node") != nullptr &&
        *string_field(completed_objective, "node") == "cpu" &&
        string_field(completed_objective, "action") != nullptr &&
        *string_field(completed_objective, "action") == "crash_system" &&
        boolean_field(completed, "completion_recorded") != nullptr &&
        *boolean_field(completed, "completion_recorded");
    if (!expect(normalized,
                "Matrix save migration did not preserve named actions and lifecycle")) {
        return false;
    }

    const auto has_legacy_field = [](
                                      const ScriptPersistentValue::Object* object) {
        return object != nullptr &&
            (object->find("state") != object->end() ||
             object->find("value") != object->end() ||
             object->find("size") != object->end() ||
             object->find("fc28") != object->end() ||
             object->find("fc1c") != object->end());
    };
    if (!expect(!has_legacy_field(current) && !has_legacy_field(active) &&
                    !has_legacy_field(completed),
                "restored Matrix run state retained packed save fields")) {
        return false;
    }

    ScriptPersistentValue invalid_save = legacy_save;
    auto* invalid_registry =
        std::get_if<ScriptPersistentValue::Object>(&invalid_save.value);
    const auto invalid_current_field = invalid_registry == nullptr
        ? ScriptPersistentValue::Object::iterator{}
        : invalid_registry->find("current_offer");
    auto* invalid_current = invalid_registry != nullptr &&
            invalid_current_field != invalid_registry->end()
        ? std::get_if<ScriptPersistentValue::Object>(
              &invalid_current_field->second.value)
        : nullptr;
    const auto invalid_state_field = invalid_current == nullptr
        ? ScriptPersistentValue::Object::iterator{}
        : invalid_current->find("matrix_run_state");
    auto* invalid_state = invalid_current != nullptr &&
            invalid_state_field != invalid_current->end()
        ? std::get_if<ScriptPersistentValue::Object>(
              &invalid_state_field->second.value)
        : nullptr;
    if (invalid_state == nullptr) {
        return expect(false, "legacy Matrix invalid-case fixture is malformed");
    }
    const auto objective_field = invalid_state->find("objective");
    if (objective_field == invalid_state->end()) {
        return expect(false, "legacy Matrix invalid-case objective is missing");
    }
    objective_field->second.value = std::int64_t{47};
    return expect(!scripts.validate_run_registry_state(invalid_save),
                  "native save adapter accepted an unknown Matrix file class");
}

bool verify_dialogue_graph_outcomes(
    const std::filesystem::path& script_directory,
    const std::filesystem::path& dialogue_text) {
    using namespace shadowrun::ghidra_conversion::scripting;

    GameScriptRuntime scripts;
    if (!scripts.load_package(script_directory, dialogue_text)) {
        std::cerr << scripts.failure() << '\n';
        return expect(false, "dialogue graph JSON package did not load");
    }

    scripts.set_location_context(
        "building", "downtown_site_04_gates_undersound",
        "gates.undersound", "gates_undersound_narrator");
    scripts.set_field_mode_context(ScriptFieldModeContext{0U, 3U, 0});
    // [C] ROM 0x5426C clears FFFC30 bit 26 and 0x54270 sets bit 27;
    // both changes are stored to FFFC30 at 0x54274.
    scripts.set_story_state({
        {"mako_defeated", true},
        {"ogami_left", false},
        {"field_mode_flag_bit_26", true},
        {"field_mode_flag_bit_27", false},
    });
    auto task = scripts.start_task(
        "gates_undersound", "present_ogami_departure");
    if (!expect(task.status == ScriptTaskStep::Status::
                                   awaiting_native_operation &&
                    task.operation.has_value() &&
                    task.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    task.operation->dialogue.has_value() &&
                    task.operation->dialogue->event_id == "entry",
                "Gates graph did not present its source page")) {
        std::cerr << "Gates task status=" << static_cast<int>(task.status)
                  << " failure=" << scripts.failure();
        if (task.dialogue_outcome.has_value()) {
            std::cerr << " outcome=" << dialogue_outcome_type_name(
                             dialogue_outcome_type(*task.dialogue_outcome));
            if (const auto* boundary = std::get_if<SourceBoundaryOutcome>(
                    &*task.dialogue_outcome)) {
                std::cerr << " reason=" << boundary->reason;
            }
        }
        std::cerr << '\n';
        return false;
    }
    task = scripts.complete_native_operation(true);
    const auto gates_state = scripts.story_state();
    if (!expect(task.status == ScriptTaskStep::Status::completed &&
                    task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place && !has_story_fact(gates_state, "story_trigger_active_15") &&
                    gates_state.at("ogami_left") &&
                    !gates_state.at("field_mode_flag_bit_26") &&
                    gates_state.at("field_mode_flag_bit_27"),
                "Gates graph lost its ordered effects or typed outcome")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }

    scripts.set_story_state({});
    task = scripts.start_task(
        "gates_undersound", "present_ogami_departure");
    if (!expect(task.status == ScriptTaskStep::Status::completed &&
                    task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*task.dialogue_outcome) ==
                        DialogueOutcomeType::source_boundary &&
                    std::get<SourceBoundaryOutcome>(
                        *task.dialogue_outcome).reason.find(
                        "condition_unknown") != std::string::npos,
                "unknown graph gate did not return a typed source boundary")) {
        std::cerr << scripts.failure() << '\n';
        return false;
    }

    scripts.set_location_context(
        "building", "renraku_offices_frontage", "renraku.offices",
        "renraku_offices_narrator");
    scripts.set_field_mode_context(ScriptFieldModeContext{0U, 6U, 0});
    scripts.set_story_state({
        {"ito_fight_won", true},
        {"renraku_map_overlay", false},
    });
    task = scripts.start_task(
        "renraku_offices", "present_map_overlay_entry");
    if (!expect(task.status == ScriptTaskStep::Status::
                                   awaiting_native_operation &&
                    task.operation.has_value() &&
                    task.operation->type ==
                        ScriptNativeOperation::Type::ui_say,
                "Renraku graph did not present its source page")) {
        return false;
    }
    task = scripts.complete_native_operation(true);
    const auto renraku_state = scripts.story_state();
    if (!expect(task.status == ScriptTaskStep::Status::completed &&
                    task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*task.dialogue_outcome) ==
                        DialogueOutcomeType::resume_source_route && !has_story_fact(renraku_state, "story_trigger_active_12") &&
                    !renraku_state.at("renraku_map_overlay"),
                "Renraku graph did not resume the selected source route")) {
        return false;
    }

    scripts.set_location_context(
        "building", "penumbra_site_02_fuchi", "penumbra.fuchi",
        "fuchi_offices_narrator", {}, 3U);
    scripts.set_field_mode_context(ScriptFieldModeContext{0U, 2U, 0});
    scripts.set_story_state({
        {"hospital_visited", true},
        {"cyberheart_safe", false},
    });
    task = scripts.start_task(
        "fuchi_offices", "present_cyberheart_entry");
    if (!expect(task.status == ScriptTaskStep::Status::
                                   awaiting_native_operation &&
                    task.operation.has_value() &&
                    task.operation->type ==
                        ScriptNativeOperation::Type::service_call &&
                    task.operation->service_id ==
                        "field.arm_fuchi_cyberheart_safe",
                "Fuchi entry did not arm the safe before its source page")) {
        return false;
    }
    task = scripts.complete_native_service_result("applied");
    if (!expect(task.status == ScriptTaskStep::Status::
                                   awaiting_native_operation &&
                    task.operation.has_value() &&
                    task.operation->type == ScriptNativeOperation::Type::ui_say &&
                    task.operation->dialogue.has_value() &&
                    task.operation->dialogue->event_id == "entry",
                "Fuchi graph did not present its source page")) {
        return false;
    }
    task = scripts.complete_native_operation(true);
    const auto fuchi_state = scripts.story_state();
    return expect(task.status == ScriptTaskStep::Status::completed &&
                      task.dialogue_outcome.has_value() &&
                      dialogue_outcome_type(*task.dialogue_outcome) ==
                          DialogueOutcomeType::resume_source_route && !has_story_fact(fuchi_state, "story_trigger_active_14") &&
                      !fuchi_state.at("cyberheart_safe"),
                  "Fuchi graph did not resume the selected source route");
}

bool verify_dialogue_outcome_dispatcher() {
    using namespace shadowrun::ghidra_conversion::scripting;

    DialogueOutcomeDispatcher dispatcher;
    int continued = 0;
    int hotel_opened = 0;
    if (!expect(dispatcher.register_type_handler<
                    ContinueInPlaceOutcome>(
                    [&continued](const ContinueInPlaceOutcome&) {
                        ++continued;
                        return true;
                    }),
                "could not register generic continue outcome") ||
        !expect(dispatcher.register_target_handler<OpenServiceOutcome>(
                    "hotel.options",
                    [&hotel_opened](const OpenServiceOutcome& outcome) {
                        ++hotel_opened;
                        return outcome.return_policy == "origin";
                    }),
                "could not register named hotel service outcome") ||
        !expect(!dispatcher.register_target_handler<OpenServiceOutcome>(
                    "hotel.options",
                    [](const OpenServiceOutcome&) { return true; }),
                "dispatcher accepted a duplicate target handler") ||
        !expect(!dispatcher.register_target_handler<OpenServiceOutcome>(
                    "", [](const OpenServiceOutcome&) { return true; }),
                "dispatcher accepted an empty target ID")) {
        return false;
    }

    DialogueOutcome continue_outcome = ContinueInPlaceOutcome{};
    if (!expect(dispatcher.dispatch(continue_outcome).handled() &&
                    continued == 1,
                "dispatcher did not resolve a registered outcome type")) {
        return false;
    }

    int returned_to_caller = 0;
    if (!expect(dispatcher.register_type_handler<ReturnToCallerOutcome>(
                    [&returned_to_caller](const ReturnToCallerOutcome&) {
                        ++returned_to_caller;
                        return true;
                    }),
                "could not register return-to-caller outcome")) {
        return false;
    }
    DialogueOutcome caller_outcome = ReturnToCallerOutcome{};
    if (!expect(dialogue_outcome_type(caller_outcome) ==
                    DialogueOutcomeType::return_to_caller &&
                    dialogue_outcome_type_from_name("return_to_caller") ==
                        DialogueOutcomeType::return_to_caller &&
                    dispatcher.dispatch(caller_outcome).handled() &&
                    returned_to_caller == 1,
                "return-to-caller outcome was not dispatched by type")) {
        return false;
    }

    DialogueOutcome hotel_outcome =
        OpenServiceOutcome{"hotel.options", "origin"};
    if (!expect(dispatcher.dispatch(hotel_outcome).handled() &&
                    hotel_opened == 1,
                "dispatcher did not resolve a named service target")) {
        return false;
    }

    hotel_outcome = OpenServiceOutcome{"hotel.options", "unresolved"};
    if (!expect(dispatcher.dispatch(hotel_outcome).status ==
                    DialogueOutcomeDispatcher::Status::handler_rejected &&
                    hotel_opened == 2,
                "named target handler did not reject an unsupported policy")) {
        return false;
    }

    DialogueOutcome unknown_service =
        OpenServiceOutcome{"unknown.options", "origin"};
    if (!expect(dispatcher.dispatch(unknown_service).status ==
                    DialogueOutcomeDispatcher::Status::target_not_registered,
                "unknown service did not remain an explicit boundary")) {
        return false;
    }

    DialogueOutcome cinematic =
        PlayCinematicOutcome{"unregistered.sequence", "source_context"};
    if (!expect(dispatcher.dispatch(cinematic).status ==
                    DialogueOutcomeDispatcher::Status::target_not_registered,
                "unregistered cinematic did not remain an explicit boundary")) {
        return false;
    }
    return true;
}

bool verify_party_runner_down_bridge(
    shadowrun::ghidra_conversion::scripting::GameScriptRuntime& scripts) {
    using namespace shadowrun::ghidra_conversion::scripting;

    // ROM 0xB330 marks the affected runner down; 0xABB6 starts recovery only
    // when the leader and both companion roles are unavailable.
    ScriptPartyRunnerDownContext alone{};
    alone.target = ScriptPartyMemberRole::leader;
    alone.physical_meter = 4U;
    alone.mental_meter = 0U;
    alone.party[0] = {true, false};
    const auto alone_decision = scripts.party_runner_down(alone);
    if (!expect(alone_decision.has_value() && alone_decision->downed &&
                    alone_decision->party_wipe_imminent,
                "party-down Lua bridge lost the leader recovery transition")) {
        return false;
    }

    auto standing = alone;
    standing.physical_meter = 4U;
    standing.mental_meter = 6U;
    const auto standing_decision = scripts.party_runner_down(standing);
    if (!expect(standing_decision.has_value() &&
                    !standing_decision->downed &&
                    !standing_decision->party_wipe_imminent,
                "positive runner meters incorrectly entered down state")) {
        return false;
    }

    auto accompanied = alone;
    accompanied.party[1] = {true, false};
    const auto accompanied_decision = scripts.party_runner_down(accompanied);
    if (!expect(accompanied_decision.has_value() &&
                    accompanied_decision->downed &&
                    !accompanied_decision->party_wipe_imminent,
                "active companion did not prevent party recovery")) {
        return false;
    }

    auto companion_down = alone;
    companion_down.target = ScriptPartyMemberRole::companion_one;
    companion_down.physical_meter = 0U;
    companion_down.mental_meter = 6U;
    companion_down.party[1] = {true, false};
    const auto companion_decision = scripts.party_runner_down(companion_down);
    return expect(companion_decision.has_value() &&
                      companion_decision->downed &&
                      !companion_decision->party_wipe_imminent,
                  "companion downing incorrectly recovered a living leader");
}

bool verify_party_wipe_recovery_bridge(
    shadowrun::ghidra_conversion::scripting::GameScriptRuntime& scripts) {
    using namespace shadowrun::ghidra_conversion::scripting;

    // ROM 0xC716/C726 restores the leader, dismisses active companions, and
    // floors the leader's physical and mental meters.
    ScriptPartyWipeRecoveryContext context{};
    context.party[0] = {{true, true, false}, 0U, 3U};
    context.party[1] = {{true, false, false}, 5U, 5U};
    context.party[2] = {{false, false, false}, 0U, 0U};
    context.nuyen = 1000U;
    const auto decision = scripts.party_wipe_recovery(context);
    if (!expect(decision.has_value() && decision->leader_active &&
                    !decision->leader_downed && !decision->leader_dead &&
                    decision->leader_physical_meter == 6U &&
                    decision->leader_mental_meter == 8U &&
                    decision->dismiss_companions[0] &&
                    !decision->dismiss_companions[1] &&
                    decision->companion_physical_meters[0] == 0U &&
                    decision->companion_physical_meters[1] == 0U &&
                    decision->remaining_nuyen == 875U &&
                    decision->wake_destination ==
                        ScriptPartyWakeDestination::little_chiba,
                "party-wipe Lua bridge returned invalid recovery facts")) {
        return false;
    }

    context.nuyen = 100000U;
    context.motel_bill_paid = true;
    context.party[0].physical_meter = 9U;
    context.party[0].mental_meter = 10U;
    const auto capped = scripts.party_wipe_recovery(context);
    return expect(capped.has_value() &&
                      capped->remaining_nuyen == 95000U &&
                      capped->leader_physical_meter == 9U &&
                      capped->leader_mental_meter == 10U &&
                      capped->wake_destination ==
                          ScriptPartyWakeDestination::docwagon,
                  "party-wipe penalty cap or paid-bill destination changed");
}

bool verify_party_runner_refresh_bridge(
    shadowrun::ghidra_conversion::scripting::GameScriptRuntime& scripts) {
    using namespace shadowrun::ghidra_conversion::scripting;

    // ROM 0x391A advances the role cursor, wraps at the roster end, and skips
    // downed/dead members unless its suppression override is set.
    ScriptPartyRunnerRefreshContext context{};
    context.previous_role = ScriptPartyMemberRole::companion_two;
    context.party[0].lifecycle = {true, false, false};
    context.party[1].lifecycle = {false, false, true};
    context.party[2].ends_roster = true;
    context.party[2].selection_pending = true;
    const auto wrapped = scripts.party_runner_refresh(context);
    if (!expect(wrapped.has_value() &&
                    wrapped->active_role == ScriptPartyMemberRole::leader &&
                    wrapped->active_role_changed &&
                    wrapped->selection_pending[0] &&
                    !wrapped->selection_pending[2],
                "party roster bridge did not wrap to the revived leader")) {
        return false;
    }

    context = {};
    context.previous_role = ScriptPartyMemberRole::leader;
    context.party[0].lifecycle = {true, false, false};
    context.party[1].lifecycle = {true, true, false};
    context.party[2].ends_roster = true;
    const auto skipped_downed = scripts.party_runner_refresh(context);
    if (!expect(skipped_downed.has_value() &&
                    skipped_downed->active_role ==
                        ScriptPartyMemberRole::leader,
                "party roster bridge selected a downed member without override")) {
        return false;
    }

    context.suppression_override = true;
    const auto override = scripts.party_runner_refresh(context);
    return expect(override.has_value() &&
                      override->active_role ==
                          ScriptPartyMemberRole::companion_one &&
                      override->active_role_changed,
                  "party roster bridge ignored the suppression override");
}

} // namespace

int main() {
    using namespace shadowrun::ghidra_conversion;
    using namespace shadowrun::ghidra_conversion::scripting;

    if (!verify_weapon_action_policy_translation() ||
        !verify_semantic_combat_inventory_translation() ||
        !verify_field_scene_mode_translation() ||
        !verify_package_run_status_translation() ||
        !verify_actor_behavior_profile_translation() ||
        !verify_combat_cyberware_translation() ||
        !verify_combat_profile_trait_translation() ||
        !verify_spell_death_pose_exception_translation() ||
        !verify_actor_visual_profile_translation() ||
        !verify_action_profile_option_translation() ||
        !verify_posture_reduction_percent_translation() ||
        !verify_mode_one_semantic_fact_translation()) {
        return 1;
    }

    if (!verify_dialogue_outcome_dispatcher()) {
        return 2;
    }

    if (!verify_dialogue_graph_outcomes(
            SHADOWRUN_GAMEPLAY_SCRIPT_ROOT,
            std::filesystem::path(SHADOWRUN_GHIDRA_ASSET_ROOT) /
                "dialogue" / "script-text.json")) {
        return 1;
    }

    GameScriptRuntime scripts;
    if (!expect(scripts.load_package(
                    SHADOWRUN_GAMEPLAY_SCRIPT_ROOT,
                    std::filesystem::path(SHADOWRUN_GHIDRA_ASSET_ROOT) /
                        "dialogue" / "script-text.json"),
                "gameplay Lua package did not load")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    if (!verify_party_runner_down_bridge(scripts)) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    if (!verify_party_wipe_recovery_bridge(scripts)) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    if (!verify_party_runner_refresh_bridge(scripts)) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    if (!verify_conditional_actor_selector_permutations(scripts)) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    if (!verify_mode_one_activities(scripts)) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    scripts.set_story_state({
        {"renraku_map_overlay", false},
        {"cyberheart_safe", false},
        {"ito_fight_won", true},
        {"hospital_visited", true},
    });
    const auto renraku_safe =
        scripts.resolve_field_safe_action(0x28U, true, 0U);
    const auto renraku_safe_state = scripts.story_state();
    if (!expect(renraku_safe.has_value() &&
                    renraku_safe->action ==
                        ScriptFieldSafeAction::renraku_map_overlay &&
                    renraku_safe->raise_alarm &&
                    renraku_safe->reset_strike_team_stage &&
                    renraku_safe->defer_alarm_transition &&
                    renraku_safe_state.at("renraku_map_overlay"),
                "0x540D6 Lua policy did not apply its gated one-shot reward")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    const auto fuchi_safe_unarmed =
        scripts.resolve_field_safe_action(0x28U, false, false);
    const auto fuchi_safe =
        scripts.resolve_field_safe_action(0x28U, false, true);
    const auto fuchi_safe_state = scripts.story_state();
    const auto fuchi_safe_repeat =
        scripts.resolve_field_safe_action(0x28U, false, true);
    if (!expect(fuchi_safe_unarmed.has_value() &&
                    fuchi_safe_unarmed->action ==
                        ScriptFieldSafeAction::none &&
                    fuchi_safe.has_value() &&
                    fuchi_safe->action ==
                        ScriptFieldSafeAction::fuchi_prototype_cyberheart &&
                    !fuchi_safe->raise_alarm &&
                    fuchi_safe_state.at("cyberheart_safe") &&
                    fuchi_safe_repeat.has_value() &&
                    fuchi_safe_repeat->action ==
                        ScriptFieldSafeAction::none,
                "0x541B2 Lua policy did not enforce its arm and one-shot gates")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    const auto world_list_schedule =
        scripts.should_rebuild_actor_target_lists(
            ScriptActorTargetListRebuildFacts{
                static_cast<std::uint16_t>(
                    srx::AiTuning::WORLD_TARGET_LIST_PHASE),
                false});
    const auto runner_list_schedule =
        scripts.should_rebuild_actor_target_lists(
            ScriptActorTargetListRebuildFacts{
                static_cast<std::uint16_t>(
                    srx::AiTuning::RUNNER_TARGET_LIST_PHASE),
                false});
    const auto encounter_list_schedule =
        scripts.should_rebuild_actor_target_lists(
            ScriptActorTargetListRebuildFacts{
                0U,
                static_cast<std::uint16_t>(srx::AiTuning::WORD_MAX)});
    if (!expect(world_list_schedule.has_value() &&
                    world_list_schedule->rebuild_world &&
                    !world_list_schedule->rebuild_runner &&
                    runner_list_schedule.has_value() &&
                    !runner_list_schedule->rebuild_world &&
                    runner_list_schedule->rebuild_runner &&
                    encounter_list_schedule.has_value() &&
                    encounter_list_schedule->rebuild_world &&
                    encounter_list_schedule->rebuild_runner,
                "Lua target-list rebuild cadence did not cross the C++ bridge")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    const auto player_attack_delay = scripts.player_weapon_action_delay(
        0U, 0U, 0U,
        static_cast<std::uint8_t>(srx::ItemId::WARHAWK),
        ScriptPlayerDelayPurpose::weapon_attack);
    const auto player_reload_action_delay =
        scripts.player_weapon_action_delay(
            0U, 0U, 0U,
            static_cast<std::uint8_t>(srx::ItemId::WARHAWK),
            ScriptPlayerDelayPurpose::reload_action);
    const auto player_shared_action_delay = scripts.player_weapon_action_delay(
        0U, 0U, 0U,
        static_cast<std::uint8_t>(srx::ItemId::WARHAWK),
        ScriptPlayerDelayPurpose::shared_action);
    if (!expect(
            player_attack_delay == static_cast<std::int16_t>(
                srx::v(srx::ActionDelay::BASE) / 2) &&
                player_reload_action_delay == static_cast<std::int16_t>(
                    srx::v(srx::ActionDelay::BASE) *
                    srx::v(srx::ActionDelayMode::DOUBLE)) &&
                player_shared_action_delay == static_cast<std::int16_t>(
                    srx::v(srx::ActionDelay::BASE)),
            "player weapon delay bridge did not resolve Lua-owned modes")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    const auto ilene_gate_actors =
        scripts.world_activity_actors_for_script(13U, 3U);
    const auto absent_scene_script_actors =
        scripts.world_activity_actors_for_script(13U, 2U);
    const auto ilene_pending_list =
        scripts.world_activity_actors_for_activity_id(
            20U, "scene_20_ilene_activity");
    const auto spirit_eyes_entry_list =
        scripts.world_activity_actors_for_activity_id(47U, "mode_13_entry");
    const auto mako_activity_actors =
        scripts.world_activity_actors_for_activity_id("club_penumbra_mako");
    const auto ito_activity_actors =
        scripts.world_activity_actors_for_activity_id("matchstick_ito");
    const auto ito_activity_lookup_failure = scripts.failure();
    const auto ito_source_activity_id =
        scripts.activity_id_for_source_group(47U, 0x1E5C4U);
    const auto spirit_eyes_entry_failure = scripts.failure();
    const auto ilene_selected_pending_list =
        scripts.pending_world_activity_id_for_scene(20U, false, true);
    const auto ilene_blocked_pending_list =
        scripts.pending_world_activity_id_for_scene(20U, true, true);
    const auto seed_contact_actor = [&scripts](
        const std::string_view actor_id,
        const std::uint16_t scene_id,
        const std::string_view profile_id,
        const std::uint16_t entity_kind) {
        ScriptActorBehaviorContext context{};
        context.profile_id = profile_id;
        context.entity_kind = entity_kind;
        context.instance_id = actor_id;
        context.spawn = true;
        context.dynamic_world_encounter_actor = true;
        context.world_activity_script_actor = true;
        context.source_record_slot = 3U;
        context.source_actor_slot = 3U;
        set_actor_facts_from_fixture_record(context, 0x01U, 0U, 0U,
                                            0x08U);
        context.movement_scene_id = scene_id;
        return scripts.actor_heartbeat(context).has_value();
    };
    const bool seeded_aragorn_contact_actor = seed_contact_actor(
        "qa_aragorn_contact", 34U,
        "pedestrian_k0b_none00", 11U);
    const bool seeded_ilene_contact_actor = seed_contact_actor(
        "qa_ilene_contact", 20U,
        "pedestrian_k0b_none00", 11U);
    // [C] ROM 0xED60's generic 0x1F146 callback and the 0xECCC special
    // branches retain their outcomes through stable activity IDs and typed
    // handlers; ROM list addresses and row positions are no longer Lua input.
    using ContactHandler = ScriptFieldActorContactHandler;
    using ContactAction = ScriptFieldActorContactAction;
    const auto aragorn_contact_route = scripts.field_actor_contact_task(
        34U, "qa_aragorn_contact", "scene_34_story_contact",
        ContactHandler::world_effect);
    const auto ilene_contact_route = scripts.field_actor_contact_task(
        20U, "qa_ilene_contact", "scene_20_ilene_activity",
        ContactHandler::pending_world_effect);
    const auto unrelated_contact_route = scripts.field_actor_contact_task(
        20U, "qa_ilene_contact", "scene_20_ilene_activity",
        ContactHandler::world_effect);
    const auto random_pedestrian_effect_route =
        scripts.field_actor_contact_task(
            0x15U, "qa_random_pedestrian",
            "scene_21_pedestrian_first",
            ContactHandler::world_effect);
    const auto generic_scene_10_contact_route =
        scripts.field_actor_contact_task(
            10U, "field_activity_scene_10_default_script_actor_0",
            "scene_10_default_script", ContactHandler::ordinary);
    const auto generic_scene_10_response =
        scripts.generic_field_contact_dialogue(
            10U, "scene_10_default_script", 4U);
    const auto ricky_neutral_response =
        scripts.generic_field_contact_dialogue(
            19U, "scene_19_script", 0U, 0);
    const auto ricky_receptive_response =
        scripts.generic_field_contact_dialogue(
            19U, "scene_19_script", 0U, 4);
    const auto ricky_hostile_response =
        scripts.generic_field_contact_dialogue(
            19U, "scene_19_script", 0U, -1);
    // [C] Scene-10 event 6's spawn record at 0x17018 installs template
    // 0x171A2; its +0x9E byte selects group 2 through 0x21174/0xFE640,
    // resolving row 0xFEB4C and text 0x100A0C. The generated catalog must
    // expose this previously unlisted bit-4 contact.
    const auto unsupported_scene_10_response =
        scripts.generic_field_contact_dialogue(
            10U, "scene_10_event_6_script", 2U);
    bool conditional_candidate_table_valid = true;
    std::size_t conditional_candidate_count = 0U;
    for (std::uint16_t scene = 0x15U; scene <= 0x2BU; ++scene) {
        const auto candidates =
            scripts.conditional_actor_candidates_for_scene(scene);
        if (!candidates.has_value() || candidates->size() != 3U) {
            conditional_candidate_table_valid = false;
            break;
        }
        conditional_candidate_count += candidates->size();
        for (std::size_t index = 0U; index < candidates->size(); ++index) {
            const auto& candidate = (*candidates)[index];
            if (candidate.scene_id != scene ||
                candidate.choice != index + 1U ||
                candidate.candidate_id !=
                    "scene_" + std::to_string(scene) + "_pedestrian_" +
                        (candidate.choice == 1U ? "first" :
                         candidate.choice == 2U ? "second" : "unreachable") ||
                candidate.entity_kind != 11U ||
                candidate.palette_line != 3U ||
                candidate.profile_id != "pedestrian_k0b_none00" ||
                candidate.source_spawn_state_flags != 0x08U ||
                candidate.selection_group !=
                    "scene-" + std::to_string(scene) + "-one-of-three") {
                conditional_candidate_table_valid = false;
                break;
            }
        }
        if (!conditional_candidate_table_valid) {
            break;
        }
    }
    const auto non_candidate_scene =
        scripts.conditional_actor_candidates_for_scene(20U);
    const auto first_candidate_scene =
        scripts.conditional_actor_candidates_for_scene(0x15U);
    bool reachable_random_contact_routes_valid = true;
    std::size_t reachable_random_contact_route_count = 0U;
    for (std::uint16_t scene = 0x15U; scene <= 0x2BU; ++scene) {
        const auto candidates =
            scripts.conditional_actor_candidates_for_scene(scene);
        if (!candidates.has_value()) {
            reachable_random_contact_routes_valid = false;
            break;
        }
        for (const auto& candidate : *candidates) {
            // ROM 0xA800's bound-2 sample reaches choices 1 and 2 only.
            if (candidate.choice > 2U) {
                continue;
            }
            const auto route = scripts.field_actor_contact_task(
                scene, "qa_random_pedestrian", candidate.candidate_id,
                ContactHandler::ordinary);
            if (!route || *route !=
                              ContactAction::random_pedestrian_contact) {
                reachable_random_contact_routes_valid = false;
                break;
            }
            ++reachable_random_contact_route_count;
        }
        if (!reachable_random_contact_routes_valid) {
            break;
        }
    }
    std::size_t conditional_random_calls = 0U;
    const auto conditional_roll = [&conditional_random_calls](
                                     const std::uint16_t roll) {
        return [roll, &conditional_random_calls](const std::uint16_t bound)
                   -> std::optional<std::uint16_t> {
            ++conditional_random_calls;
            if (bound != 2U) return std::nullopt;
            return roll;
        };
    };
    const auto unexpected_conditional_roll =
        [&conditional_random_calls](const std::uint16_t)
            -> std::optional<std::uint16_t> {
        ++conditional_random_calls;
        return std::nullopt;
    };
    const bool initial_conditional_selection_reset =
        scripts.reset_conditional_actor_selection();
    const auto no_actor_selection = scripts
        .resolve_conditional_actor_selection(
            0x15U, ScriptConditionalActorSelectionContext{},
            unexpected_conditional_roll);

    ScriptConditionalActorSelectionContext story_contact_context{};
    story_contact_context.activity_state =
        ScriptSceneActivityState::story_interaction_active;
    const auto story_contact_selection =
        scripts.resolve_conditional_actor_selection(
            0x22U, story_contact_context, unexpected_conditional_roll);

    auto blocked_story_context = story_contact_context;
    blocked_story_context.activity_state =
        ScriptSceneActivityState::other_activity_active;
    const auto blocked_story_selection =
        scripts.resolve_conditional_actor_selection(
            0x22U, blocked_story_context, unexpected_conditional_roll);

    ScriptConditionalActorSelectionContext pending_context{};
    pending_context.activity_state =
        ScriptSceneActivityState::queued_activity;
    pending_context.active_offer_id = "employee_recruitment";
    pending_context.scene_mode = ScriptFieldSceneMode::building;
    const auto pending_selection = scripts.resolve_conditional_actor_selection(
        0x15U, pending_context, unexpected_conditional_roll);

    // Run variants arrive as canonical gameplay identities at the selector.
    auto package_recovery_context = pending_context;
    package_recovery_context.activity_state = ScriptSceneActivityState::idle;
    package_recovery_context.active_offer_id = "package_recovery";
    package_recovery_context.recruitment_encounter_ready = true;
    const auto package_recovery_selection =
        scripts.resolve_conditional_actor_selection(
            0x15U, package_recovery_context,
            unexpected_conditional_roll);
    auto other_offer_context = package_recovery_context;
    other_offer_context.active_offer_id = "bodyguard_escort";
    const auto other_offer_selection =
        scripts.resolve_conditional_actor_selection(
            0x15U, other_offer_context, unexpected_conditional_roll);
    auto rejected_mode_context = package_recovery_context;
    rejected_mode_context.active_offer_id = "employee_recruitment";
    rejected_mode_context.scene_mode = ScriptFieldSceneMode::street;
    const auto rejected_mode_selection =
        scripts.resolve_conditional_actor_selection(
            0x15U, rejected_mode_context, unexpected_conditional_roll);

    ScriptConditionalActorSelectionContext late_effect_context{};
    late_effect_context.active_offer_id = "employee_recruitment";
    late_effect_context.scene_mode = ScriptFieldSceneMode::building;
    late_effect_context.recruitment_encounter_ready = false;
    const auto late_effect_selection =
        scripts.resolve_conditional_actor_selection(
            0x15U, late_effect_context, conditional_roll(1U));
    auto resumed_effect_context = late_effect_context;
    resumed_effect_context.recruitment_encounter_ready = true;
    const auto resumed_effect_selection =
        scripts.resolve_conditional_actor_selection(
            0x15U, resumed_effect_context, unexpected_conditional_roll);

    const bool choice_one_selection_reset =
        scripts.reset_conditional_actor_selection();
    auto reachable_choice_one_context = late_effect_context;
    reachable_choice_one_context.recruitment_encounter_ready = true;
    const auto reachable_choice_one_selection =
        scripts.resolve_conditional_actor_selection(
            0x15U, reachable_choice_one_context, conditional_roll(0U));

    const bool blocked_spawn_selection_reset =
        scripts.reset_conditional_actor_selection();
    auto blocked_spawn_context = late_effect_context;
    blocked_spawn_context.recruitment_encounter_ready = false;
    const auto blocked_spawn_selection =
        scripts.resolve_conditional_actor_selection(
            0x15U, blocked_spawn_context, conditional_roll(0U));

    const bool conditional_selection_matrix_valid =
        initial_conditional_selection_reset &&
        choice_one_selection_reset && blocked_spawn_selection_reset &&
        no_actor_selection.has_value() &&
        no_actor_selection->kind ==
            ScriptConditionalActorSelectionKind::none &&
        story_contact_selection.has_value() &&
        story_contact_selection->kind ==
            ScriptConditionalActorSelectionKind::story_contact &&
        story_contact_selection->selection_id == "scene_34_story_contact" &&
        story_contact_selection->selection_variant ==
            ScriptConditionalActorVariant::none &&
        !story_contact_selection->choice_changed &&
        blocked_story_selection.has_value() &&
        blocked_story_selection->kind ==
            ScriptConditionalActorSelectionKind::none &&
        pending_selection.has_value() &&
        pending_selection->kind ==
            ScriptConditionalActorSelectionKind::pending_world_activity &&
        pending_selection->selection_id == "scene_20_ilene_activity" &&
        package_recovery_selection.has_value() &&
        package_recovery_selection->kind ==
            ScriptConditionalActorSelectionKind::none &&
        other_offer_selection.has_value() &&
        other_offer_selection->kind ==
            ScriptConditionalActorSelectionKind::none &&
        rejected_mode_selection.has_value() &&
        rejected_mode_selection->kind ==
            ScriptConditionalActorSelectionKind::none &&
        late_effect_selection.has_value() &&
        late_effect_selection->kind ==
            ScriptConditionalActorSelectionKind::none &&
        late_effect_selection->selection_variant ==
            ScriptConditionalActorVariant::second &&
        late_effect_selection->choice_changed &&
        resumed_effect_selection.has_value() &&
        resumed_effect_selection->kind ==
            ScriptConditionalActorSelectionKind::random_pedestrian &&
        resumed_effect_selection->selection_variant ==
            ScriptConditionalActorVariant::second &&
        resumed_effect_selection->selection_id ==
            (first_candidate_scene.has_value() &&
                     first_candidate_scene->size() > 1U
                 ? first_candidate_scene->at(1U).candidate_id
                 : std::string{}) &&
        !resumed_effect_selection->choice_changed &&
        reachable_choice_one_selection.has_value() &&
        reachable_choice_one_selection->kind ==
            ScriptConditionalActorSelectionKind::random_pedestrian &&
        reachable_choice_one_selection->selection_variant ==
            ScriptConditionalActorVariant::first &&
        reachable_choice_one_selection->selection_id ==
            (first_candidate_scene.has_value() &&
                     !first_candidate_scene->empty()
                 ? first_candidate_scene->front().candidate_id
                 : std::string{}) &&
        reachable_choice_one_selection->choice_changed &&
        blocked_spawn_selection.has_value() &&
        blocked_spawn_selection->kind ==
            ScriptConditionalActorSelectionKind::none &&
        blocked_spawn_selection->selection_variant ==
            ScriptConditionalActorVariant::first &&
        blocked_spawn_selection->choice_changed &&
        conditional_random_calls == 3U;
    if (!expect(conditional_selection_matrix_valid,
                "Lua conditional actor selector decision matrix mismatch")) {
        std::cerr << "conditional random calls: "
                  << conditional_random_calls << "; runtime error: "
                  << scripts.failure() << '\n';
        return 1;
    }

    auto wide_mode_context = late_effect_context;
    wide_mode_context.scene_mode = ScriptFieldSceneMode::unknown;
    const auto wide_mode_selection =
        scripts.resolve_conditional_actor_selection(
            0x15U, wide_mode_context, unexpected_conditional_roll);
    if (!expect(wide_mode_selection.has_value() &&
                    wide_mode_selection->kind ==
                        ScriptConditionalActorSelectionKind::none &&
                    conditional_random_calls == 3U,
                "A800 accepted an unknown semantic field mode")) {
        std::cerr << "unknown scene-mode rejection failure: "
                  << scripts.failure() << '\n';
        return 1;
    }

    const bool wide_effect_mismatch_reset =
        scripts.reset_conditional_actor_selection();
    auto wide_effect_context = late_effect_context;
    wide_effect_context.recruitment_encounter_ready = false;
    const auto wide_effect_mismatch =
        scripts.resolve_conditional_actor_selection(
            0x15U, wide_effect_context, conditional_roll(0U));
    if (!expect(wide_effect_mismatch_reset &&
                    wide_effect_mismatch.has_value() &&
                    wide_effect_mismatch->kind ==
                        ScriptConditionalActorSelectionKind::none &&
                    wide_effect_mismatch->selection_variant ==
                        ScriptConditionalActorVariant::first &&
                    wide_effect_mismatch->choice_changed &&
                    conditional_random_calls == 4U,
                "A800 compared effect-index words as byte values")) {
        std::cerr << "wide effect-index mismatch failure: "
                  << scripts.failure() << '\n';
        return 1;
    }

    const bool equal_wide_effect_reset =
        scripts.reset_conditional_actor_selection();
    wide_effect_context.recruitment_encounter_ready = true;
    const auto equal_wide_effect_selection =
        scripts.resolve_conditional_actor_selection(
            0x15U, wide_effect_context, conditional_roll(0U));
    if (!expect(equal_wide_effect_reset &&
                    equal_wide_effect_selection.has_value() &&
                    equal_wide_effect_selection->kind ==
                        ScriptConditionalActorSelectionKind::random_pedestrian &&
                    equal_wide_effect_selection->selection_variant ==
                        ScriptConditionalActorVariant::first &&
                    conditional_random_calls == 5U,
                "A800 rejected equal 16-bit effect indices")) {
        std::cerr << "wide effect-index equality failure: "
                  << scripts.failure() << '\n';
        return 1;
    }
    const auto consumed_conditional_choice =
        scripts.consume_conditional_actor_selection();
    const auto empty_conditional_choice =
        scripts.consume_conditional_actor_selection();
    const auto reselection_after_source_consume =
        scripts.resolve_conditional_actor_selection(
            0x15U, wide_effect_context, conditional_roll(1U));
    if (!expect(consumed_conditional_choice ==
                    std::optional<ScriptConditionalActorVariant>{
                        ScriptConditionalActorVariant::first} &&
                    empty_conditional_choice ==
                    std::optional<ScriptConditionalActorVariant>{
                        ScriptConditionalActorVariant::none} &&
                    reselection_after_source_consume.has_value() &&
                    reselection_after_source_consume->kind ==
                        ScriptConditionalActorSelectionKind::random_pedestrian &&
                    reselection_after_source_consume->selection_variant ==
                        ScriptConditionalActorVariant::second &&
                    reselection_after_source_consume->choice_changed &&
                    conditional_random_calls == 6U,
                "ROM 0x1E45E did not consume and clear the Lua FFE183 choice")) {
        std::cerr << "conditional actor source consume failure: "
                  << scripts.failure() << '\n';
        return 1;
    }
    if (!expect(
            spirit_eyes_entry_list.has_value() &&
                spirit_eyes_entry_list->size() == 5U &&
                spirit_eyes_entry_list->front().scene_id == 47U &&
                spirit_eyes_entry_list->front().activity_id == "mode_13_entry" &&
                spirit_eyes_entry_list->front().instance_id ==
                    "field_activity_mode_13_entry_actor_0" &&
                spirit_eyes_entry_list->front().source_order == 0U &&
                spirit_eyes_entry_list->front().world_x == 0x5980U &&
                spirit_eyes_entry_list->front().world_y == 0x0E80U,
            "semantic mode-13 actor list did not resolve its five ROM records")) {
        std::cerr << "mode-13 actor list failure: "
                  << spirit_eyes_entry_failure
                  << " present=" << spirit_eyes_entry_list.has_value();
        if (spirit_eyes_entry_list.has_value()) {
            std::cerr << " count=" << spirit_eyes_entry_list->size();
        }
        std::cerr << '\n';
        return 1;
    }
    if (!expect(
            mako_activity_actors.has_value() &&
                mako_activity_actors->size() == 4U &&
                std::all_of(
                    mako_activity_actors->begin(),
                    mako_activity_actors->end(),
                    [](const ScriptWorldActivityActor& actor) {
                        return actor.activity_id == "club_penumbra_mako" &&
                               actor.instance_id.rfind(
                                   "field_activity_club_penumbra_mako_actor_",
                                   0U) == 0U;
                    }),
            "Mako actor content did not resolve through its semantic activity id")) {
        std::cerr << "Mako activity lookup failure: " << scripts.failure()
                  << '\n';
        return 1;
    }
    if (!expect(
            ito_activity_actors.has_value() &&
                ito_activity_actors->size() == 4U &&
                ito_source_activity_id ==
                    std::optional<std::string>{
                        "scene_47_alternate_activity"} &&
                ito_activity_actors->front().activity_id ==
                    "matchstick_ito" &&
                ito_activity_actors->front().profile_id ==
                    "strike_team_k07_item08" &&
                ito_activity_actors->at(1U).profile_id ==
                    "bodyguard_k05_item07" &&
                ito_activity_actors->at(1U).sprite_stem ==
                    "corp_guard_k05_item06" &&
                ito_activity_actors->at(2U).profile_id ==
                    "bodyguard_k05_item07" &&
                ito_activity_actors->at(2U).sprite_stem ==
                    "corp_guard_k05_item06" &&
                ito_activity_actors->back().profile_id ==
                    "pedestrian_k0b_none00",
            "Ito actor content did not resolve through its semantic activity id")) {
        std::cerr << "Ito activity lookup failure: "
                  << ito_activity_lookup_failure
                  << " source_group_id="
                  << (ito_source_activity_id.has_value()
                          ? *ito_source_activity_id
                          : std::string("missing"))
                  << " actor_count="
                  << (ito_activity_actors.has_value()
                          ? std::to_string(ito_activity_actors->size())
                          : std::string("missing"))
                  << '\n';
        return 1;
    }
    if (!expect(
            ilene_gate_actors.has_value() &&
                ilene_gate_actors->size() == 1U &&
                ilene_gate_actors->front().scene_id == 13U &&
                ilene_gate_actors->front().activity_id ==
                    "scene_13_ilene_gate_script" &&
                ilene_gate_actors->front().activity_kind ==
                    ScriptWorldActivityKind::scene_script &&
                ilene_gate_actors->front().source_order == 0U &&
                ilene_gate_actors->front().instance_id ==
                    "field_activity_scene_13_ilene_gate_script_actor_0" &&
                ilene_gate_actors->front().activity_probe_enabled &&
                ilene_gate_actors->front().actor_name == "lone11" &&
                ilene_gate_actors->front().profile_id ==
                    "lone11_k0a_item03" &&
                ilene_gate_actors->front().entity_kind == 10U &&
                ilene_gate_actors->front().sprite_stem ==
                    "actor-kind-10-palette-1" &&
                ilene_gate_actors->front().action_kind ==
                    ScriptActorActionKind::item &&
                ilene_gate_actors->front().action_code == 3U &&
                ilene_gate_actors->front().palette_line == 1U &&
                ilene_gate_actors->front().world_x == 0x1100U &&
                ilene_gate_actors->front().world_y == 0x0300U &&
                ilene_gate_actors->front().heading == 0xC000U &&
                ilene_gate_actors->front().source_spawn_state_flags == 0x10U &&
                ilene_gate_actors->front().source_interaction_flags == 0U &&
                ilene_gate_actors->front().physical_meter == 10U &&
                ilene_gate_actors->front().action_delay_modifier == 0U &&
                ilene_gate_actors->front().combatant.attributes.quickness == 3U &&
                ilene_gate_actors->front().combatant.attributes.intelligence == 2U &&
                ilene_gate_actors->front().combatant.mental_meter == 10U &&
                ilene_gate_actors->front().combatant.source_posture == 2U &&
                ilene_gate_actors->front().combatant.item_codes[0] == 4U &&
                ilene_gate_actors->front().combatant.item_codes[4] == 44U &&
                ilene_gate_actors->front().combatant
                        .weapon_action_policies[8].skill_group ==
                    ScriptWeaponSkillGroup::smgs &&
                ilene_gate_actors->front().combatant
                        .weapon_action_policies[8].difficulty_adjustment ==
                    3 &&
                ilene_gate_actors->front().combatant
                        .weapon_action_policies[8]
                        .benefits_from_targeting_assist &&
                ilene_gate_actors->front().combatant.skills.pistols == 3U &&
                absent_scene_script_actors.has_value() &&
                absent_scene_script_actors->empty() &&
                ilene_pending_list.has_value() &&
                ilene_pending_list->size() == 1U &&
                ilene_pending_list->front().scene_id == 20U &&
                ilene_pending_list->front().activity_kind ==
                    ScriptWorldActivityKind::event_driven &&
                ilene_pending_list->front().source_order == 0U &&
                ilene_pending_list->front().activity_id ==
                    "scene_20_ilene_activity" &&
                ilene_pending_list->front().activity_probe_enabled &&
                ilene_pending_list->front().profile_id ==
                    "lone11_k0a_item03" &&
                ilene_pending_list->front().entity_kind == 10U &&
                ilene_pending_list->front().sprite_stem ==
                    "actor-kind-10-palette-1" &&
                ilene_pending_list->front().action_kind ==
                    ScriptActorActionKind::item &&
                ilene_pending_list->front().action_code == 3U &&
                ilene_pending_list->front().world_x == 0x0E80U &&
                ilene_pending_list->front().world_y == 0x0700U &&
                ilene_pending_list->front().heading == 0x8000U &&
                ilene_pending_list->front().source_spawn_state_flags ==
                    0x08U &&
                ilene_selected_pending_list ==
                    std::optional<std::string>{
                        "scene_20_ilene_activity"} &&
                !ilene_blocked_pending_list.has_value() &&
                seeded_aragorn_contact_actor &&
                seeded_ilene_contact_actor &&
                aragorn_contact_route.has_value() &&
                *aragorn_contact_route == ContactAction::aragorn_contact &&
                ilene_contact_route.has_value() &&
                *ilene_contact_route == ContactAction::ilene_activity &&
                unrelated_contact_route.has_value() &&
                *unrelated_contact_route == ContactAction::start_activity &&
                random_pedestrian_effect_route.has_value() &&
                *random_pedestrian_effect_route ==
                    ContactAction::start_activity &&
                generic_scene_10_contact_route.has_value() &&
                *generic_scene_10_contact_route ==
                    ContactAction::generic_contact_dialogue &&
                generic_scene_10_response ==
                    std::optional<std::string>{"scene_10_default_neutral"} &&
                ricky_neutral_response == std::optional<std::string>{
                    "scene_19_group_0_default"} &&
                ricky_receptive_response == std::optional<std::string>{
                    "scene_19_group_0_high"} &&
                ricky_hostile_response == std::optional<std::string>{
                    "scene_19_group_0_negative"} &&
                unsupported_scene_10_response ==
                    std::optional<std::string>{"scene_10_group_2_default"} &&
                conditional_candidate_table_valid &&
                conditional_candidate_count == 69U &&
                reachable_random_contact_routes_valid &&
                reachable_random_contact_route_count == 46U &&
                non_candidate_scene.has_value() &&
                non_candidate_scene->empty() &&
                first_candidate_scene.has_value() &&
                first_candidate_scene->front().choice == 1U &&
                first_candidate_scene->front().candidate_id ==
                    "scene_21_pedestrian_first" &&
                first_candidate_scene->front().profile_id ==
                    "pedestrian_k0b_none00" &&
                first_candidate_scene->front().world_x == 0x2800U &&
                first_candidate_scene->front().world_y == 0x0580U &&
                first_candidate_scene->front().heading == 0xC000U &&
                first_candidate_scene->front().source_spawn_state_flags ==
                    0x08U &&
                scripts.failure().empty(),
            "host candidate catalog did not resolve the typed scene actors")) {
        const auto print_route = [](
            const std::string_view label,
            const std::optional<ScriptFieldActorContactAction>& route) {
            std::cerr << label << '=';
            if (!route.has_value()) {
                std::cerr << "<missing>";
            } else {
                std::cerr << static_cast<unsigned>(*route);
            }
            std::cerr << ' ';
        };
        std::cerr << "contact actor seeds=" << seeded_aragorn_contact_actor
                  << ',' << seeded_ilene_contact_actor << ' ';
        print_route("aragorn", aragorn_contact_route);
        print_route("ilene", ilene_contact_route);
        print_route("unrelated", unrelated_contact_route);
        print_route("generic_scene10", generic_scene_10_contact_route);
        std::cerr << "generic response="
                  << (generic_scene_10_response.has_value()
                          ? *generic_scene_10_response
                          : std::string("<missing>"))
                  << ' ';
        std::cerr << "scene script actor lookup: " << scripts.failure()
                  << '\n';
        return 1;
    }

    // Midpoints select the source probability bands while passing Lua a
    // normalized weighted-choice value: first pair, one sum-2 pair, and one
    // sum-6 pair, respectively (ROM 0x59986 / 0x1D70E4).
    const auto redmond_creature_sequence =
        scripts.resolve_field_encounter(0U, 0.02);
    const auto barrens_creature_sequence =
        scripts.resolve_field_encounter(2U, 0.18);
    const auto lone_star_sequence =
        scripts.resolve_field_encounter(1U, 0.18);
    const auto elven_mage_sequence =
        scripts.resolve_field_encounter(3U, 0.02);
    const auto scene26_security_plate =
        scripts.resolve_field_encounter(26U, 0.82);
    const auto redmond_grenade_seller =
        scripts.resolve_field_encounter(0U, 0.82);
    if (!redmond_creature_sequence.has_value() ||
        !barrens_creature_sequence.has_value() ||
        !lone_star_sequence.has_value() ||
        !elven_mage_sequence.has_value() ||
        !scene26_security_plate.has_value() ||
        !redmond_grenade_seller.has_value()) {
        std::cerr << "encounter lookup presence: redmond="
                  << redmond_creature_sequence.has_value()
                  << " barrens=" << barrens_creature_sequence.has_value()
                  << " lone_star=" << lone_star_sequence.has_value()
                  << " elven_mage=" << elven_mage_sequence.has_value()
                  << " scene26_security_plate="
                  << scene26_security_plate.has_value()
                  << " redmond_grenade_seller="
                  << redmond_grenade_seller.has_value()
                  << " detail=" << scripts.failure() << '\n';
        return 1;
    }
    // ROM 0x59986 uses the scene's context group with the 0x1D70E4
    // availability table. The two bound-five random values form 25 equally
    // likely pairs; the weighted native content must preserve scene 2's
    // resulting event and actor-sequence frequencies.
    constexpr std::array<std::pair<std::string_view, std::uint8_t>, 6U>
        scene_two_expected_outcomes{{
            {"event.urban_disturbance", 1U},
            {"event.haggard_man_collapse", 2U},
            {"scene2.world_effect.weenr1", 8U},
            {"scene2.world_effect.weenr1.then.weenr1", 10U},
            {"event.alley_grenade_seller", 3U},
            {"scene2.world_effect.weenr2.then.weenr1.then.weenr1", 1U},
        }};
    std::array<std::uint8_t, scene_two_expected_outcomes.size()>
        scene_two_observed_outcomes{};
    bool all_scene_two_selections_resolved = true;
    for (std::size_t ticket = 0U; ticket < 25U; ++ticket) {
        const auto outcome = scripts.resolve_field_encounter(
            2U, (static_cast<double>(ticket) + 0.5) / 25.0);
        if (!outcome.has_value()) {
            all_scene_two_selections_resolved = false;
            continue;
        }
        const auto found = std::find_if(
            scene_two_expected_outcomes.begin(),
            scene_two_expected_outcomes.end(),
            [&outcome](const auto& expected) {
                return expected.first == outcome->outcome_id;
            });
        if (found == scene_two_expected_outcomes.end()) {
            all_scene_two_selections_resolved = false;
            continue;
        }
        ++scene_two_observed_outcomes[static_cast<std::size_t>(
            found - scene_two_expected_outcomes.begin())];
    }
    for (std::size_t index = 0U;
         index < scene_two_expected_outcomes.size(); ++index) {
        all_scene_two_selections_resolved =
            all_scene_two_selections_resolved &&
            scene_two_observed_outcomes[index] ==
                scene_two_expected_outcomes[index].second;
    }
    if (!expect(all_scene_two_selections_resolved,
                "weighted field outcomes did not preserve all 25 scene-2 source pairs")) {
        std::cerr << "scene-2 weighted selection detail="
                  << scripts.failure() << '\n';
        return 1;
    }
    // The context lookup at 0x3312 and availability table at 0x1D70E4 cover
    // all 56 field scenes. Exhaust every weighted slot in each scene so every
    // extracted dialogue and dynamic actor group crosses the native boundary.
    bool every_scene_outcome_resolved = true;
    std::uint16_t first_unresolved_scene = 0U;
    std::uint8_t first_unresolved_ticket = 0U;
    std::string first_unresolved_detail;
    for (std::uint16_t scene_id = 0U; scene_id < 56U; ++scene_id) {
        for (std::uint8_t ticket = 0U; ticket < 25U; ++ticket) {
            const auto outcome = scripts.resolve_field_encounter(
                scene_id, (static_cast<double>(ticket) + 0.5) / 25.0);
            if (!outcome.has_value() || outcome->scene_id != scene_id ||
                outcome->outcome_id.empty()) {
                if (every_scene_outcome_resolved) {
                    first_unresolved_scene = scene_id;
                    first_unresolved_ticket = ticket;
                    first_unresolved_detail = scripts.failure();
                }
                every_scene_outcome_resolved = false;
            }
        }
    }
    if (!expect(every_scene_outcome_resolved,
                "some weighted field scene outcome lacks semantic runtime content")) {
        std::cerr << "unresolved scene=" << first_unresolved_scene
                  << " weighted_ticket="
                  << static_cast<unsigned>(first_unresolved_ticket)
                  << " detail=" << first_unresolved_detail << '\n';
        return 1;
    }
    // ROM 0x55828 follows each linked actor's +0xA0 profile selector; the
    // host restores it from profile_id after Lua returns the selected actors.
    if (!expect(redmond_creature_sequence->actors.size() == 2U &&
                    redmond_creature_sequence->actors[0].profile_id ==
                        "hell_hound_k0c_none00" &&
                    redmond_creature_sequence->actors[0].combatant.
                            linked_action_profile_index == 0U &&
                    redmond_creature_sequence->actors[1].profile_id ==
                        "vampire_k09_none00" &&
                    redmond_creature_sequence->actors[1].combatant.
                            linked_action_profile_index == 0U,
                "native encounter binding did not restore action profiles by actor identity")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    // ROM 0x21036 exposes the concealed-plate MORE prompt; 0x2112C exposes
    // Attack, buy-grenades, and leave choices. These are named intent IDs,
    // while the offline extractor retains the source dispatcher evidence.
    if (!expect(
            scene26_security_plate->kind ==
                    ScriptFieldEncounterOutcomeKind::dialogue_event &&
                scene26_security_plate->outcome_id ==
                    "event.concealed_security_plate" &&
                scene26_security_plate->event_id ==
                    "concealed_security_plate" &&
                scene26_security_plate->choices.size() == 1U &&
                scene26_security_plate->choices[0].id == "continue" &&
                scene26_security_plate->choices[0].label ==
                    "|          < MORE >" &&
                redmond_grenade_seller->kind ==
                    ScriptFieldEncounterOutcomeKind::dialogue_event &&
                redmond_grenade_seller->outcome_id ==
                    "event.alley_grenade_seller" &&
                redmond_grenade_seller->event_id ==
                    "alley_grenade_seller" &&
                redmond_grenade_seller->choices.size() == 3U &&
                redmond_grenade_seller->choices[0].id == "attack" &&
                redmond_grenade_seller->choices[1].id == "buy_grenades" &&
                redmond_grenade_seller->choices[2].id == "leave" &&
                redmond_grenade_seller->choices[1].label ==
                    "I'll take the Grenades.",
            "world encounter prompts did not resolve to named events and player intents")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    if (!expect(
            redmond_creature_sequence.has_value() &&
                redmond_creature_sequence->kind ==
                    ScriptFieldEncounterOutcomeKind::
                        dynamic_world_effect_sequence &&
                redmond_creature_sequence->scene_id == 0U &&
                redmond_creature_sequence->actors.size() == 2U &&
                redmond_creature_sequence->actors[0].actor_name ==
                    "Hell Hound" &&
                redmond_creature_sequence->actors[0].entity_kind == 12U &&
                redmond_creature_sequence->actors[0].physical_meter == 10U &&
                redmond_creature_sequence->actors[1].actor_name == "vampire" &&
                redmond_creature_sequence->actors[1].entity_kind == 9U &&
                redmond_creature_sequence->actors[1].physical_meter == 10U &&
                barrens_creature_sequence.has_value() &&
                barrens_creature_sequence->actors.size() == 1U &&
                barrens_creature_sequence->actors[0].actor_name == "weenr1" &&
                barrens_creature_sequence->actors[0].physical_meter == 10U &&
                lone_star_sequence.has_value() &&
                lone_star_sequence->actors.size() == 2U &&
                lone_star_sequence->actors[0].actor_name == "lone11" &&
                lone_star_sequence->actors[0].physical_meter == 10U &&
                lone_star_sequence->actors[1].actor_name == "lonemage" &&
                lone_star_sequence->actors[1].action_kind ==
                    ScriptActorActionKind::spell &&
                lone_star_sequence->actors[1].physical_meter == 10U &&
                lone_star_sequence->actors[1].combatant
                        .attributes.body == 3U &&
                lone_star_sequence->actors[1].combatant
                        .attributes.quickness == 5U &&
                lone_star_sequence->actors[1].combatant
                        .attributes.strength == 2U &&
                lone_star_sequence->actors[1].combatant
                        .attributes.intelligence == 6U &&
                lone_star_sequence->actors[1].combatant
                        .attributes.willpower == 6U &&
                lone_star_sequence->actors[1].combatant.spell_trial_cap == 6U &&
                lone_star_sequence->actors[1].combatant
                        .weapon_action_policies[8].difficulty_adjustment ==
                    3 &&
                !lone_star_sequence->actors[1].combatant
                     .weapon_action_policies[8]
                     .benefits_from_targeting_assist &&
                lone_star_sequence->actors[1].combatant.skills.sorcery == 4U &&
                lone_star_sequence->actors[1].combatant.skills.firearms == 2U &&
                lone_star_sequence->actors[1].combatant.skills.pistols == 0U &&
                lone_star_sequence->actors[1].combatant.skills.smgs == 0U &&
                lone_star_sequence->actors[1].combatant.skills.shotguns == 0U &&
                lone_star_sequence->actors[1].combatant
                        .force == 2U &&
                elven_mage_sequence.has_value() &&
                elven_mage_sequence->actors.size() == 1U &&
                elven_mage_sequence->actors[0].combatant
                        .force == 2U,
            "ROM field encounter catalog did not resolve creature and Lone Star sequences")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    struct RunTargetActorGroupCase {
        std::string_view actor_group_id;
        std::string_view sequence_id;
    };
    constexpr std::array<RunTargetActorGroupCase, 3> run_target_groups{{
        {"gang_contract.ork_gang", "gang_contract.ork_gang"},
        {"gang_contract.halloweeners", "gang_contract.halloweeners"},
        {"gang_contract.eye_fivers", "gang_contract.eye_fivers"},
    }};
    constexpr std::array<std::array<std::uint16_t, 2>, 4>
        run_target_spawn_positions{{
            {0x0700U, 0x0380U},
            {0x0C00U, 0x0380U},
            {0x1100U, 0x0500U},
            {0x1100U, 0x0A80U},
        }};
    for (const auto& group : run_target_groups) {
        const auto actors = scripts.resolve_run_target_actor_group(
            group.actor_group_id);
        bool actors_in_source_order = actors.has_value() &&
                                      actors->actors.size() == 4U;
        if (actors_in_source_order) {
            for (std::size_t index = 0U; index < actors->actors.size(); ++index) {
                const auto& actor = actors->actors[index];
                actors_in_source_order = actors_in_source_order &&
                    actor.sequence_id == group.sequence_id &&
                    !actor.profile_id.empty() && !actor.sprite_stem.empty() &&
                    actor.run_target_spawn_x ==
                        run_target_spawn_positions[index][0] &&
                    actor.run_target_spawn_y ==
                        run_target_spawn_positions[index][1] &&
                    actor.source_order == index;
            }
        }
        const bool run_target_group_resolved =
            actors.has_value() &&
            actors->kind == ScriptFieldEncounterOutcomeKind::
                dynamic_world_effect_sequence &&
            actors->placement_policy ==
                ScriptFieldEncounterPlacementPolicy::explicit_actor_positions &&
            actors->scene_id == 15U && actors->actors.size() == 4U &&
            actors_in_source_order;
        if (!run_target_group_resolved) {
            std::cerr << "run target group=" << group.actor_group_id
                      << " resolved=" << actors.has_value();
            if (actors.has_value()) {
                std::cerr << " scene=" << actors->scene_id
                          << " count=" << actors->actors.size();
                for (const auto& actor : actors->actors) {
                    std::cerr << " [sequence=" << actor.sequence_id
                              << " order=" << actor.source_order
                              << " spawn="
                              << actor.run_target_spawn_x.value_or(65536U)
                              << ','
                              << actor.run_target_spawn_y.value_or(65536U)
                              << ']';
                }
            }
            std::cerr << " script_failure=" << scripts.failure() << '\n';
        }
        if (!expect(
                run_target_group_resolved,
                "ROM run-target actor group did not preserve its ordered source list")) {
            return 1;
        }
    }
    if (!expect(
            !scripts.resolve_run_target_actor_group(
                "gang_contract.not_a_group").has_value(),
            "non-target map event resolved a gang-contract actor group")) {
        return 1;
    }

    ScriptFieldEncounterTriggerInput encounter_trigger{};
    encounter_trigger.scene_id = 2U;
    encounter_trigger.encounter_check_due = true;
    const auto gate_requests_roll =
        scripts.evaluate_field_encounter_trigger(encounter_trigger);
    encounter_trigger.encounter_check_due = false;
    const auto gate_waits_for_cadence =
        scripts.evaluate_field_encounter_trigger(encounter_trigger);
    encounter_trigger.encounter_check_due = true;
    encounter_trigger.display_busy = true;
    const auto gate_respects_delay =
        scripts.evaluate_field_encounter_trigger(encounter_trigger);
    encounter_trigger.display_busy = false;
    encounter_trigger.leader_unseen = true;
    const auto gate_respects_protected_actor =
        scripts.evaluate_field_encounter_trigger(encounter_trigger);
    encounter_trigger.leader_unseen = false;
    encounter_trigger.world_activity_locked = true;
    const auto gate_respects_activity_lock =
        scripts.evaluate_field_encounter_trigger(encounter_trigger);
    encounter_trigger.world_activity_locked = false;
    encounter_trigger.combat_active = true;
    const auto gate_respects_active_combat =
        scripts.evaluate_field_encounter_trigger(encounter_trigger);
    encounter_trigger.alarm_active = true;
    const auto gate_alarm_allows_active_combat =
        scripts.evaluate_field_encounter_trigger(encounter_trigger);
    encounter_trigger.encounter_in_progress = true;
    const auto gate_respects_encounter_actor_count =
        scripts.evaluate_field_encounter_trigger(encounter_trigger);
    encounter_trigger.encounter_in_progress = false;
    encounter_trigger.alarm_active = false;
    encounter_trigger.combat_active = false;
    encounter_trigger.probability_sample = 4.0 / 65536.0;
    encounter_trigger.encounter_probability = 5.0 / 65536.0;
    const auto gate_accepts_below_threshold =
        scripts.evaluate_field_encounter_trigger(encounter_trigger);
    encounter_trigger.probability_sample = 5.0 / 65536.0;
    const auto gate_rejects_at_threshold =
        scripts.evaluate_field_encounter_trigger(encounter_trigger);
    encounter_trigger.alarm_active = true;
    encounter_trigger.combat_active = true;
    encounter_trigger.probability_sample = 0.0;
    const auto gate_selects_alarm_sequence =
        scripts.evaluate_field_encounter_trigger(encounter_trigger);
    if (!expect(
            gate_requests_roll ==
                ScriptFieldEncounterTriggerAction::sample_probability &&
                gate_waits_for_cadence ==
                    ScriptFieldEncounterTriggerAction::not_due &&
                gate_respects_delay ==
                    ScriptFieldEncounterTriggerAction::blocked &&
                gate_respects_protected_actor ==
                    ScriptFieldEncounterTriggerAction::blocked &&
                gate_respects_activity_lock ==
                    ScriptFieldEncounterTriggerAction::blocked &&
                gate_respects_active_combat ==
                    ScriptFieldEncounterTriggerAction::blocked &&
                gate_alarm_allows_active_combat ==
                    ScriptFieldEncounterTriggerAction::sample_probability &&
                gate_respects_encounter_actor_count ==
                    ScriptFieldEncounterTriggerAction::blocked &&
                gate_accepts_below_threshold ==
                    ScriptFieldEncounterTriggerAction::select_scene_outcome &&
                gate_rejects_at_threshold ==
                    ScriptFieldEncounterTriggerAction::random_miss &&
                gate_selects_alarm_sequence ==
                    ScriptFieldEncounterTriggerAction::select_alarm_sequence,
            "Lua encounter policy did not preserve eligibility and chance boundaries")) {
        std::cerr << scripts.failure() << '\n';
        return 2;
    }

    const auto alarm_alternate_sequence = scripts.resolve_field_actor_sequence(
        2U, "field_alarm_reinforcements");
    if (!expect(
            alarm_alternate_sequence.has_value() &&
                alarm_alternate_sequence->kind ==
                    ScriptFieldEncounterOutcomeKind::
                        dynamic_world_effect_sequence &&
                alarm_alternate_sequence->placement_policy ==
                    ScriptFieldEncounterPlacementPolicy::
                        screen_edge_candidates &&
                alarm_alternate_sequence->sequence_id ==
                    "field_alarm_reinforcements" &&
                alarm_alternate_sequence->actors.size() == 2U &&
                alarm_alternate_sequence->actors[0].sequence_id ==
                    "field_alarm_reinforcements" &&
                alarm_alternate_sequence->actors[1].sequence_id ==
                    "field_alarm_reinforcements" &&
                alarm_alternate_sequence->actors[0].source_spawn_state_flags ==
                    alarm_alternate_sequence->actors[1].source_spawn_state_flags,
            "Lua did not resolve the two source actors from ROM alarm list 0x1E20A")) {
        std::cerr << scripts.failure() << '\n';
        return 3;
    }

    const auto map_sequence_matches = [&scripts](
        const std::uint16_t scene_id, const std::string_view sequence_id,
        const std::vector<std::string_view>& expected_profiles) {
        const auto outcome = scripts.resolve_field_actor_sequence(
            scene_id, sequence_id);
        if (!outcome.has_value() ||
            outcome->kind != ScriptFieldEncounterOutcomeKind::
                                 dynamic_world_effect_sequence ||
            outcome->placement_policy != ScriptFieldEncounterPlacementPolicy::
                                            map_derived_candidates ||
            outcome->scene_id != scene_id ||
            outcome->sequence_id != sequence_id ||
            outcome->actors.size() != expected_profiles.size()) {
            return false;
        }
        for (std::size_t index = 0U; index < expected_profiles.size(); ++index) {
            if (outcome->actors[index].source_order !=
                    static_cast<std::uint16_t>(index) ||
                outcome->actors[index].sequence_id != sequence_id ||
                outcome->actors[index].profile_id != expected_profiles[index]) {
                return false;
            }
        }
        return true;
    };
    const std::vector<std::string_view> haggard_zero_success_profiles{
        "gator_shaman_k09_spell02", "bodyguard_k05_item07",
        "bodyguard_k05_item07"};
    const std::vector<std::string_view> haggard_one_success_profiles{
        "bodyguard_k05_item07", "bodyguard_k05_item07"};
    if (!expect(
            map_sequence_matches(
                2U, "haggard_man_gator_shaman_and_bodyguards",
                haggard_zero_success_profiles) &&
                map_sequence_matches(
                    5U, "haggard_man_gator_shaman_and_bodyguards",
                    haggard_zero_success_profiles) &&
                map_sequence_matches(
                    2U, "haggard_man_two_bodyguards",
                    haggard_one_success_profiles) &&
                map_sequence_matches(
                    5U, "haggard_man_two_bodyguards",
                    haggard_one_success_profiles),
            "ROM 0x23C52 Haggard Body outcomes did not resolve ordered map-derived actor lists 0x1D704C/0x1D7050 in Scenes 2 and 5")) {
        std::cerr << scripts.failure() << '\n';
        return 3;
    }

    const std::vector<std::string_view> mafia_sequence_profiles{
        "mafia_eye5r_k07_item0c", "mafia_eye5r_k07_item0c",
        "mafia_eye5r_k07_item0c", "mafia_eye5r_k07_item0c"};
    const std::vector<std::string_view> halloweener_sequence_profiles{
        "weenr2_k08_item01", "weenr2_k08_item01",
        "weenr2_k08_item01", "weenr2_k08_item01"};
    if (!expect(
            map_sequence_matches(
                0U, "faction_mafia_eye_fivers", mafia_sequence_profiles) &&
                map_sequence_matches(
                    1U, "faction_mafia_eye_fivers", mafia_sequence_profiles) &&
                map_sequence_matches(
                    3U, "faction_mafia_eye_fivers", mafia_sequence_profiles) &&
                map_sequence_matches(
                    0U, "faction_halloweeners",
                    halloweener_sequence_profiles) &&
                map_sequence_matches(
                    1U, "faction_halloweeners",
                    halloweener_sequence_profiles) &&
                map_sequence_matches(
                    3U, "faction_halloweeners",
                    halloweener_sequence_profiles) &&
                !scripts.resolve_field_actor_sequence(
                    2U, "faction_mafia_eye_fivers").has_value(),
            "ROM 0x23876 faction branches did not resolve their ordered four-actor lists from semantic profiles")) {
        std::cerr << scripts.failure() << '\n';
        return 3;
    }

    const auto populated_alarm_profile = scripts.field_alarm_profile(21U);
    const auto empty_alarm_profile_39 = scripts.field_alarm_profile(39U);
    const auto empty_alarm_profile_40 = scripts.field_alarm_profile(40U);
    const auto empty_alarm_profile_43 = scripts.field_alarm_profile(43U);
    // [C] Source profile lists 0x1D7460, 0x1DD8E2, 0x1DDD96, and 0x1DE8BA
    // resolve through extracted actor rows to named activities before Lua
    // receives the alarm policy facts.
    if (!expect(
            populated_alarm_profile.has_value() &&
                populated_alarm_profile->alarm_regions.size() == 4U &&
                populated_alarm_profile->reinforcement_activity_id ==
                    std::optional<std::string>{"field_alarm_scene_21"} &&
                empty_alarm_profile_39.has_value() &&
                empty_alarm_profile_39->alarm_regions.empty() &&
                empty_alarm_profile_39->reinforcement_activity_id ==
                    std::optional<std::string>{"field_alarm_scene_39"} &&
                empty_alarm_profile_40.has_value() &&
                empty_alarm_profile_40->alarm_regions.empty() &&
                empty_alarm_profile_40->reinforcement_activity_id ==
                    std::optional<std::string>{"field_alarm_scene_40"} &&
                empty_alarm_profile_43.has_value() &&
                empty_alarm_profile_43->alarm_regions.empty() &&
                empty_alarm_profile_43->reinforcement_activity_id ==
                    std::optional<std::string>{"field_alarm_scene_43"},
            "ROM zero-region alarm profile did not resolve as an empty profile")) {
        std::cerr << scripts.failure() << '\n';
        return 4;
    }

    const auto run_ids =
        scripts.string_list("run_registry", "available_run_ids");
    const std::vector<std::string> expected_run_ids{
        "bodyguard_escort", "employee_recruitment", "gang_contract",
        "ghoul_bounty", "matrix_objective", "package_delivery",
        "package_recovery"};
    if (!expect(run_ids.has_value() && *run_ids == expected_run_ids,
                "separate Lua run modules were not auto-registered")) {
        std::cerr << scripts.failure() << '\n';
        return 2;
    }
    if (!verify_dynamic_run_module(
            SHADOWRUN_GAMEPLAY_SCRIPT_ROOT,
            std::filesystem::path(SHADOWRUN_GHIDRA_ASSET_ROOT) /
                "dialogue" / "script-text.json")) {
        return 3;
    }
    if (!verify_package_delivery_field_events(
            SHADOWRUN_GAMEPLAY_SCRIPT_ROOT,
            std::filesystem::path(SHADOWRUN_GHIDRA_ASSET_ROOT) /
                "dialogue" / "script-text.json")) {
        std::cerr << scripts.failure() << '\n';
        return 3;
    }
    if (!verify_legacy_matrix_save_migration(
            SHADOWRUN_GAMEPLAY_SCRIPT_ROOT,
            std::filesystem::path(SHADOWRUN_GHIDRA_ASSET_ROOT) /
                "dialogue" / "script-text.json")) {
        return 3;
    }
    if (!verify_employee_recruitment_pedestrian_request(
            SHADOWRUN_GAMEPLAY_SCRIPT_ROOT,
            std::filesystem::path(SHADOWRUN_GHIDRA_ASSET_ROOT) /
                "dialogue" / "script-text.json")) {
        std::cerr << scripts.failure() << '\n';
        return 3;
    }
    auto run_selection =
        scripts.start_task("run_registry", "prepare_new_game_offer");
    if (!expect(
            run_selection.status ==
                ScriptTaskStep::Status::awaiting_native_operation &&
                run_selection.operation.has_value() &&
                run_selection.operation->type ==
                    ScriptNativeOperation::Type::service_call &&
                run_selection.operation->service_id ==
                    "random.bounded_8",
            "Lua run selection did not request the source bounded random service")) {
        std::cerr << scripts.failure() << '\n';
        return 3;
    }
    run_selection = scripts.complete_native_service_result("roll_4");
    if (!expect(run_selection.operation.has_value() &&
                    run_selection.operation->service_id ==
                        "runner.negotiation_skill",
                "ROM offer selection did not read the primary Negotiation skill")) {
        return 4;
    }
    run_selection = scripts.complete_native_service_result("skill_3");
    if (!expect(run_selection.operation.has_value() &&
                    run_selection.operation->service_id ==
                        "random.bounded_4",
                "courier offer did not use the ROM skill-scaled payment bound")) {
        return 4;
    }
    run_selection = scripts.complete_native_service_result("roll_3");
    if (!expect(
            run_selection.status ==
                ScriptTaskStep::Status::awaiting_native_operation &&
                run_selection.operation.has_value() &&
                run_selection.operation->service_id ==
                    "random.bounded_10",
            "courier run did not request its origin-location roll after negotiation")) {
        std::cerr << scripts.failure() << '\n';
        return 4;
    }
    run_selection = scripts.complete_native_service_result("roll_9");
    if (!expect(
            run_selection.status ==
                ScriptTaskStep::Status::awaiting_native_operation &&
                run_selection.operation.has_value() &&
                run_selection.operation->service_id ==
                    "random.bounded_12",
            "courier run did not request a client from the ROM name table")) {
        std::cerr << scripts.failure() << '\n';
        return 5;
    }
    run_selection = scripts.complete_native_service_result("roll_0");
    if (!expect(
            run_selection.status ==
                ScriptTaskStep::Status::awaiting_native_operation &&
                run_selection.operation.has_value() &&
                run_selection.operation->service_id ==
                    "random.bounded_10",
            "courier run did not request the destination-location roll")) {
        std::cerr << scripts.failure() << '\n';
        return 6;
    }
    run_selection = scripts.complete_native_service_result("roll_5");
    const auto courier_route =
        scripts.string_map("run_registry", "current_route_ids");
    const auto courier_payment =
        scripts.string_map("run_registry", "current_payment_values");
    if (!expect(run_selection.status == ScriptTaskStep::Status::completed &&
                    run_selection.result_id ==
                        std::optional<std::string>{"package_delivery"} &&
                    scripts.call_string("run_registry", "current_offer_id") ==
                        std::optional<std::string>{"package_delivery"} &&
                    scripts.call_string(
                        "run_registry", "current_completion_condition") ==
                        std::optional<std::string>{
                            "package_delivered_safely"} &&
                    courier_route.has_value() &&
                    courier_route->at("origin_location") ==
                        "ares_weapon_emporium" &&
                    courier_route->at("origin_region") ==
                        "redmond_barrens" &&
                    courier_route->at("client") == "mike_nana" &&
                    courier_route->at("destination_location") ==
                        "jackals_lantern" &&
                    courier_route->at("destination_region") ==
                        "redmond_barrens" && courier_payment.has_value() &&
                    courier_payment->at("base_amount") == "40" &&
                    courier_payment->at("negotiated_amount") == "55" &&
                    courier_payment->at("negotiation_bound") == "4" &&
                    courier_payment->at("negotiation_roll") == "3" &&
                    courier_payment->at("negotiation_skill") == "3",
                "weighted run selection did not initialize its own Lua offer")) {
        std::cerr << scripts.failure() << '\n';
        return 7;
    }

    run_selection =
        scripts.start_task("run_registry", "prepare_new_game_offer");
    if (!expect(run_selection.operation.has_value() &&
                    run_selection.operation->service_id ==
                        "random.bounded_8",
                "ghoul contract selection did not start at the ROM pool")) {
        return 8;
    }
    run_selection = scripts.complete_native_service_result("roll_0");
    if (!expect(run_selection.operation.has_value() &&
                    run_selection.operation->service_id ==
                        "runner.negotiation_skill",
                "ghoul offer did not read the primary Negotiation skill")) {
        return 9;
    }
    run_selection = scripts.complete_native_service_result("skill_3");
    if (!expect(run_selection.operation.has_value() &&
                    run_selection.operation->service_id ==
                        "random.bounded_10",
                "ghoul offer did not use its ROM negotiation scale")) {
        return 9;
    }
    run_selection = scripts.complete_native_service_result("roll_2");
    const auto bounty_route =
        scripts.string_map("run_registry", "current_route_ids");
    const auto bounty_payment =
        scripts.string_map("run_registry", "current_payment_values");
    if (!expect(run_selection.status == ScriptTaskStep::Status::completed &&
                    run_selection.result_id ==
                        std::optional<std::string>{"ghoul_bounty"} &&
                    scripts.call_string(
                        "run_registry", "current_completion_condition") ==
                        std::optional<std::string>{
                            "return_to_johnson_for_payment"} &&
                    bounty_route.has_value() &&
                    bounty_route->at("origin_location") == "none" &&
                    bounty_payment.has_value() &&
                    bounty_payment->at("base_amount") == "10" &&
                    bounty_payment->at("negotiated_amount") == "20" &&
                    bounty_payment->at("negotiation_bound") == "10",
                "ghoul bounty did not keep its distinct Lua objective")) {
        std::cerr << scripts.failure() << '\n';
        return 9;
    }

    run_selection =
        scripts.start_task("run_registry", "prepare_new_game_offer");
    run_selection = scripts.complete_native_service_result("roll_1");
    if (!expect(run_selection.operation.has_value() &&
                    run_selection.operation->service_id ==
                        "runner.negotiation_skill",
                "escort offer did not read the primary Negotiation skill")) {
        return 10;
    }
    run_selection = scripts.complete_native_service_result("skill_3");
    if (!expect(run_selection.operation.has_value() &&
                    run_selection.operation->service_id ==
                        "random.bounded_4",
                "escort offer did not use its ROM negotiation scale")) {
        return 10;
    }
    run_selection = scripts.complete_native_service_result("roll_3");
    run_selection = scripts.complete_native_service_result("roll_4");
    run_selection = scripts.complete_native_service_result("roll_6");
    run_selection = scripts.complete_native_service_result("roll_5");
    const auto escort_route =
        scripts.string_map("run_registry", "current_route_ids");
    const auto escort_payment =
        scripts.string_map("run_registry", "current_payment_values");
    if (!expect(run_selection.status == ScriptTaskStep::Status::completed &&
                    run_selection.result_id ==
                        std::optional<std::string>{"bodyguard_escort"} &&
                    scripts.call_string(
                        "run_registry", "current_completion_condition") ==
                        std::optional<std::string>{
                            "client_reaches_destination_alive"} &&
                    escort_route.has_value() &&
                    escort_route->at("origin_location") == "jump_house" &&
                    escort_route->at("origin_region") == "redmond_barrens" &&
                    escort_route->at("client") == "heinrich_michaels" &&
                    escort_route->at("destination_location") ==
                        "jackals_lantern" &&
                    escort_route->at("destination_region") ==
                        "redmond_barrens" && escort_payment.has_value() &&
                    escort_payment->at("base_amount") == "45" &&
                    escort_payment->at("negotiated_amount") == "60",
                "escort contract did not use its Lua route and client data")) {
        std::cerr << scripts.failure() << '\n';
        return 11;
    }

    struct ExpectedFirstOffer {
        std::string_view run_id;
        std::string_view base_amount;
        std::string_view negotiation_bound;
    };
    constexpr std::array<ExpectedFirstOffer, 8> kExpectedFirstOffers{{
        {"ghoul_bounty", "10", "10"},
        {"bodyguard_escort", "45", "4"},
        {"package_delivery", "35", "4"},
        {"bodyguard_escort", "50", "4"},
        {"package_delivery", "40", "4"},
        {"bodyguard_escort", "55", "4"},
        {"package_delivery", "45", "4"},
        {"ghoul_bounty", "20", "7"},
    }};
    for (std::size_t slot = 0U; slot < kExpectedFirstOffers.size(); ++slot) {
        run_selection =
            scripts.start_task("run_registry", "prepare_new_game_offer");
        if (!expect(run_selection.operation.has_value() &&
                        run_selection.operation->service_id ==
                            "random.bounded_8",
                    "first-run source table did not use its eight slots")) {
            return 12;
        }
        run_selection = scripts.complete_native_service_result(
            "roll_" + std::to_string(slot));
        if (!expect(run_selection.operation.has_value() &&
                        run_selection.operation->service_id ==
                            "runner.negotiation_skill",
                    "selected run row skipped Negotiation lookup")) {
            return 12;
        }
        run_selection = scripts.complete_native_service_result("skill_3");
        const auto expected_bound = std::string("random.bounded_") +
            std::string(kExpectedFirstOffers[slot].negotiation_bound);
        if (!expect(run_selection.operation.has_value() &&
                        run_selection.operation->service_id == expected_bound,
                    "selected run row used the wrong negotiation scale")) {
            return 12;
        }
        run_selection = scripts.complete_native_service_result("roll_0");
        if (kExpectedFirstOffers[slot].run_id != "ghoul_bounty") {
            if (!expect(run_selection.operation.has_value() &&
                            run_selection.operation->service_id ==
                                "random.bounded_10",
                        "route run did not request an origin after payment")) {
                return 12;
            }
            run_selection = scripts.complete_native_service_result("roll_1");
            if (!expect(run_selection.operation.has_value() &&
                            run_selection.operation->service_id ==
                                "random.bounded_12",
                        "route run did not request its source client roll")) {
                return 12;
            }
            run_selection = scripts.complete_native_service_result("roll_0");
            if (!expect(run_selection.operation.has_value() &&
                            run_selection.operation->service_id ==
                                "random.bounded_10",
                        "route run did not request its destination roll")) {
                return 12;
            }
            run_selection = scripts.complete_native_service_result("roll_2");
        }
        const auto payment =
            scripts.string_map("run_registry", "current_payment_values");
        if (!expect(run_selection.status == ScriptTaskStep::Status::completed &&
                        run_selection.result_id == std::optional<std::string>{
                            std::string(kExpectedFirstOffers[slot].run_id)} &&
                        payment.has_value() &&
                        payment->at("base_amount") ==
                            kExpectedFirstOffers[slot].base_amount &&
                        payment->at("negotiated_amount") ==
                            kExpectedFirstOffers[slot].base_amount &&
                        payment->at("negotiation_bound") ==
                            kExpectedFirstOffers[slot].negotiation_bound,
                    "one of the eight source payment rows was reconstructed incorrectly")) {
            return 12;
        }
    }

    FieldScriptRouteContext scene2_location{};
    scene2_location.scene_id = 2U;
    scene2_location.field_mode = 2U;
    scene2_location.event_table_available = true;
    scene2_location.event_table[0] = 20U;
    scene2_location.event_table[1] = 26U;
    scene2_location.event_table[2] = 26U;
    scene2_location.event_table[4] = 13U;
    scene2_location.event_table[11] = 51U;
    scene2_location.event_code = FieldCollisionEventCode::event_2;
    scripts.set_story_state({{"motel_bill_paid", false}});
    const auto stoker_route =
        scripts.resolve_field_location_route(scene2_location);
    scripts.set_story_state({{"motel_bill_paid", true}});
    const auto stoker_paid_route =
        scripts.resolve_field_location_route(scene2_location);
    scripts.set_story_state({});
    scene2_location.event_code = FieldCollisionEventCode::event_4;
    const auto jump_house_route =
        scripts.resolve_field_location_route(scene2_location);
    scene2_location.alternate_result = 1;
    const auto jump_house_alternate_route =
        scripts.resolve_field_location_route(scene2_location);
    scene2_location.alternate_result = 0;
    scene2_location.event_code = FieldCollisionEventCode::event_11;
    const auto ares_route =
        scripts.resolve_field_location_route(scene2_location);
    scene2_location.event_code = FieldCollisionEventCode::event_0;
    const auto scene20_route =
        scripts.resolve_field_location_route(scene2_location);
    scene2_location.event_code = FieldCollisionEventCode::event_1;
    const auto scene26_route =
        scripts.resolve_field_location_route(scene2_location);
    scene2_location.event_code = FieldCollisionEventCode::no_event;
    const auto missing_event_route =
        scripts.resolve_field_location_route(scene2_location);

    // The same scene/event boundary that selects the destination also selects
    // its optional preparation task. Scene 2/event 1 enters Scene 26 and must
    // not inherit Ilene's Scene-20 preparation from event 0 (ROM entity links
    // cite records 89/90 at 0x173124/0x17312E and event table 0x172CDC).
    // ROM 0x1F7CE selects the Council Island Inn service only for Scene 4/event 0.
    FieldScriptRouteContext council_inn_route_context{};
    council_inn_route_context.scene_id = 4U;
    council_inn_route_context.field_mode = 4U;
    council_inn_route_context.event_code = FieldCollisionEventCode::event_0;
    council_inn_route_context.event_table_available = true;
    council_inn_route_context.event_table[0U] = 13U;
    const auto council_inn_route =
        scripts.resolve_field_location_route(council_inn_route_context);
    council_inn_route_context.event_code =
        FieldCollisionEventCode::event_1;
    council_inn_route_context.event_table[1U] = 10U;
    const auto council_inn_other_event_route =
        scripts.resolve_field_location_route(council_inn_route_context);

    const auto resolve_event30_location = [&scripts](
        const std::uint8_t scene_id) {
        FieldScriptRouteContext context{};
        context.scene_id = scene_id;
        context.event_code = FieldCollisionEventCode::event_30;
        return scripts.resolve_field_location_route(context);
    };
    const auto restaurant_event30 = resolve_event30_location(10U);
    const auto jump_house_event30 = resolve_event30_location(13U);
    const auto wanderer_event30 = resolve_event30_location(14U);
    const auto big_rhino_event30 = resolve_event30_location(11U);
    const auto julius_event30 = resolve_event30_location(18U);
    const auto jackals_lantern_event30 = resolve_event30_location(19U);
    const auto club_penumbra_event30 = resolve_event30_location(17U);
    FieldScriptRouteContext club_penumbra_exterior{};
    club_penumbra_exterior.scene_id = 3U;
    club_penumbra_exterior.event_code = FieldCollisionEventCode::event_0;
    club_penumbra_exterior.event_table_available = true;
    club_penumbra_exterior.event_table[0] = 17U;
    const auto club_penumbra_exterior_route =
        scripts.resolve_field_location_route(club_penumbra_exterior);
    FieldScriptRouteContext scene13_south_exit{};
    scene13_south_exit.scene_id = field_scene_id_value(
        FieldSceneId::jump_house);
    scene13_south_exit.event_code = FieldCollisionEventCode::event_0;
    scene13_south_exit.event_table_available = false;
    const auto scene13_south_exit_route =
        scripts.resolve_field_location_route(scene13_south_exit);
    FieldScriptRouteContext scene14_south_exit = scene13_south_exit;
    scene14_south_exit.scene_id = field_scene_id_value(
        FieldSceneId::wanderer);
    const auto scene14_south_exit_route =
        scripts.resolve_field_location_route(scene14_south_exit);
    if (!expect(
            scene13_south_exit_route.has_value() &&
                scene13_south_exit_route->kind ==
                    FieldScriptRouteKind::source_activity_return &&
                scene13_south_exit_route->script ==
                    FieldScriptId::source_activity_return &&
                !scene13_south_exit_route->area_event_target.has_value() &&
                scene14_south_exit_route.has_value() &&
                scene14_south_exit_route->kind ==
                    FieldScriptRouteKind::source_activity_return &&
                scene14_south_exit_route->script ==
                    FieldScriptId::source_activity_return &&
                !scene14_south_exit_route->area_event_target.has_value(),
            "Scene 13/14 null-table event 0 did not restore the source field scene")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    FieldScriptRouteContext fuchi_activity_exit{};
    fuchi_activity_exit.scene_id = 21U;
    fuchi_activity_exit.event_code = FieldCollisionEventCode::event_0;
    fuchi_activity_exit.event_table_available = false;
    const auto fuchi_activity_exit_route =
        scripts.resolve_field_location_route(fuchi_activity_exit);
    FieldScriptRouteContext renraku_activity_exit = fuchi_activity_exit;
    renraku_activity_exit.scene_id = 35U;
    const auto renraku_activity_exit_route =
        scripts.resolve_field_location_route(renraku_activity_exit);
    FieldScriptRouteContext resource_exit_with_table = fuchi_activity_exit;
    resource_exit_with_table.event_table_available = true;
    resource_exit_with_table.event_table[0U] = 0U;
    const auto resource_exit_with_table_route =
        scripts.resolve_field_location_route(resource_exit_with_table);
    FieldScriptRouteContext field_scene_null_exit = fuchi_activity_exit;
    field_scene_null_exit.scene_id = 20U;
    const auto field_scene_null_exit_route =
        scripts.resolve_field_location_route(field_scene_null_exit);
    if (!expect(
            fuchi_activity_exit_route.has_value() &&
                fuchi_activity_exit_route->kind ==
                    FieldScriptRouteKind::source_activity_return &&
                fuchi_activity_exit_route->script ==
                    FieldScriptId::source_activity_return &&
                !fuchi_activity_exit_route->area_event_target.has_value() &&
                renraku_activity_exit_route.has_value() &&
                renraku_activity_exit_route->kind ==
                    FieldScriptRouteKind::source_activity_return &&
                resource_exit_with_table_route.has_value() &&
                resource_exit_with_table_route->kind ==
                    FieldScriptRouteKind::area_event &&
                resource_exit_with_table_route->area_event_target == 0U &&
                field_scene_null_exit_route.has_value() &&
                field_scene_null_exit_route->kind ==
                    FieldScriptRouteKind::no_route,
            "Lua did not select a source-context return only for null-table resource event 0")) {
        std::cerr << scripts.failure() << '\n';
        std::cerr << "route kinds: fuchi="
                  << (fuchi_activity_exit_route.has_value()
                          ? static_cast<unsigned>(
                                fuchi_activity_exit_route->kind)
                          : 99U)
                  << ", renraku="
                  << (renraku_activity_exit_route.has_value()
                          ? static_cast<unsigned>(
                                renraku_activity_exit_route->kind)
                          : 99U)
                  << ", table="
                  << (resource_exit_with_table_route.has_value()
                          ? static_cast<unsigned>(
                                resource_exit_with_table_route->kind)
                          : 99U)
                  << ", null-field="
                  << (field_scene_null_exit_route.has_value()
                          ? static_cast<unsigned>(
                                field_scene_null_exit_route->kind)
                          : 99U)
                  << '\n';
        return 13;
    }
    scripts.set_story_state({{"michael_alias_learned", false}});
    const auto icarus_blocked_event30 = resolve_event30_location(12U);
    if (!expect(
            restaurant_event30.has_value() &&
                restaurant_event30->kind == FieldScriptRouteKind::dialogue &&
                restaurant_event30->entry_dialogue_module == "field_events" &&
                restaurant_event30->entry_dialogue_function ==
                    "present_location_dialogue" &&
                restaurant_event30->entry_location_id ==
                    "council_friendship_restaurant" &&
                restaurant_event30->entry_event_id == "opening" &&
                jump_house_event30.has_value() &&
                jump_house_event30->entry_dialogue_module == "johnson" &&
                jump_house_event30->entry_dialogue_function == "interaction" &&
                jump_house_event30->entry_text_profile ==
                    "gunderson.jump_house" &&
                wanderer_event30.has_value() &&
                wanderer_event30->entry_dialogue_module == "johnson" &&
                wanderer_event30->entry_text_profile ==
                    "wanderer.vigore_jarl" &&
                big_rhino_event30.has_value() &&
                big_rhino_event30->kind == FieldScriptRouteKind::dialogue &&
                big_rhino_event30->entry_dialogue_module == "johnson" &&
                big_rhino_event30->entry_dialogue_function == "interaction" &&
                big_rhino_event30->entry_text_profile ==
                    "big-rhino.mortimer_reed" &&
                julius_event30.has_value() &&
                julius_event30->kind == FieldScriptRouteKind::dialogue &&
                julius_event30->entry_dialogue_module == "johnson" &&
                julius_event30->entry_dialogue_function == "interaction" &&
                julius_event30->entry_location_id ==
                    "julius_strouther_booth" &&
                julius_event30->entry_text_profile ==
                    "matchstick.julius_strouther" &&
                julius_event30->entry_speaker_id == "julius_strouther" &&
                jackals_lantern_event30.has_value() &&
                jackals_lantern_event30->entry_dialogue_module ==
                    "field_events" &&
                jackals_lantern_event30->entry_event_id == "opening" &&
                club_penumbra_event30.has_value() &&
                club_penumbra_event30->kind ==
                    FieldScriptRouteKind::dialogue &&
                club_penumbra_event30->entry_dialogue_module ==
                    "field_events" &&
                club_penumbra_event30->entry_text_profile ==
                    "jackals_lantern.old_man" &&
                club_penumbra_event30->entry_location_id ==
                    "club_penumbra" &&
                club_penumbra_event30->entry_event_id == "opening" &&
                club_penumbra_exterior_route.has_value() &&
                club_penumbra_exterior_route->kind ==
                    FieldScriptRouteKind::area_event &&
                club_penumbra_exterior_route->area_event_target == 17U &&
                club_penumbra_exterior_route->entry_dialogue_module ==
                    "club_penumbra" &&
                club_penumbra_exterior_route->entry_dialogue_function ==
                    "present_doorman" &&
                !club_penumbra_exterior_route->indexed_title_service.has_value() &&
                icarus_blocked_event30.has_value() &&
                icarus_blocked_event30->kind ==
                    FieldScriptRouteKind::dialogue &&
                icarus_blocked_event30->entry_dialogue_module ==
                    "icarus_descending" &&
                icarus_blocked_event30->entry_dialogue_function ==
                    "present_access_blocked" &&
                icarus_blocked_event30->entry_event_id == "access_blocked",
            "scene-specific event-30 contacts did not resolve from Lua entity links")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }

    scripts.set_field_mode_context(ScriptFieldModeContext{17U, 30U, 0});
    scripts.set_location_context(
        "building", club_penumbra_event30->entry_location_id,
        club_penumbra_event30->entry_text_profile,
        club_penumbra_event30->entry_speaker_id,
        club_penumbra_event30->entry_event_id);
    auto club_penumbra_contact_task =
        scripts.start_task("field_events", "present_location_dialogue");
    if (!expect(
            club_penumbra_contact_task.status ==
                    ScriptTaskStep::Status::awaiting_native_operation &&
                club_penumbra_contact_task.operation.has_value() &&
                club_penumbra_contact_task.operation->dialogue.has_value() &&
                club_penumbra_contact_task.operation->dialogue->speaker_id ==
                    "jackals_lantern_old_man" &&
                club_penumbra_contact_task.operation->dialogue->text_profile ==
                    "jackals_lantern.old_man" &&
                club_penumbra_contact_task.operation->dialogue->event_id ==
                    "opening",
            "Club Penumbra event-30 link did not select the source default dialogue page")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    club_penumbra_contact_task = scripts.complete_native_operation(true);
    if (!expect(
            club_penumbra_contact_task.status ==
                    ScriptTaskStep::Status::completed &&
                club_penumbra_contact_task.result_id ==
                    std::optional<std::string>{"shown"},
            "Club Penumbra event-30 dialogue did not complete after its single source page")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }

    scripts.set_location_context(
        "building", "icarus_descending_booth",
        "icarus-descending.caleb_brightmore", "caleb_brightmore",
        "access_blocked");
    scripts.set_field_mode_context(ScriptFieldModeContext{1U, 30U, 0});
    auto icarus_blocked_task = scripts.start_task(
        "icarus_descending", "present_access_blocked");
    if (!expect(
            icarus_blocked_task.status ==
                ScriptTaskStep::Status::awaiting_native_operation &&
                icarus_blocked_task.operation.has_value() &&
                icarus_blocked_task.operation->type ==
                    ScriptNativeOperation::Type::ui_say &&
                icarus_blocked_task.operation->dialogue.has_value() &&
                icarus_blocked_task.operation->dialogue->speaker_id ==
                    "caleb_brightmore" &&
                icarus_blocked_task.operation->dialogue->text_profile ==
                    "icarus-descending.caleb_brightmore" &&
                icarus_blocked_task.operation->dialogue->event_id ==
                    "access_blocked",
            "Icarus blocked-entry task did not select Caleb's ROM page")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    icarus_blocked_task = scripts.complete_native_operation(true);
    if (!expect(icarus_blocked_task.status ==
                        ScriptTaskStep::Status::completed &&
                    icarus_blocked_task.result_id ==
                        std::optional<std::string>{"field_return"} &&
                    scripts.story_state().at("michael_alias_learned") == false,
                "Icarus blocked-entry dialogue did not return without state changes")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }

    scripts.set_story_state({
        {"michael_alias_learned", true},
        {"johnson.caleb_known", false},
        {"johnson.caleb_first_meeting_seen", false},
    });
    const auto icarus_accessible_event30 = resolve_event30_location(12U);
    if (!expect(icarus_accessible_event30.has_value() &&
                    icarus_accessible_event30->kind ==
                        FieldScriptRouteKind::dialogue &&
                    icarus_accessible_event30->entry_dialogue_module ==
                        "johnson" &&
                    icarus_accessible_event30->entry_dialogue_function ==
                        "interaction" &&
                    icarus_accessible_event30->entry_text_profile ==
                        "icarus-descending.caleb_brightmore",
                "Icarus accessible branch did not resolve the Caleb Johnson task")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    scripts.set_location_context(
        "building", "icarus_descending_booth",
        "icarus-descending.caleb_brightmore", "caleb_brightmore");
    scripts.set_field_mode_context(ScriptFieldModeContext{1U, 30U, 0});
    auto caleb_first_meeting =
        scripts.start_task("johnson", "interaction");
    if (!expect(caleb_first_meeting.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    caleb_first_meeting.operation.has_value() &&
                    caleb_first_meeting.operation->type ==
                        ScriptNativeOperation::Type::service_call &&
                    caleb_first_meeting.operation->service_id ==
                        "party.award_karma_2",
                "Caleb first visit did not apply the ROM +2 runner progress effect")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    caleb_first_meeting =
        scripts.complete_native_service_result("applied");
    if (!expect(caleb_first_meeting.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    caleb_first_meeting.operation.has_value() &&
                    caleb_first_meeting.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    caleb_first_meeting.operation->dialogue.has_value() &&
                    caleb_first_meeting.operation->dialogue->event_id ==
                        "first_meeting",
                "Caleb first visit did not open its ROM first-meeting page")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    caleb_first_meeting = scripts.complete_native_operation(true);
    if (!expect(caleb_first_meeting.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    caleb_first_meeting.operation.has_value() &&
                    caleb_first_meeting.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    caleb_first_meeting.operation->dialogue.has_value() &&
                    caleb_first_meeting.operation->dialogue->event_id ==
                        "first_meeting_continuation",
                "Caleb first meeting lost its ROM continuation page")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    caleb_first_meeting = scripts.complete_native_operation(true);
    if (!expect(caleb_first_meeting.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    caleb_first_meeting.operation.has_value() &&
                    caleb_first_meeting.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    caleb_first_meeting.operation->menu.has_value() &&
                    caleb_first_meeting.operation->menu->id ==
                        "first_meeting" &&
                    caleb_first_meeting.operation->menu->choices.size() == 1U &&
                    caleb_first_meeting.operation->menu->choices[0].id ==
                        "michael_last_run",
                "Caleb first-meeting record 0x1056F8 did not offer only its command 0x1C choice")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    // Command 0x1C (0x2193A) selects 0x105780; the chain ends at 0x1057D0.
    caleb_first_meeting =
        scripts.complete_native_menu_choice("michael_last_run");
    for (const char* page : {"michael_information_1", "michael_information_2",
                             "michael_information_3", "michael_information_4",
                             "michael_wrapup"}) {
        if (!expect(caleb_first_meeting.status ==
                            ScriptTaskStep::Status::awaiting_native_operation &&
                        caleb_first_meeting.operation.has_value() &&
                        caleb_first_meeting.operation->type ==
                            ScriptNativeOperation::Type::ui_say &&
                        caleb_first_meeting.operation->dialogue.has_value() &&
                        caleb_first_meeting.operation->dialogue->event_id == page,
                    "Caleb command 0x1C did not show its ROM Michael chain")) {
            std::cerr << scripts.failure() << '\n';
            return 13;
        }
        caleb_first_meeting = scripts.complete_native_operation(true);
    }
    if (!expect(caleb_first_meeting.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    caleb_first_meeting.operation.has_value() &&
                    caleb_first_meeting.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    caleb_first_meeting.operation->menu.has_value() &&
                    caleb_first_meeting.operation->menu->id ==
                        "michael_wrapup" &&
                    caleb_first_meeting.operation->menu->choices.size() == 3U,
                "Caleb record 0x1057D0 did not lead into the source root choices")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    caleb_first_meeting =
        scripts.complete_native_menu_choice("leave");
    if (!expect(caleb_first_meeting.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    caleb_first_meeting.operation.has_value() &&
                    caleb_first_meeting.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    caleb_first_meeting.operation->dialogue.has_value() &&
                    caleb_first_meeting.operation->dialogue->event_id ==
                        "leave",
                "Caleb Leave choice omitted its source farewell page")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    caleb_first_meeting = scripts.complete_native_operation(true);
    if (!expect(caleb_first_meeting.status ==
                        ScriptTaskStep::Status::completed &&
                    caleb_first_meeting.result_id ==
                        std::optional<std::string>{"leave"} &&
                    scripts.story_state().at("johnson.caleb_known") &&
                    scripts.story_state().at("johnson.caleb_first_meeting_seen"),
                "Caleb first contact did not persist the contact and first-visit facts")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }

    scripts.set_story_state({
        {"johnson.mortimer_known", true},
        {"johnson.caleb_known", true},
        {"mr_johnsons_flag_bit_5", false},
        {"vid_phone_contact_0", false},
    });
    scripts.set_location_context(
        "building", "julius_strouther_booth",
        "matchstick.julius_strouther", "julius_strouther");
    scripts.set_field_mode_context(ScriptFieldModeContext{18U, 30U, 0});
    auto julius_task = scripts.start_task("johnson", "interaction");
    if (!expect(julius_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    julius_task.operation.has_value() &&
                    julius_task.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    julius_task.operation->dialogue.has_value() &&
                    julius_task.operation->dialogue->speaker_id ==
                        "julius_strouther" &&
                    julius_task.operation->dialogue->event_id ==
                        "booth_entry",
                "Julius first visit did not present the ROM booth introduction")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    julius_task = scripts.complete_native_operation(true);
    if (!expect(julius_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    julius_task.operation.has_value() &&
                    julius_task.operation->menu.has_value() &&
                    julius_task.operation->menu->id == "first_meeting" &&
                    scripts.story_state().at("johnson.julius_known") &&
                    scripts.story_state().at("mr_johnsons_flag_bit_5"),
                "Julius first visit did not set FFFC27 and select its first-meeting root")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    julius_task = scripts.complete_native_menu_choice("information");
    if (!expect(julius_task.operation.has_value() &&
                    julius_task.operation->menu.has_value() &&
                    julius_task.operation->menu->id == "information",
                "Julius information action did not open its ROM topic menu")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    julius_task = scripts.complete_native_menu_choice("questions");
    if (!expect(julius_task.operation.has_value() &&
                    julius_task.operation->menu.has_value() &&
                    julius_task.operation->menu->id == "question_selection" &&
                    julius_task.operation->menu->choices.size() == 2U &&
                    julius_task.operation->menu->choices[0].id == "caleb" &&
                    julius_task.operation->menu->choices[1].id == "mortimer",
                "Julius question list did not follow the Caleb/Mortimer story-bit gates")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    julius_task = scripts.complete_native_menu_choice("caleb");
    if (!expect(julius_task.operation.has_value() &&
                    julius_task.operation->menu.has_value() &&
                    julius_task.operation->menu->id ==
                        "question_answer_followup" &&
                    julius_task.operation->menu->inline_prompt &&
                    julius_task.operation->menu->inline_text.find(
                        "Caleb is strictly uptown.") != std::string::npos,
                "Julius Caleb answer did not retain its ROM answer and follow-up choices")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    julius_task = scripts.complete_native_menu_choice("another_question");
    if (!expect(julius_task.operation.has_value() &&
                    julius_task.operation->menu.has_value() &&
                    julius_task.operation->menu->id == "question_selection",
                "Julius another-question choice did not rebuild the gated list")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    julius_task = scripts.complete_native_menu_choice("mortimer");
    if (!expect(julius_task.operation.has_value() &&
                    julius_task.operation->menu.has_value() &&
                    julius_task.operation->menu->id ==
                        "question_answer_followup" &&
                    julius_task.operation->menu->inline_text.find(
                        "major thorn in my side") != std::string::npos,
                "Julius Mortimer answer did not use its ROM response text")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    julius_task = scripts.complete_native_menu_choice("different_subject");
    if (!expect(julius_task.operation.has_value() &&
                    julius_task.operation->menu.has_value() &&
                    julius_task.operation->menu->id ==
                        "opening_after_information",
                "Julius different-subject choice did not return to the ROM root")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    julius_task = scripts.complete_native_menu_choice("information");
    if (!expect(julius_task.operation.has_value() &&
                    julius_task.operation->menu.has_value() &&
                    julius_task.operation->menu->id == "information",
                "Julius could not revisit his information menu")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    julius_task = scripts.complete_native_menu_choice("contacts");
    if (!expect(julius_task.operation.has_value() &&
                    julius_task.operation->dialogue.has_value() &&
                    julius_task.operation->dialogue->event_id ==
                        "contacts_opening",
                "Julius contact branch did not present the source contact offer")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    julius_task = scripts.complete_native_operation(true);
    if (!expect(julius_task.operation.has_value() &&
                    julius_task.operation->menu.has_value() &&
                    julius_task.operation->menu->id == "contacts_offer",
                "Julius contact introduction did not lead to the purchase prompt")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    julius_task = scripts.complete_native_menu_choice("accept");
    if (!expect(julius_task.operation.has_value() &&
                    julius_task.operation->type ==
                        ScriptNativeOperation::Type::service_call &&
                    julius_task.operation->service_id ==
                        "building.charge_1000",
                "Julius contact purchase did not request the typed host transaction")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    julius_task = scripts.complete_native_service_result("paid");
    if (!expect(julius_task.operation.has_value() &&
                    julius_task.operation->menu.has_value() &&
                    julius_task.operation->menu->id == "contacts_purchased" &&
                    scripts.story_state().at("vid_phone_contact_0"),
                "Julius purchase did not write FFFC2C and present its source result")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    julius_task = scripts.complete_native_menu_choice("leave");
    if (!expect(julius_task.operation.has_value() &&
                    julius_task.operation->dialogue.has_value() &&
                    julius_task.operation->dialogue->event_id == "leave",
                "Julius leave choice omitted the ROM farewell")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    julius_task = scripts.complete_native_operation(true);
    if (!expect(julius_task.status == ScriptTaskStep::Status::completed &&
                    julius_task.result_id ==
                        std::optional<std::string>{"leave"},
                "Julius contact task did not finish cleanly")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }

    scripts.set_story_state({
        {"johnson.mortimer_known", false},
        {"johnson.caleb_known", false},
        {"mr_johnsons_flag_bit_5", true},
    });
    julius_task = scripts.start_task("johnson", "interaction");
    if (!expect(julius_task.operation.has_value() &&
                    julius_task.operation->menu.has_value() &&
                    julius_task.operation->menu->id == "opening",
                "Julius repeat visit did not select the repeat root")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    julius_task = scripts.complete_native_menu_choice("information");
    julius_task = scripts.complete_native_menu_choice("questions");
    if (!expect(julius_task.operation.has_value() &&
                    julius_task.operation->dialogue.has_value() &&
                    julius_task.operation->dialogue->event_id ==
                        "question_default",
                "Julius exposed questions whose FFFC27 gates were clear")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    julius_task = scripts.complete_native_operation(true);
    julius_task = scripts.complete_native_menu_choice("leave");
    if (!expect(julius_task.operation.has_value() &&
                    julius_task.operation->dialogue.has_value() &&
                    julius_task.operation->dialogue->event_id == "leave",
                "Julius no-question branch did not return to the root")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    julius_task = scripts.complete_native_operation(true);
    if (!expect(julius_task.status == ScriptTaskStep::Status::completed,
                "Julius no-question branch did not complete cleanly")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }

    // Synthetic clear-contact state isolates command 0x50's write. The fresh
    // New Game FFFC2C seed already includes Alesandro's bit 1.
    scripts.set_story_state({
        {"johnson.julius_known", true},
        {"johnson.mortimer_known", false},
        {"owlfeather_asked", true},
        {"aragorn_found", false},
        {"michael_alias_learned", true},
        {"mako_defeated", false},
        {"field_mode_flag_bit_11", true},
        {"field_mode_flag_bit_12", false},
        {"mako_club_lead", false},
        {"vid_phone_contact_1", false},
    });
    scripts.set_location_context(
        "building", "big_rhino_dark_booth", "big-rhino.mortimer_reed",
        "mortimer_reed");
    scripts.set_field_mode_context(ScriptFieldModeContext{11U, 30U, 0});
    auto mortimer_task = scripts.start_task("johnson", "interaction");
    if (!expect(mortimer_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    mortimer_task.operation.has_value() &&
                    mortimer_task.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    mortimer_task.operation->dialogue.has_value() &&
                    mortimer_task.operation->dialogue->event_id ==
                        "booth_entry",
                "Mortimer first visit omitted ROM descriptor 0x105544")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    mortimer_task = scripts.complete_native_operation(true);
    if (!expect(mortimer_task.operation.has_value() &&
                    mortimer_task.operation->menu.has_value() &&
                    mortimer_task.operation->menu->id == "opening" &&
                    scripts.story_state().at("johnson.mortimer_known"),
                "Mortimer first entry did not set his contact bit and root")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    mortimer_task = scripts.complete_native_menu_choice("information");
    if (!expect(mortimer_task.operation.has_value() &&
                    mortimer_task.operation->dialogue.has_value() &&
                    mortimer_task.operation->dialogue->event_id ==
                        "information_opening",
                "Mortimer information branch omitted ROM text 0x107FA9")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    mortimer_task = scripts.complete_native_operation(true);
    mortimer_task = scripts.complete_native_menu_choice("questions");
    if (!expect(mortimer_task.operation.has_value() &&
                    mortimer_task.operation->menu.has_value() &&
                    mortimer_task.operation->menu->id == "question_selection" &&
                    mortimer_task.operation->menu->choices.size() == 3U &&
                    mortimer_task.operation->menu->choices[0].id == "julius" &&
                    mortimer_task.operation->menu->choices[1].id == "mako" &&
                    mortimer_task.operation->menu->choices[2].id == "aragorn",
                "Mortimer question list did not use the ROM story-bit gates")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    mortimer_task = scripts.complete_native_menu_choice("mako");
    if (!expect(mortimer_task.operation.has_value() &&
                    mortimer_task.operation->menu.has_value() &&
                    mortimer_task.operation->menu->id ==
                        "question_answer_followup" &&
                    mortimer_task.operation->menu->inline_text.find(
                        "Mako") != std::string::npos &&
                    scripts.story_state().at(
                        "mako_club_lead"),
                "Mortimer's Mako answer did not use ROM text/effect bit")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    mortimer_task = scripts.complete_native_menu_choice("another_question");
    mortimer_task = scripts.complete_native_menu_choice("aragorn");
    if (!expect(mortimer_task.operation.has_value() &&
                    mortimer_task.operation->menu.has_value() &&
                    mortimer_task.operation->menu->id ==
                        "question_answer_followup" &&
                    mortimer_task.operation->menu->inline_text.find(
                        "Mitsuhama") != std::string::npos &&
                    !scripts.story_state().at(
                        "field_mode_flag_bit_11") &&
                    scripts.story_state().at(
                        "field_mode_flag_bit_12"),
                "Mortimer's Aragorn answer did not apply the ROM bit writes")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    mortimer_task = scripts.complete_native_menu_choice("different_subject");
    if (!expect(mortimer_task.operation.has_value() &&
                    mortimer_task.operation->menu.has_value() &&
                    mortimer_task.operation->menu->id == "information",
                "Mortimer question back action did not return to information categories")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    mortimer_task = scripts.complete_native_menu_choice("back");
    if (!expect(mortimer_task.operation.has_value() &&
                    mortimer_task.operation->menu.has_value() &&
                    mortimer_task.operation->menu->id ==
                        "opening_after_information",
                "Mortimer information return did not select the ROM root")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    mortimer_task = scripts.complete_native_menu_choice("information");
    mortimer_task = scripts.complete_native_operation(true);
    mortimer_task = scripts.complete_native_menu_choice("contacts");
    if (!expect(mortimer_task.operation.has_value() &&
                    mortimer_task.operation->menu.has_value() &&
                    mortimer_task.operation->menu->id == "contacts_offer" &&
                    mortimer_task.operation->menu->choices.size() == 2U,
                "Mortimer information contacts did not reach the $1,500 offer")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    mortimer_task = scripts.complete_native_menu_choice("accept");
    if (!expect(mortimer_task.operation.has_value() &&
                    mortimer_task.operation->type ==
                        ScriptNativeOperation::Type::service_call &&
                    mortimer_task.operation->service_id ==
                        "building.charge_1500",
                "Mortimer contact did not call the typed purchase service")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    mortimer_task = scripts.complete_native_service_result("paid");
    if (!expect(mortimer_task.operation.has_value() &&
                    mortimer_task.operation->menu.has_value() &&
                    mortimer_task.operation->menu->id == "contacts_purchased" &&
                    scripts.story_state().at("vid_phone_contact_1"),
                "Mortimer contact success did not set FFFC2C bit 1")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    mortimer_task = scripts.complete_native_menu_choice("leave");
    mortimer_task = scripts.complete_native_operation(true);
    if (!expect(mortimer_task.status == ScriptTaskStep::Status::completed &&
                    mortimer_task.result_id ==
                        std::optional<std::string>{"leave"},
                "Mortimer contact task did not finish after the source farewell")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }

    scripts.set_story_state({
        {"johnson.julius_known", false},
        {"johnson.mortimer_known", true},
        {"owlfeather_asked", false},
        {"aragorn_found", false},
        {"michael_alias_learned", false},
        {"mako_defeated", false},
        {"field_mode_flag_bit_11", false},
        {"field_mode_flag_bit_12", false},
        {"mako_club_lead", false},
        {"vid_phone_contact_1", false},
    });
    mortimer_task = scripts.start_task("johnson", "interaction");
    if (!expect(mortimer_task.operation.has_value() &&
                    mortimer_task.operation->dialogue.has_value() &&
                    mortimer_task.operation->dialogue->event_id ==
                        "booth_entry",
                "Mortimer repeat entry did not replay ROM descriptor 0x105544 "
                "(0x209BE always arms FFF112)")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    mortimer_task = scripts.complete_native_operation(true);
    if (!expect(mortimer_task.operation.has_value() &&
                    mortimer_task.operation->menu.has_value() &&
                    mortimer_task.operation->menu->id == "opening",
                "Mortimer repeat entry did not select descriptor 0x105558")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    mortimer_task = scripts.complete_native_menu_choice("information");
    mortimer_task = scripts.complete_native_operation(true);
    mortimer_task = scripts.complete_native_menu_choice("questions");
    if (!expect(mortimer_task.operation.has_value() &&
                    mortimer_task.operation->dialogue.has_value() &&
                    mortimer_task.operation->dialogue->event_id ==
                        "question_default",
                "Mortimer showed gated questions without matching run flags")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    mortimer_task = scripts.complete_native_operation(true);
    if (!expect(mortimer_task.operation.has_value() &&
                    mortimer_task.operation->menu.has_value() &&
                    mortimer_task.operation->menu->id == "information" &&
                    mortimer_task.operation->menu->choices.size() == 3U,
                "Mortimer empty-question response did not return to categories")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    mortimer_task = scripts.complete_native_menu_choice("contacts");
    mortimer_task = scripts.complete_native_menu_choice("accept");
    mortimer_task = scripts.complete_native_service_result("insufficient");
    if (!expect(mortimer_task.operation.has_value() &&
                    mortimer_task.operation->menu.has_value() &&
                    mortimer_task.operation->menu->id == "contacts_insufficient" &&
                    !scripts.story_state().at("vid_phone_contact_1"),
                "Mortimer insufficient-funds branch changed contact state")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    mortimer_task = scripts.complete_native_menu_choice("leave");
    mortimer_task = scripts.complete_native_operation(true);
    if (!expect(mortimer_task.status == ScriptTaskStep::Status::completed,
                "Mortimer insufficient-funds path did not finish cleanly")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }

    scripts.set_story_state({});

    const auto jump_house_context =
        scripts.johnson_interaction_contact_id("gunderson.jump_house");
    const auto wanderer_context =
        scripts.johnson_interaction_contact_id("wanderer.vigore_jarl");
    const auto big_rhino_context =
        scripts.johnson_interaction_contact_id("big-rhino.mortimer_reed");
    const auto caleb_context = scripts.johnson_interaction_contact_id(
        "icarus-descending.caleb_brightmore");
    const auto julius_context = scripts.johnson_interaction_contact_id(
        "matchstick.julius_strouther");
    if (!expect(jump_house_context ==
                        std::optional<std::string>{"jump_house"} &&
                    wanderer_context ==
                        std::optional<std::string>{"wanderer"} &&
                    big_rhino_context ==
                        std::optional<std::string>{"big_rhino"} &&
                    caleb_context ==
                        std::optional<std::string>{"icarus_descending"} &&
                    julius_context ==
                        std::optional<std::string>{"matchstick"},
                "Johnson contact identity was not selected by its Lua profile")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }

    FieldScriptRouteContext unmapped_location{};
    unmapped_location.scene_id = 20U;
    unmapped_location.field_mode = 2U;
    const auto unmapped_route =
        scripts.resolve_field_location_route(unmapped_location);

    FieldScriptRouteContext other_map_location{};
    other_map_location.scene_id = 4U;
    other_map_location.field_mode = 4U;
    other_map_location.event_code = FieldCollisionEventCode::event_2;
    other_map_location.event_table_available = true;
    other_map_location.event_table[2] = 13U;
    const auto other_map_route =
        scripts.resolve_field_location_route(other_map_location);
    other_map_location.event_table_available = false;
    const auto missing_table_route =
        scripts.resolve_field_location_route(other_map_location);

    const auto route_has_destination_mode =
        [&scripts, &other_map_location](
            const std::uint8_t target,
            const WorldActivityMode expected_mode) {
            other_map_location.event_table_available = true;
            other_map_location.event_table[2U] = target;
            const auto route =
                scripts.resolve_field_location_route(other_map_location);
            return route.has_value() &&
                   route->kind == FieldScriptRouteKind::area_event &&
                   route->area_event_target == target &&
                   route->area_event_destination_mode == expected_mode;
        };
    const bool destination_ranges_match =
        route_has_destination_mode(20U, WorldActivityMode::field) &&
        route_has_destination_mode(21U,
                                   WorldActivityMode::resource_activity) &&
        route_has_destination_mode(43U,
                                   WorldActivityMode::resource_activity) &&
        route_has_destination_mode(44U,
                                   WorldActivityMode::scripted_activity) &&
        route_has_destination_mode(55U,
                                   WorldActivityMode::scripted_activity) &&
        route_has_destination_mode(56U, WorldActivityMode::halted) &&
        route_has_destination_mode(255U, WorldActivityMode::halted);

    FieldScriptRouteContext renraku_office_route{};
    renraku_office_route.scene_id = 5U;
    renraku_office_route.field_mode = 1U;
    renraku_office_route.event_code = FieldCollisionEventCode::event_6;
    renraku_office_route.event_table_available = true;
    renraku_office_route.event_table[6U] = 35U;
    const auto renraku_office =
        scripts.resolve_field_location_route(renraku_office_route);
    scripts.set_story_state({
        {"ito_fight_won", true},
        {"renraku_map_overlay", false},
    });
    const auto renraku_office_first_visit =
        scripts.resolve_field_location_route(renraku_office_route);
    scripts.set_story_state({
        {"ito_fight_won", true},
        {"renraku_map_overlay", true},
    });
    const auto renraku_office_repeat_visit =
        scripts.resolve_field_location_route(renraku_office_route);
    scripts.set_story_state({});
    struct RenrakuStoreServiceRoute {
        FieldCollisionEventCode event_code;
        std::string_view service_id;
    };
    constexpr std::array<RenrakuStoreServiceRoute, 4>
        kRenrakuStoreServiceRoutes{{
            {FieldCollisionEventCode::event_2, "wire_masters"},
            {FieldCollisionEventCode::event_3, "merlins_lore"},
            {FieldCollisionEventCode::event_4, "microtronics"},
            {FieldCollisionEventCode::event_5, "weapons_world"},
        }};
    bool renraku_store_service_routes_match = true;
    for (const auto& expected : kRenrakuStoreServiceRoutes) {
        FieldScriptRouteContext store_route{};
        store_route.scene_id = 5U;
        store_route.field_mode = 5U;
        store_route.event_code = expected.event_code;
        store_route.event_table_available = true;
        store_route.event_table[
            field_collision_event_value(expected.event_code)] = 35U;
        const auto route = scripts.resolve_field_location_route(store_route);
        renraku_store_service_routes_match =
            renraku_store_service_routes_match && route.has_value() &&
            route->kind == FieldScriptRouteKind::field_service &&
            route->script == FieldScriptId::host_field_service &&
            route->field_service_id == expected.service_id;
    }
    FieldScriptRouteContext fuchi_office_route{};
    fuchi_office_route.scene_id = 3U;
    fuchi_office_route.field_mode = 1U;
    fuchi_office_route.event_code = FieldCollisionEventCode::event_2;
    fuchi_office_route.event_table_available = true;
    fuchi_office_route.event_table[2U] = 21U;
    scripts.set_story_state({
        {"hospital_visited", true},
        {"cyberheart_safe", false},
    });
    const auto fuchi_office_first_visit =
        scripts.resolve_field_location_route(fuchi_office_route);
    scripts.set_story_state({
        {"hospital_visited", true},
        {"cyberheart_safe", true},
    });
    const auto fuchi_office_repeat_visit =
        scripts.resolve_field_location_route(fuchi_office_route);
    scripts.set_story_state({});
    FieldScriptRouteContext gates_undersound_route{};
    gates_undersound_route.scene_id = 0U;
    gates_undersound_route.field_mode = 0U;
    gates_undersound_route.event_code = FieldCollisionEventCode::event_3;
    gates_undersound_route.event_table_available = true;
    gates_undersound_route.event_table[3U] = 21U;
    scripts.set_story_state({
        {"mako_defeated", true},
        {"ogami_left", false},
    });
    const auto gates_undersound_first_visit =
        scripts.resolve_field_location_route(gates_undersound_route);
    scripts.set_story_state({
        {"mako_defeated", false},
        {"ogami_left", false},
    });
    const auto gates_undersound_pre_mako =
        scripts.resolve_field_location_route(gates_undersound_route);
    scripts.set_story_state({});

    struct AuthoredLocationRouteCase {
        std::uint8_t scene_id;
        std::uint8_t event_id;
        std::uint8_t destination_scene;
        WorldActivityMode destination_mode;
        bool expect_door_return_policy = true;
    };
    // Scene 6/event 0 and event 1 are ROM indexed-title-service overrides;
    // their Lua tasks are asserted below instead of as generic table routes.
    constexpr std::array<AuthoredLocationRouteCase, 42>
        kAuthoredLocationRouteCases{{
            {0U, 0U, 21U, WorldActivityMode::resource_activity},
            {0U, 1U, 12U, WorldActivityMode::field},
            {0U, 6U, 10U, WorldActivityMode::field},
            {0U, 7U, 21U, WorldActivityMode::resource_activity},
            {0U, 8U, 50U, WorldActivityMode::scripted_activity},
            {0U, 9U, 51U, WorldActivityMode::scripted_activity},
            {1U, 0U, 14U, WorldActivityMode::field},
            {1U, 1U, 53U, WorldActivityMode::scripted_activity},
            {1U, 6U, 13U, WorldActivityMode::field},
            {1U, 8U, 50U, WorldActivityMode::scripted_activity},
            {1U, 9U, 13U, WorldActivityMode::field},
            {1U, 10U, 51U, WorldActivityMode::scripted_activity},
            {1U, 11U, 52U, WorldActivityMode::scripted_activity},
            {2U, 7U, 26U, WorldActivityMode::resource_activity},
            {3U, 0U, 17U, WorldActivityMode::field},
            {3U, 1U, 13U, WorldActivityMode::field},
            {3U, 6U, 41U, WorldActivityMode::resource_activity},
            {3U, 7U, 51U, WorldActivityMode::scripted_activity},
            {3U, 8U, 52U, WorldActivityMode::scripted_activity},
            {3U, 9U, 53U, WorldActivityMode::scripted_activity},
            {4U, 0U, 13U, WorldActivityMode::field},
            {4U, 1U, 10U, WorldActivityMode::field},
            // This side event is near the Medicine Lodge, but the ROM/site
            // audit has not established it as a doorway.
            {4U, 6U, 0U, WorldActivityMode::field, false},
            {5U, 1U, 16U, WorldActivityMode::field},
            {5U, 6U, 35U, WorldActivityMode::resource_activity},
            {7U, 0U, 13U, WorldActivityMode::field},
            {0U, 2U, 18U, WorldActivityMode::field},
            {0U, 3U, 21U, WorldActivityMode::resource_activity},
            {0U, 4U, 30U, WorldActivityMode::resource_activity},
            {0U, 5U, 21U, WorldActivityMode::resource_activity},
            {1U, 2U, 26U, WorldActivityMode::resource_activity},
            {1U, 3U, 13U, WorldActivityMode::field},
            {1U, 4U, 15U, WorldActivityMode::field},
            {1U, 5U, 13U, WorldActivityMode::field},
            {2U, 3U, 26U, WorldActivityMode::resource_activity},
            {3U, 2U, 21U, WorldActivityMode::resource_activity},
            {3U, 3U, 30U, WorldActivityMode::resource_activity},
            {3U, 4U, 13U, WorldActivityMode::field},
            {3U, 5U, 11U, WorldActivityMode::field},
            {4U, 2U, 13U, WorldActivityMode::field},
            {4U, 4U, 13U, WorldActivityMode::field},
            {4U, 5U, 13U, WorldActivityMode::field},
        }};
    constexpr std::array<std::string_view, 31U> kKnownClearStoryFacts{{
        "motel_bill_paid", "tarislar_asked_shale", "owlfeather_asked",
        "aragorn_found", "aragorn_freed_told", "shaman_met",
        "shaman_item4_given", "shaman_pelt_given", "serpent_scale_taken",
        "shaman_tasks_done", "michael_alias_learned", "mako_defeated",
        "renraku_map_overlay", "michael_mission_told", "cyberheart_safe",
        "ogami_left", "ito_fight_won", "ritual_of_binding",
        "red_buffalo_woman", "ilene_met", "gillian_initiation",
        "garden_apts_entered", "landmark_map_taken", "holopix_shown",
        "medicine_lodge_turned_away", "hospital_visited",
        "renraku_map_shown", "both_maps_shown", "post_ito_briefed",
        "heart_delivered", "frosty_met",
    }};
    StoryFacts known_clear_story_facts;
    for (const auto fact_id : kKnownClearStoryFacts) {
        known_clear_story_facts.emplace(std::string(fact_id), false);
    }
    scripts.set_story_state(known_clear_story_facts);
    bool authored_location_routes_match = true;
    for (const auto& route_case : kAuthoredLocationRouteCases) {
        FieldScriptRouteContext route_context{};
        route_context.scene_id = route_case.scene_id;
        route_context.event_code =
            field_collision_event_code_from_id(route_case.event_id);
        route_context.event_table_available = true;
        route_context.event_table[route_case.event_id] =
            route_case.destination_scene;
        const auto route = scripts.resolve_field_location_route(route_context);
        authored_location_routes_match =
            route.has_value() &&
            route->kind == FieldScriptRouteKind::area_event &&
            route->script == FieldScriptId::area_event_table &&
            route->area_event_target == route_case.destination_scene &&
            route->area_event_destination_mode ==
                route_case.destination_mode &&
            route->return_anchor ==
                (route_case.expect_door_return_policy
                     ? FieldLocationReturnAnchor::collision_probe_lead
                     : FieldLocationReturnAnchor::none) &&
            route->return_facing ==
                (route_case.expect_door_return_policy
                     ? FieldLocationReturnFacing::face_away_from_entry
                     : FieldLocationReturnFacing::
                           preserve_entry_heading) &&
            authored_location_routes_match;
        if (!authored_location_routes_match) {
            std::cerr << "authored route mismatch scene="
                      << static_cast<unsigned>(route_case.scene_id)
                      << " event=" << static_cast<unsigned>(route_case.event_id)
                      << " route_kind="
                      << (route.has_value()
                              ? static_cast<unsigned>(route->kind)
                              : 999U)
                      << " target="
                      << (route.has_value() &&
                                  route->area_event_target.has_value()
                              ? static_cast<unsigned>(
                                    *route->area_event_target)
                              : 999U)
                      << " boundary="
                      << (route.has_value() ? route->boundary_reason
                                            : std::string{})
                      << " lua_failure=" << scripts.failure()
                      << '\n';
            break;
        }
    }

    if (!expect(
            stoker_route.has_value() &&
                stoker_route->kind == FieldScriptRouteKind::dialogue &&
                stoker_route->script == FieldScriptId::lua_dialogue &&
                !stoker_route->area_event_target.has_value() &&
                stoker_route->entry_dialogue_module == "michael_package" &&
                stoker_route->entry_dialogue_function == "stoker_interaction" &&
                stoker_route->entry_location_type == "motel" &&
                stoker_route->entry_location_id == "stoker_motel" &&
                stoker_route->entry_text_profile == "stoker.motel" &&
                stoker_route->entry_speaker_id == "stoker" &&
                stoker_route->return_anchor ==
                    FieldLocationReturnAnchor::collision_probe_lead &&
                stoker_route->return_facing ==
                    FieldLocationReturnFacing::face_away_from_entry &&
                stoker_paid_route.has_value() &&
                stoker_paid_route->kind ==
                    FieldScriptRouteKind::area_event &&
                stoker_paid_route->area_event_target == 26U &&
                jump_house_route.has_value() &&
                jump_house_route->kind == FieldScriptRouteKind::area_event &&
                jump_house_route->area_event_target == 13U &&
                jump_house_route->entry_dialogue_module == "building" &&
                jump_house_route->entry_dialogue_function ==
                    "present_entry_description" &&
                jump_house_route->entry_location_type == "building" &&
                jump_house_route->entry_location_id == "jump_house" &&
                jump_house_route->entry_text_profile == "jump_house.entry" &&
                jump_house_route->entry_speaker_id == "jump_house_entry" &&
                jump_house_route->entry_continue_result_id == "shown" &&
                jump_house_alternate_route.has_value() &&
                jump_house_alternate_route->area_event_target == 13U &&
                jump_house_alternate_route->entry_dialogue_module.empty() &&
                ares_route.has_value() &&
                ares_route->kind == FieldScriptRouteKind::field_service &&
                ares_route->script == FieldScriptId::host_field_service &&
                ares_route->field_service_id == "ares_weapon_emporium" &&
                ares_route->return_anchor ==
                    FieldLocationReturnAnchor::collision_probe_lead &&
                // ROM 0xBC36/0xBD34 prepares the shared return point and
                // 0x09B8 restores outward heading for same-map service exits.
                ares_route->return_facing ==
                    FieldLocationReturnFacing::face_away_from_entry &&
                scene20_route.has_value() &&
                scene20_route->kind == FieldScriptRouteKind::area_event &&
                scene20_route->area_event_target == 20U &&
                scene20_route->area_event_destination_mode ==
                    WorldActivityMode::field &&
                scene20_route->route_preparation.has_value() &&
                scene20_route->route_preparation->module == "ilene" &&
                scene20_route->route_preparation->function ==
                    "prepare_scene_20_entry" &&
                scene20_route->return_anchor ==
                    FieldLocationReturnAnchor::collision_probe_lead &&
                scene20_route->return_facing ==
                    FieldLocationReturnFacing::face_away_from_entry &&
                scene26_route.has_value() &&
                scene26_route->kind == FieldScriptRouteKind::area_event &&
                scene26_route->area_event_target == 26U &&
                scene26_route->area_event_destination_mode ==
                    WorldActivityMode::resource_activity &&
                !scene26_route->route_preparation.has_value() &&
                scene26_route->return_anchor ==
                    FieldLocationReturnAnchor::collision_probe_lead &&
                scene26_route->return_facing ==
                    FieldLocationReturnFacing::face_away_from_entry &&
                council_inn_route.has_value() &&
                council_inn_route->field_exit_prompt.has_value() &&
                council_inn_route->field_exit_prompt->module ==
                    "council_island_inn" &&
                council_inn_other_event_route.has_value() &&
                council_inn_other_event_route->kind ==
                    FieldScriptRouteKind::area_event &&
                council_inn_other_event_route->area_event_target == 10U &&
                !council_inn_other_event_route->field_exit_prompt.has_value() &&
                missing_event_route.has_value() &&
                missing_event_route->kind == FieldScriptRouteKind::no_route &&
                missing_event_route->event_code == 255U &&
                unmapped_route.has_value() &&
                unmapped_route->kind == FieldScriptRouteKind::no_route &&
                !unmapped_route->area_event_target.has_value() &&
                other_map_route.has_value() &&
                other_map_route->kind == FieldScriptRouteKind::area_event &&
                other_map_route->area_event_target == 13U &&
                other_map_route->area_event_destination_mode ==
                    WorldActivityMode::field &&
                missing_table_route.has_value() &&
                // Passport Lodge event 2 now has a same-map prompt task. If
                // its source table result is absent, preserve the task
                // boundary instead of silently dropping the interaction.
                missing_table_route->kind ==
                    FieldScriptRouteKind::source_boundary &&
                missing_table_route->boundary_reason.find(
                    "location.source_scene_destination_missing:council_passport_lodge.rom_event_02") !=
                    std::string::npos &&
                destination_ranges_match &&
                renraku_office.has_value() &&
                renraku_office->kind ==
                    FieldScriptRouteKind::source_boundary &&
                renraku_office->boundary_reason.find(
                    "location.condition_unknown") != std::string::npos &&
                renraku_office_first_visit.has_value() &&
                renraku_office_first_visit->area_event_target == 35U &&
                renraku_office_first_visit->entry_dialogue_module ==
                    "renraku_offices" &&
                renraku_office_first_visit->entry_dialogue_function ==
                    "present_map_overlay_entry" &&
                renraku_office_first_visit->entry_continue_outcome_type ==
                    std::optional<DialogueOutcomeType>{
                        DialogueOutcomeType::resume_source_route} &&
                renraku_office_first_visit->entry_resource_override ==
                    FieldLocationResourceEntryOverride::
                        index_five_marker_zero &&
                renraku_office_repeat_visit.has_value() &&
                renraku_office_repeat_visit->area_event_target == 35U &&
                renraku_office_repeat_visit->entry_dialogue_module.empty() &&
                renraku_office_repeat_visit->entry_resource_override ==
                    FieldLocationResourceEntryOverride::none &&
                renraku_store_service_routes_match &&
                fuchi_office_first_visit.has_value() &&
                fuchi_office_first_visit->area_event_target == 21U &&
                fuchi_office_first_visit->entry_dialogue_module ==
                    "fuchi_offices" &&
                fuchi_office_first_visit->entry_dialogue_function ==
                    "present_cyberheart_entry" &&
                fuchi_office_first_visit->entry_continue_outcome_type ==
                    std::optional<DialogueOutcomeType>{
                        DialogueOutcomeType::resume_source_route} &&
                fuchi_office_first_visit->entry_resource_override ==
                    FieldLocationResourceEntryOverride::
                        index_two_marker_three &&
                fuchi_office_repeat_visit.has_value() &&
                fuchi_office_repeat_visit->area_event_target == 21U &&
                fuchi_office_repeat_visit->entry_dialogue_module.empty() &&
                fuchi_office_repeat_visit->entry_resource_override ==
                    FieldLocationResourceEntryOverride::none &&
                gates_undersound_first_visit.has_value() &&
                gates_undersound_first_visit->kind ==
                    FieldScriptRouteKind::field_service &&
                gates_undersound_first_visit->script ==
                    FieldScriptId::lua_field_service &&
                !gates_undersound_first_visit->area_event_target.has_value() &&
                gates_undersound_first_visit->indexed_title_service.has_value() &&
                gates_undersound_first_visit->indexed_title_service->module ==
                    "gates_undersound" &&
                gates_undersound_first_visit->indexed_title_service->function ==
                    "present_ogami_departure" &&
                gates_undersound_pre_mako.has_value() &&
                gates_undersound_pre_mako->kind ==
                    FieldScriptRouteKind::area_event &&
                gates_undersound_pre_mako->area_event_target == 21U &&
                authored_location_routes_match,
            "Lua did not resolve ROM-backed field location routes and destination modes")) {
        const auto dump_route = [](const char* label,
                                   const std::optional<FieldScriptRoute>& route) {
            std::cerr << label << "=";
            if (!route.has_value()) {
                std::cerr << "missing\n";
                return;
            }
            std::cerr << static_cast<unsigned>(route->kind)
                      << " script=" << static_cast<unsigned>(route->script)
                      << " target="
                      << (route->area_event_target.has_value()
                              ? static_cast<unsigned>(
                                    *route->area_event_target)
                              : 999U)
                      << " entry=" << route->entry_dialogue_module << '.'
                      << route->entry_dialogue_function
                      << " result=" << route->entry_continue_result_id
                      << " resource_override="
                      << static_cast<unsigned>(route->entry_resource_override)
                      << " service=" << route->field_service_id
                      << " title_service="
                      << (route->indexed_title_service.has_value()
                              ? route->indexed_title_service->module + "." +
                                    route->indexed_title_service->function
                              : std::string{})
                      << " boundary=" << route->boundary_reason << '\n';
        };
        dump_route("stoker", stoker_route);
        dump_route("stoker_paid", stoker_paid_route);
        dump_route("jump_house", jump_house_route);
        dump_route("jump_house_alt", jump_house_alternate_route);
        dump_route("ares", ares_route);
        dump_route("scene20", scene20_route);
        dump_route("scene26", scene26_route);
        dump_route("renraku", renraku_office);
        dump_route("renraku_first", renraku_office_first_visit);
        dump_route("renraku_repeat", renraku_office_repeat_visit);
        dump_route("fuchi_first", fuchi_office_first_visit);
        dump_route("fuchi_repeat", fuchi_office_repeat_visit);
        dump_route("gates_first", gates_undersound_first_visit);
        dump_route("gates_pre_mako", gates_undersound_pre_mako);
        dump_route("missing_event", missing_event_route);
        dump_route("unmapped", unmapped_route);
        dump_route("other_map", other_map_route);
        dump_route("missing_table", missing_table_route);
        std::cerr << "authored_location_routes_match="
                  << authored_location_routes_match << '\n';
        std::cerr << scripts.failure() << '\n';
        return 2;
    }

    scripts.set_story_state({
        {"red_buffalo_woman", true},
        {"ilene_met", false},
        {"field_mode_effect_flag_bit_0", false},
        {"notebook_tip_flag_bit_76", true},
        {"pending_world_effect", false},
    });
    scripts.set_field_mode_context(
        ScriptFieldModeContext{2U, 0U, 0});
    scripts.set_location_context(
        "building", "hollywood_correctional_facility",
        "field.scene_20.ilene_gate", "field_narrator");
    const auto ilene_preparation =
        scripts.call_string("ilene", "prepare_scene_20_entry");
    const auto ilene_preparation_facts = scripts.story_state();
    if (!expect(ilene_preparation ==
                        std::optional<std::string>{"continue"} &&
                    ilene_preparation_facts.at("pending_world_effect"),
                "Ilene service 19 did not arm FFE182 when all ROM gates pass")) {
        std::cerr << scripts.failure() << '\n';
        return 2;
    }

    const auto verify_ilene_gate_blocks = [&scripts](
        const StoryFacts& facts, const ScriptFieldModeContext field_context,
        const std::string_view location_id) {
        scripts.set_story_state(facts);
        scripts.set_field_mode_context(field_context);
        scripts.set_location_context(
            "building", location_id, "field.scene_20.ilene_gate",
            "field_narrator");
        const auto result =
            scripts.call_string("ilene", "prepare_scene_20_entry");
        const auto final_facts = scripts.story_state();
        const auto marker = final_facts.find("pending_world_effect");
        return result == std::optional<std::string>{"continue"} &&
               (marker == final_facts.end() || !marker->second);
    };
    const StoryFacts ilene_allowed_facts{
        {"red_buffalo_woman", true},
        {"ilene_met", false},
        {"field_mode_effect_flag_bit_0", false},
        {"notebook_tip_flag_bit_76", true},
        {"pending_world_effect", false},
    };
    auto ilene_blocked_facts = ilene_allowed_facts;
    ilene_blocked_facts["red_buffalo_woman"] = false;
    const bool blocks_missing_shaman = verify_ilene_gate_blocks(
        ilene_blocked_facts, ScriptFieldModeContext{2U, 0U, 0},
        "hollywood_correctional_facility");
    ilene_blocked_facts = ilene_allowed_facts;
    ilene_blocked_facts["ilene_met"] = true;
    const bool blocks_already_met = verify_ilene_gate_blocks(
        ilene_blocked_facts, ScriptFieldModeContext{2U, 0U, 0},
        "hollywood_correctional_facility");
    // [C] ROM 0x543D4..0x543EC: FFFC34 bit 0 OR FFFC38 bit 12 (tip 76)
    // arms FFE182; with both clear the service returns without arming.
    ilene_blocked_facts = ilene_allowed_facts;
    ilene_blocked_facts["notebook_tip_flag_bit_76"] = false;
    const bool blocks_tip_gate = verify_ilene_gate_blocks(
        ilene_blocked_facts, ScriptFieldModeContext{2U, 0U, 0},
        "hollywood_correctional_facility");
    // The FFFC30 copy of bit 12 (tip 12) is a different word; it must not
    // satisfy the FFFC38 gate.
    ilene_blocked_facts["notebook_tip_flag_bit_12"] = true;
    const bool blocks_wrong_tip_word = verify_ilene_gate_blocks(
        ilene_blocked_facts, ScriptFieldModeContext{2U, 0U, 0},
        "hollywood_correctional_facility");
    auto ilene_effect_only_facts = ilene_allowed_facts;
    ilene_effect_only_facts["notebook_tip_flag_bit_76"] = false;
    ilene_effect_only_facts["field_mode_effect_flag_bit_0"] = true;
    scripts.set_story_state(ilene_effect_only_facts);
    scripts.set_field_mode_context(ScriptFieldModeContext{2U, 0U, 0});
    scripts.set_location_context(
        "building", "hollywood_correctional_facility",
        "field.scene_20.ilene_gate", "field_narrator");
    const auto ilene_effect_only_result =
        scripts.call_string("ilene", "prepare_scene_20_entry");
    const auto ilene_effect_only_state = scripts.story_state();
    const auto ilene_effect_only_marker =
        ilene_effect_only_state.find("pending_world_effect");
    const bool arms_on_effect_flag =
        ilene_effect_only_result == std::optional<std::string>{"continue"} &&
        ilene_effect_only_marker != ilene_effect_only_state.end() &&
        ilene_effect_only_marker->second;
    const bool blocks_alternate_result = verify_ilene_gate_blocks(
        ilene_allowed_facts, ScriptFieldModeContext{2U, 0U, 1},
        "hollywood_correctional_facility");
    const bool blocks_wrong_location = verify_ilene_gate_blocks(
        ilene_allowed_facts, ScriptFieldModeContext{2U, 0U, 0},
        "council_island_hospital");
    if (!expect(blocks_missing_shaman && blocks_already_met &&
                    arms_on_effect_flag && blocks_tip_gate &&
                    blocks_wrong_tip_word &&
                    blocks_alternate_result && blocks_wrong_location,
                "Ilene service 19 armed FFE182 outside one or more ROM gates")) {
        std::cerr << scripts.failure() << '\n';
        return 2;
    }

    std::vector<std::vector<std::uint16_t>> source_elevator_groups(56U);
    for (std::uint16_t scene_id = 21U; scene_id <= 25U; ++scene_id) {
        source_elevator_groups[scene_id] =
            {21U, 22U, 23U, 24U, 25U};
    }
    for (std::uint16_t scene_id = 26U; scene_id <= 29U; ++scene_id) {
        source_elevator_groups[scene_id] = {26U, 27U, 28U, 29U};
    }
    for (std::uint16_t scene_id = 30U; scene_id <= 34U; ++scene_id) {
        source_elevator_groups[scene_id] =
            {30U, 31U, 32U, 33U, 34U};
    }
    for (std::uint16_t scene_id = 35U; scene_id <= 40U; ++scene_id) {
        source_elevator_groups[scene_id] =
            {35U, 36U, 37U, 38U, 39U, 40U};
    }
    for (std::uint16_t scene_id = 41U; scene_id <= 43U; ++scene_id) {
        source_elevator_groups[scene_id] = {41U, 42U, 43U};
    }
    const auto endpoint_elevator_entry =
        scripts.resolve_field_location_entry(
            25U, FieldCollisionEventCode::event_29,
            source_elevator_groups);
    const auto member_elevator_entry =
        scripts.resolve_field_location_entry(
            22U, FieldCollisionEventCode::event_29,
            source_elevator_groups);
    const auto scene28_entry =
        scripts.resolve_field_location_entry(
            28U, FieldCollisionEventCode::event_29,
            source_elevator_groups);
    const auto scene36_entry =
        scripts.resolve_field_location_entry(
            36U, FieldCollisionEventCode::event_29,
            source_elevator_groups);
    const auto scene40_entry =
        scripts.resolve_field_location_entry(
            40U, FieldCollisionEventCode::event_29,
            source_elevator_groups);
    const auto scene32_entry =
        scripts.resolve_field_location_entry(
            32U, FieldCollisionEventCode::event_29,
            source_elevator_groups);
    const auto scene43_entry =
        scripts.resolve_field_location_entry(
            43U, FieldCollisionEventCode::event_29,
            source_elevator_groups);
    const auto no_group_entry = scripts.resolve_field_location_entry(
        5U, FieldCollisionEventCode::event_29, source_elevator_groups);
    const auto non_elevator_entry =
        scripts.resolve_field_location_entry(
            25U, FieldCollisionEventCode::event_28,
            source_elevator_groups);
    const auto elevator_destination =
        endpoint_elevator_entry.has_value()
            ? scripts.resolve_elevator_destination(
                  endpoint_elevator_entry->elevator_group, 3U)
            : std::optional<std::uint16_t>{};
    const auto invalid_elevator_destination =
        endpoint_elevator_entry.has_value()
            ? scripts.resolve_elevator_destination(
                  endpoint_elevator_entry->elevator_group, 5U)
            : std::optional<std::uint16_t>{};
    const auto six_floor_destination =
        scene40_entry.has_value()
            ? scripts.resolve_elevator_destination(
                  scene40_entry->elevator_group, 5U)
            : std::optional<std::uint16_t>{};
    const auto three_floor_destination =
        scene43_entry.has_value()
            ? scripts.resolve_elevator_destination(
                  scene43_entry->elevator_group, 0U)
            : std::optional<std::uint16_t>{};
    if (!expect(
            endpoint_elevator_entry.has_value() &&
                endpoint_elevator_entry->action ==
                    ScriptLocationEntryAction::open_elevator_selector &&
                endpoint_elevator_entry->elevator_group.scene_ids ==
                    std::vector<std::uint16_t>{21U, 22U, 23U, 24U, 25U} &&
                endpoint_elevator_entry->elevator_group.entry_floor == 4U &&
                member_elevator_entry.has_value() &&
                member_elevator_entry->elevator_group.entry_floor == 1U &&
                scene28_entry.has_value() &&
                scene28_entry->elevator_group.entry_floor == 2U &&
                scene36_entry.has_value() &&
                scene36_entry->elevator_group.entry_floor == 1U &&
                scene40_entry.has_value() &&
                scene40_entry->elevator_group.entry_floor == 5U &&
                scene32_entry.has_value() &&
                scene32_entry->elevator_group.entry_floor == 2U &&
                scene43_entry.has_value() &&
                scene43_entry->elevator_group.entry_floor == 2U &&
                no_group_entry.has_value() &&
                no_group_entry->action ==
                    ScriptLocationEntryAction::no_action &&
                non_elevator_entry.has_value() &&
                non_elevator_entry->action ==
                    ScriptLocationEntryAction::no_action &&
                elevator_destination == 24U &&
                !invalid_elevator_destination.has_value() &&
                three_floor_destination == 41U &&
                six_floor_destination == 40U,
            "Lua did not resolve ROM-backed elevator entry and destinations")) {
        std::cerr << scripts.failure() << '\n';
        return 105;
    }

    const auto collision = [](
                                const FieldCollisionEventCode event_code,
                                const std::uint16_t scene_id = 0U) {
        FieldMapCollisionEventInput input{};
        input.scene_id = scene_id;
        input.raw_collision_code =
            field_collision_event_value(event_code);
        return input;
    };
    const auto resolves_as = [&scripts](
                                 const FieldMapCollisionEventInput& input,
                                 const FieldMapEventAction action) {
        const auto decision = scripts.resolve_field_collision_event(input);
        return decision.has_value() && decision->action == action;
    };

    auto collision_input = collision(FieldCollisionEventCode::event_31);
    auto collision_decision =
        scripts.resolve_field_collision_event(collision_input);
    if (!expect(collision_decision.has_value() &&
                    collision_decision->action ==
                        FieldMapEventAction::begin_event_31_activity &&
                    collision_decision->source_event_code ==
                        FieldCollisionEventCode::event_31 &&
                    collision_decision->event_code ==
                        FieldCollisionEventCode::event_31,
                "field activity semantics must resolve to the native continuation")) {
        std::cerr << scripts.failure() << '\n';
        return 3;
    }
    collision_input = collision(FieldCollisionEventCode::event_30);
    if (!expect(resolves_as(
                    collision_input,
                    FieldMapEventAction::begin_event_30_activity),
                "Lua must map event 30 to its typed activity action")) {
        std::cerr << scripts.failure() << '\n';
        return 4;
    }
    collision_input = collision(FieldCollisionEventCode::event_27);
    if (!expect(resolves_as(
                    collision_input,
                    FieldMapEventAction::begin_event_27_activity),
                "Lua must map event 27 to its typed activity action")) {
        std::cerr << scripts.failure() << '\n';
        return 5;
    }
    collision_input = collision(FieldCollisionEventCode::event_28);
    if (!expect(resolves_as(
                    collision_input,
                    FieldMapEventAction::begin_event_28_activity),
                "Lua must begin an idle event-28 transition")) {
        std::cerr << scripts.failure() << '\n';
        return 6;
    }
    collision_input = collision(FieldCollisionEventCode::event_29);
    if (!expect(resolves_as(
                    collision_input,
                    FieldMapEventAction::begin_event_29_activity),
                "Lua must begin an idle event-29 transition")) {
        std::cerr << scripts.failure() << '\n';
        return 7;
    }
    collision_input.activity_sequence_active = true;
    if (!expect(resolves_as(
                    collision_input,
                    FieldMapEventAction::skip_world_interaction),
                "Lua must suppress a second event-29 activity")) {
        std::cerr << scripts.failure() << '\n';
        return 8;
    }
    collision_input = collision(FieldCollisionEventCode::event_28);
    collision_input.activity_sequence_active = true;
    if (!expect(resolves_as(
                    collision_input,
                    FieldMapEventAction::skip_world_interaction),
                "Lua must suppress event 28 during an activity")) {
        std::cerr << scripts.failure() << '\n';
        return 9;
    }
    collision_input = collision(FieldCollisionEventCode::event_26);
    collision_input.raw_collision_code = 218U;
    collision_decision =
        scripts.resolve_field_collision_event(collision_input);
    if (!expect(collision_decision.has_value() &&
                    collision_decision->action ==
                        FieldMapEventAction::mark_projected_terrain &&
                    !collision_decision->projected_terrain_event_published,
                "Lua must retain the source terrain-marker suppression")) {
        std::cerr << scripts.failure() << '\n';
        return 10;
    }
    collision_input.raw_collision_code = 26U;
    collision_input.world_effect_control_bit = true;
    collision_decision =
        scripts.resolve_field_collision_event(collision_input);
    if (!expect(collision_decision.has_value() &&
                    !collision_decision->projected_terrain_event_published,
                "Lua must honor the world-effect terrain suppression")) {
        std::cerr << scripts.failure() << '\n';
        return 11;
    }
    // ROM 0xB7B8 event 0x1A publishes FFE178 when the terrain low byte is
    // not 0xDA and FFFC1C bit 7 is clear; Lua receives that named decision.
    collision_input.raw_collision_code = 26U;
    collision_input.world_effect_control_bit = false;
    collision_decision =
        scripts.resolve_field_collision_event(collision_input);
    if (!expect(collision_decision.has_value() &&
                    collision_decision->projected_terrain_event_published,
                "Lua must publish eligible projected terrain events")) {
        std::cerr << scripts.failure() << '\n';
        return 111;
    }
    constexpr std::array<FieldCollisionEventCode, 4> maglock_events{
        FieldCollisionEventCode::event_2,
        FieldCollisionEventCode::event_3,
        FieldCollisionEventCode::event_4,
        FieldCollisionEventCode::event_5,
    };
    for (const auto event_code : maglock_events) {
        collision_input = collision(event_code, 20U);
        collision_input.maglocks_disabled = false;
        if (!expect(resolves_as(
                        collision_input,
                        FieldMapEventAction::begin_maglock_interaction),
                    "Lua must route each enabled scene-20 lock code to the maglock handler")) {
            std::cerr << scripts.failure() << '\n';
            return 12;
        }
    }
    collision_input = collision(FieldCollisionEventCode::event_2, 20U);
    if (!expect(resolves_as(
                    collision_input,
                    FieldMapEventAction::begin_maglock_interaction),
                "Lua must preserve the maglock prompt when restored FFE17F is unknown")) {
        std::cerr << scripts.failure() << '\n';
        return 20;
    }
    collision_input = collision(FieldCollisionEventCode::event_4, 20U);
    collision_input.terrain_event_suppressed = true;
    if (!expect(resolves_as(
                    collision_input,
                    FieldMapEventAction::project_world_interaction),
                "Lua must honor terrain suppression before maglock dispatch")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    for (const auto event_code : maglock_events) {
        collision_input = collision(event_code, 20U);
        collision_input.maglocks_disabled = true;
        collision_decision =
            scripts.resolve_field_collision_event(collision_input);
        if (!expect(collision_decision.has_value() &&
                        collision_decision->action ==
                            FieldMapEventAction::project_world_interaction &&
                        collision_decision->mode_event_code_published,
                    "FFE17F must bypass each event-2-through-5 maglock prompt")) {
            std::cerr << scripts.failure() << '\n';
            return 19;
        }
    }
    for (const auto event_code : maglock_events) {
        collision_input = collision(event_code, 4U);
        collision_input.world_mode = 1U; // 0x167AE field-scene mode
        collision_input.maglocks_disabled = false;
        collision_decision =
            scripts.resolve_field_collision_event(collision_input);
        if (!expect(collision_decision.has_value() &&
                        collision_decision->action ==
                            FieldMapEventAction::project_world_interaction &&
                        collision_decision->mode_event_code_published,
                    "field-scene event codes 2..5 must reach the event table, not the maglock prompt")) {
            std::cerr << scripts.failure() << '\n';
            return 21;
        }

        collision_input = collision(event_code, 21U);
        collision_input.world_mode = 2U; // 0x167AE resource-activity mode
        collision_input.maglocks_disabled = false;
        collision_decision =
            scripts.resolve_field_collision_event(collision_input);
        if (!expect(collision_decision.has_value() &&
                        collision_decision->action ==
                            FieldMapEventAction::begin_maglock_interaction &&
                        !collision_decision->mode_event_code_published,
                    "resource-mode event codes 2..5 must enter the conditional maglock prompt")) {
            std::cerr << scripts.failure() << '\n';
            return 22;
        }
    }
    collision_input = collision(FieldCollisionEventCode::event_24);
    if (!expect(resolves_as(
                    collision_input,
                    FieldMapEventAction::begin_security_terminal),
                "Lua must route event 24 to the security terminal")) {
        std::cerr << scripts.failure() << '\n';
        return 14;
    }
    collision_input = collision(FieldCollisionEventCode::event_25);
    collision_input.field_transition_context = 19U;
    collision_decision =
        scripts.resolve_field_collision_event(collision_input);
    if (!expect(collision_decision.has_value() &&
                    collision_decision->action ==
                        FieldMapEventAction::begin_event_25_activity,
                "Lua must select event-25 activity in its source context")) {
        std::cerr << scripts.failure() << '\n';
        return 15;
    }
    collision_input.field_transition_context = 0U;
    // ROM 0xB7B8's ordinary event-0x19 branch writes collision 0x00A8,
    // direction probe -0x58, and continuation event 8.
    collision_decision =
        scripts.resolve_field_collision_event(collision_input);
    if (!expect(collision_decision.has_value() &&
                    collision_decision->action ==
                        FieldMapEventAction::project_world_interaction &&
                    collision_decision->event_code ==
                        FieldCollisionEventCode::event_8 &&
                    collision_decision->raw_collision_code == 168U &&
                    collision_decision->rewrite_direction_probe &&
                    collision_decision->direction_probe_value == -88 &&
                    collision_decision->rewrite_quantized_delta &&
                    collision_decision->quantized_delta == 168U,
                "Lua must preserve the context-free event-25 rewrite")) {
        std::cerr << scripts.failure() << '\n';
        return 16;
    }
    // ROM 0xB7B8 performs the event-0x19 rewrite before its field-mode-exit
    // branch, so the native rewrite must survive that later action choice.
    collision_input.field_global_flags = 0x50U;
    collision_decision =
        scripts.resolve_field_collision_event(collision_input);
    if (!expect(collision_decision.has_value() &&
                    collision_decision->action ==
                        FieldMapEventAction::begin_field_mode_exit &&
                    collision_decision->event_code ==
                        FieldCollisionEventCode::event_8 &&
                    collision_decision->raw_collision_code == 168U &&
                    collision_decision->direction_probe_value == -88 &&
                    collision_decision->quantized_delta == 168U,
                "event-25 rewrite must survive the mode-exit action")) {
        std::cerr << scripts.failure() << '\n';
        return 112;
    }
    collision_input = collision(FieldCollisionEventCode::event_0);
    collision_input.world_mode = 2U;
    collision_input.interaction_gate = 1U;
    collision_decision =
        scripts.resolve_field_collision_event(collision_input);
    if (!expect(collision_decision.has_value() &&
                    collision_decision->action ==
                        FieldMapEventAction::skip_world_interaction &&
                    collision_decision->mode_event_code_published,
                "Lua must suppress gated generic interactions")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    collision_input = collision(FieldCollisionEventCode::event_1);
    // [C] ROM 0xB7B8's retry gate is restricted to low-five-bit identity 0;
    // other world interactions keep their normal projected interaction path.
    collision_input.world_mode = 2U;
    collision_input.interaction_gate = 1U;
    collision_decision =
        scripts.resolve_field_collision_event(collision_input);
    if (!expect(collision_decision.has_value() &&
                    collision_decision->action ==
                        FieldMapEventAction::project_world_interaction &&
                    collision_decision->mode_event_code_published,
                "the resource-site retry gate must not suppress nonzero world interactions")) {
        std::cerr << scripts.failure() << '\n';
        return 117;
    }
    collision_input.field_global_flags = 80U;
    collision_decision =
        scripts.resolve_field_collision_event(collision_input);
    if (!expect(collision_decision.has_value() &&
                    collision_decision->action ==
                        FieldMapEventAction::begin_field_mode_exit &&
                    !collision_decision->mode_event_code_published,
                "Lua must select field-mode exit from the typed state fact")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    const auto actor_context = [](
                                   const std::string_view profile_id,
                                   const std::string_view instance_id,
                                   const std::uint16_t entity_kind,
                                   const ScriptActorActionKind action_kind,
                                   const std::uint8_t action_code,
                                   const std::uint8_t entry_delay,
                                   const bool spawn) {
        ScriptActorBehaviorContext context{};
        context.profile_id = profile_id;
        context.entity_kind = entity_kind;
        context.action_kind = action_kind;
        context.action_code = action_code;
        context.entry_delay = entry_delay;
        context.instance_id = instance_id;
        context.spawn = spawn;
        return context;
    };
    std::vector<std::string> observed_heartbeats;
    scripts.set_actor_heartbeat_observer(
        [&observed_heartbeats](const std::string_view actor_id,
                               const std::string_view profile_id,
                               const ScriptActorHeartbeatPhase phase) {
            const auto phase_name =
                phase == ScriptActorHeartbeatPhase::behavior
                    ? "behavior"
                    : "render";
            observed_heartbeats.push_back(
                std::string(actor_id) + "|" + std::string(profile_id) + "|" +
                phase_name);
        });
    auto guard_wait_context = actor_context(
        "corp_guard_k05_item06", "guard_wait", 5U,
        ScriptActorActionKind::item, 6U, 1U, true);
    const auto guard_wait = scripts.actor_heartbeat(guard_wait_context);
    guard_wait_context.spawn = false;
    const auto guard_wait_tick = scripts.actor_heartbeat(guard_wait_context);
    if (!expect(observed_heartbeats.size() == 2U &&
                    observed_heartbeats[0] ==
                        "guard_wait|corp_guard_k05_item06|behavior" &&
                    observed_heartbeats[1] ==
                        "guard_wait|corp_guard_k05_item06|behavior",
                "actor Lua heartbeats must report stable actor, profile, and phase")) {
        return 19;
    }

    auto guard_entry_context = actor_context(
        "corp_guard_k05_item06", "guard_entry", 5U,
        ScriptActorActionKind::item, 6U, 0U, true);
    const auto guard_entry_spawn =
        scripts.actor_heartbeat(guard_entry_context);
    guard_entry_context.spawn = false;
    const auto guard_entry = scripts.actor_heartbeat(guard_entry_context);
    const auto guard_hold = scripts.actor_heartbeat(guard_entry_context);
    guard_entry_context.phase = ScriptActorHeartbeatPhase::render;
    std::optional<ScriptActorBehaviorDecision> guard_entry_last_frame;
    for (std::size_t frame = 0; frame < 9U; ++frame) {
        guard_entry_last_frame =
            scripts.actor_heartbeat(guard_entry_context);
    }
    if (!expect(std::find(observed_heartbeats.begin(),
                          observed_heartbeats.end(),
                          "guard_entry|corp_guard_k05_item06|render") !=
                    observed_heartbeats.end(),
                "render heartbeats must be present in the actor observer")) {
        return 19;
    }

    auto pedestrian_context = actor_context(
        "pedestrian_k0b_none00", "pedestrian_entry", 11U,
        ScriptActorActionKind::none, 0U, 0U, true);
    const auto pedestrian_spawn = scripts.actor_heartbeat(pedestrian_context);
    pedestrian_context.spawn = false;
    const auto pedestrian_entry = scripts.actor_heartbeat(pedestrian_context);

    const auto spawn_activity_scan_actor =
        [&scripts, &actor_context](const std::string_view actor_id,
                                  const std::uint8_t slot,
                                  const std::uint8_t service_flags,
                                  const std::uint8_t physical_meter) {
            auto context = actor_context(
                "gargoyle_k0d_none00", actor_id, 13U,
                ScriptActorActionKind::none, 0U, 0U, true);
            context.dynamic_world_encounter_actor = true;
            context.source_record_slot = slot;
            set_actor_facts_from_fixture_record(context, service_flags);
            ScriptCombatantFacts combatant{};
            combatant.record_type = slot;
            combatant.physical_meter = physical_meter;
            context.combatant = combatant;
            return scripts.actor_heartbeat(context);
        };
    const auto scan_down_actor = spawn_activity_scan_actor(
        "scene_55_scan_down", 4U, 0x11U, 10U);
    const auto scan_dead_actor = spawn_activity_scan_actor(
        "scene_55_scan_dead", 5U, 0x41U, 10U);
    const auto scan_zero_meter_actor = spawn_activity_scan_actor(
        "scene_55_scan_zero", 6U, 0x01U, 0U);
    auto scan_inactive_context = actor_context(
        "pedestrian_k0b_none00", "scene_55_scan_inactive", 11U,
        ScriptActorActionKind::none, 0U, 0U, true);
    scan_inactive_context.source_record_slot = 7U;
    set_actor_facts_from_fixture_record(scan_inactive_context, 0U);
    ScriptCombatantFacts scan_inactive_combatant{};
    scan_inactive_combatant.record_type = 7U;
    scan_inactive_combatant.physical_meter = 10U;
    scan_inactive_context.combatant = scan_inactive_combatant;
    const auto scan_inactive_spawn =
        scripts.actor_heartbeat(scan_inactive_context);
    const auto scan_live_actor = spawn_activity_scan_actor(
        "scene_55_scan_live", 8U, 0x01U, 1U);
    const std::vector<std::string> scene_55_scan_ids{
        "scene_55_scan_down", "scene_55_scan_dead", "scene_55_scan_zero",
        "scene_55_scan_inactive", "scene_55_scan_live"};
    const auto scene_55_scan_result =
        scripts.has_world_scene_effect_target(scene_55_scan_ids);
    // The host sends a semantic candidate set; candidate order carries no
    // source-record position. A stable ID remains valid anywhere in the list.
    const std::vector<std::string> scene_55_reordered_ids{
        "scene_55_scan_live", "scene_55_scan_down",
        "scene_55_scan_dead", "scene_55_scan_zero",
        "scene_55_scan_inactive"};
    const auto scene_55_reordered_result =
        scripts.has_world_scene_effect_target(scene_55_reordered_ids);
    const std::vector<std::string> scene_55_no_scan_ids{
        "scene_55_scan_down", "scene_55_scan_dead", "scene_55_scan_zero",
        "scene_55_scan_inactive"};
    const auto scene_55_no_scan_result =
        scripts.has_world_scene_effect_target(scene_55_no_scan_ids);
    const std::vector<std::string> scene_55_missing_state_ids{
        "scene_55_missing_actor_state"};
    const auto scene_55_missing_state_result =
        scripts.has_world_scene_effect_target(scene_55_missing_state_ids);
    const auto outro_armed =
        scripts.advance_tarislar_tomb_outro(true, {}, true);
    const auto outro_inactive =
        scripts.advance_tarislar_tomb_outro(false, {}, false);
    if (!expect(scan_down_actor.has_value() && scan_dead_actor.has_value() &&
                    scan_zero_meter_actor.has_value() &&
                    scan_inactive_spawn.has_value() &&
                    scan_live_actor.has_value() &&
                    scene_55_scan_result == std::optional<bool>{true} &&
                    scene_55_reordered_result == std::optional<bool>{true} &&
                    scene_55_no_scan_result == std::optional<bool>{false} &&
                    !scene_55_missing_state_result.has_value() &&
                    outro_armed == scripting::ScriptTarislarTombOutroStep::armed &&
                    outro_inactive ==
                        scripting::ScriptTarislarTombOutroStep::inactive,
                "Scene-55 effect actor scan must read active, living actor meters from Lua state")) {
        std::cerr << scripts.failure() << '\n';
        return 19;
    }

    const auto unsupported_guard_action = scripts.actor_heartbeat(actor_context(
        "corp_guard_k05_item06", "unsupported_guard_action", 5U,
        ScriptActorActionKind::item, 5U, 0U, true));
    const auto unsupported_profile = scripts.actor_heartbeat(actor_context(
        "corp_guard_k05_item06", "unsupported_profile", 11U,
        ScriptActorActionKind::item, 6U, 0U, true));

    const auto target_marker_style_for_action =
        [&scripts, &actor_context](const std::string_view actor_id,
                   const std::string_view profile_id,
                   const std::uint16_t entity_kind,
                   const ScriptActorActionKind action_kind,
                   const std::uint8_t action_code,
                   const std::uint8_t physical_meter,
                   const std::uint8_t mental_meter,
                   const bool reads_stun_meter)
            -> std::optional<ScriptActorBehaviorDecision> {
        auto context = actor_context(profile_id, actor_id, entity_kind, action_kind,
                                     action_code, 0U, true);
        context.dynamic_world_encounter_actor = true;
        ScriptCombatantFacts marker_facts{};
        marker_facts.physical_meter = physical_meter;
        marker_facts.mental_meter = mental_meter;
        context.combatant = marker_facts;
        context.target_marker_reads_stun_meter = reads_stun_meter;
        set_actor_facts_from_fixture_record(context, 0x01U);
        if (!scripts.actor_heartbeat(context).has_value()) {
            std::cerr << "target marker actor spawn failed for " << profile_id
                      << ": " << scripts.failure() << '\n';
            return std::nullopt;
        }
        context.spawn = false;
        context.phase = ScriptActorHeartbeatPhase::render;
        context.target_selection_latched = true;
        auto decision = scripts.actor_heartbeat(context);
        if (!decision.has_value()) {
            std::cerr << "target marker render failed for " << profile_id
                      << ": " << scripts.failure() << '\n';
        }
        return decision;
    };
    // combat-fixes-1: ROM 0x5C7E tiers the target's +0x4C physical meter
    // (or +0x9C stun per the leader weapon rule), never its action code.
    // The action codes below deliberately disagree with the meters.
    const auto target_marker_action_0 = target_marker_style_for_action(
        "target_marker_action_0", "elven_mage_k06_spell09", 6U,
        ScriptActorActionKind::spell, 9U, 2U, 10U, false);
    const auto target_marker_action_3 = target_marker_style_for_action(
        "target_marker_action_3", "eye5r_2_k07_item04", 7U,
        ScriptActorActionKind::item, 4U, 5U, 0U, false);
    const auto target_marker_action_6 = target_marker_style_for_action(
        "target_marker_action_6", "rat_shaman_k0b_spell06", 11U,
        ScriptActorActionKind::spell, 6U, 6U, 1U, false);
    const auto target_marker_action_9 = target_marker_style_for_action(
        "target_marker_action_9", "hell_hound_k0c_none00", 12U,
        ScriptActorActionKind::none, 0U, 10U, 10U, false);
    const auto target_marker_stun_0 = target_marker_style_for_action(
        "target_marker_stun_0", "hell_hound_k0c_none00", 12U,
        ScriptActorActionKind::none, 0U, 10U, 2U, true);

    const auto static_default_marker_style =
        [&scripts, &actor_context](const std::string_view actor_id,
                                   const std::string_view profile_id,
                                   const std::uint16_t entity_kind,
                                   const ScriptActorActionKind action_kind,
                                   const std::uint8_t action_code,
                                   const std::uint8_t slot,
                                   const std::uint8_t physical_meter)
            -> std::optional<ScriptActorBehaviorDecision> {
        auto context = actor_context(profile_id, actor_id, entity_kind,
                                     action_kind, action_code, 0U, true);
        const auto active = static_cast<std::uint8_t>(
            srx::ActorStatus::ACTIVE);
        context.source_record_slot = slot;
        set_actor_facts_from_fixture_record(context, active);
        context.physical_condition = physical_meter;
        ScriptCombatantFacts facts{};
        facts.record_type = slot;
        facts.source_flags = active;
        facts.physical_meter = physical_meter;
        facts.mental_meter = 10U;
        context.combatant = facts;
        if (!scripts.actor_heartbeat(context).has_value()) {
            return std::nullopt;
        }
        context.spawn = false;
        context.phase = ScriptActorHeartbeatPhase::render;
        context.target_selection_latched = true;
        return scripts.actor_heartbeat(context);
    };
    // ROM 0x44BC publishes default actors with a live +0x4C meter. ROM
    // 0x5C7E uses that meter for the target marker: >=9 is top tier, <3 red.
    const auto static_guard_marker_healthy = static_default_marker_style(
        "target_marker_default_guard_healthy", "corp_guard_k05_item06", 5U,
        ScriptActorActionKind::item, 6U, 3U, 10U);
    const auto static_pedestrian_marker_low = static_default_marker_style(
        "target_marker_default_pedestrian_low", "pedestrian_k0b_none00",
        11U, ScriptActorActionKind::none, 0U, 4U, 2U);
    if (!expect(static_guard_marker_healthy.has_value() &&
                    static_guard_marker_healthy->target_marker_style == 3U &&
                    static_pedestrian_marker_low.has_value() &&
                    static_pedestrian_marker_low->target_marker_style == 0U,
                "static_default_actor_target_marker_tiers: ROM 0x5C7E meter 10 is top tier and meter below 3 is red")) {
        std::cerr << scripts.failure() << '\n';
        return 19;
    }

    auto target_marker_animation_context = actor_context(
        "marker_animation_k06_none00", "target_marker_animation", 6U,
        ScriptActorActionKind::none, 0U, 0U, true);
    target_marker_animation_context.dynamic_world_encounter_actor = true;
    set_actor_facts_from_fixture_record(target_marker_animation_context,
                                        0x01U);
    const auto target_marker_spawn =
        scripts.actor_heartbeat(target_marker_animation_context);
    target_marker_animation_context.spawn = false;
    target_marker_animation_context.phase =
        ScriptActorHeartbeatPhase::render;
    target_marker_animation_context.target_selection_latched = true;
    const auto target_marker_first =
        scripts.actor_heartbeat(target_marker_animation_context);
    std::optional<ScriptActorBehaviorDecision> target_marker_last_animated;
    bool target_marker_sequence_matches = true;
    // [C] ROM 0x1DD26 seeds +0xA6 with 0x8009; 0x5D12..0x5D28 renders
    // radii 64, 56, ... 0 before switching to the settled marker.
    for (std::size_t frame = 1U; frame < 9U; ++frame) {
        auto marker_frame =
            scripts.actor_heartbeat(target_marker_animation_context);
        const auto expected_radius = static_cast<std::uint8_t>(
            (8U - frame) * 8U);
        target_marker_sequence_matches =
            target_marker_sequence_matches && marker_frame.has_value() &&
            marker_frame->target_marker_animating &&
            marker_frame->target_marker_radius == expected_radius;
        target_marker_last_animated = std::move(marker_frame);
    }
    const auto target_marker_static =
        scripts.actor_heartbeat(target_marker_animation_context);
    target_marker_animation_context.target_selection_latched = false;
    const auto target_marker_cleared =
        scripts.actor_heartbeat(target_marker_animation_context);

    const auto target_candidate = [](
                                       const std::string& actor_id,
                                       const bool active,
                                       const bool projected_y_nonzero) {
        ScriptActorTargetCandidate candidate{};
        candidate.id = actor_id;
        candidate.service_flags = active ? 0x01U : 0U;
        candidate.projected_y_nonzero = projected_y_nonzero;
        return candidate;
    };
    auto target_selection_context = actor_context(
        "field_runner_k03_none00", "field_target_selection", 3U,
        ScriptActorActionKind::none, 0U, 0U, true);
    target_selection_context.target_selection_requested = true;
    target_selection_context.world_target_selection_candidates.push_back(
        target_candidate("reserved_actor", true, true));
    target_selection_context.world_target_selection_candidates.front()
        .service_flags |= 0x10U;
    target_selection_context.world_target_selection_candidates.push_back(
        target_candidate("next_actor", true, true));
    const auto target_selection_next =
        scripts.actor_heartbeat(target_selection_context);
    target_selection_context.spawn = false;
    target_selection_context.world_target_selection_candidates.clear();
    target_selection_context.world_target_selection_candidates.push_back(
        target_candidate("first_actor", true, false));
    target_selection_context.world_target_selection_candidates.push_back(
        target_candidate("wrapped_actor", true, true));
    const auto target_selection_skips_ineligible =
        scripts.actor_heartbeat(target_selection_context);

    auto special_target_selection_context = actor_context(
        "field_runner_k03_none00", "field_special_target_selection", 3U,
        ScriptActorActionKind::none, 0U, 0U, true);
    special_target_selection_context.target_selection_requested = true;
    special_target_selection_context.target_selection_policy =
        ScriptTargetSelectionPolicy::marker;
    special_target_selection_context.world_target_selection_candidates.push_back(
        target_candidate("special_actor", true, false));
    const auto target_selection_special =
        scripts.actor_heartbeat(special_target_selection_context);
    auto hound_effect_context = actor_context(
        "hell_hound_k0c_none00", "hell_hound_effect_cadence", 12U,
        ScriptActorActionKind::none, 0U, 0U, true);
    hound_effect_context.dynamic_world_encounter_actor = true;
    set_actor_facts_from_fixture_record(hound_effect_context, 0x01U);
    hound_effect_context.movement_allowed = true;
    hound_effect_context.action_timing = {8U, 2U, 0U};
    hound_effect_context.ai_target_candidates.push_back(
        ScriptActorTargetCandidate{
            "party.runner.0", 0x1000U, 0x1000U, 0x2000U, 0x0100U,
            0x01U, 0U, 0U, 0U, true, false});
    hound_effect_context.ai_random_bound =
        [](const std::uint16_t bound) -> std::optional<std::uint16_t> {
        return bound == 0U
            ? std::nullopt
            : std::optional<std::uint16_t>{0U};
    };
    const auto hound_effect_spawn =
        scripts.actor_heartbeat(hound_effect_context);
    hound_effect_context.spawn = false;
    // ROM 0x13904 decrements +0xB6 and enters the due behavior on that same
    // actor-service pass. With this fixture's zero delay, the first service
    // reaches the Hell Hound's 0x14D04 close-target path [C].
    const auto hound_effect_start =
        scripts.actor_heartbeat(hound_effect_context);

    std::array<std::uint8_t, 4> hound_effect_visible_counts{};
    bool hound_effect_released = false;
    hound_effect_context.world_effect_slot_occupancy[0] = true;
    hound_effect_context.phase = ScriptActorHeartbeatPhase::render;
    for (std::uint8_t frame = 0U; frame < 22U; ++frame) {
        const auto decision = scripts.actor_heartbeat(hound_effect_context);
        if (!decision.has_value()) {
            break;
        }
        if (decision->target_motion_effect_visible &&
            decision->target_motion_effect_phase <
                hound_effect_visible_counts.size()) {
            ++hound_effect_visible_counts[
                decision->target_motion_effect_phase];
        }
        hound_effect_released =
            hound_effect_released ||
            decision->target_motion_effect_slot_released;
    }

    hound_effect_context.world_effect_slot_occupancy[0] = false;
    hound_effect_context.phase = ScriptActorHeartbeatPhase::behavior;
    bool hound_effect_repeated_before_cooldown = false;
    for (std::uint8_t service = 0U; service < 90U; ++service) {
        const auto decision = scripts.actor_heartbeat(hound_effect_context);
        hound_effect_repeated_before_cooldown =
            hound_effect_repeated_before_cooldown ||
            (decision.has_value() &&
             decision->target_motion_effect_slot_request.has_value());
    }
    std::optional<ScriptActorBehaviorDecision> hound_effect_after_cooldown;
    for (std::uint8_t service = 0U;
         service < 15U &&
         (!hound_effect_after_cooldown.has_value() ||
          !hound_effect_after_cooldown->target_motion_effect_slot_request.has_value());
         ++service) {
        hound_effect_after_cooldown =
            scripts.actor_heartbeat(hound_effect_context);
    }
    if (!expect(
            hound_effect_spawn.has_value() &&
                hound_effect_start.has_value() &&
                hound_effect_start->target_motion_effect_slot_request == 0U &&
                hound_effect_start->action_delay == 90 &&
                hound_effect_visible_counts[1] == 7U &&
                hound_effect_visible_counts[2] == 7U &&
                hound_effect_visible_counts[3] == 7U &&
                hound_effect_released &&
                !hound_effect_repeated_before_cooldown &&
                hound_effect_after_cooldown.has_value() &&
                hound_effect_after_cooldown->target_motion_effect_slot_request == 0U &&
                hound_effect_after_cooldown->action_delay == 90,
            "Hell Hound close effect did not follow its source slot, phase, and +0xDC cadence")) {
        std::cerr << scripts.failure() << '\n';
        return 28;
    }

    const auto dynamic_motion_trace =
        [&scripts, &actor_context](
            const std::string_view actor_id,
            const std::string_view profile_id,
            const std::uint16_t entity_kind,
            const ScriptActorActionKind action_kind,
            const std::uint8_t action_code,
            const std::uint16_t target_distance,
            const std::uint16_t direct_step_cost,
            const std::uint16_t perpendicular_step_cost,
            const std::int16_t initial_action_delay = 0,
            const std::int16_t ai_animation_frame = 0) {
            std::vector<ScriptActorBehaviorDecision> trace;
            auto context = actor_context(
                profile_id, actor_id, entity_kind, action_kind, action_code,
                0U, true);
            context.dynamic_world_encounter_actor = true;
            set_actor_facts_from_fixture_record(context, 0x25U);
            context.initial_action_delay = initial_action_delay;
            context.ai_animation_frame = ai_animation_frame;
            context.movement_allowed = true;
            context.ai_target_candidates.push_back(
                ScriptActorTargetCandidate{
                    "party.runner.0", 0x1800U, 0x1800U, 0x2000U,
                    target_distance, 0x01U, 0U, 0U, 0U, true, false,
                    direct_step_cost,
                    perpendicular_step_cost, target_distance,
                    static_cast<std::uint16_t>(target_distance * 2U)});
            context.ai_random_bound =
                [](const std::uint16_t bound)
                    -> std::optional<std::uint16_t> {
                return bound == 0U
                    ? std::nullopt
                    : std::optional<std::uint16_t>{0U};
            };
            if (!scripts.actor_heartbeat(context).has_value()) {
                return trace;
            }
            context.spawn = false;
            const auto entry_start = scripts.actor_heartbeat(context);
            if (!entry_start.has_value()) {
                return trace;
            }
            // 0x13904 runs behavior on the same service pass that expires
            // +0xB6. Preserve that first due decision in the route trace;
            // later render passes are independent heartbeats [C].
            trace.push_back(*entry_start);
            context.phase = ScriptActorHeartbeatPhase::render;
            for (std::uint8_t frame = 0U; frame < 12U; ++frame) {
                if (!scripts.actor_heartbeat(context).has_value()) {
                    return trace;
                }
            }
            context.phase = ScriptActorHeartbeatPhase::behavior;
            for (std::uint16_t pass = 0U; pass < 220U; ++pass) {
                const auto decision = scripts.actor_heartbeat(context);
                if (!decision.has_value()) {
                    trace.clear();
                    return trace;
                }
                trace.push_back(*decision);
                if (decision->transition_complete &&
                    decision->movement_heading.has_value() &&
                    decision->ai_target_id.has_value()) {
                    if (decision->target_motion_delay == 0U &&
                        *decision->movement_heading == 0x6000U) {
                        break;
                    }
                }
            }
            return trace;
        };
    const auto item_one_motion = dynamic_motion_trace(
        "motion_item_one", "eye5r_1_k07_item01", 7U,
        ScriptActorActionKind::item, 1U, 0x0700U, 0x0700U, 0x0E00U);
    const auto bear_totem_motion = dynamic_motion_trace(
        "motion_bear_totem", "bear_shaman_k0b_item2b", 11U,
        ScriptActorActionKind::item, 43U, 0x0700U, 0x0700U, 0x0E00U);
    const auto mage_spell_motion = dynamic_motion_trace(
        "motion_mage_spell", "rat_shaman_k0b_spell05", 11U,
        ScriptActorActionKind::spell, 5U, 0x0600U, 0x0600U, 0x0C00U);
    const auto close_motion = dynamic_motion_trace(
        "motion_close_route", "eye5r_1_k07_item01", 7U,
        ScriptActorActionKind::item, 1U, 0x0400U, 0x0400U, 0x01DFU);
    const auto hell_hound_close_motion = dynamic_motion_trace(
        "motion_hound_close", "hell_hound_k0c_none00", 12U,
        ScriptActorActionKind::none, 0U, 0x0200U, 0x0200U, 0x0400U,
        120);
    const auto hell_hound_mid_motion = dynamic_motion_trace(
        "motion_hound_mid", "hell_hound_k0c_none00", 12U,
        ScriptActorActionKind::none, 0U, 0x0300U, 0x0300U, 0x0600U,
        120);
    const auto hell_hound_outer_motion = dynamic_motion_trace(
        "motion_hound_outer", "hell_hound_k0c_none00", 12U,
        ScriptActorActionKind::none, 0U, 0x05FFU, 0x05FFU, 0x0BFEU,
        120);
    const auto hell_hound_far_motion = dynamic_motion_trace(
        "motion_hound_far", "hell_hound_k0c_none00", 12U,
        ScriptActorActionKind::none, 0U, 0x0600U, 0x0600U, 0x0C00U,
        1000);
    const auto gargoyle_close_motion = dynamic_motion_trace(
        "motion_gargoyle_close", "gargoyle_k0d_none00", 13U,
        ScriptActorActionKind::none, 0U, 0x01FFU, 0x01FFU, 0x03FEU,
        120, 1);
    const auto gargoyle_frame_two_motion = dynamic_motion_trace(
        "motion_gargoyle_frame_two", "gargoyle_k0d_none00", 13U,
        ScriptActorActionKind::none, 0U, 0x01FFU, 0x01FFU, 0x03FEU,
        120, 2);
    const auto wendigo_close_motion = dynamic_motion_trace(
        "motion_wendigo_close", "wendigo_k0e_none00", 14U,
        ScriptActorActionKind::none, 0U, 0x01FFU, 0x01FFU, 0x03FEU,
        120, 1);
    const auto generic_close_motion = dynamic_motion_trace(
        "motion_generic_close", "eye5r_1_k07_none00", 7U,
        ScriptActorActionKind::none, 0U, 0x01FFU, 0x01FFU, 0x03FEU,
        120);
    const auto generic_boundary_motion = dynamic_motion_trace(
        "motion_generic_boundary", "eye5r_1_k07_none00", 7U,
        ScriptActorActionKind::none, 0U, 0x0200U, 0x0200U, 0x0400U,
        120);
    const auto find_motion_decision = [](
                                           const auto& trace,
                                           const std::uint8_t delay,
                                           const std::uint16_t heading) {
        for (const auto& decision : trace) {
            if (decision.transition_complete &&
                decision.ai_target_id.has_value() &&
                decision.target_motion_delay == delay &&
                decision.movement_heading == heading) {
                return &decision;
            }
        }
        return static_cast<const ScriptActorBehaviorDecision*>(nullptr);
    };
    const auto* item_one_initial = find_motion_decision(
        item_one_motion, 5U, 0x2000U);
    const auto* item_one_expired = find_motion_decision(
        item_one_motion, 0U, 0x6000U);
    const auto* bear_totem_initial = find_motion_decision(
        bear_totem_motion, 0U, 0x6000U);
    const auto* mage_spell_after_delay = find_motion_decision(
        mage_spell_motion, 0U, 0x6000U);
    const auto mage_spell_unresolved = std::find_if(
        mage_spell_motion.begin(), mage_spell_motion.end(),
        [](const auto& decision) {
            return decision.transition_complete &&
                   decision.ai_target_id.has_value() &&
                   decision.target_motion_delay == 5U &&
                   !decision.movement_heading.has_value();
        });
    const bool close_route_stopped = std::any_of(
        close_motion.begin(), close_motion.end(),
        [](const auto& decision) {
            return decision.transition_complete &&
                   decision.ai_target_id.has_value() &&
                   !decision.movement_heading.has_value();
        });
    const auto find_engaged_decision = [](const auto& trace) {
        return std::find_if(
            trace.begin(), trace.end(), [](const auto& decision) {
                return decision.transition_complete &&
                       decision.ai_target_id.has_value() &&
                       decision.ai_target_engaged;
            });
    };
    const auto* hound_close_engagement = [&]() {
        const auto found = find_engaged_decision(hell_hound_close_motion);
        return found == hell_hound_close_motion.end() ? nullptr : &*found;
    }();
    const auto* hound_mid_engagement = [&]() {
        const auto found = find_engaged_decision(hell_hound_mid_motion);
        return found == hell_hound_mid_motion.end() ? nullptr : &*found;
    }();
    const auto* hound_outer_engagement = [&]() {
        const auto found = find_engaged_decision(hell_hound_outer_motion);
        return found == hell_hound_outer_motion.end() ? nullptr : &*found;
    }();
    const auto* gargoyle_engagement = [&]() {
        const auto found = find_engaged_decision(gargoyle_close_motion);
        return found == gargoyle_close_motion.end() ? nullptr : &*found;
    }();
    const auto* wendigo_engagement = [&]() {
        const auto found = find_engaged_decision(wendigo_close_motion);
        return found == wendigo_close_motion.end() ? nullptr : &*found;
    }();
    const auto* generic_engagement = [&]() {
        const auto found = find_engaged_decision(generic_close_motion);
        return found == generic_close_motion.end() ? nullptr : &*found;
    }();
    auto c0a2_action_context = actor_context(
        "eye5r_1_k07_none00", "c0a2_action", 7U,
        ScriptActorActionKind::none, 0U, 0U, true);
    c0a2_action_context.dynamic_world_encounter_actor = true;
    set_actor_facts_from_fixture_record(c0a2_action_context, 0x25U);
    c0a2_action_context.initial_action_delay = 0;
    c0a2_action_context.action_timing = {4U, 6U, 0U};
    c0a2_action_context.movement_allowed = true;
    c0a2_action_context.ai_target_candidates.push_back(
        ScriptActorTargetCandidate{
            "party.runner.0", 0x1800U, 0x1800U, 0x2000U,
            0x0100U, 0x01U, 0U, 0U, 0U, true, false,
            0x0100U, 0x0200U, 0x0100U, 0x0200U});
    c0a2_action_context.ai_random_bound =
        [](const std::uint16_t bound)
            -> std::optional<std::uint16_t> {
        return bound == 0U
            ? std::nullopt
            : std::optional<std::uint16_t>{0U};
    };
    auto c0a2_alternate_context = c0a2_action_context;
    c0a2_alternate_context.instance_id = "eye5r_1_k07_item02";
    c0a2_alternate_context.target_heading_audio_alternate = true;
    const auto c0a2_action_spawn =
        scripts.actor_heartbeat(c0a2_action_context);
    c0a2_action_context.spawn = false;
    const auto c0a2_entry_start =
        scripts.actor_heartbeat(c0a2_action_context);
    // The zero-delay first service enters 0xB1DC/C0A2 on the same pass that
    // 0x13904 expires +0xB6; this is the action start, before render cadence.
    const auto c0a2_action_start = c0a2_entry_start;
    const auto c0a2_alternate_spawn =
        scripts.actor_heartbeat(c0a2_alternate_context);
    c0a2_alternate_context.spawn = false;
    const auto c0a2_alternate_action_start =
        scripts.actor_heartbeat(c0a2_alternate_context);
    c0a2_action_context.phase = ScriptActorHeartbeatPhase::render;
    std::optional<ScriptActorBehaviorDecision> c0a2_action_frame_zero;
    std::optional<ScriptActorBehaviorDecision> c0a2_action_frame_one;
    std::optional<ScriptActorBehaviorDecision> c0a2_action_complete;
    for (std::uint8_t frame = 0U; frame < 8U; ++frame) {
        c0a2_action_frame_zero =
            scripts.actor_heartbeat(c0a2_action_context);
    }
    for (std::uint8_t frame = 0U; frame < 8U; ++frame) {
        c0a2_action_frame_one =
            scripts.actor_heartbeat(c0a2_action_context);
    }
    for (std::uint8_t frame = 0U; frame < 8U; ++frame) {
        c0a2_action_complete =
            scripts.actor_heartbeat(c0a2_action_context);
    }
    const bool c0a2_action_contract =
        c0a2_action_spawn.has_value() &&
        c0a2_entry_start.has_value() &&
        c0a2_action_start.has_value() &&
        c0a2_action_start->ai_target_engaged &&
        c0a2_action_start->combat_engagement_started &&
        c0a2_action_start->audio_event == 0x004CU &&
        c0a2_action_start->target_heading_audio_event == 0x004DU &&
        c0a2_action_start->action_delay == 45 &&
        c0a2_action_start->animation_frame == 0U &&
        c0a2_alternate_spawn.has_value() &&
        c0a2_alternate_action_start.has_value() &&
        c0a2_alternate_action_start->combat_engagement_started &&
        c0a2_alternate_action_start->audio_event == 0x004CU &&
        c0a2_alternate_action_start->target_heading_audio_event == 0x004EU &&
        c0a2_action_frame_zero.has_value() &&
        c0a2_action_frame_zero->animation_id == "action" &&
        c0a2_action_frame_zero->animation_frame == 1U &&
        c0a2_action_frame_one.has_value() &&
        c0a2_action_frame_one->animation_frame == 1U &&
        c0a2_action_complete.has_value() &&
        c0a2_action_complete->animation_frame == 1U;
    const bool generic_boundary_rejected = std::none_of(
        generic_boundary_motion.begin(), generic_boundary_motion.end(),
        [](const auto& decision) {
            return decision.transition_complete &&
                   decision.ai_target_id.has_value() &&
                   decision.ai_target_engaged;
        });
    const auto gargoyle_frame_two_hold = std::find_if(
        gargoyle_frame_two_motion.begin(), gargoyle_frame_two_motion.end(),
        [](const auto& decision) {
            return decision.transition_complete &&
                   decision.ai_target_id.has_value() &&
                   !decision.ai_target_engaged;
        });
    const bool hound_far_keeps_pursuit = std::any_of(
        hell_hound_far_motion.begin(), hell_hound_far_motion.end(),
        [](const auto& decision) {
            return decision.transition_complete &&
                   decision.ai_target_id.has_value() &&
                   !decision.ai_target_engaged &&
                   decision.movement_heading.has_value();
        });
    bool item_one_heading_slews_between_route_updates = false;
    for (std::size_t index = 0U; index + 1U < item_one_motion.size(); ++index) {
        const auto& first = item_one_motion[index];
        const auto& second = item_one_motion[index + 1U];
        if (first.movement_heading == 0x2000U &&
            first.movement_current_heading == 0x0800U &&
            first.movement_route_distance == 0x0700U &&
            second.movement_heading == 0x2000U &&
            second.movement_current_heading == 0x1000U &&
            second.target_motion_delay == first.target_motion_delay) {
            item_one_heading_slews_between_route_updates = true;
            break;
        }
    }
    constexpr char kHexDigits[] = "0123456789abcdef";
    bool spell_motion_catalog_matches = true;
    const auto& source_spell_catalog = us_magic_spell_catalog();
    for (std::size_t index = 0U; index < source_spell_catalog.size();
         ++index) {
        const auto action_phase = static_cast<std::uint8_t>(index + 1U);
        const auto profile_id =
            std::string("motion_spell_k0b_spell0") +
            kHexDigits[action_phase];
        const auto trace = dynamic_motion_trace(
            std::string("motion_spell_profile_") +
                std::string(1U, kHexDigits[action_phase]),
            profile_id, 11U, ScriptActorActionKind::spell, action_phase,
            0x0700U, 0x0700U, 0x0E00U);
        const auto first_motion = std::find_if(
            trace.begin(), trace.end(), [](const auto& decision) {
                return decision.transition_complete &&
                       decision.ai_target_id.has_value();
            });
        const auto source_profile = static_cast<std::uint8_t>(
            source_spell_catalog[index].attribute_selector);
        const bool valid_first_motion = first_motion != trace.end() &&
            (source_profile == 0U
                 ? first_motion->movement_heading == 0x2000U &&
                       first_motion->target_motion_delay == 5U
             : source_profile == 1U || source_profile == 2U
                 ? first_motion->movement_heading == 0x6000U &&
                       first_motion->target_motion_delay == 0U
             : source_profile == 3U
                 ? first_motion->movement_heading == 0x6000U &&
                       first_motion->target_motion_delay == 5U
                 : !first_motion->movement_heading.has_value() &&
                       first_motion->target_motion_delay == 5U);
        spell_motion_catalog_matches =
            spell_motion_catalog_matches && valid_first_motion;
    }
    if (!expect(
            item_one_initial != nullptr &&
                item_one_initial->movement_heading == 0x2000U &&
                item_one_initial->target_motion_delay == 5U &&
                item_one_expired != nullptr &&
                item_one_expired->movement_heading == 0x6000U &&
                item_one_expired->movement_route_distance == 0x0E00U &&
                item_one_heading_slews_between_route_updates &&
                bear_totem_initial != nullptr &&
                bear_totem_initial->movement_heading == 0x6000U &&
                mage_spell_unresolved != mage_spell_motion.end() &&
                mage_spell_after_delay != nullptr &&
                mage_spell_after_delay->movement_heading == 0x6000U &&
                close_route_stopped && spell_motion_catalog_matches &&
                hound_close_engagement != nullptr &&
                hound_close_engagement->movement_heading == 0x2000U &&
                hound_close_engagement->ai_target_heading == 0x2000U &&
                hound_close_engagement->movement_current_heading != 0x2000U &&
                hound_mid_engagement != nullptr &&
                hound_mid_engagement->movement_current_heading == 0x2000U &&
                hound_outer_engagement != nullptr &&
                hound_outer_engagement->movement_current_heading == 0x2000U &&
                hound_far_keeps_pursuit &&
                gargoyle_engagement != nullptr &&
                gargoyle_engagement->movement_current_heading == 0x2000U &&
                wendigo_engagement != nullptr &&
                wendigo_engagement->movement_current_heading == 0x2000U &&
                generic_engagement != nullptr &&
                generic_engagement->ai_target_heading == 0x2000U &&
                c0a2_action_contract &&
                generic_boundary_rejected &&
                gargoyle_frame_two_hold != gargoyle_frame_two_motion.end(),
            "Lua actor motion failed item/spell routes, six 21-pass route updates, B574 cadence, close target ranges, C0A2 action cadence, kind-C bands, or the kind-D frame-two hold")) {
        std::cerr << "motion checks: item_initial="
                  << (item_one_initial != nullptr)
                  << " item_expired=" << (item_one_expired != nullptr)
                  << " item_slew=" << item_one_heading_slews_between_route_updates
                  << " bear=" << (bear_totem_initial != nullptr)
                  << " mage_unresolved="
                  << (mage_spell_unresolved != mage_spell_motion.end())
                  << " mage_after=" << (mage_spell_after_delay != nullptr)
                  << " close_stop=" << close_route_stopped
                  << " spell_catalog=" << spell_motion_catalog_matches
                  << " hound_bands=" << (hound_close_engagement != nullptr)
                  << ',' << (hound_mid_engagement != nullptr)
                  << ',' << (hound_outer_engagement != nullptr)
                  << " hound_far=" << hound_far_keeps_pursuit
                  << " gargoyle=" << (gargoyle_engagement != nullptr)
                  << " wendigo=" << (wendigo_engagement != nullptr)
                  << " generic=" << (generic_engagement != nullptr)
                  << " c0a2=" << c0a2_action_contract
                  << " generic_boundary=" << generic_boundary_rejected
                  << " gargoyle_frame2="
                  << (gargoyle_frame_two_hold !=
                      gargoyle_frame_two_motion.end())
                  << '\n';
        const auto print_motion_trace = [](const char* label,
                                           const auto& trace) {
            std::cerr << label << " samples=" << trace.size();
            for (const auto& decision : trace) {
                if (decision.transition_complete &&
                    decision.ai_target_id.has_value()) {
                    std::cerr << " {delay="
                              << static_cast<unsigned>(
                                     decision.target_motion_delay)
                              << ",heading=";
                    if (decision.movement_heading.has_value()) {
                        std::cerr << "0x" << std::hex
                                  << *decision.movement_heading << std::dec;
                    } else {
                        std::cerr << "none";
                    }
                    std::cerr << '}';
                }
            }
            std::cerr << '\n';
        };
        print_motion_trace("item_one", item_one_motion);
        print_motion_trace("bear_totem", bear_totem_motion);
        print_motion_trace("mage_spell", mage_spell_motion);
        print_motion_trace("close", close_motion);
        std::cerr << scripts.failure() << '\n';
        return 29;
    }

    struct SpellRefresh {
        std::optional<ScriptActorBehaviorDecision> refresh;
        std::optional<ScriptActorBehaviorDecision> render_hold;
        std::optional<ScriptActorBehaviorDecision> completed_effect;
        std::optional<ScriptActorBehaviorDecision> next_behavior;
        std::uint8_t spell_effect_visible_heartbeats = 0U;
        std::uint8_t spell_effect_heartbeat_count = 0U;
        bool effect_completed_early = false;
        std::array<std::uint8_t, 96> spell_effect_phase_trace{};
        std::array<bool, 96> spell_effect_visible_trace{};
        std::vector<std::string> fanout_actor_ids;
        std::vector<std::uint8_t> fanout_heartbeat_counts;
        std::vector<bool> fanout_released_slot;
    };
    const auto drive_spell_refresh = [&scripts, &actor_context](
                                         const std::string& profile_id,
                                         const std::string& actor_id,
                                         const std::uint16_t entity_kind,
                                         const std::uint8_t action_code,
                                         const std::int16_t initial_delay,
                                         const std::optional<bool> projection,
                                         const ScriptActorActionLineClear& line,
                                         const ScriptCombatantFacts* caster =
                                             nullptr,
                                         const ScriptCombatantFacts* target_facts =
                                             nullptr,
                                         const bool occupy_all_effect_slots =
                                             false,
                                         const std::uint8_t world_scene_state =
                                             0U,
                                         const std::optional<std::uint8_t>
                                             caster_render_flags = std::nullopt,
                                         const std::vector<ScriptActorTargetCandidate>*
                                             additional_scan_candidates =
                                                 nullptr,
                                         const bool active_runner_alias = false)
        -> SpellRefresh {
        SpellRefresh result;
        auto context = actor_context(
            profile_id, actor_id, entity_kind, ScriptActorActionKind::spell,
            action_code, 0U, true);
        context.dynamic_world_encounter_actor = true;
        set_actor_facts_from_fixture_record(context, 0x01U);
        context.world_scene_state = world_scene_state;
        context.initial_action_delay = initial_delay;
        context.movement_scene_id = 2U;
        context.movement_allowed = true;
        context.source_projection_active = projection;
        context.action_line_clear = line;
        context.world_effect_slot_occupancy.fill(occupy_all_effect_slots);
        context.ai_random_bound =
            [](const std::uint16_t bound) -> std::optional<std::uint16_t> {
                return bound == 0U ? std::nullopt
                                   : std::optional<std::uint16_t>{0U};
            };
        context.ai_target_candidates.push_back(ScriptActorTargetCandidate{
            "party.runner.0", 0x1234U, 0x0ABCU, 0x2000U, 0x0C00U, 0x01U, 0U,
            0U, 0U, true, false, 0x0100U, 0x0200U, 0x0C00U, 0x1800U});
        context.ai_target_candidates.back().source_record_slot = 0U;
        if (additional_scan_candidates != nullptr) {
            context.ai_target_candidates.insert(
                context.ai_target_candidates.end(),
                additional_scan_candidates->begin(),
                additional_scan_candidates->end());
        }
        if (caster != nullptr) {
            context.combatant = *caster;
        }
        if (target_facts != nullptr) {
            context.ai_target_candidates.front().combatant = *target_facts;
        }
        const std::string effect_target_actor_id = active_runner_alias
            ? "field_player_runner"
            : "party.runner.0";
        auto effect_target_context = actor_context(
            "field_runner_k03_none00", effect_target_actor_id, 3U,
            ScriptActorActionKind::none, 0U, 0U, true);
        effect_target_context.source_record_slot = 0U;
        if (active_runner_alias) {
            effect_target_context.controlled_party_member_id =
                "party.runner.0";
        }
        effect_target_context.movement_scene_id = 2U;
        effect_target_context.world_scene_state = world_scene_state;
        effect_target_context.ai_target_candidates =
            context.ai_target_candidates;
        if (caster_render_flags.has_value()) {
            ScriptActorTargetCandidate caster_candidate{};
            caster_candidate.id = actor_id;
            caster_candidate.service_flags = *caster_render_flags;
            effect_target_context.ai_target_candidates.push_back(
                std::move(caster_candidate));
        }
        effect_target_context.combatant = target_facts == nullptr
            ? ScriptCombatantFacts{}
            : *target_facts;
        std::size_t combat_dice_index = 0U;
        if (caster != nullptr) {
            context.ai_random_bound = [&combat_dice_index](
                                          const std::uint16_t bound)
                -> std::optional<std::uint16_t> {
                if (bound == 0U) {
                    return std::nullopt;
                }
                if (bound == 6U) {
                    const auto face = (combat_dice_index++ & 1U) == 0U
                        ? 5U
                        : 0U;
                    return static_cast<std::uint16_t>(face);
                }
                return 0U;
            };
        }
        effect_target_context.ai_random_bound = context.ai_random_bound;
        const auto failed = [&scripts, &result]() {
            std::cerr << scripts.failure() << '\n';
            return result;
        };
        if (!scripts.actor_heartbeat(context).has_value()) {
            return failed();
        }
        if (!scripts.actor_heartbeat(effect_target_context).has_value()) {
            return failed();
        }
        context.spawn = false;
        effect_target_context.spawn = false;
        const auto entry_start = scripts.actor_heartbeat(context);
        if (!entry_start.has_value()) {
            return failed();
        }
        // 0x13904 enters behavior on the same service pass that expires
        // +0xB6; 0xA8EA advances +0xDC before the 0x13FFE spell gate. Keep a
        // dispatch from that first due pass instead of sampling a later wait.
        std::optional<ScriptActorBehaviorDecision> first_due_dispatch;
        if (entry_start->source_action_dispatch.has_value()) {
            first_due_dispatch = entry_start;
        }
        context.phase = ScriptActorHeartbeatPhase::render;
        for (std::uint8_t frame = 0U; frame < 12U; ++frame) {
            if (!scripts.actor_heartbeat(context).has_value()) {
                return failed();
            }
        }
        context.phase = ScriptActorHeartbeatPhase::behavior;
        for (std::uint8_t pass = 0U; pass < 120U; ++pass) {
            std::optional<ScriptActorBehaviorDecision> decision;
            if (first_due_dispatch.has_value()) {
                decision = first_due_dispatch;
                first_due_dispatch.reset();
            } else {
                decision = scripts.actor_heartbeat(context);
            }
            if (!decision.has_value()) {
                return failed();
            }
            if (!decision->source_action_dispatch.has_value()) {
                continue;
            }
            result.refresh = decision;
            if (decision->spell_action_resolution.has_value() &&
                decision->spell_action_resolution->next_action_kind.has_value() &&
                decision->spell_action_resolution->next_action_code.has_value() &&
                decision->spell_action_resolution->next_profile_id.has_value()) {
                context.profile_id =
                    *decision->spell_action_resolution->next_profile_id;
                context.action_kind =
                    *decision->spell_action_resolution->next_action_kind;
                context.action_code =
                    *decision->spell_action_resolution->next_action_code;
            }
            if (decision->spell_action_resolution.has_value()) {
                const auto& target_resolution =
                    *decision->spell_action_resolution;
                const auto target_candidate = std::find_if(
                    context.ai_target_candidates.begin(),
                    context.ai_target_candidates.end(),
                    [&target_resolution](const auto& candidate) {
                        return candidate.id == target_resolution.target_id;
                    });
                if (target_candidate != context.ai_target_candidates.end() &&
                    target_candidate->combatant.has_value()) {
                    effect_target_context.instance_id =
                        active_runner_alias &&
                                target_resolution.target_id == "party.runner.0"
                            ? std::string_view{"field_player_runner"}
                            : std::string_view{target_candidate->id};
                    if (active_runner_alias &&
                        target_resolution.target_id == "party.runner.0") {
                        effect_target_context.controlled_party_member_id =
                            target_candidate->id;
                    } else {
                        effect_target_context.controlled_party_member_id.clear();
                    }
                    effect_target_context.source_record_slot =
                        target_resolution.target_record_slot;
                    effect_target_context.combatant =
                        *target_candidate->combatant;
                }
            }
            context.phase = ScriptActorHeartbeatPhase::render;
            result.render_hold = scripts.actor_heartbeat(context);
            if (!result.render_hold.has_value()) {
                return failed();
            }
            effect_target_context.phase =
                ScriptActorHeartbeatPhase::render;
            for (std::uint8_t frame = 0U; frame < 96U; ++frame) {
                const auto effect_heartbeat =
                    scripts.actor_heartbeat(effect_target_context);
                if (!effect_heartbeat.has_value()) {
                    return failed();
                }
                result.spell_effect_phase_trace[frame] =
                    effect_heartbeat->spell_effect_phase;
                result.spell_effect_visible_trace[frame] =
                    effect_heartbeat->spell_effect_visible;
                if (effect_heartbeat->spell_effect_visible) {
                    ++result.spell_effect_visible_heartbeats;
                }
                if (effect_heartbeat->spell_effect_completed) {
                    const auto expected_heartbeats = action_code == 1U
                        ? 12U
                        : action_code == 2U || action_code == 9U
                              ? 31U
                              : action_code == 8U ? 10U
                              : action_code == 5U ? 62U
                              : action_code == 12U ? 81U : 0U;
                    result.effect_completed_early =
                        expected_heartbeats == 0U ||
                        static_cast<std::uint16_t>(frame) + 1U !=
                            expected_heartbeats;
                    result.spell_effect_heartbeat_count =
                        static_cast<std::uint8_t>(frame + 1U);
                    result.completed_effect = effect_heartbeat;
                    break;
                }
            }
            context.phase = ScriptActorHeartbeatPhase::behavior;
            result.next_behavior = scripts.actor_heartbeat(context);
            if (action_code == 5U &&
                result.completed_effect.has_value() &&
                additional_scan_candidates != nullptr) {
                for (const auto& candidate : *additional_scan_candidates) {
                    auto followup = actor_context(
                        "field_runner_k03_none00", candidate.id, 3U,
                        ScriptActorActionKind::none, 0U, 0U, true);
                    followup.dynamic_world_encounter_actor =
                        candidate.world_activity_actor;
                    followup.source_record_slot = candidate.source_record_slot;
                    set_actor_facts_from_fixture_record(
                        followup, candidate.service_flags,
                        candidate.interaction_flags,
                        candidate.behavior_flags,
                        candidate.spawn_state_flags);
                    followup.spawn = true;
                    followup.phase = ScriptActorHeartbeatPhase::render;
                    followup.movement_scene_id = 2U;
                    followup.world_scene_state = world_scene_state;
                    followup.ai_random_bound = context.ai_random_bound;
                    followup.ai_target_candidates =
                        effect_target_context.ai_target_candidates;
                    followup.combatant = candidate.combatant.value_or(
                        ScriptCombatantFacts{});
                    auto heartbeat = scripts.actor_heartbeat(followup);
                    if (!heartbeat.has_value()) {
                        return failed();
                    }
                    followup.spawn = false;
                    if (!heartbeat->spell_effect_visible) {
                        continue;
                    }
                    result.fanout_actor_ids.push_back(candidate.id);
                    std::uint8_t fanout_heartbeats = 1U;
                    for (std::uint8_t frame = 1U; frame < 96U; ++frame) {
                        heartbeat = scripts.actor_heartbeat(followup);
                        if (!heartbeat.has_value()) {
                            return failed();
                        }
                        ++fanout_heartbeats;
                        if (heartbeat->spell_effect_completed) {
                            break;
                        }
                    }
                    if (!heartbeat->spell_effect_completed) {
                        std::cerr << "spell fanout did not complete for "
                                  << candidate.id << '\n';
                        return failed();
                    }
                    result.fanout_heartbeat_counts.push_back(
                        fanout_heartbeats);
                    result.fanout_released_slot.push_back(
                        heartbeat->spell_effect_slot_released.has_value());
                }
            }
            return result;
        }
        std::cerr << "spell refresh missing for " << actor_id << '\n';
        return result;
    };
    const auto spell_cast_ok = [](const SpellRefresh& driven) {
        const auto& cast = driven.refresh;
        const auto& held = driven.render_hold;
        const auto& next = driven.next_behavior;
        return cast.has_value() && held.has_value() && next.has_value() &&
               cast->source_action_dispatch.has_value() &&
               *cast->source_action_dispatch == "spell" &&
               cast->animation_id == "spell" &&
               cast->animation_frame == 0U &&
               cast->direction == 1U &&
               cast->action_delay == 0x6A &&
               !cast->ai_target_engaged &&
               !cast->combat_action_requested &&
               !cast->combat_meter_update.has_value() &&
               !cast->audio_event.has_value() &&
               !cast->target_heading_audio_event.has_value() &&
               !cast->weapon_item_id.has_value() &&
               !cast->movement_step.has_value() &&
               !cast->movement_heading.has_value() &&
               held->animation_id == "spell" &&
               held->animation_frame == 0U &&
               held->direction == 1U &&
               !held->source_action_dispatch.has_value() &&
               !held->spell_effect_visible &&
               held->spell_effect_id.empty() &&
               next->animation_id == "spell" &&
               next->animation_frame == 0U &&
               next->action_delay == 0x69 &&
               !next->source_action_dispatch.has_value() &&
               !next->movement_step.has_value() &&
               !next->ai_target_engaged;
    };
    bool spell_line_called = false;
    std::uint16_t spell_line_x = 0U;
    std::uint16_t spell_line_y = 0U;
    const ScriptActorActionLineClear spell_line_true =
        [&spell_line_called, &spell_line_x, &spell_line_y](
            const std::uint16_t x, const std::uint16_t y) {
            spell_line_called = true;
            spell_line_x = x;
            spell_line_y = y;
            return true;
        };
    const ScriptActorActionLineClear spell_line_false =
        [](const std::uint16_t, const std::uint16_t) { return false; };
    const auto lonemage_cast = drive_spell_refresh(
        "lonemage_k0a_spell01", "spell_lonemage", 10U, 1U, 0, true,
        spell_line_true);
    spell_line_called = false;
    const auto gator_cast = drive_spell_refresh(
        "gator_shaman_k09_spell02", "spell_gator", 9U, 2U, 0, true,
        spell_line_true);
    spell_line_called = false;
    const auto rat_cast = drive_spell_refresh(
        "rat_shaman_k0b_spell05", "spell_rat", 11U, 5U, 0, true,
        spell_line_true);
    spell_line_called = false;
    const auto elven_cast = drive_spell_refresh(
        "elven_mage_k06_spell09", "spell_elven", 6U, 9U, 0, true,
        spell_line_true);
    const bool elven_line_hit_target =
        spell_line_called && spell_line_x == 0x1234U &&
        spell_line_y == 0x0ABCU;
    ScriptCombatantFacts spell_caster{};
    spell_caster.record_type = 7U;
    spell_caster.source_flags = 0x01U;
    spell_caster.physical_meter = 10U;
    // Keep the caster out of the ROM's zero-stun down transition while the
    // spell tests exercise 0x1033E and its source-derived combat results.
    spell_caster.mental_meter = 2U;
    spell_caster.source_posture = 4U;
    spell_caster.attributes.willpower = 8U;
    spell_caster.skills.sorcery = 8U;
    spell_caster.traits = script_combat_traits_from_source_values(4, 0U);
    spell_caster.equipped_action_code = 1U;
    spell_caster.spell_trial_cap = 20U;
    spell_caster.item_codes[0] = 6U;
    ScriptCombatantFacts spell_target{};
    spell_target.record_type = 0U;
    spell_target.source_flags = 0x01U;
    spell_target.interaction_flags = 0x80U;
    spell_target.attributes.body = 8U;
    spell_target.physical_meter = 10U;
    spell_target.mental_meter = 10U;
    const auto resolved_spell_cast = drive_spell_refresh(
        "lonemage_k0a_spell01", "spell_action_resolved", 10U, 1U, 0,
        true, spell_line_true, &spell_caster, &spell_target);
    const auto flame_bolt_cast = drive_spell_refresh(
        "gator_shaman_k09_spell02", "spell_bolt_resolved", 9U, 2U, 0,
        true, spell_line_true, &spell_caster, &spell_target);
    const auto sleep_cast = drive_spell_refresh(
        "rat_shaman_k0b_spell05", "spell_sleep_resolved", 11U, 5U, 0,
        true, spell_line_true, &spell_caster, &spell_target);
    const auto mana_zap_cast = drive_spell_refresh(
        "lonemage_k0a_spell08", "spell_mana_zap_resolved", 10U, 8U, 0,
        true, spell_line_true, &spell_caster, &spell_target);
    const auto mana_blast_cast = drive_spell_refresh(
        "elven_mage_k06_spell09", "spell_mana_blast_resolved", 6U, 9U, 0,
        true, spell_line_true, &spell_caster, &spell_target);
    ScriptCombatantFacts heal_lane_zero = spell_target;
    heal_lane_zero.physical_meter = 4U;
    ScriptCombatantFacts heal_lane_one = spell_target;
    heal_lane_one.physical_meter = 3U;
    heal_lane_one.mental_meter = 0U;
    ScriptCombatantFacts heal_lane_two = spell_target;
    heal_lane_two.physical_meter = 1U;
    std::vector<ScriptActorTargetCandidate> heal_lane_candidates;
    for (const auto [slot, id, combatant] : {
             std::tuple<std::uint8_t, const char*, ScriptCombatantFacts>{
                 1U, "party.runner.1", heal_lane_one},
             std::tuple<std::uint8_t, const char*, ScriptCombatantFacts>{
                 2U, "party.runner.2", heal_lane_two}}) {
        ScriptActorTargetCandidate candidate{};
        candidate.id = id;
        candidate.service_flags = 0x01U;
        candidate.projected_y_nonzero = true;
        candidate.world_activity_actor = false;
        candidate.source_record_slot = slot;
        candidate.party_member_role = slot == 1U
            ? ScriptPartyMemberRole::companion_one
            : ScriptPartyMemberRole::companion_two;
        candidate.combatant = combatant;
        heal_lane_candidates.push_back(std::move(candidate));
    }
    const auto heal_wounds_cast = drive_spell_refresh(
        "generic_k0a_spell0c", "spell_heal_wounds", 10U, 12U, 0,
        true, spell_line_true, &spell_caster, &heal_lane_zero, false, 0U,
        std::nullopt, &heal_lane_candidates);
    auto heal_candidates_with_absent_slot = heal_lane_candidates;
    heal_candidates_with_absent_slot.front().service_flags = 0U;
    const auto heal_skips_absent_lane = drive_spell_refresh(
        "generic_k0a_spell0c", "spell_heal_skips_absent_lane", 10U, 12U,
        0, true, spell_line_true, &spell_caster, &heal_lane_zero, false, 0U,
        std::nullopt, &heal_candidates_with_absent_slot);
    auto no_wounded_lanes = heal_lane_candidates;
    for (auto& candidate : no_wounded_lanes) {
        if (candidate.combatant.has_value()) {
            candidate.combatant->physical_meter = 4U;
        }
    }
    const auto heal_without_wounded_lane = drive_spell_refresh(
        "generic_k0a_spell0c", "spell_heal_no_wounded_lane", 10U, 12U,
        0, true, spell_line_true, &spell_caster, &heal_lane_zero, false, 0U,
        std::nullopt, &no_wounded_lanes);
    auto code2_spell_caster = spell_caster;
    code2_spell_caster.equipped_action_code = 2U;
    // ROM 0x5152 tests target +0x10 bit 3 at 0x519A. The clear-bit branch
    // directly clears +0x4C; the set-bit branch uses the shared roll at
    // 0x55B78. Caster flags do not select this branch.
    const auto code2_direct_clear = drive_spell_refresh(
        "gator_shaman_k09_spell02", "spell_code2_scene_skip", 9U, 2U, 0,
        true, spell_line_true, &code2_spell_caster, &spell_target, false, 3U,
        0x01U);
    auto code2_target_callback = spell_target;
    code2_target_callback.source_flags |= 0x08U;
    const auto code2_scene_state_callback = drive_spell_refresh(
        "gator_shaman_k09_spell02", "spell_code2_scene_callback", 9U, 2U,
        0, true, spell_line_true, &code2_spell_caster,
        &code2_target_callback, false,
        3U, 0x09U);
    std::vector<ScriptActorTargetCandidate> sleep_scan_candidates;
    const auto add_sleep_candidate = [&sleep_scan_candidates](
                                         const std::string& id,
                                         const std::uint8_t flags,
                                         const std::uint16_t route_cost) {
        ScriptActorTargetCandidate candidate{};
        candidate.id = id;
        candidate.service_flags = flags;
        candidate.direct_route_step_cost = route_cost;
        candidate.world_activity_actor = id == "sleep_near_world_actor";
        candidate.source_record_slot = candidate.world_activity_actor
            ? std::optional<std::uint8_t>{3U}
            : std::optional<std::uint8_t>{static_cast<std::uint8_t>(
                  sleep_scan_candidates.size() % 3U)};
        ScriptCombatantFacts combatant{};
        combatant.record_type = candidate.world_activity_actor ? 7U : 0U;
        combatant.source_flags = flags;
        combatant.physical_meter = 3U;
        combatant.mental_meter = 6U;
        candidate.combatant = combatant;
        sleep_scan_candidates.push_back(std::move(candidate));
    };
    add_sleep_candidate("sleep_near", 0x01U, 0x04FFU);
    add_sleep_candidate("sleep_at_range_limit", 0x01U, 0x0500U);
    add_sleep_candidate("sleep_inactive", 0x00U, 0x0100U);
    add_sleep_candidate("sleep_effect_locked", 0x41U, 0x0100U);
    add_sleep_candidate("sleep_near_world_actor", 0x01U, 0x0400U);
    auto sleep_spell_caster = spell_caster;
    sleep_spell_caster.equipped_action_code = 5U;
    const auto sleep_fanout_cast = drive_spell_refresh(
        "rat_shaman_k0b_spell05", "spell_sleep_fanout", 11U, 5U, 0,
        true, spell_line_true, &sleep_spell_caster, &spell_target, false, 0U,
        std::nullopt, &sleep_scan_candidates, true);
    const auto spell_effect_profile_matches = [](
        const SpellRefresh& driven, const std::uint8_t action_code,
        const std::uint8_t heartbeat_count, const std::uint8_t phase_count,
        const std::uint8_t visible_count) {
        const auto expected_audio_event = action_code == 1U
            ? std::optional<std::uint16_t>{0x0032U}
            : action_code == 2U
                  ? std::optional<std::uint16_t>{0x0034U}
            : action_code == 5U
                  ? std::optional<std::uint16_t>{0x0037U}
            : action_code == 8U
                  ? std::optional<std::uint16_t>{0x0033U}
            : action_code == 9U
                  ? std::optional<std::uint16_t>{0x0035U}
            : action_code == 12U
                  ? std::optional<std::uint16_t>{0x003aU}
                  : std::nullopt;
        const auto* expected_spell = action_code == 0U
            ? nullptr
            : shadowrun::ghidra_conversion::find_us_magic_spell(
                  static_cast<std::uint8_t>(action_code - 1U));
        return expected_spell != nullptr && driven.refresh.has_value() &&
               expected_audio_event.has_value() &&
               driven.refresh->audio_event == expected_audio_event &&
               driven.refresh->spell_action_resolution.has_value() &&
               driven.refresh->spell_action_resolution->effect_started &&
               driven.spell_effect_heartbeat_count == heartbeat_count &&
               driven.spell_effect_visible_heartbeats == visible_count &&
               !driven.effect_completed_early &&
               driven.completed_effect.has_value() &&
               driven.completed_effect->spell_effect_id ==
                   expected_spell->id &&
               driven.completed_effect->spell_effect_phase == phase_count &&
               driven.completed_effect->spell_effect_slot_released.has_value();
    };
    const auto spell_action_result = resolved_spell_cast.refresh.has_value()
        ? resolved_spell_cast.refresh->spell_action_resolution
        : std::nullopt;
    const bool spell_action_roll_resolved =
        resolved_spell_cast.refresh.has_value() &&
        spell_action_result.has_value() &&
        spell_action_result->spell_id == "flame_dart" &&
        spell_action_result->target_id == "party.runner.0" &&
        spell_action_result->target_record_slot == 0U &&
        spell_action_result->target_record_type == 0U &&
        spell_action_result->roll_attempted &&
        spell_action_result->initial_trial_count.has_value() &&
        *spell_action_result->initial_trial_count == 8U &&
        spell_action_result->difficulty.has_value() &&
        *spell_action_result->difficulty == 6U &&
        spell_action_result->successes == 8U &&
        spell_action_result->effect_requested &&
        resolved_spell_cast.refresh->audio_event == 0x0032U &&
        !spell_action_result->inventory_changed &&
        spell_action_result->item_codes[0] == 6U;
    const auto spell_effect_result =
        resolved_spell_cast.completed_effect.has_value()
            ? resolved_spell_cast.completed_effect->spell_effect_resolution
            : std::nullopt;
    const auto spell_target_update =
        resolved_spell_cast.completed_effect.has_value()
            ? resolved_spell_cast.completed_effect->combat_meter_update
            : std::nullopt;
    auto unrelated_hurt_event_context = actor_context(
        "field_runner_k03_none00", "unrelated_hurt_event_consumer", 3U,
        ScriptActorActionKind::none, 0U, 0U, true);
    unrelated_hurt_event_context.controlled_party_member_id =
        "party.runner.1";
    set_actor_facts_from_fixture_record(unrelated_hurt_event_context, 0x01U);
    unrelated_hurt_event_context.combatant = spell_target;
    const auto unrelated_hurt_event_spawn =
        scripts.actor_heartbeat(unrelated_hurt_event_context);
    unrelated_hurt_event_context.spawn = false;
    const auto unrelated_hurt_event =
        scripts.actor_heartbeat(unrelated_hurt_event_context);
    const bool unrelated_hurt_event_stays_unmatched =
        unrelated_hurt_event_spawn.has_value() &&
        unrelated_hurt_event.has_value() &&
        unrelated_hurt_event->animation_id != "runner_hurt";
    auto player_hurt_event_context = actor_context(
        "field_runner_k03_none00", "player_hurt_event_consumer", 3U,
        ScriptActorActionKind::none, 0U, 0U, true);
    player_hurt_event_context.controlled_party_member_id =
        "party.runner.0";
    player_hurt_event_context.is_controlled_party_actor = true;
    set_actor_facts_from_fixture_record(player_hurt_event_context, 0x01U);
    player_hurt_event_context.combatant = spell_target;
    player_hurt_event_context.physical_condition = 10;
    const auto player_hurt_event_spawn =
        scripts.actor_heartbeat(player_hurt_event_context);
    player_hurt_event_context.spawn = false;
    const auto player_hurt_event_consumed =
        scripts.actor_heartbeat(player_hurt_event_context);
    const bool player_hurt_event_uses_actor_identity =
        unrelated_hurt_event_stays_unmatched &&
        player_hurt_event_spawn.has_value() &&
        player_hurt_event_consumed.has_value() &&
        player_hurt_event_consumed->animation_id == "runner_hurt" &&
        player_hurt_event_consumed->animation_frame == 0U;
    const std::array<std::uint8_t, 12> expected_spell_phase_trace{
        0U, 0U, 0U, 0U, 0U, 1U, 1U, 2U, 2U, 3U, 3U, 4U};
    const std::array<bool, 12> expected_spell_visibility_trace{
        true, true, true, true, true, true, true, true, true, true, true,
        false};
    const bool delayed_spell_impact_applied =
        spell_action_result.has_value() &&
        spell_action_result->effect_started &&
        spell_action_result->spell_effect_slot ==
            std::optional<std::uint8_t>{0U} &&
        resolved_spell_cast.spell_effect_visible_heartbeats == 11U &&
        !resolved_spell_cast.effect_completed_early &&
        std::equal(expected_spell_phase_trace.begin(),
                   expected_spell_phase_trace.end(),
                   resolved_spell_cast.spell_effect_phase_trace.begin()) &&
        std::equal(expected_spell_visibility_trace.begin(),
                   expected_spell_visibility_trace.end(),
                   resolved_spell_cast.spell_effect_visible_trace.begin()) &&
        resolved_spell_cast.completed_effect.has_value() &&
        resolved_spell_cast.completed_effect->spell_effect_id == "flame_dart" &&
        resolved_spell_cast.completed_effect->spell_effect_slot_released ==
            std::optional<std::uint8_t>{0U} &&
        resolved_spell_cast.completed_effect->spell_effect_phase == 4U &&
        spell_effect_result.has_value() &&
        spell_effect_result->spell_id == "flame_dart" &&
        spell_effect_result->target_id == "party.runner.0" &&
        spell_effect_result->target_trial_count == 8U &&
        spell_effect_result->difficulty == 2U &&
        spell_effect_result->target_roll_successes == 8U &&
        spell_effect_result->outcome == "effect_applied" &&
        spell_effect_result->physical && spell_effect_result->changed &&
        spell_effect_result->effect_value == 3 &&
        spell_effect_result->physical_meter == 7U &&
        spell_effect_result->mental_meter == spell_target.mental_meter &&
        spell_target_update.has_value() && spell_target_update->changed &&
        spell_target_update->physical &&
        spell_target_update->target_id == "party.runner.0" &&
        spell_target_update->physical_meter == spell_effect_result->physical_meter &&
        spell_target_update->mental_meter == spell_effect_result->mental_meter;
    const auto heal_action_result =
        heal_wounds_cast.refresh.has_value()
            ? heal_wounds_cast.refresh->spell_action_resolution
            : std::nullopt;
    const auto heal_effect_result =
        heal_wounds_cast.completed_effect.has_value()
            ? heal_wounds_cast.completed_effect->spell_effect_resolution
            : std::nullopt;
    const bool heal_wounds_source_lane_matches =
        heal_wounds_cast.refresh.has_value() &&
        heal_action_result.has_value() &&
        heal_action_result->spell_id == "heal_wounds" &&
        heal_action_result->target_id == "party.runner.1" &&
        heal_action_result->target_record_slot == 1U &&
        heal_effect_result.has_value() &&
        heal_effect_result->spell_id == "heal_wounds" &&
        heal_effect_result->target_id == "party.runner.1" &&
        heal_effect_result->target_record_slot == 1U &&
        heal_effect_result->outcome == "effect_applied" &&
        heal_effect_result->physical_meter > heal_lane_one.physical_meter &&
        heal_effect_result->mental_meter == heal_lane_one.mental_meter + 1U &&
        heal_effect_result->source_record_flags == 0x01U &&
        heal_wounds_cast.completed_effect->spell_effect_slot_released ==
            std::optional<std::uint8_t>{0U};
    const bool heal_lane_presence_and_empty_gate_match =
        heal_skips_absent_lane.refresh.has_value() &&
        heal_skips_absent_lane.refresh->spell_action_resolution.has_value() &&
        heal_skips_absent_lane.refresh->spell_action_resolution->target_id ==
            "party.runner.2" &&
        heal_skips_absent_lane.refresh->spell_action_resolution->target_record_slot ==
            2U &&
        heal_without_wounded_lane.refresh.has_value() &&
        heal_without_wounded_lane.refresh->source_action_dispatch ==
            std::optional<std::string>{"suppressed"} &&
        !heal_without_wounded_lane.refresh->spell_action_resolution.has_value() &&
        !heal_without_wounded_lane.refresh->audio_event.has_value() &&
        !heal_without_wounded_lane.completed_effect.has_value();
    const bool code2_scene_callback_gate_matches =
        code2_direct_clear.completed_effect.has_value() &&
        code2_direct_clear.completed_effect->spell_effect_completed &&
        code2_direct_clear.completed_effect->spell_effect_slot_released ==
            std::optional<std::uint8_t>{0U} &&
        code2_direct_clear.completed_effect->spell_effect_resolution &&
        code2_direct_clear.completed_effect->spell_effect_resolution->
                outcome == "effect_applied" &&
        code2_direct_clear.completed_effect->spell_effect_resolution->
                physical_meter == 0U &&
        code2_direct_clear.completed_effect->spell_effect_resolution->
                mental_meter == spell_target.mental_meter &&
        code2_direct_clear.completed_effect->spell_effect_resolution->
                target_trial_count == 0U &&
        code2_direct_clear.completed_effect->combat_meter_update &&
        code2_scene_state_callback.completed_effect.has_value() &&
        code2_scene_state_callback.completed_effect->spell_effect_completed &&
        code2_scene_state_callback.completed_effect->spell_effect_resolution &&
        code2_scene_state_callback.completed_effect->spell_effect_resolution->
                spell_id == "flame_bolt" &&
        code2_scene_state_callback.completed_effect->spell_effect_resolution->
                target_trial_count == 8U;
    const bool sleep_scan_fanout_matches =
        sleep_fanout_cast.completed_effect.has_value() &&
        sleep_fanout_cast.completed_effect->spell_effect_completed &&
        sleep_fanout_cast.fanout_actor_ids ==
            std::vector<std::string>{"sleep_near", "sleep_near_world_actor"} &&
        sleep_fanout_cast.fanout_heartbeat_counts ==
            std::vector<std::uint8_t>{62U, 62U} &&
        sleep_fanout_cast.fanout_released_slot ==
            std::vector<bool>{false, false};
    const auto full_effect_pool_cast = drive_spell_refresh(
        "lonemage_k0a_spell01", "spell_effect_pool_full", 10U, 1U, 0,
        true, spell_line_true, &spell_caster, &spell_target, true);
    const auto full_effect_pool_result =
        full_effect_pool_cast.refresh.has_value()
            ? full_effect_pool_cast.refresh->spell_action_resolution
            : std::nullopt;
    const bool full_spell_effect_pool_blocks_spawn =
        full_effect_pool_result.has_value() &&
        full_effect_pool_result->roll_attempted &&
        full_effect_pool_result->successes == 8U &&
        full_effect_pool_result->effect_requested &&
        !full_effect_pool_result->effect_started &&
        !full_effect_pool_result->spell_effect_slot.has_value() &&
        !full_effect_pool_cast.refresh->audio_event.has_value() &&
        !full_effect_pool_cast.completed_effect.has_value() &&
        full_effect_pool_cast.spell_effect_visible_heartbeats == 0U;
    auto gated_spell_caster = spell_caster;
    gated_spell_caster.mental_meter = 1U;
    const auto gated_spell_cast = drive_spell_refresh(
        "lonemage_k0a_spell01", "spell_action_gated", 10U, 1U, 0,
        true, spell_line_true, &gated_spell_caster, &spell_target);
    const auto gated_spell_result = gated_spell_cast.refresh.has_value()
        ? gated_spell_cast.refresh->spell_action_resolution
        : std::nullopt;
    const bool source_spell_gate_switches_action =
        gated_spell_result.has_value() &&
        gated_spell_result->outcome == "target_state_gate" &&
        !gated_spell_result->roll_attempted &&
        gated_spell_result->next_action_kind == ScriptActorActionKind::item &&
        gated_spell_result->next_action_code == 6U &&
        gated_spell_result->next_profile_id ==
            std::optional<std::string>{"lonemage_k0a_item06"} &&
        gated_spell_cast.render_hold.has_value() &&
        gated_spell_cast.next_behavior.has_value();
    if (!spell_action_roll_resolved || !source_spell_gate_switches_action) {
        const auto dump_spell_resolution = [](const char* name,
                                              const SpellRefresh& driven) {
            std::cerr << name;
            if (!driven.refresh.has_value()) {
                std::cerr << " missing refresh\n";
                return;
            }
            std::cerr << " dispatch="
                      << driven.refresh->source_action_dispatch.value_or("nil")
                      << " animation=" << driven.refresh->animation_id
                      << " render=" << driven.render_hold.has_value()
                      << " next=" << driven.next_behavior.has_value();
            if (driven.refresh->spell_action_resolution.has_value()) {
                const auto& value =
                    *driven.refresh->spell_action_resolution;
                std::cerr << " outcome=" << value.outcome
                          << " spell_id=" << value.spell_id
                          << " rolls=" << value.roll_attempted
                          << " trials="
                          << (value.initial_trial_count.has_value()
                                  ? std::to_string(*value.initial_trial_count)
                                  : "nil")
                          << " difficulty="
                          << (value.difficulty.has_value()
                                  ? std::to_string(*value.difficulty)
                                  : "nil")
                          << " successes="
                          << static_cast<unsigned>(value.successes)
                          << " effect=" << value.effect_requested
                          << " target=" << value.target_id
                          << " slot="
                          << static_cast<unsigned>(value.target_record_slot)
                          << " type=" << value.target_record_type;
                if (value.next_action_kind.has_value()) {
                    std::cerr << " next_kind="
                              << static_cast<unsigned>(
                                     *value.next_action_kind)
                              << " next_code="
                              << static_cast<unsigned>(
                                     value.next_action_code.value_or(0U))
                              << " next_profile="
                              << value.next_profile_id.value_or("nil");
                }
                std::cerr << " inventory=" << value.inventory_changed
                          << " slot1="
                          << static_cast<unsigned>(value.item_codes[0]);
            } else {
                std::cerr << " missing typed resolution";
            }
            std::cerr << " audio="
                      << (driven.refresh->audio_event.has_value()
                              ? std::to_string(*driven.refresh->audio_event)
                              : "nil") << '\n';
            if (!driven.render_hold.has_value() ||
                !driven.next_behavior.has_value()) {
                std::cerr << name << " did not resume its subsequent heartbeat\n";
            }
        };
        dump_spell_resolution("resolved spell", resolved_spell_cast);
        dump_spell_resolution("gated spell", gated_spell_cast);
    }
    bool waiting_line_called = false;
    const auto waiting_cast = drive_spell_refresh(
        "lonemage_k0a_spell01", "spell_waiting", 10U, 1U, 400, true,
        [&waiting_line_called](const std::uint16_t, const std::uint16_t) {
            waiting_line_called = true;
            return true;
        });
    bool suppressed_line_called = false;
    const auto invisibility = drive_spell_refresh(
        "rat_shaman_k0b_spell04", "spell_invisibility", 11U, 4U, 0, true,
        [&suppressed_line_called](const std::uint16_t, const std::uint16_t) {
            suppressed_line_called = true;
            return true;
        });
    const auto rockskin = drive_spell_refresh(
        "rat_shaman_k0b_spell0b", "spell_rockskin", 11U, 11U, 0, true,
        spell_line_true);
    bool offscreen_line_called = false;
    const auto offscreen = drive_spell_refresh(
        "lonemage_k0a_spell01", "spell_offscreen", 10U, 1U, 0, false,
        [&offscreen_line_called](const std::uint16_t, const std::uint16_t) {
            offscreen_line_called = true;
            return true;
        });
    const auto unmeasured = drive_spell_refresh(
        "lonemage_k0a_spell01", "spell_unmeasured", 10U, 1U, 0, std::nullopt,
        spell_line_true);
    const auto blocked_missing = drive_spell_refresh(
        "gator_shaman_k09_spell02", "spell_blocked_missing", 9U, 2U, 0, true,
        {});
    const auto blocked_terrain = drive_spell_refresh(
        "elven_mage_k06_spell09", "spell_blocked_terrain", 6U, 9U, 0, true,
        spell_line_false);
    const auto spell_gate_contract =
        spell_cast_ok(lonemage_cast) &&
        spell_cast_ok(gator_cast) &&
        spell_cast_ok(rat_cast) &&
        spell_cast_ok(elven_cast) && elven_line_hit_target &&
        spell_action_roll_resolved && delayed_spell_impact_applied &&
        player_hurt_event_uses_actor_identity &&
        spell_effect_profile_matches(resolved_spell_cast, 1U, 12U, 4U,
                                     11U) &&
        spell_effect_profile_matches(flame_bolt_cast, 2U, 31U, 6U, 30U) &&
        spell_effect_profile_matches(sleep_cast, 5U, 62U, 9U, 61U) &&
        spell_effect_profile_matches(mana_zap_cast, 8U, 10U, 3U, 9U) &&
        spell_effect_profile_matches(mana_blast_cast, 9U, 31U, 6U, 30U) &&
        spell_effect_profile_matches(heal_wounds_cast, 12U, 81U, 16U,
                                     80U) &&
        heal_wounds_source_lane_matches &&
        heal_lane_presence_and_empty_gate_match &&
        code2_scene_callback_gate_matches && sleep_scan_fanout_matches &&
        full_spell_effect_pool_blocks_spawn &&
        source_spell_gate_switches_action &&
        waiting_cast.refresh.has_value() &&
        waiting_cast.refresh->source_action_dispatch.has_value() &&
        *waiting_cast.refresh->source_action_dispatch == "waiting" &&
        waiting_cast.refresh->animation_id != "spell" &&
        waiting_cast.refresh->action_delay >= 0 &&
        !waiting_cast.refresh->combat_meter_update.has_value() &&
        !waiting_line_called &&
        invisibility.refresh.has_value() &&
        invisibility.refresh->source_action_dispatch.has_value() &&
        *invisibility.refresh->source_action_dispatch == "suppressed" &&
        invisibility.refresh->animation_id != "spell" &&
        !invisibility.refresh->ai_target_engaged &&
        !suppressed_line_called &&
        rockskin.refresh.has_value() &&
        rockskin.refresh->source_action_dispatch.has_value() &&
        *rockskin.refresh->source_action_dispatch == "suppressed" &&
        rockskin.refresh->animation_id != "spell" &&
        offscreen.refresh.has_value() &&
        offscreen.refresh->source_action_dispatch.has_value() &&
        *offscreen.refresh->source_action_dispatch == "offscreen" &&
        offscreen.refresh->animation_id != "spell" &&
        !offscreen_line_called &&
        unmeasured.refresh.has_value() &&
        unmeasured.refresh->source_action_dispatch.has_value() &&
        *unmeasured.refresh->source_action_dispatch == "offscreen" &&
        blocked_missing.refresh.has_value() &&
        blocked_missing.refresh->source_action_dispatch.has_value() &&
        *blocked_missing.refresh->source_action_dispatch == "blocked" &&
        blocked_missing.refresh->animation_id != "spell" &&
        blocked_terrain.refresh.has_value() &&
        blocked_terrain.refresh->source_action_dispatch.has_value() &&
        *blocked_terrain.refresh->source_action_dispatch == "blocked" &&
        blocked_terrain.refresh->animation_id != "spell" &&
        !blocked_terrain.refresh->combat_action_requested &&
        !blocked_terrain.refresh->weapon_item_id.has_value();
    if (!expect(spell_gate_contract,
                "Lua spell dispatch or actor-ID hurt routing failed its "
                "source gates, target effect, audio, or actor-specific cue")) {
        std::cerr << "spell gates: action=" << spell_action_roll_resolved
                  << " delayed=" << delayed_spell_impact_applied
                  << " hurt_id=" << player_hurt_event_uses_actor_identity
                  << " pool=" << full_spell_effect_pool_blocks_spawn
                  << " casts=" << spell_cast_ok(lonemage_cast)
                  << spell_cast_ok(gator_cast)
                  << spell_cast_ok(rat_cast)
                  << spell_cast_ok(elven_cast)
                  << " visible=" << static_cast<unsigned>(
                         resolved_spell_cast.spell_effect_visible_heartbeats)
                  << " phase=" << static_cast<unsigned>(
                         resolved_spell_cast.completed_effect.has_value()
                             ? resolved_spell_cast.completed_effect->spell_effect_phase
                             : 0U)
                  << " release=" << (resolved_spell_cast.completed_effect.has_value() &&
                         resolved_spell_cast.completed_effect->spell_effect_slot_released.has_value())
                  << " result=" << spell_effect_result.has_value()
                  << " code2=" << code2_scene_callback_gate_matches
                  << " heal_profile=" << spell_effect_profile_matches(
                         heal_wounds_cast, 12U, 81U, 16U, 80U)
                  << " heal_lane=" << heal_wounds_source_lane_matches
                  << " heal_presence=" << heal_lane_presence_and_empty_gate_match
                  << " heal_dispatch=" << (heal_action_result.has_value()
                         ? heal_wounds_cast.refresh->source_action_dispatch.value_or("nil")
                         : "missing")
                  << " heal_heartbeats=" << static_cast<unsigned>(
                         heal_wounds_cast.spell_effect_heartbeat_count)
                  << " heal_visible=" << static_cast<unsigned>(
                         heal_wounds_cast.spell_effect_visible_heartbeats)
                  << " heal_slot=" << (heal_action_result.has_value() &&
                         heal_action_result->spell_effect_slot.has_value())
                  << " heal_target=" << (heal_action_result.has_value()
                         ? heal_action_result->target_id : "missing")
                  << " heal_outcome=" << (heal_effect_result.has_value()
                         ? heal_effect_result->outcome : "missing")
                  << " mana_zap=" << spell_effect_profile_matches(
                         mana_zap_cast, 8U, 10U, 3U, 9U)
                  << " code2direct=" << (code2_direct_clear.completed_effect.has_value() &&
                         code2_direct_clear.completed_effect->spell_effect_resolution.has_value())
                  << " code2callback=" << (code2_scene_state_callback.completed_effect.has_value() &&
                         code2_scene_state_callback.completed_effect->spell_effect_resolution.has_value())
                  << " sleepfan=" << sleep_scan_fanout_matches
                  << " fanout=" << sleep_fanout_cast.fanout_actor_ids.size()
                  << (spell_effect_result.has_value()
                          ? " outcome=" + spell_effect_result->outcome
                          : std::string{})
                  << '\n';
        const auto dump_effect_result = [](const char* name,
                                           const SpellRefresh& driven) {
            std::cerr << name << " completed="
                      << driven.completed_effect.has_value();
            if (driven.completed_effect.has_value()) {
                const auto& completion = *driven.completed_effect;
                std::cerr << " phase=" << static_cast<unsigned>(
                                 completion.spell_effect_phase)
                          << " released="
                          << completion.spell_effect_slot_released.has_value()
                          << " result="
                          << completion.spell_effect_resolution.has_value();
                if (completion.spell_effect_resolution.has_value()) {
                    const auto& result =
                        *completion.spell_effect_resolution;
                    std::cerr << " outcome=" << result.outcome
                              << " trials=" << static_cast<unsigned>(
                                     result.target_trial_count)
                              << " effect=" << result.effect_value
                              << " physical=" << static_cast<unsigned>(
                                     result.physical_meter)
                              << " mental=" << static_cast<unsigned>(
                                     result.mental_meter)
                              << " changed=" << result.changed;
                }
            }
            std::cerr << '\n';
        };
        dump_effect_result("code2 direct", code2_direct_clear);
        dump_effect_result("code2 callback", code2_scene_state_callback);
        dump_effect_result("sleep", sleep_fanout_cast);
        std::cerr << scripts.failure() << '\n';
        return 30;
    }

    const auto drive_item_refresh = [&scripts, &actor_context](
                                        const std::string& profile_id,
                                        const std::string& actor_id,
                                        const std::uint8_t action_code,
                                        const std::int16_t initial_delay,
                                        const std::optional<bool> projection,
                                        const ScriptActorActionLineClear& line,
                                        const std::uint16_t distance,
                                        const bool source_heading_available)
        -> SpellRefresh {
        SpellRefresh result;
        auto context = actor_context(
            profile_id, actor_id, 7U, ScriptActorActionKind::item,
            action_code, 0U, true);
        context.dynamic_world_encounter_actor = true;
        set_actor_facts_from_fixture_record(context, 0x01U);
        context.ammunition_remaining = 10U;
        // Lua receives named actor facts; the native adapter validates the
        // resulting close-target action against the live actor record.
        context.animation_blocks_behavior = false;
        context.can_start_item_action = true;
        context.initial_action_delay = initial_delay;
        context.movement_allowed = true;
        context.source_projection_active = projection;
        context.action_line_clear = line;
        context.ai_random_bound =
            [](const std::uint16_t bound) -> std::optional<std::uint16_t> {
                return bound == 0U ? std::nullopt
                                   : std::optional<std::uint16_t>{0U};
            };
        context.ai_target_candidates.push_back(ScriptActorTargetCandidate{
            "party.runner.0", 0x1234U, 0x0ABCU, 0x2000U, distance, 0x01U, 0U,
            0U, 0U, true, false, distance, distance, distance,
            static_cast<std::uint16_t>(distance * 2U), 0U});
        if (source_heading_available) {
            context.ai_target_candidates.back().source_record_heading = 0U;
        }
        const auto failed = [&scripts, &result]() {
            std::cerr << scripts.failure() << '\n';
            return result;
        };
        if (!scripts.actor_heartbeat(context).has_value()) {
            return failed();
        }
        context.spawn = false;
        if (!scripts.actor_heartbeat(context).has_value()) {
            return failed();
        }
        context.phase = ScriptActorHeartbeatPhase::render;
        for (std::uint8_t frame = 0U; frame < 12U; ++frame) {
            if (!scripts.actor_heartbeat(context).has_value()) {
                return failed();
            }
        }
        context.phase = ScriptActorHeartbeatPhase::behavior;
        for (std::uint8_t pass = 0U; pass < 120U; ++pass) {
            const auto decision = scripts.actor_heartbeat(context);
            if (!decision.has_value()) {
                return failed();
            }
            if (!decision->source_action_dispatch.has_value()) {
                continue;
            }
            result.refresh = decision;
            return result;
        }
        std::cerr << "item refresh missing for " << actor_id << '\n';
        return result;
    };
    const auto item_request_ok = [](const SpellRefresh& driven,
                                    const char* label,
                                    const std::uint8_t weapon_id) {
        const auto& refresh = driven.refresh;
        return refresh.has_value() &&
               refresh->source_action_dispatch.has_value() &&
               *refresh->source_action_dispatch == label &&
               refresh->animation_id != "action" &&
               refresh->animation_id != "spell" &&
               !refresh->ai_target_engaged &&
               !refresh->combat_action_requested &&
               !refresh->combat_meter_update.has_value() &&
               !refresh->audio_event.has_value() &&
               refresh->weapon_item_id == weapon_id;
    };
    bool item_line_called = false;
    const ScriptActorActionLineClear item_line_true =
        [&item_line_called](const std::uint16_t x, const std::uint16_t y) {
            item_line_called = x == 0x1234U && y == 0x0ABCU;
            return true;
        };
    const auto item_spawn_request = drive_item_refresh(
        "eye5r_1_k07_item01", "item_spawn_request", 1U, 0, true,
        item_line_true, 0x0C00U, true);
    const bool item_spawn_line = item_line_called;
    item_line_called = false;
    const auto item_close_request = drive_item_refresh(
        "eye5r_1_k07_item01", "item_close_request", 1U, 0, true,
        item_line_true, 0x0100U, true);
    const bool item_close_line = item_line_called;
    item_line_called = false;
    const auto frag_request = drive_item_refresh(
        "grenade_k07_item0d", "item_frag", 13U, 0, true, item_line_true,
        0x0C00U, true);
    const bool frag_line = item_line_called;
    item_line_called = false;
    const auto concussion_request = drive_item_refresh(
        "grenade_k07_item0f", "item_concussion", 15U, 0, true, item_line_true,
        0x0C00U, true);
    item_line_called = false;
    const auto medkit_request = drive_item_refresh(
        "kit_k07_item10", "item_medkit", 16U, 0, true, item_line_true,
        0x0C00U, true);
    const bool medkit_line = item_line_called;
    bool item_waiting_line = false;
    const auto item_waiting = drive_item_refresh(
        "eye5r_1_k07_item01", "item_waiting", 1U, 400, true,
        [&item_waiting_line](const std::uint16_t, const std::uint16_t) {
            item_waiting_line = true;
            return true;
        },
        0x0C00U, true);
    bool item_offscreen_line = false;
    const auto item_offscreen = drive_item_refresh(
        "eye5r_1_k07_item01", "item_offscreen", 1U, 0, false,
        [&item_offscreen_line](const std::uint16_t, const std::uint16_t) {
            item_offscreen_line = true;
            return true;
        },
        0x0C00U, true);
    const auto item_blocked_missing = drive_item_refresh(
        "eye5r_1_k07_item01", "item_blocked_missing", 1U, 0, true, {},
        0x0C00U, true);
    const auto item_blocked_terrain = drive_item_refresh(
        "grenade_k07_item0d", "item_blocked_terrain", 13U, 0, true,
        [](const std::uint16_t, const std::uint16_t) { return false; },
        0x0C00U, true);
    const auto item_heading_unresolved = drive_item_refresh(
        "eye5r_1_k07_item01", "item_heading_unresolved", 1U, 0, true,
        item_line_true, 0x0100U, false);
    const auto item_gate_contract =
        item_request_ok(item_spawn_request, "item_gated", 1U) &&
        item_spawn_line &&
        item_request_ok(item_close_request, "item_spawn_requested", 1U) &&
        item_close_request.refresh->actor_facts.behavior.in_target_band &&
        item_close_line &&
        item_request_ok(frag_request, "item_effect", 13U) && frag_line &&
        item_request_ok(concussion_request, "item_effect", 15U) &&
        item_request_ok(medkit_request, "item_gated", 16U) && medkit_line &&
        item_waiting.refresh.has_value() &&
        item_waiting.refresh->source_action_dispatch.has_value() &&
        *item_waiting.refresh->source_action_dispatch == "waiting" &&
        item_waiting.refresh->action_delay >= 0 &&
        !item_waiting.refresh->combat_meter_update.has_value() &&
        item_waiting.refresh->weapon_item_id == 1U &&
        !item_waiting_line &&
        item_offscreen.refresh.has_value() &&
        item_offscreen.refresh->source_action_dispatch.has_value() &&
        *item_offscreen.refresh->source_action_dispatch == "offscreen" &&
        !item_offscreen_line &&
        item_blocked_missing.refresh.has_value() &&
        item_blocked_missing.refresh->source_action_dispatch.has_value() &&
        *item_blocked_missing.refresh->source_action_dispatch == "blocked" &&
        item_blocked_terrain.refresh.has_value() &&
        item_blocked_terrain.refresh->source_action_dispatch.has_value() &&
        *item_blocked_terrain.refresh->source_action_dispatch == "blocked" &&
        item_heading_unresolved.refresh.has_value() &&
        item_heading_unresolved.refresh->source_action_dispatch.has_value() &&
        *item_heading_unresolved.refresh->source_action_dispatch ==
            "item_target_heading_unresolved" &&
        !item_blocked_terrain.refresh->combat_meter_update.has_value() &&
        item_blocked_terrain.refresh->weapon_item_id == 13U &&
        item_blocked_terrain.refresh->animation_id != "action";
    const auto drive_item_pose = [&scripts, &actor_context](
                                     const std::string_view actor_id,
                                     const ScriptActorItemSpawnResult result)
        -> std::optional<ScriptActorBehaviorDecision> {
        auto context = actor_context(
            "eye5r_1_k07_item01", actor_id, 7U,
            ScriptActorActionKind::item, 1U, 0U, true);
        context.dynamic_world_encounter_actor = true;
        set_actor_facts_from_fixture_record(context, 0x01U, 0U, 0x10U);
        context.ammunition_remaining = 10U;
        context.animation_blocks_behavior = false;
        context.can_start_item_action = true;
        context.initial_action_delay = 0;
        context.movement_allowed = true;
        context.source_projection_active = true;
        context.action_line_clear = [](const std::uint16_t,
                                       const std::uint16_t) {
            return true;
        };
        context.ai_random_bound =
            [](const std::uint16_t bound) -> std::optional<std::uint16_t> {
                return bound == 0U ? std::nullopt
                                   : std::optional<std::uint16_t>{0U};
            };
        context.ai_target_candidates.push_back(ScriptActorTargetCandidate{
            "party.runner.0", 0x1234U, 0x0ABCU, 0x2000U, 0x0100U,
            0x01U, 0U, 0U, 0U, true, false, 0x0100U, 0x0100U, 0x0100U,
            0x0100U, 0U});
        context.ai_target_candidates.back().source_record_heading = 0U;
        if (!scripts.actor_heartbeat(context).has_value()) {
            std::cerr << "item pose initial spawn failed: " << scripts.failure() << '\n';
            return std::nullopt;
        }
        context.spawn = false;
        if (!scripts.actor_heartbeat(context).has_value()) {
            std::cerr << "item pose entry behavior failed: " << scripts.failure() << '\n';
            return std::nullopt;
        }
        context.phase = ScriptActorHeartbeatPhase::render;
        for (std::uint8_t frame = 0U; frame < 12U; ++frame) {
            if (!scripts.actor_heartbeat(context).has_value()) {
                std::cerr << "item pose entry render failed: " << scripts.failure() << '\n';
                return std::nullopt;
            }
        }
        context.phase = ScriptActorHeartbeatPhase::behavior;
        bool request_seen = false;
        std::string last_item_dispatch = "<none>";
        std::string last_target = "<none>";
        std::string last_animation = "<none>";
        bool target_band_seen = false;
        for (std::uint16_t pass = 0U; pass < 120U; ++pass) {
            const auto decision = scripts.actor_heartbeat(context);
            if (!decision.has_value()) {
                std::cerr << "item pose behavior failed: " << scripts.failure() << '\n';
                return std::nullopt;
            }
            last_item_dispatch = decision->source_action_dispatch.value_or("<none>");
            last_target = decision->ai_target_id.value_or("<none>");
            last_animation = decision->animation_id;
            target_band_seen = decision->actor_facts.behavior.in_target_band;
            if (decision->source_action_dispatch ==
                std::optional<std::string>{"item_spawn_requested"}) {
                request_seen = true;
                break;
            }
        }
        if (!request_seen) {
            std::cerr << "item pose request missing: dispatch="
                      << last_item_dispatch << " target=" << last_target
                      << " animation=" << last_animation
                      << " target_band=" << target_band_seen << " ammo="
                      << static_cast<unsigned>(context.ammunition_remaining)
                      << " distance=" << context.ai_target_candidates[0].distance
                      << "\n";
            return std::nullopt;
        }

        context.phase = ScriptActorHeartbeatPhase::render;
        context.source_item_spawn_result = result;
        auto decision = scripts.actor_heartbeat(context);
        context.source_item_spawn_result.reset();
        if (!decision.has_value()) {
            std::cerr << "item pose result render failed: " << scripts.failure() << '\n';
            return std::nullopt;
        }
        context.animation_blocks_behavior =
            decision->animation_id != "idle" &&
            decision->animation_id != "walk" &&
            !decision->animation_complete;
        context.can_start_item_action =
            decision->animation_id == "idle" ||
            decision->animation_id == "walk";
        context.actor_facts = decision->actor_facts;
        if (result == ScriptActorItemSpawnResult::spawned) {
            for (std::uint8_t frame = 0U; frame < 32U; ++frame) {
                decision = scripts.actor_heartbeat(context);
                if (!decision.has_value()) {
                    std::cerr << "item pose animation render failed: " << scripts.failure() << '\n';
                    return std::nullopt;
                }
                context.animation_blocks_behavior =
                    decision->animation_id != "idle" &&
                    decision->animation_id != "walk" &&
                    !decision->animation_complete;
                context.can_start_item_action =
                    decision->animation_id == "idle" ||
                    decision->animation_id == "walk";
                context.actor_facts = decision->actor_facts;
            }
        }
        return decision;
    };
    const auto item_pose_spawned = drive_item_pose(
        "item_pose_spawned", ScriptActorItemSpawnResult::spawned);
    const auto item_pose_blocked = drive_item_pose(
        "item_pose_blocked", ScriptActorItemSpawnResult::blocked);
    const bool item_pose_contract = item_pose_spawned.has_value() &&
        item_pose_spawned->animation_id == "weapon" &&
        item_pose_spawned->animation_frame == 0U &&
        item_pose_spawned->animation_complete &&
        item_pose_blocked.has_value() &&
        (item_pose_blocked->animation_id == "idle" ||
         item_pose_blocked->animation_id == "walk");
    if (!expect(item_gate_contract,
                "Lua item dispatch failed the 0x13FFE source action gates") ||
        !expect(item_pose_contract,
                "Lua did not start a C042 pose only after the host spawned a projectile")) {
        const auto describe_item = [](const SpellRefresh& value) {
            return value.refresh.has_value() &&
                           value.refresh->source_action_dispatch.has_value()
                ? *value.refresh->source_action_dispatch
                : std::string{"<none>"};
        };
        std::cerr << "item dispatches=" << describe_item(item_spawn_request)
                  << ',' << describe_item(item_close_request) << ','
                  << describe_item(frag_request) << ','
                  << describe_item(concussion_request) << ','
                  << describe_item(medkit_request) << ','
                  << describe_item(item_waiting) << ','
                  << describe_item(item_offscreen) << ','
                  << describe_item(item_blocked_missing) << ','
                  << describe_item(item_blocked_terrain)
                  << " lines=" << item_spawn_line << item_close_line
                  << frag_line << medkit_line << item_waiting_line
                  << item_offscreen_line << '\n';
        const auto describe_pose = [](const auto& value) {
            return value.has_value()
                ? value->animation_id + ":" +
                      std::to_string(value->animation_frame) + ":" +
                      (value->animation_complete ? "complete" : "playing")
                : std::string{"<none>"};
        };
        std::cerr << "item poses=" << describe_pose(item_pose_spawned)
                  << ',' << describe_pose(item_pose_blocked) << '\n';
        std::cerr << scripts.failure() << '\n';
        return 31;
    }

    // Unique profile_id values in dynamic-world-activity-actors.tsv.
    // The heartbeat result is the assert; the file check only keeps this
    // list on the catalog.
    enum class CatalogDecision {
        spell,
        item_gated,
        unarmed,
        hound_effect,
    };
    struct CatalogProfile {
        const char* profile_id;
        std::uint16_t entity_kind;
        ScriptActorActionKind action_kind;
        std::uint8_t action_code;
        CatalogDecision decision;
        const char* source_template = nullptr;
        const char* source_ammo = nullptr;
    };
    constexpr CatalogProfile catalog_profiles[] = {
        {"hell_hound_k0c_none00", 12U, ScriptActorActionKind::none, 0U,
         CatalogDecision::hound_effect},
        {"vampire_k09_none00", 9U, ScriptActorActionKind::none, 0U,
         CatalogDecision::unarmed},
        {"eye5r_2_k07_item04", 7U, ScriptActorActionKind::item, 4U,
         CatalogDecision::item_gated},
        {"eye5r_1_k07_item01", 7U, ScriptActorActionKind::item, 1U,
         CatalogDecision::item_gated},
        {"lone11_k05_item03", 5U, ScriptActorActionKind::item, 3U,
         CatalogDecision::item_gated},
        {"lone12_k05_item07", 5U, ScriptActorActionKind::item, 7U,
         CatalogDecision::item_gated, "0x1D640A", "28"},
        {"lone_detectiv_k05_item07", 5U, ScriptActorActionKind::item, 7U,
         CatalogDecision::item_gated, "0x1D649E", "20"},
        {"lonemage_k0a_spell01", 10U, ScriptActorActionKind::spell, 1U,
         CatalogDecision::spell},
        {"ork_ganger_k04_none00", 4U, ScriptActorActionKind::none, 0U,
         CatalogDecision::unarmed},
        {"rat_shaman_k0b_spell05", 11U, ScriptActorActionKind::spell, 5U,
         CatalogDecision::spell},
        {"indian_warior_k0b_item05", 11U, ScriptActorActionKind::item, 5U,
         CatalogDecision::item_gated},
        {"wendigo_k0e_none00", 14U, ScriptActorActionKind::none, 0U,
         CatalogDecision::unarmed},
        {"bandersnatch_k04_none00", 4U, ScriptActorActionKind::none, 0U,
         CatalogDecision::unarmed},
        {"weenr1_k08_none00", 8U, ScriptActorActionKind::none, 0U,
         CatalogDecision::unarmed},
        {"weenr2_k08_item01", 8U, ScriptActorActionKind::item, 1U,
         CatalogDecision::item_gated},
        {"yakuza_weenr_k08_item0a", 8U, ScriptActorActionKind::item, 10U,
         CatalogDecision::item_gated},
        {"mafia_eye5r_k07_item0c", 7U, ScriptActorActionKind::item, 12U,
         CatalogDecision::item_gated},
        {"elven_mage_k06_spell09", 6U, ScriptActorActionKind::spell, 9U,
         CatalogDecision::spell},
        {"gator_shaman_k09_spell02", 9U, ScriptActorActionKind::spell, 2U,
         CatalogDecision::spell},
        {"gargoyle_k0d_none00", 13U, ScriptActorActionKind::none, 0U,
         CatalogDecision::unarmed},
        {"guard1_k05_item03", 5U, ScriptActorActionKind::item, 3U,
         CatalogDecision::item_gated},
        {"corp_guard_k05_item06", 5U, ScriptActorActionKind::item, 6U,
         CatalogDecision::item_gated},
        {"lone13_k05_item0a", 5U, ScriptActorActionKind::item, 10U,
         CatalogDecision::item_gated},
        {"ghoul1_k07_none00", 7U, ScriptActorActionKind::none, 0U,
         CatalogDecision::unarmed},
        {"strike_team_k07_item06", 7U, ScriptActorActionKind::item, 6U,
         CatalogDecision::item_gated},
        // [C] ROM lists 0x1D704C/0x1D7050 use template 0x1D6532.
        {"bodyguard_k05_item07", 5U, ScriptActorActionKind::item, 7U,
         CatalogDecision::item_gated},
    };
    constexpr std::size_t catalog_profile_count =
        sizeof(catalog_profiles) / sizeof(catalog_profiles[0]);
    const auto catalog_path =
        std::filesystem::path(SHADOWRUN_GHIDRA_ASSET_ROOT) /
        "field/entities/dynamic-world-activity-actors.tsv";
    std::ifstream catalog_file(catalog_path);
    std::string catalog_line;
    struct CatalogSeen {
        std::string profile_id;
        std::string action_kind;
        unsigned entity_kind = 0;
        unsigned action_code = 0;
        std::string source_template;
        std::string source_ammo;
    };
    std::vector<CatalogSeen> catalog_seen;
    bool catalog_file_ok = static_cast<bool>(catalog_file);
    if (catalog_file_ok) {
        std::getline(catalog_file, catalog_line);
    }
    const auto parse_unsigned =
        [](const std::string& text, unsigned& value) {
            if (text.empty()) {
                return false;
            }
            unsigned parsed = 0U;
            for (const char character : text) {
                if (character < '0' || character > '9') {
                    return false;
                }
                parsed = parsed * 10U +
                         static_cast<unsigned>(character - '0');
            }
            value = parsed;
            return true;
        };
    while (catalog_file_ok && std::getline(catalog_file, catalog_line)) {
        if (!catalog_line.empty() && catalog_line.back() == '\r') {
            catalog_line.pop_back();
        }
        if (catalog_line.empty()) {
            continue;
        }
        std::vector<std::string> columns;
        std::string cell;
        for (const char character : catalog_line) {
            if (character == '\t') {
                columns.push_back(cell);
                cell.clear();
            } else {
                cell.push_back(character);
            }
        }
        columns.push_back(cell);
        if (columns.size() < 71U) {
            catalog_file_ok = false;
            break;
        }
        unsigned entity_kind = 0U;
        unsigned action_code = 0U;
        if (!parse_unsigned(columns[12], entity_kind) ||
            !parse_unsigned(columns[9], action_code)) {
            catalog_file_ok = false;
            break;
        }
        const auto existing = std::find_if(
            catalog_seen.begin(), catalog_seen.end(),
            [&columns](const CatalogSeen& seen) {
                return seen.profile_id == columns[7];
            });
        if (existing == catalog_seen.end()) {
            catalog_seen.push_back(CatalogSeen{
                columns[7], columns[8], entity_kind, action_code,
                columns[16], columns[70]});
        } else if (existing->action_kind != columns[8] ||
                   existing->entity_kind != entity_kind ||
                   existing->action_code != action_code ||
                   existing->source_template != columns[16] ||
                   existing->source_ammo != columns[70]) {
            catalog_file_ok = false;
            break;
        }
    }
    const auto catalog_row_for =
        [&catalog_profiles](const std::string& profile_id)
        -> const CatalogProfile* {
        for (const auto& row : catalog_profiles) {
            if (profile_id == row.profile_id) {
                return &row;
            }
        }
        return nullptr;
    };
    const auto action_name = [](const ScriptActorActionKind kind) {
        if (kind == ScriptActorActionKind::item) {
            return "item";
        }
        if (kind == ScriptActorActionKind::spell) {
            return "spell";
        }
        return "none";
    };
    bool catalog_ids_match =
        catalog_file_ok && catalog_seen.size() == catalog_profile_count &&
        catalog_profile_count == 26U;
    if (catalog_ids_match) {
        for (const auto& seen : catalog_seen) {
            const auto* row = catalog_row_for(seen.profile_id);
            if (row == nullptr ||
                action_name(row->action_kind) != seen.action_kind ||
                row->entity_kind != seen.entity_kind ||
                row->action_code != seen.action_code ||
                (row->source_template != nullptr &&
                 row->source_template != seen.source_template) ||
                (row->source_ammo != nullptr &&
                 row->source_ammo != seen.source_ammo)) {
                catalog_ids_match = false;
                std::cerr << "catalog identity mismatch for "
                          << seen.profile_id << '\n';
                break;
            }
        }
    }
    if (!expect(catalog_ids_match,
                "dynamic-world catalog no longer has the 26 "
                "profile/action pairs")) {
        std::cerr << catalog_path.string() << " unique="
                  << catalog_seen.size() << '\n';
        return 32;
    }

    ScriptCombatantFacts catalog_attacker{};
    catalog_attacker.record_type = 7U;
    catalog_attacker.source_flags = 0x25U;
    catalog_attacker.physical_meter = 10U;
    catalog_attacker.mental_meter = 10U;
    catalog_attacker.cyberware.spurs = true;
    catalog_attacker.attributes.body = 2U;
    catalog_attacker.attributes.quickness = 4U;
    catalog_attacker.attributes.strength = 1U;
    catalog_attacker.attributes.intelligence = 4U;
    catalog_attacker.attributes.willpower = 4U;
    catalog_attacker.skills.melee_combat = 3U;
    catalog_attacker.traits =
        script_combat_traits_from_source_values(4, 7U);
    catalog_attacker.equipped_action_code = 1U;
    ScriptCombatantFacts catalog_defender{};
    catalog_defender.record_type = 0U;
    catalog_defender.source_flags = 0x01U;
    catalog_defender.interaction_flags = 0x80U;
    catalog_defender.physical_meter = 10U;
    catalog_defender.mental_meter = 10U;
    catalog_defender.attributes.body = 1U;
    catalog_defender.attributes.quickness = 4U;
    catalog_defender.attributes.strength = 1U;
    catalog_defender.attributes.intelligence = 4U;
    catalog_defender.attributes.willpower = 4U;
    catalog_defender.traits =
        script_combat_traits_from_source_values(0, 0U);
    catalog_defender.equipped_action_code = 0U;
    const auto drive_catalog_decision =
        [&](const CatalogProfile& row)
        -> std::optional<ScriptActorBehaviorDecision> {
        const std::string actor_id =
            std::string("catalog_") + row.profile_id;
        const std::uint16_t distance =
            row.decision == CatalogDecision::item_gated ? 0x0C00U : 0x0100U;
        auto context = actor_context(
            row.profile_id, actor_id, row.entity_kind, row.action_kind,
            row.action_code, 0U, true);
        context.dynamic_world_encounter_actor = true;
        set_actor_facts_from_fixture_record(context, 0x01U);
        context.movement_allowed = true;
        context.initial_action_delay = 0;
        if (row.decision == CatalogDecision::hound_effect) {
            // Quickness 8, Intelligence 2, and no timing modifier yield 90.
            context.action_timing = {8U, 2U, 0U};
        }
        if (row.decision == CatalogDecision::unarmed) {
            context.combatant = catalog_attacker;
            // ROM 0x557C4: negative D4EA0 +0x27 selects +0x7C (Willpower).
            context.action_profile_attributes = {"willpower", "willpower"};
        }
        if (row.decision == CatalogDecision::item_gated) {
            context.source_projection_active = true;
            context.action_line_clear =
                [](const std::uint16_t, const std::uint16_t) { return true; };
        }
        std::size_t roll_index = 0U;
        context.ai_random_bound =
            [&roll_index](const std::uint16_t bound)
            -> std::optional<std::uint16_t> {
            if (bound == 0U) {
                return std::nullopt;
            }
            if (bound == 1U) {
                return 0U;
            }
            if (bound == 6U) {
                const auto value = (roll_index++ & 1U) == 0U ? 5U : 0U;
                return static_cast<std::uint16_t>(value);
            }
            return 0U;
        };
        ScriptActorTargetCandidate target{
            "party.runner.0", 0x1234U, 0x0ABCU, 0x2000U, distance, 0x01U,
            0U, 0U, 0U, true, false, distance, distance, distance,
            static_cast<std::uint16_t>(distance * 2U)};
        target.source_record_heading = 0U;
        if (row.decision == CatalogDecision::unarmed) {
            target.source_record_slot = 0U;
            target.combatant = catalog_defender;
        }
        context.ai_target_candidates.push_back(target);
        const auto failed = [&scripts]() {
            std::cerr << scripts.failure() << '\n';
            return std::optional<ScriptActorBehaviorDecision>{};
        };
        if (!scripts.actor_heartbeat(context).has_value()) {
            return failed();
        }
        context.spawn = false;
        const auto entry_start = scripts.actor_heartbeat(context);
        if (!entry_start.has_value()) {
            return failed();
        }
        const auto is_decision = [&row](
                                     const ScriptActorBehaviorDecision& value) {
            return (row.decision == CatalogDecision::item_gated &&
                    value.source_action_dispatch.has_value()) ||
                (row.decision == CatalogDecision::unarmed &&
                 value.animation_id == "action") ||
                (row.decision == CatalogDecision::hound_effect &&
                 value.target_motion_effect_slot_request.has_value());
        };
        // ROM 0x13904 enters its due behavior on this service pass, so an
        // item gate, C0A2 strike, or Hound effect can be the first decision.
        if (is_decision(*entry_start)) {
            return entry_start;
        }
        context.phase = ScriptActorHeartbeatPhase::render;
        for (std::uint8_t frame = 0U; frame < 12U; ++frame) {
            if (!scripts.actor_heartbeat(context).has_value()) {
                return failed();
            }
        }
        context.phase = ScriptActorHeartbeatPhase::behavior;
        for (std::uint8_t pass = 0U; pass < 120U; ++pass) {
            const auto decision = scripts.actor_heartbeat(context);
            if (!decision.has_value()) {
                return failed();
            }
            if (is_decision(*decision)) {
                return decision;
            }
        }
        std::cerr << "catalog refresh missing for " << row.profile_id
                  << '\n';
        return std::nullopt;
    };
    const auto dump_catalog_decision =
        [](const ScriptActorBehaviorDecision& decision) {
            std::cerr << " anim=" << decision.animation_id
                      << " delay=" << decision.action_delay
                      << " engaged=" << decision.ai_target_engaged
                      << " motion_delay="
                      << static_cast<unsigned>(decision.target_motion_delay);
            if (decision.movement_heading.has_value()) {
                std::cerr << " heading=0x" << std::hex
                          << *decision.movement_heading << std::dec;
            }
            if (decision.source_action_dispatch.has_value()) {
                std::cerr << " dispatch=" << *decision.source_action_dispatch;
            }
            if (decision.weapon_item_id.has_value()) {
                std::cerr << " weapon="
                          << static_cast<unsigned>(*decision.weapon_item_id);
            }
            if (decision.target_motion_effect_slot_request.has_value()) {
                std::cerr << " effect="
                          << static_cast<unsigned>(
                                 *decision.target_motion_effect_slot_request);
            }
            if (decision.audio_event.has_value()) {
                std::cerr << " audio=0x" << std::hex << *decision.audio_event
                          << std::dec;
            }
            if (decision.combat_meter_update.has_value()) {
                std::cerr << " meter="
                          << static_cast<unsigned>(
                                 decision.combat_meter_update->physical_meter);
            }
            std::cerr << '\n';
        };
    bool catalog_decisions_ok = true;
    for (const auto& row : catalog_profiles) {
        bool row_ok = false;
        std::optional<ScriptActorBehaviorDecision> decision;
        if (row.decision == CatalogDecision::spell) {
            const auto driven = drive_spell_refresh(
                row.profile_id,
                std::string("catalog_") + row.profile_id, row.entity_kind,
                row.action_code, 0, true, spell_line_true);
            row_ok = spell_cast_ok(driven);
            decision = driven.refresh;
        } else {
            decision = drive_catalog_decision(row);
            const bool dispatch_matches =
                decision.has_value() &&
                ((row.decision == CatalogDecision::item_gated) ==
                 decision->source_action_dispatch.has_value());
            if (dispatch_matches && !decision->combat_action_requested) {
                if (row.decision == CatalogDecision::item_gated) {
                    row_ok =
                        decision->source_action_dispatch.has_value() &&
                        *decision->source_action_dispatch == "item_gated" &&
                        decision->weapon_item_id == row.action_code &&
                        decision->animation_id != "action" &&
                        decision->animation_id != "spell" &&
                        !decision->ai_target_engaged &&
                        !decision->combat_meter_update.has_value() &&
                        !decision->audio_event.has_value() &&
                        decision->movement_heading == 0x2000U &&
                        decision->target_motion_delay == 5U;
                } else if (row.decision == CatalogDecision::hound_effect) {
                    row_ok =
                        decision->target_motion_effect_slot_request == 0U &&
                        decision->action_delay == 90 &&
                        decision->ai_target_engaged &&
                        decision->animation_id != "action" &&
                        decision->animation_id != "spell" &&
                        !decision->combat_meter_update.has_value() &&
                        !decision->weapon_item_id.has_value() &&
                        !decision->audio_event.has_value() &&
                        decision->movement_heading == 0x2000U;
                } else {
                    // Zero delay attributes, mode 1: floor(0x6A / 2) == 53.
                    // The fixture attacker has Spurs (+0x90 bit 3), so this
                    // is physical damage. ROM 0x55C76..0x55E60 resolves six
                    // attack successes, one defense success (the zero-die
                    // pool still gets one trial at 0x0DBA), and seven Body
                    // successes: 6 + 3 - 0 armor - 1 - 7 = 1 point.
                    row_ok =
                        decision->animation_id == "action" &&
                        decision->ai_target_engaged &&
                        decision->action_delay == 53 &&
                        decision->audio_event == 0x004CU &&
                        decision->target_heading_audio_event == 0x004DU &&
                        !decision->weapon_item_id.has_value() &&
                        decision->movement_heading == 0x2000U &&
                        decision->combat_meter_update.has_value() &&
                        decision->combat_meter_update->target_id ==
                            "party.runner.0" &&
                        decision->combat_meter_update->record_type == 0U &&
                        decision->combat_meter_update->physical &&
                        decision->combat_meter_update->changed &&
                        decision->combat_meter_update->physical_meter == 9U &&
                        decision->combat_meter_update->mental_meter == 10U;
                }
            }
        }
        if (!row_ok) {
            catalog_decisions_ok = false;
            std::cerr << "catalog decision failed for " << row.profile_id
                      << '\n';
            if (decision.has_value()) {
                dump_catalog_decision(*decision);
            }
            break;
        }
    }
    if (!expect(catalog_decisions_ok,
                "Lua catalog profiles did not publish their "
                "0x13FFE/0x14C7C decisions")) {
        std::cerr << scripts.failure() << '\n';
        return 32;
    }

    auto combat_probe_context = actor_context(
        "eye5r_1_k07_none00", "combat_reaction_probe", 7U,
        ScriptActorActionKind::none, 0U, 0U, true);
    combat_probe_context.dynamic_world_encounter_actor = true;
    set_actor_facts_from_fixture_record(combat_probe_context, 0x25U);
    combat_probe_context.initial_action_delay = 0;
    combat_probe_context.action_timing = {4U, 6U, 0U};
    combat_probe_context.movement_allowed = true;
    combat_probe_context.action_profile_attributes = {
        "willpower", "willpower"};
    ScriptCombatantFacts attacker_facts{};
    attacker_facts.record_type = 7U;
    attacker_facts.source_flags = 0x25U;
    attacker_facts.physical_meter = 10U;
    attacker_facts.mental_meter = 10U;
    attacker_facts.cyberware.spurs = true;
    attacker_facts.attributes.body = 2U;
    attacker_facts.attributes.quickness = 4U;
    attacker_facts.attributes.strength = 1U;
    attacker_facts.attributes.intelligence = 4U;
    attacker_facts.attributes.willpower = 4U;
    attacker_facts.skills.melee_combat = 3U;
    attacker_facts.traits =
        script_combat_traits_from_source_values(4, 7U);
    attacker_facts.equipped_action_code = 1U;
    combat_probe_context.combatant = attacker_facts;
    ScriptCombatantFacts target_facts{};
    target_facts.record_type = 0U;
    target_facts.source_flags = 0x01U;
    target_facts.interaction_flags = 0x80U;
    target_facts.physical_meter = 10U;
    target_facts.mental_meter = 10U;
    target_facts.attributes.body = 1U;
    target_facts.attributes.quickness = 4U;
    target_facts.attributes.strength = 1U;
    target_facts.attributes.intelligence = 4U;
    target_facts.attributes.willpower = 4U;
    target_facts.traits =
        script_combat_traits_from_source_values(0, 0U);
    target_facts.equipped_action_code = 0U;
    ScriptActorTargetCandidate combat_target{
        "party.runner.0", 0x1800U, 0x1800U, 0x2000U,
        0x0100U, 0x01U, 0x80U, 0U, 0U, true, false,
        0x0100U, 0x0200U, 0x0100U, 0x0200U};
    combat_target.source_record_slot = 0U;
    combat_target.combatant = target_facts;
    combat_probe_context.ai_target_candidates.push_back(combat_target);
    std::size_t combat_roll_index = 0U;
    combat_probe_context.ai_random_bound =
        [&combat_roll_index](const std::uint16_t bound)
            -> std::optional<std::uint16_t> {
        if (bound == 0U) {
            return std::nullopt;
        }
        if (bound == 1U) {
            return 0U;
        }
        if (bound == 6U) {
            const auto value = (combat_roll_index++ & 1U) == 0U ? 5U : 0U;
            return static_cast<std::uint16_t>(value);
        }
        return 0U;
    };
    const auto combat_probe_spawn =
        scripts.actor_heartbeat(combat_probe_context);
    combat_probe_context.spawn = false;
    // ROM 0x13904 reaches the due close-target decision on this first service
    // pass; 0x14C7C accepts it and 0xB284 resolves the reaction in sequence.
    const auto combat_probe_action =
        scripts.actor_heartbeat(combat_probe_context);
    if (!expect(
            combat_probe_spawn.has_value() &&
                combat_probe_action.has_value() &&
                combat_probe_action->ai_target_engaged &&
                combat_probe_action->combat_meter_update.has_value() &&
                combat_probe_action->combat_meter_update->target_id ==
                    "party.runner.0" &&
                combat_probe_action->combat_meter_update->record_type == 0U &&
                combat_probe_action->combat_meter_update->physical &&
                combat_probe_action->combat_meter_update->changed &&
                combat_probe_action->combat_meter_update->physical_meter == 9U &&
                combat_probe_action->combat_meter_update->mental_meter == 10U &&
                combat_probe_action->hit_spark_spawn_request.has_value() &&
                combat_probe_action->hit_spark_spawn_request->target_id ==
                    combat_target.id &&
                combat_probe_action->hit_spark_spawn_request->world_x ==
                    combat_target.world_x &&
                combat_probe_action->hit_spark_spawn_request->world_y ==
                    combat_target.world_y,
            "Lua did not resolve the ROM close-target reaction into the typed party meter update")) {
        std::cerr << "combat probe: "
                  << (combat_probe_action.has_value()
                          ? combat_probe_action->animation_id
                          : "missing")
                  << " engaged="
                  << (combat_probe_action.has_value() &&
                      combat_probe_action->ai_target_engaged)
                  << " meter="
                  << (combat_probe_action.has_value() &&
                      combat_probe_action->combat_meter_update.has_value())
                  << " audio="
                  << (combat_probe_action.has_value() &&
                      combat_probe_action->audio_event.has_value())
                  << " delay="
                  << (combat_probe_action.has_value()
                          ? combat_probe_action->action_delay
                          : -999)
                  << '\n';
        std::cerr << scripts.failure() << '\n';
        return 67;
    }

    if (!expect(
            guard_wait.has_value() &&
                guard_wait->package_id ==
                    "corp_security.max_power_heavy_pistol" &&
                guard_wait->action ==
                    ScriptActorBehaviorDecision::Action::hold &&
                !guard_wait->audio_event.has_value() &&
                guard_wait_tick.has_value() &&
                guard_wait_tick->action ==
                    ScriptActorBehaviorDecision::Action::hold &&
                guard_entry_spawn.has_value() &&
                guard_entry_spawn->animation_id == "idle" &&
                // Default-list actors spawn live (meter 10): 0xB330/C0B2
                // runs only after the meter reaches zero, never at spawn.
                guard_entry.has_value() &&
                guard_entry->action ==
                    ScriptActorBehaviorDecision::Action::hold &&
                guard_entry->package_id ==
                    "corp_security.max_power_heavy_pistol" &&
                guard_entry->animation_id == "idle" &&
                guard_entry->transition_started &&
                guard_entry->transition_complete &&
                !guard_entry->audio_event.has_value() &&
                guard_entry->weapon_item_id == 6U &&
                guard_hold.has_value() &&
                guard_hold->animation_frame == 0U &&
                guard_entry_last_frame.has_value() &&
                guard_entry_last_frame->animation_id == "idle" &&
                guard_entry_last_frame->animation_frame == 0U &&
                pedestrian_spawn.has_value() &&
                pedestrian_spawn->animation_id == "idle" &&
                pedestrian_entry.has_value() &&
                pedestrian_entry->package_id ==
                    "pedestrian.no_active_action" &&
                pedestrian_entry->animation_id == "idle" &&
                !pedestrian_entry->audio_event.has_value() &&
                !pedestrian_entry->weapon_item_id.has_value() &&
                target_marker_action_0.has_value() &&
                target_marker_action_0->target_marker_visible &&
                target_marker_action_0->target_marker_style == 0U &&
                target_marker_action_0->target_marker_radius == 64U &&
                target_marker_action_3.has_value() &&
                target_marker_action_3->target_marker_style == 1U &&
                target_marker_action_6.has_value() &&
                target_marker_action_6->target_marker_style == 2U &&
                target_marker_action_9.has_value() &&
                target_marker_action_9->target_marker_style == 3U &&
                target_marker_stun_0.has_value() &&
                target_marker_stun_0->target_marker_style == 0U &&
                target_marker_spawn.has_value() &&
                target_marker_first.has_value() &&
                target_marker_first->target_marker_visible &&
                target_marker_first->target_marker_animating &&
                target_marker_first->target_marker_radius == 64U &&
                target_marker_sequence_matches &&
                target_marker_last_animated.has_value() &&
                target_marker_last_animated->target_marker_animating &&
                target_marker_last_animated->target_marker_radius == 0U &&
                target_marker_static.has_value() &&
                target_marker_static->target_marker_visible &&
                !target_marker_static->target_marker_animating &&
                target_marker_cleared.has_value() &&
                !target_marker_cleared->target_marker_visible &&
                target_selection_next.has_value() &&
                target_selection_next->target_selection_processed &&
                target_selection_next->selected_world_actor_id == "next_actor" &&
                target_selection_skips_ineligible.has_value() &&
                target_selection_skips_ineligible->selected_world_actor_id ==
                    "wrapped_actor" &&
                target_selection_special.has_value() &&
                target_selection_special->selected_world_actor_id ==
                    "special_actor" &&
                guard_hold.has_value() &&
                guard_hold->action ==
                    ScriptActorBehaviorDecision::Action::hold &&
                guard_hold->weapon_item_id == 6U &&
                !guard_hold->audio_event.has_value() &&
                !unsupported_guard_action.has_value() &&
                !unsupported_profile.has_value(),
            "Lua actor packages did not resolve the ROM action/equipment state")) {
        std::cerr << scripts.failure() << '\n';
        return 15;
    }

    ScriptActorBehaviorContext player_movement{};
    player_movement.profile_id = "field_runner_k03_none00";
    player_movement.entity_kind = 3U;
    player_movement.instance_id = "field_player_runner";
    player_movement.initial_heading = 0U;
    player_movement.is_controlled_party_actor = true;
    player_movement.has_live_actor_record = true;
    player_movement.player_action_delay_service_active = true;
    player_movement.spawn = true;
    player_movement.movement_allowed = true;
    player_movement.movement_input_direction =
        MovementDirection::east;
    const auto player_right = scripts.actor_heartbeat(player_movement);
    player_movement.spawn = false;
    player_movement.movement_input_direction =
        MovementDirection::south_east;
    player_movement.movement_direction_override =
        MovementDirection::north_east;
    const auto player_scripted_heading =
        scripts.actor_heartbeat(player_movement);
    player_movement.movement_direction_override.reset();
    player_movement.movement_input_direction.reset();
    const auto player_invalid_heading =
        scripts.actor_heartbeat(player_movement);
    player_movement.movement_allowed = false;
    const auto player_idle = scripts.actor_heartbeat(player_movement);
    if (!expect(
            player_right.has_value() &&
                player_right->package_id == "runner.field_controlled" &&
                player_right->movement_heading == 0x4000U &&
                player_right->movement_current_heading == 0x0800U &&
                player_scripted_heading.has_value() &&
                player_scripted_heading->movement_heading == 0x2000U &&
                player_scripted_heading->movement_current_heading == 0x1000U &&
                player_invalid_heading.has_value() &&
                !player_invalid_heading->movement_heading.has_value() &&
                player_invalid_heading->movement_current_heading == 0x1000U &&
                player_idle.has_value() &&
                !player_idle->movement_heading.has_value() &&
                player_idle->movement_current_heading == 0x1000U,
            "Lua player heartbeat did not resolve movement intent and heading slew")) {
        std::cerr << scripts.failure() << '\n';
        return 16;
    }

    // All sixteen controller combinations from ROM 0x19D2 become either a
    // named direction or no intent before Lua receives the actor context.
    // ROM table 0x19D2 maps nibble 5 to 0xE000 (northwest) and nibble 6
    // to 0xA000 (southwest); keep the names aligned with those bearings [C].
    constexpr std::array<std::optional<MovementDirection>, 16>
        rom_controller_directions{{
        std::nullopt,
        MovementDirection::north,
        MovementDirection::south,
        std::nullopt,
        MovementDirection::west,
        MovementDirection::north_west,
        MovementDirection::south_west,
        std::nullopt,
        MovementDirection::east,
        MovementDirection::north_east,
        MovementDirection::south_east,
        std::nullopt,
        std::nullopt,
        std::nullopt,
        std::nullopt,
        std::nullopt,
    }};
    constexpr std::array<std::uint16_t, 8> heading_by_direction{{
        0x0000U, 0x2000U, 0x4000U, 0x6000U,
        0x8000U, 0xA000U, 0xC000U, 0xE000U,
    }};
    for (std::uint8_t nibble = 0U; nibble < rom_controller_directions.size();
         ++nibble) {
        ScriptActorBehaviorContext input_case{};
        input_case.profile_id = "field_runner_k03_none00";
        input_case.entity_kind = 3U;
        input_case.instance_id = "field_player_runner";
        input_case.spawn = false;
        input_case.movement_allowed = true;
        input_case.movement_input_direction =
            rom_controller_directions[nibble];
        const auto actual = scripts.actor_heartbeat(input_case);
        const auto direction = rom_controller_directions[nibble];
        const auto expected = direction.has_value()
            ? std::optional<std::uint16_t>{heading_by_direction[
                  static_cast<std::size_t>(*direction)]}
            : std::optional<std::uint16_t>{};
        if (!actual.has_value() || actual->movement_heading != expected) {
            std::cerr << "Lua player movement direction mismatch: input="
                      << static_cast<unsigned>(nibble) << " expected=";
            if (expected.has_value()) {
                std::cerr << "0x" << std::hex << *expected << std::dec;
            } else {
                std::cerr << "no heading";
            }
            std::cerr << '\n' << scripts.failure() << '\n';
            return 116;
        }
    }

    player_movement.phase = ScriptActorHeartbeatPhase::render;
    player_movement.initial_heading = 0x4000U;
    player_movement.animation_mode = ScriptActorAnimationMode::walking;
    const auto player_walk_start = scripts.actor_heartbeat(player_movement);
    std::optional<ScriptActorBehaviorDecision> player_walk_seventh;
    for (std::size_t update = 0; update < 6U; ++update) {
        player_walk_seventh = scripts.actor_heartbeat(player_movement);
    }
    player_movement.animation_mode = ScriptActorAnimationMode::idle;
    player_movement.animation_direction_override = 4U;
    const auto player_reset_idle = scripts.actor_heartbeat(player_movement);
    player_movement.animation_direction_override.reset();
    player_movement.animation_mode = ScriptActorAnimationMode::attack;
    const auto player_attack_pose = scripts.actor_heartbeat(player_movement);
    player_movement.animation_mode = ScriptActorAnimationMode::walking;
    std::optional<ScriptActorBehaviorDecision> player_walk_after_attack;
    for (std::size_t update = 0; update < 7U; ++update) {
        player_walk_after_attack = scripts.actor_heartbeat(player_movement);
    }
    player_movement.phase = ScriptActorHeartbeatPhase::behavior;
    player_movement.movement_allowed = true;
    player_movement.movement_input_direction =
        MovementDirection::east;
    const auto player_behavior_after_render =
        scripts.actor_heartbeat(player_movement);
    player_movement.combat_action_available = true;
    player_movement.combat_confirm_held = true;
    player_movement.combat_input_blocked = false;
    const auto player_combat_moving =
        scripts.actor_heartbeat(player_movement);
    player_movement.player_action_delay_reset = 2;
    player_movement.movement_allowed = false;
    player_movement.movement_input_direction.reset();
    const auto player_combat_stationary =
        scripts.actor_heartbeat(player_movement);
    player_movement.player_action_delay_reset.reset();
    const auto player_combat_cooldown = scripts.actor_heartbeat(player_movement);
    player_movement.combat_input_blocked = true;
    const auto player_combat_modal_block =
        scripts.actor_heartbeat(player_movement);
    // Six updates leave the 0x280/0x1000 walk cadence just below its first
    // frame boundary. A save restore explicitly resets Lua's normalized phase;
    // the following update therefore stays on frame zero [C: 0x5FDC/0x6092].
    ScriptActorBehaviorContext restored_runner_clock{};
    restored_runner_clock.profile_id = "field_runner_k03_none00";
    restored_runner_clock.entity_kind = 3U;
    restored_runner_clock.instance_id = "restored_runner_clock";
    restored_runner_clock.spawn = true;
    restored_runner_clock.phase = ScriptActorHeartbeatPhase::render;
    restored_runner_clock.animation_mode = ScriptActorAnimationMode::walking;
    bool restored_runner_clock_updates_valid = true;
    for (std::size_t update = 0U; update < 6U; ++update) {
        const auto update_result = scripts.actor_heartbeat(
            restored_runner_clock);
        restored_runner_clock_updates_valid =
            restored_runner_clock_updates_valid && update_result.has_value() &&
            update_result->animation_id == "walk";
        restored_runner_clock.spawn = false;
    }
    restored_runner_clock.animation_clock_reset_requested = true;
    const auto restored_runner_clock_reset = scripts.actor_heartbeat(
        restored_runner_clock);
    const bool restored_runner_clock_resets =
        restored_runner_clock_updates_valid &&
        restored_runner_clock_reset.has_value() &&
        restored_runner_clock_reset->animation_frame == 0U;
    if (!expect(
            player_walk_start.has_value() &&
                player_walk_start->animation_id == "walk" &&
                player_walk_start->direction == 2U &&
                player_walk_start->animation_frame == 0U &&
                player_walk_seventh.has_value() &&
                player_walk_seventh->animation_frame == 1U &&
                player_reset_idle.has_value() &&
                player_reset_idle->animation_id == "idle" &&
                player_reset_idle->direction == 4U &&
                player_attack_pose.has_value() &&
                player_attack_pose->animation_id == "attack" &&
                player_attack_pose->animation_frame == 0U &&
                player_walk_after_attack.has_value() &&
                player_walk_after_attack->animation_frame == 1U &&
                player_behavior_after_render.has_value() &&
                player_behavior_after_render->animation_id == "walk" &&
                player_behavior_after_render->movement_heading == 0x4000U &&
                player_behavior_after_render->movement_current_heading ==
                    0x1800U &&
                player_combat_moving.has_value() &&
                player_combat_moving->combat_action_requested &&
                player_combat_stationary.has_value() &&
                !player_combat_stationary->combat_action_requested &&
                player_combat_stationary->action_delay == 1 &&
                player_combat_cooldown.has_value() &&
                !player_combat_cooldown->combat_action_requested &&
                player_combat_cooldown->action_delay == 0 &&
                player_combat_modal_block.has_value() &&
                !player_combat_modal_block->combat_action_requested &&
                restored_runner_clock_resets,
            "Lua heartbeat did not own player animation, movement, and source-gated combat cadence")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    // ROM 0xA8EA decrements the live runner's +0xDC before 0xACAE tests
    // held-A readiness. The player delay now lives in its Lua actor state;
    // completed host actions seed it through a typed reset for the next pass.
    ScriptActorBehaviorContext player_action_timing{};
    player_action_timing.profile_id = "field_runner_k03_none00";
    player_action_timing.entity_kind = 3U;
    player_action_timing.instance_id = "field_player_runner_2";
    player_action_timing.controlled_party_member_id = "party.runner.2";
    player_action_timing.is_controlled_party_actor = true;
    player_action_timing.has_live_actor_record = true;
    player_action_timing.player_action_delay_service_active = true;
    player_action_timing.combat_action_available = true;
    player_action_timing.combat_confirm_held = true;
    player_action_timing.player_combat_action_will_execute = true;
    const auto player_action_initial =
        scripts.actor_heartbeat(player_action_timing);
    player_action_timing.spawn = false;
    player_action_timing.player_action_delay_reset = 3;
    const auto player_action_reset =
        scripts.actor_heartbeat(player_action_timing);
    player_action_timing.player_action_delay_reset.reset();
    const auto player_action_tick_one =
        scripts.actor_heartbeat(player_action_timing);
    const auto player_action_tick_two =
        scripts.actor_heartbeat(player_action_timing);
    const auto player_action_ready =
        scripts.actor_heartbeat(player_action_timing);
    player_action_timing.player_action_delay_service_active = false;
    player_action_timing.player_action_delay_reset = 2;
    const auto player_action_paused =
        scripts.actor_heartbeat(player_action_timing);
    player_action_timing.player_action_delay_reset.reset();
    player_action_timing.player_action_delay_service_active = true;
    const auto player_action_resumed =
        scripts.actor_heartbeat(player_action_timing);

    ScriptActorBehaviorContext suppressed_player_delay{};
    suppressed_player_delay.profile_id = "field_runner_k03_none00";
    suppressed_player_delay.entity_kind = 3U;
    suppressed_player_delay.instance_id = "field_player_runner_1";
    suppressed_player_delay.controlled_party_member_id = "party.runner.1";
    suppressed_player_delay.is_controlled_party_actor = true;
    suppressed_player_delay.has_live_actor_record = true;
    suppressed_player_delay.player_action_delay_service_active = true;
    suppressed_player_delay.player_action_delay_only = true;
    suppressed_player_delay.initial_action_delay = 2;
    suppressed_player_delay.combat_action_available = true;
    suppressed_player_delay.combat_confirm_held = true;
    const auto suppressed_player_initial =
        scripts.actor_heartbeat(suppressed_player_delay);
    suppressed_player_delay.spawn = false;
    suppressed_player_delay.player_action_delay_reset = 4;
    const auto suppressed_player_reset =
        scripts.actor_heartbeat(suppressed_player_delay);
    suppressed_player_delay.player_action_delay_only = false;
    suppressed_player_delay.player_action_delay_reset.reset();
    const auto suppressed_player_resume =
        scripts.actor_heartbeat(suppressed_player_delay);
    if (!expect(
            player_action_initial.has_value() &&
                player_action_initial->action_delay == -1 &&
                player_action_initial->combat_action_requested &&
                player_action_reset.has_value() &&
                player_action_reset->action_delay == 2 &&
                !player_action_reset->combat_action_requested &&
                player_action_tick_one.has_value() &&
                player_action_tick_one->action_delay == 1 &&
                player_action_tick_two.has_value() &&
                player_action_tick_two->action_delay == 0 &&
                player_action_ready.has_value() &&
                player_action_ready->action_delay == -1 &&
                player_action_ready->combat_action_requested &&
                player_action_paused.has_value() &&
                player_action_paused->action_delay == 2 &&
                !player_action_paused->combat_action_requested &&
                player_action_resumed.has_value() &&
                player_action_resumed->action_delay == 1 &&
                !player_action_resumed->combat_action_requested &&
                suppressed_player_initial.has_value() &&
                suppressed_player_initial->action_delay == 1 &&
                !suppressed_player_initial->combat_action_requested &&
                suppressed_player_reset.has_value() &&
                suppressed_player_reset->action_delay == 3 &&
                !suppressed_player_reset->combat_action_requested &&
                suppressed_player_resume.has_value() &&
                suppressed_player_resume->action_delay == 2 &&
                !suppressed_player_resume->combat_action_requested,
            "Lua player action-delay ownership lost source pass cadence")) {
        std::cerr << scripts.failure() << '\n';
        return 117;
    }

    // ROM 0xAD86/0xAE6E: a no-link +0xA2 still enters 0x1033E at 0xAEB4;
    // only a linked target runs the line probe. The old no-target expectation
    // was wrong because 0xAE7E branches directly to 0xAEB4 [C].
    auto player_cast = player_movement;
    player_cast.combat_input_blocked = false;
    player_cast.combat_confirm_held = true;
    player_cast.player_spell_available = true;
    player_cast.player_spell_code = 1U;
    player_cast.source_record_slot = 0U;
    player_cast.combatant = spell_caster;
    player_cast.ai_target_candidates.clear();
    player_cast.ai_random_bound =
        [](const std::uint16_t bound) -> std::optional<std::uint16_t> {
            return bound == 0U ? std::nullopt
                               : std::optional<std::uint16_t>{0U};
        };
    // ROM 0xAE6E: FFE186 == 3 returns before the cast (0xAF7C pose only).
    auto player_cast_scene3 = player_cast;
    player_cast_scene3.world_scene_state = 3U;
    const auto player_cast_suppressed =
        scripts.actor_heartbeat(player_cast_scene3);
    if (!expect(player_cast_suppressed.has_value() &&
                    player_cast_suppressed->source_action_dispatch ==
                        std::optional<std::string>{"player_spell_suppressed"} &&
                    !player_cast_suppressed->spell_action_resolution
                         .has_value(),
                "Lua player spell ignored the 0xAE6E FFE186 gate")) {
        std::cerr << scripts.failure() << '\n';
        return 108;
    }
    const auto player_cast_no_target = scripts.actor_heartbeat(player_cast);
    auto player_barrier_cast = player_cast;
    player_barrier_cast.instance_id = "field_player_barrier_test";
    player_barrier_cast.player_spell_available = false;
    player_barrier_cast.spawn = true;
    const auto player_barrier_warmup =
        scripts.actor_heartbeat(player_barrier_cast);
    player_barrier_cast.spawn = false;
    player_barrier_cast.player_spell_available = true;
    player_barrier_cast.player_spell_code = 7U;
    player_barrier_cast.ai_random_bound =
        [roll = 0U](const std::uint16_t bound) mutable
            -> std::optional<std::uint16_t> {
            if (bound != 6U) {
                return std::nullopt;
            }
            return roll++ % 2U == 0U ? 5U : 0U;
        };
    const auto player_barrier_no_target =
        scripts.actor_heartbeat(player_barrier_cast);
    ScriptActorTargetCandidate cast_target{};
    cast_target.id = "field_actor_slot_3";
    cast_target.world_x = 0x0040U;
    cast_target.world_y = 0x0040U;
    cast_target.service_flags = 0x01U;
    cast_target.world_activity_actor = true;
    cast_target.source_record_slot = 3U;
    cast_target.combatant = spell_target;
    cast_target.combatant->record_type = 7U;
    player_cast.ai_target_candidates.push_back(cast_target);
    player_cast.action_line_clear =
        [](std::uint16_t, std::uint16_t) { return false; };
    const auto player_cast_blocked = scripts.actor_heartbeat(player_cast);
    player_cast.action_line_clear =
        [](std::uint16_t, std::uint16_t) { return true; };
    const auto player_cast_resolved = scripts.actor_heartbeat(player_cast);
    if (!expect(
            player_cast_no_target.has_value() &&
                player_cast_no_target->source_action_dispatch ==
                    std::optional<std::string>{"player_spell"} &&
                player_cast_no_target->spell_action_resolution.has_value() &&
                player_cast_no_target->spell_action_resolution->untargeted &&
                player_cast_no_target->spell_action_resolution->roll_attempted &&
                player_cast_no_target->spell_action_resolution->difficulty ==
                    std::optional<std::uint8_t>{6U} &&
                player_cast_no_target->spell_action_resolution->target_record_slot ==
                    0U &&
                player_cast_no_target->spell_action_resolution->target_record_type ==
                    7U &&
                player_cast_no_target->spell_action_resolution->target_id.empty() &&
                !player_cast_no_target->spell_action_resolution->effect_started &&
                player_barrier_warmup.has_value() &&
                player_barrier_no_target.has_value() &&
                player_barrier_no_target->spell_action_resolution.has_value() &&
                player_barrier_no_target->spell_action_resolution->untargeted &&
                player_barrier_no_target->spell_action_resolution->successes >
                    0U &&
                player_barrier_no_target->spell_action_resolution->difficulty ==
                    std::optional<std::uint8_t>{6U} &&
                player_barrier_no_target->spell_action_resolution->field_effect_kind ==
                    ScriptActorSpellFieldEffectKind::field_barrier &&
                player_barrier_no_target->spell_action_resolution->effect_started &&
                player_barrier_no_target->spell_action_resolution->spell_effect_slot ==
                    std::optional<std::uint8_t>{0U} &&
                player_barrier_no_target->audio_event ==
                    std::optional<std::uint16_t>{0x003BU} &&
                player_cast_blocked.has_value() &&
                player_cast_blocked->source_action_dispatch ==
                    std::optional<std::string>{"player_spell_blocked"} &&
                !player_cast_blocked->spell_action_resolution.has_value() &&
                player_cast_resolved.has_value() &&
                player_cast_resolved->source_action_dispatch ==
                    std::optional<std::string>{"player_spell"} &&
                player_cast_resolved->spell_action_resolution.has_value() &&
                player_cast_resolved->spell_action_resolution->spell_id ==
                    "flame_dart" &&
                player_cast_resolved->spell_action_resolution->target_id ==
                    "field_actor_slot_3",
            "Lua player spell did not resolve the no-link roll/0x49A2 barrier split")) {
        std::cerr << scripts.failure() << '\n';
        return 106;
    }

    // ROM 0xAD86/0xB1DC: an empty +0x57 swings (0x4C); within 0x200 of the
    // selected target 0x55C76 resolves and the 0x4D/0x4E cue follows.
    auto player_strike = player_cast;
    player_strike.player_spell_available = false;
    player_strike.player_spell_code = 0U;
    player_strike.player_melee_available = true;
    player_strike.entity_kind = 0x03U;
    player_strike.ai_target_candidates.front().distance = 0x0300U;
    const auto player_strike_miss = scripts.actor_heartbeat(player_strike);
    player_strike.ai_target_candidates.front().distance = 0x0100U;
    player_strike.ai_target_candidates.front().heading = 0x4000U;
    const auto player_strike_hit = scripts.actor_heartbeat(player_strike);
    // ROM 0x15C58: a record with +0x10 bit 6 set is never in range.
    player_strike.ai_target_candidates.front().service_flags = 0x41U;
    const auto player_strike_dead = scripts.actor_heartbeat(player_strike);
    player_strike.ai_target_candidates.front().service_flags = 0x01U;
    auto player_strike_render = player_strike;
    player_strike_render.phase = ScriptActorHeartbeatPhase::render;
    player_strike_render.animation_mode = ScriptActorAnimationMode::strike;
    player_strike_render.animation_direction_override = 2U;
    std::optional<ScriptActorBehaviorDecision> strike_frame_zero;
    std::optional<ScriptActorBehaviorDecision> strike_frame_one;
    for (std::size_t pass = 0U; pass < 12U; ++pass) {
        const auto pose = scripts.actor_heartbeat(player_strike_render);
        if (pass == 0U) {
            strike_frame_zero = pose;
        }
        strike_frame_one = pose;
    }
    player_strike_render.animation_mode = ScriptActorAnimationMode::cast;
    const auto cast_pose = scripts.actor_heartbeat(player_strike_render);
    // The semantic runner-down clip holds its last entry.
    player_strike_render.animation_mode = ScriptActorAnimationMode::runner_down;
    std::optional<ScriptActorBehaviorDecision> down_first;
    std::optional<ScriptActorBehaviorDecision> down_last;
    for (std::size_t pass = 0U; pass < 80U; ++pass) {
        const auto pose = scripts.actor_heartbeat(player_strike_render);
        if (pass == 0U) {
            down_first = pose;
        }
        down_last = pose;
    }
    if (!expect(
            down_first.has_value() &&
                down_first->animation_id == "runner_down" &&
                down_first->animation_frame == 0U &&
                down_first->direction == 2U &&
                down_last.has_value() && down_last->animation_frame == 7U,
            "Lua runner_down did not follow the 0xB330 C0B2 list")) {
        std::cerr << scripts.failure() << '\n';
        return 108;
    }
    // The imported C072 clip advances after its authored update duration and
    // holds frame 1. ROM provenance is list 0x77F8 and threshold 0x1000 [C].
    player_strike_render.animation_mode = ScriptActorAnimationMode::runner_hurt;
    std::optional<ScriptActorBehaviorDecision> hurt_first;
    std::optional<ScriptActorBehaviorDecision> hurt_second;
    std::optional<ScriptActorBehaviorDecision> hurt_held;
    for (std::size_t pass = 0U; pass < 24U; ++pass) {
        const auto pose = scripts.actor_heartbeat(player_strike_render);
        if (pass == 0U) {
            hurt_first = pose;
        }
        if (pass == 5U) {
            hurt_second = pose;
        }
        hurt_held = pose;
    }
    if (!expect(
            hurt_first.has_value() &&
                hurt_first->animation_id == "runner_hurt" &&
                hurt_first->animation_frame == 0U &&
                hurt_first->direction == 2U &&
                hurt_second.has_value() &&
                hurt_second->animation_frame == 1U &&
                hurt_held.has_value() && hurt_held->animation_frame == 1U,
            "Lua runner_hurt did not follow the two-frame 0xAFF2 C072 list")) {
        std::cerr << scripts.failure() << '\n';
        return 109;
    }
    if (!expect(
            player_strike_dead.has_value() &&
                player_strike_dead->source_action_dispatch ==
                    std::optional<std::string>{"player_melee"} &&
                player_strike_hit.has_value() &&
                player_strike_hit->strike_heading ==
                    std::optional<std::uint16_t>{0x4000U} &&
                strike_frame_zero.has_value() &&
                strike_frame_zero->animation_id == "strike" &&
                strike_frame_zero->animation_frame == 0U &&
                strike_frame_zero->direction == 2U &&
                !strike_frame_zero->strike_heading.has_value() &&
                strike_frame_one.has_value() &&
                strike_frame_one->animation_frame == 1U &&
                cast_pose.has_value() && cast_pose->animation_id == "cast" &&
                cast_pose->direction == 2U,
            "Lua player strike did not follow 0x15C58 flags or the C0A2 pose")) {
        std::cerr << scripts.failure() << '\n';
        return 108;
    }
    if (!expect(
            player_strike_miss.has_value() &&
                player_strike_miss->source_action_dispatch ==
                    std::optional<std::string>{"player_melee"} &&
                player_strike_miss->audio_event ==
                    std::optional<std::uint16_t>{0x004CU} &&
                !player_strike_miss->target_heading_audio_event.has_value() &&
                !player_strike_miss->combat_meter_update.has_value() &&
                player_strike_hit.has_value() &&
                player_strike_hit->source_action_dispatch ==
                    std::optional<std::string>{"player_melee_hit"} &&
                player_strike_hit->audio_event ==
                    std::optional<std::uint16_t>{0x004CU} &&
                player_strike_hit->target_heading_audio_event.has_value(),
            "Lua player strike did not follow the 0xB1DC range gate")) {
        std::cerr << scripts.failure() << '\n';
        return 107;
    }

    // ROM 0xB29E requests the child only when 0x55C76 changes a defender
    // meter. Exercise that Lua decision through the C++ binding, allocate its
    // typed FF0B00 child, then follow all five 0x7330 frames and AC4E retirement [C].
    auto changed_player_strike = player_strike;
    changed_player_strike.combatant = attacker_facts;
    auto& changed_strike_target =
        changed_player_strike.ai_target_candidates.front();
    changed_strike_target.id = "party.runner.0";
    changed_strike_target.source_record_slot = 0U;
    changed_strike_target.world_activity_actor = false;
    changed_strike_target.combatant = target_facts;
    changed_player_strike.ai_random_bound =
        [roll = 0U](const std::uint16_t bound) mutable
            -> std::optional<std::uint16_t> {
        if (bound != 6U) {
            return std::nullopt;
        }
        return roll++ % 2U == 0U ? 5U : 0U;
    };
    const auto changed_strike_decision =
        scripts.actor_heartbeat(changed_player_strike);
    if (!expect(
            changed_strike_decision.has_value() &&
                changed_strike_decision->combat_meter_update.has_value() &&
                changed_strike_decision->combat_meter_update->changed &&
                changed_strike_decision->hit_spark_spawn_request.has_value() &&
                changed_strike_decision->hit_spark_spawn_request->target_id ==
                    changed_strike_decision->combat_meter_update->target_id,
            "a changed player-strike meter did not request its hit spark")) {
        std::cerr << scripts.failure() << '\n';
        return 111;
    }
    std::array<AuxiliaryEntitySlot, 6> hit_spark_slots{};
    auto hit_spark = spawn_reaction_auxiliary_child(
        hit_spark_slots,
        changed_strike_decision->hit_spark_spawn_request->world_x,
        changed_strike_decision->hit_spark_spawn_request->world_y);
    if (!expect(
            hit_spark.has_value() && hit_spark->active &&
                hit_spark->slot == 9U && hit_spark->entity_kind == 1U &&
                hit_spark->animation_selector == 4 &&
                hit_spark->palette_attributes == 0x2000U &&
                hit_spark->world_x ==
                    changed_strike_decision->hit_spark_spawn_request->world_x &&
                hit_spark->world_y == static_cast<std::uint16_t>(
                    changed_strike_decision->hit_spark_spawn_request->world_y +
                    0x0010U),
            "the player hit did not allocate the ROM child record")) {
        std::cerr << scripts.failure() << '\n';
        return 112;
    }
    auto spark_context = actor_context(
        "field_hit_spark", "field_hit_spark_slot_9", 1U,
        ScriptActorActionKind::none, 0U, 0U, true);
    spark_context.initial_heading = 0x2000U;
    spark_context.phase = ScriptActorHeartbeatPhase::render;
    std::array<std::size_t, 5> hit_spark_frame_passes{};
    std::optional<ScriptActorBehaviorDecision> hit_spark_last_frame;
    for (std::size_t pass = 0U; pass < 20U; ++pass) {
        hit_spark_last_frame = scripts.actor_heartbeat(spark_context);
        if (!hit_spark_last_frame.has_value() ||
            hit_spark_last_frame->animation_id != "hit_spark" ||
            hit_spark_last_frame->animation_frame >=
                hit_spark_frame_passes.size()) {
            std::cerr << scripts.failure() << '\n';
            return 113;
        }
        ++hit_spark_frame_passes[hit_spark_last_frame->animation_frame];
        spark_context.spawn = false;
    }
    const std::array<std::size_t, 5> expected_hit_spark_frame_passes{
        3U, 4U, 4U, 4U, 5U};
    if (!expect(
            hit_spark_frame_passes == expected_hit_spark_frame_passes &&
                hit_spark_last_frame.has_value() &&
                hit_spark_last_frame->animation_frame == 4U &&
                hit_spark_last_frame->animation_complete,
            "the hit spark did not follow its five ROM frames and 20-pass life")) {
        std::cerr << scripts.failure() << '\n';
        return 114;
    }
    spark_context.phase = ScriptActorHeartbeatPhase::behavior;
    const auto hit_spark_retire_decision = scripts.actor_heartbeat(spark_context);
    // ROM 0x600E's terminal selector bit is now an adapter detail: Lua reports
    // completion, and the host maps it onto the auxiliary record here.
    if (hit_spark.has_value() && hit_spark_retire_decision.has_value() &&
        hit_spark_retire_decision->animation_complete) {
        hit_spark->animation_selector = static_cast<std::int16_t>(0x8004U);
    }
    const bool hit_spark_retired = hit_spark.has_value() &&
        hit_spark_retire_decision.has_value() &&
        hit_spark_retire_decision->hit_spark_retired &&
        hit_spark_retire_decision->animation_complete &&
        retire_auxiliary_child(
            hit_spark_slots[static_cast<std::size_t>(hit_spark->slot - 9U)],
            *hit_spark);
    if (!expect(hit_spark_retired && !hit_spark_slots[0].active,
                "0xAC4E did not clear the finished hit-spark child")) {
        std::cerr << scripts.failure() << '\n';
        return 115;
    }

    auto projectile_context = actor_context(
        "weapon_projectile", "field_weapon_slot_9", 3U,
        ScriptActorActionKind::none, 0U, 0U, true);
    projectile_context.phase = ScriptActorHeartbeatPhase::render;
    projectile_context.projectile_animation =
        ScriptActorProjectileAnimation{3U};
    const auto projectile_frame_zero =
        scripts.actor_heartbeat(projectile_context);
    projectile_context.spawn = false;
    const auto projectile_frame_one =
        scripts.actor_heartbeat(projectile_context);
    const auto projectile_frame_two =
        scripts.actor_heartbeat(projectile_context);
    const auto projectile_terminal =
        scripts.actor_heartbeat(projectile_context);
    if (!expect(
            projectile_frame_zero.has_value() &&
                projectile_frame_zero->package_id ==
                    "combat.weapon_projectile" &&
                projectile_frame_zero->animation_id == "projectile" &&
                projectile_frame_zero->animation_frame == 0U &&
                !projectile_frame_zero->animation_complete &&
                projectile_frame_one.has_value() &&
                projectile_frame_one->animation_frame == 1U &&
                projectile_frame_two.has_value() &&
                projectile_frame_two->animation_frame == 2U &&
                projectile_terminal.has_value() &&
                projectile_terminal->animation_frame == 2U &&
                projectile_terminal->animation_complete,
            "Lua projectile render heartbeat did not follow the finite ROM animation list")) {
        std::cerr << scripts.failure() << '\n';
        return 19;
    }

    auto special_projectile_context = actor_context(
        "weapon_projectile", "field_weapon_slot_10", 3U,
        ScriptActorActionKind::none, 0U, 0U, true);
    special_projectile_context.phase = ScriptActorHeartbeatPhase::render;
    special_projectile_context.projectile_animation =
        ScriptActorProjectileAnimation{11U};
    auto special_projectile_frame =
        scripts.actor_heartbeat(special_projectile_context);
    if (!special_projectile_frame.has_value() ||
        special_projectile_frame->animation_frame != 0U ||
        special_projectile_frame->animation_complete) {
        std::cerr << "Lua special projectile render heartbeat did not start at frame 0\n";
        return 20;
    }
    special_projectile_context.spawn = false;
    constexpr std::array<std::uint16_t, 19> expected_special_frames{
        1U, 2U, 3U, 4U, 4U, 4U, 4U, 4U, 5U, 6U,
        7U, 8U, 9U, 9U, 9U, 9U, 9U, 10U, 10U};
    for (std::size_t tick = 0U; tick < expected_special_frames.size(); ++tick) {
        special_projectile_frame =
            scripts.actor_heartbeat(special_projectile_context);
        const bool terminal = tick + 1U == expected_special_frames.size();
        const auto expected_frame = expected_special_frames[tick];
        if (!special_projectile_frame.has_value() ||
            special_projectile_frame->animation_frame !=
                expected_frame ||
            special_projectile_frame->animation_complete != terminal) {
            std::cerr << "Lua special projectile render heartbeat did not follow the finite 0x800B list at frame "
                      << tick + 1U << '\n';
            return 20;
        }
    }

    const auto projectile_behavior_context = [&actor_context](
                                                  const std::string_view actor_id,
                                                  const ScriptActorProjectileMovement movement) {
        auto context = actor_context(
            "weapon_projectile", actor_id, 3U,
            ScriptActorActionKind::none, 0U, 0U, true);
        context.phase = ScriptActorHeartbeatPhase::behavior;
        context.projectile_animation = ScriptActorProjectileAnimation{3U};
        context.projectile_movement = movement;
        return context;
    };

    // ROM 0x15646 spawns the grenade and 0x15390 advances it independently
    // of firearm attack rolls. Exercise the typed Lua lifetime through the
    // fuse, travel, finite blast animation, and area damage result bridge.
    ScriptActorProjectileMovement throwable_movement{};
    throwable_movement.role = ScriptActorProjectileRole::primary;
    throwable_movement.phase = ScriptActorProjectilePhase::flying;
    throwable_movement.position = {5000.0, 5000.0};
    throwable_movement.bearing_degrees = 90.0;
    throwable_movement.remaining_flight_range = 21.0 * 96.0;
    throwable_movement.burst_origin = {5000.0, 5000.0};
    throwable_movement.attack_successes = 2U;
    auto throwable_context = projectile_behavior_context(
        "field_weapon_slot_throwable_test", throwable_movement);
    throwable_context.spawn = true;
    throwable_context.throwable_action =
        ScriptThrowableActionFacts{"frag", 2U};
    throwable_context.ai_random_bound =
        [](const std::uint16_t bound)
            -> std::optional<std::uint16_t> {
        return bound == 0U ? std::nullopt
                           : std::optional<std::uint16_t>{0U};
    };
    throwable_context.projectile_terrain_probe =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileTerrainSample{false, true, false};
        };
    throwable_context.projectile_collision_search =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileCollisionSearchResult{};
        };
    ScriptCombatantFacts throwable_victim{};
    throwable_victim.record_type = 0U;
    throwable_victim.source_flags = 0x01U;
    throwable_victim.physical_meter = 10U;
    throwable_victim.mental_meter = 10U;
    throwable_victim.attributes.body = 2U;
    throwable_victim.attributes.quickness = 2U;
    throwable_victim.attributes.intelligence = 2U;
    throwable_victim.attributes.willpower = 2U;
    throwable_context.projectile_combat_targets.push_back(
        ScriptProjectileCombatTarget{
            "party.runner.0", 0U, throwable_victim, 5000U, 5000U, true});
    auto throwable_step = scripts.actor_heartbeat(throwable_context);
    if (!throwable_step.has_value() ||
        !throwable_step->projectile_movement.has_value() ||
        throwable_step->projectile_movement->state.phase !=
            ScriptActorProjectilePhase::flying) {
        std::cerr << scripts.failure() << '\n';
        return 116;
    }
    throwable_context.spawn = false;
    for (std::size_t pass = 1U; pass < 200U; ++pass) {
        throwable_context.projectile_movement =
            throwable_step->projectile_movement->state;
        throwable_step = scripts.actor_heartbeat(throwable_context);
        if (!throwable_step.has_value() ||
            !throwable_step->projectile_movement.has_value()) {
            std::cerr << scripts.failure() << '\n';
            return 116;
        }
    }
    const bool throwable_started_blast =
        throwable_step->projectile_movement->state.phase ==
            ScriptActorProjectilePhase::awaiting_animation &&
        throwable_step->projectile_movement->state.animation_action ==
            ScriptActorProjectileAnimationAction::restart &&
        throwable_step->audio_event == 0x002CU;
    throwable_context.phase = ScriptActorHeartbeatPhase::render;
    throwable_context.projectile_movement.reset();
    auto throwable_animation = scripts.actor_heartbeat(throwable_context);
    for (std::size_t frame = 0U; frame < 2U; ++frame) {
        throwable_animation = scripts.actor_heartbeat(throwable_context);
    }
    throwable_animation = scripts.actor_heartbeat(throwable_context);
    throwable_context.phase = ScriptActorHeartbeatPhase::behavior;
    throwable_context.projectile_movement =
        throwable_step->projectile_movement->state;
    throwable_context.projectile_combat_targets.front().world_x =
        static_cast<std::uint16_t>(
            throwable_context.projectile_movement->position.x);
    throwable_context.projectile_combat_targets.front().world_y =
        static_cast<std::uint16_t>(
            throwable_context.projectile_movement->position.y);
    throwable_context.projectile_movement->animation_finished =
        throwable_animation.has_value() &&
        throwable_animation->animation_complete;
    throwable_step = scripts.actor_heartbeat(throwable_context);
    if (!expect(
            throwable_started_blast && throwable_animation.has_value() &&
                throwable_animation->animation_complete &&
                throwable_step.has_value() &&
                throwable_step->projectile_movement.has_value() &&
                throwable_step->projectile_movement->state.phase ==
                    ScriptActorProjectilePhase::inactive &&
                throwable_step->combat_meter_updates.size() == 1U &&
                throwable_step->combat_meter_updates.front().target_id ==
                    "party.runner.0" &&
                throwable_step->combat_meter_updates.front().physical_meter ==
                    2U &&
                throwable_step->combat_meter_updates.front().mental_meter ==
                    10U,
            "Lua throwable heartbeat did not finish its blast and return the source-linked area damage update")) {
        std::cerr << scripts.failure() << '\n';
        return 116;
    }

    ScriptActorProjectileMovement moving_projectile{};
    moving_projectile.role = ScriptActorProjectileRole::primary;
    moving_projectile.phase = ScriptActorProjectilePhase::flying;
    moving_projectile.position = {10.0, 20.0};
    moving_projectile.bearing_degrees = 90.0;
    moving_projectile.remaining_flight_range = 21.0 * 96.0;
    std::vector<std::uint16_t> projectile_terrain_x;
    std::uint32_t projectile_collision_count = 0U;
    auto moving_projectile_context = projectile_behavior_context(
        "field_weapon_slot_move", moving_projectile);
    const auto expected_projectile_velocity = [](const double bearing) {
        constexpr double kPi = 3.14159265358979323846;
        const auto radians = bearing * kPi / 180.0;
        return ScriptActorProjectileVector{
            96.0 * std::sin(radians), -96.0 * std::cos(radians)};
    };
    moving_projectile_context.projectile_terrain_probe =
        [&projectile_terrain_x](const std::uint16_t x,
                                const std::uint16_t) {
            projectile_terrain_x.push_back(x);
            return ScriptProjectileTerrainSample{false, true, false};
        };
    moving_projectile_context.projectile_collision_search =
        [&projectile_collision_count](const std::uint16_t,
                                      const std::uint16_t) {
            ++projectile_collision_count;
            return ScriptProjectileCollisionSearchResult{};
        };
    const auto moving_projectile_step =
        scripts.actor_heartbeat(moving_projectile_context);
    if (!expect(
            moving_projectile_step.has_value() &&
                moving_projectile_step->projectile_movement.has_value() &&
                projectile_terrain_x ==
                    std::vector<std::uint16_t>{106U, 202U, 298U, 394U} &&
                projectile_collision_count == 4U &&
                moving_projectile_step->projectile_movement->state.position.x ==
                    394.0 &&
                std::abs(moving_projectile_step->projectile_movement->state.remaining_flight_range -
                    17.0 * 96.0) < 1.0e-9 &&
                moving_projectile_step->projectile_movement->state.phase ==
                    ScriptActorProjectilePhase::flying &&
                moving_projectile_step->projectile_movement->outcome ==
                    ScriptActorProjectileOutcome::none &&
                !moving_projectile_step->audio_event.has_value(),
            "Lua projectile behavior did not execute four ordered terrain/collision probes")) {
        std::cerr << scripts.failure() << '\n';
        return 21;
    }

    auto outside_projectile = moving_projectile;
    // ROM 0x14F54..0x14F60 takes the blocking branch before decrementing
    // the travel budget at 0x14F64.
    outside_projectile.remaining_flight_range = 8.0 * 96.0;
    auto outside_projectile_context = projectile_behavior_context(
        "field_weapon_slot_outside", outside_projectile);
    std::uint32_t outside_collision_count = 0U;
    outside_projectile_context.projectile_terrain_probe =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileTerrainSample{true, false, true};
        };
    outside_projectile_context.projectile_collision_search =
        [&outside_collision_count](const std::uint16_t,
                                   const std::uint16_t) {
            ++outside_collision_count;
            return ScriptProjectileCollisionSearchResult{};
        };
    const auto outside_projectile_step =
        scripts.actor_heartbeat(outside_projectile_context);
    if (!expect(
            outside_projectile_step.has_value() &&
                outside_projectile_step->projectile_movement.has_value() &&
                outside_projectile_step->projectile_movement->state.impact_occurred &&
                outside_projectile_step->projectile_movement->state.phase ==
                    ScriptActorProjectilePhase::inactive &&
                outside_projectile_step->projectile_movement->state.animation_action ==
                    ScriptActorProjectileAnimationAction::stop &&
                outside_projectile_step->projectile_movement->state.velocity.x ==
                    0.0 &&
                std::abs(outside_projectile_step->projectile_movement->state.remaining_flight_range -
                    8.0 * 96.0) < 1.0e-9 &&
                outside_projectile_step->projectile_movement->outcome ==
                    ScriptActorProjectileOutcome::retired &&
                outside_collision_count == 0U &&
                outside_projectile_step->audio_event == 0x003CU,
            "Lua projectile terminal branch did not clear outside state and request sound 0x3C")) {
        std::cerr << scripts.failure() << '\n';
        return 22;
    }

    auto exhausted_projectile = moving_projectile;
    exhausted_projectile.remaining_flight_range = 96.0;
    auto exhausted_projectile_context = projectile_behavior_context(
        "field_weapon_slot_exhausted", exhausted_projectile);
    std::uint32_t exhausted_collision_count = 0U;
    exhausted_projectile_context.projectile_terrain_probe =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileTerrainSample{false, true, false};
        };
    exhausted_projectile_context.projectile_collision_search =
        [&exhausted_collision_count](const std::uint16_t,
                                    const std::uint16_t) {
            ++exhausted_collision_count;
            return ScriptProjectileCollisionSearchResult{};
        };
    const auto exhausted_projectile_step =
        scripts.actor_heartbeat(exhausted_projectile_context);
    if (!expect(
            exhausted_projectile_step.has_value() &&
                exhausted_projectile_step->projectile_movement.has_value() &&
                exhausted_projectile_step->projectile_movement->state.remaining_flight_range ==
                    96.0 &&
                exhausted_projectile_step->projectile_movement->state.phase ==
                    ScriptActorProjectilePhase::awaiting_animation &&
                exhausted_projectile_step->projectile_movement->outcome ==
                    ScriptActorProjectileOutcome::stopped &&
                exhausted_projectile_step->audio_event == 0x003CU &&
                exhausted_collision_count == 0U,
            "Lua projectile retry exhaustion did not stop before collision search")) {
        std::cerr << scripts.failure() << '\n';
        return 23;
    }

    auto hit_projectile = moving_projectile;
    hit_projectile.position.x = 10.0 + 123.0 / 65536.0;
    auto hit_projectile_context = projectile_behavior_context(
        "field_weapon_slot_hit", hit_projectile);
    hit_projectile_context.projectile_terrain_probe =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileTerrainSample{false, true, false};
        };
    hit_projectile_context.projectile_collision_search =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileCollisionSearchResult{
                ScriptProjectileContactKind::target_hit,
                ScriptActorProjectileVector{45.0, 77.0},
                std::string{"field_scene_2_encounter_1_actor_0"}};
        };
    const auto hit_projectile_step =
        scripts.actor_heartbeat(hit_projectile_context);
    if (!expect(
            hit_projectile_step.has_value() &&
                hit_projectile_step->projectile_movement.has_value() &&
                hit_projectile_step->projectile_movement->outcome ==
                    ScriptActorProjectileOutcome::hit_resolution_pending &&
                hit_projectile_step->projectile_movement->state.hit_target_id ==
                    "field_scene_2_encounter_1_actor_0" &&
                std::abs(hit_projectile_step->projectile_movement->state.position.x -
                    (45.0 + 123.0 / 65536.0)) < 1.0e-9 &&
                hit_projectile_step->audio_event == 0x003CU,
            "Lua projectile hit branch did not preserve fractional coordinates and request hit audio")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }

    auto source_weapon_hit = moving_projectile;
    source_weapon_hit.attack_successes = 0U;
    auto source_weapon_hit_context = projectile_behavior_context(
        "field_weapon_slot_combat_hit", source_weapon_hit);
    source_weapon_hit_context.projectile_action =
        ScriptWeaponActionId::warhawk;
    source_weapon_hit_context.projectile_attack_seed_pending = true;
    ScriptCombatantFacts shooter_facts{};
    shooter_facts.record_type = 0U;
    shooter_facts.source_flags = 0x01U;
    shooter_facts.physical_meter = 8U;
    shooter_facts.mental_meter = 8U;
    shooter_facts.attributes.body = 4U;
    shooter_facts.attributes.quickness = 4U;
    shooter_facts.attributes.intelligence = 4U;
    shooter_facts.attributes.willpower = 4U;
    shooter_facts.skills.firearms = 10U;
    shooter_facts.skills.pistols = 10U;
    shooter_facts.skills.smgs = 10U;
    shooter_facts.skills.shotguns = 10U;
    source_weapon_hit_context.combatant = shooter_facts;
    auto spawn_roll_context = source_weapon_hit_context;
    spawn_roll_context.instance_id = "field_weapon_slot_spawn_roll";
    spawn_roll_context.spawn = true;
    spawn_roll_context.projectile_attack_seed_only = true;
    spawn_roll_context.ai_random_bound =
        [](const std::uint16_t bound)
            -> std::optional<std::uint16_t> {
        return bound == 0U ? std::nullopt
                           : std::optional<std::uint16_t>{0U};
    };
    spawn_roll_context.projectile_terrain_probe =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileTerrainSample{false, true, false};
        };
    spawn_roll_context.projectile_collision_search =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileCollisionSearchResult{};
        };
    const auto spawn_roll = scripts.actor_heartbeat(spawn_roll_context);
    if (!expect(
            spawn_roll.has_value() &&
                spawn_roll->projectile_attack_successes.has_value() &&
                !spawn_roll->projectile_movement.has_value(),
            "Lua spawn-time attack roll did not return a stored result without advancing the projectile")) {
        std::cerr << scripts.failure() << '\n';
        return 61;
    }
    ScriptCombatantFacts victim_facts{};
    victim_facts.record_type = 3U;
    victim_facts.physical_meter = 8U;
    victim_facts.mental_meter = 8U;
    victim_facts.attributes.body = 4U;
    victim_facts.attributes.quickness = 4U;
    victim_facts.attributes.intelligence = 4U;
    victim_facts.attributes.willpower = 4U;
    const auto make_encounter_reaction_context =
        [&actor_context](const std::string_view actor_id) {
        auto context = actor_context(
            "hell_hound_k0c_none00", actor_id, 12U,
            ScriptActorActionKind::none, 0U, 0U, true);
        context.dynamic_world_encounter_actor = true;
        set_actor_facts_from_fixture_record(context, 0x25U);
        return context;
    };
    const auto configure_encounter_movement = [](
        ScriptActorBehaviorContext& context,
        const std::uint16_t target_distance) {
        context.movement_allowed = true;
        context.movement_services_available = true;
        context.movement_state.position_x = 0x1800U;
        context.movement_state.position_y = 0x1800U;
        context.movement_state.heading = 0U;
        context.movement_state.animation_heading = 0U;
        context.movement_state.route_flags = 0x03U;
        context.movement_default_step_distance = 18;
        context.movement_collision =
            [](const std::uint16_t, const std::uint16_t) {
                return ScriptMovementCollisionResult{0, 0U};
            };
        context.movement_source_cell_clear =
            [](const std::uint16_t, const std::uint16_t) { return false; };
        context.movement_route_lookup =
            [](const std::uint16_t) { return ScriptMovementRouteFacts{}; };
        context.movement_collision_recovery =
            [](const std::uint16_t, const std::uint16_t,
               const std::int16_t, const std::uint8_t) {
                return ScriptMovementCollisionRecoveryResult{false, 0U};
            };
        context.ai_random_bound =
            [](const std::uint16_t bound)
                -> std::optional<std::uint16_t> {
            return bound == 0U ? std::nullopt
                               : std::optional<std::uint16_t>{0U};
        };
        context.ai_target_candidates.push_back(
            ScriptActorTargetCandidate{
                "party.runner.0", 0x1800U, 0x1800U, 0x2000U,
                target_distance, 0x01U, 0U, 0U, 0U, true, false,
                target_distance,
                static_cast<std::uint16_t>(target_distance * 2U),
                target_distance,
                static_cast<std::uint16_t>(target_distance * 2U)});
    };
    const auto finish_encounter_entry = [&scripts](
                                            ScriptActorBehaviorContext& context) {
        context.spawn = false;
        context.phase = ScriptActorHeartbeatPhase::behavior;
        auto decision = scripts.actor_heartbeat(context);
        if (!decision.has_value()) {
            return false;
        }
        context.actor_facts = decision->actor_facts;
        for (std::uint16_t pass = 0U;
             pass < 128U && !decision->transition_complete; ++pass) {
            context.phase = ScriptActorHeartbeatPhase::render;
            const auto render_decision = scripts.actor_heartbeat(context);
            if (!render_decision.has_value()) {
                return false;
            }
            context.actor_facts = render_decision->actor_facts;
            context.phase = ScriptActorHeartbeatPhase::behavior;
            decision = scripts.actor_heartbeat(context);
            if (!decision.has_value()) {
                return false;
            }
            context.actor_facts = decision->actor_facts;
        }
        context.phase = ScriptActorHeartbeatPhase::behavior;
        return decision->transition_complete;
    };
    const auto prime_encounter_movement = [&scripts](
                                               ScriptActorBehaviorContext& context) {
        context.spawn = false;
        for (std::uint16_t pass = 0U; pass < 256U; ++pass) {
            context.phase = ScriptActorHeartbeatPhase::behavior;
            const auto behavior = scripts.actor_heartbeat(context);
            if (!behavior.has_value()) {
                return false;
            }
            context.actor_facts = behavior->actor_facts;
            if (behavior->movement_step.has_value()) {
                context.movement_state = behavior->movement_step->state;
                return true;
            }
            context.phase = ScriptActorHeartbeatPhase::render;
            const auto render = scripts.actor_heartbeat(context);
            if (!render.has_value()) {
                return false;
            }
            context.actor_facts = render->actor_facts;
        }
        return false;
    };

    // Exercise the typed source-cell corridor binding through both candidate
    // planning and queued-route validation. The synthetic wall isolates the
    // host/Lua boundary; an independent GPGX route capture remains unavailable.
    auto obstruction_route_actor = make_encounter_reaction_context(
        "field_scene_2_encounter_obstruction_route_binding");
    obstruction_route_actor.initial_heading = 0x2000U;
    obstruction_route_actor.world_activity_active = false;
    configure_encounter_movement(obstruction_route_actor, 0x0700U);
    auto& obstruction_target =
        obstruction_route_actor.ai_target_candidates.front();
    obstruction_target.world_x = 0x3000U;
    obstruction_target.world_y = 0x1800U;
    obstruction_target.heading = 0x2000U;
    std::uint32_t source_route_query_count = 0U;
    std::uint32_t source_cell_query_count = 0U;
    std::uint32_t source_strip_bound_query_count = 0U;
    obstruction_route_actor.measure_destination =
        [](const std::uint16_t, const std::uint16_t)
            -> std::optional<ScriptActorDestinationMeasurement> {
        return ScriptActorDestinationMeasurement{0x2000U, 0x0500U, 0x0300U};
    };
    obstruction_route_actor.movement_source_path_clear =
        [&source_route_query_count](const std::uint16_t from_x,
                                    const std::uint16_t from_y,
                                    const std::uint16_t to_x,
                                    const std::uint16_t to_y) {
            ++source_route_query_count;
            const bool crosses_wall =
                ((from_x <= 0x2800U && to_x >= 0x2800U) ||
                 (to_x <= 0x2800U && from_x >= 0x2800U)) &&
                from_y == 0x1800U && to_y == 0x1800U;
            return !crosses_wall;
        };
    obstruction_route_actor.movement_source_cell_clear =
        [&source_cell_query_count](const std::uint16_t world_x,
                                  const std::uint16_t world_y) {
            ++source_cell_query_count;
            return (world_x == 0x1900U && world_y == 0x1900U) ||
                (world_x == 0x1700U &&
                 (world_y == 0x1900U || world_y == 0x1700U));
        };
    obstruction_route_actor.movement_source_strip_primary_in_bounds =
        [&source_strip_bound_query_count](
            const std::uint16_t world_x, const std::uint16_t world_y) {
            ++source_strip_bound_query_count;
            // The synthetic case exposes the typed callback through Lua: its
            // north strip is outside the accepted region, while the west
            // strip remains available. ROM bounds are covered by the source
            // primitive test and the imported Scene 2 descriptor.
            return world_x < 0x1900U ||
                (world_x == 0x1900U && world_y == 0x1900U);
        };
    obstruction_route_actor.movement_collision =
        [](const std::uint16_t, const std::uint16_t) {
        return ScriptMovementCollisionResult{0x7FU, 0x7FU};
    };
    const bool obstruction_route_entered =
        scripts.actor_heartbeat(obstruction_route_actor).has_value() &&
        finish_encounter_entry(obstruction_route_actor);
    const bool obstruction_route_primed = obstruction_route_entered &&
        prime_encounter_movement(obstruction_route_actor);
    const auto source_route_binding =
        obstruction_route_primed
            ? scripts.actor_heartbeat(obstruction_route_actor)
            : std::nullopt;
    if (!expect(
            obstruction_route_primed && source_route_binding.has_value() &&
                source_route_query_count > 0U &&
                source_cell_query_count > 0U &&
                source_strip_bound_query_count > 0U,
            "dynamic actor Lua route policy did not use the separate typed cell, corridor, and strip-bound queries")) {
        std::cerr << scripts.failure() << " entered="
                  << obstruction_route_entered << " primed="
                  << obstruction_route_primed << " source_route_queries="
                  << source_route_query_count << " source_cell_queries="
                  << source_cell_query_count << " source_strip_bound_queries="
                  << source_strip_bound_query_count << '\n';
        return 24;
    }

    for (std::uint8_t posture = 0U; posture < 9U; ++posture) {
        const auto expected_band = posture < 3U
            ? ScriptActorApproachBand::far
            : posture < 6U ? ScriptActorApproachBand::medium
                           : ScriptActorApproachBand::close;
        const std::uint16_t target_distance = posture < 3U ? 0x0700U
            : posture < 6U ? 0x0500U : 0x0300U;
        const auto posture_actor_id =
            "field_scene_2_encounter_posture_band_" +
            std::to_string(posture);
        auto posture_band_actor = make_encounter_reaction_context(
            posture_actor_id);
        posture_band_actor.profile_id = "weenr1_k08_none00";
        posture_band_actor.entity_kind = 8U;
        set_actor_facts_from_fixture_record(posture_band_actor, 0x2DU);
        posture_band_actor.actor_behavior_profile =
            script_actor_behavior_profile_from_source_posture(posture);
        // This case exercises the linked-target combat route; FFDF84 is the
        // source combat gate that keeps the patrol selector out of the case [C].
        posture_band_actor.world_activity_active = true;
        configure_encounter_movement(posture_band_actor, target_distance);
        posture_band_actor.ai_target_candidates.front().world_activity_actor =
            true;
        posture_band_actor.ai_target_candidates.front().source_record_slot = 3U;
        const auto posture_band_spawn =
            scripts.actor_heartbeat(posture_band_actor);
        const bool posture_band_entered = posture_band_spawn.has_value() &&
            finish_encounter_entry(posture_band_actor);
        const bool posture_band_moved = posture_band_entered &&
            prime_encounter_movement(posture_band_actor);
        const auto posture_band_route = posture_band_moved
            ? scripts.actor_heartbeat(posture_band_actor)
            : std::nullopt;
        if (!expect(
                posture_band_route.has_value() &&
                    posture_band_actor.actor_behavior_profile.has_value() &&
                    posture_band_actor.actor_behavior_profile->approach_band ==
                        std::optional<ScriptActorApproachBand>{expected_band} &&
                    posture_band_actor.actor_facts.lifecycle.active &&
                    posture_band_actor.actor_facts.lifecycle.ai_runner &&
                    posture_band_actor.actor_facts.lifecycle.group_leader &&
                    posture_band_route->movement_heading == 0x2000U &&
                    posture_band_route->movement_route_distance ==
                        target_distance,
                "out-of-range actor did not route at the linked record")) {
            std::cerr << scripts.failure() << '\n';
            std::cerr << "posture=" << static_cast<unsigned>(posture)
                      << '\n';
            return 24;
        }
    }

    auto quickness_actor = make_encounter_reaction_context(
        "field_scene_2_encounter_quickness_step");
    quickness_actor.profile_id = "weenr1_k08_none00";
    quickness_actor.entity_kind = 8U;
    set_actor_facts_from_fixture_record(quickness_actor, 0x25U);
    quickness_actor.initial_heading = 0x2000U;
    quickness_actor.world_activity_active = true;
    quickness_actor.source_projection_active = true;
    ScriptCombatantFacts quickness_facts{};
    quickness_facts.attributes.quickness = 4U;
    // A live actor: ROM 0xA93A sends +0x4C/+0x9C == 0 straight to 0xB330.
    quickness_facts.physical_meter = 10U;
    quickness_facts.mental_meter = 10U;
    quickness_actor.combatant = quickness_facts;
    configure_encounter_movement(quickness_actor, 0x0700U);
    const bool quickness_entered =
        scripts.actor_heartbeat(quickness_actor).has_value() &&
        finish_encounter_entry(quickness_actor);
    const bool quickness_moved =
        quickness_entered && prime_encounter_movement(quickness_actor);
    if (!expect(
            quickness_moved &&
                quickness_actor.movement_state.position_x ==
                    static_cast<std::uint16_t>(0x1800U + 19U) &&
                quickness_actor.movement_state.position_y ==
                    static_cast<std::uint16_t>(0x1800U - 19U),
            "far actor with FFDF84 set did not step the Quickness 4 row of 0xBDF2")) {
        std::cerr << scripts.failure() << " entered=" << quickness_entered
                  << " moved=" << quickness_moved << " pos="
                  << quickness_actor.movement_state.position_x << ','
                  << quickness_actor.movement_state.position_y << '\n';
        return 24;
    }

    // combat-fixes-1: ROM 0xA93A..0xAA4C. A live idle/walk actor whose stun
    // meter (+0x9C) is zero enters 0xB330 on its next service pass even
    // though its physical meter (+0x4C) is non-zero; a fully healthy actor
    // never does. The hit path (0xAFF2) alone only checks +0x4C.
    const auto service_down_after = [&](const std::uint8_t physical,
                                        const std::uint8_t mental) {
        auto context = make_encounter_reaction_context(
            "field_scene_2_encounter_stun_service");
        ScriptCombatantFacts facts{};
        facts.physical_meter = physical;
        facts.mental_meter = mental;
        context.combatant = facts;
        if (!scripts.actor_heartbeat(context).has_value()) {
            return std::optional<ScriptActorBehaviorDecision>{};
        }
        context.spawn = false;
        context.phase = ScriptActorHeartbeatPhase::behavior;
        return scripts.actor_heartbeat(context);
    };
    const auto stunned_service = service_down_after(10U, 0U);
    const auto healthy_service = service_down_after(10U, 10U);
    if (!expect(
            stunned_service.has_value() &&
                stunned_service->animation_id == "down" &&
                stunned_service->audio_event == 0x0056U &&
                stunned_service->actor_facts.lifecycle.downed &&
                healthy_service.has_value() &&
                healthy_service->animation_id != "down" &&
                healthy_service->audio_event != 0x0056U &&
                !healthy_service->actor_facts.lifecycle.downed,
            "zero stun meter did not enter 0xB330 on the 0xA93A service pass")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }

    auto injured_actor_context = make_encounter_reaction_context(
        "field_scene_2_encounter_1_actor_0");
    const auto injured_actor_spawn =
        scripts.actor_heartbeat(injured_actor_context);
    if (!expect(injured_actor_spawn.has_value() &&
                    finish_encounter_entry(injured_actor_context),
                "Hell Hound did not finish its source C0B2 encounter-entry transition before combat")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }
    source_weapon_hit_context.projectile_combat_targets.push_back(
        ScriptProjectileCombatTarget{
            "field_scene_2_encounter_1_actor_0", 3U, victim_facts});
    source_weapon_hit_context.projectile_terrain_probe =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileTerrainSample{false, true, false};
        };
    source_weapon_hit_context.projectile_collision_search =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileCollisionSearchResult{
                ScriptProjectileContactKind::target_hit,
                ScriptActorProjectileVector{45.0, 77.0},
                std::string{"field_scene_2_encounter_1_actor_0"}};
        };

    // ROM 0x15B32: a projectile whose 0x55640 attack roll scored zero
    // successes (+0x9F == 0) stops on the target through 0x15B62 with D1
    // cleared, so 0x14E5A only requests sound 0x3C; 0x55948 never runs and
    // the target's meters are untouched.
    constexpr std::uint16_t kDieFaceOne = 0U;
    constexpr std::uint16_t kDieFaceFive = 4U;
    auto zero_success_miss_context = source_weapon_hit_context;
    zero_success_miss_context.instance_id =
        "field_weapon_slot_zero_success_miss";
    zero_success_miss_context.ai_random_bound =
        [kDieFaceOne](const std::uint16_t bound)
            -> std::optional<std::uint16_t> {
        return bound == 0U ? std::nullopt
                           : std::optional<std::uint16_t>{kDieFaceOne};
    };
    const auto zero_success_miss =
        scripts.actor_heartbeat(zero_success_miss_context);
    if (!expect(
            zero_success_miss.has_value() &&
                zero_success_miss->projectile_movement.has_value() &&
                zero_success_miss->projectile_movement->outcome ==
                    ScriptActorProjectileOutcome::hit_resolution_pending &&
                zero_success_miss->projectile_movement->state.attack_successes ==
                    0 &&
                zero_success_miss->audio_event == 0x003CU &&
                !zero_success_miss->combat_meter_update.has_value(),
            "zero-success firearm attack damaged its target instead of missing like ROM 0x15B32/0x14E5A")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }

    // Successful hits below roll exactly one attack success: the first
    // attack die shows a five, and every later die (attack and defense)
    // shows a one. Each projectile context gets its own sequence.
    const auto one_attack_success_rng = [kDieFaceOne, kDieFaceFive]() {
        auto calls = std::make_shared<std::uint32_t>(0U);
        return [calls, kDieFaceOne, kDieFaceFive](const std::uint16_t bound)
            -> std::optional<std::uint16_t> {
            if (bound == 0U) {
                return std::nullopt;
            }
            return std::optional<std::uint16_t>{
                (*calls)++ == 0U ? kDieFaceFive : kDieFaceOne};
        };
    };
    source_weapon_hit_context.ai_random_bound = one_attack_success_rng();
    const auto source_weapon_hit_step =
        scripts.actor_heartbeat(source_weapon_hit_context);
    if (!expect(
            source_weapon_hit_step.has_value() &&
                source_weapon_hit_step->projectile_movement.has_value() &&
                source_weapon_hit_step->projectile_movement->state.attack_successes ==
                    1 &&
                source_weapon_hit_step->combat_meter_update.has_value() &&
                source_weapon_hit_step->combat_meter_update->target_id ==
                    "field_scene_2_encounter_1_actor_0" &&
                source_weapon_hit_step->combat_meter_update->source_record_slot ==
                    3U &&
                source_weapon_hit_step->combat_meter_update->record_type ==
                    3U &&
                source_weapon_hit_step->combat_meter_update->physical &&
                source_weapon_hit_step->combat_meter_update->changed &&
                source_weapon_hit_step->combat_meter_update->physical_meter ==
                    4U &&
                source_weapon_hit_step->combat_meter_update->mental_meter ==
                    8U,
            "Lua firearm path did not seed the projectile and apply the source Warhawk hit to its live target")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }

    const auto make_static_default_combatant =
        [&victim_facts](const std::string_view profile_id,
                        const std::uint8_t slot,
                        const std::uint8_t physical_meter) {
        auto facts = victim_facts;
        facts.record_type = slot;
        facts.source_flags = static_cast<std::uint8_t>(
            srx::ActorStatus::ACTIVE);
        facts.physical_meter = physical_meter;
        facts.mental_meter = 10U;
        facts.source_posture = 2U;
        if (profile_id == "corp_guard_k05_item06") {
            // ROM template facts in default-actors.tsv: +0x77/+0x78 and
            // +0x7B/+0x7C are 5/4 and 3/3 for this guard.
            facts.attributes.body = 5U;
            facts.attributes.quickness = 4U;
            facts.attributes.intelligence = 3U;
            facts.attributes.willpower = 3U;
            facts.traits = script_combat_traits_from_source_values(0, 2U);
        } else if (profile_id == "pedestrian_k0b_none00") {
            // ROM template facts in default-actors.tsv: 2/1 and 2/2.
            facts.attributes.body = 2U;
            facts.attributes.quickness = 1U;
            facts.attributes.intelligence = 2U;
            facts.attributes.willpower = 2U;
            facts.traits = script_combat_traits_from_source_values(0, 19U);
        } else if (profile_id == "thon_k0f_spell01") {
            // Scene-55 ROM template 0x1EDB00 / default-actors.tsv supplies
            // Thon's live spell-combat bytes, including skill 5 and item-18
            // base 8. Keep this fixture source-profile-specific [C].
            facts.record_type = slot;
            facts.physical_meter = physical_meter;
            facts.mental_meter = 10U;
            facts.source_posture = 2U;
            facts.attributes.body = 15U;
            facts.attributes.quickness = 10U;
            facts.attributes.strength = 14U;
            facts.attributes.intelligence = 8U;
            facts.attributes.willpower = 16U;
            facts.skills.melee_combat = 8U;
            facts.skills.sorcery = 8U;
            facts.equipped_armor_id = "heavy_combat_armor";
            facts.traits = script_combat_traits_from_source_values(-1, 0U);
            facts.equipped_action_code = 1U;
            facts.item_codes[0] = 50U;
            facts.spell_trial_cap = 6U;
            constexpr std::array<std::uint8_t, 4> thon_weapon_modifiers{{
                7U, 15U, 10U, 14U}};
            for (std::size_t index = 0U;
                 index < thon_weapon_modifiers.size(); ++index) {
                facts.weapon_action_policies[index + 8U] =
                    script_weapon_action_policy(
                        kScriptWeaponActionIds[index + 8U],
                        thon_weapon_modifiers[index]);
            }
            facts.skills.firearms = 5U;
            facts.skills.pistols = 0U;
            facts.skills.smgs = 0U;
            facts.skills.shotguns = 0U;
        }
        return facts;
    };
    const auto make_static_default_actor_context =
        [&actor_context, &make_static_default_combatant](
            const std::string_view actor_id,
            const std::string_view profile_id,
            const std::uint16_t entity_kind,
            const ScriptActorActionKind action_kind,
            const std::uint8_t action_code,
            const std::uint8_t slot,
            const std::uint8_t physical_meter,
            const bool pedestrian) {
        auto context = actor_context(profile_id, actor_id, entity_kind,
                                     action_kind, action_code, 0U, true);
        const auto active = static_cast<std::uint8_t>(
            srx::ActorStatus::ACTIVE);
        context.source_record_slot = slot;
        set_actor_facts_from_fixture_record(
            context, active, 0U, 0U,
            pedestrian ? static_cast<std::uint8_t>(srx::ActorFlag::PEDESTRIAN)
                       : 0U);
        context.physical_condition = physical_meter;
        context.combatant = make_static_default_combatant(
            profile_id, slot, physical_meter);
        return context;
    };

    // ROM 0xAD86/0xAE6E dispatches the linked player cast, 0x15830 assigns
    // the delayed effect to its target record, and 0xB0AC/0xA9A6 route an
    // E0 spell-death list through 0x1E514 when that list finishes [C]. Keep
    // this cross-actor path covered with a static default-list guard, whose
    // item-action profile still owns a live world combat record.
    {
        constexpr std::uint16_t kScene = 20U;
        constexpr std::string_view kGuardId =
            "player_spell_static_guard_slot_5";
        auto guard = make_static_default_actor_context(
            kGuardId, "corp_guard_k05_item06", 5U,
            ScriptActorActionKind::item, 6U, 5U, 1U, false);
        guard.movement_scene_id = kScene;
        const auto guard_spawn = scripts.actor_heartbeat(guard);

        ScriptActorTargetCandidate guard_target{};
        guard_target.id = std::string(kGuardId);
        guard_target.world_x = 0x0800U;
        guard_target.world_y = 0x3500U;
        guard_target.heading = 0x4000U;
        guard_target.distance = 0x0100U;
        guard_target.service_flags = static_cast<std::uint8_t>(
            srx::ActorStatus::ACTIVE);
        guard_target.world_activity_actor = true;
        guard_target.source_record_slot = 5U;
        guard_target.combatant = guard.combatant;

        auto caster = actor_context(
            "field_runner_k03_none00", "player_spell_guard_caster", 3U,
            ScriptActorActionKind::none, 0U, 0U, true);
        caster.controlled_party_member_id = "party.runner.0";
        caster.is_controlled_party_actor = true;
        caster.source_record_slot = 0U;
        caster.movement_scene_id = kScene;
        set_actor_facts_from_fixture_record(
            caster, static_cast<std::uint8_t>(srx::ActorStatus::ACTIVE));
        auto caster_combatant = spell_caster;
        caster_combatant.record_type = 0U;
        caster.combatant = caster_combatant;
        caster.initial_action_delay = -1;
        caster.player_spell_code = 1U;
        caster.ai_target_candidates.push_back(guard_target);
        caster.action_line_clear = [](
            const std::uint16_t, const std::uint16_t) { return true; };
        std::size_t caster_roll = 0U;
        caster.ai_random_bound = [&caster_roll](const std::uint16_t bound)
            -> std::optional<std::uint16_t> {
            if (bound == 0U) {
                return std::nullopt;
            }
            if (bound != 6U) {
                return static_cast<std::uint16_t>(bound - 1U);
            }
            const auto roll = caster_roll++ % 4U == 3U ? 4U : 5U;
            return static_cast<std::uint16_t>(roll);
        };
        const auto caster_spawn = scripts.actor_heartbeat(caster);
        caster.spawn = false;
        caster.player_spell_available = true;
        caster.combat_confirm_held = true;
        const auto player_cast_to_guard = scripts.actor_heartbeat(caster);

        guard.spawn = false;
        guard.ai_random_bound = [](
            const std::uint16_t bound) -> std::optional<std::uint16_t> {
            return bound == 0U
                ? std::nullopt
                : std::optional<std::uint16_t>{0U};
        };
        const auto guard_effect_transfer = scripts.actor_heartbeat(guard);
        guard.phase = ScriptActorHeartbeatPhase::render;
        std::optional<ScriptActorBehaviorDecision> guard_spell_impact;
        for (std::uint8_t heartbeat = 0U; heartbeat < 12U; ++heartbeat) {
            guard_spell_impact = scripts.actor_heartbeat(guard);
        }
        const bool player_spell_hit_static_world_record =
            guard_spawn.has_value() && caster_spawn.has_value() &&
            player_cast_to_guard.has_value() &&
            player_cast_to_guard->source_action_dispatch ==
                std::optional<std::string>{"player_spell"} &&
            player_cast_to_guard->spell_action_resolution.has_value() &&
            player_cast_to_guard->spell_action_resolution->spell_id ==
                "flame_dart" &&
            player_cast_to_guard->spell_action_resolution->target_id ==
                std::string{kGuardId} &&
            player_cast_to_guard->spell_action_resolution->effect_started &&
            guard_effect_transfer.has_value() && guard_spell_impact.has_value() &&
            guard_spell_impact->spell_effect_resolution.has_value() &&
            guard_spell_impact->spell_effect_resolution->target_id ==
                std::string{kGuardId} &&
            guard_spell_impact->combat_meter_update.has_value() &&
            guard_spell_impact->combat_meter_update->source_record_slot == 5U &&
            guard_spell_impact->combat_meter_update->record_type == 5U &&
            guard_spell_impact->combat_meter_update->physical_meter == 0U;

        if (player_spell_hit_static_world_record) {
            guard.combatant->physical_meter =
                guard_spell_impact->combat_meter_update->physical_meter;
            guard.combatant->mental_meter =
                guard_spell_impact->combat_meter_update->mental_meter;
            if (guard_spell_impact->combat_meter_update
                    ->source_record_flags_updated) {
                guard.combatant->source_flags =
                    guard_spell_impact->combat_meter_update->source_record_flags;
            }
            guard.physical_condition = 0U;
            guard.phase = ScriptActorHeartbeatPhase::behavior;
        }
        const auto guard_spell_death_started =
            player_spell_hit_static_world_record
                ? scripts.actor_heartbeat(guard)
                : std::optional<ScriptActorBehaviorDecision>{};
        bool guard_spell_death_retired = false;
        if (guard_spell_death_started.has_value() &&
            guard_spell_death_started->animation_id == "down") {
            guard.actor_facts = guard_spell_death_started->actor_facts;
            guard.phase = ScriptActorHeartbeatPhase::render;
            for (std::size_t heartbeat = 0U; heartbeat < 512U; ++heartbeat) {
                const auto frame = scripts.actor_heartbeat(guard);
                if (!frame.has_value()) {
                    break;
                }
                guard.actor_facts = frame->actor_facts;
                if (!frame->actor_facts.lifecycle.active) {
                    guard_spell_death_retired = true;
                    break;
                }
                guard.phase = ScriptActorHeartbeatPhase::behavior;
                const auto service = scripts.actor_heartbeat(guard);
                if (!service.has_value()) {
                    break;
                }
                guard.actor_facts = service->actor_facts;
                if (!service->actor_facts.lifecycle.active) {
                    guard_spell_death_retired = true;
                    break;
                }
                guard.phase = ScriptActorHeartbeatPhase::render;
            }
        }
        if (!expect(player_spell_hit_static_world_record &&
                        guard_spell_death_started.has_value() &&
                        guard_spell_death_started->animation_id == "down" &&
                        guard_spell_death_started->animation_variant ==
                            "spell_death_e0" &&
                        !guard_spell_death_started->actor_facts.lifecycle.downed &&
                        guard_spell_death_retired,
                    "player flame dart did not traverse selected world target, delayed E0 impact, and static-guard retirement")) {
            std::cerr << scripts.failure()
                      << " player_cast="
                      << (player_cast_to_guard.has_value()
                              ? player_cast_to_guard->source_action_dispatch.value_or("nil")
                              : "<missing>")
                      << " effect_transfer=" << guard_effect_transfer.has_value()
                      << " effect_resolution="
                      << (guard_spell_impact.has_value() &&
                                  guard_spell_impact->spell_effect_resolution.has_value()
                              ? guard_spell_impact->spell_effect_resolution->outcome
                              : "<missing>")
                      << " damage="
                      << (guard_spell_impact.has_value() &&
                                  guard_spell_impact->combat_meter_update.has_value()
                              ? std::to_string(guard_spell_impact->combat_meter_update
                                                   ->physical_meter)
                              : "<missing>")
                      << " spell_death="
                      << (guard_spell_death_started.has_value()
                              ? guard_spell_death_started->animation_id
                              : "<missing>")
                      << " retired=" << guard_spell_death_retired << '\n';
            return 24;
        }
    }

    struct ThonSpellTrace {
        std::optional<ScriptActorBehaviorDecision> cast;
        std::optional<ScriptActorBehaviorDecision> target_effect;
        std::size_t line_probe_calls = 0U;
    };
    const auto drive_thon_spell =
        [&scripts, &actor_context, &make_static_default_actor_context,
         &spell_target](const std::string_view actor_id,
                        const bool line_clear,
                        const bool force_success,
                        const bool combat_meter_service_blocked = false) {
        ThonSpellTrace trace;
        auto caster = make_static_default_actor_context(
            actor_id, "thon_k0f_spell01", 15U,
            ScriptActorActionKind::spell, 1U, 3U, 20U, false);
        // Scene-55 default-list actors enter the same source-profile resolver
        // used by dynamic templates, while retaining their ordinary pool slot.
        caster.dynamic_world_encounter_actor = true;
        caster.source_actor_slot = 0U;
        caster.world_position = ScriptWorldPosition{0x0A00, 0x0800};
        caster.thon_action_cooldown_remaining = 0U;
        caster.animation_blocks_behavior = false;
        caster.can_start_item_action = true;
        caster.source_think_suppressed = false;
        caster.movement_scene_id = 55U;
        caster.combat_meter_service_blocked =
            combat_meter_service_blocked;
        caster.action_line_clear = [&trace, line_clear](
                                       const std::uint16_t,
                                       const std::uint16_t) {
            ++trace.line_probe_calls;
            return line_clear;
        };
        std::size_t spell_roll_index = 0U;
        caster.ai_random_bound = [&spell_roll_index, force_success](
                                     const std::uint16_t bound)
            -> std::optional<std::uint16_t> {
            if (bound == 0U) {
                return std::nullopt;
            }
            if (!force_success) {
                return 0U;
            }
            if (bound != 6U) {
                return static_cast<std::uint16_t>(bound - 1U);
            }
            // Three exploding sixes followed by a five clear ordinary spell
            // thresholds while keeping each die's rejection loop finite.
            const auto roll = spell_roll_index++ % 4U == 3U ? 4U : 5U;
            return static_cast<std::uint16_t>(roll);
        };

        ScriptActorTargetCandidate runner{};
        runner.id = "party.runner.0";
        runner.world_x = 0x0900U;
        runner.world_y = 0x0800U;
        runner.heading = 0x2000U;
        runner.distance = 0x0100U;
        runner.service_flags = static_cast<std::uint8_t>(
            srx::ActorStatus::ACTIVE);
        runner.projected_y_nonzero = true;
        runner.source_record_slot = 0U;
        runner.combatant = spell_target;
        caster.ai_target_candidates.push_back(runner);

        auto target = actor_context(
            "field_runner_k03_none00", "party.runner.0", 3U,
            ScriptActorActionKind::none, 0U, 0U, true);
        target.source_record_slot = 0U;
        set_actor_facts_from_fixture_record(
            target, static_cast<std::uint8_t>(srx::ActorStatus::ACTIVE));
        target.combatant = spell_target;
        target.movement_scene_id = 55U;
        target.ai_target_candidates = caster.ai_target_candidates;
        // Let the caster clear its spell thresholds, then give the runner's
        // separate resistance roll the lowest face at every difficulty.
        target.ai_random_bound = [](
                                     const std::uint16_t bound)
            -> std::optional<std::uint16_t> {
            return bound == 0U ? std::nullopt
                               : std::optional<std::uint16_t>{0U};
        };
        if (!scripts.actor_heartbeat(caster).has_value() ||
            !scripts.actor_heartbeat(target).has_value()) {
            return trace;
        }

        caster.spawn = false;
        for (std::size_t pass = 0U; pass < 3U; ++pass) {
            const auto decision = scripts.actor_heartbeat(caster);
            if (!decision.has_value()) {
                return trace;
            }
            if (decision->thon_action_cooldown_remaining.has_value()) {
                caster.thon_action_cooldown_remaining =
                    decision->thon_action_cooldown_remaining;
            }
            caster.animation_blocks_behavior =
                decision->animation_id != "idle" &&
                decision->animation_id != "walk" &&
                !decision->animation_complete;
            caster.can_start_item_action =
                decision->animation_id == "idle" ||
                decision->animation_id == "walk";
            if (decision->animation_id == "spell") {
                trace.cast = decision;
                break;
            }
        }

        if (line_clear && force_success && trace.cast.has_value() &&
            trace.cast->spell_action_resolution.has_value() &&
            trace.cast->spell_action_resolution->effect_started) {
            target.spawn = false;
            target.phase = ScriptActorHeartbeatPhase::render;
            for (std::size_t frame = 0U; frame < 12U; ++frame) {
                const auto effect = scripts.actor_heartbeat(target);
                if (!effect.has_value()) {
                    return trace;
                }
                if (effect->spell_effect_completed) {
                    trace.target_effect = effect;
                    break;
                }
            }
        }
        return trace;
    };
    const auto thon_success = drive_thon_spell(
        "thon_period_spell_success", true, true);
    const auto thon_failed_roll = drive_thon_spell(
        "thon_period_spell_failed_roll", true, false);
    const auto thon_blocked = drive_thon_spell(
        "thon_period_spell_blocked", false, true);
    const auto thon_mode_blocked = drive_thon_spell(
        "thon_period_mode_blocked", true, true, true);
    // ROM 0x13A66 reloads the shared action interval to eight after it
    // expires; the runtime exposes that duration as a typed cooldown.
    const bool thon_success_matches =
        thon_success.cast.has_value() &&
        thon_success.cast->spell_action_resolution.has_value() &&
        thon_success.cast->source_action_dispatch ==
            std::optional<std::string>{"spell"} &&
        thon_success.cast->spell_action_resolution->spell_id ==
            "flame_dart" &&
        thon_success.cast->spell_action_resolution->target_id ==
            "party.runner.0" &&
        thon_success.cast->thon_action_cooldown_remaining ==
            std::optional<std::uint32_t>{8U} &&
        thon_success.cast->direction < 8U &&
        thon_success.cast->spell_action_resolution->roll_attempted &&
        thon_success.cast->spell_action_resolution->effect_started &&
        thon_success.cast->spell_action_resolution->spell_effect_slot ==
            std::optional<std::uint8_t>{0U} &&
        thon_success.cast->audio_event == 0x0032U &&
        thon_success.cast->animation_id == "spell" &&
        thon_success.cast->action_delay == 0x6AU &&
        thon_success.line_probe_calls == 1U &&
        thon_success.target_effect.has_value() &&
        thon_success.target_effect->spell_effect_completed &&
        thon_success.target_effect->spell_effect_resolution.has_value() &&
        thon_success.target_effect->spell_effect_resolution->spell_id ==
            "flame_dart" &&
        thon_success.target_effect->spell_effect_resolution->target_id ==
            "party.runner.0" &&
        thon_success.target_effect->spell_effect_resolution->outcome ==
            "effect_applied" &&
        thon_success.target_effect->spell_effect_resolution->changed;
    const bool thon_failed_roll_matches =
        thon_failed_roll.cast.has_value() &&
        thon_failed_roll.cast->source_action_dispatch ==
            std::optional<std::string>{"spell"} &&
        thon_failed_roll.cast->spell_action_resolution.has_value() &&
        thon_failed_roll.cast->spell_action_resolution->roll_attempted &&
        thon_failed_roll.cast->spell_action_resolution->successes == 0U &&
        !thon_failed_roll.cast->spell_action_resolution->effect_started &&
        !thon_failed_roll.cast->audio_event.has_value() &&
        thon_failed_roll.cast->animation_id == "spell" &&
        thon_failed_roll.line_probe_calls == 1U;
    const bool thon_blocked_matches =
        thon_blocked.cast.has_value() &&
        thon_blocked.cast->source_action_dispatch ==
            std::optional<std::string>{"spell"} &&
        !thon_blocked.cast->spell_action_resolution.has_value() &&
        !thon_blocked.cast->audio_event.has_value() &&
        thon_blocked.cast->animation_id == "spell" &&
        thon_blocked.line_probe_calls == 1U;
    const bool thon_mode_blocked_matches =
        thon_mode_blocked.cast.has_value() &&
        thon_mode_blocked.cast->source_action_dispatch ==
            std::optional<std::string>{"spell"} &&
        !thon_mode_blocked.cast->spell_action_resolution.has_value() &&
        !thon_mode_blocked.cast->audio_event.has_value() &&
        thon_mode_blocked.cast->animation_id == "spell" &&
        thon_mode_blocked.line_probe_calls == 0U;
    if (!(thon_success_matches && thon_failed_roll_matches &&
          thon_blocked_matches && thon_mode_blocked_matches)) {
        std::cerr << "Thon spell trace: success_decision="
                  << thon_success.cast.has_value()
                  << " success_match=" << thon_success_matches
                  << " success_resolution="
                  << (thon_success.cast.has_value() &&
                      thon_success.cast->spell_action_resolution.has_value())
                  << " success_effect="
                  << (thon_success.cast.has_value() &&
                      thon_success.cast->spell_action_resolution.has_value() &&
                      thon_success.cast->spell_action_resolution->effect_started)
                  << " success_target_effect="
                  << thon_success.target_effect.has_value()
                  << " failed_decision=" << thon_failed_roll.cast.has_value()
                  << " failed_match=" << thon_failed_roll_matches
                  << " failed_resolution="
                  << (thon_failed_roll.cast.has_value() &&
                      thon_failed_roll.cast->spell_action_resolution.has_value())
                  << " blocked_decision=" << thon_blocked.cast.has_value()
                  << " blocked_match=" << thon_blocked_matches
                  << " blocked_resolution="
                  << (thon_blocked.cast.has_value() &&
                      thon_blocked.cast->spell_action_resolution.has_value())
                  << " mode_gate_match=" << thon_mode_blocked_matches
                  << " mode_gate_line_probes="
                  << thon_mode_blocked.line_probe_calls
                  << " success_audio="
                  << (thon_success.cast.has_value() &&
                      thon_success.cast->audio_event.has_value()
                          ? std::to_string(*thon_success.cast->audio_event)
                          : std::string{"<none>"})
                  << " success_delay="
                  << (thon_success.cast.has_value()
                          ? std::to_string(thon_success.cast->action_delay)
                          : std::string{"<none>"})
                  << " success_spell_pose="
                  << (thon_success.cast.has_value()
                      ? thon_success.cast->animation_id : "<none>")
                  << " effect_changed="
                  << (thon_success.target_effect.has_value() &&
                      thon_success.target_effect->spell_effect_resolution.has_value()
                          ? (thon_success.target_effect->spell_effect_resolution->changed
                                 ? "true" : "false")
                          : "<none>")
                  << " effect_outcome="
                  << (thon_success.target_effect.has_value() &&
                      thon_success.target_effect->spell_effect_resolution.has_value()
                          ? thon_success.target_effect->spell_effect_resolution->outcome
                          : "<none>")
                  << " effect_value="
                  << (thon_success.target_effect.has_value() &&
                      thon_success.target_effect->spell_effect_resolution.has_value()
                          ? std::to_string(
                                thon_success.target_effect->spell_effect_resolution->effect_value)
                          : "<none>")
                  << '\n';
    }
    if (!expect(thon_success_matches && thon_failed_roll_matches &&
                    thon_blocked_matches && thon_mode_blocked_matches,
                "Thon 0x13A4C/0xAE6E did not resolve the spell/effect or preserve its failed, line-blocked, and FFE186-gated branches")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }

    // ROM 0x44BC copies template +0x04 to live +0x4C and publishes the
    // allocated record slot at +0x3E. Keep the non-dynamic default-list
    // identities in world slots 3 and 4 through projectile resolution.
    auto static_guard_context = make_static_default_actor_context(
        "static_default_corp_guard_slot_3", "corp_guard_k05_item06", 5U,
        ScriptActorActionKind::item, 6U, 3U, 10U, false);
    const auto static_guard_spawn =
        scripts.actor_heartbeat(static_guard_context);
    auto static_guard_projectile = source_weapon_hit_context;
    static_guard_projectile.ai_random_bound = one_attack_success_rng();
    static_guard_projectile.instance_id =
        "field_weapon_slot_static_default_guard_hit";
    static_guard_projectile.projectile_combat_targets = {
        ScriptProjectileCombatTarget{
            "static_default_corp_guard_slot_3", 3U,
            *static_guard_context.combatant}};
    static_guard_projectile.projectile_collision_search =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileCollisionSearchResult{
                ScriptProjectileContactKind::target_hit,
                ScriptActorProjectileVector{45.0, 77.0},
                std::string{"static_default_corp_guard_slot_3"}};
        };
    const auto static_guard_hit =
        scripts.actor_heartbeat(static_guard_projectile);

    auto static_pedestrian_context = make_static_default_actor_context(
        "static_default_pedestrian_slot_4", "pedestrian_k0b_none00", 11U,
        ScriptActorActionKind::none, 0U, 4U, 1U, true);
    const auto static_pedestrian_spawn =
        scripts.actor_heartbeat(static_pedestrian_context);
    auto static_pedestrian_projectile = source_weapon_hit_context;
    static_pedestrian_projectile.ai_random_bound = one_attack_success_rng();
    static_pedestrian_projectile.instance_id =
        "field_weapon_slot_static_default_pedestrian_lethal";
    static_pedestrian_projectile.projectile_combat_targets = {
        ScriptProjectileCombatTarget{
            "static_default_pedestrian_slot_4", 4U,
            *static_pedestrian_context.combatant}};
    static_pedestrian_projectile.projectile_collision_search =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileCollisionSearchResult{
                ScriptProjectileContactKind::target_hit,
                ScriptActorProjectileVector{45.0, 77.0},
                std::string{"static_default_pedestrian_slot_4"}};
        };
    const auto static_pedestrian_hit =
        scripts.actor_heartbeat(static_pedestrian_projectile);
    auto pedestrian_hit_facts = *static_pedestrian_context.combatant;
    if (static_pedestrian_hit.has_value() &&
        static_pedestrian_hit->combat_meter_update.has_value()) {
        const auto& update = *static_pedestrian_hit->combat_meter_update;
        pedestrian_hit_facts.physical_meter = update.physical_meter;
        pedestrian_hit_facts.mental_meter = update.mental_meter;
        if (update.source_record_flags_updated) {
            pedestrian_hit_facts.source_flags = update.source_record_flags;
            static_pedestrian_context.actor_facts.lifecycle.active =
                (update.source_record_flags & 0x01U) != 0U;
            static_pedestrian_context.actor_facts.lifecycle.downed =
                (update.source_record_flags & 0x10U) != 0U;
            static_pedestrian_context.actor_facts.lifecycle.dead =
                (update.source_record_flags & 0x40U) != 0U;
        }
    }
    static_pedestrian_context.combatant = pedestrian_hit_facts;
    static_pedestrian_context.physical_condition =
        pedestrian_hit_facts.physical_meter;
    static_pedestrian_context.spawn = false;
    static_pedestrian_context.phase =
        ScriptActorHeartbeatPhase::behavior;
    const auto static_pedestrian_down =
        scripts.actor_heartbeat(static_pedestrian_context);
    if (static_pedestrian_down.has_value()) {
        static_pedestrian_context.actor_facts =
            static_pedestrian_down->actor_facts;
        static_pedestrian_context.combatant = pedestrian_hit_facts;
    }
    static_pedestrian_context.phase = ScriptActorHeartbeatPhase::render;
    std::optional<ScriptActorBehaviorDecision> static_pedestrian_death_frame;
    for (std::size_t frame = 0U; frame < 128U; ++frame) {
        static_pedestrian_death_frame =
            scripts.actor_heartbeat(static_pedestrian_context);
    }
    static_pedestrian_context.phase =
        ScriptActorHeartbeatPhase::behavior;
    const auto static_pedestrian_dead =
        scripts.actor_heartbeat(static_pedestrian_context);
    if (!expect(static_guard_spawn.has_value() &&
                    static_guard_hit.has_value() &&
                    static_guard_hit->combat_meter_update.has_value() &&
                    static_guard_hit->combat_meter_update->target_id ==
                        "static_default_corp_guard_slot_3" &&
                    static_guard_hit->combat_meter_update->source_record_slot ==
                        3U &&
                    static_guard_hit->combat_meter_update->record_type == 3U &&
                    static_guard_hit->combat_meter_update->changed &&
                    static_guard_hit->combat_meter_update->physical_meter <
                        10U,
                "static_default_corp_guard_projectile_hit: ROM 0x44BC/0xAFF2 preserve slot 3 and update its physical meter")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }
    if (!expect(static_pedestrian_spawn.has_value() &&
                    static_pedestrian_hit.has_value() &&
                    static_pedestrian_hit->combat_meter_update.has_value() &&
                    static_pedestrian_hit->combat_meter_update->target_id ==
                        "static_default_pedestrian_slot_4" &&
                    static_pedestrian_hit->combat_meter_update->source_record_slot ==
                        4U &&
                    static_pedestrian_hit->combat_meter_update->record_type ==
                        4U &&
                    static_pedestrian_hit->combat_meter_update->changed &&
                    static_pedestrian_hit->combat_meter_update->physical_meter ==
                        0U &&
                    static_pedestrian_down.has_value() &&
                    static_pedestrian_down->animation_id == "down" &&
                    static_pedestrian_down->actor_facts.lifecycle.downed &&
                    static_pedestrian_death_frame.has_value() &&
                    static_pedestrian_dead.has_value() &&
                    static_pedestrian_dead->actor_facts.lifecycle.dead &&
                    static_pedestrian_dead->actor_facts.lifecycle.active,
                "static_default_pedestrian_lethal_projectile_down_dead: ROM 0xAFF2/0xB330/0xA93E retains slot 4 through DOWN and DEAD")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }

    injured_actor_context.spawn = false;
    injured_actor_context.phase = ScriptActorHeartbeatPhase::behavior;
    const auto injured_actor_reaction =
        scripts.actor_heartbeat(injured_actor_context);
    if (!expect(
            injured_actor_spawn.has_value() &&
                injured_actor_reaction.has_value() &&
                injured_actor_reaction->animation_id == "hurt" &&
                injured_actor_reaction->animation_frame == 0U &&
                injured_actor_reaction->actor_facts.lifecycle.active &&
                injured_actor_reaction->actor_facts.lifecycle.group_leader &&
                !injured_actor_reaction->actor_facts.lifecycle.downed &&
                !injured_actor_reaction->audio_event.has_value(),
            "stationary nonlethal firearm damage did not select directional C072")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }
    std::optional<ScriptActorBehaviorDecision> injured_hurt_sound;
    for (std::uint8_t pass = 0U; pass < 8U; ++pass) {
        injured_hurt_sound = scripts.actor_heartbeat(injured_actor_context);
    }
    if (!expect(injured_hurt_sound.has_value() &&
                    injured_hurt_sound->animation_id == "hurt" &&
                    injured_hurt_sound->audio_event == 0x0057U,
                "C072 hit sound did not fire after the ROM eight-service countdown")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }
    injured_hurt_sound = scripts.actor_heartbeat(injured_actor_context);
    if (!expect(injured_hurt_sound.has_value() &&
                    injured_hurt_sound->animation_id == "hurt" &&
                    !injured_hurt_sound->audio_event.has_value(),
                "C072 hit sound repeated after its one-shot source countdown")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }
    injured_actor_context.phase = ScriptActorHeartbeatPhase::render;
    std::optional<ScriptActorBehaviorDecision> injured_hurt_frame;
    for (std::uint8_t frame = 0U; frame < 5U; ++frame) {
        injured_hurt_frame = scripts.actor_heartbeat(injured_actor_context);
    }
    if (!expect(injured_hurt_frame.has_value() &&
                    injured_hurt_frame->animation_id == "hurt" &&
                    injured_hurt_frame->animation_frame == 0U,
                "C072 animation advanced before its 0x300/0x1000 cadence elapsed")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }
    injured_hurt_frame = scripts.actor_heartbeat(injured_actor_context);
    if (!expect(injured_hurt_frame.has_value() &&
                    injured_hurt_frame->animation_id == "hurt" &&
                    injured_hurt_frame->animation_frame == 1U,
                "C072 animation did not advance on its sixth render heartbeat")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }

    auto moving_actor_context = make_encounter_reaction_context(
        "field_scene_2_encounter_1_actor_2");
    configure_encounter_movement(moving_actor_context, 0x0700U);
    const auto moving_actor_spawn =
        scripts.actor_heartbeat(moving_actor_context);
    if (!expect(moving_actor_spawn.has_value() &&
                    finish_encounter_entry(moving_actor_context) &&
                    prime_encounter_movement(moving_actor_context),
                "moving Hell Hound did not enter and acquire its source-directed route before combat")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }
    auto moving_weapon_hit_context = source_weapon_hit_context;
    moving_weapon_hit_context.ai_random_bound = one_attack_success_rng();
    moving_weapon_hit_context.instance_id =
        "field_weapon_slot_combat_hit_moving_actor";
    moving_weapon_hit_context.projectile_combat_targets = {
        ScriptProjectileCombatTarget{
            "field_scene_2_encounter_1_actor_2", 3U, victim_facts}};
    moving_weapon_hit_context.projectile_collision_search =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileCollisionSearchResult{
                ScriptProjectileContactKind::target_hit,
                ScriptActorProjectileVector{45.0, 77.0},
                std::string{"field_scene_2_encounter_1_actor_2"}};
        };
    const auto moving_weapon_hit =
        scripts.actor_heartbeat(moving_weapon_hit_context);
    moving_actor_context.phase = ScriptActorHeartbeatPhase::behavior;
    auto moving_actor_reaction =
        scripts.actor_heartbeat(moving_actor_context);
    if (moving_actor_reaction.has_value() &&
        moving_actor_reaction->movement_step.has_value()) {
        moving_actor_context.movement_state =
            moving_actor_reaction->movement_step->state;
    }
    if (!expect(moving_actor_spawn.has_value() &&
                    moving_weapon_hit.has_value() &&
                    moving_weapon_hit->combat_meter_update.has_value() &&
                    moving_weapon_hit->combat_meter_update->target_id ==
                        "field_scene_2_encounter_1_actor_2" &&
                    moving_actor_reaction.has_value() &&
                    moving_actor_reaction->animation_id == "walk" &&
                    moving_actor_reaction->movement_step.has_value() &&
                    !moving_actor_reaction->audio_event.has_value(),
                "moving Hell Hound did not continue its Lua route and select source C062 walk art after receiving C072 damage")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }
    std::optional<ScriptActorBehaviorDecision> moving_hurt_sound;
    for (std::uint8_t pass = 0U; pass < 8U; ++pass) {
        moving_hurt_sound = scripts.actor_heartbeat(moving_actor_context);
        if (moving_hurt_sound.has_value() &&
            moving_hurt_sound->movement_step.has_value()) {
            moving_actor_context.movement_state =
                moving_hurt_sound->movement_step->state;
        }
    }
    if (!expect(moving_hurt_sound.has_value() &&
                    moving_hurt_sound->animation_id == "walk" &&
                    moving_hurt_sound->movement_step.has_value() &&
                    moving_hurt_sound->audio_event == 0x0057U,
                "C072 callback countdown did not continue while the moving actor used its C062 walk pose")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }

    auto exhausted_actor_context = make_encounter_reaction_context(
        "field_scene_2_encounter_1_actor_1");
    const auto exhausted_actor_spawn =
        scripts.actor_heartbeat(exhausted_actor_context);
    if (!expect(exhausted_actor_spawn.has_value() &&
                    finish_encounter_entry(exhausted_actor_context),
                "lethal-hit Hell Hound did not finish its source C0B2 entry transition")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }
    auto lethal_hit_context = source_weapon_hit_context;
    lethal_hit_context.ai_random_bound = one_attack_success_rng();
    lethal_hit_context.instance_id = "field_weapon_slot_lethal_hit";
    auto exhausted_victim_facts = victim_facts;
    exhausted_victim_facts.record_type = 4U;
    exhausted_victim_facts.physical_meter = 1U;
    lethal_hit_context.projectile_combat_targets = {
        ScriptProjectileCombatTarget{
            "field_scene_2_encounter_1_actor_1", 4U,
            exhausted_victim_facts}};
    lethal_hit_context.projectile_collision_search =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileCollisionSearchResult{
                ScriptProjectileContactKind::target_hit,
                ScriptActorProjectileVector{45.0, 77.0},
                std::string{"field_scene_2_encounter_1_actor_1"}};
        };
    const auto lethal_hit_step = scripts.actor_heartbeat(lethal_hit_context);
    if (!expect(
            exhausted_actor_spawn.has_value() && lethal_hit_step.has_value() &&
                lethal_hit_step->combat_meter_update.has_value() &&
                lethal_hit_step->combat_meter_update->changed &&
                lethal_hit_step->combat_meter_update->physical_meter == 0U,
            "lethal firearm hit did not reduce the live encounter actor to zero physical meter")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }
    auto scene_55_live_victim_facts = exhausted_victim_facts;
    scene_55_live_victim_facts.record_type = 8U;
    auto scene_55_lethal_hit_context = source_weapon_hit_context;
    scene_55_lethal_hit_context.ai_random_bound = one_attack_success_rng();
    scene_55_lethal_hit_context.instance_id =
        "field_weapon_slot_scene_55_lethal_hit";
    scene_55_lethal_hit_context.projectile_combat_targets = {
        ScriptProjectileCombatTarget{
            "scene_55_scan_live", 8U, scene_55_live_victim_facts}};
    scene_55_lethal_hit_context.projectile_collision_search =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileCollisionSearchResult{
                ScriptProjectileContactKind::target_hit,
                ScriptActorProjectileVector{45.0, 77.0},
                std::string{"scene_55_scan_live"}};
        };
    const auto scene_55_live_actor_hit =
        scripts.actor_heartbeat(scene_55_lethal_hit_context);
    const auto scene_55_scan_after_lethal_hit =
        scripts.has_world_scene_effect_target(scene_55_scan_ids);
    if (!expect(scene_55_live_actor_hit.has_value() &&
                    scene_55_live_actor_hit->combat_meter_update.has_value() &&
                    scene_55_live_actor_hit->combat_meter_update->target_id ==
                        "scene_55_scan_live" &&
                    scene_55_live_actor_hit->combat_meter_update->physical_meter ==
                        0U &&
                    scene_55_scan_after_lethal_hit ==
                        std::optional<bool>{false},
                "Scene-55 actor scan did not observe the Lua-owned meter after combat defeated its actor")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }
    exhausted_actor_context.spawn = false;
    exhausted_actor_context.phase = ScriptActorHeartbeatPhase::behavior;
    const auto exhausted_actor_reaction =
        scripts.actor_heartbeat(exhausted_actor_context);
    if (!expect(
            exhausted_actor_reaction.has_value() &&
                exhausted_actor_reaction->animation_id == "down" &&
                exhausted_actor_reaction->animation_frame == 0U &&
                exhausted_actor_reaction->actor_facts.lifecycle.active &&
                exhausted_actor_reaction->actor_facts.lifecycle.group_leader &&
                exhausted_actor_reaction->actor_facts.lifecycle.downed &&
                exhausted_actor_reaction->audio_event == 0x0056U,
            "zero physical meter did not enter the C0B2 exhausted transition and B05E cue")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }
    exhausted_actor_context.actor_facts =
        exhausted_actor_reaction->actor_facts;
    exhausted_actor_context.phase = ScriptActorHeartbeatPhase::render;
    std::optional<ScriptActorBehaviorDecision> exhausted_actor_frame;
    for (std::uint8_t frame = 0U; frame < 7U; ++frame) {
        exhausted_actor_frame =
            scripts.actor_heartbeat(exhausted_actor_context);
    }
    if (!expect(exhausted_actor_frame.has_value() &&
                    exhausted_actor_frame->animation_id == "down" &&
                    exhausted_actor_frame->animation_frame == 0U,
                "C0B2 exhausted transition advanced before its eight-render cadence")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }
    exhausted_actor_frame = scripts.actor_heartbeat(exhausted_actor_context);
    if (!expect(exhausted_actor_frame.has_value() &&
                    exhausted_actor_frame->animation_id == "down" &&
                    exhausted_actor_frame->animation_frame == 1U,
                "C0B2 exhausted transition did not advance on the eighth render heartbeat")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }
    for (std::uint8_t frame = 0U; frame < 8U; ++frame) {
        exhausted_actor_frame =
            scripts.actor_heartbeat(exhausted_actor_context);
    }
    if (!expect(exhausted_actor_frame.has_value() &&
                    exhausted_actor_frame->animation_id == "down" &&
                    exhausted_actor_frame->animation_frame == 1U &&
                    exhausted_actor_frame->actor_facts.lifecycle.active &&
                    exhausted_actor_frame->actor_facts.lifecycle.downed,
                "C0B2 exhausted transition did not retain its final frame and reserved actor flag")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }
    // ROM 0xAA14 -> 0xA9BE: a Wendigo (kind 0xE) whose C0B2 list finished
    // takes 0xAB02 (DEAD, 0x40) and then 0x1E514 (bclr #0,+0x10 ACTIVE).
    {
        auto wendigo = actor_context(
            "wendigo_k0e_none00", "field_wendigo_death_actor", 14U,
            ScriptActorActionKind::none, 0U, 0U, true);
        wendigo.dynamic_world_encounter_actor = true;
        set_actor_facts_from_fixture_record(wendigo, 0x25U);
        // Meters are Lua-owned after spawn, so seed stun 0 at spawn.
        auto stunned = wendigo.combatant.value_or(ScriptCombatantFacts{});
        stunned.physical_meter = 10U;
        stunned.mental_meter = 0U;
        wendigo.combatant = stunned;
        const bool spawned = scripts.actor_heartbeat(wendigo).has_value();
        wendigo.spawn = false;
        wendigo.phase = ScriptActorHeartbeatPhase::behavior;
        auto pass = scripts.actor_heartbeat(wendigo);
        const bool went_down = pass.has_value() &&
                               pass->animation_id == "down" &&
                               pass->actor_facts.lifecycle.downed;
        if (pass.has_value()) {
            wendigo.actor_facts = pass->actor_facts;
        }
        wendigo.phase = ScriptActorHeartbeatPhase::render;
        // Kind 14's ROM C0B2 list has eight entries at the Lua-owned rate;
        // let all eight source frames complete before the behavior pass.
        for (std::uint8_t frame = 0U; frame < 64U; ++frame) {
            scripts.actor_heartbeat(wendigo);
        }
        wendigo.phase = ScriptActorHeartbeatPhase::behavior;
        pass = scripts.actor_heartbeat(wendigo);
        if (!expect(spawned && went_down && pass.has_value() &&
                        pass->actor_facts.lifecycle.dead &&
                        !pass->actor_facts.lifecycle.active,
                    "Wendigo did not deactivate (0x1E514) after its death list")) {
            std::cerr << scripts.failure() << '\n';
            return 24;
        }
    }

    auto unresolved_weapon_seed = moving_projectile;
    auto unresolved_weapon_context = projectile_behavior_context(
        "field_weapon_slot_unresolved_seed", unresolved_weapon_seed);
    unresolved_weapon_context.projectile_action =
        ScriptWeaponActionId::warhawk;
    unresolved_weapon_context.projectile_attack_seed_pending = true;
    shooter_facts.action_profile_options.primary = true;
    unresolved_weapon_context.combatant = shooter_facts;
    unresolved_weapon_context.ai_random_bound =
        [](const std::uint16_t bound)
            -> std::optional<std::uint16_t> {
        return bound == 0U ? std::nullopt
                           : std::optional<std::uint16_t>{0U};
    };
    unresolved_weapon_context.projectile_terrain_probe =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileTerrainSample{false, true, false};
        };
    unresolved_weapon_context.projectile_collision_search =
        [](const std::uint16_t x, const std::uint16_t y) {
            return ScriptProjectileCollisionSearchResult{};
        };
    const auto unresolved_weapon_step =
        scripts.actor_heartbeat(unresolved_weapon_context);
    if (!expect(
            unresolved_weapon_step.has_value() &&
                unresolved_weapon_step->projectile_movement.has_value() &&
                unresolved_weapon_step->projectile_movement->state.phase ==
                    ScriptActorProjectilePhase::flying &&
                unresolved_weapon_step->projectile_movement->outcome ==
                    ScriptActorProjectileOutcome::none &&
                !unresolved_weapon_step->combat_meter_update.has_value(),
            "unresolved linked weapon profile retired the projectile or invented a hit result")) {
        std::cerr << scripts.failure() << '\n';
        return 24;
    }

    auto secondary_projectile = moving_projectile;
    secondary_projectile.role = ScriptActorProjectileRole::secondary;
    secondary_projectile.phase = ScriptActorProjectilePhase::flying;
    secondary_projectile.animation_finished = true;
    auto secondary_projectile_context = projectile_behavior_context(
        "field_weapon_slot_secondary", secondary_projectile);
    secondary_projectile_context.projectile_terrain_probe =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileTerrainSample{};
        };
    secondary_projectile_context.projectile_collision_search =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileCollisionSearchResult{};
        };
    const auto secondary_projectile_step =
        scripts.actor_heartbeat(secondary_projectile_context);
    if (!expect(
            secondary_projectile_step.has_value() &&
                secondary_projectile_step->projectile_movement.has_value() &&
                secondary_projectile_step->projectile_movement->state.phase ==
                    ScriptActorProjectilePhase::inactive &&
                secondary_projectile_step->projectile_movement->outcome ==
                    ScriptActorProjectileOutcome::retired &&
                !secondary_projectile_step->audio_event.has_value(),
            "Lua secondary projectile did not retire after its finite list completed")) {
        std::cerr << scripts.failure() << '\n';
        return 25;
    }

    auto stopped_projectile = moving_projectile;
    stopped_projectile.phase =
        ScriptActorProjectilePhase::awaiting_animation;
    stopped_projectile.animation_finished = true;
    // ROM 0x14F86 retires after the initial shot when no continuation remains.
    stopped_projectile.shots_remaining = 0U;
    auto stopped_projectile_context = projectile_behavior_context(
        "field_weapon_slot_stopped", stopped_projectile);
    stopped_projectile_context.projectile_terrain_probe =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileTerrainSample{};
        };
    stopped_projectile_context.projectile_collision_search =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileCollisionSearchResult{};
        };
    const auto stopped_projectile_step =
        scripts.actor_heartbeat(stopped_projectile_context);
    if (!expect(
            stopped_projectile_step.has_value() &&
                stopped_projectile_step->projectile_movement.has_value() &&
                stopped_projectile_step->projectile_movement->state.shots_remaining ==
                    0U &&
                stopped_projectile_step->projectile_movement->state.phase ==
                    ScriptActorProjectilePhase::inactive &&
                stopped_projectile_step->projectile_movement->outcome ==
                    ScriptActorProjectileOutcome::retired,
            "Lua stopped projectile did not retire after its source countdown expired")) {
        std::cerr << scripts.failure() << '\n';
        return 26;
    }

    auto burst_projectile = stopped_projectile;
    burst_projectile.impact_occurred = true;
    // ROM 0x152FA seeds two follow-up shots; 0x14F86 starts each in order.
    burst_projectile.shots_remaining = 2U;
    burst_projectile.bearing_degrees = 45.0;
    burst_projectile.burst_origin = {0x2345, 0x3456};
    burst_projectile.position = {
        20.0 + 0xABCD / 65536.0,
        30.0 + 0x1357 / 65536.0,
    };
    auto linked_projectile_context = projectile_behavior_context(
        "field_weapon_slot_linked", burst_projectile);
    linked_projectile_context.projectile_action =
        ScriptWeaponActionId::ak_97;
    linked_projectile_context.combatant =
        source_weapon_hit_context.combatant;
    std::uint32_t burst_attack_seed_rolls = 0U;
    linked_projectile_context.ai_random_bound =
        [&burst_attack_seed_rolls](const std::uint16_t bound)
            -> std::optional<std::uint16_t> {
        ++burst_attack_seed_rolls;
        return bound == 0U ? std::nullopt
                           : std::optional<std::uint16_t>{0U};
    };
    linked_projectile_context.projectile_terrain_probe =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileTerrainSample{};
        };
    linked_projectile_context.projectile_collision_search =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptProjectileCollisionSearchResult{};
        };
    const auto linked_projectile_step =
        scripts.actor_heartbeat(linked_projectile_context);
    const auto first_burst = linked_projectile_step.has_value() &&
        linked_projectile_step->projectile_movement.has_value()
        ? linked_projectile_step->projectile_movement->state
        : ScriptActorProjectileMovement{};
    // [C] ROM 0x14F86 changes the bearing by -0x400 then +0x800, and
    // 0x150E8 resolves motion at 128 directions with an approximately
    // 96-map-unit step. The Lua port derives these degree-space vectors
    // mathematically instead of replaying the ROM's sampled wave table.
    if (!expect(
            linked_projectile_step.has_value() &&
                linked_projectile_step->projectile_movement.has_value() &&
                first_burst.shots_remaining == 1U &&
                first_burst.phase == ScriptActorProjectilePhase::flying &&
                first_burst.bearing_degrees == 39.375 &&
                std::abs(first_burst.position.x -
                    (0x2345 + 0xABCD / 65536.0)) < 1.0e-9 &&
                std::abs(first_burst.position.y -
                    (0x3456 + 0x1357 / 65536.0)) < 1.0e-9 &&
                std::abs(first_burst.velocity.x -
                    expected_projectile_velocity(39.375).x) < 1.0e-9 &&
                std::abs(first_burst.velocity.y -
                    expected_projectile_velocity(39.375).y) < 1.0e-9 &&
                first_burst.remaining_flight_range ==
                    33.0 * 96.0 &&
                first_burst.animation_action ==
                    ScriptActorProjectileAnimationAction::restart &&
                first_burst.impact_occurred &&
                first_burst.attack_successes == 0U &&
                linked_projectile_step->projectile_movement->outcome ==
                    ScriptActorProjectileOutcome::burst_followup_restarted &&
                burst_attack_seed_rolls > 0U,
            "Lua did not restart the first source AK-97 burst ray at the saved origin with its -0x400 heading and fresh attack seed")) {
        std::cerr << scripts.failure() << '\n';
        return 27;
    }

    linked_projectile_context.spawn = false;
    linked_projectile_context.phase = ScriptActorHeartbeatPhase::render;
    linked_projectile_context.projectile_movement.reset();
    const auto burst_restart_frame =
        scripts.actor_heartbeat(linked_projectile_context);
    if (!expect(burst_restart_frame.has_value() &&
                    burst_restart_frame->animation_frame == 1U &&
                    !burst_restart_frame->animation_complete,
                "Lua did not restart the burst animation from frame zero")) {
        std::cerr << scripts.failure() << '\n';
        return 27;
    }

    auto second_burst_state = first_burst;
    second_burst_state.phase =
        ScriptActorProjectilePhase::awaiting_animation;
    second_burst_state.animation_finished = true;
    second_burst_state.animation_action =
        ScriptActorProjectileAnimationAction::unchanged;
    linked_projectile_context.phase = ScriptActorHeartbeatPhase::behavior;
    linked_projectile_context.projectile_movement = second_burst_state;
    const auto second_burst_step =
        scripts.actor_heartbeat(linked_projectile_context);
    const auto second_burst = second_burst_step.has_value() &&
        second_burst_step->projectile_movement.has_value()
        ? second_burst_step->projectile_movement->state
        : ScriptActorProjectileMovement{};
    if (!expect(second_burst_step.has_value() &&
                    second_burst_step->projectile_movement.has_value() &&
                    second_burst.shots_remaining == 0U &&
                    second_burst.bearing_degrees == 50.625 &&
                    std::abs(second_burst.velocity.x -
                        expected_projectile_velocity(50.625).x) < 1.0e-9 &&
                    std::abs(second_burst.velocity.y -
                        expected_projectile_velocity(50.625).y) < 1.0e-9 &&
                    second_burst.animation_action ==
                        ScriptActorProjectileAnimationAction::restart &&
                    second_burst.phase == ScriptActorProjectilePhase::flying &&
                    second_burst.impact_occurred &&
                    second_burst_step->projectile_movement->outcome ==
                        ScriptActorProjectileOutcome::burst_followup_restarted &&
                    burst_attack_seed_rolls > 1U,
                "Lua did not restart the final source AK-97 burst ray at the +0x800 heading and reroll its action pair")) {
        std::cerr << scripts.failure() << '\n';
        std::cerr << "second burst: present=" << second_burst_step.has_value()
                  << " state=" << (second_burst_step.has_value() &&
                         second_burst_step->projectile_movement.has_value())
                  << " shots_remaining=" << second_burst.shots_remaining
                  << " bearing=" << second_burst.bearing_degrees
                  << " velocity=" << second_burst.velocity.x
                  << ',' << second_burst.velocity.y
                  << " animation_action=" << static_cast<unsigned>(second_burst.animation_action)
                  << " phase=" << static_cast<unsigned>(second_burst.phase)
                  << " impact=" << second_burst.impact_occurred
                  << " outcome=" << (second_burst_step.has_value() &&
                         second_burst_step->projectile_movement.has_value()
                         ? static_cast<unsigned>(second_burst_step->projectile_movement->outcome)
                         : 999U)
                  << " rng=" << std::dec << burst_attack_seed_rolls << '\n';
        return 27;
    }

    auto final_burst_state = second_burst;
    final_burst_state.phase =
        ScriptActorProjectilePhase::awaiting_animation;
    final_burst_state.animation_finished = true;
    final_burst_state.animation_action =
        ScriptActorProjectileAnimationAction::unchanged;
    linked_projectile_context.projectile_movement = final_burst_state;
    const auto final_burst_step =
        scripts.actor_heartbeat(linked_projectile_context);
    if (!expect(final_burst_step.has_value() &&
                    final_burst_step->projectile_movement.has_value() &&
                    final_burst_step->projectile_movement->state.shots_remaining ==
                        0U &&
                    final_burst_step->projectile_movement->state.phase ==
                        ScriptActorProjectilePhase::inactive &&
                    final_burst_step->projectile_movement->outcome ==
                        ScriptActorProjectileOutcome::retired,
                "Lua did not retire the AK-97 primary after exactly three source burst rays")) {
        std::cerr << scripts.failure() << '\n';
        return 27;
    }

    auto sampled_bearing = stopped_projectile;
    sampled_bearing.impact_occurred = true;
    sampled_bearing.shots_remaining = 2U;
    sampled_bearing.bearing_degrees = 0xE200 * 360.0 / 65536.0;
    sampled_bearing.burst_origin = {0x2345, 0x3456};
    sampled_bearing.animation_finished = true;
    linked_projectile_context.projectile_movement = sampled_bearing;
    const auto questioned_source_sample_step =
        scripts.actor_heartbeat(linked_projectile_context);
    if (!expect(questioned_source_sample_step.has_value() &&
                    questioned_source_sample_step->projectile_movement.has_value() &&
                    questioned_source_sample_step->projectile_movement->state.bearing_degrees ==
                        312.1875 &&
                    std::abs(questioned_source_sample_step->projectile_movement->state.velocity.x -
                        expected_projectile_velocity(312.1875).x) < 1.0e-9 &&
                    std::abs(questioned_source_sample_step->projectile_movement->state.velocity.y -
                        expected_projectile_velocity(312.1875).y) < 1.0e-9,
                "Lua bearing vector did not preserve the 128-direction projectile step")) {
        std::cerr << scripts.failure() << '\n';
        if (questioned_source_sample_step.has_value() &&
            questioned_source_sample_step->projectile_movement.has_value()) {
            const auto& state =
                questioned_source_sample_step->projectile_movement->state;
            std::cerr << "bearing-sample degrees=" << state.bearing_degrees
                      << " velocity=" << state.velocity.x << ','
                      << state.velocity.y << " phase="
                      << static_cast<unsigned>(state.phase)
                      << " shots_remaining=" << state.shots_remaining
                      << " outcome=" << static_cast<unsigned>(
                             questioned_source_sample_step->projectile_movement->outcome)
                      << '\n';
        } else {
            std::cerr << "table-sample decision present="
                      << questioned_source_sample_step.has_value()
                      << " movement present="
                      << (questioned_source_sample_step.has_value() &&
                          questioned_source_sample_step->projectile_movement.has_value())
                      << '\n';
        }
        return 27;
    }

    const auto player_step_context = [](
                                        const std::string_view actor_id,
                                        const std::uint16_t initial_heading,
                                        const MovementDirection
                                            target_direction) {
        ScriptActorBehaviorContext context{};
        context.profile_id = "field_runner_k03_none00";
        context.entity_kind = 3U;
        context.instance_id = actor_id;
        context.initial_heading = initial_heading;
        context.spawn = true;
        context.movement_allowed = true;
        context.movement_input_direction = target_direction;
        context.movement_services_available = true;
        context.movement_state.position_x = 100U;
        context.movement_state.position_y = 100U;
        context.movement_state.heading = initial_heading;
        context.movement_state.animation_heading = initial_heading;
        context.movement_state.route_flags = 0x03U;
        // Use a small host movement distance; direction determines signed
        // X/Y components, matching the compass order recovered from ROM C002.
        context.movement_default_step_distance = 10;
        context.movement_collision_recovery =
            [](const std::uint16_t, const std::uint16_t,
               const std::int16_t, const std::uint8_t) {
                return ScriptMovementCollisionRecoveryResult{false, 0U};
            };
        return context;
    };

    auto clear_step_context = player_step_context(
        "movement_clear", 0U, MovementDirection::north);
    clear_step_context.movement_entity_flags = 0x08U;
    clear_step_context.movement_state.route_flags = 0x23U;
    std::size_t clear_collision_queries = 0U;
    clear_step_context.movement_collision =
        [&clear_collision_queries](const std::uint16_t x,
                                   const std::uint16_t y) {
            ++clear_collision_queries;
            const auto code = static_cast<std::int16_t>(
                x == 100U && y == 90U ? 0 : 1);
            return ScriptMovementCollisionResult{
                code, static_cast<std::uint16_t>(code)};
        };
    clear_step_context.movement_route_lookup =
        [](const std::uint16_t) { return ScriptMovementRouteFacts{}; };
    const auto clear_step = scripts.actor_heartbeat(clear_step_context);

    // ROM 0xB77E applies signed compass displacement to 16-bit world
    // coordinates. The native query owns that map-position boundary [C: 0xB77E, C002].
    auto wrapped_position_context = player_step_context(
        "movement_native_position_wrap", 0x4000U,
        MovementDirection::east);
    wrapped_position_context.movement_state.position_x = 0xFFFCU;
    std::uint16_t wrapped_candidate_x = 0U;
    wrapped_position_context.movement_collision =
        [&wrapped_candidate_x](const std::uint16_t x,
                              const std::uint16_t) {
            wrapped_candidate_x = x;
            return ScriptMovementCollisionResult{0, 0U};
        };
    wrapped_position_context.movement_route_lookup =
        [](const std::uint16_t) { return ScriptMovementRouteFacts{}; };
    const auto wrapped_position_step =
        scripts.actor_heartbeat(wrapped_position_context);

    auto route_step_context = player_step_context(
        "movement_route_fallback", 0x4000U,
        MovementDirection::east);
    std::size_t route_collision_queries = 0U;
    std::uint16_t observed_route_key = 0xFFFFU;
    route_step_context.movement_collision =
        [&route_collision_queries](const std::uint16_t x,
                                   const std::uint16_t y) {
            ++route_collision_queries;
            const auto code = static_cast<std::int16_t>(
                x == 110U && y == 100U ? 1 : 0);
            return ScriptMovementCollisionResult{
                code, static_cast<std::uint16_t>(code)};
        };
    route_step_context.movement_route_lookup =
        [&observed_route_key](const std::uint16_t key) {
            observed_route_key = key;
            return ScriptMovementRouteFacts{0, 1, 0U, 4U};
        };
    const auto route_step = scripts.actor_heartbeat(route_step_context);

    auto slide_step_context = player_step_context(
        "movement_diagonal_slide", 0x2000U,
        MovementDirection::north_east);
    std::size_t slide_collision_queries = 0U;
    slide_step_context.movement_collision =
        [&slide_collision_queries](const std::uint16_t x,
                                   const std::uint16_t y) {
            ++slide_collision_queries;
            if ((x == 110U && y == 90U) ||
                (x == 100U && y == 90U)) {
                return ScriptMovementCollisionResult{1, 1U};
            }
            return ScriptMovementCollisionResult{0, 0U};
        };
    slide_step_context.movement_route_lookup =
        [](const std::uint16_t) { return ScriptMovementRouteFacts{}; };
    const auto slide_step = scripts.actor_heartbeat(slide_step_context);

    // ROM 0xB77E preserves -0x3E when the actor recovery flag is set [C]. Recovery
    // receives that native value and the compass direction converted to its
    // source slot at the C++ boundary.
    auto pending_event_context = player_step_context(
        "movement_pending_world_event", 0x4000U,
        MovementDirection::east);
    pending_event_context.movement_entity_flags = 0x02U;
    pending_event_context.movement_state.route_flags = 0U;
    pending_event_context.movement_collision =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptMovementCollisionResult{-62, 0xFFC2U};
        };
    std::size_t pending_event_recoveries = 0U;
    std::int16_t recovered_source_collision = 0;
    std::uint8_t recovered_source_direction_slot = 0xFFU;
    pending_event_context.movement_collision_recovery =
        [&pending_event_recoveries, &recovered_source_collision,
         &recovered_source_direction_slot](
            const std::uint16_t, const std::uint16_t,
            const std::int16_t collision_code,
            const std::uint8_t direction_slot) {
            ++pending_event_recoveries;
            recovered_source_collision = collision_code;
            recovered_source_direction_slot = direction_slot;
            return ScriptMovementCollisionRecoveryResult{false, 0x20U};
        };
    pending_event_context.movement_route_lookup =
        [](const std::uint16_t) { return ScriptMovementRouteFacts{}; };
    const auto pending_event_step =
        scripts.actor_heartbeat(pending_event_context);

    auto reset_step_context = player_step_context(
        "movement_blocked_reset", 0x2000U,
        MovementDirection::east);
    std::size_t reset_collision_queries = 0U;
    reset_step_context.movement_collision =
        [&reset_collision_queries](const std::uint16_t x,
                                   const std::uint16_t y) {
            ++reset_collision_queries;
            const auto code = static_cast<std::int16_t>(
                x == 100U && y == 100U ? 0 : 1);
            return ScriptMovementCollisionResult{
                code, static_cast<std::uint16_t>(code)};
        };
    reset_step_context.movement_route_lookup =
        [](const std::uint16_t) { return ScriptMovementRouteFacts{}; };
    const auto reset_step = scripts.actor_heartbeat(reset_step_context);

    // ROM 0xB77E normalizes the same negative result to blocked when the
    // recovery flag is clear, so Lua routes around it without calling recovery [C].
    auto unflagged_negative_context = player_step_context(
        "movement_unflagged_negative_collision", 0x4000U,
        MovementDirection::east);
    std::size_t unflagged_negative_recoveries = 0U;
    unflagged_negative_context.movement_collision =
        [](const std::uint16_t x, const std::uint16_t y) {
            if (x == 110U && y == 100U) {
                return ScriptMovementCollisionResult{-62, 0xFFC2U};
            }
            return ScriptMovementCollisionResult{0, 0U};
        };
    unflagged_negative_context.movement_route_lookup =
        [](const std::uint16_t) {
            return ScriptMovementRouteFacts{0, 1, 0U, 4U};
        };
    unflagged_negative_context.movement_collision_recovery =
        [&unflagged_negative_recoveries](
            const std::uint16_t, const std::uint16_t,
            const std::int16_t, const std::uint8_t) {
            ++unflagged_negative_recoveries;
            return ScriptMovementCollisionRecoveryResult{false, 0U};
        };
    const auto unflagged_negative_step =
        scripts.actor_heartbeat(unflagged_negative_context);

    // ROM 0xB732 keeps low bits 2 recoverable in ordinary field movement, but
    // blocks them during a field transition, in scene 0x14, or in mode 2 [C].
    std::size_t ordinary_negative_recoveries = 0U;
    std::size_t scene_negative_recoveries = 0U;
    std::size_t mode_negative_recoveries = 0U;
    std::size_t transition_negative_recoveries = 0U;
    const auto negative_fallback_case = [&scripts, &player_step_context](
        const std::string_view actor_id, const std::uint16_t scene_id,
        const std::uint16_t collision_mode,
        const bool transition_active, std::size_t& recovery_calls) {
        auto context = player_step_context(
            actor_id, 0x4000U, MovementDirection::east);
        context.movement_entity_flags = 0x02U;
        context.movement_scene_id = scene_id;
        context.movement_collision_mode = collision_mode;
        context.movement_transition_active = transition_active;
        context.movement_collision = [](const std::uint16_t x,
                                        const std::uint16_t y) {
            if (x == 110U && y == 100U) {
                return ScriptMovementCollisionResult{1, 1U};
            }
            if (x == 100U && y == 90U) {
                return ScriptMovementCollisionResult{-62, 0xFFC2U};
            }
            return ScriptMovementCollisionResult{0, 0U};
        };
        context.movement_route_lookup = [](const std::uint16_t) {
            return ScriptMovementRouteFacts{0, 1, 0U, 4U};
        };
        context.movement_collision_recovery =
            [&recovery_calls](const std::uint16_t, const std::uint16_t,
                              const std::int16_t, const std::uint8_t) {
                ++recovery_calls;
                return ScriptMovementCollisionRecoveryResult{false, 0U};
            };
        return scripts.actor_heartbeat(context);
    };
    const auto ordinary_negative_fallback = negative_fallback_case(
        "movement_ordinary_negative_fallback", 0U, 0U, false,
        ordinary_negative_recoveries);
    const auto scene_negative_fallback = negative_fallback_case(
        "movement_alarm_scene_negative_fallback", 0x14U, 0U, false,
        scene_negative_recoveries);
    const auto mode_negative_fallback = negative_fallback_case(
        "movement_world_mode_negative_fallback", 0U, 2U, false,
        mode_negative_recoveries);
    const auto transition_negative_fallback = negative_fallback_case(
        "movement_transition_negative_fallback", 0U, 0U, true,
        transition_negative_recoveries);

    // ROM 0xB732 normalizes the initial negative probe to blocked in scene
    // 0x14 before the 0xB77E recovery branch can run [C].
    auto policy_blocked_initial_context = player_step_context(
        "movement_policy_blocked_initial", 0x4000U,
        MovementDirection::east);
    policy_blocked_initial_context.movement_entity_flags = 0x02U;
    policy_blocked_initial_context.movement_scene_id = 0x14U;
    policy_blocked_initial_context.movement_collision =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptMovementCollisionResult{-62, 0xFFC2U};
        };
    std::size_t policy_blocked_initial_recoveries = 0U;
    policy_blocked_initial_context.movement_collision_recovery =
        [&policy_blocked_initial_recoveries](
            const std::uint16_t, const std::uint16_t,
            const std::int16_t, const std::uint8_t) {
            ++policy_blocked_initial_recoveries;
            return ScriptMovementCollisionRecoveryResult{false, 0U};
        };
    policy_blocked_initial_context.movement_route_lookup =
        [](const std::uint16_t) {
            return ScriptMovementRouteFacts{0, 1, 0U, 4U};
        };
    const auto policy_blocked_initial_step =
        scripts.actor_heartbeat(policy_blocked_initial_context);

    // ROM 0xBBC8 stores fallback direction ordinals. The adapter maps every
    // ordinal to a compass name before Lua selects and probes the route [C].
    const std::array<std::pair<std::uint16_t, std::uint16_t>, 8>
        route_direction_offsets{{
            {0U, 0xFFF6U}, {10U, 0xFFF6U}, {10U, 0U}, {10U, 10U},
            {0U, 10U}, {0xFFF6U, 10U}, {0xFFF6U, 0U},
            {0xFFF6U, 0xFFF6U}}};
    bool all_route_directions_translated = true;
    for (std::uint16_t direction = 0U; direction < 8U; ++direction) {
        const auto actor_id =
            "movement_route_direction_" + std::to_string(direction);
        auto context = player_step_context(
            actor_id, 0x4000U, MovementDirection::east);
        std::size_t probes = 0U;
        std::uint16_t observed_route_key = 0xFFFFU;
        context.movement_collision = [&probes](const std::uint16_t,
                                                const std::uint16_t) {
            ++probes;
            return probes == 1U
                       ? ScriptMovementCollisionResult{1, 1U}
                       : ScriptMovementCollisionResult{0, 0U};
        };
        context.movement_route_lookup =
            [&observed_route_key, direction](const std::uint16_t key) {
                observed_route_key = key;
                return ScriptMovementRouteFacts{
                    0, 1, direction,
                    static_cast<std::uint16_t>((direction + 4U) & 7U)};
            };
        const auto step = scripts.actor_heartbeat(context);
        const auto expected_x = static_cast<std::uint16_t>(
            100U + static_cast<std::int16_t>(route_direction_offsets[direction].first));
        const auto expected_y = static_cast<std::uint16_t>(
            100U + static_cast<std::int16_t>(route_direction_offsets[direction].second));
        all_route_directions_translated =
            all_route_directions_translated && step.has_value() &&
            step->movement_step.has_value() &&
            step->movement_step->outcome ==
                ScriptActorMovementStep::Outcome::accepted &&
            step->movement_step->state.position_x == expected_x &&
            step->movement_step->state.position_y == expected_y &&
            observed_route_key == 4U && probes == 2U;
    }
    // ROM C002 stores north as (0,-40), east as (40,0), and northeast as
    // (40,-40). These checks inject a 10-unit distance and exercise the same
    // signed compass vectors without passing C002's word array into Lua [C].
    // ROM 0xBADE records a blocked cardinal direction; 0xB442 requests the
    // reset marker. Lua returns those outcomes by name for native translation.
    // ROM 0xAC5E tests FFDF64 only for zero; Lua consumes that as a boolean
    // while the host keeps the complete terrain result for source side effects.
    if (!expect(
            clear_step.has_value() && clear_step->movement_step.has_value() &&
                clear_step->movement_step->outcome ==
                    ScriptActorMovementStep::Outcome::accepted &&
                clear_step->movement_step->state.position_x == 100U &&
                clear_step->movement_step->state.position_y == 90U &&
                clear_step->movement_step->state.clear_pending_event &&
                clear_step->movement_step->state.substate_update ==
                    ScriptMovementSubstateUpdate::direct_translation &&
                clear_step->movement_step->state.route_flags == 0x03U &&
                clear_step->movement_step->state.terrain_collision_code == 0U &&
                clear_collision_queries == 1U &&
                wrapped_position_step.has_value() &&
                wrapped_position_step->movement_step.has_value() &&
                wrapped_position_step->movement_step->state.position_x == 6U &&
                wrapped_candidate_x == 6U &&
                route_step.has_value() && route_step->movement_step.has_value() &&
                route_step->movement_step->state.position_x == 100U &&
                route_step->movement_step->state.position_y == 90U &&
                route_step->movement_step->state.clear_collision_recovery &&
                observed_route_key == 4U && route_collision_queries == 2U &&
                slide_step.has_value() && slide_step->movement_step.has_value() &&
                slide_step->movement_step->state.position_x == 110U &&
                slide_step->movement_step->state.position_y == 100U &&
                slide_step->movement_step->state.route_update.kind ==
                    ScriptMovementRouteUpdate::Kind::blocked_by_direction &&
                slide_step->movement_step->state.route_update.direction ==
                    ScriptCardinalDirection::north &&
                slide_step->movement_step->state.substate_update ==
                    ScriptMovementSubstateUpdate::cardinal_fallback &&
                slide_step->movement_step->state.cardinal_fallback_direction ==
                    ScriptCardinalDirection::north &&
                slide_step->movement_step->state.mark_directional_fallback &&
                slide_collision_queries == 3U &&
                pending_event_step.has_value() &&
                pending_event_step->movement_step.has_value() &&
                pending_event_step->movement_step->state.route_flags == 0x20U &&
                pending_event_step->movement_step->state.position_x == 110U &&
                pending_event_step->movement_step->state.terrain_collision_code ==
                    0xFFC2U &&
                pending_event_recoveries == 1U &&
                recovered_source_collision == -62 &&
                recovered_source_direction_slot == 4U &&
                reset_step.has_value() && reset_step->movement_step.has_value() &&
                reset_step->movement_step->outcome ==
                    ScriptActorMovementStep::Outcome::reset &&
                reset_step->movement_current_heading == 0x4000U &&
                reset_step->movement_step->state.route_flags == 0x01U &&
                reset_step->movement_step->state.mark_reset_after_block &&
                reset_step->movement_step->state.route_update.kind ==
                    ScriptMovementRouteUpdate::Kind::reset &&
                source_route_status_after_script_update(
                    9, clear_step->movement_step->state.route_update) == 9 &&
                source_route_status_after_script_update(
                    9, slide_step->movement_step->state.route_update) == 0 &&
                source_route_status_after_script_update(
                    9, reset_step->movement_step->state.route_update) == -1 &&
                source_route_status_after_script_update(
                    9, ScriptMovementRouteUpdate{
                           ScriptMovementRouteUpdate::Kind::blocked_by_direction,
                           ScriptCardinalDirection::east}) == 2 &&
                source_route_status_after_script_update(
                    9, ScriptMovementRouteUpdate{
                           ScriptMovementRouteUpdate::Kind::blocked_by_direction,
                           ScriptCardinalDirection::south}) == 4 &&
                source_movement_substate_for_cardinal_direction(
                    ScriptCardinalDirection::north) == 0U &&
                source_movement_substate_for_cardinal_direction(
                    ScriptCardinalDirection::east) == 2U &&
                source_movement_substate_for_cardinal_direction(
                    ScriptCardinalDirection::south) == 4U &&
                source_movement_substate_for_cardinal_direction(
                    ScriptCardinalDirection::west) == 6U &&
                reset_step->animation_id == "idle" &&
                reset_step->direction == 2U &&
                unflagged_negative_step.has_value() &&
                unflagged_negative_step->movement_step.has_value() &&
                unflagged_negative_step->movement_step->state.position_x ==
                    100U &&
                unflagged_negative_step->movement_step->state.position_y ==
                    90U &&
                unflagged_negative_recoveries == 0U &&
                ordinary_negative_fallback.has_value() &&
                ordinary_negative_fallback->movement_step.has_value() &&
                ordinary_negative_fallback->movement_step->outcome ==
                    ScriptActorMovementStep::Outcome::accepted &&
                ordinary_negative_fallback->movement_step->state.position_y ==
                    90U &&
                ordinary_negative_recoveries == 0U &&
                scene_negative_fallback.has_value() &&
                scene_negative_fallback->movement_step.has_value() &&
                scene_negative_fallback->movement_step->outcome ==
                    ScriptActorMovementStep::Outcome::reset &&
                scene_negative_recoveries == 0U &&
                mode_negative_fallback.has_value() &&
                mode_negative_fallback->movement_step.has_value() &&
                mode_negative_fallback->movement_step->outcome ==
                    ScriptActorMovementStep::Outcome::reset &&
                mode_negative_recoveries == 0U &&
                transition_negative_fallback.has_value() &&
                transition_negative_fallback->movement_step.has_value() &&
                transition_negative_fallback->movement_step->outcome ==
                    ScriptActorMovementStep::Outcome::reset &&
                transition_negative_recoveries == 0U &&
                policy_blocked_initial_step.has_value() &&
                policy_blocked_initial_step->movement_step.has_value() &&
                policy_blocked_initial_step->movement_step->outcome ==
                    ScriptActorMovementStep::Outcome::reset &&
                policy_blocked_initial_recoveries == 0U &&
                all_route_directions_translated &&
                clear_step->animation_id == "walk" &&
                route_step->animation_id == "walk" &&
                reset_collision_queries == 4U,
            "Lua movement policy did not preserve event retry state or resolve clear, route, slide, and reset cases")) {
        std::cerr << scripts.failure() << '\n';
        const auto route_flags = [](const auto& decision) {
            return decision.has_value() && decision->movement_step.has_value()
                ? static_cast<unsigned>(decision->movement_step->state.route_flags)
                : 0U;
        };
        std::cerr << "movement route flags: clear=0x" << std::hex
                  << route_flags(clear_step) << ",reset=0x"
                  << route_flags(reset_step) << std::dec << '\n';
        return 18;
    }

    const auto accept_attribute_step =
        [](const std::uint16_t, const std::uint16_t) {
            return ScriptMovementCollisionResult{0, 0U};
        };
    const auto attribute_move = [&](const std::string& actor_id,
                                    const std::uint8_t quickness,
                                    const bool activity,
                                    const bool on_screen) {
        auto context = player_step_context(
            actor_id, 0x4000U, MovementDirection::east);
        context.movement_entity_flags = 0x0FU;
        context.world_activity_active = activity;
        context.source_projection_active = on_screen;
        ScriptCombatantFacts facts{};
        facts.attributes.quickness = quickness;
        context.combatant = facts;
        context.movement_collision = accept_attribute_step;
        context.movement_route_lookup =
            [](const std::uint16_t) { return ScriptMovementRouteFacts{}; };
        return scripts.actor_heartbeat(context);
    };
    const auto calm_runner = attribute_move(
        "movement_attribute_calm", 3U, false, true);
    const auto alert_quickness_3 = attribute_move(
        "movement_attribute_q3", 3U, true, true);
    const auto alert_quickness_5 = attribute_move(
        "movement_attribute_q5", 5U, true, true);
    const auto offscreen_runner = attribute_move(
        "movement_attribute_offscreen", 3U, true, false);
    const auto stepped_x = [](const std::optional<ScriptActorBehaviorDecision>&
                                  step) -> std::optional<std::uint16_t> {
        if (!step.has_value() || !step->movement_step.has_value() ||
            step->movement_step->outcome !=
                ScriptActorMovementStep::Outcome::accepted) {
            return std::nullopt;
        }
        return step->movement_step->state.position_x;
    };
    if (!expect(
            stepped_x(calm_runner) == std::optional<std::uint16_t>{130U} &&
                stepped_x(alert_quickness_3) ==
                    std::optional<std::uint16_t>{116U} &&
                stepped_x(alert_quickness_5) ==
                    std::optional<std::uint16_t>{122U} &&
                stepped_x(offscreen_runner) ==
                    std::optional<std::uint16_t>{140U},
            "0xB574 did not step the on-screen runner at 30, Quickness 3/5 at 16/22, or the off-screen runner at 40")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    const auto field_interaction_text_keys =
        scripts.string_map("field_interactions", "text_keys");
    bool field_interaction_text_map_valid =
        field_interaction_text_keys.has_value() &&
        field_interaction_text_keys->size() == 22U;
    if (field_interaction_text_map_valid) {
        for (const auto& entry : *field_interaction_text_keys) {
            field_interaction_text_map_valid =
                field_interaction_text_map_valid &&
                scripts.dialogue_text(entry.second) != nullptr;
        }
    }
    if (!expect(
            field_interaction_text_map_valid &&
                field_interaction_text_keys->at("door_title") ==
                    "field.maglock.door.title" &&
                field_interaction_text_keys->at("security_floor_fifth") ==
                    "field.security-terminal.floor.4",
            "Lua field-interaction outcomes or ROM text keys did not load")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto* resource_main_title =
        scripts.dialogue_text("field.activity.main_menu.title");
    const auto* resource_main_cyberspace = scripts.dialogue_text(
        "field.activity.main_menu.option.cyberspace");
    const auto* resource_main_exit =
        scripts.dialogue_text("field.activity.main_menu.option.exit");
    if (!expect(resource_main_title != nullptr &&
                    *resource_main_title == "Main Menu" &&
                    resource_main_cyberspace != nullptr &&
                    *resource_main_cyberspace == "Cyberspace" &&
                    resource_main_exit != nullptr &&
                    *resource_main_exit == "Exit",
                "Lua resource-scene main-menu labels were not preserved by extraction")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto stoker_speaker = scripts.speaker_profile("stoker");
    if (!expect(stoker_speaker.has_value() &&
                    stoker_speaker->id == "stoker" &&
                    stoker_speaker->name == "Stoker" &&
                    stoker_speaker->text_profile == "stoker.motel" &&
                    stoker_speaker->portrait_alias ==
                        "dialogue.portraits.stoker.motel",
                "Lua dialogue speaker properties did not load")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto haggard_speaker =
        scripts.speaker_profile("haggard_man_event");
    if (!expect(haggard_speaker.has_value() &&
                    haggard_speaker->name == "Haggard-man encounter" &&
                    haggard_speaker->text_profile == "field.world_event" &&
                    haggard_speaker->portrait_alias ==
                        "dialogue.portraits.vid.phone.gregory.wilns",
                "Haggard encounter portrait binding did not load")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto ricky_speaker = scripts.speaker_profile("ricky");
    const auto ricky_success_keys = scripts.dialogue_event_text_keys(
        "ricky", "runner.ricky", "hire.success");
    const auto* ricky_hire_label =
        scripts.dialogue_text("runner.ricky.option.hire");
    if (!expect(ricky_speaker.has_value() &&
                    ricky_speaker->name == "Ricky" &&
                    ricky_speaker->text_profile == "runner.ricky" &&
                    ricky_speaker->portrait_alias ==
                        "field.hud.party.face.3.palette.0" &&
                    ricky_success_keys.has_value() &&
                    ricky_success_keys->title_key ==
                        "runner.ricky.hire.success" &&
                    ricky_hire_label != nullptr &&
                    *ricky_hire_label ==
                        "I'm lookin' for a good 'runner.  Care to sign on?",
                "Ricky's hire dialogue or HUD portrait binding did not load")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto arrival_keys = scripts.dialogue_event_text_keys(
        "stoker", "stoker.motel", "arrival");
    const auto farewell_keys = scripts.dialogue_event_text_keys(
        "stoker", "stoker.motel", "leave");
    if (!expect(arrival_keys.has_value() &&
                    arrival_keys->title_key ==
                        "stoker.motel.arrival.title" &&
                    arrival_keys->continuation_key ==
                        "stoker.motel.arrival.more" &&
                    farewell_keys.has_value() &&
                    farewell_keys->title_key == "stoker.motel.leave.title" &&
                    farewell_keys->continuation_key.empty(),
                "Lua dialogue events did not resolve explicit text keys")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    ScriptMenuDefinition stoker_manager_menu{};
    stoker_manager_menu.id = "manager";
    stoker_manager_menu.text_profile = "stoker.motel";
    stoker_manager_menu.speaker_id = "stoker";
    stoker_manager_menu.choices = {
        {"crash", {}}, {"leave", {}}, {"package", {}}};
    const auto stoker_manager_content =
        scripts.resolve_dialogue_menu(stoker_manager_menu);
    ScriptMenuDefinition stoker_debt_menu{};
    stoker_debt_menu.id = "debt";
    stoker_debt_menu.text_profile = "stoker.motel";
    stoker_debt_menu.speaker_id = "stoker";
    stoker_debt_menu.choices = {
        {"debt-payment", {}}, {"jump-house", {}}};
    const auto stoker_debt_content =
        scripts.resolve_dialogue_menu(stoker_debt_menu);
    if (!expect(stoker_manager_content.has_value() &&
                    stoker_manager_content->title_key ==
                        "stoker.motel.manager.title" &&
                    stoker_manager_content->choices.size() == 3U &&
                    stoker_manager_content->choices[0].label_key ==
                        "stoker.motel.option.crash" &&
                    stoker_manager_content->choices[1].label_key ==
                        "stoker.motel.option.leave" &&
                    stoker_manager_content->choices[2].label_key ==
                        "stoker.motel.option.package" &&
                    stoker_debt_content.has_value() &&
                    stoker_debt_content->title_key ==
                        "stoker.motel.debt.title" &&
                    stoker_debt_content->choices[0].label_key ==
                        "stoker.motel.option.debt-payment" &&
                    stoker_debt_content->choices[1].label_key ==
                        "stoker.motel.option.jump-house",
                "Lua dialogue menus did not resolve explicit choice text")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    stoker_manager_menu.speaker_id.clear();
    const auto shared_manager_content =
        scripts.resolve_dialogue_menu(stoker_manager_menu);
    if (!expect(shared_manager_content.has_value() &&
                    shared_manager_content->title_key ==
                        "stoker.motel.manager.title" &&
                    shared_manager_content->choices.size() == 3U,
                "motel menu text was incorrectly coupled to a speaker")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto mode_prompt_content = [&](const std::uint8_t mode,
                                         const std::uint8_t event_code,
                                         const std::int8_t alternate_result,
                                         const std::string_view service_id) {
        ScriptFieldModeContext context{mode, event_code, alternate_result};
        context.service_id = service_id;
        scripts.set_field_mode_context(context);
        return scripts.string_map("field_mode", "mode_text_content");
    };
    const auto ares_intro = mode_prompt_content(2U, 11U, 0, "");
    const auto ares_handoff = mode_prompt_content(2U, 11U, -1, "");
    const auto ares_payment = mode_prompt_content(2U, 11U, 1, "");
    const auto little_chiba_intro = mode_prompt_content(2U, 1U, 0, "");
    const auto little_chiba_handoff = mode_prompt_content(2U, 1U, -1, "");
    const auto little_chiba_payment = mode_prompt_content(2U, 1U, 1, "");
    const auto wire_masters_intro =
        mode_prompt_content(5U, 2U, 0, "wire_masters");
    const auto wire_masters_handoff =
        mode_prompt_content(5U, 2U, -1, "wire_masters");
    const auto wire_masters_payment =
        mode_prompt_content(5U, 2U, 1, "wire_masters");
    const auto merlins_lore_intro =
        mode_prompt_content(5U, 3U, 0, "merlins_lore");
    const auto merlins_lore_handoff =
        mode_prompt_content(5U, 3U, -1, "merlins_lore");
    const auto merlins_lore_payment =
        mode_prompt_content(5U, 3U, 1, "merlins_lore");
    const auto microtronics_intro =
        mode_prompt_content(5U, 4U, 0, "microtronics");
    const auto microtronics_handoff =
        mode_prompt_content(5U, 4U, -1, "microtronics");
    const auto microtronics_payment =
        mode_prompt_content(5U, 4U, 1, "microtronics");
    const auto weapons_world_intro =
        mode_prompt_content(5U, 5U, 0, "weapons_world");
    const auto weapons_world_handoff =
        mode_prompt_content(5U, 5U, -1, "weapons_world");
    const auto weapons_world_payment =
        mode_prompt_content(5U, 5U, 1, "weapons_world");
    const auto unmatched_mode_prompt = mode_prompt_content(2U, 2U, 0, "");
    const auto unnamed_renraku_service_prompt =
        mode_prompt_content(5U, 4U, 0, "");
    // ROM 0x1FDBE handles Scene 7/event 0 through the fieldExitPrompt task
    // (salish_medicine_lodge), so the mode-text selector has no lodge copy
    // and must not touch FFFC1E bit 24.
    scripts.set_story_state({{"medicine_lodge_turned_away", false}});
    const auto medicine_lodge_mode_prompt = mode_prompt_content(
        kMedicineLodgeSourceMode, kMedicineLodgeExitEventCode, 0, "");
    const auto valid_mode_prompt = [&](const auto& content,
                                       const std::string_view text_key,
                                       const std::string_view portrait_alias) {
        const bool valid = content.has_value() &&
               (content->size() == 3U ||
                (content->size() == 4U &&
                 content->count("route_after") != 0U)) &&
               content->at("status") == "matched" &&
               content->at("text_key") == text_key &&
               content->at("portrait_alias") == portrait_alias &&
               scripts.dialogue_text(text_key) != nullptr;
        if (!valid) {
            std::cerr << "invalid field-mode prompt expected=" << text_key;
            if (content.has_value()) {
                const auto value = [&](const std::string_view key) {
                    const auto found = content->find(std::string(key));
                    return found == content->end() ? std::string("<missing>")
                                                   : found->second;
                };
                std::cerr << " status=" << value("status")
                          << " text=" << value("text_key")
                          << " portrait=" << value("portrait_alias");
            } else {
                std::cerr << " result=<none>";
            }
            std::cerr << " dialogue_present="
                      << (scripts.dialogue_text(text_key) != nullptr)
                      << '\n';
        }
        return valid;
    };
    if (!expect(valid_mode_prompt(ares_intro,
                                  "field.mode.ares.store_intro",
                                  "field.mode.entry.ares.sprite") &&
                    valid_mode_prompt(ares_handoff,
                                      "field.mode.ares.package_handoff",
                                      "field.mode.entry.ares.sprite") &&
                    valid_mode_prompt(ares_payment,
                                      "field.mode.ares.package_payment",
                                      "field.mode.entry.ares.sprite") &&
                    valid_mode_prompt(
                        little_chiba_intro,
                        "field.mode.little_chiba.description",
                        "field.mode.entry.little.chiba.sprite") &&
                    valid_mode_prompt(
                        little_chiba_handoff,
                        "field.mode.little_chiba.package_handoff",
                        "field.mode.entry.little.chiba.sprite") &&
                    valid_mode_prompt(
                        little_chiba_payment,
                        "field.mode.little_chiba.package_payment",
                        "field.mode.entry.little.chiba.sprite") &&
                    valid_mode_prompt(
                        wire_masters_intro,
                        "field.mode.wire_masters.store_intro",
                        "field.mode.entry.renraku.arcology.sprite") &&
                    valid_mode_prompt(
                        wire_masters_handoff,
                        "field.mode.wire_masters.package_handoff",
                        "field.mode.entry.renraku.arcology.sprite") &&
                    valid_mode_prompt(
                        wire_masters_payment,
                        "field.mode.wire_masters.package_payment",
                        "field.mode.entry.renraku.arcology.sprite") &&
                    valid_mode_prompt(
                        merlins_lore_intro,
                        "field.mode.merlins_lore.store_intro",
                        "field.mode.entry.renraku.arcology.sprite") &&
                    valid_mode_prompt(
                        merlins_lore_handoff,
                        "field.mode.merlins_lore.package_handoff",
                        "field.mode.entry.renraku.arcology.sprite") &&
                    valid_mode_prompt(
                        merlins_lore_payment,
                        "field.mode.merlins_lore.package_payment",
                        "field.mode.entry.renraku.arcology.sprite") &&
                    valid_mode_prompt(
                        microtronics_intro,
                        "field.mode.microtronics.store_intro",
                        "field.mode.entry.renraku.arcology.sprite") &&
                    valid_mode_prompt(
                        microtronics_handoff,
                        "field.mode.microtronics.package_handoff",
                        "field.mode.entry.renraku.arcology.sprite") &&
                    valid_mode_prompt(
                        microtronics_payment,
                        "field.mode.microtronics.package_payment",
                        "field.mode.entry.renraku.arcology.sprite") &&
                    valid_mode_prompt(
                        weapons_world_intro,
                        "field.mode.weapons_world.store_intro",
                        "field.mode.entry.ares.sprite") &&
                    valid_mode_prompt(
                        weapons_world_handoff,
                        "field.mode.weapons_world.package_handoff",
                        "field.mode.entry.ares.sprite") &&
                    valid_mode_prompt(
                        weapons_world_payment,
                        "field.mode.weapons_world.package_payment",
                        "field.mode.entry.ares.sprite") &&
                    medicine_lodge_mode_prompt.has_value() &&
                    medicine_lodge_mode_prompt->at("status") == "unmatched" &&
                    !scripts.story_state().at(
                        "medicine_lodge_turned_away") &&
                    unmatched_mode_prompt.has_value() &&
                    unmatched_mode_prompt->at("status") == "unmatched" &&
                    unmatched_mode_prompt->at("text_key") == "none" &&
                    unmatched_mode_prompt->at("portrait_alias") == "none" &&
                    unnamed_renraku_service_prompt.has_value() &&
                    unnamed_renraku_service_prompt->at("status") ==
                        "unmatched" &&
                    unnamed_renraku_service_prompt->at("text_key") ==
                        "none" &&
                    unnamed_renraku_service_prompt->at("portrait_alias") ==
                        "none",
                "Lua field-mode context did not select the ROM Ares text branches")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto* arrival_text =
        scripts.dialogue_text("stoker.motel.arrival.title");
    const auto* fifth_floor_text =
        scripts.dialogue_text("field.security-terminal.floor.4");
    const auto* renraku_entry_text =
        scripts.dialogue_text("renraku.offices.page.entry");
    const auto* wire_masters_intro_text =
        scripts.dialogue_text("field.mode.wire_masters.store_intro");
    const auto* merlins_lore_intro_text =
        scripts.dialogue_text("field.mode.merlins_lore.store_intro");
    const auto* microtronics_intro_text =
        scripts.dialogue_text("field.mode.microtronics.store_intro");
    const auto* weapons_world_intro_text =
        scripts.dialogue_text("field.mode.weapons_world.store_intro");
    const auto* fuchi_entry_text =
        scripts.dialogue_text("penumbra.fuchi.page.entry");
    const auto* gates_entry_text =
        scripts.dialogue_text("gates.undersound.page.entry");
    if (!expect(arrival_text != nullptr &&
                    arrival_text->find("Stoker's Coffin Motel") !=
                        std::string::npos &&
                    fifth_floor_text != nullptr &&
                    fifth_floor_text->find("fifth floor.") !=
                        std::string::npos &&
                    renraku_entry_text != nullptr &&
                    renraku_entry_text->find("past the foyer") !=
                        std::string::npos &&
                    wire_masters_intro_text != nullptr &&
                    wire_masters_intro_text->find("cybernetic installers") !=
                        std::string::npos &&
                    merlins_lore_intro_text != nullptr &&
                    merlins_lore_intro_text->find("premier magic shop") !=
                        std::string::npos &&
                    microtronics_intro_text != nullptr &&
                    microtronics_intro_text->find("serious decker") !=
                        std::string::npos &&
                    weapons_world_intro_text != nullptr &&
                    weapons_world_intro_text->find("division of Ares") !=
                        std::string::npos &&
                    fuchi_entry_text != nullptr &&
                    fuchi_entry_text->find("cyber-heart") !=
                        std::string::npos &&
                    gates_entry_text != nullptr &&
                    gates_entry_text->find("Mr. Ogami") !=
                        std::string::npos,
                "ROM-derived Lua dialogue content did not load")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto startup_options =
        scripts.menu("startup", "options", "startup", "options");
    const auto startup_save_slots =
        scripts.menu("startup", "save_slots", "startup", "save_slots");
    const auto startup_archetypes =
        scripts.menu("startup", "archetypes", "startup", "archetypes");
    const auto startup_archetype_portraits =
        scripts.string_map("startup", "archetype_portraits");
    const auto startup_text_keys =
        scripts.string_map("startup", "text_keys");
    const auto opening_text_keys =
        scripts.string_map("startup", "opening_text_keys");
    const auto startup_text_key_matches =
        [&startup_text_keys](const std::string_view id,
                             const std::string_view key) {
            if (!startup_text_keys.has_value()) {
                return false;
            }
            const auto found = startup_text_keys->find(std::string(id));
            return found != startup_text_keys->end() &&
                   found->second == key;
        };
    const auto* startup_title =
        scripts.dialogue_text("startup.options.title");
    const auto* startup_separator =
        scripts.dialogue_text("startup.options.separator");
    const auto* startup_gator =
        scripts.dialogue_text("startup.option.gator_shaman");
    const auto* startup_gator_suffix =
        scripts.dialogue_text("startup.archetype.gator_shaman.suffix");
    const auto* startup_no_save =
        scripts.dialogue_text("startup.message.no_save.3");
    const auto* startup_save_success =
        scripts.dialogue_text("startup.message.save_success.2");
    if (!expect(startup_options.has_value() &&
                    startup_options->title_key ==
                        "startup.options.title" &&
                    startup_options->choices.size() == 2U &&
                    startup_options->choices[0].id == "new_game" &&
                    startup_options->choices[0].label_key ==
                        "startup.option.new_game" &&
                    startup_options->choices[1].id == "load_game" &&
                    startup_options->choices[1].label_key ==
                        "startup.option.load_game" &&
                    startup_save_slots.has_value() &&
                    startup_save_slots->title_key.empty() &&
                    startup_save_slots->choices.size() == 2U &&
                    startup_save_slots->choices[0].id == "slot_one" &&
                    startup_save_slots->choices[0].label_key ==
                        "startup.option.slot_one" &&
                    startup_save_slots->choices[1].id == "slot_two" &&
                    startup_save_slots->choices[1].label_key ==
                        "startup.option.slot_two" &&
                    startup_archetypes.has_value() &&
                    startup_archetypes->choices.size() == 3U &&
                    startup_archetypes->choices[0].id == "samurai" &&
                    startup_archetypes->choices[0].label_key ==
                        "startup.option.samurai" &&
                    startup_archetypes->choices[1].id == "decker" &&
                    startup_archetypes->choices[1].label_key ==
                        "startup.option.decker" &&
                    startup_archetypes->choices[2].id == "gator_shaman" &&
                    startup_archetypes->choices[2].label_key ==
                        "startup.option.gator_shaman" &&
                    startup_archetype_portraits.has_value() &&
                    startup_archetype_portraits->size() == 3U &&
                    startup_archetype_portraits->at("samurai") ==
                        "menu.field.runner.portrait.0" &&
                    startup_archetype_portraits->at("decker") ==
                        "menu.field.runner.portrait.1" &&
                    startup_archetype_portraits->at("gator_shaman") ==
                        "menu.field.runner.portrait.2" &&
                    startup_text_keys.has_value() &&
                    startup_text_keys->size() == 13U &&
                    startup_text_key_matches(
                        "options_title", "startup.options.title") &&
                    startup_text_key_matches(
                        "options_separator", "startup.options.separator") &&
                    startup_text_key_matches(
                        "archetype_heading_choose",
                        "startup.archetype.heading.choose") &&
                    startup_text_key_matches(
                        "archetype_heading_archetype",
                        "startup.archetype.heading.archetype") &&
                    startup_text_key_matches(
                        "archetype_separator",
                        "startup.archetype.separator") &&
                    startup_text_key_matches(
                        "archetype_gator_suffix",
                        "startup.archetype.gator_shaman.suffix") &&
                    startup_text_key_matches(
                        "no_save_0", "startup.message.no_save.0") &&
                    startup_text_key_matches(
                        "no_save_1", "startup.message.no_save.1") &&
                    startup_text_key_matches(
                        "no_save_2", "startup.message.no_save.2") &&
                    startup_text_key_matches(
                        "no_save_3", "startup.message.no_save.3") &&
                    startup_text_key_matches(
                        "save_success_0", "startup.message.save_success.0") &&
                    startup_text_key_matches(
                        "save_success_1", "startup.message.save_success.1") &&
                    startup_text_key_matches(
                        "save_success_2", "startup.message.save_success.2") &&
                    startup_title != nullptr &&
                    *startup_title == " Start Options" &&
                    startup_separator != nullptr &&
                    *startup_separator ==
                        std::string("[") + std::string(13U, '\\') &&
                    startup_gator != nullptr &&
                    *startup_gator == "  Gator" &&
                    startup_gator_suffix != nullptr &&
                    *startup_gator_suffix == "    Shaman" &&
                    startup_no_save != nullptr &&
                    *startup_no_save == "     saved here!" &&
                    startup_save_success != nullptr &&
                    *startup_save_success ==
                        "to run in the shadows.",
                "startup Lua menu choices or original text did not load")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto maglock_intro_menu = scripts.menu(
        "field_interactions", "maglock_intro", "field.maglock", "door");
    const auto maglock_actions_menu = scripts.menu(
        "field_interactions", "maglock_actions", "field.interaction",
        "maglock_actions");
    const auto security_actions_menu = scripts.menu(
        "field_interactions", "security_terminal_actions",
        "field.interaction", "security_actions");
    if (!expect(maglock_intro_menu.has_value() &&
                    maglock_intro_menu->choices.size() == 1U &&
                    maglock_intro_menu->choices[0].id == "more" &&
                    maglock_intro_menu->choices[0].label_key ==
                        "field.maglock.option.more" &&
                    maglock_actions_menu.has_value() &&
                    maglock_actions_menu->choices.size() == 3U &&
                    maglock_actions_menu->choices[0].label_key ==
                        "field.interaction.option.electronics" &&
                    maglock_actions_menu->choices[1].label_key ==
                        "field.interaction.option.grenade" &&
                    maglock_actions_menu->choices[2].label_key ==
                        "field.interaction.option.walk-away" &&
                    security_actions_menu.has_value() &&
                    security_actions_menu->choices.size() == 2U &&
                    security_actions_menu->choices[0].label_key ==
                        "field.interaction.option.electronics" &&
                    security_actions_menu->choices[1].label_key ==
                        "field.interaction.option.walk-away",
                "field-interaction menus did not return explicit Lua text keys")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    struct OpeningStoryTextExpectation {
        std::string_view id;
        std::string_view text;
    };
    constexpr std::array<OpeningStoryTextExpectation, 22>
        kOpeningStoryTextExpectations{{
            {"time", "The Time:  January 31, 2058"},
            {"place", "The Place: Seattle, UCAS"},
            {"team_cover", "Under the cover of darkness, a team"},
            {"team_runners", "of shadowrunners moves through"},
            {"team_wilderness", "the Salish-Shidhe wilderness."},
            {"without_warning", "Without warning, they are"},
            {"ambushed", "ambushed by unknown forces."},
            {"massacre", "The massacre is over quickly, but"},
            {"captured", "captured on tri-vid by one of the"},
            {"slain", "slain member's cybereyes."},
            {"tri_vid_recovered", "The tri-vid was recovered and made"},
            {"national_news", "national news.  Michael, your"},
            {"brother_last_die", "brother, was the last to die."},
            {"spending", "Spending your last Nuyen to go to"},
            {"vow", "Seattle, you vow to avenge your"},
            {"brother_death", "brother's death."},
            {"landing", "Landing at Sea-Tac Airport,"},
            {"flag_cab", "you flag a cab to bring you to"},
            {"last_credstick", "Michael's last Credstick"},
            {"transaction", "transaction."},
            {"motel", "Stoker's Coffin Motel, located"},
            {"redmond", "in the Redmond Barrens."},
        }};
    bool opening_story_content_valid =
        opening_text_keys.has_value() &&
        opening_text_keys->size() == kOpeningStoryTextExpectations.size();
    if (opening_story_content_valid) {
        for (const auto& expected : kOpeningStoryTextExpectations) {
            const auto key =
                opening_text_keys->find(std::string(expected.id));
            const auto* text = key == opening_text_keys->end()
                                   ? nullptr
                                   : scripts.dialogue_text(key->second);
            opening_story_content_valid = opening_story_content_valid &&
                                          key != opening_text_keys->end() &&
                                          key->second ==
                                              "opening.story." +
                                                  std::string(expected.id) &&
                                          text != nullptr &&
                                          *text == expected.text;
        }
    }
    if (!expect(opening_story_content_valid,
                "opening story captions or ROM text keys did not load")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto* ares_store_intro =
        scripts.dialogue_text("field.mode.ares.store_intro");
    const auto* ares_package_handoff =
        scripts.dialogue_text("field.mode.ares.package_handoff");
    const auto* ares_package_payment =
        scripts.dialogue_text("field.mode.ares.package_payment");
    if (!expect(ares_store_intro != nullptr &&
                    *ares_store_intro ==
                        "<A large man with the Ares logo on his huge coveralls "
                        "grins at you over the counter.>\n\n"
                        "You'll love this place, sir.  None'a that wimpy stuff "
                        "here, no way!\n\nYou just point out what you want." &&
                    ares_package_handoff != nullptr &&
                    *ares_package_handoff ==
                        "<The receptionist hands a package to you.>\n\n"
                        "Please sign for it and it's all yours.\n\n"
                        "<You scrawl a fake name and move on.>" &&
                    ares_package_payment != nullptr &&
                    *ares_package_payment ==
                        "<The receptionist takes the package and looks it "
                        "over.\n\nHappy, she transfers nuyen to your "
                        "credstick account and wishes you a good day.>",
                "ROM-imported Ares mode text did not load")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto hotel_options =
        scripts.menu("hotel", "options", "hotel", "options");
    const auto hotel_checkout =
        scripts.menu("hotel", "checkout", "hotel", "checkout");
    const auto hotel_text_keys = scripts.string_map("hotel", "text_keys");
    const auto* hotel_title = scripts.dialogue_text("hotel.options.title");
    const auto* hotel_separator =
        scripts.dialogue_text("hotel.options.separator");
    const auto* checkout_question =
        scripts.dialogue_text("hotel.checkout.title");
    const auto* medical_attention =
        scripts.dialogue_text("hotel.status.medical_attention_suffix");
    const auto* recovery_last =
        scripts.dialogue_text("hotel.status.recovery.4");
    if (!expect(hotel_options.has_value() &&
                    hotel_options->title_key == "hotel.options.title" &&
                    hotel_options->choices.size() == 2U &&
                    hotel_options->choices[0].id == "karma_screen" &&
                    hotel_options->choices[1].id == "check_out" &&
                    hotel_options->choices[0].label_key ==
                        "hotel.option.karma_screen" &&
                    hotel_options->choices[1].label_key ==
                        "hotel.option.check_out" &&
                    hotel_checkout.has_value() &&
                    hotel_checkout->title_key == "hotel.checkout.title" &&
                    hotel_checkout->choices.size() == 2U &&
                    hotel_checkout->choices[0].id == "checkout_yes" &&
                    hotel_checkout->choices[0].label_key ==
                        "hotel.option.checkout_yes" &&
                    hotel_checkout->choices[1].id == "checkout_no" &&
                    hotel_checkout->choices[1].label_key ==
                        "hotel.option.checkout_no" &&
                    hotel_text_keys.has_value() &&
                    hotel_text_keys->size() == 5U &&
                    hotel_text_keys->at("options_separator") ==
                        "hotel.options.separator" &&
                    hotel_text_keys->at("medical_attention_suffix") ==
                        "hotel.status.medical_attention_suffix" &&
                    hotel_text_keys->at("recovery_4") ==
                        "hotel.status.recovery.4" &&
                    hotel_title != nullptr &&
                    *hotel_title == " Hotel Options" &&
                    hotel_separator != nullptr &&
                    *hotel_separator ==
                        std::string("[") + std::string(14U, '\\') &&
                    checkout_question != nullptr &&
                    *checkout_question == "Do you wish to|  check out?" &&
                    medical_attention != nullptr &&
                    *medical_attention == " needs medical attention!" &&
                    recovery_last != nullptr &&
                    *recovery_last == "   wiz about now.",
                "Hotel menu choices or ROM-imported Lua text did not load")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto pocket_secretary_root = scripts.menu(
        "pocket_secretary", "root", "pocket_secretary", "root");
    const auto pocket_secretary_root_text = scripts.menu(
        "pocket_secretary", "root_text_entries",
        "pocket_secretary.root.text", "catalog");
    const auto pocket_secretary_options = scripts.menu(
        "pocket_secretary", "options", "pocket_secretary.options",
        "options");
    const auto* pocket_secretary_title =
        scripts.dialogue_text("pocket_secretary.root.title");
    const auto* pocket_secretary_separator =
        scripts.dialogue_text("pocket_secretary.root.text.option.separator");
    const auto* pocket_secretary_options_title =
        scripts.dialogue_text("pocket_secretary.options.title");
    constexpr std::array<std::string_view, 6> kPocketSecretaryFieldChoiceIds{{
        "notebook", "group_items", "cyberdeck", "dismiss_runner",
        "save_load", "options"}};
    constexpr std::array<std::string_view, 6> kPocketSecretaryLabels{{
        "Notebook", "Group Items", "Cyberdeck", "Dismiss Runner",
        "Save/Load Game", "Options"}};
    constexpr std::array<std::string_view, 6>
        kPocketSecretaryLabelKeys{{
            "pocket_secretary.option.notebook",
            "pocket_secretary.option.group_items",
            "pocket_secretary.option.cyberdeck",
            "pocket_secretary.option.dismiss_runner",
            "pocket_secretary.option.save_load",
            "pocket_secretary.option.options"}};
    constexpr std::array<std::string_view, 2> kBPolicyOptionIds{{
        "b_button_rom", "b_button_always_cancel"}};
    constexpr std::array<std::string_view, 2> kBPolicyOptionLabels{{
        "B BUTTON: ROM", "B BUTTON: ALWAYS CANCEL"}};
    constexpr std::array<std::string_view, 2> kBPolicyOptionLabelKeys{{
        "pocket_secretary.options.option.b_button_rom",
        "pocket_secretary.options.option.b_button_always_cancel"}};
    bool pocket_secretary_rows_match =
        pocket_secretary_root.has_value() &&
        pocket_secretary_root->choices.size() ==
            kPocketSecretaryFieldChoiceIds.size();
    if (pocket_secretary_rows_match) {
        for (std::size_t index = 0;
             index < kPocketSecretaryFieldChoiceIds.size(); ++index) {
            const auto& choice = pocket_secretary_root->choices[index];
            const auto* label = scripts.dialogue_text(choice.label_key);
            pocket_secretary_rows_match = pocket_secretary_rows_match &&
                choice.id == kPocketSecretaryFieldChoiceIds[index] &&
                choice.label_key == kPocketSecretaryLabelKeys[index] &&
                label != nullptr && *label == kPocketSecretaryLabels[index];
        }
    }
    bool b_policy_options_match =
        pocket_secretary_options.has_value() &&
        pocket_secretary_options->choices.size() == kBPolicyOptionIds.size();
    if (b_policy_options_match) {
        for (std::size_t index = 0; index < kBPolicyOptionIds.size(); ++index) {
            const auto& choice = pocket_secretary_options->choices[index];
            const auto* label = scripts.dialogue_text(choice.label_key);
            b_policy_options_match = b_policy_options_match &&
                choice.id == kBPolicyOptionIds[index] &&
                choice.label_key == kBPolicyOptionLabelKeys[index] &&
                label != nullptr && *label == kBPolicyOptionLabels[index];
        }
    }
    if (!expect(pocket_secretary_root.has_value() &&
                    pocket_secretary_root->title_key ==
                        "pocket_secretary.root.title" &&
                    pocket_secretary_root_text.has_value() &&
                    pocket_secretary_root_text->title_key.empty() &&
                    pocket_secretary_root_text->choices.size() == 1U &&
                    pocket_secretary_root_text->choices[0].label_key ==
                        "pocket_secretary.root.text.option.separator" &&
                    pocket_secretary_rows_match &&
                    pocket_secretary_options.has_value() &&
                    pocket_secretary_options->title_key ==
                        "pocket_secretary.options.title" &&
                    b_policy_options_match &&
                    pocket_secretary_title != nullptr &&
                    *pocket_secretary_title == " Main Menu" &&
                    pocket_secretary_options_title != nullptr &&
                    *pocket_secretary_options_title == " Options" &&
                    pocket_secretary_separator != nullptr &&
                    *pocket_secretary_separator ==
                        std::string("[") + std::string(10U, '\\'),
                "Pocket Secretary Lua menu or ROM text did not load")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto notebook_options = scripts.menu(
        "pocket_secretary", "notebook", "pocket_secretary.notebook",
        "options");
    constexpr std::array<std::string_view, 5> kNotebookChoiceIds{{
        "current_run", "tips_and_clues", "contacts", "mr_johnsons",
        "shadowrunners"}};
    constexpr std::array<std::string_view, 5> kNotebookChoiceLabels{{
        "Current Run", "Tips & Clues", "Contacts", "Mr. Johnsons",
        "Shadowrunners"}};
    constexpr std::array<std::string_view, 5> kNotebookChoiceLabelKeys{{
        "pocket_secretary.notebook.option.current_run",
        "pocket_secretary.notebook.option.tips_and_clues",
        "pocket_secretary.notebook.option.contacts",
        "pocket_secretary.notebook.option.mr_johnsons",
        "pocket_secretary.notebook.option.shadowrunners"}};
    bool notebook_rows_match = notebook_options.has_value() &&
        notebook_options->choices.size() == kNotebookChoiceIds.size();
    if (notebook_rows_match) {
        const auto* title = scripts.dialogue_text(notebook_options->title_key);
        notebook_rows_match = title != nullptr && *title == "  Notebook";
        for (std::size_t index = 0; index < kNotebookChoiceIds.size(); ++index) {
            const auto& choice = notebook_options->choices[index];
            const auto* label = scripts.dialogue_text(choice.label_key);
            notebook_rows_match = notebook_rows_match &&
                choice.id == kNotebookChoiceIds[index] && label != nullptr &&
                choice.label_key == kNotebookChoiceLabelKeys[index] &&
                *label == kNotebookChoiceLabels[index];
        }
    }
    if (!expect(notebook_options.has_value() &&
                    notebook_options->title_key ==
                        "pocket_secretary.notebook.options.title" &&
                    notebook_rows_match,
                "Lua Notebook choices or ROM labels changed order")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto command_root = scripts.menu(
        "command_overview", "root", "field.command_overview", "root");
    constexpr std::array<std::string_view, 7> kCommandChoiceIds{{
        "inventory_left", "inventory_right", "clips", "attributes_skills",
        "cyberware", "magic", "pocket_secretary"}};
    constexpr std::array<std::string_view, 7> kCommandLabels{{
        "Inventory", "Inventory", "Clips", "Attributes/Skills",
        "Cyberware", "Magic", "Pocket Secretary"}};
    constexpr std::array<std::string_view, 7> kCommandLabelKeys{{
        "field.command_overview.option.inventory_left",
        "field.command_overview.option.inventory_right",
        "field.command_overview.option.clips",
        "field.command_overview.option.attributes_skills",
        "field.command_overview.option.cyberware",
        "field.command_overview.option.magic",
        "field.command_overview.option.pocket_secretary"}};
    bool command_rows_match = command_root.has_value() &&
        command_root->choices.size() == kCommandChoiceIds.size();
    if (command_rows_match) {
        for (std::size_t index = 0; index < kCommandChoiceIds.size(); ++index) {
            const auto& choice = command_root->choices[index];
            const auto* label = scripts.dialogue_text(choice.label_key);
            command_rows_match = command_rows_match &&
                choice.id == kCommandChoiceIds[index] && label != nullptr &&
                choice.label_key == kCommandLabelKeys[index] &&
                *label == kCommandLabels[index];
        }
    }
    if (!expect(command_root.has_value() &&
                    command_root->title_key.empty() && command_rows_match,
                "Lua command overview choices or labels changed order")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto clips_commands =
        scripts.menu("clips", "commands", "clips", "commands");
    const auto clips_trade_commands = scripts.menu(
        "clips", "trade_commands", "clips.trade", "commands");
    const auto clips_text_entries =
        scripts.menu("clips", "text_entries", "clips.text", "catalog");
    constexpr std::array<std::string_view, 4> kClipsCommandIds{{
        "reload", "trade", "distribute", "cancel"}};
    constexpr std::array<std::string_view, 4> kClipsCommandLabelKeys{{
        "clips.option.reload", "clips.option.trade",
        "clips.option.distribute", "clips.option.cancel"}};
    constexpr std::array<std::string_view, 4> kClipsCommandLabels{{
        "Reload", "Trade", "Distribute", "Cancel"}};
    constexpr std::array<std::string_view, 4> kClipsTradeCommandIds{{
        "increase_clips", "decrease_clips", "trade_clips",
        "change_recipient"}};
    constexpr std::array<std::string_view, 4> kClipsTradeCommandLabelKeys{{
        "clips.trade.option.increase_clips",
        "clips.trade.option.decrease_clips",
        "clips.trade.option.trade_clips",
        "clips.trade.option.change_recipient"}};
    constexpr std::array<std::string_view, 4> kClipsTradeCommandLabels{{
        "Increase Clips", "Decrease Clips", "Trade Clips",
        "Change Recipient"}};
    constexpr std::array<std::string_view, 22> kClipsTextIds{{
        "header_title", "header_separator", "counter_label",
        "trade_prompt_action", "trade_prompt_clips_to",
        "trade_prompt_recipient", "exchange_complete_first",
        "exchange_complete_second", "reload_prompt_ammo_remaining",
        "reload_prompt_ammo_suffix", "reload_prompt_question",
        "reload_success_first", "reload_success_second",
        "out_of_ammo_name_suffix", "out_of_ammo_clips",
        "item_without_clips_first", "item_without_clips_second",
        "item_without_clips_third", "no_party_first", "no_party_second",
        "no_party_third", "function_aborted"}};
    constexpr std::array<std::string_view, 22> kClipsTextLabelKeys{{
        "clips.text.option.header_title",
        "clips.text.option.header_separator",
        "clips.text.option.counter_label",
        "clips.text.option.trade_prompt_action",
        "clips.text.option.trade_prompt_clips_to",
        "clips.text.option.trade_prompt_recipient",
        "clips.text.option.exchange_complete_first",
        "clips.text.option.exchange_complete_second",
        "clips.text.option.reload_prompt_ammo_remaining",
        "clips.text.option.reload_prompt_ammo_suffix",
        "clips.text.option.reload_prompt_question",
        "clips.text.option.reload_success_first",
        "clips.text.option.reload_success_second",
        "clips.text.option.out_of_ammo_name_suffix",
        "clips.text.option.out_of_ammo_clips",
        "clips.text.option.item_without_clips_first",
        "clips.text.option.item_without_clips_second",
        "clips.text.option.item_without_clips_third",
        "clips.text.option.no_party_first",
        "clips.text.option.no_party_second",
        "clips.text.option.no_party_third",
        "clips.text.option.function_aborted",
    }};
    bool clips_rows_match =
        clips_commands.has_value() && clips_trade_commands.has_value() &&
        clips_text_entries.has_value() &&
        clips_commands->choices.size() == kClipsCommandIds.size() &&
        clips_trade_commands->choices.size() ==
            kClipsTradeCommandIds.size() &&
        clips_text_entries->choices.size() == kClipsTextLabelKeys.size();
    if (clips_rows_match) {
        for (std::size_t index = 0; index < kClipsCommandIds.size(); ++index) {
            const auto* command_label = scripts.dialogue_text(
                clips_commands->choices[index].label_key);
            const auto* trade_label = scripts.dialogue_text(
                clips_trade_commands->choices[index].label_key);
            clips_rows_match = clips_rows_match &&
                clips_commands->choices[index].id == kClipsCommandIds[index] &&
                clips_commands->choices[index].label_key ==
                    kClipsCommandLabelKeys[index] &&
                command_label != nullptr &&
                *command_label == kClipsCommandLabels[index] &&
                clips_trade_commands->choices[index].id ==
                    kClipsTradeCommandIds[index] &&
                clips_trade_commands->choices[index].label_key ==
                    kClipsTradeCommandLabelKeys[index] &&
                trade_label != nullptr &&
                *trade_label == kClipsTradeCommandLabels[index];
        }
        for (std::size_t index = 0; index < kClipsTextLabelKeys.size();
             ++index) {
            clips_rows_match = clips_rows_match &&
                clips_text_entries->choices[index].id ==
                    kClipsTextIds[index] &&
                clips_text_entries->choices[index].label_key ==
                    kClipsTextLabelKeys[index];
        }
    }
    if (!expect(clips_rows_match,
                "Lua Clips selectors or ROM labels changed order")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto confirmation =
        scripts.menu("ui", "confirmation", "ui", "confirmation");
    constexpr std::array<std::string_view, 2> kConfirmationIds{{"yes", "no"}};
    constexpr std::array<std::string_view, 2> kConfirmationLabelKeys{{
        "ui.option.yes", "ui.option.no"}};
    constexpr std::array<std::string_view, 2> kConfirmationLabels{{
        "Yes", "No"}};
    bool confirmation_rows_match = confirmation.has_value() &&
        confirmation->title_key.empty() &&
        confirmation->choices.size() == kConfirmationIds.size();
    if (confirmation_rows_match) {
        for (std::size_t index = 0; index < kConfirmationIds.size(); ++index) {
            const auto& choice = confirmation->choices[index];
            const auto* label = scripts.dialogue_text(choice.label_key);
            confirmation_rows_match = confirmation_rows_match &&
                choice.id == kConfirmationIds[index] && label != nullptr &&
                choice.label_key == kConfirmationLabelKeys[index] &&
                *label == kConfirmationLabels[index];
        }
    }
    if (!expect(confirmation_rows_match,
                "Lua confirmation choices or ROM labels changed order")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto field_metrics = scripts.menu(
        "ui", "field_metric_labels", "ui.field_metric", "catalog");
    constexpr std::array<std::string_view, 11> kFieldMetricIds{{
        "physical", "mental", "attack", "defense", "damage", "drain",
        "none", "no_armor", "weapons", "guns", "power"}};
    constexpr std::array<std::string_view, 11> kFieldMetricLabelKeys{{
        "ui.field_metric.option.physical",
        "ui.field_metric.option.mental",
        "ui.field_metric.option.attack",
        "ui.field_metric.option.defense",
        "ui.field_metric.option.damage",
        "ui.field_metric.option.drain",
        "ui.field_metric.option.none",
        "ui.field_metric.option.no_armor",
        "ui.field_metric.option.weapons",
        "ui.field_metric.option.guns",
        "ui.field_metric.option.power"}};
    constexpr std::array<std::string_view, 11> kFieldMetricLabels{{
        "Physical", "Mental", "Atk", "Def", "Damage", "Drain",
        "None", "No Armor", "Wpns", "Guns", "Power"}};
    bool field_metric_rows_match = field_metrics.has_value() &&
        field_metrics->title_key.empty() &&
        field_metrics->choices.size() == kFieldMetricIds.size();
    if (field_metric_rows_match) {
        for (std::size_t index = 0; index < kFieldMetricIds.size(); ++index) {
            const auto& choice = field_metrics->choices[index];
            const auto* label = scripts.dialogue_text(choice.label_key);
            field_metric_rows_match = field_metric_rows_match &&
                choice.id == kFieldMetricIds[index] &&
                choice.label_key == kFieldMetricLabelKeys[index] &&
                label != nullptr && *label == kFieldMetricLabels[index];
        }
    }
    if (!expect(field_metric_rows_match,
                "Lua field metric keys or ROM labels changed source order")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto attributes_skills_text = scripts.menu(
        "attributes_skills", "text_entries", "attributes_skills.text",
        "catalog");
    constexpr std::array<std::string_view, 25> kAttributesSkillsTextIds{{
        "body", "quickness", "strength", "charisma", "intelligence",
        "willpower", "essence", "magic", "sorcery", "firearms",
        "pistols", "smgs", "shotguns", "melee_combat", "throwing",
        "computer", "biotech", "electronics", "reputation", "negotiation",
        "upgrade_header", "maximum_level", "mage_only", "insufficient_karma",
        "upgrade_prompt"}};
    constexpr std::array<std::string_view, 25> kAttributesSkillsTextLabels{{
        "Body", "Quickness", "Strength", "Charisma", "Intelligence",
        "Willpower", "Essence      .", "Magic", "Sorcery", "Firearms",
        "Pistols", "SMGs", "Shotguns", "Melee Combat", "Throwing",
        "Computer", "Biotech", "Electronics", "Reputation", "Negotiation",
        "Upgrade to       Cost", "You are at the maximum level.",
        "This skill is for mages\\n   and shaman only!",
        "You do not have enough\\nkarma for this upgrade.", "Upgrade?"}};
    bool attributes_skills_text_matches = attributes_skills_text.has_value() &&
        attributes_skills_text->title_key.empty() &&
        attributes_skills_text->choices.size() == kAttributesSkillsTextIds.size();
    if (attributes_skills_text_matches) {
        for (std::size_t index = 0;
             index < kAttributesSkillsTextIds.size(); ++index) {
            const auto& choice = attributes_skills_text->choices[index];
            const auto* label = scripts.dialogue_text(choice.label_key);
            const auto expected_key = std::string(
                "attributes_skills.text.option.") +
                std::string(kAttributesSkillsTextIds[index]);
            attributes_skills_text_matches =
                attributes_skills_text_matches &&
                choice.id == kAttributesSkillsTextIds[index] &&
                choice.label_key == expected_key && label != nullptr &&
                *label == kAttributesSkillsTextLabels[index];
        }
    }
    if (!expect(attributes_skills_text_matches,
                "Lua Attributes/Skills keys or ROM text changed source order")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto cyberware_text = scripts.menu(
        "cyberware", "text_entries", "cyberware.text", "catalog");
    constexpr std::array<std::string_view, 18> kCyberwareTextIds{{
        "title", "separator", "empty", "datajack", "cyber_eyes",
        "hand_razors", "spurs", "smartlink", "muscle_replace_1",
        "muscle_replace_2", "muscle_replace_3", "muscle_replace_4",
        "dermal_plating_1", "dermal_plating_2", "dermal_plating_3",
        "wired_reflexes_1", "wired_reflexes_2", "wired_reflexes_3"}};
    constexpr std::array<std::string_view, 18> kCyberwareTextLabels{{
        " CYBERWARE", "", "NONE", "    Datajack", "    CyberEyes",
        "   Hand Razors", "      Spurs", "    Smartlink",
        "Muscle Replace(1)", "Muscle Replace(2)", "Muscle Replace(3)",
        "Muscle Replace(4)", "Dermal Plating(1)", "Dermal Plating(2)",
        "Dermal Plating(3)", "Wired Reflexes(1)", "Wired Reflexes(2)",
        "Wired Reflexes(3)"}};
    bool cyberware_text_matches = cyberware_text.has_value() &&
        cyberware_text->title_key.empty() &&
        cyberware_text->choices.size() == kCyberwareTextIds.size();
    if (cyberware_text_matches) {
        for (std::size_t index = 0; index < kCyberwareTextIds.size(); ++index) {
            const auto& choice = cyberware_text->choices[index];
            const auto* label = scripts.dialogue_text(choice.label_key);
            const auto expected_key = std::string("cyberware.text.option.") +
                std::string(kCyberwareTextIds[index]);
            const auto expected_label = index == 1U
                ? std::string("[") + std::string(10U, '\\')
                : std::string(kCyberwareTextLabels[index]);
            cyberware_text_matches = cyberware_text_matches &&
                choice.id == kCyberwareTextIds[index] &&
                choice.label_key == expected_key && label != nullptr &&
                *label == expected_label;
        }
    }
    if (!expect(cyberware_text_matches,
                "Lua Cyberware keys or ROM text changed source order")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto inventory_actions =
        scripts.string_list("items", "inventory_actions");
    constexpr std::array<std::string_view, 4> kInventoryActionIds{{
        "equip_or_use", "discard", "trade", "cancel"}};
    bool inventory_action_rows_match = inventory_actions.has_value() &&
        inventory_actions->size() == kInventoryActionIds.size();
    if (inventory_action_rows_match) {
        for (std::size_t index = 0; index < kInventoryActionIds.size();
             ++index) {
            inventory_action_rows_match = inventory_action_rows_match &&
                (*inventory_actions)[index] == kInventoryActionIds[index];
        }
    }
    if (!expect(inventory_action_rows_match,
                "Lua inventory action IDs changed source order")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    const auto inferred_inventory_menu = scripts.menu(
        "items", "inventory_actions", "items", "inventory_actions");
    if (!expect(!inferred_inventory_menu.has_value() &&
                    scripts.failure().find("explicit text keys") !=
                        std::string::npos,
                "ID-only inventory actions were accepted as a display menu")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto item_ui_text =
        scripts.menu("items", "ui_text_entries", "items.text", "catalog");
    constexpr std::array<std::string_view, 14> kItemUiTextIds{{
        "equipped_prefix", "equipped_suffix", "discard_prompt",
        "cannot_discard", "cannot_trade", "trade_recipient",
        "trade_full_inventory", "automatic_use", "first_aid_prompt",
        "first_aid_label", "first_aid_cancel", "first_aid_not_injured",
        "first_aid_slap_patch_used", "first_aid_medkit_used"}};
    constexpr std::array<std::string_view, 14> kItemUiTextKeys{{
        "items.text.option.equipped_prefix",
        "items.text.option.equipped_suffix",
        "items.text.option.discard_prompt",
        "items.text.option.cannot_discard",
        "items.text.option.cannot_trade",
        "items.text.option.trade_recipient",
        "items.text.option.trade_full_inventory",
        "items.text.option.automatic_use",
        "items.text.option.first_aid_prompt",
        "items.text.option.first_aid_label",
        "items.text.option.first_aid_cancel",
        "items.text.option.first_aid_not_injured",
        "items.text.option.first_aid_slap_patch_used",
        "items.text.option.first_aid_medkit_used"}};
    const auto item_display_text = scripts.menu(
        "items", "display_text_entries", "items.display", "catalog");
    constexpr std::array<std::string_view, 27> kItemDisplayTextIds{{
        "power_meager", "power_minor", "power_very_low", "power_low",
        "power_very_light", "power_light", "power_medium",
        "power_medium_high", "power_high", "power_brutal",
        "power_severe", "power_massive", "power_incredible",
        "armor_vest_top", "armor_vest_bottom", "armor_clothing_top",
        "armor_clothing_bottom", "armor_jacket_top", "armor_jacket_bottom",
        "armor_plates_top", "armor_plates_bottom", "lined_duster_top",
        "lined_duster_bottom", "light_combat_armor_top",
        "light_combat_armor_bottom", "heavy_combat_armor_top",
        "heavy_combat_armor_bottom"}};
    constexpr std::array<std::string_view, 27> kItemDisplayTextKeys{{
        "items.display.option.power_meager",
        "items.display.option.power_minor",
        "items.display.option.power_very_low",
        "items.display.option.power_low",
        "items.display.option.power_very_light",
        "items.display.option.power_light",
        "items.display.option.power_medium",
        "items.display.option.power_medium_high",
        "items.display.option.power_high",
        "items.display.option.power_brutal",
        "items.display.option.power_severe",
        "items.display.option.power_massive",
        "items.display.option.power_incredible",
        "items.display.option.armor_vest_top",
        "items.display.option.armor_vest_bottom",
        "items.display.option.armor_clothing_top",
        "items.display.option.armor_clothing_bottom",
        "items.display.option.armor_jacket_top",
        "items.display.option.armor_jacket_bottom",
        "items.display.option.armor_plates_top",
        "items.display.option.armor_plates_bottom",
        "items.display.option.lined_duster_top",
        "items.display.option.lined_duster_bottom",
        "items.display.option.light_combat_armor_top",
        "items.display.option.light_combat_armor_bottom",
        "items.display.option.heavy_combat_armor_top",
        "items.display.option.heavy_combat_armor_bottom"}};
    bool item_text_keys_match = item_ui_text.has_value() &&
        item_display_text.has_value() &&
        item_ui_text->choices.size() == kItemUiTextIds.size() &&
        item_display_text->choices.size() == kItemDisplayTextIds.size();
    if (item_text_keys_match) {
        for (std::size_t index = 0; index < kItemUiTextIds.size(); ++index) {
            const auto& choice = item_ui_text->choices[index];
            item_text_keys_match = item_text_keys_match &&
                choice.id == kItemUiTextIds[index] &&
                choice.label_key == kItemUiTextKeys[index] &&
                scripts.dialogue_text(choice.label_key) != nullptr;
        }
        for (std::size_t index = 0; index < kItemDisplayTextIds.size();
             ++index) {
            const auto& choice = item_display_text->choices[index];
            item_text_keys_match = item_text_keys_match &&
                choice.id == kItemDisplayTextIds[index] &&
                choice.label_key == kItemDisplayTextKeys[index] &&
                scripts.dialogue_text(choice.label_key) != nullptr;
        }
    }
    if (!expect(item_text_keys_match,
                "Lua item UI or display text keys changed source order")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto magic_spells =
        scripts.menu("magic", "spells", "magic.spells", "catalog");
    constexpr std::array<std::string_view, 14> kMagicSpellIds{{
        "flame_dart", "flame_bolt", "hellblast", "invisibility", "sleep",
        "stink", "super_barrier", "mana_zap", "mana_blast", "mana_storm",
        "rockskin", "heal_wounds", "confusion", "barrier"}};
    constexpr std::array<std::string_view, 14> kMagicSpellNames{{
        "Flame Dart", "Flame Bolt", "Hellblast", "Invisibility", "Sleep",
        "Stink", "Super Barrier", "Mana Zap", "Mana Blast", "Mana Storm",
        "Rockskin", "Heal Wounds", "Confusion", "Barrier"}};
    constexpr std::array<std::string_view, 14> kMagicSpellDescriptions{{
        "A small burst of fire that\\ndelivers a nasty burn.",
        "A large ball of fire which\\ncauses a vicious burn.",
        "Creates fire to incinerate\\nall in its area of effect!",
        "Renders a person invisible.",
        "An area attack on one's\\nmental state, fatiguing them\\ninto unconciousness.",
        "An area effect spell which\\nsickens all targets with\\na foul stench.",
        "Creates a magical wall which\\ninhibits everything.",
        "A small zap of energy that\\ndelivers a nasty jolt.",
        "A burst of magical energy\\nthat causes a vicious jolt.",
        "A magical conflagration\\nengulfing all within its\\narea of effect!",
        "Hardens flesh to resist\\nthe effects of damage.",
        "Cures damage to characters.",
        "An area effect spell which\\ndistracts all enemies with\\nsensory overload.",
        "Creates a magical wall which\\ninhibits movement only."}};
    bool magic_spell_rows_match = magic_spells.has_value() &&
        magic_spells->choices.size() == kMagicSpellIds.size();
    if (magic_spell_rows_match) {
        for (std::size_t index = 0; index < kMagicSpellIds.size(); ++index) {
            const auto& choice = magic_spells->choices[index];
            const auto* label = scripts.dialogue_text(choice.label_key);
            magic_spell_rows_match = magic_spell_rows_match &&
                choice.id == kMagicSpellIds[index] && label != nullptr &&
                choice.label_key ==
                    "magic.spells.option." +
                        std::string(kMagicSpellIds[index]) &&
                *label == kMagicSpellNames[index] &&
                scripts.dialogue_text("magic.spells.description." +
                                      choice.id) != nullptr;
        }
    }
    if (!expect(magic_spell_rows_match,
                "Lua Magic spell IDs or ROM text changed source order")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto magic_spell_descriptions = scripts.menu(
        "magic", "spell_descriptions", "magic.spells.description",
        "catalog");
    bool magic_spell_descriptions_match =
        magic_spell_descriptions.has_value() &&
        magic_spell_descriptions->choices.size() == kMagicSpellIds.size();
    if (magic_spell_descriptions_match) {
        for (std::size_t index = 0; index < kMagicSpellIds.size(); ++index) {
            const auto& choice = magic_spell_descriptions->choices[index];
            const auto* description = scripts.dialogue_text(choice.label_key);
            magic_spell_descriptions_match =
                magic_spell_descriptions_match &&
                choice.id == kMagicSpellIds[index] && description != nullptr &&
                choice.label_key ==
                    "magic.spells.description." +
                        std::string(kMagicSpellIds[index]) &&
                *description == kMagicSpellDescriptions[index];
        }
    }
    if (!expect(magic_spell_descriptions_match,
                "Lua Magic spell description keys or ROM text changed order")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto magic_panel_text = scripts.menu(
        "magic", "panel_text_entries", "magic.panel.text", "catalog");
    constexpr std::array<std::string_view, 7> kMagicPanelTextIds{{
        "defense_title", "force_posture_heading", "success_label",
        "force_label", "availability_label", "panel_metric_labels",
        "panel_force_posture_labels"}};
    constexpr std::array<std::string_view, 7> kMagicPanelTextLabels{{
        " Magical Defense", "Set Force & Posture.", "Success", "Force",
        "Damage",
        "Success\\n\\nDrain\\n\\nDefense\\n  vs. Phys\\n\\n  vs. Mana",
        "Force\\n\\n\\nPosture"}};
    bool magic_panel_text_matches = magic_panel_text.has_value() &&
        magic_panel_text->title_key.empty() &&
        magic_panel_text->choices.size() == kMagicPanelTextIds.size();
    if (magic_panel_text_matches) {
        for (std::size_t index = 0; index < kMagicPanelTextIds.size(); ++index) {
            const auto& choice = magic_panel_text->choices[index];
            const auto* label = scripts.dialogue_text(choice.label_key);
            magic_panel_text_matches = magic_panel_text_matches &&
                choice.id == kMagicPanelTextIds[index] && label != nullptr &&
                choice.label_key ==
                    "magic.panel.text.option." +
                        std::string(kMagicPanelTextIds[index]) &&
                *label == kMagicPanelTextLabels[index];
        }
    }
    if (!expect(magic_panel_text_matches,
                "Lua Magic panel keys or ROM text changed source order")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    constexpr std::array<std::string_view, 12> kShopServiceIds{{
        "weapons_world", "ares_weapon_emporium", "crime_mall",
        "medicine_lodge", "riannons", "merlins_lore", "microtronics",
        "wire_masters", "little_chiba", "dr_bobs",
        "council_island_hospital", "seattle_general_hospital"}};
    constexpr std::array<std::string_view, 12> kShopServiceLabels{{
        "Weapons World", "Ares Weapon Emporium", "Crime Mall",
        "Medicine Lodge", "Riannon's", "Merlin's Lore", "Microtronics",
        "Wire-Masters", "Little Chiba", "Dr. Bob's",
        "Council Island Hospital", "Seattle General Hospital"}};
    const auto shop_services =
        scripts.menu("shop", "services", "shop.service", "catalog");
    bool shop_service_rows_match = shop_services.has_value() &&
        shop_services->choices.size() == kShopServiceIds.size();
    if (shop_service_rows_match) {
        for (std::size_t index = 0; index < kShopServiceIds.size(); ++index) {
            const auto& choice = shop_services->choices[index];
            const auto* label = scripts.dialogue_text(choice.label_key);
            shop_service_rows_match = shop_service_rows_match &&
                choice.id == kShopServiceIds[index] && label != nullptr &&
                choice.label_key ==
                    "shop.service.option." +
                        std::string(kShopServiceIds[index]) &&
                *label == kShopServiceLabels[index];
        }
    }
    if (!expect(shop_services.has_value() &&
                    shop_services->title_key.empty() &&
                    shop_service_rows_match &&
                    scripts.dialogue_text("shop.ares.title") == nullptr &&
                    scripts.dialogue_text("shop.service.action-title.12") ==
                        nullptr,
                "Lua shop service IDs or ROM title order changed")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    constexpr std::array<std::string_view, 32> kShopActionHeadingIds{{
        "ares_weapons_display", "ares_weapons_available",
        "ares_armor_display", "ares_armor_available",
        "ares_other_items_display", "ares_other_items_equipment",
        "ares_weapon_accessories_display",
        "ares_weapon_accessories_accessories",
        "ares_firearm_accessories_select",
        "ares_firearm_accessories_to_accessorize", "ares_sell_item_from",
        "ares_sell_inventory", "combat_utilities_display",
        "combat_utilities", "defense_utilities_display", "defense_utilities",
        "mask_sense_utilities_display", "mask_sense_utilities",
        "cyberdecks_display", "cyberdecks", "cyberdeck_upgrades_display",
        "cyberdeck_upgrades", "cyberdeck_upgrades_second_display",
        "cyberdeck_upgrades_second", "magic_spells_display", "magic_spells",
        "magic_items_display", "magic_items", "magic_foci_display",
        "magic_foci", "sell_item_from_secondary",
        "sell_inventory_secondary"}};
    constexpr std::array<std::string_view, 32> kShopActionHeadingLabels{{
        "      Display       ", " Available Weapons  ",
        "      Display       ", "  Available Armor   ",
        " Display Available  ", "     Equipment      ",
        "   Display Weapon   ", "    Accessories     ",
        "   Select Firearm   ", "   To Accessorize   ",
        "   Sell Item From   ", "     Inventory      ",
        " Display Available  ", "  Combat Utilities  ",
        " Display Available  ", " Defense Utilities  ",
        " Display Available  ", "Mask/Sense Utilities",
        " Display Available  ", "    Cyberdecks      ",
        " Display Available  ", " Cyberdeck Upgrades ",
        " Display Available  ", " Cyberdeck Upgrades ",
        " Display Available  ", "    Magic Spells    ",
        " Display Available  ", "    Magic Items     ",
        " Display Available  ", "    Magic Foci      ",
        "   Sell Item From   ", "     Inventory      "}};
    const auto shop_action_headings = scripts.menu(
        "shop", "action_headings", "shop.action_heading", "catalog");
    bool shop_action_heading_rows_match = shop_action_headings.has_value() &&
        shop_action_headings->choices.size() ==
            kShopActionHeadingIds.size();
    if (shop_action_heading_rows_match) {
        for (std::size_t index = 0; index < kShopActionHeadingIds.size();
             ++index) {
            const auto& choice = shop_action_headings->choices[index];
            const auto* label = scripts.dialogue_text(choice.label_key);
            shop_action_heading_rows_match =
                shop_action_heading_rows_match &&
                choice.id == kShopActionHeadingIds[index] &&
                label != nullptr &&
                choice.label_key ==
                    "shop.action_heading.option." +
                        std::string(kShopActionHeadingIds[index]) &&
                *label == kShopActionHeadingLabels[index];
        }
    }
    if (!expect(shop_action_headings.has_value() &&
                    shop_action_headings->title_key.empty() &&
                    shop_action_heading_rows_match,
                "Lua shop headings or 32-row ROM order changed")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto shop = scripts.shop_definition("ares_weapon_emporium");
    if (!expect(shop.has_value() && shop->groups.size() == 6U,
                "Lua shop catalog did not define the Ares selector groups") ||
        !expect(shop->title_key ==
                    "shop.service.option.ares_weapon_emporium" &&
                    shop->groups[0].title_keys ==
                        std::array<std::string, 2>{
                            "shop.action_heading.option.ares_weapons_display",
                            "shop.action_heading.option.ares_weapons_available"} &&
                    shop->groups[5].title_keys ==
                        std::array<std::string, 2>{
                            "shop.action_heading.option.ares_sell_item_from",
                            "shop.action_heading.option.ares_sell_inventory"},
                "Lua shop title or category headings are not bound") ||
        !expect(shop->text_keys.transaction_prompt ==
                    "shop.transaction.prompt" &&
                    shop->text_keys.universal_clips_title ==
                        "shop.universal_clips.title" &&
                    shop->text_keys.universal_clips_description ==
                        "shop.universal_clips.description" &&
                    shop->text_keys.no_inventory_slot ==
                        "shop.transaction.no_inventory_slot" &&
                    shop->text_keys.insufficient_funds ==
                        "shop.transaction.insufficient_funds" &&
                    shop->text_keys.special_action_limit ==
                        "shop.transaction.special_action_limit" &&
                    shop->text_keys.protected_sale ==
                        "shop.transaction.protected_sale" &&
                    shop->text_keys.sale_quote_heading ==
                        "shop.transaction.sale_quote_heading" &&
                    shop->text_keys.purchase_price_heading ==
                        "shop.transaction.purchase_price_heading",
                "Lua shop transaction messages are not assigned") ||
        !expect(shop->groups[0].id == "weapons" &&
                    shop->groups[0].offers.size() == 7U &&
                    shop->groups[1].id == "armor" &&
                    shop->groups[1].offers.size() == 2U &&
                    shop->groups[2].id == "other_items" &&
                    shop->groups[2].offers.size() == 4U &&
                    shop->groups[5].id == "sell",
                "Lua shop catalog group order or stock was not preserved") ||
        !expect(shop->groups[0].offers[2].type == 0x06U &&
                    shop->groups[0].offers[2].quantity == 0x0FU &&
                    shop->groups[1].offers[0].type == 0x2EU &&
                    shop->groups[1].offers[1].type == 0x2DU &&
                    shop->groups[1].offers[1].quantity == 0x0CU &&
                    shop->groups[2].offers[0].type == 0x45U &&
                    shop->groups[2].offers[0].quantity == 0x19U &&
                    shop->groups[2].offers[2].type == 0x10U &&
                    shop->groups[2].offers[2].value == 0x04U &&
                    shop->groups[2].offers[2].quantity == 0x07U,
                "Ares groups or offers differ from the ROM mode-1 tables")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    const auto weapons_world = scripts.shop_definition("weapons_world");
    if (!expect(weapons_world.has_value() &&
                    weapons_world->menu_mode == 0U &&
                    weapons_world->menu_result == -1 &&
                    weapons_world->title_key ==
                        "shop.service.option.weapons_world" &&
                    weapons_world->groups.size() == 6U,
                "Weapons World's Lua catalog lost its ROM mode/result") ||
        !expect(weapons_world->groups[0].id == "weapons" &&
                    weapons_world->groups[0].offers.size() == 6U &&
                    weapons_world->groups[0].offers[0].type == 0x03U &&
                    weapons_world->groups[0].offers[0].quantity == 0x0FU &&
                    weapons_world->groups[0].offers[5].type == 0x0EU &&
                    weapons_world->groups[0].offers[5].value == 0x06U &&
                    weapons_world->groups[1].id == "armor" &&
                    weapons_world->groups[1].offers.size() == 2U &&
                    weapons_world->groups[1].offers[0].type == 0x2BU &&
                    weapons_world->groups[1].offers[1].type == 0x2CU &&
                    weapons_world->groups[2].id == "other_items" &&
                    weapons_world->groups[2].offers.size() == 4U &&
                    weapons_world->groups[2].offers[0].type == 0x45U &&
                    weapons_world->groups[2].offers[0].quantity == 0x28U &&
                    weapons_world->groups[2].offers[1].type == 0x0FU &&
                    weapons_world->groups[2].offers[1].value == 0x06U &&
                    weapons_world->groups[2].offers[1].quantity == 0x14U,
                "Weapons World's stock differs from the ROM mode-0 rows")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    const auto microtronics = scripts.shop_definition("microtronics");
    if (!expect(microtronics.has_value() &&
                    microtronics->groups.size() == 6U &&
                    microtronics->groups[0U].id == "combat_utilities" &&
                    microtronics->groups[0U]
                            .cyberdeck_rating_upgrade_offers.size() == 2U &&
                    microtronics->groups[0U]
                            .cyberdeck_rating_upgrade_offers[0U].program_id ==
                        scripting::ScriptCyberdeckProgramId::attack &&
                    microtronics->groups[0U]
                            .cyberdeck_rating_upgrade_offers[0U].display_name ==
                        "Attack" &&
                    microtronics->groups[0U]
                            .cyberdeck_rating_upgrade_offers[1U].program_id ==
                        scripting::ScriptCyberdeckProgramId::slow &&
                    microtronics->groups[0U]
                            .cyberdeck_rating_upgrade_offers[1U].display_name ==
                        "Slow" &&
                    microtronics->groups[1U].id == "defense_utilities" &&
                    microtronics->groups[1U]
                            .cyberdeck_rating_upgrade_offers.size() == 3U &&
                    microtronics->groups[1U]
                            .cyberdeck_rating_upgrade_offers[0U].program_id ==
                        scripting::ScriptCyberdeckProgramId::medic &&
                    microtronics->groups[1U]
                            .cyberdeck_rating_upgrade_offers[0U].display_name ==
                        "Medic" &&
                    microtronics->groups[1U]
                            .cyberdeck_rating_upgrade_offers[1U].program_id ==
                        scripting::ScriptCyberdeckProgramId::shield &&
                    microtronics->groups[1U]
                            .cyberdeck_rating_upgrade_offers[1U].display_name ==
                        "Shield" &&
                    microtronics->groups[1U]
                            .cyberdeck_rating_upgrade_offers[2U].program_id ==
                        scripting::ScriptCyberdeckProgramId::mirrors &&
                    microtronics->groups[1U]
                            .cyberdeck_rating_upgrade_offers[2U].display_name ==
                        "Mirrors" &&
                    microtronics->groups[2U].id == "mask_sense_utilities" &&
                    microtronics->groups[2U]
                            .cyberdeck_rating_upgrade_offers.size() == 2U &&
                    microtronics->groups[2U]
                            .cyberdeck_rating_upgrade_offers[0U].program_id ==
                        scripting::ScriptCyberdeckProgramId::sleaze &&
                    microtronics->groups[2U]
                            .cyberdeck_rating_upgrade_offers[0U].display_name ==
                        "Sleaze" &&
                    microtronics->groups[2U]
                            .cyberdeck_rating_upgrade_offers[1U].program_id ==
                        scripting::ScriptCyberdeckProgramId::analyze &&
                    microtronics->groups[5U].id ==
                        "cyberdeck_upgrades_second" &&
                    microtronics->groups[5U]
                            .cyberdeck_rating_upgrade_offers.size() == 5U &&
                    microtronics->text_keys
                            .cyberdeck_persona_mpcp_maximum ==
                        "shop.cyberdeck.persona.maximum_mpcp" &&
                    microtronics->text_keys
                            .cyberdeck_persona_attribute_maximum ==
                        "shop.cyberdeck.persona.maximum_attribute",
                "MicroTronics rating-upgrade catalog lost its five typed rows")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    // ROM 0xE2DF2, 0x5805C, 0x19538, 0x19558, and
    // 0x57A6E/0x57B04 define storage, rating, and mode-6 price behavior.
    std::array<std::uint8_t, 12U> program_ratings{};
    program_ratings.fill(4U);
    const std::array<std::uint16_t, 5U> empty_data_files{};
    const auto attack_upgrade = scripts.shop_cyberdeck_program_upgrade_quote(
        scripting::ScriptCyberdeckProgramId::attack, 1000U,
        program_ratings, empty_data_files, 2U);
    const auto charisma_discount = scripts.shop_cyberdeck_program_upgrade_quote(
        scripting::ScriptCyberdeckProgramId::attack, 1000U,
        program_ratings, empty_data_files, 4U);
    const auto capped_charisma_discount =
        scripts.shop_cyberdeck_program_upgrade_quote(
            scripting::ScriptCyberdeckProgramId::attack, 1000U,
            program_ratings, empty_data_files, 15U);
    const auto no_storage = scripts.shop_cyberdeck_program_upgrade_quote(
        scripting::ScriptCyberdeckProgramId::attack, 145U,
        program_ratings, empty_data_files, 2U);
    const std::array<std::uint16_t, 5U> one_megapulse_file{{1U, 0U, 0U, 0U, 0U}};
    const auto file_uses_storage = scripts.shop_cyberdeck_program_upgrade_quote(
        scripting::ScriptCyberdeckProgramId::attack, 146U,
        program_ratings, one_megapulse_file, 2U);
    auto maximum_program_ratings = program_ratings;
    maximum_program_ratings[scripting::script_cyberdeck_program_rating_slot(
        scripting::ScriptCyberdeckProgramId::attack)] = 8U;
    const auto maximum_program = scripts.shop_cyberdeck_program_upgrade_quote(
        scripting::ScriptCyberdeckProgramId::attack, 1000U,
        maximum_program_ratings, empty_data_files, 2U);
    if (!expect(attack_upgrade.has_value() &&
                    attack_upgrade->status ==
                        scripting::ScriptShopCyberdeckRatingUpgradeStatus::available &&
                    attack_upgrade->program_id ==
                        scripting::ScriptCyberdeckProgramId::attack &&
                    attack_upgrade->current_rating == 4U &&
                    attack_upgrade->next_rating == 5U &&
                    attack_upgrade->cost == 1500U && attack_upgrade->storage_summary == "Size 32 Mp   Deck Stg    424 Mp" &&
                    charisma_discount.has_value() &&
                    charisma_discount->cost == 1408U &&
                    capped_charisma_discount.has_value() &&
                    capped_charisma_discount->cost == 1040U &&
                    no_storage.has_value() &&
                    no_storage->status ==
                        scripting::ScriptShopCyberdeckRatingUpgradeStatus::insufficient_storage &&
                    file_uses_storage.has_value() &&
                    file_uses_storage->status ==
                        scripting::ScriptShopCyberdeckRatingUpgradeStatus::insufficient_storage &&
                    maximum_program.has_value() &&
                    maximum_program->status ==
                        scripting::ScriptShopCyberdeckRatingUpgradeStatus::program_at_maximum,
                "Lua program-upgrade quote differs from ROM storage or charisma rules")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    constexpr std::array<scripting::ScriptCyberdeckProgramId, 12U>
        programs_by_slot{{
            scripting::ScriptCyberdeckProgramId::attack,
            scripting::ScriptCyberdeckProgramId::slow,
            scripting::ScriptCyberdeckProgramId::degrade,
            scripting::ScriptCyberdeckProgramId::rebound,
            scripting::ScriptCyberdeckProgramId::medic,
            scripting::ScriptCyberdeckProgramId::shield,
            scripting::ScriptCyberdeckProgramId::smoke,
            scripting::ScriptCyberdeckProgramId::mirrors,
            scripting::ScriptCyberdeckProgramId::sleaze,
            scripting::ScriptCyberdeckProgramId::deception,
            scripting::ScriptCyberdeckProgramId::relocate,
            scripting::ScriptCyberdeckProgramId::analyze,
        }};
    bool named_program_boundary_matches = true;
    for (std::size_t slot = 0U; slot < programs_by_slot.size(); ++slot) {
        const auto program_id = scripting::script_cyberdeck_program_from_key(
            scripting::script_cyberdeck_program_key(programs_by_slot[slot]));
        const auto program_at_slot =
            scripting::script_cyberdeck_program_from_rating_slot(slot);
        named_program_boundary_matches = named_program_boundary_matches &&
            program_id == programs_by_slot[slot] &&
            program_at_slot == programs_by_slot[slot] &&
            scripting::script_cyberdeck_program_rating_slot(
                programs_by_slot[slot]) == slot;
    }
    struct ProgramQuoteCase {
        scripting::ScriptCyberdeckProgramId program;
        std::uint32_t expected_cost;
    };
    constexpr std::array<ProgramQuoteCase, 7U> utility_quote_cases{{
        {scripting::ScriptCyberdeckProgramId::attack, 1500U},
        {scripting::ScriptCyberdeckProgramId::slow, 3000U},
        {scripting::ScriptCyberdeckProgramId::medic, 3000U},
        {scripting::ScriptCyberdeckProgramId::shield, 3000U},
        {scripting::ScriptCyberdeckProgramId::mirrors, 2250U},
        {scripting::ScriptCyberdeckProgramId::sleaze, 2250U},
        {scripting::ScriptCyberdeckProgramId::analyze, 2250U},
    }};
    bool every_named_utility_quote_matches = true;
    for (const auto& quote_case : utility_quote_cases) {
        const auto quote = scripts.shop_cyberdeck_program_upgrade_quote(
            quote_case.program, 1000U, program_ratings, empty_data_files, 2U);
        every_named_utility_quote_matches =
            every_named_utility_quote_matches && quote.has_value() &&
            quote->program_id == quote_case.program &&
            quote->status ==
                scripting::ScriptShopCyberdeckRatingUpgradeStatus::available &&
            quote->cost == quote_case.expected_cost;
    }
    if (!expect(named_program_boundary_matches &&
                    every_named_utility_quote_matches,
                "Named cyberdeck program IDs lost their rating slots or ROM prices")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    const std::array<std::uint8_t, 4U> rating_persona{{2U, 4U, 5U, 1U}};
    const auto quote_mpcp = scripts.shop_cyberdeck_rating_upgrade_quote(
        scripting::ScriptShopCyberdeckRatingUpgradeStat::mpcp_repair, 2, 6U,
        rating_persona);
    const auto quote_body = scripts.shop_cyberdeck_rating_upgrade_quote(
        scripting::ScriptShopCyberdeckRatingUpgradeStat::body, 2, 6U,
        rating_persona);
    const auto quote_evasion = scripts.shop_cyberdeck_rating_upgrade_quote(
        scripting::ScriptShopCyberdeckRatingUpgradeStat::evasion, 2, 6U,
        rating_persona);
    const auto quote_masking = scripts.shop_cyberdeck_rating_upgrade_quote(
        scripting::ScriptShopCyberdeckRatingUpgradeStat::masking, 2, 6U,
        rating_persona);
    const auto quote_sensors = scripts.shop_cyberdeck_rating_upgrade_quote(
        scripting::ScriptShopCyberdeckRatingUpgradeStat::sensors, 2, 6U,
        rating_persona);
    if (!expect(quote_mpcp.has_value() &&
                    quote_mpcp->status ==
                        scripting::ScriptShopCyberdeckRatingUpgradeStatus::
                            available &&
                    quote_mpcp->next_rating == 8U &&
                    quote_mpcp->cost == 12800U &&
                    quote_body.has_value() && quote_body->next_rating == 3U &&
                    quote_body->cost == 2700U && quote_evasion.has_value() &&
                    quote_evasion->next_rating == 5U &&
                    quote_evasion->cost == 7500U &&
                    quote_masking.has_value() &&
                    quote_masking->next_rating == 6U &&
                    quote_masking->cost == 7200U &&
                    quote_sensors.has_value() &&
                    quote_sensors->next_rating == 2U &&
                    quote_sensors->cost == 800U,
                "Lua quote rules differ from ROM 0x58394 and 0x5787C")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    const auto mpcp_at_capacity = scripts.shop_cyberdeck_rating_upgrade_quote(
        scripting::ScriptShopCyberdeckRatingUpgradeStat::mpcp_repair, 4, 12U,
        rating_persona);
    const auto persona_at_mpcp = scripts.shop_cyberdeck_rating_upgrade_quote(
        scripting::ScriptShopCyberdeckRatingUpgradeStat::body, 2, 6U,
        std::array<std::uint8_t, 4U>{{6U, 4U, 5U, 1U}});
    const auto signed_persona = scripts.shop_cyberdeck_rating_upgrade_quote(
        scripting::ScriptShopCyberdeckRatingUpgradeStat::body, 2, 5U,
        std::array<std::uint8_t, 4U>{{0xFFU, 4U, 5U, 1U}});
    const auto unknown_model = scripts.shop_cyberdeck_rating_upgrade_quote(
        scripting::ScriptShopCyberdeckRatingUpgradeStat::mpcp_repair, 5, 12U,
        rating_persona);
    if (!expect(mpcp_at_capacity.has_value() &&
                    mpcp_at_capacity->status ==
                        scripting::ScriptShopCyberdeckRatingUpgradeStatus::
                            mpcp_at_capacity &&
                    persona_at_mpcp.has_value() &&
                    persona_at_mpcp->status ==
                        scripting::ScriptShopCyberdeckRatingUpgradeStatus::
                            persona_at_mpcp &&
                    signed_persona.has_value() &&
                    signed_persona->status ==
                        scripting::ScriptShopCyberdeckRatingUpgradeStatus::
                            available &&
                    signed_persona->next_rating == 0U &&
                    signed_persona->cost == 0U &&
                    unknown_model.has_value() &&
                    unknown_model->status ==
                        scripting::ScriptShopCyberdeckRatingUpgradeStatus::
                            source_boundary,
                "Lua rating quote lost source cap, signed-byte, or boundary cases")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    const auto merlins_lore = scripts.shop_definition("merlins_lore");
    if (!expect(merlins_lore.has_value() &&
                    merlins_lore->menu_mode == 5U &&
                    merlins_lore->menu_result == 0 &&
                    merlins_lore->title_key ==
                        "shop.service.option.merlins_lore" &&
                    merlins_lore->groups.size() == 4U,
                "Merlin's Lore catalog lost its ROM mode/result") ||
        !expect(merlins_lore->groups[0].id == "magic_spells" &&
                    merlins_lore->groups[0].progression_offers.size() == 6U &&
                    merlins_lore->groups[0].progression_offers[0].action_code ==
                        0x07U &&
                    merlins_lore->groups[0].progression_offers[2].action_code ==
                        0x09U &&
                    merlins_lore->groups[0].progression_offers[3].action_code ==
                        0x06U &&
                    merlins_lore->groups[0].progression_offers[5].action_code ==
                        0x0BU &&
                    merlins_lore->groups[0].progression_offers[0].source_metadata ==
                        0x06U &&
                    merlins_lore->groups[0].progression_offers[0].base_cost ==
                        1000U,
                "Merlin's Lore progression rows differ from ROM 0x1AAF80") ||
        !expect(merlins_lore->groups[1].id == "magic_items" &&
                    merlins_lore->groups[1].offers.size() == 4U &&
                    merlins_lore->groups[1].offers[0].type == 0x12U &&
                    merlins_lore->groups[1].offers[0].value == 0x0AU &&
                    merlins_lore->groups[1].offers[0].quantity == 0x0DU &&
                    merlins_lore->groups[1].offers[2].type == 0x27U &&
                    merlins_lore->groups[1].offers[3].value == 0x04U &&
                    merlins_lore->groups[1].offers[3].quantity == 0x20U &&
                    merlins_lore->groups[2].id == "magic_foci" &&
                    merlins_lore->groups[2].offers.size() == 6U &&
                    merlins_lore->groups[2].offers[0].type == 0x25U &&
                    merlins_lore->groups[2].offers[0].quantity == 0x12U &&
                    merlins_lore->groups[2].offers[3].value == 0x04U &&
                    merlins_lore->groups[2].offers[5].type == 0x22U &&
                    merlins_lore->groups[2].offers[5].quantity == 0x16U &&
                    merlins_lore->groups[3].id == "sell",
                "Merlin's Lore item/focus rows differ from ROM 0x1AAF28/0x1AAEE0")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    const auto medicine_lodge = scripts.shop_definition("medicine_lodge");
    if (!expect(medicine_lodge.has_value() &&
                    medicine_lodge->menu_mode == 3U &&
                    medicine_lodge->menu_result == 0 &&
                    medicine_lodge->groups.size() == 4U,
                "Medicine Lodge Lua catalog lost ROM mode/result headings") ||
        !expect(medicine_lodge->text_keys
                        .progression_training_unavailable ==
                    "shop.progression.training_unavailable",
                "Medicine Lodge training-unavailable key differs from ROM") ||
        !expect(medicine_lodge->text_keys.progression_maximum_level ==
                    "shop.progression.maximum_level",
                "Medicine Lodge maximum-level key differs from ROM") ||
        !expect(medicine_lodge->text_keys.progression_cost_heading ==
                    "shop.progression.cost_heading" &&
                    medicine_lodge->text_keys.progression_level_label ==
                        "shop.progression.level_label",
                "Medicine Lodge progression label keys differ from ROM") ||
        !expect(medicine_lodge->groups[0].id == "magic_spells" &&
                    medicine_lodge->groups[0].progression_offers.size() == 5U &&
                    medicine_lodge->groups[0].progression_offers[0].action_code ==
                        0x03U &&
                    medicine_lodge->groups[0].progression_offers[2].action_code ==
                        0x0CU &&
                    medicine_lodge->groups[0].progression_offers[4].action_code ==
                        0x0BU &&
                    medicine_lodge->groups[0].progression_offers[0].source_metadata ==
                        0x06U &&
                    medicine_lodge->groups[0].progression_offers[0].base_cost ==
                        1000U,
                "Medicine Lodge spell rows differ from ROM 0x1AAF40") ||
        !expect(medicine_lodge->groups[1].id == "magic_items" &&
                    medicine_lodge->groups[1].offers.size() == 2U &&
                    medicine_lodge->groups[1].offers[0].type == 0x12U &&
                    medicine_lodge->groups[1].offers[1].type == 0x26U &&
                    medicine_lodge->groups[1].offers[1].quantity == 0x14U &&
                    medicine_lodge->groups[2].id == "magic_foci" &&
                    medicine_lodge->groups[2].offers.size() == 6U &&
                    medicine_lodge->groups[2].offers[0].type == 0x1BU &&
                    medicine_lodge->groups[2].offers[1].value == 0x03U &&
                    medicine_lodge->groups[2].offers[3].quantity == 0x14U &&
                    medicine_lodge->groups[2].offers[4].type == 0x24U &&
                    medicine_lodge->groups[2].offers[5].quantity == 0x14U &&
                    medicine_lodge->groups[3].id == "sell" &&
                    medicine_lodge->groups[3].offers.empty(),
                "Medicine Lodge item rows differ from ROM 0x1AAEF8/0x1AAEB0")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    auto medicine_menu = scripts.open_shop_menu("medicine_lodge");
    if (!expect(medicine_menu.has_value() && medicine_menu->open &&
                    medicine_menu->shop_id == "medicine_lodge" &&
                    medicine_menu->menu_mode == 3U &&
                    medicine_menu->menu_result == 0 &&
                    medicine_menu->event == "opened",
                "Lua did not open Medicine Lodge mode 3/result 0 state")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    medicine_menu = scripts.advance_shop_menu(0x0200U);
    if (!expect(medicine_menu.has_value() &&
                    medicine_menu->event == "panel_changed" &&
                    medicine_menu->action_panel == 1U &&
                    medicine_menu->action_cursor == 0U &&
                    medicine_menu->selected_action == 0U,
                "Lua did not own the Medicine Lodge offer-panel transition")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    medicine_menu = scripts.advance_shop_menu(0x4000U);
    if (!expect(medicine_menu.has_value() &&
                    medicine_menu->event == "progression_selected" &&
                    medicine_menu->action_panel == 1U,
                "Lua did not route the first Medicine Lodge spell selection")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    medicine_menu = scripts.reset_shop_menu();
    if (!expect(medicine_menu.has_value() && medicine_menu->open &&
                    medicine_menu->action_cursor == 0U &&
                    medicine_menu->action_panel == 0U &&
                    medicine_menu->selected_action == 0U,
                "Lua did not reset the active shop-menu selection")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    medicine_menu = scripts.advance_shop_menu(0x0800U);
    if (!expect(medicine_menu.has_value() &&
                    medicine_menu->event == "selection_moved" &&
                    medicine_menu->action_cursor == 1U &&
                    medicine_menu->selected_action == 1U,
                "Lua category navigation did not select Magic Items")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    medicine_menu = scripts.advance_shop_menu(0x0200U);
    medicine_menu = scripts.advance_shop_menu(0x4000U);
    if (!expect(medicine_menu.has_value() &&
                    medicine_menu->event == "purchase_selected" &&
                    medicine_menu->selected_action == 1U,
                "Lua did not route Medicine Lodge item purchase selection")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    medicine_menu = scripts.advance_shop_menu(0x8000U);
    if (!expect(medicine_menu.has_value() && !medicine_menu->open &&
                    medicine_menu->event == "returned_to_field" &&
                    scripts.close_shop_menu(),
                "Lua shop-menu state did not return cleanly to the field")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    const auto wire_masters = scripts.shop_definition("wire_masters");
    constexpr std::array<std::uint32_t, 8U> kCyberwareCosts{{
        500U, 3000U, 1500U, 4000U, 1500U, 10000U, 3000U, 20000U}};
    if (!expect(wire_masters.has_value() &&
                    wire_masters->menu_mode == 7U &&
                    wire_masters->menu_result == 1 &&
                    wire_masters->equipment_upgrade_meter_thresholds ==
                        std::vector<std::uint8_t>{
                            2U, 2U, 1U, 2U, 5U, 10U, 10U, 10U,
                            10U, 5U, 5U, 5U, 20U, 10U, 20U, 32U} &&
                    wire_masters->groups.size() == 1U &&
                    wire_masters->groups[0].id == "cyberware" &&
                    wire_masters->groups[0].equipment_upgrade_offers.size() ==
                        kCyberwareCosts.size(),
                "Wire-Masters Lua catalog lost its mode-7/result-1 selector")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    for (std::size_t index = 0U; index < kCyberwareCosts.size(); ++index) {
        const auto& offer =
            wire_masters->groups[0].equipment_upgrade_offers[index];
        if (!expect(offer.category == index &&
                        offer.base_cost == kCyberwareCosts[index] &&
                        !offer.label_key.empty() &&
                        !offer.selected_name_key.empty() &&
                        !offer.description_key.empty(),
                    "Wire-Masters offer lost its ROM category or text keys")) {
            std::cerr << scripts.failure() << '\n';
            return 1;
        }
    }
    auto wire_menu = scripts.open_shop_menu("wire_masters");
    if (!expect(wire_menu.has_value() && wire_menu->open &&
                    wire_menu->menu_mode == 7U &&
                    wire_menu->menu_result == 1 &&
                    wire_menu->action_panel == 1U &&
                    wire_menu->action_cursor == 0U &&
                    wire_menu->event == "opened",
                "Lua did not start Wire-Masters on its direct selector")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    wire_menu = scripts.advance_shop_menu(0x0100U);
    if (!expect(wire_menu.has_value() && wire_menu->event == "no_change" &&
                    wire_menu->action_cursor == 0U &&
                    wire_menu->action_panel == 1U,
                "Wire-Masters must ignore vertical panel input")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    wire_menu = scripts.advance_shop_menu(0x0800U);
    if (!expect(wire_menu.has_value() &&
                    wire_menu->event == "selection_moved" &&
                    wire_menu->action_cursor == 1U &&
                    wire_menu->selected_action == 1U,
                "Wire-Masters primary cursor increment did not advance its selector")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    wire_menu = scripts.advance_shop_menu(0x0400U);
    wire_menu = scripts.advance_shop_menu(0x4000U);
    if (!expect(wire_menu.has_value() &&
                    wire_menu->event == "equipment_upgrade_selected" &&
                    wire_menu->action_cursor == 0U &&
                    wire_menu->selected_action == 0U,
                "Wire-Masters confirm did not select its first cyberware row")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    wire_menu = scripts.advance_shop_menu(0x8000U);
    if (!expect(wire_menu.has_value() && !wire_menu->open &&
                    wire_menu->event == "returned_to_field" &&
                    scripts.close_shop_menu(),
                "Wire-Masters Start did not return to the field")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }
    const auto* ares_title = scripts.dialogue_text(shop->title_key);
    const auto* transaction_prompt =
        scripts.dialogue_text(shop->text_keys.transaction_prompt);
    const auto* purchase_price =
        scripts.dialogue_text(shop->text_keys.purchase_price_heading);
    const auto* first_category_title =
        scripts.dialogue_text(shop->groups[0].title_keys[1]);
    if (!expect(ares_title != nullptr && *ares_title == "Ares Weapon Emporium" &&
                    transaction_prompt != nullptr &&
                    *transaction_prompt == "Complete Transaction?" &&
                    purchase_price != nullptr &&
                    *purchase_price == "Price        $" &&
                    first_category_title != nullptr &&
                    *first_category_title == " Available Weapons  " &&
                    scripts.dialogue_text(
                        shop->text_keys.universal_clips_title) != nullptr &&
                    *scripts.dialogue_text(
                        shop->text_keys.universal_clips_title) ==
                        "Universal\nGun Clips" &&
                    scripts.dialogue_text(
                        shop->text_keys.universal_clips_description) != nullptr &&
                    scripts.dialogue_text(
                        shop->text_keys.universal_clips_description)->find(
                        "Cost per Clip") != std::string::npos,
                "Lua shop text keys do not resolve to source-derived copy")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto items = scripts.item_catalog();
    constexpr std::array<std::string_view, 50U> kItemIds{{
        "streetline", "model_101t", "american_l36", "security_500",
        "warhawk", "max_power", "predator", "ak_97", "hk227_s",
        "mach_22", "allegiance", "roomsweeper", "frag", "scatter",
        "concussion", "medkit", "stim_patch", "trauma_patch", "fetish",
        "maglock_passkey", "electronic_kit", "smart_goggles",
        "enchanted_dagger", "power_focus", "flame_dart_focus",
        "flame_bolt_focus", "hellblast_focus", "invisibility_focus",
        "sleep_focus", "stink_focus", "supr_barrier_focus",
        "mana_zap_focus", "mana_blast_focus", "mana_storm_focus",
        "rockskin_focus", "heal_wounds_focus", "confusion_focus",
        "barrier_focus", "protection_talisman", "combat_sense_spell_lock",
        "rat_totem", "gator_totem", "bear_totem", "armor_vest",
        "armor_clothing", "armor_jacket", "vest_with_plates",
        "lined_duster", "light_combat_armor", "heavy_combat_armor"}};
    constexpr std::array<std::string_view, 50U> kItemKinds{{
        "firearm", "firearm", "firearm", "firearm", "firearm",
        "firearm", "firearm", "firearm", "firearm", "firearm",
        "firearm", "firearm", "grenade", "grenade", "grenade",
        "medical_kit", "stim_patch", "trauma_patch", "fetish", "passkey",
        "electronic_kit", "smart_goggles", "enchanted_dagger", "power_focus",
        "spell_focus", "spell_focus", "spell_focus", "spell_focus",
        "spell_focus", "spell_focus", "spell_focus", "spell_focus",
        "spell_focus", "spell_focus", "spell_focus", "spell_focus",
        "spell_focus", "spell_focus", "talisman", "spell_lock", "totem",
        "totem", "totem", "armor", "armor", "armor", "armor", "armor",
        "armor", "armor"}};
    // Totem rows 41-43 use D4540 +0x22/+0x24/+0x26 as 0x104F6 modifiers,
    // not purchase prices. Other rows use the +0x22 purchase base.
    constexpr std::array<std::uint16_t, 50U> kPurchaseBaseCosts{{
        100U, 350U, 300U, 450U, 500U, 450U, 450U, 1000U, 1500U, 800U,
        1400U, 1000U, 300U, 180U, 180U, 200U, 300U, 300U, 500U, 10000U,
        1000U, 3000U, 50000U, 15000U, 4000U, 4000U, 4000U, 4000U, 4000U,
        4000U, 4000U, 4000U, 4000U, 4000U, 4000U, 4000U, 4000U, 4000U,
        17500U, 17500U, 0U, 0U, 0U, 200U, 500U, 900U, 600U, 700U,
        10000U, 20000U}};
    constexpr std::array<std::uint8_t, 12U> kWeaponCapacities{{
        6U, 12U, 11U, 25U, 6U, 10U, 15U, 30U, 28U, 24U, 5U, 8U}};
    constexpr std::array<std::string_view, 12U> kWeaponModes{{
        "single_round", "single_round", "single_round", "single_round",
        "single_round", "single_round", "single_round",
        "three_round_burst", "three_round_burst", "three_round_burst",
        "single_round", "single_round"}};
    constexpr std::array<std::uint8_t, 12U> kRoundsPerAction{{
        1U, 1U, 1U, 1U, 1U, 1U, 1U, 3U, 3U, 3U, 1U, 1U}};
    constexpr std::array<std::uint8_t, 12U> kWeaponEffectIndices{{
        0U, 0U, 0U, 0U, 1U, 1U, 1U, 1U, 1U, 1U, 2U, 2U}};
    constexpr std::array<std::string_view, 12U> kReloadDelayScales{{
        "normal", "normal", "normal", "normal", "double", "normal",
        "normal", "normal", "normal", "normal", "double", "double"}};
    constexpr std::array<std::string_view, 12U> kAttackDelayScales{{
        "half", "half", "half", "half", "half", "half", "half",
        "half", "half", "half", "normal", "normal"}};
    constexpr std::array<std::string_view, 13U> kPowerProfiles{{
        "meager", "minor", "very_low", "low", "very_light", "light",
        "medium", "medium_high", "high", "brutal", "severe", "massive",
        "incredible"}};
    constexpr std::array<std::uint16_t, 4U> kTargetMotionMinimumDistances{{
        0x0500U, 0x05A0U, 0x0640U, 0x08C0U}};
    constexpr std::array<std::uint16_t, 4U> kTargetMotionMaximumDistances{{
        0x0640U, 0x0780U, 0x08C0U, 0x0C80U}};
    bool full_catalog_matches = items.has_value() && items->items.size() == 50U;
    if (full_catalog_matches) {
        for (std::size_t index = 0; index < items->items.size(); ++index) {
            const auto& item = items->items[index];
            const auto& rom_item = us_item_catalog()[index];
            const auto source_range_selector = static_cast<std::size_t>(
                rom_item.source_action_parameter_tail);
            const auto item_number = index + 1U < 10U
                ? "0" + std::to_string(index + 1U)
                : std::to_string(index + 1U);
            const auto* image_family = index < 15U
                ? "weapons"
                : index < 18U ? "first.aid"
                : index < 22U ? "miscellaneous"
                : index < 43U ? "magic"
                              : "armor";
            const auto expected_icon_key = std::string("items.") +
                image_family + ".icons.item." + item_number;
            const auto expected_detail_key = std::string("items.") +
                image_family + ".detail.item." + item_number;
            const bool is_totem = index >= 40U && index <= 42U;
            full_catalog_matches =
                full_catalog_matches && item.code == index + 1U &&
                item.id == kItemIds[index] && item.kind == kItemKinds[index] &&
                (is_totem
                     ? !item.pricing.has_value()
                     : item.pricing.has_value() &&
                           item.pricing->purchase_base ==
                               kPurchaseBaseCosts[index] &&
                           item.pricing->purchase_base == rom_item.base_cost &&
                           item.pricing->resale_base ==
                               kPurchaseBaseCosts[index] / 2U) &&
                source_range_selector < kTargetMotionMinimumDistances.size() &&
                item.target_motion_range.minimum_distance ==
                    kTargetMotionMinimumDistances[source_range_selector] &&
                item.target_motion_range.maximum_distance ==
                    kTargetMotionMaximumDistances[source_range_selector] &&
                item.presentation.icon_resource_key == expected_icon_key &&
                item.presentation.detail_resource_key == expected_detail_key &&
                item.has_detail_art == rom_item.has_detail_art &&
                item.name_key == "items.name." + std::to_string(index + 1U) &&
                item.category_key ==
                    "items.category." + std::to_string(index + 1U) &&
                scripts.dialogue_text(item.name_key) != nullptr &&
                scripts.dialogue_text(item.category_key) != nullptr;

            if (index < kWeaponCapacities.size()) {
                const auto& weapon = item.weapon;
                const auto source_effect = find_us_action_effect(
                    kWeaponEffectIndices[index]);
                const auto power_index = static_cast<std::size_t>(
                    rom_item.detail_selector - 1U);
                full_catalog_matches =
                    full_catalog_matches && weapon.has_value() &&
                    weapon->id == item.id && weapon->item_code == item.code &&
                    weapon->magazine_capacity == kWeaponCapacities[index] &&
                    weapon->magazine_capacity ==
                        rom_item.source_combat_factor &&
                    source_effect != nullptr &&
                    weapon->source_action.effect_table_index ==
                        kWeaponEffectIndices[index] &&
                    weapon->source_action.effect_table_index ==
                        static_cast<std::uint8_t>(
                            rom_item.signed_detail_asset_index) &&
                    weapon->source_action.effect_value ==
                        source_effect->negated_source_byte &&
                    weapon->damage_effect ==
                        source_effect->negated_source_byte &&
                    weapon->source_action.difficulty ==
                        rom_item.source_action_difficulty() &&
                    weapon->damage_bar_index == static_cast<std::uint8_t>(
                        rom_item.signed_detail_asset_index) &&
                    power_index < kPowerProfiles.size() &&
                    weapon->power_profile == kPowerProfiles[power_index] &&
                    weapon->fire_mode == kWeaponModes[index] &&
                    weapon->rounds_per_action == kRoundsPerAction[index] &&
                    weapon->attack_cadence == "runner_attribute" &&
                    weapon->trigger_behavior == "repeat_while_held" &&
                    weapon->attack_delay_scale ==
                        kAttackDelayScales[index] &&
                    weapon->reload_delay_scale ==
                        kReloadDelayScales[index] &&
                    !item.detail.has_value() && !item.armor.has_value();
            } else if (index >= 43U) {
                const auto* armor = find_us_armor_definition_for_item_code(
                    item.code);
                full_catalog_matches =
                    full_catalog_matches && item.armor.has_value() &&
                    armor != nullptr &&
                    item.armor->item_id == item.id &&
                    item.armor->item_code == item.code &&
                    item.armor->primary_modifier == armor->primary_modifier &&
                    item.armor->secondary_modifier ==
                        armor->secondary_modifier &&
                    !item.detail.has_value() && !item.weapon.has_value();
            } else if (index >= 40U && index <= 42U) {
                full_catalog_matches =
                    full_catalog_matches && !item.detail.has_value() &&
                    !item.weapon.has_value() && !item.armor.has_value();
            } else {
                full_catalog_matches =
                    full_catalog_matches && !item.detail.has_value() &&
                    !item.weapon.has_value() && !item.armor.has_value();
            }
        }
    }
    if (!expect(items.has_value() && items->items.size() == 50U &&
                    items->detail_text_keys.size() == 32U &&
                    items->detail_label_keys.size() == 3U &&
                    full_catalog_matches &&
                    items->detail_text_keys[31] == "items.action_detail.31",
                "Lua item catalog does not match the complete source item/weapon/armor data") ||
        !expect(scripts.dialogue_text(items->items[0].name_key) != nullptr &&
                    *scripts.dialogue_text(items->items[0].name_key) ==
                        "Streetline" &&
                    scripts.dialogue_text(items->items[0].category_key) !=
                        nullptr &&
                    *scripts.dialogue_text(items->items[0].category_key) ==
                        "Special" &&
                    scripts.dialogue_text(items->items[15].category_key) !=
                        nullptr &&
                    scripts.dialogue_text(items->items[15].category_key)->empty() &&
                    scripts.dialogue_text(items->detail_text_keys[0]) != nullptr &&
                    *scripts.dialogue_text(items->detail_text_keys[0]) ==
                        "A small, cheap hold-out\npistol.\nLight damage, low power.",
                "Lua item text does not preserve ROM names, blank cells, and detail copy")) {
        std::cerr << scripts.failure() << '\n';
        return 1;
    }

    const auto rules = scripts.map_event_rules();
    if (!expect(rules.has_value() && rules->size() == 1U,
                "script package did not define its opening map event")) {
        std::cerr << scripts.failure() << '\n';
        return 2;
    }
    const auto& opening = rules->front();
    if (!expect(opening.scene_id == 2U &&
                    opening.trigger == FieldMapEventTrigger::scene_entry &&
                    opening.scope.has_value() &&
                    opening.scope->min_x == 0x3CE0U &&
                    opening.scope->max_x == 0x3CE0U &&
                    opening.scope->min_y == 0x2D00U &&
                    opening.scope->max_y == 0x2D00U &&
                    opening.repeat_policy ==
                        FieldMapEventRepeatPolicy::once_per_session &&
                    opening.action ==
                        FieldMapEventScriptAction::run_lua_handler &&
                    opening.handler == "new_game_opening_walk",
                "opening map event does not match its typed source profile")) {
        return 3;
    }
    const auto opening_flag = field_map_event_flag(
        FieldMapEventStateFlag::new_game_opening_completed);
    FieldMapEventSystem event_system(*rules);
    if (!expect(event_system.dispatch_scene_entry(
                    {2U, 0x3CE0U, 0x2D00U, 0U, true}).empty() &&
                    event_system.dispatch_scene_entry(
                        {2U, 0x3CE0U, 0x2D00U, opening_flag, true}).size() == 1U &&
                    event_system.dispatch_scene_entry(
                        {2U, 0x3CE0U, 0x2D00U, opening_flag, true}).empty(),
                "loaded opening rule did not enforce its fact and one-shot policy")) {
        return 3;
    }

    const auto task =
        scripts.start_task("field_events", opening.handler);
    if (!expect(task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    task.operation.has_value() &&
                    task.operation->type ==
                        ScriptNativeOperation::Type::actor_walk_direction &&
                    task.operation->actor_id == "player" &&
                    task.operation->direction ==
                        MovementDirection::north &&
                    scripts.task_waiting_for_native_operation(),
                "opening handler did not yield its typed player movement")) {
        std::cerr << scripts.failure() << '\n';
        return 4;
    }
    const auto resumed = scripts.complete_native_operation(true);
    if (!expect(resumed.status == ScriptTaskStep::Status::completed &&
                    !scripts.task_waiting_for_native_operation(),
                "opening handler did not resume after native movement")) {
        std::cerr << scripts.failure() << '\n';
        return 4;
    }

    const StoryFacts completed{{"motel_bill_paid", true}};
    scripts.set_story_state(completed);
    scripts.set_location_context("motel", "stoker_motel");
    const auto manager =
        scripts.string_list("motel", "manager_choices");
    if (!expect(manager.has_value() && manager->size() == 2U &&
                    (*manager)[0] == "crash" && (*manager)[1] == "leave",
                "ordinary manager menu does not have its two source choices")) {
        std::cerr << scripts.failure() << '\n';
        return 9;
    }
    scripts.set_location_context("motel", "downtown_motel");
    const auto ordinary_motel_manager =
        scripts.string_list("motel", "manager_choices");
    if (!expect(ordinary_motel_manager.has_value() &&
                    ordinary_motel_manager->size() == 2U,
                "Michael quest hook leaked into another motel")) {
        return 10;
    }
    const StoryFacts stoker_unpaid{{"motel_bill_paid", false}};
    scripts.set_story_state(stoker_unpaid);
    scripts.set_location_context(
        "motel", "stoker_motel", "stoker.motel", "stoker");
    scripts.set_field_mode_context(ScriptFieldModeContext{2U, 2U, 0});
    const auto stoker_interaction =
        scripts.start_task("michael_package", "stoker_interaction");
    if (!expect(stoker_interaction.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    stoker_interaction.operation.has_value() &&
                    stoker_interaction.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    stoker_interaction.operation->dialogue.has_value() &&
                    stoker_interaction.operation->dialogue->event_id ==
                        "arrival" && !has_story_fact(scripts.story_state(), "story_trigger_active_0"),
                "Stoker JSON graph did not begin with its source page")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    auto repeat_choice = scripts.complete_native_operation(true);
    if (!expect(repeat_choice.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    repeat_choice.operation.has_value() &&
                    repeat_choice.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    repeat_choice.operation->menu.has_value() &&
                    repeat_choice.operation->menu->choices.size() == 3U &&
                    repeat_choice.operation->menu->speaker_id == "stoker",
                "Stoker arrival page did not continue into its JSON choices")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    repeat_choice = scripts.complete_native_menu_choice("package");
    if (!expect(repeat_choice.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    repeat_choice.operation.has_value() &&
                    repeat_choice.operation->type ==
                        ScriptNativeOperation::Type::service_call &&
                    repeat_choice.operation->service_id ==
                        "michael_package.prepare_debt_offer",
                "Michael choice did not request its native quest-state service")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    repeat_choice = scripts.complete_native_service_result("ready");
    if (!expect(repeat_choice.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    repeat_choice.operation.has_value() &&
                    repeat_choice.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    repeat_choice.operation->menu.has_value() &&
                    repeat_choice.operation->menu->id == "debt" &&
                    repeat_choice.operation->menu->choices.size() == 2U,
                "Michael service did not resume into the scripted debt menu")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    repeat_choice = scripts.complete_native_menu_choice("jump-house");
    if (!expect(repeat_choice.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    repeat_choice.operation.has_value() &&
                    repeat_choice.operation->type ==
                        ScriptNativeOperation::Type::service_call &&
                    repeat_choice.operation->service_id ==
                        "michael_package.jump_house_referral",
                "Jump House choice did not yield its native referral service")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    repeat_choice = scripts.complete_native_service_result("ready");
    if (!expect(repeat_choice.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    repeat_choice.operation.has_value() &&
                    repeat_choice.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    repeat_choice.operation->dialogue.has_value() &&
                    repeat_choice.operation->dialogue->event_id ==
                        "jump-house",
                "referral service did not yield the script-selected dialogue")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    repeat_choice = scripts.complete_native_operation(true);
    if (!expect(repeat_choice.status == ScriptTaskStep::Status::completed,
                "Michael's scripted referral dialogue did not complete")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }

    const auto manager_interaction =
        scripts.start_task("motel", "manager_interaction");
    if (!expect(manager_interaction.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    manager_interaction.operation.has_value() &&
                    manager_interaction.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    manager_interaction.operation->menu.has_value() &&
                    manager_interaction.operation->menu->title_key.empty() &&
                    manager_interaction.operation->menu->choices.size() == 2U,
                "shared motel script did not yield an unmapped stable-id menu")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    const auto manager_menu_content = scripts.resolve_dialogue_menu(
        *manager_interaction.operation->menu);
    if (!expect(manager_menu_content.has_value() &&
                    manager_menu_content->title_key ==
                        "stoker.motel.manager.title" &&
                    manager_menu_content->choices[0].label_key ==
                        "stoker.motel.option.crash" &&
                    manager_menu_content->choices[1].label_key ==
                        "stoker.motel.option.leave",
                "Lua did not map the shared motel menu text explicitly")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    const auto menu_selection =
        scripts.complete_native_menu_choice("leave");
    if (!expect(menu_selection.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    menu_selection.operation.has_value() &&
                    menu_selection.operation->dialogue.has_value() &&
                    menu_selection.operation->dialogue->event_id == "leave" &&
                    scripts.complete_native_operation(true).status ==
                        ScriptTaskStep::Status::completed,
                "shared motel manager choice did not resume with its stable id")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }

    auto room_interaction =
        scripts.start_task("motel", "manager_interaction");
    if (!expect(room_interaction.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    room_interaction.operation.has_value() &&
                    room_interaction.operation->type ==
                        ScriptNativeOperation::Type::ui_menu,
                "motel interaction did not offer its manager menu")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    room_interaction = scripts.complete_native_menu_choice("crash");
    if (!expect(room_interaction.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    room_interaction.operation.has_value() &&
                    room_interaction.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    room_interaction.operation->menu.has_value() &&
                    room_interaction.operation->menu->id == "room" &&
                    room_interaction.operation->menu->choices.size() == 2U,
                "Crash choice did not continue into the generic room menu")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    room_interaction = scripts.complete_native_menu_choice("pay");
    if (!expect(room_interaction.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    room_interaction.operation.has_value() &&
                    room_interaction.operation->type ==
                        ScriptNativeOperation::Type::service_call &&
                    room_interaction.operation->service_id ==
                        "motel.pay_room",
                "room menu did not yield its native payment service")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    room_interaction = scripts.complete_native_service_result("paid");
    if (!expect(room_interaction.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    room_interaction.operation.has_value() &&
                    room_interaction.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    room_interaction.operation->dialogue.has_value() &&
                    room_interaction.operation->dialogue->event_id ==
                        "room.paid",
                "payment result did not select its scripted result dialogue")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    room_interaction = scripts.complete_native_operation(true);
    if (!expect(room_interaction.status ==
                        ScriptTaskStep::Status::completed &&
                    room_interaction.result_id ==
                        std::optional<std::string>{"hotel-options"},
                "successful room payment did not request hotel options")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }

    const auto leave_interaction =
        scripts.start_task("motel", "manager_interaction");
    if (!expect(leave_interaction.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    leave_interaction.operation.has_value() &&
                    leave_interaction.operation->type ==
                        ScriptNativeOperation::Type::ui_menu,
                "shared motel interaction did not open its manager menu")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    auto leave_step = scripts.complete_native_menu_choice("leave");
    if (!expect(leave_step.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    leave_step.operation.has_value() &&
                    leave_step.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    leave_step.operation->dialogue.has_value() &&
                    leave_step.operation->dialogue->speaker_id == "stoker" &&
                    leave_step.operation->dialogue->text_profile ==
                        "stoker.motel" &&
                    leave_step.operation->dialogue->event_id == "leave",
                "shared leave choice did not resolve location dialogue")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    leave_step = scripts.complete_native_operation(true);
    if (!expect(leave_step.status == ScriptTaskStep::Status::completed &&
                    leave_step.result_id ==
                        std::optional<std::string>{"leave"},
                "motel leave flow did not return its stable choice ID")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }

    scripts.set_story_state(completed);
    scripts.set_location_context("motel", "downtown_motel",
                                 "downtown.motel");
    auto generic_motel =
        scripts.start_task("motel", "manager_interaction");
    if (!expect(generic_motel.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    generic_motel.operation.has_value() &&
                    generic_motel.operation->menu.has_value() &&
                    generic_motel.operation->menu->choices.size() == 2U,
                "shared motel handler did not work without Stoker context")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    generic_motel = scripts.complete_native_menu_choice("leave");
    if (!expect(generic_motel.status == ScriptTaskStep::Status::completed &&
                    generic_motel.result_id ==
                        std::optional<std::string>{"leave"},
                "generic motel Leave incorrectly required a speaker dialogue")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }

    StoryFacts native_story{
        {"motel_bill_paid", false},
    };
    scripts.set_story_fact_accessors(
        [&native_story](const std::string_view name)
            -> std::optional<bool> {
            const auto fact = native_story.find(std::string(name));
            return fact == native_story.end()
                       ? std::nullopt
                       : std::optional<bool>{fact->second};
        },
        [&native_story](const std::string_view name, const bool value) {
            const auto fact = native_story.find(std::string(name));
            if (fact == native_story.end()) {
                return false;
            }
            fact->second = value;
            return true;
        });
    scripts.set_location_context(
        "motel", "stoker_motel", "stoker.motel", "stoker");
    scripts.set_field_mode_context(ScriptFieldModeContext{2U, 2U, 0});
    auto native_first_visit =
        scripts.start_task("michael_package", "stoker_interaction");
    if (!expect(native_first_visit.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    native_first_visit.operation.has_value() &&
                    native_first_visit.operation->dialogue.has_value() &&
                    native_first_visit.operation->dialogue->event_id ==
                        "arrival",
                "Stoker graph did not read its source gate from native facts")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }
    scripts.cancel_task();
    native_story["motel_bill_paid"] = true;
    const auto native_completed_visit =
        scripts.start_task("michael_package", "stoker_interaction");
    if (!expect(native_completed_visit.status ==
                        ScriptTaskStep::Status::completed &&
                    native_completed_visit.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*native_completed_visit.dialogue_outcome) ==
                        DialogueOutcomeType::source_boundary,
                "Stoker graph did not reread changed native story facts")) {
        std::cerr << scripts.failure() << '\n';
        return 13;
    }

    GameScriptRuntime sequence_scripts;
    if (!expect(sequence_scripts.load_package(
                    SHADOWRUN_GAMEPLAY_SCRIPT_FIXTURE_ROOT),
                "coroutine fixture did not load")) {
        std::cerr << sequence_scripts.failure() << '\n';
        return 14;
    }
    auto sequence_step =
        sequence_scripts.start_task("field_events", "walk_twice");
    if (!expect(sequence_step.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    sequence_step.operation.has_value() &&
                    sequence_step.operation->type ==
                        ScriptNativeOperation::Type::actor_walk_direction &&
                    sequence_step.operation->direction ==
                        MovementDirection::north,
                "first sequential actor operation did not yield")) {
        std::cerr << sequence_scripts.failure() << '\n';
        return 14;
    }
    sequence_step = sequence_scripts.complete_native_operation(true);
    if (!expect(sequence_step.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    sequence_step.operation.has_value() &&
                    sequence_step.operation->direction ==
                        MovementDirection::north_east,
                "script did not resume and yield its second actor operation")) {
        std::cerr << sequence_scripts.failure() << '\n';
        return 14;
    }
    sequence_step = sequence_scripts.complete_native_operation(true);
    if (!expect(sequence_step.status == ScriptTaskStep::Status::completed,
                "script did not finish after sequential native operations")) {
        std::cerr << sequence_scripts.failure() << '\n';
        return 14;
    }

    sequence_step = sequence_scripts.start_task(
        "field_events", "service_roundtrip");
    if (!expect(sequence_step.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    sequence_step.operation.has_value() &&
                    sequence_step.operation->type ==
                        ScriptNativeOperation::Type::service_call &&
                    sequence_step.operation->service_id ==
                        "inventory.collect",
                "service operation did not yield its namespaced action id")) {
        std::cerr << sequence_scripts.failure() << '\n';
        return 14;
    }
    sequence_step =
        sequence_scripts.complete_native_service_result("accepted");
    if (!expect(sequence_step.status == ScriptTaskStep::Status::completed &&
                    sequence_step.result_id ==
                        std::optional<std::string>{"item-collected"},
                "service result did not resume Lua with its stable result id")) {
        std::cerr << sequence_scripts.failure() << '\n';
        return 14;
    }

    scripts.set_location_context(
        "activity", "resource_scene", "field.activity");
    auto resource_menu = scripts.start_task(
        "field_activities", "resource_scene_main_menu");
    if (!expect(resource_menu.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    resource_menu.operation.has_value() &&
                    resource_menu.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    resource_menu.operation->menu.has_value() &&
                    resource_menu.operation->menu->input_mode ==
                        ScriptMenuInputMode::cursor &&
                    resource_menu.operation->menu->selected_index == 0U &&
                    resource_menu.operation->menu->choices.size() == 2U,
                "resource Main Menu did not yield its Lua cursor state")) {
        std::cerr << scripts.failure() << '\n';
        return 15;
    }
    resource_menu = scripts.complete_native_menu_input("down");
    if (!expect(resource_menu.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    resource_menu.operation.has_value() &&
                    resource_menu.operation->menu.has_value() &&
                    resource_menu.operation->menu->selected_index == 1U,
                "Lua did not advance its cursor selection after Down")) {
        std::cerr << scripts.failure() << '\n';
        return 15;
    }
    resource_menu = scripts.complete_native_menu_input("up");
    if (!expect(resource_menu.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    resource_menu.operation.has_value() &&
                    resource_menu.operation->menu.has_value() &&
                    resource_menu.operation->menu->selected_index == 0U,
                "Lua did not wrap its cursor selection after Up")) {
        std::cerr << scripts.failure() << '\n';
        return 15;
    }
    resource_menu = scripts.complete_native_menu_input("cancel");
    if (!expect(resource_menu.status == ScriptTaskStep::Status::completed &&
                    resource_menu.result_id == std::optional<std::string>{
                        "return_from_world_activity"},
                "Start did not select the Lua resource-scene Exit action")) {
        std::cerr << scripts.failure() << '\n';
        return 15;
    }

    struct ResourceMatrixTarget {
        std::uint8_t scene_id;
        std::uint8_t system_id;
        std::uint8_t node_id;
    };
    scripts.set_story_fact_accessors({}, {});
    constexpr std::array<ResourceMatrixTarget, 23U> resource_targets{{
        {21U, 0x16U, 0x0DU}, {22U, 0x16U, 0x0DU},
        {23U, 0x16U, 0x06U}, {24U, 0x16U, 0x08U},
        {25U, 0x16U, 0x0FU}, {26U, 0x18U, 0x16U},
        {27U, 0x18U, 0x03U}, {28U, 0x18U, 0x09U},
        {29U, 0x18U, 0x1AU}, {30U, 0x14U, 0x07U},
        {31U, 0x14U, 0x02U}, {32U, 0x14U, 0x09U},
        {33U, 0x14U, 0x18U}, {34U, 0x14U, 0x0EU},
        {35U, 0x15U, 0x03U}, {36U, 0x15U, 0x04U},
        {37U, 0x15U, 0x08U}, {38U, 0x15U, 0x13U},
        {39U, 0x15U, 0x14U}, {40U, 0x15U, 0x12U},
        {41U, 0x17U, 0x15U}, {42U, 0x17U, 0x09U},
        {43U, 0x17U, 0x0BU},
    }};
    scripts.set_story_state({
        {"cyberspace_deck_present", true},
        {"cyberspace_mpcp_functional", true},
        {"cyberspace_datajack_present", true},
    });
    for (const auto& target : resource_targets) {
        scripts.set_location_context(
            "activity", "resource_scene", "field.activity", "", "",
            target.scene_id);
        auto resource_entry = scripts.start_task(
            "field_activities", "resource_scene_main_menu");
        if (!expect(resource_entry.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                        resource_entry.operation.has_value() &&
                        resource_entry.operation->type ==
                            ScriptNativeOperation::Type::ui_menu &&
                        resource_entry.operation->menu.has_value() &&
                        resource_entry.operation->menu->id == "resource_main",
                    "resource scene did not open its Main Menu")) {
            std::cerr << scripts.failure() << '\n';
            return 15;
        }
        resource_entry = scripts.complete_native_menu_input("confirm");
        const auto expected_target = "matrix_entry_target_" +
            std::to_string(target.system_id) + "_" +
            std::to_string(target.node_id);
        if (!expect(resource_entry.status == ScriptTaskStep::Status::completed &&
                        resource_entry.result_id == expected_target,
                    "resource scene did not return its ROM Matrix system/node "
                    "directly from the Main Menu")) {
            std::cerr << "scene " << static_cast<unsigned>(target.scene_id)
                      << ": " << scripts.failure() << '\n';
            return 15;
        }
    }
    scripts.set_story_state({
        {"cyberspace_deck_present", true},
        {"cyberspace_mpcp_functional", true},
        {"cyberspace_datajack_present", false},
    });
    scripts.set_location_context(
        "activity", "resource_scene", "field.activity", "", "", 26U);
    auto denied_resource_entry = scripts.start_dialogue_task(
        ScriptDialogueSource::field_menu,
        "field_activities", "resource_scene_main_menu");
    denied_resource_entry =
        scripts.complete_native_menu_input("confirm");
    if (!expect(denied_resource_entry.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    denied_resource_entry.operation.has_value() &&
                    denied_resource_entry.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    denied_resource_entry.operation->dialogue.has_value() &&
                    denied_resource_entry.operation->dialogue->event_id ==
                        "cyberspace_no_datajack" &&
                    denied_resource_entry.operation->dialogue->speaker_id ==
                        "field_narrator" &&
                    denied_resource_entry.operation->dialogue->text_profile ==
                        "field.world_event",
                "resource-scene Matrix entry bypassed the ROM datajack gate")) {
        std::cerr << scripts.failure() << '\n';
        return 15;
    }
    denied_resource_entry = scripts.complete_native_operation(true);
    if (!expect(denied_resource_entry.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    denied_resource_entry.operation.has_value() &&
                    denied_resource_entry.operation->menu.has_value() &&
                    denied_resource_entry.operation->menu->id ==
                        "resource_main",
                "resource-scene Matrix denial did not return to Main Menu")) {
        std::cerr << scripts.failure() << '\n';
        return 15;
    }
    denied_resource_entry =
        scripts.complete_native_menu_input("cancel");
    if (!expect(denied_resource_entry.status ==
                    ScriptTaskStep::Status::awaiting_native_operation &&
                denied_resource_entry.operation.has_value() &&
                denied_resource_entry.operation->type ==
                    ScriptNativeOperation::Type::service_call &&
                denied_resource_entry.operation->service_id ==
                    "dialogue_exit.restore_field_context_"
                    "return_to_activity_source" &&
                denied_resource_entry.dialogue_open.has_value() &&
                denied_resource_entry.dialogue_open->exit_behavior ==
                    "return_to_activity_source" &&
                denied_resource_entry.dialogue_open->transition == "fade" &&
                denied_resource_entry.dialogue_open->music_return_policy ==
                    "resume_scene_profile",
                "resource-scene exit did not request its common-framework "
                "return operation")) {
        std::cerr << scripts.failure() << '\n';
        return 15;
    }
    denied_resource_entry =
        scripts.complete_native_service_result("applied");
    if (!expect(denied_resource_entry.status ==
                        ScriptTaskStep::Status::completed &&
                    denied_resource_entry.result_id == std::optional<
                        std::string>{"return_from_world_activity"},
                "resource-scene menu did not remain usable after denial")) {
        std::cerr << scripts.failure() << '\n';
        return 15;
    }
    scripts.set_location_context(
        "activity", "resource_scene", "field.activity");
    auto unresolved_resource_entry = scripts.start_task(
        "field_activities", "resource_scene_main_menu");
    unresolved_resource_entry = scripts.complete_native_menu_input("confirm");
    if (!expect(unresolved_resource_entry.status ==
                        ScriptTaskStep::Status::completed &&
                    unresolved_resource_entry.dialogue_outcome.has_value() &&
                    std::holds_alternative<SourceBoundaryOutcome>(
                        *unresolved_resource_entry.dialogue_outcome),
                "unmapped resource scene did not report its Lua boundary")) {
        std::cerr << scripts.failure() << '\n';
        return 15;
    }

    scripts.set_story_fact_accessors({}, {});
    scripts.set_story_state({
        {"vigore_search_pending", true},
        {"vigore_search_consumed", false},
        {"vigore_search_completed", false},
    });
    scripts.set_location_context(
        "field_map", "redmond_barrens", "field.world_event",
        "field_narrator");
    const auto vigore_search_decision = scripts.call_string(
        "redmond_barrens", "should_run_vigore_search");
    if (!expect(vigore_search_decision == "run",
                "Lua did not select the pending Redmond event-7 story service")) {
        std::cerr << scripts.failure() << '\n';
        return 16;
    }
    auto vigore_search =
        scripts.start_task("redmond_barrens", "run_vigore_search");
    constexpr std::array<std::string_view, 3> vigore_search_pages{{
        "redmond.vigore-search.page-0",
        "redmond.vigore-search.page-1",
        "redmond.vigore-search.page-2",
    }};
    for (std::size_t page = 0U; page < vigore_search_pages.size(); ++page) {
        if (!expect(vigore_search.status ==
                            ScriptTaskStep::Status::awaiting_native_operation &&
                        vigore_search.operation.has_value() &&
                        vigore_search.operation->type ==
                            ScriptNativeOperation::Type::ui_say &&
                        vigore_search.operation->dialogue.has_value() &&
                        vigore_search.operation->dialogue->speaker_id ==
                            "field_narrator" &&
                        vigore_search.operation->dialogue->text_profile ==
                            "field.world_event" &&
                        vigore_search.operation->dialogue->event_id ==
                            vigore_search_pages[page],
                    "Lua Redmond event did not yield the ROM page in order")) {
            std::cerr << scripts.failure() << '\n';
            return 16;
        }
        const auto page_text = scripts.dialogue_event_text_keys(
            "field_narrator", "field.world_event",
            vigore_search_pages[page]);
        const auto* continuation_text =
            page_text.has_value() &&
                    !page_text->continuation_key.empty()
                ? scripts.dialogue_text(page_text->continuation_key)
                : nullptr;
        if (!expect(page_text.has_value() &&
                        !page_text->title_key.empty() &&
                        scripts.dialogue_text(page_text->title_key) != nullptr &&
                        ((page < 2U && page_text->continuation_key ==
                            "shared.more" && continuation_text != nullptr &&
                          continuation_text->find("MORE") !=
                              std::string_view::npos) ||
                         (page == 2U && page_text->continuation_key.empty())),
                    "Lua Redmond event page lost its ROM text or prompt state")) {
            std::cerr << scripts.failure() << '\n';
            return 16;
        }
        vigore_search = scripts.complete_native_operation(true);
    }
    if (!expect(vigore_search.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    vigore_search.operation.has_value() &&
                    vigore_search.operation->type ==
                        ScriptNativeOperation::Type::service_call &&
                    vigore_search.operation->service_id ==
                        "party.award_karma_2",
                "Lua Redmond event did not request its source +2 Karma reward")) {
        std::cerr << scripts.failure() << '\n';
        return 16;
    }
    vigore_search = scripts.complete_native_service_result("applied");
    if (!expect(vigore_search.status == ScriptTaskStep::Status::completed &&
                    vigore_search.result_id ==
                        std::optional<std::string>{"completed"} &&
                    scripts.story_state().at("vigore_search_completed"),
                "Lua Redmond event did not publish completion after its last page")) {
        std::cerr << scripts.failure() << '\n';
        return 16;
    }

    constexpr std::string_view kTarislarCityInnLocation =
        "puyallup_site_03_tarislar_city_inn";
    scripts.set_story_state({
        {"motel_bill_paid", true},
        {"tarislar_asked_shale", false},
        {"michael_mission_told", false},
        {"frosty_met", false},
    });
    scripts.set_location_context(
        "building", kTarislarCityInnLocation, "tarislar.city_inn",
        "tarislar_city_inn_manager");
    scripts.set_field_mode_context(ScriptFieldModeContext{1U, 1U, 0});
    FieldScriptRouteContext inn_context{};
    inn_context.scene_id = 1U;
    inn_context.field_mode = 1U;
    inn_context.event_code = FieldCollisionEventCode::event_1;
    inn_context.event_table_available = true;
    inn_context.event_table[1U] = 53U;
    inn_context.alternate_result = 0;
    const auto inn_title_service =
        scripts.resolve_field_location_route(inn_context);
    if (!expect(inn_title_service.has_value() &&
                    inn_title_service->kind ==
                        FieldScriptRouteKind::field_service &&
                    inn_title_service->script ==
                        FieldScriptId::lua_field_service &&
                    inn_title_service->indexed_title_service.has_value() &&
                    inn_title_service->indexed_title_service->module ==
                        "tarislar_city_inn" &&
                    inn_title_service->indexed_title_service->function ==
                        "present_indexed_title_service" &&
                    inn_title_service->indexed_title_service->location_id ==
                        kTarislarCityInnLocation,
                "Lua did not select the Inn's indexed title-service task")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    auto inn_default_route_context = inn_context;
    inn_default_route_context.alternate_result = 1;
    const auto inn_default_route =
        scripts.resolve_field_location_route(inn_default_route_context);
    if (!expect(inn_default_route.has_value() &&
                    inn_default_route->kind ==
                        FieldScriptRouteKind::area_event &&
                    inn_default_route->area_event_target ==
                        std::optional<std::uint8_t>{53U} &&
                    inn_default_route->field_exit_prompt.has_value() &&
                    inn_default_route->field_exit_prompt->module ==
                        "tarislar_city_inn" &&
                    inn_default_route->field_exit_prompt->function ==
                        "present_field_exit_prompt" &&
                    scripts.dialogue_text("tarislar.city_inn.entry") !=
                        nullptr &&
                    scripts.dialogue_text("tarislar.city_inn.option.shale") !=
                        nullptr,
                "Inn default route lost its ROM event byte, Lua prompt task, or regenerated text")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    auto inn_task = scripts.start_task(
        "tarislar_city_inn", "present_indexed_title_service");
    const auto inn_entry_text = scripts.dialogue_event_text_keys(
        "tarislar_city_inn_manager", "tarislar.city_inn", "entry");
    if (!expect(inn_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    inn_task.operation.has_value() &&
                    inn_task.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    inn_task.operation->dialogue.has_value() &&
                    inn_task.operation->dialogue->speaker_id ==
                        "tarislar_city_inn_manager" &&
                    inn_task.operation->dialogue->event_id == "entry" &&
                    inn_task.operation->dialogue->input_delay_frames == 12U &&
                    inn_entry_text.has_value() &&
                    inn_entry_text->title_key == "tarislar.city_inn.entry" && !has_story_fact(scripts.story_state(), "story_trigger_active_1"),
                "Inn JSON graph did not open its generated intro under story trigger 1")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    inn_task = scripts.complete_native_operation(true);
    if (!expect(inn_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    inn_task.operation.has_value() &&
                    inn_task.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    inn_task.operation->menu.has_value() &&
                    inn_task.operation->menu->id == "inn_service" &&
                    inn_task.operation->menu->speaker_id ==
                        "tarislar_city_inn_manager" &&
                    !inn_task.operation->menu->inline_prompt &&
                    inn_task.operation->menu->choices.size() == 3U,
                "Inn JSON graph did not expose crash, leave, and Tabatha choices")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    const auto inn_service_menu = scripts.resolve_dialogue_menu(
        *inn_task.operation->menu);
    if (!expect(inn_service_menu.has_value() &&
                    inn_service_menu->title_key ==
                        "tarislar.city_inn.offer" &&
                    inn_service_menu->choices.size() == 3U,
                "Inn service choices do not resolve from its JSON menu definition")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    const auto* inn_offer_text =
        scripts.dialogue_text("tarislar.city_inn.offer");
    if (!expect(inn_offer_text != nullptr &&
                    inn_service_menu->title_key == "tarislar.city_inn.offer",
                "Inn menu title does not resolve to its generated ROM text")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    inn_task = scripts.complete_native_menu_choice("leave");
    if (!expect(inn_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    inn_task.operation.has_value() &&
                    inn_task.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    inn_task.operation->dialogue.has_value() &&
                    inn_task.operation->dialogue->event_id == "leave",
                "Inn leave choice did not produce the source farewell")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    inn_task = scripts.complete_native_operation(true);
    if (!expect(inn_task.status == ScriptTaskStep::Status::completed &&
                    inn_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*inn_task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place,
                "Inn JSON graph did not continue in place after leaving")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    constexpr std::string_view kWylieGalaInnLocation =
        "penumbra_site_09_wylies_gala_inn";
    scripts.set_location_context(
        "building", kWylieGalaInnLocation, "penumbra.wylies_gala_inn",
        "wylie_gala_inn_narrator");
    FieldScriptRouteContext wylie_context{};
    wylie_context.scene_id = 3U;
    wylie_context.field_mode = 3U;
    wylie_context.event_code = FieldCollisionEventCode::event_1;
    wylie_context.event_table_available = true;
    wylie_context.event_table[1U] = 13U;
    const auto wylie_route = scripts.resolve_field_location_route(
        wylie_context);
    if (!expect(wylie_route.has_value() &&
                    wylie_route->kind == FieldScriptRouteKind::area_event &&
                    wylie_route->area_event_target ==
                        std::optional<std::uint8_t>{13U} &&
                    wylie_route->field_exit_prompt.has_value() &&
                    wylie_route->field_exit_prompt->module ==
                        "wylie_gala_inn" &&
                    wylie_route->field_exit_prompt->function ==
                        "present_field_exit_prompt" &&
                    wylie_route->field_exit_prompt->location_id ==
                        kWylieGalaInnLocation &&
                    scripts.dialogue_text("wylie.gala_inn.entry") != nullptr &&
                    scripts.dialogue_text("wylie.gala_inn.room") != nullptr &&
                    scripts.dialogue_text("wylie.gala_inn.free_stay") != nullptr,
                "Wylie's Gala Inn lost its ROM table evidence, Lua prompt, or extracted source text")) {
        std::cerr << scripts.failure() << '\n';
        return 19;
    }

    scripts.set_field_mode_context(ScriptFieldModeContext{3U, 1U, 0});
    scripts.set_story_state({{"runner_feature_flag_bit_2", false}});
    auto wylie_task = scripts.start_task(
        "wylie_gala_inn", "present_field_exit_prompt");
    if (!expect(wylie_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    wylie_task.operation.has_value() &&
                    wylie_task.operation->menu.has_value() &&
                    wylie_task.operation->menu->id == "inn_service" &&
                    wylie_task.operation->menu->choices.size() == 2U &&
                    wylie_task.operation->menu->inline_text ==
                        *scripts.dialogue_text("wylie.gala_inn.entry"),
                "Wylie's Gala Inn did not open the extracted entry prompt")) {
        std::cerr << scripts.failure() << '\n';
        return 19;
    }
    const auto wylie_entry_menu = scripts.resolve_dialogue_menu(
        *wylie_task.operation->menu);
    if (!expect(wylie_entry_menu.has_value() &&
                    wylie_entry_menu->choices.size() == 2U &&
                    wylie_entry_menu->choices[0].label_key ==
                        "wylie.gala_inn.option.crash" &&
                    wylie_entry_menu->choices[1].label_key ==
                        "wylie.gala_inn.option.leave",
                "Wylie's Gala Inn entry choice labels do not resolve from ROM text")) {
        std::cerr << scripts.failure() << '\n';
        return 19;
    }
    wylie_task = scripts.complete_native_menu_choice("crash");
    if (!expect(wylie_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    wylie_task.operation.has_value() &&
                    wylie_task.operation->menu.has_value() &&
                    wylie_task.operation->menu->id == "room_payment" &&
                    wylie_task.operation->menu->inline_text ==
                        *scripts.dialogue_text("wylie.gala_inn.room"),
                "Wylie's Gala Inn did not select the 50-nuyen offer when FF018F bit 2 is clear")) {
        std::cerr << scripts.failure() << '\n';
        return 19;
    }
    const auto wylie_payment_menu = scripts.resolve_dialogue_menu(
        *wylie_task.operation->menu);
    if (!expect(wylie_payment_menu.has_value() &&
                    wylie_payment_menu->choices.size() == 2U &&
                    wylie_payment_menu->choices[0].label_key ==
                        "wylie.gala_inn.option.pay" &&
                    wylie_payment_menu->choices[1].label_key ==
                        "wylie.gala_inn.option.leave",
                "Wylie's Gala Inn payment choices do not resolve from ROM text")) {
        std::cerr << scripts.failure() << '\n';
        return 19;
    }
    wylie_task = scripts.complete_native_menu_choice("pay");
    if (!expect(wylie_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    wylie_task.operation.has_value() &&
                    wylie_task.operation->type ==
                        ScriptNativeOperation::Type::service_call &&
                    wylie_task.operation->service_id == "building.charge_50",
                "Wylie's Gala Inn did not request its source 50-nuyen charge")) {
        std::cerr << scripts.failure() << '\n';
        return 19;
    }
    wylie_task = scripts.complete_native_service_result("paid");
    const auto wylie_paid_text = scripts.dialogue_event_text_keys(
        "wylie_gala_inn_narrator", "penumbra.wylies_gala_inn", "room_paid");
    if (!expect(wylie_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    wylie_task.operation.has_value() &&
                    wylie_task.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    wylie_task.operation->dialogue.has_value() &&
                    wylie_task.operation->dialogue->event_id == "room_paid" &&
                    wylie_paid_text.has_value() &&
                    wylie_paid_text->title_key ==
                        "stoker.motel.room.paid.title" &&
                    scripts.dialogue_text(wylie_paid_text->title_key) != nullptr,
                "Wylie's successful charge did not select the ROM's shared paid-stay text")) {
        std::cerr << scripts.failure() << '\n';
        return 19;
    }
    wylie_task = scripts.complete_native_operation(true);
    const auto* wylie_paid_service =
        wylie_task.dialogue_outcome.has_value()
            ? std::get_if<OpenServiceOutcome>(&*wylie_task.dialogue_outcome)
            : nullptr;
    if (!expect(wylie_task.status == ScriptTaskStep::Status::completed &&
                    wylie_task.dialogue_outcome.has_value() &&
                    wylie_paid_service != nullptr &&
                    wylie_paid_service->service_id == "hotel.options" &&
                    wylie_paid_service->return_policy == "origin",
                "Wylie's paid stay did not transfer to the Hotel Options screen")) {
        std::cerr << scripts.failure() << '\n';
        return 19;
    }

    scripts.set_story_state({{"runner_feature_flag_bit_2", true}});
    wylie_task = scripts.start_task(
        "wylie_gala_inn", "present_field_exit_prompt");
    if (!expect(wylie_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    wylie_task.operation.has_value() &&
                    wylie_task.operation->menu.has_value(),
                "Wylie's free-stay path did not open its entry menu")) {
        std::cerr << scripts.failure() << '\n';
        return 19;
    }
    wylie_task = scripts.complete_native_menu_choice("crash");
    const auto wylie_free_stay_text = scripts.dialogue_event_text_keys(
        "wylie_gala_inn_narrator", "penumbra.wylies_gala_inn", "free_stay");
    if (!expect(wylie_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    wylie_task.operation.has_value() &&
                    wylie_task.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    wylie_task.operation->dialogue.has_value() &&
                    wylie_task.operation->dialogue->event_id == "free_stay" &&
                    wylie_free_stay_text.has_value() &&
                    wylie_free_stay_text->title_key ==
                        "wylie.gala_inn.free_stay" &&
                    scripts.dialogue_text(wylie_free_stay_text->title_key) !=
                        nullptr,
                "FF018F bit 2 did not select Wylie's free-stay text")) {
        std::cerr << scripts.failure() << '\n';
        return 19;
    }
    wylie_task = scripts.complete_native_operation(true);
    const auto* wylie_free_service =
        wylie_task.dialogue_outcome.has_value()
            ? std::get_if<OpenServiceOutcome>(&*wylie_task.dialogue_outcome)
            : nullptr;
    if (!expect(wylie_task.status == ScriptTaskStep::Status::completed &&
                    wylie_task.dialogue_outcome.has_value() &&
                    wylie_free_service != nullptr &&
                    wylie_free_service->service_id == "hotel.options" &&
                    wylie_free_service->return_policy == "origin",
                "Wylie's free stay did not transfer to the Hotel Options screen")) {
        std::cerr << scripts.failure() << '\n';
        return 19;
    }

    scripts.set_story_state({});
    wylie_task = scripts.start_task(
        "wylie_gala_inn", "present_field_exit_prompt");
    if (!expect(wylie_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    wylie_task.operation.has_value(),
                "Wylie's unknown FF018F test could not open its entry menu")) {
        std::cerr << scripts.failure() << '\n';
        return 19;
    }
    wylie_task = scripts.complete_native_menu_choice("crash");
    if (!expect(wylie_task.status == ScriptTaskStep::Status::completed &&
                    wylie_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*wylie_task.dialogue_outcome) ==
                        DialogueOutcomeType::source_boundary &&
                    std::get<SourceBoundaryOutcome>(
                        *wylie_task.dialogue_outcome).reason.find(
                        "story.runner_feature_flag_bit_2") !=
                        std::string::npos,
                "Wylie's Inn guessed an unresolved restored runner-status bit")) {
        std::cerr << scripts.failure() << '\n';
        return 19;
    }

    constexpr std::string_view kOwlfeatherLocation =
        "salish_owlfeather_ranger_lodge";
    scripts.set_location_context("building", kOwlfeatherLocation,
                                 "salish.owlfeather", "david_owlfeather");
    scripts.set_field_mode_context(ScriptFieldModeContext{6U, 0U, 0});
    FieldScriptRouteContext owlfeather_context{};
    owlfeather_context.scene_id = 6U;
    owlfeather_context.field_mode = 6U;
    owlfeather_context.event_code = FieldCollisionEventCode::event_0;
    owlfeather_context.event_table_available = true;
    owlfeather_context.event_table[0U] = 13U;
    owlfeather_context.alternate_result = 0;
    scripts.set_story_state({
        {"tarislar_asked_shale", true},
        {"owlfeather_asked", false},
        {"aragorn_found", false},
        {"aragorn_freed_told", false},
    });
    auto owlfeather_route =
        scripts.resolve_field_location_route(owlfeather_context);
    if (!expect(owlfeather_route.has_value() &&
                    owlfeather_route->kind ==
                        FieldScriptRouteKind::field_service &&
                    owlfeather_route->indexed_title_service.has_value() &&
                    owlfeather_route->indexed_title_service->module ==
                        "salish_owlfeather" &&
                    owlfeather_route->indexed_title_service->function ==
                        "present_first_contact" &&
                    owlfeather_route->indexed_title_service->speaker_id ==
                        "david_owlfeather" &&
                    scripts.dialogue_text(
                        "salish.owlfeather.option.brother") != nullptr,
                "Owlfeather's first source-gated building service was not loaded from entity Lua")) {
        std::cerr << scripts.failure() << '\n';
        std::cerr << "Owlfeather route debug: present="
                  << owlfeather_route.has_value();
        if (owlfeather_route.has_value()) {
            std::cerr << " kind="
                      << static_cast<int>(owlfeather_route->kind)
                      << " script="
                      << static_cast<int>(owlfeather_route->script)
                      << " service="
                      << owlfeather_route->indexed_title_service.has_value();
            if (owlfeather_route->indexed_title_service.has_value()) {
                std::cerr << " module="
                          << owlfeather_route->indexed_title_service->module
                          << " function="
                          << owlfeather_route->indexed_title_service->function
                          << " speaker="
                          << owlfeather_route->indexed_title_service->speaker_id;
            }
        }
        std::cerr << " label="
                  << (scripts.dialogue_text(
                          "salish.owlfeather.option.brother") != nullptr)
                  << '\n';
        return 17;
    }
    // [C] ROM 0x53D1C..0x53D36 clears FFFC30 bits 8/9/10/13 and sets bit 14.
    scripts.set_story_state({
        {"tarislar_asked_shale", false},
        {"owlfeather_asked", true},
        {"aragorn_found", false},
        {"aragorn_freed_told", false},
    });
    owlfeather_route = scripts.resolve_field_location_route(owlfeather_context);
    if (!expect(owlfeather_route.has_value() &&
                    owlfeather_route->indexed_title_service.has_value() &&
                    owlfeather_route->indexed_title_service->function ==
                        "present_search_followup",
                "Owlfeather's second ROM story gate did not select the search follow-up")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    scripts.set_story_state({
        {"tarislar_asked_shale", false},
        {"owlfeather_asked", false},
        {"aragorn_found", true},
        {"aragorn_freed_told", false},
    });
    owlfeather_route = scripts.resolve_field_location_route(owlfeather_context);
    if (!expect(owlfeather_route.has_value() &&
                    owlfeather_route->indexed_title_service.has_value() &&
                    owlfeather_route->indexed_title_service->function ==
                        "present_return_followup",
                "Owlfeather's third ROM story gate did not select the return follow-up")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    scripts.set_story_state({
        {"tarislar_asked_shale", false},
        {"owlfeather_asked", false},
        {"aragorn_found", false},
        {"aragorn_freed_told", false},
    });
    owlfeather_route = scripts.resolve_field_location_route(owlfeather_context);
    if (!expect(owlfeather_route.has_value() &&
                    owlfeather_route->kind ==
                        FieldScriptRouteKind::area_event &&
                    owlfeather_route->area_event_target ==
                        std::optional<std::uint8_t>{13U} &&
                    owlfeather_route->return_anchor ==
                        FieldLocationReturnAnchor::collision_probe_lead &&
                    owlfeather_route->return_facing ==
                        FieldLocationReturnFacing::face_away_from_entry,
                "Owlfeather's ungated visit did not preserve its event-table destination and ROM return placement")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    constexpr std::string_view kMitsuhamaLocation =
        "penumbra_site_03_mitsuhama";
    scripts.set_location_context(
        "building", kMitsuhamaLocation, "salish.owlfeather",
        "aragorn_mitsuhama_narrator");
    scripts.set_field_mode_context(ScriptFieldModeContext{3U, 3U, 0});
    FieldScriptRouteContext mitsuhama_context{};
    mitsuhama_context.scene_id = 3U;
    mitsuhama_context.field_mode = 3U;
    mitsuhama_context.event_code = FieldCollisionEventCode::event_3;
    mitsuhama_context.event_table_available = true;
    mitsuhama_context.event_table[3U] = 30U;
    mitsuhama_context.alternate_result = 0;
    const auto resolve_mitsuhama_route = [&scripts, &mitsuhama_context]() {
        return scripts.resolve_field_location_route(mitsuhama_context);
    };
    scripts.set_story_state({
        {"owlfeather_asked", true},
        {"aragorn_found", false},
        {"field_mode_flag_bit_12", true},
        {"notebook_tip_flag_bit_68", false},
        {"notebook_tip_flag_bit_69", false},
    });
    auto mitsuhama_route = resolve_mitsuhama_route();
    if (!expect(mitsuhama_route.has_value() &&
                    mitsuhama_route->kind ==
                        FieldScriptRouteKind::area_event &&
                    mitsuhama_route->area_event_target ==
                        std::optional<std::uint8_t>{30U} &&
                    mitsuhama_route->entry_dialogue_module ==
                        "salish_owlfeather" &&
                    mitsuhama_route->entry_dialogue_function ==
                        "present_mitsuhama_entry" &&
                    mitsuhama_route->entry_speaker_id ==
                        "aragorn_mitsuhama_narrator",
                "Mitsuhama's FFFC30 bit-12 gate did not attach the ROM entry page to Scene 30")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    scripts.set_story_state({
        {"owlfeather_asked", true},
        {"aragorn_found", false},
        {"field_mode_flag_bit_12", false},
        {"notebook_tip_flag_bit_68", true},
        {"notebook_tip_flag_bit_69", false},
    });
    mitsuhama_route = resolve_mitsuhama_route();
    if (!expect(mitsuhama_route.has_value() &&
                    !mitsuhama_route->entry_dialogue_module.empty(),
                "Mitsuhama's FFFC38 bit-4 alternative did not admit the entry page")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    scripts.set_story_state({
        {"owlfeather_asked", true},
        {"aragorn_found", false},
        {"field_mode_flag_bit_12", false},
        {"notebook_tip_flag_bit_68", false},
        {"notebook_tip_flag_bit_69", true},
    });
    mitsuhama_route = resolve_mitsuhama_route();
    if (!expect(mitsuhama_route.has_value() &&
                    !mitsuhama_route->entry_dialogue_module.empty(),
                "Mitsuhama's FFFC38 bit-5 alternative did not admit the entry page")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    const auto preserves_mitsuhama_fallback =
        [&resolve_mitsuhama_route](const char* reason) {
            const auto route = resolve_mitsuhama_route();
            return expect(route.has_value() &&
                              route->kind == FieldScriptRouteKind::area_event &&
                              route->area_event_target ==
                                  std::optional<std::uint8_t>{30U} &&
                              route->entry_dialogue_module.empty(),
                          reason);
        };
    scripts.set_story_state({
        {"owlfeather_asked", true},
        {"aragorn_found", false},
        {"field_mode_flag_bit_12", false},
        {"notebook_tip_flag_bit_68", false},
        {"notebook_tip_flag_bit_69", false},
    });
    if (!preserves_mitsuhama_fallback(
            "Mitsuhama opened the entry page with all three lead flags clear")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    scripts.set_story_state({
        {"owlfeather_asked", false},
        {"aragorn_found", false},
        {"field_mode_flag_bit_12", true},
        {"notebook_tip_flag_bit_68", false},
        {"notebook_tip_flag_bit_69", false},
    });
    if (!preserves_mitsuhama_fallback(
            "Mitsuhama ignored the required Owlfeather story bit 2")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    scripts.set_story_state({
        {"owlfeather_asked", true},
        {"aragorn_found", true},
        {"field_mode_flag_bit_12", true},
        {"notebook_tip_flag_bit_68", false},
        {"notebook_tip_flag_bit_69", false},
    });
    if (!preserves_mitsuhama_fallback(
            "Mitsuhama ignored the already-found Aragorn story bit")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    mitsuhama_context.alternate_result = 1;
    scripts.set_field_mode_context(ScriptFieldModeContext{3U, 3U, 1});
    if (!preserves_mitsuhama_fallback(
            "Mitsuhama ignored nonzero FFF0D5")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    mitsuhama_context.alternate_result = 0;
    scripts.set_field_mode_context(ScriptFieldModeContext{3U, 3U, 0});
    scripts.set_story_state({
        {"owlfeather_asked", true},
        {"aragorn_found", false},
        {"field_mode_flag_bit_12", false},
        {"notebook_tip_flag_bit_69", false},
    });
    mitsuhama_route = resolve_mitsuhama_route();
    if (!expect(mitsuhama_route.has_value() &&
                    mitsuhama_route->kind ==
                        FieldScriptRouteKind::source_boundary &&
                    mitsuhama_route->boundary_reason.find(
                        "condition_unknown") != std::string::npos,
                "Mitsuhama guessed when its FFFC38 bit-4 value was unresolved")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    scripts.set_location_context(
        "building", kMitsuhamaLocation, "salish.owlfeather",
        "aragorn_mitsuhama_narrator");
    scripts.set_field_mode_context(ScriptFieldModeContext{3U, 3U, 0});
    scripts.set_story_state({
        {"owlfeather_asked", true},
        {"aragorn_found", false},
        {"field_mode_flag_bit_12", true},
        {"notebook_tip_flag_bit_68", false},
        {"notebook_tip_flag_bit_69", false},
    });
    auto mitsuhama_task = scripts.start_task(
        "salish_owlfeather", "present_mitsuhama_entry");
    if (!expect(mitsuhama_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    mitsuhama_task.operation.has_value() &&
                    mitsuhama_task.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    mitsuhama_task.operation->dialogue.has_value() &&
                    mitsuhama_task.operation->dialogue->event_id ==
                        "mitsuhama_entry",
                "Mitsuhama's source entry graph did not show the 0xF5B00 page")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    mitsuhama_task = scripts.complete_native_operation(true);
    const auto mitsuhama_state = scripts.story_state();
    if (!expect(mitsuhama_task.status == ScriptTaskStep::Status::completed &&
                    mitsuhama_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*mitsuhama_task.dialogue_outcome) ==
                        DialogueOutcomeType::resume_source_route && !has_story_fact(mitsuhama_state, "story_trigger_active_3") &&
                    mitsuhama_state.at("world_effect_active") &&
                    !mitsuhama_state.at("aragorn_found") &&
                    scripts.dialogue_text(
                        "salish.owlfeather.page.mitsuhama_entry") != nullptr,
                "Mitsuhama's entry graph did not arm FFE180 and resume Scene 30")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    scripts.set_location_context("building", kOwlfeatherLocation,
                                 "salish.owlfeather", "david_owlfeather");
    scripts.set_field_mode_context(ScriptFieldModeContext{6U, 0U, 0});
    // [C] ROM 0x53BA0/0x53BA6/0x53BAA update FFFC30 bits 8/9;
    // 0x21ED0 sets FFFC30 bit 10, and 0x53C68 clears bit 9.
    scripts.set_story_state({
        {"tarislar_asked_shale", true},
        {"owlfeather_asked", false},
        {"aragorn_found", false},
        {"aragorn_freed_told", false},
        {"field_mode_flag_bit_8", true},
        {"field_mode_flag_bit_9", true},
    });
    auto owlfeather_task =
        scripts.start_task("salish_owlfeather", "present_first_contact");
    if (!expect(owlfeather_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    owlfeather_task.operation.has_value() &&
                    owlfeather_task.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    owlfeather_task.operation->menu.has_value() &&
                    owlfeather_task.operation->menu->id == "opening" && !has_story_fact(scripts.story_state(), "story_trigger_active_2"),
                "Owlfeather's title service did not open its ROM opening under trigger 2")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    auto owlfeather_opening_menu = scripts.resolve_dialogue_menu(
        *owlfeather_task.operation->menu);
    if (!expect(owlfeather_opening_menu.has_value() &&
                    owlfeather_opening_menu->choices.size() == 3U &&
                    owlfeather_opening_menu->choices[2].label_key ==
                        "salish.owlfeather.option.brother",
                "Owlfeather's three ROM opening choices did not resolve")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    owlfeather_task = scripts.complete_native_menu_choice("brother");
    if (!expect(owlfeather_task.operation.has_value() &&
                    owlfeather_task.operation->type ==
                        ScriptNativeOperation::Type::service_call &&
                    owlfeather_task.operation->service_id ==
                        "party.award_karma_1",
                "Owlfeather's command 0x17 omitted the D0=1 runner adjustment")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    owlfeather_task = scripts.complete_native_service_result("applied");
    if (!expect(owlfeather_task.operation.has_value() &&
                    owlfeather_task.operation->menu.has_value() &&
                    owlfeather_task.operation->menu->id == "brother_more" &&
                    scripts.story_state().at("owlfeather_asked") &&
                    !scripts.story_state().at("field_mode_flag_bit_8") &&
                    !scripts.story_state().at("field_mode_flag_bit_9"),
                "Owlfeather's brother option did not mark bit 2 and present the holopix response")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    owlfeather_task = scripts.complete_native_menu_choice("more");
    owlfeather_task = scripts.complete_native_menu_choice("learned");
    owlfeather_task = scripts.complete_native_menu_choice("more");
    owlfeather_task = scripts.complete_native_menu_choice("like_who");
    owlfeather_task = scripts.complete_native_menu_choice("task");
    owlfeather_task = scripts.complete_native_menu_choice("thanks");
    owlfeather_task = scripts.complete_native_operation(true);
    owlfeather_task = scripts.complete_native_operation(true);
    if (!expect(owlfeather_task.status == ScriptTaskStep::Status::completed &&
                    owlfeather_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*owlfeather_task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place &&
                    scripts.story_state().at("field_mode_flag_bit_10"),
                "Owlfeather's JSON dialogue graph did not finish its task branch, farewell pages, and effect bit 10")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    // The shared information loop visits each nested topic and returns via
    // the two source-backed goodbye pages without accepting the brother task.
    scripts.set_story_state({
        {"tarislar_asked_shale", true},
        {"owlfeather_asked", false},
        {"aragorn_found", false},
        {"aragorn_freed_told", false},
    });
    owlfeather_task = scripts.start_task(
        "salish_owlfeather", "present_first_contact");
    owlfeather_task = scripts.complete_native_menu_choice("lands");
    owlfeather_task = scripts.complete_native_menu_choice("rangers");
    owlfeather_task = scripts.complete_native_menu_choice("villages");
    owlfeather_task = scripts.complete_native_menu_choice("sinsearach");
    owlfeather_task = scripts.complete_native_menu_choice("council");
    owlfeather_task = scripts.complete_native_menu_choice("more");
    owlfeather_task = scripts.complete_native_menu_choice("thanks");
    owlfeather_task = scripts.complete_native_operation(true);
    owlfeather_task = scripts.complete_native_operation(true);
    if (!expect(owlfeather_task.status == ScriptTaskStep::Status::completed &&
                    owlfeather_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*owlfeather_task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place &&
                    !scripts.story_state().at("owlfeather_asked"),
                "Owlfeather's shared Lands/Rangers/villages/Council topic loop changed the task gate or missed its terminal")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    scripts.set_story_state({
        {"tarislar_asked_shale", false},
        {"owlfeather_asked", true},
        {"aragorn_found", false},
        {"aragorn_freed_told", false},
        {"field_mode_flag_bit_9", true},
    });
    owlfeather_task = scripts.start_task(
        "salish_owlfeather", "present_search_followup");
    if (!expect(owlfeather_task.operation.has_value() &&
                    owlfeather_task.operation->menu.has_value() &&
                    owlfeather_task.operation->menu->id == "search_followup" &&
                    scripts.dialogue_text(
                        "salish.owlfeather.page.search_followup") != nullptr &&
                    !scripts.story_state().at("field_mode_flag_bit_9"),
                "Owlfeather's search follow-up did not select its ROM prompt and clear effect bit 9")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    owlfeather_task = scripts.complete_native_menu_choice("later");
    owlfeather_task = scripts.complete_native_operation(true);
    owlfeather_task = scripts.complete_native_operation(true);
    if (!expect(owlfeather_task.status == ScriptTaskStep::Status::completed &&
                    owlfeather_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*owlfeather_task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place &&
                    !scripts.story_state().at("aragorn_found"),
                "Owlfeather's Later branch did not return in place with its repeat gate open")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    scripts.set_story_state({
        {"tarislar_asked_shale", false},
        {"owlfeather_asked", false},
        {"aragorn_found", true},
        {"aragorn_freed_told", false},
        {"field_mode_flag_bit_8", true},
        {"field_mode_flag_bit_9", true},
        {"field_mode_flag_bit_10", true},
        {"field_mode_flag_bit_13", true},
        {"field_mode_flag_bit_14", false},
    });
    owlfeather_task = scripts.start_task(
        "salish_owlfeather", "present_return_followup");
    if (!expect(owlfeather_task.operation.has_value() &&
                    owlfeather_task.operation->type ==
                        ScriptNativeOperation::Type::service_call &&
                    owlfeather_task.operation->service_id ==
                        "party.award_karma_2",
                "Owlfeather's return follow-up did not request the D0=2 runner adjustment")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    owlfeather_task = scripts.complete_native_service_result("applied");
    if (!expect(owlfeather_task.operation.has_value() &&
                    owlfeather_task.operation->menu.has_value() &&
                    owlfeather_task.operation->menu->id == "return_followup" &&
                    !scripts.story_state().at("field_mode_flag_bit_8") &&
                    !scripts.story_state().at("field_mode_flag_bit_9") &&
                    !scripts.story_state().at("field_mode_flag_bit_10") &&
                    !scripts.story_state().at("field_mode_flag_bit_13") &&
                    scripts.story_state().at("field_mode_flag_bit_14"),
                "Owlfeather's return follow-up did not apply its ordered effect flag updates")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    owlfeather_task = scripts.complete_native_menu_choice("freed");
    owlfeather_task = scripts.complete_native_menu_choice("more");
    owlfeather_task = scripts.complete_native_menu_choice("more");
    owlfeather_task = scripts.complete_native_menu_choice("more");
    owlfeather_task = scripts.complete_native_menu_choice("more");
    owlfeather_task = scripts.complete_native_menu_choice("thanks");
    owlfeather_task = scripts.complete_native_operation(true);
    owlfeather_task = scripts.complete_native_operation(true);
    if (!expect(owlfeather_task.status == ScriptTaskStep::Status::completed &&
                    owlfeather_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*owlfeather_task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place &&
                    scripts.story_state().at("aragorn_freed_told") && !has_story_fact(scripts.story_state(), "story_trigger_active_4"),
                "Owlfeather's Aragorn return path missed command 0x19, its handler tail, or the typed same-map outcome")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    constexpr std::string_view kRedBuffaloLocation =
        "salish_red_buffalo_lodge";
    scripts.set_location_context("building", kRedBuffaloLocation,
                                 "salish.red_buffalo", "red_buffalo_woman");
    scripts.set_field_mode_context(ScriptFieldModeContext{6U, 1U, 0});
    FieldScriptRouteContext red_buffalo_context{};
    red_buffalo_context.scene_id = 6U;
    red_buffalo_context.field_mode = 6U;
    red_buffalo_context.event_code = FieldCollisionEventCode::event_1;
    red_buffalo_context.event_table_available = true;
    red_buffalo_context.event_table[1U] = 13U;
    red_buffalo_context.alternate_result = 0;
    scripts.set_story_state({
        {"ritual_of_binding", true},
        {"red_buffalo_woman", false},
        {"group_item.gift_red_buffalo_woman", true},
        {"group_item.gift_lady_gillian", false},
        {"field_mode_flag_bit_29", true},
        {"field_mode_flag_bit_30", false},
        {"field_mode_effect_flag_bit_29", true},
        {"field_mode_effect_flag_bit_30", false},
    });
    const auto red_buffalo_route =
        scripts.resolve_field_location_route(red_buffalo_context);
    if (!expect(red_buffalo_route.has_value() &&
                    red_buffalo_route->kind ==
                        FieldScriptRouteKind::field_service &&
                    red_buffalo_route->indexed_title_service.has_value() &&
                    red_buffalo_route->indexed_title_service->module ==
                        "salish_red_buffalo" &&
                    red_buffalo_route->indexed_title_service->function ==
                        "present_indexed_title_service" &&
                    scripts.dialogue_text(
                        "salish.red_buffalo.option.no_business") != nullptr,
                "Red Buffalo's scene-6/event-1 handler did not suppress its event-table transition")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    auto red_buffalo_task = scripts.start_task(
        "salish_red_buffalo", "present_indexed_title_service");
    red_buffalo_task = scripts.complete_native_menu_choice("more");
    red_buffalo_task = scripts.complete_native_menu_choice("more");
    if (!expect(red_buffalo_task.status == ScriptTaskStep::Status::completed &&
                    red_buffalo_task.result_id ==
                        std::optional<std::string>{"field_return"} &&
                    scripts.story_state().at("red_buffalo_woman") && !has_story_fact(scripts.story_state(), "story_trigger_active_18") &&
                    scripts.story_state().at("group_item.gift_lady_gillian") &&
                    !scripts.story_state().at("group_item.gift_red_buffalo_woman") &&
                    !scripts.story_state().at("field_mode_flag_bit_29") &&
                    scripts.story_state().at("field_mode_flag_bit_30") &&
                    scripts.story_state().at("field_mode_effect_flag_bit_29") &&
                    !scripts.story_state().at("field_mode_effect_flag_bit_30"),
                "Red Buffalo must exchange FFFC22 items and write FFFC30 without changing FFFC34")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    scripts.set_story_state({
        {"frosty_met", true},
        {"ito_fight_won", false},
        {"garden_apts_entered", false},
    });
    constexpr std::string_view kTarislarLocation =
        "puyallup_site_02_tarislar_garden_apartments";
    scripts.set_location_context(
        "building", kTarislarLocation, "tarislar.garden.apartments.entry",
        "tarislar_apartments_narrator");
    FieldScriptRouteContext tarislar_context{};
    tarislar_context.scene_id = 1U;
    tarislar_context.field_mode = 1U;
    tarislar_context.event_code = FieldCollisionEventCode::event_7;
    tarislar_context.event_table_available = true;
    tarislar_context.event_table[7U] = 13U;
    tarislar_context.alternate_result = 0;
    const auto tarislar_first_entry =
        scripts.resolve_field_location_route(tarislar_context);
    if (!expect(tarislar_first_entry.has_value() &&
                    tarislar_first_entry->kind ==
                        FieldScriptRouteKind::area_event &&
                    tarislar_first_entry->area_event_target ==
                        std::optional<std::uint8_t>{54U} &&
                    tarislar_first_entry->area_event_destination_mode ==
                        WorldActivityMode::scripted_activity &&
                    tarislar_first_entry->entry_dialogue_module ==
                        "tarislar_apartments" &&
                    tarislar_first_entry->entry_dialogue_function ==
                        "present_first_entry" &&
                    tarislar_first_entry->entry_continue_result_id ==
                        "enter_scene_54",
                "Lua did not select Tarislar' source-gated first-entry route")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    const auto check_tarislar_alternate_task =
        [&scripts, &tarislar_context](const std::int8_t result,
                                      const std::string_view expected_event,
                                      const std::string_view expected_text_key,
                                      const std::string_view expected_text) {
            tarislar_context.alternate_result = result;
            scripts.set_field_mode_context(
                ScriptFieldModeContext{1U, 7U, result});
            const auto route =
                scripts.resolve_field_location_route(tarislar_context);
            if (!route.has_value() ||
                route->area_event_target !=
                    std::optional<std::uint8_t>{13U} ||
                route->entry_dialogue_module != "tarislar_apartments" ||
                route->entry_dialogue_function != "present_package_run_outcome" ||
                route->entry_continue_result_id != "enter_scene_13") {
                return false;
            }
            auto task = scripts.start_task(
                "tarislar_apartments", "present_package_run_outcome");
            if (task.status !=
                    ScriptTaskStep::Status::awaiting_native_operation ||
                !task.operation.has_value() ||
                task.operation->type != ScriptNativeOperation::Type::ui_say ||
                !task.operation->dialogue.has_value() ||
                task.operation->dialogue->speaker_id !=
                    "tarislar_apartments_narrator" ||
                task.operation->dialogue->event_id != expected_event ||
                !task.operation->dialogue->inline_text.empty() ||
                !task.operation->dialogue->continuation_key.empty()) {
                return false;
            }
            const auto* text = scripts.dialogue_text(expected_text_key);
            if (text == nullptr || *text != expected_text) return false;
            task = scripts.complete_native_operation(true);
            return task.status == ScriptTaskStep::Status::completed &&
                   task.result_id == std::optional<std::string>{"left"};
        };
    constexpr std::string_view kTarislarPositiveAlternateText =
        "<The metallic clacking of weapons being readied stops you in your "
        "tracks!||A lone elf approaches and you hand him the package.||"
        "He tosses you a grin and a credstick, and walks you to the door.>";
    constexpr std::string_view kTarislarNegativeAlternateText =
        "<Heavily armed and armored elves train their weapons on you.||"
        "After confirming you as the pick-up man, you are given a package "
        "and pushed back out into the street.>";
    if (!expect(check_tarislar_alternate_task(
                    1, "signed_package_delivery",
                    "tarislar.garden.apartments.page.package_delivery",
                    kTarislarPositiveAlternateText),
                "Tarislar positive FFF0D5 did not select its one-page package handoff")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    if (!expect(check_tarislar_alternate_task(
                    -1, "signed_package_pickup",
                    "tarislar.garden.apartments.page.package_pickup",
                    kTarislarNegativeAlternateText),
                "Tarislar negative FFF0D5 did not select its one-page package pickup")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    tarislar_context.alternate_result = 0;
    scripts.set_field_mode_context(ScriptFieldModeContext{1U, 7U, 0});
    scripts.set_story_state({
        {"ito_fight_won", true},
        {"garden_apts_entered", true},
        {"renraku_map_shown", false},
        {"both_maps_shown", false},
        {"post_ito_briefed", true},
        {"frosty_met", true},
        {"group_item.map_overlay", false},
    });
    const auto tarislar_repeat_route =
        scripts.resolve_field_location_route(tarislar_context);
    if (!expect(tarislar_repeat_route.has_value() &&
                    tarislar_repeat_route->area_event_target ==
                        std::optional<std::uint8_t>{13U} &&
                    tarislar_repeat_route->entry_dialogue_module ==
                        "tarislar_apartments" &&
                    tarislar_repeat_route->entry_dialogue_function ==
                        "present_repeat_service" &&
                    tarislar_repeat_route->entry_continue_result_id ==
                        "enter_scene_13" &&
                    scripts.dialogue_text(
                        "tarislar.garden.apartments.option.questions") !=
                        nullptr,
                "Tarislar repeat visit did not select its source-gated same-map service and ROM option label")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_context.alternate_result = 1;
    scripts.set_field_mode_context(ScriptFieldModeContext{1U, 7U, 1});
    const auto tarislar_repeat_alternate =
        scripts.resolve_field_location_route(tarislar_context);
    if (!expect(tarislar_repeat_alternate.has_value() &&
                    tarislar_repeat_alternate->area_event_target ==
                        std::optional<std::uint8_t>{13U} &&
                    tarislar_repeat_alternate->entry_dialogue_module ==
                        "tarislar_apartments" &&
                    tarislar_repeat_alternate->entry_dialogue_function ==
                        "present_package_run_outcome",
                "Tarislar repeat route did not yield to signed FFF0D5 service")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_context.alternate_result = 0;
    scripts.set_field_mode_context(ScriptFieldModeContext{1U, 7U, 0});
    scripts.set_story_state({
        {"garden_apts_entered", true},
        {"frosty_met", false},
    });
    const auto tarislar_repeat_before_frosty =
        scripts.resolve_field_location_route(tarislar_context);
    if (!expect(tarislar_repeat_before_frosty.has_value() &&
                    tarislar_repeat_before_frosty->area_event_target ==
                        std::optional<std::uint8_t>{13U} &&
                    tarislar_repeat_before_frosty->entry_dialogue_function ==
                        "present_guarded_entry",
                "Tarislar repeat override bypassed the Frosty bit-30 gate")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    scripts.set_story_state({
        {"ito_fight_won", false},
        {"garden_apts_entered", true},
        {"renraku_map_shown", false},
        {"both_maps_shown", false},
        {"post_ito_briefed", true},
        {"frosty_met", true},
        {"group_item.map_overlay", false},
    });
    auto tarislar_repeat = scripts.start_task(
        "tarislar_apartments", "present_repeat_service");
    if (!expect(tarislar_repeat.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_repeat.operation.has_value() &&
                    tarislar_repeat.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    tarislar_repeat.operation->menu.has_value() &&
                    tarislar_repeat.operation->menu->id == "repeat_service" &&
                    tarislar_repeat.operation->menu->inline_text ==
                        "Hello again, Joshua.||You have bought my time with your pain.||Spend it as you wish." &&
                    tarislar_repeat.operation->menu->choices.size() == 1U &&
                    tarislar_repeat.operation->menu->choices.front().id ==
                        "questions",
                "Tarislar repeat service did not use the ROM greeting and question-only gate")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_repeat = scripts.complete_native_menu_choice("questions");
    const auto* tarislar_repeat_questions_text = scripts.dialogue_text(
        "salish.red_buffalo.page.branch_9");
    if (!expect(tarislar_repeat.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_repeat.operation.has_value() &&
                    tarislar_repeat.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    tarislar_repeat.operation->dialogue.has_value() &&
                    tarislar_repeat.operation->dialogue->event_id ==
                        "repeat_questions" &&
                    tarislar_repeat.operation->dialogue->inline_text.empty() &&
                    tarislar_repeat_questions_text != nullptr &&
                    *tarislar_repeat_questions_text ==
                        "I have no new information at this time.||"
                        "My resources are spread too thin, but that shouldn't concern you.||"
                        "For now, you are on your own.",
                "Tarislar repeat questions branch lost ROM node 0xFC222")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_repeat = scripts.complete_native_operation(true);
    if (!expect(tarislar_repeat.status == ScriptTaskStep::Status::completed &&
                    tarislar_repeat.result_id ==
                        std::optional<std::string>{"left"},
                "Tarislar repeat service requested a field-scene transition")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    scripts.set_story_state({
        {"ito_fight_won", true},
        {"garden_apts_entered", true},
        {"renraku_map_shown", false},
        {"both_maps_shown", false},
        {"post_ito_briefed", true},
        {"frosty_met", true},
        {"group_item.landmark_map", false},
        {"group_item.map_overlay", false},
    });
    auto tarislar_briefed_without_maps = scripts.start_task(
        "tarislar_apartments", "present_repeat_service");
    if (!expect(tarislar_briefed_without_maps.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_briefed_without_maps.operation.has_value() &&
                    tarislar_briefed_without_maps.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    tarislar_briefed_without_maps.operation->menu.has_value() &&
                    tarislar_briefed_without_maps.operation->menu->choices.size() ==
                        1U &&
                    tarislar_briefed_without_maps.operation->menu->choices.front().id ==
                        "questions",
                "Tarislar completed briefing without an available map did not select questions")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    scripts.cancel_task();

    const auto is_harlequin_more_prompt =
        [&scripts](const ScriptTaskStep& task, const std::string_view menu_id,
                  const std::string_view text_key,
                  const std::string_view speaker_id,
                  const std::string_view text_profile) {
            const auto* expected_text = scripts.dialogue_text(text_key);
            return expected_text != nullptr &&
                   task.status ==
                       ScriptTaskStep::Status::awaiting_native_operation &&
                   task.operation.has_value() &&
                   task.operation->type ==
                       ScriptNativeOperation::Type::ui_menu &&
                   task.operation->menu.has_value() &&
                   task.operation->menu->id == menu_id &&
                   task.operation->menu->inline_prompt &&
                   task.operation->menu->inline_text == *expected_text &&
                   task.operation->menu->speaker_id == speaker_id &&
                   task.operation->menu->text_profile == text_profile &&
                   task.operation->menu->choices.size() == 1U &&
                   task.operation->menu->choices.front().id == "more";
        };
    const auto is_harlequin_prompt =
        [&scripts](const ScriptTaskStep& task, const std::string_view menu_id,
                  const std::string_view text_key,
                  const std::string_view choice_id,
                  const std::string_view speaker_id,
                  const std::string_view text_profile) {
            const auto* expected_text = scripts.dialogue_text(text_key);
            return expected_text != nullptr &&
                   task.status ==
                       ScriptTaskStep::Status::awaiting_native_operation &&
                   task.operation.has_value() &&
                   task.operation->type ==
                       ScriptNativeOperation::Type::ui_menu &&
                   task.operation->menu.has_value() &&
                   task.operation->menu->id == menu_id &&
                   task.operation->menu->inline_prompt &&
                   task.operation->menu->inline_text == *expected_text &&
                   task.operation->menu->speaker_id == speaker_id &&
                   task.operation->menu->text_profile == text_profile &&
                   task.operation->menu->choices.size() == 1U &&
                   task.operation->menu->choices.front().id == choice_id;
        };
    const auto is_harlequin_page =
        [&scripts](const ScriptTaskStep& task, const std::string_view event_id,
                  const std::string_view text_key,
                  const std::string_view speaker_id,
                  const std::string_view text_profile,
                  const std::string_view continuation_key) {
            const auto* expected_text = scripts.dialogue_text(text_key);
            const auto event_keys = scripts.dialogue_event_text_keys(
                speaker_id, text_profile, event_id);
            return expected_text != nullptr &&
                   event_keys.has_value() &&
                   event_keys->title_key == text_key &&
                   event_keys->continuation_key == continuation_key &&
                   task.status ==
                       ScriptTaskStep::Status::awaiting_native_operation &&
                   task.operation.has_value() &&
                   task.operation->type ==
                       ScriptNativeOperation::Type::ui_say &&
                   task.operation->dialogue.has_value() &&
                   task.operation->dialogue->event_id == event_id &&
                   task.operation->dialogue->speaker_id == speaker_id &&
                   task.operation->dialogue->text_profile == text_profile &&
                   task.operation->dialogue->inline_text.empty() &&
                   *expected_text != "";
        };

    scripts.set_location_context("building", kRedBuffaloLocation,
                                 "salish.red_buffalo", "red_buffalo_woman");
    scripts.set_story_state({
        {"group_item.landmark_map", false},
        {"group_item.map_overlay", false},
    });
    auto harlequin_without_map = scripts.start_task(
        "harlequin_dialogue", "present_map_information");
    if (!expect(is_harlequin_page(
                    harlequin_without_map, "no_renraku_map",
                    "salish.red_buffalo.page.branch_10",
                    "red_buffalo_woman", "salish.red_buffalo", "") &&
                    scripts.story_state().at("field_mode_effect_flag_bit_8"),
                "Shared Harlequin graph lost the no-map effect, extracted page, or Red Buffalo presentation context")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    harlequin_without_map = scripts.complete_native_operation(true);
    if (!expect(harlequin_without_map.status ==
                        ScriptTaskStep::Status::completed &&
                    harlequin_without_map.result_id ==
                        std::optional<std::string>{"left"},
                "Shared Harlequin no-map branch did not return in place")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    struct HarlequinMainPrompt final {
        std::string_view menu_id;
        std::string_view text_key;
        std::string_view choice_id;
    };
    constexpr std::array<HarlequinMainPrompt, 7U> harlequin_main_prompts{{
        {"meeting", "salish.red_buffalo.page.topics", "more"},
        {"michael_topic", "salish.red_buffalo.page.michael",
         "ask_about_michael"},
        {"thon_topic", "salish.red_buffalo.page.thon", "who_is_thon"},
        {"thon_explanation", "salish.red_buffalo.page.thon_more", "more"},
        {"thon_curse", "salish.red_buffalo.page.renraku", "more"},
        {"renraku_topic", "salish.red_buffalo.page.renraku_more",
         "why_renraku"},
        {"renraku_explanation", "salish.red_buffalo.page.gillian", "more"},
    }};
    scripts.set_story_state({{"ito_fight_won", false}});
    auto harlequin_no_ito = scripts.start_task(
        "harlequin_dialogue", "present_main_conversation");
    for (const auto& prompt : harlequin_main_prompts) {
        if (!expect(is_harlequin_prompt(
                        harlequin_no_ito, prompt.menu_id, prompt.text_key,
                        prompt.choice_id, "red_buffalo_woman",
                        "salish.red_buffalo"),
                    "Shared Harlequin main graph lost a ROM topic prompt or Red Buffalo presentation context")) {
            std::cerr << scripts.failure() << '\n';
            return 17;
        }
        harlequin_no_ito =
            scripts.complete_native_menu_choice(prompt.choice_id);
    }
    if (!expect(is_harlequin_page(
                    harlequin_no_ito, "renraku_update",
                    "salish.red_buffalo.page.gillian_followup",
                    "red_buffalo_woman", "salish.red_buffalo", "") &&
                    scripts.story_state().at(
                        "field_mode_effect_flag_bit_7"),
                "Shared Harlequin no-Ito graph lost the final update or effect bit 7")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    harlequin_no_ito = scripts.complete_native_operation(true);
    if (!expect(harlequin_no_ito.status ==
                        ScriptTaskStep::Status::completed &&
                    harlequin_no_ito.result_id ==
                        std::optional<std::string>{"left"},
                "Shared Harlequin no-Ito route did not return in place")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    scripts.set_story_state({
        {"ito_fight_won", true},
        {"group_item.landmark_map", false},
        {"group_item.map_overlay", false},
    });
    auto harlequin_ito = scripts.start_task(
        "harlequin_dialogue", "present_main_conversation");
    for (const auto& prompt : harlequin_main_prompts) {
        if (!expect(is_harlequin_prompt(
                        harlequin_ito, prompt.menu_id, prompt.text_key,
                        prompt.choice_id, "red_buffalo_woman",
                        "salish.red_buffalo"),
                    "Shared Harlequin Ito graph lost a ROM topic prompt")) {
            std::cerr << scripts.failure() << '\n';
            return 17;
        }
        harlequin_ito = scripts.complete_native_menu_choice(prompt.choice_id);
    }
    if (!expect(is_harlequin_prompt(
                    harlequin_ito, "ito_update",
                    "salish.red_buffalo.page.gillian_followup", "ito_killed",
                    "red_buffalo_woman", "salish.red_buffalo") &&
                    scripts.story_state().at("post_ito_briefed") && !has_story_fact(scripts.story_state(), "story_trigger_active_28"),
                "Shared Harlequin Ito branch did not apply command 0x40 before its choice")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    harlequin_ito = scripts.complete_native_menu_choice("ito_killed");
    if (!expect(is_harlequin_more_prompt(
                    harlequin_ito, "ito_response",
                    "salish.red_buffalo.page.ito",
                    "red_buffalo_woman", "salish.red_buffalo"),
                "Shared Harlequin Ito branch lost the extracted Ito response")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    harlequin_ito = scripts.complete_native_menu_choice("more");
    if (!expect(is_harlequin_page(
                    harlequin_ito, "no_renraku_map",
                    "salish.red_buffalo.page.branch_10",
                    "red_buffalo_woman", "salish.red_buffalo", "") &&
                    scripts.story_state().at("field_mode_effect_flag_bit_8"),
                "Shared Harlequin Ito continuation did not enter the map graph")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    harlequin_ito = scripts.complete_native_operation(true);
    if (!expect(harlequin_ito.status == ScriptTaskStep::Status::completed &&
                    harlequin_ito.result_id ==
                        std::optional<std::string>{"left"},
                "Shared Harlequin Ito and map-information graphs did not return in place")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    scripts.set_location_context("building", kTarislarLocation,
                                 "tarislar.garden.apartments.entry",
                                 "tarislar_apartments_narrator");
    scripts.set_field_mode_context(ScriptFieldModeContext{1U, 7U, 0});
    scripts.set_story_state({
        {"ito_fight_won", true},
        {"garden_apts_entered", true},
        {"renraku_map_shown", false},
        {"both_maps_shown", false},
        {"post_ito_briefed", true},
        {"frosty_met", true},
        {"group_item.landmark_map", false},
        {"group_item.map_overlay", true},
    });
    auto tarislar_one_map_flow = scripts.start_task(
        "tarislar_apartments", "present_repeat_service");
    if (!expect(tarislar_one_map_flow.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_one_map_flow.operation.has_value() &&
                    tarislar_one_map_flow.operation->menu.has_value() &&
                    tarislar_one_map_flow.operation->menu->id ==
                        "repeat_service" &&
                    tarislar_one_map_flow.operation->menu->choices.size() ==
                        1U &&
                    tarislar_one_map_flow.operation->menu->choices.front().id ==
                        "information",
                "Tarislar did not expose the first map-information choice")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_one_map_flow =
        scripts.complete_native_menu_choice("information");
    if (!expect(is_harlequin_more_prompt(
                    tarislar_one_map_flow, "renraku_map",
                    "salish.red_buffalo.page.ito_detail",
                    "tarislar_apartments_narrator",
                    "tarislar.garden.apartments.entry") &&
                    scripts.story_state().at("renraku_map_shown") && !has_story_fact(scripts.story_state(), "story_trigger_active_26"),
                "Shared one-map graph lost ROM text 0xFC921 or command 0x46's bit-26 effect")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_one_map_flow =
        scripts.complete_native_menu_choice("more");
    if (!expect(is_harlequin_more_prompt(
                    tarislar_one_map_flow, "renraku_map_meaning",
                    "salish.red_buffalo.page.branch_0",
                    "tarislar_apartments_narrator",
                    "tarislar.garden.apartments.entry"),
                "Shared one-map graph lost ROM text 0xFC95A")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_one_map_flow =
        scripts.complete_native_menu_choice("more");
    if (!expect(is_harlequin_more_prompt(
                    tarislar_one_map_flow, "vigore_lead",
                    "salish.red_buffalo.page.branch_1",
                    "tarislar_apartments_narrator",
                    "tarislar.garden.apartments.entry") &&
                    scripts.story_state().at("field_mode_effect_flag_bit_12") &&
                    !scripts.story_state().at("both_maps_shown"),
                "Shared one-map graph lost command 0x47's FFFC34 bit-12 / bit-26 branch")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_one_map_flow =
        scripts.complete_native_menu_choice("more");
    if (!expect(is_harlequin_more_prompt(
                    tarislar_one_map_flow, "vigore_report",
                    "salish.red_buffalo.page.branch_2",
                    "tarislar_apartments_narrator",
                    "tarislar.garden.apartments.entry"),
                "Shared one-map graph lost ROM text 0xFCEAE")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_one_map_flow =
        scripts.complete_native_menu_choice("more");
    if (!expect(is_harlequin_more_prompt(
                    tarislar_one_map_flow, "vigore_explanation",
                    "salish.red_buffalo.page.branch_3",
                    "tarislar_apartments_narrator",
                    "tarislar.garden.apartments.entry"),
                "Shared one-map graph lost ROM text 0xFCF20")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_one_map_flow =
        scripts.complete_native_menu_choice("more");
    if (!expect(is_harlequin_page(
                    tarislar_one_map_flow, "renraku_closing",
                    "salish.red_buffalo.page.branch_4",
                    "tarislar_apartments_narrator",
                    "tarislar.garden.apartments.entry", "") &&
                    !scripts.story_state().at("both_maps_shown"),
                "Shared one-map graph lost its final ROM page or set the paired-map flag")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_one_map_flow = scripts.complete_native_operation(true);
    if (!expect(tarislar_one_map_flow.status ==
                        ScriptTaskStep::Status::completed &&
                    tarislar_one_map_flow.result_id ==
                        std::optional<std::string>{"left"},
                "Tarislar one-map information graph did not return in place")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    scripts.set_story_state({
        {"ito_fight_won", true},
        {"garden_apts_entered", true},
        {"renraku_map_shown", true},
        {"both_maps_shown", false},
        {"post_ito_briefed", true},
        {"frosty_met", true},
        {"group_item.landmark_map", true},
        {"group_item.map_overlay", true},
    });
    auto tarislar_paired_map_flow = scripts.start_task(
        "tarislar_apartments", "present_repeat_service");
    if (!expect(tarislar_paired_map_flow.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_paired_map_flow.operation.has_value() &&
                    tarislar_paired_map_flow.operation->menu.has_value() &&
                    tarislar_paired_map_flow.operation->menu->choices.size() ==
                        1U &&
                    tarislar_paired_map_flow.operation->menu->choices.front().id ==
                        "information",
                "Tarislar did not expose the paired-map information choice")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_paired_map_flow =
        scripts.complete_native_menu_choice("information");
    if (!expect(is_harlequin_more_prompt(
                    tarislar_paired_map_flow, "renraku_map",
                    "salish.red_buffalo.page.branch_5",
                    "tarislar_apartments_narrator",
                    "tarislar.garden.apartments.entry") &&
                    scripts.story_state().at("both_maps_shown"),
                "Shared paired-map graph lost ROM text 0xFC9F3 or command 0x46's bit-27 effect")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    constexpr std::array<std::string_view, 3U> paired_map_menu_ids{{
        "both_maps_meaning", "tomb_artifacts", "harlequin_resolves",
    }};
    constexpr std::array<std::string_view, 3U> paired_map_text_keys{{
        "salish.red_buffalo.page.branch_6",
        "salish.red_buffalo.page.branch_7",
        "salish.red_buffalo.page.branch_8",
    }};
    for (std::size_t page = 0U; page < paired_map_menu_ids.size(); ++page) {
        tarislar_paired_map_flow =
            scripts.complete_native_menu_choice("more");
        if (!expect(is_harlequin_more_prompt(
                        tarislar_paired_map_flow,
                        paired_map_menu_ids[page], paired_map_text_keys[page],
                        "tarislar_apartments_narrator",
                        "tarislar.garden.apartments.entry"),
                    "Shared paired-map graph lost a ROM text/More step")) {
            std::cerr << scripts.failure() << '\n';
            return 17;
        }
    }
    tarislar_paired_map_flow =
        scripts.complete_native_menu_choice("more");
    if (!expect(is_harlequin_page(
                    tarislar_paired_map_flow, "tomb_departure_prompt",
                    "salish.red_buffalo.page.branch_11",
                    "tarislar_apartments_narrator",
                    "tarislar.garden.apartments.entry", "shared.more"),
                "Shared paired-map graph lost the continued tomb departure page")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    if (!expect(scripts.story_state().at("field_mode_effect_flag_bit_14") &&
                    scripts.story_state().at("both_maps_shown") && !has_story_fact(scripts.story_state(), "story_trigger_active_27"),
                "Shared paired-map graph lost command 0x47 effects before its departure page")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_paired_map_flow = scripts.complete_native_operation(true);
    if (!expect(is_harlequin_page(
                    tarislar_paired_map_flow, "tomb_departure_response",
                    "salish.red_buffalo.page.branch_12",
                    "tarislar_apartments_narrator",
                    "tarislar.garden.apartments.entry", ""),
                "Shared paired-map graph lost its final no-continuation page")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_paired_map_flow = scripts.complete_native_operation(true);
    if (!expect(tarislar_paired_map_flow.status ==
                        ScriptTaskStep::Status::completed &&
                    tarislar_paired_map_flow.result_id ==
                        std::optional<std::string>{"left"},
                "Tarislar paired-map information graph did not return in place")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    scripts.set_story_state({
        {"ito_fight_won", true},
        {"garden_apts_entered", true},
        {"renraku_map_shown", false},
        {"both_maps_shown", false},
        {"post_ito_briefed", true},
        {"frosty_met", true},
        {"group_item.landmark_map", false},
        {"group_item.map_overlay", true},
    });
    auto tarislar_first_map_available = scripts.start_task(
        "tarislar_apartments", "present_repeat_service");
    if (!expect(tarislar_first_map_available.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_first_map_available.operation.has_value() &&
                    tarislar_first_map_available.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    tarislar_first_map_available.operation->menu.has_value() &&
                    tarislar_first_map_available.operation->menu->choices.size() ==
                        1U &&
                    tarislar_first_map_available.operation->menu->choices.front().id ==
                        "information",
                "Tarislar repeat graph did not expose the first map item gate")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    scripts.cancel_task();

    scripts.set_story_state({
        {"ito_fight_won", true},
        {"garden_apts_entered", true},
        {"renraku_map_shown", true},
        {"both_maps_shown", false},
        {"post_ito_briefed", true},
        {"frosty_met", true},
        {"group_item.landmark_map", true},
        {"group_item.map_overlay", true},
    });
    auto tarislar_pair_map_available = scripts.start_task(
        "tarislar_apartments", "present_repeat_service");
    if (!expect(tarislar_pair_map_available.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_pair_map_available.operation.has_value() &&
                    tarislar_pair_map_available.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    tarislar_pair_map_available.operation->menu.has_value() &&
                    tarislar_pair_map_available.operation->menu->choices.size() ==
                        1U &&
                    tarislar_pair_map_available.operation->menu->choices.front().id ==
                        "information",
                "Tarislar repeat graph did not expose the paired-map item gate")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    scripts.cancel_task();

    scripts.set_story_state({
        {"ito_fight_won", true},
        {"garden_apts_entered", true},
        {"renraku_map_shown", false},
        {"both_maps_shown", false},
        {"post_ito_briefed", false},
        {"frosty_met", true},
        {"group_item.landmark_map", false},
        {"group_item.map_overlay", false},
    });
    auto tarislar_post_ito = scripts.start_task(
        "tarislar_apartments", "present_repeat_service");
    if (!expect(tarislar_post_ito.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_post_ito.operation.has_value() &&
                    tarislar_post_ito.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    tarislar_post_ito.operation->menu.has_value() &&
                    tarislar_post_ito.operation->menu->choices.size() == 2U &&
                    tarislar_post_ito.operation->menu->choices[0].id ==
                        "ito_killed" &&
                    tarislar_post_ito.operation->menu->choices[1].id ==
                        "information" &&
                    scripts.story_state().at("post_ito_briefed") && !has_story_fact(scripts.story_state(), "story_trigger_active_28"),
                "Tarislar repeat graph did not mark bit 28 before the post-Ito menu")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_post_ito = scripts.complete_native_menu_choice("ito_killed");
    const auto* tarislar_ito_response_text = scripts.dialogue_text(
        "salish.red_buffalo.page.ito");
    if (!expect(tarislar_post_ito.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_post_ito.operation.has_value() &&
                    tarislar_post_ito.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    tarislar_post_ito.operation->menu.has_value() &&
                    tarislar_post_ito.operation->menu->id == "ito_response" &&
                    tarislar_ito_response_text != nullptr &&
                    tarislar_post_ito.operation->menu->inline_text ==
                        *tarislar_ito_response_text &&
                    tarislar_post_ito.operation->menu->choices.size() == 1U &&
                    tarislar_post_ito.operation->menu->choices.front().id ==
                        "more",
                "Tarislar repeat graph did not present the extracted ROM Ito page")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_post_ito = scripts.complete_native_menu_choice("more");
    if (!expect(is_harlequin_page(
                    tarislar_post_ito, "no_renraku_map",
                    "salish.red_buffalo.page.branch_10",
                    "tarislar_apartments_narrator",
                    "tarislar.garden.apartments.entry", "") &&
                    scripts.story_state().at("field_mode_effect_flag_bit_8"),
                "Tarislar post-Ito graph did not enter the shared map-information branch")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_post_ito = scripts.complete_native_operation(true);
    if (!expect(tarislar_post_ito.status == ScriptTaskStep::Status::completed &&
                    tarislar_post_ito.result_id ==
                        std::optional<std::string>{"left"},
                "Tarislar post-Ito graph did not return to the field route")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    // [C] Frosty's command 0x49 (0x220EA) sets FFFC34 bit 5 before the
    // apartments visit; command 0x45 at 0x21FF2 clears bit 5 (0x21FF8) and
    // sets bit 6 (0x21FFC). Seed bit 5 so the clear is observable.
    scripts.set_story_state({
        {"frosty_met", true},
        {"ito_fight_won", false},
        {"garden_apts_entered", false},
        {"field_mode_effect_flag_bit_5", true},
        {"field_mode_effect_flag_bit_6", false},
    });
    auto tarislar_dialogue = scripts.start_task(
        "tarislar_apartments", "present_first_entry");
    if (!expect(tarislar_dialogue.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_dialogue.operation.has_value() &&
                    tarislar_dialogue.operation->type ==
                        ScriptNativeOperation::Type::service_call &&
                    tarislar_dialogue.operation->service_id ==
                        "party.award_karma_2",
                "Tarislar first-entry Lua task did not request the ROM +2 Karma service")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_dialogue =
        scripts.complete_native_service_result("applied");
    if (!expect(tarislar_dialogue.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_dialogue.operation.has_value() &&
                    tarislar_dialogue.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    tarislar_dialogue.operation->dialogue.has_value() &&
                    tarislar_dialogue.operation->dialogue->event_id ==
                        "authorized_entry" &&
                    tarislar_dialogue.operation->dialogue->inline_text.empty() &&
                    scripts.story_state().at("garden_apts_entered") && !has_story_fact(scripts.story_state(), "story_trigger_active_21"),
                "Tarislar first-entry graph did not start with its extracted arrival page")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_dialogue = scripts.complete_native_operation(true);
    if (!expect(tarislar_dialogue.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_dialogue.operation.has_value() &&
                    tarislar_dialogue.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    tarislar_dialogue.operation->dialogue.has_value() &&
                    tarislar_dialogue.operation->dialogue->event_id ==
                        "guarded_penthouse" &&
                    !scripts.story_state().at("field_mode_effect_flag_bit_5") &&
                    scripts.story_state().at("field_mode_effect_flag_bit_6"),
                "Tarislar command 0x45 effects did not precede the ROM penthouse page")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_dialogue = scripts.complete_native_operation(true);
    constexpr std::array<std::string_view, 7U> tarislar_prompt_texts{{
        "So we meet.||I guess you would eventually have found me, given your resources and abilities.||As you have probably guessed, I've been keeping an eye on you since you first arrived in Seattle.",
        "You've acquired quite a reputation in your short time here, yet your original mission remains unfulfilled.||I will help you if I can.",
        "Your brother's death is made worse by the fact that it was wholly avoidable.||I underestimated Thon, and he punished me by destroying those in my employ.||I apologize for Michael's death.",
        "Thon is a what, not a who.||It is a free spirit, an elemental who's summoner was killed.||Thon is older than most and with age comes power, considerable power in Thon's case.",
        "But Thon is cursed.||He must replenish his life force or his form in this world will eventually cease to exist.||Thon seeks out magical artifacts and, in a ritual of destruction, absorbs their energies!",
        "Currently, Thon's energy is waning.||But make no mistake!  He is still very powerful and quite dangerous.||But to save on expenditure of his energies, he now uses much outside help and avoids direct confrontations.",
        "Renraku became involved with Thon through Vigore, who was casting about for corporate support.||Renraku assigned Mako to the project, but he was easily blinded by the promise of power and became Thon's unwitting pawn.",
    }};
    constexpr std::array<std::string_view, 7U> tarislar_menu_ids{{
        "meeting", "michael_topic", "thon_topic", "thon_explanation",
        "thon_curse", "renraku_topic", "renraku_explanation",
    }};
    constexpr std::array<std::string_view, 7U> tarislar_choice_ids{{
        "more", "ask_about_michael", "who_is_thon", "more", "more",
        "why_renraku", "more",
    }};
    for (std::size_t page = 0U;
         page < tarislar_prompt_texts.size(); ++page) {
        const auto& operation = tarislar_dialogue.operation;
        if (!expect(tarislar_dialogue.status ==
                            ScriptTaskStep::Status::awaiting_native_operation &&
                        operation.has_value() &&
                        operation->type ==
                            ScriptNativeOperation::Type::ui_menu &&
                        operation->menu.has_value() &&
                        operation->menu->inline_prompt &&
                        operation->menu->id == tarislar_menu_ids[page] &&
                        operation->menu->speaker_id ==
                            "tarislar_apartments_narrator" &&
                        operation->menu->inline_text ==
                            tarislar_prompt_texts[page] &&
                        operation->menu->choices.size() == 1U &&
                        operation->menu->choices.front().id ==
                            tarislar_choice_ids[page],
                    "Tarislar ROM prompt chain lost its source page or option")) {
            std::cerr << scripts.failure() << '\n';
            return 17;
        }
        tarislar_dialogue = scripts.complete_native_menu_choice(
            tarislar_choice_ids[page]);
    }
    if (!expect(is_harlequin_page(
                    tarislar_dialogue, "renraku_update",
                    "salish.red_buffalo.page.gillian_followup",
                    "tarislar_apartments_narrator",
                    "tarislar.garden.apartments.entry", ""),
                "Tarislar first-entry path lost its extracted no-Ito response page")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    if (!scripts.story_state().at("field_mode_effect_flag_bit_7")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_dialogue = scripts.complete_native_operation(true);
    if (!expect(tarislar_dialogue.status ==
                        ScriptTaskStep::Status::completed &&
                    tarislar_dialogue.result_id ==
                        std::optional<std::string>{"left"},
                "Tarislar first-entry conversation requested an unearned scene transition")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    scripts.set_story_state({
        {"frosty_met", true},
        {"garden_apts_entered", true},
        {"ito_fight_won", true},
        {"post_ito_briefed", true},
        {"renraku_map_shown", true},
        {"both_maps_shown", true},
    });
    const auto tarislar_tomb_route =
        scripts.resolve_field_location_route(tarislar_context);
    if (!expect(tarislar_tomb_route.has_value() &&
                    tarislar_tomb_route->area_event_target ==
                        std::optional<std::uint8_t>{54U} &&
                    tarislar_tomb_route->entry_dialogue_function ==
                        "present_tomb_departure" &&
                    tarislar_tomb_route->entry_continue_result_id ==
                        "enter_scene_54",
                "Tarislar repeat entry did not select the fully gated tomb offer")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    const auto check_tomb_prompt = [&](const ScriptTaskStep& step,
                                       const std::string_view prompt_id,
                                       const std::string_view body,
                                       const std::vector<std::string_view>& choices) {
        return step.status == ScriptTaskStep::Status::awaiting_native_operation &&
               step.operation.has_value() &&
               step.operation->type == ScriptNativeOperation::Type::ui_menu &&
               step.operation->menu.has_value() &&
               step.operation->menu->inline_prompt &&
               step.operation->menu->id == prompt_id &&
               step.operation->menu->inline_text == body &&
               step.operation->menu->choices.size() == choices.size() &&
               std::equal(choices.begin(), choices.end(),
                          step.operation->menu->choices.begin(),
                          [](const std::string_view expected,
                             const ScriptMenuChoice& actual) {
                              return actual.id == expected;
                          });
    };
    const auto* tarislar_tomb_offer_text = scripts.dialogue_text(
        "tarislar.garden.apartments.page.tomb_offer");
    if (!expect(tarislar_tomb_offer_text != nullptr &&
                    *tarislar_tomb_offer_text ==
                        "Are you prepared for the trip to Ellisia's tomb?",
                "Tarislar tomb offer question was not extracted from the ROM text record")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    auto tarislar_tomb = scripts.start_task(
        "tarislar_apartments", "present_tomb_departure");
    if (!expect(check_tomb_prompt(tarislar_tomb, "tomb_offer",
                                  *tarislar_tomb_offer_text,
                                  {"yes", "no"}),
                "Tarislar tomb offer lost its ROM question or Yes/No choices")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_tomb = scripts.complete_native_menu_choice("no");
    const auto* tarislar_tomb_declined_text = scripts.dialogue_text(
        "salish.red_buffalo.page.branch_11");
    if (!expect(tarislar_tomb.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_tomb.operation.has_value() &&
                    tarislar_tomb.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    tarislar_tomb.operation->menu.has_value() &&
                    tarislar_tomb.operation->menu->id == "tomb_declined" &&
                    tarislar_tomb_declined_text != nullptr &&
                    tarislar_tomb.operation->menu->inline_text ==
                        *tarislar_tomb_declined_text &&
                    tarislar_tomb.operation->menu->choices.size() == 1U &&
                    tarislar_tomb.operation->menu->choices.front().id ==
                        "more",
                "Tarislar No branch lost the ROM refusal response")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_tomb = scripts.complete_native_menu_choice("more");
    if (!expect(tarislar_tomb.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_tomb.operation.has_value() &&
                    tarislar_tomb.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    tarislar_tomb.operation->dialogue.has_value() &&
                    tarislar_tomb.operation->dialogue->speaker_id ==
                        "tarislar_apartments_narrator" &&
                    tarislar_tomb.operation->dialogue->event_id ==
                        "tomb_departure_response" &&
                    tarislar_tomb.operation->dialogue->inline_text.empty() &&
                    tarislar_tomb.operation->dialogue->continuation_key.empty() &&
                    scripts.dialogue_text(
                        "salish.red_buffalo.page.branch_12") != nullptr,
                "Tarislar No graph lost its source follow-up event or catalog page")) {
        std::cerr << scripts.failure() << '\n';
        if (tarislar_tomb.operation.has_value()) {
            std::cerr << "Tarislar No follow-up diagnostic: operation="
                      << static_cast<int>(tarislar_tomb.operation->type);
            if (tarislar_tomb.operation->dialogue.has_value()) {
                const auto& dialogue = *tarislar_tomb.operation->dialogue;
                std::cerr << " speaker=" << dialogue.speaker_id
                          << " event=" << dialogue.event_id
                          << " inline=" << dialogue.inline_text
                          << " continuation=" << dialogue.continuation_key;
            }
            std::cerr << " catalog="
                      << (scripts.dialogue_text(
                              "salish.red_buffalo.page.branch_12") != nullptr)
                      << '\n';
        }
        return 17;
    }
    tarislar_tomb = scripts.complete_native_operation(true);
    if (!expect(tarislar_tomb.status == ScriptTaskStep::Status::completed &&
                    tarislar_tomb.result_id ==
                        std::optional<std::string>{"left"},
                "Tarislar No branch entered scene 54")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    tarislar_tomb = scripts.start_task(
        "tarislar_apartments", "present_tomb_departure");
    if (!expect(check_tomb_prompt(tarislar_tomb, "tomb_offer",
                                  *tarislar_tomb_offer_text,
                                  {"yes", "no"}),
                "Tarislar Yes branch did not reopen the tomb offer")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_tomb = scripts.complete_native_menu_choice("yes");
    constexpr std::array<std::string_view, 3U> tarislar_tomb_pages{{
        "<Harlequin takes you to a sleek VTOL craft whose body bristles with communications and jamming devices.||"
        "A harried ride with Harlequin at the stick takes you to the entrance of Ellisia's tomb.>",
        "<Harlequin gives you a hands-free walkie-talkie.>||"
        "What happens in the tomb is up to you.  I'll take care of things out here.||"
        "<Harlequin holds up a hand to stifle your questions and ushers you to the tomb.>",
        "Good luck, my friend.  May we meet again.||"
        "<You take a deep breath of fresh air and a last look at the forest.||"
        "Nodding to Harlequin, you turn and walk into the tomb's antechamber, noticing that the stone doors were literally ripped from the entrance...",
    }};
    constexpr std::array<std::string_view, 3U> tarislar_tomb_page_ids{{
        "tomb_flight", "tomb_walkie", "tomb_good_luck",
    }};
    for (std::size_t page = 0U; page < tarislar_tomb_pages.size(); ++page) {
        if (!expect(check_tomb_prompt(
                        tarislar_tomb, tarislar_tomb_page_ids[page],
                        tarislar_tomb_pages[page], {"more"}),
                    "Tarislar Yes branch lost its ROM departure sequence")) {
            std::cerr << scripts.failure() << '\n';
            return 17;
        }
        tarislar_tomb = scripts.complete_native_menu_choice("more");
    }
    if (!expect(tarislar_tomb.status == ScriptTaskStep::Status::completed &&
                    tarislar_tomb.result_id ==
                        std::optional<std::string>{"enter_scene_54"},
                "Tarislar Yes branch did not authorize scene 54 after the ROM sequence")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    scripts.set_story_state({
        {"frosty_met", false},
        {"ito_fight_won", false},
        {"garden_apts_entered", false},
    });
    auto tarislar_guard_route =
        scripts.resolve_field_location_route(tarislar_context);
    if (!expect(tarislar_guard_route.has_value() &&
                    tarislar_guard_route->kind ==
                        FieldScriptRouteKind::area_event &&
                    tarislar_guard_route->area_event_target ==
                        std::optional<std::uint8_t>{13U} &&
                    tarislar_guard_route->entry_dialogue_function ==
                        "present_guarded_entry" &&
                    tarislar_guard_route->entry_continue_result_id ==
                        "enter_scene_13",
                "Lua did not select Tarislar's guarded no-entry passage")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    scripts.set_field_mode_context(ScriptFieldModeContext{1U, 7U, 0});
    auto tarislar_guard = scripts.start_task(
        "tarislar_apartments", "present_guarded_entry");
    if (!expect(tarislar_guard.status ==
                    ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_guard.operation.has_value() &&
                    tarislar_guard.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    tarislar_guard.operation->dialogue.has_value() &&
                    tarislar_guard.operation->dialogue->speaker_id ==
                        "tarislar_apartments_narrator" &&
                    tarislar_guard.operation->dialogue->event_id ==
                        "guarded_entry" &&
                    tarislar_guard.operation->dialogue->inline_text.empty(),
                "Tarislar guard graph did not load the ROM-backed entry page")) {
        std::cerr << "guarded task status="
                  << static_cast<unsigned>(tarislar_guard.status)
                  << " failure=" << scripts.failure();
        if (tarislar_guard.operation.has_value()) {
            std::cerr << " operation="
                      << static_cast<unsigned>(tarislar_guard.operation->type);
            if (tarislar_guard.operation->dialogue.has_value()) {
                const auto& dialogue = *tarislar_guard.operation->dialogue;
                std::cerr << " event=" << dialogue.event_id
                          << " speaker=" << dialogue.speaker_id
                          << " profile=" << dialogue.text_profile
                          << " text=" << dialogue.inline_text;
            }
        }
        if (tarislar_guard.dialogue_outcome.has_value()) {
            std::cerr << " typed_outcome="
                      << dialogue_outcome_type_name(
                             dialogue_outcome_type(
                                 *tarislar_guard.dialogue_outcome));
        }
        std::cerr << '\n';
        return 17;
    }
    tarislar_guard = scripts.complete_native_operation(true);
    if (!expect(tarislar_guard.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_guard.operation.has_value() &&
                    tarislar_guard.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    tarislar_guard.operation->dialogue.has_value() &&
                    tarislar_guard.operation->dialogue->event_id ==
                        "guarded_challenge",
                "Tarislar guard graph lost its ROM challenge page")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_guard = scripts.complete_native_operation(true);
    if (!expect(tarislar_guard.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_guard.operation.has_value() &&
                    tarislar_guard.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    tarislar_guard.operation->menu.has_value() &&
                    !tarislar_guard.operation->menu->inline_prompt &&
                    tarislar_guard.operation->menu->id == "guarded_choice" &&
                    tarislar_guard.operation->menu->choices.size() == 2U &&
                    tarislar_guard.operation->menu->choices[0U].id ==
                        "no_business" &&
                    tarislar_guard.operation->menu->choices[1U].id == "more",
                "Tarislar guard graph lost its ordered No Business/More choices")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_guard = scripts.complete_native_menu_choice("no_business");
    if (!expect(tarislar_guard.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_guard.operation.has_value() &&
                    tarislar_guard.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    tarislar_guard.operation->dialogue.has_value() &&
                    tarislar_guard.operation->dialogue->event_id ==
                        "guarded_leave" &&
                    tarislar_guard.operation->dialogue->continuation_key.empty(),
                "Tarislar guard No Business choice did not select the leave page")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_guard = scripts.complete_native_operation(true);
    if (!expect(tarislar_guard.status ==
                        ScriptTaskStep::Status::completed &&
                    tarislar_guard.result_id ==
                        std::optional<std::string>{"left"} &&
                    scripts.story_state().at("frosty_met") == false &&
                    scripts.story_state().at("garden_apts_entered") == false,
                "Tarislar guard leave choices changed story flags or resumed the source route")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    auto tarislar_guard_continue = scripts.start_task(
        "tarislar_apartments", "present_guarded_entry");
    tarislar_guard_continue = scripts.complete_native_operation(true);
    tarislar_guard_continue = scripts.complete_native_operation(true);
    tarislar_guard_continue = scripts.complete_native_menu_choice("more");
    if (!expect(tarislar_guard_continue.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    tarislar_guard_continue.operation.has_value() &&
                    tarislar_guard_continue.operation->type ==
                        ScriptNativeOperation::Type::ui_say &&
                    tarislar_guard_continue.operation->dialogue.has_value() &&
                    tarislar_guard_continue.operation->dialogue->event_id ==
                        "guarded_penthouse",
                "Tarislar guard More choice did not select the ROM penthouse page")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_guard_continue = scripts.complete_native_operation(true);
    constexpr std::string_view kHarlequinMeeting =
        "So we meet.||I guess you would eventually have found me, given your "
        "resources and abilities.||As you have probably guessed, I've been "
        "keeping an eye on you since you first arrived in Seattle.";
    if (!expect(check_tomb_prompt(tarislar_guard_continue, "meeting",
                                  kHarlequinMeeting, {"more"}),
                "Tarislar guard More choice did not continue into Harlequin's meeting")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_guard_continue = scripts.complete_native_menu_choice("more");
    constexpr std::string_view kHarlequinMichaelTopic =
        "You've acquired quite a reputation in your short time here, yet your "
        "original mission remains unfulfilled.||I will help you if I can.";
    if (!expect(check_tomb_prompt(tarislar_guard_continue, "michael_topic",
                                  kHarlequinMichaelTopic,
                                  {"ask_about_michael"}),
                "Nested Harlequin flow did not resume after its first yielded menu")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_guard_continue = scripts.complete_native_menu_choice(
        "ask_about_michael");
    tarislar_guard_continue = scripts.complete_native_menu_choice(
        "who_is_thon");
    tarislar_guard_continue = scripts.complete_native_menu_choice("more");
    tarislar_guard_continue = scripts.complete_native_menu_choice("more");
    tarislar_guard_continue = scripts.complete_native_menu_choice(
        "why_renraku");
    tarislar_guard_continue = scripts.complete_native_menu_choice("more");
    if (!expect(is_harlequin_page(
                    tarislar_guard_continue, "renraku_update",
                    "salish.red_buffalo.page.gillian_followup",
                    "tarislar_apartments_narrator",
                    "tarislar.garden.apartments.entry", ""),
                "Nested Harlequin branch did not reach its source continuation")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }
    tarislar_guard_continue = scripts.complete_native_operation(true);
    if (!expect(tarislar_guard_continue.status ==
                        ScriptTaskStep::Status::completed &&
                    tarislar_guard_continue.result_id ==
                        std::optional<std::string>{"left"} &&
                    scripts.story_state().at(
                        "field_mode_effect_flag_bit_7") == true,
                "Tarislar guard More branch did not return after Harlequin's no-Ito update")) {
        std::cerr << scripts.failure() << '\n';
        return 17;
    }

    constexpr std::string_view kCouncilHospital =
        "council_island_hospital";
    scripts.set_location_context(
        "building", kCouncilHospital, "council_island_hospital",
        "council_island_hospital_narrator");
    FieldScriptRouteContext hospital_context{};
    hospital_context.scene_id = 4U;
    hospital_context.field_mode = 4U;
    hospital_context.event_code = FieldCollisionEventCode::event_4;
    hospital_context.event_table_available = true;
    hospital_context.event_table[4U] = 13U;
    const auto hospital_route =
        scripts.resolve_field_location_route(hospital_context);
    // Confirm event 3 keeps selecting the Medicine Lodge task from above.
    auto hospital_other_event_context = hospital_context;
    hospital_other_event_context.event_code =
        FieldCollisionEventCode::event_3;
    hospital_other_event_context.event_table[3U] = 13U;
    const auto hospital_other_event_route =
        scripts.resolve_field_location_route(hospital_other_event_context);
    if (!expect(hospital_route.has_value() &&
                    hospital_route->kind == FieldScriptRouteKind::area_event &&
                    hospital_route->area_event_target ==
                        std::optional<std::uint8_t>{13U} &&
                    hospital_route->field_exit_prompt.has_value() &&
                    hospital_route->field_exit_prompt->module ==
                        "council_island_hospital" &&
                    hospital_route->field_exit_prompt->function ==
                        "present_field_exit_prompt" &&
                    hospital_other_event_route.has_value() &&
                    hospital_other_event_route->field_exit_prompt
                        .has_value() &&
                    hospital_other_event_route->field_exit_prompt
                            ->module == "council_medicine_lodge" &&
                    scripts.dialogue_text(
                        "council_island_hospital.entry.default") != nullptr &&
                    scripts.dialogue_text(
                        "council_island_hospital.entry.package_handoff") !=
                        nullptr &&
                    scripts.dialogue_text(
                        "council_island_hospital.entry.package_payment") !=
                        nullptr,
                "Hospital route lost its event-table evidence, Lua prompt, or regenerated ROM text")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    constexpr std::string_view kSpiritEyesSite =
        "council_spirit_eyes_site";
    scripts.set_location_context(
        "site", kSpiritEyesSite, "salish.spirit_eyes", "spirit_eyes");
    FieldScriptRouteContext spirit_eyes_context{};
    spirit_eyes_context.scene_id = 4U;
    spirit_eyes_context.field_mode = 4U;
    spirit_eyes_context.event_code = FieldCollisionEventCode::event_27;
    spirit_eyes_context.event_table_available = true;
    const auto spirit_eyes_route =
        scripts.resolve_field_location_route(spirit_eyes_context);
    if (!expect(spirit_eyes_route.has_value() &&
                    spirit_eyes_route->kind == FieldScriptRouteKind::dialogue &&
                    spirit_eyes_route->entry_dialogue_module ==
                        "salish_spirit_eyes" &&
                    spirit_eyes_route->entry_dialogue_function == "present" &&
                    spirit_eyes_route->entry_location_id == kSpiritEyesSite,
                "Spirit Eyes event 27 did not resolve from its entity-owned Lua link")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    scripts.set_field_mode_context(ScriptFieldModeContext{4U, 27U, 0});
    scripts.set_story_state({
        {"shaman_met", false},
        {"shaman_item4_given", false},
        // [C] ROM 0x53D6E clears FFFC30 bit 14 and sets bits 15/16.
        {"field_mode_flag_bit_14", true},
        {"field_mode_flag_bit_15", false},
        {"field_mode_flag_bit_16", false},
        {"field_auxiliary_flag_bit_0", false},
        {"group_item.gargoyle_horn", false},
    });
    const auto spirit_page_is = [](const ScriptTaskStep& task,
                                   const std::string_view event_id) {
        return task.status == ScriptTaskStep::Status::awaiting_native_operation &&
               task.operation.has_value() &&
               task.operation->dialogue.has_value() &&
               task.operation->dialogue->event_id == event_id;
    };
    const auto licourtrix_page_is = [](
        const ScriptTaskStep& task, const std::string_view event_id) {
        return task.status == ScriptTaskStep::Status::awaiting_native_operation &&
               task.operation.has_value() &&
               task.operation->dialogue.has_value() &&
               task.operation->dialogue->event_id == event_id &&
               task.operation->dialogue->speaker_id == "licourtrix";
    };
    auto spirit_eyes_task = scripts.start_task(
        "salish_spirit_eyes", "present");
    if (!expect(spirit_eyes_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    spirit_eyes_task.operation.has_value() &&
                    spirit_eyes_task.operation->dialogue.has_value() &&
                    spirit_eyes_task.operation->dialogue->event_id ==
                        "first_contact" &&
                    spirit_eyes_task.operation->dialogue->speaker_id ==
                        "spirit_eyes" &&
                    scripts.dialogue_text(
                        "salish.spirit_eyes.page.first_contact") != nullptr &&
                    !scripts.story_state().at("shaman_met") && !has_story_fact(scripts.story_state(), "story_trigger_active_5") &&
                    !scripts.story_state().at(
                        "field_mode_flag_bit_14") &&
                    scripts.story_state().at(
                        "field_mode_flag_bit_15") &&
                    scripts.story_state().at(
                        "field_mode_flag_bit_16") &&
                    scripts.story_state().at(
                        "field_auxiliary_flag_bit_0"),
                "Spirit Eyes first-contact task lost its ROM text menu or FFFC40 state")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    spirit_eyes_task = scripts.complete_native_operation(true);
    if (!expect(spirit_eyes_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    spirit_eyes_task.operation.has_value() &&
                    spirit_eyes_task.operation->dialogue.has_value() &&
                    spirit_eyes_task.operation->dialogue->event_id ==
                        "spirit_eyes_description" &&
                    scripts.dialogue_text(
                        "salish.spirit_eyes.page.spirit_eyes_description") !=
                        nullptr &&
                    scripts.story_state().at("shaman_met"),
                "Spirit Eyes command 0x15 did not mark the active trigger before its next ROM page")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    spirit_eyes_task = scripts.complete_native_operation(true);
    if (!expect(spirit_eyes_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    spirit_eyes_task.operation.has_value() &&
                    spirit_eyes_task.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    spirit_eyes_task.operation->menu.has_value() &&
                    spirit_eyes_task.operation->menu->id ==
                        "welcome_question",
                "Spirit Eyes first-contact route omitted its one-choice welcome prompt")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    const auto spirit_eyes_welcome_menu = scripts.resolve_dialogue_menu(
        *spirit_eyes_task.operation->menu);
    if (!expect(spirit_eyes_welcome_menu.has_value() &&
                    spirit_eyes_welcome_menu->choices.size() == 1U &&
                    spirit_eyes_welcome_menu->choices.front().id ==
                        "brother_killer" &&
                    scripts.dialogue_text(
                        "salish.spirit_eyes.page.welcome_question") != nullptr &&
                    scripts.dialogue_text(
                        "salish.spirit_eyes.option.brother_killer") != nullptr,
                "Spirit Eyes welcome prompt lost its source text or ROM option")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    spirit_eyes_task = scripts.complete_native_menu_choice("brother_killer");
    if (!expect(spirit_page_is(spirit_eyes_task, "welcome_response") &&
                    scripts.dialogue_text(
                        "salish.spirit_eyes.page.welcome_response") != nullptr,
                "Spirit Eyes welcome choice did not reach its ROM response page")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    spirit_eyes_task = scripts.complete_native_operation(true);
    if (!expect(spirit_eyes_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    spirit_eyes_task.operation.has_value() &&
                    spirit_eyes_task.operation->type ==
                        ScriptNativeOperation::Type::ui_menu &&
                    spirit_eyes_task.operation->menu.has_value() &&
                    spirit_eyes_task.operation->menu->id ==
                        "ritual_question",
                "Spirit Eyes first-contact route omitted its ritual question")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    const auto spirit_eyes_ritual_menu = scripts.resolve_dialogue_menu(
        *spirit_eyes_task.operation->menu);
    if (!expect(spirit_eyes_ritual_menu.has_value() &&
                    spirit_eyes_ritual_menu->choices.size() == 1U &&
                    spirit_eyes_ritual_menu->choices.front().id == "gather" &&
                    scripts.dialogue_text(
                        "salish.spirit_eyes.page.ritual_question") != nullptr &&
                    scripts.dialogue_text(
                        "salish.spirit_eyes.option.gather") != nullptr,
                "Spirit Eyes ritual prompt lost its source text or ROM option")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    spirit_eyes_task = scripts.complete_native_menu_choice("gather");
    if (!expect(spirit_page_is(spirit_eyes_task, "first_horn_request") &&
                    scripts.dialogue_text(
                        "salish.spirit_eyes.page.first_horn_request") != nullptr,
                "Spirit Eyes first-contact route omitted its first horn request")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    spirit_eyes_task = scripts.complete_native_operation(true);
    if (!expect(spirit_eyes_task.status ==
                        ScriptTaskStep::Status::completed &&
                    spirit_eyes_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*spirit_eyes_task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place,
                "Spirit Eyes first-contact sequence did not return to the field")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    // Each repeat visit consumes at most the one item for the current stage.
    // Exercise both sides of every ROM inventory gate through the JSON graph.
    scripts.set_story_state({
        {"shaman_met", true}, {"shaman_item4_given", false},
        {"group_item.gargoyle_horn", false},
    });
    spirit_eyes_task = scripts.start_task("salish_spirit_eyes", "present");
    if (!expect(spirit_page_is(spirit_eyes_task, "need_horn") &&
                    scripts.dialogue_text(
                        "salish.spirit_eyes.page.need_horn") != nullptr,
                "Spirit Eyes no-horn branch did not select its ROM page")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    spirit_eyes_task = scripts.complete_native_operation(true);
    if (!expect(spirit_eyes_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*spirit_eyes_task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place,
                "Spirit Eyes no-horn branch did not remain at the site")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    scripts.set_story_state({
        {"shaman_met", true}, {"shaman_item4_given", false},
        {"group_item.gargoyle_horn", true},
        // [C] ROM 0x53DD0 sets FFFC1E bit 6; 0x53DDA..0x53DE8
        // update FFFC30 bit 16 to bit 17 and leave bit 14 untouched.
        {"field_mode_flag_bit_14", true},
        {"field_mode_flag_bit_16", true},
        {"field_mode_flag_bit_17", false},
        {"field_auxiliary_flag_bit_0", true},
        {"field_auxiliary_flag_bit_1", false},
    });
    spirit_eyes_task = scripts.start_task("salish_spirit_eyes", "present");
    if (!expect(spirit_page_is(spirit_eyes_task, "second_item") &&
                    !scripts.story_state().at("group_item.gargoyle_horn") &&
                    scripts.story_state().at("shaman_item4_given") &&
                    scripts.story_state().at(
                        "field_mode_flag_bit_14") &&
                    !scripts.story_state().at(
                        "field_mode_flag_bit_16") &&
                    scripts.story_state().at(
                        "field_mode_flag_bit_17") &&
                    !scripts.story_state().at("field_auxiliary_flag_bit_0") &&
                    scripts.story_state().at("field_auxiliary_flag_bit_1"),
                "Spirit Eyes horn handoff lost its item, story, or ritual-marker effects")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    spirit_eyes_task = scripts.complete_native_operation(true);
    if (!expect(spirit_eyes_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*spirit_eyes_task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place,
                "Spirit Eyes horn handoff did not remain at the site")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    scripts.set_story_state({
        {"shaman_met", true}, {"shaman_item4_given", true},
        {"shaman_pelt_given", false}, {"group_item.hell_hound_pelt", false},
    });
    spirit_eyes_task = scripts.start_task("salish_spirit_eyes", "present");
    if (!expect(spirit_page_is(spirit_eyes_task, "need_pelt"),
                "Spirit Eyes no-pelt branch did not select its ROM page")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    spirit_eyes_task = scripts.complete_native_operation(true);
    if (!expect(spirit_eyes_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*spirit_eyes_task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place,
                "Spirit Eyes no-pelt branch did not remain at the site")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    scripts.set_story_state({
        {"shaman_met", true}, {"shaman_item4_given", true},
        {"shaman_pelt_given", false}, {"group_item.hell_hound_pelt", true},
        // [C] ROM 0x53E42..0x53E50 updates FFFC30 bits 17 and 18.
        {"field_mode_flag_bit_17", true},
        {"field_mode_flag_bit_18", false},
        {"field_auxiliary_flag_bit_1", true},
        {"field_auxiliary_flag_bit_2", false},
    });
    spirit_eyes_task = scripts.start_task("salish_spirit_eyes", "present");
    if (!expect(spirit_page_is(spirit_eyes_task, "final_item") &&
                    !scripts.story_state().at("group_item.hell_hound_pelt") &&
                    scripts.story_state().at("shaman_pelt_given") &&
                    !scripts.story_state().at(
                        "field_mode_flag_bit_17") &&
                    scripts.story_state().at(
                        "field_mode_flag_bit_18") &&
                    !scripts.story_state().at("field_auxiliary_flag_bit_1") &&
                    scripts.story_state().at("field_auxiliary_flag_bit_2"),
                "Spirit Eyes pelt handoff lost its item, story, or ritual-marker effects")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    spirit_eyes_task = scripts.complete_native_operation(true);
    if (!expect(spirit_eyes_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*spirit_eyes_task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place,
                "Spirit Eyes pelt handoff did not remain at the site")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    scripts.set_story_state({
        {"shaman_met", true}, {"shaman_item4_given", true},
        {"shaman_pelt_given", true}, {"serpent_scale_taken", false},
        {"shaman_tasks_done", false}, {"group_item.feathered_scale", false},
    });
    spirit_eyes_task = scripts.start_task("salish_spirit_eyes", "present");
    if (!expect(spirit_page_is(spirit_eyes_task, "need_scale"),
                "Spirit Eyes pre-scale branch did not select its ROM page")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    spirit_eyes_task = scripts.complete_native_operation(true);
    if (!expect(spirit_eyes_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*spirit_eyes_task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place,
                "Spirit Eyes pre-scale branch did not remain at the site")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    constexpr std::string_view kFeatheredSerpentLair =
        "salish_feathered_serpent_lair";
    scripts.set_location_context(
        "site", kFeatheredSerpentLair, "salish.spirit_eyes", "licourtrix");
    scripts.set_field_mode_context(
        ScriptFieldModeContext{8U, 25U, 0, 1U, 19U});

    // ROM 0x53F00 selects trigger 8 before the ordered story checks. Bit 7
    // wins over bit 8, so even this unusual combination shows the flight text.
    scripts.set_story_state({
        {"shaman_pelt_given", false},
        {"serpent_scale_taken", true},
        {"group_item.feathered_scale", false},
    });
    auto licourtrix_task = scripts.start_task(
        "salish_spirit_eyes", "present_serpent_encounter");
    if (!expect(licourtrix_page_is(licourtrix_task, "serpent_flight") && !has_story_fact(scripts.story_state(), "story_trigger_active_8") &&
                    scripts.story_state().at("serpent_scale_taken") &&
                    !scripts.story_state().at("group_item.feathered_scale") &&
                    scripts.dialogue_text(
                        "salish.licourtrix.page.serpent_flight") != nullptr,
                "Licourtrix bit-7-first branch did not select the flight text")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    licourtrix_task = scripts.complete_native_operation(true);
    if (!expect(licourtrix_task.status == ScriptTaskStep::Status::completed &&
                    licourtrix_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*licourtrix_task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place &&
                    scripts.story_state().at("serpent_scale_taken") &&
                    !scripts.story_state().at("group_item.feathered_scale"),
                "Licourtrix flight notice changed its source story/item state")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    // With bit 7 set, bit 8 selects the empty-lair repeat before checking the
    // profile and field-mode conditions for the first encounter.
    scripts.set_story_state({
        {"shaman_pelt_given", true},
        {"serpent_scale_taken", true},
        {"group_item.feathered_scale", false},
    });
    licourtrix_task = scripts.start_task(
        "salish_spirit_eyes", "present_serpent_encounter");
    if (!expect(licourtrix_page_is(licourtrix_task, "empty_lair") && !has_story_fact(scripts.story_state(), "story_trigger_active_8") &&
                    scripts.dialogue_text(
                        "salish.licourtrix.page.empty_lair") != nullptr,
                "Licourtrix bit-8 repeat branch did not select the empty-lair text")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    licourtrix_task = scripts.complete_native_operation(true);
    if (!expect(licourtrix_task.status == ScriptTaskStep::Status::completed &&
                    licourtrix_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*licourtrix_task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place &&
                    !scripts.story_state().at("group_item.feathered_scale"),
                "Licourtrix empty-lair repeat changed the scale item")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    // The source profile/mode gates precede the F4C44 conversation. The
    // dispatcher can reach event 25 without satisfying that inner gate.
    scripts.set_field_mode_context(
        ScriptFieldModeContext{7U, 25U, 0, 1U, 19U});
    scripts.set_story_state({
        {"shaman_pelt_given", true},
        {"serpent_scale_taken", false},
        {"group_item.feathered_scale", false},
    });
    licourtrix_task = scripts.start_task(
        "salish_spirit_eyes", "present_serpent_encounter");
    if (!expect(licourtrix_task.status == ScriptTaskStep::Status::completed &&
                    licourtrix_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*licourtrix_task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place && !has_story_fact(scripts.story_state(), "story_trigger_active_8") &&
                    !scripts.story_state().at("serpent_scale_taken") &&
                    !scripts.story_state().at("group_item.feathered_scale"),
                "Licourtrix mode gate opened the conversation outside mode 8")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    // ROM compares FFFC0E to zero and accepts every nonzero value. Keep this
    // distinct from the event-context condition and the exact mode-8 gate.
    scripts.set_field_mode_context(
        ScriptFieldModeContext{8U, 25U, 0, 0U, 19U});
    licourtrix_task = scripts.start_task(
        "salish_spirit_eyes", "present_serpent_encounter");
    if (!expect(licourtrix_task.status == ScriptTaskStep::Status::completed &&
                    licourtrix_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*licourtrix_task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place &&
                    !scripts.story_state().at("serpent_scale_taken") &&
                    !scripts.story_state().at("group_item.feathered_scale"),
                "Licourtrix profile gate accepted FFFC0E equal to zero")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    scripts.set_field_mode_context(
        ScriptFieldModeContext{8U, 25U, 0, 1U, 0U});
    scripts.set_story_state({
        {"shaman_pelt_given", true},
        {"serpent_scale_taken", false},
        {"group_item.feathered_scale", false},
    });
    licourtrix_task = scripts.start_task(
        "salish_spirit_eyes", "present_serpent_encounter");
    if (!expect(licourtrix_task.status == ScriptTaskStep::Status::completed &&
                    licourtrix_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*licourtrix_task.dialogue_outcome) ==
                        DialogueOutcomeType::source_boundary &&
                    !has_story_fact(scripts.story_state(), "story_trigger_active_8") &&
                    !scripts.story_state().at("serpent_scale_taken") &&
                    !scripts.story_state().at("group_item.feathered_scale"),
                "Licourtrix graph ignored the outer transition-context gate")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    // The valid mode-8/profile/context route follows the ROM's four text
    // records, loops on the lie response screen, and grants the scale only
    // after the final page closes.
    scripts.set_field_mode_context(
        ScriptFieldModeContext{8U, 25U, 0, 1U, 19U});
    licourtrix_task = scripts.start_task(
        "salish_spirit_eyes", "present_serpent_encounter");
    if (!expect(licourtrix_page_is(
                        licourtrix_task, "entering_antechamber") &&
                    scripts.dialogue_text(
                        "salish.licourtrix.page.entering_antechamber") !=
                        nullptr &&
                    scripts.dialogue_text(
                        "salish.licourtrix.option.neighborhood") != nullptr &&
                    scripts.dialogue_text(
                        "salish.licourtrix.option.scale") != nullptr &&
                    !scripts.story_state().at("serpent_scale_taken") &&
                    !scripts.story_state().at("group_item.feathered_scale"),
                "Licourtrix direct route did not begin at the ROM opening page")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    licourtrix_task = scripts.complete_native_operation(true);
    if (!expect(licourtrix_page_is(licourtrix_task, "face_to_face"),
                "Licourtrix opening page did not advance to 0xF51BC")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    licourtrix_task = scripts.complete_native_operation(true);
    if (!expect(licourtrix_page_is(licourtrix_task, "appreciation"),
                "Licourtrix face-to-face page did not advance to 0xF51D0")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    licourtrix_task = scripts.complete_native_operation(true);
    if (!expect(licourtrix_task.operation.has_value() &&
                    licourtrix_task.operation->menu.has_value() &&
                    licourtrix_task.operation->menu->id ==
                        "serpent_intentions",
                "Licourtrix appreciation did not expose the intentions choices")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    auto licourtrix_menu = scripts.resolve_dialogue_menu(
        *licourtrix_task.operation->menu);
    if (!expect(licourtrix_menu.has_value() &&
                    licourtrix_menu->choices.size() == 2U &&
                    licourtrix_menu->choices[0].label_key ==
                        "salish.licourtrix.option.neighborhood" &&
                    licourtrix_menu->choices[1].label_key ==
                        "salish.licourtrix.option.scale",
                "Licourtrix intentions choices lost their ROM labels")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    licourtrix_task = scripts.complete_native_menu_choice("neighborhood");
    if (!expect(licourtrix_task.operation.has_value() &&
                    licourtrix_task.operation->menu.has_value() &&
                    licourtrix_task.operation->menu->id == "serpent_lie",
                "Licourtrix lie did not reach the combined warning/choice screen")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    licourtrix_menu = scripts.resolve_dialogue_menu(
        *licourtrix_task.operation->menu);
    if (!expect(licourtrix_menu.has_value() &&
                    scripts.dialogue_text(
                        "salish.licourtrix.page.lie_prompt") != nullptr,
                "Licourtrix repeated lie screen lost its ROM prompt text")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    licourtrix_task = scripts.complete_native_menu_choice("neighborhood");
    if (!expect(licourtrix_task.operation.has_value() &&
                    licourtrix_task.operation->menu.has_value() &&
                    licourtrix_task.operation->menu->id == "serpent_lie",
                "Repeated Licourtrix lie did not loop to the same choice record")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    licourtrix_task = scripts.complete_native_menu_choice("scale");
    if (!expect(licourtrix_task.operation.has_value() &&
                    licourtrix_task.operation->menu.has_value() &&
                    licourtrix_task.operation->menu->id == "serpent_thanks",
                "Licourtrix honesty choice did not select the thanks response")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    licourtrix_menu = scripts.resolve_dialogue_menu(
        *licourtrix_task.operation->menu);
    if (!expect(licourtrix_menu.has_value() &&
                    licourtrix_menu->choices.size() == 1U &&
                    licourtrix_menu->choices[0].label_key ==
                        "salish.licourtrix.option.thanks" &&
                    scripts.dialogue_text(
                        "salish.licourtrix.page.honesty_prompt") != nullptr,
                "Licourtrix thanks prompt or A response label is missing")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    licourtrix_task = scripts.complete_native_menu_choice("thanks");
    if (!expect(licourtrix_task.operation.has_value() &&
                    licourtrix_task.operation->menu.has_value() &&
                    licourtrix_task.operation->menu->id == "serpent_task",
                "Licourtrix thanks response did not reach the task question")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    licourtrix_menu = scripts.resolve_dialogue_menu(
        *licourtrix_task.operation->menu);
    if (!expect(licourtrix_menu.has_value() &&
                    licourtrix_menu->choices.size() == 1U &&
                    licourtrix_menu->choices[0].label_key ==
                        "salish.licourtrix.option.what" &&
                    scripts.dialogue_text(
                        "salish.licourtrix.page.task_prompt") != nullptr,
                "Licourtrix task question or A response label is missing")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    licourtrix_task = scripts.complete_native_menu_choice("what");
    if (!expect(licourtrix_page_is(licourtrix_task, "life_debt"),
                "Licourtrix task response did not start its closing pages")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    licourtrix_task = scripts.complete_native_operation(true);
    if (!expect(licourtrix_page_is(licourtrix_task, "protective_bond"),
                "Licourtrix life-debt page did not advance to the bond page")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    licourtrix_task = scripts.complete_native_operation(true);
    if (!expect(licourtrix_page_is(licourtrix_task, "farewell") &&
                    !scripts.story_state().at("serpent_scale_taken") &&
                    !scripts.story_state().at("group_item.feathered_scale"),
                "Licourtrix granted the scale before its final page was closed")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    licourtrix_task = scripts.complete_native_operation(true);
    if (!expect(licourtrix_task.status == ScriptTaskStep::Status::completed &&
                    licourtrix_task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*licourtrix_task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place && !has_story_fact(scripts.story_state(), "story_trigger_active_8") &&
                    scripts.story_state().at("serpent_scale_taken") &&
                    scripts.story_state().at("group_item.feathered_scale"),
                "Licourtrix completion did not grant FFFC22 bit 2 with story bit 8")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    scripts.set_location_context(
        "site", kSpiritEyesSite, "salish.spirit_eyes", "spirit_eyes");
    scripts.set_field_mode_context(ScriptFieldModeContext{4U, 27U, 0});
    scripts.set_story_state({
        {"shaman_met", true},
        {"shaman_item4_given", true},
        {"shaman_pelt_given", true},
        {"serpent_scale_taken", true},
        {"shaman_tasks_done", false},
        {"group_item.feathered_scale", false},
    });
    auto missing_scale = scripts.start_task(
        "salish_spirit_eyes", "present");
    if (!expect(spirit_page_is(missing_scale, "need_scale"),
                "Spirit Eyes missing-scale inventory branch did not select its ROM page")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    missing_scale = scripts.complete_native_operation(true);
    if (!expect(missing_scale.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*missing_scale.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place,
                "Spirit Eyes missing-scale branch did not remain at the site")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    scripts.set_story_state({
        {"shaman_met", true},
        {"shaman_item4_given", true},
        {"shaman_pelt_given", true},
        {"serpent_scale_taken", true},
        {"shaman_tasks_done", false},
        {"group_item.feathered_scale", true},
        // [C] ROM 0x53EB2..0x53EC4 updates FFFC30 bits 15, 18, and 19.
        {"field_mode_flag_bit_15", true},
        {"field_mode_flag_bit_18", true},
        {"field_mode_flag_bit_19", false},
        {"field_auxiliary_flag_bit_2", true},
    });
    auto spirit_eyes_completion = scripts.start_task(
        "salish_spirit_eyes", "present");
    if (!expect(spirit_eyes_completion.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    spirit_eyes_completion.operation.has_value() &&
                    spirit_eyes_completion.operation->dialogue.has_value() &&
                    spirit_eyes_completion.operation->dialogue->event_id ==
                        "tasks_done" &&
                    scripts.dialogue_text(
                        "salish.spirit_eyes.page.tasks_done") != nullptr &&
                    scripts.story_state().at("shaman_tasks_done") && !has_story_fact(scripts.story_state(), "story_trigger_active_8") &&
                    !has_story_fact(scripts.story_state(), "story_trigger_active_9") &&
                    !scripts.story_state().at("group_item.feathered_scale") &&
                    !scripts.story_state().at(
                        "field_mode_flag_bit_15") &&
                    !scripts.story_state().at(
                        "field_mode_flag_bit_18") &&
                    scripts.story_state().at(
                        "field_mode_flag_bit_19") &&
                    !scripts.story_state().at("field_auxiliary_flag_bit_2"),
                "Spirit Eyes did not consume the Licourtrix scale into bit 9")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    spirit_eyes_completion = scripts.complete_native_operation(true);
    if (!expect(spirit_page_is(spirit_eyes_completion, "ritual_setup") &&
                    scripts.dialogue_text(
                        "salish.spirit_eyes.page.ritual_setup") != nullptr,
                "Spirit Eyes command 0x1A did not continue to the ritual setup prompt")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    spirit_eyes_completion = scripts.complete_native_operation(true);
    constexpr std::array<std::string_view, 4U> kRitualStoryPages{{
        "salish.spirit_eyes.page.post_ritual_warning",
        "salish.spirit_eyes.page.post_ritual_name",
        "salish.spirit_eyes.page.post_ritual_brother",
        "salish.spirit_eyes.page.post_ritual_lust",
    }};
    for (const auto text_key : kRitualStoryPages) {
        const auto& story_page = spirit_eyes_completion.operation.has_value()
            ? spirit_eyes_completion.operation->story_page
            : std::optional<ScriptNativeOperation::StoryPageRequest>{};
        if (!expect(spirit_eyes_completion.status ==
                            ScriptTaskStep::Status::awaiting_native_operation &&
                        spirit_eyes_completion.operation.has_value() &&
                        spirit_eyes_completion.operation->type ==
                            ScriptNativeOperation::Type::ui_story_page &&
                        story_page.has_value() &&
                        story_page->asset_alias ==
                            "cinematic.salish.spirit_eyes.ritual_of_binding.art" &&
                        story_page->text_key == text_key &&
                        story_page->origin_x == 24U &&
                        story_page->origin_y == 16U &&
                        story_page->columns == 37U &&
                        story_page->rows == 6U &&
                        story_page->ink_rgb ==
                            std::array<std::uint8_t, 3U>{255U, 0U, 255U} &&
                        scripts.dialogue_text(text_key) != nullptr,
                    "Spirit Eyes ritual did not yield its next source-layout story page")) {
            std::cerr << scripts.failure() << '\n';
            return 18;
        }
        spirit_eyes_completion = scripts.complete_native_operation(true);
    }
    const auto* ritual_cinematic =
        spirit_eyes_completion.dialogue_outcome.has_value()
            ? std::get_if<PlayCinematicOutcome>(
                  &*spirit_eyes_completion.dialogue_outcome)
            : nullptr;
    if (!expect(spirit_eyes_completion.status ==
                        ScriptTaskStep::Status::completed &&
                    spirit_eyes_completion.dialogue_outcome.has_value() &&
                    ritual_cinematic != nullptr &&
                    ritual_cinematic->cinematic_id ==
                        "salish.spirit_eyes.ritual_of_binding" &&
                    ritual_cinematic->return_policy == "source_context" &&
                    scripts.dialogue_text(
                        "salish.spirit_eyes.page.post_ritual_warning") !=
                        nullptr &&
                    scripts.dialogue_text(
                        "salish.spirit_eyes.page.post_ritual_name") !=
                        nullptr &&
                    scripts.dialogue_text(
                        "salish.spirit_eyes.page.post_ritual_brother") !=
                        nullptr &&
                    scripts.dialogue_text(
                        "salish.spirit_eyes.page.post_ritual_lust") !=
                        nullptr,
                "Spirit Eyes command 0x4A did not select its typed ritual cinematic")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    scripts.set_story_state({
        {"shaman_met", true}, {"shaman_item4_given", true},
        {"shaman_pelt_given", true}, {"serpent_scale_taken", true},
        {"shaman_tasks_done", true},
    });
    auto post_ritual = scripts.start_task(
        "salish_spirit_eyes", "present");
    if (!expect(spirit_page_is(post_ritual, "post_ritual_opening") &&
                    scripts.dialogue_text(
                        "salish.spirit_eyes.page.post_ritual_opening") !=
                        nullptr,
                "Spirit Eyes completed-task route omitted its ROM text-only page")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    post_ritual = scripts.complete_native_operation(true);
    if (!expect(post_ritual.status == ScriptTaskStep::Status::completed &&
                    post_ritual.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*post_ritual.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place,
                "Spirit Eyes post-ritual answer did not finish in place")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    // Follow the recovered Scene-9 gate route through Lady Gillian's Frosty
    // handoff and command 0x49. This checks the source choices, story write,
    // host runner service boundary, and all three typed cinematic pages.
    scripts.set_location_context(
        "site", "salish_sinsearach_village_gate", "salish.sinsearach",
        "salish_sinsearach_guard");
    scripts.set_field_mode_context(ScriptFieldModeContext{9U, 0U, 0});
    FieldScriptRouteContext sinsearach_gate_context{};
    sinsearach_gate_context.scene_id = 9U;
    sinsearach_gate_context.field_mode = 9U;
    sinsearach_gate_context.event_code = FieldCollisionEventCode::event_0;
    sinsearach_gate_context.event_table_available = true;
    sinsearach_gate_context.event_table[0U] = 13U;
    const auto sinsearach_gate_route =
        scripts.resolve_field_location_route(sinsearach_gate_context);
    if (!expect(sinsearach_gate_route.has_value() &&
                    sinsearach_gate_route->kind ==
                        FieldScriptRouteKind::dialogue &&
                    sinsearach_gate_route->entry_dialogue_module ==
                        "salish_sinsearach_gate" &&
                    sinsearach_gate_route->entry_dialogue_function ==
                        "present" &&
                    sinsearach_gate_route->entry_location_id ==
                        "salish_sinsearach_village_gate",
                "Scene-9 mode-9 event 0 did not resolve the gate's entity-owned Lua task")) {
        if (sinsearach_gate_route.has_value()) {
            std::cerr << "route_kind="
                      << static_cast<unsigned>(sinsearach_gate_route->kind)
                      << " script="
                      << static_cast<unsigned>(sinsearach_gate_route->script)
                      << " module="
                      << sinsearach_gate_route->entry_dialogue_module
                      << " function="
                      << sinsearach_gate_route->entry_dialogue_function
                      << " location="
                      << sinsearach_gate_route->entry_location_id
                      << " boundary="
                      << sinsearach_gate_route->boundary_reason << '\n';
        }
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    scripts.set_story_state({
        {"shaman_tasks_done", true},
        {"michael_mission_told", true},
        {"ritual_of_binding", true},
        {"red_buffalo_woman", true},
        {"ilene_met", true},
        {"gillian_initiation", true},
        {"frosty_met", false},
        {"group_item.gift_lady_gillian", false},
    });
    auto sinsearach_gate = scripts.start_task(
        "salish_sinsearach_gate", "present");
    const auto menu_has_choice = [&scripts](
        const ScriptTaskStep& task, const std::string_view menu_id,
        const std::string_view choice_id) {
        if (!task.operation.has_value() ||
            task.operation->type != ScriptNativeOperation::Type::ui_menu ||
            !task.operation->menu.has_value() ||
            task.operation->menu->id != menu_id) {
            return false;
        }
        const auto menu = scripts.resolve_dialogue_menu(*task.operation->menu);
        return menu.has_value() && std::any_of(
            menu->choices.begin(), menu->choices.end(),
            [choice_id](const ScriptMenuChoice& choice) {
                return choice.id == choice_id;
            });
    };
    if (!expect(menu_has_choice(
                    sinsearach_gate, "friendly_guard_with_frosty", "elders"),
                "Sinsearach gate did not expose the Frosty-era Elders route")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    sinsearach_gate = scripts.complete_native_menu_choice("elders");
    if (!expect(menu_has_choice(sinsearach_gate, "elders_thanks", "thanks"),
                "Sinsearach gate omitted the source Elders handoff choice")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    sinsearach_gate = scripts.complete_native_menu_choice("thanks");
    if (!expect(menu_has_choice(
                    sinsearach_gate, "lady_gillian_frosty", "frosty"),
                "Sinsearach gate did not enter Lady Gillian's Frosty prompt")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    sinsearach_gate = scripts.complete_native_menu_choice("frosty");
    if (!expect(spirit_page_is(sinsearach_gate, "frosty_expected") &&
                    scripts.dialogue_text(
                        "salish.sinsearach.page.frosty_expected") != nullptr,
                "Sinsearach command 0xF9 did not select the bit-9 Frosty response")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    sinsearach_gate = scripts.complete_native_operation(true);
    if (!expect(sinsearach_gate.operation.has_value() &&
                    sinsearach_gate.operation->dialogue.has_value() &&
                    sinsearach_gate.operation->dialogue->event_id ==
                        "frosty_arrival" &&
                    scripts.story_state().at("frosty_met"),
                "Sinsearach command 0x44 did not mark Frosty met before arrival")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    sinsearach_gate = scripts.complete_native_operation(true);
    if (!expect(menu_has_choice(sinsearach_gate, "frosty_thanks", "thanks"),
                "Frosty's arrival did not enter the source Thanks prompt")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    sinsearach_gate = scripts.complete_native_menu_choice("thanks");
    if (!expect(menu_has_choice(
                    sinsearach_gate, "frosty_thon_question", "thon"),
                "Frosty omitted the source Thon question")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    sinsearach_gate = scripts.complete_native_menu_choice("thon");
    if (!expect(menu_has_choice(
                    sinsearach_gate, "frosty_renraku_question", "renraku"),
                "Frosty's Thon answer omitted the Renraku question")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    sinsearach_gate = scripts.complete_native_menu_choice("renraku");
    if (!expect(menu_has_choice(
                    sinsearach_gate, "frosty_michael_question", "michael"),
                "Frosty's Renraku answer omitted the Michael question")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    sinsearach_gate = scripts.complete_native_menu_choice("michael");
    if (!expect(spirit_page_is(sinsearach_gate, "frosty_michael_answer"),
                "Sinsearach gate omitted Frosty's Michael answer page")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    sinsearach_gate = scripts.complete_native_operation(true);
    if (!expect(sinsearach_gate.operation.has_value() &&
                    sinsearach_gate.operation->type ==
                        ScriptNativeOperation::Type::service_call &&
                    sinsearach_gate.operation->service_id ==
                        "party.award_karma_3" &&
                    !scripts.story_state().at("field_mode_effect_flag_bit_4") &&
                    scripts.story_state().at("field_mode_effect_flag_bit_5"),
                "Sinsearach command 0x49 omitted FFFC34 writes or the +3 runner service")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    sinsearach_gate = scripts.complete_native_service_result("applied");
    constexpr std::array<std::string_view, 3U> kFrostyStoryPages{{
        "salish.sinsearach.page.harlequin_request",
        "salish.sinsearach.page.thon_presence",
        "salish.sinsearach.page.tarislar_apartments",
    }};
    for (const auto text_key : kFrostyStoryPages) {
        const auto& story_page = sinsearach_gate.operation.has_value()
            ? sinsearach_gate.operation->story_page
            : std::optional<ScriptNativeOperation::StoryPageRequest>{};
        if (!expect(sinsearach_gate.status ==
                            ScriptTaskStep::Status::awaiting_native_operation &&
                        sinsearach_gate.operation.has_value() &&
                        sinsearach_gate.operation->type ==
                            ScriptNativeOperation::Type::ui_story_page &&
                        story_page.has_value() &&
                        story_page->asset_alias ==
                            "cinematic.salish.sinsearach.frosty_harlequin_exposition.art" &&
                        story_page->text_key == text_key &&
                        story_page->origin_x == 24U &&
                        story_page->origin_y == 16U &&
                        story_page->columns == 37U &&
                        story_page->rows == 8U &&
                        story_page->ink_rgb ==
                            std::array<std::uint8_t, 3U>{255U, 0U, 255U} &&
                        scripts.dialogue_text(text_key) != nullptr,
                    "Sinsearach command 0x49 did not yield the next source-layout story page")) {
            std::cerr << scripts.failure() << '\n';
            return 18;
        }
        sinsearach_gate = scripts.complete_native_operation(true);
    }
    const auto* frosty_cinematic =
        sinsearach_gate.dialogue_outcome.has_value()
            ? std::get_if<PlayCinematicOutcome>(
                  &*sinsearach_gate.dialogue_outcome)
            : nullptr;
    if (!expect(sinsearach_gate.status == ScriptTaskStep::Status::completed &&
                    frosty_cinematic != nullptr &&
                    frosty_cinematic->cinematic_id ==
                        "salish.sinsearach.frosty_harlequin_exposition" &&
                    frosty_cinematic->return_policy == "source_context",
                "Sinsearach story pages did not finish with their typed source-context outcome")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    GameScriptRuntime sinsearach_fare_scripts;
    if (!expect(sinsearach_fare_scripts.load_package(
                    SHADOWRUN_GAMEPLAY_SCRIPT_ROOT,
                    std::filesystem::path(SHADOWRUN_GHIDRA_ASSET_ROOT) /
                        "dialogue" / "script-text.json"),
                "Sinsearach fare Lua package did not load")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    std::uint32_t sinsearach_fare_funds = 1200U;
    ScriptMenuRouteBindings sinsearach_fare_bindings{};
    sinsearach_fare_bindings.game.nuyen = [&sinsearach_fare_funds] {
        return std::optional<std::uint32_t>{sinsearach_fare_funds};
    };
    sinsearach_fare_bindings.game.set_nuyen = [&sinsearach_fare_funds](
        const std::uint32_t funds) { sinsearach_fare_funds = funds; };
    sinsearach_fare_scripts.set_menu_route_bindings(
        std::move(sinsearach_fare_bindings));
    sinsearach_fare_scripts.set_location_context(
        "site", "salish_sinsearach_village_gate", "salish.sinsearach",
        "salish_sinsearach_guard");
    sinsearach_fare_scripts.set_field_mode_context(
        ScriptFieldModeContext{9U, 0U, 0});
    sinsearach_fare_scripts.set_story_state({
        {"shaman_tasks_done", false},
        {"michael_mission_told", true},
        {"ritual_of_binding", true},
        {"red_buffalo_woman", true},
        {"ilene_met", true},
        {"gillian_initiation", true},
        {"frosty_met", false},
        {"group_item.gift_lady_gillian", false},
    });
    const auto fare_menu_has_choices = [&sinsearach_fare_scripts](
        const ScriptTaskStep& task, const std::string_view menu_id) {
        if (task.status != ScriptTaskStep::Status::awaiting_native_operation ||
            !task.operation.has_value() ||
            !task.operation->menu.has_value() ||
            task.operation->menu->id != menu_id) {
            return false;
        }
        const auto menu =
            sinsearach_fare_scripts.resolve_dialogue_menu(*task.operation->menu);
        return menu.has_value() && menu->choices.size() == 2U &&
               menu->choices[0].id == "yes" &&
               menu->choices[1].id == "no";
    };
    const auto fare_menu_has_choice = [&sinsearach_fare_scripts](
        const ScriptTaskStep& task, const std::string_view menu_id,
        const std::string_view choice_id) {
        if (task.status != ScriptTaskStep::Status::awaiting_native_operation ||
            !task.operation.has_value() ||
            !task.operation->menu.has_value() ||
            task.operation->menu->id != menu_id) {
            return false;
        }
        const auto menu =
            sinsearach_fare_scripts.resolve_dialogue_menu(*task.operation->menu);
        return menu.has_value() && std::any_of(
            menu->choices.begin(), menu->choices.end(),
            [choice_id](const ScriptMenuChoice& choice) {
                return choice.id == choice_id;
            });
    };
    auto sinsearach_fare = sinsearach_fare_scripts.start_task(
        "salish_sinsearach_gate", "present");
    if (!expect(fare_menu_has_choice(
                    sinsearach_fare, "friendly_guard_with_frosty", "elders"),
                "Sinsearach fare route did not start at the Frosty-era gate root")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    sinsearach_fare =
        sinsearach_fare_scripts.complete_native_menu_choice("elders");
    if (!expect(fare_menu_has_choice(
                    sinsearach_fare, "elders_thanks", "thanks"),
                "Sinsearach Elders handoff omitted the Thanks response")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    sinsearach_fare =
        sinsearach_fare_scripts.complete_native_menu_choice("thanks");
    if (!expect(fare_menu_has_choice(
                    sinsearach_fare, "lady_gillian_frosty", "frosty"),
                "Sinsearach Elders response did not enter Lady Gillian's prompt")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    sinsearach_fare =
        sinsearach_fare_scripts.complete_native_menu_choice("frosty");
    if (!expect(spirit_page_is(sinsearach_fare, "frosty_not_ready"),
                "Sinsearach command 0xF9 did not select the not-ready response")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    sinsearach_fare =
        sinsearach_fare_scripts.complete_native_operation(true);
    const auto return_offer_text = sinsearach_fare_scripts.dialogue_text(
        "salish.sinsearach.page.guard_return_offer");
    if (!expect(fare_menu_has_choices(sinsearach_fare, "copt_fare_offer") &&
                    sinsearach_fare.operation->menu->inline_prompt &&
                    return_offer_text != nullptr &&
                    sinsearach_fare.operation->menu->inline_text ==
                        *return_offer_text &&
                    return_offer_text->find("shows you back to the front gate") !=
                        std::string::npos,
                "Sinsearach command 0x39 did not return to the gate-and-fare prompt")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    sinsearach_fare =
        sinsearach_fare_scripts.complete_native_menu_choice("no");
    if (!expect(spirit_page_is(sinsearach_fare, "fare_no_response") &&
                    sinsearach_fare.operation->dialogue->speaker_id ==
                        "salish_sinsearach_joshua",
                "Sinsearach No choice omitted Joshua's ROM response")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    sinsearach_fare =
        sinsearach_fare_scripts.complete_native_operation(true);
    if (!expect(spirit_page_is(sinsearach_fare, "fare_no_reply"),
                "Sinsearach No choice omitted the guard's ROM reply")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    sinsearach_fare =
        sinsearach_fare_scripts.complete_native_operation(true);
    if (!expect(sinsearach_fare.status == ScriptTaskStep::Status::completed &&
                    sinsearach_fare.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*sinsearach_fare.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place &&
                    sinsearach_fare_funds == 1200U,
                "Sinsearach No reply did not return in place or changed funds")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }

    sinsearach_fare_funds = 999U;
    sinsearach_fare = sinsearach_fare_scripts.start_task(
        "salish_sinsearach_gate", "present");
    if (!expect(fare_menu_has_choice(
                    sinsearach_fare, "friendly_guard_with_frosty", "later"),
                "Sinsearach command 0x3A route did not expose the Later choice")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    sinsearach_fare =
        sinsearach_fare_scripts.complete_native_menu_choice("later");
    const auto later_offer_text = sinsearach_fare_scripts.dialogue_text(
        "salish.sinsearach.page.guard_later_offer");
    if (!expect(fare_menu_has_choices(sinsearach_fare, "copt_fare_offer") &&
                    later_offer_text != nullptr &&
                    sinsearach_fare.operation->menu->inline_text ==
                        *later_offer_text &&
                    later_offer_text->find("shows you back") ==
                        std::string::npos,
                "Sinsearach command 0x3A did not select the fare-only prompt")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    sinsearach_fare =
        sinsearach_fare_scripts.complete_native_menu_choice("yes");
    if (!expect(spirit_page_is(sinsearach_fare, "fare_yes_response") &&
                    sinsearach_fare.operation->dialogue->speaker_id ==
                        "salish_sinsearach_joshua",
                "Sinsearach Yes choice omitted Joshua's ROM response")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    sinsearach_fare =
        sinsearach_fare_scripts.complete_native_operation(true);
    if (!expect(spirit_page_is(sinsearach_fare, "fare_insufficient") &&
                    sinsearach_fare_funds == 999U,
                "Sinsearach fare charged a short wallet or omitted its low-funds page")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    sinsearach_fare =
        sinsearach_fare_scripts.complete_native_operation(true);
    if (!expect(sinsearach_fare.status == ScriptTaskStep::Status::completed &&
                    sinsearach_fare.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*sinsearach_fare.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place &&
                    sinsearach_fare_funds == 999U,
                "Sinsearach short-funds page did not return in place or changed funds")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }

    sinsearach_fare_funds = 1000U;
    sinsearach_fare = sinsearach_fare_scripts.start_task(
        "salish_sinsearach_gate", "present");
    sinsearach_fare =
        sinsearach_fare_scripts.complete_native_menu_choice("later");
    sinsearach_fare =
        sinsearach_fare_scripts.complete_native_menu_choice("yes");
    if (!expect(spirit_page_is(sinsearach_fare, "fare_yes_response"),
                "Sinsearach exact-funds fare did not present Joshua's Yes response")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    sinsearach_fare =
        sinsearach_fare_scripts.complete_native_operation(true);
    if (!expect(spirit_page_is(sinsearach_fare, "fare_paid") &&
                    sinsearach_fare.operation->dialogue->speaker_id ==
                        "salish_sinsearach_narrator" &&
                    sinsearach_fare_funds == 0U,
                "Sinsearach fare did not debit exactly 1,000 before the paid-flight page")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    sinsearach_fare =
        sinsearach_fare_scripts.complete_native_operation(true);
    if (!expect(sinsearach_fare.status == ScriptTaskStep::Status::completed &&
                    sinsearach_fare.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*sinsearach_fare.dialogue_outcome) ==
                        DialogueOutcomeType::enter_field_scene &&
                    std::get<EnterFieldSceneOutcome>(
                        *sinsearach_fare.dialogue_outcome).scene_id == 6U &&
                    std::get<EnterFieldSceneOutcome>(
                        *sinsearach_fare.dialogue_outcome).arrival_id ==
                        "salish_sinsearach_copt",
                "Sinsearach paid-flight route did not select numeric Scene 6")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }

    // Exhaust every combination consumed by the Scene-9 guard-root selector
    // and command 0x34's Lady Gillian gate. These are flag-space permutations,
    // not a claim that every combination is reachable through the campaign.
    std::size_t gate_root_hostile_cases = 0U;
    std::size_t gate_root_friendly_cases = 0U;
    std::size_t gate_root_frosty_cases = 0U;
    std::size_t lady_gillian_available_cases = 0U;
    sinsearach_fare_funds = 1000U;
    for (std::uint8_t mask = 0U; mask < 128U; ++mask) {
        const bool bit_13 = (mask & 0x01U) != 0U;
        const bool bit_17 = (mask & 0x02U) != 0U;
        const bool bit_18 = (mask & 0x04U) != 0U;
        const bool bit_19 = (mask & 0x08U) != 0U;
        const bool bit_20 = (mask & 0x10U) != 0U;
        const bool bit_30 = (mask & 0x20U) != 0U;
        const bool group_item_5 = (mask & 0x40U) != 0U;
        sinsearach_fare_scripts.set_story_state({
            {"shaman_tasks_done", false},
            {"michael_mission_told", bit_13},
            {"ritual_of_binding", bit_17},
            {"red_buffalo_woman", bit_18},
            {"ilene_met", bit_19},
            {"gillian_initiation", bit_20},
            {"frosty_met", bit_30},
            {"field_dialogue_flag_bit_4", false},
            {"field_mode_flag_bit_30", true},
            {"field_mode_flag_bit_31", false},
            {"group_item.gift_lady_gillian", group_item_5},
        });

        const std::string_view expected_root = !bit_18 || group_item_5
            ? "hostile_guard"
            : (bit_20 ? "friendly_guard_with_frosty" : "friendly_guard");
        auto gate_variant = sinsearach_fare_scripts.start_task(
            "salish_sinsearach_gate", "present");
        const auto root_menu = gate_variant.operation.has_value()
            ? gate_variant.operation->menu
            : std::optional<ScriptMenuDefinition>{};
        if (!expect(gate_variant.status ==
                            ScriptTaskStep::Status::awaiting_native_operation &&
                        root_menu.has_value() &&
                        root_menu->id == expected_root,
                    "Sinsearach guard root disagreed with its ROM flag matrix")) {
            std::cerr << "mask=" << static_cast<unsigned>(mask) << " "
                      << sinsearach_fare_scripts.failure() << '\n';
            return 18;
        }
        const std::string_view first_root_choice =
            expected_root == "friendly_guard_with_frosty"
                ? "frosty"
                : "questions";
        if (!expect(fare_menu_has_choice(
                        gate_variant, expected_root, first_root_choice) &&
                        fare_menu_has_choice(gate_variant, expected_root,
                                             "elders") &&
                        fare_menu_has_choice(gate_variant, expected_root,
                                             "later"),
                    "Sinsearach guard root omitted one of its source choices")) {
            std::cerr << "mask=" << static_cast<unsigned>(mask) << " "
                      << sinsearach_fare_scripts.failure() << '\n';
            return 18;
        }
        if (expected_root == "hostile_guard") {
            ++gate_root_hostile_cases;
        } else if (expected_root == "friendly_guard") {
            ++gate_root_friendly_cases;
        } else {
            ++gate_root_frosty_cases;
        }

        gate_variant =
            sinsearach_fare_scripts.complete_native_menu_choice("elders");
        gate_variant =
            sinsearach_fare_scripts.complete_native_menu_choice("thanks");
        const bool lady_gillian_available =
            bit_13 && bit_17 && bit_18 && bit_19 && bit_20 &&
            !group_item_5 && !bit_30;
        if (lady_gillian_available) {
            ++lady_gillian_available_cases;
            const auto menu = gate_variant.operation.has_value()
                ? gate_variant.operation->menu
                : std::optional<ScriptMenuDefinition>{};
            if (!expect(gate_variant.status ==
                                ScriptTaskStep::Status::awaiting_native_operation &&
                            menu.has_value() &&
                            menu->id == "lady_gillian_frosty",
                        "Sinsearach command 0x34 missed the eligible Lady Gillian root")) {
                std::cerr << "mask=" << static_cast<unsigned>(mask) << " "
                          << sinsearach_fare_scripts.failure() << '\n';
                return 18;
            }
            gate_variant = sinsearach_fare_scripts.complete_native_menu_choice(
                "frosty");
            if (!expect(spirit_page_is(gate_variant, "frosty_not_ready"),
                        "Sinsearach bit-9-clear Frosty route changed in the matrix")) {
                std::cerr << "mask=" << static_cast<unsigned>(mask) << " "
                          << sinsearach_fare_scripts.failure() << '\n';
                return 18;
            }
            gate_variant =
                sinsearach_fare_scripts.complete_native_operation(true);
        } else {
            const auto expect_gate_page = [&](const std::string_view page) {
                if (spirit_page_is(gate_variant, page)) return true;
                std::cerr << "mask=" << static_cast<unsigned>(mask) << " "
                          << sinsearach_fare_scripts.failure() << '\n';
                return false;
            };
            const auto advance_gate_page = [&] {
                gate_variant =
                    sinsearach_fare_scripts.complete_native_operation(true);
            };
            if (!bit_13) {
                if (!expect_gate_page("elders_escort")) return 18;
                advance_gate_page();
                if (!expect_gate_page("elders_busy")) return 18;
                advance_gate_page();
            } else if (!bit_17) {
                if (!expect_gate_page("gillian_first_audience")) return 18;
                advance_gate_page();
                gate_variant = sinsearach_fare_scripts
                    .complete_native_menu_choice("no");
                if (!expect_gate_page("ritual_no_response")) return 18;
                advance_gate_page();
            } else if (!bit_18) {
                if (!expect_gate_page("ritual_friendship_not_done")) return 18;
                advance_gate_page();
            } else if (group_item_5) {
                if (!expect(
                        gate_variant.operation.has_value() &&
                            gate_variant.operation->type ==
                                ScriptNativeOperation::Type::service_call &&
                            gate_variant.operation->service_id ==
                                "party.award_karma_1" &&
                            !sinsearach_fare_scripts.story_state().at(
                                "group_item.gift_lady_gillian"),
                        "Sinsearach gift route omitted item consumption or +1 Karma")) {
                    std::cerr << "mask=" << static_cast<unsigned>(mask) << " "
                              << sinsearach_fare_scripts.failure() << '\n';
                    return 18;
                }
                gate_variant = sinsearach_fare_scripts
                    .complete_native_service_result("applied");
                if (!expect_gate_page("gillian_return_offering")) return 18;
                if (!expect(
                        !sinsearach_fare_scripts.story_state().at(
                            "field_mode_flag_bit_30") &&
                            sinsearach_fare_scripts.story_state().at(
                                "field_mode_flag_bit_31"),
                        "Sinsearach gift route did not move FFFC30 bit30 to bit31")) {
                    std::cerr << "mask=" << static_cast<unsigned>(mask) << " "
                              << sinsearach_fare_scripts.failure() << '\n';
                    return 18;
                }
                advance_gate_page();
                if (!expect_gate_page("gillian_return_thanks")) return 18;
                advance_gate_page();
                if (!expect_gate_page("gillian_return_ritual")) return 18;
                advance_gate_page();
            } else if (!bit_19) {
                if (!expect_gate_page("ritual_fellowship_not_done")) return 18;
                advance_gate_page();
            } else if (!bit_20) {
                if (!expect_gate_page("gillian_trial_fellowship")) return 18;
                advance_gate_page();
                gate_variant = sinsearach_fare_scripts
                    .complete_native_menu_choice("no");
                if (!expect_gate_page("ritual_banish")) return 18;
                advance_gate_page();
            } else if (bit_30) {
                if (!expect_gate_page("gillian_busy")) return 18;
                advance_gate_page();
            } else {
                // Every prerequisite passed, so lady_gillian_available must
                // have handled this mask above.
                static_cast<void>(expect(
                    false, "Sinsearach gate matrix reached an impossible mask"));
                std::cerr << "mask=" << static_cast<unsigned>(mask) << '\n';
                return 18;
            }
        }
        if (!expect(fare_menu_has_choices(gate_variant, "copt_fare_offer"),
                    "Sinsearach gate matrix route did not return to the fare prompt")) {
            std::cerr << "mask=" << static_cast<unsigned>(mask) << " "
                      << sinsearach_fare_scripts.failure() << '\n';
            return 18;
        }
        gate_variant =
            sinsearach_fare_scripts.complete_native_menu_choice("no");
        gate_variant =
            sinsearach_fare_scripts.complete_native_operation(true);
        gate_variant =
            sinsearach_fare_scripts.complete_native_operation(true);
        if (!expect(gate_variant.status == ScriptTaskStep::Status::completed &&
                        gate_variant.dialogue_outcome.has_value() &&
                        dialogue_outcome_type(*gate_variant.dialogue_outcome) ==
                            DialogueOutcomeType::continue_in_place &&
                        sinsearach_fare_funds == 1000U,
                    "Sinsearach gate matrix did not end cleanly without a fare charge")) {
            std::cerr << "mask=" << static_cast<unsigned>(mask)
                      << " status="
                      << static_cast<unsigned>(gate_variant.status)
                      << " outcome="
                      << (gate_variant.dialogue_outcome.has_value()
                              ? static_cast<unsigned>(dialogue_outcome_type(
                                    *gate_variant.dialogue_outcome))
                              : 255U)
                      << " funds=" << sinsearach_fare_funds << " "
                      << sinsearach_fare_scripts.failure() << '\n';
            return 18;
        }
    }
    if (!expect(gate_root_hostile_cases == 96U &&
                    gate_root_friendly_cases == 16U &&
                    gate_root_frosty_cases == 16U &&
                    lady_gillian_available_cases == 1U,
                "Sinsearach gate matrix did not cover the expected selector populations")) {
        std::cerr << "hostile=" << gate_root_hostile_cases
                  << " friendly=" << gate_root_friendly_cases
                  << " frosty=" << gate_root_frosty_cases
                  << " lady_gillian=" << lady_gillian_available_cases << '\n';
        return 18;
    }

    const auto close_gate_no_fare_route =
        [&sinsearach_fare_scripts, &sinsearach_fare_funds, &spirit_page_is,
         &fare_menu_has_choices](ScriptTaskStep& task) {
            if (!expect(fare_menu_has_choices(task, "copt_fare_offer"),
                        "Sinsearach branch did not reach the two-choice fare prompt")) {
                return false;
            }
            task = sinsearach_fare_scripts.complete_native_menu_choice("no");
            if (!expect(spirit_page_is(task, "fare_no_response"),
                        "Sinsearach No choice omitted Joshua's fare response")) {
                return false;
            }
            task = sinsearach_fare_scripts.complete_native_operation(true);
            if (!expect(spirit_page_is(task, "fare_no_reply"),
                        "Sinsearach No choice omitted the guard's reply")) {
                return false;
            }
            task = sinsearach_fare_scripts.complete_native_operation(true);
            return expect(
                task.status == ScriptTaskStep::Status::completed &&
                    task.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*task.dialogue_outcome) ==
                        DialogueOutcomeType::continue_in_place &&
                    sinsearach_fare_funds == 1000U,
                "Sinsearach No route failed to return without charging the wallet");
        };

    sinsearach_fare_scripts.set_story_state({
        {"shaman_tasks_done", false},
        {"michael_mission_told", false},
        {"ritual_of_binding", false},
        {"red_buffalo_woman", false},
        {"ilene_met", false},
        {"gillian_initiation", false},
        {"frosty_met", false},
        {"group_item.gift_lady_gillian", false},
    });
    auto gate_questions = sinsearach_fare_scripts.start_task(
        "salish_sinsearach_gate", "present");
    if (!expect(fare_menu_has_choice(
                    gate_questions, "hostile_guard", "questions"),
                "Sinsearach hostile root omitted Questions")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    gate_questions =
        sinsearach_fare_scripts.complete_native_menu_choice("questions");
    if (!expect(fare_menu_has_choice(
                    gate_questions, "guard_questions", "caleb"),
                "Sinsearach Questions omitted Caleb's topic")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    gate_questions =
        sinsearach_fare_scripts.complete_native_menu_choice("caleb");
    if (!expect(fare_menu_has_choice(
                    gate_questions, "guard_answer_followup", "another_question"),
                "Sinsearach Caleb topic omitted its ROM answer choices")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    gate_questions = sinsearach_fare_scripts.complete_native_menu_choice(
        "another_question");
    if (!expect(fare_menu_has_choice(
                    gate_questions, "guard_questions", "frosty_question"),
                "Sinsearach question loop omitted Frosty's topic")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    gate_questions = sinsearach_fare_scripts.complete_native_menu_choice(
        "frosty_question");
    if (!expect(fare_menu_has_choice(
                    gate_questions, "guard_answer_followup", "elders"),
                "Sinsearach Frosty answer omitted its ROM Elders choice")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    gate_questions =
        sinsearach_fare_scripts.complete_native_menu_choice("elders");
    if (!expect(fare_menu_has_choice(
                    gate_questions, "elders_thanks", "thanks"),
                "Sinsearach question route omitted the Elders welcome response")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    gate_questions =
        sinsearach_fare_scripts.complete_native_menu_choice("thanks");
    if (!expect(spirit_page_is(gate_questions, "elders_escort"),
                "Sinsearach question route ignored the unavailable Lady Gillian gate")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    gate_questions =
        sinsearach_fare_scripts.complete_native_operation(true);
    if (!expect(spirit_page_is(gate_questions, "elders_busy"),
                "Sinsearach question route omitted the busy-Elders response")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    gate_questions =
        sinsearach_fare_scripts.complete_native_operation(true);
    if (!close_gate_no_fare_route(gate_questions)) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }

    sinsearach_fare_scripts.set_story_state({
        {"shaman_tasks_done", false},
        {"michael_mission_told", false},
        {"ritual_of_binding", false},
        {"red_buffalo_woman", true},
        {"ilene_met", false},
        {"gillian_initiation", false},
        {"frosty_met", false},
        {"group_item.gift_lady_gillian", false},
    });
    auto question_later = sinsearach_fare_scripts.start_task(
        "salish_sinsearach_gate", "present");
    question_later =
        sinsearach_fare_scripts.complete_native_menu_choice("questions");
    question_later =
        sinsearach_fare_scripts.complete_native_menu_choice("later");
    const auto* question_later_text = sinsearach_fare_scripts.dialogue_text(
        "salish.sinsearach.page.guard_later_offer");
    if (!expect(fare_menu_has_choices(question_later, "copt_fare_offer") &&
                    question_later_text != nullptr &&
                    question_later.operation->menu->inline_text ==
                        *question_later_text,
                "Sinsearach Questions Later did not select command 0x3A text")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    if (!close_gate_no_fare_route(question_later)) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }

    sinsearach_fare_scripts.set_story_state({
        {"shaman_tasks_done", false},
        {"michael_mission_told", false},
        {"ritual_of_binding", false},
        {"red_buffalo_woman", true},
        {"ilene_met", false},
        {"gillian_initiation", false},
        {"frosty_met", false},
        {"group_item.gift_lady_gillian", false},
    });
    gate_questions = sinsearach_fare_scripts.start_task(
        "salish_sinsearach_gate", "present");
    gate_questions =
        sinsearach_fare_scripts.complete_native_menu_choice("questions");
    gate_questions = sinsearach_fare_scripts.complete_native_menu_choice(
        "frosty_question");
    if (!expect(fare_menu_has_choice(
                    gate_questions, "guard_answer_followup", "later"),
                "Sinsearach friendly root lost the Frosty follow-up menu")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    gate_questions =
        sinsearach_fare_scripts.complete_native_menu_choice("later");
    const auto* followup_later_text = sinsearach_fare_scripts.dialogue_text(
        "salish.sinsearach.page.guard_later_offer");
    if (!expect(fare_menu_has_choices(gate_questions, "copt_fare_offer") &&
                    followup_later_text != nullptr &&
                    gate_questions.operation->menu->inline_text ==
                        *followup_later_text,
                "Sinsearach answer follow-up Later did not select command 0x3A text")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    if (!close_gate_no_fare_route(gate_questions)) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }

    sinsearach_fare_scripts.set_story_state({
        {"shaman_tasks_done", false},
        {"michael_mission_told", false},
        {"ritual_of_binding", false},
        {"red_buffalo_woman", true},
        {"ilene_met", false},
        {"gillian_initiation", true},
        {"frosty_met", false},
        {"group_item.gift_lady_gillian", false},
    });
    auto frosty_left = sinsearach_fare_scripts.start_task(
        "salish_sinsearach_gate", "present");
    if (!expect(fare_menu_has_choice(
                    frosty_left, "friendly_guard_with_frosty", "frosty"),
                "Sinsearach Frosty-era root omitted Frosty's choice")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    frosty_left =
        sinsearach_fare_scripts.complete_native_menu_choice("frosty");
    if (!expect(fare_menu_has_choice(
                    frosty_left, "friendly_guard_with_frosty", "elders") &&
                    fare_menu_has_choice(
                        frosty_left, "friendly_guard_with_frosty", "later"),
                "Sinsearach Frosty-left loop omitted Elders or Later")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    frosty_left =
        sinsearach_fare_scripts.complete_native_menu_choice("frosty");
    if (!expect(fare_menu_has_choice(
                    frosty_left, "friendly_guard_with_frosty", "frosty"),
                "Sinsearach Frosty-left repeated choice did not loop")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    frosty_left =
        sinsearach_fare_scripts.complete_native_menu_choice("later");
    if (!expect(fare_menu_has_choices(frosty_left, "copt_fare_offer"),
                "Sinsearach Frosty-left Later did not enter the fare prompt")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    if (!close_gate_no_fare_route(frosty_left)) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }

    auto frosty_left_elders = sinsearach_fare_scripts.start_task(
        "salish_sinsearach_gate", "present");
    frosty_left_elders =
        sinsearach_fare_scripts.complete_native_menu_choice("frosty");
    frosty_left_elders =
        sinsearach_fare_scripts.complete_native_menu_choice("elders");
    if (!expect(fare_menu_has_choice(
                    frosty_left_elders, "elders_thanks", "thanks"),
                "Sinsearach Frosty-left Elders choice did not reach the handoff")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    frosty_left_elders = sinsearach_fare_scripts.complete_native_menu_choice(
        "thanks");
    if (!expect(spirit_page_is(frosty_left_elders, "elders_escort"),
                "Sinsearach Frosty-left Elders choice skipped the ROM fallback")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    frosty_left_elders =
        sinsearach_fare_scripts.complete_native_operation(true);
    if (!expect(spirit_page_is(frosty_left_elders, "elders_busy"),
                "Sinsearach Frosty-left Elders path omitted the busy reply")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    frosty_left_elders =
        sinsearach_fare_scripts.complete_native_operation(true);
    if (!close_gate_no_fare_route(frosty_left_elders)) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }

    sinsearach_fare_funds = 1000U;
    sinsearach_fare_scripts.set_story_state({
        {"shaman_tasks_done", false},
        {"michael_mission_told", true},
        {"ritual_of_binding", true},
        {"red_buffalo_woman", true},
        {"ilene_met", true},
        {"gillian_initiation", true},
        {"frosty_met", false},
        {"group_item.gift_lady_gillian", false},
    });
    auto return_offer_yes = sinsearach_fare_scripts.start_task(
        "salish_sinsearach_gate", "present");
    return_offer_yes =
        sinsearach_fare_scripts.complete_native_menu_choice("elders");
    return_offer_yes =
        sinsearach_fare_scripts.complete_native_menu_choice("thanks");
    return_offer_yes =
        sinsearach_fare_scripts.complete_native_menu_choice("frosty");
    if (!expect(spirit_page_is(return_offer_yes, "frosty_not_ready"),
                "Sinsearach bit-9-clear Frosty route lost its refusal page")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    return_offer_yes =
        sinsearach_fare_scripts.complete_native_operation(true);
    if (!expect(fare_menu_has_choices(return_offer_yes, "copt_fare_offer"),
                "Sinsearach command 0x39 omitted its Yes/No return offer")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    return_offer_yes =
        sinsearach_fare_scripts.complete_native_menu_choice("yes");
    if (!expect(spirit_page_is(return_offer_yes, "fare_yes_response"),
                "Sinsearach command 0x39 Yes omitted Joshua's reply")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    return_offer_yes =
        sinsearach_fare_scripts.complete_native_operation(true);
    if (!expect(spirit_page_is(return_offer_yes, "fare_paid") &&
                    sinsearach_fare_funds == 0U,
                "Sinsearach command 0x39 Yes failed the exact-funds debit")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }
    return_offer_yes =
        sinsearach_fare_scripts.complete_native_operation(true);
    if (!expect(return_offer_yes.status == ScriptTaskStep::Status::completed &&
                    return_offer_yes.dialogue_outcome.has_value() &&
                    dialogue_outcome_type(*return_offer_yes.dialogue_outcome) ==
                        DialogueOutcomeType::enter_field_scene &&
                    std::get<EnterFieldSceneOutcome>(
                        *return_offer_yes.dialogue_outcome).scene_id == 6U,
                "Sinsearach command 0x39 paid route did not enter numeric Scene 6")) {
        std::cerr << sinsearach_fare_scripts.failure() << '\n';
        return 18;
    }

    constexpr std::string_view kCouncilMedicineLodge =
        "council_medicine_lodge";
    scripts.set_location_context(
        "building", kCouncilMedicineLodge, kCouncilMedicineLodge,
        "council_medicine_lodge_narrator");
    FieldScriptRouteContext medicine_lodge_context{};
    medicine_lodge_context.scene_id = 4U;
    medicine_lodge_context.field_mode = 4U;
    medicine_lodge_context.event_code = FieldCollisionEventCode::event_3;
    medicine_lodge_context.event_table_available = true;
    medicine_lodge_context.event_table[3U] = 13U;
    const auto medicine_lodge_route =
        scripts.resolve_field_location_route(medicine_lodge_context);
    // ROM 0x1FCF2 selects the Medicine Lodge on Scene 4/event 3; event 4 is
    // the separate hospital service at 0x1FA02.
    auto medicine_lodge_other_event_context = medicine_lodge_context;
    medicine_lodge_other_event_context.event_code =
        FieldCollisionEventCode::event_4;
    medicine_lodge_other_event_context.event_table[4U] = 13U;
    const auto medicine_lodge_other_event_route =
        scripts.resolve_field_location_route(
            medicine_lodge_other_event_context);
    if (!expect(medicine_lodge_route.has_value() &&
                    medicine_lodge_route->kind ==
                        FieldScriptRouteKind::area_event &&
                    medicine_lodge_route->area_event_target ==
                        std::optional<std::uint8_t>{13U} &&
                    medicine_lodge_route->field_exit_prompt.has_value() &&
                    medicine_lodge_route->field_exit_prompt->module ==
                        "council_medicine_lodge" &&
                    medicine_lodge_route->field_exit_prompt->function ==
                        "present_field_exit_prompt" &&
                    medicine_lodge_route->field_exit_prompt->location_id ==
                        "council_medicine_lodge" &&
                    medicine_lodge_other_event_route.has_value() &&
                    medicine_lodge_other_event_route->field_exit_prompt
                        .has_value() &&
                    medicine_lodge_other_event_route->field_exit_prompt
                            ->module == "council_island_hospital" &&
                    scripts.dialogue_text(
                        "council_medicine_lodge.entry.default") != nullptr &&
                    scripts.dialogue_text(
                        "council_medicine_lodge.option.wise_one") != nullptr,
                "Medicine Lodge route lost its scene-4 event-3 Lua prompt or source dialogue")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    scripts.set_field_mode_context(ScriptFieldModeContext{4U, 3U, 0});
    scripts.set_story_state({
        {"aragorn_freed_told", false},
        {"runner_information_bit_4", false},
    });
    auto medicine_lodge_task = scripts.start_task(
        "council_medicine_lodge", "present_field_exit_prompt");
    const auto* medicine_lodge_offer = scripts.dialogue_text(
        "council_medicine_lodge.entry.default");
    const auto medicine_lodge_menu =
        medicine_lodge_task.operation.has_value()
            ? medicine_lodge_task.operation->menu
            : std::optional<ScriptMenuDefinition>{};
    const auto resolved_medicine_lodge_menu =
        medicine_lodge_menu.has_value()
            ? scripts.resolve_dialogue_menu(*medicine_lodge_menu)
            : std::optional<ScriptMenuDefinition>{};
    if (!expect(medicine_lodge_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    medicine_lodge_menu.has_value() &&
                    medicine_lodge_menu->inline_prompt &&
                    medicine_lodge_offer != nullptr &&
                    medicine_lodge_menu->inline_text ==
                        *medicine_lodge_offer &&
                    resolved_medicine_lodge_menu.has_value() &&
                    resolved_medicine_lodge_menu->choices.size() == 3U &&
                    resolved_medicine_lodge_menu->choices[0].label_key ==
                        "council_medicine_lodge.option.hire_shaman" &&
                    resolved_medicine_lodge_menu->choices[1].label_key ==
                        "council_medicine_lodge.option.browse_store" &&
                    resolved_medicine_lodge_menu->choices[2].label_key ==
                        "council_medicine_lodge.option.talk_later",
                "Medicine Lodge did not resolve the default three-choice ROM prompt")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    medicine_lodge_task =
        scripts.complete_native_menu_choice("hire_shaman");
    if (!expect(medicine_lodge_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    medicine_lodge_task.operation.has_value() &&
                    medicine_lodge_task.operation->dialogue.has_value() &&
                    medicine_lodge_task.operation->dialogue->event_id ==
                        "hire_shaman_response" &&
                    scripts.story_state().at(
                        "runner_information_bit_4") == true,
                "Medicine Lodge hire-shaman choice did not set runner info or yield the ROM referral page")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    medicine_lodge_task = scripts.complete_native_operation(true);
    if (!expect(medicine_lodge_task.status ==
                        ScriptTaskStep::Status::completed &&
                    medicine_lodge_task.result_id ==
                        std::optional<std::string>{"field_return"},
                "Medicine Lodge referral did not return to the source field map")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    const auto verify_medicine_lodge_alternate =
        [&scripts](const std::int8_t alternate_result,
                   const std::string_view event_id,
                   const std::string_view text_key) {
            scripts.set_field_mode_context(
                ScriptFieldModeContext{4U, 3U, alternate_result});
            auto task = scripts.start_task(
                "council_medicine_lodge", "present_field_exit_prompt");
            const auto* text = scripts.dialogue_text(text_key);
            if (!expect(task.status ==
                            ScriptTaskStep::Status::awaiting_native_operation &&
                        task.operation.has_value() &&
                        task.operation->dialogue.has_value() &&
                        task.operation->dialogue->event_id == event_id &&
                        text != nullptr && !text->empty(),
                        "Medicine Lodge alternate result did not yield its ROM dialogue page")) {
                std::cerr << scripts.failure() << '\n';
                return false;
            }
            task = scripts.complete_native_operation(true);
            return expect(task.status == ScriptTaskStep::Status::completed &&
                              task.result_id ==
                                  std::optional<std::string>{"field_return"},
                          "Medicine Lodge alternate result did not return to the source field map");
        };
    if (!verify_medicine_lodge_alternate(
            -1, "package_handoff",
            "council_medicine_lodge.entry.package_handoff") ||
        !verify_medicine_lodge_alternate(
            1, "package_payment",
            "council_medicine_lodge.entry.package_payment")) {
        return 18;
    }

    scripts.set_location_context(
        "building", kCouncilHospital, "council_island_hospital",
        "council_island_hospital_narrator");
    if (!expect(scripts.call_string("council_island_hospital",
                                    "cyberware_catalog_id") ==
                    std::optional<std::string>(
                        "council_island_hospital_cyberware"),
                "hospital Cyberware must resolve the site's Lua catalog")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    scripts.set_field_mode_context(ScriptFieldModeContext{4U, 4U, 0});
    auto hospital_task = scripts.start_task(
        "council_island_hospital", "present_field_exit_prompt");
    const auto* hospital_offer = scripts.dialogue_text(
        "council_island_hospital.entry.default");
    if (!expect(hospital_offer != nullptr &&
                    hospital_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    hospital_task.operation.has_value() &&
                    hospital_task.operation->menu.has_value() &&
                    hospital_task.operation->menu->id ==
                        "hospital_service_offer" &&
                    hospital_task.operation->menu->inline_prompt &&
                    hospital_task.operation->menu->inline_text ==
                        *hospital_offer &&
                    hospital_task.operation->menu->choices.size() == 2U,
                "Hospital default root did not present the ROM service offer and its two choices")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    const auto hospital_menu = scripts.resolve_dialogue_menu(
        *hospital_task.operation->menu);
    if (!expect(hospital_menu.has_value() &&
                    hospital_menu->choices.size() == 2U &&
                    hospital_menu->choices[0].label_key ==
                        "council_island_hospital.option.services" &&
                    hospital_menu->choices[1].label_key ==
                        "council_island_hospital.option.leave",
                "Hospital service choice labels did not resolve from the ROM text catalog")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    hospital_task = scripts.complete_native_menu_choice("leave");
    if (!expect(hospital_task.status == ScriptTaskStep::Status::completed &&
                    hospital_task.result_id ==
                        std::optional<std::string>{"field_return"},
                "Hospital leave choice did not return to the same field map")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    hospital_task = scripts.start_task(
        "council_island_hospital", "present_field_exit_prompt");
    hospital_task = scripts.complete_native_menu_choice("services");
    if (!expect(hospital_task.status == ScriptTaskStep::Status::completed &&
                    hospital_task.result_id ==
                        std::optional<std::string>{"hospital-options"},
                "Hospital service choice did not route into Hospital Options")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    scripts.set_field_mode_context(ScriptFieldModeContext{4U, 4U, 0});
    hospital_task = scripts.start_task(
        "council_island_hospital", "present_options");
    auto hospital_options_menu = hospital_task.operation.has_value()
        ? hospital_task.operation->menu
        : std::optional<ScriptMenuDefinition>{};
    if (!expect(hospital_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    hospital_options_menu.has_value() &&
                    hospital_options_menu->input_mode ==
                        ScriptMenuInputMode::cursor &&
                    hospital_options_menu->selected_index == 0U &&
                    hospital_options_menu->choices.size() == 3U,
                "Hospital Options did not start on Medical Attn. with its ROM title and three-row cursor menu")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    const auto hospital_options_text = scripts.resolve_dialogue_menu(
        *hospital_options_menu);
    const auto* hospital_title = scripts.dialogue_text(
        "hospital.options.title");
    const auto* hospital_medical = scripts.dialogue_text(
        "hospital.options.medical_attention");
    const auto* hospital_cyberware = scripts.dialogue_text(
        "hospital.options.cyberware");
    const auto* hospital_exit = scripts.dialogue_text(
        "hospital.options.exit");
    if (!expect(hospital_options_text.has_value() &&
                    hospital_options_text->choices.size() == 3U &&
                    hospital_options_text->title_key ==
                        "hospital.options.title" &&
                    hospital_options_text->choices[0].label_key ==
                        "hospital.options.medical_attention" &&
                    hospital_options_text->choices[1].label_key ==
                        "hospital.options.cyberware" &&
                    hospital_options_text->choices[2].label_key ==
                        "hospital.options.exit" &&
                    hospital_title != nullptr &&
                    *hospital_title == " Hospital Options" &&
                    hospital_medical != nullptr &&
                    *hospital_medical == "Medical Attn." &&
                    hospital_cyberware != nullptr &&
                    *hospital_cyberware == "Cyberware" &&
                    hospital_exit != nullptr && *hospital_exit == "Exit",
                "Hospital Options labels do not match the ROM text records")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    hospital_task = scripts.complete_native_menu_input("down");
    if (!expect(hospital_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    hospital_task.operation.has_value() &&
                    hospital_task.operation->menu.has_value() &&
                    hospital_task.operation->menu->selected_index == 1U,
                "Hospital cursor movement did not select Cyberware in Lua")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    hospital_task = scripts.complete_native_menu_input("confirm");
    if (!expect(hospital_task.status == ScriptTaskStep::Status::completed &&
                    hospital_task.result_id == std::optional<std::string>{
                        "hospital_cyberware_requested"},
                "Hospital Cyberware selection did not return its typed route id")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    hospital_task = scripts.start_task(
        "council_island_hospital", "present_options");
    hospital_task = scripts.complete_native_menu_input("down");
    hospital_task = scripts.complete_native_menu_input("down");
    hospital_task = scripts.complete_native_menu_input("confirm");
    if (!expect(hospital_task.status == ScriptTaskStep::Status::completed &&
                    hospital_task.result_id == std::optional<std::string>{
                        "hospital_leave_confirmation_requested"},
                "Hospital Exit selection did not open the leave confirmation")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    hospital_task = scripts.start_task(
        "council_island_hospital", "present_leave_confirmation");
    auto hospital_leave_menu = hospital_task.operation.has_value()
        ? hospital_task.operation->menu
        : std::optional<ScriptMenuDefinition>{};
    const auto* hospital_leave_prompt = scripts.dialogue_text(
        "hospital.leave.prompt");
    if (!expect(hospital_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    hospital_leave_menu.has_value() &&
                    hospital_leave_menu->selected_index == 1U &&
                    hospital_leave_prompt != nullptr &&
                    *hospital_leave_prompt ==
                        "Do you wish to|leave the hospital?",
                "Hospital leave confirmation did not show the ROM question with No selected")) {
        std::cerr << "hospital leave script status="
                  << static_cast<unsigned>(hospital_task.status)
                  << " menu=" << hospital_leave_menu.has_value();
        if (hospital_leave_menu.has_value()) {
            std::cerr << " selection=" << hospital_leave_menu->selected_index
                      << " input=" << static_cast<unsigned>(
                             hospital_leave_menu->input_mode)
                      << " text_profile=" << hospital_leave_menu->text_profile;
        }
        std::cerr << " prompt="
                  << (hospital_leave_prompt != nullptr
                          ? *hospital_leave_prompt
                          : std::string("missing"))
                  << " failure=" << scripts.failure() << '\n';
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    const auto hospital_leave_text = scripts.resolve_dialogue_menu(
        *hospital_leave_menu);
    if (!expect(hospital_leave_text.has_value() &&
                    hospital_leave_text->title_key ==
                        "hospital.leave.prompt" &&
                    hospital_leave_text->choices.size() == 2U &&
                    hospital_leave_text->choices[0].label_key ==
                        "ui.option.yes" &&
                    hospital_leave_text->choices[1].label_key ==
                        "ui.option.no",
                "Hospital leave question and Yes/No labels did not resolve through the ROM text profile")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    hospital_task = scripts.complete_native_menu_input("cancel");
    if (!expect(hospital_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    hospital_task.operation.has_value() &&
                    hospital_task.operation->menu.has_value() &&
                    hospital_task.operation->menu->selected_index == 1U,
                "Hospital leave prompt accepted Start or lost its default No selection")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    hospital_task = scripts.complete_native_menu_input("confirm");
    if (!expect(hospital_task.status == ScriptTaskStep::Status::completed &&
                    hospital_task.result_id ==
                        std::optional<std::string>{"hospital-options"},
                "Hospital No choice did not return to Hospital Options")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    hospital_task = scripts.start_task(
        "council_island_hospital", "present_leave_confirmation");
    hospital_task = scripts.complete_native_menu_input("up");
    hospital_task = scripts.complete_native_menu_input("confirm");
    if (!expect(hospital_task.status == ScriptTaskStep::Status::completed &&
                    hospital_task.result_id ==
                        std::optional<std::string>{"hospital_left"},
                "Hospital Yes choice did not return the leave-hospital route")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    scripts.set_field_mode_context(ScriptFieldModeContext{4U, 4U, -1});
    hospital_task = scripts.start_task(
        "council_island_hospital", "present_field_exit_prompt");
    if (!expect(hospital_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    hospital_task.operation.has_value() &&
                    hospital_task.operation->dialogue.has_value() &&
                    hospital_task.operation->dialogue->event_id ==
                        "package_handoff",
                "Negative Hospital result did not select the package handoff text root")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    hospital_task = scripts.complete_native_operation(true);
    if (!expect(hospital_task.status == ScriptTaskStep::Status::completed &&
                    hospital_task.result_id ==
                        std::optional<std::string>{"field_return"},
                "Hospital package handoff did not return to the current map")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    scripts.set_field_mode_context(ScriptFieldModeContext{4U, 4U, 1});
    hospital_task = scripts.start_task(
        "council_island_hospital", "present_field_exit_prompt");
    if (!expect(hospital_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    hospital_task.operation.has_value() &&
                    hospital_task.operation->dialogue.has_value() &&
                    hospital_task.operation->dialogue->event_id ==
                        "package_payment",
                "Positive Hospital result did not select the payment text root")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }
    hospital_task = scripts.complete_native_operation(true);
    if (!expect(hospital_task.status == ScriptTaskStep::Status::completed &&
                    hospital_task.result_id ==
                        std::optional<std::string>{"field_return"},
                "Hospital package payment did not return to the current map")) {
        std::cerr << scripts.failure() << '\n';
        return 18;
    }

    GameScriptRuntime hospital_medical_scripts;
    if (!expect(hospital_medical_scripts.load_package(
                    SHADOWRUN_GAMEPLAY_SCRIPT_ROOT,
                    std::filesystem::path(SHADOWRUN_GHIDRA_ASSET_ROOT) /
                        "dialogue" / "script-text.json"),
                "hospital medical Lua package did not load")) {
        std::cerr << hospital_medical_scripts.failure() << '\n';
        return 19;
    }
    std::array<ScriptMenuPartyMember, 3> hospital_party{};
    hospital_party[0].character_class =
        shadowrun::ghidra_conversion::scripting::ScriptRunnerClass::samurai;
    hospital_party[0].race =
        shadowrun::ghidra_conversion::scripting::ScriptRunnerRace::human;
    hospital_party[0].physical = 3U;
    hospital_party[0].stun = 3U;
    hospital_party[0].attributes.body = 6;
    hospital_party[0].attributes.willpower = 6;
    std::uint32_t hospital_funds = 1000U;
    std::size_t hospital_commits = 0U;
    ScriptMenuRouteBindings hospital_bindings{};
    hospital_bindings.game.party = [&hospital_party] {
        return hospital_party;
    };
    hospital_bindings.game.active_slot = [] { return 0; };
    hospital_bindings.game.nuyen = [&hospital_funds] {
        return std::optional<std::uint32_t>{hospital_funds};
    };
    hospital_bindings.game.set_nuyen = [&hospital_funds](
                                               const std::uint32_t funds) {
        hospital_funds = funds;
    };
    hospital_bindings.game.commit_party = [&hospital_party,
                                           &hospital_commits](
        const std::array<ScriptMenuPartyMember, 3>& party) {
        hospital_party = party;
        ++hospital_commits;
    };
    hospital_medical_scripts.set_menu_route_bindings(
        std::move(hospital_bindings));
    hospital_medical_scripts.set_location_context(
        "building", kCouncilHospital, "council_island_hospital",
        "council_island_hospital_narrator");
    hospital_medical_scripts.set_field_mode_context(
        ScriptFieldModeContext{4U, 4U, 0});

    auto hospital_options_task = hospital_medical_scripts.start_task(
        "council_island_hospital", "present_options");
    if (!expect(hospital_options_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    hospital_options_task.operation.has_value() &&
                    hospital_options_task.operation->menu.has_value() &&
                    hospital_options_task.operation->menu->id ==
                        "hospital_options" &&
                    hospital_options_task.operation->menu->selected_index ==
                        0U,
                "Hospital Options did not open on Medical Attention")) {
        std::cerr << hospital_medical_scripts.failure() << '\n';
        return 19;
    }
    hospital_options_task =
        hospital_medical_scripts.complete_native_menu_input("cancel");
    if (!expect(hospital_options_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    hospital_options_task.operation.has_value() &&
                    hospital_options_task.operation->menu.has_value() &&
                    hospital_options_task.operation->menu->selected_index ==
                        0U,
                "Hospital Options Start input escaped the ROM menu loop")) {
        std::cerr << hospital_medical_scripts.failure() << '\n';
        return 19;
    }
    hospital_options_task =
        hospital_medical_scripts.complete_native_menu_input("down");
    hospital_options_task =
        hospital_medical_scripts.complete_native_menu_input("back");
    if (!expect(hospital_options_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    hospital_options_task.operation.has_value() &&
                    hospital_options_task.operation->type ==
                        ScriptNativeOperation::Type::service_call &&
                    hospital_options_task.operation->service_id ==
                        "field.mode_action",
                "Hospital Options B did not dispatch the shared field action")) {
        std::cerr << hospital_medical_scripts.failure() << '\n';
        return 19;
    }
    hospital_options_task = hospital_medical_scripts.complete_native_service_result(
        "applied");
    if (!expect(hospital_options_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    hospital_options_task.operation.has_value() &&
                    hospital_options_task.operation->menu.has_value() &&
                    hospital_options_task.operation->menu->id ==
                        "hospital_options" &&
                    hospital_options_task.operation->menu->selected_index ==
                        1U,
                "Hospital runner selection did not return to the same menu row")) {
        std::cerr << hospital_medical_scripts.failure() << '\n';
        return 19;
    }
    hospital_options_task =
        hospital_medical_scripts.complete_native_menu_input("confirm");
    if (!expect(hospital_options_task.status ==
                        ScriptTaskStep::Status::completed &&
                    hospital_options_task.result_id ==
                        std::optional<std::string>{
                            "hospital_cyberware_requested"},
                "Hospital Options lost its cursor target after runner selection")) {
        std::cerr << hospital_medical_scripts.failure() << '\n';
        return 19;
    }

    auto medical_task = hospital_medical_scripts.start_task(
        "council_island_hospital", "present_medical_attention");
    const auto medical_menu = medical_task.operation.has_value()
        ? medical_task.operation->menu
        : std::optional<ScriptMenuDefinition>{};
    const auto resolved_medical_menu = medical_menu.has_value()
        ? hospital_medical_scripts.resolve_dialogue_menu(*medical_menu)
        : std::optional<ScriptMenuDefinition>{};
    if (!expect(medical_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    medical_menu.has_value() &&
                    medical_menu->inline_prompt &&
                    medical_menu->inline_text ==
                        " Choose level of|medical attention.|$1000" &&
                    medical_menu->choices.size() == 4U &&
                    medical_menu->choices[0].id == "level_100" &&
                    medical_menu->choices[0].inline_label == "260" &&
                    medical_menu->choices[1].inline_label == "240" &&
                    medical_menu->choices[2].inline_label == "230" &&
                    medical_menu->choices[3].inline_label == "200" &&
                    resolved_medical_menu.has_value() &&
                    resolved_medical_menu->choices[0].label_key ==
                        "hospital.medical.row.100" &&
                    hospital_medical_scripts.dialogue_text(
                        "hospital.medical.row.100") != nullptr,
                "Hospital Medical Attention did not build its source-priced four-row Lua menu")) {
        std::cerr << hospital_medical_scripts.failure() << '\n';
        return 19;
    }
    medical_task = hospital_medical_scripts.complete_native_menu_input("down");
    medical_task = hospital_medical_scripts.complete_native_menu_input("down");
    medical_task = hospital_medical_scripts.complete_native_menu_input("confirm");
    if (!expect(medical_task.status == ScriptTaskStep::Status::completed &&
                    medical_task.result_id ==
                        std::optional<std::string>{"hospital-options"} &&
                    hospital_funds == 770U && hospital_commits == 1U &&
                    hospital_party[0].physical == 7U &&
                    hospital_party[0].stun == 10U,
                "Hospital 70-percent treatment did not charge its cumulative price and commit its recovery values")) {
        std::cerr << hospital_medical_scripts.failure() << '\n';
        return 19;
    }

    hospital_party[0].physical = 3U;
    hospital_party[0].stun = 3U;
    hospital_funds = 10U;
    medical_task = hospital_medical_scripts.start_task(
        "council_island_hospital", "present_medical_attention");
    medical_task = hospital_medical_scripts.complete_native_menu_input(
        "confirm");
    if (!expect(medical_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    medical_task.operation.has_value() &&
                    medical_task.operation->dialogue.has_value() &&
                    medical_task.operation->dialogue->event_id ==
                        "medical_attention_insufficient_funds" &&
                    hospital_funds == 10U &&
                    hospital_party[0].physical == 3U,
                "Hospital insufficient-funds selection changed state instead of presenting its ROM response")) {
        std::cerr << hospital_medical_scripts.failure() << '\n';
        return 19;
    }
    medical_task = hospital_medical_scripts.complete_native_operation(true);
    if (!expect(medical_task.status == ScriptTaskStep::Status::completed &&
                    medical_task.result_id ==
                        std::optional<std::string>{"hospital-options"},
                "Hospital insufficient-funds response did not return to its options screen")) {
        std::cerr << hospital_medical_scripts.failure() << '\n';
        return 19;
    }

    hospital_party[0].physical = 10U;
    hospital_party[0].stun = 10U;
    hospital_funds = 1000U;
    medical_task = hospital_medical_scripts.start_task(
        "council_island_hospital", "present_medical_attention");
    if (!expect(medical_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    medical_task.operation.has_value() &&
                    medical_task.operation->dialogue.has_value() &&
                    medical_task.operation->dialogue->event_id ==
                        "medical_attention_not_needed",
                "Hospital did not apply the ROM fully-recovered check")) {
        std::cerr << hospital_medical_scripts.failure() << '\n';
        return 19;
    }
    medical_task = hospital_medical_scripts.complete_native_operation(true);
    if (!expect(medical_task.status == ScriptTaskStep::Status::completed &&
                    medical_task.result_id ==
                        std::optional<std::string>{"hospital-options"},
                "Hospital fully-recovered response did not return to its options screen")) {
        std::cerr << hospital_medical_scripts.failure() << '\n';
        return 19;
    }

    hospital_party[0].physical = 9U;
    hospital_party[0].stun = 3U;
    medical_task = hospital_medical_scripts.start_task(
        "council_island_hospital", "present_medical_attention");
    if (!expect(medical_task.status ==
                        ScriptTaskStep::Status::awaiting_native_operation &&
                    medical_task.operation.has_value() &&
                    medical_task.operation->menu.has_value() &&
                    medical_task.operation->menu->choices.empty() &&
                    medical_task.operation->menu->selected_index == 0U,
                "Hospital no-treatment state did not preserve its empty source menu")) {
        std::cerr << hospital_medical_scripts.failure() << '\n';
        return 19;
    }
    medical_task = hospital_medical_scripts.complete_native_menu_input("back");
    if (!expect(medical_task.status == ScriptTaskStep::Status::completed &&
                    medical_task.result_id ==
                        std::optional<std::string>{"hospital-options"},
                "Hospital empty treatment screen did not return on B")) {
        std::cerr << hospital_medical_scripts.failure() << '\n';
        return 19;
    }
    return 0;
}
