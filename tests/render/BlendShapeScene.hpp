#pragma once

// A floor, a ball and a ball that follows a bone, both swollen on one side: by vertices given to the meshes frame after
// frame, or by meshes made that way from the start. Each renderer must show the same picture both ways.
#include "RenderComparison.hpp"

#include <devex/asset/MeshData.hpp>

namespace devex::test {

[[nodiscard]] inline asset::MeshData swollenBall(bool skinned)
{
    asset::MeshData ball = asset::makeUvSphere(0.5f, 24, 16);
    ball.lods.clear();
    asset::BlendShape side{.name = "side"};
    asset::BlendShape top{.name = "top"};
    for (std::size_t index = 0; index < ball.vertices.size(); ++index)
    {
        const math::Vec3 position = ball.vertices[index].position;
        if (position.x > 0.0f)
        {
            side.deltas.push_back({.vertex = static_cast<std::uint32_t>(index), .position = {position.x * 0.8f, 0.0f, 0.0f}});
        }
        if (position.y > 0.0f)
        {
            top.deltas.push_back({.vertex = static_cast<std::uint32_t>(index), .position = {0.0f, position.y * 0.6f, 0.0f}});
        }
    }
    ball.blendShapes = {std::move(side), std::move(top)};
    const std::array<std::size_t, 2> both{0, 1};
    asset::computeBlendNormals(ball, both);
    for (std::size_t index = 0; index < ball.vertices.size(); ++index)
    {
        ball.extras.push_back({.color = asset::packVertexColor(math::Vec4{0.9f, index % 2 == 0 ? 0.4f : 0.9f, 0.5f, 1.0f})});
        if (skinned)
        {
            ball.skin.push_back({.weights = {1.0f, 0.0f, 0.0f, 0.0f}});
        }
    }
    if (skinned)
    {
        ball.inverseBind = {math::Mat4{1.0f}};
    }
    return ball;
}

[[nodiscard]] inline render::CapturedImage drawBlendShapes(render::RenderApi api, bool made, bool es = false)
{
    auto platform = platform::Platform::create();
    REQUIRE(platform.has_value());
    const bool openGl = api == render::RenderApi::OpenGl;
    auto window = platform->createWindow({.width = 320, .height = 240, .vulkan = !openGl, .openGl = openGl, .hidden = true});
    REQUIRE(window.has_value());
    auto renderer = render::Renderer::create(*platform, *window, {.validation = true, .meshLodError = 0.0f, .api = api, .openGlEs = es});
    if (!renderer)
    {
        FAIL(std::format("{}", renderer.error()));
    }
    const std::array<float, 2> weights{1.0f, 0.5f};
    const auto plane = renderer->createMesh(asset::makePlane(6.0f));
    REQUIRE(plane);
    std::array<render::MeshHandle, 2> balls;
    std::array<asset::MeshData, 2> data{swollenBall(false), swollenBall(true)};
    std::vector<asset::Vertex> vertices;
    for (std::size_t index = 0; index < balls.size(); ++index)
    {
        asset::MeshData mesh = data[index];
        if (made)
        {
            asset::blendVertices(data[index], weights, mesh.vertices);
            mesh.bounds = asset::computeBounds(mesh);
        }
        mesh.blendShapes.clear();
        const auto handle = renderer->createMesh(mesh);
        REQUIRE(handle);
        balls[index] = *handle;
    }
    // As many vertices as the mesh has, no fewer.
    CHECK_FALSE(renderer->updateMesh(balls[0], std::span(data[0].vertices).first(3), 0.0f));
    CHECK_FALSE(renderer->updateMesh({}, data[0].vertices, 0.0f));
    const render::MaterialHandle painted = renderer->createMaterial({.metallicFactor = 0.0f, .roughnessFactor = 0.6f});
    const render::MaterialHandle ground = renderer->createMaterial({.baseColorFactor = {0.6f, 0.6f, 0.65f, 1.0f}, .metallicFactor = 0.0f, .roughnessFactor = 0.9f});
    std::vector<render::CapturedImage> captured;
    constexpr int frames = 16;
    for (int frame = 0; frame < 40 && captured.empty(); ++frame)
    {
        platform->pollEvents([](const platform::Event&) {});
        if (!made && frame <= frames)
        {
            // More frames than are in flight at once, each with other vertices, up to the ones of the picture.
            const float part = static_cast<float>(frame) / static_cast<float>(frames);
            const std::array<float, 2> reached{weights[0] * part * (frame % 2 == 0 || frame == frames ? 1.0f : 0.2f), weights[1] * part};
            for (std::size_t index = 0; index < balls.size(); ++index)
            {
                const std::array<float, 2>& shown = frame == frames ? weights : reached;
                asset::blendVertices(data[index], shown, vertices);
                REQUIRE(renderer->updateMesh(balls[index], vertices, asset::blendReach(data[index], shown)));
            }
        }
        render::RenderWorld& world = renderer->beginFrame();
        world.camera.view = math::lookAt(math::Vec3{0.0f, 1.6f, 3.4f}, math::Vec3{0.0f, 0.5f, 0.0f}, math::Vec3{0.0f, 1.0f, 0.0f});
        world.camera.verticalFov = 0.8f;
        // Nothing of the frames before: the one drawn says where the vertices are.
        world.camera.autoExposure = false;
        world.camera.ev100 = 0.0f;
        world.camera.antialiasing = render::Antialiasing::None;
        world.camera.bloom = 0.0f;
        world.camera.ambientOcclusion = 0.0f;
        world.camera.screenReflections = 0.0f;
        world.environment.color = {0.5f, 0.6f, 0.9f};
        world.environment.intensity = 0.6f;
        world.sun.direction = {-0.4f, -1.0f, -0.3f};
        world.sun.illuminance = {2.5f, 2.4f, 2.2f};
        world.sun.castShadows = true;
        world.meshes.push_back({.mesh = *plane, .material = ground});
        world.meshes.push_back({.mesh = balls[0], .material = painted, .transform = at(-0.9f, 0.5f, 0.0f), .objectId = 1});
        world.boneMatrices.push_back(at(0.5f, 0.5f, 0.2f));
        world.meshes.push_back({.mesh = balls[1], .material = painted, .firstBone = 0, .boneCount = 1, .objectId = 2});
        if (frame == frames + 3)
        {
            static_cast<void>(renderer->requestWindowCapture());
        }
        if (const core::Result<void> presented = renderer->endFrame(); !presented)
        {
            FAIL(std::format("frame {}: {}", frame, presented.error()));
        }
        for (render::CapturedImage& image : renderer->takeCaptures())
        {
            captured.push_back(std::move(image));
        }
    }
    REQUIRE(captured.size() == 1);
    return std::move(captured.front());
}

// The same picture by an API whichever way the vertices came, and as Vulkan draws it.
inline void checkBlendShapes(render::RenderApi api, bool es = false)
{
    const ErrorCapture capture;
    const render::CapturedImage given = drawBlendShapes(api, false, es);
    const render::CapturedImage made = drawBlendShapes(api, true, es);
    REQUIRE(given.rgba.size() == made.rgba.size());
    const Difference ways = compare(given, made, 8);
    INFO(std::format("{} channels differ from the mesh made so, {:.2f} on average", ways.channels, ways.mean));
    CHECK(ways.channels < given.rgba.size() / 500);
    if (api != render::RenderApi::Vulkan)
    {
        const render::CapturedImage vulkan = drawBlendShapes(render::RenderApi::Vulkan, false);
        REQUIRE(given.rgba.size() == vulkan.rgba.size());
        const Difference apart = compare(vulkan, given, 12);
        INFO(std::format("{} channels differ from Vulkan, {:.2f} on average", apart.channels, apart.mean));
        CHECK(apart.channels < vulkan.rgba.size() / 60);
        CHECK(apart.mean < 2.5);
    }
    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

} // namespace devex::test
