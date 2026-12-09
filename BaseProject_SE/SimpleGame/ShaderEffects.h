#pragma once
#include "RenderResources.h"

namespace render
{
// Geometry stays cached. Animated light, contact shadows, hit flashes and attack arcs are GPU effects.
class ShaderEffects
{
    GLuint program = 0;
    bool spriteShaderActive = false;
    GLint modeLocation = -1, phaseLocation = -1, flashLocation = -1;
    GLint colorLocation = -1, timeLocation = -1, angleLocation = -1;
    GLint clothingLocation = -1;

public:
    bool Initialize()
    {
        const char* vertex = R"GLSL(#version 120
varying vec2 uv;
void main()
{
    gl_Position = ftransform();
    uv = gl_MultiTexCoord0.xy;
}
)GLSL";
        const char* fragment = R"GLSL(#version 120
uniform sampler2D image;
uniform int mode;
uniform float phase;
uniform float flash;
uniform float time;
uniform float angle;
uniform vec4 tint;
uniform vec4 clothingTint;
varying vec2 uv;
void main()
{
    if (mode == 0)
    {
        vec4 c = texture2D(image, uv);
        // Gray atlas clothing is neutral/cool; preserve warm skin and hair.
        vec3 straight = c.rgb / max(c.a, 0.0001);
        float cloth = step(straight.r * 0.98, straight.b)
                    * (1.0 - smoothstep(0.48, 0.62, max(straight.r, straight.b)));
        float shade = clamp(dot(straight, vec3(0.299, 0.587, 0.114)) / 0.28, 0.0, 1.4);
        c.rgb = mix(c.rgb, clothingTint.rgb * shade * c.a, cloth * clothingTint.a);
        c.rgb = mix(c.rgb, vec3(1.0, 0.72, 0.57) * c.a, clamp(flash, 0.0, 1.0));
        gl_FragColor = c;
        return;
    }

    vec2 p = uv * 2.0 - 1.0;
    float radius = length(p);
    float alpha = 0.0;
    if (mode == 1)
    {
        // Soft contact shadow, not repeated CPU ellipse layers.
        alpha = exp(-dot(p, p) * 4.0) * (1.0 - smoothstep(0.75, 1.0, radius));
    }
    else if (mode == 2)
    {
        float target = 0.32 + phase * 0.48;
        alpha = (1.0 - smoothstep(0.035, 0.085, abs(radius - target))) * (1.0 - phase);
    }
    else if (mode == 3)
    {
        float arc = dot(normalize(p + vec2(0.0001)), vec2(cos(angle), sin(angle)));
        alpha = (1.0 - smoothstep(0.08, 0.2, abs(radius - 0.68))) * smoothstep(0.15, 0.5, arc);
        alpha *= 1.0 - phase;
    }
    else
    {
        alpha = exp(-dot(p, p) * 3.8) * (0.80 + 0.20 * sin(time * 3.0));
    }
    gl_FragColor = vec4(tint.rgb, tint.a * alpha);
}
)GLSL";
        GLuint shaders[2] = {glCreateShader(GL_VERTEX_SHADER), glCreateShader(GL_FRAGMENT_SHADER)};
        const char* sources[2] = {vertex, fragment};
        bool valid = shaders[0] && shaders[1];
        if (!valid)
        {
            ShaderDiagnostic(0, false, false, "level_effect", "create");
        }
        for (int i = 0; i < 2 && valid; ++i)
        {
            glShaderSource(shaders[i], 1, &sources[i], nullptr);
            glCompileShader(shaders[i]);
            GLint success = 0;
            glGetShaderiv(shaders[i], GL_COMPILE_STATUS, &success);
            ShaderDiagnostic(shaders[i],
                             false,
                             success != 0,
                             "level_effect",
                             i == 0 ? "vertex" : "fragment",
                             sources[i]);
            if (!success)
            {
                char log[2048]{};
                glGetShaderInfoLog(shaders[i], sizeof(log), nullptr, log);
                std::fprintf(stderr, "Level effect shader: %s\n", log);
                valid = false;
            }
        }
        if (valid)
        {
            program = glCreateProgram();
            if (program)
            {
                for (GLuint shader : shaders)
                {
                    glAttachShader(program, shader);
                }
                glLinkProgram(program);
                GLint linked = 0;
                glGetProgramiv(program, GL_LINK_STATUS, &linked);
                ShaderDiagnostic(program, true, linked != 0, "level_effect", "link");
                valid = linked != 0;
            }
            else
            {
                ShaderDiagnostic(0, true, false, "level_effect", "create_program");
                valid = false;
            }
        }
        for (GLuint shader : shaders)
        {
            if (shader)
            {
                glDeleteShader(shader);
            }
        }
        if (!valid)
        {
            Shutdown();
            return false;
        }
        modeLocation = glGetUniformLocation(program, "mode");
        phaseLocation = glGetUniformLocation(program, "phase");
        flashLocation = glGetUniformLocation(program, "flash");
        colorLocation = glGetUniformLocation(program, "tint");
        clothingLocation = glGetUniformLocation(program, "clothingTint");
        timeLocation = glGetUniformLocation(program, "time");
        angleLocation = glGetUniformLocation(program, "angle");
        perf::Count(perf::Counter::ShaderBinds);
        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program, "image"), 0);
        perf::Count(perf::Counter::ShaderBinds);
        glUseProgram(0);
        return true;
    }

    void BeginSprite(float flash, Color clothingTint)
    {
        spriteShaderActive = flash > 0 || clothingTint.a > 0;
        if (!spriteShaderActive)
        {
            return;
        }
        render::Commands().Suspend();
        perf::Count(perf::Counter::ShaderBinds);
        glUseProgram(program);
        glUniform1i(modeLocation, 0);
        glUniform1f(flashLocation, flash);
        glUniform4f(clothingLocation,
                    clothingTint.r,
                    clothingTint.g,
                    clothingTint.b,
                    clothingTint.a);
    }

    void End()
    {
        if (!spriteShaderActive)
        {
            return;
        }
        perf::Count(perf::Counter::ShaderBinds);
        glUseProgram(0);
        render::Commands().Resume();
        spriteShaderActive = false;
    }

    void Shape(int mode,
               float x,
               float y,
               float rx,
               float ry,
               float r,
               float g,
               float b,
               float opacity,
               float phase,
               float time,
               float angle = 0)
    {
        render::Commands().Flush();
        perf::Count(perf::Counter::ShaderBinds);
        glUseProgram(program);
        glUniform1i(modeLocation, mode);
        glUniform1f(phaseLocation, phase);
        glUniform1f(timeLocation, time);
        glUniform1f(angleLocation, angle);
        glUniform4f(colorLocation, r, g, b, opacity);
        perf::Count(perf::Counter::Draws);
        perf::Count(perf::Counter::LogicalDraws);
        glBegin(GL_QUADS);
        glTexCoord2f(0, 0);
        glVertex2f(x - rx, y - ry);
        glTexCoord2f(1, 0);
        glVertex2f(x + rx, y - ry);
        glTexCoord2f(1, 1);
        glVertex2f(x + rx, y + ry);
        glTexCoord2f(0, 1);
        glVertex2f(x - rx, y + ry);
        glEnd();
        perf::Count(perf::Counter::ShaderBinds);
        glUseProgram(0);
    }

    void Shutdown()
    {
        if (program)
        {
            glDeleteProgram(program);
        }
        program = 0;
    }
};
} // namespace render
