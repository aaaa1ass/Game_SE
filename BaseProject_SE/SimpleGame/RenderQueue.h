#pragma once
#include <GL/glew.h>
#include "Profiler.h"
#include <cstddef>

namespace render
{
struct Vertex
{
    float x, y, u, v, r, g, b, a;
};

// Ordered batching: merge ONLY consecutive compatible commands. Alpha/depth order is preserved.
// Vertices carry their final model-view transform, so different Actors can share one submission.
class Queue
{
    std::vector<Vertex> vertices;
    GLuint texture = 0;
    GLenum mode = GL_TRIANGLES;
    bool premultiplied = false;
    float lineWidth = 1;
    float xx = 1, xy = 0, yx = 0, yy = 1, tx = 0, ty = 0;
    bool recording = false;
    unsigned suspended = 0;

public:
    bool Active() const
    {
        return recording && !suspended;
    }

    void Transform(float a = 1, float b = 0, float c = 0, float d = 1, float x = 0, float y = 0)
    {
        xx = a;
        xy = b;
        yx = c;
        yy = d;
        tx = x;
        ty = y;
    }

    void Begin()
    {
        vertices.reserve(65536);
        recording = true;
        suspended = 0;
        Transform();
    }

    void Suspend()
    {
        Flush();
        ++suspended;
    }

    void Resume()
    {
        if (suspended)
        {
            --suspended;
        }
    }

    void End()
    {
        Flush();
        recording = false;
        Transform();
    }

    void Flush()
    {
        if (vertices.empty())
        {
            return;
        }
        perf::Scope profile(perf::Timer::BatchSubmit);
        // Preserve the caller's compatibility state; the queue owns only its submission.
        glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_TEXTURE_BIT | GL_LINE_BIT
                     | GL_CURRENT_BIT);
        glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
        GLint program = 0, buffer = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &buffer);
        glUseProgram(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glEnable(GL_BLEND);
        glBlendFunc(premultiplied ? GL_ONE : GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        if (texture)
        {
            glEnable(GL_TEXTURE_2D);
        }
        else
        {
            glDisable(GL_TEXTURE_2D);
        }
        glBindTexture(GL_TEXTURE_2D, texture);
        glLineWidth(lineWidth);
        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_COLOR_ARRAY);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glVertexPointer(2, GL_FLOAT, sizeof(Vertex), &vertices[0].x);
        glTexCoordPointer(2, GL_FLOAT, sizeof(Vertex), &vertices[0].u);
        glColorPointer(4, GL_FLOAT, sizeof(Vertex), &vertices[0].r);
        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glLoadIdentity();
        glDrawArrays(mode, 0, GLsizei(vertices.size()));
        glPopMatrix();
        glPopClientAttrib();
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        glPopAttrib();
        glUseProgram(program);
        perf::Count(perf::Counter::Draws);
        perf::Count(perf::Counter::Batches);
        perf::Count(perf::Counter::Vertices, vertices.size());
        perf::Count(perf::Counter::TextureBinds);
        perf::Count(perf::Counter::ShaderBinds, 2);
        vertices.clear();
    }

    void Add(const Vertex* input,
             size_t count,
             GLuint image = 0,
             bool premultiply = false,
             GLenum primitive = GL_TRIANGLES,
             float width = 1)
    {
        perf::Count(perf::Counter::LogicalDraws);
        if (!vertices.empty()
            && (texture != image || premultiplied != premultiply || mode != primitive
                || lineWidth != width || vertices.size() + count > 65536))
        {
            Flush();
        }
        texture = image;
        premultiplied = premultiply;
        mode = primitive;
        lineWidth = width;
        for (size_t i = 0; i < count; ++i)
        {
            Vertex vertex = input[i];
            vertex.x = xx * input[i].x + xy * input[i].y + tx;
            vertex.y = yx * input[i].x + yy * input[i].y + ty;
            vertices.push_back(vertex);
        }
    }

    void Quad(const Vertex& a,
              const Vertex& b,
              const Vertex& c,
              const Vertex& d,
              GLuint image = 0,
              bool premultiply = false)
    {
        Vertex input[] = {a, b, c, a, c, d};
        Add(input, 6, image, premultiply);
    }
};

inline Queue& Commands()
{
    static Queue queue;
    return queue;
}

class Pause
{
public:
    Pause()
    {
        Commands().Suspend();
    }

    ~Pause()
    {
        Commands().Resume();
    }

    Pause(const Pause&) = delete;
    Pause& operator=(const Pause&) = delete;
};
} // namespace render
