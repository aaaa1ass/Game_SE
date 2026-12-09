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

    struct CombatTarget
    {
        game::ActorId id;
        Point position;
        Person* npc;
    };

    struct TargetNavigation
    {
        std::array<int, LevelMap::CellCount> distances;
        int cell = -1;
        std::uint64_t revision = 0;
        double refreshAt = 0;
    };

    std::map<game::ActorId, TargetNavigation> targetNavigation;

    void BeginNpcReturn(Person& npc)
    {
        if (!npc.returningHome && npc.LowHealth())
        {
            npc.returningHome = true;
            npc.moving = false;
            npc.huntTarget = game::NoActor;
            npc.huntPath.clear();
            npc.huntPathIndex = 0;
            npc.huntReplan = 0;
            indexedStructureRevision = 0;
            perf::Count(perf::Counter::NpcRetreats);
        }
    }

    void UpdatePatientState(Person& npc)
    {
        bool waiting = !npc.isDoctor && npc.health > 0 && npc.health < npc.MaxHealth()
                       && map.Safe({npc.x, npc.y});
        if (npc.awaitingTreatment != waiting)
        {
            npc.awaitingTreatment = waiting;
            indexedStructureRevision = 0;
        }
    }

    Person* DoctorPatient(const Person& doctor)
    {
        auto* actor = scene.Find(doctor.patientId);
        auto* data = actor ? actor->GetComponent<ActorData<Person>>() : nullptr;
        if (!data || !scene.IsActive(doctor.patientId) || !data->value.awaitingTreatment
            || data->value.health <= 0 || data->value.health >= data->value.MaxHealth()
            || map.RegionAt({data->value.x, data->value.y}) != map.RegionAt(doctor.home))
        {
            return nullptr;
        }
        return &data->value;
    }

    void SelectDoctorPatient(Person& doctor)
    {
        if (DoctorPatient(doctor))
        {
            return;
        }
        game::ActorId selected = game::NoActor;
        float best = 1e20f;
        for (auto person = people.begin(); person != people.end(); ++person)
        {
            perf::Count(perf::Counter::DoctorPatientCandidates);
            const auto& patient = *person;
            if (!patient.awaitingTreatment || patient.health <= 0
                || patient.health >= patient.MaxHealth()
                || map.RegionAt({patient.x, patient.y}) != map.RegionAt(doctor.home))
            {
                continue;
            }
            float dx = patient.x - doctor.x;
            float dy = patient.y - doctor.y;
            float distance = dx * dx + dy * dy;
            if (distance < best)
            {
                best = distance;
                selected = person.Id();
            }
        }
        if (doctor.patientId != selected)
        {
            doctor.patientId = selected;
            doctor.huntPath.clear();
            doctor.huntPathIndex = 0;
            doctor.huntReplan = 0;
            doctor.healRemainder = 0;
            doctor.treatmentTime = 0;
        }
    }

    bool EnemyRouteClear(Point start, Point end) const
    {
        if (!map.ClearLine(start, end, .22f))
        {
            return false;
        }
        float dx = end.x - start.x;
        float dy = end.y - start.y;
        int steps = int(std::sqrt(dx * dx + dy * dy) / .25f) + 1;
        for (int i = 0; i <= steps; ++i)
        {
            perf::Count(perf::Counter::LineSamples);
            float t = float(i) / steps;
            if (map.Safe({start.x + dx * t, start.y + dy * t}))
            {
                return false;
            }
        }
        return true;
    }

    const std::array<int, LevelMap::CellCount>& TargetDistances(const CombatTarget& target)
    {
        if (target.id == playerId)
        {
            return navigation;
        }
        perf::Scope profile(perf::Timer::EnemyTargetNavigation);
        auto& cached = targetNavigation[target.id];
        int cell = int(target.position.y) * LevelMap::Width + int(target.position.x);
        auto revision = collisions.Revision();
        if (cached.cell != cell || cached.revision != revision || elapsed >= cached.refreshAt)
        {
            cached.distances = map.Distances(target.position, true);
            cached.cell = cell;
            cached.revision = revision;
            cached.refreshAt = double(elapsed) + .25;
            perf::Count(perf::Counter::EnemyTargetNavRebuilds);
        }
        else
        {
            perf::Count(perf::Counter::EnemyTargetNavHits);
        }
        return cached.distances;
    }

    std::vector<CombatTarget> EnemyTargets(float dt)
    {
        perf::Scope profile(perf::Timer::EnemyTargeting);
        std::vector<CombatTarget> targets;
        if (health > 0 && !map.Safe(player))
        {
            targets.push_back({playerId, player, nullptr});
        }
        for (auto person = people.begin(); person != people.end(); ++person)
        {
            auto& npc = *person;
            npc.hurtFlash = (std::max)(0.f, npc.hurtFlash - dt);
            if (npc.health > 0 && !map.Safe({npc.x, npc.y}))
            {
                targets.push_back({person.Id(), {npc.x, npc.y}, &npc});
            }
        }
        return targets;
    }

    const CombatTarget* NearestEnemyTarget(const Enemy& enemy,
                                           const std::vector<CombatTarget>& targets) const
    {
        perf::Scope profile(perf::Timer::EnemyTargeting);
        const CombatTarget* nearest = nullptr;
        float best = EnemyChaseRadius * EnemyChaseRadius;
        for (const auto& target : targets)
        {
            perf::Count(perf::Counter::EnemyTargetCandidates);
            if (target.npc && target.npc->health <= 0)
            {
                continue;
            }
            float dx = target.position.x - enemy.position.x;
            float dy = target.position.y - enemy.position.y;
            float distance = dx * dx + dy * dy;
            if (distance <= best)
            {
                best = distance;
                nearest = &target;
            }
        }
        return nearest;
    }

    void DamageEnemyTarget(const Enemy& enemy, const CombatTarget& target)
    {
        int defense = target.npc ? target.npc->Defense() : Defense();
        int damage = (std::max)(1, enemy.AttackPower() - defense);
        if (target.npc)
        {
            auto& npc = *target.npc;
            npc.health = (std::max)(0, npc.health - damage);
            npc.hurtFlash = .25f;
            if (npc.health == 0)
            {
                npc.moving = false;
                npc.huntTarget = game::NoActor;
                npc.huntPath.clear();
            }
            BeginNpcReturn(npc);
            perf::Count(perf::Counter::NpcDamageHits);
        }
        else
        {
            health = (std::max)(0, health - damage);
            hurtFlash = .25f;
            if (health == 0)
            {
                outcome = 1;
            }
        }
        numbers.push_back({target.position, L"-" + std::to_wstring(damage), .8f, false});
    }

    void PlanNpcHunt(Person& npc)
    {
        perf::Scope profile(perf::Timer::NpcNavigation);
        perf::Count(perf::Counter::NpcPathPlans);
        npc.huntPath.clear();
        npc.huntPathIndex = 0;
        npc.huntTarget = game::NoActor;
        npc.huntReplan = 1.f;
        Point origin{npc.x, npc.y};
        Point destination = npc.home;
        float best = 1e20f;
        int homeRegion = map.RegionAt(npc.home);
        if (npc.isDoctor && !npc.returningHome)
        {
            auto* patient = DoctorPatient(npc);
            if (!patient)
            {
                return;
            }
            destination = {patient->x, patient->y};
        }
        else if (!npc.returningHome)
        {
            for (auto enemy = enemies.begin(); enemy != enemies.end(); ++enemy)
            {
                perf::Count(perf::Counter::NpcTargetCandidates);
                if (enemy->health <= 0
                    || !map.InProcessingRange(map.RegionAt(enemy->position), homeRegion))
                {
                    continue;
                }
                float dx = enemy->position.x - origin.x;
                float dy = enemy->position.y - origin.y;
                float distance = dx * dx + dy * dy;
                if (distance < best)
                {
                    best = distance;
                    npc.huntTarget = enemy.Id();
                    destination = enemy->position;
                }
            }
        }
        if ((!npc.returningHome && !npc.isDoctor && npc.huntTarget == game::NoActor)
            || !map.Walkable(origin.x, origin.y))
        {
            return;
        }
        const int start = int(origin.y) * LevelMap::Width + int(origin.x);
        const int goal = int(destination.y) * LevelMap::Width + int(destination.x);
        auto heuristic = [&](int cell)
        {
            return std::abs(cell % LevelMap::Width - goal % LevelMap::Width)
                   + std::abs(cell / LevelMap::Width - goal / LevelMap::Width);
        };
        std::vector<int> costs(LevelMap::CellCount, -1);
        std::vector<int> parents(LevelMap::CellCount, -1);
        using Entry = std::pair<int, int>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> pending;
        costs[start] = 0;
        pending.push({heuristic(start), start});
        int expanded = 0;
        bool found = false;
        while (!pending.empty() && expanded < 4096)
        {
            Entry entry = pending.top();
            pending.pop();
            int cell = entry.second;
            if (entry.first != costs[cell] + heuristic(cell))
            {
                continue;
            }
            ++expanded;
            perf::Count(perf::Counter::NpcPathCells);
            if (cell == goal)
            {
                found = true;
                break;
            }
            Point center{cell % LevelMap::Width + .5f, cell / LevelMap::Width + .5f};
            const int directions[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (const auto& direction : directions)
            {
                int x = int(center.x) + direction[0];
                int y = int(center.y) + direction[1];
                if (x <= 0 || y <= 0 || x >= LevelMap::Width - 1 || y >= LevelMap::Height - 1)
                {
                    continue;
                }
                Point next{x + .5f, y + .5f};
                int nextCell = y * LevelMap::Width + x;
                if ((costs[nextCell] >= 0 && costs[nextCell] <= costs[cell] + 1)
                    || !map.InProcessingRange(map.RegionAt(next), homeRegion)
                    || (npc.isDoctor && map.RegionAt(next) != homeRegion)
                    || (!npc.returningHome && !npc.isDoctor
                        && !map.InProcessingRange(map.RegionAt(next), CurrentRegion()))
                    || !map.ClearLine(center, next, .22f))
                {
                    continue;
                }
                costs[nextCell] = costs[cell] + 1;
                parents[nextCell] = cell;
                pending.push({costs[nextCell] + heuristic(nextCell), nextCell});
            }
        }
        if (!found)
        {
            npc.huntTarget = game::NoActor;
            return;
        }
        for (int cell = goal; cell != -1; cell = parents[cell])
        {
            npc.huntPath.push_back({cell % LevelMap::Width + .5f, cell / LevelMap::Width + .5f});
        }
        std::reverse(npc.huntPath.begin(), npc.huntPath.end());
        if (npc.returningHome)
        {
            npc.huntPath.push_back(npc.home);
        }
        else if (npc.isDoctor)
        {
            npc.huntPath.push_back(destination);
        }
        if (npc.huntPath.size() > 1 && map.ClearLine(origin, npc.huntPath[1], .22f))
        {
            npc.huntPathIndex = 1;
        }
    }

    void UpdateNpcHunters(float dt)
    {
        perf::Scope profile(perf::Timer::NpcHunt);
        for (auto& npc : people)
        {
            npc.receivingTreatment = false;
            npc.treating = false;
            UpdatePatientState(npc);
        }
        Person* nextPlan = nullptr;
        float mostOverdue = 0;
        for (auto& npc : people)
        {
            BeginNpcReturn(npc);
            if (npc.isDoctor && npc.health > 0)
            {
                SelectDoctorPatient(npc);
            }
            if (npc.health <= 0 || (!npc.autonomousHunt && !npc.returningHome && !npc.isDoctor)
                || (npc.awaitingTreatment && !npc.returningHome)
                || (npc.returningHome && npc.AtHome()))
            {
                continue;
            }
            if (npc.isDoctor && !npc.returningHome)
            {
                auto* patient = DoctorPatient(npc);
                if (!patient)
                {
                    continue;
                }
                float dx = patient->x - npc.x;
                float dy = patient->y - npc.y;
                if (dx * dx + dy * dy <= 1.2f * 1.2f
                    && map.ClearLine({npc.x, npc.y}, {patient->x, patient->y}, .22f))
                {
                    continue;
                }
            }
            npc.huntReplan -= dt;
            if (npc.huntReplan <= mostOverdue)
            {
                mostOverdue = npc.huntReplan;
                nextPlan = &npc;
            }
        }
        for (auto person = people.begin(); person != people.end(); ++person)
        {
            auto& npc = *person;
            if ((!npc.autonomousHunt && !npc.returningHome && !npc.isDoctor) || npc.health <= 0)
            {
                continue;
            }
            perf::Count(perf::Counter::NpcHuntUpdates);
            npc.moving = false;
            if (npc.awaitingTreatment && !npc.returningHome)
            {
                npc.huntTarget = game::NoActor;
                npc.huntPath.clear();
                continue;
            }
            if (npc.returningHome && npc.AtHome())
            {
                npc.huntPath.clear();
                if (!npc.LowHealth() && !npc.awaitingTreatment)
                {
                    npc.returningHome = false;
                    npc.huntReplan = 0;
                    indexedStructureRevision = 0;
                }
                continue;
            }
            if (npc.returningHome)
            {
                perf::Count(perf::Counter::NpcReturnUpdates);
            }
            if (&npc == nextPlan)
            {
                PlanNpcHunt(npc);
            }
            if (npc.isDoctor && !npc.returningHome)
            {
                UpdateDoctor(npc, dt);
                continue;
            }
            auto* target = scene.Find(npc.huntTarget);
            auto* data = target ? target->GetComponent<ActorData<Enemy>>() : nullptr;
            if (!npc.returningHome
                && (!data || !scene.IsActive(npc.huntTarget) || data->value.health <= 0))
            {
                npc.huntTarget = game::NoActor;
                npc.huntPath.clear();
                continue;
            }
            Point origin{npc.x, npc.y};
            float dx = 0;
            float dy = 0;
            if (!npc.returningHome)
            {
                dx = data->value.position.x - npc.x;
                dy = data->value.position.y - npc.y;
                if (dx * dx + dy * dy <= 1.8f * 1.8f && map.ClearLine(origin, data->value.position))
                {
                    float screenX = dx - dy;
                    float screenY = dx + dy;
                    npc.direction = std::abs(screenX) > std::abs(screenY) ? (screenX > 0 ? 2 : 1)
                                                                          : (screenY > 0 ? 0 : 3);
                    AttackNpc(person.Id(), npc.huntTarget);
                    continue;
                }
            }
            MoveNpcAlongPath(npc, dt);
            UpdatePatientState(npc);
            if (npc.returningHome && npc.AtHome())
            {
                npc.x = npc.home.x;
                npc.y = npc.home.y;
                npc.moving = false;
                npc.huntPath.clear();
                indexedStructureRevision = 0;
                perf::Count(perf::Counter::NpcReturnsCompleted);
            }
        }
    }

    void MoveNpcAlongPath(Person& npc, float dt)
    {
        float dx = 0;
        float dy = 0;
        float remaining = 2.4f * dt;
        while (remaining > 0 && npc.huntPathIndex < npc.huntPath.size())
        {
            Point next = npc.huntPath[npc.huntPathIndex];
            dx = next.x - npc.x;
            dy = next.y - npc.y;
            float length = std::sqrt(dx * dx + dy * dy);
            if (length < .0001f)
            {
                ++npc.huntPathIndex;
                continue;
            }
            float step = (std::min)(remaining, length);
            Point candidate{npc.x + dx * step / length, npc.y + dy * step / length};
            if (!map.ClearLine({npc.x, npc.y}, candidate, .22f))
            {
                npc.huntReplan = 0;
                npc.huntPath.clear();
                break;
            }
            npc.x = candidate.x;
            npc.y = candidate.y;
            npc.moving = true;
            npc.animation += step * 1.7f;
            remaining -= step;
            float screenX = dx - dy;
            float screenY = dx + dy;
            npc.direction = std::abs(screenX) > std::abs(screenY) ? (screenX > 0 ? 2 : 1)
                                                                  : (screenY > 0 ? 0 : 3);
            if (step == length)
            {
                ++npc.huntPathIndex;
            }
        }
    }

    void UpdateDoctor(Person& doctor, float dt)
    {
        perf::Scope profile(perf::Timer::Doctor);
        perf::Count(perf::Counter::DoctorUpdates);
        auto* patient = DoctorPatient(doctor);
        if (!patient)
        {
            doctor.huntPath.clear();
            doctor.healRemainder = 0;
            return;
        }
        float dx = patient->x - doctor.x;
        float dy = patient->y - doctor.y;
        if (dx * dx + dy * dy > 1.2f * 1.2f
            || !map.ClearLine({doctor.x, doctor.y}, {patient->x, patient->y}, .22f))
        {
            MoveNpcAlongPath(doctor, dt);
            return;
        }
        doctor.treating = true;
        doctor.treatmentTime += dt;
        patient->receivingTreatment = true;
        float screenX = dx - dy;
        float screenY = dx + dy;
        doctor.direction =
            std::abs(screenX) > std::abs(screenY) ? (screenX > 0 ? 2 : 1) : (screenY > 0 ? 0 : 3);
        if (!patient->moving)
        {
            patient->direction = std::abs(screenX) > std::abs(screenY) ? (screenX > 0 ? 1 : 2)
                                                                       : (screenY > 0 ? 3 : 0);
        }
        doctor.healRemainder += patient->MaxHealth() * .1 * double(dt);
        int amount = (std::min)(patient->MaxHealth() - patient->health,
                                int(std::floor(doctor.healRemainder + 1e-6)));
        patient->health += amount;
        doctor.healRemainder = (std::max)(0.0, doctor.healRemainder - amount);
        perf::Count(perf::Counter::DoctorHealingUpdates);
        perf::Count(perf::Counter::DoctorHealthRestored, amount);
        if (patient->health == patient->MaxHealth())
        {
            UpdatePatientState(*patient);
            doctor.healRemainder = 0;
            doctor.patientId = game::NoActor;
            doctor.huntPath.clear();
        }
    }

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
        enemy.npcCombat = false;
        enemy.targetId = game::NoActor;
        enemy.maxHealth = Enemy::BaseHealth + Enemy::BaseHealth * (enemy.level - 1) / 4;
        enemy.health = enemy.maxHealth;
        enemy.regenerationRemainder = 0;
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
    // Shared melee command for explicit callers and NPC AI.
    bool AttackNpc(game::ActorId npcId, game::ActorId enemyId)
    {
        perf::Scope profile(perf::Timer::NpcAttack);
        perf::Count(perf::Counter::NpcAttackRequests);
        if (paused || journal || outcome || !PlayerActive())
        {
            return false;
        }
        SyncRegion();
        auto* npcActor = scene.Find(npcId);
        auto* enemyActor = scene.Find(enemyId);
        if (!npcActor || !enemyActor || !scene.IsActive(npcId) || !scene.IsActive(enemyId))
        {
            return false;
        }
        auto* npcData = npcActor->GetComponent<ActorData<Person>>();
        auto* enemyData = enemyActor->GetComponent<ActorData<Enemy>>();
        if (!npcData || !enemyData)
        {
            return false;
        }
        auto& npc = npcData->value;
        auto& enemy = enemyData->value;
        if (npc.health <= 0 || npc.isDoctor || npc.awaitingTreatment || npc.LowHealth()
            || npc.returningHome || enemy.health <= 0 || elapsed < npc.nextAttackTime)
        {
            return false;
        }
        Point origin{npc.x, npc.y};
        float dx = enemy.position.x - origin.x;
        float dy = enemy.position.y - origin.y;
        if (dx * dx + dy * dy > 1.8f * 1.8f || !map.ClearLine(origin, enemy.position))
        {
            return false;
        }
        npc.nextAttackTime = double(elapsed) + .48;
        perf::Count(perf::Counter::NpcAttackHits);
        int damage = npc.AttackPower();
        enemy.health = (std::max)(0, enemy.health - damage);
        enemy.npcCombat = true;
        enemy.flash = .20f;
        numbers.push_back({enemy.position, std::to_wstring(damage), .8f, false});
        if (enemy.health == 0)
        {
            ++npc.kills;
            enemy.windup = 0;
            enemy.respawn = 1;
            enemy.returning = false;
            enemy.returnPath.clear();
            int reward = enemy.boss ? 250 : 25;
            npc.AddExperience(reward);
            BeginNpcReturn(npc);
            numbers.push_back({origin, L"경험치 +" + std::to_wstring(reward), 1.2f, true});
            Point cell{std::floor(enemy.position.x) + .5f, std::floor(enemy.position.y) + .5f};
            if (drops.size() < 80)
            {
                drops.push_back({cell, npc.kills % 3 == 0 ? 1 : 0});
            }
        }
        return true;
    }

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
        if (processingRegion != region)
        {
            targetNavigation.clear();
        }
        regionActors.clear();
        regionCollisionActors.clear();
        std::vector<int> returningRegions;
        for (auto id : hierarchy)
        {
            const auto* data = scene.Find(id)->GetComponent<ActorData<Person>>();
            if (data && data->value.health > 0
                && ((data->value.returningHome && !data->value.AtHome())
                    || data->value.awaitingTreatment))
            {
                int homeRegion = map.RegionAt(data->value.home);
                if (std::find(returningRegions.begin(), returningRegions.end(), homeRegion)
                    == returningRegions.end())
                {
                    returningRegions.push_back(homeRegion);
                }
            }
        }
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
            const auto* personData = actor->GetComponent<ActorData<Person>>();
            bool returningPerson =
                personData && personData->value.health > 0
                && ((personData->value.returningHome && !personData->value.AtHome())
                    || personData->value.awaitingTreatment);
            bool activeDoctor = personData && personData->value.isDoctor
                                && std::find(returningRegions.begin(),
                                             returningRegions.end(),
                                             map.RegionAt(personData->value.home))
                                       != returningRegions.end();
            bool returnCollision =
                actor->GetComponent<ActorData<Prop>>()
                && std::any_of(returningRegions.begin(),
                               returningRegions.end(),
                               [&](int homeRegion)
                               {
                                   return map.InProcessingRange(map.RegionAt({p.x, p.y}),
                                                                homeRegion);
                               });
            actor->processingEnabled = global || displacedEnemy || returningPerson || activeDoctor
                                       || returnCollision
                                       || map.InProcessingRange(map.RegionAt({p.x, p.y}), region);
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
    double regenerationRemainder = 0;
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
        targetNavigation.clear();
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
                        Person npc{p.x, p.y, int(populationRandom() % 3), names[nameIndex++]};
                        npc.autonomousHunt = count < 5;
                        npc.isDoctor = count == 5;
                        npc.direction = count % 4;
                        npc.huntReplan = count * .05f;
                        people.push_back(npc);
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
        regenerationRemainder = 0;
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
        UpdateCharacterRegeneration(dt, &enemies);
        {
            perf::Scope profile(perf::Timer::Regeneration);
            perf::Count(perf::Counter::RegenerationCharacters);
            perf::Count(perf::Counter::RegenerationHealthRestored,
                        RegenerateHealth(health, MaxHealth(), regenerationRemainder, dt));
        }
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
            navigation = map.Distances(player, true);
            navigationTimer = .25f;
        }
        {
            perf::Scope enemyProfile(perf::Timer::Enemies);
            const auto targets = EnemyTargets(dt);
            const bool playerSafe = map.Safe(player);
            const bool enteredSafe = playerSafe && !playerWasSafe;
            playerWasSafe = playerSafe;
            for (auto& enemy : enemies)
            {
                if (enteredSafe && enemy.health > 0)
                {
                    enemy.health = enemy.maxHealth;
                    enemy.regenerationRemainder = 0;
                    enemy.flash = 0;
                }
                const CombatTarget* target = NearestEnemyTarget(enemy, targets);
                game::ActorId targetId = target ? target->id : game::NoActor;
                if (enemy.targetId != targetId)
                {
                    enemy.windup = 0;
                    enemy.waypoint = enemy.position;
                    enemy.targetId = targetId;
                }
                if (!target && enemy.health > 0 && !enemy.returnPath.empty())
                {
                    enemy.returning = true;
                }
                float distance = target ? std::hypot(float(target->position.x - enemy.position.x),
                                                     float(target->position.y - enemy.position.y))
                                        : Distance(enemy.position);
                if (enemy.returning && target)
                {
                    enemy.returning = false;
                    enemy.waypoint = enemy.position;
                }
                if (!target && distance > SimulationRadius && !enemy.returning && !enemy.npcCombat)
                {
                    perf::Count(perf::Counter::DistantActorsSkipped);
                    continue;
                }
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
                perf::Count(perf::Counter::NearbyActorsUpdated);
                enemy.moving = false;
                enemy.cooldown = (std::max)(0.f, enemy.cooldown - dt);
                if (enemy.windup > 0)
                {
                    enemy.windup -= dt;
                    if (enemy.windup <= 0)
                    {
                        enemy.cooldown = 1.1f;
                        if (target && distance < 1.45f
                            && map.ClearLine(enemy.position, target->position))
                        {
                            DamageEnemyTarget(enemy, *target);
                            if (outcome)
                            {
                                break;
                            }
                        }
                    }
                    continue;
                }
                if (!target && !enemy.returning)
                {
                    enemy.windup = 0;
                    continue;
                }
                if (!enemy.returning && target && distance < 1.2f
                    && map.ClearLine(enemy.position, target->position))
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
                Point next = target ? target->position : enemy.home;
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
                else if (target && !EnemyRouteClear(enemy.position, target->position))
                {
                    const auto& targetDistances = TargetDistances(*target);
                    int x = int(enemy.position.x), y = int(enemy.position.y);
                    if (x < 0 || y < 0 || x >= LevelMap::Width || y >= LevelMap::Height)
                    {
                        continue;
                    }
                    int best = targetDistances[y * LevelMap::Width + x];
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
                                int cost = targetDistances[ny * LevelMap::Width + nx];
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
            UpdateNpcHunters(dt);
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
