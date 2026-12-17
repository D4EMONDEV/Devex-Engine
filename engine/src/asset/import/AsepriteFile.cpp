#include <devex/asset/import/AsepriteFile.hpp>

#include <devex/serialization/Binary.hpp>

#if defined(_MSC_VER)
#pragma warning(push, 0)
#endif
// The decoder of zlib that stb_image has for PNG, compiled in StbImage.cpp.
#include <stb_image.h>
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <string_view>
#include <utility>

namespace devex::asset {
namespace {

using serialization::BinaryReader;

constexpr std::uint16_t fileMagic = 0xA5E0;
constexpr std::uint16_t frameMagic = 0xF1FA;
constexpr std::size_t headerSize = 128;

enum class ChunkType : std::uint16_t
{
    OldPalette = 0x0004,
    OlderPalette = 0x0011,
    Layer = 0x2004,
    Cel = 0x2005,
    CelExtra = 0x2006,
    Tags = 0x2018,
    Palette = 0x2019,
    UserData = 0x2020,
    Slice = 0x2022,
    Tileset = 0x2023,
};

enum class CelType : std::uint16_t
{
    Raw = 0,
    Linked = 1,
    Compressed = 2,
    Tilemap = 3,
};

[[nodiscard]] std::unexpected<core::Error> damaged(std::string_view what)
{
    return core::makeError(core::ErrorCode::Parse, "the Aseprite file is damaged: {}", what);
}

// Text as these files hold it: its length on 16 bits, then its UTF-8.
[[nodiscard]] std::string readText(BinaryReader& reader)
{
    const auto length = reader.read<std::uint16_t>();
    if (reader.failed() || length > reader.remaining())
    {
        reader.fail();
        return {};
    }
    std::string text(length, '\0');
    reader.readBytes(std::as_writable_bytes(std::span(text.data(), text.size())));
    return text;
}

void skip(BinaryReader& reader, std::size_t bytes)
{
    std::array<std::byte, 32> ignored{};
    while (bytes > 0 && !reader.failed())
    {
        const std::size_t step = std::min(bytes, ignored.size());
        reader.readBytes(std::span(ignored).first(step));
        bytes -= step;
    }
}

[[nodiscard]] std::vector<std::byte> take(BinaryReader& reader, std::size_t bytes)
{
    if (bytes > reader.remaining())
    {
        reader.fail();
        return {};
    }
    std::vector<std::byte> taken(bytes);
    reader.readBytes(taken);
    return taken;
}

// Exactly `size` bytes out of zlib; empty when the data holds another size. A size that data this short cannot make is refused
// before it is given memory: deflate shrinks about a thousand times at most.
[[nodiscard]] std::vector<std::byte> inflate(std::span<const std::byte> packed, std::uint64_t size)
{
    constexpr std::uint64_t mostShrunk = 1040;
    constexpr auto limit = static_cast<std::uint64_t>(std::numeric_limits<int>::max());
    if (size == 0 || size > limit || packed.size() > limit || size > (packed.size() + 16) * mostShrunk)
    {
        return {};
    }
    std::vector<std::byte> bytes(static_cast<std::size_t>(size));
    const int made = stbi_zlib_decode_buffer(reinterpret_cast<char*>(bytes.data()), static_cast<int>(size),
                                             reinterpret_cast<const char*>(packed.data()), static_cast<int>(packed.size()));
    if (made != static_cast<int>(size))
    {
        return {};
    }
    return bytes;
}

using Color = std::array<std::uint8_t, 4>;

struct Tileset
{
    std::uint32_t tileWidth = 0;
    std::uint32_t tileHeight = 0;
    std::uint32_t count = 0;
    // Its tiles one under the other.
    Image image;
    // Tile 0 is the empty one, as in the files of today.
    bool zeroIsEmpty = true;
};

// What a file says, while it is read.
struct Reading
{
    AsepriteData sprite;
    std::uint32_t colorDepth = 32;
    std::uint8_t transparentIndex = 0;
    bool layersHaveOpacity = false;
    std::vector<Color> palette;
    bool hasNewPalette = false;
    std::map<std::uint32_t, Tileset> tilesets;
    // The tileset of each layer, and whether it is the background.
    std::vector<std::uint32_t> layerTilesets;
    std::vector<bool> layerBackgrounds;
    // The last layer of each level, which the next one may be in.
    std::vector<std::size_t> lastOfLevel;
    // The cel the next user data is about, if it is about one.
    std::optional<std::size_t> lastCel;
    // The cels by frame and layer, for those linked to them.
    std::map<std::pair<std::uint32_t, std::size_t>, std::size_t> celAt;

    [[nodiscard]] std::uint32_t bytesPerPixel() const noexcept
    {
        return colorDepth / 8;
    }

    // Pixels as the file stores them, into colours. On the background, the index of what is clear is a colour like another one.
    [[nodiscard]] Image toImage(std::span<const std::byte> pixels, std::uint32_t width, std::uint32_t height, bool background) const
    {
        const std::size_t count = static_cast<std::size_t>(width) * height;
        Image image{.width = width, .height = height, .rgba = std::vector<std::uint8_t>(count * 4)};
        const auto byteAt = [&](std::size_t index) { return std::to_integer<std::uint8_t>(pixels[index]); };
        for (std::size_t pixel = 0; pixel < count; ++pixel)
        {
            Color color{};
            if (colorDepth == 32)
            {
                color = {byteAt(pixel * 4), byteAt(pixel * 4 + 1), byteAt(pixel * 4 + 2), byteAt(pixel * 4 + 3)};
            }
            else if (colorDepth == 16)
            {
                const std::uint8_t value = byteAt(pixel * 2);
                color = {value, value, value, byteAt(pixel * 2 + 1)};
            }
            else if (const std::uint8_t index = byteAt(pixel); (background || index != transparentIndex) && index < palette.size())
            {
                color = palette[index];
            }
            std::ranges::copy(color, image.rgba.begin() + static_cast<std::ptrdiff_t>(pixel * 4));
        }
        return image;
    }
};

void readOldPalette(Reading& reading, BinaryReader& chunk, bool sixBits)
{
    if (reading.hasNewPalette)
    {
        return;
    }
    const auto packets = chunk.read<std::uint16_t>();
    std::size_t at = 0;
    for (std::uint32_t packet = 0; packet < packets && !chunk.failed(); ++packet)
    {
        at += chunk.read<std::uint8_t>();
        const auto written = chunk.read<std::uint8_t>();
        const std::size_t count = written == 0 ? 256 : written;
        for (std::size_t index = 0; index < count && !chunk.failed(); ++index, ++at)
        {
            Color color{255, 255, 255, 255};
            for (std::size_t channel = 0; channel < 3; ++channel)
            {
                const int value = chunk.read<std::uint8_t>();
                color[channel] = static_cast<std::uint8_t>(sixBits ? std::min(value, 63) * 255 / 63 : value);
            }
            if (at < 256)
            {
                reading.palette.resize(std::max(reading.palette.size(), at + 1));
                reading.palette[at] = color;
            }
        }
    }
}

void readPalette(Reading& reading, BinaryReader& chunk)
{
    const auto size = chunk.read<std::uint32_t>();
    const auto first = chunk.read<std::uint32_t>();
    const auto last = chunk.read<std::uint32_t>();
    skip(chunk, 8);
    if (chunk.failed())
    {
        return;
    }
    if (!std::exchange(reading.hasNewPalette, true))
    {
        reading.palette.clear();
    }
    // Pixels name 256 colours; a palette may hold more, to draw with.
    reading.palette.resize(std::min<std::size_t>(size, 256));
    for (std::uint64_t index = first; index <= last && !chunk.failed(); ++index)
    {
        const auto flags = chunk.read<std::uint16_t>();
        Color color{};
        chunk.readBytes(std::as_writable_bytes(std::span(color)));
        if ((flags & 1) != 0)
        {
            static_cast<void>(readText(chunk));
        }
        if (index < reading.palette.size())
        {
            reading.palette[static_cast<std::size_t>(index)] = color;
        }
    }
}

void readLayer(Reading& reading, BinaryReader& chunk)
{
    const auto flags = chunk.read<std::uint16_t>();
    const auto type = chunk.read<std::uint16_t>();
    const std::size_t level = chunk.read<std::uint16_t>();
    skip(chunk, 4);
    AsepriteLayer layer;
    layer.blend = chunk.read<std::uint16_t>();
    const auto opacity = chunk.read<std::uint8_t>();
    skip(chunk, 3);
    layer.name = readText(chunk);
    const std::uint32_t tileset = type == 2 ? chunk.read<std::uint32_t>() : 0;
    layer.group = type == 1;
    layer.visible = (flags & 1) != 0;
    layer.reference = (flags & 64) != 0;
    // Files that give no opacity leave any value there.
    layer.opacity = reading.layersHaveOpacity ? opacity : std::uint8_t{255};
    // In the last group one level above it.
    if (level > 0 && !reading.lastOfLevel.empty())
    {
        const std::size_t parent = reading.lastOfLevel[std::min(level, reading.lastOfLevel.size()) - 1];
        if (reading.sprite.layers[parent].group)
        {
            layer.parent = parent;
        }
    }
    reading.lastOfLevel.resize(std::min(level, reading.lastOfLevel.size()));
    reading.lastOfLevel.push_back(reading.sprite.layers.size());
    reading.sprite.layers.push_back(std::move(layer));
    reading.layerTilesets.push_back(tileset);
    reading.layerBackgrounds.push_back((flags & 8) != 0);
}

// The tiles of a map, drawn on one image.
[[nodiscard]] core::Result<Image> drawTiles(const Reading& reading, BinaryReader& chunk, std::size_t layer)
{
    const std::uint32_t columns = chunk.read<std::uint16_t>();
    const std::uint32_t rows = chunk.read<std::uint16_t>();
    const auto bits = chunk.read<std::uint16_t>();
    const auto idMask = chunk.read<std::uint32_t>();
    const auto flipX = chunk.read<std::uint32_t>();
    const auto flipY = chunk.read<std::uint32_t>();
    const auto flipDiagonal = chunk.read<std::uint32_t>();
    skip(chunk, 10);
    if (chunk.failed() || bits != 32)
    {
        return damaged("a map of tiles cannot be read");
    }
    const auto found = reading.tilesets.find(reading.layerTilesets[layer]);
    if (found == reading.tilesets.end())
    {
        return core::makeError(core::ErrorCode::Unsupported, "the layer \"{}\" uses a tileset of another file, which Devex does not read",
                               reading.sprite.layers[layer].name);
    }
    const Tileset& tileset = found->second;
    const std::uint64_t width = static_cast<std::uint64_t>(columns) * tileset.tileWidth;
    const std::uint64_t height = static_cast<std::uint64_t>(rows) * tileset.tileHeight;
    const std::vector<std::byte> bytes =
        inflate(take(chunk, chunk.remaining()), static_cast<std::uint64_t>(columns) * rows * sizeof(std::uint32_t));
    if (bytes.empty() || width > maxImageSize || height > maxImageSize)
    {
        return damaged("a map of tiles cannot be read");
    }
    BinaryReader tiles(bytes);
    Image image{.width = static_cast<std::uint32_t>(width), .height = static_cast<std::uint32_t>(height), .rgba = {}};
    image.rgba.resize(static_cast<std::size_t>(width * height * 4));
    for (std::uint32_t row = 0; row < rows; ++row)
    {
        for (std::uint32_t column = 0; column < columns; ++column)
        {
            const auto tile = tiles.read<std::uint32_t>();
            const std::uint32_t id = tile & idMask;
            if (id >= tileset.count || (tileset.zeroIsEmpty && id == 0))
            {
                continue;
            }
            for (std::uint32_t y = 0; y < tileset.tileHeight; ++y)
            {
                for (std::uint32_t x = 0; x < tileset.tileWidth; ++x)
                {
                    // The axes of the tile are exchanged first, then its sides.
                    std::uint32_t fromX = (tile & flipX) != 0 ? tileset.tileWidth - 1 - x : x;
                    std::uint32_t fromY = (tile & flipY) != 0 ? tileset.tileHeight - 1 - y : y;
                    if ((tile & flipDiagonal) != 0)
                    {
                        std::swap(fromX, fromY);
                    }
                    if (fromX >= tileset.tileWidth || fromY >= tileset.tileHeight)
                    {
                        continue;
                    }
                    const std::size_t from = (static_cast<std::size_t>(id) * tileset.tileHeight + fromY) * tileset.tileWidth + fromX;
                    const std::size_t to = (static_cast<std::size_t>(row) * tileset.tileHeight + y) * image.width +
                                           static_cast<std::size_t>(column) * tileset.tileWidth + x;
                    std::copy_n(tileset.image.rgba.begin() + static_cast<std::ptrdiff_t>(from * 4), 4,
                                image.rgba.begin() + static_cast<std::ptrdiff_t>(to * 4));
                }
            }
        }
    }
    return image;
}

[[nodiscard]] core::Result<void> readCel(Reading& reading, BinaryReader& chunk, std::uint32_t frame)
{
    AsepriteCel cel;
    cel.frame = frame;
    cel.layer = chunk.read<std::uint16_t>();
    cel.x = chunk.read<std::int16_t>();
    cel.y = chunk.read<std::int16_t>();
    cel.opacity = chunk.read<std::uint8_t>();
    const auto type = static_cast<CelType>(chunk.read<std::uint16_t>());
    cel.zIndex = chunk.read<std::int16_t>();
    skip(chunk, 5);
    if (chunk.failed() || cel.layer >= reading.sprite.layers.size())
    {
        return damaged("a cel is on a layer that does not exist");
    }
    switch (type)
    {
    case CelType::Linked: {
        const auto linked = reading.celAt.find({chunk.read<std::uint16_t>(), cel.layer});
        if (linked == reading.celAt.end())
        {
            return damaged("a cel is linked to none");
        }
        const AsepriteCel& source = reading.sprite.cels[linked->second];
        cel.image = source.image;
        cel.x = source.x;
        cel.y = source.y;
        cel.opacity = source.opacity;
        break;
    }
    case CelType::Raw:
    case CelType::Compressed: {
        const std::uint32_t width = chunk.read<std::uint16_t>();
        const std::uint32_t height = chunk.read<std::uint16_t>();
        const std::uint64_t size = static_cast<std::uint64_t>(width) * height * reading.bytesPerPixel();
        if (chunk.failed() || size == 0)
        {
            return damaged("a cel has no size");
        }
        const std::vector<std::byte> stored = take(chunk, chunk.remaining());
        const std::vector<std::byte> pixels = type == CelType::Compressed ? inflate(stored, size) : stored;
        if (pixels.size() < size)
        {
            return damaged("the pixels of a cel cannot be read");
        }
        cel.image = std::make_shared<const Image>(reading.toImage(pixels, width, height, reading.layerBackgrounds[cel.layer]));
        break;
    }
    case CelType::Tilemap: {
        core::Result<Image> image = drawTiles(reading, chunk, cel.layer);
        if (!image)
        {
            return std::unexpected(image.error());
        }
        cel.image = std::make_shared<const Image>(std::move(*image));
        break;
    }
    default:
        return core::makeError(core::ErrorCode::Unsupported, "the Aseprite file needs a newer version of Devex: a cel of type {}",
                               static_cast<int>(type));
    }
    reading.lastCel = reading.sprite.cels.size();
    reading.celAt[{frame, cel.layer}] = reading.sprite.cels.size();
    reading.sprite.cels.push_back(std::move(cel));
    return {};
}

void readTags(Reading& reading, BinaryReader& chunk)
{
    const auto count = chunk.read<std::uint16_t>();
    skip(chunk, 8);
    for (std::uint32_t index = 0; index < count && !chunk.failed(); ++index)
    {
        AsepriteTag tag;
        tag.from = chunk.read<std::uint16_t>();
        tag.to = chunk.read<std::uint16_t>();
        tag.direction = static_cast<AsepriteDirection>(std::min<std::uint8_t>(chunk.read<std::uint8_t>(), 3));
        tag.repeat = chunk.read<std::uint16_t>();
        skip(chunk, 10);
        tag.name = readText(chunk);
        if (!chunk.failed())
        {
            reading.sprite.tags.push_back(std::move(tag));
        }
    }
}

void readSlice(Reading& reading, BinaryReader& chunk)
{
    const auto keys = chunk.read<std::uint32_t>();
    const auto flags = chunk.read<std::uint32_t>();
    skip(chunk, 4);
    const std::string name = readText(chunk);
    for (std::uint32_t key = 0; key < keys && !chunk.failed(); ++key)
    {
        AsepriteSlice slice;
        slice.name = name;
        slice.frame = chunk.read<std::uint32_t>();
        slice.x = chunk.read<std::int32_t>();
        slice.y = chunk.read<std::int32_t>();
        slice.width = chunk.read<std::uint32_t>();
        slice.height = chunk.read<std::uint32_t>();
        if ((flags & 1) != 0)
        {
            const auto x = static_cast<float>(chunk.read<std::int32_t>());
            const auto y = static_cast<float>(chunk.read<std::int32_t>());
            const auto width = static_cast<float>(chunk.read<std::uint32_t>());
            const auto height = static_cast<float>(chunk.read<std::uint32_t>());
            slice.center = math::Vec4{x, y, width, height};
        }
        if ((flags & 2) != 0)
        {
            const auto x = static_cast<float>(chunk.read<std::int32_t>());
            const auto y = static_cast<float>(chunk.read<std::int32_t>());
            slice.pivot = math::Vec2{x, y};
        }
        // A key without a size hides the slice.
        if (!chunk.failed() && slice.width > 0 && slice.height > 0)
        {
            reading.sprite.slices.push_back(std::move(slice));
            return;
        }
    }
}

[[nodiscard]] core::Result<void> readTileset(Reading& reading, BinaryReader& chunk)
{
    const auto id = chunk.read<std::uint32_t>();
    const auto flags = chunk.read<std::uint32_t>();
    Tileset tileset;
    tileset.count = chunk.read<std::uint32_t>();
    tileset.tileWidth = chunk.read<std::uint16_t>();
    tileset.tileHeight = chunk.read<std::uint16_t>();
    tileset.zeroIsEmpty = (flags & 4) != 0;
    skip(chunk, 16);
    static_cast<void>(readText(chunk));
    if ((flags & 1) != 0)
    {
        skip(chunk, 8);
    }
    // The tiles of a tileset of another file are there.
    if ((flags & 2) == 0)
    {
        return {};
    }
    const auto packed = chunk.read<std::uint32_t>();
    const std::uint64_t height = static_cast<std::uint64_t>(tileset.tileHeight) * tileset.count;
    if (chunk.failed() || height > std::numeric_limits<std::uint32_t>::max())
    {
        return damaged("a tileset cannot be read");
    }
    const std::uint64_t size = height <= std::numeric_limits<int>::max() ? height * tileset.tileWidth * reading.bytesPerPixel() : 0;
    const std::vector<std::byte> bytes = inflate(take(chunk, packed), size);
    if (bytes.empty())
    {
        return damaged("the tiles of a tileset cannot be read");
    }
    tileset.image = reading.toImage(bytes, tileset.tileWidth, static_cast<std::uint32_t>(height), false);
    reading.tilesets[id] = std::move(tileset);
    return {};
}

[[nodiscard]] core::Result<void> readChunk(Reading& reading, ChunkType type, BinaryReader& chunk, std::uint32_t frame)
{
    // User data is about what comes right before it; what a cel says more is still about the cel.
    const std::optional<std::size_t> cel = reading.lastCel;
    if (type != ChunkType::CelExtra)
    {
        reading.lastCel.reset();
    }
    switch (type)
    {
    case ChunkType::OldPalette:
    case ChunkType::OlderPalette:
        readOldPalette(reading, chunk, type == ChunkType::OlderPalette);
        break;
    case ChunkType::Palette:
        readPalette(reading, chunk);
        break;
    case ChunkType::Layer:
        readLayer(reading, chunk);
        break;
    case ChunkType::Cel:
        return readCel(reading, chunk, frame);
    case ChunkType::Tags:
        readTags(reading, chunk);
        break;
    case ChunkType::UserData:
        if (cel && (chunk.read<std::uint32_t>() & 1) != 0)
        {
            reading.sprite.cels[*cel].text = readText(chunk);
        }
        break;
    case ChunkType::Slice:
        readSlice(reading, chunk);
        break;
    case ChunkType::Tileset:
        return readTileset(reading, chunk);
    default:
        // Colour profiles, masks, and what newer files add.
        return {};
    }
    if (chunk.failed())
    {
        return damaged("it ends too early");
    }
    return {};
}

// --- Drawing

[[nodiscard]] float luminosity(math::Vec3 color) noexcept
{
    return 0.3f * color.r + 0.59f * color.g + 0.11f * color.b;
}

[[nodiscard]] float saturation(math::Vec3 color) noexcept
{
    return std::max({color.r, color.g, color.b}) - std::min({color.r, color.g, color.b});
}

[[nodiscard]] math::Vec3 withLuminosity(math::Vec3 color, float wanted) noexcept
{
    color += math::Vec3{wanted - luminosity(color)};
    const math::Vec3 light{luminosity(color)};
    const float least = std::min({color.r, color.g, color.b});
    const float most = std::max({color.r, color.g, color.b});
    if (least < 0.0f)
    {
        color = light + (color - light) * (light.r / (light.r - least));
    }
    if (most > 1.0f)
    {
        color = light + (color - light) * ((1.0f - light.r) / (most - light.r));
    }
    return color;
}

[[nodiscard]] math::Vec3 withSaturation(math::Vec3 color, float wanted) noexcept
{
    const float range = saturation(color);
    const math::Vec3 least{std::min({color.r, color.g, color.b})};
    return range > 0.0f ? (color - least) * (wanted / range) : math::Vec3{0.0f};
}

[[nodiscard]] float hardLight(float back, float source) noexcept
{
    return source <= 0.5f ? 2.0f * back * source : 1.0f - 2.0f * (1.0f - back) * (1.0f - source);
}

// A channel of a colour blended with the one behind it, as Aseprite numbers its modes.
[[nodiscard]] float blendChannel(std::uint16_t mode, float back, float source) noexcept
{
    switch (mode)
    {
    case 1: // Multiply
        return back * source;
    case 2: // Screen
        return back + source - back * source;
    case 3: // Overlay
        return hardLight(source, back);
    case 4: // Darken
        return std::min(back, source);
    case 5: // Lighten
        return std::max(back, source);
    case 6: // Colour dodge
        return back <= 0.0f ? 0.0f : back >= 1.0f - source ? 1.0f : back / (1.0f - source);
    case 7: // Colour burn
        return back >= 1.0f ? 1.0f : 1.0f - back >= source ? 0.0f : 1.0f - (1.0f - back) / source;
    case 8: // Hard light
        return hardLight(back, source);
    case 9: { // Soft light
        const float curve = back <= 0.25f ? ((16.0f * back - 12.0f) * back + 4.0f) * back : std::sqrt(back);
        return source <= 0.5f ? back - (1.0f - 2.0f * source) * back * (1.0f - back) : back + (2.0f * source - 1.0f) * (curve - back);
    }
    case 10: // Difference
        return std::abs(back - source);
    case 11: // Exclusion
        return back + source - 2.0f * back * source;
    case 16: // Addition
        return std::min(back + source, 1.0f);
    case 17: // Subtract
        return std::max(back - source, 0.0f);
    case 18: // Divide
        return back <= 0.0f ? 0.0f : back >= source ? 1.0f : back / source;
    default:
        return source;
    }
}

[[nodiscard]] math::Vec3 blendColors(std::uint16_t mode, math::Vec3 back, math::Vec3 source) noexcept
{
    switch (mode)
    {
    case 12: // Hue
        return withLuminosity(withSaturation(source, saturation(back)), luminosity(back));
    case 13: // Saturation
        return withLuminosity(withSaturation(back, saturation(source)), luminosity(back));
    case 14: // Colour
        return withLuminosity(source, luminosity(back));
    case 15: // Luminosity
        return withLuminosity(back, luminosity(source));
    default:
        return {blendChannel(mode, back.r, source.r), blendChannel(mode, back.g, source.g), blendChannel(mode, back.b, source.b)};
    }
}

// Draws an image on the canvas, without what leaves it.
void drawOver(Image& canvas, const Image& image, std::int64_t left, std::int64_t top, std::uint16_t mode, float opacity)
{
    const std::int64_t right = std::min<std::int64_t>(left + image.width, canvas.width);
    const std::int64_t bottom = std::min<std::int64_t>(top + image.height, canvas.height);
    for (std::int64_t y = std::max<std::int64_t>(top, 0); y < bottom; ++y)
    {
        for (std::int64_t x = std::max<std::int64_t>(left, 0); x < right; ++x)
        {
            const std::uint8_t* const source = &image.rgba[static_cast<std::size_t>((y - top) * image.width + (x - left)) * 4];
            std::uint8_t* const back = &canvas.rgba[static_cast<std::size_t>(y * canvas.width + x) * 4];
            const float alpha = static_cast<float>(source[3]) / 255.0f * opacity;
            if (alpha <= 0.0f)
            {
                continue;
            }
            if (back[3] == 0 || (mode == 0 && alpha >= 1.0f))
            {
                std::copy_n(source, 3, back);
                back[3] = static_cast<std::uint8_t>(std::lround(alpha * 255.0f));
                continue;
            }
            const float backAlpha = static_cast<float>(back[3]) / 255.0f;
            const math::Vec3 over = math::Vec3{source[0], source[1], source[2]} / 255.0f;
            const math::Vec3 under = math::Vec3{back[0], back[1], back[2]} / 255.0f;
            // A mode blends with what is behind as much as that covers.
            const math::Vec3 blended = mode == 0 ? over : over + (blendColors(mode, under, over) - over) * backAlpha;
            const float total = alpha + backAlpha * (1.0f - alpha);
            const math::Vec3 color = (blended * alpha + under * (backAlpha * (1.0f - alpha))) / total;
            for (int channel = 0; channel < 3; ++channel)
            {
                back[channel] = static_cast<std::uint8_t>(std::lround(std::clamp(color[channel], 0.0f, 1.0f) * 255.0f));
            }
            back[3] = static_cast<std::uint8_t>(std::lround(total * 255.0f));
        }
    }
}

// What a canvas is made of: cels, and groups that blend as one image.
struct Drawn
{
    // From the bottom to the top; the index of a cel settles what its layer leaves equal.
    std::int64_t order = 0;
    std::int64_t zIndex = 0;
    const AsepriteCel* cel = nullptr;
    std::size_t group = 0;
};

// What a group holds, or the top without one; the whole file at once when its groups do not blend by themselves.
[[nodiscard]] Image drawGroup(const AsepriteData& sprite, std::span<const AsepriteCel* const> cels, const std::vector<bool>& layers,
                              std::optional<std::size_t> group)
{
    std::vector<Drawn> drawn;
    for (const AsepriteCel* const cel : cels)
    {
        if (!sprite.groupsBlend || sprite.layers[cel->layer].parent == group)
        {
            drawn.push_back({.order = static_cast<std::int64_t>(cel->layer) + cel->zIndex, .zIndex = cel->zIndex, .cel = cel});
        }
    }
    for (std::size_t layer = 0; sprite.groupsBlend && layer < sprite.layers.size(); ++layer)
    {
        if (sprite.layers[layer].group && layers[layer] && sprite.layers[layer].parent == group)
        {
            drawn.push_back({.order = static_cast<std::int64_t>(layer), .group = layer});
        }
    }
    std::ranges::stable_sort(drawn, {}, [](const Drawn& item) { return std::pair(item.order, item.zIndex); });
    Image canvas{.width = sprite.width, .height = sprite.height, .rgba = {}};
    canvas.rgba.resize(static_cast<std::size_t>(sprite.width) * sprite.height * 4);
    for (const Drawn& item : drawn)
    {
        const AsepriteLayer& layer = sprite.layers[item.cel != nullptr ? item.cel->layer : item.group];
        const float opacity = static_cast<float>(layer.opacity) / 255.0f;
        if (item.cel != nullptr)
        {
            drawOver(canvas, *item.cel->image, item.cel->x, item.cel->y, layer.blend,
                     opacity * static_cast<float>(item.cel->opacity) / 255.0f);
        }
        else
        {
            drawOver(canvas, drawGroup(sprite, cels, layers, item.group), 0, 0, layer.blend, opacity);
        }
    }
    return canvas;
}

} // namespace

core::Result<AsepriteData> parseAseprite(std::span<const std::byte> bytes)
{
    Reading reading;
    AsepriteData& sprite = reading.sprite;
    BinaryReader header(bytes);
    skip(header, 4);
    const auto magic = header.read<std::uint16_t>();
    if (bytes.size() < headerSize || magic != fileMagic)
    {
        return core::makeError(core::ErrorCode::Parse, "this is not a file of Aseprite");
    }
    const std::uint32_t frames = header.read<std::uint16_t>();
    sprite.width = header.read<std::uint16_t>();
    sprite.height = header.read<std::uint16_t>();
    reading.colorDepth = header.read<std::uint16_t>();
    const auto flags = header.read<std::uint32_t>();
    const std::uint32_t speed = header.read<std::uint16_t>();
    skip(header, 8);
    reading.transparentIndex = header.read<std::uint8_t>();
    if (reading.colorDepth != 32 && reading.colorDepth != 16 && reading.colorDepth != 8)
    {
        return core::makeError(core::ErrorCode::Unsupported, "Devex does not read Aseprite files of {} bits per pixel", reading.colorDepth);
    }
    if (frames == 0 || sprite.width == 0 || sprite.height == 0 || sprite.width > maxImageSize || sprite.height > maxImageSize)
    {
        return core::makeError(core::ErrorCode::Unsupported, "a drawing of {}x{} pixels and {} frames cannot be imported", sprite.width,
                               sprite.height, frames);
    }
    reading.layersHaveOpacity = (flags & 1) != 0;
    sprite.groupsBlend = (flags & 2) != 0;

    std::size_t at = headerSize;
    for (std::uint32_t frame = 0; frame < frames; ++frame)
    {
        BinaryReader frameHeader(bytes.subspan(at));
        const std::size_t frameSize = frameHeader.read<std::uint32_t>();
        const auto mark = frameHeader.read<std::uint16_t>();
        const std::uint32_t oldCount = frameHeader.read<std::uint16_t>();
        const std::uint32_t duration = frameHeader.read<std::uint16_t>();
        skip(frameHeader, 2);
        const auto newCount = frameHeader.read<std::uint32_t>();
        if (frameHeader.failed() || mark != frameMagic || frameSize < 16 || frameSize > bytes.size() - at)
        {
            return damaged("a frame cannot be read");
        }
        sprite.durations.push_back(duration > 0 ? duration : speed > 0 ? speed : 100);
        const std::size_t frameEnd = at + frameSize;
        const std::uint32_t chunks = newCount > 0 ? newCount : oldCount;
        at += 16;
        for (std::uint32_t index = 0; index < chunks && at < frameEnd; ++index)
        {
            BinaryReader chunkHeader(bytes.subspan(at, frameEnd - at));
            const std::size_t chunkSize = chunkHeader.read<std::uint32_t>();
            const auto type = static_cast<ChunkType>(chunkHeader.read<std::uint16_t>());
            if (chunkHeader.failed() || chunkSize < 6 || chunkSize > frameEnd - at)
            {
                return damaged("a part of a frame cannot be read");
            }
            BinaryReader chunk(bytes.subspan(at + 6, chunkSize - 6));
            if (core::Result<void> read = readChunk(reading, type, chunk, frame); !read)
            {
                return std::unexpected(read.error());
            }
            at += chunkSize;
        }
        at = frameEnd;
    }
    for (AsepriteTag& tag : sprite.tags)
    {
        tag.from = std::min(tag.from, frames - 1);
        tag.to = std::clamp(tag.to, tag.from, frames - 1);
    }
    return std::move(reading.sprite);
}

std::vector<bool> drawnLayers(const AsepriteData& sprite, bool hiddenToo)
{
    std::vector<bool> drawn(sprite.layers.size());
    for (std::size_t index = 0; index < sprite.layers.size(); ++index)
    {
        // A group comes before what it holds.
        const AsepriteLayer& layer = sprite.layers[index];
        drawn[index] = !layer.reference && (layer.visible || hiddenToo) && (!layer.parent || drawn[*layer.parent]);
    }
    return drawn;
}

Image drawAsepriteFrame(const AsepriteData& sprite, std::uint32_t frame, const std::vector<bool>& layers)
{
    std::vector<const AsepriteCel*> cels;
    for (const AsepriteCel& cel : sprite.cels)
    {
        if (cel.frame == frame && layers[cel.layer] && cel.image != nullptr)
        {
            cels.push_back(&cel);
        }
    }
    return drawGroup(sprite, cels, layers, std::nullopt);
}

std::vector<std::uint32_t> framesOf(const AsepriteTag& tag)
{
    // A count nobody asks for would only fill the memory.
    constexpr std::uint32_t mostRepeats = 100;
    const std::uint32_t count = tag.to - tag.from + 1;
    const bool pingPong = count > 1 && (tag.direction == AsepriteDirection::PingPong || tag.direction == AsepriteDirection::PingPongReverse);
    const bool backwards = tag.direction == AsepriteDirection::Reverse || tag.direction == AsepriteDirection::PingPongReverse;
    const std::uint32_t ways = tag.repeat > 0 ? std::min(tag.repeat, mostRepeats) : pingPong ? 2 : 1;
    std::vector<std::uint32_t> frames;
    for (std::uint32_t way = 0; way < ways; ++way)
    {
        const bool reversed = backwards != (pingPong && way % 2 == 1);
        // A ping-pong shows its ends once as it turns back.
        for (std::uint32_t index = pingPong && way > 0 ? 1 : 0; index < count; ++index)
        {
            frames.push_back(reversed ? tag.to - index : tag.from + index);
        }
    }
    // The end it comes back to is the one it starts again from.
    if (pingPong && tag.repeat == 0)
    {
        frames.pop_back();
    }
    return frames;
}

} // namespace devex::asset
