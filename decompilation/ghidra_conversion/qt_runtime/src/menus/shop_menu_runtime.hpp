#pragma once

#include "shadowrun_ghidra/field/field_action_application_conversion.hpp"
#include "shadowrun_ghidra/field/field_action_removal_conversion.hpp"
#include "shadowrun_ghidra/field/field_mode_service_loop_conversion.hpp"
#include "shadowrun_ghidra/menus/menu_confirmation_conversion.hpp"
#include "shadowrun_ghidra/cyberspace/cyberdeck_record.hpp"
#include "shadowrun_ghidra/scripting/game_script_runtime.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace shadowrun::ghidra_conversion::qt_runtime {

enum class ShopId : std::uint8_t {
    field_store,
    medicine_lodge,
    wire_masters,
    microtronics,
};

enum class ShopActionGroup : std::int8_t {
    // These values are the source action indices in FFF0B8. ROM 0x56DC4
    // dispatches 0 to weapons, 1 to armor, and 2 to equipment/other items.
    weapons = 0,
    armor = 1,
    other_items = 2,
    source_action_3 = 3,
    source_action_4 = 4,
    sell = 5,
    magic_spells = 6,
    magic_items = 7,
    magic_foci = 8,
    cyberware = 9,
    cyberdecks = 10,
    cyberdeck_upgrades = 11,
    cyberdeck_upgrades_second = 12,
    microtronics_combat_utilities = 13,
    microtronics_defense_utilities = 14,
    microtronics_mask_sense_utilities = 15,
};

struct ShopActionRequest {
    ShopActionGroup group = ShopActionGroup::weapons;
    std::uint8_t cursor = 0;
    std::optional<FieldActionCostRecord> offer;
    std::optional<scripting::ScriptShopProgressionOffer> progression_offer;
    std::optional<scripting::ScriptShopEquipmentUpgradeOffer>
        equipment_upgrade_offer;
    std::optional<scripting::ScriptShopCyberdeckModelOffer>
        cyberdeck_model_offer;
    std::optional<scripting::ScriptShopCyberdeckStatUpgradeOffer>
        cyberdeck_stat_upgrade_offer;
    std::optional<scripting::ScriptShopCyberdeckRatingUpgradeOffer>
        cyberdeck_rating_upgrade_offer;
};

struct ShopSaleOutcome {
    enum class Result : std::uint8_t {
        removed,
        empty_slot,
        protected_action,
        cancelled,
        missing_item_record,
    } result = Result::empty_slot;
    std::uint32_t quoted_refund = 0;
};

enum class ShopTransactionMessage : std::uint8_t {
    none,
    no_inventory_slot,
    insufficient_funds,
    special_action_limit,
    protected_sale,
    training_unavailable,
    cyberware_already_owned,
    cyberware_spurs_conflict,
    cyberware_insufficient_essence,
    cyberdeck_model_unavailable,
    cyberdeck_upgrade_mpcp_maximum,
    cyberdeck_response_maximum,
    cyberdeck_persona_mpcp_maximum,
    cyberdeck_persona_attribute_maximum,
    cyberdeck_program_maximum,
    cyberdeck_program_insufficient_storage,
};

enum class ShopTransactionEvent : std::uint8_t {
    no_change,
    confirmation_opened,
    confirmation_moved,
    purchase_applied,
    sale_applied,
    equipment_upgrade_confirmed,
    cyberdeck_model_upgrade_confirmed,
    cyberdeck_stat_upgrade_confirmed,
    cyberdeck_rating_upgrade_confirmed,
    cancelled,
    message_shown,
    message_dismissed,
    action_ignored,
    unresolved,
};

enum class ShopMenuEvent : std::uint8_t {
    no_change,
    selection_moved,
    panel_changed,
    tab_selected,
    purchase_selected,
    sale_selected,
    offer_unavailable,
    progression_selected,
    equipment_upgrade_selected,
    weapon_accessory_selected,
    cyberdeck_model_selected,
    cyberdeck_stat_upgrade_selected,
    cyberdeck_rating_upgrade_selected,
    source_action_boundary,
    active_runner_change_requested,
    returned_to_field,
};

// Native adapter for the Lua-owned source 0x56AC0 field service state. It
// exposes the latest typed snapshot to the presenter and owns only host-side
// transaction application state.
class ShopMenuController final {
public:
    bool open(ShopId shop,
              const scripting::ScriptShopDefinition& definition,
              const std::array<std::string, 2>& confirmation_choice_ids);
    void close() noexcept;
    void finish_action() noexcept;

    std::optional<ShopMenuEvent> apply_script_snapshot(
        const scripting::ScriptShopMenuSnapshot& snapshot);

    bool is_open() const noexcept { return open_; }
    ShopId shop() const noexcept { return shop_; }
    std::uint8_t menu_mode() const noexcept { return menu_mode_; }
    std::int8_t menu_result() const noexcept {
        return source_state_.action_selection.menu_result;
    }
    const FieldModeServiceState& source_state() const noexcept {
        return source_state_;
    }
    bool offers_panel_active() const noexcept {
        return source_state_.action_selection.action_panel != 0;
    }
    bool transaction_confirmation_open() const noexcept {
        return transaction_confirmation_open_;
    }
    bool transaction_waiting_for_event() const noexcept {
        return transaction_waiting_for_event_;
    }
    const MenuConfirmationState& transaction_confirmation() const noexcept {
        return transaction_confirmation_;
    }
    ShopTransactionMessage transaction_message() const noexcept {
        return transaction_message_;
    }
    std::uint32_t transaction_amount() const noexcept {
        return transaction_amount_;
    }
    FieldActionApplicationResult last_purchase_result() const noexcept {
        return last_purchase_result_;
    }
    const ShopSaleOutcome& last_sale_outcome() const noexcept {
        return last_sale_outcome_;
    }
    ShopActionGroup selected_group() const noexcept;
    std::size_t selected_group_index() const noexcept;
    ShopActionGroup displayed_offer_group() const noexcept {
        return displayed_offer_group_;
    }
    std::size_t displayed_offer_group_index() const noexcept;
    std::string_view selected_group_id() const noexcept;
    std::string_view displayed_offer_group_id() const noexcept;
    std::uint8_t selected_cursor() const noexcept {
        return static_cast<std::uint8_t>(
            source_state_.action_selection.action_cursor);
    }
    const std::optional<ShopActionRequest>& pending_action() const noexcept {
        return pending_action_;
    }

    std::size_t offer_count(ShopActionGroup group) const noexcept;
    std::optional<FieldActionCostRecord> offer(
        ShopActionGroup group, std::size_t index) const noexcept;
    std::size_t progression_offer_count(ShopActionGroup group) const noexcept;
    std::optional<scripting::ScriptShopProgressionOffer> progression_offer(
        ShopActionGroup group, std::size_t index) const noexcept;
    std::size_t equipment_upgrade_offer_count(
        ShopActionGroup group) const noexcept;
    std::optional<scripting::ScriptShopEquipmentUpgradeOffer>
    equipment_upgrade_offer(ShopActionGroup group,
                            std::size_t index) const noexcept;
    std::size_t cyberdeck_model_offer_count(
        ShopActionGroup group) const noexcept;
    std::optional<scripting::ScriptShopCyberdeckModelOffer>
    cyberdeck_model_offer(ShopActionGroup group,
                          std::size_t index) const noexcept;
    std::size_t cyberdeck_stat_upgrade_offer_count(
        ShopActionGroup group) const noexcept;
    std::optional<scripting::ScriptShopCyberdeckStatUpgradeOffer>
    cyberdeck_stat_upgrade_offer(ShopActionGroup group,
                                 std::size_t index) const noexcept;
    std::size_t cyberdeck_rating_upgrade_offer_count(
        ShopActionGroup group) const noexcept;
    std::optional<scripting::ScriptShopCyberdeckRatingUpgradeOffer>
    cyberdeck_rating_upgrade_offer(ShopActionGroup group,
                                   std::size_t index) const noexcept;

    ShopTransactionEvent begin_purchase(
        const FieldActionCostRecord& selected_offer,
        const FieldActionCostContext& cost_context,
        FieldActionPurchaseState& state,
        const FieldActionBaseCostLookup& base_cost_lookup = {});
    ShopTransactionEvent begin_sale(
        const FieldActionCostContext& cost_context,
        RunnerActionRemovalState& state,
        const FieldActionBaseCostLookup& resale_base_lookup = {});
    ShopTransactionEvent begin_equipment_upgrade_confirmation(
        std::uint32_t cost);
    ShopTransactionEvent begin_cyberdeck_model_upgrade_confirmation(
        std::uint32_t cost);
    ShopTransactionEvent begin_cyberdeck_stat_upgrade_confirmation(
        std::uint32_t cost);
    ShopTransactionEvent begin_cyberdeck_rating_upgrade_confirmation(
        std::uint32_t cost);
    ShopTransactionEvent advance_transaction(
        std::uint16_t controller_events,
        const FieldActionCostContext& cost_context,
        FieldActionPurchaseState& purchase_state,
        RunnerActionRemovalState& sale_state,
        const FieldActionBaseCostLookup& purchase_base_lookup = {},
        const FieldActionBaseCostLookup& resale_base_lookup = {});
    void show_transaction_message(ShopTransactionMessage message) noexcept;
    void clear_pending_action() noexcept;

private:
    enum class TransactionKind : std::uint8_t {
        none,
        purchase,
        sale,
        equipment_upgrade,
        cyberdeck_model_upgrade,
        cyberdeck_stat_upgrade,
        cyberdeck_rating_upgrade,
    };
    void reset_transaction() noexcept;

    ShopId shop_ = ShopId::field_store;
    std::string definition_id_;
    std::uint8_t menu_mode_ = 0;
    std::size_t group_count_ = 0U;
    FieldModeServiceState source_state_{};
    std::optional<ShopActionRequest> pending_action_;
    std::array<std::string, 6> group_ids_{};
    ShopActionGroup displayed_offer_group_ = ShopActionGroup::weapons;
    std::size_t displayed_offer_group_source_index_ = 0U;
    std::array<std::string, 2> confirmation_choice_ids_{};
    std::array<std::vector<FieldActionCostRecord>, 6> offer_groups_{};
    std::array<std::vector<scripting::ScriptShopProgressionOffer>, 6>
        progression_offer_groups_{};
    std::array<std::vector<scripting::ScriptShopEquipmentUpgradeOffer>, 6>
        equipment_upgrade_offer_groups_{};
    std::array<std::vector<scripting::ScriptShopCyberdeckModelOffer>, 6>
        cyberdeck_model_offer_groups_{};
    std::array<std::vector<scripting::ScriptShopCyberdeckStatUpgradeOffer>, 6>
        cyberdeck_stat_upgrade_offer_groups_{};
    std::array<std::vector<scripting::ScriptShopCyberdeckRatingUpgradeOffer>, 6>
        cyberdeck_rating_upgrade_offer_groups_{};
    MenuConfirmationState transaction_confirmation_{};
    TransactionKind transaction_kind_ = TransactionKind::none;
    ShopTransactionMessage transaction_message_ = ShopTransactionMessage::none;
    FieldActionApplicationResult last_purchase_result_ =
        FieldActionApplicationResult::cancelled;
    ShopSaleOutcome last_sale_outcome_{};
    std::uint32_t transaction_amount_ = 0U;
    bool transaction_confirmation_open_ = false;
    bool transaction_waiting_for_event_ = false;
    bool open_ = false;
};

struct FieldCyberdeckModelUpgradeState {
    CyberdeckRecord deck;
    std::uint32_t funds = 0U;
};

using FieldCyberdeckUpgradeState = FieldCyberdeckModelUpgradeState;

enum class FieldCyberdeckModelUpgradeResult : std::uint8_t {
    confirmation_required,
    applied,
    model_unavailable,
    insufficient_funds,
    state_unavailable,
};

// ROM 0x5742E..0x57518: require a lower model index, debit the table price,
// replace the model fields, and preserve larger existing memory/storage.
FieldCyberdeckModelUpgradeResult apply_field_cyberdeck_model_upgrade(
    const scripting::ScriptShopCyberdeckModelOffer& offer,
    FieldCyberdeckModelUpgradeState& state, bool confirmed);

enum class FieldCyberdeckStatUpgradeResult : std::uint8_t {
    confirmation_required,
    applied,
    mpcp_maximum,
    response_maximum,
    insufficient_funds,
    state_unavailable,
};

std::uint8_t field_cyberdeck_stat_upgrade_increment(
    scripting::ScriptShopCyberdeckUpgradeStat stat) noexcept;

// ROM 0x5766A. Limits are read from the live deck's MPCP and selected
// statistic; accepted purchases apply the four source increments.
FieldCyberdeckStatUpgradeResult apply_field_cyberdeck_stat_upgrade(
    const scripting::ScriptShopCyberdeckStatUpgradeOffer& offer,
    FieldCyberdeckUpgradeState& state, bool confirmed);

enum class FieldCyberdeckRatingUpgradeResult : std::uint8_t {
    confirmation_required,
    applied,
    insufficient_funds,
    state_unavailable,
};

// Lua calculates the source-derived target and cost; the host commits that
// typed quote to the active deck and wallet after confirmation.
FieldCyberdeckRatingUpgradeResult apply_field_cyberdeck_rating_upgrade(
    const scripting::ScriptShopCyberdeckRatingUpgradeQuote& quote,
    FieldCyberdeckUpgradeState& state, bool confirmed);

// Transactions reuse the same typed source conversions as the field action
// menu. The caller supplies the owning session state and controls when a
// pending confirmation is accepted.
class ShopTransactionService final {
public:
    FieldActionApplicationResult purchase(
        const FieldActionCostRecord& offer,
        const FieldActionCostContext& cost_context,
        FieldActionPurchaseState& state,
        bool confirmed,
        const FieldActionBaseCostLookup& base_cost_lookup = {}) const;

    ShopSaleOutcome sell(
        const FieldActionCostContext& cost_context,
        RunnerActionRemovalState& state,
        bool confirmed,
        const FieldActionBaseCostLookup& resale_base_lookup = {}) const;

    static std::optional<std::uint32_t> quote_sale(
        std::uint8_t item_code,
        const FieldActionCostContext& cost_context,
        const FieldActionBaseCostLookup& resale_base_lookup = {});
};

} // namespace shadowrun::ghidra_conversion::qt_runtime
