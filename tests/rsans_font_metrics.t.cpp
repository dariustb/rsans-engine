#include <rsans_font_metrics.h>

#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

const char* const dejaVuSans = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";

void putU16(std::vector<unsigned char>& bytes, std::size_t at, int value) {
    bytes[at] = static_cast<unsigned char>((value >> 8) & 0xFF);
    bytes[at + 1] = static_cast<unsigned char>(value & 0xFF);
}

void putU32(std::vector<unsigned char>& bytes, std::size_t at, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) {
        bytes[at + i] = static_cast<unsigned char>((value >> (24 - 8 * i)) & 0xFF);
    }
}

// A font with only the tables the metrics come from, written to a temporary file
struct Metrics {
    int unitsPerEm = 1000;
    int hheaAscender = 0;
    int hheaDescender = 0;
    int winAscent = 0;
    int winDescent = 0;
    int typoAscender = 0;
    int typoDescender = 0;
};

std::string writeFont(const std::string& name, const Metrics& m) {
    constexpr std::size_t headAt = 12 + 3 * 16;
    constexpr std::size_t hheaAt = headAt + 54;
    constexpr std::size_t os2At = hheaAt + 36;
    std::vector<unsigned char> bytes(os2At + 96, 0);
    putU32(bytes, 0, 0x00010000);
    putU16(bytes, 4, 3);
    const std::pair<const char*, std::size_t> tables[] = {{"head", headAt}, {"hhea", hheaAt}, {"OS/2", os2At}};
    for (std::size_t i = 0; i < 3; ++i) {
        const std::size_t record = 12 + i * 16;
        for (int c = 0; c < 4; ++c) {
            bytes[record + c] = static_cast<unsigned char>(tables[i].first[c]);
        }
        putU32(bytes, record + 8, static_cast<std::uint32_t>(tables[i].second));
    }
    putU16(bytes, headAt + 18, m.unitsPerEm);
    putU16(bytes, hheaAt + 4, m.hheaAscender);
    putU16(bytes, hheaAt + 6, m.hheaDescender);
    putU16(bytes, os2At + 68, m.typoAscender);
    putU16(bytes, os2At + 70, m.typoDescender);
    putU16(bytes, os2At + 74, m.winAscent);
    putU16(bytes, os2At + 76, m.winDescent);

    const std::filesystem::path path = std::filesystem::temp_directory_path() / ("rsans_font_metrics_" + name + ".ttf");
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return path.string();
}

} // namespace

TEST(FontMetricsTest, AssFontSizeScaleReadsWindowsMetricsGivenDejaVuSans) {
    if (!std::filesystem::exists(dejaVuSans)) {
        GTEST_SKIP() << "DejaVu Sans isn't installed";
    }

    // When
    const double scale = assFontSizeScale(dejaVuSans);

    // Then: (1901 + 483) / 2048
    EXPECT_DOUBLE_EQ(scale, 2384.0 / 2048.0);
}

TEST(FontMetricsTest, AssFontSizeScalePrefersWindowsMetricsOverHhea) {
    // Given
    const std::string path = writeFont("win", {.unitsPerEm = 1000, .hheaAscender = 800, .hheaDescender = -200, .winAscent = 900, .winDescent = 300});

    // When / Then
    EXPECT_DOUBLE_EQ(assFontSizeScale(path), 1.2);
    std::filesystem::remove(path);
}

TEST(FontMetricsTest, AssFontSizeScaleUsesHheaGivenNoWindowsMetrics) {
    // Given
    const std::string path = writeFont("hhea", {.unitsPerEm = 1000, .hheaAscender = 850, .hheaDescender = -250});

    // When / Then
    EXPECT_DOUBLE_EQ(assFontSizeScale(path), 1.1);
    std::filesystem::remove(path);
}

TEST(FontMetricsTest, AssFontSizeScaleUsesTypographicMetricsGivenNoOthers) {
    // Given
    const std::string path = writeFont("typo", {.unitsPerEm = 2000, .typoAscender = 1500, .typoDescender = -500});

    // When / Then
    EXPECT_DOUBLE_EQ(assFontSizeScale(path), 1.0);
    std::filesystem::remove(path);
}

TEST(FontMetricsTest, AssFontSizeScaleIsOneGivenMissingOrNonFontFile) {
    // Given
    const std::filesystem::path notFont = std::filesystem::temp_directory_path() / "rsans_font_metrics_not_a_font.ttf";
    std::ofstream(notFont) << "not a font";

    // When / Then
    EXPECT_DOUBLE_EQ(assFontSizeScale("/no/such/font.ttf"), 1.0);
    EXPECT_DOUBLE_EQ(assFontSizeScale(notFont.string()), 1.0);
    std::filesystem::remove(notFont);
}
