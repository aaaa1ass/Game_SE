#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <vector>

// Fixed metric IDs: hot paths only increment an array, never format strings or write files.
#define GAME_PERF_COUNTERS(X)                                                                      \
    X(RegenerationCharacters, "gameplay.regeneration_characters")                                  \
    X(RegenerationHealthRestored, "gameplay.regeneration_health_restored")                         \
    X(DoctorUpdates, "gameplay.doctor_updates")                                                    \
    X(DoctorPatientCandidates, "gameplay.doctor_patient_candidates")                               \
    X(DoctorHealingUpdates, "gameplay.doctor_healing_updates")                                     \
    X(DoctorHealthRestored, "gameplay.doctor_health_restored")                                     \
    X(NpcRetreats, "gameplay.npc_retreats")                                                        \
    X(NpcReturnUpdates, "gameplay.npc_return_updates")                                             \
    X(NpcReturnsCompleted, "gameplay.npc_returns_completed")                                       \
    X(EnemyTargetCandidates, "gameplay.enemy_target_candidates")                                   \
    X(EnemyTargetNavRebuilds, "navigation.enemy_target_rebuilds")                                  \
    X(EnemyTargetNavHits, "navigation.enemy_target_cache_hits")                                    \
    X(NpcDamageHits, "gameplay.npc_damage_hits")                                                   \
    X(NpcHuntUpdates, "gameplay.npc_hunt_updates")                                                 \
    X(NpcTargetCandidates, "gameplay.npc_target_candidates")                                       \
    X(NpcPathPlans, "navigation.npc_path_plans")                                                   \
    X(NpcPathCells, "navigation.npc_path_cells")                                                   \
    X(NpcAttackRequests, "gameplay.npc_attack_requests")                                           \
    X(NpcAttackHits, "gameplay.npc_attack_hits")                                                   \
    X(PresentationCommands, "presentation.commands_recorded")                                      \
    X(Draws, "render.draw_submissions")                                                            \
    X(LogicalDraws, "render.logical_primitives")                                                   \
    X(Batches, "render.batch_submissions")                                                         \
    X(Vertices, "render.batched_vertices")                                                         \
    X(TextureBinds, "render.texture_bind_calls")                                                   \
    X(ShaderBinds, "render.shader_bind_calls")                                                     \
    X(ActorsConsidered, "render.actors_considered")                                                \
    X(ActorsCulled, "render.actors_culled")                                                        \
    X(SimpleShadows, "render.simple_shadow_shapes")                                                \
    X(BuildingsGenerated, "world.buildings_before_reduction")                                      \
    X(BuildingsRemoved, "world.buildings_removed")                                                 \
    X(RegionsConsidered, "world.regions_considered")                                               \
    X(RegionsCulled, "world.regions_culled")                                                       \
    X(TilesConsidered, "render.tiles_considered")                                                  \
    X(TilesDrawn, "render.tiles_drawn")                                                            \
    X(TerrainChunksBuilt, "presentation.terrain_chunks_built")                                     \
    X(TerrainEffects, "presentation.terrain_effects_recorded")                                     \
    X(MeshDraws, "render.mesh_draw_submissions")                                                   \
    X(MeshUploadBytes, "render.mesh_upload_bytes")                                                 \
    X(CollisionSnapshotHits, "collision.snapshot_cache_hits")                                      \
    X(CollisionQueries, "collision.queries")                                                       \
    X(CollisionCandidates, "collision.broadphase_candidates")                                      \
    X(CollisionExact, "collision.narrowphase_tests")                                               \
    X(CollisionRebuilds, "collision.spatial_grid_rebuilds")                                        \
    X(LineSamples, "collision.line_samples")                                                       \
    X(EnemyCollisionTests, "collision.enemy_pair_tests")                                           \
    X(EnemyCollisionBlocked, "collision.enemy_moves_blocked")                                      \
    X(NavCells, "navigation.cells_checked")                                                        \
    X(NavCacheHits, "navigation.distance_cache_hits")                                              \
    X(NavRebuilds, "navigation.distance_rebuilds")                                                 \
    X(WorldReads, "scene.world_transform_reads")                                                   \
    X(WorldHits, "scene.world_transform_cache_hits")                                               \
    X(WorldRebuilds, "scene.world_transform_rebuilds")                                             \
    X(HierarchyRebuilds, "scene.hierarchy_cache_rebuilds")                                         \
    X(ComponentLookups, "scene.component_lookups")                                                 \
    X(ComponentTicks, "scene.component_ticks")                                                     \
    X(ListScans, "scene.actor_list_scan_steps")                                                    \
    X(AuthoredSpriteLoads, "assets.authored_sprite_loads")                                         \
    X(AuthoredSpriteFailures, "assets.authored_sprite_failures")                                   \
    X(ModelMemoryHits, "assets.model_memory_hits")                                                 \
    X(ModelDiskHits, "assets.model_disk_hits")                                                     \
    X(ModelDiskMisses, "assets.model_disk_misses")                                                 \
    X(ModelBakes, "assets.model_bakes")                                                            \
    X(CacheWriteFailures, "assets.cache_write_failures")                                           \
    X(TextureUploadBytes, "assets.texture_upload_bytes")                                           \
    X(FontHits, "ui.text_cache_hits")                                                              \
    X(FontMisses, "ui.text_cache_misses")                                                          \
    X(FontEvictions, "ui.text_cache_evictions")                                                    \
    X(GpuQuerySkipped, "gpu.timer_samples_skipped")                                                \
    X(MonitorActors, "monitor.actors_scanned")                                                     \
    X(MonitorBytes, "monitor.json_bytes")                                                          \
    X(MonitorFailures, "monitor.write_failures")                                                   \
    X(ScreenBoundsChecks, "presentation.static_bounds_checks")                                     \
    X(ScreenStateChecks, "presentation.static_state_checks")                                       \
    X(ScreenBucketUpdates, "presentation.screen_bucket_updates")                                   \
    X(ScreenIndexReconciles, "presentation.screen_index_reconciles")                               \
    X(ScreenIndexRebuilds, "presentation.screen_index_rebuilds")                                   \
    X(ScreenCandidates, "presentation.screen_candidates")                                          \
    X(DistantActorsSkipped, "update.distant_actors_skipped")                                       \
    X(NearbyActorsUpdated, "update.nearby_actors_updated")                                         \
    X(RegionActivations, "world.region_activations")                                               \
    X(RegionActors, "world.region_actors_selected")                                                \
    X(PopulationActors, "world.population_actors")                                                 \
    X(RespawnCandidates, "gameplay.respawn_candidates")                                            \
    X(EnemyRespawns, "gameplay.enemy_respawns")                                                    \
    X(EnemyReturnUpdates, "gameplay.enemy_return_updates")                                         \
    X(EnemyReturnPoints, "gameplay.enemy_return_points_recorded")                                  \
    X(DeltaClamps, "loop.delta_time_clamps")

#define GAME_PERF_TIMERS(X)                                                                        \
    X(MonitorSnapshot, "monitor.snapshot_cpu")                                                     \
    X(MonitorPublish, "monitor.publish_cpu")                                                       \
    X(Display, "frame.display_cpu")                                                                \
    X(FrameBuild, "presentation.frame_build_cpu")                                                  \
    X(ModelDefinition, "presentation.model_definition_cpu")                                        \
    X(BuildTerrain, "presentation.terrain_build_cpu")                                              \
    X(BuildTerrainChunk, "presentation.terrain_chunk_build_cpu")                                   \
    X(BuildTerrainEffects, "presentation.terrain_effects_build_cpu")                               \
    X(BuildShadows, "presentation.shadows_build_cpu")                                              \
    X(BuildObjects, "presentation.objects_build_cpu")                                              \
    X(BuildWeather, "presentation.weather_build_cpu")                                              \
    X(BuildUI, "presentation.ui_build_cpu")                                                        \
    X(BuildText, "presentation.floating_text_build_cpu")                                           \
    X(Startup, "startup.total")                                                                    \
    X(ScreenIndex, "presentation.screen_index_cpu")                                                \
    X(ScreenBoundsUpdate, "presentation.static_bounds_update_cpu")                                 \
    X(RegionActivation, "world.region_activation_cpu")                                             \
    X(Population, "world.population_cpu")                                                          \
    X(EnemyRespawn, "gameplay.enemy_respawn_cpu")                                                  \
    X(MapGeneration, "world.map_generation")                                                       \
    X(Update, "update.total")                                                                      \
    X(Player, "update.player")                                                                     \
    X(Enemies, "update.enemies")                                                                   \
    X(EnemyCollision, "collision.enemies")                                                         \
    X(Animals, "update.animals")                                                                   \
    X(Attack, "gameplay.attack")                                                                   \
    X(NpcAttack, "gameplay.npc_attack_cpu")                                                        \
    X(NpcHunt, "update.npc_hunt_cpu")                                                              \
    X(Regeneration, "update.regeneration_cpu")                                                     \
    X(Doctor, "update.doctor_cpu")                                                                 \
    X(EnemyTargeting, "gameplay.enemy_targeting_cpu")                                              \
    X(EnemyTargetNavigation, "navigation.enemy_target_cpu")                                        \
    X(NpcNavigation, "navigation.npc_path_cpu")                                                    \
    X(Pickup, "gameplay.item_pickup")                                                              \
    X(Input, "input.dispatch")                                                                     \
    X(CollisionRefresh, "collision.snapshot_refresh")                                              \
    X(Navigation, "navigation.distance_field")                                                     \
    X(SceneUpdate, "scene.component_update")                                                       \
    X(SceneDestroy, "scene.destroy_cleanup")                                                       \
    X(Render, "render.total_cpu")                                                                  \
    X(RenderQueue, "render.queue_build")                                                           \
    X(Culling, "render.visibility_culling")                                                        \
    X(FloatingText, "render.floating_text_cpu")                                                    \
    X(BatchSubmit, "render.batch_submit_cpu")                                                      \
    X(MeshUpload, "render.mesh_upload_cpu")                                                        \
    X(Terrain, "render.terrain_cpu")                                                               \
    X(Shadows, "render.shadows_cpu")                                                               \
    X(Actors, "render.actors_cpu")                                                                 \
    X(Weather, "render.weather_cpu")                                                               \
    X(Postprocess, "render.postprocess_cpu")                                                       \
    X(UI, "render.ui_cpu")                                                                         \
    X(Swap, "render.swap_wait_cpu")                                                                \
    X(AuthoredSpriteLoad, "assets.authored_sprite_load_cpu")                                       \
    X(ModelLoad, "assets.model_disk_read")                                                         \
    X(ModelBake, "assets.model_bake")                                                              \
    X(ModelWrite, "assets.model_disk_write")                                                       \
    X(FontRaster, "ui.text_rasterize_upload")

namespace perf
{
#define GAME_PERF_ENUM(id, name) id,
enum class Counter
{
    GAME_PERF_COUNTERS(GAME_PERF_ENUM) Count
};
enum class Timer
{
    GAME_PERF_TIMERS(GAME_PERF_ENUM) Count
};
#undef GAME_PERF_ENUM

using Clock = std::chrono::steady_clock;

inline double Milliseconds(Clock::duration duration)
{
    return std::chrono::duration<double, std::milli>(duration).count();
}

struct Duration
{
    double total = 0;
    double maximum = 0;
    std::uint64_t calls = 0;
    std::uint64_t draws = 0;
    std::uint64_t primitives = 0;

    void Add(double ms, std::uint64_t submitted = 0, std::uint64_t logical = 0)
    {
        if (!std::isfinite(ms) || ms < 0)
        {
            return;
        }
        total += ms;
        maximum = (std::max)(maximum, ms);
        ++calls;
        draws += submitted;
        primitives += logical;
    }
};

class Profiler
{
    std::function<void(const std::string&)> sink;
    std::array<std::uint64_t, size_t(Counter::Count)> counts{};
    std::array<Duration, size_t(Timer::Count)> times{};
    std::array<double, size_t(Timer::Count)> previousFrameTimes{};
    std::array<std::uint64_t, size_t(Counter::Count)> previousFrameCounts{};
    std::vector<double> frames;
    Duration gpu;
    Clock::time_point window = Clock::now();
    Clock::time_point sessionStart = window;
    Clock::time_point lastFrame = window;
    Clock::time_point lastSpike = window;
    bool haveFrame = false;
    double previousWriteMs = 0;
    std::uint64_t frameNumber = 0;
    std::uint64_t summaryNumber = 0;

    void Write(const std::string& value)
    {
        if (!sink)
        {
            return;
        }
        auto start = Clock::now();
        sink(value);
        previousWriteMs = Milliseconds(Clock::now() - start);
    }

public:
    bool enabled = false;
    std::string mode = "startup";
    bool paused = false;
    bool gpuSupported = false;
    unsigned mapSeed = 0;
    size_t actorCount = 0;
    int viewportWidth = 0, viewportHeight = 0;

    static Profiler& Get()
    {
        static Profiler instance;
        return instance;
    }

    void Start(std::function<void(const std::string&)> writer)
    {
        counts.fill(0);
        times.fill(Duration{});
        previousFrameTimes.fill(0);
        previousFrameCounts.fill(0);
        frames.clear();
        gpu = {};
        frameNumber = summaryNumber = 0;
        previousWriteMs = 0;
        sink = std::move(writer);
        enabled = bool(sink);
        window = lastFrame = lastSpike = Clock::now();
        sessionStart = window;
        haveFrame = false;
        frames.reserve(4096);
    }

    void Diagnostic(const std::string& record)
    {
        if (enabled)
        {
            Write(record);
        }
    }

    void Count(Counter id, std::uint64_t amount = 1)
    {
        if (enabled)
        {
            counts[size_t(id)] += amount;
        }
    }

    std::uint64_t Read(Counter id) const
    {
        return counts[size_t(id)];
    }

    void Time(Timer id, double ms, std::uint64_t draws = 0, std::uint64_t primitives = 0)
    {
        if (enabled)
        {
            times[size_t(id)].Add(ms, draws, primitives);
        }
    }

    void GpuSample(double ms)
    {
        if (enabled)
        {
            gpu.Add(ms);
        }
    }

    void Summary(const char* event = "performance_summary")
    {
        if (!enabled)
        {
            return;
        }
        auto now = Clock::now();
        double elapsed = Milliseconds(now - window);
        auto sorted = frames;
        std::sort(sorted.begin(), sorted.end());
        double total = 0;
        for (double frame : frames)
        {
            total += frame;
        }
        auto percentile = [&](double p)
        {
            return sorted.empty() ? 0.0 : sorted[size_t(std::ceil(p * sorted.size())) - 1];
        };
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << std::fixed << std::setprecision(3) << "{\"schema_version\":1,\"event\":\"" << event
            << "\",\"sequence\":" << ++summaryNumber << ",\"last_frame_id\":" << frameNumber
            << ",\"session_elapsed_ms\":" << Milliseconds(now - sessionStart) << ",\"scene\":\""
            << mode << "\",\"paused\":" << (paused ? "true" : "false")
            << ",\"map_seed\":" << mapSeed << ",\"actor_count\":" << actorCount
            << ",\"viewport_width\":" << viewportWidth << ",\"viewport_height\":" << viewportHeight
            << ",\"window_ms\":" << elapsed << ",\"frame_samples\":" << frames.size()
            << ",\"fps_observed\":" << (total > 0 ? frames.size() * 1000.0 / total : 0)
            << ",\"frame_interval_ms\":{\"mean\":" << (frames.empty() ? 0 : total / frames.size())
            << ",\"p50\":" << percentile(.5) << ",\"p95\":" << percentile(.95)
            << ",\"max\":" << (sorted.empty() ? 0 : sorted.back()) << "}"
            << ",\"gpu_render_ms\":{\"supported\":" << (gpuSupported ? "true" : "false")
            << ",\"samples\":" << gpu.calls << ",\"mean\":";
        if (gpu.calls)
        {
            out << gpu.total / gpu.calls;
        }
        else
        {
            out << "null";
        }
        out << ",\"max\":";
        if (gpu.calls)
        {
            out << gpu.maximum;
        }
        else
        {
            out << "null";
        }
        out << "},\"cpu_inclusive_ms\":{";
#define GAME_PERF_NAME(id, name) name,
        static const char* timerNames[] = {GAME_PERF_TIMERS(GAME_PERF_NAME)};
        static const char* counterNames[] = {GAME_PERF_COUNTERS(GAME_PERF_NAME)};
#undef GAME_PERF_NAME
        for (size_t i = 0; i < times.size(); ++i)
        {
            if (i)
            {
                out << ',';
            }
            out << '"' << timerNames[i] << "\":{\"total\":" << times[i].total
                << ",\"max\":" << times[i].maximum << ",\"calls\":" << times[i].calls
                << ",\"draw_submissions\":" << times[i].draws
                << ",\"logical_primitives\":" << times[i].primitives << '}';
        }
        out << "},\"counters\":{";
        for (size_t i = 0; i < counts.size(); ++i)
        {
            if (i)
            {
                out << ',';
            }
            out << '"' << counterNames[i] << "\":" << counts[i];
        }
        out << "},\"profiler_previous_write_ms\":" << previousWriteMs << '}';
        // Summary cadence only; avoid flooding the console on every frame.
        auto average = [&](Timer timer)
        {
            const auto& duration = times[size_t(timer)];
            return duration.calls ? duration.total / duration.calls : 0.0;
        };
        std::fprintf(stdout,
                     "[PERF] %s scene=%s paused=%d actors=%llu seed=%u "
                     "FPS=%.2f frame=%.2fms p95=%.2fms max=%.2fms\n",
                     event,
                     mode.c_str(),
                     paused ? 1 : 0,
                     static_cast<unsigned long long>(actorCount),
                     mapSeed,
                     total > 0 ? frames.size() * 1000.0 / total : 0.0,
                     frames.empty() ? 0.0 : total / frames.size(),
                     percentile(.95),
                     sorted.empty() ? 0.0 : sorted.back());
        std::fprintf(stdout,
                     "  CPU ms/call: display=%.2f update=%.2f build=%.2f "
                     "render=%.2f swap=%.2f collision=%.2f enemies=%.2f\n",
                     average(Timer::Display),
                     average(Timer::Update),
                     average(Timer::FrameBuild),
                     average(Timer::Render),
                     average(Timer::Swap),
                     average(Timer::CollisionRefresh),
                     average(Timer::Enemies));
        if (gpu.calls)
        {
            std::fprintf(stdout,
                         "  GPU delayed: mean=%.2fms max=%.2fms samples=%llu\n",
                         gpu.total / gpu.calls,
                         gpu.maximum,
                         static_cast<unsigned long long>(gpu.calls));
        }
        else
        {
            std::fprintf(stdout, "  GPU: no samples (supported=%d)\n", gpuSupported ? 1 : 0);
        }
        std::fflush(stdout);
        Write(out.str());
        counts.fill(0);
        times.fill(Duration{});
        previousFrameTimes.fill(0);
        previousFrameCounts.fill(0);
        frames.clear();
        gpu = {};
        window = Clock::now();
    }

    void EndFrame()
    {
        if (!enabled)
        {
            return;
        }
        auto now = Clock::now();
        ++frameNumber;
        if (haveFrame)
        {
            double interval = Milliseconds(now - lastFrame);
            if (frames.size() < 4096)
            {
                frames.push_back(interval);
            }
            if (interval > 50 && Milliseconds(now - lastSpike) >= 500)
            {
                std::ostringstream event;
                event.imbue(std::locale::classic());
                event << "{\"schema_version\":1,\"event\":\"frame_budget_exceeded\",\"frame_id\":"
                      << frameNumber << ",\"frame_interval_ms\":" << interval
                      << ",\"threshold_ms\":50,\"scene\":\"" << mode << "\""
                      << ",\"session_elapsed_ms\":" << Milliseconds(now - sessionStart)
                      << ",\"cpu_since_previous_frame_ms\":{";
#define GAME_PERF_NAME(id, name) name,
                static const char* timerNames[] = {GAME_PERF_TIMERS(GAME_PERF_NAME)};
                static const char* counterNames[] = {GAME_PERF_COUNTERS(GAME_PERF_NAME)};
#undef GAME_PERF_NAME
                for (size_t i = 0; i < times.size(); ++i)
                {
                    if (i)
                    {
                        event << ',';
                    }
                    event << '"' << timerNames[i]
                          << "\":" << times[i].total - previousFrameTimes[i];
                }
                event << "},\"counters_since_previous_frame\":{";
                for (size_t i = 0; i < counts.size(); ++i)
                {
                    if (i)
                    {
                        event << ',';
                    }
                    event << '"' << counterNames[i] << "\":" << counts[i] - previousFrameCounts[i];
                }
                event << "}}";
                Write(event.str());
                lastSpike = now;
            }
        }
        haveFrame = true;
        lastFrame = now;
        for (size_t i = 0; i < times.size(); ++i)
        {
            previousFrameTimes[i] = times[i].total;
        }
        previousFrameCounts = counts;
        if (Milliseconds(now - window) >= 1000)
        {
            Summary();
        }
    }

    void Boundary(const char* nextMode, bool nextPaused)
    {
        if (mode != nextMode || paused != nextPaused)
        {
            Summary("scene_boundary");
            mode = nextMode;
            paused = nextPaused;
            haveFrame = false;
        }
    }

    void Stop()
    {
        Summary("session_end");
        enabled = false;
        sink = {};
    }
};

inline void Count(Counter id, std::uint64_t amount = 1)
{
    Profiler::Get().Count(id, amount);
}

class Scope
{
    Timer id;
    bool enabled;
    Clock::time_point start;
    std::uint64_t startDraws = 0, startPrimitives = 0;

public:
    explicit Scope(Timer timer)
        : id(timer),
          enabled(Profiler::Get().enabled)
    {
        if (enabled)
        {
            start = Clock::now();
            startDraws = Profiler::Get().Read(Counter::Draws);
            startPrimitives = Profiler::Get().Read(Counter::LogicalDraws);
        }
    }

    ~Scope()
    {
        if (enabled)
        {
            auto& profile = Profiler::Get();
            // A boundary flush inside a scope must not produce unsigned underflow.
            auto draws = profile.Read(Counter::Draws);
            auto primitives = profile.Read(Counter::LogicalDraws);
            profile.Time(id,
                         Milliseconds(Clock::now() - start),
                         draws >= startDraws ? draws - startDraws : draws,
                         primitives >= startPrimitives ? primitives - startPrimitives : primitives);
        }
    }

    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
};
} // namespace perf

#undef GAME_PERF_COUNTERS
#undef GAME_PERF_TIMERS
