#pragma once
#include "LevelMap.h"

namespace tutorial
{
class LevelOne : public Game
{
    std::array<int, LevelMap::CellCount> navigation;
    float navigationTimer = 0;
    bool playerWasSafe = true;
    unsigned run = 0;
    static constexpr float SimulationRadius = 18.f;
    static constexpr float EnemyChaseRadius = 10.f;
    // Temporary profiling switch: terrain collision remains enabled.
    static constexpr bool EnemyCollisionEnabled = false;
    int processingRegion = -1;
    std::uint64_t indexedStructureRevision = 0;
    std::mt19937 populationRandom;
    std::array<std::vector<Point>, LevelMap::RegionCount> regionFloors;

    static void RecordEnemyStep(Enemy& enemy, Point destination)
    {
        if (destination.x == enemy.position.x && destination.y == enemy.position.y)
        {
            return;
        }
        // Keep actual axis movement so reversing the path preserves corner clearance.
        if (!enemy.returnPath.empty())
        {
            Point previous = enemy.returnPath.back();
            bool sameX = previous.x == enemy.position.x && previous.x == destination.x;
            bool sameY = previous.y == enemy.position.y && previous.y == destination.y;
            float dot = (enemy.position.x - previous.x) * (destination.x - enemy.position.x)
                        + (enemy.position.y - previous.y) * (destination.y - enemy.position.y);
            if ((sameX || sameY) && dot > 0)
            {
                return;
            }
        }
        enemy.returnPath.push_back(enemy.position);
        perf::Count(perf::Counter::EnemyReturnPoints);
    }

    static void SetEnemySpawn(Enemy& enemy, Point position)
    {
        constexpr float safeHalfSize = LevelMap::RegionSize * .5f;
        constexpr float distancePerLevel = 16.f;
        constexpr int maxEnemyLevel = 5;
        const float dx =
            (std::max)(0.f, std::abs(position.x - LevelMap::Width * .5f) - safeHalfSize);
        const float dy =
            (std::max)(0.f, std::abs(position.y - LevelMap::Height * .5f) - safeHalfSize);
        const float distance = std::sqrt(dx * dx + dy * dy);

        enemy.position = enemy.home = enemy.waypoint = position;
        enemy.returnPath.clear();
        enemy.returning = false;
        enemy.level = (std::min)(maxEnemyLevel, 1 + int(distance / distancePerLevel));
        enemy.maxHealth = Enemy::BaseHealth + Enemy::BaseHealth * (enemy.level - 1) / 4;
        enemy.health = enemy.maxHealth;
    }

    bool RespawnEnemy(Enemy& enemy)
    {
        perf::Scope profile(perf::Timer::EnemyRespawn);
        int homeRegion = map.RegionAt(enemy.home);
        if (!map.InProcessingRange(homeRegion, CurrentRegion()))
        {
            return false;
        }
        const auto& cells = regionFloors[homeRegion];
        if (cells.empty())
        {
            return false;
        }
        // Bound work per frame and retry if all sampled locations are occupied.
        for (int attempt = 0; attempt < 32; ++attempt)
        {
            perf::Count(perf::Counter::RespawnCandidates);
            Point p = cells[populationRandom() % cells.size()];
            float dx = p.x - enemy.position.x;
            float dy = p.y - enemy.position.y;
            if (dx * dx + dy * dy < 9 || Distance(p) < 4 || !map.EnemySpawnAllowed(p)
                || !map.Walkable(p.x, p.y) || !EnemyPathClear(enemy, p, p))
            {
                continue;
            }
            SetEnemySpawn(enemy, p);
            enemy.cooldown = 1;
            enemy.windup = enemy.flash = enemy.animation = 0;
            perf::Count(perf::Counter::EnemyRespawns);
            return true;
        }
        return false;
    }

    bool EnemyPathClear(const Enemy& movingEnemy, Point start, Point end) const
    {
        if (!EnemyCollisionEnabled)
        {
            return true;
        }
        perf::Scope profile(perf::Timer::EnemyCollision);
        // Match the terrain collision radius so single-tile passages remain usable.
        const float diameter = .44f;
        float dx = end.x - start.x;
        float dy = end.y - start.y;
        float lengthSquared = dx * dx + dy * dy;
        for (const auto& other : enemies)
        {
            if (&other == &movingEnemy || other.health <= 0)
            {
                continue;
            }
            perf::Count(perf::Counter::EnemyCollisionTests);
            float t = 0;
            if (lengthSquared > 0)
            {
                t = ((other.position.x - start.x) * dx + (other.position.y - start.y) * dy)
                    / lengthSquared;
                t = (std::max)(0.f, (std::min)(1.f, t));
            }
            float separationX = start.x + dx * t - other.position.x;
            float separationY = start.y + dy * t - other.position.y;
            if (separationX * separationX + separationY * separationY < diameter * diameter)
            {
                perf::Count(perf::Counter::EnemyCollisionBlocked);
                return false;
            }
        }
        return true;
    }

    void Notice(const std::wstring& text)
    {
        notification = text;
        notificationTime = 4;
    }

    void CheckCompletion()
    {
        if (!completed && characterLevel >= 3 && pointsSpent >= 4 && itemsCollected > 0)
        {
            completed = true;
            Notice(L"레벨 1 목표 달성! 경험치 획득과 능력치 배분을 완료했습니다. 사냥은 계속할 수 "
                   L"있습니다.");
        }
    }

    void AddExperience(int amount)
    {
        totalExperience += amount;
        experience += amount;
        numbers.push_back({player, L"경험치 +" + std::to_wstring(amount), 1.2f, true});
        while (experience >= NextExperience())
        {
            experience -= NextExperience();
            ++characterLevel;
            unspentPoints += 2;
            health = MaxHealth();
            levelFlash = 1;
            Notice(L"레벨 상승! 최대 체력·공격력이 증가했습니다. C에서 성장 포인트를 배분하세요.");
        }
        CheckCompletion();
    }

    void Allocate(int stat)
    {
        if (unspentPoints <= 0)
        {
            Notice(L"사용할 성장 포인트가 없습니다.");
            return;
        }
        if (stat == 0)
        {
            ++strength;
        }
        if (stat == 1)
        {
            ++vitality;
            health += 15;
        }
        if (stat == 2)
        {
            ++guard;
        }
        --unspentPoints;
        ++pointsSpent;
        CheckCompletion();
    }

    void Pickup()
    {
        perf::Scope profile(perf::Timer::Pickup);
        auto nearest = drops.end();
        float best = 1.6f;
        for (auto item = drops.begin(); item != drops.end(); ++item)
        {
            float distance = Distance(item->position);
            if (distance < best && map.ClearLine(player, item->position))
            {
                best = distance;
                nearest = item;
            }
        }
        if (nearest == drops.end())
        {
            Notice(L"가까이에 획득할 아이템이 없습니다.");
            return;
        }
        if (nearest->kind == 0)
        {
            ++salvage;
            Notice(L"회수 부품 +1");
        }
        else
        {
            ++potions;
            Notice(L"응급약 +1 · Q로 사용");
        }
        ++itemsCollected;
        drops.erase(nearest);
        CheckCompletion();
    }

    void HitEnemies(float radius, bool directional)
    {
        perf::Scope profile(perf::Timer::Attack);
        const int skillDamage = directional ? 0 : AttackPower() * 3 / 2;
        // Melee only targets hostile actors. Citizens and wildlife cannot receive XP-farming damage.
        for (auto& enemy : enemies)
        {
            if (enemy.health <= 0)
            {
                continue;
            }
            float dx = enemy.position.x - player.x;
            float dy = enemy.position.y - player.y;
            float distance = std::sqrt(dx * dx + dy * dy);
            if (distance > radius || !map.ClearLine(player, enemy.position))
            {
                continue;
            }
            if (directional && distance > .35f && (dx * aim.x + dy * aim.y) / distance < .25f)
            {
                continue;
            }

            int damage = directional ? AttackPower() : skillDamage;
            enemy.health = (std::max)(0, enemy.health - damage);
            enemy.flash = .20f;
            numbers.push_back({enemy.position, std::to_wstring(damage), .8f, false});
            if (enemy.health == 0)
            {
                ++kills;
                enemy.windup = 0;
                enemy.respawn = 1;
                enemy.returning = false;
                enemy.returnPath.clear();
                AddExperience(enemy.boss ? 250 : 25);
                if (enemy.boss)
                {
                    Notice(L"보스구역의 폭주체 우두머리 처치 · 경험치 250 획득");
                }
                // Drops use the verified floor cell center, never a wall edge or a building interior.
                Point cell{std::floor(enemy.position.x) + .5f, std::floor(enemy.position.y) + .5f};
                if (drops.size() < 80)
                {
                    drops.push_back({cell, kills % 3 == 0 ? 1 : 0});
                }
            }
        }
    }

    void Attack()
    {
        if (attackCooldown > 0)
        {
            return;
        }
        attackCooldown = .48f;
        attackVisual = .22f;
        HitEnemies(1.8f, true);
    }

    void CircularAttack()
    {
        if (characterLevel < CircularAttackUnlockLevel)
        {
            Notice(L"원형 공격은 캐릭터 레벨 2에 해금됩니다.");
            return;
        }
        if (circularAttackCooldown > 0)
        {
            return;
        }
        circularAttackCooldown = 4.f;
        circularAttackVisual = CircularAttackVisualDuration;
        circularAttackOrigin = player;
        HitEnemies(CircularAttackRadius, false);
    }

public:
    static constexpr int CircularAttackUnlockLevel = 2;
    static constexpr float CircularAttackRadius = 2.5f;
    static constexpr float CircularAttackVisualDuration = .35f;

    std::vector<game::ActorId> regionActors;
    std::vector<game::ActorId> regionCollisionActors;

    int CurrentRegion() const
    {
        return map.RegionAt(player);
    }

    void SyncRegion()
    {
        int region = CurrentRegion();
        const auto& hierarchy = scene.Hierarchy();
        if (processingRegion == region && indexedStructureRevision == scene.StructureRevision())
        {
            return;
        }
        perf::Scope profile(perf::Timer::RegionActivation);
        regionActors.clear();
        regionCollisionActors.clear();
        for (auto id : hierarchy)
        {
            auto* actor = scene.Find(id);
            auto* visual = actor->GetComponent<WorldVisual>();
            auto role = visual ? visual->role : WorldRole::Terrain;
            bool global = !visual || role == WorldRole::Terrain || role == WorldRole::Rain
                          || role == WorldRole::Marker || id == playerId
                          || role == WorldRole::Attack || role == WorldRole::LevelUp;
            auto p = scene.World(id).position;
            const auto* enemyData = actor->GetComponent<ActorData<Enemy>>();
            bool displacedEnemy =
                enemyData && enemyData->value.health > 0 && !enemyData->value.returnPath.empty();
            actor->processingEnabled =
                global || displacedEnemy || map.InProcessingRange(map.RegionAt({p.x, p.y}), region);
            if (actor->processingEnabled)
            {
                regionActors.push_back(id);
                if (actor->GetComponent<ActorData<Prop>>())
                {
                    regionCollisionActors.push_back(id);
                }
            }
        }
        processingRegion = region;
        indexedStructureRevision = scene.StructureRevision();
        map.activeRegion = region;
        map.cachedStart = -1;
        map.cachedRevision = 0;
        collisions.SetCandidates(&regionCollisionActors);
        collisions.Refresh();
        navigationTimer = 0;
        perf::Count(perf::Counter::RegionActivations);
        perf::Count(perf::Counter::RegionActors, regionActors.size());
    }

    LevelMap map;
    ActorList<Enemy> enemies;
    ActorList<Drop> drops;
    ActorList<FloatingNumber> numbers;
    game::ActorId attackId = game::NoActor;
    game::ActorId levelUpId = game::NoActor;
    int health = 100;
    int characterLevel = 1;
    int experience = 0;
    int totalExperience = 0;
    int strength = 0, vitality = 0, guard = 0;
    int unspentPoints = 0, pointsSpent = 0;
    int salvage = 0, potions = 3, kills = 0, itemsCollected = 0;
    float attackCooldown = 0, attackVisual = 0, hurtFlash = 0, levelFlash = 0;
    float circularAttackCooldown = 0, circularAttackVisual = 0;
    Point circularAttackOrigin{};
    float notificationTime = 0;
    Point aim{.7071067f, .7071067f};
    bool completed = false;
    std::wstring notification;

    LevelOne()
        : enemies(scene, WorldRole::Enemy),
          drops(scene, WorldRole::Drop),
          numbers(scene, WorldRole::Number)
    {
        Start();
    }

    int NextExperience() const
    {
        return characterLevel * 50;
    }

    int MaxHealth() const
    {
        return 100 + (characterLevel - 1) * 12 + vitality * 15;
    }

    int AttackPower() const
    {
        return 14 + (characterLevel - 1) * 2 + strength * 3;
    }

    int Defense() const
    {
        return 2 + guard;
    }

    void Start()
    {
        processingRegion = -1;
        indexedStructureRevision = 0;
        regionActors.clear();
        regionCollisionActors.clear();
        collisions.SetCandidates(nullptr);
        ResetScene();
        attackId = SpawnEffect(WorldRole::Attack, "Attack arc", playerId);
        levelUpId = SpawnEffect(WorldRole::LevelUp, "Level up", playerId);
        unsigned seed = static_cast<unsigned>(
            std::chrono::high_resolution_clock::now().time_since_epoch().count());
        map.Generate(seed + ++run);
        props = map.models;
        map.collisionScene = &scene;
        map.collisionCache = &collisions;
        player = map.entrance;
        playerWasSafe = map.Safe(player);
        people.clear();
        animals.clear();
        enemies.clear();
        drops.clear();
        numbers.clear();
        dialogue.clear();
        populationRandom.seed(map.seed ^ 0x9e3779b9u);
        for (auto& cells : regionFloors)
        {
            cells.clear();
        }
        for (Point p : map.floors)
        {
            regionFloors[map.RegionAt(p)].push_back(p);
        }
        {
            perf::Scope profile(perf::Timer::Population);
            const wchar_t* surnames[] = {L"김",
                                         L"이",
                                         L"박",
                                         L"최",
                                         L"정",
                                         L"강",
                                         L"조",
                                         L"윤",
                                         L"장",
                                         L"임",
                                         L"한",
                                         L"오",
                                         L"서",
                                         L"신",
                                         L"권",
                                         L"황"};
            const wchar_t* givenNames[] = {L"민준", L"서준", L"도윤", L"예준", L"시우", L"주원",
                                           L"지호", L"준서", L"서연", L"서윤", L"지우", L"하윤",
                                           L"지민", L"수빈", L"유진", L"현우", L"수현", L"은서",
                                           L"민서", L"지훈", L"정우", L"소연", L"성민", L"혜진"};
            std::vector<std::wstring> names;
            for (auto surname : surnames)
            {
                for (auto givenName : givenNames)
                {
                    names.push_back(std::wstring(surname) + givenName);
                }
            }
            std::shuffle(names.begin(), names.end(), populationRandom);
            size_t nameIndex = 0;
            for (int region = 0; region < LevelMap::RegionCount; ++region)
            {
                int count = 0;
                std::vector<Point> occupied;
                for (Point p : regionFloors[region])
                {
                    if (count == 20)
                    {
                        break;
                    }
                    if (Distance(p) < 2 || !map.Walkable(p.x, p.y))
                    {
                        continue;
                    }
                    bool spaced = true;
                    for (Point other : occupied)
                    {
                        float dx = p.x - other.x;
                        float dy = p.y - other.y;
                        if (dx * dx + dy * dy < 9)
                        {
                            spaced = false;
                            break;
                        }
                    }
                    if (!spaced)
                    {
                        continue;
                    }
                    if (map.Kind(region) == LevelMap::RegionKind::Safe)
                    {
                        people.push_back(
                            {p.x, p.y, int(populationRandom() % 3), names[nameIndex++]});
                    }
                    else
                    {
                        if (!map.EnemySpawnAllowed(p))
                        {
                            continue;
                        }
                        Enemy enemy{};
                        SetEnemySpawn(enemy, p);
                        enemies.push_back(enemy);
                    }
                    occupied.push_back(p);
                    ++count;
                    perf::Count(perf::Counter::PopulationActors);
                }
            }
        }
        // Birds and dogs belong to occupied safe streets, rather than distant hostile districts.
        for (int region = 0; region < LevelMap::RegionCount; ++region)
        {
            if (map.Kind(region) != LevelMap::RegionKind::Safe)
            {
                continue;
            }
            int count = 0;
            for (Point p : regionFloors[region])
            {
                if (count == 3)
                {
                    break;
                }
                if (Distance(p) < 3 || !map.Walkable(p.x, p.y))
                {
                    continue;
                }
                bool spaced = true;
                for (const auto& person : people)
                {
                    float dx = p.x - person.x, dy = p.y - person.y;
                    if (dx * dx + dy * dy < 2.25f)
                    {
                        spaced = false;
                        break;
                    }
                }
                if (!spaced)
                {
                    continue;
                }
                animals.push_back({p, p, count < 2 ? 0 : 1, float(count)});
                ++count;
            }
        }
        drops.push_back({{map.entrance.x + 1, map.entrance.y + 1}, 1});
        health = 100;
        characterLevel = 1;
        experience = totalExperience = 0;
        strength = vitality = guard = unspentPoints = pointsSpent = 0;
        salvage = kills = itemsCollected = 0;
        potions = 3;
        attackCooldown = attackVisual = hurtFlash = levelFlash = 0;
        circularAttackCooldown = circularAttackVisual = 0;
        stage = outcome = facing = 0;
        moving = paused = journal = completed = false;
        elapsed = worldTime = walkCycle = moved = 0;
        aim = {.7071067f, .7071067f};
        std::fill(keys, keys + 256, false);
        SyncRegion();
        navigation = map.Distances(player);
        navigationTimer = 0;
        Notice(L"5×5 오픈월드 · 안전구역 5 / 사냥구역 20");
    }

    Point Target() const
    {
        Point target = player;
        float best = 10000;
        for (const auto& enemy : enemies)
        {
            float distance = Distance(enemy.position);
            if (enemy.health > 0 && distance <= SimulationRadius && distance < best)
            {
                best = distance;
                target = enemy.position;
            }
        }
        return target;
    }

    game::ActorId TargetId() const
    {
        game::ActorId target = game::NoActor;
        float best = 10000;
        for (auto enemy = enemies.begin(); enemy != enemies.end(); ++enemy)
        {
            float distance = Distance(enemy->position);
            if (enemy->health > 0 && distance <= SimulationRadius && distance < best)
            {
                best = distance;
                target = enemy.Id();
            }
        }
        return target;
    }

    void Update(float dt)
    {
        moving = false;
        if (paused || journal || outcome || !PlayerActive())
        {
            return;
        }
        SyncRegion();
        CollisionWorld::Scope collisionBatch(collisions);
        worldTime += dt;
        elapsed += dt;
        attackCooldown = (std::max)(0.f, attackCooldown - dt);
        attackVisual = (std::max)(0.f, attackVisual - dt);
        circularAttackCooldown = (std::max)(0.f, circularAttackCooldown - dt);
        circularAttackVisual = (std::max)(0.f, circularAttackVisual - dt);
        hurtFlash = (std::max)(0.f, hurtFlash - dt);
        levelFlash = (std::max)(0.f, levelFlash - dt);
        notificationTime = (std::max)(0.f, notificationTime - dt);
        for (auto& number : numbers)
        {
            number.life -= dt;
        }
        for (auto number = numbers.begin(); number != numbers.end();)
        {
            if (number->life <= 0)
            {
                number = numbers.erase(number);
            }
            else
            {
                ++number;
            }
        }

        float dx = 0, dy = 0, length = 0;
        {
            perf::Scope playerProfile(perf::Timer::Player);
            float sx = float(keys['d']) - float(keys['a']);
            float sy = float(keys['s']) - float(keys['w']);
            dx = sx + sy;
            dy = sy - sx;
            length = std::sqrt(dx * dx + dy * dy);
            if (length > 0)
            {
                aim = {dx / length, dy / length};
                Point before = player;
                float step = PlayerSpeed() * dt;
                if (map.Walkable(player.x + aim.x * step, player.y))
                {
                    player.x += aim.x * step;
                }
                if (map.Walkable(player.x, player.y + aim.y * step))
                {
                    player.y += aim.y * step;
                }
                float travel = std::sqrt((player.x - before.x) * (player.x - before.x)
                                         + (player.y - before.y) * (player.y - before.y));
                moving = travel > .0001f;
                walkCycle += travel * 1.7f;
                facing = std::abs(sx) > std::abs(sy) ? (sx > 0 ? 2 : 1) : (sy > 0 ? 0 : 3);
            }
        }
        SyncRegion();
        if (keys['f'] || keys[' '])
        {
            Attack();
        }

        navigationTimer -= dt;
        if (navigationTimer <= 0)
        {
            navigation = map.Distances(player);
            navigationTimer = .25f;
        }
        {
            perf::Scope enemyProfile(perf::Timer::Enemies);
            const bool playerSafe = map.Safe(player);
            const bool enteredSafe = playerSafe && !playerWasSafe;
            playerWasSafe = playerSafe;
            for (auto& enemy : enemies)
            {
                if (enteredSafe && enemy.health > 0)
                {
                    enemy.health = enemy.maxHealth;
                    enemy.flash = 0;
                }
                if (playerSafe)
                {
                    enemy.windup = 0;
                }
                if (playerSafe && enemy.health > 0 && !enemy.returnPath.empty())
                {
                    enemy.returning = true;
                }
                float distance = Distance(enemy.position);
                if (enemy.returning && !playerSafe && distance <= EnemyChaseRadius)
                {
                    enemy.returning = false;
                    enemy.waypoint = enemy.position;
                }
                if (distance > SimulationRadius && !enemy.returning)
                {
                    perf::Count(perf::Counter::DistantActorsSkipped);
                    continue;
                }
                perf::Count(perf::Counter::NearbyActorsUpdated);
                enemy.moving = false;
                enemy.flash = (std::max)(0.f, enemy.flash - dt);
                if (enemy.health <= 0)
                {
                    enemy.respawn -= dt;
                    if (enemy.respawn <= 0)
                    {
                        RespawnEnemy(enemy);
                    }
                    continue;
                }
                enemy.cooldown = (std::max)(0.f, enemy.cooldown - dt);
                if (enemy.windup > 0)
                {
                    enemy.windup -= dt;
                    if (enemy.windup <= 0)
                    {
                        enemy.cooldown = 1.1f;
                        if (!map.Safe(player) && distance < 1.45f
                            && map.ClearLine(enemy.position, player))
                        {
                            int damage = (std::max)(1, enemy.AttackPower() - Defense());
                            health = (std::max)(0, health - damage);
                            hurtFlash = .25f;
                            numbers.push_back({player, L"-" + std::to_wstring(damage), .8f, false});
                            if (health == 0)
                            {
                                outcome = 1;
                                break;
                            }
                        }
                    }
                    continue;
                }
                if (playerSafe && !enemy.returning)
                {
                    enemy.windup = 0;
                    continue;
                }
                if (!enemy.returning && distance < 1.2f && map.ClearLine(enemy.position, player))
                {
                    if (enemy.cooldown <= 0)
                    {
                        enemy.windup = .55f;
                    }
                    continue;
                }
                if (!enemy.returning && distance > EnemyChaseRadius)
                {
                    continue;
                }
                Point next = player;
                if (enemy.returning)
                {
                    perf::Count(perf::Counter::EnemyReturnUpdates);
                    float remaining = enemy.MoveSpeed() * dt;
                    while (!enemy.returnPath.empty() && remaining > 0)
                    {
                        Point target = enemy.returnPath.back();
                        float returnX = target.x - enemy.position.x;
                        float returnY = target.y - enemy.position.y;
                        float returnLength = std::sqrt(returnX * returnX + returnY * returnY);
                        if (returnLength < .0001f)
                        {
                            enemy.returnPath.pop_back();
                            continue;
                        }
                        float step = (std::min)(remaining, returnLength);
                        Point candidate{enemy.position.x + returnX * step / returnLength,
                                        enemy.position.y + returnY * step / returnLength};
                        if (map.Safe(candidate) || !map.Walkable(candidate.x, candidate.y)
                            || !EnemyPathClear(enemy, enemy.position, candidate))
                        {
                            break;
                        }
                        enemy.position = candidate;
                        enemy.moving = true;
                        enemy.animation += step * 2;
                        remaining -= step;
                        float screenX = returnX - returnY;
                        float screenY = returnX + returnY;
                        enemy.direction = std::abs(screenX) > std::abs(screenY)
                                              ? (screenX > 0 ? 2 : 1)
                                              : (screenY > 0 ? 0 : 3);
                        if (step == returnLength)
                        {
                            enemy.returnPath.pop_back();
                        }
                    }
                    if (enemy.returnPath.empty())
                    {
                        enemy.returning = false;
                        enemy.waypoint = enemy.position;
                    }
                    continue;
                }
                else if (!map.ClearLine(enemy.position, player, .22f))
                {
                    int x = int(enemy.position.x), y = int(enemy.position.y);
                    if (x < 0 || y < 0 || x >= LevelMap::Width || y >= LevelMap::Height)
                    {
                        continue;
                    }
                    int best = navigation[y * LevelMap::Width + x];
                    Point center{x + .5f, y + .5f};
                    const int directions[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                    // Reach the current center before turning, preventing diagonal corner cutting.
                    if (std::abs(enemy.position.x - enemy.waypoint.x)
                            + std::abs(enemy.position.y - enemy.waypoint.y)
                        < .1f)
                    {
                        enemy.waypoint = center;
                        if (std::abs(enemy.position.x - center.x)
                                + std::abs(enemy.position.y - center.y)
                            < .15f)
                        {
                            for (const auto& d : directions)
                            {
                                int nx = x + d[0], ny = y + d[1];
                                if (!map.Open(nx, ny))
                                {
                                    continue;
                                }
                                int cost = navigation[ny * LevelMap::Width + nx];
                                if (cost >= 0 && (best < 0 || cost < best))
                                {
                                    best = cost;
                                    enemy.waypoint = {nx + .5f, ny + .5f};
                                }
                            }
                        }
                    }
                    next = enemy.waypoint;
                }
                else
                {
                    enemy.waypoint = enemy.position;
                }
                dx = next.x - enemy.position.x;
                dy = next.y - enemy.position.y;
                length = std::sqrt(dx * dx + dy * dy);
                if (length > .02f)
                {
                    float step = (std::min)(length, enemy.MoveSpeed() * dt);
                    dx *= step / length;
                    dy *= step / length;
                    Point before = enemy.position;
                    Point candidate{enemy.position.x + dx, enemy.position.y};
                    if (map.InProcessingRange(map.RegionAt(candidate), CurrentRegion())
                        && !map.Safe(candidate) && map.Walkable(candidate.x, candidate.y)
                        && EnemyPathClear(enemy, enemy.position, candidate))
                    {
                        RecordEnemyStep(enemy, candidate);
                        enemy.position.x += dx;
                    }
                    candidate = {enemy.position.x, enemy.position.y + dy};
                    if (map.InProcessingRange(map.RegionAt(candidate), CurrentRegion())
                        && !map.Safe(candidate) && map.Walkable(candidate.x, candidate.y)
                        && EnemyPathClear(enemy, enemy.position, candidate))
                    {
                        RecordEnemyStep(enemy, candidate);
                        enemy.position.y += dy;
                    }
                    dx = enemy.position.x - before.x;
                    dy = enemy.position.y - before.y;
                    float travel = std::sqrt(dx * dx + dy * dy);
                    enemy.moving = travel > .0001f;
                    enemy.animation += travel * 2;
                    if (enemy.moving)
                    {
                        float screenX = dx - dy, screenY = dx + dy;
                        enemy.direction = std::abs(screenX) > std::abs(screenY)
                                              ? (screenX > 0 ? 2 : 1)
                                              : (screenY > 0 ? 0 : 3);
                    }
                }
            }
        }
        {
            perf::Scope animalProfile(perf::Timer::Animals);
            for (auto& animal : animals)
            {
                if (Distance(animal.position) > SimulationRadius)
                {
                    perf::Count(perf::Counter::DistantActorsSkipped);
                    continue;
                }
                perf::Count(perf::Counter::NearbyActorsUpdated);
                animal.phase += dt * 3;
                float vx = std::sin(animal.phase) * .4f * dt;
                float vy = std::cos(animal.phase) * .4f * dt;
                animal.moving = true;
                if (map.InProcessingRange(
                        map.RegionAt({animal.position.x + vx, animal.position.y + vy}),
                        CurrentRegion())
                    && map.Walkable(animal.position.x + vx, animal.position.y + vy, .12f))
                {
                    animal.position.x += vx;
                    animal.position.y += vy;
                }
                animal.facing = vx - vy > 0 ? 1.f : -1.f;
            }
        }
    }

    void Press(unsigned char key)
    {
        SyncRegion();
        CollisionWorld::Scope collisionBatch(collisions);
        if (key == 27)
        {
            paused = !paused;
            std::fill(keys, keys + 256, false);
            return;
        }
        if (outcome)
        {
            if (key == 'r')
            {
                Start();
            }
            return;
        }
        if (paused)
        {
            if (key == 'n')
            {
                Start();
            }
            return;
        }
        if (key == 'c' || key == 'i' || key == 'j')
        {
            journal = !journal;
            std::fill(keys, keys + 256, false);
            return;
        }
        if (journal)
        {
            if (key >= '1' && key <= '3')
            {
                Allocate(key - '1');
            }
            return;
        }
        if (!PlayerActive())
        {
            return;
        }
        if (key == 'f' || key == ' ')
        {
            Attack();
        }
        if (key == 'g')
        {
            CircularAttack();
        }
        if (key == 'e')
        {
            Pickup();
        }
        if (key == 'q')
        {
            if (potions > 0 && health < MaxHealth())
            {
                --potions;
                health = (std::min)(MaxHealth(), health + 45);
                Notice(L"응급약 사용 · 체력 45 회복");
            }
            else
            {
                Notice(L"체력이 가득 찼거나 응급약이 없습니다.");
            }
        }
    }
};
} // namespace tutorial
