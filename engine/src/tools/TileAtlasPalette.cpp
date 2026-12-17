#include "TileAtlasPalette.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace devex::tools::detail
{
namespace
{

float fitScale(const TileAtlasView& view) noexcept
{
    return std::min(view.viewport.x / std::max(view.pixels.x, 1.0f),
                    view.viewport.y / std::max(view.pixels.y, 1.0f)) *
           0.95f;
}

} // namespace

std::uint32_t TileAtlasSource::tileAt(math::Vec2 pixel) const noexcept
{
    if (!texture.isValid())
        return 0;
    std::uint32_t result = 0;
    float smallest = std::numeric_limits<float>::max();
    for (const auto& region : regions)
    {
        const auto size = region.max - region.min;
        const float area = size.x * size.y;
        if (pixel.x >= region.min.x && pixel.y >= region.min.y && pixel.x < region.max.x &&
            pixel.y < region.max.y && area < smallest)
        {
            result = region.tile;
            smallest = area;
        }
    }
    return result;
}

std::vector<std::uint32_t> TileAtlasSource::tilesAt(math::Vec2 pixel) const
{
    std::vector<const TileAtlasRegion*> there;
    for (const TileAtlasRegion& region : regions)
    {
        if (texture.isValid() && pixel.x >= region.min.x && pixel.y >= region.min.y && pixel.x < region.max.x && pixel.y < region.max.y)
        {
            there.push_back(&region);
        }
    }
    std::ranges::stable_sort(there, {}, [](const TileAtlasRegion* region) { return (region->max.x - region->min.x) * (region->max.y - region->min.y); });
    std::vector<std::uint32_t> tiles;
    for (const TileAtlasRegion* const region : there)
    {
        tiles.push_back(region->tile);
    }
    return tiles;
}

std::vector<std::uint32_t> TileAtlasSource::tilesWithin(math::Vec2 from, math::Vec2 to) const
{
    const math::Vec2 low = math::min(from, to);
    const math::Vec2 high = math::max(from, to);
    std::vector<std::uint32_t> tiles;
    for (const TileAtlasRegion& region : regions)
    {
        if (texture.isValid() && region.max.x > low.x && region.max.y > low.y && region.min.x < high.x && region.min.y < high.y)
        {
            tiles.push_back(region.tile);
        }
    }
    return tiles;
}

std::vector<TileAtlasSource> makeTileAtlases(std::span<const asset::TileData> tiles,
                                             const PaletteSpriteSource& sprites)
{
    std::vector<TileAtlasSource> sources;
    for (const auto& tile : tiles)
    {
        const auto spriteId = tile.sprite.isValid() ? tile.sprite : tile.spriteAt(0);
        const auto sprite = sprites && spriteId.isValid() ? sprites(spriteId) : nullptr;
        const bool valid = sprite && sprite->texture.isValid() && sprite->width > 0 &&
                           sprite->height > 0 && sprite->textureWidth > 0 &&
                           sprite->textureHeight > 0 && sprite->x < sprite->textureWidth &&
                           sprite->y < sprite->textureHeight &&
                           sprite->width <= sprite->textureWidth - sprite->x &&
                           sprite->height <= sprite->textureHeight - sprite->y;
        const auto texture = valid ? sprite->texture : asset::AssetId{};
        auto found = std::ranges::find(sources, texture, &TileAtlasSource::texture);
        if (found == sources.end())
        {
            sources.push_back({.texture = texture});
            found = sources.end() - 1;
        }
        TileAtlasRegion region{.tile = tile.id, .sprite = spriteId};
        if (valid)
        {
            region.min = {sprite->x, sprite->y};
            region.max = region.min + math::Vec2{sprite->width, sprite->height};
            found->pixels =
                math::max(found->pixels, math::Vec2{sprite->textureWidth, sprite->textureHeight});
        }
        found->regions.push_back(region);
    }
    return sources;
}

void TileAtlasView::clamp() noexcept
{
    const auto size = pixels * scale;
    for (int axis = 0; axis < 2; ++axis)
        offset[axis] = size[axis] <= viewport[axis]
                           ? (viewport[axis] - size[axis]) * 0.5f
                           : std::clamp(offset[axis], viewport[axis] - size[axis], 0.0f);
}

void TileAtlasView::fit() noexcept
{
    scale = fitScale(*this);
    offset = (viewport - pixels * scale) * 0.5f;
    fitted = true;
}

void TileAtlasView::resize(math::Vec2 size) noexcept
{
    viewport = math::max(size, math::Vec2{1});
    if (fitted)
        fit();
    else
        clamp();
}

void TileAtlasView::zoom(float factor, math::Vec2 at) noexcept
{
    const auto pixel = pixelAt(at);
    scale = std::clamp(scale * factor, fitScale(*this) * 0.25f, std::max(32.0f, fitScale(*this)));
    offset = at - pixel * scale;
    fitted = false;
    clamp();
}

void TileAtlasView::pan(math::Vec2 delta) noexcept
{
    offset += delta;
    fitted = false;
    clamp();
}

math::Vec2 TileAtlasView::pixelAt(math::Vec2 at) const noexcept { return (at - offset) / scale; }

asset::TileStamp stampFromAtlas(const TileAtlasSource& source, std::span<const std::uint32_t> tiles)
{
    std::vector<const TileAtlasRegion*> chosen;
    for (const TileAtlasRegion& region : source.regions)
    {
        // Of the tiles that share a place, the first.
        if (std::ranges::find(tiles, region.tile) != tiles.end() &&
            std::ranges::none_of(chosen, [&region](const TileAtlasRegion* other) { return other->min == region.min; }))
        {
            chosen.push_back(&region);
        }
    }
    // Where the first column or row is, and how far the next one is: as the nearest two places of the image that do not overlap, gap
    // included, or a part of it when columns are left out between them.
    const auto places = [&](int axis) {
        float from = std::numeric_limits<float>::max();
        float size = std::numeric_limits<float>::max();
        for (const TileAtlasRegion* const region : chosen)
        {
            from = std::min(from, region->min[axis]);
            size = std::min(size, std::max(region->max[axis] - region->min[axis], 1.0f));
        }
        std::vector<float> starts;
        for (const TileAtlasRegion& region : source.regions)
        {
            starts.push_back(region.min[axis]);
        }
        std::ranges::sort(starts);
        float apart = std::numeric_limits<float>::max();
        for (std::size_t index = 1; index < starts.size(); ++index)
        {
            if (const float step = starts[index] - starts[index - 1]; step >= size)
            {
                apart = std::min(apart, step);
            }
        }
        return std::pair(from, apart == std::numeric_limits<float>::max() ? size : apart / std::round(apart / size));
    };
    asset::TileStamp stamp;
    if (chosen.empty())
    {
        return stamp;
    }
    const auto [left, across] = places(0);
    const auto [top, down] = places(1);
    for (const TileAtlasRegion* const region : chosen)
    {
        // Images go down, maps go up.
        math::IVec2 cell{static_cast<std::int32_t>(std::lround((region->min.x - left) / across)),
                         -static_cast<std::int32_t>(std::lround((region->min.y - top) / down))};
        // Drawings cut by hand may stand closer than a cell: each still gets its own.
        while (std::ranges::any_of(stamp.cells, [cell](const auto& taken) { return taken.first == cell; }))
        {
            ++cell.x;
        }
        stamp.cells.emplace_back(cell, region->tile);
    }
    return stamp;
}

} // namespace devex::tools::detail
