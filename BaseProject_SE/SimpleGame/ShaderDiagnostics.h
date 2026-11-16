#pragma once
#include "PerformanceLog.h"
#include <algorithm>
#include <vector>

namespace render
{
inline std::string DiagnosticQuote(const char* text)
{
    std::string result = "\"";
    const char* hex = "0123456789abcdef";
    if (text)
    {
        for (const unsigned char* p = reinterpret_cast<const unsigned char*>(text); *p; ++p)
        {
            if (*p == '"' || *p == '\\')
            {
                result += '\\';
                result += char(*p);
            }
            else if (*p < 32)
            {
                result += "\\u00";
                result += hex[*p >> 4];
                result += hex[*p & 15];
            }
            else
            {
                result += char(*p);
            }
        }
    }
    return result + '"';
}

// Initialization only: retain the complete driver log, including successful warnings.
inline void ShaderDiagnostic(
    GLuint object,
    bool isProgram,
    bool success,
    const char* label,
    const char* stage,
    const char* source = nullptr)
{
    GLint length = 0;
    if (object)
    {
        if (isProgram)
        {
            glGetProgramiv(object, GL_INFO_LOG_LENGTH, &length);
        }
        else
        {
            glGetShaderiv(object, GL_INFO_LOG_LENGTH, &length);
        }
    }
    std::vector<char> log(size_t((std::max)(1, length)), '\0');
    if (object && length > 1)
    {
        if (isProgram)
        {
            glGetProgramInfoLog(object, length, nullptr, log.data());
        }
        else
        {
            glGetShaderInfoLog(object, length, nullptr, log.data());
        }
    }
    if (!success || log[0])
    {
        std::fprintf(stderr, "Shader %s [%s] %s: %s\n",
                     label, stage, success ? "warning" : "failed", log.data());
    }
    auto& profiler = perf::Profiler::Get();
    auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    std::string record = "{\"schema_version\":1,\"event\":\"shader_diagnostic\",\"label\":"
                         + DiagnosticQuote(label) + ",\"stage\":" + DiagnosticQuote(stage)
                         + ",\"success\":" + (success ? "true" : "false")
                         + ",\"driver_log\":" + DiagnosticQuote(log.data())
                         + ",\"scene\":" + DiagnosticQuote(profiler.mode.c_str())
                         + ",\"timestamp_ms\":" + std::to_string(timestamp);
    if (!success && source)
    {
        record += ",\"source\":" + DiagnosticQuote(source);
    }
    profiler.Diagnostic(record + "}");
}
} // namespace render
