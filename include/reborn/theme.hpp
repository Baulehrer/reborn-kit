// What makes the menus of one port look like its game. The layout is the same everywhere.
#pragma once

#include "reborn/image.hpp"

#include <cstdint>
#include <string>

namespace reborn {

using Colour = std::uint32_t;  // 0xAARRGGBB

[[nodiscard]] constexpr Colour faded(Colour colour, float opacity) {
    return (colour & 0x00FFFFFFU) |
           static_cast<Colour>(static_cast<float>(colour >> 24) * opacity + 0.5F) << 24;
}

struct Theme {
    // Drawn behind the menus if there is no picture.
    enum class Pattern { stars, waves, bubbles, grid, metal };

    std::string title;    // "Enemy Reborn"
    Pattern pattern = Pattern::stars;

    Colour skyTop = 0xFF05070D;     // background, from top to bottom
    Colour skyBottom = 0xFF142753;
    Colour panelDark = 0xFF090C15;
    Colour panel = 0xFF101626;
    Colour panelRaised = 0xFF1A2747;
    Colour accent = 0xFFCF2635;     // the start button and the mark of the choice
    Colour accentDark = 0xFF701622;
    Colour accentLine = 0xFFFF6873;
    Colour onAccent = 0xFFF7F5F8;   // text on the accent
    Colour highlight = 0xFFFFD34E;  // focus and chosen values
    Colour onHighlight = 0xFF05070D;
    Colour ready = 0xFF6DE18B;
    Colour warning = 0xFFFFB347;
    Colour line = 0xFF35416B;
    Colour text = 0xFFC5C9DC;
    Colour textMuted = 0xFF8E96AD;
    Colour textStrong = 0xFFF7F5F8;

    Image background;  // optional, fills the window
    Image banner;      // optional, fills the head of the window
    Image mascot;      // optional, at the left of the head
    Image logo;        // optional, before the title
};

}  // namespace reborn
