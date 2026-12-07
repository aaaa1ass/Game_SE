#include "../SimpleGame/LevelPresentation.h"
#include "../SimpleGame/OpenGLRenderer.h"
#include <cstdlib>
#include <iostream>
#include <type_traits>

#if defined(_WINDOWS_) || defined(__glew_h__)
#error Presentation and renderer public API must not import graphics/platform headers.
#endif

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

bool HasText(const render::RenderFrame& frame, const std::wstring& text)
{
    for (const auto& command : frame.overlay)
    {
        if (command.primitive == render::Primitive::Text
            && command.text.find(text) != std::wstring::npos)
        {
            return true;
        }
    }
    return false;
}

render::Model FindModel(const render::RenderFrame& frame, const std::string& key)
{
    for (const auto& command : frame.world)
    {
        if (command.model && command.model->key == key)
        {
            return command.model;
        }
    }
    return {};
}

size_t PassSize(const render::RenderFrame& frame, render::Pass pass)
{
    size_t count = 0;
    for (const auto& command : frame.world)
    {
        count += command.pass == pass;
    }
    return count;
}

std::uint64_t Metric(const std::string& record, const char* name)
{
    const std::string key = std::string("\"") + name + "\":";
    const auto start = record.find(key);
    Require(start != std::string::npos, "Screen cache metric missing");
    return std::stoull(record.substr(start + key.size()));
}

void ScreenCacheChecks()
{
    auto storage = std::make_unique<tutorial::LevelOne>();
    auto& level = *storage;
    tutorial::LevelPresentation presentation;
    level.props.clear();
    level.people.clear();
    level.animals.clear();
    level.enemies.clear();
    level.drops.clear();
    level.numbers.clear();
    level.scene.Find(level.terrainId)->visible = false;
    level.scene.Find(level.rainId)->visible = false;
    level.player = {84, 84};
    level.props = {{84, 84, 1, 1, 50, 0}, {120, 120, 1, 1, 50, 1}, {85, 84, .5f, .5f, 170, 2}};
    const auto nearId = level.props.IdAt(0);
    auto& group = level.scene.Spawn("prop group");
    level.scene.Attach(nearId, group.Id());
    level.scene.Attach(level.props.IdAt(1), group.Id());
    level.SyncRegion();

    auto& profile = perf::Profiler::Get();
    std::string record;
    profile.Start(
        [&](const std::string& line)
        {
            record = line;
        });
    const auto check = [&](std::uint64_t bounds, std::uint64_t buckets)
    {
        profile.Summary();
        Require(Metric(record, "presentation.static_bounds_checks") == bounds,
                "Unchanged prop bounds were recalculated or a changed prop was missed");
        Require(Metric(record, "presentation.screen_bucket_updates") == buckets,
                "Screen grid did not update exactly the affected entries");
    };
    presentation.Build(level);
    check(3, 3);
    presentation.Build(level);
    check(0, 0);
    level.player.x += .1f;
    presentation.Build(level);
    check(0, 0);

    level.numbers.push_back({level.player, L"new", 1.f, false});
    level.SyncRegion();
    presentation.Build(level);
    check(0, 0);
    Require(Metric(record, "presentation.screen_index_reconciles") == 1,
            "Structure changes did not reconcile candidates");

    group.localTransform.position.x = 36;
    Require(!FindModel(presentation.Build(level), "city_resource_v1_building_0"),
            "Parent movement retained stale visible prop bounds");
    check(2, 4);
    group.localTransform.position.x = 0;
    Require(bool(FindModel(presentation.Build(level), "city_resource_v1_building_0")),
            "Parent movement did not restore visible prop");
    check(2, 4);
    auto& prop =
        level.scene.Find(nearId)->GetComponent<tutorial::ActorData<tutorial::Prop>>()->value;
    prop.w = 2;
    prop.d = 3;
    presentation.Build(level);
    check(1, 2);
    prop.h = 75;
    presentation.Build(level);
    check(1, 2);
    prop.h = 100000;
    presentation.Build(level);
    check(1, 2);
    prop.h = 75;
    presentation.Build(level);
    check(1, 2);
    group.localTransform.rotation = .2f;
    group.localTransform.scale = {1.25f, -1.5f, 2};
    presentation.Build(level);
    check(2, 4);
    group.localTransform = {};
    presentation.Build(level);
    check(2, 4);

    auto& other = level.scene.Spawn("new parent");
    other.localTransform.position.x = 36;
    level.scene.Attach(nearId, other.Id());
    level.SyncRegion();
    Require(!FindModel(presentation.Build(level), "city_resource_v1_building_0"),
            "Reparenting retained the old transform chain");
    check(1, 2);
    presentation.Build(level);
    check(0, 0);
    level.scene.Destroy(group.Id());
    level.scene.Destroy(nearId);
    level.scene.FlushDestroyed();
    level.SyncRegion();
    presentation.Build(level);
    check(0, 2);
    level.player = {3.5f, 3.5f};
    level.SyncRegion();
    presentation.Build(level);
    check(0, 1);
    level.player = {84, 84};
    level.SyncRegion();
    presentation.Build(level);
    check(1, 1);
    profile.Stop();
}

class RecipeCheck : public tutorial::CityPresentation
{
public:
    render::RenderFrame Make()
    {
        output = &frame.world;
        spriteFlash = .5f;
        transform.tx = 10;
        auto model = CachedDrawing("unit_recipe",
                                   32,
                                   32,
                                   [&]()
                                   {
                                       Rect(0, 0, 32, 32, tutorial::Color(1, 0, 0));
                                   });
        ModelSprite(model, {0, 0});
        return frame;
    }
};
} // namespace

// Standalone C++17 test source. No window, renderer instance, GL linkage or model-cache writes.
int main()
{
    static_assert(std::is_copy_constructible<render::RenderFrame>::value,
                  "Frame must own its values");
    render::RenderFrame snapshot;
    {
        tutorial::LevelOne level;
        tutorial::LevelPresentation presentation;
        level.props.clear();
        level.people.clear();
        level.animals.clear();
        level.enemies.clear();
        level.drops.clear();
        level.numbers.clear();
        level.scene.Find(level.terrainId)->visible = false;
        level.SyncRegion();
        auto actorsBefore = level.scene.Hierarchy().size();
        snapshot = presentation.Build(level);
        Require(!snapshot.world.empty() && !snapshot.overlay.empty(), "Missing frame commands");
        Require(level.scene.Hierarchy().size() == actorsBefore,
                "Presentation changed Actor ownership");
        Require(HasText(snapshot, L"체력 100 / 100"), "Initial HUD snapshot missing");
        Require(PassSize(snapshot, render::Pass::Weather) == 220, "Rain particle commands changed");
        auto model = FindModel(snapshot, "city_resource_v1_humanoid_gray_idle");
        Require(bool(model) && model->width == 768, "Human atlas descriptor missing");
        Require(!model->imagePath.empty() && model->commands.empty(),
                "Authored sprite must use external pixels instead of procedural fallback");
        for (const auto& command : model->commands)
        {
            Require(!command.model && command.primitive != render::Primitive::Text
                        && command.primitive != render::Primitive::Effect && command.flash == 0,
                    "Model recipe contains runtime dependencies");
        }
        level.health = 50;
        level.scene.Find(level.rainId)->visible = false;
        const auto& next = presentation.Build(level);
        Require(HasText(next, L"체력 50 / 100"), "HUD did not update");
        Require(HasText(snapshot, L"체력 100 / 100"), "Previous frame borrowed mutable HUD data");
        Require(FindModel(next, "city_resource_v1_humanoid_gray_idle") == model,
                "Model recipe was rebuilt every frame");
        Require(PassSize(next, render::Pass::Weather) == 0, "Hidden effect still submitted");
        Require(PassSize(snapshot, render::Pass::Weather) == 220,
                "Frame shares mutable command vector");

        level.props.push_back({120, 120, 1, 1, 50, 0});
        auto propId = level.props.IdAt(0);
        level.SyncRegion();
        Require(!FindModel(presentation.Build(level), "city_resource_v1_building_0"),
                "Offscreen prop entered render frame");
        level.scene.SetWorldPosition(propId, {84, 84, 0});
        Require(bool(FindModel(presentation.Build(level), "city_resource_v1_building_0")),
                "Moved prop was missing from screen index");
        level.scene.SetWorldPosition(propId, {120, 120, 0});
        Require(!FindModel(presentation.Build(level), "city_resource_v1_building_0"),
                "Screen index retained stale moved bounds");

        tutorial::Game city;
        const auto& cityFrame = presentation.CityPresentation::Build(city, false);
        Require(HasText(cityFrame, L"기본 렌더링"),
                "Renderer capability not reflected in presentation");
        Require(!cityFrame.world.empty(), "Tutorial path missing commands");

        level.scene.Find(level.terrainId)->visible = true;
        const auto terrainFrame = presentation.Build(level);
        const auto terrainMesh = [](const render::DrawCommand& command)
        {
            return command.pass == render::Pass::Terrain && command.mesh;
        };
        const auto ripple = [](const render::DrawCommand& command)
        {
            return command.pass == render::Pass::Terrain
                   && command.primitive == render::Primitive::Effect;
        };
        const auto mesh =
            std::find_if(terrainFrame.world.begin(), terrainFrame.world.end(), terrainMesh);
        const auto effect =
            std::find_if(terrainFrame.world.begin(), terrainFrame.world.end(), ripple);
        Require(mesh != terrainFrame.world.end() && effect != terrainFrame.world.end(),
                "Visible terrain mesh or ripple missing");
        Require(std::none_of(effect, terrainFrame.world.end(), terrainMesh),
                "Opaque terrain meshes must be drawn before ripples");

        level.worldTime += .25f;
        const auto& animated = presentation.Build(level);
        const auto reused = std::find_if(animated.world.begin(), animated.world.end(), terrainMesh);
        const auto updated = std::find_if(animated.world.begin(), animated.world.end(), ripple);
        Require(reused != animated.world.end() && reused->mesh == mesh->mesh,
                "Unchanged terrain mesh was rebuilt");
        Require(updated != animated.world.end() && updated->phase != effect->phase
                    && updated->corners[0].x == effect->corners[0].x
                    && updated->corners[0].y == effect->corners[0].y,
                "Ripple did not animate in place");

        level.people.push_back({level.player.x + 1, level.player.y, 0, L"체력 표시 검사"});
        level.people.front().health = 37;
        level.SyncRegion();
        const auto npcHealthFrame = presentation.Build(level);
        Require(HasText(npcHealthFrame, L"37 / 100"), "NPC health text missing from overlay");
        Require(level.people.front().health == 37, "NPC presentation changed gameplay health");
        level.people.front().health = 0;
        Require(HasText(presentation.Build(level), L"전투 불능"),
                "Defeated NPC status missing from overlay");
        Require(HasText(npcHealthFrame, L"37 / 100"), "NPC health frame borrowed mutable state");

        auto& medical = level.people.front();
        medical.health = 37;
        medical.isDoctor = true;
        medical.treating = true;
        medical.receivingTreatment = true;
        medical.treatmentTime = .25f;
        const auto medicalFrame = presentation.Build(level);
        Require(HasText(medicalFrame, L"[의사]") && HasText(medicalFrame, L"치료 중"),
                "Doctor treatment label missing from presentation");
        Require(bool(FindModel(medicalFrame, "city_resource_v1_humanoid_brown_bandage")),
                "Doctor did not use the authored bandaging animation");
        medical.treatmentTime = .75f;
        level.worldTime += .25f;
        const auto animatedMedicalFrame = presentation.Build(level);
        bool changedEffect = false;
        for (size_t i = 0;
             i < medicalFrame.overlay.size() && i < animatedMedicalFrame.overlay.size();
             ++i)
        {
            const auto& before = medicalFrame.overlay[i];
            const auto& after = animatedMedicalFrame.overlay[i];
            if (before.primitive == render::Primitive::Text || after.primitive != before.primitive)
            {
                continue;
            }
            changedEffect = changedEffect || before.corners[0].y != after.corners[0].y;
        }
        Require(changedEffect, "Treatment particles did not animate");
        Require(medical.health == 37, "Treatment rendering changed patient health");
        medical.isDoctor = false;
        medical.treating = false;
        Require(bool(FindModel(presentation.Build(level), "city_resource_v1_humanoid_brown_sit")),
                "Patient did not use the authored sitting animation");

        level.map.Generate(level.map.seed);
        const auto& regenerated = presentation.Build(level);
        const auto replacement =
            std::find_if(regenerated.world.begin(), regenerated.world.end(), terrainMesh);
        Require(replacement != regenerated.world.end() && replacement->mesh != mesh->mesh,
                "Map regeneration retained the old terrain mesh");
    }
    Require(HasText(snapshot, L"체력 100 / 100")
                && FindModel(snapshot, "city_resource_v1_humanoid_gray_idle"),
            "Frame did not survive game/presentation destruction");

    auto recipeFrame = RecipeCheck().Make();
    Require(recipeFrame.world.size() == 1, "Recipe leaked into world commands");
    const auto& sprite = recipeFrame.world.front();
    Require(sprite.flash == .5f && sprite.transform.tx == 10, "Recording context was not restored");
    Require(sprite.model->commands.front().flash == 0
                && sprite.model->commands.front().transform.tx == 0,
            "Model recipe inherited transient Actor state");
    ScreenCacheChecks();
    std::cout << "Presentation boundary checks passed\n";
}
