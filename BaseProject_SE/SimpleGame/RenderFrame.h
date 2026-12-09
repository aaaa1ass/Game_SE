#pragma once
#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

// Graphics API independent, owned data. No Actor, game state, callback or GPU handle crosses here.
namespace render
{
struct Point
{
    float x = 0, y = 0;
};

struct Color
{
    float r, g, b, a;

    Color(float red = 1, float green = 1, float blue = 1, float alpha = 1)
        : r(red),
          g(green),
          b(blue),
          a(alpha)
    {
    }
};

struct Affine
{
    float xx = 1, xy = 0, yx = 0, yy = 1, tx = 0, ty = 0;
};

enum class Material
{
    Concrete,
    Brick,
    Asphalt,
    Pavement,
    Roof,
    Count
};

enum class Pass
{
    Terrain,
    Shadows,
    Objects,
    Weather,
    FloatingText,
    UI
};

enum class Primitive
{
    Quad,
    Line,
    Oval,
    Ring,
    Text,
    Effect,
    Mesh
};

struct Corner
{
    float x = 0, y = 0, u = 0, v = 0;
    Color color;
};

struct ModelDefinition;
using Model = std::shared_ptr<const ModelDefinition>;

struct MeshDefinition
{
    std::vector<Corner> vertices;
    std::size_t logicalPrimitives = 0;
};

using Mesh = std::shared_ptr<const MeshDefinition>;

struct DrawCommand
{
    Primitive primitive = Primitive::Quad;
    Pass pass = Pass::Objects;
    Affine transform;
    std::array<Corner, 4> corners{};
    Material material = Material::Count;
    Model model;
    Mesh mesh;
    std::wstring text;
    float lineWidth = 1;
    float maxTextWidth = 0;
    bool largeText = false;
    bool premultiplied = false;
    float flash = 0;
    Color clothingTint{1, 1, 1, 0};
    int effect = 0;
    float phase = 0, time = 0, angle = 0;
};

// Immutable once published. imagePath selects authored RGBA pixels; otherwise commands is a
// flat recipe of primitives/materials, never nested models or callbacks.
struct ModelDefinition
{
    std::string key;
    std::string imagePath;
    int width = 0, height = 0;
    std::vector<DrawCommand> commands;
};

struct RenderFrame
{
    float time = 0;
    Color clearColor{.02f, .035f, .05f, 1};
    std::vector<DrawCommand> world;
    std::vector<DrawCommand> overlay;

    void Clear()
    {
        world.clear();
        overlay.clear();
    }
};
} // namespace render
