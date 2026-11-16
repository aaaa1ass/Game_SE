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

bool Near(float a, float b)
{
    return std::abs(a - b) < .001f;
}
} // namespace

int main()
{
    tutorial::Game city;
    Require(city.scene.Find(city.playerId)->GetComponent<tutorial::ActorData<tutorial::Point>>()
                != nullptr,
            "Player has no Actor-owned data");
    Require(city.scene.Find(city.terrainId) && city.scene.Find(city.rainId)
                && city.scene.Find(city.markerId),
            "Missing environment actors");
    auto propId = city.props.IdAt(0);
    auto copy = city.props[0];
    float original = city.props[0].x;
    copy.x += 100;
    Require(Near(city.props[0].x, original), "Detached model copy changed its Actor");
    auto& group = city.scene.Spawn("District");
    group.localTransform.position = {5, 2, 0};
    Require(city.scene.Attach(propId, group.Id()), "Prop attach failed");
    Require(Near(city.props[0].x, original + 5), "Gameplay did not inherit parent translation");
    city.props[0].x += 1;
    Require(Near(city.scene.World(propId).position.x, original + 6),
            "Gameplay did not write Actor transform");
    auto size = city.props.size();
    group.visible = false;
    Require(city.props.size() == size, "Visibility changed gameplay membership");
    auto visible = city.scene.RenderOrder();
    Require(std::find(visible.begin(), visible.end(), propId) == visible.end(),
            "Hidden parent still rendered");
    group.active = false;
    Require(city.props.size() + 1 == size, "Inactive parent did not suspend gameplay");
    group.active = true;
    group.visible = true;
    city.scene.Destroy(group.Id());
    city.scene.FlushDestroyed();
    Require(!city.scene.Find(propId) && city.props.size() + 1 == size,
            "Destroyed branch still owned by typed view");

    tutorial::LevelOne level;
    level.props.clear();
    level.enemies.clear();
    level.drops.clear();
    level.numbers.clear();
    level.player = {3.5f, 3.5f};
    Require(Near(level.scene.World(level.playerId).position.x, 3.5f),
            "Player position is not Actor-backed");
    level.props.push_back({4, 3, 1, 1, 50, 0});
    auto wall = level.props.IdAt(0);
    Require(!level.map.ClearLine({3.5f, 3.5f}, {5.5f, 3.5f}), "Wall did not block combat");
    level.scene.SetWorldPosition(wall, {10, 10, 0});
    Require(level.map.ClearLine({3.5f, 3.5f}, {5.5f, 3.5f}),
            "Moved wall left stale tile collision");
    Require(!level.map.Walkable(10.5f, 10.5f), "Moved wall has no new collision");
    level.scene.Find(wall)->active = false;
    Require(level.map.Walkable(10.5f, 10.5f), "Inactive wall still collides");

    level.drops = {{{3.5f, 3.5f}, 0}, {{8.5f, 8.5f}, 1}};
    auto collected = level.drops.IdAt(0);
    auto remaining = level.drops.IdAt(1);
    level.Press('e');
    Require(!level.scene.Find(collected) && level.scene.Find(remaining),
            "Pickup did not destroy exactly one Actor");
    Require(level.drops.IdAt(0) == remaining, "Pickup changed remaining Actor identity");
    level.scene.FlushDestroyed();
    Require(level.drops.size() == 1, "Typed view retained destroyed item");
    level.numbers.push_back({level.player, L"expired", .001f, false});
    level.numbers.push_back({level.player, L"live", 1.f, false});
    auto number = level.numbers.IdAt(1);
    level.Update(.016f);
    Require(level.numbers.size() == 1 && level.numbers.IdAt(0) == number,
            "Floating text expiration changed surviving identity");

    auto oldPlayer = level.playerId;
    level.scene.Destroy(oldPlayer);
    level.scene.FlushDestroyed();
    level.Update(.016f);
    level.Start();
    Require(level.playerId != oldPlayer && level.scene.Find(level.playerId)
                && !level.scene.Find(oldPlayer),
            "Restart left stale player identity");
    Require(level.scene.Find(level.attackId)->Parent() == level.playerId,
            "Attack effect did not follow player ownership");
    std::cout << "World Actor checks passed\n";
}
