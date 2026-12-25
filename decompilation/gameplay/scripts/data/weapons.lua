-- data/weapons.lua: ONE record per weapon, merging every ROM table that describes weapons.
-- Sources (all [C]):
--   name, purchase base, magazine capacity, damage effect, and power rating : item record
--   0xD4540 + 0x30*(code-1); +0x25 is resolved through 0x166AD4 offline.
--   fire_sound / silenced_sound : 0x15318 / 0x15336, indexed by code-1 (fire_shot 0x1514E)
--   fire_mode, rounds_per_shot : 0x15154 + 0x38AC (three-round burst for codes 8..10); TN modifier at 0x556C6
--   trigger_behavior, attack_delay_scale : 0xACAE + 0xB39A + 0xABFC; held-A repeats after actor-derived delay
--   reload_delay_scale : 0x14226 helper mode translated to normal/double; 0xACAE later applies the shared delay
--   accepts (accessories)      : shop rules 0x5709E-0x57108 (pistols < 8: Smartgun/Silencer/Laser; others: no Silencer)
-- Source data is kept on each weapon record; gameplay/items.lua projects it into the live item API.
local E = require("enums")
local WeaponClass, Accessory, SoundId = E.WeaponClass, E.Accessory, E.SoundId

local PISTOL_ACCEPTS = { [Accessory.SMARTGUN] = true, [Accessory.SILENCER] = true, [Accessory.LASER_SIGHT] = true }
local OTHER_ACCEPTS = {
    [Accessory.SMARTGUN] = true, [Accessory.SOUND_SUPPRESSOR] = true,
    [Accessory.LASER_SIGHT] = true, [Accessory.GAS_VENT_2] = true, [Accessory.GAS_VENT_3] = true,
}

---@class Weapon
local Weapon = {}
Weapon.__index = Weapon
setmetatable(Weapon, { __call = function(_, t)
    local is_pistol = t.class == WeaponClass.LIGHT_PISTOL or t.class == WeaponClass.HEAVY_PISTOL
    local is_thrown = t.class == WeaponClass.THROWN
    t.automatic = t.automatic == true
    t.rounds_per_shot = t.rounds_per_shot or (t.automatic and 3 or 1)
    t.silenced_sound = t.silenced_sound or ((t.automatic or is_thrown) and SoundId.SHOT_SILENCED_SMG_OR_THROWN or SoundId.SHOT_SILENCED)
    t.accepts = t.accepts or (is_pistol and PISTOL_ACCEPTS or OTHER_ACCEPTS)
    if not is_thrown then
        t.fire_mode = t.fire_mode or (t.automatic and "three_round_burst" or "single_round")
        t.trigger_behavior = t.trigger_behavior or "repeat_while_held"
        t.attack_cadence = t.attack_cadence or "runner_attribute"
        t.attack_delay_scale = t.attack_delay_scale or (t.class == WeaponClass.SHOTGUN and "normal" or "half")
        t.reload_delay_scale = t.reload_delay_scale or "normal"
        t.source_action = t.source_action or { effect_value = t.damage_effect, difficulty = t.power_rating }
    end
    return setmetatable(t, Weapon)
end })

function Weapon:is_thrown() return self.class == WeaponClass.THROWN end
function Weapon:sound(silenced) return silenced and self.silenced_sound or self.fire_sound end
-- Target-number modifier from accessories (0x556C6) [C]
function Weapon:tn_modifier(accessory_bits, has_smartlink, has_goggles)
    local m = self.automatic and 3 or 0
    local function has(a) return (accessory_bits & (1 << a)) ~= 0 end
    if self.automatic then
        if has(Accessory.GAS_VENT_2) then m = m - 2 elseif has(Accessory.GAS_VENT_3) then m = m - 3 end
    end
    if has(Accessory.LASER_SIGHT) then m = m - 1 end
    if has(Accessory.SMARTGUN) then
        if has_smartlink then m = m - 2 elseif has_goggles then m = m - 1 end
    end
    return m
end
-- Accessory purchase check (0x57070-0x57108); returns ok, refusal text address [C]
function Weapon:can_fit(accessory, accessory_bits)
    if (accessory_bits & (1 << accessory)) ~= 0 then return false, 0x1AA6E4 end      -- already has it
    if not self.accepts[accessory] then
        return false, (accessory == Accessory.SILENCER) and 0x1AA683 or 0x1AA65C
    end
    if accessory == Accessory.LASER_SIGHT and (accessory_bits & (1 << Accessory.SMARTGUN)) ~= 0 then
        return false, 0x1AA6B2                                                        -- not needed on a smartgun
    end
    return true
end

local Records = {
    streetline = Weapon{ id = "streetline", name = "Streetline Special", class = WeaponClass.LIGHT_PISTOL, purchase_base = 100, magazine_capacity = 6, damage_effect = 1, power_rating = 4, fire_sound = SoundId.SHOT_LIGHT_PISTOL },
    model_101t = Weapon{ id = "model_101t", name = "Model 101T Light Pistol", class = WeaponClass.LIGHT_PISTOL, purchase_base = 350, magazine_capacity = 12, damage_effect = 1, power_rating = 6, fire_sound = SoundId.SHOT_LIGHT_PISTOL },
    american_l36 = Weapon{ id = "american_l36", name = "American L36 Light Pistol", class = WeaponClass.LIGHT_PISTOL, purchase_base = 300, magazine_capacity = 11, damage_effect = 1, power_rating = 6, fire_sound = SoundId.SHOT_LIGHT_PISTOL },
    security_500 = Weapon{ id = "security_500", name = "Security 500 Light Pistol", class = WeaponClass.LIGHT_PISTOL, purchase_base = 450, magazine_capacity = 25, damage_effect = 1, power_rating = 6, fire_sound = SoundId.SHOT_LIGHT_PISTOL },
    warhawk = Weapon{ id = "warhawk", name = "Warhawk Heavy Pistol", class = WeaponClass.HEAVY_PISTOL, purchase_base = 500, magazine_capacity = 6, damage_effect = 3, power_rating = 10, fire_sound = SoundId.SHOT_HEAVY_PISTOL, reload_delay_scale = "double" },
    max_power = Weapon{ id = "max_power", name = "Max-Power Heavy Pistol", class = WeaponClass.HEAVY_PISTOL, purchase_base = 450, magazine_capacity = 10, damage_effect = 3, power_rating = 9, fire_sound = SoundId.SHOT_HEAVY_PISTOL },
    predator = Weapon{ id = "predator", name = "Predator Heavy Pistol", class = WeaponClass.HEAVY_PISTOL, purchase_base = 450, magazine_capacity = 15, damage_effect = 3, power_rating = 9, fire_sound = SoundId.SHOT_HEAVY_PISTOL },
    ak_97 = Weapon{ id = "ak_97", name = "AK-97 SMG", class = WeaponClass.SMG, purchase_base = 1000, magazine_capacity = 30, damage_effect = 3, power_rating = 6, fire_sound = SoundId.SHOT_SMG_OR_THROWN, automatic = true },
    hk227_s = Weapon{ id = "hk227_s", name = "HK227-S SMG", class = WeaponClass.SMG, purchase_base = 1500, magazine_capacity = 28, damage_effect = 3, power_rating = 7, fire_sound = SoundId.SHOT_SMG_OR_THROWN, automatic = true },
    mach_22 = Weapon{ id = "mach_22", name = "Mach 22 SMG", class = WeaponClass.SMG, purchase_base = 800, magazine_capacity = 24, damage_effect = 3, power_rating = 6, fire_sound = SoundId.SHOT_SMG_OR_THROWN, automatic = true },
    allegiance = Weapon{ id = "allegiance", name = "Allegiance Shotgun", class = WeaponClass.SHOTGUN, purchase_base = 1400, magazine_capacity = 5, damage_effect = 6, power_rating = 10, fire_sound = SoundId.SHOT_SHOTGUN, reload_delay_scale = "double" },
    roomsweeper = Weapon{ id = "roomsweeper", name = "Roomsweeper Shotgun", class = WeaponClass.SHOTGUN, purchase_base = 1000, magazine_capacity = 8, damage_effect = 6, power_rating = 9, fire_sound = SoundId.SHOT_SHOTGUN, reload_delay_scale = "double" },
    frag = Weapon{ id = "frag", name = "Frag Grenade", class = WeaponClass.THROWN, purchase_base = 300, magazine_capacity = 6, damage_effect = 6, power_rating = 8, fire_sound = SoundId.SHOT_SMG_OR_THROWN },
    scatter = Weapon{ id = "scatter", name = "Scatter Grenade", class = WeaponClass.THROWN, purchase_base = 180, magazine_capacity = 6, damage_effect = 3, power_rating = 6, fire_sound = SoundId.SHOT_SMG_OR_THROWN },
    concussion = Weapon{ id = "concussion", name = "Concussion Grenade", class = WeaponClass.THROWN, purchase_base = 180, magazine_capacity = 6, damage_effect = 3, power_rating = 10, fire_sound = SoundId.SHOT_SMG_OR_THROWN },
}
local Weapons = {
    Weapon = Weapon,
    by_id = Records,
    catalog_order = {
        "streetline", "model_101t", "american_l36", "security_500",
        "warhawk", "max_power", "predator", "ak_97", "hk227_s",
        "mach_22", "allegiance", "roomsweeper", "frag", "scatter",
        "concussion",
    },
}
function Weapons.get(id) return Records[id] end
return Weapons
