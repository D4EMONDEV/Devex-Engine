#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/AssetId.hpp>
#include <devex/asset/TileGeometry.hpp>
#include <devex/core/Error.hpp>
#include <devex/math/Math.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Tilesets: the tiles a tilemap paints its cells with, each a sprite with what the game needs to
// know of it, and the terrains that choose them by their neighbours, as Godot's do.
namespace devex::asset {

inline constexpr std::string_view tilesetExtension = ".dvxtileset";

// The largest identifier of a tile: cells keep it in the 14 lowest bits of a 16-bit value.
inline constexpr std::uint32_t maxTileId = 0x3FFF;

// What a tile is to the game, for its code now and for 2D physics later. The values are stored in
// cooked files: never reorder them.
enum class TileCollision : std::uint8_t
{
    // Walked through.
    None = 0,
    // Solid on every side: ground, walls.
    Full = 1,
    // Stands under what lands on it from above, and lets through what comes from below: ledges.
    Top = 2,
    // A custom outline in the cell, decomposed into convex shapes for physics.
    Polygon = 3,
};

[[nodiscard]] DEVEX_API std::string_view toString(TileCollision collision) noexcept;
[[nodiscard]] DEVEX_API std::optional<TileCollision> parseTileCollision(std::string_view text) noexcept;

// Which neighbours the tiles of a terrain set match. The values are stored in cooked files: never
// reorder them.
enum class TerrainMode : std::uint8_t
{
    // The sides and the corners: inner corners have tiles of their own, 47 for a whole terrain.
    CornersAndSides = 0,
    // The corners only: terrains meet across the corners of the cells, 16 tiles for a whole one.
    Corners = 1,
    // The sides only: 16 tiles for a whole terrain.
    Sides = 2,
};

// The size tiles are drawn at. The values are stored in cooked files: never reorder them.
enum class TileFit : std::uint8_t
{
    // Stretched over the box of their cell.
    Cell = 0,
    // As large as their sprite, standing on the bottom of their cell: trees, walls, isometric blocks.
    Sprite = 1,
};

[[nodiscard]] DEVEX_API std::string_view toString(TileFit fit) noexcept;
[[nodiscard]] DEVEX_API std::optional<TileFit> parseTileFit(std::string_view text) noexcept;

[[nodiscard]] DEVEX_API std::string_view toString(TerrainMode mode) noexcept;
[[nodiscard]] DEVEX_API std::optional<TerrainMode> parseTerrainMode(std::string_view text) noexcept;

// Whether the tiles of a terrain set in that mode name the terrain at that side or corner of their cell. Cells with six sides match
// them whatever the mode.
[[nodiscard]] DEVEX_API bool matchesNeighbor(const TileGridShape& grid, TerrainMode mode, TileNeighbor neighbor) noexcept;

// No terrain: an empty side of a tile, or a tile outside the terrain sets.
inline constexpr std::int32_t noTerrain = -1;
// The terrains of the sides and corners of a tile, by TileNeighbor: what its cell has at each, as it is seen.
using TerrainBits = std::array<std::int32_t, tileNeighborCount>;
inline constexpr TerrainBits noTerrainBits{noTerrain, noTerrain, noTerrain, noTerrain,
                                           noTerrain, noTerrain, noTerrain, noTerrain};

// Grass, dirt, water: what a terrain brush paints, and the colour that shows it in the editor.
struct DEVEX_API TerrainData
{
    std::string name;
    math::Vec4 color{1.0f};

    bool operator==(const TerrainData&) const = default;
};

// Terrains whose tiles join each other: a tile of the set names a terrain of it for its middle and
// for each side and corner, and the brushes choose the tile whose names match the cells around.
struct DEVEX_API TerrainSetData
{
    TerrainMode mode = TerrainMode::CornersAndSides;
    // Whether the brushes may mirror the tiles, so that an edge drawn once serves both sides.
    bool mirrorX = false;
    bool mirrorY = false;
    // Whether they may turn them by quarters, on square cells: one corner serves the four.
    bool rotate = false;
    std::vector<TerrainData> terrains;

    bool operator==(const TerrainSetData&) const = default;
};

// At most this many terrain sets, and terrains in a set.
inline constexpr std::size_t maxTerrainSets = 64;
inline constexpr std::size_t maxTerrains = 64;
inline constexpr std::size_t maxTileCollisionPoints = 64;
struct DEVEX_API TileData
{
    // From 1 to maxTileId, kept when tiles are added or removed: cells hold it.
    std::uint32_t id = 0;
    AssetId sprite;
    TileCollision collision = TileCollision::None;
    // Hides the 2D lights, the whole cell, as the occluders do.
    bool occluder = false;
    // An animated tile shows these sprites in turn, fps a second, in place of its sprite: water,
    // lava, torches.
    std::vector<AssetId> frames;
    float fps = 0.0f;
    // Anything the game reads of the tile, such as "water" or "damage=5".
    std::string data;
    // The terrain set of the tile, noTerrain for none; the terrain of its middle, and of its sides and
    // corners, which the mode of the set reads.
    std::int32_t terrainSet = noTerrain;
    std::int32_t terrain = noTerrain;
    TerrainBits terrainBits = noTerrainBits;
    // How often the terrain brushes choose the tile among those that fit the same place: variants.
    float probability = 1.0f;

    // The custom collision outline, counterclockwise or clockwise, without repeating its first
    // point. Coordinates span the cell from (0, 0) at the bottom left to (1, 1) at the top right.
    // Kept when another collision mode is selected, so switching modes does not lose the drawing.
    std::vector<math::Vec2> collisionPoints;
    bool collisionOneWay = false;

    // A prefab that stands in the cell while the game runs, in place of the tile: a chest, a torch, an enemy. The tile shows its
    // place in the editor.
    AssetId prefab;
    // Moves the tile from its place in its cell, in cells: to the right and up.
    math::Vec2 offset{0.0f};
    // Under a Y sort, what is added to the height its row sorts at, in cells.
    float ySortOrigin = 0.0f;

    // The sprite shown at a time, in seconds.
    [[nodiscard]] AssetId spriteAt(double seconds) const noexcept;

    bool operator==(const TileData&) const = default;
};

// Cells painted at once: a house, a tree of several tiles. Its cells are those around the cell (0, 0), as the tilemaps hold them,
// and what is empty leaves the map as it is.
struct DEVEX_API TileStamp
{
    std::string name;
    std::vector<std::pair<math::IVec2, std::uint32_t>> cells;

    bool operator==(const TileStamp&) const = default;
};

inline constexpr std::size_t maxStamps = 1024;
inline constexpr std::size_t maxStampCells = 65536;

struct DEVEX_API TilesetData
{
    // The shape of the cells of its tilemaps, and the size its tiles are drawn at.
    TileGridShape grid;
    TileFit fit = TileFit::Cell;
    std::vector<TileData> tiles;
    std::vector<TileStamp> stamps;
    std::vector<TerrainSetData> terrainSets;

    // Null when no tile has the identifier.
    [[nodiscard]] const TileData* find(std::uint32_t id) const noexcept;
    // The identifier a new tile takes: one more than the largest.
    [[nodiscard]] std::uint32_t nextId() const noexcept;
    // Null when no stamp has the name.
    [[nodiscard]] const TileStamp* findStamp(std::string_view name) const noexcept;
    // The terrain set and the terrain of that name, the first one found.
    [[nodiscard]] std::optional<std::pair<std::int32_t, std::int32_t>> findTerrain(std::string_view name) const noexcept;
    // Null when the set or the terrain does not exist.
    [[nodiscard]] const TerrainSetData* terrainSet(std::int32_t set) const noexcept;
    [[nodiscard]] const TerrainData* terrain(std::int32_t set, std::int32_t terrain) const noexcept;

    // Gives the cells another shape. From squares to diamonds and back, the terrains of the sides and of the corners stay towards the
    // same cells; those the new shape does not have are left out.
    void reshape(const TileGridShape& shape);

    // Remove a set or a terrain, and what the tiles name of it: the tiles keep the others.
    void removeTerrainSet(std::int32_t set);
    void removeTerrain(std::int32_t set, std::int32_t terrain);

    bool operator==(const TilesetData&) const = default;
};

// Identifiers from 1 to maxTileId, each once, frame rates and probabilities that are not negative,
// and terrains that exist in the set of their tile.
[[nodiscard]] DEVEX_API core::Result<void> validate(const TilesetData& tileset);

// A simple outline of 3..64 distinct points, inside the cell, with nonzero area. Concave outlines
// are supported; crossed edges, overlapping edges and holes are not.
[[nodiscard]] DEVEX_API core::Result<void>
validateTileCollision(std::span<const math::Vec2> points);
// Convex, counterclockwise pieces of at most eight points each, as Box2D needs. Collinear points
// are omitted from the pieces only; the authored outline is kept unchanged.
[[nodiscard]] DEVEX_API core::Result<std::vector<std::vector<math::Vec2>>>
decomposeTileCollision(std::span<const math::Vec2> points);

// Leaves out what a tile names of its terrain set that the mode of the set does not read, and the
// terrains of a tile outside the sets.
DEVEX_API void normalizeTerrains(TileData& tile, const TilesetData& tileset);

} // namespace devex::asset
