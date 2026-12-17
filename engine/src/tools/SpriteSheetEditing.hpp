#pragma once

// The sprites of a sheet cut by hand, as the Sprites panel and the inspector edit them: drawn, moved, named, with their own undo,
// and imported once they are applied, as the other import settings are.
#include <devex/core/Export.hpp>

#include <devex/asset/AssetId.hpp>
#include <devex/asset/import/SpriteSlicing.hpp>
#include <devex/asset/import/TextureProcessing.hpp>
#include <devex/math/Math.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace devex::tools::detail {

struct ToolsState;

// What is edited of a sheet, and what undo goes back to.
struct DEVEX_API SpriteCut
{
    // Cut by hand. Otherwise the slices are those that the other modes make, shown until one is changed.
    bool free = false;
    std::vector<asset::SpriteSlice> slices;

    bool operator==(const SpriteCut&) const = default;
};

// The sheet of a texture, kept while it has changes that are not applied, whatever else is selected.
struct DEVEX_API SpriteSheet
{
    asset::AssetId texture;
    // In pixels; zero until it is imported.
    math::Extent2D size;
    // The frames of an Aseprite file are cut in Aseprite: they show, and nothing edits them.
    bool locked = false;
    SpriteCut cut;
    SpriteCut saved;
    // The key of the slice the inspector shows.
    std::string selected;
    std::vector<SpriteCut> undo;
    std::vector<SpriteCut> redo;
    // What the sprites were made from: read again once they are imported again.
    std::uint64_t revision = 0;
    bool read = false;
    // The pixels of the file, for what looks at them, read when they are first needed.
    std::shared_ptr<const asset::Image> pixels;
    std::filesystem::file_time_type pixelsTime{};
    // Why the last action did nothing; empty when it did.
    std::string message;

    [[nodiscard]] bool changed() const noexcept;
    [[nodiscard]] const asset::SpriteSlice* find(std::string_view key) const noexcept;
};

// What the Sprites panel holds: the sheets opened, the one shown, and how it cuts.
struct DEVEX_API SpriteSheetEditor
{
    asset::AssetId shown;
    std::unordered_map<asset::AssetId, SpriteSheet> sheets;
    asset::SpriteCells cells;
    // Drawings closer than this are one sprite.
    std::uint32_t gap = 1;
    bool focused = false;
};

// Whether an asset is an image that may be cut into sprites: a texture with a file of its own, high dynamic range ones left out.
[[nodiscard]] DEVEX_API bool isSpriteSheet(const ToolsState& state, asset::AssetId texture);
// The sheet of a texture, read from its import settings when it has no change of its own; null for what is not one.
[[nodiscard]] DEVEX_API SpriteSheet* spriteSheet(ToolsState& state, asset::AssetId texture);
// The one that is opened already.
[[nodiscard]] DEVEX_API const SpriteSheet* openedSheet(const ToolsState& state, asset::AssetId texture);
// Shows a texture in the Sprites panel, which comes to the front.
DEVEX_API void openSpriteSheet(ToolsState& state, asset::AssetId texture);

// Each is one step of the undo of the sheet, and makes it cut by hand.

// Keeps what the sheet is, before a change that lasts: a drag, a number that is dragged.
DEVEX_API void beginSheetEdit(SpriteSheet& sheet);
// Drops the step when nothing changed since.
DEVEX_API void endSheetEdit(SpriteSheet& sheet);
// Adds a sprite, or none when its rectangle has no pixel of the sheet; it is selected.
DEVEX_API bool addSlice(const ToolsState& state, SpriteSheet& sheet, const asset::PixelRect& rect);
DEVEX_API void removeSlice(SpriteSheet& sheet, std::string_view key);
// Another slice keeps its name: the new one then takes a number.
DEVEX_API void renameSlice(SpriteSheet& sheet, std::string_view key, std::string_view name);
// Cuts the whole sheet again. A new rectangle over a sprite there already keeps its name, its pivot and its identifier.
DEVEX_API void replaceSlices(const ToolsState& state, SpriteSheet& sheet, std::span<const asset::PixelRect> rects);
// Cells of the same size, or the drawings that clear pixels part. Returns how many sprites it made; the message says why none.
DEVEX_API std::size_t cutSheetByCells(ToolsState& state, SpriteSheet& sheet, const asset::SpriteCells& cells);
DEVEX_API std::size_t cutSheetByDrawings(ToolsState& state, SpriteSheet& sheet, std::uint32_t gap);
// The slice no larger than its visible pixels.
DEVEX_API bool trimSlice(ToolsState& state, SpriteSheet& sheet, std::string_view key);
// Starts to cut by hand from the sprites the sheet has.
DEVEX_API void cutByHand(SpriteSheet& sheet);
DEVEX_API void undoSheet(SpriteSheet& sheet);
DEVEX_API void redoSheet(SpriteSheet& sheet);
// Back to what is imported.
DEVEX_API void revertSheet(SpriteSheet& sheet);
// Writes the slices in the import settings of the texture, which imports again.
DEVEX_API bool applySheet(ToolsState& state, SpriteSheet& sheet);

// A rectangle kept inside the sheet: moved back in, and cut when it is larger.
[[nodiscard]] DEVEX_API asset::PixelRect moveInside(const asset::PixelRect& rect, std::int64_t x, std::int64_t y, math::Extent2D size);
// The rectangle between two pixels of the sheet, whichever comes first, one pixel large at least.
[[nodiscard]] DEVEX_API asset::PixelRect rectBetween(math::Vec2 first, math::Vec2 second, math::Extent2D size);

} // namespace devex::tools::detail
