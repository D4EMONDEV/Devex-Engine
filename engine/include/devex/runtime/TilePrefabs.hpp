#pragma once

#include <devex/core/Export.hpp>

#include <devex/core/Uuid.hpp>
#include <devex/math/Math.hpp>
#include <devex/runtime/AssetManager.hpp>
#include <devex/scene/Scene.hpp>

#include <cstdint>
#include <map>
#include <unordered_map>
#include <utility>

namespace devex::runtime {

// The UUID of the prefab that stands in a cell of a tilemap: the same on every game of a session, and from a run to the next.
[[nodiscard]] DEVEX_API core::Uuid tilePrefabId(core::Uuid tilemap, math::IVec2 cell) noexcept;

// Puts the prefabs of the tiles that name one in their cells while the game runs, under the entity of the tilemap: at the middle of
// the cell, turned and mirrored as the tile is. A cell painted later gets its prefab, and one emptied loses it. What the game
// destroyed does not come back.
class DEVEX_API TilePrefabs
{
public:
    void update(scene::Scene& scene, AssetManager& assets);
    // Forgets what it placed, as another scene takes the place of the one it knew.
    void clear() noexcept;

private:
    struct Placed
    {
        std::uint32_t value = 0;
        scene::Entity entity;
    };
    struct Map
    {
        std::uint64_t key = 0;
        std::map<std::pair<std::int32_t, std::int32_t>, Placed> cells;
        bool seen = false;
    };

    const scene::Scene* m_scene = nullptr;
    std::unordered_map<std::uint64_t, Map> m_maps;
};

} // namespace devex::runtime
