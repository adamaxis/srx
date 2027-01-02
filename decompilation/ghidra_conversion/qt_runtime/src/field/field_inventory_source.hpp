#pragma once

#include "shadowrun_ghidra/session/runner_record_access_conversion.hpp"
#include "shadowrun_ghidra/entities/entity_combat_conversion.hpp"
#include "shadowrun_ghidra/menus/inventory_action_conversion.hpp"
#include "shadowrun_ghidra/menus/first_aid_conversion.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

enum class EquipmentMutation : std::uint8_t {
    no_change,
    equipped,
    unequipped,
    armor_equipped,
    armor_unequipped,
    rejected_item_action,
    invalid_selection,
};

enum class SelectedItemBranch : std::uint8_t {
    first_aid,
    automatic_use,
    weapon_or_gear,
    armor,
};

struct InventorySourceItemProfile {
    SelectedItemBranch branch;
    FirstAidItemEffect effect;
    FieldCombatActionKind combat_action;
    bool tradeable;
    bool sellable;
};

struct PublishedInventoryView {
    const std::array<std::uint8_t, 8>& item_codes;
    const std::array<std::uint8_t, 8>& item_phases;
    std::int8_t equipped_slot;
    std::uint8_t armor_index;
};

inline PublishedInventoryView published_inventory_view(
    const RunnerRecordFields& runner) {
    return {runner.inventory_item_codes, runner.inventory_phase_bytes,
            runner.equipped_inventory_slot, runner.equipped_armor_index};
}

inline void append_inventory_view(std::vector<std::int64_t>& arguments,
                                  const RunnerRecordFields& runner) {
    arguments.insert(arguments.end(), runner.inventory_item_codes.begin(),
                     runner.inventory_item_codes.end());
    arguments.insert(arguments.end(), runner.inventory_phase_bytes.begin(),
                     runner.inventory_phase_bytes.end());
    arguments.insert(
        arguments.end(), runner.inventory_newly_purchased_firearms.begin(),
        runner.inventory_newly_purchased_firearms.end());
}

inline std::optional<std::int8_t> inventory_source_first_empty_slot(
    scripting::GameScriptRuntime& scripts, const RunnerRecordFields& runner) {
    scripting::ScriptPersistentValue items;
    scripting::ScriptPersistentValue::Array values;
    for (const auto code : runner.inventory_item_codes) {
        scripting::ScriptPersistentValue value;
        value.value = static_cast<std::int64_t>(code);
        values.push_back(value);
    }
    items.value = values;
    const auto result = scripts.call_value(
        "menu.rules.inventory_source", "first_empty_slot", {items});
    if (!result.has_value()) return std::nullopt;
    if (std::holds_alternative<std::monostate>(result->value)) return -1;
    const auto* slot = std::get_if<std::int64_t>(&result->value);
    if (slot == nullptr || *slot < 1 ||
        static_cast<std::size_t>(*slot) > values.size()) {
        return std::nullopt;
    }
    return static_cast<std::int8_t>(*slot - 1);
}

inline void apply_inventory_source_view(
    RunnerRecordFields& runner,
    const std::array<std::uint8_t, 8>& item_codes,
    const std::array<std::uint8_t, 8>& item_phases,
    const std::array<std::uint8_t, 8>* purchase_flags = nullptr) {
    runner.inventory_item_codes = item_codes;
    runner.inventory_phase_bytes = item_phases;
    if (purchase_flags != nullptr) {
        runner.inventory_newly_purchased_firearms = *purchase_flags;
    }
    for (std::size_t slot = 0U; slot < item_codes.size(); ++slot) {
        if (item_codes[slot] == 0U) {
            runner.inventory_newly_purchased_firearms[slot] = 0U;
        }
    }
}

enum class InventorySourcePurchaseResult : std::uint8_t {
    purchased,
    insufficient_funds,
    inventory_full,
};

struct InventorySourceFieldProfile {
    std::uint8_t value;
    std::int8_t selected_slot;
};

enum class InventorySourceOfferStatus : std::uint8_t {
    unavailable,
    offered,
    ineligible,
};

struct InventorySourcePhoneOffer {
    InventorySourceOfferStatus status;
    std::array<std::uint32_t, 3> values;
};

inline std::optional<std::vector<std::int64_t>>
request_inventory_source_purchase(
    scripting::GameScriptRuntime& scripts, const RunnerRecordFields& runner,
    std::optional<std::uint32_t>& funds, const std::uint8_t item_code,
    const std::uint8_t phase, const std::uint32_t price) {
    std::vector<std::int64_t> arguments{
        item_code, phase, funds.value_or(0U), price, funds.has_value() ? 1 : 0};
    append_inventory_view(arguments, runner);
    return scripts.call_integers(
        "menu.rules.inventory_source", "purchase_item", arguments);
}

inline std::optional<InventorySourcePurchaseResult> apply_inventory_source_purchase(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    std::optional<std::uint32_t>& funds, std::uint8_t item_code,
    std::uint8_t phase, std::uint32_t price) {
    if (!funds.has_value()) return std::nullopt;
    const auto result = request_inventory_source_purchase(
        scripts, runner, funds, item_code, phase, price);
    if (!result.has_value() || result->empty()) return std::nullopt;
    if (result->size() == 1U && result->at(0U) == 2) {
        return InventorySourcePurchaseResult::insufficient_funds;
    }
    if (result->size() == 1U && result->at(0U) == 3) {
        return InventorySourcePurchaseResult::inventory_full;
    }
    if (result->size() != 26U || result->at(0U) != 1 ||
        price > *funds || result->at(1U) != *funds - price) {
        return std::nullopt;
    }
    std::array<std::array<std::uint8_t, 8>, 3> view{};
    for (std::size_t index = 0U; index < view[0].size(); ++index) {
        for (std::size_t field = 0U; field < view.size(); ++field) {
            const auto value = result->at(2U + field * view[0].size() + index);
            const auto maximum = field == 2U ? 1 : 0xFF;
            if (value < 0 || value > maximum) return std::nullopt;
            view[field][index] = static_cast<std::uint8_t>(value);
        }
    }
    apply_inventory_source_view(runner, view[0], view[1], &view[2]);
    *funds = static_cast<std::uint32_t>(result->at(1U));
    return InventorySourcePurchaseResult::purchased;
}

inline std::optional<InventorySourcePhoneOffer> inventory_source_phone_offer(
    scripting::GameScriptRuntime& scripts, std::string_view service_id,
    std::int8_t archetype_status) {
    scripting::ScriptPersistentValue id;
    id.value = std::string(service_id);
    scripting::ScriptPersistentValue status;
    status.value = static_cast<std::int64_t>(archetype_status);
    const auto value = scripts.call_value(
        "menu.rules.inventory_source", "vid_phone_supply_offer", {id, status});
    const auto* fields = value.has_value()
        ? std::get_if<scripting::ScriptPersistentValue::Array>(&value->value)
        : nullptr;
    if (fields == nullptr || fields->empty()) return std::nullopt;
    const auto* status_value =
        std::get_if<std::int64_t>(&fields->at(0U).value);
    if (status_value == nullptr) return std::nullopt;
    if (*status_value == 0) {
        return InventorySourcePhoneOffer{
            InventorySourceOfferStatus::unavailable, {}};
    }
    if (*status_value == 2) {
        return InventorySourcePhoneOffer{
            InventorySourceOfferStatus::ineligible, {}};
    }
    if (*status_value != 1 || fields->size() != 4U) return std::nullopt;
    InventorySourcePhoneOffer offer{InventorySourceOfferStatus::offered, {}};
    for (std::size_t index = 0U; index < offer.values.size(); ++index) {
        const auto* amount = std::get_if<std::int64_t>(
            &fields->at(index + 1U).value);
        if (amount == nullptr || *amount < 0 || *amount > 0xFFFFFFFFLL) {
            return std::nullopt;
        }
        offer.values[index] = static_cast<std::uint32_t>(*amount);
    }
    return offer;
}

std::optional<bool> consume_inventory_source_item(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    std::uint8_t item_code,
    std::optional<std::size_t> selected_slot = std::nullopt);

std::optional<InventorySourceFieldProfile> inspect_inventory_source_profile(
    scripting::GameScriptRuntime& scripts, const RunnerRecordFields& runner,
    std::string_view profile);

inline std::optional<bool> consume_inventory_source_profile(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    const std::string_view profile) {
    const auto selected = inspect_inventory_source_profile(
        scripts, runner, profile);
    if (!selected.has_value()) return std::nullopt;
    if (selected->selected_slot < 0) return false;
    const auto slot = static_cast<std::size_t>(selected->selected_slot);
    return consume_inventory_source_item(
        scripts, runner, runner.inventory_item_codes[slot], slot);
}

std::optional<bool> remove_inventory_source_item(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    std::size_t slot, bool discard, bool preview);

std::optional<bool> transfer_inventory_source_item(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& source,
    std::size_t source_slot, std::uint8_t item_code,
    RunnerRecordFields& destination, std::size_t destination_slot);

std::optional<InventorySourceItemProfile> inspect_inventory_source_item(
    scripting::GameScriptRuntime& scripts, std::uint8_t item_code,
    bool pending_medical);

std::optional<bool> can_trade_inventory_source_item(
    scripting::GameScriptRuntime& scripts, std::uint8_t item_code,
    bool selling = false);

std::optional<EquipmentMutation> toggle_inventory_source_equipment(
    scripting::GameScriptRuntime& scripts, RunnerRecordFields& runner,
    std::size_t selected_slot, std::uint8_t item_code);

} // namespace shadowrun::ghidra_conversion::qt_runtime
