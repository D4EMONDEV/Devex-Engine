#include "SpriteSheetEditing.hpp"

#include "EditorLanguage.hpp"
#include "ToolsState.hpp"

#include <devex/asset/SpriteData.hpp>
#include <devex/asset/import/AssetDatabase.hpp>
#include <devex/core/File.hpp>
#include <devex/core/Log.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace devex::tools::detail {
namespace {

using asset::PixelRect;
using asset::SpriteSlice;

constexpr std::size_t undoSteps = 64;

[[nodiscard]] std::string textOption(const ToolsState& state, asset::AssetId texture, std::string_view key, std::string_view fallback)
{
    const std::optional<serialization::TextValue> value = state.database->importOption(texture, key);
    const std::string* const text = value ? serialization::asString(*value) : nullptr;
    return text != nullptr ? *text : std::string(fallback);
}

[[nodiscard]] bool isAseprite(const asset::SourceFile& source)
{
    return source.path.ends_with(".aseprite") || source.path.ends_with(".ase");
}

// The slices the import settings give, or those of the sprites that the other modes made.
[[nodiscard]] SpriteCut readCut(const ToolsState& state, const asset::SourceFile& source, asset::AssetId texture)
{
    SpriteCut cut;
    cut.free = textOption(state, texture, "sprite_mode", isAseprite(source) ? "frames" : "none") == "free";
    if (cut.free)
    {
        if (const std::optional<serialization::TextValue> written = state.database->importOption(texture, "slices"))
        {
            if (core::Result<std::vector<SpriteSlice>> slices = asset::readSpriteSlices(*written))
            {
                cut.slices = std::move(*slices);
            }
        }
        return cut;
    }
    const std::vector<asset::MetaSubAsset> entries = state.database->subAssets(texture);
    for (const asset::AssetId id : source.assets)
    {
        const asset::AssetInfo* const info = state.database->find(id);
        const auto entry = std::ranges::find(entries, id, &asset::MetaSubAsset::id);
        const std::shared_ptr<const asset::SpriteData> sprite =
            info != nullptr && info->type == asset::AssetType::Sprite && state.sprites ? state.sprites(id) : nullptr;
        if (sprite != nullptr && entry != entries.end())
        {
            cut.slices.push_back({.key = entry->key,
                                  .name = info->name,
                                  .rect = {.x = sprite->x, .y = sprite->y, .width = sprite->width, .height = sprite->height},
                                  .pivot = std::nullopt,
                                  .border = std::nullopt});
        }
    }
    return cut;
}

// The pixels of the file, read again when it changed; null, with a message, when it cannot be read.
[[nodiscard]] std::shared_ptr<const asset::Image> pixelsOf(const ToolsState& state, SpriteSheet& sheet)
{
    const std::optional<asset::SourceFile> source = state.database != nullptr ? state.database->sourceOf(sheet.texture) : std::nullopt;
    const std::optional<std::filesystem::path> file = source ? state.database->project().absolutePath(source->path) : std::nullopt;
    if (!file)
    {
        return nullptr;
    }
    const std::filesystem::file_time_type time = core::lastWriteTime(*file);
    if (sheet.pixels == nullptr || sheet.pixelsTime != time)
    {
        const std::optional<serialization::TextValue> hidden = state.database->importOption(sheet.texture, "hidden_layers");
        core::Result<asset::Image> image = asset::readSheet(*file, hidden && serialization::asBool(*hidden).value_or(false));
        if (!image)
        {
            sheet.message = editorFormat("The image cannot be read: {}", image.error());
            return nullptr;
        }
        sheet.pixels = std::make_shared<const asset::Image>(std::move(*image));
        sheet.pixelsTime = time;
    }
    return sheet.pixels;
}

[[nodiscard]] SpriteSlice* findSlice(SpriteSheet& sheet, std::string_view key) noexcept
{
    const auto found = std::ranges::find(sheet.cut.slices, key, &SpriteSlice::key);
    return found != sheet.cut.slices.end() ? &*found : nullptr;
}

// A key no sprite of the texture has had: one that comes back would show where a sprite that is gone did. The first number free
// from the one given.
[[nodiscard]] std::string freeKey(const ToolsState& state, const SpriteSheet& sheet, std::span<const SpriteSlice> slices, std::size_t from)
{
    const std::vector<asset::MetaSubAsset> entries =
        state.database != nullptr ? state.database->subAssets(sheet.texture) : std::vector<asset::MetaSubAsset>{};
    for (std::size_t number = from;; ++number)
    {
        std::string key = std::to_string(number);
        const auto has = [&](std::span<const SpriteSlice> taken) { return std::ranges::find(taken, key, &SpriteSlice::key) != taken.end(); };
        const bool known = std::ranges::any_of(
            entries, [&](const asset::MetaSubAsset& entry) { return entry.type == asset::AssetType::Sprite && entry.key == key; });
        if (!has(slices) && !has(sheet.saved.slices) && !has(sheet.cut.slices) && !known)
        {
            return key;
        }
    }
}

// The name, or the name followed by a number when another slice has it.
[[nodiscard]] std::string freeName(std::span<const SpriteSlice> slices, std::string_view name, std::string_view except = {})
{
    std::string free(name);
    const auto taken = [&] {
        return std::ranges::any_of(slices, [&](const SpriteSlice& slice) { return slice.key != except && slice.name == free; });
    };
    for (int number = 2; taken(); ++number)
    {
        free = std::format("{} {}", name, number);
    }
    return free;
}

// The name a new sprite takes: the one of the texture and the first number free, as the cells of a grid have.
[[nodiscard]] std::string newName(const ToolsState& state, const SpriteSheet& sheet, std::span<const SpriteSlice> slices, std::size_t from)
{
    const asset::AssetInfo* const info = state.database != nullptr ? state.database->find(sheet.texture) : nullptr;
    const std::string base = info != nullptr ? info->name : std::string("sprite");
    for (std::size_t number = from;; ++number)
    {
        std::string name = std::format("{}_{}", base, number);
        if (std::ranges::find(slices, name, &SpriteSlice::name) == slices.end())
        {
            return name;
        }
    }
}

// How much of what either covers both cover, from 0 to 1.
[[nodiscard]] float overlap(const PixelRect& first, const PixelRect& second) noexcept
{
    const auto shared = [](std::uint32_t a, std::uint32_t aSize, std::uint32_t b, std::uint32_t bSize) {
        const std::uint32_t low = std::max(a, b);
        const std::uint32_t high = std::min(a + aSize, b + bSize);
        return high > low ? static_cast<float>(high - low) : 0.0f;
    };
    const float both = shared(first.x, first.width, second.x, second.width) * shared(first.y, first.height, second.y, second.height);
    const float all = static_cast<float>(first.width) * static_cast<float>(first.height) +
                      static_cast<float>(second.width) * static_cast<float>(second.height) - both;
    return all > 0.0f ? both / all : 0.0f;
}

} // namespace

bool SpriteSheet::changed() const noexcept
{
    return cut != saved;
}

const SpriteSlice* SpriteSheet::find(std::string_view key) const noexcept
{
    const auto found = std::ranges::find(cut.slices, key, &SpriteSlice::key);
    return found != cut.slices.end() ? &*found : nullptr;
}

bool isSpriteSheet(const ToolsState& state, asset::AssetId texture)
{
    if (state.database == nullptr || !texture.isValid())
    {
        return false;
    }
    const asset::AssetInfo* const info = state.database->find(texture);
    const std::optional<asset::SourceFile> source = state.database->sourceOf(texture);
    return info != nullptr && info->type == asset::AssetType::Texture && source && source->id == texture && !source->path.ends_with(".hdr");
}

SpriteSheet* spriteSheet(ToolsState& state, asset::AssetId texture)
{
    if (!isSpriteSheet(state, texture))
    {
        // An image that cannot be read for a moment keeps what was drawn on it.
        if (state.database == nullptr || !state.database->sourceOf(texture))
        {
            state.spriteSheetEditor.sheets.erase(texture);
        }
        return nullptr;
    }
    SpriteSheet& sheet = state.spriteSheetEditor.sheets[texture];
    sheet.texture = texture;
    // Asking for the texture loads it; its size is known once it has.
    if (state.textures && state.textures(texture).isValid() && state.textureSizes)
    {
        sheet.size = state.textureSizes(texture);
    }
    const std::uint64_t revision = state.database->revision();
    const asset::SourceFile source = *state.database->sourceOf(texture);
    if ((sheet.read && sheet.revision == revision) || source.status == asset::ImportStatus::Importing)
    {
        return &sheet;
    }
    const bool first = !std::exchange(sheet.read, true);
    sheet.revision = revision;
    sheet.locked = isAseprite(source) && textOption(state, texture, "sprite_mode", "frames") == "frames";
    SpriteCut cut = readCut(state, source, texture);
    if (cut == sheet.saved && !first)
    {
        return &sheet;
    }
    // What is drawn and not applied stays, over the sprites of the file as they are now.
    const bool keeps = !first && sheet.changed() && sheet.cut.free;
    sheet.saved = cut;
    if (!keeps)
    {
        sheet.cut = std::move(cut);
        sheet.undo.clear();
        sheet.redo.clear();
        if (sheet.find(sheet.selected) == nullptr)
        {
            sheet.selected.clear();
        }
    }
    return &sheet;
}

const SpriteSheet* openedSheet(const ToolsState& state, asset::AssetId texture)
{
    const auto found = state.spriteSheetEditor.sheets.find(texture);
    return found != state.spriteSheetEditor.sheets.end() ? &found->second : nullptr;
}

void openSpriteSheet(ToolsState& state, asset::AssetId texture)
{
    state.spriteSheetEditor.shown = texture;
    state.showSprites = true;
    state.focusSprites = true;
}

void beginSheetEdit(SpriteSheet& sheet)
{
    if (sheet.undo.size() == undoSteps)
    {
        sheet.undo.erase(sheet.undo.begin());
    }
    sheet.undo.push_back(sheet.cut);
    sheet.redo.clear();
    sheet.cut.free = true;
    sheet.message.clear();
}

void endSheetEdit(SpriteSheet& sheet)
{
    // Only the mode changed: nothing was drawn.
    if (!sheet.undo.empty() && sheet.undo.back().slices == sheet.cut.slices)
    {
        sheet.cut = std::move(sheet.undo.back());
        sheet.undo.pop_back();
    }
}

bool addSlice(const ToolsState& state, SpriteSheet& sheet, const PixelRect& rect)
{
    if (sheet.locked || rect.width == 0 || rect.height == 0 || rect.x >= sheet.size.width || rect.y >= sheet.size.height)
    {
        return false;
    }
    beginSheetEdit(sheet);
    SpriteSlice slice{.key = freeKey(state, sheet, sheet.cut.slices, sheet.cut.slices.size()),
                      .name = newName(state, sheet, sheet.cut.slices, sheet.cut.slices.size()),
                      .rect = moveInside(rect, rect.x, rect.y, sheet.size),
                      .pivot = std::nullopt,
                      .border = std::nullopt};
    sheet.selected = slice.key;
    sheet.cut.slices.push_back(std::move(slice));
    return true;
}

void removeSlice(SpriteSheet& sheet, std::string_view key)
{
    if (sheet.locked || sheet.find(key) == nullptr)
    {
        return;
    }
    beginSheetEdit(sheet);
    std::erase_if(sheet.cut.slices, [&](const SpriteSlice& slice) { return slice.key == key; });
    sheet.selected.clear();
}

void renameSlice(SpriteSheet& sheet, std::string_view key, std::string_view name)
{
    const SpriteSlice* const slice = sheet.find(key);
    if (sheet.locked || slice == nullptr || name.empty() || slice->name == name)
    {
        return;
    }
    beginSheetEdit(sheet);
    findSlice(sheet, key)->name = freeName(sheet.cut.slices, name, key);
}

void replaceSlices(const ToolsState& state, SpriteSheet& sheet, std::span<const PixelRect> rects)
{
    if (sheet.locked)
    {
        return;
    }
    beginSheetEdit(sheet);
    std::vector<SpriteSlice> before = std::move(sheet.cut.slices);
    sheet.cut.slices.clear();
    std::vector<SpriteSlice> made(rects.size());
    // First the sprites that are found again, so that no new one takes their name.
    for (std::size_t index = 0; index < rects.size(); ++index)
    {
        const auto closest = std::ranges::max_element(before, {}, [&](const SpriteSlice& slice) { return overlap(slice.rect, rects[index]); });
        if (closest != before.end() && overlap(closest->rect, rects[index]) > 0.5f)
        {
            made[index] = std::move(*closest);
            before.erase(closest);
        }
        made[index].rect = rects[index];
    }
    for (std::size_t index = 0; index < made.size(); ++index)
    {
        if (made[index].key.empty())
        {
            made[index].key = freeKey(state, sheet, made, index);
            made[index].name = newName(state, sheet, made, index);
        }
    }
    sheet.cut.slices = std::move(made);
    if (sheet.find(sheet.selected) == nullptr)
    {
        sheet.selected.clear();
    }
    endSheetEdit(sheet);
}

std::size_t cutSheetByCells(ToolsState& state, SpriteSheet& sheet, const asset::SpriteCells& cells)
{
    sheet.message.clear();
    const std::shared_ptr<const asset::Image> pixels = pixelsOf(state, sheet);
    if (pixels == nullptr || sheet.locked)
    {
        return 0;
    }
    const std::vector<PixelRect> rects = asset::cutCells(*pixels, cells);
    if (rects.empty())
    {
        sheet.message = editorText("No cell of this size has anything in it.");
        return 0;
    }
    replaceSlices(state, sheet, rects);
    return rects.size();
}

std::size_t cutSheetByDrawings(ToolsState& state, SpriteSheet& sheet, std::uint32_t gap)
{
    sheet.message.clear();
    const std::shared_ptr<const asset::Image> pixels = pixelsOf(state, sheet);
    if (pixels == nullptr || sheet.locked)
    {
        return 0;
    }
    const std::vector<PixelRect> rects = asset::findSprites(*pixels, gap);
    if (rects.empty() || (rects.size() == 1 && rects.front().width == pixels->width && rects.front().height == pixels->height))
    {
        sheet.message = editorText("No clear pixels part the drawings of this image: cut it by cells.");
        return 0;
    }
    replaceSlices(state, sheet, rects);
    return rects.size();
}

bool trimSlice(ToolsState& state, SpriteSheet& sheet, std::string_view key)
{
    const SpriteSlice* const slice = sheet.find(key);
    const std::shared_ptr<const asset::Image> pixels = slice != nullptr && !sheet.locked ? pixelsOf(state, sheet) : nullptr;
    const std::optional<PixelRect> visible = pixels != nullptr ? asset::visiblePixels(*pixels, slice->rect) : std::nullopt;
    if (!visible || *visible == slice->rect)
    {
        return false;
    }
    beginSheetEdit(sheet);
    findSlice(sheet, key)->rect = *visible;
    return true;
}

void cutByHand(SpriteSheet& sheet)
{
    if (!sheet.cut.free && !sheet.locked)
    {
        beginSheetEdit(sheet);
    }
}

void undoSheet(SpriteSheet& sheet)
{
    if (!sheet.undo.empty())
    {
        sheet.redo.push_back(std::exchange(sheet.cut, std::move(sheet.undo.back())));
        sheet.undo.pop_back();
    }
}

void redoSheet(SpriteSheet& sheet)
{
    if (!sheet.redo.empty())
    {
        sheet.undo.push_back(std::exchange(sheet.cut, std::move(sheet.redo.back())));
        sheet.redo.pop_back();
    }
}

void revertSheet(SpriteSheet& sheet)
{
    sheet.cut = sheet.saved;
    sheet.undo.clear();
    sheet.redo.clear();
    sheet.message.clear();
}

bool applySheet(ToolsState& state, SpriteSheet& sheet)
{
    if (state.database == nullptr || !sheet.cut.free)
    {
        return false;
    }
    const std::vector<serialization::TextProperty> options{{"sprite_mode", serialization::TextValue(std::string("free"))},
                                                           {"slices", asset::writeSpriteSlices(sheet.cut.slices)}};
    if (const core::Result<void> set = state.database->setImportOptions(sheet.texture, options); !set)
    {
        sheet.message = editorFormat("The sprites cannot be saved: {}", set.error());
        DEVEX_LOG_ERROR("{}", sheet.message);
        return false;
    }
    sheet.saved = sheet.cut;
    return true;
}

PixelRect moveInside(const PixelRect& rect, std::int64_t x, std::int64_t y, math::Extent2D size)
{
    const std::uint32_t width = std::clamp(rect.width, 1u, std::max(size.width, 1u));
    const std::uint32_t height = std::clamp(rect.height, 1u, std::max(size.height, 1u));
    return {.x = static_cast<std::uint32_t>(std::clamp<std::int64_t>(x, 0, static_cast<std::int64_t>(std::max(size.width, width)) - width)),
            .y = static_cast<std::uint32_t>(std::clamp<std::int64_t>(y, 0, static_cast<std::int64_t>(std::max(size.height, height)) - height)),
            .width = width,
            .height = height};
}

PixelRect rectBetween(math::Vec2 first, math::Vec2 second, math::Extent2D size)
{
    const auto span = [](float from, float to, std::uint32_t limit) {
        const float most = static_cast<float>(std::max(limit, 1u));
        const float low = std::clamp(std::floor(std::min(from, to)), 0.0f, most - 1.0f);
        const float high = std::clamp(std::ceil(std::max(from, to)), low + 1.0f, most);
        return std::pair(static_cast<std::uint32_t>(low), static_cast<std::uint32_t>(high - low));
    };
    const auto [x, width] = span(first.x, second.x, size.width);
    const auto [y, height] = span(first.y, second.y, size.height);
    return {.x = x, .y = y, .width = width, .height = height};
}

} // namespace devex::tools::detail
