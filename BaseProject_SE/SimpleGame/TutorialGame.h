#pragma once
#include "WorldActors.h"
#include "TownState.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace tutorial
{
// Ground coordinates, collision and quest state never depend on OpenGL.
class Game
{
public:
    // Previous traversable bounds were 8.2 x 23.5. New bounds are 16.4 x 70.5 (6x area).
    static float MinX()
    {
        return 4.45f;
    }

    static float MaxX()
    {
        return 20.85f;
    }

    static float MinY()
    {
        return 1.f;
    }

    static float MaxY()
    {
        return 71.5f;
    }

    static float PlayerSpeed()
    {
        return 4.8f;
    } // Previous 3.2 x 1.5.

    TownState town;
    game::SceneGraph scene;
    CollisionWorld collisions{scene};
    game::ActorId playerId = game::NoActor;
    game::ActorId terrainId = game::NoActor;
    game::ActorId rainId = game::NoActor;
    game::ActorId markerId = game::NoActor;
    game::ActorId witnessId = game::NoActor;
    game::ActorId suspectId = game::NoActor;
    game::ActorId phoneId = game::NoActor;
    Point player{7, 18}; // Non-owning coordinate view; safe even after Actor destruction.
    bool keys[256]{};
    ActorList<Prop> props;
    ActorList<Person> people;
    ActorList<Animal> animals;
    int stage = 0, outcome = 0, facing = 0;
    float elapsed = 0, moved = 0, worldTime = 0, walkCycle = 0;
    bool moving = false, journal = false, paused = false;
    std::vector<std::wstring> dialogue;
    size_t page = 0;

    Game()
        : props(scene, WorldRole::Prop),
          people(scene, WorldRole::Person),
          animals(scene, WorldRole::Animal)
    {
        Reset();
    }

    game::ActorId
    SpawnEffect(WorldRole role, const std::string& name, game::ActorId parent = game::NoActor)
    {
        auto& actor = scene.Spawn(name, parent);
        actor.AddComponent<WorldVisual>(role);
        return actor.Id();
    }

    bool PlayerActive() const
    {
        return scene.IsActive(playerId);
    }

    void ResetScene()
    {
        props.clear();
        people.clear();
        animals.clear();
        scene.Clear();
        playerId = SpawnObject(scene, WorldRole::Player, Point{7, 18}).Id();
        terrainId = SpawnEffect(WorldRole::Terrain, "Terrain");
        rainId = SpawnEffect(WorldRole::Rain, "Rain");
        markerId = SpawnEffect(WorldRole::Marker, "Objective marker");
        BindPosition(player, *scene.Find(playerId));
    }

    void Reset()
    {
        ResetScene();
        player = {7, 18};
        stage = outcome = facing = 0;
        elapsed = moved = worldTime = walkCycle = 0;
        moving = journal = paused = false;
        dialogue.clear();
        page = 0;
        std::fill(keys, keys + 256, false);
        props.clear();
        animals.clear();
        for (int y = 1; y < 71; y += 5)
        {
            props.push_back({.3f, float(y), 3.8f, 3.7f, 110.f * 3.7f / 3, 0});
            props.push_back({21.3f, float(y), 4.5f, 3.6f, 110.f * 3.6f / 3, 0});
            // Leave junctions open to connect both streets.
            if ((y < 13 || y > 20) && (y < 42 || y > 49))
            {
                props.push_back({13.1f, float(y), 2.1f, 3.5f, 110.f * 2.1f / 3, 0});
            }
        }
        for (int y = 3; y < 71; y += 4)
        {
            props.push_back({5.f, float(y), .55f, .55f, 65, 1});
            props.push_back({11.6f, float(y), .55f, .55f, 65, 1});
            props.push_back({20.f, float(y), .55f, .55f, 65, 1});
        }
        for (int y = 5; y < 71; y += 6)
        {
            props.push_back({6.1f, float(y), .18f, .18f, 90, 2});
            props.push_back({19.7f, float(y + 1), .18f, .18f, 90, 2});
        }
        props.push_back({11.7f, 10.5f, .65f, .65f, 45, 3});
        phoneId = props.IdAt(props.size() - 1);
        props.push_back({8.3f, 3.5f, 1.35f, 2.6f, 23, 4});
        props.push_back({9.8f, 20.5f, 1.35f, 2.6f, 23, 4});
        props.push_back({17.f, 36.5f, 1.35f, 2.6f, 23, 4});
        props.push_back({8.3f, 52.5f, 1.35f, 2.6f, 23, 4});
        // 5 * 1.5 = 7.5, rounded up to 8 people. Quest actors retain their original positions.
        people = {{6.9f, 15.3f, 0},
                  {11.f, 6.8f, 1},
                  {6.8f, 3.2f, 2},
                  {12.2f, 18.2f, 3},
                  {7.f, 23.f, 2},
                  {19.5f, 30.f, 3},
                  {12.f, 46.f, 0},
                  {6.6f, 62.f, 2}};
        witnessId = people.IdAt(0);
        suspectId = people.IdAt(1);
        const Point birds[] = {{7, 12},
                               {7.5f, 12.2f},
                               {8, 12.5f},
                               {10, 17},
                               {10.6f, 17.2f},
                               {17, 28},
                               {17.5f, 29},
                               {8, 44},
                               {8.5f, 44.3f},
                               {18, 61}};
        for (int i = 0; i < 10; ++i)
        {
            animals.push_back({birds[i], birds[i], 0, i * 1.31f});
        }
        const Point cats[] = {{6.2f, 19.5f}, {19.5f, 24}, {12.3f, 50}};
        for (int i = 0; i < 3; ++i)
        {
            animals.push_back({cats[i], cats[i], 1, i * 2.17f});
        }
        Say({L"23시 41분, 제9구역. 또다시 누군가가 대체되었다는 신고가 들어왔다.",
             L"WASD로 이동합니다. E로 대화·조사하고, J로 사건 수첩을 확인합니다.",
             L"가로등 아래의 목격자를 찾아가세요. 황색 표식을 따라가면 됩니다."});
    }

    void Say(std::vector<std::wstring> lines)
    {
        dialogue = lines;
        page = 0;
    }

    bool Talking() const
    {
        return !dialogue.empty();
    }

    game::ActorId TargetId() const
    {
        auto id = stage < 2 ? witnessId : stage == 2 ? phoneId : suspectId;
        return scene.IsActive(id) ? id : game::NoActor;
    }

    Point Target() const
    {
        auto id = TargetId();
        if (!id)
        {
            return {100000, 100000};
        }
        auto p = scene.World(id).position;
        return {p.x, p.y};
    }

    void RefreshMarker(game::ActorId target)
    {
        auto* marker = scene.Find(markerId);
        if (!marker)
        {
            return;
        }
        marker->GetComponent<WorldVisual>()->enabled = target != game::NoActor;
        scene.Attach(markerId, target);
    }

    float Distance(Point p) const
    {
        return std::sqrt((player.x - p.x) * (player.x - p.x) + (player.y - p.y) * (player.y - p.y));
    }

    bool Walkable(float x, float y, float radius = .22f) const
    {
        if (x < MinX() || x > MaxX() || y < MinY() || y > MaxY())
        {
            return false;
        }
        return !collisions.Blocks(x, y, radius);
    }

    void UpdateAnimals(float dt)
    {
        perf::Scope profile(perf::Timer::Animals);
        for (auto& a : animals)
        {
            float dx = a.position.x - player.x, dy = a.position.y - player.y;
            float distance = std::sqrt(dx * dx + dy * dy);
            bool fleeing = distance < (a.kind == 0 ? 2.3f : 1.8f);
            a.phase += dt * (fleeing ? 12.f : 3.f);
            float speed = a.kind == 0 ? .35f : .5f;
            if (fleeing)
            {
                speed = a.kind == 0 ? 2.8f : 2.1f;
                if (distance < .01f)
                {
                    dx = 1;
                    dy = 0;
                }
            }
            else
            {
                dx = a.home.x + std::sin(a.phase * .25f) * 1.1f - a.position.x;
                dy = a.home.y + std::cos(a.phase * .21f) * .9f - a.position.y;
                if (std::sin(a.phase * .4f) > .5f)
                {
                    speed = 0;
                }
            }
            float length = std::sqrt(dx * dx + dy * dy);
            Point before = a.position;
            if (length > .01f)
            {
                dx *= speed * dt / length;
                dy *= speed * dt / length;
                if (Walkable(a.position.x + dx, a.position.y, .12f))
                {
                    a.position.x += dx;
                }
                if (Walkable(a.position.x, a.position.y + dy, .12f))
                {
                    a.position.y += dy;
                }
                if (std::abs(dx - dy) > .001f)
                {
                    a.facing = dx - dy > 0 ? 1.f : -1.f;
                }
            }
            a.moving =
                std::abs(before.x - a.position.x) + std::abs(before.y - a.position.y) > .0001f;
            float targetHeight = (a.kind == 0 && fleeing) ? 24.f : 0.f;
            a.height += (targetHeight - a.height) * (std::min)(1.f, dt * 5.f);
        }
    }

    void UpdateCharacterRegeneration(float dt, const ActorList<Enemy>* enemies = nullptr)
    {
        perf::Scope profile(perf::Timer::Regeneration);
        // Include inactive regions without activating their simulation or collision.
        for (auto id : people.StoredIds())
        {
            auto* actor = scene.Find(id);
            if (auto* data = actor->GetComponent<ActorData<Person>>())
            {
                auto& npc = data->value;
                perf::Count(perf::Counter::RegenerationCharacters);
                perf::Count(
                    perf::Counter::RegenerationHealthRestored,
                    RegenerateHealth(npc.health, npc.MaxHealth(), npc.regenerationRemainder, dt));
            }
        }
        if (!enemies)
        {
            return;
        }
        for (auto id : enemies->StoredIds())
        {
            auto* actor = scene.Find(id);
            if (auto* data = actor->GetComponent<ActorData<Enemy>>())
            {
                auto& enemy = data->value;
                perf::Count(perf::Counter::RegenerationCharacters);
                perf::Count(perf::Counter::RegenerationHealthRestored,
                            RegenerateHealth(enemy.health,
                                             enemy.maxHealth,
                                             enemy.regenerationRemainder,
                                             dt));
            }
        }
    }

    void Update(float dt)
    {
        moving = false;
        if (paused || outcome || !PlayerActive())
        {
            return;
        }
        CollisionWorld::Scope collisionBatch(collisions);
        worldTime += dt;
        UpdateAnimals(dt);
        if (Talking() || journal)
        {
            return;
        }
        elapsed += dt;
        UpdateCharacterRegeneration(dt);
        perf::Scope playerProfile(perf::Timer::Player);
        float sx = float(keys['d']) - float(keys['a']), sy = float(keys['s']) - float(keys['w']);
        float dx = sx + sy, dy = sy - sx, n = std::sqrt(dx * dx + dy * dy);
        if (n > 0)
        {
            dx = dx / n * PlayerSpeed() * dt;
            dy = dy / n * PlayerSpeed() * dt;
            Point before = player;
            if (Walkable(player.x + dx, player.y))
            {
                player.x += dx;
            }
            if (Walkable(player.x, player.y + dy))
            {
                player.y += dy;
            }
            float travel = std::sqrt((player.x - before.x) * (player.x - before.x)
                                     + (player.y - before.y) * (player.y - before.y));
            moving = travel > .0001f;
            if (moving)
            {
                moved += dt;
                walkCycle += travel * 1.7f;
            }
            facing = std::abs(sx) > std::abs(sy) ? (sx > 0 ? 2 : 1) : (sy > 0 ? 0 : 3);
            if (stage == 0 && moved > .5f)
            {
                stage = 1;
            }
        }
    }

    void Press(unsigned char key)
    {
        CollisionWorld::Scope collisionBatch(collisions);
        if (key == 27)
        {
            paused = !paused;
            std::fill(keys, keys + 256, false);
            return;
        }
        if (key == 'r' && outcome)
        {
            Reset();
            return;
        }
        if (paused || outcome || !PlayerActive())
        {
            return;
        }
        if (key == 'j' && !Talking())
        {
            journal = !journal;
            return;
        }
        if (journal)
        {
            return;
        }
        if (Talking())
        {
            if (key == 'e' || key == ' ')
            {
                if (++page >= dialogue.size())
                {
                    dialogue.clear();
                    page = 0;
                }
            }
            return;
        }
        if (stage == 4 && Distance(Target()) < 2)
        {
            if (key == '1')
            {
                outcome = 1;
                return;
            }
            if (key == '2')
            {
                outcome = 2;
                return;
            }
        }
        if (key != 'e')
        {
            return;
        }
        if (Distance(Target()) < 1.8f)
        {
            if (stage < 2)
            {
                stage = 2;
                Say({L"목격자: 똑같은 얼굴을 한 사람이 둘이었어요. 한 명은 피를 흘렸죠.",
                     L"다른 한 명은 이름 없이 사람이 얼마나 살 수 있는지 묻더군요.",
                     L"파란 전화 부스에 녹음을 남겼어요. 그 사람을 찾아 주세요."});
            }
            else if (stage == 2)
            {
                stage = 3;
                Say({L"녹음: 눈을 뜨니 그의 얼굴이었어. 내가 원한 일이 아니야.",
                     L"시간이 갈수록 몸이 사라져. 살아 있으려면 그의 자리를 차지해야 해.",
                     L"수첩: 본체는 아직 살아 있을 수 있다. 도플갱어를 찾아 확인하자."});
            }
            else if (stage == 3)
            {
                stage = 4;
                Say({L"도플갱어: 그는 살아 있어. 아직 대체하지 않았어. 아직은.",
                     L"그의 딸이 기억나. 이 감정은 내 것일까? 그게 중요한 걸까?",
                     L"나를 보내 줘도, 죽음을 선택하겠다고 약속할 수는 없어.",
                     L"가까이에서 결정하세요. 1: 처단 / 2: 처단을 유예하고 감시 요청"});
            }
            else
            {
                Say({L"도플갱어: 나도 살고 싶어. 그도 그렇겠지.",
                     L"1: 처단 / 2: 유예. 어느 선택에도 확신은 없다."});
            }
            return;
        }
        for (const auto& p : people)
        {
            if (Distance({p.x, p.y}) < 1.4f)
            {
                Say({L"주민: 할 말 없어요. 그냥 집에 가고 싶어요."});
                return;
            }
        }
    }

    const wchar_t* Objective() const
    {
        switch (stage)
        {
            case 0:
                return L"01 / 인도를 따라 이동하기 [WASD]";
            case 1:
                return L"02 / 목격자와 대화하기 [E]";
            case 2:
                return L"03 / 파란 전화 부스 조사하기 [E]";
            case 3:
                return L"04 / 도플갱어 찾아가기 [E]";
            default:
                return L"05 / 결정하기: [1] 처단  [2] 유예";
        }
    }
};
} // namespace tutorial
