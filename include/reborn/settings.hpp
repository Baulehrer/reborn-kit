// The options every port has, stored as a small text file together with those of the port itself.
#pragma once

#include <filesystem>
#include <map>
#include <string>

namespace reborn {

enum class Language { english, german };

// A text in both languages.
struct Text {
    std::string english;
    std::string german;

    Text() = default;
    Text(std::string both) : english(both), german(std::move(both)) {}
    Text(const char* both) : english(both), german(both) {}
    Text(std::string en, std::string de) : english(std::move(en)), german(std::move(de)) {}

    [[nodiscard]] const std::string& in(Language language) const {
        return language == Language::german ? german : english;
    }
    [[nodiscard]] bool empty() const { return english.empty() && german.empty(); }
};

// The shape of the picture.
enum class Format {
    original,  // 4:3, as on a television
    pixel,     // square pixels, enlarged by whole numbers
    wide,      // 16:9: more of the game where there is more, otherwise a frame at the sides
};

// The five looks. All ports have the same ones.
enum class Look { original, retro, retroPlus, enhanced, enhancedPlus };
inline constexpr int kLooks = 5;
[[nodiscard]] Text nameOf(Look look);

struct Settings {
    Language language = Language::english;
    bool fullscreen = true;
    Format format = Format::original;
    Look look = Look::original;
    int glow = 0;       // 0..100
    int volume = 80;    // 0..100, of everything
    int music = 100;    // 0..100
    int effects = 100;  // 0..100
    int stereo = 60;    // 0: mono, 100: the hard stereo of the Amiga
    bool pauseInBackground = true;
    std::map<std::string, std::string> extra;  // of the port

    [[nodiscard]] bool operator==(const Settings&) const = default;

    [[nodiscard]] int number(const std::string& name, int otherwise) const;
    void set(const std::string& name, int value) { extra[name] = std::to_string(value); }
};

// Missing files, missing lines and damaged values leave the defaults.
[[nodiscard]] Settings readSettings(const std::filesystem::path& file, const Settings& defaults);
// Replaces the file only after everything has been written. Returns false on failure.
bool writeSettings(const std::filesystem::path& file, const Settings& settings);

[[nodiscard]] Language systemLanguage();

}  // namespace reborn
