#pragma once

#include "TileBrushes.hpp"
#include "ToolsState.hpp"

#include <devex/asset/TilesetData.hpp>
#include <devex/scene/TilemapComponents.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// What the Tiles panel and the view share while a tilemap is painted.
namespace devex::tools::detail {

// The tilemap of the active entity, which the tools paint; null without one.
[[nodiscard]] scene::Tilemap* paintedTilemap(const ToolsState& state, scene::Scene& scene, scene::Entity& entity);
[[nodiscard]] std::shared_ptr<const asset::TilesetData> tilesetOf(const ToolsState& state, const scene::Tilemap& tilemap);

// Gives up a stroke that cannot end, as the game starts or another entity is selected while the mouse is held: the cells are again as
// they were.
DEVEX_API void cancelTileStroke(ToolsState& state, scene::Scene& scene);
// Forgets the brush and the terrain of another tileset, whose tiles are others, and notes the cells they are painted in.
DEVEX_API void followTileset(TilePainter& painter, const scene::Tilemap& tilemap);
// The cells the tiles of a tileset are drawn for, by the size most of its sprites have: nothing until they are loaded.
[[nodiscard]] DEVEX_API std::optional<math::Vec2> cellSizeFor(const ToolsState& state, const asset::TilesetData& tileset);
// Copy, Cut, Paste, Delete and Select All on the cells, and the keys that turn and mirror the brush, while a tool paints: in the view
// and in the panel.
DEVEX_API void answerTileKeys(ToolsState& state, scene::Scene& scene);

// The tile the brush has alone, 0 with several or none.
[[nodiscard]] std::uint32_t brushTile(const TilePainter& painter) noexcept;
// Paints with other tiles from now on, around the middle of them, choosing the Paint tool when the one in hand does not paint.
DEVEX_API void takeBrush(TilePainter& painter, const asset::TileStamp& stamp, const asset::TileGridShape& shape);
// Turns the brush by quarters counterclockwise, on square cells, or mirrors it; the cells selected, when the Select tool holds some.
DEVEX_API void turnTiles(ToolsState& state, scene::Scene& scene, std::int32_t quarters);
DEVEX_API void mirrorTiles(ToolsState& state, scene::Scene& scene, bool acrossX, bool acrossY);

// The cells selected in the tilemap painted; none when they belong to another.
[[nodiscard]] DEVEX_API std::vector<math::IVec2> selectedCells(const ToolsState& state, scene::Scene& scene);
DEVEX_API void copyTiles(ToolsState& state, scene::Scene& scene);
DEVEX_API void deleteTiles(ToolsState& state, scene::Scene& scene);
DEVEX_API void pasteTiles(ToolsState& state, scene::Scene& scene);

// The layers of the map a tilemap belongs to: the tilemaps under the same parent, or under a YSort there, the one in front first.
[[nodiscard]] DEVEX_API std::vector<scene::Entity> tileLayers(const scene::Scene& scene, scene::Entity tilemap);
// Adds an empty layer like a tilemap in front of it, and selects it.
DEVEX_API void addTileLayer(ToolsState& state, scene::Scene& scene, scene::Entity tilemap);
// Moves a layer in front of the next one, or behind it, by their orders.
DEVEX_API void moveTileLayer(ToolsState& state, scene::Scene& scene, scene::Entity tilemap, bool forward);

// Changes the file of a tileset and imports it again: its stamps, from the panel. False when it cannot be read or written.
DEVEX_API bool editTileset(ToolsState& state, asset::AssetId tileset, const std::function<void(asset::TilesetData&)>& change);
// Keeps the cells selected, or the brush, as a stamp of the tileset painted with, and gives its name; nothing when there is none, or
// when the tileset comes from another file.
[[nodiscard]] DEVEX_API bool canKeepStamp(const ToolsState& state, scene::Scene& scene);
DEVEX_API std::string keepStamp(ToolsState& state, scene::Scene& scene);

} // namespace devex::tools::detail
