#pragma once
#include "Profiler.h"
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace game
{
using ActorId = std::uint64_t;
constexpr ActorId NoActor = 0;

struct Vector3
{
    float x = 0;
    float y = 0;
    float z = 0;
};

// Rotation is around world Z, in radians. Z remains a world-space height, not screen Y.
struct Transform
{
    Vector3 position;
    float rotation = 0;
    Vector3 scale{1, 1, 1};

    bool operator==(const Transform& other) const
    {
        return position.x == other.position.x && position.y == other.position.y
               && position.z == other.position.z && rotation == other.rotation
               && scale.x == other.scale.x && scale.y == other.scale.y && scale.z == other.scale.z;
    }
};

// An affine world transform preserves shear from rotated, non-uniformly scaled ancestors.
// Do not decompose this back into local rotation/scale during graph traversal.
struct WorldTransform
{
    float xx = 1;
    float xy = 0;
    float yx = 0;
    float yy = 1;
    float heightScale = 1;
    Vector3 position;

    static WorldTransform FromLocal(const Transform& local)
    {
        WorldTransform result;
        float cosine = std::cos(local.rotation);
        float sine = std::sin(local.rotation);
        result.xx = cosine * local.scale.x;
        result.xy = -sine * local.scale.y;
        result.yx = sine * local.scale.x;
        result.yy = cosine * local.scale.y;
        result.heightScale = local.scale.z;
        result.position = local.position;
        return result;
    }

    Vector3 TransformPoint(Vector3 point) const
    {
        return {xx * point.x + xy * point.y + position.x,
                yx * point.x + yy * point.y + position.y,
                heightScale * point.z + position.z};
    }

    bool InversePoint(Vector3 point, Vector3& result) const
    {
        float determinant = xx * yy - xy * yx;
        if (std::abs(determinant) < .000001f || std::abs(heightScale) < .000001f)
        {
            return false;
        }
        float x = point.x - position.x;
        float y = point.y - position.y;
        result = {(yy * x - xy * y) / determinant,
                  (-yx * x + xx * y) / determinant,
                  (point.z - position.z) / heightScale};
        return true;
    }

    WorldTransform Compose(const WorldTransform& child) const
    {
        WorldTransform result;
        result.xx = xx * child.xx + xy * child.yx;
        result.xy = xx * child.xy + xy * child.yy;
        result.yx = yx * child.xx + yy * child.yx;
        result.yy = yx * child.xy + yy * child.yy;
        result.heightScale = heightScale * child.heightScale;
        result.position = TransformPoint(child.position);
        return result;
    }
};

class Actor;
class SceneGraph;

class ActorComponent
{
public:
    bool enabled = true;

    virtual ~ActorComponent() = default;

    virtual bool WantsUpdate() const
    {
        return true;
    }

    virtual void Update(Actor&, float)
    {
    }
};

// Rendering owns GPU resources; an Actor holds only a shared resource key and render settings.
class SpriteComponent : public ActorComponent
{
public:
    bool WantsUpdate() const override
    {
        return false;
    }

    std::string modelKey;
    float depthOffset = 0;
    int layer = 0;
    float heightDepthScale = 1;
    int frame = 0;

    virtual float WorldDepth(const WorldTransform& world) const
    {
        return world.position.x + world.position.y + world.position.z * heightDepthScale
               + depthOffset;
    }
};

class Actor
{
    friend class SceneGraph;

    SceneGraph& scene;
    const ActorId id;
    ActorId parent = NoActor;
    std::vector<ActorId> children;
    std::vector<std::unique_ptr<ActorComponent>> components;
    bool pendingDestroy = false;
    mutable bool worldValid = false;
    mutable Transform cachedLocal;
    mutable WorldTransform cachedWorld;
    mutable ActorId cachedParent = NoActor;
    mutable std::uint64_t cachedParentRevision = 0;
    mutable std::uint64_t worldRevision = 0;

    Actor(SceneGraph& owner, ActorId actorId, std::string actorName)
        : scene(owner),
          id(actorId),
          name(std::move(actorName))
    {
    }

public:
    std::string name;
    Transform localTransform;
    bool active = true;
    bool processingEnabled = true;
    bool visible = true;

    Actor(const Actor&) = delete;
    Actor& operator=(const Actor&) = delete;

    ActorId Id() const
    {
        return id;
    }

    ActorId Parent() const
    {
        return parent;
    }

    const std::vector<ActorId>& Children() const
    {
        return children;
    }

    SceneGraph& Scene() const
    {
        return scene;
    }

    template <class T, class... Args> T& AddComponent(Args&&... args)
    {
        static_assert(std::is_base_of<ActorComponent, T>::value, "Expected ActorComponent");
        auto component = std::make_unique<T>(std::forward<Args>(args)...);
        T& result = *component;
        components.push_back(std::move(component));
        return result;
    }

    template <class T> T* GetComponent()
    {
        perf::Count(perf::Counter::ComponentLookups);
        for (const auto& component : components)
        {
            if (auto* result = dynamic_cast<T*>(component.get()))
            {
                return result;
            }
        }
        return nullptr;
    }

    template <class T> const T* GetComponent() const
    {
        perf::Count(perf::Counter::ComponentLookups);
        for (const auto& component : components)
        {
            if (auto* result = dynamic_cast<const T*>(component.get()))
            {
                return result;
            }
        }
        return nullptr;
    }
};
} // namespace game
