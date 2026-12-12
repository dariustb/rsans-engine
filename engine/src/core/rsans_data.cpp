#include <rsans_data.h>

#include <nlohmann/json.hpp>
#include <sndfile.h>
#include <stb_image.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

using json = nlohmann::json;

double getAudioDuration(const std::string& audioPath) {
    SF_INFO info{};
    SNDFILE* f = sf_open(audioPath.c_str(), SFM_READ, &info);
    if (!f) return -1.0;

    double seconds =
        static_cast<double>(info.frames) / info.samplerate;

    sf_close(f);
    return seconds;
}

namespace {

bool isExistingFile(const std::string& path) {
    std::error_code ec;
    return std::filesystem::is_regular_file(path, ec);
}

// True if libsndfile can open the file. RSANS only accepts audio it can read,
// so audio.length can always be measured. libsndfile 1.2 reads WAV, FLAC,
// OGG/Vorbis, Opus, MP3 and AIFF, but not AAC/M4A.
bool isReadableAudio(const std::string& path) {
    SF_INFO info{};
    SNDFILE* file = sf_open(path.c_str(), SFM_READ, &info);
    if (file == nullptr) {
        return false;
    }
    sf_close(file);
    return true;
}

// True if stb_image (used by rsans_ass.cpp to size the cover) can read the
// file as an image. Only reads the header, so it is cheap.
bool isReadableImage(const std::string& path) {
    int width = 0;
    int height = 0;
    int channels = 0;
    return stbi_info(path.c_str(), &width, &height, &channels) != 0;
}

bool isHexColor(const std::string& value) {
    if (value.size() != 7 || value[0] != '#') {
        return false;
    }
    return std::all_of(value.begin() + 1, value.end(),
                       [](unsigned char c) { return std::isxdigit(c) != 0; });
}

}

Token::Token(int id, const std::string& text,int startMs, int endMs, int lineIndex, const std::optional<int>& rhymeIndex)
: id(id)
, text(text)
, startMs(startMs)
, endMs(endMs)
, lineIndex(lineIndex)
, rhymeIndex(rhymeIndex)
{}

Color::Color(const std::string& hexValue)
: d_hex(hexValue)
, d_ass(toAss(hexValue))
{}

std::string Color::hex() const {
    return d_hex;
}

std::string Color::ass() const {
    return d_ass;
}

std::string Color::toAss(const std::string& hexValue) {
    // Validation reports a bad color, naming its field; a color can't be drawn
    // until it has passed, so this only needs to not fail
    if (!isHexColor(hexValue)) {
        return "";
    }
    const std::string hex = hexValue.substr(1);
    const std::string r = hex.substr(0, 2);
    const std::string g = hex.substr(2, 2);
    const std::string b = hex.substr(4, 2);
    return "&H00" + b + g + r;
}

namespace {

// The message of a JSON library error, without the library's own prefix: e.g.
// "[json.exception.out_of_range.403] (/header) key 'title' not found"
std::string projectFileError(const json::exception& error) {
    const std::string message = error.what();
    const std::size_t prefixEnd = message.find("] ");
    const std::string reason = prefixEnd == std::string::npos ? message : message.substr(prefixEnd + 2);
    return "Invalid project file: " + reason;
}

}

ProjectData::ProjectData(const std::string& jsonContent) {
    try {
        const json j = json::parse(jsonContent);

        const json& headerJson = j.at("header");
        header.fontName = headerJson.at("fontName").get<std::string>();
        header.fontPath = headerJson.at("fontPath").get<std::string>();
        header.title = headerJson.at("title").get<std::string>();
        header.titleSize = headerJson.at("titleSize").get<int>();
        header.artist = headerJson.at("artist").get<std::string>();
        header.artistSize = headerJson.at("artistSize").get<int>();
        header.media = headerJson.at("media").get<std::string>();
        if (headerJson.contains("mediaHeight") && !headerJson.at("mediaHeight").is_null()) {
            header.mediaHeight = headerJson.at("mediaHeight").get<int>();
        }
        if (headerJson.contains("mediaOffset") && !headerJson.at("mediaOffset").is_null()) {
            header.mediaOffset = headerJson.at("mediaOffset").get<int>();
        }
        if (headerJson.contains("background") && !headerJson.at("background").is_null()) {
            header.background = headerJson.at("background").get<std::string>();
        }
        if (headerJson.contains("textColor") && !headerJson.at("textColor").is_null()) {
            header.textColor = headerJson.at("textColor").get<std::string>();
        }
        if (headerJson.contains("width") && !headerJson.at("width").is_null()) {
            header.width = headerJson.at("width").get<int>();
        }

        const json& audioJson = j.at("audio");
        audio.path = audioJson.at("path").get<std::string>();
        audio.length = audioJson.at("length").is_null()
            ? getAudioDuration(audio.path)
            : audioJson.at("length").get<double>();

        const json& videoJson = j.at("video");
        video.width = videoJson.at("width").get<int>();
        video.height = videoJson.at("height").get<int>();
        video.background = videoJson.at("background").get<std::string>();

        const json& layoutJson = j.at("layout");
        layout.fontName = layoutJson.at("fontName").get<std::string>();
        layout.fontPath = layoutJson.at("fontPath").get<std::string>();
        layout.fontSize = layoutJson.at("fontSize").get<int>();
        layout.lineHeight = layoutJson.at("lineHeight").get<int>();
        if (layoutJson.contains("align") && !layoutJson.at("align").is_null()) {
            layout.align = layoutJson.at("align").get<std::string>();
        }
        if (layoutJson.contains("textColor") && !layoutJson.at("textColor").is_null()) {
            layout.textColor = layoutJson.at("textColor").get<std::string>();
        }

        model.base = j.at("model").at("path").get<std::string>();

        if (j.contains("cmudict") && !j.at("cmudict").is_null()) {
            cmudict = j.at("cmudict").get<std::string>();
        }

        for (const auto& tokenJson : j.at("tokens")) {
            const json& rhymeJson = tokenJson.at("rhymeIndex");
            const std::optional<int> tokenRhymeIndex = rhymeJson.is_null()
                ? std::optional<int>{}
                : rhymeJson.get<int>();

            Token token(
                tokenJson.at("id").get<int>(),
                tokenJson.at("text").get<std::string>(),
                tokenJson.at("startMs").get<int>(),
                tokenJson.at("endMs").get<int>(),
                tokenJson.at("lineIndex").get<int>(),
                tokenRhymeIndex
            );
            if (tokenJson.contains("anchored") && tokenJson.at("anchored").is_boolean()) {
                token.anchored = tokenJson.at("anchored").get<bool>();
            }
            if (tokenJson.contains("endSet") && tokenJson.at("endSet").is_boolean()) {
                token.endSet = tokenJson.at("endSet").get<bool>();
            }

            tokens.push_back(token);
        }

        for (const auto& colorJson : j.at("colorSwatch")) {
            colorSwatch.emplace_back(colorJson.get<std::string>());
        }
    } catch (const json::exception& error) {
        throw std::runtime_error(projectFileError(error));
    }
}

std::string ProjectData::toJson() const {
    json j;

    j["header"]["fontName"] = header.fontName;
    j["header"]["fontPath"] = header.fontPath;
    j["header"]["title"] = header.title;
    j["header"]["titleSize"] = header.titleSize;
    j["header"]["artist"] = header.artist;
    j["header"]["artistSize"] = header.artistSize;
    j["header"]["media"] = header.media;
    if (header.mediaHeight != 0) {
        j["header"]["mediaHeight"] = header.mediaHeight;  // Optional: older projects don't have it
    }
    if (header.mediaOffset != 0) {
        j["header"]["mediaOffset"] = header.mediaOffset;
    }
    if (!header.background.empty()) {
        j["header"]["background"] = header.background;
    }
    if (!header.textColor.empty()) {
        j["header"]["textColor"] = header.textColor;
    }
    if (header.width != 0) {
        j["header"]["width"] = header.width;
    }

    j["audio"]["path"] = audio.path;
    j["audio"]["length"] = audio.length;

    j["video"]["width"] = video.width;
    j["video"]["height"] = video.height;
    j["video"]["background"] = video.background;

    j["layout"]["fontName"] = layout.fontName;
    j["layout"]["fontPath"] = layout.fontPath;
    j["layout"]["fontSize"] = layout.fontSize;
    j["layout"]["lineHeight"] = layout.lineHeight;
    if (!layout.align.empty() && layout.align != "left") {
        j["layout"]["align"] = layout.align;  // Optional: left when it's left out
    }
    if (!layout.textColor.empty()) {
        j["layout"]["textColor"] = layout.textColor;
    }

    j["model"]["path"] = model.base;

    if (!cmudict.empty()) {
        j["cmudict"] = cmudict;
    } else {
        j["cmudict"] = nullptr;
    }

    j["tokens"] = json::array();
    for (const auto& token : tokens) {
        json tokenJson;
        tokenJson["id"] = token.id;
        tokenJson["text"] = token.text;
        tokenJson["startMs"] = token.startMs;
        tokenJson["endMs"] = token.endMs;
        tokenJson["lineIndex"] = token.lineIndex;
        tokenJson["rhymeIndex"] = token.rhymeIndex.has_value()
            ? json(token.rhymeIndex.value())
            : json(nullptr);
        if (token.anchored) {
            tokenJson["anchored"] = true;  // Optional: left out for words that aren't
        }
        if (token.endSet) {
            tokenJson["endSet"] = true;
        }
        j["tokens"].push_back(tokenJson);
    }

    j["colorSwatch"] = json::array();
    for (const auto& color : colorSwatch) {
        j["colorSwatch"].push_back(color.hex());
    }

    // Text that isn't valid UTF-8 is replaced (with U+FFFD) rather than
    // making the whole project impossible to save
    return j.dump(-1, ' ', false, json::error_handler_t::replace);
}

namespace {

// Collects validation errors. Each check* function covers one part of the
// project, so the project-wide and per-step validations can share them.
class Validator {
  private:
    std::vector<ValidationError> d_errors;

  public:
    void addError(const std::string& field, const std::string& message) {
        d_errors.push_back({field, message});
    }

    void requireText(const std::string& field, const std::string& value) {
        if (value.empty()) {
            addError(field, "is required");
        }
    }

    void requireFile(const std::string& field, const std::string& path) {
        if (path.empty()) {
            addError(field, "is required");
        } else if (!isExistingFile(path)) {
            addError(field, "file not found: " + path);
        }
    }

    void optionalFile(const std::string& field, const std::string& path) {
        if (!path.empty() && !isExistingFile(path)) {
            addError(field, "file not found: " + path);
        }
    }

    void requirePositive(const std::string& field, int value) {
        if (value <= 0) {
            addError(field, "must be greater than 0");
        }
    }

    std::vector<ValidationError> errors() && {
        return std::move(d_errors);
    }
};

void checkHeader(const ProjectData& p, Validator& v) {
    v.requireText("header.fontName", p.header.fontName);
    v.requireFile("header.fontPath", p.header.fontPath);
    v.requireText("header.title", p.header.title);
    v.requirePositive("header.titleSize", p.header.titleSize);
    v.requireText("header.artist", p.header.artist);
    v.requirePositive("header.artistSize", p.header.artistSize);
    v.requireFile("header.media", p.header.media);
    // Only images are supported as the cover (not video)
    if (isExistingFile(p.header.media) && !isReadableImage(p.header.media)) {
        v.addError("header.media", "must be a PNG, JPEG, BMP, GIF or TGA image");
    }
    if (p.header.mediaHeight < 0) {
        v.addError("header.mediaHeight", "must not be negative");
    } else if (p.video.height > 0 && p.header.mediaHeight > p.video.height) {
        v.addError("header.mediaHeight", "must not be more than the video's height");
    }
    if (p.header.mediaOffset < 0) {
        v.addError("header.mediaOffset", "must not be negative");
    }
    if (!p.header.background.empty() && !isHexColor(p.header.background)) {
        v.addError("header.background", "must be a #RRGGBB color, got: " + p.header.background);
    }
    if (!p.header.textColor.empty() && !isHexColor(p.header.textColor)) {
        v.addError("header.textColor", "must be a #RRGGBB color, got: " + p.header.textColor);
    }
    if (p.header.width < 0) {
        v.addError("header.width", "must not be negative");
    } else if (p.video.width > 0 && p.header.width > p.video.width) {
        v.addError("header.width", "must not be more than the video's width");
    }
}

void checkAudioPath(const ProjectData& p, Validator& v) {
    v.requireFile("audio.path", p.audio.path);
    if (isExistingFile(p.audio.path) && !isReadableAudio(p.audio.path)) {
        v.addError("audio.path", "unsupported audio format; use WAV, FLAC, OGG, Opus, "
                                 "MP3 or AIFF (AAC/M4A is not supported)");
    }
}

void checkAudioLength(const ProjectData& p, Validator& v) {
    // Unusable audio is already reported by checkAudioPath, and its length
    // can't be measured, so a second error would only repeat the problem
    if (!isExistingFile(p.audio.path) || !isReadableAudio(p.audio.path)) {
        return;
    }
    if (p.audio.length <= 0.0) {
        v.addError("audio.length", "must be greater than 0");
    }
}

void checkVideo(const ProjectData& p, Validator& v) {
    // libx264's yuv420p output needs even dimensions
    v.requirePositive("video.width", p.video.width);
    v.requirePositive("video.height", p.video.height);
    if (p.video.width > 0 && p.video.width % 2 != 0) {
        v.addError("video.width", "must be an even number");
    }
    if (p.video.height > 0 && p.video.height % 2 != 0) {
        v.addError("video.height", "must be an even number");
    }
    v.requireText("video.background", p.video.background);
}

void checkLayout(const ProjectData& p, Validator& v) {
    v.requireText("layout.fontName", p.layout.fontName);
    v.requireFile("layout.fontPath", p.layout.fontPath);
    v.requirePositive("layout.fontSize", p.layout.fontSize);
    v.requirePositive("layout.lineHeight", p.layout.lineHeight);
    if (!p.layout.align.empty() && p.layout.align != "left" && p.layout.align != "center") {
        v.addError("layout.align", "must be left or center, got: " + p.layout.align);
    }
    if (!p.layout.textColor.empty() && !isHexColor(p.layout.textColor)) {
        v.addError("layout.textColor", "must be a #RRGGBB color, got: " + p.layout.textColor);
    }
}

void checkModel(const ProjectData& p, Validator& v) {
    v.requireFile("model.path", p.model.base);
}

void checkCmudict(const ProjectData& p, Validator& v, bool required) {
    if (required) {
        v.requireFile("cmudict", p.cmudict);
    } else {
        v.optionalFile("cmudict", p.cmudict);
    }
}

void checkColorSwatch(const ProjectData& p, Validator& v) {
    for (size_t i = 0; i < p.colorSwatch.size(); ++i) {
        if (!isHexColor(p.colorSwatch[i].hex())) {
            v.addError("colorSwatch[" + std::to_string(i) + "]",
                       "must be a #RRGGBB color, got: " + p.colorSwatch[i].hex());
        }
    }
}

void checkTokens(const ProjectData& p, Validator& v, bool required) {
    if (required && p.tokens.empty()) {
        v.addError("tokens", "no lyrics yet; run analyze first");
    }

    bool hasRhymes = false;
    for (size_t i = 0; i < p.tokens.size(); ++i) {
        const Token& token = p.tokens[i];
        const std::string field = "tokens[" + std::to_string(i) + "]";
        if (token.text.empty()) {
            v.addError(field + ".text", "must not be empty");
        }
        if (token.startMs < 0) {
            v.addError(field + ".startMs", "must not be negative");
        }
        if (token.endMs < token.startMs) {
            v.addError(field + ".endMs", "must not be before startMs");
        }
        if (token.lineIndex < 0) {
            v.addError(field + ".lineIndex", "must not be negative");
        }
        if (token.rhymeIndex.has_value()) {
            hasRhymes = true;
            if (token.rhymeIndex.value() < 0) {
                v.addError(field + ".rhymeIndex", "must not be negative");
            }
        }
    }

    // Rhyme groups are colored from the swatch, so one is needed once rhymes exist
    if (hasRhymes && p.colorSwatch.empty()) {
        v.addError("colorSwatch", "needs at least one color when tokens have rhyme groups");
    }
}

} // namespace

std::vector<ValidationError> ProjectData::validate() const {
    Validator v;
    checkHeader(*this, v);
    checkAudioPath(*this, v);
    checkAudioLength(*this, v);
    checkVideo(*this, v);
    checkLayout(*this, v);
    checkModel(*this, v);
    checkCmudict(*this, v, false);
    checkColorSwatch(*this, v);
    checkTokens(*this, v, false);
    return std::move(v).errors();
}

bool ProjectData::isValid() const {
    return validate().empty();
}

std::vector<ValidationError> ProjectData::validateForAnalyze() const {
    Validator v;
    checkAudioPath(*this, v);
    checkModel(*this, v);
    return std::move(v).errors();
}

std::vector<ValidationError> ProjectData::validateForRhyme() const {
    Validator v;
    checkCmudict(*this, v, true);
    checkTokens(*this, v, true);
    return std::move(v).errors();
}

std::vector<ValidationError> ProjectData::validateForExport() const {
    Validator v;
    checkHeader(*this, v);
    checkAudioPath(*this, v);
    checkAudioLength(*this, v);
    checkVideo(*this, v);
    checkLayout(*this, v);
    checkColorSwatch(*this, v);
    checkTokens(*this, v, true);
    return std::move(v).errors();
}

std::vector<ValidationError> ProjectData::validateForFull() const {
    // Everything analyze, rhyme, and export need, except tokens, which
    // analyze produces. Rhymes will be found, so a swatch is needed too.
    Validator v;
    checkHeader(*this, v);
    checkAudioPath(*this, v);
    checkAudioLength(*this, v);
    checkVideo(*this, v);
    checkLayout(*this, v);
    checkModel(*this, v);
    checkCmudict(*this, v, true);
    checkColorSwatch(*this, v);
    if (colorSwatch.empty()) {
        v.addError("colorSwatch", "needs at least one color to highlight rhymes");
    }
    return std::move(v).errors();
}
