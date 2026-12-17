#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/SpriteData.hpp>
#include <devex/asset/TilesetData.hpp>
#include <devex/math/Math.hpp>

#include <functional>
#include <memory>
#include <span>
#include <vector>

namespace devex::tools::detail
{

struct TileAtlasRegion
{
    std::uint32_t tile = 0;
    asset::AssetId sprite;
    math::Vec2 min{0};
    math::Vec2 max{0};
};

// Original texture coordinates, including gaps and tiles that were left out of the tileset.
struct DEVEX_API TileAtlasSource
{
    asset::AssetId texture;
    math::Vec2 pixels{0};
    std::vector<TileAtlasRegion> regions;

    // Half-open rectangles: a shared edge belongs to the tile on its right or below it.
    [[nodiscard]] std::uint32_t tileAt(math::Vec2 pixel) const noexcept;
    // All of those there, the smallest first: tiles may share a place, with other data.
    [[nodiscard]] std::vector<std::uint32_t> tilesAt(math::Vec2 pixel) const;
    // Those a rectangle between two corners touches.
    [[nodiscard]] std::vector<std::uint32_t> tilesWithin(math::Vec2 from, math::Vec2 to) const;
};

using PaletteSpriteSource = std::function<std::shared_ptr<const asset::SpriteData>(asset::AssetId)>;
[[nodiscard]] DEVEX_API std::vector<TileAtlasSource>
makeTileAtlases(std::span<const asset::TileData> tiles, const PaletteSpriteSource& sprites);

// A pixel-accurate view of an atlas. Zoom keeps the pixel under the pointer still; panning is
// bounded so the image cannot be lost outside the panel.
struct DEVEX_API TileAtlasView
{
    math::Vec2 pixels{1};
    math::Vec2 viewport{1};
    math::Vec2 offset{0};
    float scale = 1;
    bool fitted = true;

    void fit() noexcept;
    void resize(math::Vec2 size) noexcept;
    void zoom(float factor, math::Vec2 at) noexcept;
    void pan(math::Vec2 delta) noexcept;
    [[nodiscard]] math::Vec2 pixelAt(math::Vec2 at) const noexcept;

  private:
    void clamp() noexcept;
};

// The tiles of an image as a brush, each where the image has it: the columns and the rows of their places, without the gaps between.
[[nodiscard]] DEVEX_API asset::TileStamp stampFromAtlas(const TileAtlasSource& source, std::span<const std::uint32_t> tiles);

} // namespace devex::tools::detail
