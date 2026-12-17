// The light the surfaces send each other in real time, by Vulkan: rooms whose light is known beforehand.
#include "LightScenes.hpp"

#include <catch2/catch_test_macros.hpp>

using devex::math::Vec3;

namespace {

constexpr auto vulkan = devex::render::RenderApi::Vulkan;

// A room of a size around the origin, its walls as thick as said, seen from inside: from near a corner of it to the other end.
struct Room
{
    Vec3 size{6.0f, 4.0f, 6.0f};
    float walls = 0.3f;
};

void lookAt(devex::render::RenderWorld& world, Vec3 from, Vec3 to)
{
    world.camera.view = devex::math::lookAt(from, to, Vec3{0.0f, 1.0f, 0.0f});
    world.camera.verticalFov = devex::math::radians(60.0f);
    world.camera.nearPlane = 0.05f;
    world.camera.farPlane = 200.0f;
}

// The walls of a room: left, right, floor, ceiling, back and front, each with its material.
void addRoom(const devex::test::LightStage& stage, devex::render::RenderWorld& world, const Room& room,
             const std::array<devex::render::MaterialHandle, 6>& materials)
{
    for (int side = 0; side < 6; ++side)
    {
        const int axis = side / 2;
        const float sign = side % 2 == 0 ? -1.0f : 1.0f;
        Vec3 center{0.0f};
        center[axis] = sign * (room.size[axis] + room.walls) * 0.5f;
        Vec3 size = room.size + Vec3{2.0f * room.walls};
        size[axis] = room.walls;
        world.meshes.push_back({.mesh = stage.cube, .material = materials[static_cast<std::size_t>(side)], .transform = devex::test::box(center, size)});
    }
}

[[nodiscard]] std::array<devex::render::MaterialHandle, 6> all(devex::render::MaterialHandle material)
{
    return {material, material, material, material, material, material};
}

} // namespace

TEST_CASE("A closed room holds the light its walls send each other", "[render][gpu][global illumination]")
{
    // Walls that glow with 0.1 and send half of what they receive: each sees 0.1 + 0.5 * (0.1 + 0.5 * ...) = 0.2 everywhere.
    devex::render::MaterialHandle glowing;
    const devex::render::CapturedImage image = devex::test::drawStage(
        vulkan,
        [&](devex::test::LightStage& stage) {
            glowing = stage.renderer.createMaterial(
                {.baseColorFactor = {0.5f, 0.5f, 0.5f, 1.0f}, .roughnessFactor = 1.0f, .emissiveFactor = {0.1f, 0.1f, 0.1f}});
        },
        [&](const devex::test::LightStage& stage, devex::render::RenderWorld& world) {
            lookAt(world, {-2.5f, 0.3f, -2.5f}, {2.5f, -0.5f, 2.5f});
            addRoom(stage, world, {}, all(glowing));
            world.globalIllumination.enabled = true;
        },
        60);
    for (const auto& [x, y] : {std::pair{160, 120}, {60, 60}, {260, 60}, {60, 180}, {260, 180}, {160, 30}})
    {
        INFO(x << ", " << y);
        CHECK(devex::test::lightAt(image, x, y) > 0.18f);
        CHECK(devex::test::lightAt(image, x, y) < 0.22f);
    }
}

TEST_CASE("A lamp lights a room by its walls, which colour each other", "[render][gpu][global illumination]")
{
    devex::render::MaterialHandle white;
    devex::render::MaterialHandle red;
    devex::render::MaterialHandle green;
    const auto draw = [&](bool lit) {
        return devex::test::drawStage(
            vulkan,
            [&](devex::test::LightStage& stage) {
                white = stage.renderer.createMaterial({.baseColorFactor = {0.75f, 0.75f, 0.75f, 1.0f}, .roughnessFactor = 1.0f});
                red = stage.renderer.createMaterial({.baseColorFactor = {0.6f, 0.05f, 0.05f, 1.0f}, .roughnessFactor = 1.0f});
                green = stage.renderer.createMaterial({.baseColorFactor = {0.1f, 0.5f, 0.1f, 1.0f}, .roughnessFactor = 1.0f});
            },
            [&](const devex::test::LightStage& stage, devex::render::RenderWorld& world) {
                lookAt(world, {0.0f, 0.0f, 2.9f}, {0.0f, -0.2f, -3.0f});
                world.camera.verticalFov = devex::math::radians(75.0f);
                addRoom(stage, world, {}, {red, green, white, white, white, white});
                world.meshes.push_back(
                    {.mesh = stage.cube, .material = white, .transform = devex::test::box({-1.0f, -1.0f, -1.4f}, {1.4f, 2.0f, 1.4f})});
                world.meshes.push_back(
                    {.mesh = stage.cube, .material = white, .transform = devex::test::box({1.1f, -1.5f, 0.2f}, {1.0f, 1.0f, 1.0f})});
                world.lights.push_back({.type = devex::render::LightType::Point,
                                        .position = {0.0f, 1.2f, 0.0f},
                                        .intensity = Vec3{1.6f},
                                        .range = 20.0f,
                                        .castShadows = true});
                world.globalIllumination.enabled = lit;
            },
            lit ? 60 : 5);
    };
    const devex::render::CapturedImage image = draw(true);
    const devex::render::CapturedImage dark = draw(false);
    // The shadow of the tall box on the red wall, black without the light of the room.
    CHECK(devex::test::lightAt(dark, 60, 165, 0) < 0.002f);
    CHECK(devex::test::lightAt(image, 60, 165, 0) > 0.01f);
    // The white floor is redder at the foot of the red wall, and greener at that of the green one.
    CHECK(devex::test::lightAt(image, 60, 225, 0) > devex::test::lightAt(image, 60, 225, 1) * 1.1f);
    CHECK(devex::test::lightAt(image, 290, 225, 1) > devex::test::lightAt(image, 290, 225, 0) * 1.1f);
}

TEST_CASE("A closed room stays dark under the sun, and a door that opens lights it", "[render][gpu][global illumination]")
{
    // Walls of 20 centimeters, as thick as a voxel, under a bright sky and the sun.
    const auto draw = [](bool open, int frames, bool blocks = true) {
        return devex::test::drawStage(
            vulkan, {},
            [=, frame = 0](const devex::test::LightStage& stage, devex::render::RenderWorld& world) mutable {
                // From a corner of the room, away from its door.
                lookAt(world, {2.5f, 0.0f, 2.5f}, {-2.5f, -0.6f, 1.0f});
                world.environment.intensity = 1.0f;
                world.environment.color = {0.4f, 0.4f, 0.4f};
                world.sun = {.direction = {0.3f, -1.0f, 0.6f}, .illuminance = Vec3{3.0f}};
                world.meshes.push_back({.mesh = stage.plane,
                                        .material = stage.grey,
                                        .transform = devex::math::translate(devex::math::Mat4(1.0f), Vec3{0.0f, -2.2f, 0.0f})});
                addRoom(stage, world, {.walls = 0.2f}, all(stage.grey));
                // The back wall, at -Z, goes after a while.
                const bool away = open && frame >= 60;
                world.meshes[5].globalIllumination = blocks;
                if (away)
                {
                    world.meshes.erase(world.meshes.begin() + 5);
                }
                world.globalIllumination.enabled = true;
                ++frame;
            },
            frames);
    };
    const float closed = devex::test::lightAt(draw(false, 120), 160, 120);
    const float opened = devex::test::lightAt(draw(true, 180), 160, 120);
    INFO(closed << " closed, " << opened << " open");
    CHECK(closed < 0.004f);
    CHECK(opened > 0.03f);
    // A wall that takes no part in it lets the light in, though it is drawn.
    CHECK(devex::test::lightAt(draw(false, 120, false), 160, 120) > 0.03f);
}

TEST_CASE("The light of a room follows the camera as it walks", "[render][gpu][global illumination]")
{
    // A corridor whose walls glow as those of the first room, walked from one end to the other: what comes into the grids is lit at once.
    devex::render::MaterialHandle glowing;
    bool settled = false;
    const devex::render::CapturedImage image = devex::test::drawStage(
        vulkan,
        [&](devex::test::LightStage& stage) {
            glowing = stage.renderer.createMaterial(
                {.baseColorFactor = {0.5f, 0.5f, 0.5f, 1.0f}, .roughnessFactor = 1.0f, .emissiveFactor = {0.1f, 0.1f, 0.1f}});
        },
        [&, frame = 0](const devex::test::LightStage& stage, devex::render::RenderWorld& world) mutable {
            const float along = -30.0f + 0.5f * static_cast<float>(std::min(frame, 120));
            lookAt(world, {along, 0.3f, 0.5f}, {along + 5.0f, -0.5f, 0.0f});
            addRoom(stage, world, {.size = {80.0f, 4.0f, 6.0f}}, all(glowing));
            world.globalIllumination.enabled = true;
            world.globalIllumination.cascades = 2;
            // Once nothing has changed for a while, what shows it may rest.
            settled = frame > 0 && !stage.renderer.stats().globalIlluminationSettles;
            CHECK((frame != 10 || !settled));
            ++frame;
        },
        200);
    CHECK(settled);
    for (const auto& [x, y] : {std::pair{160, 120}, {20, 60}, {300, 60}, {20, 200}, {300, 200}, {160, 30}})
    {
        INFO(x << ", " << y);
        CHECK(devex::test::lightAt(image, x, y) > 0.18f);
        CHECK(devex::test::lightAt(image, x, y) < 0.22f);
    }
}

TEST_CASE("Under an open sky, the floor receives as much light with the global illumination as without", "[render][gpu][global illumination]")
{
    const auto draw = [](bool lit) {
        return devex::test::drawStage(
            vulkan, {},
            [=](const devex::test::LightStage& stage, devex::render::RenderWorld& world) {
                devex::test::lookDown(world, 6.0f);
                world.environment.intensity = 1.0f;
                world.environment.color = {0.5f, 0.6f, 0.8f};
                world.meshes.push_back({.mesh = stage.plane, .material = stage.grey});
                world.globalIllumination.enabled = lit;
            },
            lit ? 60 : 5);
    };
    const devex::render::CapturedImage with = draw(true);
    const devex::render::CapturedImage without = draw(false);
    for (int channel = 0; channel < 3; ++channel)
    {
        const float expected = devex::test::lightAt(without, 160, 120, channel);
        INFO("channel " << channel << ", " << expected);
        CHECK(std::abs(devex::test::lightAt(with, 160, 120, channel) - expected) < 0.04f * expected);
        CHECK(std::abs(devex::test::lightAt(with, 40, 40, channel) - expected) < 0.04f * expected);
    }
}

TEST_CASE("The ground of a terrain colours what stands above it", "[render][gpu][global illumination]")
{
    // A flat red terrain under the sun, and a board above it seen from below.
    devex::render::TerrainTextures textures;
    devex::render::MaterialHandle red;
    constexpr std::uint32_t resolution = 33;
    const auto draw = [&](bool ground) {
        return devex::test::drawStage(
            vulkan,
            [&](devex::test::LightStage& stage) {
                const auto map = [&](devex::asset::TextureFormat format, devex::asset::TextureFilter filter, std::initializer_list<int> texel) {
                    devex::asset::TextureData data{.format = format, .filter = filter};
                    data.mips.push_back({.width = resolution, .height = resolution});
                    for (std::uint32_t index = 0; index < resolution * resolution; ++index)
                    {
                        for (const int value : texel)
                        {
                            data.mips.back().bytes.push_back(static_cast<std::byte>(value));
                        }
                    }
                    const auto created = stage.renderer.createTexture(data);
                    REQUIRE(created.has_value());
                    return *created;
                };
                using Format = devex::asset::TextureFormat;
                using Filter = devex::asset::TextureFilter;
                textures.heights = map(Format::R32Float, Filter::Nearest, {0, 0, 0, 0});
                textures.slopes = map(Format::Rgba16Float, Filter::Linear, {0, 0, 0, 0, 0, 0, 0, 0});
                textures.paint0 = map(Format::Rgba8Unorm, Filter::Linear, {255, 0, 0, 0});
                textures.paint1 = map(Format::Rgba8Unorm, Filter::Linear, {0, 0, 0, 0});
                textures.detail = map(Format::Rgba8Unorm, Filter::Linear, {0, 0, 0, 255});
                red = stage.renderer.createMaterial({.baseColorFactor = {0.7f, 0.05f, 0.05f, 1.0f}, .roughnessFactor = 1.0f});
            },
            [&](const devex::test::LightStage& stage, devex::render::RenderWorld& world) {
                lookAt(world, {0.0f, 0.5f, 4.0f}, {0.0f, 2.0f, 0.0f});
                world.sun = {.direction = {0.1f, -1.0f, 0.1f}, .illuminance = Vec3{3.0f}};
                world.meshes.push_back({.mesh = stage.cube, .material = stage.grey, .transform = devex::test::box({0.0f, 2.2f, 0.0f}, {3.0f, 0.3f, 3.0f})});
                if (ground)
                {
                    world.terrains.push_back({.textures = textures,
                                              .resolution = resolution,
                                              .origin = {-16.0f, 0.0f, -16.0f},
                                              .size = 32.0f,
                                              .blockHeights = {{0.0f, 0.0f}},
                                              .blockGrass = {0},
                                              .layers = {red},
                                              .layerCount = 1});
                }
                world.globalIllumination.enabled = true;
            },
            60);
    };
    const devex::render::CapturedImage with = draw(true);
    const devex::render::CapturedImage without = draw(false);
    CHECK(devex::test::lightAt(with, 160, 110, 0) > 0.02f);
    CHECK(devex::test::lightAt(with, 160, 110, 0) > devex::test::lightAt(with, 160, 110, 1) * 4.0f);
    CHECK(devex::test::lightAt(without, 160, 110, 0) < 0.002f);
}
