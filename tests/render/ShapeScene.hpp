#pragma once

// Lines, polygons and the blends of the 2D plane, drawn by one API, for the tests that compare the renderers.
#include "RenderComparison.hpp"

#include <devex/render/Shapes2D.hpp>

namespace devex::test {

// A plain backdrop, whose colour the blends change, with a sprite of each way to blend on it; then lines: a textured one
// with sharp corners, a translucent one with round corners and ends, one with faded edges and a gradient; then a hollow
// polygon with a texture turned and a colour for each point, and one drawn by a shader of the project that multiplies.
[[nodiscard]] inline devex::render::CapturedImage drawShapes(devex::render::RenderApi api, const devex::asset::ShaderData& shader, bool es = false)
{
    using devex::math::Vec2;
    using devex::math::Vec4;
    auto platform = devex::platform::Platform::create();
    REQUIRE(platform.has_value());
    const bool openGl = api == devex::render::RenderApi::OpenGl;
    auto window = platform->createWindow({.width = 320, .height = 240, .vulkan = !openGl, .openGl = openGl, .hidden = true});
    REQUIRE(window.has_value());
    auto renderer = devex::render::Renderer::create(*platform, *window, {.validation = true, .api = api, .openGlEs = es});
    if (!renderer)
    {
        FAIL(std::format("{}", renderer.error()));
    }
    devex::asset::TextureData stripes{.format = devex::asset::TextureFormat::Rgba8Srgb, .filter = devex::asset::TextureFilter::Nearest};
    stripes.mips.push_back({.width = 2,
                            .height = 2,
                            .bytes = {std::byte{240}, std::byte{200}, std::byte{60}, std::byte{255}, std::byte{60}, std::byte{80},
                                      std::byte{220}, std::byte{255}, std::byte{220}, std::byte{60}, std::byte{80}, std::byte{255},
                                      std::byte{240}, std::byte{240}, std::byte{240}, std::byte{255}}});
    const auto texture = renderer->createTexture(stripes);
    REQUIRE(texture.has_value());
    const auto created = renderer->createShader(shader);
    REQUIRE(created.has_value());
    const devex::render::MaterialHandle material = renderer->createMaterial({.shader = *created, .parameters = {{0.2f, 0.9f, 0.4f, 0.0f}}});

    std::vector<devex::render::CapturedImage> captured;
    for (int frame = 0; frame < 10 && captured.empty(); ++frame)
    {
        devex::render::RenderWorld& world = renderer->beginFrame();
        world.camera.view = devex::math::inverse(at(0.0f, 0.0f, 10.0f));
        world.camera.projection = devex::render::Projection::Orthographic;
        world.camera.orthographicSize = 3.0f;
        world.camera.farPlane = 100.0f;
        world.camera.autoExposure = false;
        world.camera.ev100 = 0.0f;
        world.camera.antialiasing = devex::render::Antialiasing::None;
        world.camera.tonemapper = devex::render::Tonemapper::None;
        world.camera.bloom = 0.0f;
        world.environment.color = {0.0f, 0.0f, 0.0f};
        // The shadow keeps its darkness whatever the tint.
        world.canvasModulate = {0.9f, 0.9f, 0.9f};
        world.sprites.push_back({.size = {8.0f, 6.0f}, .color = {0.5f, 0.5f, 0.5f, 1.0f}, .unshaded = true, .order = -1});
        constexpr std::array blends{devex::render::SpriteBlend::Alpha, devex::render::SpriteBlend::Additive, devex::render::SpriteBlend::Subtract,
                                    devex::render::SpriteBlend::Multiply, devex::render::SpriteBlend::Premultiplied};
        for (std::size_t index = 0; index < blends.size(); ++index)
        {
            world.sprites.push_back({.transform = at(-3.0f + 1.5f * static_cast<float>(index), 2.2f, 0.0f), .size = {1.1f, 1.1f},
                                     .color = {0.4f, 0.2f, 0.1f, 0.5f}, .blend = blends[index]});
        }
        const auto add = [&world](std::size_t first, devex::render::RenderShape shape) {
            shape.firstPatch = static_cast<std::uint32_t>(first);
            shape.patchCount = static_cast<std::uint32_t>(world.shapePatches.size() - first);
            shape.low = {-4.0f, -4.0f};
            shape.high = {4.0f, 4.0f};
            world.shapes.push_back(shape);
        };
        std::size_t first = world.shapePatches.size();
        const std::array<Vec2, 4> zigzag{Vec2{-3.6f, 0.4f}, Vec2{-2.6f, 1.2f}, Vec2{-1.9f, 0.3f}, Vec2{-0.6f, 1.0f}};
        devex::render::buildLine(zigzag, {.width = 0.4f, .tileLength = 0.4f}, world.shapePatches);
        add(first, {.texture = *texture, .clampAcross = true});
        first = world.shapePatches.size();
        const std::array<Vec2, 3> bend{Vec2{0.2f, 0.4f}, Vec2{1.4f, 1.2f}, Vec2{1.8f, 0.2f}};
        devex::render::buildLine(bend, {.width = 0.45f, .joint = devex::render::ShapeJoint::Round, .beginCap = devex::render::ShapeCap::Round,
                                        .endCap = devex::render::ShapeCap::Round}, world.shapePatches);
        add(first, {.color = {0.1f, 0.3f, 0.9f, 0.5f}});
        first = world.shapePatches.size();
        const std::array<Vec2, 3> arrow{Vec2{2.4f, 0.2f}, Vec2{3.3f, 0.6f}, Vec2{2.5f, 1.4f}};
        const std::array<Vec4, 3> colors{Vec4{1.0f, 0.1f, 0.1f, 1.0f}, Vec4{1.0f, 1.0f, 0.1f, 1.0f}, Vec4{0.1f, 0.2f, 1.0f, 0.2f}};
        devex::render::buildLine(arrow, {.width = 0.35f, .gradient = colors, .joint = devex::render::ShapeJoint::Bevel, .faded = true},
                                 world.shapePatches);
        add(first, {});
        // A hollow outline, its texture turned by a fifth of a turn.
        const auto polygon = [&world](const std::vector<Vec2>& points, bool faded) {
            const std::vector<std::uint32_t> triangles = devex::render::triangulate(points);
            for (std::size_t corner = 0; corner + 2 < triangles.size(); corner += 3)
            {
                const std::array<std::uint32_t, 3> at{triangles[corner], triangles[corner + 1], triangles[corner + 2]};
                devex::render::RenderShapePatch patch;
                for (std::size_t index = 0; index < 3; ++index)
                {
                    const Vec2 point = points[at[index]];
                    patch.points[index] = point;
                    patch.uvs[index] = {point.x * 0.31f + point.y * 0.95f, point.x * 0.95f - point.y * 0.31f};
                    patch.colors[index] = {0.3f + 0.2f * static_cast<float>(at[index] % 3), 0.9f, 0.4f, 1.0f};
                }
                patch.points[3] = patch.points[2];
                const auto side = [&](std::uint32_t from, std::uint32_t to) {
                    return (from + 1) % points.size() == to || (to + 1) % points.size() == from;
                };
                if (faded)
                {
                    patch.fadedEdges = static_cast<std::uint8_t>((side(at[0], at[1]) ? devex::render::patchFirstEdge : 0U) |
                                                                 (side(at[1], at[2]) ? devex::render::patchSecondEdge : 0U) |
                                                                 (side(at[2], at[0]) ? devex::render::patchDiagonal : 0U));
                }
                world.shapePatches.push_back(patch);
            }
        };
        first = world.shapePatches.size();
        polygon({{-3.5f, -2.6f}, {-0.6f, -2.5f}, {-0.7f, -0.6f}, {-2.1f, -1.7f}, {-3.4f, -0.4f}}, true);
        add(first, {.texture = *texture});
        first = world.shapePatches.size();
        polygon({{0.3f, -2.5f}, {3.4f, -2.6f}, {3.1f, -0.5f}, {0.6f, -0.7f}}, false);
        add(first, {.texture = *texture, .material = material});
        if (frame == 3)
        {
            static_cast<void>(renderer->requestWindowCapture());
        }
        const devex::core::Result<void> presented = renderer->endFrame();
        if (!presented)
        {
            FAIL(std::format("frame {}: {}", frame, presented.error()));
        }
        for (devex::render::CapturedImage& image : renderer->takeCaptures())
        {
            captured.push_back(std::move(image));
        }
    }
    renderer->destroyTexture(*texture);
    REQUIRE(captured.size() == 1);
    return std::move(captured.front());
}

// The shader of the last polygon, which multiplies what is behind it.
inline constexpr std::string_view shapeShader = R"(shader_type canvas_item;
render_mode blend_mul;
uniform float3 tint : source_color = float3(1.0, 1.0, 1.0);
void fragment()
{
    COLOR.rgb = lerp(COLOR.rgb, tint, frac(UV.x));
}
)";

} // namespace devex::test
