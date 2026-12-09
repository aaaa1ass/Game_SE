#pragma once
#include "SceneGraph.h"
#include <iterator>
#include <initializer_list>
#include <cmath>

namespace tutorial
{
// Keep fractional recovery so low maximum health and short frames retain the same rate.
inline int RegenerateHealth(int& health, int maximum, double& remainder, float dt)
{
    if (health <= 0 || health >= maximum)
    {
        remainder = 0;
        return 0;
    }
    if (!(dt > 0) || !std::isfinite(dt))
    {
        return 0;
    }
    remainder += double(maximum) * .01 * double(dt);
    int amount = int((std::min)(double(maximum - health), std::floor(remainder + 1e-6)));
    health += amount;
    remainder = health == maximum ? 0 : (std::max)(0.0, remainder - amount);
    return amount;
}

// Compatibility access to a world coordinate. Bound values live ONLY in the Actor transform.
// Copies are detached values, so render/cache temporaries cannot move the original Actor.
class Coordinate
{
    game::SceneGraph* scene = nullptr;
    game::ActorId id = game::NoActor;
    int axis = 0;
    float value = 0;

public:
    Coordinate(float initial = 0)
        : value(initial)
    {
    }

    Coordinate(const Coordinate& other)
        : value(float(other))
    {
    }

    operator float() const
    {
        if (!scene || !scene->Find(id))
        {
            return value;
        }
        auto p = scene->World(id).position;
        return axis == 0 ? p.x : (axis == 1 ? p.y : p.z);
    }

    Coordinate& operator=(float next)
    {
        if (scene && scene->Find(id))
        {
            auto p = scene->World(id).position;
            (axis == 0 ? p.x : (axis == 1 ? p.y : p.z)) = next;
            // A collapsed parent cannot be inverted. Leave the coordinate unchanged in that case.
            scene->SetWorldPosition(id, p);
        }
        else
        {
            value = next;
        }
        return *this;
    }

    Coordinate& operator=(const Coordinate& other)
    {
        return *this = float(other);
    }

    Coordinate& operator+=(float amount)
    {
        return *this = float(*this) + amount;
    }

    Coordinate& operator-=(float amount)
    {
        return *this = float(*this) - amount;
    }

    void Bind(game::Actor& actor, int component)
    {
        float initial = *this;
        scene = &actor.Scene();
        id = actor.Id();
        axis = component;
        *this = initial;
    }
};

struct Point
{
    Coordinate x, y;
};

struct Prop
{
    Coordinate x, y;
    float w, d, h;
    int kind;
};

struct Person
{
    Coordinate x, y;
    int kind;
    std::wstring name;
    int characterLevel = 1;
    int experience = 0;
    int totalExperience = 0;
    int strength = 0, vitality = 0, guard = 0;
    int unspentPoints = 0;
    int health = 100;
    double regenerationRemainder = 0;
    float hurtFlash = 0;
    int kills = 0;
    double nextAttackTime = 0;
    bool autonomousHunt = false;
    bool moving = false;
    int direction = 0;
    float animation = 0;
    float huntReplan = 0;
    game::ActorId huntTarget = game::NoActor;
    std::vector<Point> huntPath;
    size_t huntPathIndex = 0;
    Point home{};
    bool returningHome = false;
    bool isDoctor = false;
    bool awaitingTreatment = false;
    bool receivingTreatment = false;
    bool treating = false;
    game::ActorId patientId = game::NoActor;
    double healRemainder = 0;
    float treatmentTime = 0;

    bool LowHealth() const
    {
        return health > 0 && std::int64_t(health) * 4 < MaxHealth();
    }

    bool AtHome() const
    {
        float dx = x - home.x;
        float dy = y - home.y;
        return dx * dx + dy * dy < .000001f;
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

    void AddExperience(int amount)
    {
        if (amount <= 0)
        {
            return;
        }
        totalExperience += amount;
        experience += amount;
        while (experience >= NextExperience())
        {
            experience -= NextExperience();
            ++characterLevel;
            unspentPoints += 2;
        }
    }

    bool Allocate(int stat)
    {
        if (unspentPoints <= 0 || stat < 0 || stat > 2)
        {
            return false;
        }
        if (stat == 0)
        {
            ++strength;
        }
        else if (stat == 1)
        {
            ++vitality;
            health += 15;
        }
        else
        {
            ++guard;
        }
        --unspentPoints;
        return true;
    }
};

struct Animal
{
    Point position, home;
    int kind;
    float phase;
    Coordinate height = 0;
    bool moving = false;
    float facing = 1;
};

struct Enemy
{
    static constexpr int BaseHealth = 42;

    Point position;
    Point home;
    std::vector<Point> returnPath;
    bool returning = false;
    Point waypoint{0, 0};
    int health = BaseHealth;
    double regenerationRemainder = 0;
    int maxHealth = BaseHealth;
    bool boss = false;
    float cooldown = 1;
    float windup = 0;
    float respawn = 0;
    float flash = 0;
    float animation = 0;
    int direction = 0;
    bool moving = false;
    int level = 1;
    bool npcCombat = false;
    game::ActorId targetId = game::NoActor;

    int AttackPower() const
    {
        const int baseAttack = boss ? 28 : 14;
        return baseAttack + baseAttack * (level - 1) / 4;
    }

    float MoveSpeed() const
    {
        return 1.65f + .10f * (level - 1);
    }
};

struct Drop
{
    Point position;
    int kind;
};

struct FloatingNumber
{
    Point position;
    std::wstring text;
    float life = 1;
    bool positive = false;
};

enum class WorldRole
{
    Player,
    Prop,
    Person,
    Animal,
    Enemy,
    Drop,
    Number,
    Terrain,
    Rain,
    Attack,
    LevelUp,
    Marker
};

class WorldVisual : public game::SpriteComponent
{
public:
    WorldRole role;
    float footprintWidth = 0;
    float footprintDepth = 0;

    explicit WorldVisual(WorldRole value)
        : role(value)
    {
        heightDepthScale = 1.f / 16.f;
        layer = role == WorldRole::Terrain                                ? -100
                : role == WorldRole::Rain                                 ? 100
                : role == WorldRole::Number                               ? 200
                : role == WorldRole::Marker                               ? 300
                : role == WorldRole::Attack || role == WorldRole::LevelUp ? 50
                                                                          : 0;
    }

    float WorldDepth(const game::WorldTransform& world) const override
    {
        if (role != WorldRole::Prop)
        {
            return SpriteComponent::WorldDepth(world);
        }
        float xEdge = (world.xx + world.yx) * footprintWidth;
        float yEdge = (world.xy + world.yy) * footprintDepth;
        return world.position.x + world.position.y + (std::max)(0.f, xEdge) + (std::max)(0.f, yEdge)
               + world.position.z * heightDepthScale;
    }
};

template <class T> class ActorData : public game::ActorComponent
{
public:
    bool WantsUpdate() const override
    {
        return false;
    }

    T value;

    explicit ActorData(const T& initial)
        : value(initial)
    {
    }
};

inline void BindPosition(Point& p, game::Actor& actor)
{
    p.x.Bind(actor, 0);
    p.y.Bind(actor, 1);
    actor.GetComponent<WorldVisual>()->modelKey = "human_atlas";
}

inline void BindPosition(Prop& p, game::Actor& actor)
{
    p.x.Bind(actor, 0);
    p.y.Bind(actor, 1);
    actor.GetComponent<WorldVisual>()->footprintWidth = p.w;
    actor.GetComponent<WorldVisual>()->footprintDepth = p.d;
    actor.GetComponent<WorldVisual>()->modelKey =
        "prop_" + std::to_string(p.kind) + "_" + std::to_string(int(p.w * 100)) + "_"
        + std::to_string(int(p.d * 100)) + "_" + std::to_string(int(p.h));
}

inline void BindPosition(Person& p, game::Actor& actor)
{
    p.home = {p.x, p.y};
    p.x.Bind(actor, 0);
    p.y.Bind(actor, 1);
    actor.GetComponent<WorldVisual>()->modelKey = "human_atlas";
}

inline void BindPosition(Animal& animal, game::Actor& actor)
{
    BindPosition(animal.position, actor);
    animal.height.Bind(actor, 2);
    actor.GetComponent<WorldVisual>()->modelKey = "animal_" + std::to_string(animal.kind);
}

inline void BindPosition(Enemy& enemy, game::Actor& actor)
{
    BindPosition(enemy.position, actor);
}

inline void BindPosition(Drop& drop, game::Actor& actor)
{
    BindPosition(drop.position, actor);
    actor.GetComponent<WorldVisual>()->modelKey = "loot_" + std::to_string(drop.kind);
}

inline void BindPosition(FloatingNumber& number, game::Actor& actor)
{
    BindPosition(number.position, actor);
    actor.GetComponent<WorldVisual>()->modelKey.clear();
}

template <class T>
game::Actor& SpawnObject(game::SceneGraph& scene,
                         WorldRole role,
                         const T& value,
                         game::ActorId parent = game::NoActor)
{
    static const char* names[] = {"Player",
                                  "Prop",
                                  "NPC",
                                  "Animal",
                                  "Enemy",
                                  "Item",
                                  "FloatingText",
                                  "Terrain",
                                  "Rain",
                                  "Attack",
                                  "LevelUp",
                                  "Marker"};
    auto& actor = scene.Spawn(names[static_cast<int>(role)], parent);
    actor.name += "_" + std::to_string(actor.Id());
    actor.AddComponent<WorldVisual>(role);
    auto& data = actor.AddComponent<ActorData<T>>(value).value;
    BindPosition(data, actor);
    return actor;
}

// A typed handle view, NOT a second object store. SceneGraph owns every payload and transform.
// Iteration excludes destroyed and inactive actors; hidden actors still participate in gameplay.
template <class T> class ActorList
{
    game::SceneGraph& scene;
    WorldRole role;
    std::vector<game::ActorId> ids;

    bool Live(size_t index) const
    {
        perf::Count(perf::Counter::ListScans);
        return index < ids.size() && scene.IsActive(ids[index]);
    }

public:
    template <bool Constant> class Iterator
    {
        friend class ActorList;
        using Owner = typename std::conditional<Constant, const ActorList, ActorList>::type;
        Owner* owner;
        size_t index;

        void Skip()
        {
            while (index < owner->ids.size() && !owner->Live(index))
            {
                ++index;
            }
        }

    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using reference = typename std::conditional<Constant, const T&, T&>::type;
        using pointer = typename std::conditional<Constant, const T*, T*>::type;

        Iterator(Owner* collection, size_t offset)
            : owner(collection),
              index(offset)
        {
            Skip();
        }

        reference operator*() const
        {
            return owner->scene.Find(owner->ids[index])
                ->template GetComponent<ActorData<T>>()
                ->value;
        }

        pointer operator->() const
        {
            return &**this;
        }

        game::ActorId Id() const
        {
            return owner->ids[index];
        }

        Iterator& operator++()
        {
            ++index;
            Skip();
            return *this;
        }

        Iterator operator++(int)
        {
            auto previous = *this;
            ++*this;
            return previous;
        }

        Iterator operator+(size_t count) const
        {
            auto result = *this;
            while (count-- && result.index < owner->ids.size())
            {
                ++result;
            }
            return result;
        }

        bool operator==(const Iterator& other) const
        {
            return owner == other.owner && index == other.index;
        }

        bool operator!=(const Iterator& other) const
        {
            return !(*this == other);
        }
    };

    ActorList(game::SceneGraph& owner, WorldRole kind)
        : scene(owner),
          role(kind)
    {
    }

    // ID lookup view includes inactive actors; ownership remains in SceneGraph.
    const std::vector<game::ActorId>& StoredIds() const
    {
        return ids;
    }

    ActorList(const ActorList&) = delete;
    ActorList& operator=(const ActorList&) = delete;

    Iterator<false> begin()
    {
        return {this, 0};
    }

    Iterator<false> end()
    {
        return {this, ids.size()};
    }

    Iterator<true> begin() const
    {
        return {this, 0};
    }

    Iterator<true> end() const
    {
        return {this, ids.size()};
    }

    size_t size() const
    {
        return size_t(std::distance(begin(), end()));
    }

    bool empty() const
    {
        return begin() == end();
    }

    T& operator[](size_t index)
    {
        return *(begin() + index);
    }

    const T& operator[](size_t index) const
    {
        return *(begin() + index);
    }

    T& front()
    {
        return *begin();
    }

    const T& front() const
    {
        return *begin();
    }

    game::ActorId IdAt(size_t index) const
    {
        auto position = begin() + index;
        return position == end() ? game::NoActor : ids[position.index];
    }

    void push_back(const T& value)
    {
        ids.erase(std::remove_if(ids.begin(),
                                 ids.end(),
                                 [&](game::ActorId id)
                                 {
                                     return !scene.Find(id);
                                 }),
                  ids.end());
        ids.push_back(SpawnObject(scene, role, value).Id());
    }

    void clear()
    {
        for (auto id : ids)
        {
            scene.Destroy(id);
        }
        ids.clear();
    }

    Iterator<false> erase(Iterator<false> first, Iterator<false> last)
    {
        for (size_t i = first.index; i < last.index; ++i)
        {
            scene.Destroy(ids[i]);
        }
        ids.erase(ids.begin() + first.index, ids.begin() + last.index);
        return {this, first.index};
    }

    Iterator<false> erase(Iterator<false> position)
    {
        scene.Destroy(ids[position.index]);
        ids.erase(ids.begin() + position.index);
        return {this, position.index};
    }

    ActorList& operator=(std::initializer_list<T> values)
    {
        clear();
        for (const auto& value : values)
        {
            push_back(value);
        }
        return *this;
    }

    ActorList& operator=(const std::vector<T>& values)
    {
        clear();
        for (const auto& value : values)
        {
            push_back(value);
        }
        return *this;
    }
};

// Snapshot once per gameplay operation; direct one-off queries still refresh for correctness.
class CollisionWorld
{
    struct Shape
    {
        game::ActorId id;
        std::array<game::Vector3, 4> corners;
        float minX, minY, maxX, maxY;
    };

    struct ColliderState
    {
        game::ActorId id;
        game::WorldTransform world;
        float w, d;

        bool operator==(const ColliderState& other) const
        {
            return id == other.id && w == other.w && d == other.d && world.xx == other.world.xx
                   && world.xy == other.world.xy && world.yx == other.world.yx
                   && world.yy == other.world.yy && world.position.x == other.world.position.x
                   && world.position.y == other.world.position.y
                   && world.position.z == other.world.position.z
                   && world.heightScale == other.world.heightScale;
        }
    };

    mutable std::vector<ColliderState> colliderStates;
    mutable std::vector<ColliderState> nextColliderStates;

    const game::SceneGraph& scene;
    const std::vector<game::ActorId>* candidates = nullptr;
    mutable std::vector<Shape> shapes;
    mutable std::vector<Shape> scratch;
    mutable std::map<std::pair<int, int>, std::vector<size_t>> buckets;
    mutable std::vector<size_t> oversized;
    mutable std::vector<std::uint64_t> visited;
    mutable std::uint64_t querySerial = 0, revision = 1;
    mutable unsigned batchDepth = 0;

    static int Cell(float value)
    {
        return int(std::floor(value / 4.f));
    }

    static bool Equal(const Shape& a, const Shape& b)
    {
        if (a.id != b.id)
        {
            return false;
        }
        for (size_t i = 0; i < 4; ++i)
        {
            if (a.corners[i].x != b.corners[i].x || a.corners[i].y != b.corners[i].y)
            {
                return false;
            }
        }
        return true;
    }

    bool Test(size_t index, float x, float y, float radius) const
    {
        if (visited[index] == querySerial)
        {
            return false;
        }
        visited[index] = querySerial;
        perf::Count(perf::Counter::CollisionCandidates);
        const auto& shape = shapes[index];
        if (x + radius < shape.minX || x - radius > shape.maxX || y + radius < shape.minY
            || y - radius > shape.maxY)
        {
            return false;
        }
        perf::Count(perf::Counter::CollisionExact);
        bool positive = false, negative = false;
        for (size_t i = 0; i < 4; ++i)
        {
            auto a = shape.corners[i], b = shape.corners[(i + 1) % 4];
            float dx = b.x - a.x, dy = b.y - a.y;
            float cross = dx * (y - a.y) - dy * (x - a.x);
            positive = positive || cross > .00001f;
            negative = negative || cross < -.00001f;
            float lengthSquared = dx * dx + dy * dy;
            float t =
                lengthSquared > .000001f
                    ? (std::max)(0.f,
                                 (std::min)(1.f, ((x - a.x) * dx + (y - a.y) * dy) / lengthSquared))
                    : 0;
            float ox = x - a.x - t * dx, oy = y - a.y - t * dy;
            if (ox * ox + oy * oy < radius * radius)
            {
                return true;
            }
        }
        return !(positive && negative);
    }

public:
    explicit CollisionWorld(const game::SceneGraph& owner)
        : scene(owner)
    {
    }

    void SetCandidates(const std::vector<game::ActorId>* value)
    {
        candidates = value;
    }

    void Refresh() const
    {
        perf::Scope profile(perf::Timer::CollisionRefresh);
        auto& states = nextColliderStates;
        states.clear();
        for (auto id : candidates ? *candidates : scene.Hierarchy())
        {
            const auto* actor = scene.Find(id);
            if (!actor || !scene.IsActive(id))
            {
                continue;
            }
            const auto* prop = actor->GetComponent<ActorData<Prop>>();
            if (!prop)
            {
                continue;
            }
            auto world = scene.World(id);
            if (std::abs(world.xx * world.yy - world.xy * world.yx) < .000001f)
            {
                continue;
            }
            states.push_back({id, world, prop->value.w, prop->value.d});
        }
        if (states == colliderStates)
        {
            perf::Count(perf::Counter::CollisionSnapshotHits);
            return;
        }
        colliderStates.swap(states);
        auto& next = scratch;
        next.clear();
        next.reserve(colliderStates.size());
        for (const auto& state : colliderStates)
        {
            const auto& world = state.world;
            Shape shape{state.id,
                        {{world.TransformPoint({0, 0, 0}),
                          world.TransformPoint({state.w, 0, 0}),
                          world.TransformPoint({state.w, state.d, 0}),
                          world.TransformPoint({0, state.d, 0})}},
                        0,
                        0,
                        0,
                        0};
            shape.minX = shape.maxX = shape.corners[0].x;
            shape.minY = shape.maxY = shape.corners[0].y;
            for (const auto& corner : shape.corners)
            {
                shape.minX = (std::min)(shape.minX, corner.x);
                shape.maxX = (std::max)(shape.maxX, corner.x);
                shape.minY = (std::min)(shape.minY, corner.y);
                shape.maxY = (std::max)(shape.maxY, corner.y);
            }
            next.push_back(shape);
        }
        if (next.size() == shapes.size()
            && std::equal(next.begin(), next.end(), shapes.begin(), Equal))
        {
            return;
        }
        shapes.swap(next);
        buckets.clear();
        oversized.clear();
        visited.assign(shapes.size(), 0);
        ++revision;
        perf::Count(perf::Counter::CollisionRebuilds);
        for (size_t i = 0; i < shapes.size(); ++i)
        {
            const auto& shape = shapes[i];
            int x0 = Cell(shape.minX), x1 = Cell(shape.maxX);
            int y0 = Cell(shape.minY), y1 = Cell(shape.maxY);
            if ((double(x1) - x0 + 1) * (double(y1) - y0 + 1) > 4096)
            {
                oversized.push_back(i);
                continue;
            }
            for (int y = y0; y <= y1; ++y)
            {
                for (int x = x0; x <= x1; ++x)
                {
                    buckets[{x, y}].push_back(i);
                }
            }
        }
    }

    class Scope
    {
        const CollisionWorld* world;

    public:
        explicit Scope(const CollisionWorld* value)
            : world(value)
        {
            if (!world)
            {
                return;
            }
            if (!world->batchDepth)
            {
                world->Refresh();
            }
            ++world->batchDepth;
        }

        explicit Scope(const CollisionWorld& value)
            : Scope(&value)
        {
        }

        ~Scope()
        {
            if (world)
            {
                --world->batchDepth;
            }
        }

        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;
    };

    std::uint64_t Revision() const
    {
        if (!batchDepth)
        {
            Refresh();
        }
        return revision;
    }

    bool Blocks(float x, float y, float radius) const
    {
        if (!batchDepth)
        {
            Refresh();
        }
        perf::Count(perf::Counter::CollisionQueries);
        if (++querySerial == 0)
        {
            std::fill(visited.begin(), visited.end(), 0);
            ++querySerial;
        }
        int x0 = Cell(x - radius), x1 = Cell(x + radius);
        int y0 = Cell(y - radius), y1 = Cell(y + radius);
        if ((double(x1) - x0 + 1) * (double(y1) - y0 + 1) > 4096)
        {
            for (size_t i = 0; i < shapes.size(); ++i)
            {
                if (Test(i, x, y, radius))
                {
                    return true;
                }
            }
            return false;
        }
        for (int by = y0; by <= y1; ++by)
        {
            for (int bx = x0; bx <= x1; ++bx)
            {
                auto found = buckets.find({bx, by});
                if (found == buckets.end())
                {
                    continue;
                }
                for (auto index : found->second)
                {
                    if (Test(index, x, y, radius))
                    {
                        return true;
                    }
                }
            }
        }
        for (auto index : oversized)
        {
            if (Test(index, x, y, radius))
            {
                return true;
            }
        }
        return false;
    }
};

inline bool Blocks(const game::SceneGraph& scene, float x, float y, float radius)
{
    CollisionWorld query(scene);
    return query.Blocks(x, y, radius);
}
} // namespace tutorial
