#include "SpriteImport.hpp"

#include <devex/asset/Artifact.hpp>
#include <devex/asset/import/SpriteSlicing.hpp>
#include <devex/core/Log.hpp>
#include <devex/core/Path.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <optional>
#include <utility>

namespace devex::asset::detail {
namespace {

// Gives the transparent pixels of a sprite the colors of their opaque neighbours, a few pixels
// deep: a smooth filter then blends its edges with their own colors rather than with black.
void spreadColorsUnderTransparency(Image& image)
{
    const std::uint32_t width = image.width;
    const std::uint32_t height = image.height;
    std::vector<std::uint8_t> filled(static_cast<std::size_t>(width) * height);
    for (std::size_t pixel = 0; pixel < filled.size(); ++pixel)
    {
        filled[pixel] = image.rgba[pixel * 4 + 3] > 0 ? 1 : 0;
    }
    std::vector<std::uint8_t> next = filled;
    for (int pass = 0; pass < 4; ++pass)
    {
        bool changed = false;
        for (std::uint32_t y = 0; y < height; ++y)
        {
            for (std::uint32_t x = 0; x < width; ++x)
            {
                const std::size_t pixel = static_cast<std::size_t>(y) * width + x;
                if (filled[pixel] != 0)
                {
                    continue;
                }
                std::uint32_t sum[3]{};
                std::uint32_t count = 0;
                for (int dy = -1; dy <= 1; ++dy)
                {
                    for (int dx = -1; dx <= 1; ++dx)
                    {
                        const auto nx = static_cast<std::int64_t>(x) + dx;
                        const auto ny = static_cast<std::int64_t>(y) + dy;
                        if (nx < 0 || ny < 0 || nx >= width || ny >= height)
                        {
                            continue;
                        }
                        const std::size_t neighbour = static_cast<std::size_t>(ny) * width + static_cast<std::size_t>(nx);
                        if (filled[neighbour] != 0)
                        {
                            for (int channel = 0; channel < 3; ++channel)
                            {
                                sum[channel] += image.rgba[neighbour * 4 + static_cast<std::size_t>(channel)];
                            }
                            ++count;
                        }
                    }
                }
                if (count > 0)
                {
                    for (int channel = 0; channel < 3; ++channel)
                    {
                        image.rgba[pixel * 4 + static_cast<std::size_t>(channel)] = static_cast<std::uint8_t>(sum[channel] / count);
                    }
                    next[pixel] = 1;
                    changed = true;
                }
            }
        }
        if (!changed)
        {
            break;
        }
        filled = next;
    }
}

} // namespace

core::Result<TextureFilter> textureFilter(const ImportContext& context)
{
    const std::string filter = context.stringOption("filter", "linear");
    if (filter == "linear")
    {
        return TextureFilter::Linear;
    }
    if (filter == "nearest")
    {
        return TextureFilter::Nearest;
    }
    // As the project says, in Rendering > Textures: sharp pixels for pixel art.
    if (filter == "project")
    {
        return context.nearestTextures ? TextureFilter::Nearest : TextureFilter::Linear;
    }
    return core::makeError(core::ErrorCode::InvalidArgument, "filter is \"project\", \"linear\" or \"nearest\", not \"{}\"", filter);
}

SpriteData commonSprite(const ImportContext& context)
{
    const math::Vec4 pivot = context.vectorOption("pivot", math::Vec4{0.5f, 0.5f, 0.0f, 0.0f});
    return {
        .texture = context.mainId,
        .pixelsPerUnit = static_cast<float>(context.numberOption("pixels_per_unit", 100.0)),
        .pivot = math::Vec2{pivot.x, pivot.y},
        // The normal map the 2D lights read, laid out as the texture: its sprites share it.
        .normalTexture = context.assetOption("normal_texture"),
    };
}

core::Result<ImportedArtifact> makeSprite(ImportContext& context, std::string_view key, std::string name, const SpriteData& sprite)
{
    if (const core::Result<void> valid = validate(sprite); !valid)
    {
        return std::unexpected(valid.error());
    }
    return ImportedArtifact{.id = context.subAssets.acquire(AssetType::Sprite, key),
                            .type = AssetType::Sprite,
                            .name = std::move(name),
                            .bytes = encodeSprite(sprite)};
}

core::Result<std::vector<ImportedArtifact>> cutSprites(ImportContext& context, const Image& image, std::string_view mode)
{
    std::vector<ImportedArtifact> sprites;
    if (mode == "none")
    {
        return sprites;
    }
    SpriteData common = commonSprite(context);
    common.textureWidth = image.width;
    common.textureHeight = image.height;
    common.border = context.vectorOption("border", math::Vec4{0.0f});
    const auto add = [&](std::string_view key, std::string name, const PixelRect& rect, const SpriteData& base) -> core::Result<void> {
        SpriteData sprite = base;
        sprite.x = rect.x;
        sprite.y = rect.y;
        sprite.width = rect.width;
        sprite.height = rect.height;
        core::Result<ImportedArtifact> made = makeSprite(context, key, std::move(name), sprite);
        if (!made)
        {
            return std::unexpected(made.error());
        }
        sprites.push_back(std::move(*made));
        return {};
    };
    if (mode == "single")
    {
        if (core::Result<void> added = add("sprite", context.name, {.width = image.width, .height = image.height}, common); !added)
        {
            return std::unexpected(added.error());
        }
        return sprites;
    }
    if (mode == "free")
    {
        const auto option = std::ranges::find(context.options, std::string_view("slices"), &serialization::TextProperty::key);
        if (option == context.options.end())
        {
            return sprites;
        }
        const core::Result<std::vector<SpriteSlice>> slices = readSpriteSlices(option->value);
        if (!slices)
        {
            return std::unexpected(slices.error());
        }
        for (const SpriteSlice& slice : *slices)
        {
            // An image made smaller keeps what is left of its sprites.
            PixelRect rect = slice.rect;
            rect.width = std::min(rect.width, image.width - std::min(rect.x, image.width));
            rect.height = std::min(rect.height, image.height - std::min(rect.y, image.height));
            if (rect != slice.rect)
            {
                DEVEX_LOG_WARNING("The sprite '{}' leaves its image, {}: it is {}", slice.name, core::toUtf8(context.source.filename()),
                                  rect.width > 0 && rect.height > 0 ? "cut where the image ends" : "left out");
            }
            if (rect.width == 0 || rect.height == 0)
            {
                continue;
            }
            SpriteData base = common;
            base.pivot = slice.pivot.value_or(common.pivot);
            base.border = slice.border.value_or(common.border);
            // The border of the texture may be too wide for a small sprite, which then has none.
            if (base.border.x + base.border.z > static_cast<float>(rect.width) || base.border.y + base.border.w > static_cast<float>(rect.height))
            {
                base.border = math::Vec4{0.0f};
            }
            if (core::Result<void> added = add(slice.key, slice.name, rect, base); !added)
            {
                return std::unexpected(added.error());
            }
        }
        return sprites;
    }
    if (mode != "grid")
    {
        return core::makeError(core::ErrorCode::InvalidArgument, "sprite_mode is \"none\", \"single\", \"grid\" or \"free\", not \"{}\"", mode);
    }
    const auto columns = static_cast<std::uint32_t>(std::max(context.numberOption("columns", 1.0), 1.0));
    const auto rows = static_cast<std::uint32_t>(std::max(context.numberOption("rows", 1.0), 1.0));
    const std::uint32_t cellWidth = image.width / columns;
    const std::uint32_t cellHeight = image.height / rows;
    if (cellWidth == 0 || cellHeight == 0)
    {
        return core::makeError(core::ErrorCode::InvalidArgument, "a {}x{} image has no room for {} columns and {} rows",
                               image.width, image.height, columns, rows);
    }
    for (std::uint32_t index = 0; index < rows * columns; ++index)
    {
        const PixelRect cell{.x = index % columns * cellWidth, .y = index / columns * cellHeight, .width = cellWidth, .height = cellHeight};
        if (!visiblePixels(image, cell))
        {
            continue;
        }
        if (core::Result<void> added = add(std::to_string(index), std::format("{}_{}", context.name, index), cell, common); !added)
        {
            return std::unexpected(added.error());
        }
    }
    return sprites;
}

core::Result<ImportedArtifact> makeTexture(ImportContext& context, AssetId id, std::string name, Image image, bool cut)
{
    const core::Result<TextureFilter> filter = textureFilter(context);
    if (!filter)
    {
        return std::unexpected(filter.error());
    }
    if (cut)
    {
        spreadColorsUnderTransparency(image);
    }
    const std::string qualityName = context.stringOption("quality", "normal");
    const std::optional<TextureQuality> quality = parseTextureQuality(qualityName);
    if (!quality)
    {
        return core::makeError(core::ErrorCode::InvalidArgument,
                               "quality is \"fast\", \"normal\" or \"high\", not \"{}\"",
                               qualityName);
    }
    const TextureBuildOptions options{
        .srgb = context.boolOption("srgb", true),
        .normalMap = context.boolOption("normal_map", false),
        .mipmaps = context.boolOption("mipmaps", true),
        .compress = context.boolOption("compress", true),
        .quality = *quality,
    };
    core::Result<TextureData> texture = buildTexture(image, options, context.jobs, context.cancelled);
    if (!texture)
    {
        return std::unexpected(texture.error());
    }
    texture->filter = *filter;

    return ImportedArtifact{id, AssetType::Texture, std::move(name), encodeTexture(*texture)};
}

core::Result<ImportResult> importImage(ImportContext& context, Image image, std::vector<ImportedArtifact> sprites)
{
    core::Result<ImportedArtifact> texture = makeTexture(context, context.mainId, context.name, std::move(image), !sprites.empty());
    if (!texture)
    {
        return std::unexpected(texture.error());
    }
    ImportResult result;
    result.artifacts.push_back(std::move(*texture));
    std::ranges::move(sprites, std::back_inserter(result.artifacts));
    return result;
}

} // namespace devex::asset::detail
