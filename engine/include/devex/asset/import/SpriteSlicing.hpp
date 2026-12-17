#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/import/TextureProcessing.hpp>
#include <devex/core/Error.hpp>
#include <devex/math/Math.hpp>
#include <devex/serialization/Text.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

// The sprites of a sheet cut by hand: the rectangles the editor draws, as the import settings of the texture keep them, and
// what finds them in its pixels.
namespace devex::asset {

// Pixels of an image, from its top-left corner.
struct DEVEX_API PixelRect
{
    std::uint32_t x = 0;
    std::uint32_t y = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;

    bool operator==(const PixelRect&) const = default;
};

struct DEVEX_API SpriteSlice
{
    // Names its sprite across imports, which keeps its identifier when it is moved or renamed. The cells of a grid have their
    // number: a sheet cut by hand after a grid keeps the sprites the scenes show.
    std::string key;
    std::string name;
    PixelRect rect;
    // Those of the texture when it has none of its own.
    std::optional<math::Vec2> pivot;
    std::optional<math::Vec4> border;

    bool operator==(const SpriteSlice&) const = default;
};

// The slices as the .dvxmeta writes them, with the pivot then the border of those that have their own:
//
//     slices = list(slice("0", "Sword", vec4(0, 0, 16, 32)), slice("1", "Shield", vec4(16, 0, 24, 24), vec2(0.5, 0)))
[[nodiscard]] DEVEX_API core::Result<std::vector<SpriteSlice>> readSpriteSlices(const serialization::TextValue& value);
[[nodiscard]] DEVEX_API serialization::TextValue writeSpriteSlices(std::span<const SpriteSlice> slices);

// The smallest rectangle of the visible pixels of a part of an image; none when it has no visible pixel.
[[nodiscard]] DEVEX_API std::optional<PixelRect> visiblePixels(const Image& image, const PixelRect& within);

// Cells of the same size, from a corner of the sheet, with a gap between them.
struct DEVEX_API SpriteCells
{
    std::uint32_t width = 16;
    std::uint32_t height = 16;
    std::uint32_t offsetX = 0;
    std::uint32_t offsetY = 0;
    std::uint32_t gapX = 0;
    std::uint32_t gapY = 0;

    bool operator==(const SpriteCells&) const = default;
};

// The whole cells that have a visible pixel, row by row.
[[nodiscard]] DEVEX_API std::vector<PixelRect> cutCells(const Image& image, const SpriteCells& cells);
// The drawings of a sheet that clear pixels part, row by row. Those closer than `gap` pixels are one: the parts of a character
// that do not touch.
[[nodiscard]] DEVEX_API std::vector<PixelRect> findSprites(const Image& image, std::uint32_t gap = 1);

// The pixels of a sheet, as its import cuts them: an image file, or the first frame of an Aseprite file.
[[nodiscard]] DEVEX_API core::Result<Image> readSheet(const std::filesystem::path& file, bool hiddenLayers = false);

} // namespace devex::asset
