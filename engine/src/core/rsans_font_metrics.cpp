#include <rsans_font_metrics.h>

#include <cstdint>
#include <fstream>
#include <iterator>
#include <optional>
#include <vector>

namespace {

// Big-endian reads from the font's bytes, empty past the end
class FontBytes {
    std::vector<unsigned char> d_data;

  public:
    explicit FontBytes(std::vector<unsigned char> data) : d_data(std::move(data)) {}

    std::optional<std::uint32_t> u32(std::size_t at) const {
        if (at + 4 > d_data.size()) {
            return std::nullopt;
        }
        return (std::uint32_t(d_data[at]) << 24) | (std::uint32_t(d_data[at + 1]) << 16) |
               (std::uint32_t(d_data[at + 2]) << 8) | std::uint32_t(d_data[at + 3]);
    }

    std::optional<std::uint16_t> u16(std::size_t at) const {
        if (at + 2 > d_data.size()) {
            return std::nullopt;
        }
        return std::uint16_t((d_data[at] << 8) | d_data[at + 1]);
    }

    std::optional<std::int16_t> i16(std::size_t at) const {
        const auto value = u16(at);
        return value ? std::optional<std::int16_t>(static_cast<std::int16_t>(*value)) : std::nullopt;
    }
};

constexpr std::uint32_t tag(const char (&name)[5]) {
    return (std::uint32_t(name[0]) << 24) | (std::uint32_t(name[1]) << 16) |
           (std::uint32_t(name[2]) << 8) | std::uint32_t(name[3]);
}

// Where a table starts in the font that begins at fontStart
std::optional<std::size_t> findTable(const FontBytes& font, std::size_t fontStart, std::uint32_t wanted) {
    const auto count = font.u16(fontStart + 4);
    if (!count) {
        return std::nullopt;
    }
    for (std::size_t i = 0; i < *count; ++i) {
        const std::size_t record = fontStart + 12 + i * 16;
        const auto name = font.u32(record);
        const auto offset = font.u32(record + 8);
        if (!name || !offset) {
            return std::nullopt;
        }
        if (*name == wanted) {
            return *offset;
        }
    }
    return std::nullopt;
}

}

double assFontSizeScale(const std::string& fontPath) {
    std::ifstream file(fontPath, std::ios::binary);
    if (!file) {
        return 1.0;
    }
    const FontBytes font(std::vector<unsigned char>(std::istreambuf_iterator<char>(file), {}));

    // A collection lists its fonts; use the first
    std::size_t fontStart = 0;
    if (font.u32(0) == tag("ttcf")) {
        const auto first = font.u32(12);
        if (!first) {
            return 1.0;
        }
        fontStart = *first;
    }

    const auto head = findTable(font, fontStart, tag("head"));
    const auto unitsPerEm = head ? font.u16(*head + 18) : std::nullopt;
    if (!unitsPerEm || *unitsPerEm == 0) {
        return 1.0;
    }

    // FreeType starts from hhea; libass then prefers the OS/2 Windows metrics
    // when they're set, and falls back to the OS/2 typographic ones if neither
    // gives a height (libass's ass_font.c, set_font_metrics)
    int ascender = 0;
    int descender = 0;
    if (const auto hhea = findTable(font, fontStart, tag("hhea"))) {
        ascender = font.i16(*hhea + 4).value_or(0);
        descender = font.i16(*hhea + 6).value_or(0);
    }
    const auto os2 = findTable(font, fontStart, tag("OS/2"));
    if (os2) {
        // libass reads these unsigned values as signed shorts, as here
        const int winAscent = static_cast<std::int16_t>(font.u16(*os2 + 74).value_or(0));
        const int winDescent = static_cast<std::int16_t>(font.u16(*os2 + 76).value_or(0));
        if (winAscent + winDescent != 0) {
            ascender = winAscent;
            descender = -winDescent;
        }
    }
    if (ascender - descender == 0 && os2) {
        ascender = font.i16(*os2 + 68).value_or(0);
        descender = font.i16(*os2 + 70).value_or(0);
    }
    if (ascender - descender <= 0) {
        return 1.0;
    }
    return static_cast<double>(ascender - descender) / *unitsPerEm;
}
