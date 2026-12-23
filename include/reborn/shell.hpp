// Start menu, menu of the running game, import of disks and all common options. A port describes itself with a
// Port and lets the Shell do the rest.
#pragma once

#include "reborn/canvas.hpp"
#include "reborn/settings.hpp"
#include "reborn/theme.hpp"
#include "reborn/video.hpp"

#include <SDL3/SDL.h>

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reborn {

// One choice at the left of the start menu: a game, a table, an edition, a saved game.
struct Entry {
    std::string id;
    Text title;
    Text subtitle;
    Text heading;               // above the start button; empty: title
    Image cover;
    std::vector<Image> shots;   // up to two
    Text status;                // empty: "Ready to play"
    bool playable = true;       // false: the start button leads to the disks
    Text startLabel;            // empty: "Start game"
};

struct Disk {
    Text name;
    bool present = false;
    Text note;
};

struct ImportNote {
    bool good = false;
    Text text;
};

// An option of the port itself, shown among the common ones.
struct Option {
    enum class Tab { picture, sound, game };
    Tab tab = Tab::game;
    Text label;
    std::vector<Text> choices;  // empty: a slider from least to most
    std::function<int()> get;   // number of the choice or value of the slider
    std::function<void(int)> set;
    int least = 0;
    int most = 100;
    int step = 5;
    std::string unit = " %";
};

struct Control {
    Text action;
    std::function<std::string()> key;     // what to press now
    std::function<std::string()> button;  // the same for a gamepad
    std::function<void(SDL_Scancode)> setKey;         // empty: fixed
    std::function<void(SDL_GamepadButton)> setButton;
};

struct Slot {
    Text title;
    Text detail;
    bool used = false;
    Image picture;
    bool writable = true;  // false: may only be loaded, for example a backup
};

// Something to open outside of the game: a manual, a page.
struct Link {
    Text label;
    std::string target;  // address, or the path of a file
};

class Port {
public:
    virtual ~Port() = default;

    [[nodiscard]] virtual std::vector<Entry> entries() = 0;
    [[nodiscard]] virtual std::vector<Disk> disks() = 0;
    [[nodiscard]] virtual std::vector<ImportNote> import(const std::vector<std::filesystem::path>& files) = 0;
    [[nodiscard]] virtual Text diskHelp() = 0;
    [[nodiscard]] virtual std::string fileKinds() { return "adf;ADF"; }  // for the dialog
    [[nodiscard]] virtual std::vector<Control> controls() = 0;
    virtual void resetControls() {}
    [[nodiscard]] virtual std::vector<Text> about() = 0;  // paragraphs
    [[nodiscard]] virtual std::vector<Link> links() { return {}; }  // above them
    [[nodiscard]] virtual std::vector<Option> options() { return {}; }

    // Which of the common options do something.
    struct Abilities {
        bool volume = true;
        bool music = false;
        bool effects = false;
        bool stereo = true;
        bool languageInGame = true;  // may change while a game is running
        bool decorates = false;
        bool folders = false;        // the game may also be imported from a folder
        bool disks = true;           // false: the game comes as files of any kind, not only on disks
    };
    [[nodiscard]] virtual Abilities abilities() { return {}; }

    // Saved games in the menu of the running game.
    [[nodiscard]] virtual std::vector<Slot> slots() { return {}; }
    virtual bool save(int /*slot*/) { return false; }
    virtual bool load(int /*slot*/) { return false; }

    virtual void settingsChanged() {}

    // Draws beside the running game, for example scores. Only with Abilities::decorates.
    virtual void decorate(Canvas& /*canvas*/) {}
};

struct Choice {
    enum class What { start, resume, startMenu, quit };
    What what = What::quit;
    std::string entry;  // of the start menu
};

class Shell {
public:
    // Opens the window. The settings are read from the file and written after every change.
    Shell(Port& port, Theme theme, std::filesystem::path settingsFile, const Settings& defaults);
    ~Shell();
    Shell(const Shell&) = delete;
    Shell& operator=(const Shell&) = delete;

    [[nodiscard]] Settings& settings();
    void settingsChanged();  // after the port changed them itself
    [[nodiscard]] Video& video();
    [[nodiscard]] Language language();
    [[nodiscard]] const Theme& theme() const;

    // Both run until the player has decided.
    Choice startMenu();
    Choice pauseMenu();

    // Shows a picture of the game, with a short message on it if there is one.
    void show(const Frame& frame, const Dots* dots = nullptr);
    void message(Text text);

    // The next event for the game. The shell keeps F10, F11 and all of the window for itself.
    bool next(SDL_Event& event);
    // The player wants the menu: Esc, Start, or the window lost the focus. Asks once.
    [[nodiscard]] bool wantsMenu();
    [[nodiscard]] bool wantsQuit() const;
    [[nodiscard]] bool focused() const;
    [[nodiscard]] std::vector<SDL_Gamepad*> gamepads() const;  // the connected ones
    // Waits until it is time for the next picture of the game; 0: as fast as the screen shows them. Returns the
    // seconds since the last picture, never more than a tenth. In test scripts time does not depend on the computer.
    double pace(double picturesPerSecond);
    // Esc and Start belong to the game for a while, for example to leave an intro.
    void keepMenuKeys(bool keep);

    void import(const std::vector<std::filesystem::path>& files);
    void openAt(const std::string& entry);  // chosen when the start menu opens

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

[[nodiscard]] std::string keyName(SDL_Scancode key, Language language);
[[nodiscard]] std::string buttonName(SDL_GamepadButton button);

// Folder for the files of a port: ~/.local/share/NAME, %APPDATA%\NAME or ~/Library/Application Support/NAME.
[[nodiscard]] std::filesystem::path userFolder(const std::string& name);

}  // namespace reborn
