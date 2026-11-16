#pragma once
#include "RenderFrame.h"
#include <memory>

namespace render
{
// Must be used on the thread owning the current GL context.
// The application owns window creation, input, timing, buffer swap and context destruction.
class OpenGLRenderer
{
    class Impl;
    std::unique_ptr<Impl> implementation;

public:
    OpenGLRenderer();
    ~OpenGLRenderer();
    OpenGLRenderer(const OpenGLRenderer&) = delete;
    OpenGLRenderer& operator=(const OpenGLRenderer&) = delete;
    bool Initialize();
    bool Prepare(const std::vector<Model>& models);
    void Resize(int width, int height);
    bool PostProcessingEnabled() const;
    void Draw(const RenderFrame& frame);
    // Explicitly call before the owning context is destroyed. Idempotent.
    void Shutdown();
};
} // namespace render
