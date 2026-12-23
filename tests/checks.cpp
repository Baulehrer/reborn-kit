// Checks without a window.
#include "reborn/canvas.hpp"
#include "reborn/image.hpp"
#include "reborn/settings.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>

namespace {
int failures = 0;
void check(bool good, const char* what) {
    if (!good) {
        std::printf("FAILED: %s\n", what);
        ++failures;
    }
}
}  // namespace

int main() {
    using namespace reborn;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "reborn-kit-checks";
    std::filesystem::create_directories(folder);

    check(upper("Spielstände für Größe") == "SPIELSTÄNDE FÜR GRÖßE", "capital letters");

    Settings settings;
    settings.language = Language::german;
    settings.look = Look::enhancedPlus;
    settings.format = Format::wide;
    settings.glow = 35;
    settings.fullscreen = false;
    settings.set("lives", 7);
    check(writeSettings(folder / "settings.txt", settings), "settings written");
    const Settings again = readSettings(folder / "settings.txt", {});
    check(again == settings, "settings read back");
    check(again.number("lives", 3) == 7 && again.number("none", 3) == 3, "options of the port");
    std::ofstream(folder / "damaged.txt") << "look=99\nglow=abc\n\x01\xff=\nvolume=-5\n";
    const Settings damaged = readSettings(folder / "damaged.txt", {});
    check(static_cast<int>(damaged.look) < kLooks && damaged.glow == Settings{}.glow && damaged.volume >= 0, "damaged settings");
    check(readSettings(folder / "missing.txt", settings) == settings, "missing settings");

    Image image(5, 3, 0xFF102030);
    image.at(4, 2) = 0xFFFF0000;
    check(writePng(image, folder / "image.png"), "picture written");
    const Image read = readPng(folder / "image.png");
    check(read.width == 5 && read.height == 3 && read.pixels == image.pixels, "picture read back");
    check(readPng(folder / "damaged.txt").empty(), "damaged picture");

    std::filesystem::remove_all(folder);
    std::printf(failures == 0 ? "All checks passed.\n" : "%d checks failed.\n", failures);
    return failures == 0 ? 0 : 1;
}
