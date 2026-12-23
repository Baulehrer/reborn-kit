// The state behind the Shell. shell.cpp has the events, menus.cpp what is drawn.
#pragma once

#include "reborn/shell.hpp"
#include "ui.hpp"

#include <array>
#include <deque>
#include <map>
#include <mutex>
#include <optional>

namespace reborn {

struct Shell::Impl {
    enum class View { home, disks, controls, about };
    enum class Drawer { none, picture, sound, game };
    enum class Page { resume, slots, picture, sound, controls, game, startMenu, quit };

    // One line of options.
    struct Row {
        std::string id;
        std::string label;
        std::vector<std::string> choices;  // empty: slider
        int value = 0;
        std::function<void(int)> set;
        std::string note;
        int least = 0;
        int most = 100;
        int step = 5;
        std::string unit = " %";
    };

    // Files chosen in the dialog; it answers from another thread and maybe after the shell is gone.
    struct Dialog {
        std::mutex mutex;
        std::vector<std::filesystem::path> files;
        bool open = false;
        std::string pattern;
        std::string name;
        SDL_DialogFileFilter filter{};
    };

    Impl(Port& p, Theme t, std::filesystem::path f, const Settings& defaults);

    // --- Events and time (shell.cpp)
    bool common(const SDL_Event& event);        // true: not for the game
    void menuEvent(const SDL_Event& event);
    void readMenuInput(bool pausing);
    void waitForNext(Uint64 started);
    void runScript();
    void changed(bool now = false);
    void save(bool now);
    void nextLook();
    void toggleFullscreen();
    void openDialog(bool folder);
    [[nodiscard]] std::string diskWord() const;
    void importFiles(const std::vector<std::filesystem::path>& files);
    void refresh();
    void enterMenu();
    void leaveMenu();

    // --- What is drawn (menus.cpp)
    [[nodiscard]] std::string say(const char* english, const char* german) const;
    [[nodiscard]] std::string say(const Text& text) const { return text.in(settings.language); }
    void drawToast(Canvas& canvas);
    void drawStart(Canvas& canvas);
    void drawPause(Canvas& canvas);
    void drawHead(Canvas& canvas, float left, float width);
    void drawHome(Canvas& canvas, const Rect& area);
    [[nodiscard]] std::vector<Row> pictureRows();
    [[nodiscard]] std::vector<Row> soundRows();
    [[nodiscard]] std::vector<Row> gameRows();
    void addOptions(std::vector<Row>& rows, Option::Tab tab);
    void drawRows(Canvas& canvas, const Rect& area, const std::string& id, const std::vector<Row>& rows);
    void drawControls(Canvas& canvas, const Rect& area);
    void drawSlots(Canvas& canvas, const Rect& area);
    void drawDisks(Canvas& canvas, const Rect& area);
    void drawAbout(Canvas& canvas, const Rect& area);
    void openOutside(const std::string& target);
    [[nodiscard]] const Entry* chosenEntry() const;

    Port& port;
    Theme theme;
    std::filesystem::path file;
    Settings settings;
    std::unique_ptr<Video> video;
    Ui ui;
    Image background;
    std::map<SDL_JoystickID, SDL_Gamepad*> gamepads;

    bool quit = false;
    bool menuWanted = false;
    bool keepKeys = false;
    bool focused = true;
    bool inMenu = false;
    bool starting = false;  // the start menu is open
    bool dirty = false;
    Uint64 dirtySince = 0;

    // For the menus
    std::vector<Entry> entries;
    std::vector<Disk> disks;
    std::vector<Slot> slots;
    std::vector<Control> controls;
    std::string entry;
    View view = View::home;
    Drawer drawer = Drawer::none;
    Page page = Page::resume;
    Rect pageArea{};
    bool enterPage = false;  // move the focus into the page
    std::vector<ImportNote> notes;
    std::string slotNote;
    std::optional<Choice> decision;
    std::shared_ptr<Dialog> dialog = std::make_shared<Dialog>();
    std::vector<std::filesystem::path> dropped;
    int captureRow = -1;  // waits for a key or button for this control
    bool captureButton = false;

    UiInput input;
    SDL_FPoint pointer{};  // in pixels
    int stickX = 0, stickY = 0;
    int heldX = 0, heldY = 0;
    Uint64 repeatAt = 0;
    bool cursorBefore = true;
    bool relativeBefore = false;
    bool active = true;  // something happened, draw without waiting

    std::string toast;
    Uint64 toastUntil = 0;
    Uint64 nextPicture = 0;  // of the game, in nanoseconds
    Uint64 lastPicture = 0;

    std::deque<std::string> script;
    bool scripted = false;
    std::uint64_t scriptNext = 0;
    std::multimap<std::uint64_t, SDL_Event> scriptReleases;
};

}  // namespace reborn
