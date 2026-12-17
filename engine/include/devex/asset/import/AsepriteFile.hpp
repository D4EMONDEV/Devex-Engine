#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/import/TextureProcessing.hpp>
#include <devex/core/Error.hpp>
#include <devex/math/Math.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

// The files of Aseprite, .aseprite and .ase: the layers and the frames of a drawing, with the tags that name its animations
// and the slices that name its regions. Read as the description that Aseprite publishes of them says.
namespace devex::asset {

struct DEVEX_API AsepriteLayer
{
    std::string name;
    // The group that holds it, by its place in the layers; none at the top.
    std::optional<std::size_t> parent;
    bool group = false;
    bool visible = true;
    // Drawn over in Aseprite, never a part of the image.
    bool reference = false;
    // As the files number them: 0 is normal.
    std::uint16_t blend = 0;
    std::uint8_t opacity = 255;
};

// The drawing of a layer on a frame.
struct DEVEX_API AsepriteCel
{
    std::uint32_t frame = 0;
    std::size_t layer = 0;
    // Where its top-left pixel is on the canvas, which it may leave.
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::uint8_t opacity = 255;
    // Draws it that many layers above its own.
    std::int32_t zIndex = 0;
    // Shared by the cels linked to it.
    std::shared_ptr<const Image> image;
    // The text of its user data.
    std::string text;
};

enum class AsepriteDirection : std::uint8_t
{
    Forward,
    Reverse,
    PingPong,
    PingPongReverse,
};

// Frames that make an animation, the last one included.
struct DEVEX_API AsepriteTag
{
    std::string name;
    std::uint32_t from = 0;
    std::uint32_t to = 0;
    AsepriteDirection direction = AsepriteDirection::Forward;
    // How many times it plays; 0 for without end. Each way of a ping-pong counts for one.
    std::uint32_t repeat = 0;
};

// A named region of the canvas, as the first key that shows it places it.
struct DEVEX_API AsepriteSlice
{
    std::string name;
    std::uint32_t frame = 0;
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    // The middle of a nine-patch, from the corner of the slice: x, y, width and height.
    std::optional<math::Vec4> center;
    // From the top-left corner of the slice, in pixels.
    std::optional<math::Vec2> pivot;
};

// The tiles the layers of tiles are made of.
struct DEVEX_API AsepriteTileset
{
    std::string name;
    std::uint32_t tileWidth = 0;
    std::uint32_t tileHeight = 0;
    std::uint32_t count = 0;
    // Its tiles one under the other.
    Image image;
    // Tile 0 is the empty one, as in the files of today.
    bool zeroIsEmpty = true;
};

struct DEVEX_API AsepriteData
{
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    // How long each frame stays, in milliseconds: one for each frame.
    std::vector<std::uint32_t> durations;
    // From the bottom one to the top one, each group before what it holds.
    std::vector<AsepriteLayer> layers;
    std::vector<AsepriteCel> cels;
    std::vector<AsepriteTag> tags;
    std::vector<AsepriteSlice> slices;
    std::vector<AsepriteTileset> tilesets;
    // Groups blend as one image, with an opacity of their own.
    bool groupsBlend = false;
};

[[nodiscard]] DEVEX_API core::Result<AsepriteData> parseAseprite(std::span<const std::byte> bytes);

// Whether each layer is drawn: visible, as the groups around it, and not a reference. The hidden ones too when asked for.
[[nodiscard]] DEVEX_API std::vector<bool> drawnLayers(const AsepriteData& sprite, bool hiddenToo = false);

// A frame as Aseprite shows it, with the layers given alone.
[[nodiscard]] DEVEX_API Image drawAsepriteFrame(const AsepriteData& sprite, std::uint32_t frame, const std::vector<bool>& layers);

// The frames a tag plays, in order: there and back for a ping-pong, as many times as it repeats, one hundred at most.
[[nodiscard]] DEVEX_API std::vector<std::uint32_t> framesOf(const AsepriteTag& tag);

} // namespace devex::asset
