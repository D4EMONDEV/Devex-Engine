#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/AssetId.hpp>
#include <devex/math/Math.hpp>
#include <devex/reflection/Reflection.hpp>
#include <devex/scene/SpriteComponents.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Shapes drawn from points among the sprites, as Godot's Line2D and Polygon2D: ropes, rivers, roads and trails; ground,
// water and flags of any outline.
namespace devex::scene {

// How two segments of a line meet.
enum class LineJoint : std::uint8_t
{
    // Their sides go on until they cross, up to the sharp limit, beyond which the corner is cut.
    Sharp,
    // The corner is cut.
    Bevel,
    Round,
};

// How a line ends.
enum class LineCap : std::uint8_t
{
    // At its last point.
    None,
    // Half its width beyond it, square.
    Box,
    Round,
};

// How the texture of a line follows it. Its rows go across the line, its top on the left of the way the line goes.
enum class LineTexture : std::uint8_t
{
    // Repeated along it, with the shape of its image.
    Tile,
    // Once, from the first point to the last.
    Stretch,
};

// Draws a line through points of the XY plane of its entity, as wide as it says.
struct DEVEX_API Line2D
{
    std::vector<math::Vec2> points{{-1.0f, 0.0f}, {1.0f, 0.0f}};
    // The last point joins the first.
    bool closed = false;
    // In meters, times the curve along the line when there is one: from its start, 0, to its end, 1.
    float width = 0.2f;
    asset::AssetId widthCurve;
    // Multiplies the line and its texture; colors at even distances along it, when there are some, multiply it too.
    math::Vec4 color{1.0f};
    std::vector<math::Vec4> gradient;
    // Colors above 1 shine into the bloom; lit lines ignore it.
    float intensity = 1.0f;
    asset::AssetId texture;
    LineTexture textureMode = LineTexture::Tile;
    LineJoint jointMode = LineJoint::Sharp;
    LineCap beginCap = LineCap::None;
    LineCap endCap = LineCap::None;
    // How far a sharp corner may reach, in widths of the line, before it is cut.
    float sharpLimit = 2.0f;
    // How many segments draw a half circle of a round joint or cap.
    std::int32_t roundPrecision = 8;
    // Fades its edges over a pixel, for lines thicker than a few of them.
    bool antialiased = false;
    std::string sortingLayer = "Default";
    std::int32_t order = 0;
    SpriteBlend blend = SpriteBlend::Alpha;
    bool lit = false;
    bool unshaded = false;
    std::uint32_t lightMask = 1;
    // A material whose canvas_item shader draws it; UV.x goes along the line and UV.y across it.
    asset::AssetId material;
    std::vector<std::string> instanceShaderParameters;
    std::vector<math::Vec4> instanceShaderValues;
};
DEVEX_DECLARE_ENGINE_REFLECTION(Line2D);

// Fills an outline of the XY plane of its entity, hollow or not, with a colour or a texture that repeats. An outline that
// crosses itself is not drawn right.
struct DEVEX_API Polygon2D
{
    std::vector<math::Vec2> points{{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}};
    math::Vec4 color{1.0f};
    // One color for each point, when there are as many, blended across the shape.
    std::vector<math::Vec4> vertexColors;
    float intensity = 1.0f;
    asset::AssetId texture;
    // The width and the height one image of the texture covers, in meters, then where the first one starts and how it is
    // turned.
    math::Vec2 textureSize{1.0f};
    math::Vec2 textureOffset{0.0f};
    float textureRotation = 0.0f;
    // Where each point falls on the texture, from (0, 0) at its top left corner to (1, 1), in place of the three above when
    // there are as many as points.
    std::vector<math::Vec2> uvs;
    bool antialiased = false;
    std::string sortingLayer = "Default";
    std::int32_t order = 0;
    SpriteBlend blend = SpriteBlend::Alpha;
    bool lit = false;
    bool unshaded = false;
    std::uint32_t lightMask = 1;
    asset::AssetId material;
    std::vector<std::string> instanceShaderParameters;
    std::vector<math::Vec4> instanceShaderValues;

    // Its triangles, cut again when its points change: three points each. Never saved.
    std::vector<math::Vec2> cutPoints;
    std::vector<std::uint32_t> triangles;
};
DEVEX_DECLARE_ENGINE_REFLECTION(Polygon2D);

} // namespace devex::scene

template <>
struct devex::reflection::EnumNames<devex::scene::LineJoint>
{
    static constexpr std::array<std::string_view, 3> names{"sharp", "bevel", "round"};
};

template <>
struct devex::reflection::EnumNames<devex::scene::LineCap>
{
    static constexpr std::array<std::string_view, 3> names{"none", "box", "round"};
};

template <>
struct devex::reflection::EnumNames<devex::scene::LineTexture>
{
    static constexpr std::array<std::string_view, 2> names{"tile", "stretch"};
};
