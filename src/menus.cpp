// What the start menu and the menu of the running game look like.
#include "shell_impl.hpp"
#include "web.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string_view>
#include <utility>

namespace reborn {
namespace {

constexpr float kMargin = 28.0F;
constexpr float kHead = 88.0F;
constexpr float kFoot = 34.0F;
constexpr float kWidest = 1560.0F;  // on very wide screens the menu stays together

void panel(Canvas& canvas, const Theme& theme, const Rect& area, bool accented) {
    canvas.shadow(area);
    canvas.box(area, faded(theme.panelDark, 0.95F));
    canvas.outline(area, theme.line);
    if (accented) {
        canvas.box({area.x, area.y, area.w, 4}, theme.accent);
    }
}

}  // namespace

std::string Shell::Impl::say(const char* english, const char* german) const {
    return settings.language == Language::german ? german : english;
}

// --- Options ---------------------------------------------------------------------------------------------

void Shell::Impl::addOptions(std::vector<Row>& rows, Option::Tab tab) {
    int number = 0;
    for (const Option& option : port.options()) {
        ++number;
        if (option.tab != tab) {
            continue;
        }
        Row row;
        row.id = "option" + std::to_string(number);
        row.label = say(option.label);
        for (const Text& choice : option.choices) {
            row.choices.push_back(say(choice));
        }
        row.value = option.get();
        row.set = option.set;
        row.least = option.least;
        row.most = option.most;
        row.step = option.step;
        row.unit = option.unit;
        rows.push_back(std::move(row));
    }
}

std::vector<Shell::Impl::Row> Shell::Impl::pictureRows() {
    std::vector<Row> rows;
    Row look{"look", say("Look", "Darstellung"), {}, static_cast<int>(settings.look),
             [this](int value) { settings.look = static_cast<Look>(value); }, {}};
    for (int i = 0; i < kLooks; ++i) {
        look.choices.push_back(say(nameOf(static_cast<Look>(i))));
    }
    switch (settings.look) {
        case Look::original: look.note = say("Unchanged, every pixel sharp.", "Unverändert, jeder Pixel scharf."); break;
        case Look::retro: look.note = say("A monitor with visible lines.", "Ein Monitor mit sichtbaren Zeilen."); break;
        case Look::retroPlus: look.note = say("A curved tube with a shadow mask.", "Eine gewölbte Röhre mit Lochmaske."); break;
        case Look::enhanced: look.note = say("Smooth edges and curves, clear areas.", "Glatte Kanten und Rundungen, klare Flächen."); break;
        case Look::enhancedPlus: look.note = say("Smooth edges and soft shades.", "Glatte Kanten und weiche Übergänge."); break;
    }
    rows.push_back(std::move(look));
    Row format{"format", say("Format", "Format"), {"4:3", say("Pixel-perfect", "Pixelgenau"), say("Widescreen 16:9", "Breitbild 16:9")},
               static_cast<int>(settings.format), [this](int value) { settings.format = static_cast<Format>(value); }, {}};
    switch (settings.format) {
        case Format::original: format.note = say("As on a television of the time.", "Wie auf einem Fernseher von damals."); break;
        case Format::pixel: format.note = say("Square pixels, enlarged by whole numbers.", "Quadratische Pixel, ganzzahlig vergrößert."); break;
        case Format::wide: format.note = say("Uses the whole width of the screen.", "Nutzt die ganze Breite des Bildschirms."); break;
    }
    rows.push_back(std::move(format));
    rows.push_back({"window", say("Window", "Fenster"), {say("Fullscreen", "Vollbild"), say("Window", "Fenster")},
                    settings.fullscreen ? 0 : 1, [this](int value) { settings.fullscreen = value == 0; }, {}});
    rows.push_back({"glow", say("Glow", "Leuchten"), {}, settings.glow, [this](int value) { settings.glow = value; }, {}});
    addOptions(rows, Option::Tab::picture);
    return rows;
}

std::vector<Shell::Impl::Row> Shell::Impl::soundRows() {
    std::vector<Row> rows;
    const Port::Abilities can = port.abilities();
    const auto slider = [&](const char* id, std::string label, int& value) {
        rows.push_back({id, std::move(label), {}, value, [&value](int now) { value = now; }, {}});
    };
    if (can.volume) {
        slider("volume", say("Volume", "Lautstärke"), settings.volume);
    }
    if (can.music) {
        slider("music", say("Music", "Musik"), settings.music);
    }
    if (can.effects) {
        slider("effects", say("Effects", "Effekte"), settings.effects);
    }
    if (can.stereo) {
        slider("stereo", say("Stereo width", "Stereobreite"), settings.stereo);
        rows.back().note = say("100 % is the hard separation of the Amiga.", "100 % ist die harte Trennung des Amiga.");
    }
    addOptions(rows, Option::Tab::sound);
    return rows;
}

std::vector<Shell::Impl::Row> Shell::Impl::gameRows() {
    std::vector<Row> rows;
    addOptions(rows, Option::Tab::game);
    const std::vector<std::string> onOff = {say("Yes", "Ja"), say("No", "Nein")};
    rows.push_back({"background", say("Pause when away", "Pause im Hintergrund"), onOff, settings.pauseInBackground ? 0 : 1,
                    [this](int value) { settings.pauseInBackground = value == 0; }, {}});
    if (!inMenu || !video->hasPicture() || port.abilities().languageInGame) {
        rows.push_back({"language", say("Language", "Sprache"), {"English", "Deutsch"}, static_cast<int>(settings.language),
                        [this](int value) { settings.language = static_cast<Language>(value); }, {}});
    }
    return rows;
}

void Shell::Impl::drawRows(Canvas& canvas, const Rect& area, const std::string& id, const std::vector<Row>& rows) {
    constexpr float kGap = 8.0F;
    const float labelWidth = area.w > 560 ? 178.0F : 0.0F;
    const float inner = area.w - labelWidth - 14;
    // First the heights: chips that do not fit go to the next line.
    const auto heightOf = [&](const Row& row) {
        float height = labelWidth > 0 ? 0.0F : 20.0F;
        if (row.choices.empty()) {
            height += 32;
        } else {
            float x = 0;
            height += Ui::kChipHeight;
            for (const std::string& choice : row.choices) {
                const float width = ui.chipWidth(choice);
                if (x > 0 && x + width > inner) {
                    x = 0;
                    height += Ui::kChipHeight + kGap;
                }
                x += width + kGap;
            }
        }
        return height + (row.note.empty() ? 12.0F : 30.0F);
    };
    float total = 8;
    for (const Row& row : rows) {
        total += heightOf(row);
    }
    float y = ui.beginScroll(id, area, total) + 4;
    for (const Row& row : rows) {
        const float top = y;
        float x = area.x + 4;
        if (labelWidth > 0) {
            canvas.textIn({x, y, labelWidth - 14, Ui::kChipHeight}, row.label, Face::semibold, 14, theme.text);
            x += labelWidth;
        } else {
            ui.label(x, y, row.label);
            y += 20;
        }
        const float left = x;
        if (row.choices.empty()) {
            const int now = ui.slider(row.id, {left, y, std::min(inner, 430.0F), 30}, row.value, row.least, row.most, row.step, row.unit);
            if (now != row.value) {
                row.set(now);
                changed();
            }
            y += 32;
        } else {
            for (std::size_t i = 0; i < row.choices.size(); ++i) {
                const float width = ui.chipWidth(row.choices[i]);
                if (x > left && x + width > left + inner) {
                    x = left;
                    y += Ui::kChipHeight + kGap;
                }
                const bool chosen = static_cast<int>(i) == row.value;
                if (ui.chip(row.id + "." + std::to_string(i), x, y, row.choices[i], chosen, nullptr) && !chosen) {
                    row.set(static_cast<int>(i));
                    changed();
                }
                x += width + kGap;
            }
            y += Ui::kChipHeight;
        }
        if (!row.note.empty()) {
            canvas.textIn({left + 1, y + 2, inner, 18}, row.note, Face::regular, 12, theme.textMuted);
        }
        y = top + heightOf(row);
    }
    ui.endScroll();
}

// --- Pages -----------------------------------------------------------------------------------------------

void Shell::Impl::drawControls(Canvas& canvas, const Rect& area) {
    constexpr float kRow = 34.0F;
    const float keyX = area.x + area.w * 0.42F, buttonX = area.x + area.w * 0.73F;
    const float keyW = buttonX - keyX - 12, buttonW = area.x + area.w - buttonX - 8;
    const bool changeable = std::any_of(controls.begin(), controls.end(), [](const Control& c) { return c.setKey || c.setButton; });
    ui.label(area.x + 4, area.y, say("Action", "Aktion"));
    ui.label(keyX + 8, area.y, say("Keyboard and mouse", "Tastatur und Maus"));
    ui.label(buttonX + 8, area.y, "Gamepad");
    const float listHeight = area.h - 22 - (changeable ? 46.0F : 0.0F);
    const Rect list{area.x, area.y + 22, area.w - 8, listHeight};
    struct Fixed {
        std::string action, key, button;
    };
    const Fixed common[] = {
        {say("Menu", "Menü"), "Esc", "Start"},
        {say("Next look", "Nächste Darstellung"), "F10", ""},
        {say("Fullscreen", "Vollbild"), "F11", ""},
    };
    float y = ui.beginScroll("controls", list, (static_cast<float>(controls.size()) + 3) * kRow);
    bool even = false;
    const auto line = [&](const std::string& action) {
        if (even) {
            canvas.box({list.x, y, list.w, kRow}, faded(theme.panel, 0.7F));
        }
        even = !even;
        canvas.textIn({list.x + 6, y, keyX - list.x - 14, kRow}, action, Face::semibold, 13.5F, theme.text);
    };
    const auto cell = [&](const std::string& id, float x, float width, const std::string& text, bool settable, bool waiting) {
        const Rect box{x, y + 3, width, kRow - 6};
        if (!settable) {
            canvas.textIn({x + 9, y, width - 9, kRow}, text, Face::semibold, 13.5F, theme.textStrong);
            return false;
        }
        const bool picked = ui.part(id, box);
        canvas.box(box, waiting ? theme.highlight : ui.hovered(box) ? theme.panelRaised : theme.panelDark);
        canvas.outline(box, ui.focused(id) ? theme.highlight : theme.line, ui.focused(id) ? 2.0F : 1.0F);
        canvas.textIn({x + 9, y, width - 14, kRow}, waiting ? say("Press …", "Drücken …") : text, Face::semibold, 13.5F,
                      waiting ? theme.onHighlight : theme.textStrong);
        return picked;
    };
    for (std::size_t i = 0; i < controls.size(); ++i) {
        const Control& control = controls[i];
        line(say(control.action));
        const bool here = captureRow == static_cast<int>(i);
        if (cell("key" + std::to_string(i), keyX, keyW, control.key ? control.key() : "", static_cast<bool>(control.setKey), here && !captureButton)) {
            captureRow = static_cast<int>(i);
            captureButton = false;
        }
        if (cell("pad" + std::to_string(i), buttonX, buttonW, control.button ? control.button() : "", static_cast<bool>(control.setButton), here && captureButton)) {
            captureRow = static_cast<int>(i);
            captureButton = true;
        }
        y += kRow;
    }
    for (const Fixed& row : common) {
        line(row.action);
        cell({}, keyX, keyW, row.key, false, false);
        cell({}, buttonX, buttonW, row.button, false, false);
        y += kRow;
    }
    ui.endScroll();
    if (changeable && ui.button("resetControls", {area.x, area.y + area.h - 36, 250, 34}, say("Reset controls", "Zurücksetzen"), false, Icon::home, false)) {
        port.resetControls();
        controls = port.controls();
        changed();
    }
}

void Shell::Impl::drawSlots(Canvas& canvas, const Rect& area) {
    constexpr float kRow = 74.0F;
    const Rect list{area.x, area.y, area.w - 8, area.h - 26};
    float y = ui.beginScroll("slots", list, static_cast<float>(slots.size()) * kRow);
    for (std::size_t i = 0; i < slots.size(); ++i) {
        const Slot& slot = slots[i];
        const Rect row{list.x, y + 3, list.w, kRow - 8};
        canvas.box(row, faded(theme.panel, 0.8F));
        canvas.outline(row, theme.line);
        const Rect picture{row.x + 5, row.y + 4, 77, row.h - 8};
        if (slot.used && !slot.picture.empty()) {
            canvas.cover(slot.picture, picture);
        } else {
            canvas.box(picture, theme.panelDark);
            canvas.icon(slot.used ? Icon::check : Icon::save, {picture.x + 26, picture.y + 16, 24, 24}, theme.line);
        }
        const std::string saveLabel = say("Save", "Speichern"), loadLabel = say("Load", "Laden");
        const float saveW = ui.chipWidth(saveLabel), loadW = ui.chipWidth(loadLabel);
        const float right = row.x + row.w - 10;
        const float textW = right - saveW - loadW - 20 - (picture.x + picture.w + 12);
        canvas.textIn({picture.x + picture.w + 12, row.y + 10, textW, 22}, say(slot.title), Face::bold, 14.5F, slot.used ? theme.textStrong : theme.textMuted);
        canvas.textIn({picture.x + picture.w + 12, row.y + 33, textW, 20}, slot.used ? say(slot.detail) : say("Empty", "Leer"), Face::regular, 12.5F, theme.textMuted);
        const std::string number = std::to_string(i);
        const float chipY = row.y + (row.h - Ui::kChipHeight) / 2;
        if (slot.used && ui.chip("load" + number, right - loadW, chipY, loadLabel, false, nullptr)) {
            if (port.load(static_cast<int>(i))) {
                decision = Choice{Choice::What::resume, {}};
            } else {
                slotNote = say("This game could not be loaded.", "Dieser Spielstand ließ sich nicht laden.");
            }
        }
        if (slot.writable && ui.chip("save" + number, right - loadW - 8 - saveW, chipY, saveLabel, false, nullptr)) {
            const bool saved = port.save(static_cast<int>(i));
            slotNote = saved ? say("Saved.", "Gespeichert.") : say("Saving is not possible now.", "Speichern ist gerade nicht möglich.");
            slots = port.slots();
            ui.endScroll();
            return;
        }
        y += kRow;
    }
    ui.endScroll();
    canvas.textIn({area.x + 4, area.y + area.h - 22, area.w - 8, 22}, slotNote, Face::semibold, 13, theme.highlight);
}

std::string Shell::Impl::diskWord() const {
    return port.abilities().disks ? say("Disks", "Disketten") : say("Game files", "Spieldateien");
}

void Shell::Impl::drawDisks(Canvas& canvas, const Rect& area) {
    const float leftW = std::min(430.0F, area.w * 0.48F);
    const float rightX = area.x + leftW + 26, rightW = area.w - leftW - 26;
    float y = area.y;
    ui.label(area.x, y, port.abilities().disks ? say("Your disks", "Deine Disketten") : say("Your game files", "Deine Spieldateien"));
    y += 22;
    const float row = std::min(48.0F, (area.h - 26) / static_cast<float>(std::max<std::size_t>(disks.size(), 1)));
    for (const Disk& disk : disks) {
        const Rect box{area.x, y, leftW, row - 6};
        canvas.box(box, faded(theme.panel, 0.9F));
        canvas.outline(box, disk.present ? faded(theme.ready, 0.55F) : theme.line);
        canvas.icon(Icon::disk, {box.x + 11, box.y + box.h / 2 - 11, 22, 22}, disk.present ? theme.ready : theme.textMuted);
        const std::string state = disk.present ? say("Ready", "Bereit") : say("Missing", "Fehlt");
        const std::string note = disk.note.empty() ? state : say(disk.note);
        const float noteW = std::min(canvas.textWidth(note, Face::semibold, 12) + 2, box.w * 0.5F);
        canvas.textIn({box.x + 44, box.y, box.w - 62 - noteW, box.h}, say(disk.name), Face::semibold, 14, disk.present ? theme.textStrong : theme.text);
        canvas.textIn({box.x + box.w - noteW - 11, box.y, noteW, box.h}, note, Face::semibold, 12, disk.present ? theme.ready : theme.textMuted, Align::right);
        y += row;
    }
    // Right: the button, what to do, and what became of the last files.
    const Port::Abilities can = port.abilities();
    if (ui.button("loadDisks", {rightX, area.y + 22, std::min(rightW, 330.0F), 50},
                  can.disks ? say("Load disks …", "Disketten laden …") : say("Load files …", "Dateien laden …"), true, Icon::folder, true)) {
        openDialog(false);
    }
    float textY = area.y + 88;
    if (can.folders) {
        if (ui.button("loadFolder", {rightX, area.y + 80, std::min(rightW, 330.0F), 38}, say("Choose a folder …", "Ordner wählen …"), false, Icon::folder, true)) {
            openDialog(true);
        }
        textY += 46;
    }
    textY += canvas.paragraph(rightX, textY, rightW,
                              say("Or drag the files into this window.", "Oder zieh die Dateien in dieses Fenster."), Face::semibold, 13.5F, theme.text) + 8;
    textY += canvas.paragraph(rightX, textY, rightW, say(port.diskHelp()), Face::regular, 13, theme.textMuted) + 12;
    if (!notes.empty()) {
        const Rect list{rightX, textY, rightW - 8, area.y + area.h - textY};
        float height = 0;
        for (const ImportNote& note : notes) {
            height += static_cast<float>(canvas.lines(say(note.text), Face::semibold, 13, list.w - 30).size()) * 18.85F + 8;
        }
        float noteY = ui.beginScroll("notes", list, height);
        for (const ImportNote& note : notes) {
            canvas.icon(note.good ? Icon::check : Icon::warning, {list.x, noteY, 18, 18}, note.good ? theme.ready : theme.warning);
            noteY += canvas.paragraph(list.x + 28, noteY, list.w - 30, say(note.text), Face::semibold, 13, note.good ? theme.text : theme.warning) + 8;
        }
        ui.endScroll();
    }
}

// A file of a package may lie anywhere, so its path becomes an address with everything unusual written as %XX.
void Shell::Impl::openOutside(const std::string& target) {
    std::string address = target;
    if (target.find("://") == std::string::npos) {
#ifdef __EMSCRIPTEN__
        web::download(target);
        return;
#endif
        address = target.starts_with("/") ? "file://" : "file:///";
        for (const char letter : target) {
            const auto byte = static_cast<unsigned char>(letter);
            if (std::isalnum(byte) != 0 || std::string_view("/-_.~:").find(letter) != std::string_view::npos) {
                address += letter;
            } else if (letter == '\\') {
                address += '/';
            } else {
                constexpr std::string_view digits = "0123456789ABCDEF";
                address += {'%', digits[byte >> 4], digits[byte & 15]};
            }
        }
    }
    if (!SDL_OpenURL(address.c_str())) {
        SDL_Log("%s could not be opened: %s", address.c_str(), SDL_GetError());
        toast = say("This could not be opened.", "Das ließ sich nicht öffnen.");
        toastUntil = SDL_GetTicks() + 4000;
    }
}

void Shell::Impl::drawAbout(Canvas& canvas, const Rect& area) {
    const std::vector<Link> links = port.links();
    float linkX = area.x;
    for (std::size_t i = 0; i < links.size(); ++i) {
        const std::string label = say(links[i].label);
        const Rect button{linkX, area.y, canvas.textWidth(label, Face::semibold, 14.0F) + 76, 40};
        if (ui.button("link" + std::to_string(i), button, label, false, Icon::info, true)) {
            openOutside(links[i].target);
        }
        linkX += button.w + 12;
    }
#ifdef __EMSCRIPTEN__
    const std::string licences = say("Licences", "Lizenzen");
    if (ui.button("licences", {linkX, area.y, canvas.textWidth(licences, Face::semibold, 14.0F) + 76, 40}, licences, false, Icon::info, true)) {
        web::showLicences();
    }
    const bool linked = true;
#else
    const bool linked = !links.empty();
#endif
    std::vector<Text> paragraphs = port.about();
    paragraphs.emplace_back(
        "Menus and picture: Reborn Kit (MIT licence). Filters: CRT by Hyllian (MIT), CRT by Timothy Lottes (public domain), "
        "ScaleFX by Sp00kyFox (MIT), Super xBR by Hyllian (MIT). Typeface: Open Sans (OFL). Built with SDL 3.",
        "Menüs und Bild: Reborn Kit (MIT-Lizenz). Filter: CRT von Hyllian (MIT), CRT von Timothy Lottes (gemeinfrei), "
        "ScaleFX von Sp00kyFox (MIT), Super xBR von Hyllian (MIT). Schrift: Open Sans (OFL). Gebaut mit SDL 3.");
    const float head = linked ? 58.0F : 0.0F;
    const Rect list{area.x, area.y + head, std::min(area.w - 8, 860.0F), area.h - head};
    float height = 0;
    for (const Text& text : paragraphs) {
        height += static_cast<float>(canvas.lines(say(text), Face::regular, 14.5F, list.w).size()) * 21.03F + 12;
    }
    float y = ui.beginScroll("about", list, height);
    for (const Text& text : paragraphs) {
        y += canvas.paragraph(list.x, y, list.w, say(text), Face::regular, 14.5F, theme.text) + 12;
    }
    ui.endScroll();
}

// --- Start menu ------------------------------------------------------------------------------------------

void Shell::Impl::drawHead(Canvas& canvas, float left, float width) {
    const Rect band{0, 0, canvas.width(), kHead};
    if (theme.banner.empty()) {
        canvas.gradient(band, faded(theme.panelDark, 0.96F), faded(theme.panelRaised, 0.96F), faded(theme.panelDark, 0.96F), faded(theme.panelRaised, 0.96F));
    } else {
        canvas.cover(theme.banner, band);
        const Colour dark = faded(theme.panelDark, 0.92F), clear = faded(theme.panelDark, 0.25F);
        canvas.gradient(band, dark, clear, dark, clear);
    }
    canvas.box({0, kHead - 3, canvas.width(), 3}, theme.accent);
    float x = left;
    if (!theme.mascot.empty()) {
        const float w = std::min(90.0F, 66.0F * static_cast<float>(theme.mascot.width) / static_cast<float>(theme.mascot.height));
        canvas.contain(theme.mascot, {x, 10, w, 66});
        x += w + 16;
    }
    if (!theme.logo.empty()) {
        const float w = std::min(420.0F, 58.0F * static_cast<float>(theme.logo.width) / static_cast<float>(theme.logo.height));
        canvas.contain(theme.logo, {x, 13, w, 58}, 1.0F, 0.0F);
        x += w + 22;
        if (x + 22 + canvas.textWidth(upper(theme.title), Face::bold, 21, 1.4F) < left + width - 330) {
            canvas.box({x, 24, 1, 36}, theme.line);
            canvas.text(x + 22, 49.5F, upper(theme.title), Face::bold, 21, theme.textStrong, 1.4F);
        }
    } else {
        canvas.text(x, 54, upper(theme.title), Face::bold, 31, theme.textStrong, 1.8F);
    }

    // Buttons, from the right.
    float right = left + width;
    const auto button = [&](const char* id, Icon icon, bool chosen, const std::string& hint) {
        right -= 46;
        const bool picked = ui.iconButton(id, {right, 21, 42, 42}, icon, chosen, hint);
        right -= 4;
        return picked;
    };
    const auto show = [&](View wanted) {
        view = view == wanted ? View::home : wanted;
        ui.focus(view == View::home ? "start" : "pageBack");
    };
    if (button("quit", Icon::power, false, say("Quit", "Beenden"))) {
        decision = Choice{Choice::What::quit, {}};
    }
    if (button("about", Icon::info, view == View::about, say("About", "Info"))) {
        show(View::about);
    }
    if (button("controls", Icon::gamepad, view == View::controls, say("Controls", "Steuerung"))) {
        show(View::controls);
    }
    if (button("disks", Icon::disk, view == View::disks, diskWord())) {
        show(View::disks);
    }
    right -= 10;
    for (const auto [language, label] : {std::pair{Language::german, "DE"}, std::pair{Language::english, "EN"}}) {
        const Rect area{right - 42, 21, 42, 42};
        const std::string id = std::string("language") + label;
        if (ui.part(id, area)) {
            settings.language = language;
            changed(true);
        }
        const bool chosen = settings.language == language;
        canvas.box(area, chosen ? theme.highlight : ui.hovered(area) ? theme.panelRaised : faded(theme.panel, 0.85F));
        canvas.outline(area, ui.focused(id) ? theme.textStrong : theme.line, ui.focused(id) ? 2.5F : 1.0F);
        canvas.textIn(area, label, Face::bold, 13, chosen ? theme.onHighlight : theme.text, Align::centre);
        right -= 42;
    }
}

void Shell::Impl::drawHome(Canvas& canvas, const Rect& area) {
    const Entry* chosen = chosenEntry();
    if (chosen == nullptr) {
        return;
    }
    // The chosen game
    const float heroHeight = std::clamp(area.h * 0.45F, 236.0F, 330.0F);
    const Rect hero{area.x, area.y, area.w, heroHeight};
    panel(canvas, theme, hero, true);
    const float coverH = hero.h - 32, coverW = std::min(coverH * 4 / 3, hero.w * 0.42F);
    const Rect cover{hero.x + 16, hero.y + 18, coverW, coverH};
    if (chosen->cover.empty()) {
        canvas.gradient(cover, theme.panelRaised, theme.panel, theme.panel, theme.panelDark);
        canvas.icon(Icon::disk, {cover.x + cover.w / 2 - 36, cover.y + cover.h / 2 - 48, 72, 72}, theme.line);
        canvas.textIn({cover.x, cover.y + cover.h / 2 + 32, cover.w, 20}, port.abilities().disks ? say("Load disks for the picture", "Bild kommt von deinen Disketten") : say("Load files for the picture", "Bild kommt von deinen Dateien"),
                      Face::semibold, 12, theme.textMuted, Align::centre);
    } else {
        canvas.cover(chosen->cover, cover);
    }
    canvas.outline(cover, theme.line);
    const float x = cover.x + cover.w + 28, width = hero.x + hero.w - 24 - x;
    float y = hero.y + 26;
    const std::string heading = say(chosen->heading.empty() ? chosen->title : chosen->heading);
    float size = 31;
    while (size > 20 && canvas.textWidth(upper(heading), Face::bold, size, 1.2F) > width) {
        size -= 1;
    }
    canvas.textIn({x, y, width, 40}, upper(heading), Face::bold, size, theme.textStrong, Align::left, 1.2F);
    y += 42;
    canvas.textIn({x, y, width, 22}, say(chosen->subtitle), Face::semibold, 14.5F, theme.textMuted);
    y += 34;
    const std::string status = !chosen->status.empty() ? say(chosen->status)
                               : chosen->playable      ? say("Ready to play", "Spielbereit")
                                                       : (port.abilities().disks ? say("Disks are missing", "Disketten fehlen") : say("Game files are missing", "Spieldateien fehlen"));
    canvas.icon(chosen->playable ? Icon::check : Icon::warning, {x, y, 20, 20}, chosen->playable ? theme.ready : theme.warning);
    canvas.textIn({x + 28, y, width - 28, 20}, status, Face::semibold, 14.5F, chosen->playable ? theme.ready : theme.warning);
    const float buttonW = std::min(width, 340.0F);
    const Rect start{x, hero.y + hero.h - 76, buttonW, 56};
    if (chosen->playable) {
        if (ui.button("start", start, chosen->startLabel.empty() ? say("Start game", "Spiel starten") : say(chosen->startLabel), true, Icon::play, true)) {
            decision = Choice{Choice::What::start, chosen->id};
        }
    } else if (ui.button("start", start, port.abilities().disks ? say("Load disks", "Disketten laden") : say("Load game files", "Dateien laden"), true, Icon::disk, true)) {
        view = View::disks;
        ui.focus("loadDisks");
    }

    // The bar of options with what is set now
    const float barY = hero.y + hero.h + 14;
    struct Tab {
        Drawer drawer;
        const char* id;
        Icon icon;
        std::string label, value;
    };
    const std::string format = settings.format == Format::original ? "4:3" : settings.format == Format::pixel ? say("Pixel-perfect", "Pixelgenau") : "16:9";
    const Tab tabs[] = {
        {Drawer::picture, "tabPicture", Icon::picture, say("Picture", "Grafik"), say(nameOf(settings.look)) + " · " + format},
        {Drawer::sound, "tabSound", Icon::sound, say("Sound", "Ton"), std::to_string(settings.volume) + " %"},
        {Drawer::game, "tabGame", Icon::sliders, say("Game", "Spiel"), say("Options", "Optionen")},
    };
    const float tabW = (area.w - 24) / 3;
    for (std::size_t i = 0; i < 3; ++i) {
        const Tab& tab = tabs[i];
        const Rect box{area.x + static_cast<float>(i) * (tabW + 12), barY, tabW, 48};
        const bool open = drawer == tab.drawer;
        if (ui.part(tab.id, box)) {
            drawer = open ? Drawer::none : tab.drawer;
        }
        const bool focus = ui.focused(tab.id);
        canvas.box(box, open ? theme.panelRaised : ui.hovered(box) ? theme.panel : faded(theme.panelDark, 0.95F));
        canvas.outline(box, focus || open ? theme.highlight : theme.line, focus ? 2.5F : 1.0F);
        canvas.icon(tab.icon, {box.x + 14, box.y + 13, 22, 22}, open || focus ? theme.highlight : theme.textMuted);
        const float labelW = canvas.textWidth(upper(tab.label), Face::bold, 13, 0.9F);
        canvas.textIn({box.x + 47, box.y, labelW + 2, box.h}, upper(tab.label), Face::bold, 13, theme.textStrong, Align::left, 0.9F);
        canvas.textIn({box.x + 60 + labelW, box.y, box.w - 96 - labelW, box.h}, tab.value, Face::semibold, 12.5F, theme.textMuted);
        canvas.icon(open ? Icon::up : Icon::down, {box.x + box.w - 30, box.y + 15, 18, 18}, theme.textMuted);
    }

    // Below: the options, the pictures of the game, or how to begin
    const float belowY = barY + 60;
    const Rect below{area.x, belowY, area.w, area.y + area.h - belowY};
    if (drawer != Drawer::none) {
        panel(canvas, theme, below, false);
        const Rect inside{below.x + 18, below.y + 12, below.w - 40, below.h - 20};
        drawRows(canvas, inside, "drawer", drawer == Drawer::picture ? pictureRows() : drawer == Drawer::sound ? soundRows() : gameRows());
        return;
    }
    if (chosen->shots.empty()) {
        panel(canvas, theme, below, false);
        float textY = below.y + 18;
        textY += canvas.paragraph(below.x + 20, textY, below.w - 40, say("How to begin", "So geht es los"), Face::bold, 16, theme.textStrong) + 4;
        canvas.paragraph(below.x + 20, textY, std::min(below.w - 40, 820.0F), say(port.diskHelp()), Face::regular, 14, theme.text);
        return;
    }
    const auto count = static_cast<float>(std::min<std::size_t>(chosen->shots.size(), 2));
    const float shotW = (below.w - 12 * (count - 1)) / count;
    for (std::size_t i = 0; i < static_cast<std::size_t>(count); ++i) {
        const Rect shot{below.x + static_cast<float>(i) * (shotW + 12), below.y, shotW, below.h};
        canvas.shadow(shot);
        canvas.cover(chosen->shots[i], shot, 1.0F, 0.5F, 0.5F);
        canvas.outline(shot, theme.line);
    }
}

void Shell::Impl::drawStart(Canvas& canvas) {
    const float width = std::min(canvas.width(), kWidest) - 2 * kMargin;
    const float left = (canvas.width() - width) / 2;
    canvas.cover(background, {0, 0, canvas.width(), canvas.height()});
    drawHead(canvas, left, width);
    const Rect body{left, kHead + 18, width, canvas.height() - kHead - 18 - kFoot - 8};

    // Left: the choice, and the state of the disks
    constexpr float kSide = 262.0F;
    ui.label(body.x, body.y, entries.size() > 1 ? say("Choose", "Auswahl") : say("Game", "Spiel"));
    const float disksHeight = 58;
    const Rect list{body.x, body.y + 20, kSide, body.h - 20 - disksHeight - 12};
    const float itemHeight = 60, itemStep = 68;
    float y = ui.beginScroll("entries", list, static_cast<float>(entries.size()) * itemStep);
    for (const Entry& item : entries) {
        if (ui.listItem("entry." + item.id, {list.x, y, list.w, itemHeight}, say(item.title), say(item.subtitle), item.id == entry, Icon::play, false)) {
            const bool again = entry == item.id && view == View::home;
            entry = item.id;
            view = View::home;
            if (again && input.select) {
                ui.focus("start");
            }
        }
        y += itemStep;
    }
    ui.endScroll();
    const auto present = static_cast<std::size_t>(std::count_if(disks.begin(), disks.end(), [](const Disk& d) { return d.present; }));
    const Rect diskBox{body.x, body.y + body.h - disksHeight, kSide, disksHeight};
    if (ui.listItem("diskState", diskBox, diskWord(),
                    std::to_string(present) + say(" of ", " von ") + std::to_string(disks.size()) + say(" ready", " bereit"), false, Icon::disk, true)) {
        view = View::disks;
        ui.focus("loadDisks");
    }

    const Rect main{body.x + kSide + 22, body.y, body.w - kSide - 22, body.h};
    if (view == View::home) {
        drawHome(canvas, main);
    } else {
        panel(canvas, theme, main, true);
        const std::string title = view == View::disks ? diskWord() : view == View::controls ? say("Controls", "Steuerung") : say("About", "Info");
        canvas.textIn({main.x + 24, main.y + 18, main.w - 220, 36}, upper(title), Face::bold, 25, theme.textStrong, Align::left, 1.2F);
        if (ui.button("pageBack", {main.x + main.w - 164, main.y + 20, 140, 36}, say("Back", "Zurück"), false, Icon::left, true)) {
            view = View::home;
            ui.focus("start");
        }
        const Rect inside{main.x + 24, main.y + 76, main.w - 48, main.h - 94};
        if (view == View::disks) {
            drawDisks(canvas, inside);
        } else if (view == View::controls) {
            drawControls(canvas, inside);
        } else {
            drawAbout(canvas, inside);
        }
    }

    const Rect foot{left, canvas.height() - kFoot, width, kFoot - 8};
    canvas.textIn(foot, gamepads.empty() ? say("Arrow keys: choose   ·   Enter: confirm   ·   F10: look   ·   F11: fullscreen",
                                               "Pfeiltasten: wählen   ·   Eingabe: bestätigen   ·   F10: Darstellung   ·   F11: Vollbild")
                                         : say("D-Pad: choose   ·   A: confirm   ·   B: back   ·   LB/RB: change game",
                                               "Steuerkreuz: wählen   ·   A: bestätigen   ·   B: zurück   ·   LB/RB: Spiel wechseln"),
                  Face::semibold, 12, theme.textMuted, Align::centre);

    if (input.tab != 0 && !entries.empty()) {
        const auto found = std::find_if(entries.begin(), entries.end(), [&](const Entry& e) { return e.id == entry; });
        const auto count = static_cast<int>(entries.size());
        entry = entries[static_cast<std::size_t>((static_cast<int>(found - entries.begin()) + input.tab + count) % count)].id;
        view = View::home;
    }
    if (input.back || input.close) {
        if (view != View::home) {
            view = View::home;
            ui.focus("start");
        } else if (drawer != Drawer::none) {
            drawer = Drawer::none;
            ui.focus("start");
        } else {
            ui.focus(ui.focused("quit") ? "start" : "quit");
        }
    }
}

// --- Menu of the running game ----------------------------------------------------------------------------

void Shell::Impl::drawPause(Canvas& canvas) {
    const float w = 1010, h = 590;
    const Rect box{(canvas.width() - w) / 2, (canvas.height() - h) / 2, w, h};
    struct Item {
        Page page;
        Icon icon;
        std::string label;
    };
    std::vector<Item> items = {{Page::resume, Icon::play, say("Continue", "Weiter")}};
    if (!slots.empty()) {
        items.push_back({Page::slots, Icon::save, say("Saved games", "Spielstände")});
    }
    items.push_back({Page::picture, Icon::picture, say("Picture", "Grafik")});
    items.push_back({Page::sound, Icon::sound, say("Sound", "Ton")});
    items.push_back({Page::controls, Icon::gamepad, say("Controls", "Steuerung")});
    items.push_back({Page::game, Icon::sliders, say("Game", "Spiel")});
    items.push_back({Page::startMenu, Icon::home, say("Start menu", "Startmenü")});
    items.push_back({Page::quit, Icon::power, say("Quit", "Beenden")});

    // On the page for the picture a part of the game stays visible, with the look that is set.
    const Rect inside{box.x + 296, box.y + 74, box.w - 320, box.h - 92};
    const bool sample = page == Page::picture;
    const Rect hole{inside.x, inside.y + inside.h - 196, inside.w, 196};
    const auto around = [&](const Rect& area, Colour colour) {
        if (!sample) {
            canvas.box(area, colour);
            return;
        }
        canvas.box({area.x, area.y, area.w, hole.y - area.y}, colour);
        canvas.box({area.x, hole.y + hole.h, area.w, area.y + area.h - hole.y - hole.h}, colour);
        canvas.box({area.x, hole.y, hole.x - area.x, hole.h}, colour);
        canvas.box({hole.x + hole.w, hole.y, area.x + area.w - hole.x - hole.w, hole.h}, colour);
    };
    around({0, 0, canvas.width(), canvas.height()}, 0xA8000000);
    around(box, faded(theme.panelDark, 0.96F));
    if (sample) {
        canvas.outline(hole, theme.line);
    }
    canvas.gradient({box.x, box.y, box.w, 56}, theme.panelDark, theme.panelRaised, theme.panelDark, theme.panelRaised);
    canvas.box({box.x, box.y, box.w, 4}, theme.accent);
    canvas.outline(box, theme.line);
    float x = box.x + 22;
    if (!theme.mascot.empty()) {
        canvas.contain(theme.mascot, {x, box.y + 10, 44, 40}, 1.0F, 0.0F);
        x += 54;
    }
    canvas.textIn({x, box.y + 5, 560, 50}, upper(theme.title), Face::bold, 21, theme.textStrong, Align::left, 1.4F);
    canvas.textIn({box.x + box.w - 262, box.y + 5, 240, 50}, upper(say("Paused", "Pause")), Face::bold, 13, theme.highlight, Align::right, 1.6F);

    float y = box.y + 74;
    for (std::size_t i = 0; i < items.size(); ++i) {
        const std::string id = "page" + std::to_string(static_cast<int>(items[i].page));
        const bool picked = ui.listItem(id, {box.x + 18, y, 256, 50}, items[i].label, {}, page == items[i].page, items[i].icon, true);
        if (ui.focused(id)) {
            page = items[i].page;
        }
        if (picked) {
            if (page == Page::resume) {
                decision = Choice{Choice::What::resume, {}};
            } else if (input.select) {
                enterPage = true;
            }
        }
        y += 57;
    }
    canvas.box({box.x + 284, box.y + 74, 1, box.h - 92}, theme.line);

    switch (page) {
        case Page::resume:
        case Page::controls: drawControls(canvas, inside); break;
        case Page::slots: drawSlots(canvas, inside); break;
        case Page::picture: drawRows(canvas, {inside.x, inside.y, inside.w - 10, inside.h - 206}, "picture", pictureRows()); break;
        case Page::sound: drawRows(canvas, {inside.x, inside.y, inside.w - 10, inside.h}, "sound", soundRows()); break;
        case Page::game: drawRows(canvas, {inside.x, inside.y, inside.w - 10, inside.h}, "game", gameRows()); break;
        case Page::startMenu:
        case Page::quit: {
            const bool leave = page == Page::quit;
            canvas.textIn({inside.x + 4, inside.y + 4, inside.w, 32}, leave ? say("Quit the game?", "Spiel beenden?") : say("Back to the start menu?", "Zurück zum Startmenü?"),
                          Face::bold, 22, theme.textStrong);
            canvas.paragraph(inside.x + 4, inside.y + 50, inside.w - 40,
                             say("What you have not saved will be lost.", "Nicht gespeicherter Fortschritt geht verloren."), Face::regular, 14.5F, theme.text);
            if (ui.button("leave", {inside.x + 4, inside.y + 96, 300, 52}, leave ? say("Quit", "Beenden") : say("Start menu", "Startmenü"), true,
                          leave ? Icon::power : Icon::home, true)) {
                decision = Choice{leave ? Choice::What::quit : Choice::What::startMenu, {}};
            }
            break;
        }
    }
    if (enterPage) {
        enterPage = false;
        ui.focusFirstIn(inside);
    }

    const std::string current = "page" + std::to_string(static_cast<int>(page));
    if (input.tab != 0) {
        const auto found = std::find_if(items.begin(), items.end(), [&](const Item& item) { return item.page == page; });
        const auto count = static_cast<int>(items.size());
        const auto next = static_cast<std::size_t>((static_cast<int>(found - items.begin()) + input.tab + count) % count);
        ui.focus("page" + std::to_string(static_cast<int>(items[next].page)));
    } else if (input.close || (input.back && ui.focused(current))) {
        decision = Choice{Choice::What::resume, {}};
    } else if (input.back) {
        ui.focus(current);
    }
}

void Shell::Impl::drawToast(Canvas& canvas) {
    if (toast.empty() || SDL_GetTicks() >= toastUntil) {
        return;
    }
    active = true;  // it must also disappear
    const float width = canvas.textWidth(toast, Face::semibold, 16) + 44;
    const Rect box{(canvas.width() - width) / 2, canvas.height() - 92, width, 44};
    canvas.box(box, faded(theme.panelDark, 0.92F));
    canvas.outline(box, theme.highlight, 1.5F);
    canvas.textIn(box, toast, Face::semibold, 16, theme.textStrong, Align::centre);
}

}  // namespace reborn
