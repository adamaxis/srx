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
}
