#pragma once
#include "LevelOne.h"
#include <cstdio>
#include <locale>
#include <sstream>
#include "PlatformIO.h"

namespace monitoring
{
inline std::string Quote(const std::string& value)
{
    std::string result = "\"";
    const char* digits = "0123456789abcdef";
    for (unsigned char c : value)
    {
        if (c == '"' || c == '\\')
        {
            result += '\\';
            result += char(c);
        }
        else if (c < 32)
        {
            result += "\\u00";
            result += digits[c >> 4];
            result += digits[c & 15];
        }
        else
        {
            result += char(c);
        }
    }
    return result + '"';
}

inline std::string Optional(const std::string& value)
{
    return value.empty() ? "null" : Quote(value);
}

inline void Number(std::ostream& out, double value)
{
    if (std::isfinite(value))
    {
        out << value;
    }
    else
    {
        out << "null";
    }
}

inline void Town(std::ostream& out,
                 const tutorial::Game& world,
                 const tutorial::LevelOne* level,
                 const char* id,
                 const char* name,
                 bool current)
{
    size_t population = 0;
    size_t activeNpcs = 0;
    size_t mobs = 0;
    size_t mobSlots = 0;
    std::ostringstream npcs;
    npcs.imbue(std::locale::classic());
    for (auto actorId : world.scene.Hierarchy())
    {
        perf::Count(perf::Counter::MonitorActors);
        const auto* actor = world.scene.Find(actorId);
        const auto* person = actor->GetComponent<tutorial::ActorData<tutorial::Person>>();
        const auto* enemy = actor->GetComponent<tutorial::ActorData<tutorial::Enemy>>();
        bool active = world.scene.IsActive(actorId);
        if (enemy)
        {
            ++mobSlots;
            if (active && enemy->value.health > 0)
            {
                ++mobs;
            }
        }
        if (!person)
        {
            continue;
        }
        if (population++)
        {
            npcs << ',';
        }
        activeNpcs += active ? 1 : 0;
        const auto position = world.scene.World(actorId).position;
        npcs << "{\"id\":" << Quote(std::to_string(actorId)) << ",\"kind\":" << person->value.kind
             << ",\"active\":" << (active ? "true" : "false")
             << ",\"status\":" << Quote(active ? "present" : "inactive") << ",\"role\":"
             << Quote(actorId == world.witnessId   ? "witness"
                      : actorId == world.suspectId ? "investigation_subject"
                                                   : "citizen")
             << ",\"is_objective\":" << (actorId == world.TargetId() ? "true" : "false")
             << ",\"position\":{\"x\":";
        Number(npcs, position.x);
        npcs << ",\"y\":";
        Number(npcs, position.y);
        npcs << ",\"z\":";
        Number(npcs, position.z);
        npcs << "}}";
    }
    out << "{\"id\":" << Quote(id) << ",\"name\":" << Quote(name)
        << ",\"current\":" << (current ? "true" : "false") << ",\"population\":" << population
        << ",\"npc_count\":" << population << ",\"active_npc_count\":" << activeNpcs
        << ",\"mob_count\":" << mobs << ",\"mob_slots\":" << mobSlots
        << ",\"atmosphere\":" << Optional(world.town.atmosphere)
        << ",\"alignment\":" << Optional(world.town.alignment) << ",\"rumors\":";
    if (!world.town.rumorsKnown)
    {
        out << "null";
    }
    else
    {
        out << '[';
        bool first = true;
        for (const auto& rumor : world.town.rumors)
        {
            if (!first)
            {
                out << ',';
            }
            first = false;
            out << Quote(rumor);
        }
        out << ']';
    }
    out << ",\"paused\":" << (world.paused || world.journal || world.outcome ? "true" : "false")
        << ",\"quest_stage\":" << world.stage << ",\"outcome\":" << world.outcome
        << ",\"map_seed\":" << (level ? level->map.seed : 0) << ",\"npcs\":[" << npcs.str() << "]}";
}

// One bounded snapshot per second; no network calls or renderer access in the game.
class Publisher
{
    platform::fs::path path;
    perf::Clock::time_point next{};
    unsigned long long sequence = 0;

public:
    void Start()
    {
        if (platform::Disabled("GAME_SE_MONITOR"))
        {
            return;
        }
        const auto directory = platform::DataDirectory("Monitor");
        if (!directory.empty())
        {
            path = directory / ("world_" + std::to_string(platform::ProcessId()) + ".json");
        }
    }

    void Update(const tutorial::Game& city, const tutorial::LevelOne& level, bool levelMode)
    {
        auto now = perf::Clock::now();
        if (path.empty() || now < next)
        {
            return;
        }
        next = now + std::chrono::seconds(1);
        perf::Scope profile(perf::Timer::MonitorSnapshot);
        auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::system_clock::now().time_since_epoch())
                             .count();
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << "{\"schema_version\":1,\"event\":\"world_snapshot\",\"sequence\":" << ++sequence
            << ",\"process_id\":" << platform::ProcessId() << ",\"timestamp_ms\":" << timestamp
            << ",\"towns\":[";
        Town(out, city, nullptr, "tutorial", "제9구역 · 튜토리얼", !levelMode);
        out << ',';
        Town(out, level, &level, "level_one", "사냥 구역 · 레벨 1", levelMode);
        out << "]}";
        auto json = out.str();
        perf::Scope publishProfile(perf::Timer::MonitorPublish);
        auto temporary = path;
        temporary += ".tmp";
        auto* file = platform::Open(temporary, true);
        bool ok = file != nullptr;
        if (ok)
        {
            ok = fwrite(json.data(), 1, json.size(), file) == json.size();
            int closed = fclose(file);
            ok = ok && closed == 0;
        }
        if (ok)
        {
            ok = platform::Replace(temporary, path);
        }
        if (!ok)
        {
            perf::Count(perf::Counter::MonitorFailures);
            std::fprintf(stderr, "World monitor write failed; monitoring disabled.\n");
            platform::RemoveTemporary(temporary);
            path.clear();
        }
        else
        {
            perf::Count(perf::Counter::MonitorBytes, json.size());
        }
    }
};
} // namespace monitoring
