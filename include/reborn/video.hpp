// The window. Shows the pictures of a game with one of the five looks, and everything the menus draw.
#pragma once

#include "reborn/image.hpp"
#include "reborn/settings.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

namespace reborn {

struct Rect {
    float x = 0.0F;
    float y = 0.0F;
    float w = 0.0F;
    float h = 0.0F;

    [[nodiscard]] bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

// One picture of a game, 0x??RRGGBB.
struct Frame {
    const std::uint32_t* pixels = nullptr;
    int width = 0;
    int height = 0;            // raster lines of the original
    int stride = 0;            // pixels from line to line; 0: width
    int columnsPerPixel = 1;   // 2 if the picture is in the high resolution of the Amiga
    float pixelAspect = 16.0F / 15.0F;  // width of a low resolution pixel on a television, relative to its height
    bool wide = false;         // the game shows more at the sides
    Rect area{0.0F, 0.0F, 1.0F, 1.0F};  // place in the window, in parts of its size
    Rect part;                 // only this is shown, in pixels and parts of them; empty: everything
};

// A display of lamps beside the picture, drawn as round dots.
struct Dots {
    const std::uint32_t* pixels = nullptr;  // 0x??RRGGBB
    int width = 0;
    int height = 0;
    Rect area;  // place in the window, in parts of its size
};

class Canvas;
struct Theme;

class Video {
public:
    // The window is made for the settings. Throws std::runtime_error without OpenGL 3.3 or OpenGL ES 3.0.
    Video(const std::string& title, const Settings& settings, const Theme& theme);
    ~Video();
    Video(const Video&) = delete;
    Video& operator=(const Video&) = delete;

    void apply(const Settings& settings);

    // A game: take over a picture, or take it over and show it.
    void put(const Frame& frame);
    void show(const Frame& frame);
    void put(const Dots& dots);  // stays until the picture is forgotten

    // A menu: begin, draw with the canvas, then finish. A menu over a game shows its last picture behind.
    Canvas& begin(bool overGame);
    void finish();

    // Between the window and the picture shown last, in its pixels. The result may lie outside.
    [[nodiscard]] SDL_FPoint toPicture(float windowX, float windowY) const;
    [[nodiscard]] SDL_FPoint toWindow(float pictureX, float pictureY) const;
    // Pixels of the window for every unit of the events of SDL.
    [[nodiscard]] float density() const;

    [[nodiscard]] SDL_Window* window() const;
    [[nodiscard]] int width() const;   // in pixels
    [[nodiscard]] int height() const;
    [[nodiscard]] bool hasPicture() const;
    void forgetPicture();
    [[nodiscard]] Image lastPicture() const;  // as the game made it

    // The next finished picture of the window goes into this file.
    void saveNext(std::filesystem::path file);
    [[nodiscard]] std::uint64_t shown() const;  // pictures since the start

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace reborn
