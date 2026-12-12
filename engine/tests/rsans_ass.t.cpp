#include <rsans_ass.h>

#include <rsans_data.h>

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace {

std::string getTestImagePath() {
    static std::string path;
    if (!path.empty()) return path;

    path = (std::filesystem::temp_directory_path() / "test_rsans_1x1.bmp").string();
    const unsigned char bmp[] = {
        0x42,0x4D,0x3A,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x36,0x00,0x00,0x00,
        0x28,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x00,
        0x18,0x00,0x00,0x00,0x00,0x00,0x04,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0xFF,0xFF,0xFF,0x00
    };
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(bmp), sizeof(bmp));
    return path;
}

} // namespace

// Helper function to create a basic ProjectData for testing
ProjectData createTestProjectData(
    const std::vector<Token>& tokens,
    const std::vector<std::string>& colorHexValues = {})
{
    const std::string imagePath = getTestImagePath();

    // Create a minimal JSON with required fields
    std::ostringstream json;
    json << R"({
        "header": {
            "fontName": "DejaVu Sans Mono",
            "fontPath": "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
            "title": "Test Title",
            "titleSize": 64,
            "artist": "Test Artist",
            "artistSize": 36,
            "media": ")" << imagePath << R"("
        },
        "audio": {
            "path": "test.wav",
            "length": 10.5
        },
        "video": {
            "width": 1080,
            "height": 1920,
            "background": "#000000"
        },
        "layout": {
            "fontName": "DejaVu Sans Mono",
            "fontPath": "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
            "fontSize": 48,
            "lineHeight": 60
        },
        "model": {
            "path": "models/base.bin"
        },
        "colorSwatch": [)";

    for (size_t i = 0; i < colorHexValues.size(); ++i) {
        if (i > 0) json << ",";
        json << "\"" << colorHexValues[i] << "\"";
    }

    json << R"(],
        "tokens": []
    })";

    ProjectData data(json.str());
    data.tokens = tokens;
    return data;
}

TEST(AssTest, AssConstructorCreatesValidOutputGivenBasicTokens) {
    // Given
    std::vector<Token> tokens = {
        {1, "Hello", 0, 500, 0, std::nullopt},
        {2, "world", 500, 1000, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then
    ASSERT_FALSE(ass.text().empty());
    EXPECT_NE(ass.text().find("[Script Info]"), std::string::npos);
    EXPECT_NE(ass.text().find("[V4+ Styles]"), std::string::npos);
    EXPECT_NE(ass.text().find("[Events]"), std::string::npos);
}

TEST(AssTest, AssConstructorGeneratesScriptInfoGivenVideoConfig) {
    // Given: Token with video configuration (1080x1920)
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then
    EXPECT_NE(ass.text().find("PlayResX: 1080"), std::string::npos);
    EXPECT_NE(ass.text().find("PlayResY: 1920"), std::string::npos);
    EXPECT_NE(ass.text().find("ScriptType: v4.00+"), std::string::npos);
}

TEST(AssTest, AssConstructorGeneratesBaseStyleGivenLayoutConfig) {
    // Given: Token with layout configuration
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then
    EXPECT_NE(ass.text().find("Style: LyricText"), std::string::npos);
    EXPECT_NE(ass.text().find("DejaVu Sans Mono"), std::string::npos);
}

TEST(AssTest, AssConstructorGeneratesTitleAndArtistStylesGivenHeaderConfig) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then
    EXPECT_NE(ass.text().find("Style: HeaderTitle"), std::string::npos);
    EXPECT_NE(ass.text().find("Style: HeaderArtist"), std::string::npos);
}

TEST(AssTest, AssConstructorGeneratesHeaderLabelDialogueGivenHeaderConfig) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then
    EXPECT_NE(ass.text().find("Dialogue: 3,"), std::string::npos);
    EXPECT_NE(ass.text().find("Test Title"), std::string::npos);
    EXPECT_NE(ass.text().find(",HeaderTitle,"), std::string::npos);
    EXPECT_NE(ass.text().find("Test Artist"), std::string::npos);
    EXPECT_NE(ass.text().find(",HeaderArtist,"), std::string::npos);
}

TEST(AssTest, AssConstructorGeneratesBaseDialogueGivenTokens) {
    // Given
    std::vector<Token> tokens = {
        {1, "Hello", 0, 500, 0, std::nullopt},
        {2, "world", 500, 1000, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then
    EXPECT_NE(ass.text().find("Dialogue: 1,"), std::string::npos);
    EXPECT_NE(ass.text().find("Hello world"), std::string::npos);
    EXPECT_NE(ass.text().find(",LyricText,"), std::string::npos);
}

TEST(AssTest, AssConstructorGeneratesRhymeDialoguesGivenRhymeTokens) {
    // Given
    std::vector<Token> tokens = {
        {1, "cat", 0, 500, 0, 0},
        {2, "hat", 500, 1000, 1, 0}
    };
    const ProjectData data = createTestProjectData(tokens, {"#FF0000"});

    // When
    const Ass ass(data);

    // Then
    EXPECT_NE(ass.text().find("Dialogue: 0,"), std::string::npos);
    EXPECT_NE(ass.text().find(",LyricHighlight_0,"), std::string::npos);
}

TEST(AssTest, AssConstructorCreatesValidStructureGivenEmptyTokens) {
    // Given
    std::vector<Token> tokens;
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then
    ASSERT_FALSE(ass.text().empty());
    EXPECT_NE(ass.text().find("[Script Info]"), std::string::npos);
    EXPECT_NE(ass.text().find("[V4+ Styles]"), std::string::npos);
    EXPECT_NE(ass.text().find("[Events]"), std::string::npos);
}

TEST(AssTest, AssConstructorCreatesValidOutputGivenSingleToken) {
    // Given
    std::vector<Token> tokens = {
        {1, "Solo", 0, 500, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then
    EXPECT_NE(ass.text().find("Solo"), std::string::npos);
}

TEST(AssTest, AssConstructorOmitsRhymeDialoguesGivenTokensWithoutRhymes) {
    // Given
    std::vector<Token> tokens = {
        {1, "Hello", 0, 500, 0, std::nullopt},
        {2, "world", 500, 1000, 0, std::nullopt},
        {3, "no", 1000, 1500, 1, std::nullopt},
        {4, "rhymes", 1500, 2000, 1, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then
    EXPECT_NE(ass.text().find("Dialogue: 1,"), std::string::npos);
    EXPECT_NE(ass.text().find("Hello world"), std::string::npos);
    EXPECT_NE(ass.text().find("no rhymes"), std::string::npos);

    size_t pos = 0;
    int count = 0;
    while ((pos = ass.text().find("Dialogue: 0,", pos)) != std::string::npos) {
        ++count;
        pos += 12;
    }
    EXPECT_EQ(count, 0);
}

TEST(AssTest, AssConstructorHandlesMixedTokensGivenBothRhymeAndNonRhyme) {
    // Given
    std::vector<Token> tokens = {
        {1, "The", 0, 200, 0, std::nullopt},
        {2, "cat", 200, 500, 0, 0},
        {3, "sat", 500, 800, 0, std::nullopt},
        {4, "on", 800, 1000, 1, std::nullopt},
        {5, "the", 1000, 1200, 1, std::nullopt},
        {6, "mat", 1200, 1500, 1, 0}
    };
    const ProjectData data = createTestProjectData(tokens, {"#FF0000"});

    // When
    const Ass ass(data);

    // Then
    EXPECT_NE(ass.text().find("The cat sat"), std::string::npos);
    EXPECT_NE(ass.text().find("on the mat"), std::string::npos);

    size_t pos = 0;
    int count = 0;
    while ((pos = ass.text().find("Dialogue: 0,", pos)) != std::string::npos) {
        ++count;
        pos += 12;
    }
    EXPECT_EQ(count, 2);
}

TEST(AssTest, AssConstructorHandlesDuplicateWordsGivenRepeatedTokensOnSameLine) {
    // Given: Duplicate word "love" appearing twice on the same line
    std::vector<Token> tokens = {
        {1, "love", 0, 500, 0, 0},
        {2, "love", 500, 1000, 0, 0}
    };
    const ProjectData data = createTestProjectData(tokens, {"#FF0000"});

    // When
    const Ass ass(data);

    // Then: Both rhyme dialogues are generated at different X positions
    size_t pos = 0;
    int count = 0;
    while ((pos = ass.text().find("Dialogue: 0,", pos)) != std::string::npos) {
        ++count;
        pos += 12;
    }
    EXPECT_EQ(count, 2);
}

TEST(AssTest, AssConstructorFormatsTimesCorrectlyGivenTokens) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, 0}
    };
    const ProjectData data = createTestProjectData(tokens, {"#FF0000"});

    // When
    const Ass ass(data);

    // Then
    EXPECT_NE(ass.text().find("0:00:00.00"), std::string::npos);
}

TEST(AssTest, AssConstructorUsesAudioLengthWhenCalculatingEndTime) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then
    EXPECT_NE(ass.text().find("Dialogue: 1,0:00:00.00,"), std::string::npos);

    const bool hasValidTime = (ass.text().find("0:00:10") != std::string::npos);
    EXPECT_TRUE(hasValidTime);
}

TEST(AssTest, AssConstructorIncludesPositioningTagsGivenTokens) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, 0}
    };
    const ProjectData data = createTestProjectData(tokens, {"#FF0000"});

    // When
    const Ass ass(data);

    // Then
    EXPECT_NE(ass.text().find("\\pos("), std::string::npos);
}

TEST(AssTest, AssConstructorIncludesHighlightFormattingGivenRhymeTokens) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, 0}
    };
    const ProjectData data = createTestProjectData(tokens, {"#FF0000"});

    // When
    const Ass ass(data);

    // Then: Highlight formatting is defined in the Style (not dialogue override tags)
    EXPECT_NE(ass.text().find("Style: LyricHighlight_0"), std::string::npos);  // highlight style exists
    EXPECT_NE(ass.text().find("&H000000FF"), std::string::npos);       // swatch color #FF0000 in ASS BGR format
    EXPECT_NE(ass.text().find(",3,"), std::string::npos);              // OpaqueBox borderStyle in Style line
}

TEST(AssTest, AssConstructorPositionsLinesVerticallyGivenMultipleLines) {
    // Given
    std::vector<Token> tokens = {
        {1, "Line", 0, 500, 0, std::nullopt},
        {2, "one", 500, 1000, 0, std::nullopt},
        {3, "Line", 1000, 1500, 1, std::nullopt},
        {4, "two", 1500, 2000, 1, std::nullopt},
        {5, "Line", 2000, 2500, 2, std::nullopt},
        {6, "three", 2500, 3000, 2, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then
    EXPECT_NE(ass.text().find("Line one"), std::string::npos);
    EXPECT_NE(ass.text().find("Line two"), std::string::npos);
    EXPECT_NE(ass.text().find("Line three"), std::string::npos);
}

TEST(AssTest, AssConstructorIncludesAlignmentTagsGivenTokens) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then: Alignment is encoded in the Style line (TopLeft=7) not as a dialogue override tag
    // Pattern matches: outlineWidth=0, shadowDepth=0, alignment=7, marginL=10 in LyricText style
    EXPECT_NE(ass.text().find("Style: LyricText"), std::string::npos);
    EXPECT_NE(ass.text().find(",0,0,7,10,"), std::string::npos);
}

TEST(AssTest, AssConstructorUsesCorrectAlignmentGivenRhymeTokens) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, 0}
    };
    const ProjectData data = createTestProjectData(tokens, {"#FF0000"});

    // When
    const Ass ass(data);

    // Then: Highlight style also uses TopLeft alignment (7)
    // Pattern matches: outlineWidth=1, shadowDepth=0, alignment=7, marginL=10 in rhyme style
    EXPECT_NE(ass.text().find("Style: LyricHighlight_0"), std::string::npos);
    EXPECT_NE(ass.text().find(",1,0,7,10,"), std::string::npos);
}

TEST(AssTest, AssConstructorIncludesHeaderBkgdStyleGivenHeaderConfig) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then: HeaderBkgd style is present for drawing the background rectangle
    EXPECT_NE(ass.text().find("Style: HeaderBackground"), std::string::npos);
}

TEST(AssTest, AssConstructorIncludesHeaderBackgroundDrawingDialogueGivenHeaderConfig) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then: HeaderBackground layer (2) dialogue uses drawing commands
    EXPECT_NE(ass.text().find("Dialogue: 2,"), std::string::npos);
    EXPECT_NE(ass.text().find("\\p1}m 0 0 l"), std::string::npos);
    EXPECT_NE(ass.text().find("{\\p0}"), std::string::npos);
}

TEST(AssTest, AssConstructorAttachesCommaDirectlyGivenCommaToken) {
    // Given: A comma token should not be preceded by a space in the assembled line
    std::vector<Token> tokens = {
        {1, "Hello", 0, 200, 0, std::nullopt},
        {2, ",",     200, 300, 0, std::nullopt},
        {3, "world", 300, 500, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then: "Hello," with no space before the comma, space before "world"
    EXPECT_NE(ass.text().find("Hello, world"), std::string::npos);
    EXPECT_EQ(ass.text().find("Hello ,"), std::string::npos);
}

TEST(AssTest, AssConstructorUsesTokenStartTimeForHighlightGivenRhymeToken) {
    // Given: Rhyme token starts at 3000ms = 0:00:03.00
    std::vector<Token> tokens = {
        {1, "test", 3000, 5000, 0, 0}
    };
    const ProjectData data = createTestProjectData(tokens, {"#FF0000"});

    // When
    const Ass ass(data);

    // Then: Highlight dialogue starts at token's startMs, not at 0
    EXPECT_NE(ass.text().find("Dialogue: 0,0:00:03.00,"), std::string::npos);
}

TEST(AssTest, AssConstructorGeneratesDistinctStylesGivenMultipleRhymeGroups) {
    // Given: Two tokens with different rhyme groups on different lines
    std::vector<Token> tokens = {
        {1, "cat", 0, 500, 0, 0},
        {2, "dog", 500, 1000, 1, 1}
    };
    const ProjectData data = createTestProjectData(tokens, {"#FF0000", "#00FF00"});

    // When
    const Ass ass(data);

    // Then: Both rhyme styles are defined
    EXPECT_NE(ass.text().find("Style: LyricHighlight_0"), std::string::npos);
    EXPECT_NE(ass.text().find("Style: LyricHighlight_1"), std::string::npos);

    // And both highlight dialogues are generated
    size_t pos = 0;
    int count = 0;
    while ((pos = ass.text().find("Dialogue: 0,", pos)) != std::string::npos) {
        ++count;
        pos += 12;
    }
    EXPECT_EQ(count, 2);
}

TEST(AssTest, AssConstructorCyclesRhymeColorThroughSwatchGivenHighRhymeIndex) {
    // Given: rhymeIndex=2 with 2-color swatch -> maps to rhyme_0 (2 % 2 = 0)
    std::vector<Token> tokens = {
        {1, "word", 0, 500, 0, 2}
    };
    const ProjectData data = createTestProjectData(tokens, {"#FF0000", "#00FF00"});

    // When
    const Ass ass(data);

    // Then: The highlight dialogue references rhyme_0 (not rhyme_2)
    EXPECT_NE(ass.text().find(",LyricHighlight_0,"), std::string::npos);
    EXPECT_EQ(ass.text().find(",LyricHighlight_2,"), std::string::npos);
}

TEST(AssTest, AssConstructorIncludesNoWrapTagGivenTextDialogue) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then: Text dialogues use NoWrap (\q2)
    EXPECT_NE(ass.text().find("\\q2}"), std::string::npos);
}

TEST(AssTest, AssConstructorOutputsSectionsInCorrectOrder) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);
    const std::string& text = ass.text();

    // Then: [Script Info] -> [V4+ Styles] -> [Events]
    const size_t scriptInfoPos = text.find("[Script Info]");
    const size_t stylesPos     = text.find("[V4+ Styles]");
    const size_t eventsPos     = text.find("[Events]");

    ASSERT_NE(scriptInfoPos, std::string::npos);
    ASSERT_NE(stylesPos, std::string::npos);
    ASSERT_NE(eventsPos, std::string::npos);

    EXPECT_LT(scriptInfoPos, stylesPos);
    EXPECT_LT(stylesPos, eventsPos);
}

TEST(AssTest, AssConstructorFormatsEndTimeWithCentisecondsGivenAudioLength) {
    // Given: audio.length = 10.5 -> audioLengthMs = 10500 -> 0:00:10.50
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then: End time includes centiseconds (50 cs for 10500ms)
    EXPECT_NE(ass.text().find("0:00:10.50"), std::string::npos);
}

TEST(AssTest, AssConstructorFormatsTimeWithMinutesGivenLongStartTime) {
    // Given: rhyme token startMs = 75000ms = 1 min 15 sec -> 0:01:15.00
    std::vector<Token> tokens = {
        {1, "word", 75000, 80000, 0, 0}
    };
    const ProjectData data = createTestProjectData(tokens, {"#FF0000"});

    // When
    const Ass ass(data);

    // Then: Highlight dialogue start time has minutes
    EXPECT_NE(ass.text().find("0:01:15.00"), std::string::npos);
}

TEST(AssTest, AssConstructorLeavesBoldOffInStyleLine) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then: ASS bold field is 0 (false), so libass doesn't thicken the face
    // Style format: ...backColor,Bold,... -> &H00000000,0,...
    EXPECT_NE(ass.text().find("&H00000000,0,"), std::string::npos);
    EXPECT_EQ(ass.text().find("&H00000000,-1,"), std::string::npos);
}

TEST(AssTest, AssConstructorIncludesFormatLineInStylesSection) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then: [V4+ Styles] section has the required Format line
    EXPECT_NE(ass.text().find("Format: Name, Fontname, Fontsize,"), std::string::npos);
}

TEST(AssTest, AssConstructorIncludesEncodingFieldInStyleLine) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then: Style line ends with encoding=1
    // Pattern: marginV=10, encoding=1 -> ",10,1\n"
    EXPECT_NE(ass.text().find(",10,1\n"), std::string::npos);
}

TEST(AssTest, AssConstructorHandlesNonConsecutiveLineIndicesGivenGapInLines) {
    // Given: Tokens on lines 0 and 5 (no tokens on lines 1-4)
    std::vector<Token> tokens = {
        {1, "first",  0,   500, 0, std::nullopt},
        {2, "second", 500, 1000, 5, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then: Both lines appear in the output
    EXPECT_NE(ass.text().find("first"),  std::string::npos);
    EXPECT_NE(ass.text().find("second"), std::string::npos);
}

TEST(AssTest, AssConstructorIncludesEventsFormatLineGivenOutput) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then: [Events] section has the required Format line
    EXPECT_NE(ass.text().find("Format: Layer, Start, End, Style, Name,"), std::string::npos);
}

TEST(AssTest, AssConstructorPlacesHeaderAndLyricsAtMediaHeightGivenOne) {
    // Given: the cover (square, so 1080 high) is cut off at 600
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    ProjectData data = createTestProjectData(tokens);
    data.header.mediaHeight = 600;

    // When
    const Ass ass(data);

    // Then: the header sits on the border and the lyrics start 75 below it
    EXPECT_NE(ass.text().find(",HeaderTitle,,0,0,0,,{\\pos(540,600)"), std::string::npos);
    EXPECT_NE(ass.text().find(",LyricText,,0,0,0,,{\\pos(50,675)"), std::string::npos);
}

TEST(AssTest, AssConstructorPlacesHeaderAtCoverBottomGivenNoMediaHeight) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then: the square cover fills the 1080 width, so ends at 1080
    EXPECT_NE(ass.text().find(",HeaderTitle,,0,0,0,,{\\pos(540,1080)"), std::string::npos);
}

TEST(AssTest, AssConstructorColorsHeaderBackgroundGivenOne) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    ProjectData data = createTestProjectData(tokens);
    data.header.background = "#112233";

    // When
    const Ass ass(data);
    const std::string text = ass.text();

    // Then: ASS colors are blue, green, red
    const std::size_t style = text.find("Style: HeaderBackground,");
    ASSERT_NE(style, std::string::npos);
    EXPECT_NE(text.substr(style, text.find('\n', style) - style).find("&H00332211"), std::string::npos);
}

TEST(AssTest, AssConstructorUsesDefaultHeaderBackgroundGivenNone) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);
    const std::string text = ass.text();

    // Then: #D98B71
    const std::size_t style = text.find("Style: HeaderBackground,");
    ASSERT_NE(style, std::string::npos);
    EXPECT_NE(text.substr(style, text.find('\n', style) - style).find("&H00718BD9"), std::string::npos);
}

TEST(AssTest, AssConstructorCentersHeaderOfChosenWidthGivenOne) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    ProjectData data = createTestProjectData(tokens);
    data.header.width = 800;

    // When
    const Ass ass(data);

    // Then: 800 wide, from 140 to 940 across the 1080 video
    EXPECT_NE(ass.text().find("{\\pos(140,"), std::string::npos);
    EXPECT_NE(ass.text().find("m 0 0 l 800 0 800 "), std::string::npos);
}

TEST(AssTest, AssConstructorKeepsHeaderAsWideAsTextGivenNarrowerWidth) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    ProjectData data = createTestProjectData(tokens);
    data.header.width = 10;

    // When
    const Ass ass(data);

    // Then
    EXPECT_EQ(ass.text().find("m 0 0 l 10 0 "), std::string::npos);
}

namespace {

// The x of a dialogue's \pos, for the first dialogue in the given style
int posXOf(const std::string& text, const std::string& style) {
    const std::size_t dialogue = text.find("," + style + ",");
    const std::size_t pos = text.find("\\pos(", dialogue);
    return std::stoi(text.substr(pos + 5));
}

} // namespace

TEST(AssTest, AssConstructorCentersLyricLinesGivenCenterAlign) {
    // Given
    std::vector<Token> tokens = {
        {1, "Hello", 0, 500, 0, 0},
        {2, "world", 500, 1000, 0, std::nullopt}
    };
    ProjectData data = createTestProjectData(tokens, {"#FF0000"});
    data.layout.align = "center";

    // When
    const Ass ass(data);
    const std::string text = ass.text();

    // Then: the line is centered, and the first word's highlight starts with it
    const int lineX = posXOf(text, "LyricText");
    EXPECT_GT(lineX, 50);
    EXPECT_LT(lineX, 540);
    EXPECT_EQ(posXOf(text, "LyricHighlight_0"), lineX);
}

TEST(AssTest, AssConstructorStartsLyricLinesAtMarginGivenNoAlign) {
    // Given
    std::vector<Token> tokens = {
        {1, "Hello", 0, 500, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then
    EXPECT_EQ(posXOf(ass.text(), "LyricText"), 50);
}

TEST(AssTest, AssConstructorSpacesLinesByLineHeightGivenOne) {
    // Given: the square cover ends at 1080, so the lyrics start at 1155
    std::vector<Token> tokens = {
        {1, "One", 0, 500, 0, 0},
        {2, "Two", 500, 1000, 1, 0}
    };
    ProjectData data = createTestProjectData(tokens, {"#FF0000"});
    data.layout.lineHeight = 100;

    // When
    const Ass ass(data);
    const std::string text = ass.text();

    // Then: the second line, and its highlight, are one line height below the first
    EXPECT_NE(text.find(",LyricText,,0,0,0,,{\\pos(50,1155)"), std::string::npos);
    EXPECT_NE(text.find(",LyricText,,0,0,0,,{\\pos(50,1255)"), std::string::npos);
    EXPECT_NE(text.find(",LyricHighlight_0,,0,0,0,,{\\pos(50,1255)"), std::string::npos);
}

TEST(AssTest, AssConstructorScalesFontSizesSoLibassDrawsThemAtTheProjectsSize) {
    // Given: DejaVu Sans Mono's ascender to descender is 2384/2048 of its em
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens, {"#FF0000"});

    // When
    const Ass ass(data);
    const std::string text = ass.text();

    // Then: 48, 64 and 36 grow by that much
    EXPECT_NE(text.find("Style: LyricText,DejaVu Sans Mono,55.875,"), std::string::npos);
    EXPECT_NE(text.find("Style: LyricHighlight_0,DejaVu Sans Mono,55.875,"), std::string::npos);
    EXPECT_NE(text.find("Style: HeaderTitle,DejaVu Sans Mono,74.5,"), std::string::npos);
    EXPECT_NE(text.find("Style: HeaderArtist,DejaVu Sans Mono,41.9062,"), std::string::npos);
}

TEST(AssTest, AssConstructorSizesHeaderBoxByTheFontsLineHeights) {
    // Given: DejaVu Sans Mono's lines are 2384/2048 of its size, and the square
    // cover ends at 1080
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);
    const std::string text = ass.text();

    // Then: the title's line (64 → 75) ends on the border and the artist's
    // (36 → 42) begins there, so the box is 117 tall from 1005
    const std::size_t box = text.find(",HeaderBackground,");
    ASSERT_NE(box, std::string::npos);
    const std::string line = text.substr(box, text.find('\n', box) - box);
    EXPECT_NE(line.find(",1005)"), std::string::npos) << line;
    EXPECT_NE(line.find(" 117 0 117"), std::string::npos) << line;
}

namespace {
// Twenty one-word lines, a line every half second: more than the 11 that fit
// between the lyrics' top (1155) and the bottom margin with a 60 line height
std::vector<Token> twentyLines() {
    std::vector<Token> tokens;
    for (int i = 0; i < 20; ++i) {
        tokens.push_back({i + 1, "w" + std::to_string(i), i * 500, i * 500 + 400, i, std::nullopt});
    }
    return tokens;
}
}

TEST(AssTest, AssConstructorDoesNotScrollGivenLinesThatFit) {
    // Given
    std::vector<Token> tokens = {
        {1, "one", 0, 100, 0, std::nullopt},
        {2, "two", 100, 200, 1, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then: each line is shown once, all song long, with nothing moving or cut off
    EXPECT_EQ(ass.text().find("\\move("), std::string::npos);
    EXPECT_EQ(ass.text().find("\\clip("), std::string::npos);
}

TEST(AssTest, AssConstructorScrollsGivenMoreLinesThanFit) {
    // Given
    const ProjectData data = createTestProjectData(twentyLines());

    // When
    const Ass ass(data);
    const std::string text = ass.text();

    // Then: the first line stays put until the fifth line (at 2s) moves the
    // sung line a third of the way down, then slides up a line over 300ms
    EXPECT_NE(text.find("0:00:00.00,0:00:02.00,LyricText,,0,0,0,,{\\pos(50,1155)\\clip(0,1155,1080,1815)"),
              std::string::npos) << text;
    EXPECT_NE(text.find("0:00:02.00,0:00:02.50,LyricText,,0,0,0,,{\\move(50,1155,50,1095,0,300)\\clip(0,1155,1080,1815)"),
              std::string::npos) << text;
    // It stops scrolling once the last line is at the bottom, from the 13th line (6s)
    EXPECT_NE(text.find("0:00:06.00,0:00:10.50,LyricText,,0,0,0,,{\\move(50,1815,50,1755,0,300)\\clip(0,1155,1080,1815)\\q2}w19"),
              std::string::npos) << text;
    EXPECT_EQ(text.find("0:00:06.50,"), std::string::npos);
}

TEST(AssTest, AssConstructorScrollsHighlightsWithTheirLines) {
    // Given: a rhymed word on the 16th line, sung once the scrolling has stopped
    std::vector<Token> tokens = twentyLines();
    tokens.at(15).rhymeIndex = 0;
    const ProjectData data = createTestProjectData(tokens, {"#FF0000"});

    // When
    const Ass ass(data);
    const std::string text = ass.text();

    // Then: it's drawn where its line has scrolled to, from when it's sung
    const std::size_t highlight = text.find("Dialogue: 0,0:00:07.50,0:00:10.50,");
    ASSERT_NE(highlight, std::string::npos) << text;
    const std::string line = text.substr(highlight, text.find('\n', highlight) - highlight);
    EXPECT_NE(line.find(",1515)\\clip(0,1155,1080,1815)"), std::string::npos) << line;
}

TEST(AssTest, AssConstructorOpensOnTheFirstLinesGivenUntimedLyrics) {
    // Given: twenty lines that all start at 0
    std::vector<Token> tokens = twentyLines();
    for (Token& token : tokens) {
        token.startMs = 0;
        token.endMs = 0;
    }
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);

    // Then: the first line is shown at the top, and nothing scrolls
    EXPECT_NE(ass.text().find("{\\pos(50,1155)\\clip(0,1155,1080,1815)\\q2}w0"), std::string::npos) << ass.text();
    EXPECT_EQ(ass.text().find("\\move("), std::string::npos);
}

namespace {

// The y of the \pos in the dialogue line that contains needle
int posYOf(const std::string& text, const std::string& needle) {
    const std::size_t at = text.find(needle);
    if (at == std::string::npos) {
        ADD_FAILURE() << "No dialogue contains " << needle;
        return -1;
    }
    const std::size_t lineStart = text.rfind('\n', at) + 1;
    const std::size_t pos = text.find("\\pos(", lineStart);
    return std::stoi(text.substr(text.find(',', pos) + 1));
}

// The width of the header background's box
int headerBoxWidth(const std::string& text) {
    const std::size_t box = text.find(",HeaderBackground,");
    const std::size_t shape = text.find("m 0 0 l ", box);
    return std::stoi(text.substr(shape + 8));
}

} // namespace

TEST(AssTest, AssConstructorSpacesLinesByFontHeightGivenNoLineHeight) {
    // Given: a project that skipped validation, with no line height
    std::vector<Token> tokens = {
        {1, "One", 0, 500, 0, std::nullopt},
        {2, "Two", 500, 1000, 1, 0}
    };
    ProjectData data = createTestProjectData(tokens, {"#FF0000"});
    data.layout.lineHeight = 0;

    // When
    const Ass ass(data);
    const std::string text = ass.text();

    // Then: the second line, and its highlight, are about one (scaled 48 → 56)
    // font height below the first, rather than on top of it
    const int firstY = posYOf(text, ",LyricText,,0,0,0,,{\\pos(50,");
    const int secondY = posYOf(text, "}Two");
    EXPECT_EQ(firstY, 1155);
    EXPECT_GE(secondY - firstY, 50) << text;
    EXPECT_LE(secondY - firstY, 80) << text;
    EXPECT_EQ(posYOf(text, ",LyricHighlight_0,"), secondY);
}

TEST(AssTest, AssConstructorSizesHeaderBoxByTitleAdvanceWidth) {
    // Given: a title wider than the artist; DejaVu Sans Mono advances
    // 1233/2048 em a letter, and libass draws the title's em at its 64
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    ProjectData data = createTestProjectData(tokens);
    data.header.title = "WWWW";
    data.header.artist = "W";

    // When
    const Ass ass(data);

    // Then: 4 × 38.5 = 154 of text in the title's size (the lyrics' 48 would
    // give 116), plus 200 padding
    EXPECT_NEAR(headerBoxWidth(ass.text()), 354, 2) << ass.text();
}

TEST(AssTest, AssConstructorCountsTrailingSpacesInHeaderWidth) {
    // Given: the same title, once with a trailing space
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    ProjectData plain = createTestProjectData(tokens);
    plain.header.title = "WWWW";
    plain.header.artist = "W";
    ProjectData spaced = plain;
    spaced.header.title = "WWWW ";

    // When
    const int plainWidth = headerBoxWidth(Ass(plain).text());
    const int spacedWidth = headerBoxWidth(Ass(spaced).text());

    // Then: the space advances one more letter, as in the browser
    EXPECT_NEAR(spacedWidth - plainWidth, 38, 2);
}

TEST(AssTest, AssConstructorPlacesHighlightOnItsLineGivenGapInLineIndices) {
    // Given: a rhymed word on line 5, with no words on lines 1 to 4
    std::vector<Token> tokens = {
        {1, "first",  0,   500,  0, std::nullopt},
        {2, "second", 500, 1000, 5, 0}
    };
    const ProjectData data = createTestProjectData(tokens, {"#FF0000"});

    // When
    const Ass ass(data);
    const std::string text = ass.text();

    // Then: it's the second line shown, one line height down, and so is its highlight
    EXPECT_EQ(posYOf(text, ",LyricText,,0,0,0,,{\\pos(50,1215)\\q2}second"), 1215) << text;
    EXPECT_EQ(posYOf(text, ",LyricHighlight_0,"), 1215) << text;
}

TEST(AssTest, AssConstructorScrollsLinesStartingTogetherAsOneStep) {
    // Given: the fifth and sixth lines both start at 2s
    std::vector<Token> tokens = twentyLines();
    tokens.at(5).startMs = 2000;
    tokens.at(5).endMs = 2400;
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);
    const std::string text = ass.text();

    // Then: at 2s the lyrics slide up two lines at once, and hold until the
    // seventh line at 3s
    EXPECT_NE(text.find("0:00:02.00,0:00:03.00,LyricText,,0,0,0,,{\\move(50,1155,50,1035,0,300)\\clip(0,1155,1080,1815)\\q2}w0"),
              std::string::npos) << text;
    EXPECT_EQ(text.find("0:00:02.50,"), std::string::npos) << text;
}

TEST(AssTest, AssConstructorKeepsLineGivenLeadingEmptyWord) {
    // Given: the first line's only word is empty
    std::vector<Token> tokens = {
        {1, "",    0,   500,  0, std::nullopt},
        {2, "two", 500, 1000, 1, 0}
    };
    const ProjectData data = createTestProjectData(tokens, {"#FF0000"});

    // When
    const Ass ass(data);
    const std::string text = ass.text();

    // Then: the empty line still takes its place, so "two" is on the second
    EXPECT_EQ(posYOf(text, "}two"), 1215) << text;
    EXPECT_EQ(posYOf(text, ",LyricHighlight_0,"), 1215) << text;
}

namespace {

// A style's line, e.g. "Style: LyricText,..."
std::string styleLine(const std::string& text, const std::string& name) {
    const std::size_t style = text.find("Style: " + name + ",");
    return style == std::string::npos ? "" : text.substr(style, text.find('\n', style) - style);
}

// A style's fill (primary) color: its fourth field
std::string primaryColorOf(const std::string& line) {
    std::size_t at = 0;
    for (int field = 0; field < 3; ++field) {
        at = line.find(',', at) + 1;
    }
    return line.substr(at, line.find(',', at) - at);
}

} // namespace

TEST(AssTest, AssConstructorColorsLyricsAndHeaderTextGivenTextColors) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, 0}
    };
    ProjectData data = createTestProjectData(tokens, {"#FF0000"});
    data.layout.textColor = "#112233";
    data.header.textColor = "#FFFFFF";

    // When
    const Ass ass(data);
    const std::string text = ass.text();

    // Then: ASS colors are blue, green, red
    EXPECT_EQ(primaryColorOf(styleLine(text, "LyricText")), "&H00332211");
    EXPECT_EQ(primaryColorOf(styleLine(text, "HeaderTitle")), "&H00FFFFFF");
    EXPECT_EQ(primaryColorOf(styleLine(text, "HeaderArtist")), "&H00FFFFFF");
    // The highlight boxes keep their rhyme color
    EXPECT_EQ(primaryColorOf(styleLine(text, "LyricHighlight_0")), "&H000000FF");
}

TEST(AssTest, AssConstructorDrawsTextInBlackGivenNoTextColors) {
    // Given
    std::vector<Token> tokens = {
        {1, "test", 0, 100, 0, std::nullopt}
    };
    const ProjectData data = createTestProjectData(tokens);

    // When
    const Ass ass(data);
    const std::string text = ass.text();

    // Then
    for (const std::string name : {"LyricText", "HeaderTitle", "HeaderArtist"}) {
        EXPECT_EQ(primaryColorOf(styleLine(text, name)), "&H00000000") << name;
    }
}
