#pragma once

// A wall of spheres, one a material, lit by the sun and by a sky of bright bands, which the tests of the details of surfaces
// draw with each API: what one material changes shows beside the plain one.
#include "RenderComparison.hpp"

#include <devex/asset/SurfaceDetails.hpp>
#include <devex/asset/import/TextureProcessing.hpp>
#include <devex/core/File.hpp>
#include <devex/core/Path.hpp>
#include <devex/platform/Process.hpp>

#include <algorithm>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <map>
#include <span>

namespace devex::test {

inline constexpr std::uint32_t surfaceColumns = 6;
inline constexpr std::uint32_t surfaceCell = 160;

// A texture of 64 texels a side, from 0 to 1 across and down.
[[nodiscard]] inline asset::TextureData paintedTexture(bool colour, const std::function<math::Vec4(float, float)>& paint)
{
    asset::TextureData image{.format = colour ? asset::TextureFormat::Rgba8Srgb : asset::TextureFormat::Rgba8Unorm};
    asset::TextureMip& mip = image.mips.emplace_back();
    mip.width = mip.height = 64;
    for (std::uint32_t y = 0; y < 64; ++y)
    {
        for (std::uint32_t x = 0; x < 64; ++x)
        {
            const math::Vec4 value = paint((static_cast<float>(x) + 0.5f) / 64.0f, (static_cast<float>(y) + 0.5f) / 64.0f);
            for (int channel = 0; channel < 4; ++channel)
            {
                mip.bytes.push_back(static_cast<std::byte>(std::clamp(value[channel], 0.0f, 1.0f) * 255.0f + 0.5f));
            }
        }
    }
    return image;
}

// Eight squares a side, one in two white.
[[nodiscard]] inline bool checkered(float u, float v)
{
    return (static_cast<int>(u * 8.0f) + static_cast<int>(v * 8.0f)) % 2 == 0;
}

// The assets the materials of the wall name.
struct SurfaceTextures
{
    asset::AssetId checker{core::Uuid::fromParts(0, 1)};
    asset::AssetId bumps{core::Uuid::fromParts(0, 2)};
    asset::AssetId height{core::Uuid::fromParts(0, 3)};
};

// The materials of the wall, named by what each shows.
enum class Shown : std::size_t
{
    Plain, Repeated, Moved, TriplanarLocal, TriplanarWorld, VertexColor,
    Dull, Coated, RoughMetal, Brushed, BrushedAcross, Rim,
    Skin, Wax, Leaf, Flat, Relief, Parallax,
    Detail, DetailUv2, DetailNormal, Unshaded, Glass, Bent,
    Frosted, BentAway, Near, Far, AddedDetail, FlatShadow,
    Count,
};

struct SurfaceWall
{
    render::CapturedImage image;
    std::vector<std::string> errors;

    // The mean colour of a disc in the middle of a sphere, or away from it, in radii: right and up.
    [[nodiscard]] math::Vec3 at(std::size_t index, float x = 0.0f, float y = 0.0f, float size = 0.12f) const
    {
        const float middleX = (static_cast<float>(index % surfaceColumns) + 0.5f + x * 0.45f) * surfaceCell;
        const float middleY = (static_cast<float>(index / surfaceColumns) + 0.5f - y * 0.45f) * surfaceCell;
        const float radius = size * 0.45f * surfaceCell;
        math::Vec3 sum{0.0f};
        float count = 0.0f;
        for (int row = static_cast<int>(middleY - radius); row <= static_cast<int>(middleY + radius); ++row)
        {
            for (int column = static_cast<int>(middleX - radius); column <= static_cast<int>(middleX + radius); ++column)
            {
                if (row < 0 || column < 0 || row >= static_cast<int>(image.height) || column >= static_cast<int>(image.width))
                {
                    continue;
                }
                const std::size_t pixel = (static_cast<std::size_t>(row) * image.width + static_cast<std::size_t>(column)) * 4;
                sum += math::Vec3{static_cast<int>(image.rgba[pixel]), static_cast<int>(image.rgba[pixel + 1]),
                                  static_cast<int>(image.rgba[pixel + 2])};
                count += 1.0f;
            }
        }
        return sum / std::max(count, 1.0f);
    }

    // The same of two spheres of this wall, by their numbers.
    [[nodiscard]] float differenceAt(std::size_t first, std::size_t second, const SurfaceWall* other = nullptr) const
    {
        return difference(static_cast<Shown>(first), static_cast<Shown>(second), other);
    }

    [[nodiscard]] math::Vec3 at(Shown shown, float x = 0.0f, float y = 0.0f, float size = 0.12f) const
    {
        return at(static_cast<std::size_t>(shown), x, y, size);
    }

    // How far two spheres are, in levels of 255, over most of their discs; of another wall when one is given.
    [[nodiscard]] float difference(Shown first, Shown second, const SurfaceWall* other = nullptr) const
    {
        float sum = 0.0f;
        float count = 0.0f;
        for (float y = -0.9f; y <= 0.9f; y += 0.06f)
        {
            for (float x = -0.9f; x <= 0.9f; x += 0.06f)
            {
                if (x * x + y * y > 0.8f)
                {
                    continue;
                }
                const math::Vec3 away = math::abs(at(first, x, y, 0.02f) - (other != nullptr ? other : this)->at(second, x, y, 0.02f));
                sum += (away.x + away.y + away.z) / 3.0f;
                count += 1.0f;
            }
        }
        return sum / count;
    }
};

// Draws the materials, six a row, over a checkered wall.
// `textureUnits` lowers how many textures OpenGL or WebGPU says a fragment shader reads. The shaders of a project follow the
// materials, their textures the checkered one.
[[nodiscard]] inline SurfaceWall drawSurfaces(render::RenderApi api, std::span<const asset::MaterialData> materials, bool es = false,
                                              std::uint32_t textureUnits = 0, std::span<const asset::ShaderData> shaders = {})
{
    const ErrorCapture capture;
    SurfaceWall wall;
    const auto rows = static_cast<std::uint32_t>((materials.size() + shaders.size() + surfaceColumns - 1) / surfaceColumns);
    {
        auto platform = platform::Platform::create();
        REQUIRE(platform.has_value());
        const bool openGl = api == render::RenderApi::OpenGl;
        auto window = platform->createWindow({.width = surfaceColumns * surfaceCell,
                                              .height = rows * surfaceCell,
                                              .vulkan = !openGl,
                                              .openGl = openGl,
                                              .hidden = true});
        REQUIRE(window.has_value());
        auto renderer = render::Renderer::create(*platform, *window, {.validation = true, .api = api, .openGlEs = es, .textureUnits = textureUnits});
        if (!renderer)
        {
            FAIL(std::format("{}", renderer.error()));
        }

        const SurfaceTextures named;
        std::map<asset::AssetId, render::TextureHandle> textures;
        textures[named.checker] = *renderer->createTexture(paintedTexture(true, [](float u, float v) {
            return checkered(u, v) ? math::Vec4{0.9f, 0.9f, 0.9f, 1.0f} : math::Vec4{0.12f, 0.25f, 0.6f, 1.0f};
        }));
        // Round bumps, as a normal map writes them: right in red, up in green.
        textures[named.bumps] = *renderer->createTexture(paintedTexture(false, [](float u, float v) {
            const math::Vec2 local{(u * 8.0f - std::floor(u * 8.0f)) * 2.0f - 1.0f, (v * 8.0f - std::floor(v * 8.0f)) * 2.0f - 1.0f};
            const float length = math::length(local);
            const math::Vec2 tilt = length < 0.8f ? local * 0.8f : math::Vec2{0.0f};
            return math::Vec4{tilt.x * 0.5f + 0.5f, -tilt.y * 0.5f + 0.5f, 1.0f, 1.0f};
        }));
        textures[named.height] = *renderer->createTexture(paintedTexture(false, [](float u, float v) {
            return math::Vec4{math::Vec3{checkered(u, v) ? 1.0f : 0.0f}, 1.0f};
        }));

        // Bright bands around a dim blue sky, which smooth surfaces show.
        asset::TextureData sky{.format = asset::TextureFormat::Rgba16Float};
        asset::TextureMip& mip = sky.mips.emplace_back();
        mip.width = 64;
        mip.height = 32;
        for (std::uint32_t y = 0; y < mip.height; ++y)
        {
            for (std::uint32_t x = 0; x < mip.width; ++x)
            {
                const bool band = y > 5 && y < 13 && x % 16 < 5;
                const math::Vec4 light = band ? math::Vec4{8.0f, 7.5f, 7.0f, 1.0f} : y < 16 ? math::Vec4{0.5f, 0.6f, 0.8f, 1.0f} : math::Vec4{0.2f, 0.18f, 0.16f, 1.0f};
                for (int channel = 0; channel < 4; ++channel)
                {
                    const std::uint16_t half = glm::packHalf1x16(light[channel]);
                    mip.bytes.push_back(static_cast<std::byte>(half & 0xFF));
                    mip.bytes.push_back(static_cast<std::byte>(half >> 8));
                }
            }
        }
        const auto skyTexture = renderer->createTexture(sky);
        REQUIRE(skyTexture.has_value());

        // A sphere whose vertices go from red to white upwards, its second coordinates four times the first.
        asset::MeshData round = asset::makeUvSphere(0.45f, 64, 32);
        for (const asset::Vertex& vertex : round.vertices)
        {
            const auto share = static_cast<std::uint32_t>(std::clamp(vertex.position.y / 0.9f + 0.5f, 0.0f, 1.0f) * 255.0f);
            round.extras.push_back({.uv2 = vertex.uv * 4.0f, .color = 0xFF0000FFu | share << 8 | share << 16});
        }
        const auto sphere = renderer->createMesh(round);
        const auto square = renderer->createMesh(asset::makePlane(1.0f));
        REQUIRE(sphere.has_value());
        REQUIRE(square.has_value());
        const render::MaterialHandle behind = renderer->createMaterial({.baseColorTexture = textures[named.checker], .roughnessFactor = 1.0f});

        std::vector<render::MaterialHandle> handles;
        for (const asset::MaterialData& material : materials)
        {
            const auto textureOf = [&textures](asset::AssetId id) { return textures.contains(id) ? textures.at(id) : render::TextureHandle{}; };
            render::MaterialDesc description{
                .baseColorFactor = material.baseColorFactor,
                .baseColorTexture = textureOf(material.baseColorTexture),
                .metallicFactor = material.metallicFactor,
                .roughnessFactor = material.roughnessFactor,
                .normalTexture = textureOf(material.normalTexture),
                .normalScale = material.normalScale,
                .emissiveFactor = material.emissiveFactor,
                .alphaMode = material.alphaMode,
                .alphaCutoff = material.alphaCutoff,
                .doubleSided = material.doubleSided,
            };
            render::setSurface(description, asset::packSurface(material), textureOf);
            handles.push_back(renderer->createMaterial(description));
        }
        for (const asset::ShaderData& shader : shaders)
        {
            const auto created = renderer->createShader(shader);
            REQUIRE(created.has_value());
            render::MaterialDesc description{.shader = *created};
            for (std::uint32_t slot = 0; slot < shader.parameters.size(); ++slot)
            {
                const asset::ShaderParameter& uniform = shader.parameters[slot];
                description.parameters.push_back(uniform.defaultValue);
                if (uniform.type == asset::ShaderParameterType::Texture)
                {
                    const bool scene = uniform.hint == asset::ShaderHint::Screen || uniform.hint == asset::ShaderHint::Depth;
                    description.textures.push_back({.slot = slot,
                                                    .texture = scene ? render::TextureHandle{} : textures[named.checker],
                                                    .fallback = uniform.hint == asset::ShaderHint::Screen  ? render::TextureFallback::Screen
                                                                : uniform.hint == asset::ShaderHint::Depth ? render::TextureFallback::Depth
                                                                                                           : render::TextureFallback::White});
                }
            }
            handles.push_back(renderer->createMaterial(description));
        }

        const float width = static_cast<float>(surfaceColumns);
        const float height = static_cast<float>(rows);
        std::vector<render::CapturedImage> captured;
        for (int frame = 0; frame < 24 && captured.empty(); ++frame)
        {
            render::RenderWorld& world = renderer->beginFrame();
            world.camera.view = math::inverse(math::translate(math::Mat4{1.0f}, {width * 0.5f, -height * 0.5f, 8.0f}));
            world.camera.projection = render::Projection::Orthographic;
            world.camera.orthographicSize = height * 0.5f;
            world.camera.farPlane = 50.0f;
            world.camera.autoExposure = false;
            world.camera.ev100 = 13.5f;
            world.camera.antialiasing = render::Antialiasing::None;
            world.camera.bloom = 0.0f;
            world.sun = {.direction = math::normalize(math::Vec3{-0.6f, -0.7f, -0.8f}), .illuminance = math::Vec3{30000.0f}};
            world.environment = {.sky = *skyTexture, .intensity = 3000.0f};
            // The wall behind, a square a sphere.
            for (std::uint32_t row = 0; row < rows; ++row)
            {
                for (std::uint32_t column = 0; column < surfaceColumns; ++column)
                {
                    world.meshes.push_back({.mesh = *square,
                                            .material = behind,
                                            .transform = math::translate(math::Mat4{1.0f}, {static_cast<float>(column) + 0.5f, -static_cast<float>(row) - 0.5f, -1.5f}) *
                                                         math::rotate(math::Mat4{1.0f}, math::radians(90.0f), {1.0f, 0.0f, 0.0f})});
                }
            }
            for (std::size_t index = 0; index < handles.size(); ++index)
            {
                world.meshes.push_back({.mesh = *sphere,
                                        .material = handles[index],
                                        .transform = math::translate(math::Mat4{1.0f}, {static_cast<float>(index % surfaceColumns) + 0.5f,
                                                                                        -static_cast<float>(index / surfaceColumns) - 0.5f, 0.0f})});
            }
            if (frame == 6)
            {
                static_cast<void>(renderer->requestWindowCapture());
            }
            REQUIRE(renderer->endFrame().has_value());
            captured = renderer->takeCaptures();
        }
        REQUIRE(captured.size() == 1);
        wall.image = std::move(captured.front());
        REQUIRE(wall.image.width == surfaceColumns * surfaceCell);
    }
    wall.errors = capture.errors();

    // The pictures, for who wants to look at them.
    if (const std::string folder = platform::environmentVariable("DEVEX_PICTURES"); !folder.empty())
    {
        const std::string name = std::format("surfaces{}-{}{}{}.png", shaders.empty() ? "" : "-shaders", static_cast<int>(api), es ? "-es" : "",
                                             textureUnits != 0 ? "-few" : "");
        const asset::Image picture{.width = wall.image.width, .height = wall.image.height, .rgba = wall.image.rgba};
        static_cast<void>(core::writeFileAtomically(core::pathFromUtf8(folder) / name, asset::encodePng(picture)));
    }
    return wall;
}

// Whether each material shows the same with another API, but for those named.
inline void checkSameSurfaces(const SurfaceWall& vulkan, const SurfaceWall& other, std::initializer_list<Shown> apart = {})
{
    for (const std::string& error : other.errors)
    {
        UNSCOPED_INFO(error);
    }
    CHECK(other.errors.empty());
    for (std::size_t index = 0; index < static_cast<std::size_t>(Shown::Count); ++index)
    {
        const auto shown = static_cast<Shown>(index);
        if (std::ranges::find(apart, shown) == apart.end())
        {
            INFO("material " << index);
            CHECK(vulkan.difference(shown, shown, &other) < 4.0f);
        }
    }
}

[[nodiscard]] inline std::vector<asset::MaterialData> surfaceMaterials()
{
    const SurfaceTextures named;
    std::vector<asset::MaterialData> all(static_cast<std::size_t>(Shown::Count));
    const auto material = [&all](Shown shown) -> asset::MaterialData& { return all[static_cast<std::size_t>(shown)]; };
    for (asset::MaterialData& each : all)
    {
        each.baseColorFactor = {0.7f, 0.15f, 0.12f, 1.0f};
        each.roughnessFactor = 0.45f;
    }
    for (const Shown shown : {Shown::Repeated, Shown::Moved, Shown::TriplanarLocal, Shown::TriplanarWorld, Shown::Relief, Shown::Parallax})
    {
        material(shown).baseColorFactor = math::Vec4{1.0f};
        material(shown).baseColorTexture = named.checker;
    }
    material(Shown::Repeated).details.uvScale = {4.0f, 2.0f};
    material(Shown::Moved).details.uvOffset = {0.0625f, 0.0f};
    material(Shown::TriplanarLocal).details.triplanar = asset::TriplanarMode::Local;
    material(Shown::TriplanarWorld).details.triplanar = asset::TriplanarMode::World;
    material(Shown::TriplanarWorld).details.uvScale = {0.5f, 0.5f};
    material(Shown::VertexColor).baseColorFactor = math::Vec4{1.0f};
    material(Shown::VertexColor).details.vertexColor = true;

    material(Shown::Dull).details.specular = 0.0f;
    material(Shown::Coated).details.clearcoat = 1.0f;
    material(Shown::Coated).details.clearcoatRoughness = 0.05f;
    for (const Shown shown : {Shown::RoughMetal, Shown::Brushed, Shown::BrushedAcross})
    {
        material(shown).baseColorFactor = {0.85f, 0.85f, 0.88f, 1.0f};
        material(shown).metallicFactor = 1.0f;
        material(shown).roughnessFactor = 0.35f;
    }
    material(Shown::Brushed).details.anisotropy = 0.9f;
    material(Shown::BrushedAcross).details.anisotropy = -0.9f;
    material(Shown::Rim).details.rim = 1.0f;
    material(Shown::Rim).details.rimTint = 0.2f;

    material(Shown::Skin).baseColorFactor = material(Shown::Flat).baseColorFactor = {0.85f, 0.62f, 0.5f, 1.0f};
    material(Shown::Skin).details.subsurface = 1.0f;
    material(Shown::Wax).baseColorFactor = {0.9f, 0.85f, 0.7f, 1.0f};
    material(Shown::Wax).details.subsurface = 1.0f;
    material(Shown::Wax).details.subsurfaceColor = {1.0f, 0.8f, 0.5f};
    material(Shown::Leaf).baseColorFactor = {0.25f, 0.55f, 0.15f, 1.0f};
    material(Shown::Leaf).details.backlight = {0.6f, 1.0f, 0.2f};
    material(Shown::Relief).normalTexture = named.bumps;
    material(Shown::Parallax).details.heightTexture = named.height;
    material(Shown::Parallax).details.heightScale = 0.08f;
    material(Shown::Parallax).details.heightSteps = 48;

    material(Shown::Detail).details.detailAlbedo = named.checker;
    material(Shown::Detail).details.detailBlend = asset::DetailBlend::Multiply;
    material(Shown::DetailUv2) = material(Shown::Detail);
    material(Shown::DetailUv2).details.detailUv2 = true;
    material(Shown::DetailNormal).details.detailNormal = named.bumps;
    material(Shown::DetailNormal).details.detailScale = {2.0f, 2.0f};
    material(Shown::Unshaded).details.unshaded = true;
    material(Shown::Glass).baseColorFactor = {0.9f, 0.97f, 1.0f, 0.15f};
    material(Shown::Glass).roughnessFactor = 0.05f;
    material(Shown::Glass).alphaMode = asset::AlphaMode::Blend;
    material(Shown::Bent) = material(Shown::Glass);
    material(Shown::Bent).details.refraction = 0.4f;
    material(Shown::Frosted) = material(Shown::Bent);
    material(Shown::Frosted).roughnessFactor = 0.5f;
    material(Shown::BentAway) = material(Shown::Bent);
    material(Shown::BentAway).details.refraction = -0.4f;
    // Fades where it comes within two meters of the wall, and between seven and eight meters of the camera.
    material(Shown::Near).alphaMode = asset::AlphaMode::Blend;
    material(Shown::Near).details.proximityFade = 3.0f;
    material(Shown::Far).alphaMode = asset::AlphaMode::Blend;
    material(Shown::Far).details.distanceFadeBegin = 7.55f;
    material(Shown::Far).details.distanceFadeEnd = 7.9f;
    material(Shown::AddedDetail) = material(Shown::Detail);
    material(Shown::AddedDetail).details.detailBlend = asset::DetailBlend::Add;
    material(Shown::FlatShadow).details.receiveShadows = false;
    return all;
}

// What the spatial shaders of a project do past the simple surface: five that say what a material of the wall does, then one that
// shows what is behind it, and how far it lies.
inline constexpr std::string_view coatedShader = R"(shader_type spatial;
void fragment() { ALBEDO = float3(0.7, 0.15, 0.12); ROUGHNESS = 0.45; CLEARCOAT = 1.0; CLEARCOAT_ROUGHNESS = 0.05; }
)";
inline constexpr std::string_view brushedShader = R"(shader_type spatial;
void fragment() { ALBEDO = float3(0.85, 0.85, 0.88); METALLIC = 1.0; ROUGHNESS = 0.35; ANISOTROPY = 0.9; }
)";
inline constexpr std::string_view leafShader = R"(shader_type spatial;
void fragment() { ALBEDO = float3(0.25, 0.55, 0.15); ROUGHNESS = 0.45; BACKLIGHT = float3(0.6, 1.0, 0.2); }
)";
inline constexpr std::string_view paintedShader = R"(shader_type spatial;
void fragment() { ALBEDO = COLOR.rgb; ROUGHNESS = 0.45; }
)";
inline constexpr std::string_view secondShader = R"(shader_type spatial;
uniform sampler2D pattern : source_color;
void fragment() { ALBEDO = float3(0.7, 0.15, 0.12) * texture(pattern, UV2).rgb; ROUGHNESS = 0.45; }
)";
inline constexpr std::string_view behindShader = R"(shader_type spatial;
render_mode unshaded;
uniform sampler2D screen : hint_screen_texture;
uniform sampler2D depth : hint_depth_texture;
void fragment()
{
    // The upper half shows what is behind, the lower one how far it lies, in red from 1 to 2.5 meters.
    const float behind = sceneDistance(depth, SCREEN_UV) - VIEW_DISTANCE;
    const bool higher = VERTEX.y > MODEL_MATRIX[1][3];
    ALBEDO = higher ? textureLod(screen, SCREEN_UV, 0.0).rgb : float3(saturate((behind - 1.0) / 1.5), 0.0, 0.0);
}
)";

// Draws the six, then the materials five of them repeat, at the same places.
inline void checkSurfaceShaders(render::RenderApi api, std::span<const asset::ShaderData> shaders, bool es = false, std::uint32_t textureUnits = 0)
{
    const std::vector<asset::MaterialData> all = surfaceMaterials();
    std::vector<asset::MaterialData> beside;
    for (const Shown shown : {Shown::Coated, Shown::Brushed, Shown::Leaf, Shown::VertexColor, Shown::DetailUv2, Shown::Plain})
    {
        beside.push_back(all[static_cast<std::size_t>(shown)]);
    }
    const SurfaceWall materials = drawSurfaces(api, beside, es, textureUnits);
    const SurfaceWall wall = drawSurfaces(api, {}, es, textureUnits, shaders);
    for (const std::string& error : wall.errors)
    {
        UNSCOPED_INFO(error);
    }
    CHECK(wall.errors.empty());
    for (std::size_t index = 0; index < 5; ++index)
    {
        INFO("shader " << index);
        CHECK(wall.differenceAt(index, index, &materials) < 1.5f);
    }
    // The wall behind shows in the upper half: its blue squares and its white ones, as beside the sphere.
    constexpr std::size_t behind = 5;
    float darkest = 255.0f;
    float lightest = 0.0f;
    for (float x = -0.6f; x <= 0.6f; x += 0.1f)
    {
        const float red = wall.at(behind, x, 0.35f, 0.03f).x;
        darkest = std::min(darkest, red);
        lightest = std::max(lightest, red);
    }
    CHECK(lightest > darkest + 60.0f);
    // The middle of the sphere stands farther from the wall than its edge.
    const math::Vec3 middle = wall.at(behind, 0.0f, -0.1f, 0.05f);
    const math::Vec3 edge = wall.at(behind, 0.0f, -0.9f, 0.03f);
    CHECK(middle.x > edge.x + 8.0f);
    CHECK(edge.x > 100.0f);
    CHECK(middle.y < middle.x * 0.4f);
}

// What each material has to show, whatever draws it: how it parts from the one it starts from, and where.
inline void checkSurfaces(const SurfaceWall& wall)
{
    const auto apart = [&wall](Shown first, Shown second) {
        INFO("materials " << static_cast<int>(first) << " and " << static_cast<int>(second));
        return wall.difference(first, second);
    };
    CHECK(apart(Shown::Repeated, Shown::Moved) > 20.0f);
    CHECK(apart(Shown::TriplanarLocal, Shown::TriplanarWorld) > 10.0f);
    CHECK(apart(Shown::Dull, Shown::Plain) > 2.0f);
    CHECK(apart(Shown::Coated, Shown::Plain) > 2.0f);
    CHECK(apart(Shown::Brushed, Shown::RoughMetal) > 10.0f);
    CHECK(apart(Shown::BrushedAcross, Shown::Brushed) > 10.0f);
    CHECK(apart(Shown::Skin, Shown::Flat) > 5.0f);
    CHECK(apart(Shown::Relief, Shown::Parallax) > 10.0f);
    CHECK(apart(Shown::Detail, Shown::DetailUv2) > 10.0f);
    CHECK(apart(Shown::DetailNormal, Shown::Plain) > 4.0f);
    CHECK(apart(Shown::AddedDetail, Shown::Detail) > 20.0f);
    CHECK(apart(Shown::Bent, Shown::Glass) > 10.0f);
    CHECK(apart(Shown::Frosted, Shown::Bent) > 5.0f);

    // The vertices go from red at the bottom to white at the top.
    CHECK(wall.at(Shown::VertexColor, 0.0f, 0.8f).y > wall.at(Shown::VertexColor, 0.0f, -0.6f).y * 1.4f);
    // A dull surface has no highlight where the plain one has its own.
    CHECK(wall.at(Shown::Dull, 0.35f, 0.4f).y < wall.at(Shown::Plain, 0.35f, 0.4f).y);
    // The edge the light reaches is lighter than that of the plain surface, and white where the surface is red.
    CHECK(wall.at(Shown::Rim, 0.9f, 0.2f, 0.04f).z > wall.at(Shown::Plain, 0.9f, 0.2f, 0.04f).z * 1.2f);
    // Light comes through the leaf from behind: its shaded side is far from dark.
    CHECK(wall.at(Shown::Leaf, -0.6f, -0.6f).y > wall.at(Shown::Leaf, 0.3f, 0.3f).y * 0.6f);
    // The same everywhere, whatever the light.
    CHECK(math::length(wall.at(Shown::Unshaded, 0.5f, 0.5f) - wall.at(Shown::Unshaded, -0.5f, -0.5f)) < 2.0f);
    // It fades towards its edges, the nearest to the wall, and the other in its middle, the nearest to the camera.
    const auto redness = [&wall](Shown shown, float x) {
        const math::Vec3 colour = wall.at(shown, x, 0.0f, 0.06f);
        return colour.x / std::max(colour.z, 1.0f);
    };
    CHECK(redness(Shown::Near, 0.0f) > 1.1f);
    CHECK(redness(Shown::Far, -0.93f) > redness(Shown::Far, 0.1f) * 1.2f);
}

} // namespace devex::test
