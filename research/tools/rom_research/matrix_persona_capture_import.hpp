constexpr std::size_t kMatrixPersonaFrameCount = 100U;
constexpr int kMatrixProgramEffectCaptureBase = 1000;
constexpr int kMatrixProgramEffectCaptureCount = 13;

struct MatrixEffectAssetSourceRow {
    std::size_t phase;
    std::size_t tile_size;
    std::size_t pattern_source;
    std::size_t palette_source;
    std::string_view source;
};

std::array<shadowrun::native::Rgba8, 16U> read_matrix_capture_palette(
    const std::vector<std::uint8_t>& rom, const std::size_t palette_source) {
    const auto component = [](const int level, const bool green) {
        const auto four_bit = level * 2;
        const auto packed = green
            ? ((four_bit << 2) | (four_bit >> 2))
            : ((four_bit << 1) | (four_bit >> 3));
        const auto maximum = green ? 63 : 31;
        return static_cast<std::uint8_t>(packed * 255 / maximum);
    };
    std::array<shadowrun::native::Rgba8, 16U> palette{};
    for (std::size_t index = 0U; index < palette.size(); ++index) {
        const auto word = read_big_endian_word(rom, palette_source + index * 2U);
        const auto alpha = static_cast<std::uint8_t>(index == 0U ? 0U : 255U);
        palette[index] = {
            component((word >> 1U) & 7U, false),
            component((word >> 5U) & 7U, true),
            component((word >> 9U) & 7U, false), alpha};
    }
    return palette;
}

// t_kdmg uses different tile-1760 contents for the f727 projectile and f757
// impact: hashes ada2eb and 01b39a resolve to these ROM pattern sources. Both
// use palette line 1 from ROM 0xE2E5A.
constexpr std::array<MatrixEffectAssetSourceRow, 4> kMatrixImpactSources{{
    {7U, 2U, 0xF14AAU, 0xE2E5AU, "ROM 0xF14AA / ROM 0xE2E5A"},
    {8U, 3U, 0xF187EU, 0xE2E5AU, "ROM 0xF187E / ROM 0xE2E5A"},
    {22U, 2U, 0xF154EU, 0xE2E5AU, "ROM 0xF154E / ROM 0xE2E5A"},
    {23U, 3U, 0xF15F2U, 0xE2E5AU, "ROM 0xF15F2 / ROM 0xE2E5A"},
}};

// Offline importer: capture sprite layouts plus ROM pattern banks.
struct PersonaCaptureSprite {
    int asset, phase, x, y, width, height, tile, flip_x, flip_y, palette,
        palette_color_15_word;
};

// Crops one imported Matrix sprite. A fully transparent capture is kept as an
// uncropped transparent frame (same policy as write_catalog_asset) and named on
// stderr so a platform-specific decode difference is diagnosable, not fatal.
CroppedAsset crop_matrix_import_sprite(const shadowrun::graphics::RgbaImage& image,
                                       const std::string& name) {
    try {
        return crop_transparent_bounds(image);
    } catch (const std::runtime_error& error) {
        if (std::string(error.what()) != "asset contains no opaque pixels") throw;
        std::cerr << "warning: Matrix import sprite " << name << " is fully transparent\n";
        return CroppedAsset{image, 0, 0};
    }
}

void import_matrix_persona_captures(const std::vector<std::uint8_t>& rom,
                                    const std::filesystem::path& layouts,
                                    const std::filesystem::path& root) {
    std::ifstream input(layouts);
    if (!input) throw std::runtime_error("cannot open Matrix persona layouts");
    std::map<int, std::vector<PersonaCaptureSprite>> sprites;
    std::string line;
    std::getline(input, line);
    while (std::getline(input, line)) {
        std::vector<std::string> columns;
        std::istringstream row(line);
        std::string value;
        while (std::getline(row, value, '\t')) columns.push_back(value);
        if (columns.size() < 13U || columns.size() > 15U) throw std::runtime_error("invalid Matrix persona layout row");
        PersonaCaptureSprite sprite{std::stoi(columns[0]), std::stoi(columns[3]),
            std::stoi(columns[4]), std::stoi(columns[5]), std::stoi(columns[6]),
            std::stoi(columns[7]), std::stoi(columns[8]), std::stoi(columns[9]),
            std::stoi(columns[10]), columns.size() >= 14U ? std::stoi(columns[13]) : 0,
            columns.size() == 15U ? std::stoi(columns[14], nullptr, 0) : -1};
        sprites[sprite.asset].push_back(sprite);
    }
    const auto palette_set = shadowrun::graphics::read_genesis_palette_set(rom, 0x0E2E9AU);
    std::array<shadowrun::native::Rgba8, 16U> palette{}, palette_one{};
    std::copy_n(palette_set.begin(), palette.size(), palette.begin());
    // GPGX f18 CRAM line 1 matches the Matrix action palette at ROM 0xE2E5A.
    const auto palette_line_one =
        shadowrun::graphics::read_genesis_palette_set(rom, 0x0E2E5AU);
    std::copy_n(palette_line_one.begin(), palette_one.size(), palette_one.begin());
    for (const auto& [asset, rows] : sprites) {
        (void)asset;
        for (const auto& sprite : rows) {
            if (sprite.palette == 1 && sprite.palette_color_15_word >= 0) {
                palette_one[15U] = shadowrun::graphics::decode_genesis_cram_word(
                    static_cast<std::uint16_t>(sprite.palette_color_15_word),
                    false);
            }
        }
    }
    const auto fixed = shadowrun::graphics::decode_tile_atlas(rom, 0xDA038U, 0x0A80U / 32U, palette, 16U, 0U);
    const auto action_data = shadowrun::graphics::decode_genesis_resource_stream(rom, 0xDAAB8U);
    const auto action = shadowrun::graphics::decode_tile_atlas(action_data, 0U, action_data.size() / 32U, palette, 16U, 0U);
    const auto action_palette_one = shadowrun::graphics::decode_tile_atlas(action_data, 0U, action_data.size() / 32U, palette_one, 16U, 0U);
    constexpr std::array<std::size_t, 4> jet_tables{0x1DAF4U, 0x1DB08U, 0xEA490U, 0xEA4A4U};
    std::filesystem::create_directories(root);
    std::ofstream positions(root / "positions.tsv");
    positions << "asset\tx\ty\twidth\theight\n";
    for (const auto& entry : sprites) {
        if (entry.first < 0 ||
            (static_cast<std::size_t>(entry.first) >= kMatrixPersonaFrameCount &&
             (entry.first < kMatrixProgramEffectCaptureBase ||
              entry.first >= kMatrixProgramEffectCaptureBase +
                                 kMatrixProgramEffectCaptureCount))) continue;
        shadowrun::graphics::RgbaImage image{320U, 224U,
            std::vector<shadowrun::native::Rgba8>(320U * 224U, {0U, 0U, 0U, 0U})};
        for (auto it = entry.second.rbegin(); it != entry.second.rend(); ++it) {
            const auto& sprite = *it;
            shadowrun::graphics::RgbaImage jet;
            const shadowrun::graphics::RgbaImage* atlas = nullptr;
            int tile_base = 0, columns = 16;
            if (sprite.tile >= 1920) {
                if (sprite.phase < 0 || sprite.phase > 4) throw std::runtime_error("invalid persona jet phase");
                const int group = (sprite.tile >= 1984 ? 2 : 0) + (sprite.x >= 160 ? 1 : 0);
                const auto descriptor = read_big_endian_long(rom, jet_tables[group] + sprite.phase * 4U);
                const auto pattern_source = read_big_endian_long(rom, descriptor + 2U);
                const auto pattern_bytes = read_big_endian_word(rom, descriptor + 6U);
                columns = pattern_bytes / 32;
                jet = shadowrun::graphics::decode_tile_atlas(rom, pattern_source, columns, palette, columns, 0U);
                atlas = &jet; tile_base = sprite.tile >= 1984 ? 1984 : 1920;
            } else if (sprite.tile >= 367) {
                atlas = sprite.palette == 1 ? &action_palette_one : &action; tile_base = 367;
            } else {
                atlas = &fixed; tile_base = 283;
            }
            const int width = sprite.width * 8, height = sprite.height * 8;
            for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
                const int sx = sprite.flip_x ? width - x - 1 : x;
                const int sy = sprite.flip_y ? height - y - 1 : y;
                const int tile = sprite.tile - tile_base + (sx / 8) * sprite.height + sy / 8;
                const int ax = (tile % columns) * 8 + sx % 8, ay = (tile / columns) * 8 + sy % 8;
                const int px = sprite.x + x, py = sprite.y + y;
                if (tile < 0 || ax < 0 || ay < 0 || ax >= atlas->width || ay >= atlas->height)
                    throw std::runtime_error("Matrix persona sprite exceeds its pattern bank");
                const auto color = atlas->pixels[static_cast<std::size_t>(ay) * atlas->width + ax];
                if (color.alpha && px >= 0 && px < 320 && py >= 0 && py < 224)
                    image.pixels[static_cast<std::size_t>(py) * 320U + px] = color;
            }
        }
        const auto cropped = crop_matrix_import_sprite(
            image, "matrix-persona-" + std::to_string(entry.first));
        write_png32((root / ("matrix-persona-" + std::to_string(entry.first) + ".png")).string(), cropped.image);
        positions << entry.first << '\t' << cropped.origin_x << '\t' << cropped.origin_y << '\t'
                  << cropped.image.width << '\t' << cropped.image.height << '\n';
    }
}

void import_matrix_program_effects(const std::vector<std::uint8_t>& rom,
                                   const std::filesystem::path& root) {
    std::ofstream effects(root / "effect-positions.tsv");
    effects << "asset\tx\ty\twidth\theight\n";
    for (std::size_t phase = 0; phase < 7; ++phase) {
        const auto image = phase < 3
            ? compose_matrix_world_effect_record_phase(rom, 0x1AA10U, phase, 0xF1BB2U, 3U)
            : compose_matrix_program_attack_beam_phase(rom, 0x1C956U, phase - 3);
        const auto frame = crop_matrix_import_sprite(
            image, "matrix-effect-" + std::to_string(phase));
        write_png32((root / ("matrix-effect-" + std::to_string(phase) + ".png")).string(), frame.image);
        effects << phase << '\t' << frame.origin_x << '\t' << frame.origin_y << '\t'
                << frame.image.width << '\t' << frame.image.height << '\n';
    }
    for (const auto& source : kMatrixImpactSources) {
        const auto palette = read_matrix_capture_palette(
            rom, source.palette_source);
        const auto atlas = shadowrun::graphics::decode_tile_atlas(
            rom, source.pattern_source, source.tile_size * source.tile_size,
            palette, 16U, 0);
        const auto size = static_cast<int>(source.tile_size);
        shadowrun::graphics::RgbaImage sprite{
            static_cast<std::uint16_t>(size * 8), static_cast<std::uint16_t>(size * 8),
            std::vector<shadowrun::native::Rgba8>(
                static_cast<std::size_t>(size * size * 64), {0U, 0U, 0U, 0U})};
        for (int y = 0; y < size * 8; ++y) {
            for (int x = 0; x < size * 8; ++x) {
                const int tile = (x / 8) * size + y / 8;
                const int atlas_x = (tile % 16) * 8 + x % 8;
                const int atlas_y = (tile / 16) * 8 + y % 8;
                if (tile < 0 || atlas_x < 0 || atlas_y < 0 ||
                    atlas_x >= atlas.width || atlas_y >= atlas.height) {
                    throw std::runtime_error(
                        "Matrix impact sprite tile " + std::to_string(tile) +
                        " exceeds captured ROM pattern data (" +
                        std::string(source.source) + ")");
                }
                const auto color = atlas.pixels[
                    static_cast<std::size_t>(atlas_y) * atlas.width + atlas_x];
                if (color.alpha != 0U) {
                    sprite.pixels[static_cast<std::size_t>(y) * sprite.width + x] = color;
                }
            }
        }
        const auto phase = source.phase;
        write_png32((root / ("matrix-effect-" + std::to_string(phase) + ".png")).string(), sprite);
        effects << phase << '\t' << 0 << '\t' << 0 << '\t'
                << sprite.width << '\t' << sprite.height << '\n';
    }
}
