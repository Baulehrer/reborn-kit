#include "reborn/settings.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <charconv>
#include <fstream>
#include <optional>
#include <string_view>

namespace reborn {
namespace {

std::optional<int> numberIn(std::string_view text) {
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size()) {
        return std::nullopt;
    }
    return value;
}

}  // namespace

Text nameOf(Look look) {
    switch (look) {
        case Look::original: return "Original";
        case Look::retro: return "Retro";
        case Look::retroPlus: return "Retro Plus";
        case Look::enhanced: return {"Enhanced", "Verbessert"};
        case Look::enhancedPlus: return {"Enhanced Plus", "Verbessert Plus"};
    }
    return {};
}

int Settings::number(const std::string& name, int otherwise) const {
    const auto found = extra.find(name);
    return found == extra.end() ? otherwise : numberIn(found->second).value_or(otherwise);
}

Settings readSettings(const std::filesystem::path& file, const Settings& defaults) {
    Settings settings = defaults;
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const auto equals = line.find('=');
        if (equals == std::string::npos || line.front() == '#') {
            continue;
        }
        const std::string name = line.substr(0, equals);
        const std::string value = line.substr(equals + 1);
        const std::optional<int> number = numberIn(value);
        const auto percent = [&](int& target) {
            if (number) {
                target = std::clamp(*number, 0, 100);
            }
        };
        const auto flag = [&](bool& target) {
            if (number) {
                target = *number != 0;
            }
        };
        if (name == "language") {
            settings.language = value == "de" ? Language::german : value == "en" ? Language::english : settings.language;
        } else if (name == "fullscreen") {
            flag(settings.fullscreen);
        } else if (name == "format") {
            if (number && *number >= 0 && *number <= 2) {
                settings.format = static_cast<Format>(*number);
            }
        } else if (name == "look") {
            if (number && *number >= 0 && *number < kLooks) {
                settings.look = static_cast<Look>(*number);
            }
        } else if (name == "glow") {
            percent(settings.glow);
        } else if (name == "volume") {
            percent(settings.volume);
        } else if (name == "music") {
            percent(settings.music);
        } else if (name == "effects") {
            percent(settings.effects);
        } else if (name == "stereo") {
            percent(settings.stereo);
        } else if (name == "pauseInBackground") {
            flag(settings.pauseInBackground);
        } else {
            settings.extra[name] = value;
        }
    }
    return settings;
}

bool writeSettings(const std::filesystem::path& file, const Settings& settings) {
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    std::filesystem::path draft = file;
    draft += ".new";
    {
        std::ofstream out(draft, std::ios::trunc);
        out << "language=" << (settings.language == Language::german ? "de" : "en") << '\n'
            << "fullscreen=" << settings.fullscreen << '\n'
            << "format=" << static_cast<int>(settings.format) << '\n'
            << "look=" << static_cast<int>(settings.look) << '\n'
            << "glow=" << settings.glow << '\n'
            << "volume=" << settings.volume << '\n'
            << "music=" << settings.music << '\n'
            << "effects=" << settings.effects << '\n'
            << "stereo=" << settings.stereo << '\n'
            << "pauseInBackground=" << settings.pauseInBackground << '\n';
        for (const auto& [name, value] : settings.extra) {
            out << name << '=' << value << '\n';
        }
        out.close();
        if (!out) {
            std::filesystem::remove(draft, error);
            return false;
        }
    }
    std::filesystem::rename(draft, file, error);
    return !error;
}

Language systemLanguage() {
    Language language = Language::english;
    int count = 0;
    SDL_Locale** locales = SDL_GetPreferredLocales(&count);
    if (locales != nullptr && count > 0 && std::string_view(locales[0]->language) == "de") {
        language = Language::german;
    }
    SDL_free(locales);
    return language;
}

}  // namespace reborn
