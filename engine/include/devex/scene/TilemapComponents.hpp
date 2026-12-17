#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/AssetId.hpp>
#include <devex/asset/TilesetData.hpp>
#include <devex/math/Math.hpp>
#include <devex/reflection/Reflection.hpp>
#include <devex/scene/SpriteComponents.hpp>

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace devex::scene {

// A cell holds a tile of the tileset in its 14 lowest bits, 0 for none, and turns it by three more: the tile is first swapped across
// its diagonal, its right becoming its top, then mirrored across, then up and down.
inline constexpr std::uint32_t tileIdMask = 0x3FFF;
inline constexpr std::uint32_t tileFlipX = 0x4000;
inline constexpr std::uint32_t tileFlipY = 0x8000;
inline constexpr std::uint32_t tileTransposed = 0x10000;
inline constexpr std::uint32_t tileTurnMask = tileFlipX | tileFlipY | tileTransposed;

[[nodiscard]] constexpr std::uint32_t tileIdOf(std::uint32_t cell) noexcept
{
    return cell & tileIdMask;
}

// The cell as it is seen once turned by quarters, counterclockwise, or mirrored across its middle.
[[nodiscard]] DEVEX_API std::uint32_t turnedTile(std::uint32_t cell, std::int32_t quarters) noexcept;
[[nodiscard]] DEVEX_API std::uint32_t mirroredTile(std::uint32_t cell, bool acrossX, bool acrossY) noexcept;
// Where a point of the tile goes in the cell, both around their middle.
[[nodiscard]] DEVEX_API math::Vec2 turnedPoint(std::uint32_t cell, math::Vec2 point) noexcept;

// A grid of tiles in the XY plane of its entity, painted from a tileset, which gives its cells their shape: square cell (x, y)
// covers [x, x + 1) by [y, y + 1) cells from the origin, y up. Tilemaps draw among the sprites and the blended surfaces, by sorting
// layer, order, then distance. The layers of a map are tilemaps side by side.
struct DEVEX_API Tilemap
{
    asset::AssetId tileset;
    // The size of a cell, in meters: of the box around it when it is not a square.
    math::Vec2 cellSize{1.0f};
    // Multiplies every tile.
    math::Vec4 color{1.0f};
    std::string sortingLayer = "Default";
    std::int32_t order = 0;
    // Under a YSort, each row of tiles stands on its own among what is around, at its bottom edge plus this many meters:
    // the hero goes behind a wall, then in front of it. Otherwise the whole map stands at the Y of its entity.
    bool ySort = false;
    float ySortOrigin = 0.0f;
    SpriteBlend blend = SpriteBlend::Alpha;
    // Lit as matte surfaces by the sun, the sky and the lights; otherwise shows its colors as they
    // are.
    bool lit = false;
    // Out of reach of the 2D lights and of the CanvasModulate.
    bool unshaded = false;
    // The 2D lights whose item mask shares a bit with it shine on it.
    std::uint32_t lightMask = 1;
    // The tiles that occlude, as their tileset says, hide the 2D lights whose shadow mask shares a
    // bit with it.
    std::uint32_t occluderMask = 1;
    // A material whose canvas_item shader draws the tiles; none draws them as they are.
    asset::AssetId material;
    // The painted cells, 16 by 16 per block, as the scene saves them: "x,y:" the block, then its
    // cells in base64, two bytes each, row by row from the bottom; "x,y,32:" when some are turned by a
    // quarter, then four bytes each. TileGrid reads and writes them.
    std::vector<std::string> blocks;
    // The values its tiles give the instance uniforms of the shader of its material, by name; the
    // others keep their defaults. Edited under Instance Shader Parameters, or by setInstanceShaderParameter.
    std::vector<std::string> instanceShaderParameters;
    std::vector<math::Vec4> instanceShaderValues;
};
DEVEX_DECLARE_ENGINE_REFLECTION(Tilemap);

struct DEVEX_API TileCell
{
    math::IVec2 cell{0};
    std::uint32_t value = 0;

    bool operator==(const TileCell&) const = default;
};

// The cells of a tilemap decoded, to read and change many of them: read from a Tilemap, changed,
// then written back.
class DEVEX_API TileGrid
{
public:
    static constexpr std::int32_t blockSize = 16;

    TileGrid() = default;
    // Blocks that cannot be read are left out and counted.
    [[nodiscard]] static TileGrid read(const Tilemap& tilemap);

    [[nodiscard]] std::uint32_t at(math::IVec2 cell) const noexcept;
    // 0 empties the cell.
    void set(math::IVec2 cell, std::uint32_t value);
    void clear() noexcept;

    // Every painted cell, block by block.
    [[nodiscard]] std::vector<TileCell> cells() const;
    [[nodiscard]] std::size_t count() const noexcept;
    // The smallest rectangle of cells holding every painted one, both corners inside; nothing
    // when the grid is empty.
    [[nodiscard]] std::optional<std::pair<math::IVec2, math::IVec2>> bounds() const;
    [[nodiscard]] std::size_t skippedBlocks() const noexcept;

    // Replaces the blocks of the tilemap, in order of their rows then columns; empty blocks are
    // left out.
    void write(Tilemap& tilemap) const;

    bool operator==(const TileGrid& other) const noexcept
    {
        return m_blocks == other.m_blocks;
    }

private:
    using Block = std::array<std::uint32_t, static_cast<std::size_t>(blockSize * blockSize)>;
    // By row of blocks, then column, as they are written.
    std::map<std::pair<std::int32_t, std::int32_t>, Block> m_blocks;
    std::size_t m_skippedBlocks = 0;
};

// The painted cells of one of the blocks of Tilemap::blocks; none for a text that is not one.
[[nodiscard]] DEVEX_API std::vector<TileCell> blockCells(std::string_view block);
// Where it is, in blocks; nothing for a text that is not one.
[[nodiscard]] DEVEX_API std::optional<math::IVec2> blockPlace(std::string_view block);

// One cell, without decoding the whole map.
[[nodiscard]] DEVEX_API std::uint32_t tileAt(const Tilemap& tilemap, math::IVec2 cell);
DEVEX_API void setTile(Tilemap& tilemap, math::IVec2 cell, std::uint32_t value);

// The cell under a point of the world, for a tilemap whose entity stands at `world`: the point is
// brought into the plane of the tilemap along its Z axis. `grid` is the shape of its cells, TilesetData::grid.
[[nodiscard]] DEVEX_API math::IVec2 cellAt(const Tilemap& tilemap, const math::Mat4& world, math::Vec3 point,
                                           const asset::TileGridShape& grid = {}) noexcept;
// The middle of a cell, in the world.
[[nodiscard]] DEVEX_API math::Vec3 cellCenter(const Tilemap& tilemap, const math::Mat4& world, math::IVec2 cell,
                                              const asset::TileGridShape& grid = {}) noexcept;

// Puts the cells of a stamp around a cell, in the order given; what the stamp leaves empty stays.
DEVEX_API void placeStamp(TileGrid& grid, const asset::TileGridShape& shape, const asset::TileStamp& stamp, math::IVec2 at);
DEVEX_API void placeStamp(Tilemap& tilemap, const asset::TileGridShape& shape, const asset::TileStamp& stamp, math::IVec2 at);
// The stamp turned by quarters around its cell (0, 0), counterclockwise, or mirrored, its tiles with it; only square cells turn.
[[nodiscard]] DEVEX_API asset::TileStamp turnedStamp(const asset::TileStamp& stamp, const asset::TileGridShape& shape, std::int32_t quarters);
[[nodiscard]] DEVEX_API asset::TileStamp mirroredStamp(const asset::TileStamp& stamp, const asset::TileGridShape& shape, bool acrossX,
                                                       bool acrossY);

} // namespace devex::scene
