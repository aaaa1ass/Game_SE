#pragma once
#include "TutorialGame.h"
#include <array>
#include <chrono>
#include <queue>
#include <random>

namespace tutorial
{
class LevelMap
{
    std::uint64_t generation = 0;

public:
    enum
    {
        RegionSize = 40,
        ProcessingRadius = 1,
        RegionColumns = 5,
        RegionRows = 5,
        RegionCount = RegionColumns * RegionRows,
        Width = RegionSize * RegionColumns,
        Height = RegionSize * RegionRows,
        CellCount = Width * Height
    };

    std::array<unsigned char, CellCount> blocked{};
    std::vector<Prop> models;
    std::vector<Point> floors;
    unsigned seed = 0;
    int activeRegion = -1;
    Point entrance{83.5f, 83.5f};
    const game::SceneGraph* collisionScene = nullptr;
    const CollisionWorld* collisionCache = nullptr;
    mutable std::uint64_t cachedRevision = 0;
    mutable int cachedStart = -1;
    mutable bool cachedAvoidSafe = false;
    mutable std::array<bool, CellCount> cachedOpen{};
    mutable std::array<int, CellCount> cachedDistances{};

    enum class RegionKind
    {
        Safe,
        Hunting,
        Boss
    };

    std::uint64_t Generation() const
    {
        return generation;
    }

    int RegionAt(Point point) const
    {
        int column = (std::max)(0, (std::min)(RegionColumns - 1, int(point.x) / RegionSize));
        int row = (std::max)(0, (std::min)(RegionRows - 1, int(point.y) / RegionSize));
        return row * RegionColumns + column;
    }

    bool InProcessingRange(int region, int center) const
    {
        return region >= 0 && region < RegionCount && center >= 0 && center < RegionCount
               && std::abs(region % RegionColumns - center % RegionColumns) <= ProcessingRadius
               && std::abs(region / RegionColumns - center / RegionColumns) <= ProcessingRadius;
    }

    RegionKind Kind(int region) const
    {
        if (region == 12 || region == 2 || region == 10 || region == 14 || region == 22)
        {
            return RegionKind::Safe;
        }
        return RegionKind::Hunting;
    }

    bool Safe(Point point) const
    {
        return Kind(RegionAt(point)) == RegionKind::Safe;
    }

    bool EnemySpawnAllowed(Point point) const
    {
        constexpr float boundaryClearance = 5.f;
        for (int region = 0; region < RegionCount; ++region)
        {
            if (Kind(region) != RegionKind::Safe)
            {
                continue;
            }
            float left = float(region % RegionColumns * RegionSize);
            float top = float(region / RegionColumns * RegionSize);
            float dx = (std::max)(0.f, (std::max)(left - point.x, point.x - left - RegionSize));
            float dy = (std::max)(0.f, (std::max)(top - point.y, point.y - top - RegionSize));
            if (dx * dx + dy * dy < boundaryClearance * boundaryClearance)
            {
                return false;
            }
        }
        return true;
    }

    std::wstring RegionName(int region) const
    {
        if (Kind(region) == RegionKind::Safe)
        {
            return region == 12   ? L"중앙 안전구역"
                   : region == 2  ? L"북쪽 안전구역"
                   : region == 10 ? L"서쪽 안전구역"
                   : region == 14 ? L"동쪽 안전구역"
                                  : L"남쪽 안전구역";
        }
        if (Kind(region) == RegionKind::Boss)
        {
            return L"보스구역";
        }
        int number = 0;
        for (int index = 0; index <= region; ++index)
        {
            if (Kind(index) == RegionKind::Hunting)
            {
                ++number;
            }
        }
        return L"사냥구역 " + std::to_wstring(number);
    }

    bool RegionConnected(int originX, int originY) const
    {
        std::array<bool, RegionSize * RegionSize> visited{};
        std::queue<int> pending;
        pending.push(0);
        visited[0] = true;
        const int directions[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        while (!pending.empty())
        {
            int cell = pending.front();
            pending.pop();
            for (const auto& direction : directions)
            {
                int x = cell % RegionSize + direction[0];
                int y = cell / RegionSize + direction[1];
                if (x < 0 || y < 0 || x >= RegionSize || y >= RegionSize)
                {
                    continue;
                }
                int next = y * RegionSize + x;
                if (visited[next] || blocked[(originY + y) * Width + originX + x])
                {
                    continue;
                }
                visited[next] = true;
                pending.push(next);
            }
        }
        for (int y = 0; y < RegionSize; ++y)
        {
            for (int x = 0; x < RegionSize; ++x)
            {
                if (!blocked[(originY + y) * Width + originX + x] && !visited[y * RegionSize + x])
                {
                    return false;
                }
            }
        }
        return true;
    }

    bool Open(int x, int y) const
    {
        if (collisionScene)
        {
            return Walkable(x + .5f, y + .5f);
        }
        return x > 0 && y > 0 && x < Width - 1 && y < Height - 1 && blocked[y * Width + x] == 0;
    }

    bool Walkable(float x, float y, float radius = .22f) const
    {
        if (collisionScene)
        {
            return x - radius > 1 && y - radius > 1 && x + radius < Width - 1
                   && y + radius < Height - 1
                   && !(collisionCache ? collisionCache->Blocks(x, y, radius)
                                       : Blocks(*collisionScene, x, y, radius));
        }
        for (int cy = int(std::floor(y - radius)); cy <= int(std::floor(y + radius)); ++cy)
        {
            for (int cx = int(std::floor(x - radius)); cx <= int(std::floor(x + radius)); ++cx)
            {
                if (!Open(cx, cy))
                {
                    return false;
                }
            }
        }
        return true;
    }

    bool ClearLine(Point a, Point b, float radius = .08f) const
    {
        CollisionWorld::Scope batch(collisionCache);
        float dx = b.x - a.x;
        float dy = b.y - a.y;
        int steps = int(std::sqrt(dx * dx + dy * dy) / .12f) + 1;
        for (int i = 0; i <= steps; ++i)
        {
            perf::Count(perf::Counter::LineSamples);
            float t = float(i) / steps;
            if (!Walkable(a.x + dx * t, a.y + dy * t, radius))
            {
                return false;
            }
        }
        return true;
    }

    std::array<int, CellCount> Distances(Point start, bool avoidSafe = false) const
    {
        perf::Scope profile(perf::Timer::Navigation);
        CollisionWorld::Scope batch(collisionCache);
        auto revision = collisionCache ? collisionCache->Revision() : 0;
        int startCell = int(start.y) * Width + int(start.x);
        if (collisionCache && int(start.x) > 0 && int(start.x) < Width - 1 && int(start.y) > 0
            && int(start.y) < Height - 1 && cachedRevision == revision && cachedStart == startCell
            && cachedAvoidSafe == avoidSafe)
        {
            perf::Count(perf::Counter::NavCacheHits);
            return cachedDistances;
        }
        perf::Count(perf::Counter::NavRebuilds);
        std::array<bool, CellCount> open{};
        if (collisionCache && cachedRevision == revision)
        {
            open = cachedOpen;
        }
        else
        {
            int minX =
                activeRegion < 0
                    ? 1
                    : (std::max)(0, activeRegion % RegionColumns - ProcessingRadius) * RegionSize;
            int minY =
                activeRegion < 0
                    ? 1
                    : (std::max)(0, activeRegion / RegionColumns - ProcessingRadius) * RegionSize;
            int maxX = activeRegion < 0
                           ? Width - 1
                           : (std::min)(int(RegionColumns),
                                        activeRegion % RegionColumns + ProcessingRadius + 1)
                                 * RegionSize;
            int maxY = activeRegion < 0
                           ? Height - 1
                           : (std::min)(int(RegionRows),
                                        activeRegion / RegionColumns + ProcessingRadius + 1)
                                 * RegionSize;
            for (int row = (std::max)(1, minY); row < (std::min)(Height - 1, maxY); ++row)
            {
                for (int column = (std::max)(1, minX); column < (std::min)(Width - 1, maxX);
                     ++column)
                {
                    open[row * Width + column] = Open(column, row);
                    perf::Count(perf::Counter::NavCells);
                }
            }
        }
        auto navigable = [&](int column, int row)
        {
            return column > 0 && row > 0 && column < Width - 1 && row < Height - 1
                   && (activeRegion < 0
                       || (std::abs(column - int(start.x)) <= 20
                           && std::abs(row - int(start.y)) <= 20))
                   && open[row * Width + column]
                   && (!avoidSafe || !Safe({column + .5f, row + .5f}));
        };
        std::array<int, CellCount> result;
        result.fill(-1);
        int x = int(start.x);
        int y = int(start.y);
        if (!navigable(x, y))
        {
            return result;
        }

        std::queue<int> pending;
        result[y * Width + x] = 0;
        pending.push(y * Width + x);
        const int offsets[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        while (!pending.empty())
        {
            int cell = pending.front();
            pending.pop();
            for (const auto& d : offsets)
            {
                int nx = cell % Width + d[0];
                int ny = cell / Width + d[1];
                if (!navigable(nx, ny))
                {
                    continue;
                }
                int next = ny * Width + nx;
                if (result[next] >= 0)
                {
                    continue;
                }
                result[next] = result[cell] + 1;
                pending.push(next);
            }
        }
        if (collisionCache)
        {
            cachedRevision = revision;
            cachedStart = startCell;
            cachedAvoidSafe = avoidSafe;
            cachedOpen = open;
            cachedDistances = result;
        }
        return result;
    }

    bool Connected() const
    {
        CollisionWorld::Scope batch(collisionCache);
        auto distances = Distances(entrance);
        for (int y = 1; y < Height - 1; ++y)
        {
            for (int x = 1; x < Width - 1; ++x)
            {
                if (Open(x, y) && distances[y * Width + x] < 0)
                {
                    return false;
                }
            }
        }
        return true;
    }

    void Generate(unsigned newSeed)
    {
        perf::Scope profile(perf::Timer::MapGeneration);
        collisionScene = nullptr;
        collisionCache = nullptr;
        cachedRevision = 0;
        cachedStart = -1;
        activeRegion = -1;
        seed = newSeed;
        blocked.fill(0);
        models.clear();
        floors.clear();
        std::mt19937 random(seed);

        // Reject the complete placement, including its visible model, if it disconnects any floor.
        // A one-cell corridor has .5 clearance at its center, exceeding the actor radius (.22).
        for (int region = 0; region < RegionCount; ++region)
        {
            int originX = region % RegionColumns * RegionSize;
            int originY = region / RegionColumns * RegionSize;
            for (int attempt = 0; attempt < 170; ++attempt)
            {
                int detail = attempt % 12;
                int kind = attempt < 65                       ? 0
                           : detail < 5                       ? 1
                           : detail < 8                       ? 2
                           : Kind(region) == RegionKind::Safe ? (detail == 8   ? 5
                                                                 : detail == 9 ? 3
                                                                               : 7)
                                                              : (detail == 8   ? 4
                                                                 : detail == 9 ? 6
                                                                               : 7);
                int w = kind == 0 ? 3 : 1;
                int d = kind == 0 ? 3 : 1;
                int localX = 2 + int(random() % (RegionSize - w - 4));
                int localY = 2 + int(random() % (RegionSize - d - 4));
                int x = originX + localX;
                int y = originY + localY;
                if ((localX < 7 && localY < 7)
                    || (Kind(region) == RegionKind::Boss && localX < 24 && localY < 24
                        && localX + w > 16 && localY + d > 16))
                {
                    continue;
                }

                bool fits = true;
                for (int yy = y - 1; yy <= y + d; ++yy)
                {
                    for (int xx = x - 1; xx <= x + w; ++xx)
                    {
                        if (xx > 0 && yy > 0 && xx < Width - 1 && yy < Height - 1
                            && blocked[yy * Width + xx])
                        {
                            fits = false;
                        }
                    }
                }
                if (!fits)
                {
                    continue;
                }

                for (int yy = y; yy < y + d; ++yy)
                {
                    for (int xx = x; xx < x + w; ++xx)
                    {
                        blocked[yy * Width + xx] = 1;
                    }
                }

                if (!RegionConnected(originX, originY))
                {
                    for (int yy = y; yy < y + d; ++yy)
                    {
                        for (int xx = x; xx < x + w; ++xx)
                        {
                            blocked[yy * Width + xx] = 0;
                        }
                    }
                    continue;
                }

                if (kind == 0)
                {
                    models.push_back({float(x), float(y), 3, 3, 110.f, 0});
                }
                else
                {
                    float height = kind == 1   ? 170.f
                                   : kind == 2 ? 160.f
                                   : kind == 3 ? 65.f
                                   : kind == 5 ? 35.f
                                   : kind == 6 ? 40.f
                                   : kind == 7 ? 38.f
                                               : 25.f;
                    models.push_back({x + .25f, y + .25f, .5f, .5f, height, kind});
                }
            }
        }

        // Halve the previous 80% building count, rounding up when it is odd.
        // Removing obstacles opens their floor cells and cannot close an existing route.
        std::vector<size_t> buildingIndices;
        for (size_t index = 0; index < models.size(); ++index)
        {
            if (models[index].kind == 0)
            {
                buildingIndices.push_back(index);
            }
        }
        std::shuffle(buildingIndices.begin(), buildingIndices.end(), random);
        size_t previousCount = (buildingIndices.size() * 4 + 2) / 5;
        size_t retainedCount = (previousCount + 1) / 2;
        std::vector<bool> removed(models.size(), false);
        for (size_t index = retainedCount; index < buildingIndices.size(); ++index)
        {
            size_t modelIndex = buildingIndices[index];
            const auto& building = models[modelIndex];
            removed[modelIndex] = true;
            for (int y = int(building.y); y < int(building.y + building.d); ++y)
            {
                for (int x = int(building.x); x < int(building.x + building.w); ++x)
                {
                    blocked[y * Width + x] = 0;
                }
            }
        }
        std::vector<Prop> retainedModels;
        retainedModels.reserve(models.size() - buildingIndices.size() + retainedCount);
        for (size_t index = 0; index < models.size(); ++index)
        {
            if (!removed[index])
            {
                retainedModels.push_back(models[index]);
            }
        }
        models.swap(retainedModels);
        perf::Count(perf::Counter::BuildingsGenerated, buildingIndices.size());
        perf::Count(perf::Counter::BuildingsRemoved, buildingIndices.size() - retainedCount);

        for (int y = 1; y < Height - 1; ++y)
        {
            for (int x = 1; x < Width - 1; ++x)
            {
                if (Open(x, y))
                {
                    floors.push_back({x + .5f, y + .5f});
                }
            }
        }
        std::shuffle(floors.begin(), floors.end(), random);
        ++generation;
    }
};
} // namespace tutorial
