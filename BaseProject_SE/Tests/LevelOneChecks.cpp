#include "../SimpleGame/LevelOne.h"
#include <cstdlib>
#include <iostream>
#include <memory>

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

int main()
{
    auto mapStorage = std::make_unique<tutorial::LevelMap>();
    auto& map = *mapStorage;
    int safeCount = 0, huntingCount = 0, bossCount = 0;
    for (int region = 0; region < tutorial::LevelMap::RegionCount; ++region)
    {
        auto kind = map.Kind(region);
        safeCount += kind == tutorial::LevelMap::RegionKind::Safe;
        huntingCount += kind == tutorial::LevelMap::RegionKind::Hunting;
        bossCount += kind == tutorial::LevelMap::RegionKind::Boss;
    }
    Require(safeCount == 5 && huntingCount == 20 && bossCount == 0,
            "Incorrect open world district layout");
    Require(map.Safe({83.5f, 83.5f}) && map.Safe({83.5f, 3.5f}) && map.Safe({3.5f, 83.5f})
                && map.Safe({163.5f, 83.5f}) && map.Safe({83.5f, 163.5f}),
            "Safe districts are not separated");
    for (unsigned seed = 0; seed < 100; ++seed)
    {
        map.Generate(seed);
        Require(map.Connected(), "Disconnected floor");
        auto distances = map.Distances(map.entrance);
        for (const auto& floor : map.floors)
        {
            Require(map.Walkable(floor.x, floor.y), "Insufficient floor clearance");
            Require(distances[int(floor.y) * map.Width + int(floor.x)] >= 0,
                    "Unreachable spawn tile");
            const int directions[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (const auto& direction : directions)
            {
                tutorial::Point next{floor.x + direction[0], floor.y + direction[1]};
                if (map.Open(int(next.x), int(next.y)))
                {
                    Require(map.ClearLine(floor, next, .22f), "Blocked neighbor connection");
                }
            }
        }
    }

    for (int center = 0; center < tutorial::LevelMap::RegionCount; ++center)
    {
        int selected = 0;
        for (int region = 0; region < tutorial::LevelMap::RegionCount; ++region)
        {
            selected += map.InProcessingRange(region, center);
        }
        int column = center % tutorial::LevelMap::RegionColumns;
        int row = center / tutorial::LevelMap::RegionColumns;
        int expectedColumns = column == 0 || column == 4 ? 2 : 3;
        int expectedRows = row == 0 || row == 4 ? 2 : 3;
        Require(selected == expectedColumns * expectedRows, "Incorrect neighborhood size");
    }
    auto gameStorage = std::make_unique<tutorial::LevelOne>();
    auto& game = *gameStorage;
    int bosses = 0;
    std::array<int, tutorial::LevelMap::RegionCount> populations{};
    for (auto id : game.scene.Hierarchy())
    {
        const auto* data =
            game.scene.Find(id)->GetComponent<tutorial::ActorData<tutorial::Enemy>>();
        if (!data)
        {
            continue;
        }
        const auto& enemy = data->value;
        Require(!game.map.Safe(enemy.home), "Enemy spawned inside safe district");
        ++populations[game.map.RegionAt(enemy.home)];
        if (enemy.boss)
        {
            ++bosses;
            Require(enemy.health == 420 && game.map.RegionAt(enemy.home) == 15,
                    "Boss has incorrect health or district");
        }
    }
    Require(bosses == 0, "Unexpected boss");
    for (int region = 0; region < tutorial::LevelMap::RegionCount; ++region)
    {
        if (game.map.Kind(region) == tutorial::LevelMap::RegionKind::Hunting)
        {
            Require(populations[region] == 20, "Hunting district population missing");
        }
    }
    Require(game.map.RegionAt(game.player) == 12, "Player must start in center district");
    std::array<int, tutorial::LevelMap::RegionCount> citizens{};
    std::vector<std::wstring> names;
    for (auto id : game.scene.Hierarchy())
    {
        const auto* data =
            game.scene.Find(id)->GetComponent<tutorial::ActorData<tutorial::Person>>();
        if (!data)
        {
            continue;
        }
        const auto& person = data->value;
        tutorial::Point p{person.x, person.y};
        Require(game.map.Safe(p) && game.map.Walkable(p.x, p.y), "Invalid citizen placement");
        Require(person.name.size() == 3, "Missing Korean name");
        Require(std::find(names.begin(), names.end(), person.name) == names.end(),
                "Duplicate citizen name");
        names.push_back(person.name);
        ++citizens[game.map.RegionAt(p)];
    }
    for (int region = 0; region < tutorial::LevelMap::RegionCount; ++region)
    {
        Require(citizens[region]
                    == (game.map.Kind(region) == tutorial::LevelMap::RegionKind::Safe ? 20 : 0),
                "Incorrect citizen population");
    }
    Require(game.people.size() == 20 && game.enemies.size() == 160,
            "Inactive regions still exposed");
    game.player = {3.5f, 3.5f};
    game.SyncRegion();
    Require(game.people.empty() && game.enemies.size() == 80, "Region activation failed");
    for (auto id : game.regionActors)
    {
        const auto* actor = game.scene.Find(id);
        if (actor->GetComponent<tutorial::ActorData<tutorial::Enemy>>()
            || actor->GetComponent<tutorial::ActorData<tutorial::Prop>>())
        {
            auto p = game.scene.World(id).position;
            Require(game.map.InProcessingRange(game.map.RegionAt({p.x, p.y}), game.CurrentRegion()),
                    "Remote actor selected for processing");
        }
    }
    auto& respawning = game.enemies.front();
    tutorial::Point death = respawning.position;
    int homeRegion = game.map.RegionAt(respawning.home);
    respawning.health = 0;
    respawning.respawn = 1;
    game.player = {163.5f, 163.5f};
    game.SyncRegion();
    game.Update(.5f);
    Require(respawning.respawn == 1, "Inactive respawn timer advanced");
    game.player = death;
    game.SyncRegion();
    game.Update(.5f);
    Require(respawning.health == 0, "Enemy respawned too early");
    for (int attempt = 0; attempt < 20 && respawning.health == 0; ++attempt)
    {
        game.Update(.1f);
    }
    Require(respawning.health == respawning.maxHealth, "Enemy did not respawn quickly");
    Require(game.map.RegionAt(respawning.position) == homeRegion
                && !game.map.Safe(respawning.position),
            "Respawn changed district");
    float respawnDx = respawning.position.x - death.x;
    float respawnDy = respawning.position.y - death.y;
    Require(respawnDx * respawnDx + respawnDy * respawnDy >= 9,
            "Enemy respawned near death location");
    game.props.clear();
    game.map.blocked.fill(0);
    game.player = {3.5f, 3.5f};
    game.aim = {1, 0};
    game.enemies.clear();
    for (int kill = 0; kill < 6; ++kill)
    {
        tutorial::Enemy enemy;
        enemy.position = {4.5f, 3.5f};
        enemy.home = enemy.waypoint = enemy.position;
        enemy.health = 1;
        game.enemies = {enemy};
        game.attackCooldown = 0;
        game.Press('f');
        Require(game.enemies.front().health == 0, "Attack did not hit");
        int experience = game.totalExperience;
        game.attackCooldown = 0;
        game.Press('f');
        Require(game.totalExperience == experience, "Dead enemy rewarded twice");
    }
    Require(game.characterLevel == 3 && game.totalExperience == 150,
            "Incorrect experience progression");
    Require(game.unspentPoints == 4, "Incorrect growth points");
    game.drops = {{{3.5f, 3.5f}, 0}};
    game.Press('e');
    game.Press('e');
    Require(game.itemsCollected == 1 && game.salvage == 1, "Duplicate item pickup");
    game.Press('c');
    game.Press('1');
    game.Press('2');
    game.Press('3');
    game.Press('1');
    game.Press('1');
    Require(game.unspentPoints == 0 && game.pointsSpent == 4, "Points overspent");
    Require(game.AttackPower() == 24 && game.MaxHealth() == 139 && game.Defense() == 3,
            "Incorrect derived stats");
    Require(game.completed, "Level objective not completed");
    game.Press('c');
    int potions = game.potions;
    game.Press('q');
    Require(game.potions == potions, "Potion consumed at full health");
    game.health -= 50;
    game.Press('q');
    Require(game.health == game.MaxHealth() - 5 && game.potions == potions - 1,
            "Incorrect potion recovery");

    game.props.push_back({4, 3, 1, 1, 50, 0});
    tutorial::Enemy behindWall;
    behindWall.position = {5.1f, 3.5f};
    game.enemies = {behindWall};
    game.attackCooldown = 0;
    game.Press('f');
    Require(game.enemies.front().health == 42, "Attack crossed a wall");
    game.drops = {{{4.9f, 3.5f}, 0}};
    game.Press('e');
    Require(game.drops.size() == 1, "Pickup crossed a wall");
    game.props.clear();
    game.player = game.map.entrance;
    tutorial::Enemy distantEnemy;
    distantEnemy.position = distantEnemy.home = distantEnemy.waypoint = {110.5f, 110.5f};
    distantEnemy.flash = 1;
    game.enemies = {distantEnemy};
    game.SyncRegion();
    auto& distantState = game.enemies.front();
    game.Update(.1f);
    Require(distantState.flash == 1, "Distant enemy was updated");
    game.player = {109.5f, 110.5f};
    game.SyncRegion();
    game.Update(.1f);
    Require(distantState.flash < 1, "Nearby enemy did not resume updating");
    game.player = {80.5f, 83.5f};
    tutorial::Enemy boundaryEnemy;
    boundaryEnemy.position = boundaryEnemy.home = boundaryEnemy.waypoint = {79.5f, 83.5f};
    boundaryEnemy.windup = .01f;
    game.enemies = {boundaryEnemy};
    auto& boundaryState = game.enemies.front();
    int safeHealth = game.health;
    game.Update(.02f);
    Require(game.health == safeHealth, "Enemy attack damaged player inside safe district");
    Require(!game.map.Safe(boundaryState.position), "Enemy entered safe district");
    std::cout << "Level one logic checks passed\n";
}
