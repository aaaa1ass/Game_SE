#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <GL/glew.h>
#include "PortableFont.h"
#ifdef _WIN32
#include <windows.h>
#endif
#include <algorithm>
#include <cstdio>
#include <map>
#include <string>
#include <vector>
#include "ModelCache.h"
#include "RenderQueue.h"
#include "RenderFrame.h"
#include "PerformanceLog.h"
#include "ShaderDiagnostics.h"

namespace render
{
inline GLuint UploadTexture(int w, int h, const unsigned char* pixels, bool repeat = false)
{
    perf::Count(perf::Counter::TextureUploadBytes, size_t(w) * h * 4);
    GLuint id = 0;
    glGenTextures(1, &id);
    perf::Count(perf::Counter::TextureBinds);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    perf::Count(perf::Counter::TextureBinds);
    glBindTexture(GL_TEXTURE_2D, 0);
    return id;
}

inline bool HasFramebuffer()
{
    if (GLEW_VERSION_3_0 || GLEW_ARB_framebuffer_object)
    {
        return true;
    }
    if (GLEW_EXT_framebuffer_object)
    {
        // macOS legacy contexts may expose only the EXT entry points.
        glGenFramebuffers = glGenFramebuffersEXT;
        glBindFramebuffer = glBindFramebufferEXT;
        glFramebufferTexture2D = glFramebufferTexture2DEXT;
        glCheckFramebufferStatus = glCheckFramebufferStatusEXT;
        glDeleteFramebuffers = glDeleteFramebuffersEXT;
        return true;
    }
    return false;
}

inline GLuint LoadModelTexture(const std::string& key, int width, int height, bool repeat = false)
{
    perf::Scope profile(perf::Timer::ModelLoad);
    std::vector<unsigned char> pixels;
    if (!ModelCache::Read(key, width, height, pixels))
    {
        perf::Count(perf::Counter::ModelDiskMisses);
        return 0;
    }
    perf::Count(perf::Counter::ModelDiskHits);
    return UploadTexture(width, height, pixels.data(), repeat);
}

inline void SaveModelTexture(const std::string& key, GLuint texture, int width, int height)
{
    perf::Scope profile(perf::Timer::ModelWrite);
    std::vector<unsigned char> pixels(size_t(width) * height * 4);
    GLint previous = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
    perf::Count(perf::Counter::TextureBinds);
    glBindTexture(GL_TEXTURE_2D, texture);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    perf::Count(perf::Counter::TextureBinds);
    glBindTexture(GL_TEXTURE_2D, previous);
    if (!ModelCache::Write(key, width, height, pixels))
    {
        perf::Count(perf::Counter::CacheWriteFailures);
        std::fprintf(stderr, "Model cache write failed: %s\n", key.c_str());
    }
}

// Cache complete UI lines. Use the original GDI rasterizer when Malgun Gothic is available.
class KoreanText
{
    struct Label
    {
        GLuint texture = 0;
        int w = 0, h = 0;
        std::uint64_t lastUsed = 0;
    };

    std::uint64_t useSerial = 0;
    PortableFont fallback;
#ifdef _WIN32
    HDC dc = nullptr;
    // Avoid SDK macros such as `small` (defined as char by rpcndr.h).
    HFONT bodyFont = nullptr, headingFont = nullptr;
#endif
    std::map<std::pair<std::wstring, bool>, Label> labels;

public:
    bool Initialize()
    {
#ifdef _WIN32
        dc = CreateCompatibleDC(nullptr);
        bodyFont = CreateFontW(-17,
                               0,
                               0,
                               0,
                               FW_NORMAL,
                               FALSE,
                               FALSE,
                               FALSE,
                               DEFAULT_CHARSET,
                               OUT_DEFAULT_PRECIS,
                               CLIP_DEFAULT_PRECIS,
                               ANTIALIASED_QUALITY,
                               DEFAULT_PITCH,
                               L"Malgun Gothic");
        headingFont = CreateFontW(-22,
                                  0,
                                  0,
                                  0,
                                  FW_MEDIUM,
                                  FALSE,
                                  FALSE,
                                  FALSE,
                                  DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS,
                                  CLIP_DEFAULT_PRECIS,
                                  ANTIALIASED_QUALITY,
                                  DEFAULT_PITCH,
                                  L"Malgun Gothic");
        if (dc && bodyFont && headingFont)
        {
            const auto hasMalgun = [this](HFONT font)
            {
                HGDIOBJ oldFont = SelectObject(dc, font);
                wchar_t face[LF_FACESIZE]{};
                GetTextFaceW(dc, LF_FACESIZE, face);
                WORD glyphs[2]{};
                DWORD count = GetGlyphIndicesW(dc, L"한글", 2, glyphs, GGI_MARK_NONEXISTING_GLYPHS);
                SelectObject(dc, oldFont);
                return (std::wstring(face) == L"Malgun Gothic"
                        || std::wstring(face) == L"맑은 고딕")
                       && count == 2 && glyphs[0] != 0xffff && glyphs[1] != 0xffff;
            };
            if (hasMalgun(bodyFont) && hasMalgun(headingFont))
            {
                return true;
            }
        }
        Shutdown();
#endif
        if (fallback.Initialize())
        {
            std::fprintf(stderr, "Korean font: bundled Noto Sans KR\n");
            return true;
        }
        std::fprintf(stderr, "Korean font unavailable: resource/fonts/NotoSansKR.ttf\n");
        return false;
    }

    void Shutdown()
    {
        for (auto& label : labels)
        {
            glDeleteTextures(1, &label.second.texture);
        }
        labels.clear();
        fallback.Shutdown();
#ifdef _WIN32
        if (dc)
        {
            DeleteDC(dc);
        }
        dc = nullptr;
        if (bodyFont)
        {
            DeleteObject(bodyFont);
        }
        bodyFont = nullptr;
        if (headingFont)
        {
            DeleteObject(headingFont);
        }
        headingFont = nullptr;
#endif
    }

    void Draw(float x, float baseline, const std::wstring& text, bool big, float maxWidth)
    {
        if (text.empty() || maxWidth <= 0)
        {
            return;
        }
        auto key = std::make_pair(text, big);
        auto found = labels.find(key);
        if (found == labels.end())
        {
            perf::Count(perf::Counter::FontMisses);
            perf::Scope rasterProfile(perf::Timer::FontRaster);
            // Evict one least-recently-used line, retaining frequently drawn HUD strings.
            if (labels.size() >= 192)
            {
                auto oldest = std::min_element(labels.begin(),
                                               labels.end(),
                                               [](const auto& a, const auto& b)
                                               {
                                                   return a.second.lastUsed < b.second.lastUsed;
                                               });
                glDeleteTextures(1, &oldest->second.texture);
                labels.erase(oldest);
                perf::Count(perf::Counter::FontEvictions);
            }
            Label label;
#ifdef _WIN32
            if (dc)
            {
                HGDIOBJ oldFont = SelectObject(dc, big ? headingFont : bodyFont);
                SIZE size{};
                GetTextExtentPoint32W(dc, text.c_str(), int(text.size()), &size);
                label.w = size.cx + 6;
                label.h = size.cy + 6;
                BITMAPINFO info{};
                info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                info.bmiHeader.biWidth = label.w;
                info.bmiHeader.biHeight = -label.h;
                info.bmiHeader.biPlanes = 1;
                info.bmiHeader.biBitCount = 32;
                info.bmiHeader.biCompression = BI_RGB;
                void* bits = nullptr;
                HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
                if (!bitmap || !bits)
                {
                    if (bitmap)
                    {
                        DeleteObject(bitmap);
                    }
                    SelectObject(dc, oldFont);
                    return;
                }
                HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
                PatBlt(dc, 0, 0, label.w, label.h, BLACKNESS);
                SetTextColor(dc, RGB(255, 255, 255));
                SetBkMode(dc, TRANSPARENT);
                TextOutW(dc, 3, 3, text.c_str(), int(text.size()));
                GdiFlush();
                std::vector<unsigned char> rgba(label.w * label.h * 4);
                const unsigned char* src = static_cast<unsigned char*>(bits);
                for (int i = 0; i < label.w * label.h; ++i)
                {
                    rgba[i * 4] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = 255;
                    rgba[i * 4 + 3] =
                        (std::max)(src[i * 4], (std::max)(src[i * 4 + 1], src[i * 4 + 2]));
                }
                label.texture = UploadTexture(label.w, label.h, rgba.data());
                SelectObject(dc, oldBitmap);
                SelectObject(dc, oldFont);
                DeleteObject(bitmap);
            }
            else
#endif
            {
                std::vector<unsigned char> rgba;
                if (!fallback.Rasterize(text, big, label.w, label.h, rgba))
                {
                    return;
                }
                label.texture = UploadTexture(label.w, label.h, rgba.data());
            }
            found = labels.emplace(key, label).first;
        }
        else
        {
            perf::Count(perf::Counter::FontHits);
        }
        found->second.lastUsed = ++useSerial;
        const Label& l = found->second;
        float scale = (std::min)(1.f, maxWidth / l.w);
        float w = l.w * scale, h = l.h * scale;
        float y = baseline - h + 5;
        glEnable(GL_TEXTURE_2D);
        perf::Count(perf::Counter::TextureBinds);
        glBindTexture(GL_TEXTURE_2D, l.texture);
        perf::Count(perf::Counter::Draws);
        perf::Count(perf::Counter::LogicalDraws);
        glBegin(GL_QUADS);
        glTexCoord2f(0, 0);
        glVertex2f(x, y);
        glTexCoord2f(1, 0);
        glVertex2f(x + w, y);
        glTexCoord2f(1, 1);
        glVertex2f(x + w, y + h);
        glTexCoord2f(0, 1);
        glVertex2f(x, y + h);
        glEnd();
        perf::Count(perf::Counter::TextureBinds);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);
    }
};

class Materials
{
    GLuint textures[5]{};

public:
    void Initialize()
    {
        const int size = 128;
        for (int m = 0; m < 5; ++m)
        {
            const std::string cacheKey = "material_" + std::to_string(m);
            textures[m] = LoadModelTexture(cacheKey, size, size, true);
            if (textures[m])
            {
                continue;
            }
            std::vector<unsigned char> data(size * size * 4);
            unsigned seed = 1973 + m * 103;
            for (int y = 0; y < size; ++y)
            {
                for (int x = 0; x < size; ++x)
                {
                    seed = seed * 1664525u + 1013904223u;
                    int n = int((seed >> 24) & 31) - 15;
                    int value = 190 + n;
                    if (m == 0)
                    { // Cast concrete panels, aggregate and water streaks.
                        if (x % 64 < 2 || y % 64 < 2)
                        {
                            value -= 38;
                        }
                        if ((x * 19 % 71) < 4)
                        {
                            value -= 20 * (y % 64) / 64;
                        }
                    }
                    else if (m == 1)
                    {
                        int shift = (y / 16) % 2 * 16;
                        if (y % 16 < 2 || (x + shift) % 32 < 2)
                        {
                            value -= 62;
                        }
                        else
                        {
                            value += ((x + shift) / 32 + y / 16) % 3 * 8;
                        }
                    }
                    else if (m == 2)
                    {
                        value = 174 + n * 2;
                        if ((seed & 255) < 4)
                        {
                            value += 32;
                        }
                        if ((x + y * 3) % 101 == 0)
                        {
                            value -= 30;
                        }
                    }
                    else if (m == 3)
                    {
                        if (x % 32 < 2 || y % 32 < 2)
                        {
                            value -= 64;
                        }
                        if (x % 32 == 3 || y % 32 == 3)
                        {
                            value += 20;
                        }
                    }
                    else
                    {
                        if (x % 16 < 2)
                        {
                            value -= 46;
                        }
                        if (y % 64 < 2)
                        {
                            value -= 20;
                        }
                    }
                    value = (std::max)(0, (std::min)(255, value));
                    int at = (y * size + x) * 4;
                    data[at] = static_cast<unsigned char>(value);
                    data[at + 1] = static_cast<unsigned char>(m == 1 ? value * 93 / 100 : value);
                    data[at + 2] = static_cast<unsigned char>(m == 1 ? value * 85 / 100 : value);
                    data[at + 3] = 255;
                }
            }
            textures[m] = UploadTexture(size, size, data.data(), true);
            ModelCache::Write(cacheKey, size, size, data);
        }
    }

    GLuint Get(Material material) const
    {
        return textures[static_cast<int>(material)];
    }

    void Shutdown()
    {
        glDeleteTextures(5, textures);
        std::fill(textures, textures + 5, 0);
    }
};

// Offscreen scene -> antialias/soft bloom -> color grade/vignette/grain -> unprocessed UI.
class PostProcess
{
    GLuint frame = 0, color = 0, program = 0;
    GLint sceneLocation = -1, pixelLocation = -1, timeLocation = -1;

    static GLuint Shader(GLenum type, const char* source)
    {
        GLuint shader = glCreateShader(type);
        if (!shader)
        {
            ShaderDiagnostic(0, false, false, "post_process", "create", source);
            return 0;
        }
        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);
        GLint ok = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        ShaderDiagnostic(shader,
                         false,
                         ok != 0,
                         "post_process",
                         type == GL_VERTEX_SHADER ? "vertex" : "fragment",
                         source);
        if (!ok)
        {
            char log[2048]{};
            glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
            std::fprintf(stderr, "Post-process shader: %s\n", log);
            glDeleteShader(shader);
            return 0;
        }
        return shader;
    }

public:
    static int Width()
    {
        return 1600;
    }

    static int Height()
    {
        return 1000;
    }

    bool Enabled() const
    {
        return frame && program;
    }

    void Initialize()
    {
        if (!HasFramebuffer())
        {
            std::fprintf(stderr, "Framebuffer unavailable; using direct rendering.\n");
            return;
        }
        const char* vs = R"GLSL(#version 120
varying vec2 uv;

void main()
{
    gl_Position = ftransform();
    uv = gl_MultiTexCoord0.xy;
}
)GLSL";
        const char* fs = R"GLSL(#version 120
uniform sampler2D scene;
uniform vec2 pixel;
uniform float time;
varying vec2 uv;

float luma(vec3 c)
{
    return dot(c, vec3(0.299, 0.587, 0.114));
}

void main()
{
    vec3 c = texture2D(scene, uv).rgb;
    vec3 n = texture2D(scene, uv + vec2(0.0, pixel.y)).rgb;
    vec3 s = texture2D(scene, uv - vec2(0.0, pixel.y)).rgb;
    vec3 e = texture2D(scene, uv + vec2(pixel.x, 0.0)).rgb;
    vec3 w = texture2D(scene, uv - vec2(pixel.x, 0.0)).rgb;

    float hi = max(luma(c), max(max(luma(n), luma(s)), max(luma(e), luma(w))));
    float lo = min(luma(c), min(min(luma(n), luma(s)), min(luma(e), luma(w))));
    c = mix(c, (n + s + e + w + c * 4.0) / 8.0, smoothstep(0.07, 0.25, hi - lo) * 0.55);

    vec3 glow = vec3(0.0);
    for (int i = 0; i < 8; i++)
    {
        float a = float(i) * 0.78539816;
        vec3 t = texture2D(scene, uv + vec2(cos(a), sin(a)) * pixel * 5.0).rgb;
        glow += max(t - vec3(0.48), vec3(0.0));
    }

    c += glow * 0.055;
    c = mix(vec3(luma(c)), c, 0.82);
    c = c * vec3(0.94, 1.015, 1.07) + vec3(0.005, 0.009, 0.012);
    c = (c - 0.35) * 1.055 + 0.35;

    vec2 p = uv * 2.0 - 1.0;
    c *= 1.0 - 0.23 * smoothstep(0.25, 1.7, dot(p, p));

    float grain = fract(
        sin(dot(gl_FragCoord.xy + floor(time * 12.0), vec2(12.9898, 78.233))) * 43758.5453);
    gl_FragColor = vec4(clamp(c + (grain - 0.5) * 0.009, 0.0, 1.0), 1.0);
}
)GLSL";
        GLuint v = Shader(GL_VERTEX_SHADER, vs), f = Shader(GL_FRAGMENT_SHADER, fs);
        if (!v || !f)
        {
            if (v)
            {
                glDeleteShader(v);
            }
            if (f)
            {
                glDeleteShader(f);
            }
            return;
        }
        program = glCreateProgram();
        if (!program)
        {
            ShaderDiagnostic(0, true, false, "post_process", "create_program");
            glDeleteShader(v);
            glDeleteShader(f);
            return;
        }
        glAttachShader(program, v);
        glAttachShader(program, f);
        glLinkProgram(program);
        glDeleteShader(v);
        glDeleteShader(f);
        GLint ok = 0;
        glGetProgramiv(program, GL_LINK_STATUS, &ok);
        ShaderDiagnostic(program, true, ok != 0, "post_process", "link");
        if (!ok)
        {
            Shutdown();
            return;
        }
        sceneLocation = glGetUniformLocation(program, "scene");
        pixelLocation = glGetUniformLocation(program, "pixel");
        timeLocation = glGetUniformLocation(program, "time");
        color = UploadTexture(Width(), Height(), nullptr);
        glGenFramebuffers(1, &frame);
        glBindFramebuffer(GL_FRAMEBUFFER, frame);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
        bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (!complete)
        {
            std::fprintf(stderr, "Scene framebuffer incomplete; using direct rendering.\n");
            Shutdown();
        }
    }

    void Begin()
    {
        if (!Enabled())
        {
            return;
        }
        glBindFramebuffer(GL_FRAMEBUFFER, frame);
        glViewport(0, 0, Width(), Height());
        glClear(GL_COLOR_BUFFER_BIT);
    }

    void Present(int x, int y, int w, int h, float time)
    {
        perf::Scope profile(perf::Timer::Postprocess);
        if (!Enabled())
        {
            return;
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(x, y, w, h);
        glDisable(GL_BLEND);
        glEnable(GL_TEXTURE_2D);
        glActiveTexture(GL_TEXTURE0);
        perf::Count(perf::Counter::TextureBinds);
        glBindTexture(GL_TEXTURE_2D, color);
        perf::Count(perf::Counter::ShaderBinds);
        glUseProgram(program);
        glUniform1i(sceneLocation, 0);
        glUniform2f(pixelLocation, 1.f / Width(), 1.f / Height());
        glUniform1f(timeLocation, time);
        glColor4f(1, 1, 1, 1);
        perf::Count(perf::Counter::Draws);
        perf::Count(perf::Counter::LogicalDraws);
        glBegin(GL_QUADS);
        glTexCoord2f(0, 1);
        glVertex2f(0, 0);
        glTexCoord2f(1, 1);
        glVertex2f(1280, 0);
        glTexCoord2f(1, 0);
        glVertex2f(1280, 800);
        glTexCoord2f(0, 0);
        glVertex2f(0, 800);
        glEnd();
        perf::Count(perf::Counter::ShaderBinds);
        glUseProgram(0);
        perf::Count(perf::Counter::TextureBinds);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }

    void Shutdown()
    {
        if (frame)
        {
            glDeleteFramebuffers(1, &frame);
        }
        if (color)
        {
            glDeleteTextures(1, &color);
        }
        if (program)
        {
            glDeleteProgram(program);
        }
        frame = color = program = 0;
    }
};
} // namespace render
