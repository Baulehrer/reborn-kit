// Draws the menus: boxes, pictures, icons and text, sharp in every size of the window.
#pragma once

#include "reborn/image.hpp"
#include "reborn/theme.hpp"
#include "reborn/video.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reborn {

enum class Face { regular, semibold, bold };
enum class Align { left, centre, right };
enum class Icon {
    play, sliders, disk, gamepad, info, up, down, left, right, power, check, warning, sound, picture, home, save, load,
    globe, folder, trophy,
};

// All sizes and positions are in units of which the window is at least 1280 wide and 720 high.
class Canvas {
public:
    Canvas();
    ~Canvas();
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    [[nodiscard]] float width() const;
    [[nodiscard]] float height() const;
    [[nodiscard]] float scale() const;  // pixels for each unit

    void box(const Rect& area, Colour colour);
    void gradient(const Rect& area, Colour upperLeft, Colour upperRight, Colour lowerLeft, Colour lowerRight);
    void outline(const Rect& area, Colour colour, float thickness = 1.0F);
    void shadow(const Rect& area);
    // Fills the area and cuts off what is too much. Pixels of old games stay sharp.
    void cover(const Image& image, const Rect& area, float opacity = 1.0F, float focusX = 0.5F, float focusY = 0.5F);
    // Shows the whole image inside of the area.
    void contain(const Image& image, const Rect& area, float opacity = 1.0F, float alignX = 0.5F, float alignY = 0.5F);
    void icon(Icon icon, const Rect& area, Colour colour);

    // Returns the width. y is the line on which the letters stand.
    float text(float x, float y, std::string_view utf8, Face face, float size, Colour colour, float spacing = 0.0F);
    // One line in the middle of the height; shortened if it is too long.
    void textIn(const Rect& area, std::string_view utf8, Face face, float size, Colour colour,
                Align align = Align::left, float spacing = 0.0F);
    // Several lines. Returns the height used.
    float paragraph(float x, float y, float width, std::string_view utf8, Face face, float size, Colour colour);
    [[nodiscard]] float textWidth(std::string_view utf8, Face face, float size, float spacing = 0.0F) const;
    [[nodiscard]] std::vector<std::string> lines(std::string_view utf8, Face face, float size, float width) const;

    void clip(const Rect& area);
    void endClip();

    // For the window.
    struct Impl;
    [[nodiscard]] Impl& impl() { return *impl_; }

private:
    std::unique_ptr<Impl> impl_;
};

// Capital letters, also for umlauts.
[[nodiscard]] std::string upper(std::string_view utf8);

}  // namespace reborn
