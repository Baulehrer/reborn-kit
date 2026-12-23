// A port without a game: shows every part of the menus and all looks with a drawn picture.
#include "reborn/shell.hpp"

#include <cmath>
#include <cstdio>
#include <exception>

namespace {

using namespace reborn;

Image testPicture(int width, int height, int time) {
    Image image(width, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int ball = (x - width / 2 - time % 60) * (x - width / 2 - time % 60) + (y - height / 2) * (y - height / 2) * 4;
            std::uint32_t colour = 0xFF000000U | static_cast<std::uint32_t>(y * 200 / height) << 8 | 0x60;
            if (x % 32 == 0 || y % 32 == 0) colour = 0xFF8090C0;
            if (ball < 40 * 40) colour = 0xFFFFD040;
            if (ball < 30 * 30) colour = 0xFFE03020;
            image.at(x, y) = colour;
        }
    }
    return image;
}

class Demo final : public Port {
public:
    std::vector<Entry> entries() override {
        Entry one{"one", "Demo One", {"First part", "Erster Teil"}, {}, testPicture(320, 256, 0), {testPicture(320, 256, 20), testPicture(320, 256, 50)}, {}, true, {}};
        Entry two{"two", "Demo Two", {"Second part", "Zweiter Teil"}, {}, {}, {}, {}, false, {}};
        return {one, two};
    }
    std::vector<Disk> disks() override { return {{{"Disk 1", "Diskette 1"}, true, {}}, {{"Disk 2", "Diskette 2"}, false, {}}}; }
    std::vector<ImportNote> import(const std::vector<std::filesystem::path>& files) override {
        return {{true, Text("Disk 1", "Diskette 1")}, {false, Text(std::to_string(files.size()) + " unknown", std::to_string(files.size()) + " unbekannt")}};
    }
    Text diskHelp() override { return {"Choose the ADF files of both disks.", "Wähle die ADF-Dateien beider Disketten."}; }
    std::vector<Control> controls() override {
        return {{{"Fire", "Feuer"}, [this] { return keyName(fire, Language::german); }, [] { return buttonName(SDL_GAMEPAD_BUTTON_SOUTH); },
                 [this](SDL_Scancode key) { fire = key; }, {}},
                {{"Move", "Bewegen"}, [] { return std::string("Pfeiltasten"); }, [] { return std::string("Stick"); }, {}, {}}};
    }
    void resetControls() override { fire = SDL_SCANCODE_SPACE; }
    std::vector<Text> about() override { return {{"A demonstration.", "Eine Vorführung."}}; }
    std::vector<Slot> slots() override { return {{{"Slot 1", "Platz 1"}, "10:30", true, testPicture(320, 256, 3)}, {{"Slot 2", "Platz 2"}, {}, false, {}}}; }

    SDL_Scancode fire = SDL_SCANCODE_SPACE;
};

}  // namespace

int main(int, char** argv) {
    try {
        Demo demo;
        Theme theme;
        theme.title = "Demo Reborn";
        Settings defaults;
        defaults.language = Language::german;
        defaults.fullscreen = false;
        Shell shell(demo, theme, argv[1] != nullptr ? argv[1] : "gallery.txt", defaults);
        Choice choice = shell.startMenu();
        for (int time = 0; choice.what != Choice::What::quit; ++time) {
            const Image picture = testPicture(320, 256, time);
            shell.show({picture.pixels.data(), picture.width, picture.height});
            SDL_Event event;
            while (shell.next(event)) {
            }
            if (shell.wantsMenu()) {
                choice = shell.pauseMenu();
            }
            if (choice.what == Choice::What::startMenu) {
                choice = shell.startMenu();
            }
            if (shell.wantsQuit()) {
                break;
            }
        }
    } catch (const std::exception& problem) {
        std::printf("%s\n", problem.what());
        return 1;
    }
    return 0;
}
