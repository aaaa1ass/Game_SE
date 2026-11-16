#pragma once
#include "PlatformIO.h"
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace render
{
// Versioned RGBA model cache, independent of the random map seed and working directory.
// No object layout, pointer, or GPU handle is serialized.
class ModelCache
{
    static platform::fs::path Path(const std::string& key)
    {
        for (char c : key)
        {
            if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') && c != '_')
            {
                return {};
            }
        }
        static const auto root = platform::DataDirectory("Models_v1");
        if (root.empty())
        {
            return {};
        }
        return root / (key + ".rgba");
    }

    static std::uint32_t Checksum(const std::vector<unsigned char>& bytes)
    {
        std::uint32_t hash = 2166136261u;
        for (unsigned char value : bytes)
        {
            hash = (hash ^ value) * 16777619u;
        }
        return hash;
    }

public:
    static bool
    Read(const std::string& key, int width, int height, std::vector<unsigned char>& bytes)
    {
        auto path = Path(key);
        if (path.empty() || width <= 0 || height <= 0 || width > 2048 || height > 2048)
        {
            return false;
        }
        auto* file = platform::Open(path);
        if (!file)
        {
            return false;
        }
        std::uint32_t header[6]{};
        size_t size = size_t(width) * height * 4;
        bool valid = fread(header, sizeof(header), 1, file) == 1 && header[0] == 0x47414D45
                     && header[1] == 1 && header[2] == unsigned(width)
                     && header[3] == unsigned(height) && header[4] == size;
        if (valid)
        {
            bytes.resize(size);
            valid = fread(bytes.data(), 1, size, file) == size && fgetc(file) == EOF
                    && Checksum(bytes) == header[5];
        }
        fclose(file);
        if (!valid)
        {
            bytes.clear();
        }
        return valid;
    }

    static bool
    Write(const std::string& key, int width, int height, const std::vector<unsigned char>& bytes)
    {
        if (width <= 0 || height <= 0 || width > 2048 || height > 2048
            || bytes.size() != size_t(width) * height * 4)
        {
            return false;
        }
        auto path = Path(key);
        if (path.empty())
        {
            return false;
        }
        auto temporary = path;
        temporary += "." + std::to_string(platform::ProcessId()) + ".tmp";
        auto* file = platform::Open(temporary, true);
        if (!file)
        {
            return false;
        }
        const std::uint32_t header[] = {0x47414D45,
                                        1,
                                        unsigned(width),
                                        unsigned(height),
                                        unsigned(bytes.size()),
                                        Checksum(bytes)};
        bool written = fwrite(header, sizeof(header), 1, file) == 1
                       && fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
        if (fclose(file) != 0)
        {
            written = false;
        }
        if (written && platform::Replace(temporary, path, true))
        {
            return true;
        }
        platform::RemoveTemporary(temporary);
        return false;
    }
};
} // namespace render
