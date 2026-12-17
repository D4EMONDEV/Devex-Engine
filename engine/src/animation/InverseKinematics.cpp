#include <devex/animation/InverseKinematics.hpp>

#include <devex/scene/Components.hpp>
#include <devex/scene/IkComponents.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <variant>

namespace devex::animation {
namespace {

using math::Mat4;
using math::Quat;
using math::Vec3;
using scene::ChainIk;
using scene::Entity;
using scene::LookAtIk;
using scene::Scene;
using scene::TwoBoneIk;
using scene::WorldTransform;

constexpr float tiny = 1.0e-6f;

[[nodiscard]] Entity resolved(const Scene& scene, scene::EntityRef reference, Entity otherwise)
{
    return reference.isNil() ? otherwise : scene.resolve(reference);
}

[[nodiscard]] const WorldTransform* worldOf(const Scene& scene, Entity entity)
{
    return entity.isValid() && scene.isAlive(entity) ? scene.tryGet<WorldTransform>(entity) : nullptr;
}

[[nodiscard]] Vec3 positionOf(const WorldTransform& world) noexcept
{
    return Vec3(world.matrix[3]);
}

// The rotation of a world matrix, without its scale.
[[nodiscard]] Quat rotationOf(const Mat4& matrix) noexcept
{
    math::Mat3 axes(matrix);
    for (int axis = 0; axis < 3; ++axis)
    {
        const float length = math::length(axes[axis]);
        axes[axis] = length > tiny ? axes[axis] / length : Vec3{axis == 0 ? 1.0f : 0.0f, axis == 1 ? 1.0f : 0.0f, axis == 2 ? 1.0f : 0.0f};
    }
    // A mirrored bone turns as the one it mirrors.
    if (math::determinant(axes) < 0.0f)
    {
        axes[0] = -axes[0];
    }
    return math::normalize(math::quat_cast(axes));
}

// The shortest turn that takes a direction to another.
[[nodiscard]] Quat turnBetween(Vec3 from, Vec3 to) noexcept
{
    const float lengths = math::length(from) * math::length(to);
    if (lengths < tiny)
    {
        return Quat{1.0f, 0.0f, 0.0f, 0.0f};
    }
    const float cosine = math::dot(from, to) / lengths;
    if (cosine < -0.99999f)
    {
        // Half a turn, around any axis across it.
        const Vec3 side = std::abs(from.x) < 0.9f * math::length(from) ? Vec3{1.0f, 0.0f, 0.0f} : Vec3{0.0f, 1.0f, 0.0f};
        return math::angleAxis(3.14159265f, math::normalize(math::cross(from, side)));
    }
    const Vec3 axis = math::cross(from, to) / lengths;
    return math::normalize(Quat{1.0f + cosine, axis.x, axis.y, axis.z});
}

// The turn that takes a bone and the plane it bends in to others; the shortest one for a straight limb, which has no plane.
[[nodiscard]] Quat turnInPlane(Vec3 from, Vec3 fromNormal, Vec3 to, Vec3 toNormal) noexcept
{
    if (math::length(fromNormal) < tiny || math::length(toNormal) < tiny || math::length(from) < tiny || math::length(to) < tiny)
    {
        return turnBetween(from, to);
    }
    const auto frame = [](Vec3 along, Vec3 normal) {
        const Vec3 x = math::normalize(along);
        const Vec3 z = math::normalize(normal - x * math::dot(normal, x));
        return math::Mat3{x, math::cross(z, x), z};
    };
    return math::normalize(math::quat_cast(frame(to, toNormal) * math::transpose(frame(from, fromNormal))));
}

// Turns an entity around a point, with all that is under it.
void turnSubtree(Scene& scene, Entity entity, Vec3 pivot, Quat turn)
{
    const Mat4 change = math::translate(Mat4{1.0f}, pivot) * math::mat4_cast(turn) * math::translate(Mat4{1.0f}, -pivot);
    std::vector<Entity> pending{entity};
    while (!pending.empty())
    {
        const Entity at = pending.back();
        pending.pop_back();
        if (WorldTransform* const world = scene.tryGet<WorldTransform>(at))
        {
            world->matrix = change * world->matrix;
        }
        for (Entity child = scene.firstChild(at); child.isValid(); child = scene.nextSibling(child))
        {
            pending.push_back(child);
        }
    }
}

[[nodiscard]] Quat partOf(Quat turn, float weight) noexcept
{
    const Quat none{1.0f, 0.0f, 0.0f, 0.0f};
    return weight >= 1.0f ? turn : math::normalize(math::slerp(none, turn.w < 0.0f ? -turn : turn, weight));
}

// Turns the end of a limb as its target is turned.
void turnTip(Scene& scene, Entity tip, Entity target, float weight)
{
    const WorldTransform* const end = worldOf(scene, tip);
    const WorldTransform* const held = worldOf(scene, target);
    if (weight <= 0.0f || end == nullptr || held == nullptr)
    {
        return;
    }
    const Quat turn = rotationOf(held->matrix) * math::inverse(rotationOf(end->matrix));
    turnSubtree(scene, tip, positionOf(*end), partOf(math::normalize(turn), weight));
}

struct TwoBones
{
    Entity root;
    Entity middle;
    Entity tip;
};

[[nodiscard]] TwoBones bonesOf(const Scene& scene, const TwoBoneIk& ik)
{
    TwoBones bones;
    bones.tip = ik.tip.isNil() ? Entity{} : scene.resolve(ik.tip);
    if (!bones.tip.isValid())
    {
        return bones;
    }
    bones.middle = resolved(scene, ik.middle, scene.parent(bones.tip));
    bones.root = bones.middle.isValid() ? resolved(scene, ik.root, scene.parent(bones.middle)) : Entity{};
    return bones;
}

// From the top of the chain to its tip.
[[nodiscard]] std::vector<Entity> bonesOf(const Scene& scene, const ChainIk& ik)
{
    std::vector<Entity> bones;
    Entity at = ik.tip.isNil() ? Entity{} : scene.resolve(ik.tip);
    for (std::int32_t index = 0; index <= std::clamp(ik.bones, 1, 256) && at.isValid(); ++index)
    {
        bones.push_back(at);
        at = scene.parent(at);
    }
    std::ranges::reverse(bones);
    return bones;
}

void solve(Scene& scene, Entity self, const TwoBoneIk& ik)
{
    const TwoBones bones = bonesOf(scene, ik);
    const Entity target = resolved(scene, ik.target, self);
    const WorldTransform* const root = worldOf(scene, bones.root);
    const WorldTransform* const middle = worldOf(scene, bones.middle);
    const WorldTransform* const tip = worldOf(scene, bones.tip);
    const WorldTransform* const goal = worldOf(scene, target);
    const float weight = std::clamp(ik.weight, 0.0f, 1.0f);
    if (weight <= 0.0f || root == nullptr || middle == nullptr || tip == nullptr || goal == nullptr)
    {
        return;
    }
    const Vec3 a = positionOf(*root);
    const Vec3 b = positionOf(*middle);
    const Vec3 c = positionOf(*tip);
    const Vec3 t = positionOf(*goal);
    const float upper = math::length(b - a);
    const float lower = math::length(c - b);
    if (upper < tiny || lower < tiny)
    {
        return;
    }
    // Towards the pole, or to the side it bends to now, carried along as the limb turns towards the target.
    const WorldTransform* const pole = ik.pole.isNil() ? nullptr : worldOf(scene, scene.resolve(ik.pole));
    const Vec3 along = c - a;
    Vec3 bend = b - a;
    if (const float length = math::dot(along, along); length > tiny)
    {
        bend -= along * (math::dot(bend, along) / length);
    }
    const Vec3 side = pole != nullptr ? positionOf(*pole) - a : turnBetween(along, t - a) * bend;
    const TwoBoneSolution reached = solveTwoBones(a, upper, lower, t, a + side);

    const Vec3 normal = math::cross(b - a, c - b);
    const Vec3 reachedNormal = math::cross(reached.middle - a, reached.tip - reached.middle);
    const bool bends = math::length(normal) > 1.0e-4f * upper * lower && math::length(reachedNormal) > 1.0e-4f * upper * lower;
    const Quat rootTurn = partOf(bends ? turnInPlane(b - a, normal, reached.middle - a, reachedNormal) : turnBetween(b - a, reached.middle - a), weight);
    turnSubtree(scene, bones.root, a, rootTurn);
    const Vec3 nowMiddle = positionOf(*worldOf(scene, bones.middle));
    const Vec3 nowTip = positionOf(*worldOf(scene, bones.tip));
    // The elbow alone: around the axis it bends on, to where the forearm points.
    const Vec3 forearm = weight >= 1.0f ? reached.tip - reached.middle : math::mix(nowTip - nowMiddle, reached.tip - reached.middle, weight);
    turnSubtree(scene, bones.middle, nowMiddle, turnBetween(nowTip - nowMiddle, forearm));
    turnTip(scene, bones.tip, target, weight * std::clamp(ik.tipRotation, 0.0f, 1.0f));
}

void solve(Scene& scene, Entity self, const ChainIk& ik)
{
    const std::vector<Entity> bones = bonesOf(scene, ik);
    const Entity target = resolved(scene, ik.target, self);
    const WorldTransform* const goal = worldOf(scene, target);
    const float weight = std::clamp(ik.weight, 0.0f, 1.0f);
    if (weight <= 0.0f || bones.size() < 2 || goal == nullptr)
    {
        return;
    }
    std::vector<Vec3> points;
    for (const Entity bone : bones)
    {
        const WorldTransform* const world = worldOf(scene, bone);
        if (world == nullptr)
        {
            return;
        }
        points.push_back(positionOf(*world));
    }
    solveChain(points, positionOf(*goal), std::clamp(ik.iterations, 1, 256), std::max(ik.tolerance, 1.0e-5f));
    // From the top down, each bone points at where the next one went.
    for (std::size_t index = 0; index + 1 < bones.size(); ++index)
    {
        const Vec3 from = positionOf(*worldOf(scene, bones[index]));
        const Vec3 next = positionOf(*worldOf(scene, bones[index + 1]));
        turnSubtree(scene, bones[index], from, partOf(turnBetween(next - from, points[index + 1] - points[index]), weight));
    }
    turnTip(scene, bones.back(), target, weight * std::clamp(ik.tipRotation, 0.0f, 1.0f));
}

void solve(Scene& scene, Entity self, LookAtIk& ik, float seconds, bool settled)
{
    const Quat none{1.0f, 0.0f, 0.0f, 0.0f};
    const Entity bone = resolved(scene, ik.bone, self);
    const Entity target = resolved(scene, ik.target, self);
    const WorldTransform* const turned = worldOf(scene, bone);
    const WorldTransform* const goal = worldOf(scene, target);
    if (turned == nullptr || goal == nullptr || bone == target)
    {
        ik.turned = none;
        return;
    }
    const auto axis = static_cast<std::size_t>(ik.axis);
    const Vec3 facing = math::normalize(Vec3(turned->matrix[static_cast<int>(axis / 2)]) * (axis % 2 == 0 ? 1.0f : -1.0f));
    const Vec3 to = positionOf(*goal) - positionOf(*turned);
    Quat wanted = none;
    if (math::length(to) > tiny && std::isfinite(facing.x) && std::isfinite(facing.y) && std::isfinite(facing.z))
    {
        // As far as it goes: on the way to the target, at the edge of what its neck lets it.
        wanted = turnBetween(facing, to);
        const float angle = 2.0f * std::acos(std::clamp(std::abs(wanted.w), 0.0f, 1.0f));
        const float limit = std::max(ik.limit, 0.0f);
        wanted = angle > limit ? partOf(wanted, limit / angle) : wanted;
        const Vec3 reached = wanted * facing;
        const Vec3 up{0.0f, 1.0f, 0.0f};
        if (ik.upright && std::abs(facing.y) < 0.999f && std::abs(reached.y) < 0.999f)
        {
            // Left and right, then up and down: what is level in its animation stays level.
            wanted = turnInPlane(facing, up, reached, up);
        }
    }
    wanted = partOf(wanted, std::clamp(ik.weight, 0.0f, 1.0f));
    const float share = settled || ik.smoothing <= 0.0f ? 1.0f : 1.0f - std::exp(-seconds / ik.smoothing);
    Quat now = math::dot(ik.turned, wanted) < 0.0f ? -ik.turned : ik.turned;
    ik.turned = share >= 1.0f ? wanted : math::normalize(math::slerp(now, wanted, share));
    turnSubtree(scene, bone, positionOf(*turned), ik.turned);
}

} // namespace

TwoBoneSolution solveTwoBones(Vec3 root, float upper, float lower, Vec3 target, Vec3 towards) noexcept
{
    Vec3 along = target - root;
    const float distance = math::length(along);
    along = distance > tiny ? along / distance : Vec3{0.0f, -1.0f, 0.0f};
    // Never quite straight nor quite folded, where a hair of the target would flip the elbow.
    const float reach = std::clamp(distance, std::abs(upper - lower) * 1.0001f + tiny, (upper + lower) * 0.99999f);
    Vec3 side = towards - root;
    side -= along * math::dot(side, along);
    if (math::length(side) < tiny)
    {
        side = math::cross(along, std::abs(along.y) < 0.9f ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f});
    }
    side = math::normalize(side);
    const float cosine = std::clamp((upper * upper + reach * reach - lower * lower) / (2.0f * upper * reach), -1.0f, 1.0f);
    return {.middle = root + along * (upper * cosine) + side * (upper * std::sqrt(1.0f - cosine * cosine)), .tip = root + along * reach};
}

void solveChain(std::span<Vec3> points, Vec3 target, int iterations, float tolerance)
{
    if (points.size() < 2)
    {
        return;
    }
    std::vector<float> lengths;
    float total = 0.0f;
    for (std::size_t index = 0; index + 1 < points.size(); ++index)
    {
        lengths.push_back(math::length(points[index + 1] - points[index]));
        total += lengths.back();
    }
    const auto towards = [](Vec3 from, Vec3 to, float length) {
        const Vec3 along = to - from;
        const float distance = math::length(along);
        return distance > tiny ? from + along * (length / distance) : from + Vec3{0.0f, -length, 0.0f};
    };
    const Vec3 root = points.front();
    if (math::length(target - root) >= total)
    {
        // Out of reach: straight towards it.
        for (std::size_t index = 0; index + 1 < points.size(); ++index)
        {
            points[index + 1] = towards(points[index], target, lengths[index]);
        }
        return;
    }
    // A chain that points at its target along one line cannot bend on it: its middle leaves the line by a hair.
    const Vec3 line = target - root;
    const bool straight = std::ranges::all_of(points, [&](Vec3 point) { return math::length(math::cross(point - root, line)) < 1.0e-4f * std::max(total, tiny) * std::max(math::length(line), tiny); });
    if (straight)
    {
        const Vec3 direction = math::length(line) > tiny ? math::normalize(line) : Vec3{0.0f, -1.0f, 0.0f};
        const Vec3 aside = math::normalize(math::cross(direction, std::abs(direction.y) < 0.9f ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f}));
        for (std::size_t index = 1; index + 1 < points.size(); ++index)
        {
            points[index] += aside * (total * 0.01f);
        }
    }
    for (int pass = 0; pass < iterations && math::length(points.back() - target) > tolerance; ++pass)
    {
        points.back() = target;
        for (std::size_t index = points.size() - 1; index-- > 0;)
        {
            points[index] = towards(points[index + 1], points[index], lengths[index]);
        }
        points.front() = root;
        for (std::size_t index = 0; index + 1 < points.size(); ++index)
        {
            points[index + 1] = towards(points[index], points[index + 1], lengths[index]);
        }
    }
}

void solveInverseKinematics(Scene& scene, float seconds, bool settled)
{
    // By their order, and for the same one a head before a tail before a hand, which hold to what comes before.
    struct Step
    {
        std::int32_t order = 0;
        std::int32_t kind = 0;
        Entity entity;
    };
    std::vector<Step> steps;
    for (auto [entity, ik] : scene.view<LookAtIk>())
    {
        steps.push_back({ik.order, 0, entity});
    }
    for (auto [entity, ik] : scene.view<ChainIk>())
    {
        steps.push_back({ik.order, 1, entity});
    }
    for (auto [entity, ik] : scene.view<TwoBoneIk>())
    {
        steps.push_back({ik.order, 2, entity});
    }
    std::ranges::stable_sort(steps, [](const Step& first, const Step& second) {
        return first.order != second.order ? first.order < second.order : first.kind < second.kind;
    });
    for (const Step& step : steps)
    {
        switch (step.kind)
        {
        case 0:
            solve(scene, step.entity, scene.get<LookAtIk>(step.entity), seconds, settled);
            break;
        case 1:
            solve(scene, step.entity, scene.get<ChainIk>(step.entity));
            break;
        default:
            solve(scene, step.entity, scene.get<TwoBoneIk>(step.entity));
            break;
        }
    }
}

std::vector<Entity> ikBones(const Scene& scene, Entity entity)
{
    if (!scene.isAlive(entity))
    {
        return {};
    }
    if (const TwoBoneIk* const ik = scene.tryGet<TwoBoneIk>(entity))
    {
        const TwoBones bones = bonesOf(scene, *ik);
        return bones.root.isValid() ? std::vector{bones.root, bones.middle, bones.tip} : std::vector<Entity>{};
    }
    if (const ChainIk* const ik = scene.tryGet<ChainIk>(entity))
    {
        return bonesOf(scene, *ik);
    }
    if (const LookAtIk* const ik = scene.tryGet<LookAtIk>(entity))
    {
        const Entity bone = resolved(scene, ik->bone, entity);
        const Entity target = resolved(scene, ik->target, entity);
        return bone.isValid() && target.isValid() && bone != target ? std::vector{bone, target} : std::vector<Entity>{};
    }
    return {};
}

} // namespace devex::animation
