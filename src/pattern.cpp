#include "pattern.hpp"

#include <algorithm>
#include <cmath>
#include <random>

namespace reborn {
namespace {

struct Rgb {
    float r, g, b;
};

Rgb rgbOf(Colour colour) {
    return {static_cast<float>(colour >> 16 & 255U), static_cast<float>(colour >> 8 & 255U), static_cast<float>(colour & 255U)};
}

Rgb mixed(Rgb a, Rgb b, float share) {
    return {a.r + (b.r - a.r) * share, a.g + (b.g - a.g) * share, a.b + (b.b - a.b) * share};
}

Colour colourOf(Rgb c) {
    const auto part = [](float v) { return static_cast<Colour>(std::clamp(v, 0.0F, 255.0F)); };
    return 0xFF000000U | part(c.r) << 16 | part(c.g) << 8 | part(c.b);
}

float smooth(float low, float high, float x) {
    const float t = std::clamp((x - low) / (high - low), 0.0F, 1.0F);
    return t * t * (3 - 2 * t);
}

}  // namespace

Image makeBackground(const Theme& theme, int width, int height) {
    Image image(width, height);
    const Rgb top = rgbOf(theme.skyTop), bottom = rgbOf(theme.skyBottom), accent = rgbOf(theme.accent),
              line = rgbOf(theme.line), light = rgbOf(theme.highlight);
    std::mt19937 random(1995);
    std::uniform_real_distribution<float> any(0.0F, 1.0F);
    struct Spot {
        float x, y, size, strength;
    };
    std::vector<Spot> spots;
    const int count = theme.pattern == Theme::Pattern::stars ? 260 : theme.pattern == Theme::Pattern::bubbles ? 34 : 0;
    for (int i = 0; i < count; ++i) {
        spots.push_back({any(random), any(random), any(random), any(random)});
    }
    const auto w = static_cast<float>(width), h = static_cast<float>(height);
    for (int py = 0; py < height; ++py) {
        for (int px = 0; px < width; ++px) {
            const float x = static_cast<float>(px) / w, y = static_cast<float>(py) / h;
            Rgb colour = mixed(top, bottom, smooth(0.0F, 0.95F, y));
            switch (theme.pattern) {
                case Theme::Pattern::stars: {
                    const float cloud = std::sin(x * 7.1F + 2.2F * std::sin(y * 5.3F)) * std::sin(y * 6.7F + 1.7F * std::sin(x * 4.1F));
                    colour = mixed(colour, line, 0.22F * smooth(0.1F, 1.0F, cloud));
                    break;
                }
                case Theme::Pattern::waves: {
                    for (int i = 0; i < 6; ++i) {
                        const auto n = static_cast<float>(i);
                        const float crest = 0.46F + n * 0.095F + 0.018F * std::sin(x * (9.0F + n * 2.3F) + n * 1.9F) +
                                            0.008F * std::sin(x * (23.0F - n) + n);
                        if (y > crest) {
                            colour = mixed(colour, mixed(bottom, line, 0.35F + n * 0.07F), 0.32F);
                            colour = mixed(colour, light, 0.22F * (1.0F - smooth(0.0F, 0.006F, y - crest)));
                        }
                    }
                    break;
                }
                case Theme::Pattern::grid: {
                    const float gx = std::abs(std::fmod(x * w / h * 14.0F + 0.5F, 1.0F) - 0.5F);
                    const float gy = std::abs(std::fmod(y * 14.0F + 0.5F, 1.0F) - 0.5F);
                    colour = mixed(colour, line, 0.35F * (1.0F - smooth(0.0F, 0.03F, std::min(gx, gy))));
                    colour = mixed(colour, {0, 0, 0}, py % 3 == 0 ? 0.16F : 0.0F);
                    break;
                }
                case Theme::Pattern::metal: {
                    const float brushed = std::sin(static_cast<float>(py) * 1.7F) * 0.5F + std::sin(static_cast<float>(py) * 0.37F + 2.0F) * 0.5F;
                    colour = mixed(colour, line, 0.05F + 0.04F * brushed);
                    const float beam = std::abs(x + y * 0.55F - 0.92F);
                    colour = mixed(colour, accent, 0.22F * (1.0F - smooth(0.0F, 0.20F, beam)));
                    break;
                }
                case Theme::Pattern::bubbles: break;
            }
            const float edge = std::hypot(x - 0.5F, (y - 0.5F) * 0.8F);
            image.at(px, py) = colourOf(mixed(colour, {0, 0, 0}, 0.45F * smooth(0.35F, 0.75F, edge)));
        }
    }
    const auto blend = [&](int x, int y, Rgb colour, float share) {
        if (x >= 0 && y >= 0 && x < width && y < height) {
            image.at(x, y) = colourOf(mixed(rgbOf(image.at(x, y)), colour, share));
        }
    };
    for (const Spot& spot : spots) {
        const int cx = static_cast<int>(spot.x * w), cy = static_cast<int>(spot.y * h);
        if (theme.pattern == Theme::Pattern::stars) {
            const Rgb white{235, 238, 255};
            const float bright = 0.15F + 0.75F * spot.strength * spot.strength;
            blend(cx, cy, white, bright);
            if (spot.size > 0.9F) {
                for (const auto [dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
                    blend(cx + dx, cy + dy, white, bright * 0.4F);
                }
            }
        } else {
            const float radius = h * (0.02F + 0.10F * spot.size * spot.size);
            const int reach = static_cast<int>(radius) + 2;
            for (int dy = -reach; dy <= reach; ++dy) {
                for (int dx = -reach; dx <= reach; ++dx) {
                    const float d = std::hypot(static_cast<float>(dx), static_cast<float>(dy));
                    const float ring = 1.0F - smooth(0.0F, radius * 0.16F + 1.0F, std::abs(d - radius * 0.92F));
                    const float inside = d < radius ? 0.10F : 0.0F;
                    const float shine = 1.0F - smooth(0.0F, radius * 0.3F, std::hypot(static_cast<float>(dx) + radius * 0.35F, static_cast<float>(dy) + radius * 0.35F));
                    blend(cx + dx, cy + dy, spot.strength > 0.5F ? accent : line, 0.30F * std::max(ring, inside));
                    blend(cx + dx, cy + dy, light, 0.35F * shine);
                }
            }
        }
    }
    return image;
}

}  // namespace reborn
