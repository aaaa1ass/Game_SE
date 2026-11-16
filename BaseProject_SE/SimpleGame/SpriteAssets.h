#pragma once
#include "RenderResources.h"
#include <cstring>

namespace render
{
// Authored asset IO belongs to the backend, never to the game/presentation API.
inline GLuint LoadAuthoredSprite(const std::string& relative, int width, int height)
{
    perf::Scope profile(perf::Timer::AuthoredSpriteLoad);
    if (relative.empty() || relative.find("..") != std::string::npos
        || relative.find(':') != std::string::npos || relative.front() == '/'
        || relative.find('\\') != std::string::npos)
    {
        return 0;
    }
    auto* file = platform::OpenResource(platform::fs::u8path(relative));
    if (!file)
    {
        perf::Count(perf::Counter::AuthoredSpriteFailures);
        std::fprintf(stderr, "Authored sprite missing: %s\n", relative.c_str());
        return 0;
    }
    char magic[8];
    std::uint32_t header[4]{};
    bool valid = fread(magic, 1, 8, file) == 8 && fread(header, sizeof(std::uint32_t), 4, file) == 4
                 && std::memcmp(magic, "GSESPR01", 8) == 0 && width > 0 && height > 0
                 && width <= 4096 && height <= 4096 && header[0] == unsigned(width)
                 && header[1] == unsigned(height) && header[2] == size_t(width) * height * 4;
    std::vector<unsigned char> pixels;
    if (valid)
    {
        pixels.resize(header[2]);
        valid = fread(pixels.data(), 1, pixels.size(), file) == pixels.size() && fgetc(file) == EOF;
    }
    fclose(file);
    std::uint32_t checksum = 2166136261u;
    for (auto value : pixels)
    {
        checksum = (checksum ^ value) * 16777619u;
    }
    if (!valid || checksum != header[3])
    {
        perf::Count(perf::Counter::AuthoredSpriteFailures);
        std::fprintf(stderr, "Authored sprite invalid: %s\n", relative.c_str());
        return 0;
    }
    perf::Count(perf::Counter::AuthoredSpriteLoads);
    return UploadTexture(width, height, pixels.data());
}
} // namespace render
