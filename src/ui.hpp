// The parts of the menus and who has the focus. Every part is described anew for each picture.
#pragma once

#include "reborn/canvas.hpp"
#include "reborn/settings.hpp"
#include "reborn/theme.hpp"

#include <map>
#include <string>
#include <vector>

namespace reborn {

struct UiInput {
    int dx = 0;             // arrow keys, stick, cross
    int dy = 0;
    int tab = 0;            // shoulder buttons, Page up and down
    bool select = false;
    bool back = false;      // one step
    bool close = false;     // Esc, Start
    bool click = false;     // left button went down
    bool held = false;      // left button is down
    bool pointerMoved = false;
    bool pointerInside = false;
    float x = 0.0F;         // pointer, in units of the canvas
    float y = 0.0F;
    float wheel = 0.0F;
};

class Ui {
public:
    void begin(Canvas& canvas, const Theme& theme, const UiInput& input);
    void end();

    void focus(std::string id) { wanted_ = std::move(id); }
    void focusFirstIn(const Rect& area);  // of the parts described so far
    [[nodiscard]] const std::string& focusId() const { return focus_; }
    [[nodiscard]] bool focused(const std::string& id) const { return focus_ == id; }
    [[nodiscard]] bool hovered(const Rect& area) const;
    [[nodiscard]] const UiInput& input() const { return input_; }
    [[nodiscard]] Canvas& canvas() { return *canvas_; }
    [[nodiscard]] const Theme& theme() const { return *theme_; }

    // Makes an area available. Returns true if it was chosen.
    bool part(const std::string& id, const Rect& area, bool adjusts = false);
    // Left or right while an adjustable part has the focus.
    [[nodiscard]] int adjustment(const std::string& id) const { return focus_ == id ? adjustment_ : 0; }

    bool listItem(const std::string& id, const Rect& area, const std::string& title, const std::string& subtitle,
                  bool chosen, Icon icon, bool hasIcon);
    bool button(const std::string& id, const Rect& area, const std::string& label, bool strong, Icon icon, bool hasIcon);
    bool iconButton(const std::string& id, const Rect& area, Icon icon, bool chosen, const std::string& hint);
    bool chip(const std::string& id, float x, float y, const std::string& label, bool chosen, float* width);
    [[nodiscard]] float chipWidth(const std::string& label) const;
    // Returns the new value.
    int slider(const std::string& id, const Rect& area, int value, int least, int most, int step, const std::string& unit);
    void label(float x, float y, const std::string& text);

    // Content that may be higher than its area. Returns the y at which it begins.
    float beginScroll(const std::string& id, const Rect& area, float contentHeight);
    void endScroll();

    static constexpr float kChipHeight = 32.0F;

private:
    struct Part {
        std::string id;
        Rect area;
        bool adjusts = false;
        std::string scroll;
    };
    void move(int dx, int dy);

    Canvas* canvas_ = nullptr;
    const Theme* theme_ = nullptr;
    UiInput input_;
    std::string focus_;
    std::string wanted_;
    std::string dragged_;
    std::string chosen_;
    int adjustment_ = 0;
    bool focusVisible_ = true;
    std::vector<Part> parts_;
    std::vector<Part> last_;
    struct Scroll {
        Rect area;
        float content = 0.0F;
        float offset = 0.0F;
        bool follow = false;
    };
    std::map<std::string, Scroll> scrolls_;
    std::string scroll_;
    std::string hint_;
    Rect hintArea_{};
};

}  // namespace reborn
