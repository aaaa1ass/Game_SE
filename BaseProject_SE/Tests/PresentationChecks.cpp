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
    std::cout << "Presentation boundary checks passed\n";
}
