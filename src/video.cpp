#include "reborn/video.hpp"

#include "canvas_impl.hpp"
#include "gl.hpp"
#include "reborn/canvas.hpp"
#include "reborn/theme.hpp"
#include "web.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace reborn {
namespace {

std::runtime_error sdlError(const std::string& what) { return std::runtime_error(what + ": " + SDL_GetError()); }

std::uint32_t swapped(std::uint32_t colour) {
    return 0xFF000000U | (colour & 0x0000FF00U) | (colour >> 16 & 0xFFU) | (colour & 0xFFU) << 16;
}

struct PixelTexture {
    gl::Uint id = 0;
    int width = 0;
    int height = 0;

    void upload(const void* pixels, int w, int h, bool grey = false) {
        if (id == 0) {
            gl::GenTextures(1, &id);
        }
        gl::BindTexture(gl::kTexture2D, id);
        if (w != width || h != height) {
            width = w;
            height = h;
            const auto filter = static_cast<gl::Int>(grey ? gl::kNearest : gl::kLinear);
            gl::TexParameteri(gl::kTexture2D, gl::kMinFilter, filter);
            gl::TexParameteri(gl::kTexture2D, gl::kMagFilter, filter);
            gl::TexParameteri(gl::kTexture2D, gl::kWrapS, static_cast<gl::Int>(gl::kClampToEdge));
            gl::TexParameteri(gl::kTexture2D, gl::kWrapT, static_cast<gl::Int>(gl::kClampToEdge));
        }
        gl::PixelStorei(gl::kUnpackAlignment, 1);
        gl::TexImage2D(gl::kTexture2D, 0, static_cast<gl::Int>(grey ? gl::kR8 : gl::kRgba8), w, h, 0,
                       grey ? gl::kRed : gl::kRgba, gl::kUnsignedByte, pixels);
        gl::PixelStorei(gl::kUnpackAlignment, 4);
    }
};

// The steps of one look for one kind of lines.
struct Chain {
    std::array<std::array<gl::Surface, 4>, 2> steps;
    gl::Surface output;
};

}  // namespace

struct Video::Impl {
    SDL_Window* window = nullptr;
    SDL_GLContext context = nullptr;
    Settings settings;
    Colour ambient = 0;
    Canvas canvas;

    gl::Uint emptyArray = 0;
    gl::Program scale, smooth, retro, retroPlus, finish, light, ambientSides, dotMatrix;
    std::array<gl::Program, 4> scalefx;
    std::array<gl::Program, 3> superxbr;

    // The picture of the game shown last.
    bool present = false;
    int width = 0, height = 0, columns = 1;
    float pixelAspect = 1.0F;
    bool wide = false;
    Rect place{0.0F, 0.0F, 1.0F, 1.0F};
    Rect part;
    bool someFine = false;
    std::vector<std::uint32_t> all, coarse, doubled;  // red in the lowest byte
    std::vector<std::uint8_t> lineKinds;
    std::vector<std::uint32_t> lamps;
    PixelTexture lampTexture;
    Rect lampPlace;  // empty: no display
    PixelTexture allTexture, coarseTexture, doubledTexture, linesTexture;
    Chain coarseChain, fineChain;
    std::array<gl::Surface, 2> glowLight, sideLight;

    std::filesystem::path saveTo;
    std::uint64_t pictures = 0;

    void open(const std::string& title, bool embedded);
    void close();
    void buildPrograms(bool embedded);

    [[nodiscard]] std::array<int, 2> size() const {
        int w = 1, h = 1;
        SDL_GetWindowSizeInPixels(window, &w, &h);
        return {std::max(w, 1), std::max(h, 1)};
    }
    [[nodiscard]] Rect target() const;
    // Names what of the picture is not shown.
    void cutTo(const gl::Program& program) const {
        const auto w = static_cast<float>(width), h = static_cast<float>(height);
        program.set("cut", part.x / w, part.y / h, 1.0F - part.w / w, 1.0F - part.h / h);
    }

    void bind(int unit, gl::Uint texture) const {
        gl::ActiveTexture(gl::kTexture0 + static_cast<gl::Enum>(unit));
        gl::BindTexture(gl::kTexture2D, texture);
    }
    void drawTo(const gl::Surface& surface) const {
        gl::BindFramebuffer(gl::kFramebuffer, surface.framebuffer);
        gl::Viewport(0, 0, surface.width, surface.height);
        gl::BindVertexArray(emptyArray);
        gl::DrawArrays(gl::kTriangleStrip, 0, 4);
    }

    // A game may draw into windows of its own in between.
    void useContext() const {
        if (SDL_GL_GetCurrentContext() != context) {
            SDL_GL_MakeCurrent(window, context);
        }
    }
    void take(const Frame& frame);
    void enlarge(const gl::Program& program, gl::Uint texture, int w, int h, gl::Surface& to);
    void process(Chain& chain, gl::Uint texture, int w, int h, int targetW, int targetH);
    void makeLight(std::array<gl::Surface, 2>& surfaces, int w, int h, bool brightOnly, int rounds);
    void drawPicture();
    void drawDots();
    void swap();
};

void Video::Impl::open(const std::string& title, bool embedded) {
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, embedded ? SDL_GL_CONTEXT_PROFILE_ES : SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, embedded ? 0 : 3);
#ifdef __APPLE__
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    int w = 1280, h = 720;
    if (const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay())) {
        const float room = std::min(static_cast<float>(mode->w) * 0.8F / 1280.0F, static_cast<float>(mode->h) * 0.8F / 720.0F);
        w = static_cast<int>(1280.0F * std::max(room, 0.5F));
        h = static_cast<int>(720.0F * std::max(room, 0.5F));
    }
    if (const char* wanted = std::getenv("REBORN_SIZE")) {  // for tests, as 1600x900
        std::sscanf(wanted, "%dx%d", &w, &h);
    }
    SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
#ifdef __EMSCRIPTEN__
    flags |= SDL_WINDOW_FILL_DOCUMENT;
#endif
    window = SDL_CreateWindow(title.c_str(), w, h, flags);
    if (window == nullptr) {
        throw sdlError("Cannot open a window");
    }
    SDL_SetWindowMinimumSize(window, 800, 450);
    context = SDL_GL_CreateContext(window);
    if (context == nullptr) {
        throw sdlError("Cannot use OpenGL");
    }
    if (const char* missing = gl::load()) {
        throw std::runtime_error(std::string("The graphics driver is too old: ") + missing);
    }
    // No faster than the screen, except on very slow screens.
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    SDL_GL_SetSwapInterval(mode != nullptr && mode->refresh_rate > 1.0F && mode->refresh_rate < 49.0F ? 0 : 1);
    buildPrograms(embedded);
}

void Video::Impl::close() {
    if (context != nullptr) {
        SDL_GL_DestroyContext(context);
        context = nullptr;
    }
    if (window != nullptr) {
        SDL_DestroyWindow(window);
        window = nullptr;
    }
}

void Video::Impl::buildPrograms(bool embedded) {
    const auto textOf = [](const data::Blob& blob) { return reinterpret_cast<const char*>(blob.bytes); };
    const auto build = [&](gl::Program& program, const char* name, const data::Blob& fragment) {
        program.build(name, textOf(data::passVert), textOf(fragment), embedded);
        program.use();
        program.set("source", 0);
        program.set("original", 1);
    };
    build(scale, "scale", data::scaleFrag);
    build(smooth, "smooth", data::smoothFrag);
    build(retro, "retro", data::retroFrag);
    build(retroPlus, "retro plus", data::retroPlusFrag);
    build(light, "light", data::lightFrag);
    build(ambientSides, "ambient", data::ambientFrag);
    build(dotMatrix, "dots", data::dotsFrag);
    dotMatrix.set("flip", 1.0F);
    build(finish, "finish", data::finishFrag);
    finish.set("coarse", 0);
    finish.set("fine", 1);
    finish.set("lines", 2);
    finish.set("light", 3);
    finish.set("flip", 1.0F);
    ambientSides.use();
    ambientSides.set("flip", 1.0F);
    const data::Blob* fx[] = {&data::scalefx1Frag, &data::scalefx2Frag, &data::scalefx3Frag, &data::scalefx4Frag};
    for (std::size_t i = 0; i < scalefx.size(); ++i) {
        build(scalefx[i], "ScaleFX", *fx[i]);
    }
    const data::Blob* xbr[] = {&data::superxbr1Frag, &data::superxbr2Frag, &data::superxbr3Frag};
    for (std::size_t i = 0; i < superxbr.size(); ++i) {
        build(superxbr[i], "Super XBR", *xbr[i]);
    }
    gl::GenVertexArrays(1, &emptyArray);
    canvas.impl().setUp(embedded);
}

// The place of the picture in the window, in pixels.
Rect Video::Impl::target() const {
    const auto [windowW, windowH] = size();
    const float w = static_cast<float>(windowW) * place.w, h = static_cast<float>(windowH) * place.h;
    const float left = static_cast<float>(windowW) * place.x, top = static_cast<float>(windowH) * place.y;
    // Pictures that show more at the sides are 16:9 with square pixels.
    const float aspect = settings.format == Format::pixel || wide ? 1.0F : pixelAspect;
    const float unitW = part.w / static_cast<float>(columns) * aspect;
    const float unitH = part.h;
    float factor = std::min(w / unitW, h / unitH);
    if (settings.format == Format::pixel && factor >= 1.0F) {
        factor = std::floor(factor);
    }
    const float pictureW = std::round(unitW * factor), pictureH = std::round(unitH * factor);
    return {std::floor(left + (w - pictureW) / 2), std::floor(top + (h - pictureH) / 2), pictureW, pictureH};
}

void Video::Impl::take(const Frame& frame) {
    useContext();
    present = true;
    width = frame.width;
    height = frame.height;
    columns = frame.columnsPerPixel == 2 && frame.width % 2 == 0 ? 2 : 1;
    pixelAspect = frame.pixelAspect;
    wide = frame.wide;
    place = frame.area;
    part = frame.part.w > 0.0F && frame.part.h > 0.0F ? frame.part : Rect{0.0F, 0.0F, static_cast<float>(width), static_cast<float>(height)};
    const auto w = static_cast<std::size_t>(width), h = static_cast<std::size_t>(height);
    const std::size_t stride = frame.stride > 0 ? static_cast<std::size_t>(frame.stride) : w;
    all.resize(w * h);
    for (std::size_t y = 0; y < h; ++y) {
        std::transform(frame.pixels + y * stride, frame.pixels + y * stride + w, all.data() + y * w, swapped);
    }
    allTexture.upload(all.data(), width, height);
    someFine = false;
    if (settings.look == Look::original) {
        return;
    }
    lineKinds.assign(h, 0);
    if (columns == 2) {
        // The Amiga changes the resolution from line to line, so every line has one kind.
        coarse.resize(w / 2 * h);
        for (std::size_t y = 0; y < h; ++y) {
            const std::uint32_t* line = all.data() + y * w;
            bool fine = false;
            for (std::size_t x = 0; x < w; x += 2) {
                fine = fine || line[x] != line[x + 1];
                coarse[y * w / 2 + x / 2] = line[x];
            }
            lineKinds[y] = fine ? 255 : 0;
            someFine = someFine || fine;
        }
        coarseTexture.upload(coarse.data(), width / 2, height);
        if (someFine && settings.look >= Look::enhanced) {
            doubled.resize(w * h * 2);
            for (std::size_t y = 0; y < h; ++y) {
                std::memcpy(&doubled[2 * y * w], &all[y * w], w * 4);
                std::memcpy(&doubled[(2 * y + 1) * w], &all[y * w], w * 4);
            }
            doubledTexture.upload(doubled.data(), width, height * 2);
        }
    }
    linesTexture.upload(lineKinds.data(), 1, height, true);
}

void Video::Impl::enlarge(const gl::Program& program, gl::Uint texture, int w, int h, gl::Surface& to) {
    program.use();
    program.set("sourceSize", static_cast<float>(w), static_cast<float>(h));
    // As large as the whole picture would be.
    program.set("targetSize", static_cast<float>(to.width) * static_cast<float>(width) / part.w,
                static_cast<float>(to.height) * static_cast<float>(height) / part.h);
    cutTo(program);
    bind(0, texture);
    drawTo(to);
}

void Video::Impl::process(Chain& chain, gl::Uint texture, int w, int h, int targetW, int targetH) {
    chain.output.resize(targetW, targetH, true);
    const auto wholeH = static_cast<int>(static_cast<float>(targetH) * static_cast<float>(height) / part.h);
    switch (settings.look) {
        case Look::original: enlarge(scale, texture, w, h, chain.output); return;
        case Look::retro: enlarge(retro, texture, w, h, chain.output); return;
        case Look::retroPlus: enlarge(retroPlus, texture, w, h, chain.output); return;
        case Look::enhanced: {
            // Three times as large, or nine times on large screens, and then to the size of the window.
            const std::size_t rounds = wholeH > h * 3 ? 2 : 1;
            for (std::size_t round = 0; round < rounds; ++round) {
                auto& steps = chain.steps[round];
                gl::Uint from = texture;
                for (std::size_t i = 0; i < 4; ++i) {
                    const int factor = i == 3 ? 3 : 1;
                    steps[i].resize(w * factor, h * factor, i == 3);
                    scalefx[i].use();
                    bind(0, from);
                    bind(1, texture);
                    drawTo(steps[i]);
                    from = steps[i].texture;
                }
                texture = from;
                w *= 3;
                h *= 3;
            }
            enlarge(scale, texture, w, h, chain.output);
            return;
        }
        case Look::enhancedPlus: {
            const std::size_t rounds = wholeH > h * 2 ? 2 : 1;
            // Every round moves the picture by a part of a pixel of its source (measured).
            const float moved = rounds == 2 ? 0.585F : 0.39F;
            smooth.use();
            smooth.set("shift", moved / static_cast<float>(w), moved / static_cast<float>(h));
            for (std::size_t round = 0; round < rounds; ++round) {
                auto& steps = chain.steps[round];
                gl::Uint from = texture;
                for (std::size_t i = 0; i < 3; ++i) {
                    const int factor = i == 0 ? 1 : 2;
                    steps[i].resize(w * factor, h * factor, i == 2);
                    superxbr[i].use();
                    bind(0, from);
                    bind(1, texture);
                    drawTo(steps[i]);
                    from = steps[i].texture;
                }
                texture = from;
                w *= 2;
                h *= 2;
            }
            enlarge(smooth, texture, w, h, chain.output);
            return;
        }
    }
}

void Video::Impl::makeLight(std::array<gl::Surface, 2>& surfaces, int w, int h, bool brightOnly, int rounds) {
    surfaces[0].resize(w, h, true);
    surfaces[1].resize(w, h, true);
    light.use();
    light.set("step_", brightOnly ? 0 : 1);
    light.set("delta", 1.0F / static_cast<float>(w), 1.0F / static_cast<float>(h));
    bind(0, allTexture.id);
    drawTo(surfaces[0]);
    light.set("step_", 2);
    for (int i = 0; i < rounds; ++i) {
        const float reach = 1.0F + static_cast<float>(i) * 0.8F;
        light.set("delta", reach / static_cast<float>(w), 0.0F);
        bind(0, surfaces[0].texture);
        drawTo(surfaces[1]);
        light.set("delta", 0.0F, reach / static_cast<float>(h));
        bind(0, surfaces[1].texture);
        drawTo(surfaces[0]);
    }
}

void Video::Impl::drawPicture() {
    const auto [windowW, windowH] = size();
    const Rect area = target();
    const int w = std::max(1, static_cast<int>(area.w)), h = std::max(1, static_cast<int>(area.h));
    if (settings.look == Look::original || columns == 1) {
        process(coarseChain, allTexture.id, width, height, w, h);
    } else {
        process(coarseChain, coarseTexture.id, width / 2, height, w, h);
        if (someFine) {
            if (settings.look >= Look::enhanced) {
                process(fineChain, doubledTexture.id, width, height * 2, w, h);
            } else {
                process(fineChain, allTexture.id, width, height, w, h);
            }
        }
    }
    const float glow = static_cast<float>(settings.glow) / 100.0F;
    if (glow > 0.0F) {
        makeLight(glowLight, std::max(16, width / columns / 2), std::max(16, height / 2), true, 2);
    }
    const bool sides = settings.format == Format::wide && area.w < static_cast<float>(windowW) * 0.985F;
    if (sides) {
        makeLight(sideLight, 64, 36, false, 3);
    }

    gl::BindFramebuffer(gl::kFramebuffer, 0);
    gl::BindVertexArray(emptyArray);
    gl::Viewport(0, 0, windowW, windowH);
    gl::ClearColor(0, 0, 0, 1);
    gl::Clear(gl::kColorBufferBit);
    if (sides) {
        ambientSides.use();
        ambientSides.set("tint", static_cast<float>(ambient >> 16 & 255U) / 255.0F, static_cast<float>(ambient >> 8 & 255U) / 255.0F,
                         static_cast<float>(ambient & 255U) / 255.0F, 1.0F);
        ambientSides.set("amount", 0.55F);
        bind(0, sideLight[0].texture);
        gl::DrawArrays(gl::kTriangleStrip, 0, 4);
    }
    gl::Viewport(static_cast<int>(area.x), windowH - static_cast<int>(area.y) - h, w, h);
    finish.use();
    finish.set("glow", glow);
    cutTo(finish);
    bind(0, coarseChain.output.texture);
    bind(1, someFine ? fineChain.output.texture : coarseChain.output.texture);
    bind(2, linesTexture.id);
    bind(3, glow > 0.0F ? glowLight[0].texture : coarseChain.output.texture);
    if (linesTexture.id == 0) {
        const std::uint8_t none = 0;
        linesTexture.upload(&none, 1, 1, true);
    }
    gl::DrawArrays(gl::kTriangleStrip, 0, 4);
    gl::ActiveTexture(gl::kTexture0);
    drawDots();
}

void Video::Impl::drawDots() {
    const auto [windowW, windowH] = size();
    const float w = static_cast<float>(windowW) * lampPlace.w, h = static_cast<float>(windowH) * lampPlace.h;
    if (w < 1.0F || h < 1.0F) {
        return;
    }
    // Whole pixels for every dot, or there would be a pattern.
    const float factor = std::min(w / static_cast<float>(lampTexture.width), h / static_cast<float>(lampTexture.height));
    const float dot = factor >= 1.0F ? std::floor(factor) : factor;
    const int dotsW = static_cast<int>(dot * static_cast<float>(lampTexture.width)), dotsH = static_cast<int>(dot * static_cast<float>(lampTexture.height));
    const float x = static_cast<float>(windowW) * lampPlace.x + (w - static_cast<float>(dotsW)) / 2;
    const float y = static_cast<float>(windowH) * lampPlace.y + (h - static_cast<float>(dotsH)) / 2;
    gl::Viewport(static_cast<int>(x), windowH - static_cast<int>(y) - dotsH, dotsW, dotsH);
    dotMatrix.use();
    dotMatrix.set("sourceSize", static_cast<float>(lampTexture.width), static_cast<float>(lampTexture.height));
    dotMatrix.set("targetSize", static_cast<float>(dotsW), static_cast<float>(dotsH));
    bind(0, lampTexture.id);
    gl::DrawArrays(gl::kTriangleStrip, 0, 4);
}

void Video::Impl::swap() {
    ++pictures;
    if (!saveTo.empty()) {
        const auto [w, h] = size();
        std::vector<std::uint32_t> pixels(static_cast<std::size_t>(w) * static_cast<std::size_t>(h));
        gl::BindFramebuffer(gl::kFramebuffer, 0);
        gl::PixelStorei(gl::kPackAlignment, 4);
        gl::ReadPixels(0, 0, w, h, gl::kRgba, gl::kUnsignedByte, pixels.data());
        Image image(w, h);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                image.at(x, y) = swapped(pixels[static_cast<std::size_t>((h - 1 - y) * w + x)]);
            }
        }
        if (!writePng(image, saveTo)) {
            SDL_Log("The picture could not be saved.");
        }
        saveTo.clear();
    }
#ifdef __EMSCRIPTEN__
    web::nextPicture();
#else
    SDL_GL_SwapWindow(window);
#endif
}

Video::Video(const std::string& title, const Settings& settings, const Theme& theme) : impl_(std::make_unique<Impl>()) {
    impl_->ambient = theme.skyBottom;
#ifdef __EMSCRIPTEN__
    impl_->open(title, true);
#else
    try {
        impl_->open(title, false);
    } catch (const std::exception& problem) {
        SDL_Log("OpenGL 3.3: %s", problem.what());
        impl_->close();
        impl_->open(title, true);
    }
#endif
    apply(settings);
}

Video::~Video() { impl_->close(); }

void Video::apply(const Settings& settings) {
    impl_->settings = settings;
    const bool fullscreen = (SDL_GetWindowFlags(impl_->window) & SDL_WINDOW_FULLSCREEN) != 0;
    if (fullscreen != settings.fullscreen) {
        SDL_SetWindowFullscreen(impl_->window, settings.fullscreen);
    }
    if (impl_->present) {
        // The look may need the picture in another form.
        std::vector<std::uint32_t> pixels(impl_->all.size());
        std::transform(impl_->all.begin(), impl_->all.end(), pixels.begin(), swapped);
        Frame frame{pixels.data(), impl_->width, impl_->height, 0, impl_->columns, impl_->pixelAspect, impl_->wide, impl_->place, impl_->part};
        impl_->take(frame);
    }
}

void Video::put(const Frame& frame) { impl_->take(frame); }

void Video::put(const Dots& dots) {
    impl_->useContext();
    const auto count = static_cast<std::size_t>(dots.width) * static_cast<std::size_t>(dots.height);
    impl_->lamps.resize(count);
    std::transform(dots.pixels, dots.pixels + count, impl_->lamps.begin(), swapped);
    impl_->lampTexture.upload(impl_->lamps.data(), dots.width, dots.height);
    impl_->lampPlace = dots.area;
}

void Video::show(const Frame& frame) {
    impl_->take(frame);
    impl_->drawPicture();
    impl_->swap();
}

Canvas& Video::begin(bool overGame) {
    impl_->useContext();
    const auto [w, h] = impl_->size();
    if (overGame && impl_->present) {
        impl_->drawPicture();
    } else {
        gl::BindFramebuffer(gl::kFramebuffer, 0);
        gl::Viewport(0, 0, w, h);
        gl::ClearColor(0, 0, 0, 1);
        gl::Clear(gl::kColorBufferBit);
    }
    gl::Viewport(0, 0, w, h);
    impl_->canvas.impl().begin(w, h);
    return impl_->canvas;
}

void Video::finish() {
    gl::BindFramebuffer(gl::kFramebuffer, 0);
    impl_->canvas.impl().end();
    impl_->swap();
}

float Video::density() const { return SDL_GetWindowPixelDensity(impl_->window); }

SDL_FPoint Video::toPicture(float x, float y) const {
    if (!impl_->present) {
        return {};
    }
    const Rect area = impl_->target();
    const Rect& part = impl_->part;
    return {part.x + (x * density() - area.x) * part.w / area.w, part.y + (y * density() - area.y) * part.h / area.h};
}

SDL_FPoint Video::toWindow(float x, float y) const {
    if (!impl_->present) {
        return {};
    }
    const Rect area = impl_->target();
    const Rect& part = impl_->part;
    return {(area.x + (x - part.x) * area.w / part.w) / density(), (area.y + (y - part.y) * area.h / part.h) / density()};
}

SDL_Window* Video::window() const { return impl_->window; }
int Video::width() const { return impl_->size()[0]; }
int Video::height() const { return impl_->size()[1]; }
bool Video::hasPicture() const { return impl_->present; }
void Video::forgetPicture() {
    impl_->present = false;
    impl_->lampPlace = {};
}

Image Video::lastPicture() const {
    Image image;
    if (impl_->present) {
        image = Image(impl_->width, impl_->height);
        std::transform(impl_->all.begin(), impl_->all.end(), image.pixels.begin(), swapped);
    }
    return image;
}

void Video::saveNext(std::filesystem::path file) { impl_->saveTo = std::move(file); }
std::uint64_t Video::shown() const { return impl_->pictures; }

}  // namespace reborn
