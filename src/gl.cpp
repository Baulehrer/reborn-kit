#include "gl.hpp"

#include <array>
#include <stdexcept>
#include <string>

namespace reborn::gl {

#define REBORN_GL_DEFINE(result, name, parameters) result(REBORN_GLAPI* name) parameters = nullptr;
REBORN_GL_FUNCTIONS(REBORN_GL_DEFINE)
#undef REBORN_GL_DEFINE

const char* load() {
#define REBORN_GL_LOAD(result, name, parameters)                                                 \
    name = reinterpret_cast<result(REBORN_GLAPI*) parameters>(SDL_GL_GetProcAddress("gl" #name)); \
    if (name == nullptr) {                                                                       \
        return "gl" #name;                                                                       \
    }
    REBORN_GL_FUNCTIONS(REBORN_GL_LOAD)
#undef REBORN_GL_LOAD
    return nullptr;
}

void Surface::resize(int w, int h, bool linear, bool precise) {
    if (texture != 0 && width == w && height == h) {
        return;
    }
    release();
    width = w;
    height = h;
    GenTextures(1, &texture);
    BindTexture(kTexture2D, texture);
    const Int filter = static_cast<Int>(linear ? kLinear : kNearest);
    TexParameteri(kTexture2D, kMinFilter, filter);
    TexParameteri(kTexture2D, kMagFilter, filter);
    TexParameteri(kTexture2D, kWrapS, static_cast<Int>(kClampToEdge));
    TexParameteri(kTexture2D, kWrapT, static_cast<Int>(kClampToEdge));
    TexImage2D(kTexture2D, 0, static_cast<Int>(precise ? kRgba16F : kRgba8), w, h, 0, kRgba,
               precise ? kHalfFloat : kUnsignedByte, nullptr);
    GenFramebuffers(1, &framebuffer);
    BindFramebuffer(kFramebuffer, framebuffer);
    FramebufferTexture2D(kFramebuffer, kColorAttachment0, kTexture2D, texture, 0);
    if (CheckFramebufferStatus(kFramebuffer) != kFramebufferComplete) {
        throw std::runtime_error("The graphics driver cannot draw into a texture.");
    }
}

void Surface::release() {
    if (framebuffer != 0) {
        DeleteFramebuffers(1, &framebuffer);
    }
    if (texture != 0) {
        DeleteTextures(1, &texture);
    }
    *this = {};
}

void Program::build(const char* name, const char* vertex, const char* fragment, bool embedded) {
    const char* header = embedded ? "#version 300 es\nprecision highp float;\nprecision highp int;\n"
                                  : "#version 330 core\n";
    std::array<char, 2048> log{};
    const auto compile = [&](Enum kind, const char* source) {
        const Uint shader = CreateShader(kind);
        const char* const parts[] = {header, source};
        ShaderSource(shader, 2, parts, nullptr);
        CompileShader(shader);
        Int ok = 0;
        GetShaderiv(shader, kCompileStatus, &ok);
        if (ok == 0) {
            GetShaderInfoLog(shader, static_cast<Size>(log.size()), nullptr, log.data());
            throw std::runtime_error(std::string("Shader ") + name + ": " + log.data());
        }
        return shader;
    };
    const Uint first = compile(kVertexShader, vertex);
    const Uint second = compile(kFragmentShader, fragment);
    id_ = CreateProgram();
    AttachShader(id_, first);
    AttachShader(id_, second);
    LinkProgram(id_);
    DeleteShader(first);
    DeleteShader(second);
    Int ok = 0;
    GetProgramiv(id_, kLinkStatus, &ok);
    if (ok == 0) {
        GetProgramInfoLog(id_, static_cast<Size>(log.size()), nullptr, log.data());
        throw std::runtime_error(std::string("Shader ") + name + ": " + log.data());
    }
}

}  // namespace reborn::gl
