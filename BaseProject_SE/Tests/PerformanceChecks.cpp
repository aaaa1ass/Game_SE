#include "../SimpleGame/LevelOne.h"
#include <cstdlib>
#include <iostream>

namespace
{
void Require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << message << '\n';
        std::exit(1);
    }
}
} // namespace

// Standalone logic checks: no OpenGL context or renderer required.
int main()
{
    game::SceneGraph scene;
    auto& parent = scene.Spawn("parent");
    auto& child = scene.Spawn("child", parent.Id());
    child.localTransform.position = {2, 3, 4};
    auto first = scene.World(child.Id());
    auto cached = scene.World(child.Id());
    Require(first.position.x == cached.position.x, "World cache changed value");
    parent.localTransform.position.x = 7;
    Require(scene.World(child.Id()).position.x == 9, "Parent mutation left stale world cache");
    parent.localTransform.scale.y = -2;
    Require(scene.World(child.Id()).position.y == -6, "Parent scale left stale world cache");
    child.localTransform.position.x = 5;
    Require(scene.World(child.Id()).position.x == 12, "Direct local mutation left stale cache");
    Require(scene.Hierarchy().size() == 2, "Hierarchy cache missing actor");
    scene.Destroy(child.Id());
    Require(scene.Hierarchy().size() == 1, "Hierarchy cache retained destroyed actor");
    scene.FlushDestroyed();

    tutorial::LevelOne level;
    level.props.clear();
    level.props.push_back({4, 3, 1, 1, 50, 0});
    auto wall = level.props.IdAt(0);
    auto blocked = level.map.Distances({3.5f, 3.5f});
    auto repeat = level.map.Distances({3.7f, 3.6f});
    Require(blocked == repeat && blocked[3 * 40 + 4] == -1, "Distance cache is inconsistent");
    level.scene.SetWorldPosition(wall, {10, 10, 0});
    auto moved = level.map.Distances({3.5f, 3.5f});
    Require(moved[3 * 40 + 4] == 1 && moved[10 * 40 + 10] == -1,
            "Moved collider left stale navigation");
    level.scene.Find(wall)->active = false;
    Require(level.map.Distances({3.5f, 3.5f})[10 * 40 + 10] >= 0,
            "Inactive collider left stale navigation");
    level.scene.Find(wall)->active = true;
    level.scene.Find(wall)->localTransform.rotation = 1.57079632679f;
    Require(!level.map.Walkable(9.5f, 10.5f), "Rotated collider missing from grid");
    level.scene.SetWorldPosition(wall, {-4, -4, 0});
    Require(level.collisions.Blocks(-4.5f, -3.5f, .1f), "Negative grid coordinates failed");
    auto revision = level.collisions.Revision();
    {
        tutorial::CollisionWorld::Scope snapshot(level.collisions);
        Require(level.collisions.Revision() == revision, "Unchanged snapshot rebuilt grid");
        level.scene.Destroy(wall);
        level.collisions.Refresh();
        Require(!level.collisions.Blocks(-4.5f, -3.5f, .1f), "Explicit snapshot refresh failed");
    }
    level.paused = true;
    level.Press('n');
    Require(level.map.Connected(), "Restart inside collision scope left stale grid");

    std::vector<std::string> records;
    auto& profile = perf::Profiler::Get();
    profile.Start(
        [&](const std::string& line)
        {
            records.push_back(line);
        });
    profile.Count(perf::Counter::Draws, 7);
    profile.Time(perf::Timer::Render, 2.5);
    profile.Summary();
    Require(records.size() == 1
                && records[0].find("\"render.draw_submissions\":7") != std::string::npos,
            "Draw metric missing from JSONL");
    Require(records[0].find("\"mean\":null") != std::string::npos,
            "Unavailable GPU sample was presented as zero");
    Require(records[0].find("\"total\":2.500") != std::string::npos, "Duration missing from JSONL");
    profile.Summary();
    Require(records[1].find("\"render.draw_submissions\":0") != std::string::npos,
            "Window counters did not reset");
    profile.Stop();
    auto count = records.size();
    profile.Count(perf::Counter::Draws);
    profile.Summary();
    Require(records.size() == count, "Disabled profiler wrote a record");
    std::cout << "Performance logic checks passed\n";
}
