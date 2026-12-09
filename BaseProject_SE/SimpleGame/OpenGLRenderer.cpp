#include "OpenGLRenderer.h"
#include "RenderResources.h"
#include "ShaderEffects.h"
#include "SpriteAssets.h"
#include <cmath>
#include <set>
#include <tuple>

namespace render
{
class OpenGLRenderer::Impl
{
    KoreanText font;
    Materials materials;
    PostProcess post;
    ShaderEffects effects;
    bool initialized = false;
    bool bakingModel = false;
    int width = 1280, height = 800;
    using ResourceKey = std::tuple<std::string, int, int>;
    std::map<ResourceKey, GLuint> textures;
    std::set<ResourceKey> failed;
    std::map<std::weak_ptr<const MeshDefinition>, GLuint, std::owner_less<>> meshBuffers;
    bool meshBuffersAdded = false;

    void Ink(Color c)
    {
        glColor4f(c.r, c.g, c.b, c.a);
    }

    void Line(Point a, Point b, Color c, float thick = 1)
    {
        if (render::Commands().Active())
        {
            render::Vertex input[] = {{a.x, a.y, 0, 0, c.r, c.g, c.b, c.a},
                                      {b.x, b.y, 0, 0, c.r, c.g, c.b, c.a}};
            render::Commands().Add(input, 2, 0, false, GL_LINES, thick);
            return;
        }
        Ink(c);
        glLineWidth(thick);
        perf::Count(perf::Counter::Draws);
        perf::Count(perf::Counter::LogicalDraws);
        glBegin(GL_LINES);
        glVertex2f(a.x, a.y);
        glVertex2f(b.x, b.y);
        glEnd();
        glLineWidth(1);
    }

    void Oval(float x, float y, float rx, float ry, Color c)
    {
        if (render::Commands().Active())
        {
            static const auto circle = []()
            {
                std::array<std::array<float, 2>, 33> points{};
                for (size_t i = 0; i < points.size(); ++i)
                {
                    float angle = float(i) * 6.2831853f / 32;
                    points[i] = {{std::cos(angle), std::sin(angle)}};
                }
                return points;
            }();
            render::Vertex triangles[96];
            for (size_t i = 0; i < 32; ++i)
            {
                triangles[i * 3] = {x, y, 0, 0, c.r, c.g, c.b, c.a};
                triangles[i * 3 + 1] =
                    {x + circle[i][0] * rx, y + circle[i][1] * ry, 0, 0, c.r, c.g, c.b, c.a};
                triangles[i * 3 + 2] = {x + circle[i + 1][0] * rx,
                                        y + circle[i + 1][1] * ry,
                                        0,
                                        0,
                                        c.r,
                                        c.g,
                                        c.b,
                                        c.a};
            }
            render::Commands().Add(triangles, 96);
            return;
        }
        Ink(c);
        perf::Count(perf::Counter::Draws);
        perf::Count(perf::Counter::LogicalDraws);
        glBegin(GL_TRIANGLE_FAN);
        glVertex2f(x, y);
        for (int i = 0; i <= 32; ++i)
        {
            float a = i * 6.2831853f / 32;
            glVertex2f(x + std::cos(a) * rx, y + std::sin(a) * ry);
        }
        glEnd();
    }

    void Ring(float x, float y, float rx, float ry, Color c)
    {
        render::Commands().Flush();
        Ink(c);
        perf::Count(perf::Counter::Draws);
        perf::Count(perf::Counter::LogicalDraws);
        glBegin(GL_LINE_LOOP);
        for (int i = 0; i < 32; ++i)
        {
            float a = i * 6.2831853f / 32;
            glVertex2f(x + std::cos(a) * rx, y + std::sin(a) * ry);
        }
        glEnd();
    }

    void Text(float x,
              float y,
              const std::wstring& text,
              Color c = Color(.77f, .82f, .82f),
              bool large = false,
              float maxWidth = 0)
    {
        if (bakingModel)
        {
            return;
        }
        render::Commands().Flush();
        Ink(c);
        font.Draw(x, y, text, large, maxWidth > 0 ? maxWidth : 1280 - x - 20);
    }

    void Apply(const Affine& value, bool immediate)
    {
        Commands().Transform(value.xx, value.xy, value.yx, value.yy, value.tx, value.ty);
        if (!immediate)
        {
            return;
        }
        const float matrix[16] = {value.xx,
                                  value.yx,
                                  0,
                                  0,
                                  value.xy,
                                  value.yy,
                                  0,
                                  0,
                                  0,
                                  0,
                                  1,
                                  0,
                                  value.tx,
                                  value.ty,
                                  0,
                                  1};
        glMatrixMode(GL_MODELVIEW);
        glLoadMatrixf(matrix);
    }

    void DrawQuad(const DrawCommand& command, GLuint texture)
    {
        Vertex vertices[4];
        for (size_t i = 0; i < 4; ++i)
        {
            const auto& p = command.corners[i];
            vertices[i] = {p.x, p.y, p.u, p.v, p.color.r, p.color.g, p.color.b, p.color.a};
        }
        if (Commands().Active())
        {
            Commands().Quad(vertices[0],
                            vertices[1],
                            vertices[2],
                            vertices[3],
                            texture,
                            command.premultiplied);
            return;
        }
        if (texture)
        {
            glEnable(GL_TEXTURE_2D);
        }
        else
        {
            glDisable(GL_TEXTURE_2D);
        }
        glBindTexture(GL_TEXTURE_2D, texture);
        perf::Count(perf::Counter::TextureBinds);
        if (!bakingModel)
        {
            glBlendFunc(command.premultiplied ? GL_ONE : GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        perf::Count(perf::Counter::Draws);
        perf::Count(perf::Counter::LogicalDraws);
        glBegin(GL_QUADS);
        for (const auto& vertex : vertices)
        {
            glColor4f(vertex.r, vertex.g, vertex.b, vertex.a);
            glTexCoord2f(vertex.u, vertex.v);
            glVertex2f(vertex.x, vertex.y);
        }
        glEnd();
        glBindTexture(GL_TEXTURE_2D, 0);
        perf::Count(perf::Counter::TextureBinds);
        glDisable(GL_TEXTURE_2D);
        if (!bakingModel)
        {
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
    }

    GLuint Resolve(const Model& model)
    {
        if (!model)
        {
            return 0;
        }
        ResourceKey key{model->key, model->width, model->height};
        auto found = textures.find(key);
        if (found != textures.end())
        {
            perf::Count(perf::Counter::ModelMemoryHits);
            return found->second;
        }
        if (failed.count(key))
        {
            return 0;
        }
        GLuint texture = 0;
        if (!model->imagePath.empty())
        {
            texture = LoadAuthoredSprite(model->imagePath, model->width, model->height);
        }
        else
        {
            texture = LoadModelTexture(model->key, model->width, model->height);
            if (!texture)
            {
                texture = Bake(*model);
            }
        }
        if (texture)
        {
            textures.emplace(key, texture);
        }
        else
        {
            failed.insert(key);
            std::fprintf(stderr, "Model resource unavailable: %s\n", model->key.c_str());
        }
        return texture;
    }

    GLuint Bake(const ModelDefinition& model)
    {
        if (model.width <= 0 || model.height <= 0)
        {
            return 0;
        }
        // Recipes are flat immutable data; reject recursive resource dependencies.
        for (const auto& command : model.commands)
        {
            if (command.model || command.mesh || command.primitive == Primitive::Text
                || command.primitive == Primitive::Effect || command.flash > 0
                || command.clothingTint.a > 0)
            {
                return 0;
            }
        }
        render::Pause suspendQueue;
        perf::Scope profile(perf::Timer::ModelBake);
        perf::Count(perf::Counter::ModelBakes);
        GLint previous = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previous);
        GLuint texture = UploadTexture(model.width, model.height, nullptr);
        GLuint framebuffer = 0;
        glGenFramebuffers(1, &framebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
        if (!texture || glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            glBindFramebuffer(GL_FRAMEBUFFER, previous);
            glDeleteFramebuffers(1, &framebuffer);
            if (texture)
            {
                glDeleteTextures(1, &texture);
            }
            return 0;
        }
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        glViewport(0, 0, model.width, model.height);
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadIdentity();
        glOrtho(0, model.width, model.height, 0, -1, 1);
        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glLoadIdentity();
        glEnable(GL_BLEND);
        glDisable(GL_TEXTURE_2D);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        bakingModel = true;
        for (const auto& command : model.commands)
        {
            Execute(command);
        }
        bakingModel = false;
        glMatrixMode(GL_MODELVIEW);
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
        glPopAttrib();
        glBindFramebuffer(GL_FRAMEBUFFER, previous);
        glDeleteFramebuffers(1, &framebuffer);
        SaveModelTexture(model.key, texture, model.width, model.height);
        return texture;
    }

    void DrawMesh(const DrawCommand& command, GLuint texture)
    {
        if (!command.mesh || command.mesh->vertices.empty())
        {
            return;
        }
        Commands().Flush();
        const auto& vertices = command.mesh->vertices;
        auto [entry, inserted] = meshBuffers.try_emplace(command.mesh, 0);
        GLuint& buffer = entry->second;

        glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_TEXTURE_BIT | GL_CURRENT_BIT);
        glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
        GLint previousBuffer = 0;
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
        if (inserted)
        {
            perf::Scope profile(perf::Timer::MeshUpload);
            meshBuffersAdded = true;
            glGenBuffers(1, &buffer);
            if (buffer)
            {
                glBindBuffer(GL_ARRAY_BUFFER, buffer);
                const auto bytes = GLsizeiptr(vertices.size() * sizeof(Corner));
                glBufferData(GL_ARRAY_BUFFER, bytes, vertices.data(), GL_STATIC_DRAW);
                GLint storedBytes = 0;
                glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &storedBytes);
                if (storedBytes == bytes)
                {
                    perf::Count(perf::Counter::MeshUploadBytes, vertices.size() * sizeof(Corner));
                }
                else
                {
                    glDeleteBuffers(1, &buffer);
                    buffer = 0;
                }
            }
        }
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        const auto attribute = [&](size_t offset) -> const void*
        {
            return buffer ? reinterpret_cast<const void*>(offset)
                          : reinterpret_cast<const unsigned char*>(vertices.data()) + offset;
        };
        glEnable(GL_BLEND);
        glBlendFunc(command.premultiplied ? GL_ONE : GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        if (texture)
        {
            glEnable(GL_TEXTURE_2D);
        }
        else
        {
            glDisable(GL_TEXTURE_2D);
        }
        glBindTexture(GL_TEXTURE_2D, texture);
        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_COLOR_ARRAY);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glVertexPointer(2, GL_FLOAT, sizeof(Corner), attribute(offsetof(Corner, x)));
        glTexCoordPointer(2, GL_FLOAT, sizeof(Corner), attribute(offsetof(Corner, u)));
        glColorPointer(4, GL_FLOAT, sizeof(Corner), attribute(offsetof(Corner, color)));
        glDrawArrays(GL_TRIANGLES, 0, GLsizei(vertices.size()));
        glPopClientAttrib();
        glBindBuffer(GL_ARRAY_BUFFER, previousBuffer);
        glPopAttrib();
        perf::Count(perf::Counter::Draws);
        perf::Count(perf::Counter::MeshDraws);
        perf::Count(perf::Counter::LogicalDraws, command.mesh->logicalPrimitives);
        perf::Count(perf::Counter::TextureBinds);
    }

    void Execute(const DrawCommand& command)
    {
        GLuint texture = 0;
        if (command.model)
        {
            texture = Resolve(command.model);
            if (!texture)
            {
                return;
            }
        }
        else if (command.material != Material::Count)
        {
            texture = materials.Get(command.material);
        }
        bool immediate =
            !Commands().Active() || command.flash > 0 || command.clothingTint.a > 0
            || command.primitive == Primitive::Ring || command.primitive == Primitive::Text
            || command.primitive == Primitive::Effect || command.primitive == Primitive::Mesh;
        Apply(command.transform, immediate);
        const auto& a = command.corners[0];
        const auto& b = command.corners[1];
        switch (command.primitive)
        {
            case Primitive::Quad:
                effects.BeginSprite(command.flash, command.clothingTint);
                DrawQuad(command, texture);
                effects.End();
                break;
            case Primitive::Line:
                Line({a.x, a.y}, {b.x, b.y}, a.color, command.lineWidth);
                break;
            case Primitive::Oval:
                Oval(a.x, a.y, b.x, b.y, a.color);
                break;
            case Primitive::Ring:
                Ring(a.x, a.y, b.x, b.y, a.color);
                break;
            case Primitive::Text:
                Text(a.x, a.y, command.text, a.color, command.largeText, command.maxTextWidth);
                break;
            case Primitive::Effect:
                effects.Shape(command.effect,
                              a.x,
                              a.y,
                              b.x,
                              b.y,
                              a.color.r,
                              a.color.g,
                              a.color.b,
                              a.color.a,
                              command.phase,
                              command.time,
                              command.angle);
                break;
            case Primitive::Mesh:
                DrawMesh(command, texture);
                break;
        }
    }

    static perf::Timer PassTimer(Pass pass)
    {
        switch (pass)
        {
            case Pass::Terrain:
                return perf::Timer::Terrain;
            case Pass::Shadows:
                return perf::Timer::Shadows;
            case Pass::Objects:
                return perf::Timer::Actors;
            case Pass::Weather:
                return perf::Timer::Weather;
            case Pass::FloatingText:
                return perf::Timer::FloatingText;
            case Pass::UI:
                return perf::Timer::UI;
        }
        return perf::Timer::Actors;
    }

    void ExecuteList(const std::vector<DrawCommand>& commands)
    {
        // Contiguous pass runs only; never reorder transparent primitives.
        size_t begin = 0;
        while (begin < commands.size())
        {
            Pass pass = commands[begin].pass;
            perf::Scope passProfile(PassTimer(pass));
            do
            {
                Execute(commands[begin++]);
            } while (begin < commands.size() && commands[begin].pass == pass);
            Commands().Flush();
        }
    }

public:
    bool Initialize()
    {
        if (initialized)
        {
            return true;
        }
        if (!HasFramebuffer() || !font.Initialize())
        {
            Shutdown();
            return false;
        }
        materials.Initialize();
        post.Initialize();
        if (!effects.Initialize())
        {
            Shutdown();
            return false;
        }
        initialized = true;
        perf::GPU().Initialize();
        return true;
    }

    bool Prepare(const std::vector<Model>& models)
    {
        if (!initialized)
        {
            return false;
        }
        bool ready = true;
        for (const auto& model : models)
        {
            ready = Resolve(model) != 0 && ready;
        }
        return ready;
    }

    void Shutdown()
    {
        // Also release partially initialized resources; the caller still owns a live context.
        perf::GPU().Shutdown();
        Commands().End();
        effects.Shutdown();
        font.Shutdown();
        materials.Shutdown();
        post.Shutdown();
        for (const auto& entry : textures)
        {
            glDeleteTextures(1, &entry.second);
        }
        for (const auto& entry : meshBuffers)
        {
            glDeleteBuffers(1, &entry.second);
        }
        meshBuffers.clear();
        meshBuffersAdded = false;
        textures.clear();
        failed.clear();
        initialized = false;
    }

    void Resize(int w, int h)
    {
        width = (std::max)(1, w);
        height = (std::max)(1, h);
    }

    bool PostProcessingEnabled() const
    {
        return post.Enabled();
    }

    void Draw(const RenderFrame& frame)
    {
        if (!initialized)
        {
            return;
        }
        perf::Scope profile(perf::Timer::Render);
        perf::GPU().Begin();
        glViewport(0, 0, width, height);
        glClearColor(frame.clearColor.r,
                     frame.clearColor.g,
                     frame.clearColor.b,
                     frame.clearColor.a);
        glClear(GL_COLOR_BUFFER_BIT);
        float scale = (std::min)(width / 1280.f, height / 800.f);
        int vw = (std::max)(1, int(1280 * scale)), vh = (std::max)(1, int(800 * scale));
        int vx = (width - vw) / 2, vy = (height - vh) / 2;
        glViewport(vx, vy, vw, vh);
        glUseProgram(0);
        perf::Count(perf::Counter::ShaderBinds);
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glOrtho(0, 1280, 800, 0, -1, 1);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        post.Begin();
        Commands().Begin();
        ExecuteList(frame.world);
        Commands().End();
        glLoadIdentity();
        post.Present(vx, vy, vw, vh, frame.time);
        Commands().Begin();
        ExecuteList(frame.overlay);
        Commands().End();
        glLoadIdentity();
        perf::GPU().End();
        if (meshBuffersAdded)
        {
            for (auto entry = meshBuffers.begin(); entry != meshBuffers.end();)
            {
                if (entry->first.expired())
                {
                    glDeleteBuffers(1, &entry->second);
                    entry = meshBuffers.erase(entry);
                }
                else
                {
                    ++entry;
                }
            }
            meshBuffersAdded = false;
        }
    }
};

OpenGLRenderer::OpenGLRenderer()
    : implementation(new Impl)
{
}

// GL deletion is explicit: the context may already be gone when the application is destroyed.
OpenGLRenderer::~OpenGLRenderer() = default;

bool OpenGLRenderer::Initialize()
{
    return implementation->Initialize();
}

bool OpenGLRenderer::Prepare(const std::vector<Model>& models)
{
    return implementation->Prepare(models);
}

void OpenGLRenderer::Resize(int width, int height)
{
    implementation->Resize(width, height);
}

bool OpenGLRenderer::PostProcessingEnabled() const
{
    return implementation->PostProcessingEnabled();
}

void OpenGLRenderer::Draw(const RenderFrame& frame)
{
    implementation->Draw(frame);
}

void OpenGLRenderer::Shutdown()
{
    implementation->Shutdown();
}
} // namespace render
