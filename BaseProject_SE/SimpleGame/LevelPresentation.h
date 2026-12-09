#pragma once
#include "CityPresentation.h"
#include "LevelOne.h"

namespace tutorial
{
class LevelPresentation : public CityPresentation
{
    static Color NpcRegionColor(const LevelMap& map, const Person& npc)
    {
        switch (map.RegionAt(npc.home))
        {
            case 12:
                return Color(.32f, .78f, .48f);
            case 2:
                return Color(.38f, .64f, .92f);
            case 10:
                return Color(.86f, .58f, .30f);
            case 14:
                return Color(.72f, .48f, .86f);
            case 22:
                return Color(.84f, .38f, .44f);
            default:
                return Color(.32f, .78f, .48f);
        }
    }

    static constexpr int TerrainChunkSize = 8;
    static constexpr int ChunksPerRegion = LevelMap::RegionSize / TerrainChunkSize;
    static constexpr int TerrainChunkCount =
        LevelMap::RegionCount * ChunksPerRegion * ChunksPerRegion;
    static_assert(LevelMap::RegionSize % TerrainChunkSize == 0);

    struct TerrainChunk
    {
        std::array<render::Mesh, 2> surfaces;
        std::vector<std::array<int, 2>> ripples;
    };

    const LevelMap* terrainMap = nullptr;
    std::uint64_t terrainGeneration = 0;
    std::array<TerrainChunk, TerrainChunkCount> terrainChunks;

    static render::Point TerrainPoint(float x, float y)
    {
        return {(x - y) * 32, (x + y) * 16};
    }

    render::Point TerrainScreenPoint(render::Point p) const
    {
        return {transform.xx * p.x + transform.xy * p.y + transform.tx,
                transform.yx * p.x + transform.yy * p.y + transform.ty};
    }

    bool TerrainChunkVisible(int x, int y) const
    {
        float left = float(x), right = float(x + TerrainChunkSize);
        float top = float(y), bottom = float(y + TerrainChunkSize);
        auto a = TerrainScreenPoint(TerrainPoint(left, top));
        auto b = TerrainScreenPoint(TerrainPoint(right, top));
        auto c = TerrainScreenPoint(TerrainPoint(right, bottom));
        auto d = TerrainScreenPoint(TerrainPoint(left, bottom));
        return (std::max)({a.x, b.x, c.x, d.x}) >= 0 && (std::min)({a.x, b.x, c.x, d.x}) <= 1280
               && (std::max)({a.y, b.y, c.y, d.y}) >= 0 && (std::min)({a.y, b.y, c.y, d.y}) <= 800;
    }

    static TerrainChunk BuildTerrainChunk(const LevelMap& map, int originX, int originY)
    {
        perf::Scope profile(perf::Timer::BuildTerrainChunk);
        perf::Count(perf::Counter::TerrainChunksBuilt);
        perf::Count(perf::Counter::TilesConsidered, TerrainChunkSize * TerrainChunkSize);
        TerrainChunk chunk;
        auto road = std::make_shared<render::MeshDefinition>();
        auto pavement = std::make_shared<render::MeshDefinition>();
        // Match the premultiplied authored surfaces used by CityPresentation::Surface.
        const Color tint(.75f, .82f, .84f);
        for (int y = originY; y < originY + TerrainChunkSize; ++y)
        {
            for (int x = originX; x < originX + TerrainChunkSize; ++x)
            {
                bool isRoad = x % 12 < 3 || y % 12 < 3 || x % LevelMap::RegionSize < 2
                              || y % LevelMap::RegionSize < 2
                              || x % LevelMap::RegionSize >= LevelMap::RegionSize - 2
                              || y % LevelMap::RegionSize >= LevelMap::RegionSize - 2;
                auto& mesh = isRoad ? *road : *pavement;
                auto a = TerrainPoint(float(x), float(y));
                auto b = TerrainPoint(x + 1.f, float(y));
                auto c = TerrainPoint(x + 1.f, y + 1.f);
                auto d = TerrainPoint(float(x), y + 1.f);
                mesh.vertices.insert(mesh.vertices.end(),
                                     {{a.x, a.y, 0, 0, tint},
                                      {b.x, b.y, 1, 0, tint},
                                      {c.x, c.y, 1, 1, tint},
                                      {a.x, a.y, 0, 0, tint},
                                      {c.x, c.y, 1, 1, tint},
                                      {d.x, d.y, 0, 1, tint}});
                ++mesh.logicalPrimitives;
                if (x > 0 && y > 0 && x < LevelMap::Width - 1 && y < LevelMap::Height - 1
                    && map.blocked[y * LevelMap::Width + x] == 0 && (x * 31 + y * 17) % 23 == 0)
                {
                    chunk.ripples.push_back({x, y});
                }
            }
        }
        chunk.surfaces = {std::move(road), std::move(pavement)};
        return chunk;
    }

    void SafeRegionBorder(int originX, int originY)
    {
        constexpr float width = .18f;
        const Color green(.21f, .86f, .36f);
        const float left = float(originX);
        const float top = float(originY);
        const float right = left + LevelMap::RegionSize;
        const float bottom = top + LevelMap::RegionSize;
        const std::array<render::Point, 4> outer{TerrainPoint(left, top),
                                                 TerrainPoint(right, top),
                                                 TerrainPoint(right, bottom),
                                                 TerrainPoint(left, bottom)};
        const std::array<render::Point, 4> inner{TerrainPoint(left + width, top + width),
                                                 TerrainPoint(right - width, top + width),
                                                 TerrainPoint(right - width, bottom - width),
                                                 TerrainPoint(left + width, bottom - width)};
        for (size_t side = 0; side < outer.size(); ++side)
        {
            const size_t next = (side + 1) % outer.size();
            Quad({outer[side].x, outer[side].y},
                 {outer[next].x, outer[next].y},
                 {inner[next].x, inner[next].y},
                 {inner[side].x, inner[side].y},
                 green);
        }
    }

    void Terrain(const LevelOne& game, game::ActorId id, float time)
    {
        if (terrainMap != &game.map || terrainGeneration != game.map.Generation())
        {
            terrainChunks = {};
            terrainMap = &game.map;
            terrainGeneration = game.map.Generation();
        }

        BeginActor(game.scene, id, false);
        // Cached vertices use isometric coordinates with the camera offset removed.
        const auto origin = Project(0, 0);
        const auto screenOrigin = TerrainScreenPoint({origin.x, origin.y});
        transform.tx = screenOrigin.x;
        transform.ty = screenOrigin.y;
        const std::array<render::Model, 2> textures{Authored("road", 128, 128),
                                                    Authored("pavement", 128, 128)};

        std::array<const TerrainChunk*, TerrainChunkCount> visibleChunks;
        size_t visibleCount = 0;
        const int currentRegion = game.CurrentRegion();
        for (int region = 0; region < LevelMap::RegionCount; ++region)
        {
            if (!game.map.InProcessingRange(region, currentRegion))
            {
                continue;
            }
            perf::Count(perf::Counter::RegionsConsidered);
            int originX = region % LevelMap::RegionColumns * LevelMap::RegionSize;
            int originY = region / LevelMap::RegionColumns * LevelMap::RegionSize;
            const size_t previousCount = visibleCount;
            for (int row = 0; row < ChunksPerRegion; ++row)
            {
                for (int column = 0; column < ChunksPerRegion; ++column)
                {
                    int x = originX + column * TerrainChunkSize;
                    int y = originY + row * TerrainChunkSize;
                    if (!TerrainChunkVisible(x, y))
                    {
                        continue;
                    }
                    auto& chunk =
                        terrainChunks[(region * ChunksPerRegion + row) * ChunksPerRegion + column];
                    if (!chunk.surfaces[0])
                    {
                        chunk = BuildTerrainChunk(game.map, x, y);
                    }
                    visibleChunks[visibleCount++] = &chunk;
                    for (size_t surface = 0; surface < chunk.surfaces.size(); ++surface)
                    {
                        const auto& mesh = chunk.surfaces[surface];
                        if (mesh->vertices.empty())
                        {
                            continue;
                        }
                        render::DrawCommand command;
                        command.primitive = render::Primitive::Mesh;
                        command.model = textures[surface];
                        command.mesh = mesh;
                        command.premultiplied = true;
                        Push(std::move(command));
                        perf::Count(perf::Counter::TilesDrawn, mesh->logicalPrimitives);
                    }
                }
            }
            if (visibleCount == previousCount)
            {
                perf::Count(perf::Counter::RegionsCulled);
            }
            else if (game.map.Kind(region) == LevelMap::RegionKind::Safe)
            {
                SafeRegionBorder(originX, originY);
            }
        }
        {
            perf::Scope profile(perf::Timer::BuildTerrainEffects);
            constexpr float radiusX = 22, radiusY = 9;
            const float marginX =
                std::abs(transform.xx) * radiusX + std::abs(transform.xy) * radiusY;
            const float marginY =
                std::abs(transform.yx) * radiusX + std::abs(transform.yy) * radiusY;
            // Ripples lie inside their own tiles. Draw them over the opaque surfaces.
            for (size_t index = 0; index < visibleCount; ++index)
            {
                for (const auto& [x, y] : visibleChunks[index]->ripples)
                {
                    auto point = TerrainPoint(x + .5f, y + .5f);
                    auto screen = TerrainScreenPoint(point);
                    if (screen.x < -marginX || screen.x > 1280 + marginX || screen.y < -marginY
                        || screen.y > 800 + marginY)
                    {
                        continue;
                    }
                    Shape(2,
                          point.x,
                          point.y,
                          radiusX,
                          radiusY,
                          .55f,
                          .69f,
                          .71f,
                          .28f,
                          std::fmod(time + x * .3f + y * .7f, 1.f),
                          time);
                    perf::Count(perf::Counter::TerrainEffects);
                }
            }
        }
        EndActor();
    }

    struct IndexedProp
    {
        const Prop* prop = nullptr;
        std::vector<const game::Actor*> ancestors;
        std::vector<game::Transform> transforms;
        std::array<float, 3> dimensions{};
        int kind = 0;
        ScreenBounds bounds{};

        bool Changed() const
        {
            if (dimensions != std::array<float, 3>{prop->w, prop->d, prop->h} || kind != prop->kind
                || transforms.size() != ancestors.size())
            {
                return true;
            }
            for (size_t index = 0; index < ancestors.size(); ++index)
            {
                if (!(transforms[index] == ancestors[index]->localTransform))
                {
                    return true;
                }
            }
            return false;
        }

        void Capture()
        {
            dimensions = {prop->w, prop->d, prop->h};
            kind = prop->kind;
            transforms.clear();
            for (const auto* ancestor : ancestors)
            {
                transforms.push_back(ancestor->localTransform);
            }
        }
    };

    const game::SceneGraph* indexedScene = nullptr;
    std::uint64_t renderStructureRevision = 0;
    int renderRegion = -1;
    std::map<game::ActorId, IndexedProp> indexedProps;
    std::map<game::ActorId, size_t> renderRanks;
    std::vector<game::ActorId> dynamicCandidates;
    std::map<std::pair<int, int>, std::vector<game::ActorId>> screenBuckets;
    std::vector<game::ActorId> oversizedCandidates;

    static int ScreenCell(float value)
    {
        return int(std::floor(value / 256.f));
    }

    void IndexBounds(game::ActorId id, const ScreenBounds& bounds, bool insert)
    {
        perf::Count(perf::Counter::ScreenBucketUpdates);
        int x0 = ScreenCell(bounds.minX), x1 = ScreenCell(bounds.maxX);
        int y0 = ScreenCell(bounds.minY), y1 = ScreenCell(bounds.maxY);
        if ((double(x1) - x0 + 1) * (double(y1) - y0 + 1) > 4096)
        {
            if (insert)
            {
                oversizedCandidates.push_back(id);
            }
            else
            {
                oversizedCandidates.erase(
                    std::remove(oversizedCandidates.begin(), oversizedCandidates.end(), id),
                    oversizedCandidates.end());
            }
            return;
        }
        for (int y = y0; y <= y1; ++y)
        {
            for (int x = x0; x <= x1; ++x)
            {
                if (insert)
                {
                    screenBuckets[{x, y}].push_back(id);
                    continue;
                }
                auto bucket = screenBuckets.find({x, y});
                if (bucket != screenBuckets.end())
                {
                    auto& ids = bucket->second;
                    ids.erase(std::remove(ids.begin(), ids.end(), id), ids.end());
                    if (ids.empty())
                    {
                        screenBuckets.erase(bucket);
                    }
                }
            }
        }
    }

    std::vector<game::ActorId> ScreenCandidates(const LevelOne& game)
    {
        perf::Scope profile(perf::Timer::ScreenIndex);
        const bool sceneChanged = indexedScene != &game.scene;
        const int currentRegion = game.CurrentRegion();
        if (sceneChanged)
        {
            indexedProps.clear();
            screenBuckets.clear();
            oversizedCandidates.clear();
            perf::Count(perf::Counter::ScreenIndexRebuilds);
        }
        if (sceneChanged || renderStructureRevision != game.scene.StructureRevision()
            || renderRegion != currentRegion)
        {
            // Reconcile membership before reading pointers to actors or their components.
            renderRanks.clear();
            dynamicCandidates.clear();
            for (auto id : game.regionActors)
            {
                const auto* actor = game.scene.Find(id);
                if (!actor)
                {
                    continue;
                }
                renderRanks[id] = renderRanks.size();
                if (const auto* data = actor->GetComponent<ActorData<Prop>>())
                {
                    auto& entry = indexedProps[id];
                    entry.prop = &data->value;
                    entry.ancestors.clear();
                    for (auto* ancestor = actor; ancestor;
                         ancestor = game.scene.Find(ancestor->Parent()))
                    {
                        entry.ancestors.push_back(ancestor);
                    }
                }
                else
                {
                    dynamicCandidates.push_back(id);
                }
            }
            for (auto entry = indexedProps.begin(); entry != indexedProps.end();)
            {
                if (renderRanks.count(entry->first))
                {
                    ++entry;
                    continue;
                }
                if (!entry->second.transforms.empty())
                {
                    IndexBounds(entry->first, entry->second.bounds, false);
                }
                entry = indexedProps.erase(entry);
            }
            perf::Count(perf::Counter::ScreenIndexReconciles);
        }
        for (auto& [id, entry] : indexedProps)
        {
            // Public field writes remain supported without resolving unchanged world transforms.
            perf::Count(perf::Counter::ScreenStateChecks);
            if (!entry.Changed())
            {
                continue;
            }
            perf::Scope boundsProfile(perf::Timer::ScreenBoundsUpdate);
            perf::Count(perf::Counter::ScreenBoundsChecks);
            auto bounds = Bounds(*entry.ancestors.front(), game.scene.World(id));
            if (entry.transforms.empty() || !(bounds == entry.bounds))
            {
                if (!entry.transforms.empty())
                {
                    IndexBounds(id, entry.bounds, false);
                }
                IndexBounds(id, bounds, true);
                entry.bounds = bounds;
            }
            entry.Capture();
        }
        indexedScene = &game.scene;
        renderStructureRevision = game.scene.StructureRevision();
        renderRegion = currentRegion;
        auto result = dynamicCandidates;
        result.insert(result.end(), oversizedCandidates.begin(), oversizedCandidates.end());
        for (int y = ScreenCell(cy - 432); y <= ScreenCell(cy + 432); ++y)
        {
            for (int x = ScreenCell(cx - 672); x <= ScreenCell(cx + 672); ++x)
            {
                auto found = screenBuckets.find({x, y});
                if (found != screenBuckets.end())
                {
                    result.insert(result.end(), found->second.begin(), found->second.end());
                }
            }
        }
        std::sort(result.begin(),
                  result.end(),
                  [&](game::ActorId a, game::ActorId b)
                  {
                      return renderRanks.at(a) < renderRanks.at(b);
                  });
        result.erase(std::unique(result.begin(), result.end()), result.end());
        perf::Count(perf::Counter::ScreenCandidates, result.size());
        return result;
    }

    void Loot(const Drop& drop, float time)
    {
        Point p = Project(drop.position.x, drop.position.y);
        Shape(4, p.x, p.y, 24, 10, .44f, .77f, .58f, .24f, 0, time);
        p.y -= 3 + std::sin(time * 3) * 2;
        ModelSprite(Authored(drop.kind == 0 ? "crate" : "bottle"), p);
    }

    void Bar(float x, float y, float w, float ratio, Color color)
    {
        Rect(x, y, w, 7, Color(.04f, .07f, .09f, .95f));
        Rect(x, y, w * (std::max)(0.f, (std::min)(1.f, ratio)), 7, color);
    }

    void Interface(const LevelOne& game)
    {
        perf::Scope uiProfile(perf::Timer::BuildUI);
        pass = render::Pass::UI;
        Rect(20, 18, 495, 196, Color(.02f, .045f, .06f, .94f));
        Text(36,
             48,
             L"오픈월드 / " + game.map.RegionName(game.map.RegionAt(game.player)),
             Color(.90f, .79f, .58f),
             true);
        Text(36,
             78,
             L"캐릭터 레벨 " + std::to_wstring(game.characterLevel) + L"    체력 "
                 + std::to_wstring(game.health) + L" / " + std::to_wstring(game.MaxHealth()));
        Bar(38, 88, 452, float(game.health) / game.MaxHealth(), Color(.68f, .29f, .30f));
        Text(36,
             122,
             L"경험치 " + std::to_wstring(game.experience) + L" / "
                 + std::to_wstring(game.NextExperience()) + L"    미배분 포인트 "
                 + std::to_wstring(game.unspentPoints));
        Bar(38, 134, 452, float(game.experience) / game.NextExperience(), Color(.37f, .65f, .69f));
        Text(36, 170, L"F / 스페이스 공격  ·  E 줍기  ·  Q 응급약  ·  C 능력치");
        Rect(36, 179, 24, 22, Color(.12f, .26f, .34f));
        Text(43, 196, L"G", Color(.83f, .94f, 1.f));
        std::wstring skillHint = L"원형 공격";
        if (game.characterLevel < LevelOne::CircularAttackUnlockLevel)
        {
            skillHint += L" · Lv.2 해금";
        }
        else if (game.circularAttackCooldown > 0)
        {
            skillHint += L" · 재사용 "
                         + std::to_wstring(int(std::ceil(game.circularAttackCooldown))) + L"초";
        }
        Text(68, 196, skillHint, Color(.64f, .87f, .99f));

        Rect(755, 18, 505, 117, Color(.02f, .045f, .06f, .94f));
        Text(773,
             48,
             game.completed ? L"목표 달성 · 자유 사냥 가능"
                            : L"목표: 캐릭터 레벨 3 + 성장 포인트 4점 배분",
             Color(.83f, .78f, .54f));
        Text(773,
             78,
             L"처치 " + std::to_wstring(game.kills) + L"    아이템 획득 "
                 + std::to_wstring(game.itemsCollected) + L"    배분 "
                 + std::to_wstring(game.pointsSpent) + L" / 4");
        Text(773, 111, L"F1 튜토리얼  ·  F2 레벨 1  ·  Esc 메뉴");

        Rect(1012, 147, 248, 207, Color(.02f, .045f, .06f, .94f));
        Text(1023, 169, L"5×5 구역 지도");
        // Match the world projection: X goes down-right, Y goes down-left.
        const float halfWidth = 23.f;
        const float halfHeight = 14.f;
        for (int region = 0; region < LevelMap::RegionCount; ++region)
        {
            int column = region % LevelMap::RegionColumns;
            int row = region / LevelMap::RegionColumns;
            float x = 1136.f + (column - row) * halfWidth;
            float y = 202.f + (column + row) * halfHeight;
            Point top{x, y - halfHeight + 1};
            Point right{x + halfWidth - 1, y};
            Point bottom{x, y + halfHeight - 1};
            Point left{x - halfWidth + 1, y};
            auto kind = game.map.Kind(region);
            Color color = kind == LevelMap::RegionKind::Safe   ? Color(.25f, .55f, .43f)
                          : kind == LevelMap::RegionKind::Boss ? Color(.65f, .25f, .29f)
                                                               : Color(.32f, .38f, .43f);
            Quad(top, right, bottom, left, color);
            Text(x - 14,
                 y + 5,
                 kind == LevelMap::RegionKind::Safe   ? L"안전"
                 : kind == LevelMap::RegionKind::Boss ? L"보스"
                                                      : L"사냥");
            if (region == game.map.RegionAt(game.player))
            {
                Color highlight(1.f, .85f, .35f);
                Line(top, right, highlight, 2);
                Line(right, bottom, highlight, 2);
                Line(bottom, left, highlight, 2);
                Line(left, top, highlight, 2);
            }
        }
        Text(1023, 343, L"노랑: 현재 구역");

        Point target = game.Target();
        if (game.Distance(target) > 2 && !game.journal && !game.outcome
            && game.scene.IsVisible(game.markerId)
            && game.scene.Find(game.markerId)->GetComponent<WorldVisual>()->enabled)
        {
            auto marker = game.scene.World(game.markerId).position;
            Point p = Project(marker.x, marker.y, marker.z + 85);
            p.x = (std::max)(35.f, (std::min)(1245.f, float(p.x)));
            p.y = (std::max)(215.f, (std::min)(640.f, float(p.y)));
            Quad({p.x, p.y - 6},
                 {p.x + 5, p.y},
                 {p.x, p.y + 6},
                 {p.x - 5, p.y},
                 Color(.85f, .39f, .33f));
        }
        std::unique_ptr<CollisionWorld::Scope> pickupCollision;
        for (const auto& drop : game.drops)
        {
            if (game.Distance(drop.position) >= 1.6f)
            {
                continue;
            }
            if (!pickupCollision)
            {
                pickupCollision = std::make_unique<CollisionWorld::Scope>(game.collisions);
            }
            if (game.map.ClearLine(game.player, drop.position))
            {
                Text(505, 633, L"[E] 아이템 획득", Color(.73f, .91f, .72f), true);
                break;
            }
        }
        if (game.notificationTime > 0)
        {
            Rect(100, 684, 1080, 50, Color(.02f, .04f, .06f, .92f));
            Text(119, 717, game.notification, Color(.90f, .84f, .66f), false, 1040);
        }
        Rect(0, 757, 1280, 43, Color(.02f, .04f, .06f, .94f));
        Text(24,
             786,
             L"WASD 이동·공격 방향   |   C / I 가방·능력치   |   사냥 대상: 폭주체 · 시민 공격 "
             L"불가");

        if (game.journal)
        {
            Rect(245, 195, 790, 451, Color(.015f, .035f, .055f, .98f));
            Text(269, 235, L"능력치 / 가방", Color(.89f, .80f, .59f), true);
            Text(269,
                 275,
                 L"공격력 " + std::to_wstring(game.AttackPower()) + L"    최대 체력 "
                     + std::to_wstring(game.MaxHealth()) + L"    방어력 "
                     + std::to_wstring(game.Defense()));
            Text(269, 312, L"남은 포인트 " + std::to_wstring(game.unspentPoints));
            Text(269, 350, L"[1] 힘 +1       공격력 +3");
            Text(269, 388, L"[2] 체력 +1     최대·현재 체력 +15");
            Text(269, 426, L"[3] 방어 +1     받는 피해 -1 (최소 피해 1)");
            Text(269,
                 474,
                 L"가방: 회수 부품 " + std::to_wstring(game.salvage) + L"개    응급약 "
                     + std::to_wstring(game.potions) + L"개");
            Text(269,
                 512,
                 L"누적 경험치 " + std::to_wstring(game.totalExperience)
                     + L"    레벨 상승마다 포인트 2 지급");
            Text(269, 556, L"레벨 상승: 최대 체력 +12 / 공격력 +2 / 체력 회복");
            Text(269, 604, L"[C / I / J] 닫기 · 창을 연 동안 전투가 일시정지됩니다.");
        }
        if (game.outcome)
        {
            Rect(0, 0, 1280, 800, Color(.03f, .02f, .035f, .88f));
            Text(385, 335, L"전투 불능", Color(.90f, .61f, .51f), true);
            Text(385, 385, L"[R] 새 맵에서 다시 시작 (이번 성장 초기화)");
            Text(385, 425, L"[Esc] 메뉴");
        }
        if (game.paused)
        {
            Rect(0, 0, 1280, 800, Color(.015f, .03f, .05f, .93f));
            Text(380, 326, L"일시정지 / 레벨 1", Color(.89f, .80f, .60f), true);
            Text(380, 370, L"[Esc] 계속   [Q] 종료   [F1] 튜토리얼");
            Text(380, 410, L"[N] 새 맵·새 성장으로 다시 시작");
        }
    }

public:
    std::vector<render::Model> Prepare(const LevelOne& game)
    {
        BeginFrame(0, Color(), true);
        // Describe warmup resources without uploading or drawing. The backend resolves disk caches.
        for (const auto& prop : game.props)
        {
            Object(prop, game);
        }
        for (int kind = 0; kind < 2; ++kind)
        {
            for (int frame = 0; frame < 8; ++frame)
            {
                Animal animal{{0, 0}, {0, 0}, kind, (frame + .1f) * 6.2831853f / 8};
                animal.moving = true;
                DrawAnimal(animal);
            }
        }
        Loot({{0, 0}, 0}, 0);
        Loot({{0, 0}, 1}, 0);
        frame.Clear();
        return Models();
    }

    const render::RenderFrame& Build(const LevelOne& game, bool postEnabled = true)
    {
        perf::Scope buildProfile(perf::Timer::FrameBuild);
        float time = game.worldTime;
        BeginFrame(time, Color(.02f, .035f, .05f, 1), postEnabled);
        cx = (game.player.x - game.player.y) * 32;
        cy = (game.player.x + game.player.y) * 16 - 70;
        Rect(0, 0, 1280, 800, Color(.05f, .08f, .11f));
        const auto candidates = ScreenCandidates(game);
        const auto actors = VisibleActors(
            game,
            &candidates,
            [this](const game::Actor& actor, const game::WorldTransform& world)
            {
                auto entry = indexedProps.find(actor.Id());
                return entry == indexedProps.end() ? Bounds(actor, world) : entry->second.bounds;
            });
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
                if (actor.GetComponent<WorldVisual>()->role != WorldRole::Terrain)
                {
                    continue;
                }
                Terrain(game, id, time);
            }
        }
        {
            perf::Scope passBuildProfile(perf::Timer::BuildShadows);
            pass = render::Pass::Shadows;
            if (game.circularAttackVisual > 0)
            {
                const Point origin =
                    Project(game.circularAttackOrigin.x, game.circularAttackOrigin.y);
                // Ring mode centers the outline at 0.56 of the quad radii for phase 0.5.
                const float radius = LevelOne::CircularAttackRadius * std::sqrt(2.f) / .56f;
                Shape(2,
                      origin.x,
                      origin.y,
                      32 * radius,
                      16 * radius,
                      .36f,
                      .78f,
                      1.f,
                      game.circularAttackVisual / LevelOne::CircularAttackVisualDuration,
                      .5f,
                      time);
            }
            for (auto id : actors)
            {
                const auto& actor = *game.scene.Find(id);
                if (!actor.GetComponent<WorldVisual>())
                {
                    continue;
                }
                const auto role = actor.GetComponent<WorldVisual>()->role;
                BeginActor(game.scene, id, true, false, true);
                if (const auto* data = actor.GetComponent<ActorData<Prop>>())
                {
                    const auto& prop = data->value;
                    CastShadow(prop);
                    if (prop.kind == 2)
                    {
                        Point p = Project(prop.x, prop.y);
                        Shape(4, p.x, p.y, 105, 49, .91f, .73f, .42f, .24f, 0, time);
                    }
                }
                else if (const auto* data = actor.GetComponent<ActorData<Enemy>>())
                {
                    const auto& enemy = data->value;
                    if (enemy.health > 0)
                    {
                        Point p = Project(enemy.position.x, enemy.position.y);
                        SimpleShadow(p, 10, 4, .30f);
                        if (enemy.windup > 0)
                        {
                            Shape(2,
                                  p.x,
                                  p.y,
                                  48,
                                  24,
                                  .99f,
                                  .23f,
                                  .12f,
                                  .95f,
                                  1 - enemy.windup / .55f,
                                  time);
                        }
                    }
                }
                else if (role == WorldRole::Player)
                {
                    Point foot = Project(game.player.x, game.player.y);
                    SimpleShadow(foot, 11, 4.5f, .35f);
                }
                else if (const auto* data = actor.GetComponent<ActorData<Person>>())
                {
                    SimpleShadow(Project(data->value.x, data->value.y), 10, 4, .30f);
                }
                else if (const auto* data = actor.GetComponent<ActorData<Animal>>())
                {
                    SimpleShadow(Project(data->value.position.x, data->value.position.y),
                                 data->value.kind == 0 ? 5.f : 9.f,
                                 3,
                                 .25f);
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
                const auto role = actor.GetComponent<WorldVisual>()->role;
                BeginActor(game.scene, id, role != WorldRole::Rain);
                if (const auto* data = actor.GetComponent<ActorData<Enemy>>())
                {
                    const auto& e = data->value;
                    if (e.health > 0)
                    {
                        spriteFlash = e.flash / .2f;
                        Human(e.position.x,
                              e.position.y,
                              1,
                              e.direction,
                              e.moving ? e.animation : 0,
                              true,
                              e.windup > 0 ? .5f * (1 - e.windup / .55f) : -1.f);
                        spriteFlash = 0;
                        Point p = Project(e.position.x, e.position.y, 73);
                        Text(p.x - 15,
                             p.y - 22,
                             L"Lv." + std::to_wstring(e.level),
                             Color(.95f, .86f, .73f));
                        if (e.boss)
                        {
                            Text(p.x - 28, p.y - 44, L"폭주체 우두머리", Color(.95f, .55f, .42f));
                        }
                        Bar(p.x - 18,
                            p.y,
                            36,
                            float(e.health) / e.maxHealth,
                            Color(.75f, .31f, .25f));
                    }
                }
                else if (role == WorldRole::Player)
                {
                    spriteFlash = game.hurtFlash / .25f;
                    Human(game.player.x,
                          game.player.y,
                          4,
                          game.facing,
                          game.moving ? game.walkCycle : 0,
                          false,
                          game.attackVisual > 0 ? 1 - game.attackVisual / .22f : -1.f);
                    spriteFlash = 0;
                }
                else if (const auto* data = actor.GetComponent<ActorData<Drop>>())
                {
                    Loot(data->value, time);
                }
                else if (role == WorldRole::Attack && game.attackVisual > 0)
                {
                    auto p = game.scene.World(id).position;
                    Point foot = Project(p.x, p.y);
                    Shape(3,
                          foot.x,
                          foot.y - 12,
                          80,
                          40,
                          .76f,
                          .91f,
                          1.f,
                          .9f,
                          1 - game.attackVisual / .22f,
                          time,
                          std::atan2(game.aim.x + game.aim.y, game.aim.x - game.aim.y));
                }
                else if (role == WorldRole::LevelUp && game.levelFlash > 0)
                {
                    auto p = game.scene.World(id).position;
                    Point foot = Project(p.x, p.y);
                    Shape(2,
                          foot.x,
                          foot.y,
                          95,
                          47,
                          .91f,
                          .83f,
                          .37f,
                          .85f,
                          1 - game.levelFlash,
                          time);
                }
                else if (role == WorldRole::Rain)
                {
                    Rain(time);
                }
                EndActor();
                if (role == WorldRole::Prop || role == WorldRole::Animal
                    || role == WorldRole::Person)
                {
                    const auto* person = actor.GetComponent<ActorData<Person>>();
                    DrawCommonActor(game,
                                    actor,
                                    person ? NpcRegionColor(game.map, person->value)
                                           : Color(1, 1, 1, 0));
                }
            }
        }
        BeginOverlay();
        {
            perf::Scope passBuildProfile(perf::Timer::BuildText);
            pass = render::Pass::FloatingText;
            for (auto id : actors)
            {
                const auto& actor = *game.scene.Find(id);
                if (!actor.GetComponent<WorldVisual>())
                {
                    continue;
                }
                if (const auto* person = actor.GetComponent<ActorData<Person>>())
                {
                    BeginActor(game.scene, id);
                    const auto& npc = person->value;
                    Point p = Project(npc.x, npc.y, 100);
                    if (!person->value.name.empty())
                    {
                        Text(p.x - 24,
                             p.y,
                             (npc.isDoctor ? L"[의사] " : L"") + npc.name,
                             npc.isDoctor ? Color(.55f, .95f, .75f) : Color(.85f, .91f, .88f));
                    }
                    Bar(p.x - 22,
                        p.y + 16,
                        44,
                        float(npc.health) / npc.MaxHealth(),
                        NpcRegionColor(game.map, npc));
                    Text(p.x - 24,
                         p.y + 32,
                         npc.health > 0 ? std::to_wstring(npc.health) + L" / "
                                              + std::to_wstring(npc.MaxHealth())
                                        : L"전투 불능",
                         Color(.85f, .91f, .88f));
                    if (npc.treating)
                    {
                        Text(p.x - 20, p.y - 18, L"치료 중", Color(.55f, 1.f, .72f));
                    }
                    if (npc.receivingTreatment)
                    {
                        for (int i = 0; i < 3; ++i)
                        {
                            float phase = std::fmod(time * 1.2f + i / 3.f, 1.f);
                            Point effect = Project(npc.x, npc.y, 35 + phase * 60);
                            float x = effect.x + (i - 1) * 12;
                            Color green(.35f, 1.f, .60f, 1 - phase);
                            Rect(x - 5, effect.y - 1.5f, 10, 3, green);
                            Rect(x - 1.5f, effect.y - 5, 3, 10, green);
                        }
                    }
                    EndActor();
                    continue;
                }
                const auto* data = actor.GetComponent<ActorData<FloatingNumber>>();
                if (!data)
                {
                    continue;
                }
                const auto& number = data->value;
                BeginActor(game.scene, id);
                Point p =
                    Project(number.position.x, number.position.y, 80 + (1 - number.life) * 25);
                Text(p.x - 15,
                     p.y,
                     number.text,
                     number.positive ? Color(.61f, .93f, .66f) : Color(.98f, .73f, .59f));
                EndActor();
            }
        }
        Interface(game);
        return frame;
    }
};
} // namespace tutorial
