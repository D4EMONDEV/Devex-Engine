// Aseprite files as Devex holds them: the frames on one texture, a sprite for each, the animations of the tags, and the tilesets.
#include <devex/asset/Artifact.hpp>
#include <devex/asset/SpriteData.hpp>
#include <devex/asset/TilesetData.hpp>
#include <devex/asset/import/AsepriteFile.hpp>
#include <devex/asset/import/Importer.hpp>
#include <devex/asset/import/SpriteSlicing.hpp>
#include <devex/core/File.hpp>
#include <devex/core/Hash.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <map>
#include <numeric>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "SpriteImport.hpp"

namespace devex::asset {
namespace {

// Before the name of an event, in the user data of a cel: "event:step".
constexpr std::string_view eventPrefix = "event:";

// What makes sprites of its own: the whole drawing, or one of its layers when they are kept apart.
struct Part
{
    // Empty for the whole drawing.
    std::string name;
    std::vector<bool> layers;
};

// A sprite to be: an image of the sheet, or a part of one, and where it was on the canvas.
struct Cut
{
    std::string key;
    std::string name;
    std::size_t image = 0;
    // In its image.
    PixelRect rect;
    math::Vec2 pivot{0.5f};
    math::Vec4 border{0.0f};
};

[[nodiscard]] Image crop(const Image& image, const PixelRect& rect)
{
    Image cut{.width = rect.width, .height = rect.height, .rgba = {}};
    cut.rgba.reserve(static_cast<std::size_t>(rect.width) * rect.height * 4);
    for (std::uint32_t y = rect.y; y < rect.y + rect.height; ++y)
    {
        const auto row = image.rgba.begin() + static_cast<std::ptrdiff_t>((static_cast<std::size_t>(y) * image.width + rect.x) * 4);
        cut.rgba.insert(cut.rgba.end(), row, row + static_cast<std::ptrdiff_t>(rect.width) * 4);
    }
    return cut;
}

// The images of the sheet, each one once: an animation often comes back to a frame it has shown.
class Sheet
{
public:
    std::size_t add(Image image)
    {
        const std::uint64_t hash = core::hash64(std::as_bytes(std::span(image.rgba)), (static_cast<std::uint64_t>(image.width) << 32) | image.height);
        const auto [first, last] = m_byHash.equal_range(hash);
        for (const auto& [same, index] : std::ranges::subrange(first, last))
        {
            if (m_images[index].width == image.width && m_images[index].rgba == image.rgba)
            {
                return index;
            }
        }
        m_pixels += static_cast<std::uint64_t>(image.width) * image.height;
        m_byHash.emplace(hash, m_images.size());
        m_images.push_back(std::move(image));
        return m_images.size() - 1;
    }

    // More than a texture can hold.
    [[nodiscard]] bool isTooLarge() const noexcept
    {
        return m_pixels > static_cast<std::uint64_t>(maxImageSize) * maxImageSize;
    }

    // All the images on one, with where each is: side by side in rows, the highest first. Each has its edges drawn once more
    // around it, so that a smooth filter never takes the colours of its neighbour.
    [[nodiscard]] core::Result<std::pair<Image, std::vector<PixelRect>>> pack() &&
    {
        std::vector<PixelRect> places(m_images.size());
        if (m_images.size() == 1)
        {
            places.front() = {.width = m_images.front().width, .height = m_images.front().height};
            return std::pair(std::move(m_images.front()), std::move(places));
        }
        std::vector<std::size_t> order(m_images.size());
        std::iota(order.begin(), order.end(), std::size_t{0});
        std::ranges::stable_sort(order, std::greater{}, [&](std::size_t index) { return m_images[index].height; });
        std::uint64_t area = 0;
        std::uint32_t widest = 0;
        for (const Image& image : m_images)
        {
            area += (static_cast<std::uint64_t>(image.width) + 2) * (static_cast<std::uint64_t>(image.height) + 2);
            widest = std::max(widest, image.width + 2);
        }
        // About square, with rows that hold a whole number of the widest: frames are often all of the same size.
        const auto side = static_cast<std::uint32_t>(std::ceil(std::sqrt(static_cast<double>(area))));
        const std::uint32_t wanted = std::min((side + widest - 1) / widest * widest, std::max(widest, maxImageSize));
        std::uint32_t x = 0;
        std::uint32_t y = 0;
        std::uint32_t row = 0;
        std::uint32_t width = 0;
        for (const std::size_t index : order)
        {
            const Image& image = m_images[index];
            if (x > 0 && x + image.width + 2 > wanted)
            {
                x = 0;
                y += row;
                row = 0;
            }
            places[index] = {.x = x + 1, .y = y + 1, .width = image.width, .height = image.height};
            x += image.width + 2;
            width = std::max(width, x);
            row = std::max(row, image.height + 2);
        }
        const std::uint32_t height = y + row;
        if (width > maxImageSize || height > maxImageSize)
        {
            return core::makeError(core::ErrorCode::Unsupported, "its frames do not fit on a texture of {} pixels: cut the file in several",
                                   maxImageSize);
        }
        Image sheet{.width = width, .height = height, .rgba = {}};
        sheet.rgba.resize(static_cast<std::size_t>(width) * height * 4);
        for (std::size_t index = 0; index < m_images.size(); ++index)
        {
            const Image& image = m_images[index];
            const PixelRect& place = places[index];
            for (std::uint32_t toY = 0; toY < image.height + 2; ++toY)
            {
                const std::uint32_t fromY = std::clamp(toY, 1u, image.height) - 1;
                for (std::uint32_t toX = 0; toX < image.width + 2; ++toX)
                {
                    const std::uint32_t fromX = std::clamp(toX, 1u, image.width) - 1;
                    const std::size_t from = (static_cast<std::size_t>(fromY) * image.width + fromX) * 4;
                    const std::size_t to = (static_cast<std::size_t>(place.y - 1 + toY) * width + place.x - 1 + toX) * 4;
                    std::copy_n(image.rgba.begin() + static_cast<std::ptrdiff_t>(from), 4, sheet.rgba.begin() + static_cast<std::ptrdiff_t>(to));
                }
            }
        }
        return std::pair(std::move(sheet), std::move(places));
    }

private:
    std::vector<Image> m_images;
    std::unordered_multimap<std::uint64_t, std::size_t> m_byHash;
    std::uint64_t m_pixels = 0;
};

// A name nothing has taken yet: the name, then the name followed by a number.
[[nodiscard]] std::string freeName(std::set<std::string>& taken, std::string_view name, std::string_view fallback)
{
    const std::string base(name.empty() ? fallback : name);
    std::string free = base;
    for (int number = 2; !taken.insert(free).second; ++number)
    {
        free = std::format("{} {}", base, number);
    }
    return free;
}

// The whole drawing, or each layer and each group of the top: what is in a group stays together.
[[nodiscard]] std::vector<Part> partsOf(const AsepriteData& sprite, const std::vector<bool>& shown, bool separate)
{
    if (!separate)
    {
        return {Part{.name = {}, .layers = shown}};
    }
    std::vector<Part> parts;
    std::set<std::string> taken;
    // The part of each layer.
    std::vector<std::size_t> partOf(sprite.layers.size());
    for (std::size_t index = 0; index < sprite.layers.size(); ++index)
    {
        if (!shown[index])
        {
            continue;
        }
        const AsepriteLayer& layer = sprite.layers[index];
        if (!layer.parent)
        {
            partOf[index] = parts.size();
            parts.push_back({.name = freeName(taken, layer.name, "Layer"), .layers = std::vector<bool>(sprite.layers.size())});
        }
        else
        {
            partOf[index] = partOf[*layer.parent];
        }
        parts[partOf[index]].layers[index] = true;
    }
    return parts;
}

// The events of each frame, by the user data of the cels of the part.
[[nodiscard]] std::multimap<std::uint32_t, std::string> eventsOf(const AsepriteData& sprite, const std::vector<bool>& layers)
{
    std::multimap<std::uint32_t, std::string> events;
    for (const AsepriteCel& cel : sprite.cels)
    {
        if (!layers[cel.layer])
        {
            continue;
        }
        for (const auto part : std::views::split(std::string_view(cel.text), '\n'))
        {
            std::string_view line(part.begin(), part.end());
            const auto trim = [&] {
                line.remove_prefix(std::min(line.find_first_not_of(" \t\r"), line.size()));
                line.remove_suffix(line.size() - std::min(line.find_last_not_of(" \t\r") + 1, line.size()));
            };
            trim();
            if (!line.starts_with(eventPrefix))
            {
                continue;
            }
            line.remove_prefix(eventPrefix.size());
            trim();
            if (!line.empty())
            {
                events.emplace(cel.frame, line);
            }
        }
    }
    return events;
}

// The animation of a tag. Its pace is the time most of its frames stay, and the others say how many times that they do.
[[nodiscard]] SpriteAnimationData animationOf(const AsepriteData& sprite, const AsepriteTag& tag, std::string name,
                                              std::span<const AssetId> sprites, const std::multimap<std::uint32_t, std::string>& events)
{
    const std::vector<std::uint32_t> frames = framesOf(tag);
    std::map<std::uint32_t, std::size_t> times;
    for (const std::uint32_t frame : frames)
    {
        ++times[sprite.durations[frame]];
    }
    const std::uint32_t common = std::ranges::max_element(times, {}, [](const auto& time) { return time.second; })->first;
    SpriteAnimationData animation{
        .name = std::move(name), .fps = 1000.0f / static_cast<float>(common), .loop = tag.repeat == 0, .frames = {}, .durations = {}, .events = {}};
    for (std::size_t index = 0; index < frames.size(); ++index)
    {
        const std::uint32_t frame = frames[index];
        animation.frames.push_back(sprites[frame]);
        if (times.size() > 1)
        {
            animation.durations.push_back(static_cast<float>(sprite.durations[frame]) / static_cast<float>(common));
        }
        const auto [first, last] = events.equal_range(frame);
        for (const auto& [at, event] : std::ranges::subrange(first, last))
        {
            animation.events.push_back({.frame = static_cast<std::uint32_t>(index), .name = event});
        }
    }
    return animation;
}

// The frames of the drawing, each layer apart when asked for, on one texture.
[[nodiscard]] core::Result<ImportResult> importFrames(ImportContext& context, const AsepriteData& sprite, const std::vector<bool>& shown)
{
    const std::string layers = context.stringOption("layers", "merged");
    if (layers != "merged" && layers != "separate")
    {
        return core::makeError(core::ErrorCode::InvalidArgument, "layers is \"merged\" or \"separate\", not \"{}\"", layers);
    }
    const bool trim = context.boolOption("trim", false);
    const auto frameCount = static_cast<std::uint32_t>(sprite.durations.size());
    const std::vector<Part> parts = partsOf(sprite, shown, layers == "separate");
    SpriteData common = detail::commonSprite(context);
    const math::Vec2 canvas{static_cast<float>(sprite.width), static_cast<float>(sprite.height)};
    const PixelRect whole{.width = sprite.width, .height = sprite.height};

    Sheet sheet;
    std::vector<Cut> cuts;
    for (const Part& part : parts)
    {
        const std::string prefix = part.name.empty() ? std::string("frame/") : std::format("frame/{}/", part.name);
        const std::string name = part.name.empty() ? context.name : std::format("{} {}", context.name, part.name);
        for (std::uint32_t frame = 0; frame < frameCount; ++frame)
        {
            if (context.isCancelled())
            {
                return core::makeError(core::ErrorCode::InvalidState, "the import was cancelled");
            }
            Image image = drawAsepriteFrame(sprite, frame, part.layers);
            Cut cut{.key = prefix + std::to_string(frame),
                    .name = frameCount > 1 ? std::format("{}_{}", name, frame) : name,
                    .rect = whole,
                    .pivot = common.pivot};
            if (trim)
            {
                // Its pivot stays where it was on the canvas, so that nothing moves. A frame with nothing keeps one clear pixel.
                const PixelRect kept = visiblePixels(image, whole).value_or(PixelRect{.width = 1, .height = 1});
                const math::Vec2 size{static_cast<float>(kept.width), static_cast<float>(kept.height)};
                const math::Vec2 corner{static_cast<float>(kept.x), canvas.y - static_cast<float>(kept.y + kept.height)};
                cut.pivot = (common.pivot * canvas - corner) / size;
                cut.rect = {.width = kept.width, .height = kept.height};
                image = crop(image, kept);
            }
            cut.image = sheet.add(std::move(image));
            cuts.push_back(std::move(cut));
            if (sheet.isTooLarge())
            {
                return core::makeError(core::ErrorCode::Unsupported, "its frames do not fit on one texture: cut the file in several");
            }
        }
    }

    // The slices, each on the frame that shows it first: buttons, icons, pieces of an interface.
    const std::size_t frameCuts = cuts.size();
    std::set<std::string> sliceNames;
    for (const AsepriteSlice& slice : sprite.slices)
    {
        const std::int64_t left = std::max<std::int64_t>(slice.x, 0);
        const std::int64_t top = std::max<std::int64_t>(slice.y, 0);
        const std::int64_t right = std::min<std::int64_t>(static_cast<std::int64_t>(slice.x) + slice.width, sprite.width);
        const std::int64_t bottom = std::min<std::int64_t>(static_cast<std::int64_t>(slice.y) + slice.height, sprite.height);
        if (right <= left || bottom <= top)
        {
            continue;
        }
        const PixelRect rect{.x = static_cast<std::uint32_t>(left),
                             .y = static_cast<std::uint32_t>(top),
                             .width = static_cast<std::uint32_t>(right - left),
                             .height = static_cast<std::uint32_t>(bottom - top)};
        const math::Vec2 size{static_cast<float>(rect.width), static_cast<float>(rect.height)};
        const std::uint32_t frame = std::min(slice.frame, frameCount - 1);
        const std::string name = freeName(sliceNames, slice.name, "Slice");
        Cut cut{.key = "slice/" + name, .name = name, .rect = rect, .pivot = common.pivot};
        if (slice.pivot)
        {
            const math::Vec2 fromCorner = *slice.pivot + math::Vec2{static_cast<float>(slice.x - left), static_cast<float>(slice.y - top)};
            cut.pivot = math::Vec2{fromCorner.x / size.x, 1.0f - fromCorner.y / size.y};
        }
        if (slice.center)
        {
            const math::Vec4 center = *slice.center;
            const float borderLeft = std::clamp(center.x, 0.0f, size.x);
            const float borderTop = std::clamp(center.y, 0.0f, size.y);
            cut.border = math::Vec4{borderLeft, std::clamp(size.y - center.y - center.w, 0.0f, size.y - borderTop),
                                    std::clamp(size.x - center.x - center.z, 0.0f, size.x - borderLeft), borderTop};
        }
        if (parts.size() == 1 && parts.front().name.empty() && !trim)
        {
            cut.image = cuts[frame].image;
        }
        else
        {
            cut.image = sheet.add(crop(drawAsepriteFrame(sprite, frame, shown), rect));
            cut.rect = {.width = rect.width, .height = rect.height};
        }
        cuts.push_back(std::move(cut));
    }
    if (cuts.empty())
    {
        return core::makeError(core::ErrorCode::InvalidArgument, "none of its layers is visible");
    }

    core::Result<std::pair<Image, std::vector<PixelRect>>> packed = std::move(sheet).pack();
    if (!packed)
    {
        return std::unexpected(packed.error());
    }
    common.textureWidth = packed->first.width;
    common.textureHeight = packed->first.height;
    std::vector<ImportedArtifact> sprites;
    std::vector<AssetId> frameSprites;
    for (const Cut& cut : cuts)
    {
        const PixelRect& place = packed->second[cut.image];
        SpriteData made = common;
        made.x = place.x + cut.rect.x;
        made.y = place.y + cut.rect.y;
        made.width = cut.rect.width;
        made.height = cut.rect.height;
        made.pivot = cut.pivot;
        made.border = cut.border;
        core::Result<ImportedArtifact> artifact = detail::makeSprite(context, cut.key, cut.name, made);
        if (!artifact)
        {
            return std::unexpected(artifact.error());
        }
        if (frameSprites.size() < frameCuts)
        {
            frameSprites.push_back(artifact->id);
        }
        sprites.push_back(std::move(*artifact));
    }

    // A still image is a sprite, with nothing to play.
    std::vector<ImportedArtifact> animated;
    for (std::size_t index = 0; index < parts.size() && (frameCount > 1 || !sprite.tags.empty()); ++index)
    {
        const Part& part = parts[index];
        const std::span<const AssetId> partSprites = std::span(frameSprites).subspan(index * frameCount, frameCount);
        const std::multimap<std::uint32_t, std::string> events = eventsOf(sprite, part.layers);
        SpriteFramesData frames;
        std::set<std::string> taken;
        for (const AsepriteTag& tag : sprite.tags)
        {
            frames.animations.push_back(animationOf(sprite, tag, freeName(taken, tag.name, "animation"), partSprites, events));
        }
        if (sprite.tags.empty())
        {
            frames.animations.push_back(animationOf(sprite, {.name = {}, .to = frameCount - 1}, "default", partSprites, events));
        }
        if (const core::Result<void> valid = validate(frames); !valid)
        {
            return std::unexpected(valid.error());
        }
        const std::string key = part.name.empty() ? std::string("frames") : "frames/" + part.name;
        animated.push_back({context.subAssets.acquire(AssetType::SpriteFrames, key), AssetType::SpriteFrames,
                            part.name.empty() ? context.name : std::format("{} {}", context.name, part.name), encodeSpriteFrames(frames)});
    }

    core::Result<ImportResult> result = detail::importImage(context, std::move(packed->first), std::move(sprites));
    if (result)
    {
        std::ranges::move(animated, std::back_inserter(result->artifacts));
    }
    return result;
}

// The tilesets of the layers of tiles, each on a texture of its own: a sprite for each tile that shows something, and a tileset that
// numbers them as Aseprite does.
[[nodiscard]] core::Result<void> importTilesets(ImportContext& context, const AsepriteData& sprite, ImportResult& result)
{
    std::set<std::string> taken;
    for (const AsepriteTileset& tileset : sprite.tilesets)
    {
        const std::string name = freeName(taken, tileset.name, "Tiles");
        Sheet sheet;
        std::vector<std::pair<std::uint32_t, std::size_t>> tiles;
        for (std::uint32_t index = tileset.zeroIsEmpty ? 1 : 0; index < tileset.count && tileset.tileWidth > 0 && tileset.tileHeight > 0; ++index)
        {
            const PixelRect rect{.y = index * tileset.tileHeight, .width = tileset.tileWidth, .height = tileset.tileHeight};
            const std::uint32_t id = tileset.zeroIsEmpty ? index : index + 1;
            if (id <= maxTileId && visiblePixels(tileset.image, rect))
            {
                tiles.emplace_back(id, sheet.add(crop(tileset.image, rect)));
            }
        }
        if (tiles.empty())
        {
            continue;
        }
        if (sheet.isTooLarge())
        {
            return core::makeError(core::ErrorCode::Unsupported, "the tiles of \"{}\" do not fit on one texture", name);
        }
        core::Result<std::pair<Image, std::vector<PixelRect>>> packed = std::move(sheet).pack();
        if (!packed)
        {
            return std::unexpected(packed.error());
        }
        const std::string shown = std::format("{} {}", context.name, name);
        SpriteData common = detail::commonSprite(context);
        common.texture = context.subAssets.acquire(AssetType::Texture, "tileset/" + name);
        common.textureWidth = packed->first.width;
        common.textureHeight = packed->first.height;
        TilesetData data;
        for (const auto& [id, image] : tiles)
        {
            const PixelRect& place = packed->second[image];
            SpriteData made = common;
            made.x = place.x;
            made.y = place.y;
            made.width = place.width;
            made.height = place.height;
            core::Result<ImportedArtifact> artifact = detail::makeSprite(context, std::format("tile/{}/{}", name, id), std::format("{}_{}", shown, id), made);
            if (!artifact)
            {
                return std::unexpected(artifact.error());
            }
            data.tiles.push_back({.id = id, .sprite = artifact->id});
            result.artifacts.push_back(std::move(*artifact));
        }
        core::Result<ImportedArtifact> texture = detail::makeTexture(context, common.texture, shown, std::move(packed->first), true);
        if (!texture)
        {
            return std::unexpected(texture.error());
        }
        result.artifacts.push_back(std::move(*texture));
        result.artifacts.push_back({context.subAssets.acquire(AssetType::Tileset, "tileset/" + name), AssetType::Tileset, shown, encodeTileset(data)});
    }
    return {};
}

} // namespace

core::Result<ImportResult> importAsepriteFile(ImportContext& context)
{
    const core::Result<std::vector<std::byte>> bytes = core::readBinaryFile(context.source);
    if (!bytes)
    {
        return std::unexpected(bytes.error());
    }
    const core::Result<AsepriteData> sprite = parseAseprite(*bytes);
    if (!sprite)
    {
        return std::unexpected(sprite.error());
    }
    const std::vector<bool> shown = drawnLayers(*sprite, context.boolOption("hidden_layers", false));
    const std::string mode = context.stringOption("sprite_mode", "frames");
    if (mode == "frames")
    {
        core::Result<ImportResult> result = importFrames(context, *sprite, shown);
        if (result)
        {
            if (const core::Result<void> added = importTilesets(context, *sprite, *result); !added)
            {
                return std::unexpected(added.error());
            }
        }
        return result;
    }
    // An image as another one: a sheet of tiles, a picture.
    Image image = drawAsepriteFrame(*sprite, 0, shown);
    core::Result<std::vector<ImportedArtifact>> sprites = detail::cutSprites(context, image, mode);
    if (!sprites)
    {
        return std::unexpected(sprites.error());
    }
    return detail::importImage(context, std::move(image), std::move(*sprites));
}

} // namespace devex::asset
