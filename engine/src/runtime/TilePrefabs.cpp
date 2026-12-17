#include <devex/runtime/TilePrefabs.hpp>

#include <devex/core/Hash.hpp>
#include <devex/core/Log.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/Prefab.hpp>
#include <devex/scene/TilemapComponents.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <memory>
#include <string>
#include <vector>

namespace devex::runtime {

core::Uuid tilePrefabId(core::Uuid tilemap, math::IVec2 cell) noexcept
{
    const std::string text = std::format("{}/{},{}", tilemap.toString(), cell.x, cell.y);
    return core::Uuid::fromParts(core::hash64(text, 1), core::hash64(text, 2));
}

void TilePrefabs::clear() noexcept
{
    m_maps.clear();
    m_scene = nullptr;
}

void TilePrefabs::update(scene::Scene& scene, AssetManager& assets)
{
    if (m_scene != &scene)
    {
        m_maps.clear();
        m_scene = &scene;
    }
    for (auto& [key, map] : m_maps)
    {
        map.seen = false;
    }
    // What changed first: placing a prefab moves the components the view goes through.
    struct Change
    {
        scene::Entity tilemap;
        std::shared_ptr<const asset::TilesetData> tileset;
        math::Vec2 cellSize{1.0f};
        std::vector<scene::TileCell> cells;
    };
    std::vector<Change> changes;
    for (auto [entity, tilemap] : scene.view<scene::Tilemap>())
    {
        const std::shared_ptr<const asset::TilesetData> tileset = tilemap.tileset.isValid() ? assets.tileset(tilemap.tileset) : nullptr;
        if (tileset == nullptr || std::ranges::none_of(tileset->tiles, [](const asset::TileData& tile) { return tile.prefab.isValid(); }))
        {
            continue;
        }
        std::uint64_t key = core::hash64(std::to_string(reinterpret_cast<std::uintptr_t>(tileset.get())));
        for (const std::string& block : tilemap.blocks)
        {
            key = core::hash64(block, key);
        }
        Map& map = m_maps[scene::entityKey(entity)];
        map.seen = true;
        if (map.key == key)
        {
            continue;
        }
        map.key = key;
        Change& change = changes.emplace_back(Change{.tilemap = entity, .tileset = tileset, .cellSize = tilemap.cellSize});
        for (const std::string& block : tilemap.blocks)
        {
            for (const scene::TileCell& cell : scene::blockCells(block))
            {
                const asset::TileData* const tile = tileset->find(scene::tileIdOf(cell.value));
                if (tile != nullptr && tile->prefab.isValid())
                {
                    change.cells.push_back(cell);
                }
            }
        }
    }
    for (const Change& change : changes)
    {
        Map& map = m_maps[scene::entityKey(change.tilemap)];
        std::map<std::pair<std::int32_t, std::int32_t>, Placed> before = std::move(map.cells);
        map.cells.clear();
        const core::Uuid owner = scene.uuid(change.tilemap);
        for (const scene::TileCell& cell : change.cells)
        {
            const std::pair at{cell.cell.x, cell.cell.y};
            if (const auto found = before.find(at); found != before.end() && found->second.value == cell.value)
            {
                map.cells.insert(before.extract(found));
                continue;
            }
            else if (found != before.end())
            {
                // Another tile: the prefab of the one before leaves its UUID to the new one.
                if (scene.isAlive(found->second.entity))
                {
                    scene.destroyEntity(found->second.entity);
                }
                before.erase(found);
            }
            const asset::TileData& tile = *change.tileset->find(scene::tileIdOf(cell.value));
            Placed& placed = map.cells[at];
            placed.value = cell.value;
            const core::Result<scene::Entity> instance =
                scene::instantiatePrefab(scene, tile.prefab, change.tilemap, tilePrefabId(owner, cell.cell));
            if (!instance)
            {
                DEVEX_LOG_WARNING("the prefab of tile {} of '{}' cannot be placed: {}", tile.id, scene.name(change.tilemap), instance.error());
                continue;
            }
            placed.entity = *instance;
            if (scene::Transform* const transform = scene.tryGet<scene::Transform>(*instance))
            {
                const math::Vec2 middle = (change.tileset->grid.middleOf(cell.cell) + tile.offset) * change.cellSize;
                transform->position = {middle, transform->position.z};
                // As the cell turns its tile: a quarter turn, or the same of its mirror.
                const bool transposed = (cell.value & scene::tileTransposed) != 0;
                const bool flipX = (cell.value & scene::tileFlipX) != 0;
                const bool flipY = (cell.value & scene::tileFlipY) != 0;
                const bool mirrored = (transposed != flipX) != flipY;
                const math::Vec2 right = scene::turnedPoint(cell.value, {mirrored ? -1.0f : 1.0f, 0.0f});
                transform->rotation = math::angleAxis(std::atan2(right.y, right.x), math::Vec3{0.0f, 0.0f, 1.0f}) * transform->rotation;
                transform->scale.x *= mirrored ? -1.0f : 1.0f;
            }
        }
        for (const auto& [at, placed] : before)
        {
            if (scene.isAlive(placed.entity))
            {
                scene.destroyEntity(placed.entity);
            }
        }
    }
    // The prefabs of a tilemap that went away went with it; those of one that lost its tileset leave here.
    for (auto map = m_maps.begin(); map != m_maps.end();)
    {
        if (map->second.seen)
        {
            ++map;
            continue;
        }
        for (const auto& [at, placed] : map->second.cells)
        {
            if (scene.isAlive(placed.entity))
            {
                scene.destroyEntity(placed.entity);
            }
        }
        map = m_maps.erase(map);
    }
}

} // namespace devex::runtime
