// hyprcube3d — Universal Linux 3D Desktop Cube (Standalone OpenGL / SDL2)
// Compiles with zero -dev headers: g++ -O2 -std=c++17 standalone/hyprcube3d_standalone.cpp -ldl -lm -o hyprcube3d
// Works on Hyprland, Sway, i3, Niri, GNOME, KDE Plasma, XFCE, Cinnamon, MATE, and any X11/Wayland desktop.

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;

static volatile sig_atomic_t g_toggleCloseRequested = 0;
static void onSignalToggle(int) { g_toggleCloseRequested = 1; }

// ============================================================================
// Minimal SDL2 dynamic ABI (frozen since SDL 2.0.0 — zero libsdl2-dev needed)
// ============================================================================
namespace sdl {
constexpr uint32_t INIT_VIDEO                = 0x00000020u;
constexpr uint32_t WINDOW_OPENGL             = 0x00000002u;
constexpr uint32_t WINDOW_BORDERLESS         = 0x00000010u;
constexpr uint32_t WINDOW_FULLSCREEN_DESKTOP = 0x00001001u;
constexpr uint32_t WINDOW_ALLOW_HIGHDPI      = 0x00002000u;
constexpr uint32_t WINDOW_ALWAYS_ON_TOP      = 0x00008000u;
constexpr int      WINDOWPOS_UNDEFINED       = 0x1fff0000;

constexpr int GL_DOUBLEBUFFER        = 5;
constexpr int GL_DEPTH_SIZE          = 6;
constexpr int GL_CONTEXT_MAJOR       = 17;
constexpr int GL_CONTEXT_MINOR       = 18;
constexpr int GL_CONTEXT_PROFILE     = 21;
constexpr int GL_PROFILE_CORE        = 1;
constexpr int GL_PROFILE_ES          = 4;

constexpr uint32_t EV_QUIT            = 0x100u;
constexpr uint32_t EV_KEYDOWN         = 0x300u;
constexpr uint32_t EV_MOUSEMOTION     = 0x400u;
constexpr uint32_t EV_MOUSEBUTTONDOWN = 0x401u;
constexpr uint32_t EV_MOUSEBUTTONUP   = 0x402u;
constexpr uint32_t EV_MOUSEWHEEL      = 0x403u;

constexpr int32_t KEY_ESCAPE = 27;
constexpr int32_t KEY_RETURN = 13;
constexpr int32_t KEY_SPACE  = 32;
constexpr int32_t KEY_RIGHT  = 1073741903;
constexpr int32_t KEY_LEFT   = 1073741904;

constexpr int CURSOR_ARROW   = 0;
constexpr int CURSOR_SIZEALL = 9;
constexpr int CURSOR_HAND    = 11;

struct Event {
    uint8_t raw[64];
    uint32_t type() const { uint32_t v; std::memcpy(&v, raw, 4); return v; }
    int32_t  keySym() const { int32_t v; std::memcpy(&v, raw + 20, 4); return v; }
    int32_t  motionX() const { int32_t v; std::memcpy(&v, raw + 20, 4); return v; }
    int32_t  motionY() const { int32_t v; std::memcpy(&v, raw + 24, 4); return v; }
    int32_t  motionXRel() const { int32_t v; std::memcpy(&v, raw + 28, 4); return v; }
    int32_t  motionYRel() const { int32_t v; std::memcpy(&v, raw + 32, 4); return v; }
    uint8_t  button() const { return raw[16]; }
    int32_t  buttonX() const { int32_t v; std::memcpy(&v, raw + 20, 4); return v; }
    int32_t  buttonY() const { int32_t v; std::memcpy(&v, raw + 24, 4); return v; }
    int32_t  wheelX() const { int32_t v; std::memcpy(&v, raw + 16, 4); return v; }
    int32_t  wheelY() const { int32_t v; std::memcpy(&v, raw + 20, 4); return v; }
};

struct API {
    void* lib = nullptr;
    int         (*Init)(uint32_t) = nullptr;
    void        (*Quit)() = nullptr;
    const char* (*GetError)() = nullptr;
    int         (*SetHint)(const char*, const char*) = nullptr;
    int         (*GL_SetAttribute)(int, int) = nullptr;
    void*       (*CreateWindow)(const char*, int, int, int, int, uint32_t) = nullptr;
    void        (*DestroyWindow)(void*) = nullptr;
    void        (*RaiseWindow)(void*) = nullptr;
    void*       (*GL_CreateContext)(void*) = nullptr;
    void        (*GL_DeleteContext)(void*) = nullptr;
    void        (*GL_SwapWindow)(void*) = nullptr;
    int         (*GL_SetSwapInterval)(int) = nullptr;
    void*       (*GL_GetProcAddress)(const char*) = nullptr;
    void        (*GL_GetDrawableSize)(void*, int*, int*) = nullptr;
    int         (*PollEvent)(Event*) = nullptr;
    uint32_t    (*GetTicks)() = nullptr;
    void        (*Delay)(uint32_t) = nullptr;
    void*       (*CreateSystemCursor)(int) = nullptr;
    void        (*SetCursor)(void*) = nullptr;
    void        (*FreeCursor)(void*) = nullptr;

    bool load() {
        const char* names[] = {"libSDL2-2.0.so.0", "libSDL2.so", "libSDL2-2.0.so"};
        for (const char* n : names) {
            lib = dlopen(n, RTLD_LAZY | RTLD_LOCAL);
            if (lib) break;
        }
        if (!lib) return false;
#define LOAD_SYM(field, sym) field = reinterpret_cast<decltype(field)>(dlsym(lib, sym)); if (!field) return false;
        LOAD_SYM(Init, "SDL_Init");
        LOAD_SYM(Quit, "SDL_Quit");
        LOAD_SYM(GetError, "SDL_GetError");
        LOAD_SYM(SetHint, "SDL_SetHint");
        LOAD_SYM(GL_SetAttribute, "SDL_GL_SetAttribute");
        LOAD_SYM(CreateWindow, "SDL_CreateWindow");
        LOAD_SYM(DestroyWindow, "SDL_DestroyWindow");
        LOAD_SYM(RaiseWindow, "SDL_RaiseWindow");
        LOAD_SYM(GL_CreateContext, "SDL_GL_CreateContext");
        LOAD_SYM(GL_DeleteContext, "SDL_GL_DeleteContext");
        LOAD_SYM(GL_SwapWindow, "SDL_GL_SwapWindow");
        LOAD_SYM(GL_SetSwapInterval, "SDL_GL_SetSwapInterval");
        LOAD_SYM(GL_GetProcAddress, "SDL_GL_GetProcAddress");
        LOAD_SYM(GL_GetDrawableSize, "SDL_GL_GetDrawableSize");
        LOAD_SYM(PollEvent, "SDL_PollEvent");
        LOAD_SYM(GetTicks, "SDL_GetTicks");
        LOAD_SYM(Delay, "SDL_Delay");
        LOAD_SYM(CreateSystemCursor, "SDL_CreateSystemCursor");
        LOAD_SYM(SetCursor, "SDL_SetCursor");
        LOAD_SYM(FreeCursor, "SDL_FreeCursor");
#undef LOAD_SYM
        return true;
    }
};
} // namespace sdl

// ============================================================================
// Minimal OpenGL / GLES3 dynamic loader (via SDL_GL_GetProcAddress)
// ============================================================================
namespace gl {
using GLenum    = uint32_t;
using GLuint    = uint32_t;
using GLint     = int32_t;
using GLsizei   = int32_t;
using GLboolean = uint8_t;
using GLfloat   = float;
using GLbitfield = uint32_t;
using GLsizeiptr = ptrdiff_t;

constexpr GLenum COLOR_BUFFER_BIT    = 0x00004000u;
constexpr GLenum TRIANGLES           = 0x0004u;
constexpr GLenum FLOAT               = 0x1406u;
constexpr GLenum UNSIGNED_BYTE       = 0x1401u;
constexpr GLenum BLEND               = 0x0BE2u;
constexpr GLenum SRC_ALPHA           = 0x0302u;
constexpr GLenum ONE_MINUS_SRC_ALPHA = 0x0303u;
constexpr GLenum DEPTH_TEST          = 0x0B71u;
constexpr GLenum CULL_FACE           = 0x0B44u;
constexpr GLenum ARRAY_BUFFER        = 0x8892u;
constexpr GLenum STATIC_DRAW         = 0x88E4u;
constexpr GLenum FRAGMENT_SHADER     = 0x8B30u;
constexpr GLenum VERTEX_SHADER       = 0x8B31u;
constexpr GLenum COMPILE_STATUS      = 0x8B81u;
constexpr GLenum LINK_STATUS         = 0x8B82u;
constexpr GLenum TEXTURE_2D          = 0x0DE1u;
constexpr GLenum TEXTURE0            = 0x84C0u;
constexpr GLenum TEXTURE_MIN_FILTER  = 0x2801u;
constexpr GLenum TEXTURE_MAG_FILTER  = 0x2800u;
constexpr GLenum TEXTURE_WRAP_S      = 0x2802u;
constexpr GLenum TEXTURE_WRAP_T      = 0x2803u;
constexpr GLenum LINEAR              = 0x2601u;
constexpr GLenum CLAMP_TO_EDGE       = 0x812Fu;
constexpr GLenum RGBA                = 0x1908u;
constexpr GLenum UNPACK_ALIGNMENT    = 0x0CF5u;

struct API {
    void   (*Viewport)(GLint, GLint, GLsizei, GLsizei) = nullptr;
    void   (*ClearColor)(GLfloat, GLfloat, GLfloat, GLfloat) = nullptr;
    void   (*Clear)(GLbitfield) = nullptr;
    void   (*Enable)(GLenum) = nullptr;
    void   (*Disable)(GLenum) = nullptr;
    void   (*BlendFunc)(GLenum, GLenum) = nullptr;
    void   (*PixelStorei)(GLenum, GLint) = nullptr;
    GLuint (*CreateShader)(GLenum) = nullptr;
    void   (*ShaderSource)(GLuint, GLsizei, const char* const*, const GLint*) = nullptr;
    void   (*CompileShader)(GLuint) = nullptr;
    void   (*GetShaderiv)(GLuint, GLenum, GLint*) = nullptr;
    void   (*DeleteShader)(GLuint) = nullptr;
    GLuint (*CreateProgram)() = nullptr;
    void   (*AttachShader)(GLuint, GLuint) = nullptr;
    void   (*LinkProgram)(GLuint) = nullptr;
    void   (*GetProgramiv)(GLuint, GLenum, GLint*) = nullptr;
    void   (*UseProgram)(GLuint) = nullptr;
    void   (*DeleteProgram)(GLuint) = nullptr;
    GLint  (*GetUniformLocation)(GLuint, const char*) = nullptr;
    void   (*Uniform1i)(GLint, GLint) = nullptr;
    void   (*Uniform1f)(GLint, GLfloat) = nullptr;
    void   (*UniformMatrix4fv)(GLint, GLsizei, GLboolean, const GLfloat*) = nullptr;
    void   (*GenVertexArrays)(GLsizei, GLuint*) = nullptr;
    void   (*BindVertexArray)(GLuint) = nullptr;
    void   (*DeleteVertexArrays)(GLsizei, const GLuint*) = nullptr;
    void   (*GenBuffers)(GLsizei, GLuint*) = nullptr;
    void   (*BindBuffer)(GLenum, GLuint) = nullptr;
    void   (*BufferData)(GLenum, GLsizeiptr, const void*, GLenum) = nullptr;
    void   (*DeleteBuffers)(GLsizei, const GLuint*) = nullptr;
    void   (*EnableVertexAttribArray)(GLuint) = nullptr;
    void   (*VertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) = nullptr;
    void   (*DrawArrays)(GLenum, GLint, GLsizei) = nullptr;
    void   (*GenTextures)(GLsizei, GLuint*) = nullptr;
    void   (*BindTexture)(GLenum, GLuint) = nullptr;
    void   (*DeleteTextures)(GLsizei, const GLuint*) = nullptr;
    void   (*ActiveTexture)(GLenum) = nullptr;
    void   (*TexParameteri)(GLenum, GLenum, GLint) = nullptr;
    void   (*TexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) = nullptr;

    bool load(sdl::API& s) {
#define LOAD_GL(field, sym) field = reinterpret_cast<decltype(field)>(s.GL_GetProcAddress(sym)); if (!field) return false;
        LOAD_GL(Viewport, "glViewport");
        LOAD_GL(ClearColor, "glClearColor");
        LOAD_GL(Clear, "glClear");
        LOAD_GL(Enable, "glEnable");
        LOAD_GL(Disable, "glDisable");
        LOAD_GL(BlendFunc, "glBlendFunc");
        LOAD_GL(PixelStorei, "glPixelStorei");
        LOAD_GL(CreateShader, "glCreateShader");
        LOAD_GL(ShaderSource, "glShaderSource");
        LOAD_GL(CompileShader, "glCompileShader");
        LOAD_GL(GetShaderiv, "glGetShaderiv");
        LOAD_GL(DeleteShader, "glDeleteShader");
        LOAD_GL(CreateProgram, "glCreateProgram");
        LOAD_GL(AttachShader, "glAttachShader");
        LOAD_GL(LinkProgram, "glLinkProgram");
        LOAD_GL(GetProgramiv, "glGetProgramiv");
        LOAD_GL(UseProgram, "glUseProgram");
        LOAD_GL(DeleteProgram, "glDeleteProgram");
        LOAD_GL(GetUniformLocation, "glGetUniformLocation");
        LOAD_GL(Uniform1i, "glUniform1i");
        LOAD_GL(Uniform1f, "glUniform1f");
        LOAD_GL(UniformMatrix4fv, "glUniformMatrix4fv");
        LOAD_GL(GenVertexArrays, "glGenVertexArrays");
        LOAD_GL(BindVertexArray, "glBindVertexArray");
        LOAD_GL(DeleteVertexArrays, "glDeleteVertexArrays");
        LOAD_GL(GenBuffers, "glGenBuffers");
        LOAD_GL(BindBuffer, "glBindBuffer");
        LOAD_GL(BufferData, "glBufferData");
        LOAD_GL(DeleteBuffers, "glDeleteBuffers");
        LOAD_GL(EnableVertexAttribArray, "glEnableVertexAttribArray");
        LOAD_GL(VertexAttribPointer, "glVertexAttribPointer");
        LOAD_GL(DrawArrays, "glDrawArrays");
        LOAD_GL(GenTextures, "glGenTextures");
        LOAD_GL(BindTexture, "glBindTexture");
        LOAD_GL(DeleteTextures, "glDeleteTextures");
        LOAD_GL(ActiveTexture, "glActiveTexture");
        LOAD_GL(TexParameteri, "glTexParameteri");
        LOAD_GL(TexImage2D, "glTexImage2D");
#undef LOAD_GL
        return true;
    }
};
} // namespace gl

// ============================================================================
// 3D Math (same perspective & transforms as native Hyprland plugin)
// ============================================================================
namespace math3d {
constexpr float PI = 3.14159265358979323846f;
inline float deg2rad(float d) { return d * PI / 180.0f; }

struct Mat4 {
    float m[16] = {};
    static Mat4 identity() {
        Mat4 r;
        r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
        return r;
    }
    static Mat4 perspective(float fovYRad, float aspect, float zn, float zf) {
        Mat4 r;
        float f = 1.0f / std::tan(fovYRad * 0.5f);
        r.m[0]  = f / aspect;
        r.m[5]  = f;
        r.m[10] = (zf + zn) / (zn - zf);
        r.m[11] = -1.0f;
        r.m[14] = (2.0f * zf * zn) / (zn - zf);
        return r;
    }
    static Mat4 translate(float x, float y, float z) {
        Mat4 r = identity();
        r.m[12] = x; r.m[13] = y; r.m[14] = z;
        return r;
    }
    static Mat4 rotateX(float rad) {
        Mat4 r = identity();
        float c = std::cos(rad), s = std::sin(rad);
        r.m[5] = c; r.m[6] = s; r.m[9] = -s; r.m[10] = c;
        return r;
    }
    static Mat4 rotateY(float rad) {
        Mat4 r = identity();
        float c = std::cos(rad), s = std::sin(rad);
        r.m[0] = c; r.m[2] = -s; r.m[8] = s; r.m[10] = c;
        return r;
    }
    static Mat4 scale(float x, float y, float z) {
        Mat4 r = identity();
        r.m[0] = x; r.m[5] = y; r.m[10] = z;
        return r;
    }
};

inline Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 r;
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k)
                sum += a.m[k * 4 + row] * b.m[col * 4 + k];
            r.m[col * 4 + row] = sum;
        }
    }
    return r;
}

struct Vec3 { float x, y, z; };

inline Vec3 transformPoint(const Mat4& mat, Vec3 p) {
    return {
        mat.m[0] * p.x + mat.m[4] * p.y + mat.m[8] * p.z + mat.m[12],
        mat.m[1] * p.x + mat.m[5] * p.y + mat.m[9] * p.z + mat.m[13],
        mat.m[2] * p.x + mat.m[6] * p.y + mat.m[10] * p.z + mat.m[14],
    };
}

inline Vec3 transformDir(const Mat4& mat, Vec3 v) {
    return {
        mat.m[0] * v.x + mat.m[4] * v.y + mat.m[8] * v.z,
        mat.m[1] * v.x + mat.m[5] * v.y + mat.m[9] * v.z,
        mat.m[2] * v.x + mat.m[6] * v.y + mat.m[10] * v.z,
    };
}
} // namespace math3d

// ============================================================================
// Image Buffer + PPM / PNG (via libz.so.1) + Procedural Workspace Card Renderer
// ============================================================================
struct ImageRGBA {
    int width  = 0;
    int height = 0;
    std::vector<uint8_t> pixels; // RGBA, top-to-bottom
    bool valid() const { return width > 0 && height > 0 && (int)pixels.size() == width * height * 4; }
};

static bool loadPPM(const std::vector<uint8_t>& buf, ImageRGBA& out) {
    if (buf.size() < 12 || buf[0] != 'P' || buf[1] != '6') return false;
    size_t i = 2;
    auto skipWS = [&]() {
        while (i < buf.size()) {
            if (buf[i] == '#') {
                while (i < buf.size() && buf[i] != '\n') ++i;
            } else if (std::isspace(buf[i])) {
                ++i;
            } else break;
        }
    };
    auto readInt = [&]() -> int {
        skipWS();
        int v = 0;
        while (i < buf.size() && std::isdigit(buf[i])) {
            v = v * 10 + (buf[i] - '0');
            ++i;
        }
        return v;
    };
    int w = readInt(), h = readInt(), maxv = readInt();
    if (w <= 0 || h <= 0 || maxv != 255 || i >= buf.size()) return false;
    ++i; // single whitespace byte after maxval
    size_t needed = (size_t)w * (size_t)h * 3;
    if (buf.size() - i < needed) return false;

    out.width  = w;
    out.height = h;
    out.pixels.resize((size_t)w * (size_t)h * 4);
    const uint8_t* src = buf.data() + i;
    uint8_t*       dst = out.pixels.data();
    for (size_t p = 0; p < (size_t)w * (size_t)h; ++p) {
        dst[p * 4 + 0] = src[p * 3 + 0];
        dst[p * 4 + 1] = src[p * 3 + 1];
        dst[p * 4 + 2] = src[p * 3 + 2];
        dst[p * 4 + 3] = 255;
    }
    return true;
}

static bool loadPPMFile(const fs::path& path, ImageRGBA& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::vector<uint8_t> buf((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return loadPPM(buf, out);
}

static bool savePPMFile(const fs::path& path, const ImageRGBA& img) {
    if (!img.valid()) return false;
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;

    int step = 1;
    while (img.width / step > 1280) step *= 2;
    int outW = img.width / step;
    int outH = img.height / step;
    if (outW < 1 || outH < 1) { step = 1; outW = img.width; outH = img.height; }

    std::string hdr = "P6\n" + std::to_string(outW) + " " + std::to_string(outH) + "\n255\n";
    f.write(hdr.data(), (std::streamsize)hdr.size());
    std::vector<uint8_t> rgb((size_t)outW * (size_t)outH * 3);
    for (int y = 0; y < outH; ++y) {
        for (int x = 0; x < outW; ++x) {
            uint32_t r = 0, g = 0, b = 0;
            for (int sy = 0; sy < step; ++sy) {
                for (int sx = 0; sx < step; ++sx) {
                    size_t si = ((size_t)(y * step + sy) * (size_t)img.width + (size_t)(x * step + sx)) * 4;
                    r += img.pixels[si + 0];
                    g += img.pixels[si + 1];
                    b += img.pixels[si + 2];
                }
            }
            uint32_t div = (uint32_t)(step * step);
            size_t di = ((size_t)y * (size_t)outW + (size_t)x) * 3;
            rgb[di + 0] = (uint8_t)(r / div);
            rgb[di + 1] = (uint8_t)(g / div);
            rgb[di + 2] = (uint8_t)(b / div);
        }
    }
    f.write(reinterpret_cast<const char*>(rgb.data()), (std::streamsize)rgb.size());
    return f.good();
}

static uint32_t readBE32(const uint8_t* p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static uint8_t paethPredictor(int a, int b, int c) {
    int p = a + b - c;
    int pa = std::abs(p - a), pb = std::abs(p - b), pc = std::abs(p - c);
    if (pa <= pb && pa <= pc) return (uint8_t)a;
    if (pb <= pc) return (uint8_t)b;
    return (uint8_t)c;
}

static bool loadPNGFile(const fs::path& path, ImageRGBA& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (data.size() < 33 || std::memcmp(data.data(), sig, 8) != 0) return false;

    uint32_t w = 0, h = 0;
    uint8_t bitDepth = 0, colorType = 0, interlace = 0;
    std::vector<uint8_t> idat;

    size_t pos = 8;
    while (pos + 12 <= data.size()) {
        uint32_t len = readBE32(data.data() + pos);
        const char* type = reinterpret_cast<const char*>(data.data() + pos + 4);
        if (pos + 12 + len > data.size()) break;
        const uint8_t* chunk = data.data() + pos + 8;
        if (std::memcmp(type, "IHDR", 4) == 0 && len >= 13) {
            w = readBE32(chunk);
            h = readBE32(chunk + 4);
            bitDepth  = chunk[8];
            colorType = chunk[9];
            interlace = chunk[12];
        } else if (std::memcmp(type, "IDAT", 4) == 0) {
            idat.insert(idat.end(), chunk, chunk + len);
        } else if (std::memcmp(type, "IEND", 4) == 0) {
            break;
        }
        pos += 12 + len;
    }

    if (w == 0 || h == 0 || w > 16384 || h > 16384 || bitDepth != 8 || interlace != 0) return false;
    int bpp = 0;
    if (colorType == 2) bpp = 3;      // RGB
    else if (colorType == 6) bpp = 4; // RGBA
    else if (colorType == 0) bpp = 1; // Gray
    else return false;

    void* zlib = dlopen("libz.so.1", RTLD_LAZY | RTLD_LOCAL);
    if (!zlib) zlib = dlopen("libz.so", RTLD_LAZY | RTLD_LOCAL);
    if (!zlib) return false;
    using UncompressFn = int (*)(uint8_t*, unsigned long*, const uint8_t*, unsigned long);
    auto uncompressFn = reinterpret_cast<UncompressFn>(dlsym(zlib, "uncompress"));
    if (!uncompressFn) return false;

    size_t stride = (size_t)w * (size_t)bpp;
    unsigned long rawLen = (unsigned long)((stride + 1) * (size_t)h);
    std::vector<uint8_t> raw(rawLen);
    if (uncompressFn(raw.data(), &rawLen, idat.data(), (unsigned long)idat.size()) != 0) return false;

    std::vector<uint8_t> recon(stride * (size_t)h, 0);
    for (uint32_t y = 0; y < h; ++y) {
        uint8_t filter = raw[y * (stride + 1)];
        const uint8_t* srcRow = raw.data() + y * (stride + 1) + 1;
        uint8_t*       dstRow = recon.data() + y * stride;
        const uint8_t* prevRow = y > 0 ? (recon.data() + (y - 1) * stride) : nullptr;
        for (size_t x = 0; x < stride; ++x) {
            uint8_t left   = x >= (size_t)bpp ? dstRow[x - bpp] : 0;
            uint8_t up     = prevRow ? prevRow[x] : 0;
            uint8_t upLeft = (prevRow && x >= (size_t)bpp) ? prevRow[x - bpp] : 0;
            uint8_t v = srcRow[x];
            switch (filter) {
                case 0: dstRow[x] = v; break;
                case 1: dstRow[x] = (uint8_t)(v + left); break;
                case 2: dstRow[x] = (uint8_t)(v + up); break;
                case 3: dstRow[x] = (uint8_t)(v + ((left + up) >> 1)); break;
                case 4: dstRow[x] = (uint8_t)(v + paethPredictor(left, up, upLeft)); break;
                default: return false;
            }
        }
    }

    out.width  = (int)w;
    out.height = (int)h;
    out.pixels.resize((size_t)w * (size_t)h * 4);
    for (size_t p = 0; p < (size_t)w * (size_t)h; ++p) {
        if (bpp == 4) {
            std::memcpy(&out.pixels[p * 4], &recon[p * 4], 4);
        } else if (bpp == 3) {
            out.pixels[p * 4 + 0] = recon[p * 3 + 0];
            out.pixels[p * 4 + 1] = recon[p * 3 + 1];
            out.pixels[p * 4 + 2] = recon[p * 3 + 2];
            out.pixels[p * 4 + 3] = 255;
        } else {
            uint8_t g = recon[p];
            out.pixels[p * 4 + 0] = g;
            out.pixels[p * 4 + 1] = g;
            out.pixels[p * 4 + 2] = g;
            out.pixels[p * 4 + 3] = 255;
        }
    }
    return true;
}

// Crisp 5x7 uppercase bitmap font for workspace preview cards
static void glyph5x7(char c, uint8_t rows[7]) {
    std::memset(rows, 0, 7);
    c = (char)std::toupper((unsigned char)c);
    switch (c) {
        case '0': { uint8_t g[7]={14,17,19,21,25,17,14}; std::memcpy(rows,g,7); break; }
        case '1': { uint8_t g[7]={4,12,4,4,4,4,14}; std::memcpy(rows,g,7); break; }
        case '2': { uint8_t g[7]={14,17,1,6,8,16,31}; std::memcpy(rows,g,7); break; }
        case '3': { uint8_t g[7]={30,1,1,14,1,1,30}; std::memcpy(rows,g,7); break; }
        case '4': { uint8_t g[7]={2,6,10,18,31,2,2}; std::memcpy(rows,g,7); break; }
        case '5': { uint8_t g[7]={31,16,30,1,1,17,14}; std::memcpy(rows,g,7); break; }
        case '6': { uint8_t g[7]={14,16,30,17,17,17,14}; std::memcpy(rows,g,7); break; }
        case '7': { uint8_t g[7]={31,1,2,4,8,8,8}; std::memcpy(rows,g,7); break; }
        case '8': { uint8_t g[7]={14,17,17,14,17,17,14}; std::memcpy(rows,g,7); break; }
        case '9': { uint8_t g[7]={14,17,17,15,1,2,12}; std::memcpy(rows,g,7); break; }
        case 'A': { uint8_t g[7]={14,17,17,31,17,17,17}; std::memcpy(rows,g,7); break; }
        case 'B': { uint8_t g[7]={30,17,17,30,17,17,30}; std::memcpy(rows,g,7); break; }
        case 'C': { uint8_t g[7]={14,17,16,16,16,17,14}; std::memcpy(rows,g,7); break; }
        case 'D': { uint8_t g[7]={30,17,17,17,17,17,30}; std::memcpy(rows,g,7); break; }
        case 'E': { uint8_t g[7]={31,16,16,30,16,16,31}; std::memcpy(rows,g,7); break; }
        case 'F': { uint8_t g[7]={31,16,16,30,16,16,16}; std::memcpy(rows,g,7); break; }
        case 'G': { uint8_t g[7]={14,17,16,19,17,17,14}; std::memcpy(rows,g,7); break; }
        case 'H': { uint8_t g[7]={17,17,17,31,17,17,17}; std::memcpy(rows,g,7); break; }
        case 'I': { uint8_t g[7]={14,4,4,4,4,4,14}; std::memcpy(rows,g,7); break; }
        case 'J': { uint8_t g[7]={7,2,2,2,2,18,12}; std::memcpy(rows,g,7); break; }
        case 'K': { uint8_t g[7]={17,18,20,24,20,18,17}; std::memcpy(rows,g,7); break; }
        case 'L': { uint8_t g[7]={16,16,16,16,16,16,31}; std::memcpy(rows,g,7); break; }
        case 'M': { uint8_t g[7]={17,27,21,21,17,17,17}; std::memcpy(rows,g,7); break; }
        case 'N': { uint8_t g[7]={17,25,21,19,17,17,17}; std::memcpy(rows,g,7); break; }
        case 'O': { uint8_t g[7]={14,17,17,17,17,17,14}; std::memcpy(rows,g,7); break; }
        case 'P': { uint8_t g[7]={30,17,17,30,16,16,16}; std::memcpy(rows,g,7); break; }
        case 'Q': { uint8_t g[7]={14,17,17,17,21,18,13}; std::memcpy(rows,g,7); break; }
        case 'R': { uint8_t g[7]={30,17,17,30,20,18,17}; std::memcpy(rows,g,7); break; }
        case 'S': { uint8_t g[7]={15,16,16,14,1,1,30}; std::memcpy(rows,g,7); break; }
        case 'T': { uint8_t g[7]={31,4,4,4,4,4,4}; std::memcpy(rows,g,7); break; }
        case 'U': { uint8_t g[7]={17,17,17,17,17,17,14}; std::memcpy(rows,g,7); break; }
        case 'V': { uint8_t g[7]={17,17,17,17,17,10,4}; std::memcpy(rows,g,7); break; }
        case 'W': { uint8_t g[7]={17,17,17,21,21,27,17}; std::memcpy(rows,g,7); break; }
        case 'X': { uint8_t g[7]={17,17,10,4,10,17,17}; std::memcpy(rows,g,7); break; }
        case 'Y': { uint8_t g[7]={17,17,10,4,4,4,4}; std::memcpy(rows,g,7); break; }
        case 'Z': { uint8_t g[7]={31,1,2,4,8,16,31}; std::memcpy(rows,g,7); break; }
        case '-': { uint8_t g[7]={0,0,0,31,0,0,0}; std::memcpy(rows,g,7); break; }
        case '_': { uint8_t g[7]={0,0,0,0,0,0,31}; std::memcpy(rows,g,7); break; }
        case '.': { uint8_t g[7]={0,0,0,0,0,0,4}; std::memcpy(rows,g,7); break; }
        case ':': { uint8_t g[7]={0,4,0,0,0,4,0}; std::memcpy(rows,g,7); break; }
        case '/': { uint8_t g[7]={1,2,2,4,8,8,16}; std::memcpy(rows,g,7); break; }
        default: break;
    }
}

static void drawRect(ImageRGBA& img, int x0, int y0, int rw, int rh, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    int x1 = std::min(img.width, x0 + rw);
    int y1 = std::min(img.height, y0 + rh);
    x0 = std::max(0, x0);
    y0 = std::max(0, y0);
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            uint8_t* px = &img.pixels[((size_t)y * (size_t)img.width + (size_t)x) * 4];
            if (a == 255) {
                px[0] = r; px[1] = g; px[2] = b; px[3] = 255;
            } else {
                float al = a / 255.0f;
                px[0] = (uint8_t)(px[0] * (1.0f - al) + r * al);
                px[1] = (uint8_t)(px[1] * (1.0f - al) + g * al);
                px[2] = (uint8_t)(px[2] * (1.0f - al) + b * al);
            }
        }
    }
}

static void drawText(ImageRGBA& img, int x, int y, const std::string& text, int scale, uint8_t r, uint8_t g, uint8_t b) {
    int cx = x;
    for (char ch : text) {
        uint8_t rows[7];
        glyph5x7(ch, rows);
        for (int ry = 0; ry < 7; ++ry) {
            for (int rx = 0; rx < 5; ++rx) {
                if (rows[ry] & (1 << (4 - rx))) {
                    drawRect(img, cx + rx * scale, y + ry * scale, scale, scale, r, g, b);
                }
            }
        }
        cx += 6 * scale;
    }
}

static ImageRGBA renderWorkspaceCard(const std::string& label, const std::vector<std::string>& windows) {
    ImageRGBA img;
    img.width  = 1280;
    img.height = 720;
    img.pixels.resize((size_t)img.width * (size_t)img.height * 4);

    // Subtle dark gradient backdrop matching cube aesthetic
    for (int y = 0; y < img.height; ++y) {
        float fy = (float)y / (float)img.height;
        for (int x = 0; x < img.width; ++x) {
            float fx = (float)x / (float)img.width - 0.5f;
            float dy = fy - 0.42f;
            float d  = std::min(1.0f, std::sqrt(fx * fx * 1.4f + dy * dy));
            uint8_t r = (uint8_t)(28 + (1.0f - d) * 20);
            uint8_t g = (uint8_t)(34 + (1.0f - d) * 26);
            uint8_t b = (uint8_t)(52 + (1.0f - d) * 42);
            size_t idx = ((size_t)y * (size_t)img.width + (size_t)x) * 4;
            img.pixels[idx + 0] = r;
            img.pixels[idx + 1] = g;
            img.pixels[idx + 2] = b;
            img.pixels[idx + 3] = 255;
        }
    }

    // Top bar accent
    drawRect(img, 0, 0, img.width, 54, 15, 19, 30, 210);
    drawRect(img, 0, 54, img.width, 2, 110, 155, 240, 120);
    drawText(img, 36, 17, "WORKSPACE " + label, 3, 215, 228, 250);

    // Window tiles or centered workspace badge
    if (windows.empty()) {
        std::string big = "WORKSPACE " + label;
        int sc = 6;
        int tw = (int)big.size() * 6 * sc;
        drawText(img, (img.width - tw) / 2, img.height / 2 - 24, big, sc, 165, 190, 235);
    } else {
        int count = std::min((int)windows.size(), 6);
        int cols  = count == 1 ? 1 : (count <= 4 ? 2 : 3);
        int rows  = (count + cols - 1) / cols;
        int pad   = 36;
        int topY  = 92;
        int areaW = img.width - pad * (cols + 1);
        int areaH = img.height - topY - pad * (rows + 1);
        int cardW = areaW / cols;
        int cardH = areaH / rows;

        for (int i = 0; i < count; ++i) {
            int col = i % cols;
            int row = i / cols;
            int cx  = pad + col * (cardW + pad);
            int cy  = topY + row * (cardH + pad);
            drawRect(img, cx, cy, cardW, cardH, 24, 30, 46, 225);
            drawRect(img, cx, cy, cardW, 38, 36, 46, 70, 245);
            // Window traffic dots
            drawRect(img, cx + 14, cy + 13, 12, 12, 235, 105, 105);
            drawRect(img, cx + 34, cy + 13, 12, 12, 240, 195, 95);
            drawRect(img, cx + 54, cy + 13, 12, 12, 115, 210, 130);
            // Border
            drawRect(img, cx, cy, cardW, 2, 120, 165, 245, 150);
            drawRect(img, cx, cy + cardH - 2, cardW, 2, 120, 165, 245, 90);
            drawRect(img, cx, cy, 2, cardH, 120, 165, 245, 110);
            drawRect(img, cx + cardW - 2, cy, 2, cardH, 120, 165, 245, 110);

            std::string title = windows[i];
            int maxChars = std::max(6, (cardW - 40) / 18);
            if ((int)title.size() > maxChars)
                title = title.substr(0, maxChars - 2) + "..";
            drawText(img, cx + 24, cy + cardH / 2 - 10, title, 3, 220, 232, 250);
        }
    }
    return img;
}

// ============================================================================
// Shell & Desktop Environment / Window Manager Backend (Universal Linux)
// ============================================================================
static std::string runCmd(const std::string& cmd, int* exitCode = nullptr) {
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) {
        if (exitCode) *exitCode = -1;
        return {};
    }
    std::string out;
    char buf[4096];
    while (size_t n = std::fread(buf, 1, sizeof(buf), pipe))
        out.append(buf, n);
    int rc = pclose(pipe);
    if (exitCode) *exitCode = rc;
    return out;
}

static std::vector<uint8_t> runCmdBinary(const std::string& cmd, int* exitCode = nullptr) {
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) {
        if (exitCode) *exitCode = -1;
        return {};
    }
    std::vector<uint8_t> out;
    uint8_t buf[16384];
    while (size_t n = std::fread(buf, 1, sizeof(buf), pipe))
        out.insert(out.end(), buf, buf + n);
    int rc = pclose(pipe);
    if (exitCode) *exitCode = rc;
    return out;
}

static bool hasCmd(const char* name) {
    int rc = 0;
    runCmd(std::string("command -v ") + name + " >/dev/null 2>&1", &rc);
    return rc == 0;
}

static std::string trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && std::isspace((unsigned char)s[a])) ++a;
    size_t b = s.size();
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

// Minimal X11 screenshot via dlopen("libX11.so.6") — works on ANY X11 desktop without scrot/maim!
static bool captureX11Direct(ImageRGBA& out) {
    if (!std::getenv("DISPLAY")) return false;
    void* x11 = dlopen("libX11.so.6", RTLD_LAZY | RTLD_LOCAL);
    if (!x11) return false;

    using Display = void;
    using Window  = unsigned long;
    struct XWindowAttributes {
        int x, y, width, height, border_width, depth;
        void* visual;
        Window root;
        int c_class, bit_gravity, win_gravity, backing_store;
        unsigned long backing_planes, backing_pixel;
        int save_under;
        unsigned long colormap;
        int map_installed, map_state;
        long all_event_masks, your_event_mask, do_not_propagate_mask;
        int override_redirect;
        void* screen;
    };
    struct XImage {
        int width, height, xoffset, format;
        char* data;
        int byte_order, bitmap_unit, bitmap_bit_order, bitmap_pad, depth, bytes_per_line, bits_per_pixel;
        unsigned long red_mask, green_mask, blue_mask;
        char* obdata;
        struct {
            void* create_image;
            int (*destroy_image)(XImage*);
            unsigned long (*get_pixel)(XImage*, int, int);
        } f;
    };

    auto XOpenDisplay = reinterpret_cast<Display*(*)(const char*)>(dlsym(x11, "XOpenDisplay"));
    auto XCloseDisplay = reinterpret_cast<int(*)(Display*)>(dlsym(x11, "XCloseDisplay"));
    auto XDefaultRootWindow = reinterpret_cast<Window(*)(Display*)>(dlsym(x11, "XDefaultRootWindow"));
    auto XGetWindowAttributes = reinterpret_cast<int(*)(Display*, Window, XWindowAttributes*)>(dlsym(x11, "XGetWindowAttributes"));
    auto XGetImage = reinterpret_cast<XImage*(*)(Display*, Window, int, int, unsigned int, unsigned int, unsigned long, int)>(dlsym(x11, "XGetImage"));
    if (!XOpenDisplay || !XCloseDisplay || !XDefaultRootWindow || !XGetWindowAttributes || !XGetImage) return false;

    Display* dpy = XOpenDisplay(nullptr);
    if (!dpy) return false;
    Window root = XDefaultRootWindow(dpy);
    XWindowAttributes attr{};
    if (!XGetWindowAttributes(dpy, root, &attr) || attr.width <= 0 || attr.height <= 0) {
        XCloseDisplay(dpy);
        return false;
    }

    constexpr unsigned long AllPlanes = ~0UL;
    constexpr int ZPixmap = 2;
    XImage* ximg = XGetImage(dpy, root, 0, 0, (unsigned int)attr.width, (unsigned int)attr.height, AllPlanes, ZPixmap);
    if (!ximg) {
        XCloseDisplay(dpy);
        return false;
    }

    out.width  = attr.width;
    out.height = attr.height;
    out.pixels.resize((size_t)attr.width * (size_t)attr.height * 4);
    auto maskShift = [](unsigned long mask) -> int {
        int s = 0;
        while (mask && ((mask & 1UL) == 0)) { mask >>= 1; ++s; }
        return s;
    };
    int rShift = maskShift(ximg->red_mask);
    int gShift = maskShift(ximg->green_mask);
    int bShift = maskShift(ximg->blue_mask);

    for (int y = 0; y < attr.height; ++y) {
        for (int x = 0; x < attr.width; ++x) {
            unsigned long px = ximg->f.get_pixel(ximg, x, y);
            size_t idx = ((size_t)y * (size_t)attr.width + (size_t)x) * 4;
            out.pixels[idx + 0] = (uint8_t)((px & ximg->red_mask) >> rShift);
            out.pixels[idx + 1] = (uint8_t)((px & ximg->green_mask) >> gShift);
            out.pixels[idx + 2] = (uint8_t)((px & ximg->blue_mask) >> bShift);
            out.pixels[idx + 3] = 255;
        }
    }
    if (ximg->f.destroy_image) ximg->f.destroy_image(ximg);
    XCloseDisplay(dpy);
    return true;
}

static bool captureScreen(ImageRGBA& out) {
    // 1. wlroots Wayland (Hyprland, Sway, Niri, River, Wayfire, Labwc) — ultra fast raw PPM
    if (std::getenv("WAYLAND_DISPLAY") && hasCmd("grim")) {
        int rc = 0;
        auto ppm = runCmdBinary("grim -t ppm - 2>/dev/null", &rc);
        if (rc == 0 && loadPPM(ppm, out)) return true;
    }

    fs::path tmpPng = fs::temp_directory_path() / ("hyprcube3d-cap-" + std::to_string(getpid()) + ".png");

    // 2. KDE Plasma Wayland / X11
    if (hasCmd("spectacle")) {
        int rc = 0;
        runCmd("spectacle -b -n -f -o '" + tmpPng.string() + "' >/dev/null 2>&1", &rc);
        if (rc == 0 && loadPNGFile(tmpPng, out)) {
            std::error_code ec; fs::remove(tmpPng, ec);
            return true;
        }
    }

    // 3. GNOME Wayland / X11
    if (hasCmd("gnome-screenshot")) {
        int rc = 0;
        runCmd("gnome-screenshot -f '" + tmpPng.string() + "' >/dev/null 2>&1", &rc);
        if (rc == 0 && loadPNGFile(tmpPng, out)) {
            std::error_code ec; fs::remove(tmpPng, ec);
            return true;
        }
    }

    // 4. Direct X11 XGetImage (works on ANY X11 DE/WM with zero external screenshot tools!)
    if (captureX11Direct(out)) return true;

    // 5. CLI X11 screenshot tools
    const char* xcmds[] = {
        "maim ",
        "scrot -o ",
        "import -window root ",
        "xfce4-screenshooter -f -s ",
    };
    for (const char* prefix : xcmds) {
        std::string bin = std::string(prefix).substr(0, std::string(prefix).find(' '));
        if (!hasCmd(bin.c_str())) continue;
        int rc = 0;
        runCmd(std::string(prefix) + "'" + tmpPng.string() + "' >/dev/null 2>&1", &rc);
        if (rc == 0 && loadPNGFile(tmpPng, out)) {
            std::error_code ec; fs::remove(tmpPng, ec);
            return true;
        }
    }

    std::error_code ec;
    fs::remove(tmpPng, ec);
    return false;
}

// ============================================================================
// Workspace Discovery & Switching across all Linux WMs / DEs
// ============================================================================
enum class WMBackend {
    Hyprland,
    Sway,
    I3,
    Niri,
    KWin,
    EWMH,
    Fallback
};

struct WorkspaceInfo {
    std::string id;       // used for switching & cache key
    std::string label;    // display name
    int         sortKey = 0;
    int         windows = 0;
    bool        active  = false;
    std::vector<std::string> windowTitles;
};

static std::string extractJsonString(const std::string& obj, const std::string& key) {
    std::string needle = "\"" + key + "\"";
    size_t p = obj.find(needle);
    if (p == std::string::npos) return {};
    p = obj.find(':', p + needle.size());
    if (p == std::string::npos) return {};
    p = obj.find('"', p + 1);
    if (p == std::string::npos) return {};
    ++p;
    std::string res;
    while (p < obj.size() && obj[p] != '"') {
        if (obj[p] == '\\' && p + 1 < obj.size()) { ++p; }
        res.push_back(obj[p++]);
    }
    return res;
}

static int extractJsonInt(const std::string& obj, const std::string& key, int def = 0) {
    std::string needle = "\"" + key + "\"";
    size_t p = obj.find(needle);
    if (p == std::string::npos) return def;
    p = obj.find(':', p + needle.size());
    if (p == std::string::npos) return def;
    ++p;
    while (p < obj.size() && std::isspace((unsigned char)obj[p])) ++p;
    try { return std::stoi(obj.substr(p)); } catch (...) { return def; }
}

static bool extractJsonBool(const std::string& obj, const std::string& key, bool def = false) {
    std::string needle = "\"" + key + "\"";
    size_t p = obj.find(needle);
    if (p == std::string::npos) return def;
    p = obj.find(':', p + needle.size());
    if (p == std::string::npos) return def;
    ++p;
    while (p < obj.size() && std::isspace((unsigned char)obj[p])) ++p;
    if (obj.compare(p, 4, "true") == 0) return true;
    if (obj.compare(p, 5, "false") == 0) return false;
    return def;
}

static std::vector<std::string> splitTopLevelObjects(const std::string& json) {
    std::vector<std::string> objs;
    int depth = 0;
    bool inStr = false;
    size_t start = 0;
    for (size_t i = 0; i < json.size(); ++i) {
        char c = json[i];
        if (inStr) {
            if (c == '\\' && i + 1 < json.size()) { ++i; continue; }
            if (c == '"') inStr = false;
            continue;
        }
        if (c == '"') { inStr = true; continue; }
        if (c == '{') {
            if (depth == 0) start = i;
            ++depth;
        } else if (c == '}') {
            --depth;
            if (depth == 0) objs.push_back(json.substr(start, i - start + 1));
        }
    }
    return objs;
}

static WMBackend detectBackend() {
    if (std::getenv("HYPRLAND_INSTANCE_SIGNATURE") && hasCmd("hyprctl"))
        return WMBackend::Hyprland;
    if (std::getenv("SWAYSOCK") && hasCmd("swaymsg"))
        return WMBackend::Sway;
    if (std::getenv("I3SOCK") && hasCmd("i3-msg"))
        return WMBackend::I3;
    if (std::getenv("NIRI_SOCKET") && hasCmd("niri"))
        return WMBackend::Niri;
    const char* desk = std::getenv("XDG_CURRENT_DESKTOP");
    std::string deskStr = desk ? desk : "";
    if ((deskStr.find("KDE") != std::string::npos || std::getenv("KDE_FULL_SESSION")) &&
        (hasCmd("qdbus6") || hasCmd("qdbus")))
        return WMBackend::KWin;
    if (hasCmd("wmctrl") || hasCmd("xprop"))
        return WMBackend::EWMH;
    return WMBackend::Fallback;
}

static std::vector<WorkspaceInfo> queryWorkspaces(WMBackend backend) {
    std::vector<WorkspaceInfo> list;

    if (backend == WMBackend::Hyprland) {
        std::string activeJson = runCmd("hyprctl activeworkspace -j 2>/dev/null");
        int activeId = extractJsonInt(activeJson, "id", 1);

        std::map<int, std::vector<std::string>> winMap;
        std::string clientsJson = runCmd("hyprctl clients -j 2>/dev/null");
        for (const auto& obj : splitTopLevelObjects(clientsJson)) {
            size_t wsPos = obj.find("\"workspace\"");
            if (wsPos == std::string::npos) continue;
            int wid = extractJsonInt(obj.substr(wsPos), "id", -1);
            std::string cls = extractJsonString(obj, "class");
            if (cls.empty()) cls = extractJsonString(obj, "title");
            if (wid > 0 && !cls.empty()) winMap[wid].push_back(cls);
        }

        std::string wsJson = runCmd("hyprctl workspaces -j 2>/dev/null");
        for (const auto& obj : splitTopLevelObjects(wsJson)) {
            int id = extractJsonInt(obj, "id", -1);
            if (id <= 0) continue; // skip special workspaces
            int wins = extractJsonInt(obj, "windows", 0);
            if (wins <= 0 && id != activeId) continue; // skip empty workspaces
            WorkspaceInfo info;
            info.id           = std::to_string(id);
            info.label        = extractJsonString(obj, "name");
            if (info.label.empty()) info.label = info.id;
            info.sortKey      = id;
            info.windows      = wins;
            info.active       = (id == activeId);
            info.windowTitles = winMap[id];
            list.push_back(info);
        }
    } else if (backend == WMBackend::Sway || backend == WMBackend::I3) {
        std::string tool = (backend == WMBackend::Sway) ? "swaymsg" : "i3-msg";
        std::string wsJson = runCmd(tool + " -t get_workspaces 2>/dev/null");
        int idx = 0;
        for (const auto& obj : splitTopLevelObjects(wsJson)) {
            WorkspaceInfo info;
            info.label   = extractJsonString(obj, "name");
            info.id      = info.label;
            info.sortKey = extractJsonInt(obj, "num", ++idx);
            info.active  = extractJsonBool(obj, "focused", false);
            info.windows = 1;
            if (!info.id.empty()) list.push_back(info);
        }
    } else if (backend == WMBackend::Niri) {
        std::string wsJson = runCmd("niri msg -j workspaces 2>/dev/null");
        for (const auto& obj : splitTopLevelObjects(wsJson)) {
            int idx = extractJsonInt(obj, "idx", 0);
            if (idx <= 0) continue;
            WorkspaceInfo info;
            info.id      = std::to_string(idx);
            info.label   = extractJsonString(obj, "name");
            if (info.label.empty()) info.label = info.id;
            info.sortKey = idx;
            info.active  = extractJsonBool(obj, "is_active", false);
            info.windows = 1;
            list.push_back(info);
        }
    } else if (backend == WMBackend::KWin) {
        std::string qd = hasCmd("qdbus6") ? "qdbus6" : "qdbus";
        int count = 0;
        try { count = std::stoi(trim(runCmd(qd + " org.kde.KWin /VirtualDesktopManager count 2>/dev/null"))); } catch (...) {}
        std::string cur = trim(runCmd(qd + " org.kde.KWin /VirtualDesktopManager current 2>/dev/null"));
        if (count > 0) {
            // Query desktop UUIDs via wmctrl fallback if available, or 1..count
            std::string wm = hasCmd("wmctrl") ? runCmd("wmctrl -d 2>/dev/null") : "";
            if (!wm.empty()) {
                backend = WMBackend::EWMH; // parse below
            } else {
                for (int i = 1; i <= count; ++i) {
                    WorkspaceInfo info;
                    info.id      = std::to_string(i);
                    info.label   = std::to_string(i);
                    info.sortKey = i;
                    info.active  = (i == 1);
                    info.windows = 1;
                    list.push_back(info);
                }
            }
        }
    }

    if (list.empty() && (backend == WMBackend::EWMH || backend == WMBackend::KWin)) {
        if (hasCmd("wmctrl")) {
            std::map<int, std::vector<std::string>> winMap;
            std::istringstream wls(runCmd("wmctrl -l 2>/dev/null"));
            std::string wline;
            while (std::getline(wls, wline)) {
                std::istringstream ls(wline);
                std::string xid, host;
                int desk = -1;
                if (ls >> xid >> desk >> host) {
                    std::string title;
                    std::getline(ls, title);
                    title = trim(title);
                    if (desk >= 0 && !title.empty()) winMap[desk].push_back(title);
                }
            }

            std::istringstream ds(runCmd("wmctrl -d 2>/dev/null"));
            std::string line;
            while (std::getline(ds, line)) {
                std::istringstream ls(line);
                int idx = -1;
                std::string star;
                if (!(ls >> idx >> star)) continue;
                bool active = (star == "*");
                // Only skip empty workspaces if we actually detected windows on at least one workspace
                if (!winMap.empty() && winMap[idx].empty() && !active) continue;
                WorkspaceInfo info;
                info.id           = std::to_string(idx);
                info.label        = std::to_string(idx + 1);
                info.sortKey      = idx;
                info.active       = active;
                info.windows      = (int)winMap[idx].size();
                info.windowTitles = winMap[idx];
                list.push_back(info);
            }
        } else if (hasCmd("xprop")) {
            auto parsePropInt = [](const std::string& prop) -> int {
                std::string out = runCmd("xprop -root " + prop + " 2>/dev/null");
                size_t eq = out.find('=');
                if (eq == std::string::npos) return -1;
                try { return std::stoi(trim(out.substr(eq + 1))); } catch (...) { return -1; }
            };
            int n   = parsePropInt("_NET_NUMBER_OF_DESKTOPS");
            int cur = parsePropInt("_NET_CURRENT_DESKTOP");
            if (n > 0) {
                for (int i = 0; i < n; ++i) {
                    WorkspaceInfo info;
                    info.id      = std::to_string(i);
                    info.label   = std::to_string(i + 1);
                    info.sortKey = i;
                    info.active  = (i == cur);
                    info.windows = 1;
                    list.push_back(info);
                }
            }
        }
    }

    if (list.empty()) {
        for (int i = 1; i <= 4; ++i) {
            WorkspaceInfo info;
            info.id      = std::to_string(i);
            info.label   = std::to_string(i);
            info.sortKey = i;
            info.active  = (i == 1);
            info.windows = 1;
            list.push_back(info);
        }
    }

    std::sort(list.begin(), list.end(), [](const WorkspaceInfo& a, const WorkspaceInfo& b) {
        return a.sortKey < b.sortKey;
    });
    return list;
}

static void switchWorkspace(WMBackend backend, const WorkspaceInfo& ws) {
    auto esc = [](const std::string& s) {
        std::string r = "'";
        for (char c : s) {
            if (c == '\'') r += "'\\''";
            else r.push_back(c);
        }
        r += "'";
        return r;
    };

    switch (backend) {
        case WMBackend::Hyprland:
            runCmd("hyprctl dispatch workspace " + esc(ws.id) + " >/dev/null 2>&1");
            break;
        case WMBackend::Sway:
            runCmd("swaymsg workspace " + esc(ws.id) + " >/dev/null 2>&1");
            break;
        case WMBackend::I3:
            runCmd("i3-msg workspace " + esc(ws.id) + " >/dev/null 2>&1");
            break;
        case WMBackend::Niri:
            runCmd("niri msg action focus-workspace " + esc(ws.id) + " >/dev/null 2>&1");
            break;
        case WMBackend::KWin:
            if (hasCmd("wmctrl")) {
                runCmd("wmctrl -s " + esc(ws.id) + " >/dev/null 2>&1");
            } else {
                std::string qd = hasCmd("qdbus6") ? "qdbus6" : "qdbus";
                runCmd(qd + " org.kde.KWin /KWin setCurrentDesktop " + esc(ws.id) + " >/dev/null 2>&1");
            }
            break;
        case WMBackend::EWMH:
            if (hasCmd("wmctrl"))
                runCmd("wmctrl -s " + esc(ws.id) + " >/dev/null 2>&1");
            else if (hasCmd("xdotool"))
                runCmd("xdotool set_desktop " + esc(ws.id) + " >/dev/null 2>&1");
            break;
        case WMBackend::Fallback:
            break;
    }
}

// ============================================================================
// Shaders (supports both OpenGL ES 3.0 and Desktop OpenGL 3.3 Core)
// ============================================================================
static gl::GLuint compileProgram(gl::API& g, bool isES, const char* vsBody, const char* fsBody) {
    std::string header = isES ? "#version 300 es\nprecision highp float;\n" : "#version 330 core\n";
    std::string vsSrc  = header + vsBody;
    std::string fsSrc  = header + fsBody;
    const char* vsPtr  = vsSrc.c_str();
    const char* fsPtr  = fsSrc.c_str();

    gl::GLuint vs = g.CreateShader(gl::VERTEX_SHADER);
    g.ShaderSource(vs, 1, &vsPtr, nullptr);
    g.CompileShader(vs);

    gl::GLuint fs = g.CreateShader(gl::FRAGMENT_SHADER);
    g.ShaderSource(fs, 1, &fsPtr, nullptr);
    g.CompileShader(fs);

    gl::GLuint prog = g.CreateProgram();
    g.AttachShader(prog, vs);
    g.AttachShader(prog, fs);
    g.LinkProgram(prog);
    g.DeleteShader(vs);
    g.DeleteShader(fs);
    return prog;
}

static const char* FACE_VS_BODY = R"(
layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;
uniform mat4 u_mvp;
out vec2 v_uv;
void main() {
    v_uv = a_uv;
    gl_Position = u_mvp * vec4(a_pos, 0.0, 1.0);
}
)";

static const char* FACE_FS_BODY = R"(
in vec2 v_uv;
uniform sampler2D u_tex;
uniform float u_shade;
uniform float u_zoom;
uniform float u_isFront;
out vec4 fragColor;
void main() {
    vec4 tex = texture(u_tex, v_uv);
    vec3 col = tex.rgb * u_shade;

    float edgeDist = min(min(v_uv.x, 1.0 - v_uv.x), min(v_uv.y, 1.0 - v_uv.y));
    float border = (1.0 - smoothstep(0.002, 0.009, edgeDist)) * u_zoom;
    vec3 borderCol = mix(vec3(0.45, 0.52, 0.68), vec3(0.48, 0.64, 0.97), u_isFront);
    col = mix(col, borderCol, border * 0.55);

    fragColor = vec4(col, 1.0);
}
)";

static const char* BG_VS_BODY = R"(
layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;
out vec2 v_uv;
void main() {
    v_uv = a_uv;
    gl_Position = vec4(a_pos * 2.0, 0.0, 1.0);
}
)";

static const char* BG_FS_BODY = R"(
in vec2 v_uv;
out vec4 fragColor;
void main() {
    vec2 c = v_uv - vec2(0.5, 0.48);
    float d = length(c * vec2(1.4, 1.0));
    vec3 inner = vec3(0.11, 0.13, 0.21);
    vec3 outer = vec3(0.04, 0.05, 0.08);
    vec3 col = mix(inner, outer, smoothstep(0.0, 0.95, d));
    fragColor = vec4(col, 1.0);
}
)";

static fs::path getCacheDir() {
    const char* xdg = std::getenv("XDG_CACHE_HOME");
    if (xdg && *xdg) return fs::path(xdg) / "hyprcube3d";
    const char* home = std::getenv("HOME");
    return fs::path(home ? home : "/tmp") / ".cache" / "hyprcube3d";
}

static fs::path getPidFile() {
    const char* rt = std::getenv("XDG_RUNTIME_DIR");
    if (rt && *rt) return fs::path(rt) / "hyprcube3d.pid";
    return fs::temp_directory_path() / ("hyprcube3d-" + std::to_string(getuid()) + ".pid");
}

static std::string sanitizeKey(const std::string& id) {
    std::string out;
    for (char c : id) {
        if (std::isalnum((unsigned char)c) || c == '_' || c == '-') out.push_back(c);
        else out.push_back('_');
    }
    return out.empty() ? "0" : out;
}

static int findNearestFace(float yawDeg, int numFaces, float stepAngle) {
    if (numFaces <= 0) return 0;
    int   bestIdx  = 0;
    float bestDiff = 1e9f;
    for (int i = 0; i < numFaces; ++i) {
        float diff = std::fmod(yawDeg - i * stepAngle, 360.0f);
        if (diff > 180.0f) diff -= 360.0f;
        if (diff < -180.0f) diff += 360.0f;
        if (std::fabs(diff) < bestDiff) {
            bestDiff = std::fabs(diff);
            bestIdx  = i;
        }
    }
    return bestIdx;
}

int main(int argc, char** argv) {
    bool forceStandalone = false;
    bool captureOnly     = false;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--standalone") forceStandalone = true;
        else if (arg == "--capture-only") captureOnly = true;
        else if (arg == "--help" || arg == "-h") {
            std::cout << "hyprcube3d — Universal Linux 3D Desktop Cube\n"
                      << "Usage: hyprcube3d [--standalone] [--capture-only]\n"
                      << "Controls: Left-drag rotate | Scroll / Arrows spin | Click / Enter select | Right-click / Esc close\n";
            return 0;
        }
    }

    WMBackend backend = detectBackend();

    // If native Hyprland plugin is loaded, delegate directly to it for zero-latency native compositor rendering
    if (!forceStandalone && !captureOnly && backend == WMBackend::Hyprland) {
        std::string plugins = runCmd("hyprctl plugins list 2>/dev/null");
        if (plugins.find("Plugin hyprcube3d") != std::string::npos) {
            runCmd("hyprctl dispatch hyprcube3d:cube toggle >/dev/null 2>&1");
            return 0;
        }
    }

    fs::path cacheDir = getCacheDir();

    // Optional --capture-only mode (useful for workspace-switch hooks to keep face thumbnails fresh)
    if (captureOnly) {
        auto workspaces = queryWorkspaces(backend);
        for (const auto& ws : workspaces) {
            if (ws.active) {
                ImageRGBA snap;
                if (captureScreen(snap))
                    savePPMFile(cacheDir / ("ws_" + sanitizeKey(ws.id) + ".ppm"), snap);
                break;
            }
        }
        return 0;
    }

    // Single-instance toggle: if already running, signal it to zoom in & close
    fs::path pidFile = getPidFile();
    {
        std::ifstream pf(pidFile);
        pid_t oldPid = 0;
        if (pf >> oldPid && oldPid > 1 && kill(oldPid, 0) == 0) {
            kill(oldPid, SIGUSR1);
            return 0;
        }
    }
    {
        std::ofstream pf(pidFile);
        pf << getpid() << "\n";
    }
    struct PidGuard {
        fs::path p;
        ~PidGuard() { std::error_code ec; fs::remove(p, ec); }
    } pidGuard{pidFile};

    std::signal(SIGUSR1, onSignalToggle);
    std::signal(SIGINT, onSignalToggle);
    std::signal(SIGTERM, onSignalToggle);

    // 1. Capture live screen BEFORE opening our fullscreen window!
    auto workspaces = queryWorkspaces(backend);
    int openedFace = 0;
    for (int i = 0; i < (int)workspaces.size(); ++i) {
        if (workspaces[i].active) {
            openedFace = i;
            break;
        }
    }

    ImageRGBA liveSnap;
    bool gotLiveSnap = captureScreen(liveSnap);
    if (gotLiveSnap && openedFace < (int)workspaces.size()) {
        savePPMFile(cacheDir / ("ws_" + sanitizeKey(workspaces[openedFace].id) + ".ppm"), liveSnap);
    }

    std::vector<ImageRGBA> faceImages(workspaces.size());
    for (int i = 0; i < (int)workspaces.size(); ++i) {
        if (i == openedFace && gotLiveSnap) {
            faceImages[i] = liveSnap;
            continue;
        }
        fs::path cached = cacheDir / ("ws_" + sanitizeKey(workspaces[i].id) + ".ppm");
        if (!loadPPMFile(cached, faceImages[i])) {
            faceImages[i] = renderWorkspaceCard(workspaces[i].label, workspaces[i].windowTitles);
        }
    }

    // 2. Initialize SDL2 + OpenGL (prefers Wayland on Wayland, X11 on X11)
    sdl::API s;
    if (!s.load()) {
        std::cerr << "[hyprcube3d] Could not load libSDL2-2.0.so.0.\n"
                  << "Install SDL2 runtime library:\n"
                  << "  Ubuntu/Debian: sudo apt install libsdl2-2.0-0\n"
                  << "  Arch Linux:    sudo pacman -S sdl2\n"
                  << "  Fedora:        sudo dnf install SDL2\n";
        return 1;
    }

    if (std::getenv("WAYLAND_DISPLAY"))
        s.SetHint("SDL_VIDEODRIVER", "wayland,x11");
    s.SetHint("SDL_VIDEO_MINIMIZE_ON_FOCUS_LOSS", "0");

    if (s.Init(sdl::INIT_VIDEO) != 0) {
        std::cerr << "[hyprcube3d] SDL_Init failed: " << s.GetError() << "\n";
        return 1;
    }

    bool isES = true;
    void* win = nullptr;
    void* ctx = nullptr;

    auto tryCreateContext = [&](bool es, int maj, int min) -> bool {
        s.GL_SetAttribute(sdl::GL_DOUBLEBUFFER, 1);
        s.GL_SetAttribute(sdl::GL_DEPTH_SIZE, 0);
        s.GL_SetAttribute(sdl::GL_CONTEXT_PROFILE, es ? sdl::GL_PROFILE_ES : sdl::GL_PROFILE_CORE);
        s.GL_SetAttribute(sdl::GL_CONTEXT_MAJOR, maj);
        s.GL_SetAttribute(sdl::GL_CONTEXT_MINOR, min);
        uint32_t flags = sdl::WINDOW_OPENGL | sdl::WINDOW_FULLSCREEN_DESKTOP |
                         sdl::WINDOW_BORDERLESS | sdl::WINDOW_ALWAYS_ON_TOP | sdl::WINDOW_ALLOW_HIGHDPI;
        win = s.CreateWindow("hyprcube3d", sdl::WINDOWPOS_UNDEFINED, sdl::WINDOWPOS_UNDEFINED, 1280, 720, flags);
        if (!win) return false;
        ctx = s.GL_CreateContext(win);
        if (!ctx) {
            s.DestroyWindow(win);
            win = nullptr;
            return false;
        }
        isES = es;
        return true;
    };

    if (!tryCreateContext(true, 3, 0) && !tryCreateContext(false, 3, 3)) {
        std::cerr << "[hyprcube3d] Failed to create OpenGL ES 3.0 or OpenGL 3.3 context: " << s.GetError() << "\n";
        s.Quit();
        return 1;
    }

    s.GL_SetSwapInterval(1);
    s.RaiseWindow(win);

    gl::API g;
    if (!g.load(s)) {
        std::cerr << "[hyprcube3d] Failed to resolve OpenGL functions.\n";
        s.GL_DeleteContext(ctx);
        s.DestroyWindow(win);
        s.Quit();
        return 1;
    }

    void* curHand = s.CreateSystemCursor(sdl::CURSOR_HAND);
    void* curMove = s.CreateSystemCursor(sdl::CURSOR_SIZEALL);
    if (curHand) s.SetCursor(curHand);

    // 3. Setup shaders, unit quad, and face textures
    gl::GLuint faceProg = compileProgram(g, isES, FACE_VS_BODY, FACE_FS_BODY);
    gl::GLuint bgProg   = compileProgram(g, isES, BG_VS_BODY, BG_FS_BODY);

    // ImageRGBA is top-to-bottom: top vertex (+0.5) maps to v=0.0, bottom (-0.5) maps to v=1.0
    const float verts[] = {
        -0.5f,  0.5f, 0.0f, 0.0f,
        -0.5f, -0.5f, 0.0f, 1.0f,
         0.5f, -0.5f, 1.0f, 1.0f,
        -0.5f,  0.5f, 0.0f, 0.0f,
         0.5f, -0.5f, 1.0f, 1.0f,
         0.5f,  0.5f, 1.0f, 0.0f,
    };

    gl::GLuint vao = 0, vbo = 0;
    g.GenVertexArrays(1, &vao);
    g.GenBuffers(1, &vbo);
    g.BindVertexArray(vao);
    g.BindBuffer(gl::ARRAY_BUFFER, vbo);
    g.BufferData(gl::ARRAY_BUFFER, sizeof(verts), verts, gl::STATIC_DRAW);
    g.EnableVertexAttribArray(0);
    g.VertexAttribPointer(0, 2, gl::FLOAT, 0, 4 * sizeof(float), (void*)0);
    g.EnableVertexAttribArray(1);
    g.VertexAttribPointer(1, 2, gl::FLOAT, 0, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    g.BindVertexArray(0);

    int numFaces = (int)faceImages.size();
    std::vector<gl::GLuint> textures(numFaces, 0);
    g.GenTextures(numFaces, textures.data());
    g.PixelStorei(gl::UNPACK_ALIGNMENT, 1);
    for (int i = 0; i < numFaces; ++i) {
        g.BindTexture(gl::TEXTURE_2D, textures[i]);
        g.TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MIN_FILTER, gl::LINEAR);
        g.TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MAG_FILTER, gl::LINEAR);
        g.TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_S, gl::CLAMP_TO_EDGE);
        g.TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_T, gl::CLAMP_TO_EDGE);
        g.TexImage2D(gl::TEXTURE_2D, 0, gl::RGBA, faceImages[i].width, faceImages[i].height,
                     0, gl::RGBA, gl::UNSIGNED_BYTE, faceImages[i].pixels.data());
    }

    // 4. Cube state & smooth animation loop
    int   polySides = std::max(4, numFaces); // <=4: cube; 5: pentagon; 6: hexagon; N: N-gon
    float stepAngle = 360.0f / (float)polySides;

    float zoom      = 0.0f;
    float zoomGoal  = 1.0f;
    float yaw       = openedFace * stepAngle;
    float yawGoal   = yaw + (numFaces > 1 ? 18.0f : 0.0f);
    float pitch     = 0.0f;
    float pitchGoal = 10.0f;

    bool closing      = false;
    bool cancelSwitch = false;
    int  selectedFace = openedFace;

    bool  dragging   = false;
    bool  dragMoved  = false;
    int   dragStartX = 0, dragStartY = 0;

    auto spinStep = [&](int deltaFaces) {
        if (closing || numFaces <= 1) return;
        int   cur    = findNearestFace(yawGoal, numFaces, stepAngle);
        int   next   = (cur + deltaFaces + numFaces) % numFaces;
        float diff   = std::fmod(next * stepAngle - yawGoal, 360.0f);
        if (diff > 180.0f) diff -= 360.0f;
        if (diff < -180.0f) diff += 360.0f;
        yawGoal += diff;
    };

    auto beginClose = [&](bool cancel) {
        if (closing) return;
        closing      = true;
        cancelSwitch = cancel;
        dragging     = false;
        selectedFace = cancel ? openedFace : findNearestFace(yaw, numFaces, stepAngle);
        float diff   = std::fmod(selectedFace * stepAngle - yaw, 360.0f);
        if (diff > 180.0f) diff -= 360.0f;
        if (diff < -180.0f) diff += 360.0f;
        yawGoal   = yaw + diff;
        pitchGoal = 0.0f;
        zoomGoal  = 0.0f;
    };

    gl::GLint locMVP   = g.GetUniformLocation(faceProg, "u_mvp");
    gl::GLint locTex   = g.GetUniformLocation(faceProg, "u_tex");
    gl::GLint locShade = g.GetUniformLocation(faceProg, "u_shade");
    gl::GLint locZoom  = g.GetUniformLocation(faceProg, "u_zoom");
    gl::GLint locFront = g.GetUniformLocation(faceProg, "u_isFront");

    uint32_t lastTicks = s.GetTicks();
    bool running = true;

    while (running) {
        if (g_toggleCloseRequested) beginClose(false);

        sdl::Event ev{};
        while (s.PollEvent(&ev)) {
            uint32_t t = ev.type();
            if (t == sdl::EV_QUIT) {
                running = false;
            } else if (t == sdl::EV_KEYDOWN) {
                int32_t sym = ev.keySym();
                if (sym == sdl::KEY_ESCAPE) beginClose(true);
                else if (sym == sdl::KEY_RETURN || sym == sdl::KEY_SPACE) beginClose(false);
                else if (sym == sdl::KEY_RIGHT) spinStep(1);
                else if (sym == sdl::KEY_LEFT)  spinStep(-1);
            } else if (t == sdl::EV_MOUSEBUTTONDOWN && !closing) {
                if (ev.button() == 3) { // Right click
                    beginClose(false);
                } else if (ev.button() == 1) {
                    dragging   = true;
                    dragMoved  = false;
                    dragStartX = ev.buttonX();
                    dragStartY = ev.buttonY();
                    if (curMove) s.SetCursor(curMove);
                }
            } else if (t == sdl::EV_MOUSEBUTTONUP && !closing) {
                if (ev.button() == 1 && dragging) {
                    dragging = false;
                    if (curHand) s.SetCursor(curHand);
                    if (!dragMoved) beginClose(false);
                }
            } else if (t == sdl::EV_MOUSEMOTION && dragging && !closing) {
                int dx = ev.motionX() - dragStartX;
                int dy = ev.motionY() - dragStartY;
                if (dx * dx + dy * dy > 64) dragMoved = true;
                yaw   -= (float)ev.motionXRel() * 0.28f;
                pitch  = std::clamp(pitch + (float)ev.motionYRel() * 0.20f, -34.0f, 34.0f);
                yawGoal   = yaw;
                pitchGoal = pitch;
            } else if (t == sdl::EV_MOUSEWHEEL && !closing) {
                if (ev.wheelY() < 0 || ev.wheelX() > 0) spinStep(1);
                else if (ev.wheelY() > 0 || ev.wheelX() < 0) spinStep(-1);
            }
        }

        uint32_t now = s.GetTicks();
        float dt = std::clamp((now - lastTicks) / 1000.0f, 0.001f, 0.05f);
        lastTicks = now;

        float k = 1.0f - std::exp(-13.0f * dt);
        zoom  += (zoomGoal - zoom) * k;
        if (!dragging) {
            yaw   += (yawGoal - yaw) * k;
            pitch += (pitchGoal - pitch) * k;
        }

        if (closing && std::fabs(zoom) < 0.012f && std::fabs(yawGoal - yaw) < 0.4f) {
            running = false;
            break;
        }

        int w = 1280, h = 720;
        s.GL_GetDrawableSize(win, &w, &h);
        if (w < 1) w = 1;
        if (h < 1) h = 1;

        g.Viewport(0, 0, w, h);
        g.Disable(gl::DEPTH_TEST);
        g.Disable(gl::CULL_FACE);
        g.Enable(gl::BLEND);
        g.BlendFunc(gl::SRC_ALPHA, gl::ONE_MINUS_SRC_ALPHA);

        // Background radial gradient
        g.UseProgram(bgProg);
        g.BindVertexArray(vao);
        g.DrawArrays(gl::TRIANGLES, 0, 6);

        // 3D perspective camera (matches native plugin geometry)
        float aspect   = (float)w / (float)h;
        float faceW    = 2.0f * aspect;
        float faceH    = 2.0f;
        float radius   = (faceW * 0.5f) / std::tan(math3d::PI / (float)polySides);
        float fovY     = math3d::deg2rad(46.0f);
        float distFlat = radius + 1.0f / std::tan(fovY * 0.5f);
        float z        = std::clamp(zoom, 0.0f, 1.2f);
        float camDist  = distFlat + z * (faceW * 0.25f);

        math3d::Mat4 proj = math3d::Mat4::perspective(fovY, aspect, 0.1f, 80.0f);
        math3d::Mat4 view = math3d::Mat4::translate(0.0f, 0.0f, -camDist) *
                            math3d::Mat4::rotateX(math3d::deg2rad(pitch)) *
                            math3d::Mat4::rotateY(math3d::deg2rad(-yaw));

        int frontIdx = findNearestFace(yaw, numFaces, stepAngle);

        struct DrawItem { int idx; float depthZ; float shade; math3d::Mat4 mvp; };
        std::vector<DrawItem> items;
        items.reserve(numFaces);

        for (int i = 0; i < numFaces; ++i) {
            float ang = math3d::deg2rad(i * stepAngle);
            math3d::Mat4 model = math3d::Mat4::rotateY(ang) *
                                 math3d::Mat4::translate(0.0f, 0.0f, radius) *
                                 math3d::Mat4::scale(faceW, faceH, 1.0f);
            math3d::Mat4 mv = view * model;
            math3d::Vec3 centerView = math3d::transformPoint(mv, {0.0f, 0.0f, 0.0f});
            math3d::Vec3 normalView = math3d::transformDir(view * math3d::Mat4::rotateY(ang), {0.0f, 0.0f, 1.0f});
            float nlen  = std::sqrt(normalView.x * normalView.x + normalView.y * normalView.y + normalView.z * normalView.z);
            float ndotv = nlen > 1e-5f ? std::clamp(normalView.z / nlen, 0.0f, 1.0f) : 1.0f;
            float shade = 0.42f + 0.58f * ndotv;
            items.push_back({i, centerView.z, shade, proj * mv});
        }

        std::sort(items.begin(), items.end(), [](const DrawItem& a, const DrawItem& b) {
            return a.depthZ < b.depthZ;
        });

        g.UseProgram(faceProg);
        g.ActiveTexture(gl::TEXTURE0);
        g.Uniform1i(locTex, 0);
        g.Uniform1f(locZoom, z);

        for (const auto& it : items) {
            g.BindTexture(gl::TEXTURE_2D, textures[it.idx]);
            g.UniformMatrix4fv(locMVP, 1, 0, it.mvp.m);
            g.Uniform1f(locShade, it.shade);
            g.Uniform1f(locFront, it.idx == frontIdx ? 1.0f : 0.0f);
            g.DrawArrays(gl::TRIANGLES, 0, 6);
        }

        s.GL_SwapWindow(win);
        s.Delay(4);
    }

    // Cleanup GL & SDL before switching workspace
    g.DeleteTextures(numFaces, textures.data());
    g.DeleteBuffers(1, &vbo);
    g.DeleteVertexArrays(1, &vao);
    g.DeleteProgram(faceProg);
    g.DeleteProgram(bgProg);
    if (curHand) s.FreeCursor(curHand);
    if (curMove) s.FreeCursor(curMove);
    s.GL_DeleteContext(ctx);
    s.DestroyWindow(win);
    s.Quit();

    // Switch workspace if user selected a different face
    if (!cancelSwitch && selectedFace >= 0 && selectedFace < (int)workspaces.size() && selectedFace != openedFace) {
        switchWorkspace(backend, workspaces[selectedFace]);
    }

    return 0;
}
