#include "reborn/image.hpp"

#include <SDL3/SDL.h>

#include <string>

#include <algorithm>
#include <cstring>

namespace reborn {
namespace {

Image imageOf(SDL_Surface* surface) {
    if (surface == nullptr) {
        return {};
    }
    SDL_Surface* converted = SDL_ConvertSurface(surface, SDL_PIXELFORMAT_ARGB8888);
    SDL_DestroySurface(surface);
    if (converted == nullptr) {
        return {};
    }
    Image image(converted->w, converted->h);
    for (int y = 0; y < image.height; ++y) {
        std::memcpy(&image.at(0, y), static_cast<const std::uint8_t*>(converted->pixels) + y * converted->pitch,
                    static_cast<std::size_t>(image.width) * 4);
    }
    SDL_DestroySurface(converted);
    return image;
}

std::string utf8Of(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

}  // namespace

Image Image::crop(int x, int y, int w, int h) const {
    const int left = std::clamp(x, 0, width);
    const int top = std::clamp(y, 0, height);
    const int right = std::clamp(x + w, left, width);
    const int bottom = std::clamp(y + h, top, height);
    Image part(right - left, bottom - top);
    for (int row = 0; row < part.height; ++row) {
        for (int column = 0; column < part.width; ++column) {
            part.at(column, row) = at(left + column, top + row);
        }
    }
    return part;
}

Image decodePng(std::span<const unsigned char> data) {
    SDL_IOStream* stream = SDL_IOFromConstMem(data.data(), data.size());
    return stream == nullptr ? Image{} : imageOf(SDL_LoadPNG_IO(stream, true));
}

Image readPng(const std::filesystem::path& file) {
    return imageOf(SDL_LoadPNG(utf8Of(file).c_str()));
}

bool writePng(const Image& image, const std::filesystem::path& file) {
    if (image.empty()) {
        return false;
    }
    SDL_Surface* surface =
        SDL_CreateSurfaceFrom(image.width, image.height, SDL_PIXELFORMAT_ARGB8888,
                              const_cast<std::uint32_t*>(image.pixels.data()), image.width * 4);
    const bool written = surface != nullptr && SDL_SavePNG(surface, utf8Of(file).c_str());
    SDL_DestroySurface(surface);
    return written;
}

}  // namespace reborn
