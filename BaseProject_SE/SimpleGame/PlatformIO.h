#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#endif

namespace platform
{
namespace fs = std::filesystem;

inline fs::path EnvironmentPath(const char* name)
{
#ifdef _WIN32
    std::wstring wideName(name, name + std::char_traits<char>::length(name));
    DWORD size = GetEnvironmentVariableW(wideName.c_str(), nullptr, 0);
    if (size)
    {
        std::wstring value(size, L'\0');
        DWORD written = GetEnvironmentVariableW(wideName.c_str(), value.data(), size);
        if (written && written < size)
        {
            value.resize(written);
            return value;
        }
    }
#else
    if (const char* value = std::getenv(name))
    {
        return fs::u8path(value);
    }
#endif
    return {};
}

inline bool Disabled(const char* name)
{
    const auto value = EnvironmentPath(name).native();
    return !value.empty() && value.front() == '0';
}

inline fs::path DataDirectory(const char* category)
{
#ifdef _WIN32
    auto root = EnvironmentPath("LOCALAPPDATA");
#else
    auto root = EnvironmentPath("XDG_DATA_HOME");
    if (root.empty())
    {
        auto home = EnvironmentPath("HOME");
        if (!home.empty())
        {
#ifdef __APPLE__
            root = home / "Library" / "Application Support";
#else
            root = home / ".local" / "share";
#endif
        }
    }
#endif
    if (root.empty())
    {
        return {};
    }
    auto directory = root / "Game_SE" / category;
    std::error_code error;
    fs::create_directories(directory, error);
    return error ? fs::path{} : directory;
}

inline unsigned long ProcessId()
{
#ifdef _WIN32
    return GetCurrentProcessId();
#else
    return static_cast<unsigned long>(getpid());
#endif
}

inline FILE* Open(const fs::path& path, bool write = false)
{
#ifdef _WIN32
    FILE* file = nullptr;
    return _wfopen_s(&file, path.c_str(), write ? L"wb" : L"rb") == 0 ? file : nullptr;
#else
    return std::fopen(path.c_str(), write ? "wb" : "rb");
#endif
}

inline bool Replace(const fs::path& temporary, const fs::path& destination, bool flush = false)
{
#ifdef _WIN32
    return MoveFileExW(temporary.c_str(),
                       destination.c_str(),
                       MOVEFILE_REPLACE_EXISTING | (flush ? MOVEFILE_WRITE_THROUGH : 0))
           != 0;
#else
    (void)flush;
    return std::rename(temporary.c_str(), destination.c_str()) == 0;
#endif
}

inline void RemoveTemporary(const fs::path& path)
{
    std::error_code error;
    fs::remove(path, error);
}

inline fs::path ExecutableDirectory()
{
#ifdef _WIN32
    std::wstring buffer(32768, L'\0');
    DWORD size = GetModuleFileNameW(nullptr, buffer.data(), DWORD(buffer.size()));
    if (size && size < buffer.size())
    {
        buffer.resize(size);
        return fs::path(buffer).parent_path();
    }
#elif defined(__APPLE__)
    std::vector<char> buffer(4096);
    std::uint32_t size = static_cast<std::uint32_t>(buffer.size());
    if (_NSGetExecutablePath(buffer.data(), &size) != 0)
    {
        buffer.resize(size);
    }
    if (_NSGetExecutablePath(buffer.data(), &size) == 0)
    {
        return fs::u8path(buffer.data()).parent_path();
    }
#elif defined(__linux__)
    std::error_code error;
    return fs::read_symlink("/proc/self/exe", error).parent_path();
#endif
    return {};
}

inline FILE* OpenResource(const fs::path& relative)
{
    std::error_code error;
    const std::vector<fs::path> roots{EnvironmentPath("GAME_SE_RESOURCE_ROOT"),
                                      fs::current_path(error),
                                      ExecutableDirectory()};
    for (auto root : roots)
    {
        for (int depth = 0; depth < 8 && !root.empty(); ++depth)
        {
            if (auto* file = Open(root / relative))
            {
                return file;
            }
            if (auto* file = Open(root / "resource" / relative))
            {
                return file;
            }
            auto parent = root.parent_path();
            if (parent == root)
            {
                break;
            }
            root = parent;
        }
    }
    return nullptr;
}
} // namespace platform
