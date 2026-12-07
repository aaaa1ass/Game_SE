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
    int hunters = 0;
    std::array<int, tutorial::LevelMap::RegionCount> huntersPerTown{};
    std::array<int, tutorial::LevelMap::RegionCount> doctorsPerTown{};
    for (auto id : game.scene.Hierarchy())
    {
        const auto* person =
            game.scene.Find(id)->GetComponent<tutorial::ActorData<tutorial::Person>>();
        if (person)
        {
            int region = game.map.RegionAt(person->value.home);
            Require(person->value.AtHome(), "NPC spawn position was not captured");
            hunters += person->value.autonomousHunt;
            huntersPerTown[region] += person->value.autonomousHunt;
            doctorsPerTown[region] += person->value.isDoctor;
            Require(!person->value.isDoctor || !person->value.autonomousHunt,
                    "Village doctor was also assigned to hunting");
        }
    }
    Require(hunters == 25, "Incorrect total number of village hunters");
    for (int region = 0; region < tutorial::LevelMap::RegionCount; ++region)
    {
        int expected = game.map.Kind(region) == tutorial::LevelMap::RegionKind::Safe ? 5 : 0;
        Require(huntersPerTown[region] == expected, "Village does not have exactly five hunters");
        Require(doctorsPerTown[region] == (expected ? 1 : 0),
                "Village does not have exactly one doctor");
    }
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
    tutorial::Person growth{};
    growth.health = 1;
    growth.AddExperience(150);
    Require(growth.characterLevel == 3 && growth.experience == 0 && growth.totalExperience == 150
                && growth.unspentPoints == 4,
            "NPC multi-level experience progression failed");
    Require(growth.health == 1 && growth.MaxHealth() == 124 && growth.AttackPower() == 18,
            "NPC level-up changed current health or failed to increase maximum health");
    Require(!growth.Allocate(3) && growth.unspentPoints == 4,
            "NPC accepted an invalid stat allocation");
    Require(growth.Allocate(0) && growth.Allocate(1) && growth.Allocate(2)
                && growth.AttackPower() == 21 && growth.health == 16 && growth.Defense() == 3,
            "NPC stat allocation failed");

    game.player = game.map.entrance;
    game.people.clear();
    game.enemies.clear();
    game.paused = game.journal = game.outcome = false;
    game.people.push_back({game.player.x, game.player.y, 0, L"전투 검사"});
    tutorial::Enemy npcTarget;
    npcTarget.position = npcTarget.home = game.player;
    game.enemies.push_back(npcTarget);
    auto npcId = game.people.IdAt(0);
    auto targetId = game.enemies.IdAt(0);
    int playerKills = game.kills;
    int playerExperience = game.totalExperience;
    Require(!game.AttackNpc(targetId, npcId), "NPC command accepted reversed actor types");
    Require(game.AttackNpc(npcId, targetId) && game.enemies.front().health == 28,
            "NPC melee damage failed");
    Require(!game.AttackNpc(npcId, targetId) && game.enemies.front().health == 28,
            "NPC attack ignored its cooldown");
    game.elapsed += .5f;
    game.enemies.front().position.x += 3;
    Require(!game.AttackNpc(npcId, targetId), "NPC attack ignored melee range");
    game.enemies.front().position = game.player;
    Require(game.AttackNpc(npcId, targetId), "NPC attack did not recover after cooldown");
    game.elapsed += .5f;
    Require(game.AttackNpc(npcId, targetId) && game.enemies.front().health == 0,
            "NPC failed to kill an enemy");
    Require(game.people.front().experience == 25 && game.people.front().kills == 1
                && game.kills == playerKills && game.totalExperience == playerExperience,
            "NPC kill reward was credited to the wrong character");
    Require(!game.AttackNpc(npcId, targetId) && game.people.front().experience == 25,
            "Dead enemy granted duplicate NPC experience");
    game.people.front().autonomousHunt = true;
    game.people.front().huntReplan = 0;
    game.people.push_back({84.5f, 84.5f, 0, L"대기 검사"});
    game.enemies.front().position = {77.5f, 83.5f};
    game.enemies.front().health = 42;
    game.enemies.front().respawn = 0;
    game.props.push_back({81, 82, 1, 3, 50, 0});
    game.collisions.Refresh();
    auto& hunter = game.people.front();
    game.paused = true;
    game.Update(.05f);
    Require(hunter.x == 83.5f && hunter.y == 83.5f, "Paused NPC continued hunting");
    game.paused = false;
    bool walked = false;
    for (int frame = 0; frame < 240 && hunter.kills == 1; ++frame)
    {
        game.Update(.05f);
        walked = walked || hunter.moving;
        Require(game.map.Walkable(hunter.x, hunter.y), "NPC hunter crossed an obstacle");
    }
    Require(walked && hunter.kills == 2 && hunter.characterLevel == 2,
            "NPC did not navigate around the wall, attack and level up autonomously");
    Require(game.people[1].x == 84.5f && game.people[1].y == 84.5f,
            "NPC without autonomous hunting moved");
    Require(game.kills == playerKills && game.totalExperience == playerExperience,
            "Autonomous NPC kill changed player progression");
    game.props.clear();
    game.people.clear();
    game.enemies.clear();
    game.map.blocked.fill(0);
    game.player = {77.5f, 83.5f};
    game.people.push_back({75.5f, 83.5f, 0, L"피격 검사"});
    tutorial::Enemy attacker;
    attacker.position = attacker.home = attacker.waypoint = {75, 83.5f};
    attacker.cooldown = 0;
    game.enemies.push_back(attacker);
    game.SyncRegion();
    npcId = game.people.IdAt(0);
    auto& victim = game.people.front();
    auto& attacking = game.enemies.front();
    game.Update(.01f);
    Require(attacking.targetId == npcId && attacking.windup > 0,
            "Enemy did not wind up against the nearest NPC");
    attacking.windup = .01f;
    int beforePlayerHealth = game.health;
    game.Update(.02f);
    Require(victim.health == 88 && victim.hurtFlash > 0 && game.health == beforePlayerHealth,
            "Enemy did not apply NPC defense or damaged the wrong target");

    attacking.cooldown = 0;
    game.Update(.01f);
    Require(attacking.windup > 0, "NPC attack windup did not restart");
    game.player = {75.1f, 83.5f};
    game.Update(.01f);
    Require(attacking.targetId == game.playerId && attacking.windup > .5f,
            "Target switch reused an attack windup from the previous target");
    attacking.windup = .01f;
    beforePlayerHealth = game.health;
    game.Update(.02f);
    Require(game.health
                    == beforePlayerHealth - (std::max)(1, attacking.AttackPower() - game.Defense())
                && victim.health == 88,
            "Enemy did not attack the nearer player");

    game.player = game.map.entrance;
    attacking.cooldown = 0;
    game.Update(.01f);
    Require(attacking.targetId == npcId && attacking.windup > 0,
            "Safe player prevented enemy from targeting an exposed NPC");
    victim.health = 1;
    victim.moving = true;
    victim.huntPath.push_back({76.5f, 83.5f});
    attacking.windup = .01f;
    game.Update(.02f);
    Require(victim.health == 0 && !victim.moving && victim.huntPath.empty(),
            "Defeated NPC continued its combat movement");
    game.Update(.01f);
    Require(attacking.targetId == game::NoActor, "Enemy kept a defeated NPC as its target");
    Require(!game.AttackNpc(npcId, game.enemies.IdAt(0)), "Defeated NPC could still attack");

    victim.health = victim.MaxHealth();
    victim.x = 80.5f;
    victim.y = 83.5f;
    game.Update(.01f);
    Require(attacking.targetId == game::NoActor, "Enemy targeted NPC inside a safe district");
    victim.x = 77.5f;
    game.scene.Find(npcId)->active = false;
    game.Update(.01f);
    Require(attacking.targetId == game::NoActor, "Enemy targeted an inactive NPC");
    game.scene.Find(npcId)->active = true;
    attacking.returning = false;
    attacking.returnPath.clear();
    attacking.position = attacking.waypoint = {72.5f, 83.5f};
    game.props.push_back({74, 82, 1, 3, 50, 0});
    game.SyncRegion();
    game.Update(.05f);
    Require(attacking.targetId == npcId && attacking.moving
                && game.map.Walkable(attacking.position.x, attacking.position.y),
            "Enemy did not route toward an NPC around an obstacle");
    auto enemyDistances = game.map.Distances({77.5f, 83.5f}, true);
    Require(enemyDistances[83 * tutorial::LevelMap::Width + 80] == -1,
            "Enemy navigation crossed a safe district");
    auto regularDistances = game.map.Distances({77.5f, 83.5f});
    Require(regularDistances[83 * tutorial::LevelMap::Width + 80] >= 0,
            "Enemy safe-zone avoidance leaked into regular navigation cache");
    tutorial::Person threshold{};
    threshold.health = 25;
    Require(!threshold.LowHealth(), "Exactly 25 percent health triggered retreat");
    threshold.health = 24;
    Require(threshold.LowHealth(), "Health below 25 percent did not trigger retreat");
    threshold.health = 25;
    threshold.AddExperience(50);
    Require(threshold.health == 25 && threshold.MaxHealth() == 112 && threshold.LowHealth(),
            "Level-up healed NPC or used a stale maximum-health retreat threshold");

    game.people.clear();
    game.enemies.clear();
    game.props.clear();
    game.player = game.map.entrance;
    game.people.push_back({83.5f, 83.5f, 0, L"복귀 검사"});
    auto returningId = game.people.IdAt(0);
    auto& returning = game.people.front();
    returning.autonomousHunt = true;
    returning.x = 77.5f;
    returning.health = 24;
    game.props.push_back({81, 82, 1, 3, 50, 0});
    game.SyncRegion();
    game.Update(.05f);
    Require(returning.returningHome && returning.huntTarget == game::NoActor,
            "Low-health NPC did not abandon hunting");
    game.player = {163.5f, 163.5f};
    game.SyncRegion();
    Require(game.scene.IsActive(returningId),
            "Returning NPC stopped outside player processing range");
    for (int frame = 0; frame < 240 && !returning.AtHome(); ++frame)
    {
        game.Update(.05f);
        Require(game.map.Walkable(returning.x, returning.y), "Returning NPC crossed an obstacle");
    }
    Require(returning.AtHome() && returning.health == 24,
            "NPC did not return to its original spawn without healing");
    game.player = game.map.entrance;
    game.SyncRegion();
    tutorial::Enemy nearby;
    nearby.position = nearby.home = {83.5f, 83.5f};
    game.enemies.push_back(nearby);
    for (int frame = 0; frame < 25; ++frame)
    {
        game.Update(.05f);
    }
    Require(returning.AtHome() && returning.health == 24 && !returning.moving
                && game.enemies.front().health == nearby.health,
            "Low-health NPC resumed hunting or healed after arriving home");
    Require(!game.AttackNpc(returningId, game.enemies.IdAt(0)),
            "Retreating NPC accepted an explicit attack command");
    game.paused = true;
    game.Update(.05f);
    Require(returning.AtHome(), "Paused NPC moved after retreat");
    game.paused = false;
    returning.health = 25;
    game.Update(.05f);
    Require(returning.returningHome && returning.awaitingTreatment,
            "Partially recovered NPC left before completing treatment");
    returning.health = returning.MaxHealth();
    game.Update(.05f);
    Require(!returning.returningHome, "Fully recovered NPC stayed locked in retreat at home");

    game.people.clear();
    game.enemies.clear();
    game.props.clear();
    game.player = game.map.entrance;
    game.people.push_back({83.5f, 83.5f, 0, L"치료 검사"});
    game.people.push_back({84, 83.5f, 0, L"의사 검사"});
    auto& patient = game.people[0];
    auto& doctor = game.people[1];
    patient.characterLevel = 2;
    patient.health = 50;
    patient.autonomousHunt = true;
    doctor.isDoctor = true;
    game.SyncRegion();
    for (int frame = 0; frame < 20; ++frame)
    {
        game.Update(.05f);
    }
    Require(patient.health == 61 && patient.receivingTreatment && doctor.treating,
            "Doctor did not heal ten percent of maximum health per second");
    Require(patient.awaitingTreatment && patient.AtHome() && !patient.moving,
            "Wounded hunter did not wait for treatment");
    Require(doctor.treatmentTime > .9f && !doctor.moving,
            "Doctor treatment animation did not advance");
    game.paused = true;
    game.Update(1.f);
    Require(patient.health == 61, "Doctor continued healing while paused");
    game.paused = false;
    for (int frame = 0; frame < 80; ++frame)
    {
        game.Update(.05f);
    }
    Require(patient.health == 106, "Fractional healing was lost across frames");
    patient.health = 50;
    doctor.healRemainder = 0;
    for (int frame = 0; frame < 100; ++frame)
    {
        game.Update(.01f);
    }
    Require(patient.health == 61, "Healing rate changed with update interval");
    patient.health = patient.MaxHealth() - 1;
    game.Update(.2f);
    Require(patient.health == patient.MaxHealth() && !patient.awaitingTreatment,
            "Doctor overhealed or failed to finish treatment");
    patient.health = 50;
    patient.x = 79.5f;
    game.Update(.05f);
    Require(patient.health == 50 && !patient.receivingTreatment,
            "Doctor healed a patient outside the safe district");
    patient.x = 83.5f;
    patient.health = 0;
    game.Update(.05f);
    Require(patient.health == 0 && !doctor.treating, "Doctor revived a defeated NPC");
    patient.health = 50;
    doctor.health = 0;
    game.Update(.05f);
    Require(patient.health == 50, "Defeated doctor continued healing");
    doctor.health = doctor.MaxHealth();
    doctor.x = 88.5f;
    doctor.patientId = game::NoActor;
    game.props.push_back({85, 82, 1, 3, 50, 0});
    game.SyncRegion();
    game.Update(.05f);
    Require(doctor.moving && patient.health == 50 && !doctor.treating,
            "Doctor healed remotely instead of approaching the patient");
    bool startedHealing = false;
    for (int frame = 0; frame < 160 && !startedHealing; ++frame)
    {
        game.Update(.05f);
        Require(game.map.Walkable(doctor.x, doctor.y)
                    && game.map.RegionAt({doctor.x, doctor.y}) == game.map.RegionAt(doctor.home),
                "Doctor crossed an obstacle or left its village");
        startedHealing = patient.receivingTreatment;
    }
    Require(startedHealing, "Doctor did not navigate around an obstacle to treat the patient");
    game.people.push_back({83.5f, 84.5f, 0, L"다음 환자"});
    auto& nextPatient = game.people[2];
    nextPatient.health = 50;
    patient.health = patient.MaxHealth() - 1;
    game.Update(.2f);
    Require(patient.health == patient.MaxHealth() && nextPatient.health == 50,
            "Doctor treated multiple patients at the same time");
    game.Update(.05f);
    Require(doctor.patientId == game.people.IdAt(2), "Doctor did not select the next wounded NPC");
    auto doctorId = game.people.IdAt(1);
    game.player = {163.5f, 163.5f};
    game.SyncRegion();
    Require(game.scene.IsActive(doctorId),
            "Village doctor stopped while an offscreen patient was waiting");
    std::cout << "Level one logic checks passed\n";
}
