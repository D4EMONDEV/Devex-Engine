#include <devex/animation/InverseKinematics.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/IkComponents.hpp>
#include <devex/scene/Scene.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <string>
#include <vector>

using Catch::Approx;
using devex::animation::ikBones;
using devex::animation::solveInverseKinematics;
using devex::math::Mat4;
using devex::math::Quat;
using devex::math::Vec3;
using devex::scene::BoneAxis;
using devex::scene::ChainIk;
using devex::scene::Entity;
using devex::scene::LookAtIk;
using devex::scene::Scene;
using devex::scene::Transform;
using devex::scene::TwoBoneIk;
using devex::scene::WorldTransform;

namespace {

void checkNear(Vec3 actual, Vec3 expected, float margin = 1.0e-3f)
{
    CAPTURE(actual.x, actual.y, actual.z, expected.x, expected.y, expected.z);
    CHECK(devex::math::length(actual - expected) < margin);
}

[[nodiscard]] Entity place(Scene& scene, std::string name, Vec3 position, Entity parent = {}, Quat rotation = Quat{1.0f, 0.0f, 0.0f, 0.0f})
{
    const Entity entity = scene.createEntity(std::move(name));
    scene.add<Transform>(entity, Transform{.position = position, .rotation = rotation});
    if (parent.isValid())
    {
        REQUIRE(scene.setParent(entity, parent));
    }
    return entity;
}

[[nodiscard]] Vec3 at(const Scene& scene, Entity entity)
{
    return Vec3(scene.get<WorldTransform>(entity).matrix[3]);
}

[[nodiscard]] Quat rotation(const Scene& scene, Entity entity)
{
    return devex::math::normalize(devex::math::quat_cast(devex::math::Mat3(scene.get<WorldTransform>(entity).matrix)));
}

// A shoulder one meter up, an arm and a forearm of a meter each, a little bent, with something in the hand.
struct Arm
{
    Scene scene;
    Entity body = place(scene, "Body", {0.0f, 1.0f, 0.0f}, {}, devex::math::angleAxis(0.3f, Vec3{0.0f, 1.0f, 0.0f}));
    Entity shoulder = place(scene, "Shoulder", {0.0f, 0.0f, 0.0f}, body);
    Entity elbow = place(scene, "Elbow", {0.0f, -1.0f, 0.0f}, shoulder, devex::math::angleAxis(-0.4f, Vec3{1.0f, 0.0f, 0.0f}));
    Entity hand = place(scene, "Hand", {0.0f, -1.0f, 0.0f}, elbow);
    Entity held = place(scene, "Sword", {0.0f, -0.5f, 0.0f}, hand);
    Entity target = place(scene, "Target", {0.6f, 1.2f, 0.9f});

    void solve(float seconds = 0.0f, bool settled = true)
    {
        scene.updateTransforms();
        solveInverseKinematics(scene, seconds, settled);
    }

    void checkBones()
    {
        // Whatever the pose, the bones keep their lengths, and what they hold its place.
        CHECK(devex::math::length(at(scene, elbow) - at(scene, shoulder)) == Approx(1.0f).margin(1.0e-3));
        CHECK(devex::math::length(at(scene, hand) - at(scene, elbow)) == Approx(1.0f).margin(1.0e-3));
        CHECK(devex::math::length(at(scene, held) - at(scene, hand)) == Approx(0.5f).margin(1.0e-3));
    }
};

} // namespace

TEST_CASE("Two bones bend to bring the hand where the target is", "[animation][ik]")
{
    Arm arm;
    TwoBoneIk& ik = arm.scene.add<TwoBoneIk>(arm.target);
    ik.tip = arm.scene.reference(arm.hand);
    CHECK(ikBones(arm.scene, arm.target) == std::vector{arm.shoulder, arm.elbow, arm.hand});
    for (const Vec3 target : {Vec3{0.6f, 1.2f, 0.9f}, Vec3{-1.1f, 2.0f, 0.2f}, Vec3{0.1f, 0.2f, -0.4f}, Vec3{0.0f, 2.5f, 0.0f}})
    {
        arm.scene.get<Transform>(arm.target).position = target;
        arm.solve();
        checkNear(at(arm.scene, arm.hand), target);
        arm.checkBones();
    }
    // The animation keeps its pose: only what the frame shows is turned.
    CHECK(arm.scene.get<Transform>(arm.elbow).position == Vec3{0.0f, -1.0f, 0.0f});
    CHECK(arm.scene.get<Transform>(arm.shoulder).rotation == Quat{1.0f, 0.0f, 0.0f, 0.0f});

    // Too far, the arm points at it.
    arm.scene.get<Transform>(arm.target).position = {0.0f, 1.0f, 9.0f};
    arm.solve();
    checkNear(at(arm.scene, arm.hand), {0.0f, 1.0f, 2.0f}, 0.02f);
    arm.checkBones();

    // With no weight, the animation alone; with half, on the way.
    ik.weight = 0.0f;
    arm.solve();
    const Vec3 animated = at(arm.scene, arm.hand);
    ik.weight = 0.5f;
    arm.scene.get<Transform>(arm.target).position = {1.2f, 1.6f, 0.3f};
    arm.solve();
    const float left = devex::math::length(at(arm.scene, arm.hand) - Vec3{1.2f, 1.6f, 0.3f});
    CHECK(left > 0.1f);
    CHECK(left < devex::math::length(animated - Vec3{1.2f, 1.6f, 0.3f}));
    arm.checkBones();
}

TEST_CASE("The elbow points to its pole, and the hand turns as the target", "[animation][ik]")
{
    Arm arm;
    TwoBoneIk& ik = arm.scene.add<TwoBoneIk>(arm.target);
    ik.tip = arm.scene.reference(arm.hand);
    arm.scene.get<Transform>(arm.target).position = {0.0f, 1.0f, 1.2f};
    for (const Vec3 side : {Vec3{3.0f, 1.0f, 0.6f}, Vec3{-3.0f, 1.0f, 0.6f}, Vec3{0.0f, 4.0f, 0.6f}, Vec3{0.0f, -4.0f, 0.6f}})
    {
        const Entity pole = place(arm.scene, "Pole", side);
        ik.pole = arm.scene.reference(pole);
        arm.solve();
        checkNear(at(arm.scene, arm.hand), {0.0f, 1.0f, 1.2f});
        // Aside by as much as two meters of arm leave over 1.2 meters.
        const Vec3 elbow = at(arm.scene, arm.elbow) - Vec3{0.0f, 1.0f, 0.6f};
        checkNear(elbow, devex::math::normalize(side - Vec3{0.0f, 1.0f, 0.6f}) * 0.8f, 0.01f);
        arm.checkBones();
    }
    const Quat turned = devex::math::angleAxis(1.1f, devex::math::normalize(Vec3{1.0f, 2.0f, -1.0f}));
    arm.scene.get<Transform>(arm.target).rotation = turned;
    arm.solve();
    CHECK(std::abs(devex::math::dot(rotation(arm.scene, arm.hand), turned)) < 0.999f);
    ik.tipRotation = 1.0f;
    arm.solve();
    CHECK(std::abs(devex::math::dot(rotation(arm.scene, arm.hand), turned)) == Approx(1.0f).margin(1.0e-4));
    checkNear(at(arm.scene, arm.hand), {0.0f, 1.0f, 1.2f});
}

TEST_CASE("An arm that is straight, folded or nothing at all never breaks", "[animation][ik]")
{
    Arm arm;
    TwoBoneIk& ik = arm.scene.add<TwoBoneIk>(arm.target);
    const auto finite = [&] {
        for (const Entity entity : {arm.shoulder, arm.elbow, arm.hand, arm.held})
        {
            const Vec3 position = at(arm.scene, entity);
            CHECK((std::isfinite(position.x) && std::isfinite(position.y) && std::isfinite(position.z)));
        }
    };
    // Without a tip, nothing turns.
    arm.solve();
    finite();
    CHECK(ikBones(arm.scene, arm.target).empty());
    ik.tip = arm.scene.reference(arm.hand);
    arm.scene.get<Transform>(arm.elbow).rotation = Quat{1.0f, 0.0f, 0.0f, 0.0f};
    for (const Vec3 target : {Vec3{0.0f, 1.0f, 0.0f}, Vec3{0.0f, 0.0f, 0.0f}, Vec3{0.0f, 3.0f, 0.0f}, Vec3{0.0f, -5.0f, 0.0f}, Vec3{1.0f, 1.0f, 0.0f}})
    {
        arm.scene.get<Transform>(arm.target).position = target;
        arm.solve();
        finite();
        arm.checkBones();
    }
    checkNear(at(arm.scene, arm.hand), {1.0f, 1.0f, 0.0f});
    // A bone of no length.
    arm.scene.get<Transform>(arm.hand).position = Vec3{0.0f};
    arm.solve();
    finite();
    // An entity that goes.
    arm.scene.destroyEntity(arm.shoulder);
    arm.scene.updateTransforms();
    solveInverseKinematics(arm.scene, 0.1f);
}

TEST_CASE("A chain curls to bring its end to the target", "[animation][ik]")
{
    Scene scene;
    std::vector<Entity> bones{place(scene, "Base", {0.0f, 0.0f, 0.0f})};
    for (int index = 0; index < 6; ++index)
    {
        bones.push_back(place(scene, "Segment", {0.0f, 0.5f, 0.0f}, bones.back()));
    }
    const Entity target = place(scene, "Target", {0.0f, 1.5f, 0.0f});
    ChainIk& ik = scene.add<ChainIk>(target);
    ik.tip = scene.reference(bones.back());
    ik.bones = 6;
    ik.iterations = 40;
    const auto solve = [&] {
        scene.updateTransforms();
        solveInverseKinematics(scene, 0.0f, true);
        for (std::size_t index = 0; index + 1 < bones.size(); ++index)
        {
            CHECK(devex::math::length(at(scene, bones[index + 1]) - at(scene, bones[index])) == Approx(0.5f).margin(1.0e-3));
        }
    };
    CHECK(ikBones(scene, target) == bones);
    // Along its own line, where it has to leave it, then beside it and behind it.
    for (const Vec3 goal : {Vec3{0.0f, 1.5f, 0.0f}, Vec3{1.4f, 1.0f, 0.3f}, Vec3{-0.8f, -1.2f, 0.9f}})
    {
        scene.get<Transform>(target).position = goal;
        solve();
        checkNear(at(scene, bones.back()), goal, 0.01f);
    }
    scene.get<Transform>(target).position = {9.0f, 0.0f, 0.0f};
    solve();
    checkNear(at(scene, bones.back()), {3.0f, 0.0f, 0.0f}, 0.01f);
    // Only its last bones turn.
    ik.bones = 2;
    solve();
    checkNear(at(scene, bones[4]), {0.0f, 2.0f, 0.0f});
    CHECK(at(scene, bones.back()).x > 0.9f);
}

TEST_CASE("A head looks at its target as far as its neck lets it, in its time", "[animation][ik]")
{
    Scene scene;
    const Entity neck = place(scene, "Neck", {0.0f, 1.5f, 0.0f}, {}, devex::math::angleAxis(0.5f, Vec3{0.0f, 1.0f, 0.0f}));
    const Entity head = place(scene, "Head", {0.0f, 0.2f, 0.0f}, neck);
    const Entity hat = place(scene, "Hat", {0.0f, 0.3f, 0.0f}, head);
    const Entity target = place(scene, "Target", {2.0f, 1.7f, 3.0f});
    LookAtIk& look = scene.add<LookAtIk>(head);
    look.target = scene.reference(target);
    look.limit = 3.2f;
    const auto facing = [&](Vec3 axis) { return rotation(scene, head) * axis; };
    const auto solve = [&](float seconds, bool settled) {
        scene.updateTransforms();
        solveInverseKinematics(scene, seconds, settled);
    };
    for (const auto& [axis, forward] : {std::pair{BoneAxis::Z, Vec3{0.0f, 0.0f, 1.0f}}, std::pair{BoneAxis::MinusZ, Vec3{0.0f, 0.0f, -1.0f}},
                                        std::pair{BoneAxis::Y, Vec3{0.0f, 1.0f, 0.0f}}, std::pair{BoneAxis::MinusX, Vec3{-1.0f, 0.0f, 0.0f}}})
    {
        look.axis = axis;
        solve(0.0f, true);
        checkNear(facing(forward), devex::math::normalize(Vec3{2.0f, 0.0f, 3.0f}));
        checkNear(at(scene, hat) - at(scene, head), rotation(scene, head) * Vec3{0.0f, 0.3f, 0.0f});
    }
    // Its sides stay level as it looks up aside, unless it takes the shortest way.
    look.axis = BoneAxis::Z;
    scene.get<Transform>(target).position = {3.0f, 4.0f, 1.0f};
    solve(0.0f, true);
    checkNear(facing({0.0f, 0.0f, 1.0f}), devex::math::normalize(Vec3{3.0f, 2.3f, 1.0f}));
    CHECK(facing({1.0f, 0.0f, 0.0f}).y == Approx(0.0f).margin(1.0e-4));
    look.upright = false;
    solve(0.0f, true);
    checkNear(facing({0.0f, 0.0f, 1.0f}), devex::math::normalize(Vec3{3.0f, 2.3f, 1.0f}));
    CHECK(std::abs(facing({1.0f, 0.0f, 0.0f}).y) > 0.05f);
    look.upright = true;
    // No further than its limit, on the way to the target.
    look.axis = BoneAxis::Z;
    look.limit = 0.2f;
    scene.get<Transform>(target).position = {5.0f, 1.7f, 0.0f};
    solve(0.0f, true);
    const Vec3 rest = devex::math::angleAxis(0.5f, Vec3{0.0f, 1.0f, 0.0f}) * Vec3{0.0f, 0.0f, 1.0f};
    CHECK(std::acos(devex::math::dot(facing({0.0f, 0.0f, 1.0f}), rest)) == Approx(0.2f).margin(1.0e-3));
    CHECK(facing({0.0f, 0.0f, 1.0f}).x > rest.x);

    // In the game it takes its time, and comes back when asked no more.
    look.limit = 1.5f;
    look.smoothing = 0.2f;
    look.turned = Quat{1.0f, 0.0f, 0.0f, 0.0f};
    solve(0.1f, false);
    const float first = facing({0.0f, 0.0f, 1.0f}).x;
    CHECK(first > rest.x + 0.05f);
    CHECK(first < 0.98f);
    for (int frame = 0; frame < 30; ++frame)
    {
        solve(0.1f, false);
    }
    checkNear(facing({0.0f, 0.0f, 1.0f}), {1.0f, 0.0f, 0.0f});
    look.weight = 0.0f;
    for (int frame = 0; frame < 30; ++frame)
    {
        solve(0.1f, false);
    }
    checkNear(facing({0.0f, 0.0f, 1.0f}), rest);
}

TEST_CASE("What is turned first carries what comes after", "[animation][ik]")
{
    // The chest turns, then the hand still reaches.
    Arm arm;
    TwoBoneIk& hand = arm.scene.add<TwoBoneIk>(arm.target);
    hand.tip = arm.scene.reference(arm.hand);
    const Entity seen = place(arm.scene, "Seen", {4.0f, 1.0f, 0.0f});
    LookAtIk& chest = arm.scene.add<LookAtIk>(seen);
    chest.bone = arm.scene.reference(arm.body);
    arm.solve();
    checkNear(at(arm.scene, arm.hand), {0.6f, 1.2f, 0.9f});
    // Asked after the hand, the chest takes it away.
    chest.order = 1;
    arm.solve();
    CHECK(devex::math::length(at(arm.scene, arm.hand) - Vec3{0.6f, 1.2f, 0.9f}) > 0.1f);
}
