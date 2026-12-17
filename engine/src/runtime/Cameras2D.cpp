#include <devex/runtime/Cameras2D.hpp>

#include <devex/scene/Camera2DComponents.hpp>
#include <devex/scene/Components.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <unordered_map>
#include <utility>
#include <vector>

namespace devex::runtime {
namespace {

// How far an entity is turned in the plane, in radians.
[[nodiscard]] float angleOf(const math::Mat4& matrix) noexcept
{
    return std::atan2(matrix[0].y, matrix[0].x);
}

[[nodiscard]] math::Vec3 unit(math::Vec4 axis, math::Vec3 otherwise) noexcept
{
    const math::Vec3 direction(axis);
    const float length = math::length(direction);
    return length > 1.0e-6f ? direction / length : otherwise;
}

// Where a camera stands, turned in the plane to an angle, without the scale of what it is under, which would mirror the
// image under a hero that turns round by a scale of -1.
[[nodiscard]] math::Mat4 posed(const math::Mat4& world, math::Vec2 center, float angle)
{
    math::Mat4 pose{1.0f};
    math::Vec3 right = unit(world[0], {1.0f, 0.0f, 0.0f});
    math::Vec3 backwards = unit(world[2], {0.0f, 0.0f, 1.0f});
    if (std::abs(backwards.z) > 0.999f)
    {
        // Facing the plane, as 2D cameras do: the angle says it all.
        right = {std::cos(angle), std::sin(angle), 0.0f};
        backwards = {0.0f, 0.0f, 1.0f};
    }
    else
    {
        const float turned = angle - angleOf(world);
        const math::Mat4 rotation = math::rotate(math::Mat4{1.0f}, turned, math::Vec3{0.0f, 0.0f, 1.0f});
        right = math::Vec3(rotation * math::Vec4(right, 0.0f));
        backwards = math::Vec3(rotation * math::Vec4(backwards, 0.0f));
    }
    pose[0] = math::Vec4(right, 0.0f);
    pose[1] = math::Vec4(math::normalize(math::cross(backwards, right)), 0.0f);
    pose[2] = math::Vec4(backwards, 0.0f);
    pose[3] = math::Vec4(center, world[3].z, 1.0f);
    return pose;
}

// Applies a move of the world to an entity and to what is under it.
void moveSubtree(scene::Scene& scene, scene::Entity entity, const math::Mat4& move)
{
    if (scene::WorldTransform* const world = scene.tryGet<scene::WorldTransform>(entity))
    {
        world->matrix = move * world->matrix;
    }
    for (scene::Entity child = scene.firstChild(entity); child.isValid(); child = scene.nextSibling(child))
    {
        moveSubtree(scene, child, move);
    }
}

[[nodiscard]] bool isUnder(const scene::Scene& scene, scene::Entity entity, scene::Entity ancestor)
{
    for (scene::Entity at = entity; at.isValid(); at = scene.parent(at))
    {
        if (at == ancestor)
        {
            return true;
        }
    }
    return false;
}

// A number from -1 to 1 for each whole one, always the same.
[[nodiscard]] float lattice(std::int32_t index, std::uint32_t seed) noexcept
{
    std::uint32_t hash = static_cast<std::uint32_t>(index) * 0x9E3779B1U + seed * 0x85EBCA77U;
    hash = (hash ^ (hash >> 15)) * 0xC2B2AE3DU;
    hash = (hash ^ (hash >> 13)) * 0x27D4EB2FU;
    hash ^= hash >> 16;
    return static_cast<float>(hash & 0xFFFFU) / 32767.5f - 1.0f;
}

// A value that wanders between them, without a jerk.
[[nodiscard]] float wander(float time, std::uint32_t seed) noexcept
{
    const float whole = std::floor(time);
    const float t = time - whole;
    const auto index = static_cast<std::int32_t>(whole);
    return math::mix(lattice(index, seed), lattice(index + 1, seed), t * t * (3.0f - 2.0f * t));
}

// How far an angle is from another, the short way round.
[[nodiscard]] float angleTo(float from, float to) noexcept
{
    return std::remainder(to - from, 2.0f * std::numbers::pi_v<float>);
}

[[nodiscard]] float approach(float speed, float seconds) noexcept
{
    return 1.0f - std::exp(-std::max(speed, 0.0f) * seconds);
}

// Where the primary camera shows from, its Camera2D applied even while the world transforms say where the scene has it.
[[nodiscard]] std::optional<std::pair<const scene::Camera*, math::Mat4>> shownFrom(scene::Scene& scene)
{
    const scene::Entity entity = primaryCamera(scene);
    const scene::WorldTransform* const world = entity.isValid() ? scene.tryGet<scene::WorldTransform>(entity) : nullptr;
    if (world == nullptr)
    {
        return std::nullopt;
    }
    const scene::Camera2D* const follow = scene.tryGet<scene::Camera2D>(entity);
    const bool follows = follow != nullptr && follow->enabled && follow->settled;
    return std::pair{&scene.get<scene::Camera>(entity), follows ? posed(world->matrix, follow->center, follow->angle) : world->matrix};
}

using Box = std::pair<math::Vec2, math::Vec2>;

[[nodiscard]] Box boxOf(const math::Mat4& transform, math::Vec2 low, math::Vec2 high)
{
    Box box{math::Vec2{std::numeric_limits<float>::max()}, math::Vec2{std::numeric_limits<float>::lowest()}};
    for (const math::Vec2 corner : {low, math::Vec2{high.x, low.y}, high, math::Vec2{low.x, high.y}})
    {
        const auto point = math::Vec2(transform * math::Vec4(corner, 0.0f, 1.0f));
        box = {math::min(box.first, point), math::max(box.second, point)};
    }
    return box;
}

[[nodiscard]] Box boxOf(const render::RenderWorld&, const render::RenderSprite& sprite)
{
    const math::Vec2 low = -sprite.pivot * sprite.size;
    const math::Vec2 high = (math::Vec2{1.0f} - sprite.pivot) * sprite.size;
    const math::Vec2 extent = math::max(math::abs(low), math::abs(high));
    return boxOf(sprite.transform, -extent, extent);
}

[[nodiscard]] Box boxOf(const render::RenderWorld& world, const render::RenderTilemap& tilemap)
{
    math::IVec2 low{std::numeric_limits<std::int32_t>::max()};
    math::IVec2 high{std::numeric_limits<std::int32_t>::lowest()};
    const std::size_t end = std::min(std::size_t{tilemap.firstTile} + tilemap.tileCount, world.tiles.size());
    for (std::size_t tile = tilemap.firstTile; tile < end; ++tile)
    {
        low = math::min(low, world.tiles[tile].cell);
        high = math::max(high, world.tiles[tile].cell + math::IVec2{1});
    }
    return boxOf(tilemap.transform, math::Vec2(low) * tilemap.cellSize, math::Vec2(high) * tilemap.cellSize);
}

[[nodiscard]] Box boxOf(const render::RenderWorld&, const render::RenderShape& shape)
{
    return boxOf(shape.transform, shape.low, shape.high);
}

// The copies that show in the view along one axis, counted from what is drawn already.
[[nodiscard]] std::pair<int, int> copiesSeen(float low, float high, float viewLow, float viewHigh, float size) noexcept
{
    // Enough for any background; a size of a hair would otherwise ask for millions.
    constexpr float most = 128.0f;
    if (!(size > 1.0e-4f))
    {
        return {0, 0};
    }
    const float first = std::ceil((viewLow - high) / size);
    const float last = std::floor((viewHigh - low) / size);
    if (!std::isfinite(first) || !std::isfinite(last) || std::abs(first) > 1.0e8f || std::abs(last) > 1.0e8f || last < first)
    {
        return {0, 0};
    }
    const float middle = std::floor((first + last) * 0.5f);
    return {static_cast<int>(std::max(first, middle - most)), static_cast<int>(std::min(last, middle + most))};
}

} // namespace

scene::Entity primaryCamera(scene::Scene& scene)
{
    for ([[maybe_unused]] auto [entity, world, camera] : scene.view<scene::WorldTransform, scene::Camera>())
    {
        if (camera.primary)
        {
            return entity;
        }
    }
    return {};
}

math::Vec2 halfView2D(const scene::Camera& camera, const math::Mat4& world, const GameView2D& view) noexcept
{
    const float height = camera.projection == scene::Projection::Orthographic
                             ? std::max(camera.orthographicSize, 1.0e-4f) * view.heightFactor
                             : std::abs(world[3].z) * std::tan(camera.verticalFov * 0.5f);
    return {height * std::max(view.aspect, 0.01f), height};
}

void updateCameras2D(scene::Scene& scene, float seconds, const GameView2D& view)
{
    for (auto [entity, world, camera, follow] : scene.view<scene::WorldTransform, scene::Camera, scene::Camera2D>())
    {
        const math::Mat4 before = world.matrix;
        if (!follow.enabled)
        {
            follow.settled = false;
            follow.center = math::Vec2(before[3]);
            continue;
        }
        const scene::Entity target = follow.target.isNil() ? entity : scene.resolve(follow.target);
        const scene::WorldTransform* const aimed = target.isValid() ? scene.tryGet<scene::WorldTransform>(target) : nullptr;
        // What it followed is gone: it stays where it was looking.
        const math::Vec2 wanted = aimed != nullptr ? math::Vec2(aimed->matrix[3]) + follow.offset
                                  : follow.settled ? follow.dragged
                                                   : math::Vec2(before[3]);
        const float wantedAngle = follow.ignoreRotation ? 0.0f : aimed != nullptr ? angleOf(aimed->matrix) : follow.angle;
        follow.angle = follow.rotationSmoothing && follow.settled
                           ? follow.angle + angleTo(follow.angle, wantedAngle) * approach(follow.rotationSpeed, seconds)
                           : wantedAngle;

        const math::Vec2 half = halfView2D(camera, before, view);
        if (!follow.settled)
        {
            follow.dragged = wanted;
        }
        const auto drag = [](float now, float to, float low, float high) { return std::clamp(now, to - std::max(high, 0.0f), to + std::max(low, 0.0f)); };
        follow.dragged.x = follow.dragHorizontal ? drag(follow.dragged.x, wanted.x, half.x * follow.dragLeft, half.x * follow.dragRight) : wanted.x;
        follow.dragged.y = follow.dragVertical ? drag(follow.dragged.y, wanted.y, half.y * follow.dragBottom, half.y * follow.dragTop) : wanted.y;

        // A view that is turned reaches farther along each axis.
        const float cosine = std::abs(std::cos(follow.angle));
        const float sine = std::abs(std::sin(follow.angle));
        const math::Vec2 reach{half.x * cosine + half.y * sine, half.x * sine + half.y * cosine};
        const auto held = [&](math::Vec2 center) {
            const auto within = [](float value, float low, float high, float margin) {
                return high - low <= 2.0f * margin ? (low + high) * 0.5f : std::clamp(value, low + margin, high - margin);
            };
            return follow.limited ? math::Vec2{within(center.x, follow.limitLeft, follow.limitRight, reach.x),
                                               within(center.y, follow.limitBottom, follow.limitTop, reach.y)}
                                  : center;
        };
        if (follow.limitSmoothed)
        {
            follow.dragged = held(follow.dragged);
        }
        follow.smoothed = follow.positionSmoothing && follow.settled
                              ? math::mix(follow.smoothed, follow.dragged, approach(follow.positionSpeed, seconds))
                              : follow.dragged;

        // The shake goes over the limits, which a level as large as the view would otherwise hold still.
        follow.shake = std::clamp(follow.shake, 0.0f, 1.0f);
        follow.shakeTime = follow.shake > 0.0f ? follow.shakeTime + seconds * std::max(follow.shakeFrequency, 0.0f) : 0.0f;
        const float strength = follow.shake * follow.shake;
        const math::Vec2 shaken = math::Vec2{wander(follow.shakeTime, 1), wander(follow.shakeTime, 2)} * follow.shakeDistance * strength;
        const float tilted = wander(follow.shakeTime, 3) * follow.shakeAngle * strength;
        follow.shake = std::max(follow.shake - std::max(follow.shakeDecay, 0.0f) * seconds, 0.0f);

        follow.center = held(follow.smoothed) + shaken;
        follow.settled = true;
        const math::Mat4 after = posed(before, follow.center, follow.angle + tilted);
        // A camera under something of no size has nothing to bring along.
        if (math::dot(math::cross(math::Vec3(before[0]), math::Vec3(before[1])), math::Vec3(before[2])) != 0.0f)
        {
            moveSubtree(scene, entity, after * math::inverse(before));
        }
        // Exactly, whatever the inverse rounded.
        world.matrix = after;
    }
}

void updateParallax2D(scene::Scene& scene, float seconds)
{
    const scene::Entity camera = primaryCamera(scene);
    const math::Vec2 eye = camera.isValid() ? math::Vec2(scene.get<scene::WorldTransform>(camera).matrix[3]) : math::Vec2{0.0f};
    for (auto [entity, parallax] : scene.view<scene::Parallax2D>())
    {
        parallax.scrolled += parallax.autoscroll * seconds;
        // Around what repeats, so that a sky that scrolled for hours keeps its precision.
        const auto wrapped = [](float value, float size) { return size > 1.0e-4f ? std::fmod(value, size) : value; };
        parallax.scrolled = {wrapped(parallax.scrolled.x, parallax.repeatSize.x), wrapped(parallax.scrolled.y, parallax.repeatSize.y)};
        if (camera.isValid() && isUnder(scene, camera, entity))
        {
            continue;
        }
        const math::Vec2 offset = eye * (math::Vec2{1.0f} - parallax.scrollScale) + parallax.scrollOffset + parallax.scrolled;
        moveSubtree(scene, entity, math::translate(math::Mat4{1.0f}, math::Vec3(offset, 0.0f)));
    }
}

void repeatParallax2D(scene::Scene& scene, const GameView2D& view, render::RenderWorld& world)
{
    // What each entity under a layer that repeats is repeated after.
    std::unordered_map<std::uint32_t, math::Vec2> repeated;
    for (auto [entity, parallax] : scene.view<scene::Parallax2D>())
    {
        const math::Vec2 size = math::max(parallax.repeatSize, math::Vec2{0.0f});
        if (size.x <= 0.0f && size.y <= 0.0f)
        {
            continue;
        }
        std::vector<scene::Entity> pending{entity};
        while (!pending.empty())
        {
            const scene::Entity at = pending.back();
            pending.pop_back();
            repeated.insert_or_assign(at.index + 1, size);
            for (scene::Entity child = scene.firstChild(at); child.isValid(); child = scene.nextSibling(child))
            {
                pending.push_back(child);
            }
        }
    }
    if (repeated.empty())
    {
        return;
    }
    const math::Mat4 camera = math::inverse(world.camera.view);
    const auto viewAt = [&](float z) -> Box {
        const bool orthographic = world.camera.projection == render::Projection::Orthographic;
        const float height = orthographic ? world.camera.orthographicSize * view.heightFactor
                                          : std::abs(camera[3].z - z) * std::tan(world.camera.verticalFov * 0.5f);
        const float width = height * std::max(view.aspect, 0.01f);
        const math::Vec2 reach{std::abs(camera[0].x) * width + std::abs(camera[1].x) * height,
                               std::abs(camera[0].y) * width + std::abs(camera[1].y) * height};
        return {math::Vec2(camera[3]) - reach, math::Vec2(camera[3]) + reach};
    };
    // The copies follow what they copy in the list, so that they draw in its place among the rest.
    const auto repeat = [&]<typename Drawn>(std::vector<Drawn>& drawn) {
        if (std::ranges::none_of(drawn, [&](const Drawn& item) { return repeated.contains(item.objectId); }))
        {
            return;
        }
        std::vector<Drawn> all;
        all.reserve(drawn.size() * 3);
        for (const Drawn& item : drawn)
        {
            all.push_back(item);
            const auto found = repeated.find(item.objectId);
            if (found == repeated.end())
            {
                continue;
            }
            const auto [low, high] = boxOf(world, item);
            const auto [viewLow, viewHigh] = viewAt(item.transform[3].z);
            const auto [left, right] = copiesSeen(low.x, high.x, viewLow.x, viewHigh.x, found->second.x);
            const auto [bottom, top] = copiesSeen(low.y, high.y, viewLow.y, viewHigh.y, found->second.y);
            for (int row = bottom; row <= top; ++row)
            {
                for (int column = left; column <= right; ++column)
                {
                    if (row == 0 && column == 0)
                    {
                        continue;
                    }
                    const math::Vec2 moved = found->second * math::Vec2{static_cast<float>(column), static_cast<float>(row)};
                    Drawn& copy = all.emplace_back(item);
                    copy.transform[3] += math::Vec4(moved, 0.0f, 0.0f);
                    copy.ySort.y += moved.y;
                }
            }
        }
        drawn = std::move(all);
    };
    repeat(world.sprites);
    repeat(world.tilemaps);
    repeat(world.shapes);
}

bool shakeCamera2D(scene::Scene& scene, float strength, scene::Entity camera)
{
    const scene::Entity shaken = camera.isValid() ? camera : primaryCamera(scene);
    scene::Camera2D* const follow = scene.isAlive(shaken) ? scene.tryGet<scene::Camera2D>(shaken) : nullptr;
    if (follow == nullptr)
    {
        return false;
    }
    follow->shake = std::clamp(follow->shake + std::max(strength, 0.0f), 0.0f, 1.0f);
    return true;
}

std::optional<math::Vec3> imageToWorld(scene::Scene& scene, math::Vec2 point, float z, const GameView2D& view)
{
    const auto shown = shownFrom(scene);
    if (!shown)
    {
        return std::nullopt;
    }
    const auto& [camera, matrix] = *shown;
    const math::Vec2 clip{point.x * 2.0f - 1.0f, 1.0f - point.y * 2.0f};
    math::Vec3 origin(matrix[3]);
    math::Vec3 direction;
    if (camera->projection == scene::Projection::Orthographic)
    {
        const math::Vec2 half = halfView2D(*camera, matrix, view);
        origin = math::Vec3(matrix * math::Vec4(clip * half, 0.0f, 1.0f));
        direction = math::Vec3(matrix * math::Vec4(0.0f, 0.0f, -1.0f, 0.0f));
    }
    else
    {
        const float slope = std::tan(camera->verticalFov * 0.5f);
        direction = math::Vec3(matrix * math::Vec4(clip.x * slope * view.aspect, clip.y * slope, -1.0f, 0.0f));
    }
    if (std::abs(direction.z) < 1.0e-6f)
    {
        return std::nullopt;
    }
    const float distance = (z - origin.z) / direction.z;
    if (distance < 0.0f && camera->projection == scene::Projection::Perspective)
    {
        return std::nullopt;
    }
    const math::Vec3 found = origin + direction * distance;
    return math::Vec3{found.x, found.y, z};
}

std::optional<math::Vec2> worldToImage(scene::Scene& scene, math::Vec3 point, const GameView2D& view)
{
    const auto shown = shownFrom(scene);
    if (!shown)
    {
        return std::nullopt;
    }
    const auto& [camera, matrix] = *shown;
    const math::Vec3 seen(math::inverse(matrix) * math::Vec4(point, 1.0f));
    math::Vec2 clip;
    if (camera->projection == scene::Projection::Orthographic)
    {
        clip = math::Vec2(seen) / halfView2D(*camera, matrix, view);
    }
    else
    {
        if (seen.z > -1.0e-4f)
        {
            return std::nullopt;
        }
        const float height = -seen.z * std::tan(camera->verticalFov * 0.5f);
        clip = {seen.x / (height * std::max(view.aspect, 0.01f)), seen.y / height};
    }
    return math::Vec2{(clip.x + 1.0f) * 0.5f, (1.0f - clip.y) * 0.5f};
}

} // namespace devex::runtime
