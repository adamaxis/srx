local Mode = require("enums").MatrixWorldEffectMode
return {
    source = "ROM 0x1A9CE/0x1AA10; GPGX t_hop1, t_ic0..6, t_kill sprite/pattern traces",
    confidence = "confirmed", reveal_delay_frames = 1, win_derez = {
        first_scanline = 81, last_scanline = 175, band_rows = 32,
        rows_per_mask_depth = 4,
        dive_frames = 154, wipe_frames = 1,
        mask_banks = {
            "00", "0102040810204080",
            "030506090A0C1112141821222428304142444850608182848890A0C0",
            "070B0D0E131516191A1C232526292A2C31323438434546494A4C515254586162646870838586898A8C91929498A1A2A4A8B0C1C2C4C8D0E0",
            "0F171B1D1E272B2D2E333536393A3C474B4D4E535556595A5C636566696A6C71727478878B8D8E939596999A9CA3A5A6A9AAACB1B2B4B8C3C5C6C9CACCD1D2D4D8E1E2E4E8F0",
            "1F2F373B3D3E4F575B5D5E676B6D6E737576797A7C8F979B9D9EA7ABADAEB3B5B6B9BABCC7CBCDCED3D5D6D9DADCE3E5E6E9EAECF1F2F4F8",
            "3F5F6F777B7D7E9FAFB7BBBDBECFD7DBDDDEE7EBEDEEF3F5F6F9FAFC",
            "7FBFDFEFF7FBFDFE",
        },
        source = "ROM 0x1D280..0x1D428; GPGX t_kill f326..f480",
        confidence = "confirmed",
    },
    deck_portrait = { x = 16, y = 184, source = "ROM 0x5629A..0x562B0; GPGX t_ic4 f697", confidence = "confirmed" }, crash_frames = 46, crash_first_frame = 10, crash_frame_ticks = 6,
    -- Sprite positions include the six-position Unknown bob; do not translate twice.
    unknown = { name = "unknown", asset_mode = -1, asset_frames = { 1, 2, 3, 4, 5, 0 }, frame_ticks = 11 },
    [Mode.MODE_00] = { name = "access", asset_mode = Mode.MODE_00, asset_frames = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0 }, frame_ticks = 7 },
    [Mode.MODE_01] = { name = "barrier", asset_mode = Mode.MODE_01, asset_frames = { 1, 2, 3, 0 }, frame_ticks = 3 },
    [Mode.MODE_02] = { name = "killer", asset_mode = Mode.MODE_02, asset_frames = { 1, 2, 3, 4, 5, 0 }, frame_ticks = 8, dump_visual_hold = { first_dump_frame = 55, asset_frame = 2, source = "GPGX t_kdmg sprite-pattern hashes f1081-f1153", confidence = "captured" } },
    [Mode.MODE_03] = { name = "blaster", asset_mode = Mode.MODE_03, asset_frames = { 1, 2, 3, 4, 5, 0 }, frame_ticks = 6 },
    [Mode.MODE_06] = { name = "trace_dump", asset_mode = Mode.MODE_06, asset_frames = { 1, 2, 3, 0 }, frame_ticks = 3 },
    [Mode.MODE_07] = { name = "trace_burn", asset_mode = Mode.MODE_07, asset_frames = { 1, 2, 3, 0 }, frame_ticks = 3 },
    -- Black pause frames retain opaque black sprite pixels over the node model.
    [Mode.MODE_08] = { name = "black", human_portrait = true, asset_mode = Mode.MODE_08, asset_frames = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 0 }, frame_ticks = 11 },
}
