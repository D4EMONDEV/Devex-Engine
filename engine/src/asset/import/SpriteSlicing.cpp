#include <devex/asset/import/SpriteSlicing.hpp>

#include <devex/asset/import/AsepriteFile.hpp>
#include <devex/asset/import/Importer.hpp>
#include <devex/core/File.hpp>
#include <devex/core/Path.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace devex::asset {
namespace {

using serialization::TextCall;
using serialization::TextValue;

[[nodiscard]] bool isVisible(const Image& image, std::uint32_t x, std::uint32_t y) noexcept
{
    return image.rgba[(static_cast<std::size_t>(y) * image.width + x) * 4 + 3] != 0;
}

// The numbers of a vec2(...) or of a vec4(...); none for anything else.
[[nodiscard]] std::optional<math::Vec4> readNumbers(const TextValue& value, std::string_view call, std::size_t count)
{
    const TextCall* const vector = serialization::asCall(value, call);
    if (vector == nullptr || vector->arguments.size() != count)
    {
        return std::nullopt;
    }
    math::Vec4 read{0.0f};
    for (std::size_t index = 0; index < count; ++index)
    {
        const std::optional<double> number = serialization::asNumber(vector->arguments[index]);
        if (!number || !std::isfinite(*number))
        {
            return std::nullopt;
        }
        read[static_cast<math::Vec4::length_type>(index)] = static_cast<float>(*number);
    }
    return read;
}

[[nodiscard]] bool near(const PixelRect& first, const PixelRect& second, std::uint32_t gap) noexcept
{
    const auto apart = [&](std::uint32_t a, std::uint32_t aSize, std::uint32_t b, std::uint32_t bSize) {
        return static_cast<std::uint64_t>(a) + aSize + gap <= b || static_cast<std::uint64_t>(b) + bSize + gap <= a;
    };
    return !apart(first.x, first.width, second.x, second.width) && !apart(first.y, first.height, second.y, second.height);
}

[[nodiscard]] PixelRect joined(const PixelRect& first, const PixelRect& second) noexcept
{
    const std::uint32_t x = std::min(first.x, second.x);
    const std::uint32_t y = std::min(first.y, second.y);
    return {.x = x,
            .y = y,
            .width = std::max(first.x + first.width, second.x + second.width) - x,
            .height = std::max(first.y + first.height, second.y + second.height) - y};
}

} // namespace

core::Result<std::vector<SpriteSlice>> readSpriteSlices(const TextValue& value)
{
    const TextCall* const list = serialization::asCall(value, "list");
    if (list == nullptr)
    {
        return core::makeError(core::ErrorCode::Parse, "slices are a list(slice(\"key\", \"name\", vec4(x, y, width, height)), ...)");
    }
    std::vector<SpriteSlice> slices;
    for (const TextValue& item : list->arguments)
    {
        const TextCall* const call = serialization::asCall(item, "slice");
        const std::string* const key = call != nullptr && call->arguments.size() >= 3 ? serialization::asString(call->arguments[0]) : nullptr;
        const std::string* const name = key != nullptr ? serialization::asString(call->arguments[1]) : nullptr;
        const std::optional<math::Vec4> rect = name != nullptr ? readNumbers(call->arguments[2], "vec4", 4) : std::nullopt;
        if (!rect || key->empty() || name->empty() || rect->x < 0.0f || rect->y < 0.0f || rect->z < 1.0f || rect->w < 1.0f ||
            std::max({rect->x + rect->z, rect->y + rect->w}) > static_cast<float>(maxImageSize))
        {
            return core::makeError(core::ErrorCode::Parse,
                                   "a slice reads slice(\"key\", \"name\", vec4(x, y, width, height)), inside its image");
        }
        SpriteSlice slice{.key = *key,
                          .name = *name,
                          .rect = {.x = static_cast<std::uint32_t>(rect->x),
                                   .y = static_cast<std::uint32_t>(rect->y),
                                   .width = static_cast<std::uint32_t>(rect->z),
                                   .height = static_cast<std::uint32_t>(rect->w)},
                          .pivot = std::nullopt,
                          .border = std::nullopt};
        for (std::size_t index = 3; index < call->arguments.size(); ++index)
        {
            if (const std::optional<math::Vec4> pivot = readNumbers(call->arguments[index], "vec2", 2))
            {
                slice.pivot = math::Vec2{pivot->x, pivot->y};
            }
            else if (const std::optional<math::Vec4> border = readNumbers(call->arguments[index], "vec4", 4))
            {
                slice.border = border;
            }
        }
        if (std::ranges::find(slices, slice.key, &SpriteSlice::key) != slices.end())
        {
            return core::makeError(core::ErrorCode::Parse, "two slices have the key \"{}\"", slice.key);
        }
        slices.push_back(std::move(slice));
    }
    return slices;
}

TextValue writeSpriteSlices(std::span<const SpriteSlice> slices)
{
    const auto integer = [](std::uint32_t value) { return TextValue(static_cast<std::int64_t>(value)); };
    std::vector<TextValue> list;
    list.reserve(slices.size());
    for (const SpriteSlice& slice : slices)
    {
        std::vector<TextValue> arguments{
            TextValue(slice.key), TextValue(slice.name),
            serialization::makeCall("vec4", {integer(slice.rect.x), integer(slice.rect.y), integer(slice.rect.width), integer(slice.rect.height)})};
        if (slice.pivot)
        {
            arguments.push_back(
                serialization::makeCall("vec2", {serialization::shortestNumber(slice.pivot->x), serialization::shortestNumber(slice.pivot->y)}));
        }
        if (slice.border)
        {
            const math::Vec4 border = *slice.border;
            arguments.push_back(serialization::makeCall("vec4", {serialization::shortestNumber(border.x), serialization::shortestNumber(border.y),
                                                                 serialization::shortestNumber(border.z), serialization::shortestNumber(border.w)}));
        }
        list.push_back(serialization::makeCall("slice", std::move(arguments)));
    }
    return serialization::makeCall("list", std::move(list));
}

std::optional<PixelRect> visiblePixels(const Image& image, const PixelRect& within)
{
    const std::uint32_t right = std::min(within.x + within.width, image.width);
    const std::uint32_t bottom = std::min(within.y + within.height, image.height);
    std::optional<PixelRect> visible;
    for (std::uint32_t y = within.y; y < bottom; ++y)
    {
        for (std::uint32_t x = within.x; x < right; ++x)
        {
            if (isVisible(image, x, y))
            {
                const PixelRect pixel{.x = x, .y = y, .width = 1, .height = 1};
                visible = visible ? joined(*visible, pixel) : pixel;
            }
        }
    }
    return visible;
}

std::vector<PixelRect> cutCells(const Image& image, const SpriteCells& cells)
{
    std::vector<PixelRect> cut;
    if (cells.width == 0 || cells.height == 0)
    {
        return cut;
    }
    for (std::uint64_t y = cells.offsetY; y + cells.height <= image.height; y += static_cast<std::uint64_t>(cells.height) + cells.gapY)
    {
        for (std::uint64_t x = cells.offsetX; x + cells.width <= image.width; x += static_cast<std::uint64_t>(cells.width) + cells.gapX)
        {
            const PixelRect cell{.x = static_cast<std::uint32_t>(x),
                                 .y = static_cast<std::uint32_t>(y),
                                 .width = cells.width,
                                 .height = cells.height};
            if (visiblePixels(image, cell))
            {
                cut.push_back(cell);
            }
        }
    }
    return cut;
}

std::vector<PixelRect> findSprites(const Image& image, std::uint32_t gap)
{
    // Each drawing whose pixels touch, by their sides or their corners.
    std::vector<PixelRect> found;
    std::vector<bool> seen(static_cast<std::size_t>(image.width) * image.height);
    std::vector<std::pair<std::uint32_t, std::uint32_t>> waiting;
    for (std::uint32_t startY = 0; startY < image.height; ++startY)
    {
        for (std::uint32_t startX = 0; startX < image.width; ++startX)
        {
            if (seen[static_cast<std::size_t>(startY) * image.width + startX] || !isVisible(image, startX, startY))
            {
                continue;
            }
            PixelRect drawing{.x = startX, .y = startY, .width = 1, .height = 1};
            seen[static_cast<std::size_t>(startY) * image.width + startX] = true;
            waiting.emplace_back(startX, startY);
            while (!waiting.empty())
            {
                const auto [x, y] = waiting.back();
                waiting.pop_back();
                drawing = joined(drawing, {.x = x, .y = y, .width = 1, .height = 1});
                for (std::uint32_t nextY = y > 0 ? y - 1 : 0; nextY <= std::min(y + 1, image.height - 1); ++nextY)
                {
                    for (std::uint32_t nextX = x > 0 ? x - 1 : 0; nextX <= std::min(x + 1, image.width - 1); ++nextX)
                    {
                        const std::size_t pixel = static_cast<std::size_t>(nextY) * image.width + nextX;
                        if (!seen[pixel] && isVisible(image, nextX, nextY))
                        {
                            seen[pixel] = true;
                            waiting.emplace_back(nextX, nextY);
                        }
                    }
                }
            }
            found.push_back(drawing);
        }
    }

    // Those that are close join, which may bring them close to others.
    for (bool changed = true; changed;)
    {
        changed = false;
        for (std::size_t first = 0; first < found.size(); ++first)
        {
            for (std::size_t second = first + 1; second < found.size();)
            {
                if (near(found[first], found[second], gap))
                {
                    found[first] = joined(found[first], found[second]);
                    found.erase(found.begin() + static_cast<std::ptrdiff_t>(second));
                    changed = true;
                }
                else
                {
                    ++second;
                }
            }
        }
    }

    // Row by row, as one reads a sheet: a row is what has its middle beside its highest drawing.
    std::ranges::sort(found, {}, [](const PixelRect& rect) { return std::pair(rect.y, rect.x); });
    for (auto row = found.begin(); row != found.end();)
    {
        const std::uint32_t bottom = row->y + row->height;
        const auto next = std::stable_partition(row, found.end(), [&](const PixelRect& rect) { return rect.y + rect.height / 2 < bottom; });
        std::sort(row, next, [](const PixelRect& first, const PixelRect& second) { return first.x < second.x; });
        row = next;
    }
    return found;
}

core::Result<Image> readSheet(const std::filesystem::path& file, bool hiddenLayers)
{
    const core::Result<std::vector<std::byte>> bytes = core::readBinaryFile(file);
    if (!bytes)
    {
        return std::unexpected(bytes.error());
    }
    const Importer* const importer = findImporterForExtension(core::toUtf8(file.extension()));
    if (importer == nullptr || importer->name != "aseprite")
    {
        return decodeImage(*bytes);
    }
    const core::Result<AsepriteData> sprite = parseAseprite(*bytes);
    if (!sprite)
    {
        return std::unexpected(sprite.error());
    }
    return drawAsepriteFrame(*sprite, 0, drawnLayers(*sprite, hiddenLayers));
}

} // namespace devex::asset
