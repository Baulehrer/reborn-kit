// The part of OpenGL 3.3 / OpenGL ES 3.0 the kit uses, loaded at run time.
#pragma once

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>

#if defined(_WIN32) && !defined(_WIN64)
#define REBORN_GLAPI __stdcall
#else
#define REBORN_GLAPI
#endif

namespace reborn::gl {

using Enum = unsigned int;
using Uint = unsigned int;
using Int = int;
using Size = int;
using Bool = unsigned char;

inline constexpr Enum kTriangles = 0x0004, kTriangleStrip = 0x0005, kSrcAlpha = 0x0302, kOneMinusSrcAlpha = 0x0303,
                      kOne = 1, kBlend = 0x0BE2, kScissorTest = 0x0C11, kUnpackAlignment = 0x0CF5,
                      kUnpackRowLength = 0x0CF2, kPackAlignment = 0x0D05, kTexture2D = 0x0DE1, kUnsignedByte = 0x1401,
                      kFloat = 0x1406, kRed = 0x1903, kRgba = 0x1908, kNearest = 0x2600, kLinear = 0x2601,
                      kMagFilter = 0x2800, kMinFilter = 0x2801, kWrapS = 0x2802, kWrapT = 0x2803, kRgba8 = 0x8058,
                      kRgba16F = 0x881A, kHalfFloat = 0x140B, kClampToEdge = 0x812F, kR8 = 0x8229, kTexture0 = 0x84C0,
                      kArrayBuffer = 0x8892, kStreamDraw = 0x88E0, kFragmentShader = 0x8B30, kVertexShader = 0x8B31,
                      kCompileStatus = 0x8B81, kLinkStatus = 0x8B82, kFramebuffer = 0x8D40, kColorAttachment0 = 0x8CE0,
                      kFramebufferComplete = 0x8CD5, kColorBufferBit = 0x4000, kVersion = 0x1F02, kRenderer = 0x1F01;

#define REBORN_GL_FUNCTIONS(F)                                                                                        \
    F(void, ActiveTexture, (Enum))                                                                                    \
    F(void, AttachShader, (Uint, Uint))                                                                               \
    F(void, BindBuffer, (Enum, Uint))                                                                                 \
    F(void, BindFramebuffer, (Enum, Uint))                                                                            \
    F(void, BindTexture, (Enum, Uint))                                                                                \
    F(void, BindVertexArray, (Uint))                                                                                  \
    F(void, BlendFuncSeparate, (Enum, Enum, Enum, Enum))                                                              \
    F(void, BufferData, (Enum, std::ptrdiff_t, const void*, Enum))                                                    \
    F(Enum, CheckFramebufferStatus, (Enum))                                                                           \
    F(void, Clear, (Uint))                                                                                            \
    F(void, ClearColor, (float, float, float, float))                                                                 \
    F(void, CompileShader, (Uint))                                                                                    \
    F(Uint, CreateProgram, ())                                                                                        \
    F(Uint, CreateShader, (Enum))                                                                                     \
    F(void, DeleteFramebuffers, (Size, const Uint*))                                                                  \
    F(void, DeleteProgram, (Uint))                                                                                    \
    F(void, DeleteShader, (Uint))                                                                                     \
    F(void, DeleteTextures, (Size, const Uint*))                                                                      \
    F(void, Disable, (Enum))                                                                                          \
    F(void, DrawArrays, (Enum, Int, Size))                                                                            \
    F(void, Enable, (Enum))                                                                                           \
    F(void, EnableVertexAttribArray, (Uint))                                                                          \
    F(void, FramebufferTexture2D, (Enum, Enum, Enum, Uint, Int))                                                      \
    F(void, GenBuffers, (Size, Uint*))                                                                                \
    F(void, GenFramebuffers, (Size, Uint*))                                                                           \
    F(void, GenTextures, (Size, Uint*))                                                                               \
    F(void, GenVertexArrays, (Size, Uint*))                                                                           \
    F(Enum, GetError, ())                                                                                             \
    F(void, GetProgramInfoLog, (Uint, Size, Size*, char*))                                                            \
    F(void, GetProgramiv, (Uint, Enum, Int*))                                                                         \
    F(void, GetShaderInfoLog, (Uint, Size, Size*, char*))                                                             \
    F(void, GetShaderiv, (Uint, Enum, Int*))                                                                          \
    F(const unsigned char*, GetString, (Enum))                                                                        \
    F(Int, GetUniformLocation, (Uint, const char*))                                                                   \
    F(void, LinkProgram, (Uint))                                                                                      \
    F(void, PixelStorei, (Enum, Int))                                                                                 \
    F(void, ReadPixels, (Int, Int, Size, Size, Enum, Enum, void*))                                                    \
    F(void, Scissor, (Int, Int, Size, Size))                                                                          \
    F(void, ShaderSource, (Uint, Size, const char* const*, const Int*))                                               \
    F(void, TexImage2D, (Enum, Int, Int, Size, Size, Int, Enum, Enum, const void*))                                   \
    F(void, TexParameteri, (Enum, Enum, Int))                                                                         \
    F(void, TexSubImage2D, (Enum, Int, Int, Int, Size, Size, Enum, Enum, const void*))                                \
    F(void, Uniform1f, (Int, float))                                                                                  \
    F(void, Uniform1i, (Int, Int))                                                                                    \
    F(void, Uniform2f, (Int, float, float))                                                                           \
    F(void, Uniform4f, (Int, float, float, float, float))                                                             \
    F(void, UseProgram, (Uint))                                                                                       \
    F(void, VertexAttribPointer, (Uint, Int, Enum, Bool, Size, const void*))                                          \
    F(void, Viewport, (Int, Int, Size, Size))

#define REBORN_GL_DECLARE(result, name, parameters) extern result(REBORN_GLAPI* name) parameters;
REBORN_GL_FUNCTIONS(REBORN_GL_DECLARE)
#undef REBORN_GL_DECLARE

// Needs a current context. Returns the name of the first missing function or nullptr.
const char* load();

// A texture that is also a target to draw into.
struct Surface {
    Uint texture = 0;
    Uint framebuffer = 0;
    int width = 0;
    int height = 0;

    void resize(int w, int h, bool linear, bool precise = false);
    void release();
};

class Program {
public:
    // The sources without their first line, which depends on the kind of OpenGL.
    void build(const char* name, const char* vertex, const char* fragment, bool embedded);
    void use() const { UseProgram(id_); }
    void set(const char* name, int value) const { Uniform1i(GetUniformLocation(id_, name), value); }
    void set(const char* name, float value) const { Uniform1f(GetUniformLocation(id_, name), value); }
    void set(const char* name, float x, float y) const { Uniform2f(GetUniformLocation(id_, name), x, y); }
    void set(const char* name, float x, float y, float z, float w) const {
        Uniform4f(GetUniformLocation(id_, name), x, y, z, w);
    }
    [[nodiscard]] explicit operator bool() const { return id_ != 0; }

private:
    Uint id_ = 0;
};

}  // namespace reborn::gl
