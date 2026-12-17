#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

// Writes the files of Aseprite the tests read, field by field as their description lays them out. Their pixels are in blocks
// of deflate that are not compressed, which any decoder reads.
namespace devex::test {

using AsepriteColor = std::array<std::uint8_t, 4>;

class AsepriteBytes
{
public:
    template <typename T>
    AsepriteBytes& put(T value)
    {
        for (std::size_t byte = 0; byte < sizeof(T); ++byte)
        {
            data.push_back(static_cast<std::byte>(static_cast<std::uint64_t>(value) >> (byte * 8)));
        }
        return *this;
    }
    AsepriteBytes& u8(std::uint32_t value) { return put(static_cast<std::uint8_t>(value)); }
    AsepriteBytes& u16(std::uint32_t value) { return put(static_cast<std::uint16_t>(value)); }
    AsepriteBytes& u32(std::uint32_t value) { return put(value); }
    AsepriteBytes& i16(int value) { return put(static_cast<std::int16_t>(value)); }
    AsepriteBytes& i32(std::int32_t value) { return put(value); }
    AsepriteBytes& zeros(std::size_t count)
    {
        data.insert(data.end(), count, std::byte{0});
        return *this;
    }
    AsepriteBytes& text(std::string_view value)
    {
        u16(static_cast<std::uint32_t>(value.size()));
        for (const char letter : value)
        {
            u8(static_cast<std::uint8_t>(letter));
        }
        return *this;
    }
    AsepriteBytes& bytes(std::span<const std::byte> more)
    {
        data.insert(data.end(), more.begin(), more.end());
        return *this;
    }

    std::vector<std::byte> data;
};

[[nodiscard]] inline std::vector<std::byte> zlibStored(std::span<const std::byte> bytes)
{
    AsepriteBytes packed;
    packed.u8(0x78).u8(0x01);
    std::uint32_t low = 1;
    std::uint32_t high = 0;
    for (const std::byte byte : bytes)
    {
        low = (low + std::to_integer<std::uint32_t>(byte)) % 65521;
        high = (high + low) % 65521;
    }
    for (std::size_t at = 0; at < bytes.size();)
    {
        const std::size_t size = std::min<std::size_t>(bytes.size() - at, 65535);
        packed.u8(at + size == bytes.size() ? 1 : 0);
        packed.u16(static_cast<std::uint32_t>(size)).u16(static_cast<std::uint32_t>(~size & 0xFFFF));
        packed.bytes(bytes.subspan(at, size));
        at += size;
    }
    const std::uint32_t check = (high << 16) | low;
    packed.u8(check >> 24).u8(check >> 16).u8(check >> 8).u8(check);
    return std::move(packed.data);
}

struct AsepriteLayerSettings
{
    // 1: visible. 8: the background. 64: a reference.
    std::uint32_t flags = 1;
    // 1: a group. 2: tiles.
    std::uint32_t type = 0;
    std::uint32_t level = 0;
    std::uint32_t blend = 0;
    std::uint32_t opacity = 255;
    std::uint32_t tileset = 0;
};

struct AsepriteTagSettings
{
    std::string_view name;
    std::uint32_t from = 0;
    std::uint32_t to = 0;
    std::uint32_t direction = 0;
    std::uint32_t repeat = 0;
};

class AsepriteWriter
{
public:
    // The flags of the header: 1 for the opacity of the layers, 2 for groups that blend.
    AsepriteWriter(std::uint32_t width, std::uint32_t height, std::uint32_t depth = 32, std::uint32_t flags = 1)
        : m_width(width)
        , m_height(height)
        , m_depth(depth)
        , m_flags(flags)
    {
    }

    void frame(std::uint32_t milliseconds = 100)
    {
        m_frames.push_back({.duration = milliseconds, .chunks = {}, .count = 0});
    }

    void chunk(std::uint32_t type, const AsepriteBytes& content)
    {
        Frame& last = m_frames.back();
        last.chunks.u32(static_cast<std::uint32_t>(content.data.size()) + 6).u16(type).bytes(content.data);
        ++last.count;
    }

    void palette(std::span<const AsepriteColor> colors)
    {
        AsepriteBytes content;
        content.u32(static_cast<std::uint32_t>(colors.size())).u32(0).u32(static_cast<std::uint32_t>(colors.size()) - 1).zeros(8);
        for (const AsepriteColor& color : colors)
        {
            content.u16(0).u8(color[0]).u8(color[1]).u8(color[2]).u8(color[3]);
        }
        chunk(0x2019, content);
    }

    void layer(std::string_view name, const AsepriteLayerSettings& settings = {})
    {
        AsepriteBytes content;
        content.u16(settings.flags).u16(settings.type).u16(settings.level).zeros(4).u16(settings.blend).u8(settings.opacity).zeros(3);
        content.text(name);
        if (settings.type == 2)
        {
            content.u32(settings.tileset);
        }
        chunk(0x2004, content);
    }

    // Pixels as the depth of the file stores them.
    void cel(std::uint32_t layer, int x, int y, std::uint32_t width, std::uint32_t height, std::span<const std::byte> pixels,
             std::uint32_t opacity = 255, int zIndex = 0)
    {
        AsepriteBytes content = celHeader(layer, x, y, opacity, 2, zIndex);
        content.u16(width).u16(height).bytes(zlibStored(pixels));
        chunk(0x2005, content);
    }

    // A rectangle of one colour.
    void fill(std::uint32_t layer, int x, int y, std::uint32_t width, std::uint32_t height, const AsepriteColor& color,
              std::uint32_t opacity = 255, int zIndex = 0)
    {
        AsepriteBytes pixels;
        for (std::uint32_t pixel = 0; pixel < width * height; ++pixel)
        {
            pixels.u8(color[0]).u8(color[1]).u8(color[2]).u8(color[3]);
        }
        cel(layer, x, y, width, height, pixels.data, opacity, zIndex);
    }

    void linkedCel(std::uint32_t layer, std::uint32_t frame)
    {
        AsepriteBytes content = celHeader(layer, 0, 0, 255, 1, 0);
        content.u16(frame);
        chunk(0x2005, content);
    }

    void tileset(std::uint32_t id, std::uint32_t tileWidth, std::uint32_t tileHeight, std::uint32_t count, std::span<const std::byte> pixels)
    {
        const std::vector<std::byte> packed = zlibStored(pixels);
        AsepriteBytes content;
        content.u32(id).u32(2 | 4).u32(count).u16(tileWidth).u16(tileHeight).i16(1).zeros(14).text("Tiles");
        content.u32(static_cast<std::uint32_t>(packed.size())).bytes(packed);
        chunk(0x2023, content);
    }

    void tiles(std::uint32_t layer, std::uint32_t columns, std::uint32_t rows, std::span<const std::uint32_t> ids)
    {
        AsepriteBytes stored;
        for (const std::uint32_t id : ids)
        {
            stored.u32(id);
        }
        AsepriteBytes content = celHeader(layer, 0, 0, 255, 3, 0);
        content.u16(columns).u16(rows).u16(32).u32(0x1FFFFFFF).u32(0x20000000).u32(0x40000000).u32(0x80000000).zeros(10);
        content.bytes(zlibStored(stored.data));
        chunk(0x2005, content);
    }

    // The text of what was written last.
    void userText(std::string_view text)
    {
        AsepriteBytes content;
        content.u32(1).text(text);
        chunk(0x2020, content);
    }

    void tags(std::span<const AsepriteTagSettings> tags)
    {
        AsepriteBytes content;
        content.u16(static_cast<std::uint32_t>(tags.size())).zeros(8);
        for (const AsepriteTagSettings& tag : tags)
        {
            content.u16(tag.from).u16(tag.to).u8(tag.direction).u16(tag.repeat).zeros(6).zeros(4).text(tag.name);
        }
        chunk(0x2018, content);
    }

    // A slice with a nine-patch centre and a pivot.
    void slice(std::string_view name, std::array<std::int32_t, 4> rect, std::array<std::int32_t, 4> center, std::array<std::int32_t, 2> pivot)
    {
        AsepriteBytes content;
        content.u32(1).u32(1 | 2).u32(0).text(name).u32(0);
        content.i32(rect[0]).i32(rect[1]).i32(rect[2]).i32(rect[3]);
        content.i32(center[0]).i32(center[1]).i32(center[2]).i32(center[3]);
        content.i32(pivot[0]).i32(pivot[1]);
        chunk(0x2022, content);
    }

    [[nodiscard]] std::vector<std::byte> file(std::uint8_t transparentIndex = 0) const
    {
        AsepriteBytes frames;
        for (const Frame& frame : m_frames)
        {
            frames.u32(static_cast<std::uint32_t>(frame.chunks.data.size()) + 16).u16(0xF1FA).u16(frame.count).u16(frame.duration).zeros(2);
            frames.u32(frame.count).bytes(frame.chunks.data);
        }
        AsepriteBytes header;
        header.u32(static_cast<std::uint32_t>(frames.data.size()) + 128).u16(0xA5E0).u16(static_cast<std::uint32_t>(m_frames.size()));
        header.u16(m_width).u16(m_height).u16(m_depth).u32(m_flags).u16(100).zeros(8).u8(transparentIndex).zeros(3).u16(0);
        header.zeros(128 - header.data.size());
        header.bytes(frames.data);
        return std::move(header.data);
    }

private:
    struct Frame
    {
        std::uint32_t duration = 100;
        AsepriteBytes chunks;
        std::uint32_t count = 0;
    };

    [[nodiscard]] static AsepriteBytes celHeader(std::uint32_t layer, int x, int y, std::uint32_t opacity, std::uint32_t type, int zIndex)
    {
        AsepriteBytes content;
        content.u16(layer).i16(x).i16(y).u8(opacity).u16(type).i16(zIndex).zeros(5);
        return content;
    }

    std::uint32_t m_width;
    std::uint32_t m_height;
    std::uint32_t m_depth;
    std::uint32_t m_flags;
    std::vector<Frame> m_frames;
};

} // namespace devex::test
