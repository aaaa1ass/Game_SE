#pragma once
#include "Actor.h"
#include <algorithm>
#include <map>
#include <stdexcept>

namespace game
{
class SceneGraph
{
    std::map<ActorId, std::unique_ptr<Actor>> actors;
    std::vector<ActorId> roots;
    ActorId nextId = 1;
    bool updating = false;
    bool hasDestroyed = false;
    mutable bool hierarchyValid = false;
    std::uint64_t structureRevision = 0;
    mutable std::vector<ActorId> hierarchyCache;
    mutable std::uint64_t worldSerial = 0;

    static void RemoveId(std::vector<ActorId>& ids, ActorId id)
    {
        ids.erase(std::remove(ids.begin(), ids.end(), id), ids.end());
    }

    std::vector<ActorId>& Siblings(Actor& actor)
    {
        return actor.parent == NoActor ? roots : actors.at(actor.parent)->children;
    }

    void MarkDestroyed(ActorId id)
    {
        auto found = actors.find(id);
        if (found == actors.end() || found->second->pendingDestroy)
        {
            return;
        }
        Actor& actor = *found->second;
        actor.pendingDestroy = true;
        hasDestroyed = true;
        hierarchyValid = false;
        ++structureRevision;
        for (ActorId child : actor.children)
        {
            MarkDestroyed(child);
        }
    }

    void AppendHierarchy(ActorId id, std::vector<ActorId>& result) const
    {
        const Actor* actor = Find(id);
        if (!actor)
        {
            return;
        }
        result.push_back(id);
        for (ActorId child : actor->children)
        {
            AppendHierarchy(child, result);
        }
    }

public:
    SceneGraph() = default;
    SceneGraph(const SceneGraph&) = delete;
    SceneGraph& operator=(const SceneGraph&) = delete;
    SceneGraph(SceneGraph&&) = delete;
    SceneGraph& operator=(SceneGraph&&) = delete;

    Actor& Spawn(std::string name, ActorId parent = NoActor)
    {
        Actor* ancestor = Find(parent);
        if (parent != NoActor && !ancestor)
        {
            throw std::invalid_argument("Actor parent does not belong to this live scene");
        }
        if (nextId == NoActor)
        {
            throw std::overflow_error("Actor IDs exhausted");
        }
        ActorId id = nextId++;
        std::unique_ptr<Actor> actor(new Actor(*this, id, std::move(name)));
        actor->parent = parent;
        Actor& result = *actor;
        actors.emplace(id, std::move(actor));
        hierarchyValid = false;
        ++structureRevision;
        (ancestor ? ancestor->children : roots).push_back(id);
        return result;
    }

    Actor* Find(ActorId id)
    {
        auto found = actors.find(id);
        return found == actors.end() || found->second->pendingDestroy ? nullptr
                                                                      : found->second.get();
    }

    const Actor* Find(ActorId id) const
    {
        auto found = actors.find(id);
        return found == actors.end() || found->second->pendingDestroy ? nullptr
                                                                      : found->second.get();
    }

    // Local transform is preserved. World transform can change after attaching to another parent.
    bool Attach(ActorId id, ActorId parent)
    {
        Actor* actor = Find(id);
        if (!actor || (parent != NoActor && !Find(parent)))
        {
            return false;
        }
        for (const Actor* ancestor = Find(parent); ancestor; ancestor = Find(ancestor->parent))
        {
            if (ancestor->id == id)
            {
                return false;
            }
        }
        if (actor->parent == parent)
        {
            return true;
        }
        RemoveId(Siblings(*actor), id);
        actor->parent = parent;
        Siblings(*actor).push_back(id);
        hierarchyValid = false;
        ++structureRevision;
        return true;
    }

    WorldTransform World(ActorId id) const
    {
        perf::Count(perf::Counter::WorldReads);
        const Actor* actor = Find(id);
        if (!actor)
        {
            throw std::invalid_argument("Actor is not alive in this scene");
        }
        const Actor* parent = Find(actor->parent);
        WorldTransform parentWorld;
        if (parent)
        {
            parentWorld = World(parent->id);
        }
        std::uint64_t parentRevision = parent ? parent->worldRevision : 0;
        if (actor->worldValid && actor->cachedLocal == actor->localTransform
            && actor->cachedParent == actor->parent
            && actor->cachedParentRevision == parentRevision)
        {
            perf::Count(perf::Counter::WorldHits);
            return actor->cachedWorld;
        }
        perf::Count(perf::Counter::WorldRebuilds);
        actor->cachedLocal = actor->localTransform;
        auto local = WorldTransform::FromLocal(actor->localTransform);
        actor->cachedWorld = parent ? parentWorld.Compose(local) : local;
        actor->cachedParent = actor->parent;
        actor->cachedParentRevision = parentRevision;
        actor->worldRevision = ++worldSerial;
        actor->worldValid = true;
        return actor->cachedWorld;
    }

    bool SetWorldPosition(ActorId id, Vector3 position)
    {
        Actor* actor = Find(id);
        if (!actor)
        {
            return false;
        }
        if (actor->parent == NoActor)
        {
            actor->localTransform.position = position;
            return true;
        }
        Vector3 local;
        if (!World(actor->parent).InversePoint(position, local))
        {
            return false;
        }
        actor->localTransform.position = local;
        return true;
    }

    bool IsActive(ActorId id) const
    {
        const Actor* actor = Find(id);
        if (!actor)
        {
            return false;
        }
        for (; actor; actor = Find(actor->parent))
        {
            if (!actor->active || !actor->processingEnabled)
            {
                return false;
            }
        }
        return true;
    }

    bool IsVisible(ActorId id) const
    {
        if (!IsActive(id))
        {
            return false;
        }
        for (const Actor* actor = Find(id); actor; actor = Find(actor->parent))
        {
            if (!actor->visible)
            {
                return false;
            }
        }
        return true;
    }

    std::uint64_t StructureRevision() const
    {
        return structureRevision;
    }

    const std::vector<ActorId>& Hierarchy() const
    {
        if (!hierarchyValid)
        {
            perf::Count(perf::Counter::HierarchyRebuilds);
            hierarchyCache.clear();
            hierarchyCache.reserve(actors.size());
            for (ActorId root : roots)
            {
                AppendHierarchy(root, hierarchyCache);
            }
            hierarchyValid = true;
        }
        return hierarchyCache;
    }

    // Sorting is a render concern. Hierarchy order must never be used as a painter's order.
    std::vector<ActorId>
    RenderOrder(const std::function<bool(const Actor&, const WorldTransform&)>& include = {},
                const std::vector<ActorId>* candidates = nullptr) const
    {
        perf::Scope profile(perf::Timer::RenderQueue);

        struct Entry
        {
            ActorId id;
            float depth;
            int layer;
        };

        std::vector<Entry> entries;
        for (ActorId id : candidates ? *candidates : Hierarchy())
        {
            const auto* actor = Find(id);
            if (!actor)
            {
                continue;
            }
            const auto* sprite = actor->GetComponent<SpriteComponent>();
            if (!sprite || !sprite->enabled || !IsVisible(id))
            {
                continue;
            }
            auto world = World(id);
            if (include && !include(*Find(id), world))
            {
                continue;
            }
            entries.push_back({id, sprite->WorldDepth(world), sprite->layer});
        }
        std::stable_sort(entries.begin(),
                         entries.end(),
                         [](const Entry& a, const Entry& b)
                         {
                             return a.layer == b.layer ? a.depth < b.depth : a.layer < b.layer;
                         });
        std::vector<ActorId> result;
        result.reserve(entries.size());
        for (const auto& entry : entries)
        {
            result.push_back(entry.id);
        }
        return result;
    }

    // Immediately becomes unfindable/inactive; storage is released only at a safe frame boundary.
    bool Destroy(ActorId id)
    {
        if (!Find(id))
        {
            return false;
        }
        MarkDestroyed(id);
        return true;
    }

    void Clear()
    {
        for (ActorId id : roots)
        {
            MarkDestroyed(id);
        }
        FlushDestroyed();
    }

    void FlushDestroyed()
    {
        if (updating || !hasDestroyed)
        {
            return;
        }
        perf::Scope profile(perf::Timer::SceneDestroy);
        // Unlink before erasing any parent, so no dangling parent lookup occurs.
        for (auto& entry : actors)
        {
            if (entry.second->pendingDestroy)
            {
                RemoveId(Siblings(*entry.second), entry.first);
            }
        }
        for (auto entry = actors.begin(); entry != actors.end();)
        {
            if (entry->second->pendingDestroy)
            {
                entry = actors.erase(entry);
            }
            else
            {
                ++entry;
            }
        }
        hasDestroyed = false;
    }

    void Update(float deltaTime, const std::vector<ActorId>* candidates = nullptr)
    {
        perf::Scope profile(perf::Timer::SceneUpdate);
        if (updating)
        {
            throw std::logic_error("SceneGraph::Update is not reentrant");
        }
        if (!std::isfinite(deltaTime) || deltaTime < 0)
        {
            throw std::invalid_argument("Invalid scene delta time");
        }

        // Snapshot both actors and components: additions begin ticking on the following update.
        struct TickEntry
        {
            ActorId id;
            ActorComponent* component;
        };

        std::vector<TickEntry> ticks;
        for (ActorId id : candidates ? *candidates : Hierarchy())
        {
            const auto* actor = Find(id);
            if (!actor || !IsActive(id))
            {
                continue;
            }
            for (const auto& component : actor->components)
            {
                if (component->WantsUpdate())
                {
                    ticks.push_back({id, component.get()});
                }
            }
        }
        updating = true;
        try
        {
            for (const auto& tick : ticks)
            {
                Actor* actor = Find(tick.id);
                if (actor && IsActive(tick.id) && tick.component->enabled)
                {
                    perf::Count(perf::Counter::ComponentTicks);
                    tick.component->Update(*actor, deltaTime);
                }
            }
        }
        catch (...)
        {
            updating = false;
            FlushDestroyed();
            throw;
        }
        updating = false;
        FlushDestroyed();
    }
};
} // namespace game
