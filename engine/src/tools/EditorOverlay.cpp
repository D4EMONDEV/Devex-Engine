#include "ToolsState.hpp"
#include "TwoDScreen.hpp"

#include <devex/physics2d/Physics2DWorld.hpp>
#include <devex/scene/AudioComponents.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/CsgComponents.hpp>
#include <devex/scene/JointComponents.hpp>
#include <devex/animation/InverseKinematics.hpp>
#include <devex/scene/Camera2DComponents.hpp>
#include <devex/scene/IkComponents.hpp>
#include <devex/scene/Light2DComponents.hpp>
#include <devex/scene/Physics2DComponents.hpp>
#include <devex/scene/PhysicsComponents.hpp>
#include <devex/scene/TilemapComponents.hpp>
#include <devex/ui/Color.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <numbers>
#include <span>
#include <unordered_set>
#include <vector>

namespace devex::tools::detail {
namespace {

using render::OverlayVertex;

constexpr float twoPi = 2.0f * std::numbers::pi_v<float>;
constexpr math::Vec4 lightIconColor{1.0f, 0.8f, 0.3f, 0.95f};
constexpr math::Vec4 cameraIconColor{0.85f, 0.85f, 0.85f, 0.95f};
constexpr math::Vec4 audioIconColor{0.96f, 0.6f, 0.76f, 0.95f};
constexpr math::Vec4 selectedIconColor{1.0f, 0.6f, 0.1f, 1.0f};
// Collision shapes, as in Godot: solid ones in green, triggers in blue.
constexpr math::Vec4 colliderColor{0.35f, 0.95f, 0.5f, 0.95f};
constexpr math::Vec4 triggerColor{0.35f, 0.7f, 1.0f, 0.95f};
// The occluders of the 2D lights.
constexpr math::Vec4 occluderColor{0.75f, 0.45f, 1.0f, 0.95f};
// The bones of an inverse kinematics.
constexpr math::Vec4 ikColor{1.0f, 0.5f, 0.9f, 0.95f};
// The limits of a 2D camera, and the margins its target moves in.
constexpr math::Vec4 cameraLimitColor{1.0f, 0.4f, 0.75f, 0.95f};
constexpr math::Vec4 cameraMarginColor{0.35f, 0.8f, 1.0f, 0.8f};
// Joints, and the lines to the bodies they tie.
constexpr math::Vec4 jointColor{1.0f, 0.75f, 0.2f, 0.95f};

void addLine(std::vector<OverlayVertex>& lines, math::Vec3 start, math::Vec3 end, math::Vec4 color)
{
    lines.push_back({start, color});
    lines.push_back({end, color});
}

void addCircle(std::vector<OverlayVertex>& lines, math::Vec3 center, math::Vec3 u, math::Vec3 v, float radius,
               math::Vec4 color, int segments = 32)
{
    for (int segment = 0; segment < segments; ++segment)
    {
        const float angle0 = twoPi * static_cast<float>(segment) / static_cast<float>(segments);
        const float angle1 = twoPi * static_cast<float>(segment + 1) / static_cast<float>(segments);
        addLine(lines, center + (u * std::cos(angle0) + v * std::sin(angle0)) * radius,
                center + (u * std::cos(angle1) + v * std::sin(angle1)) * radius, color);
    }
}

void addArc(std::vector<OverlayVertex>& lines, math::Vec3 center, math::Vec3 u, math::Vec3 v, float radius, float from,
            float to, math::Vec4 color, int segments = 16)
{
    for (int segment = 0; segment < segments; ++segment)
    {
        const float angle0 = from + (to - from) * static_cast<float>(segment) / static_cast<float>(segments);
        const float angle1 = from + (to - from) * static_cast<float>(segment + 1) / static_cast<float>(segments);
        addLine(lines, center + (u * std::cos(angle0) + v * std::sin(angle0)) * radius,
                center + (u * std::cos(angle1) + v * std::sin(angle1)) * radius, color);
    }
}

// The axes of a world transform, normalized, and its scale.
struct Frame
{
    math::Vec3 origin{0.0f};
    math::Vec3 x{1.0f, 0.0f, 0.0f};
    math::Vec3 y{0.0f, 1.0f, 0.0f};
    math::Vec3 z{0.0f, 0.0f, 1.0f};
    math::Vec3 scale{1.0f};
};

[[nodiscard]] Frame frameOf(const math::Mat4& world)
{
    const auto axis = [&](int column) {
        const math::Vec3 value(world[column]);
        const float length = math::length(value);
        return std::pair{length > 0.0f ? value / length : math::Vec3{0.0f}, length};
    };
    const auto [x, sx] = axis(0);
    const auto [y, sy] = axis(1);
    const auto [z, sz] = axis(2);
    return {.origin = math::Vec3(world[3]), .x = x, .y = y, .z = z, .scale = {sx, sy, sz}};
}

// A capsule or a cylinder along an axis, from the centers of its two end circles.
void addRoundShape(std::vector<OverlayVertex>& lines, math::Vec3 bottom, math::Vec3 top, math::Vec3 axis, math::Vec3 u,
                   math::Vec3 v, float radius, bool capsule, math::Vec4 color)
{
    constexpr float halfPi = twoPi * 0.25f;
    addCircle(lines, bottom, u, v, radius, color, 32);
    addCircle(lines, top, u, v, radius, color, 32);
    for (const math::Vec3 side : {u, -u, v, -v})
    {
        addLine(lines, bottom + side * radius, top + side * radius, color);
    }
    if (capsule)
    {
        for (const math::Vec3 side : {u, v})
        {
            addArc(lines, top, side, axis, radius, 0.0f, 2.0f * halfPi, color);
            addArc(lines, bottom, side, -axis, radius, 0.0f, 2.0f * halfPi, color);
        }
    }
}

// A closed outline through points.
void addLoop(std::vector<OverlayVertex>& lines, std::span<const math::Vec3> points, math::Vec4 color)
{
    for (std::size_t index = 0; index < points.size(); ++index)
    {
        addLine(lines, points[index], points[(index + 1) % points.size()], color);
    }
}

// A 2D capsule in the XY plane, between the centers of its rounded ends.
void addCapsule2D(std::vector<OverlayVertex>& lines, math::Vec3 bottom, math::Vec3 top, float radius, math::Vec4 color)
{
    const math::Vec3 along = math::length(top - bottom) > 1e-6f ? math::normalize(top - bottom) : math::Vec3{0.0f, 1.0f, 0.0f};
    const math::Vec3 side{-along.y, along.x, 0.0f};
    addLine(lines, bottom + side * radius, top + side * radius, color);
    addLine(lines, bottom - side * radius, top - side * radius, color);
    addArc(lines, top, side, along, radius, 0.0f, std::numbers::pi_v<float>, color);
    addArc(lines, bottom, -side, -along, radius, 0.0f, std::numbers::pi_v<float>, color);
}

// One-way colliders show which way they let through: an arrow up from the middle of their top.
void addOneWayArrow(std::vector<OverlayVertex>& lines, math::Vec3 top, float size, math::Vec4 color)
{
    const math::Vec3 tip = top + math::Vec3{0.0f, size, 0.0f};
    addLine(lines, top, tip, color);
    addLine(lines, tip, tip + math::Vec3{-size * 0.35f, -size * 0.35f, 0.0f}, color);
    addLine(lines, tip, tip + math::Vec3{size * 0.35f, -size * 0.35f, 0.0f}, color);
}

// The shapes of 2D physics, in the XY plane where it simulates them.
void addColliders2D(const ToolsState& state, scene::Scene& scene, const std::function<bool(scene::Entity)>& shown,
                    const std::function<math::Vec4(scene::Entity, bool)>& colorOf, std::vector<OverlayVertex>& lines)
{
    const auto place = [](const math::Mat4& world, math::Vec2 point) { return math::Vec3(world * math::Vec4(point, 0.0f, 1.0f)); };
    const auto planeScale = [](const math::Mat4& world) {
        return std::max(math::length(math::Vec2(world[0])), math::length(math::Vec2(world[1])));
    };
    const auto addBox = [&](const math::Mat4& world, math::Vec2 low, math::Vec2 high, bool oneWay, math::Vec4 color) {
        const std::array<math::Vec3, 4> corners{place(world, low), place(world, {high.x, low.y}), place(world, high),
                                                place(world, {low.x, high.y})};
        addLoop(lines, corners, color);
        if (oneWay)
        {
            const math::Vec3 top = (corners[2] + corners[3]) * 0.5f;
            addOneWayArrow(lines, top, std::clamp(math::length(corners[2] - corners[3]) * 0.1f, 0.1f, 0.3f), color);
        }
    };

    for ([[maybe_unused]] auto [entity, world, collider] : scene.view<scene::WorldTransform, scene::BoxCollider2D>())
    {
        if (shown(entity))
        {
            const math::Vec2 half = math::abs(collider.size) * 0.5f;
            addBox(world.matrix, collider.center - half, collider.center + half, collider.oneWay,
                   colorOf(entity, collider.trigger));
        }
    }
    for ([[maybe_unused]] auto [entity, world, collider] : scene.view<scene::WorldTransform, scene::CircleCollider2D>())
    {
        if (shown(entity))
        {
            addCircle(lines, place(world.matrix, collider.center), math::Vec3{1.0f, 0.0f, 0.0f}, math::Vec3{0.0f, 1.0f, 0.0f},
                      collider.radius * planeScale(world.matrix), colorOf(entity, collider.trigger), 48);
        }
    }
    for ([[maybe_unused]] auto [entity, world, collider] : scene.view<scene::WorldTransform, scene::CapsuleCollider2D>())
    {
        if (shown(entity))
        {
            const float radius = std::max(collider.radius, 0.001f);
            const float reach = std::max(collider.height * 0.5f - radius, 0.0005f);
            addCapsule2D(lines, place(world.matrix, collider.center - math::Vec2{0.0f, reach}),
                         place(world.matrix, collider.center + math::Vec2{0.0f, reach}), radius * planeScale(world.matrix),
                         colorOf(entity, collider.trigger));
        }
    }
    for ([[maybe_unused]] auto [entity, world, collider] : scene.view<scene::WorldTransform, scene::PolygonCollider2D>())
    {
        if (shown(entity) && collider.points.size() >= 2)
        {
            std::vector<math::Vec3> points;
            for (const math::Vec2 point : collider.points)
            {
                points.push_back(place(world.matrix, point));
            }
            const math::Vec4 color = colorOf(entity, collider.trigger);
            addLoop(lines, points, color);
            if (collider.oneWay)
            {
                const auto top = std::ranges::max_element(points, {}, [](const math::Vec3& point) { return point.y; });
                addOneWayArrow(lines, *top, 0.2f, color);
            }
        }
    }
    for ([[maybe_unused]] auto [entity, world, collider, tilemap] :
         scene.view<scene::WorldTransform, scene::TilemapCollider2D, scene::Tilemap>())
    {
        const std::shared_ptr<const asset::TilesetData> tileset =
            shown(entity) && state.tilesets && tilemap.tileset.isValid() ? state.tilesets(tilemap.tileset) : nullptr;
        if (tileset == nullptr)
        {
            continue;
        }
        const math::Vec4 color = colorOf(entity, collider.trigger);
        const auto grid = scene::TileGrid::read(tilemap);
        const std::vector<physics2d::TileRectangle> rectangles = physics2d::tileRectangles(
            grid,
            [&](std::uint32_t id)
            {
                const asset::TileData* const tile = tileset->find(id);
                return tile != nullptr ? tile->collision : asset::TileCollision::None;
            });
        for (const physics2d::TileRectangle& rectangle : rectangles)
        {
            const math::Vec2 low = math::Vec2(rectangle.cell) * tilemap.cellSize;
            const math::Vec2 high = math::Vec2(rectangle.cell + rectangle.size) * tilemap.cellSize;
            addBox(world.matrix, rectangle.oneWay ? math::Vec2{low.x, high.y - 0.1f * tilemap.cellSize.y} : low, high,
                   rectangle.oneWay && !collider.trigger, color);
        }
        if (!std::ranges::any_of(tileset->tiles, [](const asset::TileData& tile)
                                 { return tile.collision == asset::TileCollision::Polygon; }))
            continue;
        for (const auto& cell : grid.cells())
        {
            const auto* tile = tileset->find(scene::tileIdOf(cell.value));
            if (tile == nullptr || tile->collision != asset::TileCollision::Polygon)
                continue;
            std::vector<math::Vec3> outline;
            for (auto point : tile->collisionPoints)
            {
                if ((cell.value & scene::tileFlipX) != 0)
                    point.x = 1.0f - point.x;
                if ((cell.value & scene::tileFlipY) != 0)
                    point.y = 1.0f - point.y;
                outline.push_back(
                    place(world.matrix, (math::Vec2(cell.cell) + point) * tilemap.cellSize));
            }
            if (outline.size() < 3)
                continue;
            addLoop(lines, outline, color);
            if (tile->collisionOneWay && !collider.trigger)
            {
                const auto top = std::ranges::max_element(outline, {}, [](const math::Vec3& point)
                                                          { return point.y; });
                addOneWayArrow(lines, *top, 0.2f * math::abs(tilemap.cellSize.y), color);
            }
        }
    }
    // Characters stand upright on their position.
    for ([[maybe_unused]] auto [entity, world, controller] : scene.view<scene::WorldTransform, scene::CharacterController2D>())
    {
        if (shown(entity))
        {
            const math::Vec3 feet(world.matrix[3]);
            const float radius = std::max(controller.radius, 0.01f);
            const float height = std::max(controller.height, radius * 2.0f + 0.01f);
            addCapsule2D(lines, feet + math::Vec3{0.0f, radius, 0.0f}, feet + math::Vec3{0.0f, height - radius, 0.0f}, radius,
                         colorOf(entity, false));
        }
    }
}

// The collision shapes of the colliders and characters of the selected entity and its descendants,
// or of every entity when they are all shown.
void addColliders(const ToolsState& state, scene::Scene& scene, const std::unordered_set<std::uint32_t>& selection,
                  const std::unordered_set<std::uint32_t>& hidden, std::vector<OverlayVertex>& lines)
{
    const auto shown = [&](scene::Entity entity)
    {
        return !hidden.contains(entity.index) &&
               (state.viewportSettings.showColliders || selection.contains(entity.index));
    };
    const auto colorOf = [&](scene::Entity entity, bool trigger) {
        math::Vec4 color = trigger ? triggerColor : colliderColor;
        color.a = selection.contains(entity.index) ? 1.0f : 0.55f;
        return color;
    };
    for ([[maybe_unused]] auto [entity, world, collider] : scene.view<scene::WorldTransform, scene::BoxCollider>())
    {
        if (!shown(entity))
        {
            continue;
        }
        std::array<math::Vec3, 8> corners;
        for (std::size_t index = 0; index < corners.size(); ++index)
        {
            const math::Vec3 sign{(index & 1) != 0 ? 1.0f : -1.0f, (index & 2) != 0 ? 1.0f : -1.0f, (index & 4) != 0 ? 1.0f : -1.0f};
            corners[index] = math::Vec3(world.matrix * math::Vec4(collider.center + sign * collider.size * 0.5f, 1.0f));
        }
        const math::Vec4 color = colorOf(entity, collider.trigger);
        for (std::size_t index = 0; index < corners.size(); ++index)
        {
            for (const std::size_t bit : {1u, 2u, 4u})
            {
                if ((index & bit) == 0)
                {
                    addLine(lines, corners[index], corners[index | bit], color);
                }
            }
        }
    }

    for ([[maybe_unused]] auto [entity, world, collider] : scene.view<scene::WorldTransform, scene::SphereCollider>())
    {
        if (!shown(entity))
        {
            continue;
        }
        const Frame frame = frameOf(world.matrix);
        const math::Vec3 center(world.matrix * math::Vec4(collider.center, 1.0f));
        const float radius = collider.radius * std::max({frame.scale.x, frame.scale.y, frame.scale.z});
        const math::Vec4 color = colorOf(entity, collider.trigger);
        addCircle(lines, center, frame.x, frame.y, radius, color, 48);
        addCircle(lines, center, frame.y, frame.z, radius, color, 48);
        addCircle(lines, center, frame.z, frame.x, radius, color, 48);
    }

    const auto roundCollider = [&](scene::Entity entity, const scene::WorldTransform& world, float radius, float height,
                                   math::Vec3 center, bool trigger, bool capsule) {
        if (!shown(entity))
        {
            return;
        }
        const Frame frame = frameOf(world.matrix);
        const math::Vec3 middle(world.matrix * math::Vec4(center, 1.0f));
        const float worldRadius = radius * std::max(frame.scale.x, frame.scale.z);
        const float half = std::max(height * frame.scale.y * 0.5f - (capsule ? worldRadius : 0.0f), 0.0f);
        addRoundShape(lines, middle - frame.y * half, middle + frame.y * half, frame.y, frame.x, frame.z, worldRadius, capsule,
                      colorOf(entity, trigger));
    };
    for ([[maybe_unused]] auto [entity, world, collider] : scene.view<scene::WorldTransform, scene::CapsuleCollider>())
    {
        roundCollider(entity, world, collider.radius, collider.height, collider.center, collider.trigger, true);
    }
    for ([[maybe_unused]] auto [entity, world, collider] : scene.view<scene::WorldTransform, scene::CylinderCollider>())
    {
        roundCollider(entity, world, collider.radius, collider.height, collider.center, collider.trigger, false);
    }

    // Characters stand upright on their position, whatever the rotation of their entity.
    for ([[maybe_unused]] auto [entity, world, controller] : scene.view<scene::WorldTransform, scene::CharacterController>())
    {
        if (!shown(entity))
        {
            continue;
        }
        const math::Vec3 position(world.matrix[3]);
        const math::Vec3 up{0.0f, 1.0f, 0.0f};
        const float half = std::max(controller.height * 0.5f - controller.radius, 0.0f);
        const math::Vec3 middle = position + up * controller.height * 0.5f;
        addRoundShape(lines, middle - up * half, middle + up * half, up, math::Vec3{1.0f, 0.0f, 0.0f},
                      math::Vec3{0.0f, 0.0f, 1.0f}, controller.radius, true, colorOf(entity, false));
    }

    addColliders2D(state, scene, shown, colorOf, lines);
}

[[nodiscard]] math::Vec3 forwardOf(const math::Mat4& world)
{
    const math::Vec3 direction = math::Mat3(world) * math::Vec3{0.0f, 0.0f, -1.0f};
    return math::length(direction) > 0.0f ? math::normalize(direction) : math::Vec3{0.0f, 0.0f, -1.0f};
}

// The shapes of the selected solids, which what they cut away would otherwise hide: green what adds, red what
// cuts, yellow what keeps only where it meets.
void addCsgLines(scene::Scene& scene, const std::unordered_set<std::uint32_t>& shown, std::vector<render::OverlayVertex>& lines)
{
    const auto isShown = [&](scene::Entity entity) {
        for (; scene.isAlive(entity); entity = scene.parent(entity))
        {
            if (shown.contains(entity.index))
            {
                return true;
            }
        }
        return false;
    };
    const auto colorOf = [](scene::CsgOperation operation) {
        return operation == scene::CsgOperation::Subtract    ? math::Vec4{1.0f, 0.35f, 0.3f, 1.0f}
               : operation == scene::CsgOperation::Intersect ? math::Vec4{1.0f, 0.85f, 0.3f, 1.0f}
                                                             : math::Vec4{0.4f, 0.9f, 0.5f, 1.0f};
    };
    const auto point = [](const math::Mat4& matrix, math::Vec3 local) { return math::Vec3(matrix * math::Vec4(local, 1.0f)); };
    const auto ring = [&](const math::Mat4& matrix, math::Vec3 center, math::Vec3 u, math::Vec3 v, float radius, math::Vec4 color) {
        addCircle(lines, point(matrix, center), math::Vec3(matrix * math::Vec4(u, 0.0f)),
                  math::Vec3(matrix * math::Vec4(v, 0.0f)), radius, color, 32);
    };
    for ([[maybe_unused]] auto [entity, transform, box] : scene.view<scene::WorldTransform, scene::CsgBox>())
    {
        if (isShown(entity))
        {
            const math::Vec3 half = box.size * 0.5f;
            const math::Vec4 color = colorOf(box.operation);
            for (const float y : {-half.y, half.y})
            {
                addLine(lines, point(transform.matrix, {-half.x, y, -half.z}), point(transform.matrix, {half.x, y, -half.z}), color);
                addLine(lines, point(transform.matrix, {half.x, y, -half.z}), point(transform.matrix, {half.x, y, half.z}), color);
                addLine(lines, point(transform.matrix, {half.x, y, half.z}), point(transform.matrix, {-half.x, y, half.z}), color);
                addLine(lines, point(transform.matrix, {-half.x, y, half.z}), point(transform.matrix, {-half.x, y, -half.z}), color);
            }
            for (const math::Vec2 corner : {math::Vec2{-half.x, -half.z}, math::Vec2{half.x, -half.z}, math::Vec2{half.x, half.z}, math::Vec2{-half.x, half.z}})
            {
                addLine(lines, point(transform.matrix, {corner.x, -half.y, corner.y}), point(transform.matrix, {corner.x, half.y, corner.y}), color);
            }
        }
    }
    for ([[maybe_unused]] auto [entity, transform, sphere] : scene.view<scene::WorldTransform, scene::CsgSphere>())
    {
        if (isShown(entity))
        {
            const math::Vec4 color = colorOf(sphere.operation);
            ring(transform.matrix, {}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, sphere.radius, color);
            ring(transform.matrix, {}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, sphere.radius, color);
            ring(transform.matrix, {}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, sphere.radius, color);
        }
    }
    for ([[maybe_unused]] auto [entity, transform, cylinder] : scene.view<scene::WorldTransform, scene::CsgCylinder>())
    {
        if (isShown(entity))
        {
            const math::Vec4 color = colorOf(cylinder.operation);
            const float half = cylinder.height * 0.5f;
            ring(transform.matrix, {0.0f, half, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, cylinder.radius, color);
            ring(transform.matrix, {0.0f, -half, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, cylinder.radius, color);
            for (const math::Vec3 side : {math::Vec3{1.0f, 0.0f, 0.0f}, math::Vec3{-1.0f, 0.0f, 0.0f}, math::Vec3{0.0f, 0.0f, 1.0f}, math::Vec3{0.0f, 0.0f, -1.0f}})
            {
                addLine(lines, point(transform.matrix, side * cylinder.radius + math::Vec3{0.0f, half, 0.0f}),
                        point(transform.matrix, side * cylinder.radius - math::Vec3{0.0f, half, 0.0f}), color);
            }
        }
    }
}

// Lines on the ground around the camera, fading with distance, every meter or every ten meters
// from high up.
// The grid of the 2D view, in the XY plane: lines a power of ten apart, fitted to the zoom, with a
// stronger one every ten.
std::array<math::Vec4, 5> gridColorsOf(const ViewportSettings& settings)
{
    const auto color = [](math::Vec3 rgb, float alpha)
    { return ui::linearFromSrgb(math::Vec4(rgb, alpha)); };
    const float axisAlpha = std::min(settings.gridOpacity * 1.6f, 1.0f);
    return {color(settings.gridColor, settings.gridOpacity),
            color(settings.gridMajorColor, std::min(settings.gridOpacity * 1.45f, 1.0f)),
            color(settings.axisX, axisAlpha), color(settings.axisY, axisAlpha),
            color(settings.axisZ, axisAlpha)};
}

void addPlaneGrid(const ToolsState& state, std::vector<OverlayVertex>& lines)
{
    const auto [gridColor, gridMajorColor, xAxisColor, yAxisColor, zAxisColor] =
        gridColorsOf(state.viewportSettings);
    const float size = state.camera.orthographicSize();
    const float unit = state.viewportSettings.gridSpacing;
    const float spacing =
        unit * std::pow(10.0f, std::floor(std::log10(std::max(size * 0.4f / unit, 1e-4f))));
    // Wide enough for a wide viewport.
    const float extent = size * 3.0f;
    const math::Vec3 pivot = state.camera.pivot();
    const float centerX = std::round(pivot.x / spacing) * spacing;
    const float centerY = std::round(pivot.y / spacing) * spacing;
    const int count = static_cast<int>(extent / spacing) + 1;
    for (int index = -count; index <= count; ++index)
    {
        const float x = centerX + static_cast<float>(index) * spacing;
        const float y = centerY + static_cast<float>(index) * spacing;
        const bool majorX = std::fmod(std::abs(x) + 0.5f * spacing, spacing * 10.0f) < spacing;
        const bool majorY = std::fmod(std::abs(y) + 0.5f * spacing, spacing * 10.0f) < spacing;
        const math::Vec4 vertical = std::abs(x) < 0.5f * spacing ? yAxisColor : majorX ? gridMajorColor : gridColor;
        const math::Vec4 horizontal = std::abs(y) < 0.5f * spacing ? xAxisColor : majorY ? gridMajorColor : gridColor;
        lines.push_back({{x, centerY - extent, 0.0f}, vertical});
        lines.push_back({{x, centerY + extent, 0.0f}, vertical});
        lines.push_back({{centerX - extent, y, 0.0f}, horizontal});
        lines.push_back({{centerX + extent, y, 0.0f}, horizontal});
    }
}

void addGrid(const ToolsState& state, std::vector<OverlayVertex>& lines)
{
    if (state.camera.isTwoD())
    {
        addPlaneGrid(state, lines);
        return;
    }
    const math::Vec3 eye = state.camera.position();
    const float height = std::abs(eye.y);
    const auto [gridColor, gridMajorColor, xAxisColor, yAxisColor, zAxisColor] =
        gridColorsOf(state.viewportSettings);
    const float unit = state.viewportSettings.gridSpacing;
    const float spacing =
        unit * std::pow(10.0f, std::floor(std::log10(std::max(height / (unit * 6.0f), 1.0f))));
    const float extent = std::clamp(height * 6.0f, 30.0f * spacing, 600.0f * spacing);
    const int count = static_cast<int>(extent / spacing);
    const float centerX = std::round(eye.x / spacing) * spacing;
    const float centerZ = std::round(eye.z / spacing) * spacing;
    constexpr int pieces = 8;

    const auto fade = [&](math::Vec3 point, math::Vec4 color) {
        const float distance = math::length(math::Vec3{point.x - eye.x, 0.0f, point.z - eye.z});
        color.a *= std::clamp(1.0f - distance / extent, 0.0f, 1.0f);
        return color;
    };
    const auto addFaded = [&](math::Vec3 start, math::Vec3 end, math::Vec4 color) {
        // Pieces let the fade vary along long lines.
        for (int piece = 0; piece < pieces; ++piece)
        {
            const math::Vec3 from = math::mix(start, end, static_cast<float>(piece) / pieces);
            const math::Vec3 to = math::mix(start, end, static_cast<float>(piece + 1) / pieces);
            lines.push_back({from, fade(from, color)});
            lines.push_back({to, fade(to, color)});
        }
    };

    for (int index = -count; index <= count; ++index)
    {
        const float x = centerX + static_cast<float>(index) * spacing;
        const float z = centerZ + static_cast<float>(index) * spacing;
        const bool majorX = std::fmod(std::abs(x), spacing * 10.0f) < 0.5f * spacing;
        const bool majorZ = std::fmod(std::abs(z), spacing * 10.0f) < 0.5f * spacing;
        addFaded({x, 0.0f, centerZ - extent}, {x, 0.0f, centerZ + extent},
                 std::abs(x) < 0.5f * spacing ? zAxisColor : majorX ? gridMajorColor : gridColor);
        addFaded({centerX - extent, 0.0f, z}, {centerX + extent, 0.0f, z},
                 std::abs(z) < 0.5f * spacing ? xAxisColor : majorZ ? gridMajorColor : gridColor);
    }
}

void addIcons(scene::Scene& scene, const ViewportView& view,
              const std::unordered_set<std::uint32_t>& selected,
              const std::unordered_set<std::uint32_t>& hidden, render::RenderWorld& world,
              const ViewportSettings& settings)
{
    const float iconSizeInPixels = settings.iconSize * 0.5f;
    // Billboards face the camera: its right and up axes are the rows of the view rotation.
    const math::Vec3 right{view.view[0][0], view.view[1][0], view.view[2][0]};
    const math::Vec3 up{view.view[0][1], view.view[1][1], view.view[2][1]};
    std::vector<OverlayVertex>& lines = world.overlayLines;

    for ([[maybe_unused]] auto [entity, transform, light] : scene.view<scene::WorldTransform, scene::DirectionalLight>())
    {
        if (!settings.showLights || hidden.contains(entity.index))
        {
            continue;
        }
        const math::Vec3 position(transform.matrix[3]);
        const float size = view.worldSize(position, iconSizeInPixels);
        const math::Vec4 color = selected.contains(entity.index) ? math::Vec4{1.0f, 0.6f, 0.1f, 1.0f} : lightIconColor;
        addCircle(lines, position, right, up, size * 0.6f, color, 16);
        for (int ray = 0; ray < 8; ++ray)
        {
            const float angle = twoPi * static_cast<float>(ray) / 8.0f;
            const math::Vec3 direction = right * std::cos(angle) + up * std::sin(angle);
            addLine(lines, position + direction * size * 0.85f, position + direction * size * 1.2f, color);
        }
        addLine(lines, position, position + forwardOf(transform.matrix) * size * 4.0f, color);
    }

    for ([[maybe_unused]] auto [entity, transform, light] : scene.view<scene::WorldTransform, scene::PointLight>())
    {
        if (!settings.showLights || hidden.contains(entity.index))
        {
            continue;
        }
        const math::Vec3 position(transform.matrix[3]);
        const float size = view.worldSize(position, iconSizeInPixels);
        math::Vec4 color(math::Vec3(light.color), 0.95f);
        addCircle(lines, position, right, up, size * 0.6f, color, 16);
        addLine(lines, position - right * size * 0.3f, position + right * size * 0.3f, color);
        addLine(lines, position - up * size * 0.3f, position + up * size * 0.3f, color);
        if (selected.contains(entity.index))
        {
            color.a = 0.5f;
            const math::Vec3 x{1.0f, 0.0f, 0.0f};
            const math::Vec3 y{0.0f, 1.0f, 0.0f};
            const math::Vec3 z{0.0f, 0.0f, 1.0f};
            addCircle(lines, position, x, y, light.range, color, 64);
            addCircle(lines, position, y, z, light.range, color, 64);
            addCircle(lines, position, z, x, light.range, color, 64);
        }
    }

    for ([[maybe_unused]] auto [entity, transform, light] : scene.view<scene::WorldTransform, scene::SpotLight>())
    {
        if (!settings.showLights || hidden.contains(entity.index))
        {
            continue;
        }
        const math::Vec3 position(transform.matrix[3]);
        const math::Vec3 direction = forwardOf(transform.matrix);
        const float size = view.worldSize(position, iconSizeInPixels);
        math::Vec4 color(math::Vec3(light.color), 0.95f);
        addCircle(lines, position, right, up, size * 0.6f, color, 16);
        addLine(lines, position, position + direction * size * 2.5f, color);
        if (selected.contains(entity.index))
        {
            color.a = 0.6f;
            const float angle = std::clamp(light.outerAngle, 0.0f, math::radians(89.0f));
            const math::Vec3 rimCenter = position + direction * light.range * std::cos(angle);
            const float rimRadius = light.range * std::sin(angle);
            const math::Vec3 helper = std::abs(direction.y) < 0.9f ? math::Vec3{0.0f, 1.0f, 0.0f} : math::Vec3{1.0f, 0.0f, 0.0f};
            const math::Vec3 u = math::normalize(math::cross(direction, helper));
            const math::Vec3 v = math::cross(direction, u);
            addCircle(lines, rimCenter, u, v, rimRadius, color, 48);
            for (const math::Vec3 edge : {u, -u, v, -v})
            {
                addLine(lines, position, rimCenter + edge * rimRadius, color);
            }
        }
    }

    const float aspect = view.size.x / std::max(view.size.y, 1.0f);
    for ([[maybe_unused]] auto [entity, transform, camera] : scene.view<scene::WorldTransform, scene::Camera>())
    {
        if (!settings.showCameras || hidden.contains(entity.index))
        {
            continue;
        }
        const math::Vec3 position(transform.matrix[3]);
        const math::Mat3 axes(transform.matrix);
        const math::Vec3 forward = math::normalize(axes * math::Vec3{0.0f, 0.0f, -1.0f});
        const math::Vec3 cameraUp = math::normalize(axes * math::Vec3{0.0f, 1.0f, 0.0f});
        const math::Vec3 cameraRight = math::normalize(axes * math::Vec3{1.0f, 0.0f, 0.0f});
        // A small frustum, or one reaching a few meters for the selected camera. The box of an
        // orthographic camera shows what it frames.
        const bool orthographic = camera.projection == scene::Projection::Orthographic;
        const float depth = selected.contains(entity.index) ? 3.0f : view.worldSize(position, iconSizeInPixels * 2.5f);
        const float halfHeight = orthographic ? camera.orthographicSize : depth * std::tan(camera.verticalFov * 0.5f);
        const float halfWidth = halfHeight * aspect;
        const math::Vec4 color = selected.contains(entity.index) ? math::Vec4{1.0f, 0.6f, 0.1f, 1.0f} : cameraIconColor;
        const math::Vec3 center = position + forward * depth;
        const std::array<math::Vec3, 4> corners{center + cameraRight * halfWidth + cameraUp * halfHeight,
                                                center - cameraRight * halfWidth + cameraUp * halfHeight,
                                                center - cameraRight * halfWidth - cameraUp * halfHeight,
                                                center + cameraRight * halfWidth - cameraUp * halfHeight};
        for (std::size_t corner = 0; corner < corners.size(); ++corner)
        {
            // The sides of an orthographic box run parallel to its axis.
            addLine(lines, orthographic ? corners[corner] - forward * depth : position, corners[corner], color);
            addLine(lines, corners[corner], corners[(corner + 1) % corners.size()], color);
            if (orthographic)
            {
                addLine(lines, corners[corner] - forward * depth, corners[(corner + 1) % corners.size()] - forward * depth,
                        color);
            }
        }
        // A notch marks the top of the image.
        addLine(lines, center + cameraUp * halfHeight * 1.3f, center + cameraUp * halfHeight * 1.05f, color);
    }
}

// The lights of the 2D plane, drawn in it: a point light as a sun with its radius once selected, a
// directional one with the way its light goes.
void addLights2D(scene::Scene& scene, const ViewportView& view,
                 const std::unordered_set<std::uint32_t>& selected,
                 const std::unordered_set<std::uint32_t>& hidden, std::vector<OverlayVertex>& lines,
                 float iconSizeInPixels)
{
    const math::Vec3 x{1.0f, 0.0f, 0.0f};
    const math::Vec3 y{0.0f, 1.0f, 0.0f};
    const auto sun = [&](math::Vec3 position, float size, math::Vec4 color) {
        addCircle(lines, position, x, y, size * 0.45f, color, 16);
        for (int ray = 0; ray < 8; ++ray)
        {
            const float angle = twoPi * static_cast<float>(ray) / 8.0f;
            const math::Vec3 direction = x * std::cos(angle) + y * std::sin(angle);
            addLine(lines, position + direction * size * 0.65f, position + direction * size * 0.95f, color);
        }
    };
    for ([[maybe_unused]] auto [entity, transform, light] : scene.view<scene::WorldTransform, scene::PointLight2D>())
    {
        if (hidden.contains(entity.index))
        {
            continue;
        }
        const math::Vec3 position(transform.matrix[3]);
        const float size = view.worldSize(position, iconSizeInPixels);
        math::Vec4 color(math::min(light.color, math::Vec3{1.0f}), 0.95f);
        sun(position, size, color);
        if (selected.contains(entity.index))
        {
            color.a = 0.6f;
            addCircle(lines, position, x, y, std::max(light.radius, 0.0f), color, 64);
        }
    }
    for ([[maybe_unused]] auto [entity, transform, light] : scene.view<scene::WorldTransform, scene::DirectionalLight2D>())
    {
        if (hidden.contains(entity.index))
        {
            continue;
        }
        const math::Vec3 position(transform.matrix[3]);
        const float size = view.worldSize(position, iconSizeInPixels);
        const math::Vec4 color = selected.contains(entity.index) ? math::Vec4{1.0f, 0.6f, 0.1f, 1.0f}
                                                                 : math::Vec4(math::min(light.color, math::Vec3{1.0f}), 0.95f);
        sun(position, size, color);
        math::Vec3 down = math::Mat3(transform.matrix) * math::Vec3{0.0f, -1.0f, 0.0f};
        down.z = 0.0f;
        down = math::length(down) > 1e-6f ? math::normalize(down) : math::Vec3{0.0f, -1.0f, 0.0f};
        const math::Vec3 side{-down.y, down.x, 0.0f};
        const math::Vec3 tip = position + down * size * 3.0f;
        addLine(lines, position + down * size, tip, color);
        addLine(lines, tip, tip - down * size * 0.5f + side * size * 0.35f, color);
        addLine(lines, tip, tip - down * size * 0.5f - side * size * 0.35f, color);
    }
}

// The outlines of the occluders of the 2D lights, always shown as Godot shows them, brighter when
// selected; an open one is a line.
void addOccluders2D(scene::Scene& scene, const std::unordered_set<std::uint32_t>& selection,
                    const std::unordered_set<std::uint32_t>& hidden, std::vector<OverlayVertex>& lines)
{
    for ([[maybe_unused]] auto [entity, transform, occluder] : scene.view<scene::WorldTransform, scene::LightOccluder2D>())
    {
        if (hidden.contains(entity.index) || occluder.points.size() < 2)
        {
            continue;
        }
        math::Vec4 color = occluderColor;
        color.a = selection.contains(entity.index) ? 1.0f : 0.5f;
        std::vector<math::Vec3> points;
        for (const math::Vec2 point : occluder.points)
        {
            points.push_back(math::Vec3(transform.matrix * math::Vec4(point, 0.0f, 1.0f)));
        }
        if (occluder.closed && points.size() > 2)
        {
            addLoop(lines, points, color);
            continue;
        }
        for (std::size_t index = 0; index + 1 < points.size(); ++index)
        {
            addLine(lines, points[index], points[index + 1], color);
        }
    }
}

// The bones an inverse kinematics turns, once selected: the limb from its root to its tip, and the side its elbow points to.
void addIkBones(scene::Scene& scene, const std::unordered_set<std::uint32_t>& selected, std::vector<OverlayVertex>& lines)
{
    const auto show = [&](scene::Entity entity, scene::EntityRef pole) {
        if (!selected.contains(entity.index))
        {
            return;
        }
        std::vector<math::Vec3> points;
        for (const scene::Entity bone : animation::ikBones(scene, entity))
        {
            if (const scene::WorldTransform* const world = scene.tryGet<scene::WorldTransform>(bone))
            {
                points.push_back(math::Vec3(world->matrix[3]));
            }
        }
        for (std::size_t index = 0; index + 1 < points.size(); ++index)
        {
            addLine(lines, points[index], points[index + 1], ikColor);
            // A joint, as a small cross as wide as a tenth of its bone.
            const float size = math::length(points[index + 1] - points[index]) * 0.08f;
            for (const math::Vec3 axis : {math::Vec3{size, 0.0f, 0.0f}, math::Vec3{0.0f, size, 0.0f}, math::Vec3{0.0f, 0.0f, size}})
            {
                addLine(lines, points[index + 1] - axis, points[index + 1] + axis, ikColor);
            }
        }
        const scene::Entity towards = pole.isNil() ? scene::Entity{} : scene.resolve(pole);
        const scene::WorldTransform* const side = towards.isValid() ? scene.tryGet<scene::WorldTransform>(towards) : nullptr;
        if (side != nullptr && points.size() == 3)
        {
            addLine(lines, points[1], math::Vec3(side->matrix[3]), ikColor * math::Vec4{1.0f, 1.0f, 1.0f, 0.4f});
        }
    };
    for (auto [entity, ik] : scene.view<scene::TwoBoneIk>())
    {
        show(entity, ik.pole);
    }
    for (auto [entity, ik] : scene.view<scene::ChainIk>())
    {
        show(entity, {});
    }
    for (auto [entity, ik] : scene.view<scene::LookAtIk>())
    {
        show(entity, {});
    }
}

// What the cameras of 2D games keep to, once selected: the limits of the level, the margins their target moves in, and
// for a background that repeats, the rectangle it repeats after.
void addCameras2D(scene::Scene& scene, const ViewportView& view, const std::unordered_set<std::uint32_t>& selected, std::vector<OverlayVertex>& lines)
{
    const auto rectangle = [&lines](math::Vec2 low, math::Vec2 high, float z, math::Vec4 color) {
        const std::vector<math::Vec3> corners{{low, z}, {high.x, low.y, z}, {high, z}, {low.x, high.y, z}};
        addLoop(lines, corners, color);
    };
    const float aspect = view.size.x / std::max(view.size.y, 1.0f);
    for ([[maybe_unused]] auto [entity, transform, camera, follow] : scene.view<scene::WorldTransform, scene::Camera, scene::Camera2D>())
    {
        if (!selected.contains(entity.index))
        {
            continue;
        }
        if (follow.limited)
        {
            rectangle({follow.limitLeft, follow.limitBottom}, {follow.limitRight, follow.limitTop}, 0.0f, cameraLimitColor);
        }
        if (follow.dragHorizontal || follow.dragVertical)
        {
            const math::Vec2 center(transform.matrix[3]);
            const bool orthographic = camera.projection == scene::Projection::Orthographic;
            const float height = orthographic ? camera.orthographicSize : std::abs(transform.matrix[3].z) * std::tan(camera.verticalFov * 0.5f);
            const math::Vec2 half{height * aspect, height};
            // A way it does not drag holds the target in the middle: a line there.
            const math::Vec2 low{follow.dragHorizontal ? half.x * follow.dragLeft : 0.0f, follow.dragVertical ? half.y * follow.dragBottom : 0.0f};
            const math::Vec2 high{follow.dragHorizontal ? half.x * follow.dragRight : 0.0f, follow.dragVertical ? half.y * follow.dragTop : 0.0f};
            rectangle(center - low, center + high, 0.0f, cameraMarginColor);
        }
    }
    for ([[maybe_unused]] auto [entity, transform, parallax] : scene.view<scene::WorldTransform, scene::Parallax2D>())
    {
        if (!selected.contains(entity.index) || (parallax.repeatSize.x <= 0.0f && parallax.repeatSize.y <= 0.0f))
        {
            continue;
        }
        const math::Vec3 at(transform.matrix[3]);
        const math::Vec2 half = math::max(parallax.repeatSize, math::Vec2{0.0f}) * 0.5f;
        rectangle(math::Vec2(at) - half, math::Vec2(at) + half, at.z, cameraMarginColor);
    }
}

// Joints, always shown, brighter when selected: where they tie the bodies, lines to the bodies, and
// what they let them do: the axis and the limits of a hinge, the travel of a slider, the rod of a
// distance joint, the square of a weld.
void addJoints(scene::Scene& scene, const ViewportView& view,
               const std::unordered_set<std::uint32_t>& selection,
               const std::unordered_set<std::uint32_t>& hidden, std::vector<OverlayVertex>& lines,
               float iconSizeInPixels)
{
    const auto colorOf = [&](scene::Entity entity, bool broken) {
        math::Vec4 color = broken ? math::Vec4{1.0f, 0.3f, 0.25f, 0.95f} : jointColor;
        color.a = selection.contains(entity.index) ? 1.0f : 0.5f;
        return color;
    };
    const auto axesOf = [](const math::Mat4& matrix) {
        std::array<math::Vec3, 3> axes{};
        for (int column = 0; column < 3; ++column)
        {
            const math::Vec3 axis(matrix[column]);
            axes[static_cast<std::size_t>(column)] = math::length(axis) > 1e-6f ? math::normalize(axis)
                                                                                  : math::Vec3(column == 0, column == 1, column == 2);
        }
        return axes;
    };
    // The point that ties, and a line to each body it ties.
    const auto common = [&](scene::Entity entity, const math::Mat4& matrix, const scene::EntityRef& bodyA, const scene::EntityRef& bodyB,
                            math::Vec4 color) {
        const math::Vec3 position(matrix[3]);
        const float size = view.worldSize(position, iconSizeInPixels) * 0.35f;
        addLine(lines, position - math::Vec3{size, 0.0f, 0.0f}, position + math::Vec3{size, 0.0f, 0.0f}, color);
        addLine(lines, position - math::Vec3{0.0f, size, 0.0f}, position + math::Vec3{0.0f, size, 0.0f}, color);
        if (!selection.contains(entity.index))
        {
            return size;
        }
        math::Vec4 faint = color;
        faint.a = 0.45f;
        for (const scene::EntityRef* reference : {&bodyA, &bodyB})
        {
            const scene::Entity body = reference->isNil() ? scene::Entity{} : scene.resolve(*reference);
            if (const scene::WorldTransform* const transform = body.isValid() ? scene.tryGet<scene::WorldTransform>(body) : nullptr)
            {
                addLine(lines, position, math::Vec3(transform->matrix[3]), faint);
            }
        }
        return size;
    };
    const auto hinge = [&](scene::Entity entity, const math::Mat4& matrix, bool useLimits, float lower, float upper, math::Vec4 color,
                           float size) {
        const math::Vec3 position(matrix[3]);
        const auto [x, y, z] = axesOf(matrix);
        addLine(lines, position - z * size * 3.0f, position + z * size * 3.0f, color);
        const float radius = size * 4.0f;
        if (useLimits)
        {
            addArc(lines, position, x, y, radius, std::min(lower, upper), std::max(lower, upper), color);
            addLine(lines, position, position + (x * std::cos(lower) + y * std::sin(lower)) * radius, color);
            addLine(lines, position, position + (x * std::cos(upper) + y * std::sin(upper)) * radius, color);
        }
        else if (selection.contains(entity.index))
        {
            addCircle(lines, position, x, y, radius, color, 32);
        }
    };
    const auto slider = [&](const math::Mat4& matrix, bool useLimits, float lower, float upper, math::Vec4 color, float size) {
        const math::Vec3 position(matrix[3]);
        const auto [x, y, z] = axesOf(matrix);
        const float from = useLimits ? std::min(lower, upper) : -size * 6.0f;
        const float to = useLimits ? std::max(lower, upper) : size * 6.0f;
        addLine(lines, position + x * from, position + x * to, color);
        for (const float end : {from, to})
        {
            addLine(lines, position + x * end - y * size, position + x * end + y * size, color);
        }
    };
    const auto rod = [&](const math::Mat4& matrix, math::Vec3 anchor, math::Vec4 color, float size) {
        const math::Vec3 position(matrix[3]);
        const math::Vec3 end(matrix * math::Vec4(anchor, 1.0f));
        addLine(lines, position, end, color);
        addCircle(lines, end, math::Vec3{1.0f, 0.0f, 0.0f}, math::Vec3{0.0f, 1.0f, 0.0f}, size * 0.8f, color, 12);
    };
    const auto weld = [&](const math::Mat4& matrix, math::Vec4 color, float size) {
        const math::Vec3 position(matrix[3]);
        const std::array<math::Vec3, 4> corners{position + math::Vec3{-size, -size, 0.0f}, position + math::Vec3{size, -size, 0.0f},
                                                position + math::Vec3{size, size, 0.0f}, position + math::Vec3{-size, size, 0.0f}};
        addLoop(lines, corners, color);
    };

    const auto shown = [&](scene::Entity entity) { return !hidden.contains(entity.index); };
    for ([[maybe_unused]] auto [entity, transform, joint] : scene.view<scene::WorldTransform, scene::HingeJoint>())
    {
        if (shown(entity))
        {
            const math::Vec4 color = colorOf(entity, joint.broken);
            const float size = common(entity, transform.matrix, joint.bodyA, joint.bodyB, color);
            hinge(entity, transform.matrix, joint.useLimits, joint.lowerAngle, joint.upperAngle, color, size);
        }
    }
    for ([[maybe_unused]] auto [entity, transform, joint] : scene.view<scene::WorldTransform, scene::HingeJoint2D>())
    {
        if (shown(entity))
        {
            const math::Vec4 color = colorOf(entity, joint.broken);
            const float size = common(entity, transform.matrix, joint.bodyA, joint.bodyB, color);
            hinge(entity, transform.matrix, joint.useLimits, joint.lowerAngle, joint.upperAngle, color, size);
        }
    }
    for ([[maybe_unused]] auto [entity, transform, joint] : scene.view<scene::WorldTransform, scene::SliderJoint>())
    {
        if (shown(entity))
        {
            const math::Vec4 color = colorOf(entity, joint.broken);
            const float size = common(entity, transform.matrix, joint.bodyA, joint.bodyB, color);
            slider(transform.matrix, joint.useLimits, joint.lowerLimit, joint.upperLimit, color, size);
        }
    }
    for ([[maybe_unused]] auto [entity, transform, joint] : scene.view<scene::WorldTransform, scene::SliderJoint2D>())
    {
        if (shown(entity))
        {
            const math::Vec4 color = colorOf(entity, joint.broken);
            const float size = common(entity, transform.matrix, joint.bodyA, joint.bodyB, color);
            slider(transform.matrix, joint.useLimits, joint.lowerLimit, joint.upperLimit, color, size);
        }
    }
    for ([[maybe_unused]] auto [entity, transform, joint] : scene.view<scene::WorldTransform, scene::DistanceJoint>())
    {
        if (shown(entity))
        {
            const math::Vec4 color = colorOf(entity, joint.broken);
            rod(transform.matrix, joint.anchor, color, common(entity, transform.matrix, joint.bodyA, joint.bodyB, color));
        }
    }
    for ([[maybe_unused]] auto [entity, transform, joint] : scene.view<scene::WorldTransform, scene::DistanceJoint2D>())
    {
        if (shown(entity))
        {
            const math::Vec4 color = colorOf(entity, joint.broken);
            rod(transform.matrix, math::Vec3(joint.anchor, 0.0f), color, common(entity, transform.matrix, joint.bodyA, joint.bodyB, color));
        }
    }
    for ([[maybe_unused]] auto [entity, transform, joint] : scene.view<scene::WorldTransform, scene::FixedJoint>())
    {
        if (shown(entity))
        {
            const math::Vec4 color = colorOf(entity, joint.broken);
            weld(transform.matrix, color, common(entity, transform.matrix, joint.bodyA, joint.bodyB, color));
        }
    }
    for ([[maybe_unused]] auto [entity, transform, joint] : scene.view<scene::WorldTransform, scene::FixedJoint2D>())
    {
        if (shown(entity))
        {
            const math::Vec4 color = colorOf(entity, joint.broken);
            weld(transform.matrix, color, common(entity, transform.matrix, joint.bodyA, joint.bodyB, color));
        }
    }
}

// Speakers for sound sources, with the distances where a selected one starts to fade and stops
// fading; an ear for the listener.
void addAudioIcons(scene::Scene& scene, const ViewportView& view,
                   const std::unordered_set<std::uint32_t>& selected,
                   const std::unordered_set<std::uint32_t>& hidden,
                   std::vector<OverlayVertex>& lines, float iconSizeInPixels)
{
    const math::Vec3 right{view.view[0][0], view.view[1][0], view.view[2][0]};
    const math::Vec3 up{view.view[0][1], view.view[1][1], view.view[2][1]};
    constexpr float halfPi = twoPi * 0.25f;

    for ([[maybe_unused]] auto [entity, transform, source] : scene.view<scene::WorldTransform, scene::AudioSource>())
    {
        if (hidden.contains(entity.index))
        {
            continue;
        }
        const math::Vec3 position(transform.matrix[3]);
        const float size = view.worldSize(position, iconSizeInPixels);
        const math::Vec4 color = selected.contains(entity.index) ? selectedIconColor : audioIconColor;
        // The body of the speaker, its cone, then two waves.
        const math::Vec3 back = position - right * size * 0.9f;
        const std::array<math::Vec3, 6> outline{
            back + up * size * 0.3f,
            back + right * size * 0.4f + up * size * 0.3f,
            back + right * size * 0.9f + up * size * 0.7f,
            back + right * size * 0.9f - up * size * 0.7f,
            back + right * size * 0.4f - up * size * 0.3f,
            back - up * size * 0.3f,
        };
        for (std::size_t corner = 0; corner < outline.size(); ++corner)
        {
            addLine(lines, outline[corner], outline[(corner + 1) % outline.size()], color);
        }
        addLine(lines, outline[1], outline[4], color);
        addArc(lines, position, right, up, size * 0.4f, -halfPi * 0.55f, halfPi * 0.55f, color, 8);
        addArc(lines, position, right, up, size * 0.85f, -halfPi * 0.6f, halfPi * 0.6f, color, 10);

        if (selected.contains(entity.index) && source.spatial)
        {
            const math::Vec3 x{1.0f, 0.0f, 0.0f};
            const math::Vec3 y{0.0f, 1.0f, 0.0f};
            const math::Vec3 z{0.0f, 0.0f, 1.0f};
            const math::Vec4 inner{audioIconColor.r, audioIconColor.g, audioIconColor.b, 0.8f};
            const math::Vec4 outer{audioIconColor.r, audioIconColor.g, audioIconColor.b, 0.35f};
            for (const auto& [radius, sphereColor] : {std::pair{source.minDistance, inner}, std::pair{source.maxDistance, outer}})
            {
                if (radius > 0.0f)
                {
                    addCircle(lines, position, x, y, radius, sphereColor, 64);
                    addCircle(lines, position, y, z, radius, sphereColor, 64);
                    addCircle(lines, position, z, x, radius, sphereColor, 64);
                }
            }
        }
    }

    for ([[maybe_unused]] auto [entity, transform, listener] : scene.view<scene::WorldTransform, scene::AudioListener>())
    {
        if (hidden.contains(entity.index))
        {
            continue;
        }
        const math::Vec3 position(transform.matrix[3]);
        const float size = view.worldSize(position, iconSizeInPixels);
        const math::Vec4 color = selected.contains(entity.index) ? selectedIconColor : audioIconColor;
        // The rim of an ear, running down to the lobe, and its inner fold.
        const math::Vec3 top = position + up * size * 0.25f;
        const float lobeAngle = -halfPi * 0.6f;
        addArc(lines, top, right, up, size * 0.6f, lobeAngle, halfPi * 2.0f, color, 16);
        addLine(lines, top + (right * std::cos(lobeAngle) + up * std::sin(lobeAngle)) * size * 0.6f,
                position - up * size * 0.8f, color);
        addArc(lines, top, right, up, size * 0.25f, 0.0f, halfPi * 2.0f, color, 10);
    }
}

// Indices of the entity and of its descendants.
void collectSubtree(const scene::Scene& scene, scene::Entity entity, std::unordered_set<std::uint32_t>& indices)
{
    indices.insert(entity.index);
    for (scene::Entity child = scene.firstChild(entity); child.isValid(); child = scene.nextSibling(child))
    {
        collectSubtree(scene, child, indices);
    }
}

} // namespace

void addEditorOverlay(ToolsState& state, scene::Scene& scene, render::RenderWorld& world)
{
    world.lineWidth = state.viewportSettings.lineWidth;
    world.sceneLineDepthPlane = state.camera.isTwoD() ? math::Vec4{0.0f, 0.0f, 1.0f, 0.0f}
                                                      : math::Vec4{0.0f, 1.0f, 0.0f, 0.0f};

    // The screen of the other kind shows nothing of the scene to draw over or to pick: the grid.
    if (screenContent(state.camera.isTwoD(), scene) != ScreenContent::Scene)
    {
        if (state.viewportSettings.showGrid)
        {
            addGrid(state, world.sceneLines);
        }
        state.pickQuery.reset();
        return;
    }
    const ViewportView view{
        .view = world.camera.view,
        .verticalFov = world.camera.verticalFov,
        .size = {static_cast<float>(std::max(world.viewport.width, 1u)), static_cast<float>(std::max(world.viewport.height, 1u))},
        .orthographic = world.camera.projection == render::Projection::Orthographic,
        .orthographicSize = world.camera.orthographicSize,
    };
    // The selected entities, those under them, and the entities hidden with their descendants.
    std::unordered_set<std::uint32_t> selected;
    std::unordered_set<std::uint32_t> selection;
    for (const core::Uuid uuid : state.selection.entities())
    {
        if (const scene::Entity entity = scene.findEntity(uuid); entity.isValid())
        {
            selected.insert(entity.index);
            collectSubtree(scene, entity, selection);
        }
    }
    std::unordered_set<std::uint32_t> hidden;
    for (const core::Uuid uuid : state.hiddenEntities)
    {
        if (const scene::Entity entity = scene.findEntity(uuid); entity.isValid())
        {
            collectSubtree(scene, entity, hidden);
        }
    }
    // What is hidden is neither drawn nor picked; the game still shows it when it runs, and so does
    // the scene beside it, which draws from the same lists.
    if (!hidden.empty() && state.playState == PlayState::Editing)
    {
        std::erase_if(world.sprites, [&hidden](const render::RenderSprite& sprite) {
            return sprite.objectId > 0 && hidden.contains(sprite.objectId - 1);
        });
        // The tiles of a hidden tilemap stay in the list, unused.
        std::erase_if(world.tilemaps, [&hidden](const render::RenderTilemap& tilemap) {
            return tilemap.objectId > 0 && hidden.contains(tilemap.objectId - 1);
        });
        std::erase_if(world.shapes, [&hidden](const render::RenderShape& shape) {
            return shape.objectId > 0 && hidden.contains(shape.objectId - 1);
        });
        std::erase_if(world.meshes, [&hidden](const render::MeshInstance& mesh) {
            return mesh.objectId > 0 && hidden.contains(mesh.objectId - 1);
        });
    }

    if (state.viewportSettings.showGrid)
    {
        addGrid(state, world.sceneLines);
    }
    if (state.viewportSettings.showIcons)
    {
        addIcons(scene, view, selected, hidden, world, state.viewportSettings);
        if (state.viewportSettings.showLights)
            addLights2D(scene, view, selected, hidden, world.overlayLines,
                        state.viewportSettings.iconSize * 0.5f);
        if (state.viewportSettings.showAudio)
            addAudioIcons(scene, view, selected, hidden, world.overlayLines,
                          state.viewportSettings.iconSize * 0.5f);
    }
    if (state.viewportSettings.showLights)
        addOccluders2D(scene, selection, hidden, world.overlayLines);
    if (state.viewportSettings.showPhysics)
    {
        addJoints(scene, view, selection, hidden, world.overlayLines,
                  state.viewportSettings.iconSize * 0.5f);
        addColliders(state, scene, selection, hidden, world.overlayLines);
    }
    if (state.viewportSettings.showNavigation)
        addNavigationLines(state, scene, selection, state.viewportSettings.showColliders,
                           world.overlayLines);
    addReflectionProbeLines(scene, selection, false, world.overlayLines);
    addIrradianceVolumeLines(scene, selection, world.overlayLines);
    addPostVolumeLines(scene, selection, world.overlayLines);
    addDecalLines(scene, selection, world.overlayLines);
    addPathOverlay(state, scene, selection, world.overlayLines);
    if (state.viewportSettings.showCameras)
    {
        addCameras2D(scene, view, selected, world.overlayLines);
        addIkBones(scene, selected, world.overlayLines);
    }
    addPointsOverlay(state, scene, view, world.overlayLines);
    addCsgLines(scene, selection, world.overlayLines);
    addGridMapOverlay(state, scene, world.overlayLines);
    addFogVolumeLines(scene, selection, world.overlayLines);

    // The selection is outlined, and so is the entity a dragged material would go to.
    const scene::Entity materialTarget = scene.findEntity(state.materialTarget);
    for (render::MeshInstance& mesh : world.meshes)
    {
        mesh.outlined = mesh.objectId > 0 && (selection.contains(mesh.objectId - 1) ||
                                              (materialTarget.isValid() && mesh.objectId - 1 == materialTarget.index));
    }
    for (render::RenderSprite& sprite : world.sprites)
    {
        sprite.outlined = sprite.objectId > 0 && selection.contains(sprite.objectId - 1);
    }
    for (render::RenderTilemap& tilemap : world.tilemaps)
    {
        tilemap.outlined = tilemap.objectId > 0 && selection.contains(tilemap.objectId - 1);
    }
    for (render::RenderShape& shape : world.shapes)
    {
        shape.outlined = shape.objectId > 0 && selection.contains(shape.objectId - 1);
    }

    // The gizmo sits on the active entity and moves the others with it.
    if (const scene::Entity active = scene.findEntity(state.selection.active()); active.isValid())
    {
        const bool painting = (state.tilePainter.tool != TileTool::None && scene.has<scene::Tilemap>(active)) ||
                              state.pointsEditor.tool != PointsTool::None;
        if (const scene::WorldTransform* const transform = scene.tryGet<scene::WorldTransform>(active);
            transform != nullptr && scene.has<scene::Transform>(active) && state.tool != EditorTool::Select && !painting)
        {
            GizmoGeometry geometry;
            applyGizmoSettings(state.gizmo, state.viewportSettings);
            state.gizmo.draw(view, transform->matrix, state.hoveredHandle, geometry);
            world.overlayTriangles.insert(world.overlayTriangles.end(), geometry.triangles.begin(), geometry.triangles.end());
            world.overlayLines.insert(world.overlayLines.end(), geometry.lines.begin(), geometry.lines.end());
        }
    }

    addTilePainterOverlay(state, scene, world);
    addTerrainPainterOverlay(state, scene, world);

    if (state.pickQuery)
    {
        const PickQuery query = *std::exchange(state.pickQuery, std::nullopt);
        const math::Vec2 min = math::max(math::min(query.min, query.max), math::Vec2{0.0f});
        const math::Vec2 max = math::max(query.min, query.max);
        if (max.x >= 0.0f && max.y >= 0.0f)
        {
            const std::uint64_t id = state.nextPickId++;
            world.pick = render::PickRequest{
                .x = static_cast<std::uint32_t>(min.x),
                .y = static_cast<std::uint32_t>(min.y),
                .id = id,
                .width = std::max(1u, static_cast<std::uint32_t>(max.x - min.x)),
                .height = std::max(1u, static_cast<std::uint32_t>(max.y - min.y)),
            };
            state.awaitedPick = id;
            state.awaitedQuery = query;
        }
    }
}

} // namespace devex::tools::detail
