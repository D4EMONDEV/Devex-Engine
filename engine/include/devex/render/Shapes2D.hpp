#pragma once

#include <devex/core/Export.hpp>

#include <devex/math/Math.hpp>
#include <devex/render/RenderWorld.hpp>

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

// The triangles of the lines and the polygons of the 2D plane, from the points they are given.
namespace devex::render {

// The edges of a RenderShapePatch, as its fadedEdges counts them.
inline constexpr std::uint8_t patchFirstEdge = 1;
inline constexpr std::uint8_t patchSecondEdge = 2;
inline constexpr std::uint8_t patchThirdEdge = 4;
inline constexpr std::uint8_t patchFourthEdge = 8;
// From the third corner to the first: the last edge of a triangle.
inline constexpr std::uint8_t patchDiagonal = 16;

// Cuts an outline into triangles, three indices of its points each, whatever way it turns and hollow or not. An outline
// that crosses itself is cut as well as it can be; one of less than three points, or flat, gives nothing.
[[nodiscard]] DEVEX_API std::vector<std::uint32_t> triangulate(std::span<const math::Vec2> outline);

enum class ShapeJoint : std::uint8_t
{
    Sharp,
    Bevel,
    Round,
};

enum class ShapeCap : std::uint8_t
{
    None,
    Box,
    Round,
};

struct DEVEX_API LineShape
{
    bool closed = false;
    float width = 1.0f;
    // Multiplies the width at a share of the line, from 0 at its start to 1 at its end; empty leaves it.
    std::function<float(float)> widthAt;
    // Colors at even distances along the line; none is white, one colors it whole.
    std::span<const math::Vec4> gradient;
    ShapeJoint joint = ShapeJoint::Sharp;
    ShapeCap beginCap = ShapeCap::None;
    ShapeCap endCap = ShapeCap::None;
    // How far a sharp corner may reach, in widths of the line.
    float sharpLimit = 2.0f;
    // Segments of a half circle.
    std::int32_t roundPrecision = 8;
    // How long one image of the texture is along the line, in meters; 0 lays it once over the whole of it. A closed line
    // holds a whole number of them, so that its ends meet.
    float tileLength = 0.0f;
    // Fades its sides and its ends.
    bool faded = false;
};

// Adds the patches of a line through the points. U goes along it, V across it, from 0 on the left of the way it goes to 1
// on its right. Corners do not cover themselves twice, which a line that lets light through would show, except where a
// turn is sharper than its segments are long. Less than two different points give nothing.
DEVEX_API void buildLine(std::span<const math::Vec2> points, const LineShape& shape, std::vector<RenderShapePatch>& patches);

} // namespace devex::render
