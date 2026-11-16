#include "../SimpleGame/SceneGraph.h"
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
    return std::abs(a - b) < .0001f;
}

class Counter : public game::ActorComponent
{
    int& count;

public:
    explicit Counter(int& value)
        : count(value)
    {
    }

    void Update(game::Actor&, float) override
    {
        ++count;
    }
};

class DestroyBranch : public game::ActorComponent
{
    game::ActorId target;

public:
    explicit DestroyBranch(game::ActorId id)
        : target(id)
    {
    }

    void Update(game::Actor& actor, float) override
    {
        actor.Scene().Destroy(target);
        actor.Scene().FlushDestroyed();
        // This callback and its owning Actor remain alive until Update returns.
        Require(!actor.Scene().Find(target), "Destroyed actor still discoverable");
    }
};

class SpawnDuringTick : public game::ActorComponent
{
    int& count;

public:
    explicit SpawnDuringTick(int& value)
        : count(value)
    {
    }

    void Update(game::Actor& actor, float) override
    {
        actor.Scene().Spawn("Deferred tick").AddComponent<Counter>(count);
        actor.AddComponent<Counter>(count);
        enabled = false;
    }
};
} // namespace

int main()
{
    game::SceneGraph scene;
    auto& parent = scene.Spawn("District");
    auto& child = scene.Spawn("Building", parent.Id());
    parent.localTransform.position = {10, 20, 3};
    parent.localTransform.rotation = 1.57079632679f;
    parent.localTransform.scale = {2, 3, 2};
    child.localTransform.position = {1, 2, 4};
    game::Vector3 world = scene.World(child.Id()).position;
    Require(Near(world.x, 4) && Near(world.y, 22) && Near(world.z, 11),
            "Parent transform not inherited");
    Require(scene.SetWorldPosition(child.Id(), {7, 24, 7}), "World position assignment failed");
    Require(Near(child.localTransform.position.x, 2) && Near(child.localTransform.position.y, 1)
                && Near(child.localTransform.position.z, 2),
            "World position inverse is incorrect");
    Require(!scene.Attach(parent.Id(), child.Id()), "Hierarchy cycle accepted");
    Require(!scene.Attach(child.Id(), child.Id()), "Self parenting accepted");
    Require(!scene.Attach(child.Id(), 999999), "Invalid parent accepted");
    Require(scene.Attach(child.Id(), game::NoActor), "Detach failed");
    Require(Near(scene.World(child.Id()).position.x, 2), "Attach did not keep local transform");
    Require(scene.Attach(child.Id(), parent.Id()), "Reattach failed");

    // Compare nested affine composition with applying each local transform independently.
    child.localTransform.rotation = .7f;
    child.localTransform.scale = {4, 1, 1};
    game::Vector3 sample{2, 3, 1};
    auto expected =
        game::WorldTransform::FromLocal(parent.localTransform)
            .TransformPoint(
                game::WorldTransform::FromLocal(child.localTransform).TransformPoint(sample));
    auto actual = scene.World(child.Id()).TransformPoint(sample);
    Require(Near(actual.x, expected.x) && Near(actual.y, expected.y) && Near(actual.z, expected.z),
            "Nonuniform scale composition lost affine transform");
    parent.localTransform.scale.x = 0;
    Require(!scene.SetWorldPosition(child.Id(), {0, 0, 0}), "Singular inverse accepted");
    parent.localTransform.scale.x = 2;

    child.AddComponent<game::SpriteComponent>().modelKey = "building";
    int count = 0;
    child.AddComponent<Counter>(count);
    parent.active = false;
    scene.Update(.016f);
    Require(count == 0 && scene.RenderOrder().empty(), "Inactive ancestor not inherited");
    parent.active = true;
    parent.visible = false;
    scene.Update(.016f);
    Require(count == 1 && scene.RenderOrder().empty(), "Visibility incorrectly changes ticking");
    parent.visible = true;
    auto& foreground = scene.Spawn("Foreground");
    foreground.localTransform.position = {100, 100, 0};
    foreground.AddComponent<game::SpriteComponent>().modelKey = "building";
    auto order = scene.RenderOrder();
    Require(order.size() == 2 && order.front() == child.Id() && order.back() == foreground.Id(),
            "Render ordering incorrect");

    auto parentId = parent.Id();
    auto childId = child.Id();
    parent.AddComponent<DestroyBranch>(parentId);
    scene.Update(.016f);
    Require(!scene.Find(parentId) && !scene.Find(childId), "Branch destruction incomplete");
    Require(count == 1, "Destroyed child still updated");
    Require(scene.Hierarchy().size() == 1, "Destroyed IDs remain in hierarchy");

    int spawnedTicks = 0;
    scene.Spawn("Spawner").AddComponent<SpawnDuringTick>(spawnedTicks);
    scene.Update(.016f);
    Require(spawnedTicks == 0, "New actors/components ticked during the spawning update");
    scene.Update(.016f);
    Require(spawnedTicks == 2, "New actors/components did not tick next update");
    auto staleId = foreground.Id();
    scene.Clear();
    Require(scene.Hierarchy().empty() && !scene.Find(staleId), "Clear failed");
    Require(scene.Spawn("New session").Id() > staleId, "Clear reused stale actor ID");
    std::cout << "Scene graph checks passed\n";
}
