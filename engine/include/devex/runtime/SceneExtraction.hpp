#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/Project.hpp>
#include <devex/particles/ParticleWorld.hpp>
#include <devex/render/RenderWorld.hpp>
#include <devex/runtime/AssetManager.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/Scene.hpp>
#include <devex/scene/TilemapComponents.hpp>

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace devex::runtime {

// Copies what the renderer needs from the scene into the frame snapshot: the first primary
// camera, the first directional light, every point and spot light, the first environment, and one
// instance per submesh of every mesh renderer whose mesh is available, loading assets on first
// use. Light units become candelas and colored illuminance. Mesh instances are identified by the
// index of their entity plus one, for picking. World transforms must be up to date.
DEVEX_API void extractScene(scene::Scene& scene, AssetManager& assets, render::RenderWorld& world);
// What a camera draws with: its own antialiasing, or for Project the temporal one when the project uses it.
[[nodiscard]] DEVEX_API render::Antialiasing antialiasingOf(scene::Antialiasing camera, bool projectUsesTaa) noexcept;
// What the project asks of a scene it draws: the antialiasing of the cameras that leave it to the project and FXAA, and
// for a scene without an Environment or an Atmosphere, its default clear colour where nothing is drawn, which lights
// nothing.
DEVEX_API void applyProjectRendering(scene::Scene& scene, const asset::RenderingSettings& rendering, render::RenderWorld& world);

// Adds the SpriteRenderer components whose sprite and texture are loaded, with the frame their
// SpriteAnimator shows, in the sorting layers of the project. Sprites are identified for picking as
// mesh instances are.
DEVEX_API void extractSprites(scene::Scene& scene, AssetManager& assets, const asset::SortingSettings& sorting,
                              render::RenderWorld& world);

// What the tilemaps of a scene draw and hide, kept from a frame to the next: only the blocks of cells that changed, and those whose
// tiles show something else, are made again.
class DEVEX_API TilemapCache
{
public:
    TilemapCache();
    ~TilemapCache();
    TilemapCache(TilemapCache&&) noexcept;
    TilemapCache& operator=(TilemapCache&&) noexcept;

    // The blocks of tiles made since it was, which tells how much is kept.
    [[nodiscard]] std::uint64_t blocksMade() const noexcept;

    struct State;
    [[nodiscard]] State& state() noexcept;

private:
    std::unique_ptr<State> m_state;
};

// Adds the Tilemap components whose tileset is loaded, with the tiles whose sprite and texture
// are, animated tiles on their frame at `seconds`. Tilemaps are identified for picking as mesh
// instances are. True when an animated tile is shown: later times show it otherwise. While the game plays, the tiles that stand for
// a prefab are left out.
DEVEX_API bool extractTilemaps(scene::Scene& scene, AssetManager& assets, const asset::SortingSettings& sorting, double seconds,
                               render::RenderWorld& world, TilemapCache& cache, bool playing = false);
// The same, keeping nothing.
DEVEX_API bool extractTilemaps(scene::Scene& scene, AssetManager& assets, const asset::SortingSettings& sorting, double seconds,
                               render::RenderWorld& world);

// The box a tile fills, around its middle, in meters of the plane of its tilemap: its cell, or the size of its sprite standing on the
// bottom of it, as the tileset says, moved by the offset of the tile. `natural` is the size of the sprite.
struct DEVEX_API TileBox
{
    math::Vec2 center{0.0f};
    math::Vec2 size{1.0f};
};
[[nodiscard]] DEVEX_API TileBox tileBox(const asset::TilesetData& tileset, const asset::TileData& tile, math::Vec2 cellSize,
                                        const scene::TileCell& cell, math::Vec2 natural) noexcept;
// The texture coordinates of a tile in its cell, mirrored as the cell says: those of its sprite for RenderTile::uvRect.
[[nodiscard]] DEVEX_API math::Vec4 tileCoordinates(math::Vec4 uvRect, std::uint32_t cell) noexcept;

// Adds the Line2D and Polygon2D components that have enough points, once the texture they ask for is loaded. They are
// identified for picking as mesh instances are.
DEVEX_API void extractShapes(scene::Scene& scene, AssetManager& assets, const asset::SortingSettings& sorting,
                             render::RenderWorld& world);

// Gives the sprites, the tilemaps and the shapes of the frame that are under a YSort their place in it.
DEVEX_API void sortByHeight(scene::Scene& scene, render::RenderWorld& world);

// Adds the 2D lights, the first CanvasModulate, and when a light casts shadows the edges of the
// LightOccluder2D components and the outlines of the tiles that occlude, as their tileset says.
DEVEX_API void extractLights2D(scene::Scene& scene, AssetManager& assets, render::RenderWorld& world, TilemapCache& cache);
DEVEX_API void extractLights2D(scene::Scene& scene, AssetManager& assets, render::RenderWorld& world);

// The sides of the cells whose tile occludes that face a cell that does not, in cells of the tilemap.
[[nodiscard]] DEVEX_API std::vector<std::pair<math::Vec2, math::Vec2>> tileOccluders(const scene::TileGrid& grid,
                                                                                  const asset::TilesetData& tileset);
// The same for square cells, joined along rows and columns.
[[nodiscard]] DEVEX_API std::vector<std::pair<math::IVec2, math::IVec2>> tileOccluderOutline(const scene::TileGrid& grid,
                                                                                         const asset::TilesetData& tileset);

// Rounds the places of the orthographic camera, of the sprites, of the tilemaps and of the shapes to whole pixels of an image that many
// pixels high, as Godot's snap_2d_transforms_to_pixel: pixel art that does not shimmer as it moves. A camera in
// perspective leaves everything as it is.
DEVEX_API void snapToPixels(render::RenderWorld& world, float pixelsHigh);

// Adds the particles of the emitters, in the world, one batch per emitter, and the ribbons of
// their trails and of the TrailRenderer components, one batch each.
DEVEX_API void extractParticles(const particles::ParticleWorld& particles, AssetManager& assets, render::RenderWorld& world);

} // namespace devex::runtime
