#include "render/FramePreparation.hpp"

#include <catch2/catch_test_macros.hpp>

#include <vector>

namespace math = devex::math;
using devex::render::RenderWorld;

namespace {

// A camera that sees the plane of the sprites from far enough to take every sprite of the tests.
[[nodiscard]] devex::render::Frustum seeing()
{
    const math::Mat4 view = math::lookAt(math::Vec3{0.0f, 0.0f, 50.0f}, math::Vec3{0.0f}, math::Vec3{0.0f, 1.0f, 0.0f});
    return devex::render::frustumOf(math::perspective(math::radians(90.0f), 1.0f, 0.1f, 500.0f) * view);
}

[[nodiscard]] devex::render::SpriteResources resources()
{
    return {.textureSlot = [](devex::render::TextureHandle) { return devex::render::noParticleTexture; },
            .materialIndex = [](devex::render::MaterialHandle) { return 0U; },
            .canvasShader = [](devex::render::MaterialHandle) { return devex::render::ShaderHandle{}; },
            .sortDistance = [](math::Vec3 point) { return 50.0f - point.z; }};
}

[[nodiscard]] devex::render::RenderSprite sprite(std::int32_t layer, std::int32_t order, float x, float z = 0.0f)
{
    devex::render::RenderSprite made;
    made.transform = math::translate(math::Mat4{1.0f}, math::Vec3{x, 0.0f, z});
    made.size = math::Vec2{1.0f};
    made.pivot = math::Vec2{0.5f};
    made.layer = layer;
    made.order = order;
    return made;
}

} // namespace

TEST_CASE("Sprites are drawn by layer, then by order, then the farthest first", "[render][sprites]")
{
    RenderWorld world;
    world.sprites = {sprite(1, 0, 0.0f), sprite(0, 5, 1.0f), sprite(0, 0, 2.0f, 1.0f), sprite(0, 0, 3.0f, -1.0f), sprite(0, 0, 9000.0f)};
    devex::render::SpriteFrame frame;
    devex::render::gatherSprites(world, seeing(), resources(), frame);
    // The last one is out of sight.
    REQUIRE(frame.batches.size() == 4);
    CHECK(frame.batches[0].source == 3);
    CHECK(frame.batches[1].source == 2);
    CHECK(frame.batches[2].source == 1);
    CHECK(frame.batches[3].source == 0);
    REQUIRE(frame.sprites.size() == 4);
    for (std::size_t index = 0; index < frame.batches.size(); ++index)
    {
        CHECK(frame.batches[index].first == index);
        CHECK(frame.batches[index].count == 1);
    }
    CHECK(frame.outlined.size() == 4);
    CHECK(frame.shaders.size() == 4);
}

TEST_CASE("A tilemap is one batch, with the tiles the camera sees", "[render][sprites]")
{
    RenderWorld world;
    const auto at = [](float x, float y, float ground = 0.0f) { return devex::render::RenderTile{.center = {x + 0.5f, y + 0.5f}, .ground = ground}; };
    devex::render::RenderTilemap tilemap;
    tilemap.tiles = devex::render::makeTiles({devex::render::makeTileBlock({at(0, 0), at(1, 0)}), devex::render::makeTileBlock({at(5000, 0)}), nullptr}, false);
    CHECK(tilemap.tiles->blocks.size() == 2);
    CHECK(tilemap.tiles->high == math::Vec2{5001.0f, 1.0f});
    world.tilemaps.push_back(tilemap);
    devex::render::SpriteFrame frame;
    devex::render::gatherSprites(world, seeing(), resources(), frame);
    REQUIRE(frame.batches.size() == 1);
    CHECK(frame.batches[0].kind == devex::render::SpriteSource::Tilemap);
    CHECK(frame.batches[0].count == 2);
    CHECK(frame.sprites.size() == 2);

    // Tiles that overlap are drawn from the highest to the lowest, whatever their block; those of a row under a Y sort make a batch.
    world.tilemaps.front().tiles =
        devex::render::makeTiles({devex::render::makeTileBlock({at(0, 0, 0.0f), at(0, 1, 1.0f)}), devex::render::makeTileBlock({at(1, 2, 2.0f), at(1, 0, 0.0f)})}, true);
    devex::render::gatherSprites(world, seeing(), resources(), frame);
    REQUIRE(frame.tiles.size() == 4);
    CHECK(frame.tiles[0]->ground == 2.0f);
    CHECK(frame.tiles[1]->ground == 1.0f);
    CHECK(frame.tiles[3]->center.x == 1.5f);
    world.tilemaps.front().ySort.group = 1;
    world.tilemaps.front().sortRows = true;
    devex::render::gatherSprites(world, seeing(), resources(), frame);
    REQUIRE(frame.batches.size() == 3);
    CHECK(frame.batches[0].y == 2.0f);
    CHECK(frame.batches[2].count == 2);
}

TEST_CASE("A tile swapped across its diagonal is drawn in a plane whose axes are swapped", "[render][sprites]")
{
    RenderWorld world;
    devex::render::RenderTilemap tilemap;
    tilemap.tiles = devex::render::makeTiles({devex::render::makeTileBlock({{.center = {2.0f, 1.0f}, .size = {1.0f, 3.0f}, .transposed = true}})}, true);
    world.tilemaps.push_back(tilemap);
    devex::render::SpriteFrame frame;
    devex::render::gatherSprites(world, seeing(), resources(), frame);
    REQUIRE(frame.sprites.size() == 1);
    const auto& sprite = frame.sprites.front();
    CHECK(sprite.size == math::Vec2{3.0f, 1.0f});
    // Its far corner along its width is at the top left of the box it fills.
    const math::Vec4 along = sprite.world * math::Vec4{3.0f, 0.0f, 0.0f, 1.0f};
    CHECK(along.x == 1.5f);
    CHECK(along.y == 2.5f);
}

TEST_CASE("The interface of a frame counts each surface from its own vertices", "[render][ui]")
{
    RenderWorld world;
    world.uiVertices.resize(3);
    world.uiIndices = {0, 1, 2};
    devex::render::UiSurface surface;
    surface.vertices.resize(4);
    surface.indices = {0, 1, 2, 2, 3, 0};
    world.uiSurfaces.push_back(surface);
    world.toolsVertices.resize(3);
    world.toolsIndices = {0, 1, 2};

    devex::render::PackedUi packed;
    devex::render::packUi(world, true, packed);
    CHECK(packed.vertices.size() == 10);
    REQUIRE(packed.indices.size() == 12);
    REQUIRE(packed.surfaceStarts.size() == 1);
    CHECK(packed.surfaceStarts[0] == 3);
    CHECK(packed.indices[3] == 3);
    CHECK(packed.indices[7] == 6);
    CHECK(packed.toolsStart == 9);
    CHECK(packed.indices[9] == 7);

    // Without the tools, the interface of the scene alone.
    devex::render::packUi(world, false, packed);
    CHECK(packed.vertices.size() == 3);
    CHECK(packed.surfaceStarts.empty());
    CHECK(packed.toolsStart == 3);
}

TEST_CASE("The matrices of a view follow the clip space of the API, and an orthographic sky is a perspective", "[render][view]")
{
    devex::render::RenderCamera camera;
    camera.view = math::lookAt(math::Vec3{1.0f, 2.0f, 3.0f}, math::Vec3{0.0f}, math::Vec3{0.0f, 1.0f, 0.0f});
    math::Mat4 flipped{1.0f};
    flipped[1][1] = -1.0f;
    const devex::render::ViewMatrices view = devex::render::prepareView(camera, {200, 100}, math::Vec2{0.0f}, flipped);
    CHECK(math::length(view.cameraPosition - math::Vec3{1.0f, 2.0f, 3.0f}) < 1e-4f);
    // Without jitter, the two views are the same, and the clip space is the one asked for.
    CHECK(view.viewProjection == view.unjitteredViewProjection);
    const math::Mat4 expected = flipped * devex::render::projectionMatrix(camera, 2.0f, math::Mat4{1.0f}) * camera.view;
    CHECK(math::length(view.unjitteredViewProjection[1] - expected[1]) < 1e-5f);

    // The jitter moves the image, not the view without it.
    const devex::render::ViewMatrices moved = devex::render::prepareView(camera, {200, 100}, math::Vec2{0.01f, 0.0f}, flipped);
    CHECK(moved.unjitteredViewProjection == view.unjitteredViewProjection);
    CHECK(moved.viewProjection != view.viewProjection);

    // An orthographic camera keeps a sky in perspective, which does not move with it.
    camera.projection = devex::render::Projection::Orthographic;
    const devex::render::ViewMatrices flat = devex::render::prepareView(camera, {200, 100}, math::Vec2{0.0f}, flipped);
    devex::render::RenderCamera skyCamera = camera;
    skyCamera.projection = devex::render::Projection::Perspective;
    skyCamera.verticalFov = math::radians(60.0f);
    math::Mat4 turned = camera.view;
    turned[3] = math::Vec4{0.0f, 0.0f, 0.0f, 1.0f};
    CHECK(flat.skyViewProjection == devex::render::projectionMatrix(skyCamera, 2.0f, flipped) * turned);
}

TEST_CASE("The air keeps the camera inside it, a meter above the ground at least", "[render][atmosphere]")
{
    RenderWorld world;
    world.atmosphere.planetRadius = 6360.0f;
    world.atmosphere.height = 100.0f;
    world.sun.direction = math::Vec3{0.0f, -2.0f, 0.0f};
    CHECK(devex::render::packAtmosphere(world, -50.0f).altitude == 0.001f);
    const devex::render::PackedAtmosphere packed = devex::render::packAtmosphere(world, 2000.0f);
    CHECK(packed.altitude == 2.0f);
    CHECK(packed.gpu.cameraRadius == 6362.0f);
    // The shaders read the way to the sun, of length 1.
    CHECK(packed.gpu.sunDirection == math::Vec3{0.0f, 1.0f, 0.0f});
}
