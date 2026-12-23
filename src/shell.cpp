#include "shell_impl.hpp"

#include "pattern.hpp"
#include "web.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace reborn {
namespace {

constexpr float kStickPushed = 0.55F;

std::filesystem::path pathOf(const char* utf8) {
    const std::string text = utf8 != nullptr ? utf8 : "";
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

using Answer = std::function<void(const char* const*)>;

void SDLCALL dialogDone(void* data, const char* const* files, int /*filter*/) {
    const std::unique_ptr<Answer> answer(static_cast<Answer*>(data));
    (*answer)(files);
}

}  // namespace

std::string keyName(SDL_Scancode key, Language language) {
    if (key == SDL_SCANCODE_UNKNOWN) {
        return "–";
    }
    static const std::map<SDL_Scancode, Text> kNames = {
        {SDL_SCANCODE_LEFT, {"Left", "Links"}},
        {SDL_SCANCODE_RIGHT, {"Right", "Rechts"}},
        {SDL_SCANCODE_UP, {"Up", "Hoch"}},
        {SDL_SCANCODE_DOWN, {"Down", "Runter"}},
        {SDL_SCANCODE_SPACE, {"Space", "Leertaste"}},
        {SDL_SCANCODE_RETURN, {"Enter", "Eingabe"}},
        {SDL_SCANCODE_KP_ENTER, {"Keypad Enter", "Eingabe (Ziffernblock)"}},
        {SDL_SCANCODE_BACKSPACE, {"Backspace", "Rücktaste"}},
        {SDL_SCANCODE_DELETE, {"Delete", "Entf"}},
        {SDL_SCANCODE_INSERT, {"Insert", "Einfg"}},
        {SDL_SCANCODE_ESCAPE, {"Esc", "Esc"}},
        {SDL_SCANCODE_TAB, {"Tab", "Tab"}},
        {SDL_SCANCODE_LSHIFT, {"Left Shift", "Umschalt links"}},
        {SDL_SCANCODE_RSHIFT, {"Right Shift", "Umschalt rechts"}},
        {SDL_SCANCODE_LCTRL, {"Left Ctrl", "Strg links"}},
        {SDL_SCANCODE_RCTRL, {"Right Ctrl", "Strg rechts"}},
        {SDL_SCANCODE_LALT, {"Left Alt", "Alt links"}},
        {SDL_SCANCODE_RALT, {"Right Alt", "Alt Gr"}},
        {SDL_SCANCODE_PAGEUP, {"Page Up", "Bild hoch"}},
        {SDL_SCANCODE_PAGEDOWN, {"Page Down", "Bild runter"}},
        {SDL_SCANCODE_HOME, {"Home", "Pos1"}},
        {SDL_SCANCODE_END, {"End", "Ende"}},
    };
    if (const auto found = kNames.find(key); found != kNames.end()) {
        return found->second.in(language);
    }
    // The letter printed on this key of the player's keyboard.
    const std::string name = SDL_GetKeyName(SDL_GetKeyFromScancode(key, SDL_KMOD_NONE, false));
    return name.empty() ? SDL_GetScancodeName(key) : name;
}

std::string buttonName(SDL_GamepadButton button) {
    switch (button) {
        case SDL_GAMEPAD_BUTTON_SOUTH: return "A";
        case SDL_GAMEPAD_BUTTON_EAST: return "B";
        case SDL_GAMEPAD_BUTTON_WEST: return "X";
        case SDL_GAMEPAD_BUTTON_NORTH: return "Y";
        case SDL_GAMEPAD_BUTTON_BACK: return "Back";
        case SDL_GAMEPAD_BUTTON_START: return "Start";
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return "LB";
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "RB";
        case SDL_GAMEPAD_BUTTON_LEFT_STICK: return "L3";
        case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "R3";
        case SDL_GAMEPAD_BUTTON_DPAD_UP: return "D-Pad Up";
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "D-Pad Down";
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "D-Pad Left";
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "D-Pad Right";
        case SDL_GAMEPAD_BUTTON_INVALID: return "–";
        default: return "#" + std::to_string(static_cast<int>(button));
    }
}

std::filesystem::path userFolder(const std::string& name) {
    char* found = SDL_GetPrefPath(nullptr, name.c_str());
    const std::filesystem::path folder = found != nullptr ? pathOf(found) : std::filesystem::path(name);
    SDL_free(found);
    return folder;
}

Shell::Impl::Impl(Port& p, Theme t, std::filesystem::path f, const Settings& defaults)
    : port(p), theme(std::move(t)), file(std::move(f)), settings(readSettings(file, defaults)) {
#ifdef __EMSCRIPTEN__
    web::start();
#endif
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        throw std::runtime_error(std::string("Cannot start SDL: ") + SDL_GetError());
    }
    if (const char* path = std::getenv("REBORN_SCRIPT")) {
        std::ifstream stream(path);
        for (std::string line; std::getline(stream, line);) {
            if (!line.empty() && line[0] != '#') {
                script.push_back(line);
            }
        }
        scripted = true;
    }
#ifdef __EMSCRIPTEN__
    settings.fullscreen = false;  // only after a click
#endif
    video = std::make_unique<Video>(theme.title, settings, theme);
    background = theme.background.empty() ? makeBackground(theme, 1280, 720) : theme.background;
}

// --- Settings --------------------------------------------------------------------------------------------

void Shell::Impl::changed(bool now) {
    video->apply(settings);
    port.settingsChanged();
    if (starting) {
        refresh();  // another language or saved game
    }
    dirty = true;
    dirtySince = SDL_GetTicks();
    save(now);
}

void Shell::Impl::save(bool now) {
    // A slider changes many times in a row.
    if (dirty && (now || SDL_GetTicks() - dirtySince > 400)) {
        dirty = false;
        if (!writeSettings(file, settings)) {
            SDL_Log("The settings could not be saved.");
        }
    }
}

void Shell::Impl::nextLook() {
    settings.look = static_cast<Look>((static_cast<int>(settings.look) + 1) % kLooks);
    changed(true);
    toast = say("Graphics: ", "Grafik: ") + say(nameOf(settings.look));
    toastUntil = SDL_GetTicks() + 1800;
}

void Shell::Impl::toggleFullscreen() {
    settings.fullscreen = !settings.fullscreen;
    changed(true);
}

// --- Events ----------------------------------------------------------------------------------------------

bool Shell::Impl::common(const SDL_Event& event) {
    switch (event.type) {
        case SDL_EVENT_QUIT: quit = true; return true;
        case SDL_EVENT_KEY_DOWN:
            if (captureRow >= 0) {
                return false;
            }
            if (event.key.key == SDLK_F10) {
                if (!event.key.repeat) {
                    nextLook();
                }
                return true;
            }
            if (event.key.key == SDLK_F11 || (event.key.key == SDLK_RETURN && (event.key.mod & SDL_KMOD_ALT) != 0)) {
                if (!event.key.repeat) {
                    toggleFullscreen();
                }
                return true;
            }
            if (!inMenu && !keepKeys && event.key.key == SDLK_ESCAPE) {
                menuWanted = menuWanted || !event.key.repeat;
                return true;
            }
            return false;
        case SDL_EVENT_GAMEPAD_ADDED:
            if (SDL_Gamepad* pad = SDL_OpenGamepad(event.gdevice.which)) {
                gamepads[event.gdevice.which] = pad;
            }
            return false;
        case SDL_EVENT_GAMEPAD_REMOVED:
            if (const auto found = gamepads.find(event.gdevice.which); found != gamepads.end()) {
                SDL_CloseGamepad(found->second);
                gamepads.erase(found);
            }
            stickX = stickY = 0;
            return false;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
            if (!inMenu && !keepKeys && event.gbutton.button == SDL_GAMEPAD_BUTTON_START) {
                menuWanted = true;
                return true;
            }
            return false;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            if (!scripted) {
                focused = false;
                menuWanted = menuWanted || (!inMenu && settings.pauseInBackground);
            }
            return false;
        case SDL_EVENT_WINDOW_FOCUS_GAINED: focused = true; return false;
#ifdef __EMSCRIPTEN__
        case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN: settings.fullscreen = false; return false;  // the browser has its own keys
#endif
        case SDL_EVENT_DROP_FILE: dropped.push_back(pathOf(event.drop.data)); return true;
        case SDL_EVENT_DROP_COMPLETE:
            if (!inMenu && !dropped.empty()) {
                dropped.clear();
                toast = say("Disks are loaded in the start menu.", "Disketten lädst du im Startmenü.");
                toastUntil = SDL_GetTicks() + 3500;
            }
            return true;
        default: return false;
    }
}

void Shell::Impl::menuEvent(const SDL_Event& event) {
    active = true;
    if (captureRow >= 0) {
        const auto row = static_cast<std::size_t>(captureRow);
        const bool cancel = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
                            (event.type == SDL_EVENT_KEY_DOWN && event.key.scancode == SDL_SCANCODE_ESCAPE);
        if (cancel || row >= controls.size()) {
            captureRow = -1;
        } else if (!captureButton && event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
            controls[row].setKey(event.key.scancode);
            captureRow = -1;
            changed();
        } else if (captureButton && event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
                   event.gbutton.button != SDL_GAMEPAD_BUTTON_START) {
            controls[row].setButton(static_cast<SDL_GamepadButton>(event.gbutton.button));
            captureRow = -1;
            changed();
        }
        return;
    }
    const auto direction = [&](int dx, int dy) {
        input.dx = dx;
        input.dy = dy;
    };
    switch (event.type) {
        case SDL_EVENT_KEY_DOWN:
            switch (event.key.key) {
                case SDLK_LEFT: direction(-1, 0); break;
                case SDLK_RIGHT: direction(1, 0); break;
                case SDLK_UP: direction(0, -1); break;
                case SDLK_DOWN: direction(0, 1); break;
                case SDLK_PAGEUP: input.tab = -1; break;
                case SDLK_PAGEDOWN:
                case SDLK_TAB: input.tab = (event.key.mod & SDL_KMOD_SHIFT) != 0 ? -1 : 1; break;
                case SDLK_RETURN:
                case SDLK_KP_ENTER:
                case SDLK_SPACE: input.select = input.select || !event.key.repeat; break;
                case SDLK_BACKSPACE: input.back = true; break;
                case SDLK_ESCAPE: input.close = !event.key.repeat; break;
                default: break;
            }
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
            switch (event.gbutton.button) {
                case SDL_GAMEPAD_BUTTON_DPAD_LEFT: heldX = -1; break;
                case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: heldX = 1; break;
                case SDL_GAMEPAD_BUTTON_DPAD_UP: heldY = -1; break;
                case SDL_GAMEPAD_BUTTON_DPAD_DOWN: heldY = 1; break;
                case SDL_GAMEPAD_BUTTON_SOUTH: input.select = true; return;
                case SDL_GAMEPAD_BUTTON_EAST: input.back = true; return;
                case SDL_GAMEPAD_BUTTON_START: input.close = true; return;
                case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: input.tab = -1; return;
                case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: input.tab = 1; return;
                default: return;
            }
            direction(heldX, heldX != 0 ? 0 : heldY);
            repeatAt = SDL_GetTicks() + 380;
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
            if (event.gbutton.button == SDL_GAMEPAD_BUTTON_DPAD_LEFT || event.gbutton.button == SDL_GAMEPAD_BUTTON_DPAD_RIGHT) {
                heldX = 0;
            } else if (event.gbutton.button == SDL_GAMEPAD_BUTTON_DPAD_UP || event.gbutton.button == SDL_GAMEPAD_BUTTON_DPAD_DOWN) {
                heldY = 0;
            }
            break;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
            const float value = static_cast<float>(event.gaxis.value) / 32767.0F;
            // Released later than pushed, so that a trembling stick moves only once.
            const auto pushed = [&](int before) {
                const float limit = before != 0 ? kStickPushed - 0.2F : kStickPushed;
                return value > limit ? 1 : value < -limit ? -1 : 0;
            };
            int& axis = event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX ? stickX : stickY;
            if (event.gaxis.axis != SDL_GAMEPAD_AXIS_LEFTX && event.gaxis.axis != SDL_GAMEPAD_AXIS_LEFTY) {
                break;
            }
            const int now = pushed(axis);
            if (now != axis) {
                axis = now;
                if (now != 0) {
                    direction(&axis == &stickX ? now : 0, &axis == &stickY ? now : 0);
                    repeatAt = SDL_GetTicks() + 380;
                }
            }
            break;
        }
        case SDL_EVENT_MOUSE_MOTION:
            pointer = {event.motion.x * video->density(), event.motion.y * video->density()};
            input.pointerInside = true;
            input.pointerMoved = true;
            break;
        case SDL_EVENT_WINDOW_MOUSE_LEAVE: input.pointerInside = false; break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            pointer = {event.button.x * video->density(), event.button.y * video->density()};
            input.pointerInside = true;
            if (event.button.button == SDL_BUTTON_LEFT) {
                input.click = input.held = true;
            } else if (event.button.button == SDL_BUTTON_RIGHT) {
                input.back = true;
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event.button.button == SDL_BUTTON_LEFT) {
                input.held = false;
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            input.wheel += event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -event.wheel.y : event.wheel.y;
            break;
        default: break;
    }
}

void Shell::Impl::readMenuInput(bool pausing) {
    const bool held = input.held, inside = input.pointerInside;
    input = {};
    input.held = held;
    input.pointerInside = inside;
    runScript();
    SDL_Event event;
    const auto handle = [&] {
        if (!common(event)) {
            menuEvent(event);
        } else {
            active = true;
        }
    };
    // Nothing moves by itself, so the menu sleeps until something happens.
    const bool still = !active && !scripted && stickX == 0 && stickY == 0 && heldX == 0 && heldY == 0 && !input.held;
    active = false;
#ifdef __EMSCRIPTEN__
    if (still) {
        web::wait(30);
    }
#else
    if (still && SDL_WaitEventTimeout(&event, 120)) {
        handle();
    }
#endif
    while (SDL_PollEvent(&event)) {
        handle();
    }
    const int x = heldX != 0 ? heldX : stickX, y = heldY != 0 ? heldY : stickY;
    if ((x != 0 || y != 0) && SDL_GetTicks() >= repeatAt) {
        repeatAt = SDL_GetTicks() + 110;
        input.dx = x;
        input.dy = x != 0 ? 0 : y;
        active = true;
    }
    std::vector<std::filesystem::path> files;
    {
        const std::lock_guard lock(dialog->mutex);
        files.swap(dialog->files);
    }
    if (!pausing) {
        files.insert(files.end(), dropped.begin(), dropped.end());
    }
    dropped.clear();
    if (!files.empty()) {
        importFiles(files);
        active = true;
    }
    save(false);
}

// --- Disks -----------------------------------------------------------------------------------------------

void Shell::Impl::refresh() {
    entries = port.entries();
    disks = port.disks();
    controls = port.controls();
    if (chosenEntry() == nullptr && !entries.empty()) {
        const auto playable = std::find_if(entries.begin(), entries.end(), [](const Entry& e) { return e.playable; });
        entry = (playable != entries.end() ? *playable : entries.front()).id;
    }
}

const Entry* Shell::Impl::chosenEntry() const {
    const auto found = std::find_if(entries.begin(), entries.end(), [&](const Entry& e) { return e.id == entry; });
    return found == entries.end() ? nullptr : &*found;
}

void Shell::Impl::importFiles(const std::vector<std::filesystem::path>& files) {
    // This may take a moment.
    toast = port.abilities().disks ? say("Reading the disks …", "Disketten werden gelesen …") : say("Reading your files …", "Deine Dateien werden gelesen …");
    toastUntil = SDL_GetTicks() + 60000;
    Canvas& canvas = video->begin(false);
    ui.begin(canvas, theme, {});
    drawStart(canvas);
    ui.end();
    drawToast(canvas);
    video->finish();
    toast.clear();
    try {
        notes = port.import(files);
    } catch (const std::exception& problem) {
        notes = {{false, Text(std::string(problem.what()))}};
    }
#ifdef __EMSCRIPTEN__
    web::forget(files);
#endif
    refresh();
    if (const Entry* chosen = chosenEntry(); chosen != nullptr && !chosen->playable) {
        const auto playable = std::find_if(entries.begin(), entries.end(), [](const Entry& e) { return e.playable; });
        if (playable != entries.end()) {
            entry = playable->id;
        }
    }
    view = View::disks;
    const bool ready = std::any_of(entries.begin(), entries.end(), [](const Entry& e) { return e.playable; });
    ui.focus(ready ? "pageBack" : "loadDisks");
}

void Shell::Impl::openDialog(bool folder) {
#ifdef __EMSCRIPTEN__
    web::choose(port.fileKinds(), folder, [state = dialog](std::vector<std::filesystem::path> files) {
        const std::lock_guard lock(state->mutex);
        state->files = std::move(files);
    });
#else
    {
        const std::lock_guard lock(dialog->mutex);
        if (dialog->open) {
            return;
        }
        dialog->open = true;
        dialog->pattern = port.fileKinds();
        dialog->name = say("Game files", "Spieldateien");
        dialog->filter = {dialog->name.c_str(), dialog->pattern.c_str()};
    }
    // The answer keeps the shared state alive.
    auto* answer = new Answer([state = dialog](const char* const* files) {
        const std::lock_guard lock(state->mutex);
        state->open = false;
        for (; files != nullptr && *files != nullptr; ++files) {
            state->files.push_back(pathOf(*files));
        }
    });
    if (folder) {
        SDL_ShowOpenFolderDialog(dialogDone, answer, video->window(), nullptr, false);
    } else {
        SDL_ShowOpenFileDialog(dialogDone, answer, video->window(), &dialog->filter, 1, nullptr, true);
    }
#endif
}

// --- Script for tests ------------------------------------------------------------------------------------

// One command in each line: wait N, key NAME, hold NAME N, click X Y, move X Y, press BUTTON (of the gamepad),
// import FILE, size W H, shot FILE, quit. N counts pictures.
void Shell::Impl::runScript() {
    if (!scripted) {
        return;
    }
    const std::uint64_t now = video->shown();
    while (!scriptReleases.empty() && scriptReleases.begin()->first <= now) {
        SDL_PushEvent(&scriptReleases.begin()->second);
        scriptReleases.erase(scriptReleases.begin());
    }
    while (!script.empty() && now >= scriptNext) {
        std::istringstream line(script.front());
        script.pop_front();
        std::string command;
        line >> command;
        const auto rest = [&] {
            std::string text;
            std::getline(line >> std::ws, text);
            return text;
        };
        SDL_Event event{};
        if (command == "wait") {
            std::uint64_t pictures = 1;
            line >> pictures;
            scriptNext = now + pictures;
        } else if (command == "key" || command == "hold") {
            std::string name;
            std::uint64_t pictures = 2;
            line >> name;
            if (command == "hold") {
                line >> pictures;
            }
            std::replace(name.begin(), name.end(), '_', ' ');
            event.type = SDL_EVENT_KEY_DOWN;
            event.key.windowID = SDL_GetWindowID(video->window());
            event.key.scancode = SDL_GetScancodeFromName(name.c_str());
            event.key.key = SDL_GetKeyFromScancode(event.key.scancode, SDL_KMOD_NONE, false);
            event.key.down = true;
            SDL_PushEvent(&event);
            event.type = SDL_EVENT_KEY_UP;
            event.key.down = false;
            scriptReleases.emplace(now + pictures, event);
        } else if (command == "press") {
            int button = 0;
            line >> button;
            event.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
            event.gbutton.button = static_cast<Uint8>(button);
            event.gbutton.down = true;
            SDL_PushEvent(&event);
            event.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
            event.gbutton.down = false;
            scriptReleases.emplace(now + 2, event);
        } else if (command == "click" || command == "move") {
            float x = 0, y = 0;
            line >> x >> y;
            event.type = SDL_EVENT_MOUSE_MOTION;
            event.motion.windowID = SDL_GetWindowID(video->window());
            event.motion.x = x;
            event.motion.y = y;
            SDL_PushEvent(&event);
            if (command == "click") {
                event = {};
                event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
                event.button.windowID = SDL_GetWindowID(video->window());
                event.button.button = SDL_BUTTON_LEFT;
                event.button.down = true;
                event.button.x = x;
                event.button.y = y;
                SDL_PushEvent(&event);
                event.type = SDL_EVENT_MOUSE_BUTTON_UP;
                event.button.down = false;
                scriptReleases.emplace(now + 2, event);
            }
        } else if (command == "import") {
            const std::lock_guard lock(dialog->mutex);
            dialog->files.push_back(pathOf(rest().c_str()));
        } else if (command == "size") {
            int w = 1280, h = 720;
            line >> w >> h;
            SDL_SetWindowSize(video->window(), w, h);
        } else if (command == "shot") {
            video->saveNext(pathOf(rest().c_str()));
            scriptNext = now + 1;
        } else if (command == "quit") {
            quit = true;
        } else {
            SDL_Log("Unknown command in the script: %s", command.c_str());
        }
    }
}

// --- The loops -------------------------------------------------------------------------------------------

void Shell::Impl::enterMenu() {
    inMenu = true;
    active = true;
    menuWanted = false;
    captureRow = -1;
    decision.reset();
    input = {};
    stickX = stickY = heldX = heldY = 0;
    cursorBefore = SDL_CursorVisible();
    relativeBefore = SDL_GetWindowRelativeMouseMode(video->window());
    SDL_SetWindowRelativeMouseMode(video->window(), false);
    SDL_ShowCursor();
}

void Shell::Impl::leaveMenu() {
    save(true);
    inMenu = false;
    menuWanted = false;
    SDL_SetWindowRelativeMouseMode(video->window(), relativeBefore);
    if (!cursorBefore) {
        SDL_HideCursor();
    }
}

void Shell::Impl::waitForNext(Uint64 started) {
    // The screen sets the pace; this is for drivers that do not wait for it.
#ifdef __EMSCRIPTEN__
    (void)started;  // the browser always waits
#else
    const Uint64 used = SDL_GetTicks() - started;
    if (used < 7 && !scripted) {
        SDL_Delay(static_cast<Uint32>(14 - used));
    }
#endif
}

Shell::Shell(Port& port, Theme theme, std::filesystem::path settingsFile, const Settings& defaults)
    : impl_(std::make_unique<Impl>(port, std::move(theme), std::move(settingsFile), defaults)) {}

Shell::~Shell() {
    impl_->save(true);
    for (const auto& [id, pad] : impl_->gamepads) {
        SDL_CloseGamepad(pad);
    }
    impl_->video.reset();
    SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD);
}

Settings& Shell::settings() { return impl_->settings; }
void Shell::settingsChanged() { impl_->changed(true); }
Video& Shell::video() { return *impl_->video; }
Language Shell::language() { return impl_->settings.language; }
const Theme& Shell::theme() const { return impl_->theme; }
bool Shell::wantsMenu() { return std::exchange(impl_->menuWanted, false); }
bool Shell::wantsQuit() const { return impl_->quit; }
bool Shell::focused() const { return impl_->focused; }
std::vector<SDL_Gamepad*> Shell::gamepads() const {
    std::vector<SDL_Gamepad*> list;
    for (const auto& [id, pad] : impl_->gamepads) {
        list.push_back(pad);
    }
    return list;
}
void Shell::keepMenuKeys(bool keep) { impl_->keepKeys = keep; }
void Shell::openAt(const std::string& entry) { impl_->entry = entry; }

void Shell::import(const std::vector<std::filesystem::path>& files) { impl_->importFiles(files); }

double Shell::pace(double picturesPerSecond) {
    Impl& self = *impl_;
    if (self.scripted) {
        return 1.0 / (picturesPerSecond > 0.0 ? picturesPerSecond : 50.0);
    }
    Uint64 now = SDL_GetTicksNS();
    if (picturesPerSecond > 0.0) {
        const auto picture = static_cast<Uint64>(SDL_NS_PER_SECOND / picturesPerSecond);
        self.nextPicture += picture;
        if (self.nextPicture < now && now - self.nextPicture > 5 * picture) {
            self.nextPicture = now;  // the computer was busy, or a menu was open; do not hurry afterwards
        }
#ifdef __EMSCRIPTEN__
        while (self.nextPicture > now + SDL_NS_PER_MS) {
            // Short waits last too long in a browser, but it is punctual with its pictures.
            web::nextPicture();
            now = SDL_GetTicksNS();
        }
#else
        if (self.nextPicture > now) {
            SDL_DelayPrecise(self.nextPicture - now);
        }
#endif
    } else if (now - self.lastPicture < 2 * SDL_NS_PER_MS) {
        SDL_DelayPrecise(2 * SDL_NS_PER_MS);  // the driver does not wait for the screen
    }
    now = SDL_GetTicksNS();
    const Uint64 passed = std::min<Uint64>(now - self.lastPicture, SDL_NS_PER_SECOND / 10);
    self.lastPicture = now;
    return static_cast<double>(passed) / static_cast<double>(SDL_NS_PER_SECOND);
}

bool Shell::next(SDL_Event& event) {
    impl_->runScript();
    while (SDL_PollEvent(&event)) {
        if (!impl_->common(event)) {
            return true;
        }
    }
    return false;
}

void Shell::message(Text text) {
    impl_->toast = impl_->say(text);
    impl_->toastUntil = SDL_GetTicks() + 3000;
}

void Shell::show(const Frame& frame, const Dots* dots) {
    Impl& self = *impl_;
    if (dots != nullptr) {
        self.video->put(*dots);
    }
    const bool decorated = self.port.abilities().decorates;
    if (decorated) {
        self.video->put(frame);
        Canvas& canvas = self.video->begin(true);
        self.port.decorate(canvas);
        self.drawToast(canvas);
        self.video->finish();
        return;
    }
    if (self.toast.empty() || SDL_GetTicks() >= self.toastUntil) {
        self.toast.clear();
        self.video->show(frame);
        return;
    }
    self.video->put(frame);
    self.drawToast(self.video->begin(true));
    self.video->finish();
}

Choice Shell::startMenu() {
    Impl& self = *impl_;
    self.enterMenu();
    self.video->forgetPicture();
    self.refresh();
    if (self.notes.empty()) {
        self.view = Impl::View::home;
    }
    self.starting = true;
    self.drawer = Impl::Drawer::none;
    self.ui.focus(self.view == Impl::View::home ? "start" : "pageBack");
    while (!self.decision && !self.quit) {
        const Uint64 started = SDL_GetTicks();
        self.readMenuInput(false);
        Canvas& canvas = self.video->begin(false);
        self.input.x = self.pointer.x / canvas.scale();
        self.input.y = self.pointer.y / canvas.scale();
        self.ui.begin(canvas, self.theme, self.input);
        self.drawStart(canvas);
        self.ui.end();
        self.drawToast(canvas);
        self.video->finish();
        self.waitForNext(started);
    }
    self.notes.clear();
    self.starting = false;
    self.leaveMenu();
    return self.quit ? Choice{Choice::What::quit, {}} : *self.decision;
}

Choice Shell::pauseMenu() {
    Impl& self = *impl_;
    self.enterMenu();
    self.controls = self.port.controls();
    self.slots = self.port.slots();
    self.slotNote.clear();
    self.page = Impl::Page::resume;
    self.ui.focus("page0");
    while (!self.decision && !self.quit) {
        const Uint64 started = SDL_GetTicks();
        self.readMenuInput(true);
        Canvas& canvas = self.video->begin(true);
        self.input.x = self.pointer.x / canvas.scale();
        self.input.y = self.pointer.y / canvas.scale();
        if (self.port.abilities().decorates) {
            self.port.decorate(canvas);
        }
        self.ui.begin(canvas, self.theme, self.input);
        self.drawPause(canvas);
        self.ui.end();
        self.drawToast(canvas);
        self.video->finish();
        self.waitForNext(started);
    }
    self.leaveMenu();
    return self.quit ? Choice{Choice::What::quit, {}} : *self.decision;
}

}  // namespace reborn
