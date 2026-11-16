#pragma once

#include "PlatformIO.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

namespace render
{
// Only called on a text-cache miss; the renderer keeps its existing label textures.
class PortableFont
{
    std::vector<unsigned char> bytes;
    stbtt_fontinfo font{};

public:
    bool Initialize()
    {
        auto* file = platform::OpenResource("fonts/NotoSansKR.ttf");
        if (!file)
        {
            return false;
        }
        long size = -1;
        if (std::fseek(file, 0, SEEK_END) == 0)
        {
            size = std::ftell(file);
        }
        bool ok = size >= 12 && size <= 32 * 1024 * 1024 && std::fseek(file, 0, SEEK_SET) == 0;
        if (ok)
        {
            bytes.resize(static_cast<size_t>(size));
            ok = std::fread(bytes.data(), 1, bytes.size(), file) == bytes.size();
        }
        std::fclose(file);
        if (!ok || !stbtt_InitFont(&font, bytes.data(), 0) || !stbtt_FindGlyphIndex(&font, 0xAC00))
        {
            Shutdown();
            return false;
        }
        return true;
    }

    void Shutdown()
    {
        font = {};
        bytes.clear();
    }

    bool Rasterize(const std::wstring& text,
                   bool big,
                   int& width,
                   int& height,
                   std::vector<unsigned char>& rgba) const
    {
        if (bytes.empty())
        {
            return false;
        }
        std::vector<int> codepoints;
        codepoints.reserve(text.size());
        for (size_t i = 0; i < text.size(); ++i)
        {
            int value = static_cast<int>(text[i]);
            if (value >= 0xD800 && value <= 0xDBFF && i + 1 < text.size())
            {
                int low = static_cast<int>(text[i + 1]);
                if (low >= 0xDC00 && low <= 0xDFFF)
                {
                    value = 0x10000 + ((value - 0xD800) << 10) + low - 0xDC00;
                    ++i;
                }
            }
            codepoints.push_back(value);
        }

        struct Glyph
        {
            int codepoint;
            int x, y, w, h;
        };

        std::vector<Glyph> glyphs;
        glyphs.reserve(codepoints.size());
        const float scale = stbtt_ScaleForMappingEmToPixels(&font, big ? 22.f : 17.f);
        int ascent = 0, descent = 0;
        stbtt_GetFontVMetrics(&font, &ascent, &descent, nullptr);
        int minX = 0, maxX = 0;
        int minY = -static_cast<int>(std::ceil(ascent * scale));
        int maxY = static_cast<int>(std::ceil(-descent * scale));
        float advance = 0;
        for (size_t i = 0; i < codepoints.size(); ++i)
        {
            const int codepoint = codepoints[i];
            int left = 0, top = 0, right = 0, bottom = 0, step = 0;
            stbtt_GetCodepointBitmapBox(&font,
                                        codepoint,
                                        scale,
                                        scale,
                                        &left,
                                        &top,
                                        &right,
                                        &bottom);
            int pen = static_cast<int>(std::round(advance));
            glyphs.push_back({codepoint, pen + left, top, right - left, bottom - top});
            minX = (std::min)(minX, pen + left);
            maxX = (std::max)(maxX, pen + right);
            minY = (std::min)(minY, top);
            maxY = (std::max)(maxY, bottom);
            stbtt_GetCodepointHMetrics(&font, codepoint, &step, nullptr);
            if (i + 1 < codepoints.size())
            {
                step += stbtt_GetCodepointKernAdvance(&font, codepoint, codepoints[i + 1]);
            }
            advance += step * scale;
        }
        maxX = (std::max)(maxX, static_cast<int>(std::ceil(advance)));
        width = maxX - minX + 6;
        height = maxY - minY + 6;
        if (width > 4096 || height > 512)
        {
            return false;
        }
        rgba.resize(size_t(width) * height * 4);
        for (size_t i = 0; i < rgba.size(); i += 4)
        {
            rgba[i] = rgba[i + 1] = rgba[i + 2] = 255;
            rgba[i + 3] = 0;
        }
        std::vector<unsigned char> coverage;
        for (const auto& glyph : glyphs)
        {
            if (glyph.w == 0 || glyph.h == 0)
            {
                continue;
            }
            coverage.resize(size_t(glyph.w) * glyph.h);
            stbtt_MakeCodepointBitmap(&font,
                                      coverage.data(),
                                      glyph.w,
                                      glyph.h,
                                      glyph.w,
                                      scale,
                                      scale,
                                      glyph.codepoint);
            for (int y = 0; y < glyph.h; ++y)
            {
                for (int x = 0; x < glyph.w; ++x)
                {
                    auto& alpha =
                        rgba[(size_t(y + glyph.y - minY + 3) * width + x + glyph.x - minX + 3) * 4
                             + 3];
                    alpha = (std::max)(alpha, coverage[size_t(y) * glyph.w + x]);
                }
            }
        }
        return true;
    }
};
} // namespace render
