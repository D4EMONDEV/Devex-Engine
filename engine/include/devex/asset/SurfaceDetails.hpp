#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/AssetId.hpp>
#include <devex/math/Math.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace devex::asset {

struct MaterialData;

// Where the textures of a surface lie: by the coordinates of the mesh, or projected along three axes, those of the object or
// of the world, for what has no good coordinates. Stored: never reorder.
enum class TriplanarMode : std::uint8_t
{
    Off = 0,
    Local = 1,
    World = 2,
};

// How the detail textures go over the surface, as Godot's Detail Blend Mode. Stored: never reorder.
enum class DetailBlend : std::uint8_t
{
    Mix = 0,
    Add = 1,
    Subtract = 2,
    Multiply = 3,
};

// What the standard surface can do past its colour, its metal and its relief, as the StandardMaterial3D of Godot. Everything is
// off at first: a material that leaves it so draws with the simple pipeline, as fast as if none of this existed.
struct DEVEX_API SurfaceDetails
{
    // The reflection of what is no metal: 0.5 is 4% facing the viewer, as most things have.
    float specular = 0.5f;
    // Shows its colour and its emission, whatever the light.
    bool unshaded = false;
    bool receiveShadows = true;
    // Multiplies the base colour by the colours of the vertices.
    bool vertexColor = false;

    // How many times the textures repeat over the coordinates of the mesh, and how far they slide.
    math::Vec2 uvScale{1.0f};
    math::Vec2 uvOffset{0.0f};
    TriplanarMode triplanar = TriplanarMode::Off;
    // How fast one projection gives way to the next.
    float triplanarSharpness = 4.0f;

    // A varnish over the surface, with its own roughness; its texture multiplies them, in red and green.
    float clearcoat = 0.0f;
    float clearcoatRoughness = 0.1f;
    AssetId clearcoatTexture;

    // Stretches the reflections along the tangent of the surface, or across it below zero: brushed metal, hair. The rotation
    // turns that direction, in radians; the texture gives it in red and green, and the strength in blue, as glTF does.
    float anisotropy = 0.0f;
    float anisotropyRotation = 0.0f;
    AssetId anisotropyTexture;

    // Light caught by the edges, as cloth and fur do, white or of the colour of the surface.
    float rim = 0.0f;
    float rimTint = 0.5f;

    // Relief seen from the side: white is the surface, black as deep as the scale, in texture coordinates.
    AssetId heightTexture;
    float heightScale = 0.05f;
    std::int32_t heightSteps = 24;

    // Light that enters and leaves a little further, as in skin or wax: it softens the edge of the shadows with its colour.
    float subsurface = 0.0f;
    math::Vec3 subsurfaceColor{1.0f, 0.3f, 0.2f};
    AssetId subsurfaceTexture;

    // Light that goes through, from the other side: leaves, paper, a lampshade.
    math::Vec3 backlight{0.0f};
    AssetId backlightTexture;

    // A blended surface bends what is behind it, and blurs it as rough as it is: glass, water.
    float refraction = 0.0f;

    // A second set of textures over the first, where the mask is white.
    AssetId detailMask;
    AssetId detailAlbedo;
    AssetId detailNormal;
    DetailBlend detailBlend = DetailBlend::Mix;
    // Over the second coordinates of the mesh, when it has some.
    bool detailUv2 = false;
    math::Vec2 detailScale{1.0f};
    math::Vec2 detailOffset{0.0f};

    // A blended surface fades where it meets another, over this distance in meters.
    float proximityFade = 0.0f;
    // And between these distances to the camera: from nothing to whole, or the other way when the first is the farther.
    float distanceFadeBegin = 0.0f;
    float distanceFadeEnd = 0.0f;

    bool operator==(const SurfaceDetails&) const = default;
};

enum class SurfaceKind : std::uint8_t
{
    Bool,
    Number,
    Integer,
    // A number of radians, shown in degrees.
    Angle,
    Vector2,
    // Three numbers, in linear light.
    Color,
    // One of SurfaceProperty::choices.
    Choice,
    // Textures: of data, of colours, of normals.
    Data,
    Image,
    Normals,
};

// A property of SurfaceDetails, once for the material files, the cooked materials and the inspector.
struct DEVEX_API SurfaceProperty
{
    // In the .dvxmat files.
    std::string_view key;
    std::string_view label;
    // The group of the inspector it belongs to.
    std::string_view group;
    std::string_view tooltip;
    SurfaceKind kind = SurfaceKind::Number;
    float minimum = 0.0f;
    float maximum = 1.0f;
    // A choice: the words of the files, then what the inspector shows.
    std::span<const std::string_view> choices;
    std::span<const std::string_view> choiceLabels;
    void* (*address)(SurfaceDetails& details) = nullptr;
};

// In the order the inspector shows them.
[[nodiscard]] DEVEX_API std::span<const SurfaceProperty> surfaceProperties() noexcept;

// What a surface does past the simple one, as the shaders read it (surface_details.slang): never reorder one without the other.
namespace surface {
inline constexpr std::uint32_t uvTransform = 1u << 0;
inline constexpr std::uint32_t triplanarLocal = 1u << 1;
inline constexpr std::uint32_t triplanarWorld = 1u << 2;
inline constexpr std::uint32_t vertexColor = 1u << 3;
inline constexpr std::uint32_t unshaded = 1u << 4;
inline constexpr std::uint32_t noShadows = 1u << 5;
inline constexpr std::uint32_t specular = 1u << 6;
inline constexpr std::uint32_t clearcoat = 1u << 7;
inline constexpr std::uint32_t anisotropy = 1u << 8;
inline constexpr std::uint32_t rim = 1u << 9;
inline constexpr std::uint32_t height = 1u << 10;
inline constexpr std::uint32_t subsurface = 1u << 11;
inline constexpr std::uint32_t backlight = 1u << 12;
inline constexpr std::uint32_t refraction = 1u << 13;
inline constexpr std::uint32_t detail = 1u << 14;
inline constexpr std::uint32_t detailUv2 = 1u << 15;
inline constexpr std::uint32_t proximityFade = 1u << 16;
inline constexpr std::uint32_t distanceFade = 1u << 17;
} // namespace surface

// The numbers the shaders read, then one slot a texture.
inline constexpr std::size_t surfaceNumberSlots = 8;
inline constexpr std::size_t surfaceTextureSlots = 8;
inline constexpr std::size_t surfaceSlots = surfaceNumberSlots + surfaceTextureSlots;

struct DEVEX_API PackedSurface
{
    // 0 for a material the simple pipeline draws whole.
    std::uint32_t features = 0;
    std::array<math::Vec4, surfaceNumberSlots> numbers{};
    // Height, clearcoat, anisotropy, subsurface, backlight, detail mask, detail albedo, detail normal.
    std::array<AssetId, surfaceTextureSlots> textures{};
};

// The place of the detail normals among the textures, the only one whose absence is a flat normal rather than white.
inline constexpr std::size_t surfaceDetailNormal = 7;

[[nodiscard]] DEVEX_API PackedSurface packSurface(const MaterialData& material);

// Every texture a material reads: its own, those of its details and those it gives its shader.
[[nodiscard]] DEVEX_API std::vector<AssetId> texturesOf(const MaterialData& material);

} // namespace devex::asset
