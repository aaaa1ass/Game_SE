/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)
This program is free software: you can redistribute it and/or modify
it under the terms of the What The Hell License. Do it plz.
This program is distributed WITHOUT ANY WARRANTY.
*/
#include "LevelPresentation.h"
#include "OpenGLRenderer.h"
#include "PerformanceLog.h"
#include "WorldMonitor.h"
#include "PlatformIO.h"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#ifdef _WIN32
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif

namespace
{
std::unique_ptr<tutorial::Game> tutorialGame;
std::unique_ptr<tutorial::LevelOne> level;
tutorial::LevelPresentation presentation;
render::OpenGLRenderer renderer;
monitoring::Publisher worldMonitor;
bool levelMode = true;
bool redraw = true;

void Error(const char* text
#ifdef _WIN32
           ,
           const wchar_t* localized
#endif
)
{
    std::fprintf(stderr, "%s\n", text);
#ifdef _WIN32
    auto* context = glfwGetCurrentContext();
    MessageBoxW(context ? glfwGetWin32Window(context) : nullptr,
                localized,
                L"실행 오류",
                MB_OK | MB_ICONERROR);
#endif
}

void ClearKeys()
{
    std::fill_n(tutorialGame->keys, 256, false);
    std::fill_n(level->keys, 256, false);
}

void ProfileContext()
{
    auto& active = levelMode ? static_cast<tutorial::Game&>(*level) : *tutorialGame;
    auto& profile = perf::Profiler::Get();
    profile.Boundary(levelMode ? "level_one" : "tutorial",
                     active.paused || active.journal || active.outcome);
    if (profile.mapSeed != (levelMode ? level->map.seed : 0))
    {
        profile.Summary("map_boundary");
    }
    profile.mapSeed = levelMode ? level->map.seed : 0;
    profile.actorCount = active.scene.Hierarchy().size();
}

void Display(GLFWwindow* window)
{
    ProfileContext();
    {
        perf::Scope displayProfile(perf::Timer::Display);
        if (levelMode)
        {
            level->SyncRegion();
            level->RefreshMarker(level->TargetId());
            renderer.Draw(presentation.Build(*level, renderer.PostProcessingEnabled()));
        }
        else
        {
            tutorialGame->RefreshMarker(tutorialGame->TargetId());
            renderer.Draw(presentation.CityPresentation::Build(*tutorialGame,
                                                               renderer.PostProcessingEnabled()));
        }
        perf::Scope swapProfile(perf::Timer::Swap);
        glfwSwapBuffers(window);
    }
    perf::Profiler::Get().EndFrame();
}

void Resize(GLFWwindow*, int w, int h)
{
    auto& profile = perf::Profiler::Get();
    if (profile.viewportWidth != w || profile.viewportHeight != h)
    {
        profile.Summary("viewport_boundary");
    }
    profile.viewportWidth = w;
    profile.viewportHeight = h;
    if (w > 0 && h > 0)
    {
        renderer.Resize(w, h);
        redraw = true;
    }
}

int GameKey(int key)
{
    if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z)
    {
        return 'a' + key - GLFW_KEY_A;
    }
    if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9)
    {
        return '0' + key - GLFW_KEY_0;
    }
    if (key >= GLFW_KEY_KP_0 && key <= GLFW_KEY_KP_9)
    {
        return '0' + key - GLFW_KEY_KP_0;
    }
    return key == GLFW_KEY_ESCAPE ? 27 : key == GLFW_KEY_SPACE ? ' ' : -1;
}

void Key(GLFWwindow* window, int key, int, int action, int)
{
    if (action == GLFW_REPEAT)
    {
        return;
    }
    perf::Scope inputProfile(perf::Timer::Input);
    if (action == GLFW_PRESS && (key == GLFW_KEY_F1 || key == GLFW_KEY_F2))
    {
        levelMode = key == GLFW_KEY_F2;
        ClearKeys();
        return;
    }
    int mapped = GameKey(key);
    if (mapped < 0)
    {
        return;
    }
    if (action == GLFW_RELEASE)
    {
        tutorialGame->keys[mapped] = false;
        level->keys[mapped] = false;
        return;
    }
    auto& active = levelMode ? static_cast<tutorial::Game&>(*level) : *tutorialGame;
    if (active.paused && mapped == 'q')
    {
        glfwSetWindowShouldClose(window, GLFW_TRUE);
        return;
    }
    if (!active.keys[mapped])
    {
        if (levelMode)
        {
            level->Press(static_cast<unsigned char>(mapped));
        }
        else
        {
            tutorialGame->Press(static_cast<unsigned char>(mapped));
        }
    }
    active.keys[mapped] = true;
}

void Tick(double seconds)
{
    if (seconds > .05)
    {
        perf::Count(perf::Counter::DeltaClamps);
    }
    float dt = static_cast<float>((std::min)(seconds, .05));
    ProfileContext();
    {
        perf::Scope updateProfile(perf::Timer::Update);
        if (levelMode)
        {
            level->Update(dt);
            if (!level->paused && !level->journal && !level->outcome)
            {
                level->SyncRegion();
                level->scene.Update(dt, &level->regionActors);
            }
            level->scene.FlushDestroyed();
        }
        else
        {
            tutorialGame->Update(dt);
            if (!tutorialGame->paused && !tutorialGame->outcome)
            {
                tutorialGame->scene.Update(dt);
            }
            tutorialGame->scene.FlushDestroyed();
        }
    }
    worldMonitor.Update(*tutorialGame, *level, levelMode);
    redraw = true;
}

void Run(GLFWwindow* window)
{
    glfwSetFramebufferSizeCallback(window, Resize);
    glfwSetKeyCallback(window, Key);
    glfwSetWindowFocusCallback(window,
                               [](GLFWwindow*, int focused)
                               {
                                   if (!focused)
                                   {
                                       ClearKeys();
                                   }
                               });
    glfwSetCursorEnterCallback(window,
                               [](GLFWwindow*, int entered)
                               {
                                   if (!entered)
                                   {
                                       ClearKeys();
                                   }
                               });
    glfwSetWindowRefreshCallback(window,
                                 [](GLFWwindow*)
                                 {
                                     redraw = true;
                                 });

    int w = 0, h = 0;
    glfwGetFramebufferSize(window, &w, &h);
    Resize(window, w, h);
    worldMonitor.Start();
    worldMonitor.Update(*tutorialGame, *level, levelMode);

    double previous = glfwGetTime();
    double next = previous + .016;
    while (!glfwWindowShouldClose(window))
    {
        double now = glfwGetTime();
        if (now >= next)
        {
            Tick(now - previous);
            previous = now;
            // Match the old timer cadence without replaying overdue updates.
            next = (std::max)(now + .016, glfwGetTime() + .001);
        }

        const auto& profile = perf::Profiler::Get();
        if (redraw && profile.viewportWidth > 0 && profile.viewportHeight > 0
            && !glfwGetWindowAttrib(window, GLFW_ICONIFIED))
        {
            Display(window);
            redraw = false;
        }
        const double remaining = next - glfwGetTime();
        if (remaining > 0)
        {
            glfwWaitEventsTimeout(remaining);
        }
        else
        {
            glfwPollEvents();
        }
    }
}
} // namespace

int main()
{
    glfwSetErrorCallback(
        [](int code, const char* description)
        {
            std::fprintf(stderr, "GLFW %d: %s\n", code, description);
        });
    if (!glfwInit())
    {
        return 1;
    }
    // The renderer still uses compatibility primitives and GLSL 1.20.
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_ALPHA_BITS, 0);
    glfwWindowHint(GLFW_DEPTH_BITS, 0);
    glfwWindowHint(GLFW_STENCIL_BITS, 0);
    glfwWindowHint(GLFW_DOUBLEBUFFER, GLFW_TRUE);
    auto* window = glfwCreateWindow(1280,
                                    800,
                                    u8"빌려온 삶 - 레벨 1 / F1 튜토리얼 · F2 사냥 구역",
                                    nullptr,
                                    nullptr);
    if (!window)
    {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    // The previous loop did not request VSync; retain timer-based pacing.
    glfwSwapInterval(0);

    int result = 1;
    if (glewInit() == GLEW_OK)
    {
        perf::LogFile performanceLog;
        performanceLog.Start();
        bool ready = false;
        {
            perf::Scope startupProfile(perf::Timer::Startup);
            tutorialGame = std::make_unique<tutorial::Game>();
            level = std::make_unique<tutorial::LevelOne>();
            ready = renderer.Initialize() && renderer.Prepare(presentation.Prepare(*level));
        }
        if (ready)
        {
            Run(window);
            result = 0;
        }
        else
        {
            Error("Renderer or resources unavailable. Check OpenGL, font and asset diagnostics."
#ifdef _WIN32
                  ,
                  L"렌더러 또는 리소스를 준비하지 못했습니다. 콘솔의 오류를 확인하세요."
#endif
            );
        }
        // GL resources must be destroyed while the GLFW context is still current.
        renderer.Shutdown();
    }
    else
    {
        Error("GLEW initialization failed."
#ifdef _WIN32
              ,
              L"그래픽 초기화에 실패했습니다."
#endif
        );
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return result;
}
