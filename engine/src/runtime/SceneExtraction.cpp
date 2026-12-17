#include <devex/animation/SpriteAnimation.hpp>
#include <devex/core/Hash.hpp>
#include <devex/render/Photometry.hpp>
#include <devex/render/Shapes2D.hpp>
#include <devex/runtime/SceneExtraction.hpp>
#include <devex/scene/AnimationComponents.hpp>
#include <devex/scene/Camera2DComponents.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/CsgComponents.hpp>
#include <devex/scene/Light2DComponents.hpp>
#include <devex/scene/Shape2DComponents.hpp>
#include <devex/scene/SpriteComponents.hpp>
#include <devex/scene/TilemapComponents.hpp>
#include <devex/ui/Color.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace devex::runtime {
namespace {

// The values a renderer gives the instance uniforms of the shader of a material, written into the
// frame: one for each instance uniform, in the order the shader declares them, the uniforms it gives
// nothing at their defaults. None when it gives no value to that shader.
[[nodiscard]] std::uint32_t instanceValues(AssetManager& assets, asset::AssetId material, const std::vector<std::string>& names,
                                           const std::vector<math::Vec4>& values, render::RenderWorld& world)
{
    if (names.empty() || !material.isValid())
    {
        return render::noInstanceParameters;
    }
    const std::shared_ptr<const asset::ShaderData> shader = assets.materialShader(material);
    if (shader == nullptr)
    {
        return render::noInstanceParameters;
    }
    const auto first = static_cast<std::uint32_t>(world.instanceParameters.size());
    bool given = false;
    for (const asset::ShaderParameter& uniform : shader->parameters)
    {
        if (!uniform.instance)
        {
            continue;
        }
        const auto found = static_cast<std::size_t>(std::distance(names.begin(), std::ranges::find(names, uniform.name)));
        given = given || found < values.size();
        world.instanceParameters.push_back(found < values.size() ? values[found] : uniform.defaultValue);
    }
    if (!given)
    {
        world.instanceParameters.resize(first);
        return render::noInstanceParameters;
    }
    return first;
}

// A point of a ribbon before it is turned into the points of the renderer.
struct RibbonPoint
{
    math::Vec3 position{0.0f};
    float width = 0.0f;
    math::Vec4 color{1.0f};
};

// Adds a ribbon through the points, from its head, as segments of the frame.
void addRibbon(render::RenderWorld& world, const std::vector<RibbonPoint>& points)
{
    if (points.size() < 2)
    {
        return;
    }
    float length = 0.0f;
    for (std::size_t index = 1; index < points.size(); ++index)
    {
        length += math::distance(points[index - 1].position, points[index].position);
    }
    const auto first = static_cast<std::uint32_t>(world.trailPoints.size());
    float travelled = 0.0f;
    for (std::size_t index = 0; index < points.size(); ++index)
    {
        if (index > 0)
        {
            travelled += math::distance(points[index - 1].position, points[index].position);
        }
        // Along the ribbon at this point, from the point before to the one after.
        const math::Vec3 towardsTail =
            points[std::min(index + 1, points.size() - 1)].position - points[index > 0 ? index - 1 : 0].position;
        const float span = math::length(towardsTail);
        world.trailPoints.push_back({
            .position = points[index].position,
            .width = points[index].width,
            .color = points[index].color,
            .direction = span > 1e-6f ? towardsTail / span : math::Vec3{0.0f, 0.0f, 1.0f},
            .u = length > 0.0f ? travelled / length : 0.0f,
        });
    }
    for (std::uint32_t segment = 0; segment + 1 < points.size(); ++segment)
    {
        world.trailSegments.push_back(first + segment);
    }
}

} // namespace

void snapToPixels(render::RenderWorld& world, float pixelsHigh)
{
    if (world.camera.projection != render::Projection::Orthographic || !(pixelsHigh > 0.0f))
    {
        return;
    }
    const float pixel = 2.0f * world.camera.orthographicSize / pixelsHigh;
    const auto snap = [pixel](math::Mat4& transform) {
        transform[3].x = std::round(transform[3].x / pixel) * pixel;
        transform[3].y = std::round(transform[3].y / pixel) * pixel;
    };
    // The camera where it stands in the world, then what it sees.
    math::Mat4 camera = math::inverse(world.camera.view);
    snap(camera);
    world.camera.view = math::inverse(camera);
    for (render::RenderSprite& sprite : world.sprites)
    {
        snap(sprite.transform);
    }
    for (render::RenderTilemap& tilemap : world.tilemaps)
    {
        snap(tilemap.transform);
    }
    for (render::RenderShape& shape : world.shapes)
    {
        snap(shape.transform);
    }
}

void extractSprites(scene::Scene& scene, AssetManager& assets, const asset::SortingSettings& sorting,
                    render::RenderWorld& world)
{
    for ([[maybe_unused]] auto [entity, transform, sprite] : scene.view<scene::WorldTransform, scene::SpriteRenderer>())
    {
        asset::AssetId shown = sprite.sprite;
        if (const scene::SpriteAnimator* const animator = scene.tryGet<scene::SpriteAnimator>(entity);
            animator != nullptr && animator->frames.isValid())
        {
            if (const std::shared_ptr<const asset::SpriteFramesData> frames = assets.spriteFrames(animator->frames))
            {
                if (const asset::AssetId frame = animation::spriteOf(*frames, *animator); frame.isValid())
                {
                    shown = frame;
                }
            }
        }
        const std::shared_ptr<const asset::SpriteData> data = shown.isValid() ? assets.sprite(shown) : nullptr;
        if (data == nullptr)
        {
            continue;
        }
        // Drawn once its texture is.
        const render::TextureHandle texture = assets.texture(data->texture);
        if (!texture.isValid())
        {
            continue;
        }
        const math::Vec2 natural = data->size();
        const float metersPerPixel = 1.0f / data->pixelsPerUnit;
        const bool simple = sprite.drawMode == scene::SpriteDrawMode::Simple;
        const float intensity = sprite.lit ? 1.0f : std::max(sprite.intensity, 0.0f);
        world.sprites.push_back({
            .transform = transform.matrix,
            .size = simple ? natural : math::max(sprite.size, math::Vec2{0.0f}),
            .pivot = data->pivot,
            .uvRect = data->uvRect(),
            .naturalSize = natural,
            .border = data->border * metersPerPixel,
            .color = math::Vec4(math::Vec3(sprite.color) * intensity, sprite.color.a),
            .texture = texture,
            .mode = static_cast<render::SpriteMode>(sprite.drawMode),
            .flipX = sprite.flipX,
            .flipY = sprite.flipY,
            .blend = static_cast<render::SpriteBlend>(sprite.blend),
            .lit = sprite.lit,
            .unshaded = sprite.unshaded,
            .lightMask = sprite.lightMask,
            .normalTexture = data->normalTexture.isValid() ? assets.texture(data->normalTexture) : render::TextureHandle{},
            .material = sprite.material.isValid() ? assets.material(sprite.material) : render::MaterialHandle{},
            .layer = sorting.rank(sprite.sortingLayer),
            .order = sprite.order,
            .objectId = entity.index + 1,
            .instanceParameters = instanceValues(assets, sprite.material, sprite.instanceShaderParameters,
                                                 sprite.instanceShaderValues, world),
        });
    }
}

namespace {

// Where the sprite of a tile lies on its texture, and how large it is in meters.
struct ResolvedTile
{
    math::Vec4 uvRect{0.0f};
    render::TextureHandle texture;
    render::TextureHandle normalTexture;
    math::Vec2 size{1.0f};

    bool operator==(const ResolvedTile&) const = default;
};

// A block of cells, and what it draws.
struct KeptBlock
{
    std::vector<scene::TileCell> cells;
    // The tiles it holds, each once.
    std::vector<std::uint32_t> tiles;
    std::shared_ptr<const render::RenderTileBlock> drawn;
    std::uint64_t seen = 0;
};

struct KeptTilemap
{
    std::shared_ptr<const asset::TilesetData> tileset;
    math::Vec2 cellSize{0.0f};
    float ySortOrigin = 0.0f;
    bool playing = false;
    // By the text of the block, which holds its place and its cells.
    std::unordered_map<std::uint64_t, KeptBlock> blocks;
    std::unordered_map<std::uint32_t, std::optional<ResolvedTile>> resolved;
    // The blocks of the map, in their order.
    std::uint64_t list = 0;
    std::shared_ptr<const render::RenderTiles> drawn;
    std::uint64_t seen = 0;
    // What its tiles hide of the 2D lights, for the blocks it was found from.
    std::uint64_t occluderKey = 0;
    std::vector<std::pair<math::Vec2, math::Vec2>> occluders;
};

[[nodiscard]] std::uint64_t mixed(std::uint64_t key, std::uint64_t value) noexcept
{
    key ^= value + 0x9E3779B97F4A7C15ull + (key << 6) + (key >> 2);
    return key;
}

} // namespace

struct TilemapCache::State
{
    std::unordered_map<std::uint64_t, KeptTilemap> tilemaps;
    std::uint64_t frame = 0;
    std::uint64_t made = 0;
};

TilemapCache::TilemapCache()
    : m_state(std::make_unique<State>())
{
}

TilemapCache::~TilemapCache() = default;
TilemapCache::TilemapCache(TilemapCache&&) noexcept = default;
TilemapCache& TilemapCache::operator=(TilemapCache&&) noexcept = default;

std::uint64_t TilemapCache::blocksMade() const noexcept
{
    return m_state->made;
}

TilemapCache::State& TilemapCache::state() noexcept
{
    return *m_state;
}

TileBox tileBox(const asset::TilesetData& tileset, const asset::TileData& tile, math::Vec2 cellSize, const scene::TileCell& cell,
                math::Vec2 natural) noexcept
{
    const math::Vec2 middle = tileset.grid.middleOf(cell.cell) + tile.offset;
    if (tileset.fit == asset::TileFit::Cell)
    {
        return {.center = middle * cellSize, .size = cellSize};
    }
    const math::Vec2 size = (cell.value & scene::tileTransposed) != 0 ? math::Vec2{natural.y, natural.x} : natural;
    return {.center = {middle.x * cellSize.x, (middle.y - 0.5f) * cellSize.y + size.y * 0.5f}, .size = size};
}

math::Vec4 tileCoordinates(math::Vec4 uvRect, std::uint32_t cell) noexcept
{
    // The mirrors of the cell come after the swap of its axes: before it, each mirrors the other axis.
    const bool transposed = (cell & scene::tileTransposed) != 0;
    if ((cell & (transposed ? scene::tileFlipY : scene::tileFlipX)) != 0)
    {
        std::swap(uvRect.x, uvRect.z);
    }
    if ((cell & (transposed ? scene::tileFlipX : scene::tileFlipY)) != 0)
    {
        std::swap(uvRect.y, uvRect.w);
    }
    return uvRect;
}

bool extractTilemaps(scene::Scene& scene, AssetManager& assets, const asset::SortingSettings& sorting, double seconds,
                     render::RenderWorld& world, TilemapCache& cache, bool playing)
{
    TilemapCache::State& state = cache.state();
    const std::uint64_t frame = ++state.frame;
    bool animated = false;
    for ([[maybe_unused]] auto [entity, transform, tilemap] : scene.view<scene::WorldTransform, scene::Tilemap>())
    {
        const std::shared_ptr<const asset::TilesetData> tileset =
            tilemap.blocks.empty() || !tilemap.tileset.isValid() ? nullptr : assets.tileset(tilemap.tileset);
        if (tileset == nullptr)
        {
            continue;
        }
        KeptTilemap& kept = state.tilemaps[scene::entityKey(entity)];
        if (kept.tileset != tileset || kept.cellSize != tilemap.cellSize || kept.ySortOrigin != tilemap.ySortOrigin || kept.playing != playing)
        {
            kept = KeptTilemap{};
            kept.tileset = tileset;
            kept.cellSize = tilemap.cellSize;
            kept.ySortOrigin = tilemap.ySortOrigin;
            kept.playing = playing;
        }
        kept.seen = frame;

        // The blocks by their text: one that changed is another one.
        std::uint64_t list = tilemap.blocks.size();
        std::vector<KeptBlock*> blocks;
        blocks.reserve(tilemap.blocks.size());
        for (const std::string& text : tilemap.blocks)
        {
            const std::uint64_t hash = core::hash64(text);
            list = mixed(list, hash);
            const auto [found, added] = kept.blocks.try_emplace(hash);
            KeptBlock& block = found->second;
            if (added)
            {
                block.cells = scene::blockCells(text);
                for (const scene::TileCell& cell : block.cells)
                {
                    block.tiles.push_back(scene::tileIdOf(cell.value));
                }
                std::ranges::sort(block.tiles);
                block.tiles.erase(std::ranges::unique(block.tiles).begin(), block.tiles.end());
            }
            block.seen = frame;
            blocks.push_back(&block);
        }

        // What each of their tiles shows now: a frame of its animation, or a sprite that was loading.
        std::unordered_map<std::uint32_t, std::optional<ResolvedTile>> resolved;
        for (const KeptBlock* const block : blocks)
        {
            for (const std::uint32_t id : block->tiles)
            {
                const auto [found, added] = resolved.try_emplace(id);
                if (!added)
                {
                    continue;
                }
                const asset::TileData* const tile = tileset->find(id);
                if (tile == nullptr || (playing && tile->prefab.isValid()))
                {
                    continue;
                }
                animated = animated || (tile->frames.size() > 1 && tile->fps > 0.0f);
                const std::shared_ptr<const asset::SpriteData> sprite = assets.sprite(tile->spriteAt(seconds));
                const render::TextureHandle texture = sprite != nullptr ? assets.texture(sprite->texture) : render::TextureHandle{};
                if (texture.isValid())
                {
                    found->second = ResolvedTile{
                        .uvRect = sprite->uvRect(),
                        .texture = texture,
                        .normalTexture = sprite->normalTexture.isValid() ? assets.texture(sprite->normalTexture) : render::TextureHandle{},
                        .size = sprite->size(),
                    };
                }
            }
        }
        std::set<std::uint32_t> changed;
        for (const auto& [id, tile] : resolved)
        {
            const auto before = kept.resolved.find(id);
            if (before == kept.resolved.end() || before->second != tile)
            {
                changed.insert(id);
            }
        }
        kept.resolved = std::move(resolved);

        bool same = kept.drawn != nullptr && kept.list == list;
        for (KeptBlock* const block : blocks)
        {
            if (block->drawn != nullptr &&
                (changed.empty() || std::ranges::none_of(block->tiles, [&changed](std::uint32_t id) { return changed.contains(id); })))
            {
                continue;
            }
            std::vector<render::RenderTile> tiles;
            tiles.reserve(block->cells.size());
            for (const scene::TileCell& cell : block->cells)
            {
                const std::uint32_t id = scene::tileIdOf(cell.value);
                const std::optional<ResolvedTile>& shown = kept.resolved.at(id);
                if (!shown)
                {
                    continue;
                }
                const asset::TileData& tile = *tileset->find(id);
                const TileBox box = tileBox(*tileset, tile, tilemap.cellSize, cell, shown->size);
                // Square cells meet the ground at their bottom, where what stands in them does; the others are seen from above, and
                // stand around their middle.
                const float ground = tileset->grid.shape == asset::TileShape::Square ? static_cast<float>(cell.cell.y)
                                                                                     : tileset->grid.middleOf(cell.cell).y;
                tiles.push_back({
                    .center = box.center,
                    .size = box.size,
                    .uvRect = tileCoordinates(shown->uvRect, cell.value),
                    .texture = shown->texture,
                    .normalTexture = shown->normalTexture,
                    .ground = (ground + tile.ySortOrigin) * tilemap.cellSize.y + tilemap.ySortOrigin,
                    .transposed = (cell.value & scene::tileTransposed) != 0,
                });
            }
            block->drawn = render::makeTileBlock(std::move(tiles));
            ++state.made;
            same = false;
        }
        if (!same)
        {
            std::vector<std::shared_ptr<const render::RenderTileBlock>> drawn;
            drawn.reserve(blocks.size());
            for (const KeptBlock* const block : blocks)
            {
                drawn.push_back(block->drawn);
            }
            const bool overlap = tileset->grid.shape != asset::TileShape::Square || tileset->fit != asset::TileFit::Cell ||
                                 std::ranges::any_of(tileset->tiles, [](const asset::TileData& tile) { return tile.offset != math::Vec2{0.0f}; });
            kept.drawn = render::makeTiles(std::move(drawn), overlap);
            kept.list = list;
            std::erase_if(kept.blocks, [frame](const auto& entry) { return entry.second.seen != frame; });
        }
        if (kept.drawn->blocks.empty())
        {
            continue;
        }
        world.tilemaps.push_back({
            .transform = transform.matrix,
            .color = tilemap.color,
            .tiles = kept.drawn,
            .blend = static_cast<render::SpriteBlend>(tilemap.blend),
            .lit = tilemap.lit,
            .unshaded = tilemap.unshaded,
            .lightMask = tilemap.lightMask,
            .material = tilemap.material.isValid() ? assets.material(tilemap.material) : render::MaterialHandle{},
            .layer = sorting.rank(tilemap.sortingLayer),
            .order = tilemap.order,
            .sortRows = tilemap.ySort,
            .objectId = entity.index + 1,
            .instanceParameters = instanceValues(assets, tilemap.material, tilemap.instanceShaderParameters,
                                                 tilemap.instanceShaderValues, world),
        });
    }
    std::erase_if(state.tilemaps, [frame](const auto& entry) { return entry.second.seen != frame; });
    return animated;
}

bool extractTilemaps(scene::Scene& scene, AssetManager& assets, const asset::SortingSettings& sorting, double seconds,
                     render::RenderWorld& world)
{
    TilemapCache cache;
    return extractTilemaps(scene, assets, sorting, seconds, world, cache);
}

void extractShapes(scene::Scene& scene, AssetManager& assets, const asset::SortingSettings& sorting, render::RenderWorld& world)
{
    // Its patches, from `first` on, as a shape with the colours and the place of its component.
    const auto add = [&](scene::Entity entity, const scene::WorldTransform& transform, const auto& component, render::TextureHandle texture,
                         std::size_t first) -> render::RenderShape* {
        const std::size_t count = world.shapePatches.size() - first;
        if (count == 0)
        {
            return nullptr;
        }
        math::Vec2 low{std::numeric_limits<float>::max()};
        math::Vec2 high{std::numeric_limits<float>::lowest()};
        for (std::size_t patch = first; patch < world.shapePatches.size(); ++patch)
        {
            for (const math::Vec2 point : world.shapePatches[patch].points)
            {
                low = math::min(low, point);
                high = math::max(high, point);
            }
        }
        const float intensity = component.lit ? 1.0f : std::max(component.intensity, 0.0f);
        return &world.shapes.emplace_back(render::RenderShape{
            .transform = transform.matrix,
            .color = math::Vec4(math::Vec3(component.color) * intensity, component.color.a),
            .firstPatch = static_cast<std::uint32_t>(first),
            .patchCount = static_cast<std::uint32_t>(count),
            .low = low,
            .high = high,
            .texture = texture,
            .blend = static_cast<render::SpriteBlend>(component.blend),
            .lit = component.lit,
            .unshaded = component.unshaded,
            .lightMask = component.lightMask,
            .material = component.material.isValid() ? assets.material(component.material) : render::MaterialHandle{},
            .layer = sorting.rank(component.sortingLayer),
            .order = component.order,
            .objectId = entity.index + 1,
            .instanceParameters = instanceValues(assets, component.material, component.instanceShaderParameters,
                                                 component.instanceShaderValues, world),
        });
    };
    for (auto [entity, transform, line] : scene.view<scene::WorldTransform, scene::Line2D>())
    {
        const render::TextureHandle texture = line.texture.isValid() ? assets.texture(line.texture) : render::TextureHandle{};
        // Drawn once its texture is.
        if (line.texture.isValid() && !texture.isValid())
        {
            continue;
        }
        render::LineShape shape{
            .closed = line.closed,
            .width = line.width,
            .gradient = line.gradient,
            .joint = static_cast<render::ShapeJoint>(line.jointMode),
            .beginCap = static_cast<render::ShapeCap>(line.beginCap),
            .endCap = static_cast<render::ShapeCap>(line.endCap),
            .sharpLimit = line.sharpLimit,
            .roundPrecision = line.roundPrecision,
            .faded = line.antialiased,
        };
        if (const std::shared_ptr<const asset::CurveData> curve = line.widthCurve.isValid() ? assets.curve(line.widthCurve) : nullptr)
        {
            shape.widthAt = [curve](float share) { return curve->evaluate(share); };
        }
        if (texture.isValid() && line.textureMode == scene::LineTexture::Tile)
        {
            const math::Extent2D size = assets.textureSize(line.texture);
            shape.tileLength = line.width * static_cast<float>(std::max(size.width, 1U)) / static_cast<float>(std::max(size.height, 1U));
        }
        const std::size_t first = world.shapePatches.size();
        render::buildLine(line.points, shape, world.shapePatches);
        if (render::RenderShape* const added = add(entity, transform, line, texture, first))
        {
            added->clampAcross = true;
        }
    }
    for (auto [entity, transform, polygon] : scene.view<scene::WorldTransform, scene::Polygon2D>())
    {
        const render::TextureHandle texture = polygon.texture.isValid() ? assets.texture(polygon.texture) : render::TextureHandle{};
        if (polygon.texture.isValid() && !texture.isValid())
        {
            continue;
        }
        if (polygon.cutPoints != polygon.points)
        {
            polygon.triangles = render::triangulate(polygon.points);
            polygon.cutPoints = polygon.points;
        }
        const std::size_t count = polygon.points.size();
        const bool mapped = polygon.uvs.size() == count;
        const bool colored = polygon.vertexColors.size() == count;
        const float cosine = std::cos(polygon.textureRotation);
        const float sine = std::sin(polygon.textureRotation);
        const math::Vec2 tile = math::max(math::abs(polygon.textureSize), math::Vec2{1.0e-4f});
        const auto uvOf = [&](std::uint32_t index) {
            if (mapped)
            {
                return polygon.uvs[index];
            }
            // The image turned by the angle and laid from its bottom left corner.
            const math::Vec2 from = polygon.points[index] - polygon.textureOffset;
            return math::Vec2{(from.x * cosine + from.y * sine) / tile.x, (from.x * sine - from.y * cosine) / tile.y};
        };
        const auto colorOf = [&](std::uint32_t index) { return colored ? polygon.vertexColors[index] : math::Vec4{1.0f}; };
        // Whether two points follow each other around the outline: only its sides fade, not the cuts between triangles.
        const auto side = [&](std::uint32_t from, std::uint32_t to) { return (from + 1) % count == to || (to + 1) % count == from; };
        const std::size_t first = world.shapePatches.size();
        for (std::size_t corner = 0; corner + 2 < polygon.triangles.size(); corner += 3)
        {
            const std::uint32_t a = polygon.triangles[corner];
            const std::uint32_t b = polygon.triangles[corner + 1];
            const std::uint32_t c = polygon.triangles[corner + 2];
            unsigned faded = 0;
            if (polygon.antialiased)
            {
                faded = (side(a, b) ? render::patchFirstEdge : 0U) | (side(b, c) ? render::patchSecondEdge : 0U) |
                        (side(c, a) ? render::patchDiagonal : 0U);
            }
            world.shapePatches.push_back({.points = {polygon.points[a], polygon.points[b], polygon.points[c], polygon.points[c]},
                                          .uvs = {uvOf(a), uvOf(b), uvOf(c)},
                                          .colors = {colorOf(a), colorOf(b), colorOf(c)},
                                          .fadedEdges = static_cast<std::uint8_t>(faded)});
        }
        static_cast<void>(add(entity, transform, polygon, texture, first));
    }
}

void sortByHeight(scene::Scene& scene, render::RenderWorld& world)
{
    const auto sorters = scene.view<scene::YSort>();
    if (sorters.begin() == sorters.end())
    {
        return;
    }
    const auto sorts = [&scene](scene::Entity entity) {
        const scene::YSort* const sorter = scene.tryGet<scene::YSort>(entity);
        return sorter != nullptr && sorter->enabled;
    };
    // A tilemap whose rows sort lends what is under it as a YSort does: the prefabs of its tiles, each in its own place.
    const auto lends = [&](scene::Entity entity) {
        const scene::Tilemap* const tilemap = scene.tryGet<scene::Tilemap>(entity);
        return sorts(entity) || (tilemap != nullptr && tilemap->ySort);
    };
    const auto standing = [&scene](scene::Entity entity) {
        const scene::WorldTransform* const transform = scene.tryGet<scene::WorldTransform>(entity);
        return transform != nullptr ? math::Vec3(transform->matrix[3]) : math::Vec3{0.0f};
    };
    std::unordered_map<std::uint32_t, render::RenderYSort> places;
    std::vector<scene::Entity> chain;
    const auto placeOf = [&](std::uint32_t objectId) {
        if (objectId == 0)
        {
            return render::RenderYSort{};
        }
        const auto [found, added] = places.try_emplace(objectId);
        const scene::Entity drawn = added ? scene.entityAtIndex(objectId - 1) : scene::Entity{};
        if (!drawn.isValid())
        {
            return found->second;
        }
        chain.clear();
        for (scene::Entity at = drawn; at.isValid(); at = scene.parent(at))
        {
            chain.push_back(at);
        }
        // From the root down to the first that sorts, then through those that sort below it, to the one that counts as one.
        std::size_t at = chain.size();
        while (at > 0 && !sorts(chain[at - 1]))
        {
            --at;
        }
        if (at == 0)
        {
            return found->second;
        }
        const scene::Entity group = chain[at - 1];
        while (at > 1 && lends(chain[at - 1]))
        {
            --at;
        }
        const scene::Entity block = chain[at - 1];
        found->second = {.group = group.index + 1,
                         .order = scene.get<scene::YSort>(group).order,
                         .center = standing(group),
                         .y = standing(block).y,
                         .block = block.index + 1};
        return found->second;
    };
    for (render::RenderSprite& sprite : world.sprites)
    {
        sprite.ySort = placeOf(sprite.objectId);
    }
    for (render::RenderTilemap& tilemap : world.tilemaps)
    {
        tilemap.ySort = placeOf(tilemap.objectId);
    }
    for (render::RenderShape& shape : world.shapes)
    {
        shape.ySort = placeOf(shape.objectId);
    }
}

std::vector<std::pair<math::IVec2, math::IVec2>> tileOccluderOutline(const scene::TileGrid& grid, const asset::TilesetData& tileset)
{
    std::set<std::pair<std::int32_t, std::int32_t>> occluding;
    for (const scene::TileCell& cell : grid.cells())
    {
        const asset::TileData* const tile = tileset.find(scene::tileIdOf(cell.value));
        if (tile != nullptr && tile->occluder)
        {
            occluding.insert({cell.cell.x, cell.cell.y});
        }
    }
    // The sides facing out, by the line they lie on, from where they start along it.
    std::map<std::int32_t, std::vector<std::int32_t>> rows;
    std::map<std::int32_t, std::vector<std::int32_t>> columns;
    for (const auto& [x, y] : occluding)
    {
        if (!occluding.contains({x, y - 1}))
        {
            rows[y].push_back(x);
        }
        if (!occluding.contains({x, y + 1}))
        {
            rows[y + 1].push_back(x);
        }
        if (!occluding.contains({x - 1, y}))
        {
            columns[x].push_back(y);
        }
        if (!occluding.contains({x + 1, y}))
        {
            columns[x + 1].push_back(y);
        }
    }
    std::vector<std::pair<math::IVec2, math::IVec2>> outline;
    const auto join = [&](std::map<std::int32_t, std::vector<std::int32_t>>& lines, bool horizontal) {
        for (auto& [line, starts] : lines)
        {
            std::ranges::sort(starts);
            for (std::size_t index = 0; index < starts.size();)
            {
                std::size_t end = index + 1;
                while (end < starts.size() && starts[end] <= starts[end - 1] + 1)
                {
                    ++end;
                }
                const std::int32_t from = starts[index];
                const std::int32_t to = starts[end - 1] + 1;
                outline.emplace_back(horizontal ? math::IVec2{from, line} : math::IVec2{line, from},
                                     horizontal ? math::IVec2{to, line} : math::IVec2{line, to});
                index = end;
            }
        }
    };
    join(rows, true);
    join(columns, false);
    return outline;
}

std::vector<std::pair<math::Vec2, math::Vec2>> tileOccluders(const scene::TileGrid& grid, const asset::TilesetData& tileset)
{
    std::vector<std::pair<math::Vec2, math::Vec2>> sides;
    if (tileset.grid.shape == asset::TileShape::Square)
    {
        for (const auto& [from, to] : tileOccluderOutline(grid, tileset))
        {
            sides.emplace_back(math::Vec2(from), math::Vec2(to));
        }
        return sides;
    }
    const auto occludes = [&](math::IVec2 cell) {
        const std::uint32_t value = grid.at(cell);
        const asset::TileData* const tile = value != 0 ? tileset.find(scene::tileIdOf(value)) : nullptr;
        return tile != nullptr && tile->occluder;
    };
    for (const scene::TileCell& cell : grid.cells())
    {
        if (!occludes(cell.cell))
        {
            continue;
        }
        for (std::size_t index = 0; index < asset::tileNeighborCount; ++index)
        {
            const auto way = static_cast<asset::TileNeighbor>(index);
            const std::optional<math::IVec2> across = tileset.grid.isSide(way) ? tileset.grid.neighborOf(cell.cell, way) : std::nullopt;
            if (across && !occludes(*across))
            {
                const auto [from, to] = tileset.grid.sideOf(way);
                const math::Vec2 middle = tileset.grid.middleOf(cell.cell);
                sides.emplace_back(middle + from, middle + to);
            }
        }
    }
    return sides;
}

void extractLights2D(scene::Scene& scene, AssetManager& assets, render::RenderWorld& world)
{
    TilemapCache cache;
    extractLights2D(scene, assets, world, cache);
}

void extractLights2D(scene::Scene& scene, AssetManager& assets, render::RenderWorld& world, TilemapCache& cache)
{
    bool tinted = false;
    for ([[maybe_unused]] auto [entity, modulate] : scene.view<scene::CanvasModulate>())
    {
        if (!std::exchange(tinted, true))
        {
            world.canvasModulate = math::max(modulate.color, math::Vec3{0.0f});
        }
    }
    bool shadows = false;
    for ([[maybe_unused]] auto [entity, transform, light] : scene.view<scene::WorldTransform, scene::PointLight2D>())
    {
        world.lights2D.push_back({
            .position = math::Vec2(transform.matrix[3]),
            .color = math::max(light.color, math::Vec3{0.0f}) * std::max(light.energy, 0.0f),
            .radius = light.radius,
            .falloff = light.falloff,
            .height = light.height,
            .itemMask = light.itemMask,
            .shadows = light.shadows,
            .shadowMask = light.shadowMask,
            .shadowSoftness = light.shadowSoftness,
        });
        shadows = shadows || light.shadows;
    }
    for ([[maybe_unused]] auto [entity, transform, light] : scene.view<scene::WorldTransform, scene::DirectionalLight2D>())
    {
        // Down the Y axis of its entity, in the plane.
        const math::Vec2 down = math::Vec2(math::Mat3(transform.matrix) * math::Vec3{0.0f, -1.0f, 0.0f});
        world.lights2D.push_back({
            .directional = true,
            .direction = math::length(down) > 1e-6f ? math::normalize(down) : math::Vec2{0.0f, -1.0f},
            .color = math::max(light.color, math::Vec3{0.0f}) * std::max(light.energy, 0.0f),
            .height = light.height,
            .itemMask = light.itemMask,
            .shadows = light.shadows,
            .shadowMask = light.shadowMask,
            .shadowSoftness = light.shadowSoftness,
            .shadowDistance = light.shadowDistance,
        });
        shadows = shadows || light.shadows;
    }
    if (!shadows)
    {
        return;
    }
    for ([[maybe_unused]] auto [entity, transform, occluder] : scene.view<scene::WorldTransform, scene::LightOccluder2D>())
    {
        const std::vector<math::Vec2>& points = occluder.points;
        const auto at = [&](std::size_t index) { return math::Vec2(transform.matrix * math::Vec4(points[index], 0.0f, 1.0f)); };
        for (std::size_t index = 0; index + 1 < points.size(); ++index)
        {
            world.occluders2D.push_back({.from = at(index), .to = at(index + 1), .mask = occluder.mask});
        }
        if (occluder.closed && points.size() > 2)
        {
            world.occluders2D.push_back({.from = at(points.size() - 1), .to = at(0), .mask = occluder.mask});
        }
    }
    for ([[maybe_unused]] auto [entity, transform, tilemap] : scene.view<scene::WorldTransform, scene::Tilemap>())
    {
        const std::shared_ptr<const asset::TilesetData> tileset =
            tilemap.blocks.empty() || !tilemap.tileset.isValid() ? nullptr : assets.tileset(tilemap.tileset);
        if (tileset == nullptr || std::ranges::none_of(tileset->tiles, &asset::TileData::occluder))
        {
            continue;
        }
        // Found again when a cell changes, and kept otherwise.
        KeptTilemap& kept = cache.state().tilemaps[scene::entityKey(entity)];
        std::uint64_t key = mixed(reinterpret_cast<std::uintptr_t>(tileset.get()), tilemap.blocks.size());
        for (const std::string& block : tilemap.blocks)
        {
            key = mixed(key, core::hash64(block));
        }
        if (kept.occluderKey != key)
        {
            kept.occluderKey = key;
            kept.occluders = tileOccluders(scene::TileGrid::read(tilemap), *tileset);
        }
        const auto at = [&](math::Vec2 corner) {
            return math::Vec2(transform.matrix * math::Vec4(corner * tilemap.cellSize, 0.0f, 1.0f));
        };
        for (const auto& [from, to] : kept.occluders)
        {
            world.occluders2D.push_back({.from = at(from), .to = at(to), .mask = tilemap.occluderMask});
        }
    }
}

render::Antialiasing antialiasingOf(scene::Antialiasing camera, bool projectUsesTaa) noexcept
{
    switch (camera)
    {
    case scene::Antialiasing::None:
        return render::Antialiasing::None;
    case scene::Antialiasing::Temporal:
        return render::Antialiasing::Temporal;
    case scene::Antialiasing::Project:
        break;
    }
    return projectUsesTaa ? render::Antialiasing::Temporal : render::Antialiasing::None;
}

void applyProjectRendering(scene::Scene& scene, const asset::RenderingSettings& rendering, render::RenderWorld& world)
{
    for ([[maybe_unused]] const auto [entity, camera] : scene.view<scene::Camera>())
    {
        if (camera.primary)
        {
            world.camera.antialiasing = antialiasingOf(camera.antialiasing, rendering.useTaa);
            break;
        }
    }
    world.camera.fxaa = rendering.screenSpaceAntialiasing == asset::ScreenAntialiasing::Fxaa;
    const auto environments = scene.view<scene::Environment>();
    if (environments.begin() == environments.end() && !world.atmosphere.enabled)
    {
        world.clearColor = math::Vec3(ui::linearFromSrgb(rendering.defaultClearColor));
        // The sky is black: it lights nothing, as Godot's clear colour.
        world.environment.color = math::Vec3{0.0f};
    }
}

void extractScene(scene::Scene& scene, AssetManager& assets, render::RenderWorld& world)
{
    for ([[maybe_unused]] auto [entity, transform, camera] :
         scene.view<scene::WorldTransform, scene::Camera>())
    {
        if (camera.primary)
        {
            world.camera = {
                .view = math::inverse(transform.matrix),
                .projection = static_cast<render::Projection>(camera.projection),
                .verticalFov = camera.verticalFov,
                .orthographicSize = std::max(camera.orthographicSize, 1e-4f),
                .nearPlane = camera.nearPlane,
                .farPlane = std::max(camera.farPlane, camera.nearPlane + 1e-3f),
                .autoExposure = camera.autoExposure,
                .ev100 = camera.ev100,
                .exposureCompensation = camera.exposureCompensation,
                .minEv100 = camera.minEv100,
                .maxEv100 = camera.maxEv100,
                .adaptationSpeed = camera.adaptationSpeed,
                .tonemapper = static_cast<render::Tonemapper>(camera.tonemapper),
                .antialiasing = antialiasingOf(camera.antialiasing, true),
                .ambientOcclusion = camera.ambientOcclusion,
                .ambientOcclusionRadius = camera.ambientOcclusionRadius,
                .screenReflections = camera.screenReflections,
                .screenReflectionSteps = camera.screenReflectionSteps,
                .screenReflectionFadeIn = camera.screenReflectionFadeIn,
                .screenReflectionFadeOut = camera.screenReflectionFadeOut,
                .screenReflectionTolerance = camera.screenReflectionTolerance,
                .bloom = camera.bloom,
                .bloomThreshold = camera.bloomThreshold,
                .vignette = camera.vignette,
                .grain = camera.grain,
                .chromaticAberration = camera.chromaticAberration,
                .colorTable = camera.colorTable.isValid() ? assets.texture(camera.colorTable)
                                                          : render::TextureHandle{},
                .depthOfField = camera.depthOfField ? 1.0f : 0.0f,
                .focusDistance = camera.focusDistance,
                .aperture = camera.aperture,
                .autoFocus = camera.autoFocus,
                .motionBlur = camera.motionBlur,
                .saturation = camera.saturation,
                .contrast = camera.contrast,
                .colorFilter = camera.colorFilter,
                .temperature = camera.temperature,
                .tint = camera.tint,
            };
            break;
        }
    }

    const auto forward = [](const math::Mat4& matrix) {
        const math::Vec3 direction = math::Mat3(matrix) * math::Vec3{0.0f, 0.0f, -1.0f};
        const float length = math::length(direction);
        return length > 0.0f ? direction / length : math::Vec3{0.0f, 0.0f, -1.0f};
    };

    const auto suns = scene.view<scene::WorldTransform, scene::DirectionalLight>();
    if (const auto first = suns.begin(); first != suns.end())
    {
        [[maybe_unused]] const auto [entity, transform, light] = *first;
        world.sun = {
            .direction = forward(transform.matrix),
            .illuminance = light.color * render::colorFromTemperature(light.temperature) * light.illuminance,
            .castShadows = light.castShadows,
            .shadowDistance = light.shadowDistance,
            .angularSize = light.angularSize,
            .followAtmosphere = light.followAtmosphere,
        };
    }

    for ([[maybe_unused]] auto [entity, transform, light] :
         scene.view<scene::WorldTransform, scene::PointLight>())
    {
        world.lights.push_back({
            .type = render::LightType::Point,
            .position = math::Vec3(transform.matrix[3]),
            .intensity = light.color * render::colorFromTemperature(light.temperature) *
                         render::luminousIntensityFromPower(light.intensity),
            .range = light.range,
            .castShadows = light.castShadows,
            .size = light.size,
        });
    }
    for ([[maybe_unused]] auto [entity, transform, light] :
         scene.view<scene::WorldTransform, scene::SpotLight>())
    {
        world.lights.push_back({
            .type = render::LightType::Spot,
            .position = math::Vec3(transform.matrix[3]),
            .direction = forward(transform.matrix),
            .intensity = light.color * render::colorFromTemperature(light.temperature) *
                         render::luminousIntensityFromPower(light.intensity),
            .range = light.range,
            .innerAngle = light.innerAngle,
            .outerAngle = light.outerAngle,
            .castShadows = light.castShadows,
            .size = light.size,
        });
    }
    for ([[maybe_unused]] auto [entity, transform, decal] : scene.view<scene::WorldTransform, scene::Decal>())
    {
        const auto texture = [&assets](asset::AssetId id) {
            return id.isValid() ? assets.texture(id) : render::TextureHandle{};
        };
        world.decals.push_back({
            .transform = transform.matrix,
            .size = decal.size,
            .albedo = texture(decal.albedo),
            .normal = texture(decal.normal),
            .orm = texture(decal.orm),
            .emission = texture(decal.emission),
            .modulate = decal.modulate,
            .albedoMix = decal.albedoMix,
            .emissionEnergy = decal.emissionEnergy,
            .normalFade = decal.normalFade,
            .upperFade = decal.upperFade,
            .lowerFade = decal.lowerFade,
            .fadeBegin = decal.distanceFade ? decal.distanceFadeBegin : 0.0f,
            .fadeLength = decal.distanceFade ? std::max(decal.distanceFadeLength, 0.0f) : 0.0f,
        });
    }

    const auto environments = scene.view<scene::Environment>();
    if (const auto first = environments.begin(); first != environments.end())
    {
        [[maybe_unused]] const auto [entity, environment] = *first;
        world.environment = {
            .sky = assets.texture(environment.sky),
            .color = environment.color,
            .intensity = environment.intensity,
            .rotation = environment.rotation,
            .skyMaterial = environment.skyMaterial.isValid() ? assets.material(environment.skyMaterial) : render::MaterialHandle{},
        };
    }

    const auto atmospheres = scene.view<scene::Atmosphere>();
    if (const auto first = atmospheres.begin(); first != atmospheres.end())
    {
        [[maybe_unused]] const auto [entity, atmosphere] = *first;
        world.atmosphere = {
            .enabled = true,
            .planetRadius = atmosphere.planetRadius,
            .height = atmosphere.height,
            .rayleighScattering = atmosphere.rayleighScattering,
            .rayleighHeight = atmosphere.rayleighHeight,
            .mieScattering = atmosphere.mieScattering,
            .mieAbsorption = atmosphere.mieAbsorption,
            .mieAnisotropy = atmosphere.mieAnisotropy,
            .mieHeight = atmosphere.mieHeight,
            .ozoneAbsorption = atmosphere.ozoneAbsorption,
            .groundAlbedo = atmosphere.groundAlbedo,
            .sunDiskSize = atmosphere.sunDiskSize,
            .sunDiskIntensity = atmosphere.sunDiskIntensity,
            .aerialPerspective = atmosphere.aerialPerspective,
            .intensity = atmosphere.intensity,
        };
    }
    // The volumes, the lowest priority first: the blending goes through them in that order.
    for (auto [entity, terrain] : scene.view<scene::Terrain>())
    {
        AssetManager::LoadedTerrain* const loaded = terrain.data.isValid() ? assets.terrain(terrain.data) : nullptr;
        if (loaded == nullptr || !loaded->textures.heights.isValid())
        {
            continue;
        }
        // Laid from the position of its entity, as Unity's terrains are, whatever its rotation and scale.
        const scene::WorldTransform* const transform = scene.tryGet<scene::WorldTransform>(entity);
        render::RenderTerrain& added = world.terrains.emplace_back();
        added.textures = loaded->textures;
        added.resolution = loaded->maps.resolution;
        added.origin = transform != nullptr ? math::Vec3(transform->matrix[3]) : math::Vec3{0.0f};
        added.size = std::max(terrain.size, 1.0f);
        added.blockHeights = loaded->blockHeights;
        added.blockGrass = loaded->blockGrass;
        added.version = loaded->version;
        added.layerCount = static_cast<std::uint32_t>(std::min(terrain.layers.size(), added.layers.size()));
        for (std::uint32_t layer = 0; layer < added.layerCount; ++layer)
        {
            added.layers[layer] = terrain.layers[layer].isValid() ? assets.material(terrain.layers[layer]) : render::MaterialHandle{};
        }
        added.textureSize = std::max(terrain.textureSize, 0.01f);
        added.blendSharpness = std::clamp(terrain.blendSharpness, 0.0f, 1.0f);
        added.triplanar = terrain.triplanar;
        added.autoBaseLayer = terrain.autoBaseLayer;
        added.autoSlopeLayer = terrain.autoSlopeLayer;
        added.autoSlope = terrain.autoSlope;
        added.autoHeightLayer = terrain.autoHeightLayer;
        added.autoHeight = terrain.autoHeight;
        added.autoBlend = std::max(terrain.autoBlend, 0.0f);
        added.grassColor = terrain.grassColor;
        added.grassTipColor = terrain.grassTipColor;
        added.grassHeight = std::max(terrain.grassHeight, 0.0f);
        added.grassWidth = std::max(terrain.grassWidth, 0.0f);
        added.grassDensity = std::max(terrain.grassDensity, 0.0f);
        added.grassDistance = std::max(terrain.grassDistance, 0.0f);
        added.windStrength = terrain.windStrength;
        added.windSpeed = terrain.windSpeed;
        added.castShadows = terrain.castShadows;
        added.objectId = entity.index + 1;
    }

    // A global volume needs no place; a box without one stands at the origin.
    for (auto [entity, volume] : scene.view<scene::PostProcessVolume>())
    {
        using render::PostOverride;
        const auto bit = [](bool on, PostOverride what) { return on ? static_cast<std::uint32_t>(what) : 0u; };
        const scene::WorldTransform* const transform = scene.tryGet<scene::WorldTransform>(entity);
        const math::Mat4 matrix = transform != nullptr ? transform->matrix : math::Mat4{1.0f};
        render::RenderPostVolume& added = world.postVolumes.emplace_back();
        added.worldToBox = math::inverse(matrix);
        added.halfSize = math::max(volume.size, math::Vec3{0.0f}) * 0.5f;
        added.scale = math::length(math::Vec3(matrix[0]));
        added.global = volume.global;
        added.blendDistance = std::max(volume.blendDistance, 0.0f);
        added.weight = std::clamp(volume.weight, 0.0f, 1.0f);
        added.priority = volume.priority;
        added.overrides = bit(volume.overrideExposure, PostOverride::Exposure) | bit(volume.overrideBloom, PostOverride::Bloom) |
                          bit(volume.overrideVignette, PostOverride::Vignette) | bit(volume.overrideGrain, PostOverride::Grain) |
                          bit(volume.overrideChromaticAberration, PostOverride::ChromaticAberration) |
                          bit(volume.overrideAmbientOcclusion, PostOverride::AmbientOcclusion) |
                          bit(volume.overrideScreenReflections, PostOverride::ScreenReflections) |
                          bit(volume.overrideDepthOfField, PostOverride::DepthOfField) | bit(volume.overrideMotionBlur, PostOverride::MotionBlur) |
                          bit(volume.overrideSaturation, PostOverride::Saturation) | bit(volume.overrideContrast, PostOverride::Contrast) |
                          bit(volume.overrideColorFilter, PostOverride::ColorFilter) |
                          bit(volume.overrideWhiteBalance, PostOverride::WhiteBalance);
        render::RenderCamera& settings = added.settings;
        settings.exposureCompensation = volume.exposureCompensation;
        settings.bloom = volume.bloom;
        settings.bloomThreshold = volume.bloomThreshold;
        settings.vignette = volume.vignette;
        settings.grain = volume.grain;
        settings.chromaticAberration = volume.chromaticAberration;
        settings.ambientOcclusion = volume.ambientOcclusion;
        settings.screenReflections = volume.screenReflections;
        settings.depthOfField = volume.depthOfField ? 1.0f : 0.0f;
        settings.focusDistance = volume.focusDistance;
        settings.aperture = volume.aperture;
        settings.autoFocus = volume.autoFocus;
        settings.motionBlur = volume.motionBlur;
        settings.saturation = volume.saturation;
        settings.contrast = volume.contrast;
        settings.colorFilter = volume.colorFilter;
        settings.temperature = volume.temperature;
        settings.tint = volume.tint;
    }
    std::ranges::stable_sort(world.postVolumes, {}, &render::RenderPostVolume::priority);

    const auto fogs = scene.view<scene::Fog>();
    if (const auto first = fogs.begin(); first != fogs.end())
    {
        [[maybe_unused]] const auto [entity, fog] = *first;
        world.fog = {
            .enabled = true,
            .color = fog.color,
            .density = fog.density,
            .height = fog.height,
            .falloff = fog.falloff,
            .startDistance = fog.startDistance,
            .maxOpacity = fog.maxOpacity,
            .sunScattering = fog.sunScattering,
            .sunAnisotropy = fog.sunAnisotropy,
            .skyBlend = fog.skyBlend,
        };
    }

    const auto globalIlluminations = scene.view<scene::GlobalIllumination>();
    if (const auto first = globalIlluminations.begin(); first != globalIlluminations.end())
    {
        [[maybe_unused]] const auto [entity, lit] = *first;
        world.globalIllumination = {
            .enabled = true,
            .cellSize = std::clamp(lit.cellSize, 0.02f, 10.0f),
            .cascades = static_cast<std::uint32_t>(std::clamp(lit.cascades, 1, 6)),
            .energy = std::max(lit.energy, 0.0f),
            .bounceFeedback = std::clamp(lit.bounceFeedback, 0.0f, 1.0f),
            .readSkyLight = lit.readSkyLight,
            .normalBias = std::clamp(lit.normalBias, 0.0f, 4.0f),
            .rayGroups = lit.quality == scene::GlobalIlluminationQuality::Low      ? 1u
                         : lit.quality == scene::GlobalIlluminationQuality::Medium ? 2u
                                                                                  : 4u,
        };
    }

    const auto volumetricFogs = scene.view<scene::VolumetricFog>();
    if (const auto first = volumetricFogs.begin(); first != volumetricFogs.end())
    {
        [[maybe_unused]] const auto [entity, fog] = *first;
        world.volumetricFog = {
            .enabled = true,
            .density = std::max(fog.density, 0.0f),
            .albedo = fog.albedo,
            .emission = fog.emission * fog.emissionEnergy,
            .anisotropy = std::clamp(fog.anisotropy, -0.95f, 0.95f),
            .length = std::max(fog.length, 1.0f),
            .detailSpread = std::max(fog.detailSpread, 0.1f),
            .ambientInject = std::max(fog.ambientInject, 0.0f),
            .skyAffect = std::clamp(fog.skyAffect, 0.0f, 1.0f),
            .temporalAmount = fog.temporalReprojection ? std::clamp(fog.temporalAmount, 0.0f, 0.99f) : 0.0f,
        };
        for ([[maybe_unused]] auto [volumeEntity, transform, volume] : scene.view<scene::WorldTransform, scene::FogVolume>())
        {
            world.fogVolumes.push_back({
                .shape = static_cast<render::FogVolumeShape>(volume.shape),
                .transform = transform.matrix,
                .size = math::max(volume.size, math::Vec3{0.0f}),
                .density = volume.density,
                .albedo = volume.albedo,
                .emission = volume.emission,
                .heightFalloff = std::max(volume.heightFalloff, 0.0f),
                .edgeFade = std::clamp(volume.edgeFade, 0.0f, 1.0f),
            });
        }
    }

    for ([[maybe_unused]] auto [entity, transform, probe] : scene.view<scene::WorldTransform, scene::ReflectionProbe>())
    {
        const render::ReflectionProbeHandle captured = probe.capture.isValid() ? assets.reflectionProbe(probe.capture) : render::ReflectionProbeHandle{};
        if (!captured.isValid())
        {
            continue;
        }
        world.reflectionProbes.push_back({
            .probe = captured,
            .transform = transform.matrix,
            .size = probe.size,
            .captureOffset = probe.captureOffset,
            .blendDistance = probe.blendDistance,
            .intensity = probe.intensity,
            .boxProjection = probe.boxProjection,
        });
    }

    for ([[maybe_unused]] auto [entity, transform, volume] : scene.view<scene::WorldTransform, scene::LightProbeVolume>())
    {
        const render::IrradianceVolumeHandle baked =
            volume.irradiance.isValid() ? assets.irradianceVolume(volume.irradiance) : render::IrradianceVolumeHandle{};
        if (!baked.isValid())
        {
            continue;
        }
        world.irradianceVolumes.push_back({
            .volume = baked,
            .transform = transform.matrix,
            .size = volume.size,
            .blendDistance = volume.blendDistance,
            .intensity = volume.intensity,
        });
    }

    for ([[maybe_unused]] auto [entity, transform, renderer] :
         scene.view<scene::WorldTransform, scene::MeshRenderer>())
    {
        const LoadedMesh* const mesh = assets.mesh(renderer.mesh);
        if (mesh == nullptr)
        {
            continue;
        }
        const render::MaterialHandle override =
            renderer.material.isValid() ? assets.material(renderer.material)
                                        : render::MaterialHandle{};
        const render::MeshHandle shown = mesh->blendShapes.empty() ? mesh->handle
                                                                   : assets.blendedMesh(scene::entityKey(entity), renderer.mesh, renderer.blendShapeNames, renderer.blendShapeWeights);
        for (std::uint32_t submesh = 0; submesh < mesh->submeshMaterials.size(); ++submesh)
        {
            const asset::AssetId material = mesh->submeshMaterials[submesh];
            const bool overridden = override.isValid() || !material.isValid();
            world.meshes.push_back({
                .mesh = shown,
                .submesh = submesh,
                .material = overridden ? override : assets.material(material),
                .transform = transform.matrix,
                .objectId = entity.index + 1,
                .instanceParameters = instanceValues(
                    assets, overridden ? renderer.material : material,
                    renderer.instanceShaderParameters, renderer.instanceShaderValues, world),
                .lodBias = renderer.lodBias,
                .castShadows = renderer.castShadows,
                .globalIllumination = renderer.globalIllumination,
            });
        }
    }

    // The solids, whose materials are those of the shapes each part of them comes from.
    for ([[maybe_unused]] auto [entity, transform, solid] : scene.view<scene::WorldTransform, scene::GeneratedMesh>())
    {
        const LoadedMesh* const mesh = solid.mesh.isValid() ? assets.mesh(solid.mesh) : nullptr;
        if (mesh == nullptr)
        {
            continue;
        }
        for (std::uint32_t submesh = 0; submesh < mesh->submeshMaterials.size(); ++submesh)
        {
            const asset::AssetId material = mesh->submeshMaterials[submesh];
            world.meshes.push_back({
                .mesh = mesh->handle,
                .submesh = submesh,
                .material = material.isValid() ? assets.material(material) : render::MaterialHandle{},
                .transform = transform.matrix,
                .objectId = entity.index + 1,
            });
        }
    }

    for ([[maybe_unused]] auto [entity, transform, renderer] :
         scene.view<scene::WorldTransform, scene::SkinnedMeshRenderer>())
    {
        const LoadedMesh* const mesh = assets.mesh(renderer.mesh);
        const asset::MeshData* const data = mesh != nullptr ? assets.meshData(renderer.mesh) : nullptr;
        if (mesh == nullptr || data == nullptr || data->inverseBind.empty())
        {
            continue;
        }
        // A bone matrix takes a vertex from the bind pose of the mesh to where its bone stands now.
        const auto firstBone = static_cast<std::uint32_t>(world.boneMatrices.size());
        for (std::size_t joint = 0; joint < data->inverseBind.size(); ++joint)
        {
            const scene::Entity bone =
                joint < renderer.bones.size() ? scene.resolve(renderer.bones[joint]) : scene::Entity{};
            const scene::WorldTransform* const boneTransform =
                bone.isValid() ? scene.tryGet<scene::WorldTransform>(bone) : nullptr;
            // A missing bone leaves its vertices where the entity stands.
            world.boneMatrices.push_back(boneTransform != nullptr
                                             ? boneTransform->matrix * data->inverseBind[joint]
                                             : transform.matrix);
        }

        const render::MaterialHandle override =
            renderer.material.isValid() ? assets.material(renderer.material) : render::MaterialHandle{};
        const render::MeshHandle shown = mesh->blendShapes.empty() ? mesh->handle
                                                                   : assets.blendedMesh(scene::entityKey(entity), renderer.mesh, renderer.blendShapeNames, renderer.blendShapeWeights);
        for (std::uint32_t submesh = 0; submesh < mesh->submeshMaterials.size(); ++submesh)
        {
            const asset::AssetId material = mesh->submeshMaterials[submesh];
            const bool overridden = override.isValid() || !material.isValid();
            world.meshes.push_back({
                .mesh = shown,
                .submesh = submesh,
                .material = overridden ? override : assets.material(material),
                // Bones reach the world on their own; vertices without weights follow the entity.
                .transform = transform.matrix,
                .firstBone = firstBone,
                .boneCount = static_cast<std::uint32_t>(data->inverseBind.size()),
                .objectId = entity.index + 1,
                .instanceParameters = instanceValues(
                    assets, overridden ? renderer.material : material,
                    renderer.instanceShaderParameters, renderer.instanceShaderValues, world),
                .lodBias = renderer.lodBias,
                .castShadows = renderer.castShadows,
            });
        }
    }
}

void extractParticles(const particles::ParticleWorld& particles, AssetManager& assets, render::RenderWorld& world)
{
    std::vector<RibbonPoint> ribbon;
    const std::uint32_t trailCapacity = particles::trailPointsPerParticle();
    particles.forEachEmitter([&](const particles::EmitterView& emitter) {
        const scene::ParticleEmitter& settings = *emitter.settings;
        const bool local = settings.space == scene::ParticleSpace::Local;
        const math::Mat3 basis(emitter.transform);
        const auto toWorld = [&](math::Vec3 point) {
            return local ? math::Vec3(emitter.transform * math::Vec4(point, 1.0f)) : point;
        };
        const render::TextureHandle texture =
            settings.texture.isValid() ? assets.texture(settings.texture) : render::TextureHandle{};
        const bool stretched = settings.renderMode == scene::ParticleRenderMode::Stretched;
        render::ParticleDraw draw{
            .first = static_cast<std::uint32_t>(world.particles.size()),
            .count = static_cast<std::uint32_t>(emitter.particles.size()),
            .texture = texture,
            .blend = static_cast<render::ParticleBlend>(settings.blend),
            .facing = static_cast<render::ParticleFacing>(settings.renderMode),
            .sheetColumns = static_cast<std::uint32_t>(std::max(settings.sheetColumns, 1)),
            .sheetRows = static_cast<std::uint32_t>(std::max(settings.sheetRows, 1)),
            .lit = settings.lit,
            .softness = settings.softness,
            .material = settings.material.isValid() ? assets.material(settings.material) : render::MaterialHandle{},
        };
        math::Vec3 low{std::numeric_limits<float>::max()};
        math::Vec3 high{std::numeric_limits<float>::lowest()};
        for (const particles::Particle& particle : emitter.particles)
        {
            const math::Vec3 position = toWorld(particle.position);
            low = math::min(low, position);
            high = math::max(high, position);
            world.particles.push_back({
                .position = position,
                .size = particle.size,
                .color = particle.color,
                .stretch = stretched ? (local ? basis * particle.velocity : particle.velocity) * settings.stretch
                                     : math::Vec3{0.0f},
                .rotation = particle.rotation,
                .frame = particle.frame,
            });
        }
        // Batches are ordered by the middle of what they cover.
        draw.center = (low + high) * 0.5f;
        world.particleDraws.push_back(draw);

        if (!settings.trails || emitter.trailCounts.empty())
        {
            return;
        }
        render::ParticleDraw ribbons = draw;
        ribbons.ribbons = true;
        ribbons.texture = {};
        ribbons.material = {};
        ribbons.first = static_cast<std::uint32_t>(world.trailSegments.size());
        const float life = std::max(settings.trailTime, 0.01f);
        for (const particles::Particle& particle : emitter.particles)
        {
            const std::uint8_t count = particle.trail < emitter.trailCounts.size() ? emitter.trailCounts[particle.trail] : 0;
            if (count == 0)
            {
                continue;
            }
            // From the particle back along the points it left, thinner and fainter with their age.
            const float width = particle.size * settings.trailWidth;
            ribbon.clear();
            ribbon.push_back({.position = toWorld(particle.position), .width = width, .color = particle.color});
            for (std::uint32_t point = 0; point < count; ++point)
            {
                const particles::TrailPoint& left = emitter.trails[particle.trail * trailCapacity + point];
                const float age = std::clamp((emitter.time - left.time) / life, 0.0f, 1.0f);
                if (age >= 1.0f)
                {
                    break;
                }
                ribbon.push_back({.position = toWorld(left.position),
                                  .width = width * (1.0f - age),
                                  .color = math::Vec4(math::Vec3(particle.color), particle.color.a * (1.0f - age))});
            }
            addRibbon(world, ribbon);
        }
        ribbons.count = static_cast<std::uint32_t>(world.trailSegments.size()) - ribbons.first;
        if (ribbons.count > 0)
        {
            world.particleDraws.push_back(ribbons);
        }
    });

    particles.forEachTrail([&](const particles::TrailView& trail) {
        const scene::TrailRenderer& settings = *trail.settings;
        const float life = std::max(settings.time, 0.001f);
        const auto at = [&](float age) {
            const float t = std::clamp(age / life, 0.0f, 1.0f);
            const math::Vec4 color = settings.color + (settings.endColor - settings.color) * t;
            return RibbonPoint{.width = settings.width + (settings.endWidth - settings.width) * t,
                               .color = math::Vec4(math::Vec3(color) * settings.intensity, color.a)};
        };
        ribbon.clear();
        RibbonPoint head = at(0.0f);
        head.position = trail.head;
        ribbon.push_back(head);
        for (const particles::TrailPoint& point : trail.points)
        {
            RibbonPoint next = at(trail.time - point.time);
            next.position = point.position;
            ribbon.push_back(next);
        }
        const auto first = static_cast<std::uint32_t>(world.trailSegments.size());
        addRibbon(world, ribbon);
        const auto count = static_cast<std::uint32_t>(world.trailSegments.size()) - first;
        if (count == 0)
        {
            return;
        }
        world.particleDraws.push_back({
            .ribbons = true,
            .first = first,
            .count = count,
            .texture = settings.texture.isValid() ? assets.texture(settings.texture) : render::TextureHandle{},
            .blend = static_cast<render::ParticleBlend>(settings.blend),
            .lit = settings.lit,
            .softness = settings.softness,
            .center = trail.head,
        });
    });
}

} // namespace devex::runtime
