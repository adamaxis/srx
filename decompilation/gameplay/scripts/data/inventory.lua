return {
    layouts = {
        player = {
            rows = 4, columns = 2,
            options = { empty_selectable = true },
        },
        shop_offers = {
            rows = 1, columns = 8,
            options = { empty_selectable = false },
        },
        magic = {
            rows = 2, columns = 7,
            options = { empty_selectable = false, wrap = true },
        },
    },
    directions = {
        up = { 0, -1, "rows" },
        down = { 0, 1, "rows" },
        left = { -1, 0, "columns" },
        right = { 1, 0, "columns" },
    },
    first_aid_kinds = {
        medical_kit = true, stim_patch = true, trauma_patch = true,
    },
    automatic_use_kinds = {
        fetish = true, passkey = true, smart_goggles = true,
        power_focus = true, spell_focus = true, talisman = true,
        spell_lock = true, totem = true,
    },
    tradeable_kinds = {
        firearm = true, grenade = true, medical_kit = true,
        stim_patch = true, trauma_patch = true, fetish = true,
        passkey = true, electronic_kit = true, smart_goggles = true,
        armor = true,
    },
}
