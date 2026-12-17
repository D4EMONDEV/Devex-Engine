#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/TilesetData.hpp>
#include <devex/math/Math.hpp>
#include <devex/scene/TilemapComponents.hpp>

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

// What the tools of the Tiles panel do to the cells, apart from the mouse and the view: the cells of a line, of a rectangle or of a
// region, and a brush of one tile or of many laid on them.
namespace devex::tools::detail {

// The cells from one to the other, both included, without gaps.
[[nodiscard]] DEVEX_API std::vector<math::IVec2> cellsBetween(const asset::TileGridShape& shape, math::IVec2 from, math::IVec2 to);
// The same through the sides of the cells only, so that a path of terrain never touches by a corner.
[[nodiscard]] DEVEX_API std::vector<math::IVec2> stepsBetween(const asset::TileGridShape& shape, math::IVec2 from, math::IVec2 to);
// Those of the rectangle between two cells, row by row from the bottom.
[[nodiscard]] DEVEX_API std::vector<math::IVec2> cellsWithin(math::IVec2 from, math::IVec2 to);

// The cells like `start` that touch it through their sides, at most `maxFilledCells`. Empty cells are taken within the rectangle of
// the painted ones only, which bounds the fill.
inline constexpr std::size_t maxFilledCells = 65536;
[[nodiscard]] DEVEX_API std::vector<math::IVec2> regionOf(const scene::TileGrid& grid, const asset::TileGridShape& shape, math::IVec2 start,
                                                          const std::function<bool(std::uint32_t cell)>& same);

// A brush: the cells of a stamp, repeated side by side over what is painted.
struct DEVEX_API TileBrush
{
    asset::TileGridShape shape;
    const asset::TileStamp* stamp = nullptr;
    // A cell the repetition goes through: the one a stroke starts at.
    math::IVec2 anchor{0};
    // Each cell takes one of the tiles of the brush by chance, as often as their probability says, the same way for the same seed.
    bool scatter = false;
    std::uint32_t seed = 0;
    const asset::TilesetData* tileset = nullptr;

    // The box of the cells of the stamp: its lowest one and how many there are across and up.
    [[nodiscard]] std::pair<math::IVec2, math::IVec2> box() const noexcept;
    // What the brush has at a cell; 0 where the stamp is empty.
    [[nodiscard]] std::uint32_t at(math::IVec2 cell) const;
    // The cells of the repetition of the stamp that covers a cell: those a stroke paints as it goes over it.
    [[nodiscard]] std::vector<math::IVec2> around(math::IVec2 cell) const;
    // Lays the brush on cells; where the stamp is empty, they stay.
    void paint(scene::TileGrid& grid, std::span<const math::IVec2> cells) const;
};

// The painted cells among some, as a stamp around the lowest of them: what Copy takes, and what a stamp keeps.
[[nodiscard]] DEVEX_API asset::TileStamp stampOf(const scene::TileGrid& grid, const asset::TileGridShape& shape, std::span<const math::IVec2> cells);
// The stamp around the middle of its box, so that it follows the mouse by its center.
[[nodiscard]] DEVEX_API asset::TileStamp centered(const asset::TileStamp& stamp, const asset::TileGridShape& shape);

// The sides between the cells of a region and those out of it, in cells of the tilemap: its outline.
[[nodiscard]] DEVEX_API std::vector<std::pair<math::Vec2, math::Vec2>> outlineOf(const asset::TileGridShape& shape, std::span<const math::IVec2> cells);

} // namespace devex::tools::detail
