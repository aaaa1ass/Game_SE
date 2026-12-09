#pragma once
#include "TutorialGame.h"
#include "RenderFrame.h"
#include <map>
#include <functional>

namespace tutorial
{
using Color = render::Color;
using Material = render::Material;

// Game-specific presentation; no graphics API calls or GPU resources.
class CityPresentation
{
protected:
    float cx = 0, cy = 0;
    bool bakingModel = false, terrainCulling = false, postProcessingEnabled = true;
    game::WorldTransform terrainTransform;
    render::RenderFrame frame;
    std::vector<render::DrawCommand>* output = &frame.world;
    render::Affine transform;
    render::Pass pass = render::Pass::Terrain;
    float spriteFlash = 0;
    render::Model sprites;
    std::map<std::string, render::Model> modelDefinitions;

    void Push(render::DrawCommand command)
    {
        command.transform = transform;
        command.pass = pass;
        command.flash = spriteFlash;
        output->push_back(std::move(command));
        perf::Count(perf::Counter::PresentationCommands);
    }

    void BeginFrame(float time, Color clearColor, bool postEnabled)
    {
        frame.Clear();
        frame.time = time;
        frame.clearColor = clearColor;
        output = &frame.world;
        transform = {};
        spriteFlash = 0;
        pass = render::Pass::Terrain;
        postProcessingEnabled = postEnabled;
        CreateSprites();
    }

    void BeginOverlay()
    {
        output = &frame.overlay;
        transform = {};
        spriteFlash = 0;
    }

    std::vector<render::Model> Models() const
    {
        std::vector<render::Model> result;
        result.reserve(modelDefinitions.size());
        for (const auto& entry : modelDefinitions)
        {
            result.push_back(entry.second);
        }
        return result;
    }

    render::Model
    CachedDrawing(const std::string& key, int w, int h, const std::function<void()>& draw)
    {
        auto found = modelDefinitions.find(key);
        if (found != modelDefinitions.end())
        {
            return found->second;
        }
        perf::Scope profile(perf::Timer::ModelDefinition);
        auto definition = std::make_shared<render::ModelDefinition>();
        definition->key = key;
        definition->width = w;
        definition->height = h;
        auto* previousOutput = output;
        auto previousTransform = transform;
        bool previousBaking = bakingModel;
        float previousFlash = spriteFlash;
        output = &definition->commands;
        transform = {};
        bakingModel = true;
        spriteFlash = 0;
        try
        {
            draw();
        }
        catch (...)
        {
            output = previousOutput;
            transform = previousTransform;
            bakingModel = previousBaking;
            spriteFlash = previousFlash;
            throw;
        }
        output = previousOutput;
        transform = previousTransform;
        bakingModel = previousBaking;
        spriteFlash = previousFlash;
        modelDefinitions.emplace(key, definition);
        return definition;
    }

    render::Model Authored(const std::string& name, int width = 512, int height = 512)
    {
        std::string key = "city_resource_v1_" + name;
        auto found = modelDefinitions.find(key);
        if (found != modelDefinitions.end())
        {
            return found->second;
        }
        perf::Scope profile(perf::Timer::ModelDefinition);
        auto model = std::make_shared<render::ModelDefinition>();
        model->key = key;
        model->imagePath = "city_modular_v1/runtime/" + name + ".rgba";
        model->width = width;
        model->height = height;
        modelDefinitions.emplace(key, model);
        return model;
    }

    void AnimatedAsset(const std::string& name,
                       Point foot,
                       int direction,
                       int index,
                       Color clothingTint = Color(1, 1, 1, 0))
    {
        direction = (std::max)(0, (std::min)(3, direction));
        index = (std::max)(0, (std::min)(7, index));
        float u = index / 8.f, v = 1.f - direction / 4.f;
        render::DrawCommand command;
        command.model = Authored(name, 768, 512);
        command.clothingTint = clothingTint;
        command.premultiplied = true;
        command.corners = {{{foot.x - 48, foot.y - 108, u, v},
                            {foot.x + 48, foot.y - 108, u + .125f, v},
                            {foot.x + 48, foot.y + 20, u + .125f, v - .25f},
                            {foot.x - 48, foot.y + 20, u, v - .25f}}};
        Push(std::move(command));
    }

    void ModelSprite(render::Model model, Point foot, float opacity = 1, bool flip = false)
    {
        render::DrawCommand command;
        command.model = std::move(model);
        command.premultiplied = true;
        float u0 = flip ? 1.f : 0.f, u1 = flip ? 0.f : 1.f;
        Color tint(opacity, opacity, opacity, opacity);
        command.corners = {{{foot.x - 256, foot.y - 300, u0, 1, tint},
                            {foot.x + 256, foot.y - 300, u1, 1, tint},
                            {foot.x + 256, foot.y + 212, u1, 0, tint},
                            {foot.x - 256, foot.y + 212, u0, 0, tint}}};
        Push(std::move(command));
    }

    void Shape(int mode,
               float x,
               float y,
               float rx,
               float ry,
               float r,
               float g,
               float b,
               float opacity,
               float phase,
               float time,
               float angle = 0)
    {
        render::DrawCommand command;
        command.primitive = render::Primitive::Effect;
        command.corners[0] = {x, y, 0, 0, Color(r, g, b, opacity)};
        command.corners[1] = {rx, ry};
        command.effect = mode;
        command.phase = phase;
        command.time = time;
        command.angle = angle;
        Push(std::move(command));
    }

    void Quad(Point a, Point b, Point c, Point d, Color color)
    {
        render::DrawCommand command;
        command.corners = {{{a.x, a.y, 0, 0, color},
                            {b.x, b.y, 0, 0, color},
                            {c.x, c.y, 0, 0, color},
                            {d.x, d.y, 0, 0, color}}};
        Push(std::move(command));
    }

    void Rect(float x, float y, float w, float h, Color c)
    {
        Quad({x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}, c);
    }

    void Line(Point a, Point b, Color color, float thick = 1)
    {
        render::DrawCommand command;
        command.primitive = render::Primitive::Line;
        command.lineWidth = thick;
        command.corners[0] = {a.x, a.y, 0, 0, color};
        command.corners[1] = {b.x, b.y, 0, 0, color};
        Push(std::move(command));
    }

    // Filled thick segment avoids implementation-dependent GL line width limits.
    void Limb(Point a, Point b, float width, Color c)
    {
        float dx = b.x - a.x, dy = b.y - a.y, length = std::sqrt(dx * dx + dy * dy);
        if (length < .001f)
        {
            return;
        }
        float nx = -dy / length * width * .5f, ny = dx / length * width * .5f;
        Quad({a.x + nx, a.y + ny},
             {b.x + nx, b.y + ny},
             {b.x - nx, b.y - ny},
             {a.x - nx, a.y - ny},
             c);
    }

    void Oval(float x, float y, float rx, float ry, Color color)
    {
        render::DrawCommand command;
        command.primitive = render::Primitive::Oval;
        command.corners[0] = {x, y, 0, 0, color};
        command.corners[1] = {rx, ry};
        Push(std::move(command));
    }

    void Ring(float x, float y, float rx, float ry, Color color)
    {
        render::DrawCommand command;
        command.primitive = render::Primitive::Ring;
        command.corners[0] = {x, y, 0, 0, color};
        command.corners[1] = {rx, ry};
        Push(std::move(command));
    }

    void Text(float x,
              float y,
              const std::wstring& text,
              Color color = Color(.77f, .82f, .82f),
              bool large = false,
              float maxWidth = 0)
    {
        if (bakingModel)
        {
            return;
        }
        render::DrawCommand command;
        command.primitive = render::Primitive::Text;
        command.corners[0] = {x, y, 0, 0, color};
        command.text = text;
        command.largeText = large;
        command.maxTextWidth = maxWidth > 0 ? maxWidth : 1280 - x - 20;
        Push(std::move(command));
    }

    Point Project(float x, float y, float z = 0) const
    {
        return {(x - y) * 32 - cx + 640, (x + y) * 16 - cy + 400 - z};
    }

    bool Visible(float x, float y, float margin = 160) const
    {
        auto world =
            terrainCulling ? terrainTransform.TransformPoint({x, y, 0}) : game::Vector3{x, y, 0};
        Point p = Project(world.x, world.y, world.z);
        if (terrainCulling)
        {
            margin *=
                (std::max)(1.f,
                           std::abs(terrainTransform.xx) + std::abs(terrainTransform.xy)
                               + std::abs(terrainTransform.yx) + std::abs(terrainTransform.yy));
        }
        return p.x > -margin && p.x < 1280 + margin && p.y > -margin && p.y < 800 + margin;
    }

    void Ground(float x, float y, float w, float d, Color c, float z = 0)
    {
        Quad(Project(x, y, z),
             Project(x + w, y, z),
             Project(x + w, y + d, z),
             Project(x, y + d, z),
             c);
    }

    void Surface(Point a,
                 Point b,
                 Point c,
                 Point d,
                 Material material,
                 Color tint,
                 float u = 1,
                 float v = 1)
    {
        render::DrawCommand command;
        if (material == Material::Asphalt || material == Material::Pavement)
        {
            command.model = Authored(material == Material::Asphalt ? "road" : "pavement", 128, 128);
            command.premultiplied = true;
            tint = Color(.75f, .82f, .84f, tint.a);
        }
        else
        {
            command.material = material;
        }
        command.corners = {{{a.x, a.y, 0, 0, tint},
                            {b.x, b.y, u, 0, tint},
                            {c.x, c.y, u, v, tint},
                            {d.x, d.y, 0, v, tint}}};
        Push(std::move(command));
    }

    void SimpleShadow(Point p, float rx, float ry, float opacity = .25f)
    {
        perf::Count(perf::Counter::SimpleShadows);
        Oval(p.x, p.y, rx, ry, Color(.015f, .025f, .035f, opacity));
    }

    void CastShadow(const Prop& p)
    {
        if (p.kind == 0)
        {
            perf::Count(perf::Counter::SimpleShadows);
            Ground(p.x - .08f, p.y - .08f, p.w + .16f, p.d + .16f, Color(.01f, .02f, .03f, .24f));
        }
        else if (p.kind == 1)
        {
            SimpleShadow(Project(p.x, p.y), 14, 6, .25f);
        }
        // Small props and lamp posts do not need a separate shadow shape.
    }

    void CreateSprites()
    {
        if (sprites)
        {
            return;
        }
        for (const auto& style : {"gray", "brown"})
        {
            for (const auto& clip : {"idle", "walk", "attack", "sit", "bandage"})
            {
                Authored(std::string("humanoid_") + style + "_" + clip, 768, 512);
            }
        }
        for (const auto& pack : {"quadruped", "flying"})
        {
            for (const auto& clip : {"idle", "walk"})
            {
                Authored(std::string(pack) + "_base_" + clip, 768, 512);
            }
        }
        Authored("flying_base_fly", 768, 512);
        for (const auto& prop : {"building_0",
                                 "building_1",
                                 "tree",
                                 "lamp",
                                 "kiosk",
                                 "crate",
                                 "washer",
                                 "table",
                                 "bollard",
                                 "cabinet",
                                 "bottle"})
        {
            Authored(prop);
        }
        Authored("road", 128, 128);
        Authored("pavement", 128, 128);
        sprites = Authored("humanoid_gray_walk", 768, 512);
    }

    void Human(float x,
               float y,
               int kind,
               int direction,
               float phase,
               bool drawMarker = true,
               float attackPhase = -1,
               const char* careClip = nullptr,
               float careTime = 0,
               Color clothingTint = Color(1, 1, 1, 0))
    {
        Point p = Project(x, y);
        if (kind == 4 && drawMarker)
        {
            Ring(p.x, p.y, 15, 6, Color(.60f, .80f, .75f, .55f));
        }
        const char* style = clothingTint.a == 0 && (kind == 0 || kind == 2) ? "brown" : "gray";
        const char* clip = attackPhase >= 0 ? "attack" : phase != 0 ? "walk" : "idle";
        int index = attackPhase >= 0
                        ? int(attackPhase * 7)
                        : int((phase != 0 ? phase / 6.2831853f : frame.time * .5f) * 8) % 8;
        if (careClip)
        {
            clip = careClip;
            index = int(careTime * 4) % 8;
        }
        AnimatedAsset(std::string("humanoid_") + style + "_" + clip,
                      p,
                      direction,
                      index,
                      clothingTint);
    }

    void Object(const Prop& p, const Game& game)
    {
        const char* name = p.kind == 0   ? ((int(p.x) + int(p.y)) % 2 ? "building_1" : "building_0")
                           : p.kind == 1 ? "tree"
                           : p.kind == 2 ? "lamp"
                           : p.kind == 3 ? "kiosk"
                           : p.kind == 4 ? "crate"
                           : p.kind == 5 ? "table"
                           : p.kind == 6 ? "washer"
                                         : "bollard";
        float opacity = 1;
        float buildingScale = (std::min)(p.w, p.d) / 3.f;
        Point foot = p.kind == 0 ? Project(p.x + (p.w - 3 * buildingScale) * .5f,
                                           p.y + (p.d - 3 * buildingScale) * .5f)
                                 : Project(p.x, p.y);
        Point viewer = Project(game.player.x, game.player.y);
        float visibleHeight = p.kind == 0 ? 110.f * buildingScale : p.h;
        if ((p.kind == 0 || p.kind == 1) && game.player.x + game.player.y < p.x + p.y + p.w + p.d
            && std::abs(viewer.x - foot.x) < (p.kind == 0 ? (p.w + p.d) * 29 : 50)
            && viewer.y > foot.y - visibleHeight - 35 && viewer.y < foot.y + (p.w + p.d) * 16)
        {
            opacity = .32f;
        }
        // Fit the authored 3m square uniformly inside the footprint; never stretch screen Y.
        auto saved = transform;
        if (p.kind == 0)
        {
            float sx = buildingScale;
            float sy = buildingScale;
            transform.tx += saved.xx * foot.x * (1 - sx) + saved.xy * foot.y * (1 - sy);
            transform.ty += saved.yx * foot.x * (1 - sx) + saved.yy * foot.y * (1 - sy);
            transform.xx *= sx;
            transform.yx *= sx;
            transform.xy *= sy;
            transform.yy *= sy;
        }
        if (p.kind == 4)
        {
            int columns = (std::max)(1, int(p.w / .6f));
            int rows = (std::max)(1, int(p.d / .6f));
            for (int row = 0; row < rows; ++row)
            {
                for (int column = 0; column < columns; ++column)
                {
                    ModelSprite(Authored(name),
                                Project(p.x + column * .6f, p.y + row * .6f),
                                opacity);
                }
            }
        }
        else
        {
            ModelSprite(Authored(name), foot, opacity);
        }
        transform = saved;
        if (p.kind == 3)
        {
            Text(foot.x - 20, foot.y - 65, L"공중전화", Color(.66f, .85f, .79f), false, 80);
        }
    }

    void DrawAnimal(const Animal& animal)
    {
        const char* pack = animal.kind == 0 ? "flying" : "quadruped";
        const char* clip = animal.kind == 0 && animal.height > 2 ? "fly"
                           : animal.moving                       ? "walk"
                                                                 : "idle";
        int index = int((animal.moving ? animal.phase / 6.2831853f : frame.time * .5f) * 8) % 8;
        AnimatedAsset(std::string(pack) + "_base_" + clip,
                      Project(animal.position.x, animal.position.y, animal.height),
                      animal.facing > 0 ? 2 : 1,
                      index);
    }

    bool Road(int x, int y) const
    {
        return (x >= 7 && x <= 10) || (x >= 16 && x <= 19) || (y >= 16 && y <= 18)
               || (y >= 45 && y <= 47);
    }

    void Streets(const Game& game, float time)
    {
        // Tile culling below uses the Terrain Actor's world transform, not the old static map.
        int fromY = -8, toY = 82;
        for (int x = -4; x < 28; ++x)
        {
            for (int y = fromY; y < toY; ++y)
            {
                perf::Count(perf::Counter::TilesConsidered);
                if (!Visible(float(x), float(y), 80))
                {
                    continue;
                }
                perf::Count(perf::Counter::TilesDrawn);
                bool road = Road(x, y);
                float n = ((x * 17 + y * 31 + 4000) % 11) * .002f;
                Color color = road ? Color(.19f + n, .235f + n, .27f + n)
                                   : Color(.38f + n, .42f + n, .42f + n);
                Surface(Project(float(x), float(y)),
                        Project(x + 1.f, float(y)),
                        Project(x + 1.f, y + 1.f),
                        Project(float(x), y + 1.f),
                        road ? Material::Asphalt : Material::Pavement,
                        color);
                if (!road && ((x * 19 + y * 7 + 4000) % 9 == 0))
                {
                    Point a = Project(x + .2f, y + .3f), b = Project(x + .7f, y + .8f);
                    Line(a, {b.x + 4, b.y - 3}, Color(.1f, .14f, .16f, .3f));
                    Line({b.x + 4, b.y - 3}, b, Color(.1f, .14f, .16f, .3f));
                }
            }
        }
        for (int y = 0; y < 73; ++y)
        {
            if (!Visible(12.f, float(y), 500))
            {
                continue;
            }
            if ((y < 16 || y > 18) && (y < 45 || y > 47))
            {
                for (float x : {6.85f, 11.f, 15.85f, 20.f})
                {
                    Ground(x, float(y), .12f, .97f, Color(.44f, .46f, .42f));
                    Line(Project(x, float(y)), Project(x, y + .97f), Color(.075f, .1f, .12f, .6f));
                }
                if (y % 2 == 0)
                {
                    for (float x : {8.95f, 17.95f})
                    {
                        Ground(x, float(y), .055f, .75f, Color(.62f, .56f, .37f, .6f));
                    }
                }
            }
        }
        for (float y : {17.f, 46.f})
        {
            for (int i = 0; i < 7; ++i)
            {
                for (float x : {7.15f, 16.15f})
                {
                    Ground(x, y + i * .25f, 3.6f, .13f, Color(.70f, .71f, .62f, .6f));
                }
            }
        }
        // Puddles reflect the sky, while expanding rings and splashes animate the wet ground.
        for (int i = 0; i < 160; ++i)
        {
            float x = 7.2f + (i * 13 % 125) / 10.f, y = (i * 17 % 720) / 10.f;
            if (!Road(int(x), int(y)) || !Visible(x, y, 60))
            {
                continue;
            }
            Point p = Project(x, y);
            Oval(p.x, p.y, 14.f + i % 4 * 7, 4.f + i % 3, Color(.34f, .46f, .49f, .14f));
            Line({p.x - 9, p.y}, {p.x + 12, p.y - 2}, Color(.56f, .66f, .65f, .13f));
            float life = std::fmod(time * 1.1f + i * .37f, 1.f);
            Ring(p.x, p.y, 2 + life * 12, 1 + life * 4, Color(.61f, .71f, .70f, (1 - life) * .24f));
        }
        for (int i = 0; i < 80; ++i)
        {
            float x = 5.7f + (i * 11 % 145) / 10.f, y = (i * 29 % 710) / 10.f;
            if (!Visible(x, y, 30))
            {
                continue;
            }
            Point p = Project(x, y);
            float life = std::fmod(time * 1.7f + i * .19f, 1.f);
            if (life < .25f)
            {
                Line({p.x - 2, p.y},
                     {p.x - 1, p.y - 3 + life * 12},
                     Color(.71f, .78f, .76f, (.25f - life) * .8f));
            }
        }
        // Sewer grates, fallen leaves and litter break up the repeated tiles.
        for (int y = 7; y < 72; y += 9)
        {
            if (!Visible(7.f, float(y)))
            {
                continue;
            }
            Ground(7.1f, float(y), .4f, .65f, Color(.055f, .09f, .11f));
            for (int i = 0; i < 5; ++i)
            {
                Ground(7.12f, y + i * .12f, .36f, .025f, Color(.36f, .41f, .41f));
            }
        }
        for (int i = 0; i < 70; ++i)
        {
            float x = i % 2 ? 5.5f : 12.1f, y = float(i) + .3f;
            if (!Visible(x, y, 30))
            {
                continue;
            }
            Point p = Project(x, y);
            Oval(p.x, p.y, 2.7f, 1.2f, Color(.48f, .37f, .20f, .7f));
        }
    }

    // Cached models are projected 2.5D images. Apply the Actor's planar affine transform around
    // its foot; height is a separate screen offset. This does not regenerate shared model data.
    void BeginActor(const game::SceneGraph& scene,
                    game::ActorId id,
                    bool geometryAtWorld = true,
                    bool embeddedHeight = false,
                    bool grounded = false)
    {
        auto world = scene.World(id);
        Point foot = Project(world.position.x, world.position.y, grounded ? 0 : world.position.z);
        Point origin =
            geometryAtWorld
                ? Project(world.position.x, world.position.y, embeddedHeight ? world.position.z : 0)
                : Project(0, 0);
        float matrix[16] = {(world.xx - world.yx - world.xy + world.yy) * .5f,
                            (world.xx + world.yx - world.xy - world.yy) * .25f,
                            0,
                            0,
                            world.xx - world.yx + world.xy - world.yy,
                            (world.xx + world.yx + world.xy + world.yy) * .5f,
                            0,
                            0,
                            0,
                            0,
                            1,
                            0,
                            0,
                            0,
                            0,
                            1};
        float h = geometryAtWorld ? world.heightScale : 1;
        float a = matrix[0], b = matrix[4] * h, c = matrix[1], d = matrix[5] * h;
        transform = {a,
                     b,
                     c,
                     d,
                     foot.x - a * origin.x - b * origin.y,
                     foot.y - c * origin.x - d * origin.y};
    }

    void EndActor()
    {
        transform = {};
    }

    struct ScreenBounds
    {
        float minX, minY, maxX, maxY;

        bool operator==(const ScreenBounds& other) const
        {
            return minX == other.minX && minY == other.minY && maxX == other.maxX
                   && maxY == other.maxY;
        }
    };

    // Camera-independent bounds include models, labels, shadows and ground lights.
    ScreenBounds Bounds(const game::Actor& actor, const game::WorldTransform& world) const
    {
        float rx = 96, ry = 150;
        if (const auto* data = actor.GetComponent<ActorData<Prop>>())
        {
            const auto& p = data->value;
            rx = (std::max)(110.f, (p.w + p.d) * 32 + p.h * .6f + 40);
            ry = (std::max)(150.f, p.h + (p.w + p.d) * 16 + 48);
            if (p.kind == 1 || p.kind == 2)
            {
                ry = (std::max)(ry, 195.f);
            }
        }
        float a = (world.xx - world.yx - world.xy + world.yy) * .5f;
        float b = world.xx - world.yx + world.xy - world.yy;
        float c = (world.xx + world.yx - world.xy - world.yy) * .25f;
        float d = (world.xx + world.yx + world.xy + world.yy) * .5f;
        float extentX = std::abs(a) * rx + std::abs(b * world.heightScale) * ry;
        float extentY = std::abs(c) * rx + std::abs(d * world.heightScale) * ry;
        float x = (world.position.x - world.position.y) * 32;
        float groundY = (world.position.x + world.position.y) * 16;
        return {x - extentX,
                (std::min)(groundY, groundY - world.position.z) - extentY,
                x + extentX,
                (std::max)(groundY, groundY - world.position.z) + extentY};
    }

    template <class BoundsForActor>
    std::vector<game::ActorId> VisibleActors(const Game& game,
                                             const std::vector<game::ActorId>* candidates,
                                             BoundsForActor boundsForActor)
    {
        perf::Scope profile(perf::Timer::Culling);
        return game.scene.RenderOrder(
            [&](const game::Actor& actor, const game::WorldTransform& world)
            {
                perf::Count(perf::Counter::ActorsConsidered);
                const auto* visual = actor.GetComponent<WorldVisual>();
                if (!visual || visual->role == WorldRole::Terrain || visual->role == WorldRole::Rain
                    || visual->role == WorldRole::Marker)
                {
                    return true;
                }
                auto bounds = boundsForActor(actor, world);
                bool outside = bounds.maxX < cx - 672 || bounds.minX > cx + 672
                               || bounds.maxY < cy - 432 || bounds.minY > cy + 432;
                if (outside)
                {
                    perf::Count(perf::Counter::ActorsCulled);
                }
                return !outside;
            },
            candidates);
    }

    std::vector<game::ActorId> VisibleActors(const Game& game,
                                             const std::vector<game::ActorId>* candidates = nullptr)
    {
        return VisibleActors(game,
                             candidates,
                             [this](const game::Actor& actor, const game::WorldTransform& world)
                             {
                                 return Bounds(actor, world);
                             });
    }

    void DrawCommonActor(const Game& game,
                         const game::Actor& actor,
                         Color clothingTint = Color(1, 1, 1, 0))
    {
        auto role = actor.GetComponent<WorldVisual>()->role;
        BeginActor(game.scene, actor.Id(), true, role == WorldRole::Animal);
        if (const auto* data = actor.GetComponent<ActorData<Prop>>())
        {
            Object(data->value, game);
        }
        else if (const auto* data = actor.GetComponent<ActorData<Person>>())
        {
            const auto& p = data->value;
            if (!(p.kind == 1 && game.outcome == 1))
            {
                spriteFlash = p.hurtFlash / .25f;
                Human(p.x,
                      p.y,
                      p.kind,
                      p.autonomousHunt || p.isDoctor || p.receivingTreatment ? p.direction
                                                                             : int(actor.Id() % 4),
                      p.health > 0 && p.moving ? p.animation : 0,
                      true,
                      -1.f,
                      p.treating                          ? "bandage"
                      : p.receivingTreatment && !p.moving ? "sit"
                                                          : nullptr,
                      p.treating ? p.treatmentTime : game.worldTime,
                      clothingTint);
                spriteFlash = 0;
            }
        }
        else if (const auto* data = actor.GetComponent<ActorData<Animal>>())
        {
            DrawAnimal(data->value);
        }
        else if (role == WorldRole::Player)
        {
            Human(game.player.x, game.player.y, 4, game.facing, game.moving ? game.walkCycle : 0);
        }
        EndActor();
    }

    void LampPool(const Prop& p)
    {
        Point a = Project(p.x + .3f, p.y);
        for (int i = 7; i > 0; --i)
        {
            Oval(a.x, a.y, float(i * 13), float(i * 6), Color(.83f, .66f, .36f, .022f));
        }
        for (int i = 0; i < 12; ++i)
        {
            float wobble = std::sin(i * 2.f) * 5;
            Rect(a.x + 10 + wobble,
                 a.y + 12 + i * 3.f,
                 18 - i * .8f,
                 1.4f,
                 Color(.81f, .63f, .33f, .16f * (1 - i / 12.f)));
        }
    }

    void Rain(float time)
    {
        perf::Scope weatherProfile(perf::Timer::BuildWeather);
        auto previousPass = pass;
        pass = render::Pass::Weather;
        // Both streak slope and particle travel use this velocity, including parallax wrapping.
        const Point velocity{-72.f, 288.f};
        for (int i = 0; i < 220; ++i)
        {
            float speed = .75f + (i % 5) * .12f;
            float y = std::fmod(i * 137.f + time * velocity.y * speed, 880.f) - 40;
            float x = std::fmod(i * 83.f + time * velocity.x * speed + 100000.f, 1380.f) - 50;
            float exposure = .035f + (i % 3) * .008f;
            Line({x - velocity.x * exposure, y - velocity.y * exposure},
                 {x, y},
                 Color(.61f, .73f, .78f, .12f + (i % 4) * .025f));
        }
        pass = previousPass;
    }

    void Hud(const Game& game, float time)
    {
        perf::Scope uiProfile(perf::Timer::BuildUI);
        pass = render::Pass::UI;
        if (!game.outcome && game.scene.IsVisible(game.markerId)
            && game.scene.Find(game.markerId)->GetComponent<WorldVisual>()->enabled)
        {
            Point t = game.Target();
            auto marker = game.scene.World(game.markerId).position;
            Point p = Project(marker.x, marker.y, marker.z + 87);
            p.x = (std::max)(30.f, (std::min)(1250.f, float(p.x)));
            p.y = (std::max)(150.f, (std::min)(640.f, float(p.y)));
            float pulse = std::sin(time * 3) * 3;
            Quad({p.x, p.y - 6 + pulse},
                 {p.x + 5, p.y + pulse},
                 {p.x, p.y + 6 + pulse},
                 {p.x - 5, p.y + pulse},
                 Color(.91f, .73f, .41f));
            if (game.Distance(t) < 1.8f && !game.Talking() && !game.journal && !game.paused)
            {
                Text(475,
                     620,
                     game.stage == 4 ? L"[1] 처단     [2] 유예·감시 요청" : L"[E] 대화 / 조사",
                     Color(.95f, .82f, .55f),
                     true);
            }
        }
        Rect(24, 24, 460, 108, Color(.025f, .05f, .075f, .94f));
        Rect(24, 24, 3, 108, Color(.77f, .62f, .36f));
        Text(43, 55, L"빌려온 삶 / 제9구역", Color(.85f, .87f, .82f), true);
        Text(43, 84, L"23시 41분  ·  비 내리는 도시  ·  튜토리얼", Color(.56f, .68f, .70f));
        Text(43, 114, game.Objective(), Color(.90f, .76f, .51f));
        Text(970, 51, L"목표 플레이 시간: 3~5분", Color(.68f, .76f, .76f));
        Text(970,
             79,
             postProcessingEnabled ? L"후처리 적용 · 확장 도시" : L"기본 렌더링 · 확장 도시",
             Color(.49f, .62f, .65f));
        Rect(0, 759, 1280, 41, Color(.02f, .04f, .065f, .9f));
        Text(28,
             787,
             L"WASD 이동     E 대화·조사     E / 스페이스 다음 대사     J 사건 수첩     Esc "
             L"일시정지",
             Color(.70f, .78f, .79f));
        if (game.Talking())
        {
            Rect(70, 653, 1140, 99, Color(.025f, .045f, .065f, .97f));
            Rect(70, 653, 3, 99, Color(.78f, .64f, .39f));
            Text(93, 695, game.dialogue[game.page], Color(.9f, .90f, .84f), true, 1090);
            Text(93, 733, L"[E / 스페이스] 다음 대사", Color(.64f, .75f, .76f));
        }
        if (game.journal)
        {
            Rect(240, 184, 800, 400, Color(.025f, .045f, .065f, .98f));
            Text(273, 232, L"사건 수첩 / 빌려온 삶", Color(.92f, .79f, .54f), true);
            Text(273, 283, L"신고: 같은 얼굴을 가진 두 사람이 목격되었다.");
            if (game.stage >= 2)
            {
                Text(273, 327, L"증언: 한 명은 부상을 입었고, 다른 한 명은 이름에 대해 물었다.");
            }
            if (game.stage >= 3)
            {
                Text(273, 371, L"녹음: 살아남기 위해 본체를 대체해야 한다는 내용이 남아 있다.");
            }
            if (game.stage >= 4)
            {
                Text(273, 415, L"주장: 본체는 살아 있다. 이 말은 아직 별도로 확인하지 못했다.");
            }
            Text(273,
                 489,
                 L"의심은 증거가 아니다. 생존의 절박함이 피해를 지우지는 않는다.",
                 Color(.91f, .75f, .5f));
            Text(273, 552, L"[J] 수첩 닫기");
        }
        if (game.outcome)
        {
            Rect(0, 0, 1280, 800, Color(.015f, .03f, .05f, .80f));
            Text(290, 282, L"사건 종료 / 깔끔한 해답은 없다", Color(.94f, .8f, .55f), true);
            if (game.outcome == 1)
            {
                Text(290, 345, L"대체가 일어나기 전에 도플갱어를 처단했다.");
                Text(290, 385, L"본체는 여전히 찾아야 한다. 오늘 밤 이곳에서 한 생명이 끝났다.");
            }
            else
            {
                Text(290, 345, L"처단을 유예하고 감시를 요청했다.");
                Text(290, 385, L"도플갱어는 살아남았다. 본체에게 닥친 위험은 사라지지 않았다.");
            }
            Text(290, 451, L"튜토리얼 완료 · 선택은 이번 실행 동안 유지됩니다.");
            Text(290,
                 505,
                 L"[R] 다시 시작     [Esc] 일시정지 / 종료 메뉴",
                 Color(.88f, .77f, .55f));
        }
        if (game.paused)
        {
            Rect(0, 0, 1280, 800, Color(.02f, .035f, .055f, .84f));
            Text(468, 362, L"일시정지", Color(.92f, .84f, .64f), true);
            Text(468, 407, L"[Esc] 계속하기     [Q] 종료");
        }
    }

public:
    CityPresentation() = default;
    CityPresentation(const CityPresentation&) = delete;
    CityPresentation& operator=(const CityPresentation&) = delete;

    const render::RenderFrame& Build(const Game& game, bool postEnabled = true)
    {
        perf::Scope buildProfile(perf::Timer::FrameBuild);
        float time = game.worldTime;
        BeginFrame(time, Color(.022f, .035f, .05f, 1), postEnabled);
        cx = (game.player.x - game.player.y) * 32;
        cy = (game.player.x + game.player.y) * 16 - 70;
        Rect(0, 0, 1280, 800, Color(.075f, .11f, .14f));
        const auto actors = VisibleActors(game);
        {
            perf::Scope passBuildProfile(perf::Timer::BuildTerrain);
            pass = render::Pass::Terrain;
            for (auto id : actors)
            {
                const auto& actor = *game.scene.Find(id);
                if (!actor.GetComponent<WorldVisual>())
                {
                    continue;
                }
                const auto role = actor.GetComponent<WorldVisual>()->role;
                if (role == WorldRole::Terrain)
                {
                    BeginActor(game.scene, id, false);
                    terrainTransform = game.scene.World(id);
                    terrainCulling = true;
                    Streets(game, time);
                    terrainCulling = false;
                    EndActor();
                }
            }
            // Ground effects are a render pass of their owning Actor, not independent loose objects.
        }
        {
            perf::Scope passBuildProfile(perf::Timer::BuildShadows);
            pass = render::Pass::Shadows;
            for (auto id : actors)
            {
                const auto& actor = *game.scene.Find(id);
                if (!actor.GetComponent<WorldVisual>())
                {
                    continue;
                }
                BeginActor(game.scene, id, true, false, true);
                if (const auto* data = actor.GetComponent<ActorData<Prop>>())
                {
                    CastShadow(data->value);
                    if (data->value.kind == 2)
                    {
                        LampPool(data->value);
                    }
                }
                else if (const auto* data = actor.GetComponent<ActorData<Person>>())
                {
                    if (!(data->value.kind == 1 && game.outcome == 1))
                    {
                        SimpleShadow(Project(data->value.x, data->value.y), 10, 4, .35f);
                    }
                }
                else if (actor.GetComponent<WorldVisual>()->role == WorldRole::Player)
                {
                    SimpleShadow(Project(game.player.x, game.player.y), 10, 4, .38f);
                }
                else if (const auto* data = actor.GetComponent<ActorData<Animal>>())
                {
                    SimpleShadow(Project(data->value.position.x, data->value.position.y),
                                 data->value.kind ? 11.f : 6.f,
                                 3,
                                 .18f);
                }
                EndActor();
            }
        }
        {
            perf::Scope passBuildProfile(perf::Timer::BuildObjects);
            pass = render::Pass::Objects;
            for (auto id : actors)
            {
                const auto& actor = *game.scene.Find(id);
                if (!actor.GetComponent<WorldVisual>())
                {
                    continue;
                }
                auto role = actor.GetComponent<WorldVisual>()->role;
                if (role == WorldRole::Rain)
                {
                    BeginActor(game.scene, id, false);
                    Rain(time);
                    EndActor();
                }
                else
                {
                    DrawCommonActor(game, actor);
                }
            }
        }
        BeginOverlay();
        Hud(game, time);
        return frame;
    }
};
} // namespace tutorial
