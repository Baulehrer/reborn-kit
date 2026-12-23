// The connection between the canvas and the window.
#pragma once

#include "gl.hpp"
#include "reborn/canvas.hpp"

#include <array>
#include <map>
#include <tuple>
#include <unordered_map>

#define STBTT_STATIC
#include "stb_truetype.h"

namespace reborn {

struct Canvas::Impl {
    static constexpr int kAtlas = 2048;

    struct Vertex {
        float x, y, u, v;
        std::uint32_t colour;  // 0xAABBGGRR
    };
    struct Batch {
        gl::Uint texture = 0;
        bool letters = false;
        bool clipped = false;
        std::array<int, 4> clip{};
        int first = 0;
        int count = 0;
    };
    struct Glyph {
        int x = 0, y = 0, w = 0, h = 0;      // in the atlas
        float left = 0.0F, top = 0.0F;       // from the pen, in pixels
        float advance = 0.0F;
    };
    struct Texture {
        gl::Uint id = 0;
        std::uint64_t used = 0;
    };

    void setUp(bool embedded);
    void begin(int pixelWidth, int pixelHeight);
    void end();  // draws everything into the current target

    void quad(const Rect& pixels, float u0, float v0, float u1, float v1, const std::array<std::uint32_t, 4>& colours,
              gl::Uint texture, bool letters);
    const Glyph& glyph(Face face, int size, int codepoint);
    const Glyph& symbol(Icon icon, int size);
    gl::Uint textureOf(const Image& image, bool smooth);
    void imagePart(const Image& image, const Rect& area, const Rect& part, float opacity);
    [[nodiscard]] float snap(float units) const;

    int pixelWidth = 0;
    int pixelHeight = 0;
    float scale = 1.0F;
    std::uint64_t round = 0;

    gl::Program program;
    gl::Uint vertexArray = 0;
    gl::Uint buffer = 0;
    std::vector<Vertex> vertices;
    std::vector<Batch> batches;
    bool clipped = false;
    std::array<int, 4> clipArea{};

    std::array<stbtt_fontinfo, 3> fonts{};
    gl::Uint atlas = 0;
    std::vector<std::uint8_t> atlasPixels;
    bool atlasChanged = false;
    int shelfX = 0, shelfY = 0, shelfHeight = 0;
    std::map<std::tuple<int, int, int>, Glyph> glyphs;  // face (or -1 for icons), size, code
    std::unordered_map<std::uint64_t, Texture> textures;

private:
    Glyph place(int w, int h, const std::vector<std::uint8_t>& coverage);
};

// Data made by the build from assets and shaders.
namespace data {
struct Blob {
    const unsigned char* bytes;
    std::size_t size;
};
extern const Blob fontRegular, fontSemibold, fontBold;
extern const Blob passVert, canvasVert, canvasFrag, scaleFrag, smoothFrag, retroFrag, retroPlusFrag, finishFrag,
    lightFrag, dotsFrag, ambientFrag, scalefx1Frag, scalefx2Frag, scalefx3Frag, scalefx4Frag, superxbr1Frag, superxbr2Frag,
    superxbr3Frag;
}  // namespace data

}  // namespace reborn
