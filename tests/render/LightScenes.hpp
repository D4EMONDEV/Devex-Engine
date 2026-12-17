#pragma once

// The scenes the tests of lights and shadows draw, by any of the renderers: a floor seen from above, whose brightness is
// measured along a line.
#include "RenderComparison.hpp"

#include <devex/math/Math.hpp>

#include <functional>
#include <span>

namespace devex::test {

// What a scene of lights is made of, kept for all its frames.
struct LightStage
{
    devex::render::Renderer& renderer;
    devex::render::MeshHandle cube;
    devex::render::MeshHandle plane;
    devex::render::MaterialHandle grey;
};

// The window of a scene once it has been drawn `frames` times: `prepare` makes its materials, and `fill` its world every frame.
// The camera shows light as it is, without anything that would change it.
[[nodiscard]] inline devex::render::CapturedImage drawStage(devex::render::RenderApi api, const std::function<void(LightStage&)>& prepare,
                                                            const std::function<void(const LightStage&, devex::render::RenderWorld&)>& fill, int frames = 5)
{
    auto platform = devex::platform::Platform::create();
    REQUIRE(platform.has_value());
    const bool openGl = api == devex::render::RenderApi::OpenGl;
    auto window = platform->createWindow({.width = 320, .height = 240, .vulkan = !openGl, .openGl = openGl, .hidden = true});
    REQUIRE(window.has_value());
    auto renderer = devex::render::Renderer::create(*platform, *window, {.validation = true, .meshLodError = 0.0f, .api = api});
    if (!renderer)
    {
        FAIL(std::format("{}", renderer.error()));
    }
    const auto cube = renderer->createMesh(devex::asset::makeCube());
    const auto plane = renderer->createMesh(devex::asset::makePlane(40.0f));
    REQUIRE((cube && plane));
    LightStage stage{.renderer = *renderer,
                     .cube = *cube,
                     .plane = *plane,
                     .grey = renderer->createMaterial({.baseColorFactor = {0.5f, 0.5f, 0.5f, 1.0f}, .roughnessFactor = 1.0f})};
    if (prepare)
    {
        prepare(stage);
    }

    std::vector<devex::render::CapturedImage> captured;
    for (int frame = 0; frame < frames + 8 && captured.empty(); ++frame)
    {
        devex::render::RenderWorld& world = renderer->beginFrame();
        world.camera.autoExposure = false;
        world.camera.ev100 = 0.0f;
        world.camera.antialiasing = devex::render::Antialiasing::None;
        world.camera.tonemapper = devex::render::Tonemapper::None;
        world.camera.bloom = 0.0f;
        world.camera.ambientOcclusion = 0.0f;
        world.camera.screenReflections = 0.0f;
        world.environment.intensity = 0.0f;
        fill(stage, world);
        if (frame == frames)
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
    REQUIRE(captured.size() == 1);
    return std::move(captured.front());
}

// Straight down on the floor, `height` meters of it from the top of the image to its bottom: X goes to the right, Z down.
inline void lookDown(devex::render::RenderWorld& world, float height)
{
    world.camera.projection = devex::render::Projection::Orthographic;
    world.camera.orthographicSize = height * 0.5f;
    world.camera.view = devex::math::lookAt(devex::math::Vec3{0.0f, 20.0f, 0.0f}, devex::math::Vec3{0.0f}, devex::math::Vec3{0.0f, 0.0f, -1.0f});
    world.camera.farPlane = 60.0f;
}

// A box of a size around a point.
[[nodiscard]] inline devex::math::Mat4 box(devex::math::Vec3 center, devex::math::Vec3 size)
{
    return devex::math::scale(devex::math::translate(devex::math::Mat4(1.0f), center), size);
}

// A channel of a pixel as light rather than as the display encodes it.
[[nodiscard]] inline float lightAt(const devex::render::CapturedImage& image, int x, int y, int channel = 1)
{
    const float value = static_cast<float>(image.rgba[(static_cast<std::size_t>(y) * image.width + static_cast<std::size_t>(x)) * 4 +
                                                      static_cast<std::size_t>(channel)]) /
                        255.0f;
    return value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
}

// How many pixels of a column stand between a fifth and four fifths of its brightest one, from a row to another: the width of
// the edge of a shadow.
[[nodiscard]] inline int edgeWidth(const devex::render::CapturedImage& image, int column, int from, int to)
{
    float most = 0.0f;
    for (int y = from; y < to; ++y)
    {
        most = std::max(most, lightAt(image, column, y));
    }
    int between = 0;
    for (int y = from; y < to; ++y)
    {
        const float share = lightAt(image, column, y) / std::max(most, 1e-6f);
        between += share > 0.2f && share < 0.8f ? 1 : 0;
    }
    return between;
}

enum class Lamp
{
    Sun,
    Point,
    Spot,
};

// The floor seen from above, with the shadow of a board that floats at a height beside the middle: it spans the top half of
// the image, so that its edge crosses the middle of every column it darkens.
[[nodiscard]] inline devex::render::CapturedImage drawBoard(devex::render::RenderApi api, Lamp lamp, float size, float height)
{
    return drawStage(api, {}, [=](const LightStage& stage, devex::render::RenderWorld& world) {
        lookDown(world, 6.0f);
        world.meshes.push_back({.mesh = stage.plane, .material = stage.grey});
        // Its long edge is along X, and what shows of it is hidden by nothing: the light comes from the side.
        world.meshes.push_back({.mesh = stage.cube, .material = stage.grey, .transform = box({-5.0f, height, -3.0f}, {6.0f, 0.05f, 6.0f})});
        if (lamp == Lamp::Sun)
        {
            world.sun.direction = {1.0f, -1.0f, 0.0f};
            world.sun.illuminance = devex::math::Vec3{4.0f};
            world.sun.angularSize = size;
            world.sun.shadowDistance = 40.0f;
            return;
        }
        // Above the line of the edge, as far to the side.
        world.lights.push_back({.type = lamp == Lamp::Point ? devex::render::LightType::Point : devex::render::LightType::Spot,
                                .position = {-4.0f, 5.0f, 0.0f},
                                .direction = devex::math::normalize(devex::math::Vec3{0.8f, -1.0f, 0.0f}),
                                .intensity = devex::math::Vec3{60.0f},
                                .range = 20.0f,
                                .innerAngle = devex::math::radians(40.0f),
                                .outerAngle = devex::math::radians(50.0f),
                                .castShadows = true,
                                .size = size});
    });
}

// The same with a pane of glass for the board, two meters high, and a block that stands above it, between it and the light.
[[nodiscard]] inline devex::render::CapturedImage drawGlass(devex::render::RenderApi api, Lamp lamp, devex::math::Vec4 color, float size = 0.0f,
                                                            bool castShadows = true)
{
    devex::render::MaterialHandle glass;
    return drawStage(
        api,
        [&](LightStage& stage) {
            glass = stage.renderer.createMaterial({.baseColorFactor = color, .roughnessFactor = 1.0f, .alphaMode = devex::asset::AlphaMode::Blend});
        },
        [&](const LightStage& stage, devex::render::RenderWorld& world) {
            lookDown(world, 6.0f);
            world.meshes.push_back({.mesh = stage.plane, .material = stage.grey});
            world.meshes.push_back({.mesh = stage.cube, .material = glass, .transform = box({-5.0f, 2.0f, -3.0f}, {6.0f, 0.05f, 6.0f}),
                                    .castShadows = castShadows});
            if (lamp == Lamp::Sun)
            {
                world.meshes.push_back({.mesh = stage.cube, .material = stage.grey, .transform = box({-3.5f, 3.0f, -2.0f}, {0.5f, 0.1f, 0.5f})});
                world.sun.direction = {1.0f, -1.0f, 0.0f};
                world.sun.illuminance = devex::math::Vec3{4.0f};
                world.sun.angularSize = size;
                world.sun.shadowDistance = 40.0f;
                return;
            }
            world.lights.push_back({.type = lamp == Lamp::Point ? devex::render::LightType::Point : devex::render::LightType::Spot,
                                    .position = {-4.0f, 5.0f, 0.0f},
                                    .direction = devex::math::normalize(devex::math::Vec3{0.8f, -1.0f, 0.0f}),
                                    .intensity = devex::math::Vec3{60.0f},
                                    .range = 20.0f,
                                    .innerAngle = devex::math::radians(40.0f),
                                    .outerAngle = devex::math::radians(50.0f),
                                    .castShadows = true,
                                    .size = size});
        });
}

// How much of each channel of the light the glass lets through to the floor: what its shadow has of it beside what the floor
// has as far from a lamp on the other side of the line of the edge.
[[nodiscard]] inline devex::math::Vec3 lightThrough(const devex::render::CapturedImage& image, int column)
{
    devex::math::Vec3 share{0.0f};
    for (int channel = 0; channel < 3; ++channel)
    {
        float shaded = 0.0f;
        float open = 0.0f;
        // Over a square, which evens out the pattern of those that keep no colour.
        for (int pixel = 0; pixel < 144; ++pixel)
        {
            shaded += lightAt(image, column + pixel % 12 - 6, 80 + pixel / 12, channel);
            open += lightAt(image, column + pixel % 12 - 6, 159 - pixel / 12, channel);
        }
        share[channel] = shaded / std::max(open, 1e-6f);
    }
    return share;
}

// The width of the edge of the shadow, in pixels of 2.5 cm, along a column through its middle: the board hides the floor up to
// the column 80, and its shadow goes on past it.
[[nodiscard]] inline int widthOf(const devex::render::CapturedImage& image, int column)
{
    return edgeWidth(image, column, 40, 200);
}

inline void checkErrors(const ErrorCapture& capture)
{
    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

inline void checkSoftness(devex::render::RenderApi api)
{
    const ErrorCapture capture;
    constexpr float tenDegrees = 0.17453f;
    // A board 2 m high, 2.8 m away along the light: the edge is half a meter wide, 20 pixels, of which the middle counts here.
    const int sharp = widthOf(drawBoard(api, Lamp::Sun, 0.0f, 2.0f), 115);
    const devex::render::CapturedImage high = drawBoard(api, Lamp::Sun, tenDegrees, 2.0f);
    const int wide = widthOf(high, 115);
    const int low = widthOf(drawBoard(api, Lamp::Sun, tenDegrees, 0.5f), 90);
    INFO(std::format("{} pixels when sharp, {} far from the board, {} near it", sharp, wide, low));
    CHECK(sharp <= 3);
    CHECK(wide >= 8);
    CHECK(wide <= 16);
    CHECK(low >= 2);
    CHECK(low <= wide / 2);
    // What is far from the edge is whole: lit, and dark.
    CHECK(lightAt(high, 115, 200) > 0.2f);
    CHECK(lightAt(high, 115, 40) < 0.02f);

    for (const Lamp lamp : {Lamp::Point, Lamp::Spot})
    {
        const devex::render::CapturedImage soft = drawBoard(api, lamp, 0.6f, 2.0f);
        const int narrow = widthOf(drawBoard(api, lamp, 0.0f, 2.0f), 105);
        INFO(std::format("a light of {} pixels when sharp, {} when large", narrow, widthOf(soft, 105)));
        CHECK(narrow <= 5);
        // The gap is two thirds of the distance from the light to the board: an edge of 40 cm, 16 pixels.
        CHECK(widthOf(soft, 105) >= 6);
        CHECK(widthOf(soft, 105) <= 14);
        CHECK(lightAt(soft, 105, 40) < 0.02f);
    }
    checkErrors(capture);
}


// Stained glass colours the light where the renderer keeps its colour, and shades it as much everywhere else.
inline void checkGlass(devex::render::RenderApi api, bool coloured)
{
    const ErrorCapture capture;
    // At two fifths, red glass stops two fifths of the light, and four fifths of what is not red.
    const devex::math::Vec4 red{1.0f, 0.1f, 0.1f, 0.4f};
    const devex::math::Vec3 expected = coloured ? devex::math::Vec3{0.6f, 0.168f, 0.168f} : devex::math::Vec3{0.26f};
    for (const Lamp lamp : {Lamp::Sun, Lamp::Point, Lamp::Spot})
    {
        for (const float size : {0.0f, lamp == Lamp::Sun ? 0.05f : 0.2f})
        {
            const devex::render::CapturedImage image = drawGlass(api, lamp, red, size);
            const devex::math::Vec3 share = lightThrough(image, lamp == Lamp::Sun ? 115 : 105);
            CAPTURE(static_cast<int>(lamp), size, share.r, share.g, share.b);
            for (int channel = 0; channel < 3; ++channel)
            {
                CHECK(std::abs(share[channel] - expected[channel]) < 0.06f);
            }
            if (lamp == Lamp::Sun)
            {
                // What stands between the glass and the light keeps its light whole.
                CHECK(lightAt(image, 20, 40, 1) > lightAt(image, 250, 200, 1) * 0.95f);
            }
        }
    }
    // A clear pane hardly dims the light, one told not to does not at all.
    CHECK(lightThrough(drawGlass(api, Lamp::Sun, {1.0f, 1.0f, 1.0f, 0.1f}), 115).g > 0.82f);
    CHECK(lightThrough(drawGlass(api, Lamp::Sun, red, 0.0f, false), 115).g > 0.97f);
    checkErrors(capture);
}

// A board 40 cm over the floor, five meters under a light: its shadow shows right beside it.
inline void checkContact(devex::render::RenderApi api)
{
    const ErrorCapture capture;
    for (const Lamp lamp : {Lamp::Point, Lamp::Spot})
    {
        const devex::render::CapturedImage image = drawBoard(api, lamp, 0.0f, 0.4f);
        CHECK(lightAt(image, 83, 60) < 0.02f);
        CHECK(lightAt(image, 95, 60) > 0.1f);
        // Nor does the floor shadow itself, under the light as far from it.
        for (int x = 100; x < 310; x += 7)
        {
            CAPTURE(x, lightAt(image, x, 130), lightAt(image, x - 7, 130));
            CHECK(lightAt(image, x, 130) > lightAt(image, x - 7, 130) * 0.8f);
        }
    }
    checkErrors(capture);
}

} // namespace devex::test
