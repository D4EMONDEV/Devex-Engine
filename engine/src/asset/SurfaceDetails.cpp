#include <devex/asset/MaterialData.hpp>
#include <devex/asset/SurfaceDetails.hpp>

namespace devex::asset {
namespace {

constexpr std::array<std::string_view, 3> triplanarWords{"off", "local", "world"};
constexpr std::array<std::string_view, 3> triplanarLabels{"Off", "Local", "World"};
constexpr std::array<std::string_view, 4> blendWords{"mix", "add", "subtract", "multiply"};
constexpr std::array<std::string_view, 4> blendLabels{"Mix", "Add", "Subtract", "Multiply"};

using D = SurfaceDetails;
using K = SurfaceKind;

constexpr std::array properties{
    SurfaceProperty{"uv_scale", "Texture Scale", "Coordinates", "How many times the textures repeat over the surface", K::Vector2, -64.0f, 64.0f, {}, {},
                    [](D& d) -> void* { return &d.uvScale; }},
    SurfaceProperty{"uv_offset", "Texture Offset", "Coordinates", "How far the textures slide over the surface", K::Vector2, -16.0f, 16.0f, {}, {},
                    [](D& d) -> void* { return &d.uvOffset; }},
    SurfaceProperty{"triplanar", "Triplanar", "Coordinates",
                    "Projects the textures along the three axes of the object or of the world, for what has no coordinates: rocks, "
                    "terrain, walls of any size", K::Choice, 0.0f, 0.0f, triplanarWords, triplanarLabels,
                    [](D& d) -> void* { return &d.triplanar; }},
    SurfaceProperty{"triplanar_sharpness", "Triplanar Sharpness", "Coordinates", "How fast one projection gives way to the next", K::Number, 1.0f, 32.0f, {}, {},
                    [](D& d) -> void* { return &d.triplanarSharpness; }},

    SurfaceProperty{"specular", "Specular", "Shading", "How much light what is no metal reflects: 0.5 for most things, 0 for none", K::Number, 0.0f, 1.0f, {}, {},
                    [](D& d) -> void* { return &d.specular; }},
    SurfaceProperty{"unshaded", "Unshaded", "Shading", "Shows its colour and its emission, whatever the light", K::Bool, 0.0f, 1.0f, {}, {},
                    [](D& d) -> void* { return &d.unshaded; }},
    SurfaceProperty{"receive_shadows", "Receive Shadows", "Shading", "Unticked, no shadow falls on it", K::Bool, 0.0f, 1.0f, {}, {},
                    [](D& d) -> void* { return &d.receiveShadows; }},
    SurfaceProperty{"vertex_color", "Vertex Colors", "Shading", "Multiplies the base colour by the colours painted on the vertices of the mesh", K::Bool, 0.0f, 1.0f, {}, {},
                    [](D& d) -> void* { return &d.vertexColor; }},

    SurfaceProperty{"height_texture", "Height Map", "Parallax", "White for the surface, black for its depths: the relief shows from the side", K::Data, 0.0f, 0.0f, {}, {},
                    [](D& d) -> void* { return &d.heightTexture; }},
    SurfaceProperty{"height_scale", "Height Scale", "Parallax", "How deep black is, as a part of the texture", K::Number, 0.0f, 0.5f, {}, {},
                    [](D& d) -> void* { return &d.heightScale; }},
    SurfaceProperty{"height_steps", "Height Steps", "Parallax", "How finely the relief is searched: more is cleaner and costs more", K::Integer, 4.0f, 64.0f, {}, {},
                    [](D& d) -> void* { return &d.heightSteps; }},

    SurfaceProperty{"clearcoat", "Clearcoat", "Clearcoat", "A varnish over the surface, which reflects on its own: painted metal, lacquer", K::Number, 0.0f, 1.0f, {}, {},
                    [](D& d) -> void* { return &d.clearcoat; }},
    SurfaceProperty{"clearcoat_roughness", "Clearcoat Roughness", "Clearcoat", "0 for a varnish like a mirror, 1 for a dull one", K::Number, 0.0f, 1.0f, {}, {},
                    [](D& d) -> void* { return &d.clearcoatRoughness; }},
    SurfaceProperty{"clearcoat_texture", "Clearcoat Texture", "Clearcoat", "Multiplies the varnish in red and its roughness in green", K::Data, 0.0f, 0.0f, {}, {},
                    [](D& d) -> void* { return &d.clearcoatTexture; }},

    SurfaceProperty{"anisotropy", "Anisotropy", "Anisotropy", "Stretches the reflections along the surface, or across it below zero: brushed metal, hair", K::Number, -1.0f, 1.0f, {}, {},
                    [](D& d) -> void* { return &d.anisotropy; }},
    SurfaceProperty{"anisotropy_rotation", "Anisotropy Rotation", "Anisotropy", "Turns the direction they stretch along", K::Angle, -3.14159265f, 3.14159265f, {}, {},
                    [](D& d) -> void* { return &d.anisotropyRotation; }},
    SurfaceProperty{"anisotropy_texture", "Anisotropy Texture", "Anisotropy", "The direction in red and green, the strength in blue", K::Data, 0.0f, 0.0f, {}, {},
                    [](D& d) -> void* { return &d.anisotropyTexture; }},

    SurfaceProperty{"rim", "Rim", "Rim", "Light caught by the edges, as cloth and fur do", K::Number, 0.0f, 1.0f, {}, {},
                    [](D& d) -> void* { return &d.rim; }},
    SurfaceProperty{"rim_tint", "Rim Tint", "Rim", "0 for a white rim, 1 for one of the colour of the surface", K::Number, 0.0f, 1.0f, {}, {},
                    [](D& d) -> void* { return &d.rimTint; }},

    SurfaceProperty{"subsurface", "Subsurface", "Subsurface Scattering", "Light that enters and leaves a little further, as in skin or wax", K::Number, 0.0f, 1.0f, {}, {},
                    [](D& d) -> void* { return &d.subsurface; }},
    SurfaceProperty{"subsurface_color", "Subsurface Color", "Subsurface Scattering", "The colour the light takes inside: red under the skin", K::Color, 0.0f, 1.0f, {}, {},
                    [](D& d) -> void* { return &d.subsurfaceColor; }},
    SurfaceProperty{"subsurface_texture", "Subsurface Texture", "Subsurface Scattering", "Multiplies it, in red: nothing on the nails, all of it on the ears", K::Data, 0.0f, 0.0f, {}, {},
                    [](D& d) -> void* { return &d.subsurfaceTexture; }},

    SurfaceProperty{"backlight", "Backlight", "Back Lighting", "Light that goes through from the other side: leaves, paper, a lampshade", K::Color, 0.0f, 1.0f, {}, {},
                    [](D& d) -> void* { return &d.backlight; }},
    SurfaceProperty{"backlight_texture", "Backlight Texture", "Back Lighting", "Multiplies it", K::Image, 0.0f, 0.0f, {}, {},
                    [](D& d) -> void* { return &d.backlightTexture; }},

    SurfaceProperty{"refraction", "Refraction", "Refraction", "A blended surface bends what is behind it, and blurs it as rough as it is: glass, water", K::Number, -1.0f, 1.0f, {}, {},
                    [](D& d) -> void* { return &d.refraction; }},

    SurfaceProperty{"detail_mask", "Detail Mask", "Detail", "Where the detail shows, in red; everywhere without one", K::Data, 0.0f, 0.0f, {}, {},
                    [](D& d) -> void* { return &d.detailMask; }},
    SurfaceProperty{"detail_albedo", "Detail Albedo", "Detail", "Colours over those of the surface, as much as their alpha says", K::Image, 0.0f, 0.0f, {}, {},
                    [](D& d) -> void* { return &d.detailAlbedo; }},
    SurfaceProperty{"detail_normal", "Detail Normal", "Detail", "A relief over that of the surface, seen up close", K::Normals, 0.0f, 0.0f, {}, {},
                    [](D& d) -> void* { return &d.detailNormal; }},
    SurfaceProperty{"detail_blend", "Detail Blend", "Detail", "How its colours go over those of the surface", K::Choice, 0.0f, 0.0f, blendWords, blendLabels,
                    [](D& d) -> void* { return &d.detailBlend; }},
    SurfaceProperty{"detail_uv2", "Detail on UV2", "Detail", "Lays the detail over the second coordinates of the mesh, when it has some", K::Bool, 0.0f, 1.0f, {}, {},
                    [](D& d) -> void* { return &d.detailUv2; }},
    SurfaceProperty{"detail_scale", "Detail Scale", "Detail", "How many times the detail repeats", K::Vector2, -256.0f, 256.0f, {}, {},
                    [](D& d) -> void* { return &d.detailScale; }},
    SurfaceProperty{"detail_offset", "Detail Offset", "Detail", "How far the detail slides", K::Vector2, -16.0f, 16.0f, {}, {},
                    [](D& d) -> void* { return &d.detailOffset; }},

    SurfaceProperty{"proximity_fade", "Proximity Fade", "Fading", "A blended surface fades where it meets another, over this distance in meters: water, fog, shields", K::Number, 0.0f, 10.0f, {}, {},
                    [](D& d) -> void* { return &d.proximityFade; }},
    SurfaceProperty{"distance_fade_begin", "Fade Begin", "Fading", "Where a blended surface is gone, in meters from the camera", K::Number, 0.0f, 1000.0f, {}, {},
                    [](D& d) -> void* { return &d.distanceFadeBegin; }},
    SurfaceProperty{"distance_fade_end", "Fade End", "Fading", "Where it is whole: nearer than the beginning, it fades away in the distance", K::Number, 0.0f, 1000.0f, {}, {},
                    [](D& d) -> void* { return &d.distanceFadeEnd; }},
};

} // namespace

std::span<const SurfaceProperty> surfaceProperties() noexcept
{
    return properties;
}

PackedSurface packSurface(const MaterialData& material)
{
    const SurfaceDetails& details = material.details;
    const bool blended = material.alphaMode == AlphaMode::Blend;
    PackedSurface packed;
    const auto feature = [&packed](bool on, std::uint32_t bit) { packed.features |= on ? bit : 0u; };
    feature(details.uvScale != math::Vec2{1.0f} || details.uvOffset != math::Vec2{0.0f}, surface::uvTransform);
    feature(details.triplanar == TriplanarMode::Local, surface::triplanarLocal);
    feature(details.triplanar == TriplanarMode::World, surface::triplanarWorld);
    feature(details.vertexColor, surface::vertexColor);
    feature(details.unshaded, surface::unshaded);
    feature(!details.receiveShadows, surface::noShadows);
    feature(details.specular != 0.5f, surface::specular);
    feature(details.clearcoat > 0.0f, surface::clearcoat);
    feature(details.anisotropy != 0.0f, surface::anisotropy);
    feature(details.rim > 0.0f, surface::rim);
    // The relief is searched along the coordinates of the mesh, which a projection does not follow.
    feature(details.heightTexture.isValid() && details.heightScale > 0.0f && details.triplanar == TriplanarMode::Off, surface::height);
    feature(details.subsurface > 0.0f, surface::subsurface);
    feature(details.backlight != math::Vec3{0.0f}, surface::backlight);
    feature(blended && details.refraction != 0.0f, surface::refraction);
    feature(details.detailAlbedo.isValid() || details.detailNormal.isValid(), surface::detail);
    feature((packed.features & surface::detail) != 0 && details.detailUv2, surface::detailUv2);
    feature(blended && details.proximityFade > 0.0f, surface::proximityFade);
    feature(blended && details.distanceFadeBegin != details.distanceFadeEnd, surface::distanceFade);

    // Without colours of its own, a detail only adds its relief.
    const float blend = details.detailAlbedo.isValid() ? static_cast<float>(details.detailBlend) : 4.0f;
    packed.numbers = {
        math::Vec4{details.uvScale, details.uvOffset},
        math::Vec4{details.triplanarSharpness, details.specular, details.rim, details.rimTint},
        math::Vec4{details.clearcoat, details.clearcoatRoughness, details.anisotropy, details.anisotropyRotation},
        math::Vec4{details.subsurfaceColor, details.subsurface},
        math::Vec4{details.backlight, details.refraction},
        math::Vec4{details.heightScale, static_cast<float>(details.heightSteps), details.proximityFade, blend},
        math::Vec4{details.distanceFadeBegin, details.distanceFadeEnd, 0.0f, 0.0f},
        math::Vec4{details.detailScale, details.detailOffset},
    };
    packed.textures = {details.heightTexture,    details.clearcoatTexture, details.anisotropyTexture, details.subsurfaceTexture,
                       details.backlightTexture, details.detailMask,       details.detailAlbedo,      details.detailNormal};
    return packed;
}

std::vector<AssetId> texturesOf(const MaterialData& material)
{
    std::vector<AssetId> textures;
    const auto add = [&textures](AssetId texture) {
        if (texture.isValid())
        {
            textures.push_back(texture);
        }
    };
    for (const AssetId texture : {material.baseColorTexture, material.metallicRoughnessTexture, material.normalTexture,
                                  material.occlusionTexture, material.emissiveTexture})
    {
        add(texture);
    }
    for (const AssetId texture : packSurface(material).textures)
    {
        add(texture);
    }
    for (const MaterialParameter& parameter : material.parameters)
    {
        add(parameter.texture);
    }
    return textures;
}

} // namespace devex::asset
