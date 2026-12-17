#pragma once

#include <devex/core/Export.hpp>

#include <devex/math/Math.hpp>

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

// How the cells of a tilemap are laid out: squares, diamonds seen from a corner, squares whose rows are shifted by half a cell, or
// hexagons, as the shapes of Godot's TileSet. Everything here counts in cells: the box around a cell is 1 by 1, y up, and the
// cellSize of the tilemap gives it meters.
namespace devex::asset {

// The values are stored in cooked files: never reorder them.
enum class TileShape : std::uint8_t
{
    Square = 0,
    // Diamonds, as wide and as high as the box around them.
    Isometric = 1,
    // Squares whose every other row, or column, is shifted by half a cell: bricks.
    HalfOffset = 2,
    Hexagon = 3,
};

// How isometric cells are numbered.
enum class TileLayout : std::uint8_t
{
    // A square grid turned by an eighth: x goes up to the right, y up to the left.
    Diamond = 0,
    // Rows across the screen, every other one shifted by half a cell: a map that fills a rectangle.
    Staggered = 1,
};

// Which lines of half offset squares and of hexagons are shifted.
enum class TileAxis : std::uint8_t
{
    // Every other row, to the right: hexagons stand on a point.
    Horizontal = 0,
    // Every other column, upwards: hexagons lie on a side.
    Vertical = 1,
};

[[nodiscard]] DEVEX_API std::string_view toString(TileShape shape) noexcept;
[[nodiscard]] DEVEX_API std::string_view toString(TileLayout layout) noexcept;
[[nodiscard]] DEVEX_API std::string_view toString(TileAxis axis) noexcept;
[[nodiscard]] DEVEX_API std::optional<TileShape> parseTileShape(std::string_view text) noexcept;
[[nodiscard]] DEVEX_API std::optional<TileLayout> parseTileLayout(std::string_view text) noexcept;
[[nodiscard]] DEVEX_API std::optional<TileAxis> parseTileAxis(std::string_view text) noexcept;

// The ways around a tile, counterclockwise from the right, as they are seen. Each is a side of the cell, one of its corners, or
// nothing, as its shape says.
enum class TileNeighbor : std::uint8_t
{
    Right = 0,
    TopRight = 1,
    Top = 2,
    TopLeft = 3,
    Left = 4,
    BottomLeft = 5,
    Bottom = 6,
    BottomRight = 7,
};

inline constexpr std::size_t tileNeighborCount = 8;

// The grid of a tileset.
struct DEVEX_API TileGridShape
{
    TileShape shape = TileShape::Square;
    // Of isometric cells.
    TileLayout layout = TileLayout::Diamond;
    // Of half offset squares and of hexagons.
    TileAxis axis = TileAxis::Horizontal;

    bool operator==(const TileGridShape&) const = default;

    // The middle of a cell. The box of cell (0, 0) starts at the origin, but for a diamond of the Diamond layout, whose bottom
    // corner is there.
    [[nodiscard]] math::Vec2 middleOf(math::IVec2 cell) const noexcept;
    // The cell that holds a point.
    [[nodiscard]] math::IVec2 cellAt(math::Vec2 point) const noexcept;
    // The corners of a cell around its middle, counterclockwise.
    [[nodiscard]] std::vector<math::Vec2> outline() const;

    [[nodiscard]] bool isSide(TileNeighbor neighbor) const noexcept;
    [[nodiscard]] bool isCorner(TileNeighbor neighbor) const noexcept;
    // Where a side or a corner is, from the middle of the cell: the middle of the side, or the corner.
    [[nodiscard]] math::Vec2 directionOf(TileNeighbor neighbor) const noexcept;
    // The two ends of a side, from the middle of the cell, counterclockwise.
    [[nodiscard]] std::pair<math::Vec2, math::Vec2> sideOf(TileNeighbor neighbor) const;
    // The cell across a side or a corner; nothing where the shape has neither.
    [[nodiscard]] std::optional<math::IVec2> neighborOf(math::IVec2 cell, TileNeighbor neighbor) const noexcept;

    // Where a cell goes when what it belongs to moves from the cell (0, 0) to `to`, keeping its place in the drawing: shifted rows
    // and columns make some steps one cell longer.
    [[nodiscard]] math::IVec2 moved(math::IVec2 cell, math::IVec2 to) const noexcept;
    // The other way: the cell that `moved` takes to `cell`.
    [[nodiscard]] math::IVec2 relativeTo(math::IVec2 cell, math::IVec2 from) const noexcept;

    // Cells of half offset squares and of hexagons touch six others, and only their sides can be matched.
    [[nodiscard]] bool hasSixSides() const noexcept
    {
        return shape == TileShape::HalfOffset || shape == TileShape::Hexagon;
    }
};

} // namespace devex::asset
