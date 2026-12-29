-- Shop catalog: ROM shop rows as data. Row tables and selectors are cited
-- inline (0x56DC4 / 0x5794E item rows, 0x1AAF40 progression, 0x1AB060
-- Wire Masters). shop.lua owns the menu logic.
local M = {}
local AccessoryData = require("data.accessories")
local Accessory = require("enums").Accessory

-- ROM 0x1AB190 stores the supported MPCP capacities by model: 3, 4, 6, 8,
-- 10, and 12. Keep this as named game data, not a runtime ROM lookup.
local mpcp_capacity_by_model = {3, 4, 6, 8, 10, 12}
-- Named utility IDs keep shop rules independent of the Matrix record's
-- numeric slot order. The native adapter translates its typed rating record
-- to these IDs at the boundary. Values are source-derived from ROM 0xE2DF2.
local program_order = {
    "attack", "slow", "degrade", "rebound", "medic", "shield",
    "smoke", "mirrors", "sleaze", "deception", "relocate", "analyze",
}
local program_storage_by_id = {
    attack = 2, slow = 4, degrade = 4, rebound = 3,
    medic = 4, shield = 4, smoke = 2, mirrors = 3,
    sleaze = 3, deception = 2, relocate = 2, analyze = 3,
}
local program_display_name_by_id = {
    attack = "Attack", slow = "Slow", degrade = "Degrade",
    rebound = "Rebound", medic = "Medic", shield = "Shield",
    smoke = "Smoke", mirrors = "Mirrors", sleaze = "Sleaze",
    deception = "Deception", relocate = "Relocate", analyze = "Analyze",
}

local function signed_byte(value)
    value = value & 0xFF
    return value >= 0x80 and value - 0x100 or value
end

-- ROM 0x58394 chooses the next rating and 0x5787C calculates the price.
-- The host passes the typed deck record fields needed by this rule.
function M.cyberdeck_rating_upgrade_quote(stat, model, mpcp, persona)
    mpcp = mpcp & 0xFF
    if stat == "mpcp_repair" then
        local table_index = model + 1
        if table_index < 0 or table_index >= #mpcp_capacity_by_model then
            return {status = "source_boundary", current_rating = mpcp,
                    next_rating = 0, cost = 0}
        end
        local next_rating = mpcp_capacity_by_model[table_index + 1]
        if next_rating == mpcp then
            return {status = "mpcp_at_capacity", current_rating = mpcp,
                    next_rating = 0, cost = 0}
        end
        return {
            status = "available",
            current_rating = mpcp,
            next_rating = next_rating,
            cost = next_rating * next_rating * next_rating * 25,
        }
    end

    local persona_index
    local category_rate
    if stat == "body" then
        persona_index, category_rate = 1, 300
    elseif stat == "evasion" then
        persona_index, category_rate = 2, 300
    elseif stat == "masking" then
        persona_index, category_rate = 3, 200
    elseif stat == "sensors" then
        persona_index, category_rate = 4, 200
    else
        return {status = "source_boundary", current_rating = 0,
                next_rating = 0, cost = 0}
    end

    local current = persona[persona_index] & 0xFF
    -- CMP.B / BGT at 0x583CA..0x583D0 uses the signed-byte condition codes.
    if signed_byte(mpcp) <= signed_byte(current) then
        return {status = "persona_at_mpcp", current_rating = current,
                next_rating = 0, cost = 0}
    end

    local next_rating = (current + 1) & 0xFF
    return {
        status = "available",
        current_rating = current,
        next_rating = next_rating,
        cost = next_rating * next_rating * category_rate,
    }
end

-- ROM 0x5805C selects current+1, 0x19538 prices the target storage,
-- 0x19558 checks free storage, and 0x57A6E/0x57B04 apply the mode-6
-- Charisma adjustment. Host inputs are typed live deck and runner facts.
function M.cyberdeck_program_upgrade_quote(program_id, storage,
                                           ratings, data_files, charisma)
    local program_size = program_storage_by_id[program_id]
    if program_size == nil or type(ratings) ~= "table" or
       type(data_files) ~= "table" or
       #data_files ~= 5 or type(storage) ~= "number" or
       type(charisma) ~= "number" then
        return {status = "source_boundary", current_rating = 0,
                next_rating = 0, cost = 0, program_id = program_id}
    end

    local current_rating = ratings[program_id]
    if type(current_rating) ~= "number" or current_rating < 0 or
       current_rating > 0xFF then
        return {status = "source_boundary", current_rating = 0,
                next_rating = 0, cost = 0, program_id = program_id}
    end
    local next_rating = current_rating + 1
    if next_rating >= 9 then
        return {status = "program_at_maximum", current_rating = current_rating,
                next_rating = 0, cost = 0, program_id = program_id}
    end

    local used_storage = 0
    for _, id in ipairs(program_order) do
        local rating = ratings[id]
        if type(rating) ~= "number" or rating < 0 or rating > 0xFF then
            return {status = "source_boundary", current_rating = current_rating,
                    next_rating = 0, cost = 0, program_id = program_id}
        end
        used_storage = used_storage +
            program_storage_by_id[id] * rating * rating
    end
    for _, file in ipairs(data_files) do
        if type(file) ~= "table" or type(file.size) ~= "number" or
           file.size < 0 or file.size > 0xFFFF then
            return {status = "source_boundary", current_rating = current_rating,
                    next_rating = 0, cost = 0, program_id = program_id}
        end
        used_storage = used_storage + file.size
    end
    if storage - used_storage < program_size then
        return {status = "insufficient_storage", current_rating = current_rating,
                next_rating = 0, cost = 0, program_id = program_id}
    end

    local current_program_size = program_size * current_rating * current_rating
    local free_storage = storage - used_storage
    local storage_summary = string.format(
        "Size %d Mp   Deck Stg    %d Mp", current_program_size, free_storage)
    local base_cost = program_size * next_rating * next_rating * 30
    local charisma_discount_steps = math.max(charisma - 2, 0)
    charisma_discount_steps = math.min(charisma_discount_steps, 10)
    local cost = base_cost - (base_cost // 32) * charisma_discount_steps
    return {status = "available", current_rating = current_rating,
            next_rating = next_rating, cost = cost,
            program_id = program_id,
            storage_summary = storage_summary}
end

function M.service_title(id)
    return "shop.service.option." .. id
end

function M.action_heading(id)
    return "shop.action_heading.option." .. id
end
local service_title, action_heading = M.service_title, M.action_heading


local function offer(kind, value, quantity)
    return {
        type = kind,
        value = value or 0,
        quantity = quantity or 0,
    }
end

local function progression_offer(action_code, source_metadata, base_cost)
    return {
        action_code = action_code,
        source_metadata = source_metadata,
        base_cost = base_cost,
    }
end

local function equipment_upgrade_offer(category, label_id, selection_id,
                                       description_id, base_cost)
    return {
        category = category,
        label_key = "cyberware.text.option." .. label_id,
        selected_name_key = "shop.cyberware.selection_name." .. selection_id,
        description_key = "shop.cyberware.description." .. description_id,
        base_cost = base_cost,
    }
end

local function weapon_accessory_offer(id, text_id)
    local accessory = assert(AccessoryData.by_id[id])
    local text_key = "shop.weapon_accessory." .. text_id
    return {
        category = id,
        label_key = text_key,
        selected_name_key = text_key,
        description_key = text_key,
        base_cost = accessory:base_price(1),
    }
end

local function group(id, first_title_key, second_title_key, offers,
                     progression_offers, equipment_upgrade_offers,
                     cyberdeck_model_offers,
                     cyberdeck_stat_upgrade_offers,
                     cyberdeck_rating_upgrade_offers)
    return {
        id = id,
        title_keys = { first_title_key, second_title_key },
        offers = offers or {},
        progression_offers = progression_offers or {},
        equipment_upgrade_offers = equipment_upgrade_offers or {},
        cyberdeck_model_offers = cyberdeck_model_offers or {},
        cyberdeck_stat_upgrade_offers =
            cyberdeck_stat_upgrade_offers or {},
        cyberdeck_rating_upgrade_offers =
            cyberdeck_rating_upgrade_offers or {},
    }
end

local function program_rating_offer(id)
    return {
        stat = "program",
        program_id = id,
        display_name = program_display_name_by_id[id],
        description_key = "shop.cyberdeck.program.description." .. id,
    }
end

local function field_shop_text_keys()
    return {
        universal_clips_title = "shop.universal_clips.title",
        universal_clips_description = "shop.universal_clips.description",
        transaction_prompt = "shop.transaction.prompt",
        no_inventory_slot = "shop.transaction.no_inventory_slot",
        insufficient_funds = "shop.transaction.insufficient_funds",
        special_action_limit = "shop.transaction.special_action_limit",
        protected_sale = "shop.transaction.protected_sale",
        sale_quote_heading = "shop.transaction.sale_quote_heading",
        purchase_price_heading = "shop.transaction.purchase_price_heading",
        progression_training_unavailable = "shop.progression.training_unavailable",
        progression_maximum_level = "shop.progression.maximum_level",
        progression_cost_heading = "shop.progression.cost_heading",
        progression_level_label = "shop.progression.level_label",
        cyberware_already_owned = "shop.cyberware.already_owned",
        cyberware_spurs_conflict = "shop.cyberware.spurs_conflict",
        cyberware_insufficient_essence =
            "shop.cyberware.insufficient_essence",
        cyberware_purchase_heading = "shop.cyberware.purchase_heading",
        cyberware_essence_heading = "shop.cyberware.essence_heading",
        cyberware_essence_cost_heading =
            "shop.cyberware.essence_cost_heading",
        cyberdeck_model_unavailable =
            "shop.cyberdeck.model_unavailable",
        cyberdeck_upgrade_mpcp_maximum =
            "shop.cyberdeck.upgrade.maximum_mpcp",
        cyberdeck_response_maximum =
            "shop.cyberdeck.upgrade.maximum_response",
        cyberdeck_persona_mpcp_maximum =
            "shop.cyberdeck.persona.maximum_mpcp",
        cyberdeck_persona_attribute_maximum =
            "shop.cyberdeck.persona.maximum_attribute",
        cyberdeck_rating_cost_heading =
            "shop.cyberdeck.persona.rating_cost_heading",
        cyberdeck_program_maximum =
            "shop.cyberdeck.program.maximum",
        cyberdeck_program_insufficient_storage =
            "shop.cyberdeck.program.insufficient_storage",
    }
end

local function field_action_groups(weapons, armor, equipment)
    return {
        group("weapons", action_heading("ares_weapons_display"),
              action_heading("ares_weapons_available"), weapons),
        group("armor", action_heading("ares_armor_display"),
              action_heading("ares_armor_available"), armor),
        group("other_items", action_heading("ares_other_items_display"),
              action_heading("ares_other_items_equipment"), equipment),
        group("source_action_3",
              action_heading("ares_weapon_accessories_display"),
              action_heading("ares_weapon_accessories_accessories"), {}, {}, {
                  weapon_accessory_offer(Accessory.SMARTGUN,
                                         "smartgun_system"),
                  weapon_accessory_offer(Accessory.SILENCER, "silencer"),
                  weapon_accessory_offer(Accessory.SOUND_SUPPRESSOR,
                                         "sound_suppressor"),
                  weapon_accessory_offer(Accessory.LASER_SIGHT,
                                         "laser_sight"),
                  weapon_accessory_offer(Accessory.GAS_VENT_2, "gas_vent_2"),
                  weapon_accessory_offer(Accessory.GAS_VENT_3, "gas_vent_3"),
              }),
        group("source_action_4",
              action_heading("ares_firearm_accessories_select"),
              action_heading("ares_firearm_accessories_to_accessorize")),
        group("sell", action_heading("ares_sell_item_from"),
              action_heading("ares_sell_inventory")),
    }
end

local function magic_field_shop_groups(spells, items, foci)
    return {
        group("magic_spells", action_heading("magic_spells_display"),
              action_heading("magic_spells"), {}, spells),
        group("magic_items", action_heading("magic_items_display"),
              action_heading("magic_items"), items),
        group("magic_foci", action_heading("magic_foci_display"),
              action_heading("magic_foci"), foci),
        group("sell", action_heading("sell_item_from_secondary"),
              action_heading("sell_inventory_secondary")),
    }
end

M.catalog = {
    weapons_world = {
        menu_mode = 0,
        menu_result = -1,
        title_key = service_title("weapons_world"),
        text_keys = field_shop_text_keys(),
        -- The mode-0 rows are at 0x1AAC86 (Weapons), 0x1AADBF
        -- (Armor), and 0x1AAD77 (Equipment), selected by ROM 0x56DC4.
        groups = field_action_groups({
            offer(0x03, 0x00, 0x0F),
            offer(0x04, 0x00, 0x0B),
            offer(0x05, 0x00, 0x0E),
            offer(0x06, 0x00, 0x0C),
            offer(0x0B, 0x00, 0x0F),
            offer(0x0E, 0x06, 0x00),
        }, {
            offer(0x2B),
            offer(0x2C),
        }, {
            offer(0x45, 0x00, 0x28),
            offer(0x0F, 0x06, 0x14),
            offer(0x11, 0x04, 0x00),
            offer(0x10, 0x04, 0x00),
        }),
    },
    merlins_lore = {
        menu_mode = 5,
        menu_result = 0,
        title_key = service_title("merlins_lore"),
        text_keys = field_shop_text_keys(),
        -- ROM mode 5 selects progression rows at 0x1AAF80 and item rows at
        -- 0x1AAF28/0x1AAEE0. Result zero selects headings at 0x1AAAA7.
        groups = magic_field_shop_groups({
            progression_offer(0x07, 0x06, 1000),
            progression_offer(0x08, 0x06, 1000),
            progression_offer(0x09, 0x06, 1000),
            progression_offer(0x06, 0x06, 1000),
            progression_offer(0x0A, 0x06, 1000),
            progression_offer(0x0B, 0x06, 1000),
        }, {
            offer(0x12, 0x0A, 0x0D),
            offer(0x26, 0x04, 0x1E),
            offer(0x27, 0x03, 0x14),
            offer(0x27, 0x04, 0x20),
        }, {
            offer(0x25, 0x03, 0x12),
            offer(0x1D, 0x02, 0x00),
            offer(0x21, 0x02, 0x00),
            offer(0x21, 0x04, 0x20),
            offer(0x22, 0x02, 0x00),
            offer(0x22, 0x03, 0x16),
        }),
    },
    ares_weapon_emporium = {
        menu_mode = 1,
        menu_result = -1,
        title_key = service_title("ares_weapon_emporium"),
        text_keys = field_shop_text_keys(),
        -- ROM 0x587DA renders mode-1 rows from 0x1AAC86 (cursor 0), 0x1AADBF
        -- (cursor 1), or 0x1AAD77 (cursor 2); 0x56DC4 dispatches the chosen
        -- action. The title rows at 0x1AA8AF label them Weapons, Armor, and
        -- Equipment.
        groups = field_action_groups({
                offer(0x01),
                offer(0x02),
                offer(0x06, 0x00, 0x0F),
                offer(0x04),
                offer(0x05, 0x00, 0x0D),
                offer(0x0D, 0x06, 0x14),
                offer(0x0E, 0x06),
            }, {
                offer(0x2E),
                offer(0x2D, 0x00, 0x0C),
            }, {
                offer(0x45, 0x00, 0x19),
                offer(0x0F, 0x06),
                offer(0x10, 0x04, 0x07),
                offer(0x11, 0x04, 0x07),
            }),
    },
    medicine_lodge = {
        menu_mode = 3,
        menu_result = 0,
        title_key = service_title("medicine_lodge"),
        text_keys = field_shop_text_keys(),
        -- Result zero selects the four ROM heading pairs at 0x1AAAA7.
        -- Group zero is the mode-three spell progression list at 0x1AAF40.
        -- Groups one and two are three-byte item offers from 0x1AAEF8 and
        -- 0x1AAEB0; their raw bytes stay separate from spell progression.
        groups = magic_field_shop_groups({
            progression_offer(0x03, 0x06, 1000),
            progression_offer(0x04, 0x06, 1000),
            progression_offer(0x0C, 0x06, 1000),
            progression_offer(0x05, 0x06, 1000),
            progression_offer(0x0B, 0x06, 1000),
        }, {
                offer(0x12, 0x0A, 0x00),
                offer(0x26, 0x04, 0x14),
        }, {
                offer(0x1B, 0x02, 0x00),
                offer(0x1B, 0x03, 0x14),
                offer(0x1C, 0x02, 0x00),
                offer(0x1C, 0x03, 0x14),
                offer(0x24, 0x02, 0x00), -- Heal Wounds focus, 0x1AAEBC [C]
                offer(0x24, 0x03, 0x14),
        }),
    },
    wire_masters = {
        menu_mode = 7,
        menu_result = 1,
        title_key = service_title("wire_masters"),
        text_keys = field_shop_text_keys(),
        -- The selected category resolves into a cyberware flag at +0x90.
        -- Prices are the eight 32-bit rows at 0x1AB060 + category * 4;
        -- essence thresholds are the target-bit-indexed bytes at 0x1AA8A0.
        equipment_upgrade_meter_thresholds = {
            2, 2, 1, 2, 5, 10, 10, 10,
            10, 5, 5, 5, 20, 10, 20, 32,
        },
        groups = {
            group("cyberware", service_title("wire_masters"),
                  service_title("wire_masters"), {}, {}, {
                equipment_upgrade_offer(0, "datajack", "datajack",
                                        "datajack", 500),
                equipment_upgrade_offer(1, "cyber_eyes", "cyber_eyes",
                                        "cyber_eyes", 3000),
                equipment_upgrade_offer(2, "hand_razors", "hand_razors",
                                        "hand_razors", 1500),
                equipment_upgrade_offer(3, "spurs", "spurs", "spurs",
                                        4000),
                equipment_upgrade_offer(4, "smartlink", "smartlink",
                                        "smartlink", 1500),
                equipment_upgrade_offer(5, "muscle_replace_1",
                                        "muscle_replacement", "muscle_replace",
                                        10000),
                equipment_upgrade_offer(6, "dermal_plating_1",
                                        "dermal_plating", "dermal_plating",
                                        3000),
                equipment_upgrade_offer(7, "wired_reflexes_1",
                                        "wired_reflexes", "wired_reflexes",
                                        20000),
            }),
        },
    },
    microtronics = {
        menu_mode = 6,
        menu_result = 2,
        title_key = service_title("microtronics"),
        text_keys = field_shop_text_keys(),
        -- ROM 0x57412..0x57518 checks and applies the three 14-byte
        -- cyberdeck model records at 0x1AB196. The typed fields below retain
        -- each model's price and target properties without exposing ROM rows.
        groups = {
            -- ROM 0x1AB276 groups 0..2 list first-byte program IDs at a
            -- two-byte stride: Attack/Slow; Medic/Shield/Mirrors; Sleaze/Analyze.
            group("combat_utilities", action_heading("combat_utilities_display"),
                  action_heading("combat_utilities"), {}, {}, {}, {}, {}, {
                program_rating_offer("attack"),
                program_rating_offer("slow"),
            }),
            group("defense_utilities", action_heading("defense_utilities_display"),
                  action_heading("defense_utilities"), {}, {}, {}, {}, {}, {
                program_rating_offer("medic"),
                program_rating_offer("shield"),
                program_rating_offer("mirrors"),
            }),
            group("mask_sense_utilities",
                  action_heading("mask_sense_utilities_display"),
                  action_heading("mask_sense_utilities"), {}, {}, {}, {}, {}, {
                program_rating_offer("sleaze"),
                program_rating_offer("analyze"),
            }),
            group("cyberdecks", action_heading("cyberdecks_display"),
                  action_heading("cyberdecks"), {}, {}, {}, {
                {model_index = 0, cost = 5000, mpcp = 4, hardening = 1,
                 memory_megapulses = 50, storage_megapulses = 100,
                 load_io_speed = 20, response = 0},
                {model_index = 1, cost = 25000, mpcp = 6, hardening = 2,
                 memory_megapulses = 100, storage_megapulses = 500,
                 load_io_speed = 20, response = 1},
                {model_index = 2, cost = 60000, mpcp = 8, hardening = 3,
                 memory_megapulses = 200, storage_megapulses = 500,
                 load_io_speed = 50, response = 1},
            }),
            group("cyberdeck_upgrades",
                  action_heading("cyberdeck_upgrades_display"),
                  action_heading("cyberdeck_upgrades"), {}, {}, {}, {}, {
                {stat = "memory_megapulses", cost = 500,
                 label_key = "shop.cyberdeck.upgrade.memory"},
                {stat = "storage_megapulses", cost = 100,
                 label_key = "shop.cyberdeck.upgrade.storage"},
                {stat = "load_io_speed", cost = 650,
                 label_key = "shop.cyberdeck.upgrade.load_io"},
                {stat = "response", cost = 5000,
                 label_key = "shop.cyberdeck.upgrade.response"},
            }),
            group("cyberdeck_upgrades_second",
                  action_heading("cyberdeck_upgrades_second_display"),
                  action_heading("cyberdeck_upgrades_second"),
                  {}, {}, {}, {}, {}, {
                {stat = "mpcp_repair",
                 label_key = "shop.cyberdeck.persona.mpcp_repair",
                 description_key = "shop.cyberdeck.persona.mpcp_repair_description"},
                {stat = "body", label_key = "shop.cyberdeck.persona.body",
                 description_key = "shop.cyberdeck.persona.body_description"},
                {stat = "evasion", label_key = "shop.cyberdeck.persona.evasion",
                 description_key = "shop.cyberdeck.persona.evasion_description"},
                {stat = "masking", label_key = "shop.cyberdeck.persona.masking",
                 description_key = "shop.cyberdeck.persona.masking_description"},
                {stat = "sensors", label_key = "shop.cyberdeck.persona.sensors",
                 description_key = "shop.cyberdeck.persona.sensors_description"},
            }),
        },
    },
}

-- ROM 0x1F84E / 0x1FA20 / 0x1F97C select Seattle (0x0B), Council
-- Island (0x0A), and Little Chiba (0x08) text roots. The shared 0x56AC0
-- mode-1 service uses the same stock as Wire-Masters (0x1FBA2), with the
-- active root's title.
local wire_masters_cyberware = M.catalog.wire_masters
local source_cyberware_group = wire_masters_cyberware.groups[1]
local function hospital_cyberware_catalog(title_key)
    return {
        menu_mode = wire_masters_cyberware.menu_mode,
        menu_result = wire_masters_cyberware.menu_result,
        title_key = title_key,
        text_keys = wire_masters_cyberware.text_keys,
        equipment_upgrade_meter_thresholds =
            wire_masters_cyberware.equipment_upgrade_meter_thresholds,
        groups = {
            group(source_cyberware_group.id, title_key, title_key, {}, {},
                  source_cyberware_group.equipment_upgrade_offers),
        },
    }
end
M.catalog.little_chiba_cyberware = hospital_cyberware_catalog(
    "shop.service.option.little_chiba")
M.catalog.council_island_hospital_cyberware = hospital_cyberware_catalog(
    "shop.service.option.council_island_hospital")
M.catalog.seattle_general_hospital_cyberware = hospital_cyberware_catalog(
    "shop.service.option.seattle_general_hospital")

return M
