#include <devex/asset/AssetId.hpp>
#include <devex/asset/CurveData.hpp>
#include <devex/runtime/AssetManager.hpp>
#include <devex/runtime/Cameras2D.hpp>
#include <devex/runtime/SceneExtraction.hpp>
#include <devex/scene/Camera2DComponents.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/SceneSerializer.hpp>
#include <devex/scene/Shape2DComponents.hpp>
#include <devex/scene/TilemapComponents.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

using Catch::Matchers::WithinAbs;
using devex::math::Vec2;
using devex::math::Vec3;
using devex::scene::Camera;
using devex::scene::Camera2D;
using devex::scene::Entity;
using devex::scene::Parallax2D;
using devex::scene::Scene;
using devex::scene::Transform;
using devex::scene::WorldTransform;

namespace {

// A view of 16 by 10 meters.
constexpr devex::runtime::GameView2D view{.aspect = 1.6f};

struct Stage
{
    Scene scene;
    Entity hero;
    Entity camera;

    Stage()
    {
        hero = scene.createEntity("Hero");
        scene.add<Transform>(hero);
        camera = scene.createEntity("Camera");
        scene.add<Transform>(camera).position = {3.0f, 4.0f, 10.0f};
        scene.add<Camera>(camera, Camera{.projection = devex::scene::Projection::Orthographic, .orthographicSize = 5.0f});
        scene.add<Camera2D>(camera).target = scene.reference(hero);
    }

    [[nodiscard]] Camera2D& follow()
    {
        return scene.get<Camera2D>(camera);
    }

    void moveHero(float x, float y)
    {
        scene.get<Transform>(hero).position = {x, y, 0.0f};
    }

    // A frame, as the application runs it.
    Vec2 frame(float seconds)
    {
        scene.updateTransforms();
        devex::runtime::updateCameras2D(scene, seconds, view);
        devex::runtime::updateParallax2D(scene, seconds);
        return Vec2(scene.get<WorldTransform>(camera).matrix[3]);
    }
};

void checkAt(Vec2 found, float x, float y, double within = 1e-4)
{
    CHECK_THAT(found.x, WithinAbs(x, within));
    CHECK_THAT(found.y, WithinAbs(y, within));
}

} // namespace

TEST_CASE("A 2D camera follows its target, or the entity it is under, and leaves the scene as it is", "[runtime][camera2d]")
{
    Stage stage;
    stage.moveHero(7.0f, -2.0f);
    stage.follow().offset = {0.0f, 1.0f};
    checkAt(stage.frame(0.1f), 7.0f, -1.0f);
    // It keeps its distance to the plane, and its own place in the scene.
    CHECK(stage.scene.get<WorldTransform>(stage.camera).matrix[3].z == 10.0f);
    CHECK(stage.scene.get<Transform>(stage.camera).position == Vec3{3.0f, 4.0f, 10.0f});
    CHECK(stage.follow().center == Vec2{7.0f, -1.0f});

    // What is under the camera comes with it.
    const Entity lamp = stage.scene.createEntity("Lamp");
    stage.scene.add<Transform>(lamp).position = {1.0f, 0.0f, -5.0f};
    REQUIRE(stage.scene.setParent(lamp, stage.camera));
    stage.frame(0.1f);
    checkAt(Vec2(stage.scene.get<WorldTransform>(lamp).matrix[3]), 8.0f, -1.0f);

    // Its target gone, it stays there.
    stage.scene.destroyEntity(stage.hero);
    checkAt(stage.frame(0.1f), 7.0f, -1.0f);

    // Without one, it follows where it is; under a hero turned and mirrored, it shows the world upright.
    Stage under;
    under.follow().target = {};
    REQUIRE(under.scene.setParent(under.camera, under.hero));
    under.scene.get<Transform>(under.camera).position = {0.0f, 0.0f, 10.0f};
    under.moveHero(2.0f, 3.0f);
    under.scene.get<Transform>(under.hero).rotation = devex::math::angleAxis(0.5f, Vec3{0.0f, 0.0f, 1.0f});
    under.scene.get<Transform>(under.hero).scale = {-1.0f, 1.0f, 1.0f};
    checkAt(under.frame(0.1f), 2.0f, 3.0f);
    const devex::math::Mat4 upright = under.scene.get<WorldTransform>(under.camera).matrix;
    CHECK(upright[0] == devex::math::Vec4{1.0f, 0.0f, 0.0f, 0.0f});
    CHECK(upright[1] == devex::math::Vec4{0.0f, 1.0f, 0.0f, 0.0f});
    under.scene.get<Transform>(under.hero).scale = {1.0f, 1.0f, 1.0f};
    under.follow().ignoreRotation = false;
    under.frame(0.1f);
    CHECK_THAT(under.scene.get<WorldTransform>(under.camera).matrix[0].y, WithinAbs(std::sin(0.5), 1e-5));
}

TEST_CASE("A 2D camera catches up smoothly, and holds still while the game is paused", "[runtime][camera2d]")
{
    Stage stage;
    stage.follow().positionSmoothing = true;
    stage.follow().positionSpeed = 5.0f;
    // The first frame jumps there, as Godot's does.
    checkAt(stage.frame(0.1f), 0.0f, 0.0f);
    stage.moveHero(10.0f, 0.0f);
    checkAt(stage.frame(0.1f), 10.0f * (1.0f - std::exp(-0.5f)), 0.0f);
    checkAt(stage.frame(0.0f), 10.0f * (1.0f - std::exp(-0.5f)), 0.0f);
    // The same place after the same time, however many frames it takes.
    Stage other;
    other.follow().positionSmoothing = true;
    other.frame(0.1f);
    other.moveHero(10.0f, 0.0f);
    for (int step = 0; step < 4; ++step)
    {
        other.frame(0.025f);
    }
    checkAt(other.follow().center, 10.0f * (1.0f - std::exp(-0.5f)), 0.0f, 1e-3);
    // Told to, it jumps there.
    stage.follow().settled = false;
    checkAt(stage.frame(0.1f), 10.0f, 0.0f);
}

TEST_CASE("A 2D camera lets its target move inside its margins", "[runtime][camera2d]")
{
    Stage stage;
    stage.follow().dragHorizontal = true;
    stage.follow().dragRight = 0.25f;
    stage.follow().dragLeft = 0.5f;
    stage.frame(0.1f);
    // Half the view is 8 meters wide: it may go 2 meters to the right before the camera follows.
    stage.moveHero(1.9f, 1.0f);
    checkAt(stage.frame(0.1f), 0.0f, 1.0f);
    stage.moveHero(5.0f, 1.0f);
    checkAt(stage.frame(0.1f), 3.0f, 1.0f);
    stage.moveHero(0.0f, 1.0f);
    checkAt(stage.frame(0.1f), 3.0f, 1.0f);
    stage.moveHero(-2.0f, 1.0f);
    checkAt(stage.frame(0.1f), 2.0f, 1.0f);
}

TEST_CASE("A 2D camera shows nothing beyond its limits, and centers a level smaller than its view", "[runtime][camera2d]")
{
    Stage stage;
    Camera2D& follow = stage.follow();
    follow.limited = true;
    follow.limitLeft = -10.0f;
    follow.limitRight = 30.0f;
    follow.limitBottom = 0.0f;
    follow.limitTop = 6.0f;
    stage.moveHero(-50.0f, 20.0f);
    // 10 meters of view in a level of 6: its middle.
    checkAt(stage.frame(0.1f), -2.0f, 3.0f);
    stage.moveHero(50.0f, 20.0f);
    checkAt(stage.frame(0.1f), 22.0f, 3.0f);
    // A window made taller by the stretch of the project shows more.
    stage.scene.updateTransforms();
    devex::runtime::updateCameras2D(stage.scene, 0.1f, {.aspect = 1.6f, .heightFactor = 2.0f});
    checkAt(stage.follow().center, 14.0f, 3.0f);

    // Smoothed limits slow the camera down before them: it never goes past, nor waits to come back.
    Stage smooth;
    smooth.follow().limited = true;
    smooth.follow().limitLeft = -100.0f;
    smooth.follow().limitRight = 10.0f;
    smooth.follow().limitBottom = -100.0f;
    smooth.follow().limitTop = 100.0f;
    smooth.follow().positionSmoothing = true;
    smooth.follow().limitSmoothed = true;
    smooth.frame(0.1f);
    smooth.moveHero(100.0f, 0.0f);
    checkAt(smooth.frame(0.1f), 2.0f * (1.0f - std::exp(-0.5f)), 0.0f);
    CHECK_THAT(smooth.follow().dragged.x, WithinAbs(2.0, 1e-5));
}

TEST_CASE("A shake moves the view and fades by itself", "[runtime][camera2d]")
{
    Stage stage;
    stage.follow().shakeDistance = {1.0f, 0.5f};
    stage.follow().shakeDecay = 1.0f;
    stage.frame(0.0f);
    stage.follow().shake = 1.0f;
    float farthest = 0.0f;
    bool tilted = false;
    for (int step = 0; step < 50; ++step)
    {
        const Vec2 at = stage.frame(0.01f);
        CHECK(std::abs(at.x) <= 1.0f);
        CHECK(std::abs(at.y) <= 0.5f);
        farthest = std::max(farthest, std::abs(at.x));
        tilted = tilted || stage.scene.get<WorldTransform>(stage.camera).matrix[0].y != 0.0f;
    }
    CHECK(farthest > 0.2f);
    CHECK(tilted);
    CHECK_THAT(stage.follow().shake, WithinAbs(0.5, 1e-3));
    for (int step = 0; step < 60; ++step)
    {
        stage.frame(0.01f);
    }
    CHECK(stage.follow().shake == 0.0f);
    checkAt(stage.frame(0.01f), 0.0f, 0.0f);
}

TEST_CASE("A background scrolls slower than the world, and repeats as far as the camera sees", "[runtime][camera2d]")
{
    Stage stage;
    const Entity sky = stage.scene.createEntity("Sky");
    stage.scene.add<Transform>(sky).position = {1.0f, 0.0f, -5.0f};
    Parallax2D& parallax = stage.scene.add<Parallax2D>(sky);
    parallax.scrollScale = {0.25f, 0.0f};
    const Entity cloud = stage.scene.createEntity("Cloud");
    stage.scene.add<Transform>(cloud).position = {2.0f, 1.0f, 0.0f};
    REQUIRE(stage.scene.setParent(cloud, sky));
    const auto cloudAt = [&] { return Vec2(stage.scene.get<WorldTransform>(cloud).matrix[3]); };

    // Where the scene has it while the camera is at the origin.
    stage.frame(0.1f);
    checkAt(cloudAt(), 3.0f, 1.0f);
    // The camera goes 8 meters on: seen from it, the cloud moved back by a quarter of that, and not at all downwards.
    stage.moveHero(8.0f, 4.0f);
    stage.frame(0.1f);
    checkAt(cloudAt(), 3.0f + 6.0f, 1.0f + 4.0f);
    // By itself too, and not while the game is paused.
    parallax.autoscroll = {2.0f, 0.0f};
    stage.frame(0.5f);
    checkAt(cloudAt(), 10.0f, 5.0f);
    stage.frame(0.0f);
    checkAt(cloudAt(), 10.0f, 5.0f);

    // Repeated every 4 meters over a view of 16, from 0 to 16.
    parallax.autoscroll = {0.0f, 0.0f};
    parallax.scrolled = {0.0f, 0.0f};
    parallax.repeatSize = {4.0f, 0.0f};
    stage.frame(0.1f);
    devex::render::RenderWorld world;
    world.camera.projection = devex::render::Projection::Orthographic;
    world.camera.orthographicSize = 5.0f;
    world.camera.view = devex::math::inverse(stage.scene.get<WorldTransform>(stage.camera).matrix);
    devex::render::RenderSprite sprite;
    sprite.size = {4.0f, 2.0f};
    sprite.transform = stage.scene.get<WorldTransform>(cloud).matrix;
    sprite.objectId = cloud.index + 1;
    world.sprites.push_back(sprite);
    sprite.objectId = stage.hero.index + 1;
    world.sprites.push_back(sprite);
    devex::runtime::repeatParallax2D(stage.scene, view, world);
    std::vector<float> places;
    for (const devex::render::RenderSprite& drawn : world.sprites)
    {
        if (drawn.objectId == cloud.index + 1)
        {
            places.push_back(drawn.transform[3].x);
            CHECK_THAT(drawn.transform[3].y, WithinAbs(5.0, 1e-4));
        }
    }
    std::ranges::sort(places);
    REQUIRE(places.size() == 5);
    CHECK_THAT(places.front(), WithinAbs(1.0, 1e-4));
    CHECK_THAT(places.back(), WithinAbs(17.0, 1e-4));
    // The others are not repeated, and the copies draw where what they copy does, before what followed it.
    CHECK(world.sprites.size() == 6);
    CHECK(world.sprites.back().objectId == stage.hero.index + 1);
}

TEST_CASE("A point of the image is a point of the world, through the camera as it is shown", "[runtime][camera2d]")
{
    Stage stage;
    stage.moveHero(20.0f, 5.0f);
    stage.frame(0.1f);
    CHECK((devex::runtime::primaryCamera(stage.scene) == stage.camera));
    // The next frame, the transforms are again those of the scene.
    stage.scene.updateTransforms();
    const auto middle = devex::runtime::imageToWorld(stage.scene, {0.5f, 0.5f}, 0.0f, view);
    REQUIRE(middle);
    checkAt(Vec2(*middle), 20.0f, 5.0f);
    const auto corner = devex::runtime::imageToWorld(stage.scene, {1.0f, 0.0f}, 0.0f, view);
    REQUIRE(corner);
    checkAt(Vec2(*corner), 28.0f, 10.0f);
    const auto back = devex::runtime::worldToImage(stage.scene, *corner, view);
    REQUIRE(back);
    checkAt(*back, 1.0f, 0.0f);

    // In perspective, from 10 meters of the plane at 90 degrees: 10 meters up.
    stage.scene.get<Camera>(stage.camera).projection = devex::scene::Projection::Perspective;
    stage.scene.get<Camera>(stage.camera).verticalFov = std::numbers::pi_v<float> * 0.5f;
    const auto top = devex::runtime::imageToWorld(stage.scene, {0.5f, 0.0f}, 0.0f, view);
    REQUIRE(top);
    checkAt(Vec2(*top), 20.0f, 15.0f, 1e-3);
    const auto there = devex::runtime::worldToImage(stage.scene, *top, view);
    REQUIRE(there);
    checkAt(*there, 0.5f, 0.0f);
    CHECK_FALSE(devex::runtime::worldToImage(stage.scene, {20.0f, 5.0f, 50.0f}, view));
}

TEST_CASE("Lines and polygons become shapes of the frame", "[runtime][extraction][shapes]")
{
    Scene scene;
    devex::runtime::AssetManager assets(nullptr, nullptr);
    const Entity rope = scene.createEntity("Rope");
    scene.add<Transform>(rope).position = {5.0f, 0.0f, 0.0f};
    auto& line = scene.add<devex::scene::Line2D>(rope);
    line.points = {{0.0f, 0.0f}, {2.0f, 0.0f}, {2.0f, 1.0f}};
    line.width = 0.5f;
    line.intensity = 2.0f;
    line.color = {0.5f, 0.25f, 1.0f, 0.5f};
    line.blend = devex::scene::SpriteBlend::Multiply;
    const Entity ground = scene.createEntity("Ground");
    scene.add<Transform>(ground);
    auto& polygon = scene.add<devex::scene::Polygon2D>(ground);
    polygon.points = {{0.0f, 0.0f}, {4.0f, 0.0f}, {4.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 3.0f}, {0.0f, 3.0f}};
    polygon.textureSize = {2.0f, 1.0f};
    polygon.antialiased = true;
    // Too short to be drawn.
    const Entity dot = scene.createEntity("Dot");
    scene.add<Transform>(dot);
    scene.add<devex::scene::Line2D>(dot).points = {{1.0f, 1.0f}};

    scene.updateTransforms();
    devex::render::RenderWorld world;
    devex::runtime::extractShapes(scene, assets, {}, world);
    REQUIRE(world.shapes.size() == 2);
    const devex::render::RenderShape& drawnLine = world.shapes[0];
    CHECK(drawnLine.objectId == rope.index + 1);
    CHECK(drawnLine.patchCount == 2);
    CHECK(drawnLine.color == devex::math::Vec4{1.0f, 0.5f, 2.0f, 0.5f});
    CHECK(drawnLine.blend == devex::render::SpriteBlend::Multiply);
    CHECK(drawnLine.high == Vec2{2.25f, 1.0f});
    const devex::render::RenderShape& drawnGround = world.shapes[1];
    CHECK(drawnGround.patchCount == 4);
    CHECK(drawnGround.low == Vec2{0.0f, 0.0f});
    CHECK(drawnGround.high == Vec2{4.0f, 3.0f});
    for (std::uint32_t patch = drawnGround.firstPatch; patch < drawnGround.firstPatch + drawnGround.patchCount; ++patch)
    {
        // One image every 2 meters across, from the bottom up.
        const devex::render::RenderShapePatch& piece = world.shapePatches[patch];
        CHECK_THAT(piece.uvs[1].x, WithinAbs(piece.points[1].x / 2.0, 1e-5));
        CHECK_THAT(piece.uvs[1].y, WithinAbs(-piece.points[1].y, 1e-5));
    }

    // Moving a point cuts it again.
    polygon.points[4] = {1.0f, 5.0f};
    world.reset();
    devex::runtime::extractShapes(scene, assets, {}, world);
    REQUIRE(world.shapes.size() == 2);
    CHECK(world.shapes[1].high.y == 5.0f);
}

TEST_CASE("A Y sort gathers what is under it by the height of its children", "[runtime][extraction][shapes]")
{
    Scene scene;
    devex::runtime::AssetManager assets(nullptr, nullptr);
    const auto child = [&scene](const char* name, Entity parent, float y) {
        const Entity made = scene.createEntity(name);
        scene.add<Transform>(made).position = {0.0f, y, 0.0f};
        if (parent.isValid())
        {
            REQUIRE(scene.setParent(made, parent));
        }
        return made;
    };
    const Entity world2d = child("World", {}, 1.0f);
    scene.add<devex::scene::YSort>(world2d).order = 4;
    const Entity hero = child("Hero", world2d, 2.0f);
    const Entity sword = child("Sword", hero, 0.5f);
    const Entity trees = child("Trees", world2d, 7.0f);
    scene.add<devex::scene::YSort>(trees);
    const Entity tree = child("Tree", trees, -3.0f);
    // What stands under a tilemap sorted by rows, as the prefabs of its tiles, has its own place too.
    const Entity map = child("Map", world2d, 0.0f);
    scene.add<devex::scene::Tilemap>(map).ySort = true;
    const Entity chest = child("Chest", map, 3.0f);
    const Entity other = child("Other", {}, 9.0f);
    for (const Entity entity : {sword, tree, chest, other})
    {
        scene.add<devex::scene::Line2D>(entity);
    }
    scene.updateTransforms();
    devex::render::RenderWorld world;
    devex::runtime::extractShapes(scene, assets, {}, world);
    devex::runtime::sortByHeight(scene, world);
    REQUIRE(world.shapes.size() == 4);
    const auto of = [&world](Entity entity) {
        return std::ranges::find(world.shapes, entity.index + 1, &devex::render::RenderShape::objectId)->ySort;
    };
    // The sword stands where the hero does; the tree, under a sort of its own, where it is itself.
    CHECK(of(sword).group == world2d.index + 1);
    CHECK(of(sword).order == 4);
    CHECK(of(sword).block == hero.index + 1);
    CHECK_THAT(of(sword).y, WithinAbs(3.0, 1e-5));
    CHECK(of(tree).group == world2d.index + 1);
    CHECK(of(tree).block == tree.index + 1);
    CHECK_THAT(of(tree).y, WithinAbs(5.0, 1e-5));
    CHECK(of(chest).block == chest.index + 1);
    CHECK_THAT(of(chest).y, WithinAbs(4.0, 1e-5));
    CHECK(of(other).group == 0);

    scene.get<devex::scene::YSort>(world2d).enabled = false;
    devex::runtime::sortByHeight(scene, world);
    CHECK(of(sword).group == 0);
    CHECK(of(tree).group == trees.index + 1);
}

TEST_CASE("The 2D components are saved with their scene, without what they keep while the game runs", "[runtime][camera2d]")
{
    Stage stage;
    stage.follow().limited = true;
    stage.follow().limitTop = 42.0f;
    stage.follow().shake = 0.5f;
    stage.frame(0.1f);
    stage.scene.add<devex::scene::Line2D>(stage.hero).gradient = {{1.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f, 1.0f}};
    stage.scene.add<devex::scene::Tilemap>(stage.hero).ySort = true;
    const std::string text = devex::scene::saveScene(stage.scene);
    CHECK(text.find("shake ") == std::string::npos);
    CHECK(text.find("settled") == std::string::npos);
    const auto read = devex::scene::loadScene(text);
    REQUIRE(read.has_value());
    const Entity camera = read->findEntity(stage.scene.uuid(stage.camera));
    const Camera2D& follow = read->get<Camera2D>(camera);
    CHECK(follow.limitTop == 42.0f);
    CHECK(follow.target == stage.follow().target);
    CHECK_FALSE(follow.settled);
    CHECK(follow.shake == 0.0f);
    const Entity hero = read->findEntity(stage.scene.uuid(stage.hero));
    CHECK(read->get<devex::scene::Line2D>(hero).gradient.size() == 2);
    CHECK(read->get<devex::scene::Tilemap>(hero).ySort);
}
