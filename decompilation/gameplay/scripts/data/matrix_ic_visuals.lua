local Mode = require("enums").MatrixWorldEffectMode
return {
    source = "ROM 0x1A9CE/0x1AA10; GPGX t_hop1, t_ic0..6, t_kill sprite/pattern traces",
    confidence = "confirmed", reveal_delay_frames = 1, win_derez = { first_scanline = 81, last_scanline = 175, band_rows = 32, black_frames = 18, source = "ROM win/derez scanline routine", confidence = "confirmed" },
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
