#define STB_TRUETYPE_IMPLEMENTATION
#include "canvas_impl.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace reborn {
namespace {

std::uint32_t swapped(Colour colour) {
    return (colour & 0xFF00FF00U) | (colour >> 16 & 0xFFU) | (colour & 0xFFU) << 16;
}

// Reads one letter; damaged text gives a question mark.
int nextLetter(std::string_view text, std::size_t& at) {
    const auto first = static_cast<unsigned char>(text[at++]);
    int more = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0;
    if (first < 0x80) {
        return first;
    }
    if (more == 0) {
        return '?';
    }
    int code = first & (0x3F >> more);
    while (more-- > 0) {
        if (at >= text.size() || (static_cast<unsigned char>(text[at]) & 0xC0) != 0x80) {
            return '?';
        }
        code = code << 6 | (static_cast<unsigned char>(text[at++]) & 0x3F);
    }
    return code;
}

// --- Icons, on a grid of 24 x 24 -------------------------------------------------------------------------

struct Shape {
    enum class Kind { stroke, ring, disc, area, hole } kind;
    std::vector<float> values;  // stroke: points; ring, disc: centre and radius; area, hole: corners
};

std::vector<Shape> shapesOf(Icon icon) {
    using K = Shape::Kind;
    switch (icon) {
        case Icon::play: return {{K::area, {7, 4, 20, 12, 7, 20}}};
        case Icon::sliders:
            return {{K::stroke, {4, 6, 20, 6}}, {K::stroke, {4, 12, 20, 12}}, {K::stroke, {4, 18, 20, 18}},
                    {K::disc, {15, 6, 2.6F}}, {K::disc, {8, 12, 2.6F}}, {K::disc, {14, 18, 2.6F}}};
        case Icon::disk:
            return {{K::stroke, {4, 4, 17, 4, 20, 7, 20, 20, 4, 20, 4, 4}}, {K::stroke, {8, 4, 8, 9, 15, 9, 15, 4}},
                    {K::stroke, {7, 20, 7, 13, 17, 13, 17, 20}}};
        case Icon::gamepad:
            return {{K::stroke, {7, 7, 17, 7, 20, 10, 21.5F, 17, 19, 18.5F, 15.5F, 15, 8.5F, 15, 5, 18.5F, 2.5F, 17, 4, 10, 7, 7}},
                    {K::stroke, {8, 9.2F, 8, 12.8F}}, {K::stroke, {6.2F, 11, 9.8F, 11}}, {K::disc, {15.2F, 12, 1.1F}},
                    {K::disc, {17, 10, 1.1F}}};
        case Icon::info: return {{K::ring, {12, 12, 9}}, {K::stroke, {12, 11, 12, 16.5F}}, {K::disc, {12, 7.7F, 1.25F}}};
        case Icon::up: return {{K::stroke, {6, 15, 12, 9, 18, 15}}};
        case Icon::down: return {{K::stroke, {6, 9, 12, 15, 18, 9}}};
        case Icon::left: return {{K::stroke, {15, 6, 9, 12, 15, 18}}};
        case Icon::right: return {{K::stroke, {9, 6, 15, 12, 9, 18}}};
        case Icon::power: {
            Shape arc{K::stroke, {}};
            for (int i = 0; i <= 24; ++i) {
                const float angle = (-50.0F + 280.0F * static_cast<float>(i) / 24.0F) * 3.14159265F / 180.0F;
                arc.values.insert(arc.values.end(), {12 + 8 * std::cos(angle), 13 + 8 * std::sin(angle)});
            }
            return {arc, {K::stroke, {12, 3, 12, 12}}};
        }
        case Icon::check: return {{K::stroke, {5, 12.5F, 10, 17.5F, 19.5F, 7}}};
        case Icon::warning:
            return {{K::stroke, {12, 4, 21, 20, 3, 20, 12, 4}}, {K::stroke, {12, 10, 12, 14.5F}}, {K::disc, {12, 17.2F, 1.1F}}};
        case Icon::sound:
            return {{K::area, {4, 9, 8, 9, 13, 5, 13, 19, 8, 15, 4, 15}},
                    {K::stroke, {16, 9, 17.2F, 12, 16, 15}}, {K::stroke, {18.6F, 6.5F, 20.8F, 12, 18.6F, 17.5F}}};
        case Icon::picture:
            return {{K::stroke, {3, 5, 21, 5, 21, 19, 3, 19, 3, 5}}, {K::stroke, {5, 17, 10, 11, 13.5F, 14.5F, 16, 12, 19.5F, 16.5F}},
                    {K::disc, {16.3F, 8.8F, 1.4F}}};
        case Icon::home: return {{K::stroke, {3.5F, 12, 12, 4, 20.5F, 12}}, {K::stroke, {6, 10.5F, 6, 20, 18, 20, 18, 10.5F}}};
        case Icon::save: return {{K::stroke, {12, 4, 12, 15}}, {K::stroke, {7.5F, 11, 12, 15.5F, 16.5F, 11}}, {K::stroke, {4, 16, 4, 20, 20, 20, 20, 16}}};
        case Icon::load: return {{K::stroke, {12, 15, 12, 4}}, {K::stroke, {7.5F, 8.5F, 12, 4, 16.5F, 8.5F}}, {K::stroke, {4, 16, 4, 20, 20, 20, 20, 16}}};
        case Icon::globe:
            return {{K::ring, {12, 12, 9}}, {K::stroke, {3, 12, 21, 12}}, {K::stroke, {12, 3, 8.2F, 7.5F, 7.4F, 12, 8.2F, 16.5F, 12, 21, 15.8F, 16.5F, 16.6F, 12, 15.8F, 7.5F, 12, 3}}};
        case Icon::folder: return {{K::stroke, {3, 6, 9, 6, 11, 8.5F, 21, 8.5F, 21, 19, 3, 19, 3, 6}}};
        case Icon::trophy:
            return {{K::area, {7, 4, 17, 4, 16.3F, 11, 14, 14, 10, 14, 7.7F, 11}}, {K::stroke, {7, 6, 3.8F, 6, 4.6F, 9.5F, 7.8F, 11}},
                    {K::stroke, {17, 6, 20.2F, 6, 19.4F, 9.5F, 16.2F, 11}}, {K::stroke, {12, 14, 12, 18}}, {K::stroke, {8, 20, 16, 20}}};
    }
    return {};
}

float distanceTo(const Shape& shape, float x, float y) {
    const auto& v = shape.values;
    constexpr float kHalfStroke = 0.95F;
    if (shape.kind == Shape::Kind::ring) {
        return std::abs(std::hypot(x - v[0], y - v[1]) - v[2]) - kHalfStroke;
    }
    if (shape.kind == Shape::Kind::disc) {
        return std::hypot(x - v[0], y - v[1]) - v[2];
    }
    const bool closed = shape.kind != Shape::Kind::stroke;
    const std::size_t count = v.size() / 2;
    float nearest = 1000.0F;
    bool inside = false;
    for (std::size_t i = 0; i < (closed ? count : count - 1); ++i) {
        const std::size_t j = (i + 1) % count;
        const float ax = v[i * 2], ay = v[i * 2 + 1], bx = v[j * 2], by = v[j * 2 + 1];
        const float dx = bx - ax, dy = by - ay;
        const float along = std::clamp(((x - ax) * dx + (y - ay) * dy) / std::max(dx * dx + dy * dy, 0.0001F), 0.0F, 1.0F);
        nearest = std::min(nearest, std::hypot(x - ax - along * dx, y - ay - along * dy));
        if ((ay > y) != (by > y) && x < (bx - ax) * (y - ay) / (by - ay) + ax) {
            inside = !inside;
        }
    }
    return closed ? (inside ? -nearest : nearest) : nearest - kHalfStroke;
}

}  // namespace

std::string upper(std::string_view utf8) {
    std::string result;
    for (std::size_t i = 0; i < utf8.size(); ++i) {
        const auto letter = static_cast<unsigned char>(utf8[i]);
        if (letter == 0xC3 && i + 1 < utf8.size()) {
            const auto next = static_cast<unsigned char>(utf8[++i]);
            result += static_cast<char>(letter);
            result += static_cast<char>(next >= 0xA0 && next <= 0xBE && next != 0xB7 ? next - 0x20 : next);
        } else {
            result += static_cast<char>(letter >= 'a' && letter <= 'z' ? letter - 32 : letter);
        }
    }
    return result;
}

// --- Drawing ---------------------------------------------------------------------------------------------

void Canvas::Impl::setUp(bool embedded) {
    const auto textOf = [](const data::Blob& blob) { return reinterpret_cast<const char*>(blob.bytes); };
    program.build("canvas", textOf(data::canvasVert), textOf(data::canvasFrag), embedded);
    gl::GenVertexArrays(1, &vertexArray);
    gl::GenBuffers(1, &buffer);
    gl::BindVertexArray(vertexArray);
    gl::BindBuffer(gl::kArrayBuffer, buffer);
    constexpr gl::Size kStride = sizeof(Vertex);
    const auto offset = [](std::size_t bytes) { return reinterpret_cast<const void*>(bytes); };
    gl::VertexAttribPointer(0, 2, gl::kFloat, 0, kStride, offset(0));
    gl::VertexAttribPointer(1, 2, gl::kFloat, 0, kStride, offset(8));
    gl::VertexAttribPointer(2, 4, gl::kUnsignedByte, 1, kStride, offset(16));
    for (gl::Uint i = 0; i < 3; ++i) {
        gl::EnableVertexAttribArray(i);
    }
    const data::Blob* blobs[] = {&data::fontRegular, &data::fontSemibold, &data::fontBold};
    for (std::size_t i = 0; i < fonts.size(); ++i) {
        if (stbtt_InitFont(&fonts[i], blobs[i]->bytes, 0) == 0) {
            throw std::runtime_error("The font of the menus is damaged.");
        }
    }
    atlasPixels.assign(static_cast<std::size_t>(kAtlas) * kAtlas, 0);
    gl::GenTextures(1, &atlas);
    gl::BindTexture(gl::kTexture2D, atlas);
    for (const gl::Enum filter : {gl::kMinFilter, gl::kMagFilter}) {
        gl::TexParameteri(gl::kTexture2D, filter, static_cast<gl::Int>(gl::kLinear));
    }
    gl::TexParameteri(gl::kTexture2D, gl::kWrapS, static_cast<gl::Int>(gl::kClampToEdge));
    gl::TexParameteri(gl::kTexture2D, gl::kWrapT, static_cast<gl::Int>(gl::kClampToEdge));
}

void Canvas::Impl::begin(int w, int h) {
    pixelWidth = w;
    pixelHeight = h;
    scale = std::max(0.25F, std::min(static_cast<float>(w) / 1280.0F, static_cast<float>(h) / 720.0F));
    vertices.clear();
    batches.clear();
    clipped = false;
    ++round;
    if (glyphs.empty() || shelfY > kAtlas * 3 / 4) {
        // Start again; happens after many changes of the size of the window.
        glyphs.clear();
        std::fill(atlasPixels.begin(), atlasPixels.end(), std::uint8_t{0});
        shelfX = shelfY = shelfHeight = 0;
        place(4, 4, std::vector<std::uint8_t>(16, 255));  // white, for boxes
    }
}

void Canvas::Impl::end() {
    if (atlasChanged) {
        atlasChanged = false;
        gl::BindTexture(gl::kTexture2D, atlas);
        gl::PixelStorei(gl::kUnpackAlignment, 1);
        gl::TexImage2D(gl::kTexture2D, 0, static_cast<gl::Int>(gl::kR8), kAtlas, kAtlas, 0, gl::kRed, gl::kUnsignedByte,
                       atlasPixels.data());
        gl::PixelStorei(gl::kUnpackAlignment, 4);
    }
    gl::Viewport(0, 0, pixelWidth, pixelHeight);
    gl::Enable(gl::kBlend);
    gl::BlendFuncSeparate(gl::kSrcAlpha, gl::kOneMinusSrcAlpha, gl::kOne, gl::kOneMinusSrcAlpha);
    program.use();
    program.set("size", static_cast<float>(pixelWidth), static_cast<float>(pixelHeight));
    program.set("source", 0);
    gl::ActiveTexture(gl::kTexture0);
    gl::BindVertexArray(vertexArray);
    gl::BindBuffer(gl::kArrayBuffer, buffer);
    gl::BufferData(gl::kArrayBuffer, static_cast<std::ptrdiff_t>(vertices.size() * sizeof(Vertex)), vertices.data(),
                   gl::kStreamDraw);
    for (const Batch& batch : batches) {
        if (batch.clipped) {
            gl::Enable(gl::kScissorTest);
            gl::Scissor(batch.clip[0], pixelHeight - batch.clip[1] - batch.clip[3], batch.clip[2], batch.clip[3]);
        } else {
            gl::Disable(gl::kScissorTest);
        }
        program.set("letters", batch.letters ? 1 : 0);
        gl::BindTexture(gl::kTexture2D, batch.texture);
        gl::DrawArrays(gl::kTriangles, batch.first, batch.count);
    }
    gl::Disable(gl::kScissorTest);
    gl::Disable(gl::kBlend);
    for (auto it = textures.begin(); it != textures.end();) {
        if (it->second.used + 600 < round) {
            gl::DeleteTextures(1, &it->second.id);
            it = textures.erase(it);
        } else {
            ++it;
        }
    }
}

float Canvas::Impl::snap(float units) const { return std::round(units * scale); }

void Canvas::Impl::quad(const Rect& r, float u0, float v0, float u1, float v1,
                        const std::array<std::uint32_t, 4>& colours, gl::Uint texture, bool letters) {
    if (batches.empty() || batches.back().texture != texture || batches.back().letters != letters ||
        batches.back().clipped != clipped || (clipped && batches.back().clip != clipArea)) {
        batches.push_back({texture, letters, clipped, clipArea, static_cast<int>(vertices.size()), 0});
    }
    const Vertex a{r.x, r.y, u0, v0, colours[0]};
    const Vertex b{r.x + r.w, r.y, u1, v0, colours[1]};
    const Vertex c{r.x, r.y + r.h, u0, v1, colours[2]};
    const Vertex d{r.x + r.w, r.y + r.h, u1, v1, colours[3]};
    vertices.insert(vertices.end(), {a, b, c, b, d, c});
    batches.back().count += 6;
}

Canvas::Impl::Glyph Canvas::Impl::place(int w, int h, const std::vector<std::uint8_t>& coverage) {
    if (shelfX + w + 1 > kAtlas) {
        shelfX = 0;
        shelfY += shelfHeight + 1;
        shelfHeight = 0;
    }
    if (w >= kAtlas || shelfY + h + 1 > kAtlas) {
        return {};  // the next round starts with an empty atlas
    }
    Glyph glyph;
    glyph.x = shelfX;
    glyph.y = shelfY;
    glyph.w = w;
    glyph.h = h;
    for (int row = 0; row < h; ++row) {
        std::copy_n(coverage.begin() + static_cast<std::ptrdiff_t>(row) * w, w,
                    atlasPixels.begin() + static_cast<std::ptrdiff_t>(shelfY + row) * kAtlas + shelfX);
    }
    shelfX += w + 1;
    shelfHeight = std::max(shelfHeight, h);
    atlasChanged = true;
    return glyph;
}

const Canvas::Impl::Glyph& Canvas::Impl::glyph(Face face, int size, int codepoint) {
    const auto key = std::make_tuple(static_cast<int>(face), size, codepoint);
    if (const auto found = glyphs.find(key); found != glyphs.end()) {
        return found->second;
    }
    const stbtt_fontinfo& font = fonts[static_cast<std::size_t>(face)];
    const float factor = stbtt_ScaleForMappingEmToPixels(&font, static_cast<float>(size));
    int index = stbtt_FindGlyphIndex(&font, codepoint);
    int advance = 0;
    int bearing = 0;
    stbtt_GetGlyphHMetrics(&font, index, &advance, &bearing);
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    stbtt_GetGlyphBitmapBox(&font, index, factor, factor, &x0, &y0, &x1, &y1);
    Glyph made;
    if (x1 > x0 && y1 > y0) {
        std::vector<std::uint8_t> coverage(static_cast<std::size_t>(x1 - x0) * static_cast<std::size_t>(y1 - y0));
        stbtt_MakeGlyphBitmap(&font, coverage.data(), x1 - x0, y1 - y0, x1 - x0, factor, factor, index);
        made = place(x1 - x0, y1 - y0, coverage);
    }
    made.left = static_cast<float>(x0);
    made.top = static_cast<float>(y0);
    made.advance = static_cast<float>(advance) * factor;
    return glyphs[key] = made;
}

const Canvas::Impl::Glyph& Canvas::Impl::symbol(Icon icon, int size) {
    const auto key = std::make_tuple(-1, size, static_cast<int>(icon));
    if (const auto found = glyphs.find(key); found != glyphs.end()) {
        return found->second;
    }
    const std::vector<Shape> shapes = shapesOf(icon);
    const float unit = 24.0F / static_cast<float>(size);
    std::vector<std::uint8_t> coverage(static_cast<std::size_t>(size) * static_cast<std::size_t>(size));
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            float nearest = 1000.0F;
            for (const Shape& shape : shapes) {
                nearest = std::min(nearest, distanceTo(shape, (static_cast<float>(x) + 0.5F) * unit,
                                                       (static_cast<float>(y) + 0.5F) * unit));
            }
            coverage[static_cast<std::size_t>(y * size + x)] =
                static_cast<std::uint8_t>(std::clamp(0.5F - nearest / unit, 0.0F, 1.0F) * 255.0F + 0.5F);
        }
    }
    return glyphs[key] = place(size, size, coverage);
}

gl::Uint Canvas::Impl::textureOf(const Image& image, bool smooth) {
    // Images have no identity of their own: address, size and some samples stand for it.
    std::uint64_t key = 1469598103934665603U;
    const auto mix = [&](std::uint64_t value) { key = (key ^ value) * 1099511628211U; };
    mix(reinterpret_cast<std::uintptr_t>(image.pixels.data()));
    mix(static_cast<std::uint64_t>(image.width) << 32 | static_cast<std::uint32_t>(image.height));
    mix(smooth ? 1 : 0);
    for (std::size_t i = 0; i < 97; ++i) {
        mix(image.pixels[i * (image.pixels.size() - 1) / 96]);
    }
    Texture& texture = textures[key];
    texture.used = round;
    if (texture.id == 0) {
        std::vector<std::uint32_t> pixels(image.pixels.size());
        std::transform(image.pixels.begin(), image.pixels.end(), pixels.begin(), swapped);
        gl::GenTextures(1, &texture.id);
        gl::BindTexture(gl::kTexture2D, texture.id);
        const auto filter = static_cast<gl::Int>(smooth ? gl::kLinear : gl::kNearest);
        gl::TexParameteri(gl::kTexture2D, gl::kMinFilter, static_cast<gl::Int>(gl::kLinear));
        gl::TexParameteri(gl::kTexture2D, gl::kMagFilter, filter);
        gl::TexParameteri(gl::kTexture2D, gl::kWrapS, static_cast<gl::Int>(gl::kClampToEdge));
        gl::TexParameteri(gl::kTexture2D, gl::kWrapT, static_cast<gl::Int>(gl::kClampToEdge));
        gl::TexImage2D(gl::kTexture2D, 0, static_cast<gl::Int>(gl::kRgba8), image.width, image.height, 0, gl::kRgba,
                       gl::kUnsignedByte, pixels.data());
    }
    return texture.id;
}

void Canvas::Impl::imagePart(const Image& image, const Rect& area, const Rect& part, float opacity) {
    // Pictures of old games have few pixels and stay sharp; photographs and paintings are smoothed.
    const bool smooth = image.width > 720 || area.w * scale < part.w;
    const std::uint32_t tint = 0x00FFFFFFU | static_cast<std::uint32_t>(std::clamp(opacity, 0.0F, 1.0F) * 255.0F) << 24;
    const float left = snap(area.x), top = snap(area.y);
    quad({left, top, snap(area.x + area.w) - left, snap(area.y + area.h) - top}, part.x / static_cast<float>(image.width),
         part.y / static_cast<float>(image.height), (part.x + part.w) / static_cast<float>(image.width),
         (part.y + part.h) / static_cast<float>(image.height), {tint, tint, tint, tint}, textureOf(image, smooth), false);
}

Canvas::Canvas() : impl_(std::make_unique<Impl>()) {}
Canvas::~Canvas() = default;

float Canvas::width() const { return static_cast<float>(impl_->pixelWidth) / impl_->scale; }
float Canvas::height() const { return static_cast<float>(impl_->pixelHeight) / impl_->scale; }
float Canvas::scale() const { return impl_->scale; }

void Canvas::gradient(const Rect& area, Colour a, Colour b, Colour c, Colour d) {
    const float left = impl_->snap(area.x), top = impl_->snap(area.y);
    constexpr float kWhite = 2.0F / Impl::kAtlas;
    impl_->quad({left, top, impl_->snap(area.x + area.w) - left, impl_->snap(area.y + area.h) - top}, kWhite, kWhite,
                kWhite, kWhite, {swapped(a), swapped(b), swapped(c), swapped(d)}, impl_->atlas, true);
}

void Canvas::box(const Rect& area, Colour colour) { gradient(area, colour, colour, colour, colour); }

void Canvas::outline(const Rect& area, Colour colour, float thickness) {
    const float t = std::max(1.0F, std::round(thickness * impl_->scale)) / impl_->scale;
    box({area.x, area.y, area.w, t}, colour);
    box({area.x, area.y + area.h - t, area.w, t}, colour);
    box({area.x, area.y + t, t, area.h - 2 * t}, colour);
    box({area.x + area.w - t, area.y + t, t, area.h - 2 * t}, colour);
}

void Canvas::shadow(const Rect& area) {
    for (int i = 6; i > 0; --i) {
        const float spread = static_cast<float>(i) * 2.5F;
        box({area.x - spread, area.y - spread + 7, area.w + 2 * spread, area.h + 2 * spread}, 0x12000000);
    }
}

void Canvas::cover(const Image& image, const Rect& area, float opacity, float focusX, float focusY) {
    if (image.empty() || area.w <= 0 || area.h <= 0) {
        return;
    }
    const auto w = static_cast<float>(image.width), h = static_cast<float>(image.height);
    const float zoom = std::max(area.w / w, area.h / h);
    const float partW = area.w / zoom, partH = area.h / zoom;
    impl_->imagePart(image, area, {(w - partW) * focusX, (h - partH) * focusY, partW, partH}, opacity);
}

void Canvas::contain(const Image& image, const Rect& area, float opacity, float alignX, float alignY) {
    if (image.empty() || area.w <= 0 || area.h <= 0) {
        return;
    }
    const auto w = static_cast<float>(image.width), h = static_cast<float>(image.height);
    const float zoom = std::min(area.w / w, area.h / h);
    impl_->imagePart(image, {area.x + (area.w - w * zoom) * alignX, area.y + (area.h - h * zoom) * alignY, w * zoom, h * zoom},
                     {0, 0, w, h}, opacity);
}

void Canvas::icon(Icon which, const Rect& area, Colour colour) {
    const int size = std::max(8, static_cast<int>(std::round(std::min(area.w, area.h) * impl_->scale)));
    const Impl::Glyph glyph = impl_->symbol(which, size);
    const auto s = static_cast<float>(size);
    const std::uint32_t c = swapped(colour);
    constexpr float kUnit = 1.0F / Impl::kAtlas;
    impl_->quad({std::round((area.x + area.w / 2) * impl_->scale - s / 2), std::round((area.y + area.h / 2) * impl_->scale - s / 2), s, s},
                static_cast<float>(glyph.x) * kUnit, static_cast<float>(glyph.y) * kUnit,
                static_cast<float>(glyph.x + glyph.w) * kUnit, static_cast<float>(glyph.y + glyph.h) * kUnit, {c, c, c, c},
                impl_->atlas, true);
}

float Canvas::text(float x, float y, std::string_view utf8, Face face, float size, Colour colour, float spacing) {
    const int pixels = std::max(6, static_cast<int>(std::round(size * impl_->scale)));
    const std::uint32_t c = swapped(colour);
    constexpr float kUnit = 1.0F / Impl::kAtlas;
    const float start = x * impl_->scale;
    const float line = std::round(y * impl_->scale);
    float pen = start;
    for (std::size_t i = 0; i < utf8.size();) {
        const Impl::Glyph& glyph = impl_->glyph(face, pixels, nextLetter(utf8, i));
        if (glyph.w > 0) {
            impl_->quad({std::round(pen) + glyph.left, line + glyph.top, static_cast<float>(glyph.w), static_cast<float>(glyph.h)},
                        static_cast<float>(glyph.x) * kUnit, static_cast<float>(glyph.y) * kUnit,
                        static_cast<float>(glyph.x + glyph.w) * kUnit, static_cast<float>(glyph.y + glyph.h) * kUnit,
                        {c, c, c, c}, impl_->atlas, true);
        }
        pen += glyph.advance + spacing * impl_->scale;
    }
    return (pen - start) / impl_->scale;
}

float Canvas::textWidth(std::string_view utf8, Face face, float size, float spacing) const {
    const int pixels = std::max(6, static_cast<int>(std::round(size * impl_->scale)));
    float width = 0.0F;
    int letters = 0;
    for (std::size_t i = 0; i < utf8.size(); ++letters) {
        width += impl_->glyph(face, pixels, nextLetter(utf8, i)).advance;
    }
    return width / impl_->scale + spacing * static_cast<float>(std::max(0, letters - 1));
}

void Canvas::textIn(const Rect& area, std::string_view utf8, Face face, float size, Colour colour, Align align,
                    float spacing) {
    std::string line(utf8);
    float width = textWidth(line, face, size, spacing);
    if (width > area.w + 0.5F) {
        while (!line.empty() && width > area.w) {
            do {
                line.pop_back();
            } while (!line.empty() && (static_cast<unsigned char>(line.back()) & 0xC0) == 0x80);
            if (!line.empty() && static_cast<unsigned char>(line.back()) >= 0xC0) {
                line.pop_back();
            }
            width = textWidth(line + "…", face, size, spacing);
        }
        line += "…";
    }
    const float x = align == Align::left ? area.x : align == Align::centre ? area.x + (area.w - width) / 2 : area.x + area.w - width;
    text(x, area.y + area.h / 2 + size * 0.357F, line, face, size, colour, spacing);  // half of a capital letter
}

std::vector<std::string> Canvas::lines(std::string_view utf8, Face face, float size, float width) const {
    std::vector<std::string> result;
    std::string line;
    std::size_t at = 0;
    while (at <= utf8.size()) {
        const std::size_t end = std::min(utf8.find_first_of(" \n", at), utf8.size());
        const std::string word(utf8.substr(at, end - at));
        const std::string longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && textWidth(longer, face, size) > width) {
            result.push_back(line);
            line = word;
        } else {
            line = longer;
        }
        if (end < utf8.size() && utf8[end] == '\n') {
            result.push_back(line);
            line.clear();
        }
        at = end + 1;
    }
    if (!line.empty()) {
        result.push_back(line);
    }
    return result;
}

float Canvas::paragraph(float x, float y, float width, std::string_view utf8, Face face, float size, Colour colour) {
    const float step = size * 1.45F;
    float used = 0.0F;
    for (const std::string& line : lines(utf8, face, size, width)) {
        text(x, y + used + size, line, face, size, colour);
        used += step;
    }
    return used;
}

void Canvas::clip(const Rect& area) {
    impl_->clipped = true;
    const int left = static_cast<int>(impl_->snap(area.x)), top = static_cast<int>(impl_->snap(area.y));
    impl_->clipArea = {left, top, static_cast<int>(impl_->snap(area.x + area.w)) - left,
                       static_cast<int>(impl_->snap(area.y + area.h)) - top};
}

void Canvas::endClip() { impl_->clipped = false; }

}  // namespace reborn
