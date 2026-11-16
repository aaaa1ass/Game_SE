#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Profiler.h"
#include <GL/glew.h>
#include "PlatformIO.h"
#include <cstdio>
#include <ctime>
#ifdef _WIN32
#include <psapi.h>
#endif

namespace perf
{
// Four 16 MiB files per session. No per-frame disk writes and no deletion of unrelated files.
class LogFile
{
    FILE* file = nullptr;
    platform::fs::path prefix;
    unsigned part = 0;
    size_t bytes = 0;
    std::string metadata;

    bool Open()
    {
        auto path = prefix;
        path += "_" + std::to_string(part) + ".jsonl";
        file = platform::Open(path, true);
        if (!file)
        {
            std::fprintf(stderr, "Performance log unavailable; profiling disabled.\n");
            Profiler::Get().enabled = false;
            return false;
        }
        bytes = 0;
        std::fprintf(stderr, "Performance JSONL: %s\n", path.u8string().c_str());
        return true;
    }

    static std::string Quote(const char* value)
    {
        std::string result = "\"";
        if (value)
        {
            for (const unsigned char* p = reinterpret_cast<const unsigned char*>(value); *p; ++p)
            {
                if (*p == '"' || *p == '\\')
                {
                    result += '\\';
                }
                if (*p >= 32)
                {
                    result += char(*p);
                }
            }
        }
        return result + '"';
    }

public:
    void Write(const std::string& line)
    {
        if (!file)
        {
            return;
        }
        std::string record = line;
        // Coarse process memory is sampled at log cadence, not on every frame.
#ifdef _WIN32
        PROCESS_MEMORY_COUNTERS_EX memory{};
        if (!record.empty() && record.back() == '}'
            && GetProcessMemoryInfo(GetCurrentProcess(),
                                    reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory),
                                    sizeof(memory)))
        {
            record.pop_back();
            record += ",\"process_memory_bytes\":{\"working_set\":"
                      + std::to_string(memory.WorkingSetSize)
                      + ",\"peak_working_set\":" + std::to_string(memory.PeakWorkingSetSize)
                      + ",\"private_commit\":" + std::to_string(memory.PrivateUsage) + "}}";
        }
#endif
        if (bytes + record.size() + 1 > 16 * 1024 * 1024)
        {
            fclose(file);
            file = nullptr;
            part = (part + 1) % 4;
            if (!Open())
            {
                return;
            }
            Write(metadata);
        }
        bool ok = fwrite(record.data(), 1, record.size(), file) == record.size()
                  && fputc('\n', file) != EOF && fflush(file) == 0;
        bytes += record.size() + 1;
        if (!ok)
        {
            std::fprintf(stderr, "Performance log write failed; profiling disabled.\n");
            Profiler::Get().enabled = false;
        }
    }

    void Start()
    {
        if (platform::Disabled("GAME_SE_PROFILE"))
        {
            return;
        }
        const auto directory = platform::DataDirectory("Profiles");
        if (directory.empty())
        {
            return;
        }
        const auto now = std::chrono::system_clock::now();
        const auto seconds = std::chrono::time_point_cast<std::chrono::seconds>(now);
        const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(now - seconds);
        const auto time = std::chrono::system_clock::to_time_t(seconds);
        std::tm utc{};
#ifdef _WIN32
        if (gmtime_s(&utc, &time) != 0)
#else
        if (!gmtime_r(&time, &utc))
#endif
        {
            return;
        }
        char date[32]{};
        std::strftime(date, sizeof(date), "%Y%m%dT%H%M%S", &utc);
        char session[128]{};
        std::snprintf(session,
                      sizeof(session),
                      "%s_%03d_%lu",
                      date,
                      int(millis.count()),
                      platform::ProcessId());
        prefix = directory / (std::string("performance_") + session);
        if (!Open())
        {
            return;
        }
        metadata = "{\"schema_version\":1,\"event\":\"session_metadata\",\"session_id\":"
                   + Quote(session) + ",\"build\":";
#ifndef NDEBUG
        metadata += "\"debug\"";
#else
        metadata += "\"release\"";
#endif
        metadata +=
            ",\"renderer\":" + Quote(reinterpret_cast<const char*>(glGetString(GL_RENDERER)))
            + ",\"gl_version\":" + Quote(reinterpret_cast<const char*>(glGetString(GL_VERSION)))
            + ",\"gl_vendor\":" + Quote(reinterpret_cast<const char*>(glGetString(GL_VENDOR)))
            + ",\"glsl_version\":"
            + Quote(reinterpret_cast<const char*>(glGetString(GL_SHADING_LANGUAGE_VERSION)))
            + ",\"cpu_times_are_inclusive\":true,\"gpu_samples_are_delayed\":true,"
              "\"window_backend\":\"glfw\",\"metric_semantics_version\":2,\"renderer_"
              "architecture\":\"owned_command_frame\","
              "\"draw_counter_means\":\"application_submissions_not_driver_draws\"}";
        Profiler::Get().Start(
            [this](const std::string& line)
            {
                Write(line);
            });
        Write(metadata);
    }

    void Close()
    {
        Profiler::Get().Stop();
        if (file)
        {
            fclose(file);
            file = nullptr;
        }
    }

    ~LogFile()
    {
        Close();
    }
};

class GpuTimer
{
    struct Query
    {
        GLuint id = 0;
        bool pending = false;
    };

    std::array<Query, 8> queries{};
    int active = -1;
    bool supported = false;

public:
    void Initialize()
    {
        supported = Profiler::Get().enabled && (GLEW_VERSION_3_3 || GLEW_ARB_timer_query);
        Profiler::Get().gpuSupported = supported;
        if (supported)
        {
            for (auto& q : queries)
            {
                glGenQueries(1, &q.id);
            }
        }
    }

    void Begin()
    {
        if (!supported || !Profiler::Get().enabled)
        {
            return;
        }
        for (auto& q : queries)
        {
            if (!q.pending)
            {
                continue;
            }
            GLint available = 0;
            glGetQueryObjectiv(q.id, GL_QUERY_RESULT_AVAILABLE, &available);
            if (available)
            {
                GLuint64 nanoseconds = 0;
                glGetQueryObjectui64v(q.id, GL_QUERY_RESULT, &nanoseconds);
                Profiler::Get().GpuSample(double(nanoseconds) / 1000000.0);
                q.pending = false;
            }
        }
        for (size_t i = 0; i < queries.size(); ++i)
        {
            if (!queries[i].pending)
            {
                active = int(i);
                glBeginQuery(GL_TIME_ELAPSED, queries[i].id);
                return;
            }
        }
        Count(Counter::GpuQuerySkipped);
    }

    void End()
    {
        if (active >= 0)
        {
            glEndQuery(GL_TIME_ELAPSED);
            queries[active].pending = true;
            active = -1;
        }
    }

    void Shutdown()
    {
        End();
        for (auto& q : queries)
        {
            if (q.id)
            {
                glDeleteQueries(1, &q.id);
                q = {};
            }
        }
        supported = false;
    }
};

inline GpuTimer& GPU()
{
    static GpuTimer timer;
    return timer;
}
} // namespace perf
