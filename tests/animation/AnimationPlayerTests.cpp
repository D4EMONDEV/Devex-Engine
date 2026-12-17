#include <devex/animation/AnimationPlayers.hpp>
#include <devex/animation/AnimationWorld.hpp>
#include <devex/asset/AnimationLibraryData.hpp>
#include <devex/scene/AnimationComponents.hpp>
#include <devex/scene/BlendShapes.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/InstanceShaderParameters.hpp>
#include <devex/scene/Scene.hpp>
#include <devex/scene/SpriteComponents.hpp>
#include <devex/scene/UiComponents.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using Catch::Approx;
using devex::animation::AnimationWorld;
using devex::asset::AnimationKey;
using devex::asset::AnimationLibraryData;
using devex::asset::AnimationLoop;
using devex::asset::AnimationTrack;
using devex::asset::AnimationTrackKind;
using devex::asset::AnimationValueKind;
using devex::asset::AssetId;
using devex::asset::LibraryAnimation;
using devex::core::Duration;
using devex::math::Vec3;
using devex::math::Vec4;
using devex::scene::AnimationPlayer;
using devex::scene::Entity;
using devex::scene::Scene;
using devex::scene::Transform;

namespace {

[[nodiscard]] Vec4 x(float value)
{
    return {value, 0.0f, 0.0f, 0.0f};
}

// The target goes from 0 to `to` along x over the animation.
[[nodiscard]] LibraryAnimation slide(std::string name, float to, float length = 1.0f, AnimationLoop loop = AnimationLoop::None)
{
    return {.name = std::move(name), .length = length, .loop = loop,
            .tracks = {{.target = "Door", .field = "Transform.position", .components = 3,
                        .keys = {{.time = 0.0f}, {.time = length, .value = x(to)}}}}};
}

// A player over a door, with a library of its own.
struct Stage
{
    Scene scene;
    Entity root = scene.createEntity("Root");
    Entity door = scene.createEntity("Door");
    std::shared_ptr<AnimationLibraryData> library = std::make_shared<AnimationLibraryData>();
    AnimationWorld world{[](AssetId) { return nullptr; }, {}, {}, [this](AssetId) { return library; }};

    Stage()
    {
        scene.add<Transform>(root);
        scene.add<Transform>(door);
        REQUIRE(scene.setParent(door, root));
        scene.add<AnimationPlayer>(root).library = AssetId::generate();
    }

    [[nodiscard]] AnimationPlayer& player()
    {
        return scene.get<AnimationPlayer>(root);
    }

    [[nodiscard]] float doorX()
    {
        return scene.get<Transform>(door).position.x;
    }

    void step(double seconds)
    {
        world.update(scene, Duration(seconds));
    }

    [[nodiscard]] std::vector<std::string> finished() const
    {
        std::vector<std::string> names;
        for (const auto& end : world.finished())
        {
            names.push_back(end.name);
        }
        return names;
    }

    [[nodiscard]] std::vector<std::string> events() const
    {
        std::vector<std::string> names;
        for (const auto& event : world.events())
        {
            names.push_back(event.name);
        }
        return names;
    }
};

} // namespace

TEST_CASE("An AnimationPlayer plays its animation from the start and ends on its last key", "[animation][player]")
{
    Stage stage;
    stage.library->animations = {slide("open", 4.0f, 2.0f)};
    stage.player().autoplay = "open";
    stage.step(0.5);
    CHECK(stage.player().playing);
    CHECK(stage.player().current == "open");
    CHECK(stage.player().time == Approx(0.5f));
    CHECK(stage.doorX() == Approx(1.0f));
    CHECK(stage.finished().empty());
    stage.step(5.0);
    CHECK(stage.doorX() == Approx(4.0f));
    CHECK_FALSE(stage.player().playing);
    CHECK(stage.finished() == std::vector<std::string>{"open"});
    stage.step(0.1);
    CHECK(stage.finished().empty());

    // Things stay put once it ended, and the code may move them.
    stage.scene.get<Transform>(stage.door).position.x = 9.0f;
    stage.step(0.1);
    CHECK(stage.doorX() == 9.0f);

    // Asked again, it starts over.
    devex::animation::play(stage.player(), "open");
    stage.step(1.0);
    CHECK(stage.doorX() == Approx(2.0f));
    // And asked every frame, it goes on.
    devex::animation::play(stage.player(), "open");
    stage.step(0.5);
    CHECK(stage.doorX() == Approx(3.0f));
}

TEST_CASE("An AnimationPlayer waits for the code without an animation of its own", "[animation][player]")
{
    Stage stage;
    stage.library->animations = {slide("open", 4.0f)};
    stage.step(0.5);
    CHECK_FALSE(stage.player().playing);
    CHECK(stage.doorX() == 0.0f);
    devex::animation::play(stage.player(), "open", 0.0f, 2.0f);
    stage.step(0.25);
    CHECK(stage.doorX() == Approx(2.0f));

    // A pause holds it, and play goes on from there.
    devex::animation::pause(stage.player());
    stage.step(1.0);
    CHECK(stage.doorX() == Approx(2.0f));
    devex::animation::play(stage.player(), "open");
    stage.step(0.25);
    CHECK(stage.doorX() == Approx(3.0f));

    // Backwards, from where it is, and from its end once it ended.
    devex::animation::play(stage.player(), "open", -1.0f, -1.0f);
    stage.step(0.5);
    CHECK(stage.doorX() == Approx(1.0f));
    stage.step(1.0);
    CHECK(stage.doorX() == 0.0f);
    CHECK(stage.finished() == std::vector<std::string>{"open"});
    devex::animation::play(stage.player(), "open", -1.0f, -1.0f);
    stage.step(0.25);
    CHECK(stage.doorX() == Approx(3.0f));

    // Moved to a time while it does not play, things go there.
    devex::animation::pause(stage.player());
    devex::animation::seek(stage.player(), 0.1f);
    stage.step(0.5);
    CHECK(stage.doorX() == Approx(0.4f));

    // An animation that is not there stops it.
    devex::animation::play(stage.player(), "close");
    stage.step(0.5);
    CHECK_FALSE(stage.player().playing);
}

TEST_CASE("Animations loop, go back and forth, and follow one another", "[animation][player]")
{
    Stage stage;
    stage.library->animations = {slide("round", 4.0f, 1.0f, AnimationLoop::PingPong), slide("out", 2.0f), slide("far", 10.0f)};
    devex::animation::play(stage.player(), "round");
    stage.step(0.75);
    CHECK(stage.doorX() == Approx(3.0f));
    stage.step(0.5);
    CHECK(stage.doorX() == Approx(3.0f));
    stage.step(0.5);
    CHECK(stage.doorX() == Approx(1.0f));
    stage.step(0.5);
    CHECK(stage.doorX() == Approx(1.0f));
    CHECK(stage.player().playing);

    devex::animation::play(stage.player(), "out");
    devex::animation::queue(stage.player(), "far");
    stage.step(1.5);
    CHECK(stage.doorX() == Approx(2.0f));
    CHECK(stage.finished() == std::vector<std::string>{"out"});
    CHECK(stage.player().playing);
    stage.step(0.5);
    CHECK(stage.player().current == "far");
    CHECK(stage.doorX() == Approx(5.0f));

    // A stop forgets what waits.
    devex::animation::queue(stage.player(), "out");
    devex::animation::stop(stage.player());
    stage.step(5.0);
    CHECK(stage.player().queue.empty());
    CHECK(stage.doorX() == Approx(5.0f));
}

TEST_CASE("An animation that loops gives its events and its sounds each round", "[animation][player]")
{
    Stage stage;
    const AssetId sound = AssetId::generate();
    LibraryAnimation walk{.name = "walk", .length = 1.0f, .loop = AnimationLoop::Loop};
    walk.tracks = {{.kind = AnimationTrackKind::Event, .keys = {{.time = 0.0f, .text = "start"}, {.time = 0.5f, .text = "step"}}},
                   {.kind = AnimationTrackKind::Audio, .target = "Door", .keys = {{.time = 0.5f, .value = x(0.25f), .asset = sound}}}};
    stage.library->animations = {walk};
    devex::animation::play(stage.player(), "walk");
    stage.step(0.1);
    CHECK(stage.events() == std::vector<std::string>{"start"});
    REQUIRE(stage.world.events().size() == 1);
    CHECK(stage.world.events().front().entity == stage.root);
    stage.step(0.3);
    CHECK(stage.events().empty());
    stage.step(0.1);
    CHECK(stage.events() == std::vector<std::string>{"step"});
    REQUIRE(stage.world.sounds().size() == 1);
    CHECK(stage.world.sounds().front().entity == stage.door);
    CHECK(stage.world.sounds().front().sound == sound);
    CHECK(stage.world.sounds().front().volume == 0.25f);
    stage.step(0.1);
    CHECK(stage.events().empty());
    CHECK(stage.world.sounds().empty());
    // Around the end, and past a whole round.
    stage.step(1.5);
    CHECK(stage.events() == std::vector<std::string>{"start", "step", "start"});

    // Backwards they come the other way, and none on a move.
    stage.library->animations.front().loop = AnimationLoop::None;
    devex::animation::play(stage.player(), "walk", 0.0f, -1.0f);
    devex::animation::seek(stage.player(), 0.9f);
    stage.step(0.0);
    CHECK(stage.events().empty());
    stage.step(2.0);
    CHECK(stage.events() == std::vector<std::string>{"step", "start"});
}

TEST_CASE("An animation fades from where things are", "[animation][player]")
{
    Stage stage;
    stage.library->animations = {slide("open", 0.0f, 10.0f)};
    stage.library->animations.front().tracks.front().keys = {{.time = 0.0f, .value = x(4.0f)}};
    stage.scene.get<Transform>(stage.door).position.x = 2.0f;
    devex::animation::play(stage.player(), "open", 1.0f);
    stage.step(0.5);
    CHECK(stage.doorX() == Approx(3.0f));
    stage.step(0.5);
    CHECK(stage.doorX() == Approx(4.0f));
    // The fade of the player, without one of its own.
    stage.scene.get<Transform>(stage.door).position.x = 0.0f;
    devex::animation::stop(stage.player());
    stage.player().blendTime = 2.0f;
    devex::animation::play(stage.player(), "open");
    stage.step(0.5);
    CHECK(stage.doorX() == Approx(1.0f));
}

TEST_CASE("A track reaches every kind of field", "[animation][player]")
{
    Stage stage;
    Scene& scene = stage.scene;
    scene.add<devex::scene::SpriteRenderer>(stage.door);
    scene.add<devex::scene::UiText>(stage.door);
    scene.add<devex::scene::MeshRenderer>(stage.door);
    const AssetId picture = AssetId::generate();
    const devex::math::Quat quarter = devex::math::angleAxis(devex::math::radians(90.0f), Vec3{0.0f, 1.0f, 0.0f});
    LibraryAnimation all{.name = "all", .length = 1.0f};
    const auto track = [](std::string field, AnimationValueKind value, std::uint32_t components, std::vector<AnimationKey> keys) {
        return AnimationTrack{.target = "Door", .field = std::move(field), .value = value, .components = components, .keys = std::move(keys)};
    };
    all.tracks = {
        track("Transform.rotation", AnimationValueKind::Rotation, 4,
              {{.time = 0.0f, .value = {0.0f, 0.0f, 0.0f, 1.0f}}, {.time = 1.0f, .value = {quarter.x, quarter.y, quarter.z, quarter.w}}}),
        track("SpriteRenderer.color", AnimationValueKind::Number, 4, {{.time = 0.0f, .value = {1.0f, 0.0f, 0.0f, 1.0f}}, {.time = 1.0f, .value = {0.0f, 0.0f, 1.0f, 1.0f}}}),
        track("SpriteRenderer.flip_x", AnimationValueKind::Flag, 1, {{.time = 0.0f}, {.time = 0.4f, .value = x(1.0f)}}),
        track("SpriteRenderer.sprite", AnimationValueKind::Asset, 1, {{.time = 0.2f, .asset = picture}}),
        track("UiText.text", AnimationValueKind::Text, 1, {{.time = 0.0f, .text = "before"}, {.time = 0.6f, .text = "after"}}),
        track("MeshRenderer.instance_shader_parameters/glow", AnimationValueKind::Number, 4, {{.time = 0.0f}, {.time = 1.0f, .value = x(2.0f)}}),
        track("MeshRenderer.blend_shapes/smile", AnimationValueKind::Number, 1, {{.time = 0.0f}, {.time = 1.0f, .value = x(1.0f)}}),
        // Nothing there: the others play.
        track("Nothing.at_all", AnimationValueKind::Number, 1, {{.time = 0.0f}}),
        track("SpriteRenderer.color", AnimationValueKind::Flag, 1, {{.time = 0.0f}}),
        {.target = "Window", .field = "Transform.position", .components = 3, .keys = {{.time = 0.0f}}},
    };
    stage.library->animations = {all};
    stage.player().autoplay = "all";
    stage.step(0.5);
    const devex::math::Vec3 angles = devex::math::degrees(devex::math::eulerAngles(scene.get<Transform>(stage.door).rotation));
    CHECK(angles.y == Approx(45.0f).margin(0.01));
    const auto& sprite = scene.get<devex::scene::SpriteRenderer>(stage.door);
    CHECK(sprite.color.x == Approx(0.5f));
    CHECK(sprite.color.z == Approx(0.5f));
    CHECK(sprite.flipX);
    CHECK(sprite.sprite == picture);
    CHECK(scene.get<devex::scene::UiText>(stage.door).text == "before");
    const auto& renderer = scene.get<devex::scene::MeshRenderer>(stage.door);
    REQUIRE(renderer.instanceShaderParameters == std::vector<std::string>{"glow"});
    CHECK(renderer.instanceShaderValues.front().x == Approx(1.0f));
    CHECK(devex::scene::blendShape(scene, stage.door, "smile") == Approx(0.5f));
    stage.step(0.2);
    CHECK(scene.get<devex::scene::UiText>(stage.door).text == "after");

    // A track turned off leaves its field alone.
    stage.library->animations.front().tracks[4].enabled = false;
    devex::animation::play(stage.player(), "all");
    devex::animation::seek(stage.player(), 0.0f);
    stage.step(0.0);
    CHECK(scene.get<devex::scene::UiText>(stage.door).text == "after");

    // An entity that comes later is found, and one that goes is forgotten.
    const Entity window = scene.createEntity("Window");
    scene.add<Transform>(window).position.x = 5.0f;
    REQUIRE(scene.setParent(window, stage.root));
    stage.step(0.1);
    CHECK(scene.get<Transform>(window).position.x == 0.0f);
    scene.destroyEntity(stage.door);
    stage.step(0.1);
}

TEST_CASE("A player starts the animation of another", "[animation][player]")
{
    Stage stage;
    stage.library->animations = {{.name = "show", .length = 1.0f,
                                  .tracks = {{.kind = AnimationTrackKind::Clip, .target = "Door", .keys = {{.time = 0.5f, .value = x(0.0f), .text = "spin"}}}}},
                                 {.name = "spin", .length = 1.0f,
                                  .tracks = {{.field = "Transform.position", .components = 3, .keys = {{.time = 0.0f, .value = x(7.0f)}}}}}};
    stage.scene.add<AnimationPlayer>(stage.door).library = AssetId::generate();
    devex::animation::play(stage.player(), "show");
    stage.step(0.25);
    CHECK_FALSE(stage.scene.get<AnimationPlayer>(stage.door).playing);
    stage.step(0.5);
    stage.step(0.1);
    CHECK(stage.scene.get<AnimationPlayer>(stage.door).current == "spin");
    CHECK(stage.doorX() == 7.0f);
}

TEST_CASE("Tracks name entities by their path from the root of the player", "[animation][player]")
{
    Scene scene;
    const Entity root = scene.createEntity("Root");
    const Entity other = scene.createEntity("Other");
    const auto child = [&scene](Entity parent, std::string name) {
        const Entity entity = scene.createEntity(std::move(name));
        REQUIRE(scene.setParent(entity, parent));
        return entity;
    };
    const Entity frame = child(root, "Frame");
    const Entity first = child(frame, "Coin");
    const Entity second = child(frame, "Coin");
    const Entity beside = child(other, "Lamp");
    using devex::animation::findTarget;
    using devex::animation::targetPath;
    CHECK(findTarget(scene, root, "") == root);
    CHECK(findTarget(scene, root, "Frame/Coin") == first);
    CHECK(findTarget(scene, root, "Frame/Coin#2") == second);
    CHECK_FALSE(findTarget(scene, root, "Frame/Coin#3").isValid());
    CHECK_FALSE(findTarget(scene, root, "..").isValid());
    CHECK_FALSE(findTarget(scene, root, "../..").isValid());
    CHECK(findTarget(scene, frame, "..") == root);
    CHECK(findTarget(scene, root, "../Other/Lamp") == beside);
    for (const Entity entity : {root, other, frame, first, second, beside})
    {
        for (const Entity from : {root, frame, second, beside})
        {
            const std::string path = targetPath(scene, from, entity);
            INFO(path);
            CHECK(findTarget(scene, from, path) == entity);
        }
    }
    CHECK(targetPath(scene, root, second) == "Frame/Coin#2");
    CHECK(targetPath(scene, second, root) == "../..");

    scene.add<AnimationPlayer>(frame);
    CHECK(devex::animation::rootOf(scene, frame) == frame);
    scene.get<AnimationPlayer>(frame).root = scene.reference(other);
    CHECK(devex::animation::rootOf(scene, frame) == other);
}

TEST_CASE("The editor reads a field as a key and shows an animation at a time", "[animation][player]")
{
    Stage stage;
    stage.scene.get<Transform>(stage.door).position = Vec3{1.0f, 2.0f, 3.0f};
    const auto state = devex::animation::fieldState(stage.scene, stage.door, "Transform.position");
    REQUIRE(state);
    CHECK(state->kind == AnimationValueKind::Number);
    CHECK(state->components == 3);
    REQUIRE(state->value);
    CHECK(state->value->value == Vec4{1.0f, 2.0f, 3.0f, 0.0f});
    CHECK_FALSE(devex::animation::fieldState(stage.scene, stage.door, "Transform.nothing"));
    CHECK_FALSE(devex::animation::fieldState(stage.scene, stage.door, "PointLight.intensity"));
    CHECK_FALSE(devex::animation::fieldState(stage.scene, stage.root, "AnimationPlayer.queue"));

    devex::animation::applyAnimation(stage.scene, stage.root, slide("open", 4.0f), 0.25f);
    CHECK(stage.doorX() == Approx(1.0f));
}
