#include "../physics/PhysicsScene.hpp"

#include <devex/physics2d/Physics2DWorld.hpp>

#include <devex/core/Hash.hpp>
#include <devex/core/Log.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/JointComponents.hpp>
#include <devex/scene/Physics2DComponents.hpp>
#include <devex/scene/Scene.hpp>
#include <devex/scene/TilemapComponents.hpp>

#include <box2d/box2d.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <format>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace devex::physics2d {
namespace {

using physics::detail::bodyOwner;
using physics::detail::Signature;
using physics::detail::updateDescendants;
using physics::detail::worldMatrixOf;

using scene::BodyType;
using scene::Entity;

// Distances and angles below which a pose written by the simulation counts as unchanged.
constexpr float positionTolerance = 1e-4f;
constexpr float angleTolerance = 1e-4f;
// How thick the one-way ledge of a top tile is, in cells.
constexpr float ledgeThickness = 0.1f;
// The skin a character keeps from what it touches, and how far below its feet it looks for ground.
constexpr float groundProbe = 0.05f;
// How far beside a corner under a character the top it stands on is looked for.
constexpr float cornerReach = 0.02f;
// How deep Box2D lets shapes overlap, in meters: its linear slop.
constexpr float linearSlop = 0.005f;
constexpr int moverIterations = 5;

// Category bits of shapes: the 16 collision layers of the project for solid shapes and characters,
// then one bit for one-way ledges and one for triggers, which solid shapes list in their masks: a
// ledge holds up bodies but not characters, which the mover lands on it itself, and triggers detect
// what they overlap without blocking it.
constexpr std::uint64_t oneWayBit = 1ull << 16;
constexpr std::uint64_t triggerBit = 1ull << 18;

// The user data of shapes: flags, then the collision layer from the ninth bit.
constexpr std::uintptr_t triggerFlag = 1;
constexpr std::uintptr_t oneWayFlag = 2;
constexpr int layerShift = 8;

// ---- Conversions -------------------------------------------------------------------------------

[[nodiscard]] b2Vec2 toBox(math::Vec2 value) noexcept
{
    return {value.x, value.y};
}

[[nodiscard]] math::Vec2 fromBox(b2Vec2 value) noexcept
{
    return {value.x, value.y};
}

[[nodiscard]] Entity entityOf(std::uint64_t key) noexcept
{
    Entity entity;
    entity.index = static_cast<std::uint32_t>(key);
    entity.generation = static_cast<std::uint32_t>(key >> 32);
    return entity;
}

[[nodiscard]] std::uintptr_t flagsOf(b2ShapeId shape) noexcept
{
    return reinterpret_cast<std::uintptr_t>(b2Shape_GetUserData(shape));
}

[[nodiscard]] void* userDataOf(std::uint32_t layer, bool trigger, bool oneWay) noexcept
{
    return reinterpret_cast<void*>(static_cast<std::uintptr_t>(layer) << layerShift | (trigger ? triggerFlag : 0) |
                                   (oneWay ? oneWayFlag : 0));
}

[[nodiscard]] bool inLayers(b2ShapeId shape, std::uint16_t layers) noexcept
{
    return (layers >> (flagsOf(shape) >> layerShift) & 1u) != 0;
}

// Where a mover touches a shape: Box2D gives the point in the frame of the shape's body.
[[nodiscard]] math::Vec2 contactPoint(b2ShapeId shape, const b2PlaneResult& result) noexcept
{
    return fromBox(b2Body_GetWorldPoint(b2Shape_GetBody(shape), result.point));
}

// A body points at the owner its record keeps: an entity is 64 bits, more than a pointer holds in WebAssembly. The body
// of the world, which has no record, belongs to no entity.
[[nodiscard]] Entity ownerOf(b2ShapeId shape) noexcept
{
    const auto* const owner = static_cast<const Entity*>(b2Body_GetUserData(b2Shape_GetBody(shape)));
    return owner != nullptr ? *owner : entityOf(0);
}

// The angle around Z of a world matrix: where its X axis points.
[[nodiscard]] float angleOf(const math::Mat4& matrix) noexcept
{
    return std::atan2(matrix[0][1], matrix[0][0]);
}

[[nodiscard]] float angleDifference(float first, float second) noexcept
{
    return std::abs(std::remainder(first - second, 2.0f * 3.14159265358979f));
}

// The frame of a body: its position in XY and its angle around Z, without scale.
[[nodiscard]] math::Mat4 frameOf(math::Vec2 position, float angle) noexcept
{
    return math::translate(math::Mat4{1.0f}, math::Vec3{position, 0.0f}) *
           math::mat4_cast(math::angleAxis(angle, math::Vec3{0.0f, 0.0f, 1.0f}));
}

// Places an entity in the plane, keeping its Z, its scale and the turns it has around other axes
// than Z, by changing its Transform relative to its parent and its world transform.
void setWorldPose(scene::Scene& scene, Entity entity, math::Vec2 position, std::optional<float> angle)
{
    scene::Transform* const local = scene.tryGet<scene::Transform>(entity);
    if (local == nullptr)
    {
        return;
    }
    scene::WorldTransform* const world = scene.tryGet<scene::WorldTransform>(entity);
    const math::Trs current = math::decomposeTrs(world != nullptr ? world->matrix : math::Mat4{1.0f});
    math::Quat rotation = current.rotation;
    if (angle)
    {
        const float turn = *angle - angleOf(world != nullptr ? world->matrix : math::Mat4{1.0f});
        rotation = math::normalize(math::angleAxis(turn, math::Vec3{0.0f, 0.0f, 1.0f}) * rotation);
    }
    const math::Mat4 target = math::composeTrs({math::Vec3{position, current.translation.z}, rotation, current.scale});
    physics::detail::applyWorldPose(scene, entity, target, angle.has_value());
}

// ---- Descriptions of bodies --------------------------------------------------------------------

enum class ShapeKind : std::uint8_t
{
    Polygon,
    Circle,
    Capsule,
};

// One shape of a body, already placed in the frame of the body: the points of a polygon, the two
// centers of a capsule, or the center of a circle, with the radius of the last two.
struct ShapePart
{
    ShapeKind kind = ShapeKind::Polygon;
    std::vector<math::Vec2> points;
    float radius = 0.0f;
    bool trigger = false;
    bool oneWay = false;
    Entity entity;
};

// The shapes of a part of a tilemap, shared from a step to the next, and what places them in the frame of the body.
struct TilePart
{
    Entity entity;
    bool trigger = false;
    math::Mat4 toBody{1.0f};
    std::shared_ptr<const std::vector<TilePolygon>> solids;
    // Another one when anything of it changes.
    std::uint64_t key = 0;
};

struct BodyDescription
{
    Entity owner;
    bool hasRigidBody = false;
    scene::RigidBody2D rigidBody;
    std::vector<ShapePart> parts;
    std::vector<TilePart> tiles;
    math::Vec2 position{0.0f};
    float angle = 0.0f;
    std::uint64_t signature = 0;
};

[[nodiscard]] std::uint64_t signatureOf(const BodyDescription& description) noexcept
{
    Signature signature;
    const scene::RigidBody2D& body = description.rigidBody;
    signature.add(description.hasRigidBody);
    signature.add(body.type);
    signature.add(body.mass);
    signature.add(body.friction);
    signature.add(body.restitution);
    signature.add(body.linearDamping);
    signature.add(body.angularDamping);
    signature.add(body.gravityScale);
    signature.add(body.layer);
    signature.add(body.fixedRotation);
    signature.add(body.continuousCollision);
    for (const ShapePart& part : description.parts)
    {
        signature.add(part.kind);
        signature.add(part.trigger);
        signature.add(part.oneWay);
        signature.addPlacement(part.radius);
        for (const math::Vec2 point : part.points)
        {
            signature.addPlacement(point.x);
            signature.addPlacement(point.y);
        }
    }
    // The tiles of a dynamic body make its mass; those of the others come and go without it.
    if (description.hasRigidBody && body.type == BodyType::Dynamic)
    {
        for (const TilePart& part : description.tiles)
        {
            signature.add(part.key);
        }
    }
    return signature.value();
}

// A polygon of tiles placed in the frame of its body.
[[nodiscard]] ShapePart placed(const TilePart& part, const TilePolygon& polygon)
{
    ShapePart shape{.kind = ShapeKind::Polygon, .trigger = part.trigger, .oneWay = polygon.oneWay && !part.trigger, .entity = part.entity};
    shape.points.reserve(polygon.points.size());
    for (const math::Vec2 point : polygon.points)
    {
        shape.points.push_back(math::Vec2(part.toBody * math::Vec4(point, 0.0f, 1.0f)));
    }
    return shape;
}

[[nodiscard]] float areaOf(const ShapePart& part) noexcept
{
    switch (part.kind)
    {
    case ShapeKind::Circle:
        return 3.14159265f * part.radius * part.radius;
    case ShapeKind::Capsule: {
        const float length = part.points.size() == 2 ? math::length(part.points[1] - part.points[0]) : 0.0f;
        return 3.14159265f * part.radius * part.radius + 2.0f * part.radius * length;
    }
    case ShapeKind::Polygon:
        break;
    }
    float twice = 0.0f;
    for (std::size_t index = 0; index < part.points.size(); ++index)
    {
        const math::Vec2 a = part.points[index];
        const math::Vec2 b = part.points[(index + 1) % part.points.size()];
        twice += a.x * b.y - b.x * a.y;
    }
    return std::abs(twice) * 0.5f;
}

// ---- Records of simulated objects --------------------------------------------------------------

struct BodyRecord
{
    Entity owner;
    BodyType type = BodyType::Static;
    b2BodyId body = b2_nullBodyId;
    std::uint64_t signature = 0;
    // The pose and velocities last read from or written to the scene, to notice game code changing them.
    math::Vec2 position{0.0f};
    float angle = 0.0f;
    math::Vec2 linearVelocity{0.0f};
    float angularVelocity = 0.0f;
    // The pose of the previous step, for interpolation.
    math::Vec2 previousPosition{0.0f};
    float previousAngle = 0.0f;
    // The shapes of each part of its tilemaps, by its key.
    std::unordered_map<std::uint64_t, std::vector<b2ShapeId>> tiles;
    bool seen = false;
};

struct CharacterRecord
{
    Entity owner;
    // A kinematic capsule that follows the character, for what the character touches to feel it.
    b2BodyId body = b2_nullBodyId;
    std::uint64_t signature = 0;
    math::Vec2 position{0.0f};
    math::Vec2 previousPosition{0.0f};
    // What the character stands on, and its point under the feet at the end of the last move. Where that point has
    // gone since carries the character, whatever moved it: a body with its speed, or game code that moves a collider.
    b2BodyId groundBody = b2_nullBodyId;
    b2Vec2 groundAnchor{0.0f, 0.0f};
    math::Vec2 groundPoint{0.0f};
    bool seen = false;
};

enum class JointKind : std::uint8_t
{
    Hinge,
    Slider,
    Distance,
    Fixed,
};

// A joint of the scene, tying body A to body B or to the ground of the world.
struct JointRecord
{
    Entity owner;
    // The entities of its bodies; B is invalid for the world.
    Entity entityA;
    Entity entityB;
    JointKind kind = JointKind::Hinge;
    // Null once broken, or once Box2D destroyed it with one of its bodies.
    b2JointId joint = b2_nullJointId;
    float breakForce = 0.0f;
    float breakTorque = 0.0f;
    std::uint64_t signature = 0;
    bool broken = false;
    bool seen = false;
};

// What a joint asks of the bodies, read from its component: its frame in the plane, and the settings
// of its kind.
struct JointDescription
{
    JointKind kind = JointKind::Hinge;
    math::Vec2 position{0.0f};
    math::Vec2 axis{1.0f, 0.0f};
    math::Vec2 anchor{0.0f};
    const scene::EntityRef* bodyA = nullptr;
    const scene::EntityRef* bodyB = nullptr;
    bool collideConnected = false;
    bool useLimits = false;
    float lower = 0.0f;
    float upper = 0.0f;
    bool useMotor = false;
    float motorSpeed = 0.0f;
    float motorLimit = 0.0f;
    float length = 0.0f;
    bool rope = false;
    float spring = 0.0f;
    float damping = 0.0f;
    float breakForce = 0.0f;
    float breakTorque = 0.0f;
    bool* broken = nullptr;
};

// The shapes of a tilemap collider, part by part, each kept while its cells and the tileset stay the same.
struct TileCache
{
    struct Part
    {
        std::uint64_t key = 0;
        std::shared_ptr<const std::vector<TilePolygon>> solids;
        bool seen = false;
    };
    // By their place, in parts.
    std::map<std::pair<std::int32_t, std::int32_t>, Part> parts;
    // Keep the identity alive until the cache is refreshed, including across asset reloads.
    std::shared_ptr<const asset::TilesetData> tileset;
};

// ---- The character mover -----------------------------------------------------------------------

// What a character accepts to touch: never its own body nor triggers; a one-way ledge only from
// above, when the feet were over it as the move began.
struct MoverFilter
{
    b2BodyId self = b2_nullBodyId;
    b2QueryFilter solids{};
    b2QueryFilter ledges{};
    float feet = 0.0f;
    float walkable = 0.7f;

    [[nodiscard]] bool accepts(b2ShapeId shape, math::Vec2 normal, math::Vec2 point, math::Vec2 motion) const noexcept
    {
        if (B2_ID_EQUALS(b2Shape_GetBody(shape), self))
        {
            return false;
        }
        const std::uintptr_t flags = flagsOf(shape);
        if ((flags & triggerFlag) != 0)
        {
            return false;
        }
        if ((flags & oneWayFlag) != 0)
        {
            return normal.y >= walkable && feet >= point.y - 0.02f && math::dot(motion, normal) <= 0.0f;
        }
        return true;
    }
};

struct PlaneGathering
{
    const MoverFilter* filter = nullptr;
    math::Vec2 motion{0.0f};
    std::vector<b2CollisionPlane>* planes = nullptr;
    // The shapes of dynamic bodies the character ran into, which it pushes.
    std::vector<std::pair<b2ShapeId, math::Vec2>>* pushed = nullptr;
};

bool gatherPlane(b2ShapeId shape, const b2PlaneResult* result, void* context)
{
    auto& gathering = *static_cast<PlaneGathering*>(context);
    if (!result->hit || !gathering.filter->accepts(shape, fromBox(result->plane.normal), contactPoint(shape, *result), gathering.motion))
    {
        return true;
    }
    gathering.planes->push_back({result->plane, FLT_MAX, 0.0f, true});
    if (gathering.pushed != nullptr && b2Body_GetType(b2Shape_GetBody(shape)) == b2_dynamicBody)
    {
        gathering.pushed->emplace_back(shape, fromBox(result->plane.normal));
    }
    return true;
}

struct SweepResult
{
    const MoverFilter* filter = nullptr;
    math::Vec2 motion{0.0f};
    float fraction = 1.0f;
};

float sweepHit(b2ShapeId shape, b2Vec2 point, b2Vec2 normal, float fraction, void* context)
{
    auto& sweep = *static_cast<SweepResult*>(context);
    // A ledge touched from the start gives neither normal nor point on its top: it stops the fall
    // of feet standing on its top, and lets through feet inside it.
    const bool accepted = fraction > 0.0f ? sweep.filter->accepts(shape, fromBox(normal), fromBox(point), sweep.motion)
                                          : sweep.filter->accepts(shape, math::Vec2{0.0f, 1.0f},
                                                                  math::Vec2{point.x, b2Shape_GetAABB(shape).upperBound.y},
                                                                  sweep.motion);
    if (!accepted)
    {
        return -1.0f;
    }
    sweep.fraction = std::min(sweep.fraction, fraction);
    return fraction;
}

// One-way ledges hold up what lands on them from above: a dynamic body touches them only while the
// normal from the ledge points up at it, and while it is not already deep inside.
bool preSolve(b2ShapeId shapeA, b2ShapeId shapeB, b2Manifold* manifold, void* /*context*/)
{
    const bool ledgeA = (flagsOf(shapeA) & oneWayFlag) != 0;
    const bool ledgeB = (flagsOf(shapeB) & oneWayFlag) != 0;
    if (!ledgeA && !ledgeB)
    {
        return true;
    }
    // The normal points from A to B.
    const float up = ledgeA ? manifold->normal.y : -manifold->normal.y;
    if (up < 0.7f)
    {
        return false;
    }
    float separation = FLT_MAX;
    for (int point = 0; point < manifold->pointCount; ++point)
    {
        separation = std::min(separation, manifold->points[point].separation);
    }
    return separation > -0.05f;
}

} // namespace

std::vector<TileRectangle> tileRectangles(const scene::TileGrid& grid,
                                          const std::function<asset::TileCollision(std::uint32_t tile)>& collisionOf)
{
    // Rows of cells, bottom to top, each from left to right.
    std::map<std::pair<std::int32_t, std::int32_t>, asset::TileCollision> cells;
    for (const scene::TileCell& cell : grid.cells())
    {
        const asset::TileCollision collision = collisionOf(scene::tileIdOf(cell.value));
        if (collision == asset::TileCollision::Full || collision == asset::TileCollision::Top)
        {
            cells[{cell.cell.y, cell.cell.x}] = collision;
        }
    }
    std::vector<TileRectangle> rectangles;
    // Full rectangles still growing upwards, by their columns.
    std::map<std::pair<std::int32_t, std::int32_t>, TileRectangle> open;
    std::int32_t row = std::numeric_limits<std::int32_t>::min();
    const auto closeBelow = [&](std::int32_t current) {
        for (auto rectangle = open.begin(); rectangle != open.end();)
        {
            if (rectangle->second.cell.y + rectangle->second.size.y < current)
            {
                rectangles.push_back(rectangle->second);
                rectangle = open.erase(rectangle);
            }
            else
            {
                ++rectangle;
            }
        }
    };
    for (auto cell = cells.begin(); cell != cells.end();)
    {
        const std::int32_t y = cell->first.first;
        if (y != row)
        {
            closeBelow(y);
            row = y;
        }
        // A run of the same collision along the row.
        const std::int32_t first = cell->first.second;
        const asset::TileCollision collision = cell->second;
        std::int32_t last = first;
        auto next = std::next(cell);
        while (next != cells.end() && next->first.first == y && next->first.second == last + 1 && next->second == collision)
        {
            last = next->first.second;
            ++next;
        }
        cell = next;
        if (collision == asset::TileCollision::Top)
        {
            rectangles.push_back({.cell = {first, y}, .size = {last - first + 1, 1}, .oneWay = true});
            continue;
        }
        const auto growing = open.find({first, last});
        if (growing != open.end() && growing->second.cell.y + growing->second.size.y == y)
        {
            ++growing->second.size.y;
            continue;
        }
        if (growing != open.end())
        {
            rectangles.push_back(growing->second);
            open.erase(growing);
        }
        open[{first, last}] = {.cell = {first, y}, .size = {last - first + 1, 1}};
    }
    for (const auto& [columns, rectangle] : open)
    {
        rectangles.push_back(rectangle);
    }
    return rectangles;
}

std::vector<TilePolygon> tilePolygons(const scene::TileGrid& grid,
                                      const asset::TilesetData& tileset)
{
    std::unordered_map<std::uint32_t, const asset::TileData*> tiles;
    for (const auto& tile : tileset.tiles)
        if (tile.collision == asset::TileCollision::Polygon)
            tiles.emplace(tile.id, &tile);
    std::unordered_map<std::uint32_t, std::vector<std::vector<math::Vec2>>> pieces;
    std::vector<TilePolygon> polygons;
    for (const auto& cell : grid.cells())
    {
        const auto tile = tiles.find(scene::tileIdOf(cell.value));
        if (tile == tiles.end())
            continue;
        auto found = pieces.find(tile->first);
        if (found == pieces.end())
        {
            auto shape = asset::decomposeTileCollision(tile->second->collisionPoints);
            found = pieces
                        .emplace(tile->first,
                                 shape ? std::move(*shape) : std::vector<std::vector<math::Vec2>>{})
                        .first;
        }
        for (const auto& piece : found->second)
        {
            TilePolygon polygon{.oneWay = tile->second->collisionOneWay};
            // The outline is drawn in the box of the cell, whatever its shape.
            const math::Vec2 middle = tileset.grid.middleOf(cell.cell);
            for (const auto point : piece)
            {
                polygon.points.push_back(middle + scene::turnedPoint(cell.value, point - 0.5f));
            }
            polygons.push_back(std::move(polygon));
        }
    }
    return polygons;
}

std::vector<TilePolygon> tileSolids(const scene::TileGrid& grid, const asset::TilesetData& tileset, bool outlines)
{
    using asset::TileCollision;
    const asset::TileGridShape& shape = tileset.grid;
    const bool straight = shape.shape == asset::TileShape::Square || (shape.shape == asset::TileShape::HalfOffset && shape.axis == asset::TileAxis::Horizontal);
    std::unordered_map<std::uint32_t, TileCollision> collisions;
    for (const asset::TileData& tile : tileset.tiles)
    {
        // Ledges only where cells have a top side that goes on from one to the next.
        collisions.emplace(tile.id, tile.collision == TileCollision::Top && !straight ? TileCollision::Full : tile.collision);
    }
    const auto collisionOf = [&collisions](std::uint32_t id) {
        const auto found = collisions.find(id);
        return found != collisions.end() ? found->second : TileCollision::None;
    };
    std::vector<TilePolygon> solids = outlines ? tilePolygons(grid, tileset) : std::vector<TilePolygon>{};
    const auto addBox = [&solids](math::Vec2 low, math::Vec2 high, bool ledge) {
        low.y = ledge ? high.y - ledgeThickness : low.y;
        solids.push_back({.points = {low, {high.x, low.y}, high, {low.x, high.y}}, .oneWay = ledge});
    };
    switch (shape.shape)
    {
    case asset::TileShape::Square:
        for (const TileRectangle& rectangle : tileRectangles(grid, collisionOf))
        {
            addBox(math::Vec2(rectangle.cell), math::Vec2(rectangle.cell + rectangle.size), rectangle.oneWay);
        }
        break;
    case asset::TileShape::Isometric:
    {
        // Along the two sides of the diamonds, they are squares, which merge as squares do.
        const bool staggered = shape.layout == asset::TileLayout::Staggered;
        scene::TileGrid diamonds;
        for (const scene::TileCell& cell : grid.cells())
        {
            const std::int32_t shifted = cell.cell.y & 1;
            const std::int32_t half = (cell.cell.y - shifted) / 2;
            diamonds.set(staggered ? math::IVec2{cell.cell.x + half + shifted, half - cell.cell.x} : cell.cell, cell.value);
        }
        const float aside = staggered ? 0.5f : 0.0f;
        const auto corner = [aside](math::IVec2 at) {
            return math::Vec2{static_cast<float>(at.x - at.y) * 0.5f + aside, static_cast<float>(at.x + at.y) * 0.5f};
        };
        for (const TileRectangle& block : tileRectangles(diamonds, collisionOf))
        {
            const math::IVec2 high = block.cell + block.size;
            solids.push_back({.points = {corner(block.cell), corner({high.x, block.cell.y}), corner(high), corner({block.cell.x, high.y})}});
        }
        break;
    }
    case asset::TileShape::HalfOffset:
    {
        // Runs along the shifted lines.
        const bool rows = shape.axis == asset::TileAxis::Horizontal;
        std::map<std::pair<std::int32_t, std::int32_t>, TileCollision> cells;
        for (const scene::TileCell& cell : grid.cells())
        {
            const TileCollision collision = collisionOf(scene::tileIdOf(cell.value));
            if (collision == TileCollision::Full || collision == TileCollision::Top)
            {
                cells[rows ? std::pair(cell.cell.y, cell.cell.x) : std::pair(cell.cell.x, cell.cell.y)] = collision;
            }
        }
        for (auto cell = cells.begin(); cell != cells.end();)
        {
            const auto [line, first] = cell->first;
            const TileCollision collision = cell->second;
            std::int32_t last = first;
            for (++cell; cell != cells.end() && cell->first == std::pair(line, last + 1) && cell->second == collision; ++cell)
            {
                ++last;
            }
            const math::Vec2 low = shape.middleOf(rows ? math::IVec2{first, line} : math::IVec2{line, first}) - 0.5f;
            const auto length = static_cast<float>(last - first + 1);
            addBox(low, low + (rows ? math::Vec2{length, 1.0f} : math::Vec2{1.0f, length}), collision == TileCollision::Top);
        }
        break;
    }
    case asset::TileShape::Hexagon:
    {
        const std::vector<math::Vec2> outline = shape.outline();
        for (const scene::TileCell& cell : grid.cells())
        {
            if (collisionOf(scene::tileIdOf(cell.value)) != TileCollision::Full)
            {
                continue;
            }
            TilePolygon& polygon = solids.emplace_back();
            for (const math::Vec2 corner : outline)
            {
                polygon.points.push_back(shape.middleOf(cell.cell) + corner);
            }
        }
        break;
    }
    }
    return solids;
}

struct Physics2DWorld::Implementation
{
    explicit Implementation(Physics2DWorldConfig worldConfig)
        : config(std::move(worldConfig))
    {
        b2WorldDef definition = b2DefaultWorldDef();
        definition.gravity = b2Vec2{config.settings.gravity2d.x, config.settings.gravity2d.y};
        world = b2CreateWorld(&definition);
        b2World_SetPreSolveCallback(world, &preSolve, nullptr);
    }

    ~Implementation()
    {
        b2DestroyWorld(world);
    }

    Implementation(const Implementation&) = delete;
    Implementation& operator=(const Implementation&) = delete;

    Physics2DWorldConfig config;
    b2WorldId world = b2_nullWorldId;
    std::unordered_map<std::uint64_t, BodyRecord> bodies;
    std::unordered_map<std::uint64_t, CharacterRecord> characters;
    // The joints, by the key of their entity and kind, the entities of those that broke since the
    // contacts were cleared, and the static body without shapes that joints tie to the world.
    std::unordered_map<std::uint64_t, JointRecord> joints;
    std::vector<JointBreak> brokenJoints;
    b2BodyId worldBody = b2_nullBodyId;
    std::unordered_map<std::uint64_t, TileCache> tileCaches;
    // The entity of each shape, by its stored id.
    std::unordered_map<std::uint64_t, Entity> shapeOwners;
    // The pairs of shapes touching, by their stored ids, and how many touch between two entities:
    // a contact begins with the first pair and ends with the last. The pairs of destroyed shapes end
    // with them, whenever Box2D reports it.
    std::map<std::pair<std::uint64_t, std::uint64_t>, Contact> touches;
    std::unordered_map<std::uint64_t, int> contactCounts;
    std::vector<Contact> contacts;
    std::unordered_set<std::uint64_t> warnings;
    const scene::Scene* simulatedScene = nullptr;

    void warnOnce(Entity entity, std::string_view problem, const std::string& message)
    {
        if (warnings.insert(scene::entityKey(entity) ^ core::hash64(problem)).second)
        {
            DEVEX_LOG_WARNING("{}", message);
        }
    }

    // The layers a layer collides with.
    [[nodiscard]] std::uint64_t collisionsOf(std::uint32_t layer) const noexcept
    {
        std::uint64_t mask = 0;
        for (std::uint32_t other = 0; other < asset::physicsLayerCount; ++other)
        {
            if (config.settings.collides(layer, other))
            {
                mask |= 1ull << other;
            }
        }
        return mask;
    }

    [[nodiscard]] static std::uint32_t clampLayer(std::uint32_t layer) noexcept
    {
        return std::min<std::uint32_t>(layer, asset::physicsLayerCount - 1);
    }

    [[nodiscard]] b2Filter filterOf(std::uint32_t layer, bool trigger, bool oneWay) const noexcept
    {
        b2Filter filter = b2DefaultFilter();
        filter.maskBits = collisionsOf(layer);
        if (trigger)
        {
            filter.categoryBits = triggerBit;
        }
        else if (oneWay)
        {
            filter.categoryBits = oneWayBit;
        }
        else
        {
            filter.categoryBits = 1ull << layer;
            filter.maskBits |= oneWayBit | triggerBit;
        }
        return filter;
    }

    // What a character of a layer moves against: the solid shapes and the other characters of the
    // layers it collides with, or the ledges of these layers.
    [[nodiscard]] b2QueryFilter moverFilterOf(std::uint32_t layer, bool ledges) const noexcept
    {
        return b2QueryFilter{.categoryBits = 1ull << layer, .maskBits = ledges ? oneWayBit : collisionsOf(layer)};
    }

    // Queries of game code see every shape, then keep those of their layers.
    static constexpr b2QueryFilter everything{.categoryBits = ~0ull, .maskBits = ~0ull};

    void clear()
    {
        for (auto& [key, record] : bodies)
        {
            b2DestroyBody(record.body);
        }
        for (auto& [key, record] : characters)
        {
            b2DestroyBody(record.body);
        }
        bodies.clear();
        characters.clear();
        // Their joints went with the bodies.
        joints.clear();
        brokenJoints.clear();
        if (b2Body_IsValid(worldBody))
        {
            b2DestroyBody(worldBody);
        }
        worldBody = b2_nullBodyId;
        tileCaches.clear();
        shapeOwners.clear();
        touches.clear();
        contactCounts.clear();
        contacts.clear();
    }

    // Destroys a body; what its shapes touched stops touching them.
    void destroyBody(b2BodyId body)
    {
        std::vector<b2ShapeId> shapes(static_cast<std::size_t>(b2Body_GetShapeCount(body)));
        shapes.resize(static_cast<std::size_t>(b2Body_GetShapes(body, shapes.data(), static_cast<int>(shapes.size()))));
        retire(shapes);
        b2DestroyBody(body);
    }

    // Forgets shapes about to be destroyed: what they touched stops touching them.
    void retire(std::span<const b2ShapeId> shapes)
    {
        std::unordered_set<std::uint64_t> retired;
        for (const b2ShapeId shape : shapes)
        {
            retired.insert(b2StoreShapeId(shape));
            shapeOwners.erase(b2StoreShapeId(shape));
        }
        for (auto touch = touches.begin(); touch != touches.end();)
        {
            if (retired.contains(touch->first.first) || retired.contains(touch->first.second))
            {
                release(touch->second);
                touch = touches.erase(touch);
            }
            else
            {
                ++touch;
            }
        }
    }

    // ---- Descriptions from the scene ----

    // The body a collider belongs to, and what brings the points of the collider into its frame.
    [[nodiscard]] std::pair<BodyDescription*, math::Mat4> describedBody(scene::Scene& scene,
                                                                        std::unordered_map<std::uint64_t, BodyDescription>& descriptions, Entity entity)
    {
        const Entity owner = bodyOwner<scene::RigidBody2D>(scene, entity);
        BodyDescription& description = descriptions[scene::entityKey(owner)];
        if (!description.owner.isValid())
        {
            description.owner = owner;
            if (const scene::RigidBody2D* const rigidBody = scene.tryGet<scene::RigidBody2D>(owner))
            {
                description.hasRigidBody = true;
                description.rigidBody = *rigidBody;
            }
            const math::Mat4 ownerWorld = worldMatrixOf(scene, owner);
            description.position = math::Vec2(ownerWorld[3]);
            description.angle = angleOf(ownerWorld);
        }
        return {&description, math::inverse(frameOf(description.position, description.angle)) * worldMatrixOf(scene, entity)};
    }

    // Adds a collider to the body of its owner, its points brought into the frame of that body.
    void describeCollider(scene::Scene& scene, std::unordered_map<std::uint64_t, BodyDescription>& descriptions, Entity entity,
                          ShapePart part)
    {
        if (scene.has<scene::CharacterController2D>(entity))
        {
            return;
        }
        const auto [description, toBody] = describedBody(scene, descriptions, entity);
        for (math::Vec2& point : part.points)
        {
            point = math::Vec2(toBody * math::Vec4(point, 0.0f, 1.0f));
        }
        // Circles and capsules stay round: their radius follows the larger scale of the plane.
        const float scale = std::max(math::length(math::Vec2(toBody[0])), math::length(math::Vec2(toBody[1])));
        part.radius *= scale;
        part.entity = entity;
        description->parts.push_back(std::move(part));
    }

    // Finds the shapes of the parts of a tilemap whose cells changed since the last step.
    [[nodiscard]] const TileCache& tileGeometryOf(Entity entity, const scene::Tilemap& tilemap)
    {
        const std::shared_ptr<const asset::TilesetData> tileset =
            config.tilesets && tilemap.tileset.isValid() ? config.tilesets(tilemap.tileset) : nullptr;
        TileCache& cache = tileCaches[scene::entityKey(entity)];
        if (cache.tileset != tileset)
        {
            cache.parts.clear();
            cache.tileset = tileset;
        }
        constexpr std::int32_t blocks = tileColliderPart / scene::TileGrid::blockSize;
        const auto partOf = [](std::int32_t block) { return block >= 0 ? block / blocks : -((-block + blocks - 1) / blocks); };
        std::map<std::pair<std::int32_t, std::int32_t>, std::pair<Signature, std::vector<const std::string*>>> parts;
        for (const std::string& block : tilemap.blocks)
        {
            if (const std::optional<math::IVec2> at = scene::blockPlace(block); at && tileset != nullptr)
            {
                auto& [key, texts] = parts[{partOf(at->y), partOf(at->x)}];
                key.add(core::hash64(block));
                texts.push_back(&block);
            }
        }
        for (auto& [place, part] : cache.parts)
        {
            part.seen = false;
        }
        for (const auto& [place, made] : parts)
        {
            TileCache::Part& part = cache.parts[place];
            part.seen = true;
            if (part.solids != nullptr && part.key == made.first.value())
            {
                continue;
            }
            part.key = made.first.value();
            scene::TileGrid grid;
            for (const std::string* const block : made.second)
            {
                for (const scene::TileCell& cell : scene::blockCells(*block))
                {
                    grid.set(cell.cell, cell.value);
                }
            }
            part.solids = std::make_shared<const std::vector<TilePolygon>>(tileSolids(grid, *tileset));
        }
        std::erase_if(cache.parts, [](const auto& part) { return !part.second.seen; });
        return cache;
    }

    [[nodiscard]] std::unordered_map<std::uint64_t, BodyDescription> describeBodies(scene::Scene& scene)
    {
        std::unordered_map<std::uint64_t, BodyDescription> descriptions;
        const auto box = [](math::Vec2 low, math::Vec2 high) {
            return std::vector<math::Vec2>{low, {high.x, low.y}, high, {low.x, high.y}};
        };
        for ([[maybe_unused]] auto [entity, collider] : scene.view<scene::BoxCollider2D>())
        {
            const math::Vec2 half = math::abs(collider.size) * 0.5f;
            describeCollider(scene, descriptions, entity,
                             {.kind = ShapeKind::Polygon,
                              .points = box(collider.center - half, collider.center + half),
                              .trigger = collider.trigger,
                              .oneWay = collider.oneWay});
        }
        for ([[maybe_unused]] auto [entity, collider] : scene.view<scene::CircleCollider2D>())
        {
            describeCollider(scene, descriptions, entity,
                             {.kind = ShapeKind::Circle, .points = {collider.center}, .radius = collider.radius,
                              .trigger = collider.trigger});
        }
        for ([[maybe_unused]] auto [entity, collider] : scene.view<scene::CapsuleCollider2D>())
        {
            const float radius = std::max(collider.radius, 0.001f);
            const float reach = std::max(collider.height * 0.5f - radius, 0.0005f);
            describeCollider(scene, descriptions, entity,
                             {.kind = ShapeKind::Capsule,
                              .points = {collider.center - math::Vec2{0.0f, reach}, collider.center + math::Vec2{0.0f, reach}},
                              .radius = radius,
                              .trigger = collider.trigger});
        }
        for ([[maybe_unused]] auto [entity, collider] : scene.view<scene::PolygonCollider2D>())
        {
            if (collider.points.size() < 3)
            {
                warnOnce(entity, "few points", std::format("the polygon collider of '{}' needs three points", scene.name(entity)));
                continue;
            }
            describeCollider(scene, descriptions, entity,
                             {.kind = ShapeKind::Polygon, .points = collider.points, .trigger = collider.trigger,
                              .oneWay = collider.oneWay});
        }
        for ([[maybe_unused]] auto [entity, collider] : scene.view<scene::TilemapCollider2D>())
        {
            const scene::Tilemap* const tilemap = scene.tryGet<scene::Tilemap>(entity);
            if (tilemap == nullptr)
            {
                warnOnce(entity, "no tilemap", std::format("the tilemap collider of '{}' has no Tilemap", scene.name(entity)));
                continue;
            }
            const TileCache& geometry = tileGeometryOf(entity, *tilemap);
            if (scene.has<scene::CharacterController2D>(entity) ||
                std::ranges::all_of(geometry.parts, [](const auto& part) { return part.second.solids->empty(); }))
            {
                continue;
            }
            const auto [description, toBody] = describedBody(scene, descriptions, entity);
            const math::Mat4 cells = toBody * math::scale(math::Mat4{1.0f}, math::Vec3{tilemap->cellSize, 1.0f});
            Signature placement;
            placement.add(scene::entityKey(entity));
            placement.add(collider.trigger);
            placement.add(reinterpret_cast<std::uintptr_t>(geometry.tileset.get()));
            for (const int column : {0, 1, 3})
            {
                placement.addPlacement(cells[column].x);
                placement.addPlacement(cells[column].y);
            }
            for (const auto& [place, part] : geometry.parts)
            {
                if (part.solids->empty())
                {
                    continue;
                }
                Signature key = placement;
                key.add(place.first);
                key.add(place.second);
                key.add(part.key);
                description->tiles.push_back(
                    {.entity = entity, .trigger = collider.trigger, .toBody = cells, .solids = part.solids, .key = key.value()});
            }
        }
        for ([[maybe_unused]] auto [entity, rigidBody] : scene.view<scene::RigidBody2D>())
        {
            if (!descriptions.contains(scene::entityKey(entity)))
            {
                warnOnce(entity, "no collider", std::format("the RigidBody2D of '{}' has no 2D collider", scene.name(entity)));
            }
        }
        for (auto& [key, description] : descriptions)
        {
            // Pools change order as components come and go: the colliders of a body keep theirs.
            std::ranges::stable_sort(description.parts, {}, [](const ShapePart& part) { return scene::entityKey(part.entity); });
            description.signature = signatureOf(description);
        }
        return descriptions;
    }

    // ---- Bodies ----

    void createBody(scene::Scene& scene, std::uint64_t key, const BodyDescription& description)
    {
        const scene::RigidBody2D& rigidBody = description.rigidBody;
        const BodyType type = description.hasRigidBody ? rigidBody.type : BodyType::Static;
        b2BodyDef definition = b2DefaultBodyDef();
        definition.type = type == BodyType::Dynamic ? b2_dynamicBody : type == BodyType::Kinematic ? b2_kinematicBody : b2_staticBody;
        definition.position = toBox(description.position);
        definition.rotation = b2MakeRot(description.angle);
        definition.linearVelocity = toBox(rigidBody.linearVelocity);
        definition.angularVelocity = rigidBody.angularVelocity;
        // Its own damping, and that of every body the project gives; it sleeps as the project says.
        definition.linearDamping = rigidBody.linearDamping + config.settings.linearDamp2d;
        definition.angularDamping = rigidBody.angularDamping + config.settings.angularDamp2d;
        definition.sleepThreshold = config.settings.sleepThreshold2d;
        definition.gravityScale = rigidBody.gravityScale;
        definition.fixedRotation = rigidBody.fixedRotation;
        definition.isBullet = rigidBody.continuousCollision;
        const b2BodyId body = b2CreateBody(world, &definition);

        // The mass of the body spreads over the area of its solid shapes.
        float area = 0.0f;
        for (const ShapePart& part : description.parts)
        {
            area += part.trigger ? 0.0f : areaOf(part);
        }
        for (const TilePart& part : description.tiles)
        {
            for (const TilePolygon& polygon : *part.solids)
            {
                area += part.trigger ? 0.0f : areaOf(placed(part, polygon));
            }
        }
        const float density = type == BodyType::Dynamic && area > 0.0f ? std::max(rigidBody.mass, 0.001f) / area : 1.0f;
        for (const ShapePart& part : description.parts)
        {
            static_cast<void>(createShape(scene, body, description, part, density));
        }
        bodies[key] = BodyRecord{
            .owner = description.owner,
            .type = type,
            .body = body,
            .signature = description.signature,
            .position = description.position,
            .angle = description.angle,
            .linearVelocity = rigidBody.linearVelocity,
            .angularVelocity = rigidBody.angularVelocity,
            .previousPosition = description.position,
            .previousAngle = description.angle,
            .seen = true,
        };
        b2Body_SetUserData(body, &bodies[key].owner);
        syncTiles(scene, bodies[key], description, density);
    }

    // Makes a shape of a body; null for one too small to collide.
    b2ShapeId createShape(const scene::Scene& scene, b2BodyId body, const BodyDescription& description, const ShapePart& part, float density)
    {
        const scene::RigidBody2D& rigidBody = description.rigidBody;
        b2ShapeDef shapeDefinition = b2DefaultShapeDef();
        shapeDefinition.density = part.trigger ? 0.0f : density;
        shapeDefinition.material.friction = rigidBody.friction;
        shapeDefinition.material.restitution = rigidBody.restitution;
        shapeDefinition.filter = filterOf(clampLayer(rigidBody.layer), part.trigger, part.oneWay);
        shapeDefinition.isSensor = part.trigger;
        shapeDefinition.enableSensorEvents = true;
        shapeDefinition.enableContactEvents = true;
        // Only the shapes of dynamic bodies ask whether a one-way ledge holds them.
        shapeDefinition.enablePreSolveEvents = description.hasRigidBody && rigidBody.type == BodyType::Dynamic;
        shapeDefinition.userData = userDataOf(clampLayer(rigidBody.layer), part.trigger, part.oneWay);
        b2ShapeId shape = b2_nullShapeId;
        switch (part.kind)
        {
        case ShapeKind::Polygon: {
            std::vector<b2Vec2> points;
            for (const math::Vec2 point : part.points)
            {
                points.push_back(toBox(point));
            }
            const b2Hull hull = b2ComputeHull(points.data(), static_cast<int>(std::min<std::size_t>(points.size(), B2_MAX_POLYGON_VERTICES)));
            if (hull.count == 0)
            {
                warnOnce(part.entity, "degenerate",
                         std::format("a 2D collider of '{}' is too small or flat to collide", scene.name(part.entity)));
                return shape;
            }
            const b2Polygon polygon = b2MakePolygon(&hull, 0.0f);
            shape = b2CreatePolygonShape(body, &shapeDefinition, &polygon);
            break;
        }
        case ShapeKind::Circle: {
            const b2Circle circle{toBox(part.points.front()), std::max(part.radius, 0.001f)};
            shape = b2CreateCircleShape(body, &shapeDefinition, &circle);
            break;
        }
        case ShapeKind::Capsule: {
            const b2Capsule capsule{toBox(part.points[0]), toBox(part.points[1]), std::max(part.radius, 0.001f)};
            shape = b2CreateCapsuleShape(body, &shapeDefinition, &capsule);
            break;
        }
        }
        shapeOwners[b2StoreShapeId(shape)] = description.owner;
        return shape;
    }

    // Brings the shapes of the tilemaps of a body in line with their cells: the parts that changed leave, and come back as they are.
    void syncTiles(const scene::Scene& scene, BodyRecord& record, const BodyDescription& description, float density)
    {
        if (record.tiles.empty() && description.tiles.empty())
        {
            return;
        }
        std::unordered_set<std::uint64_t> wanted;
        for (const TilePart& part : description.tiles)
        {
            wanted.insert(part.key);
        }
        for (auto part = record.tiles.begin(); part != record.tiles.end();)
        {
            if (wanted.contains(part->first))
            {
                ++part;
                continue;
            }
            retire(part->second);
            for (const b2ShapeId shape : part->second)
            {
                b2DestroyShape(shape, false);
            }
            part = record.tiles.erase(part);
        }
        for (const TilePart& part : description.tiles)
        {
            const auto [made, added] = record.tiles.try_emplace(part.key);
            if (!added)
            {
                continue;
            }
            for (const TilePolygon& polygon : *part.solids)
            {
                if (const b2ShapeId shape = createShape(scene, record.body, description, placed(part, polygon), density); B2_IS_NON_NULL(shape))
                {
                    made->second.push_back(shape);
                }
            }
        }
    }

    void removeBody(std::unordered_map<std::uint64_t, BodyRecord>::iterator record)
    {
        destroyBody(record->second.body);
        bodies.erase(record);
    }

    void syncBodies(scene::Scene& scene, float seconds)
    {
        for (auto& [key, record] : bodies)
        {
            record.seen = false;
        }
        for (const auto& [key, description] : describeBodies(scene))
        {
            auto record = bodies.find(key);
            if (record != bodies.end() && record->second.signature != description.signature)
            {
                removeBody(record);
                record = bodies.end();
            }
            if (record == bodies.end())
            {
                createBody(scene, key, description);
                continue;
            }
            BodyRecord& body = record->second;
            body.seen = true;
            syncTiles(scene, body, description, 1.0f);
            const bool moved = math::length(description.position - body.position) > positionTolerance ||
                               angleDifference(description.angle, body.angle) > angleTolerance;
            if (body.type == BodyType::Kinematic)
            {
                b2Body_SetTargetTransform(body.body, b2Transform{toBox(description.position), b2MakeRot(description.angle)}, seconds);
                body.previousPosition = body.position;
                body.previousAngle = body.angle;
                body.position = description.position;
                body.angle = description.angle;
            }
            else if (moved)
            {
                // Game code moved the entity: the body jumps there.
                b2Body_SetTransform(body.body, toBox(description.position), b2MakeRot(description.angle));
                b2Body_SetAwake(body.body, true);
                body.position = body.previousPosition = description.position;
                body.angle = body.previousAngle = description.angle;
            }
            if (body.type == BodyType::Dynamic)
            {
                const scene::RigidBody2D& rigidBody = description.rigidBody;
                if (math::length(rigidBody.linearVelocity - body.linearVelocity) > positionTolerance ||
                    std::abs(rigidBody.angularVelocity - body.angularVelocity) > positionTolerance)
                {
                    b2Body_SetLinearVelocity(body.body, toBox(rigidBody.linearVelocity));
                    b2Body_SetAngularVelocity(body.body, rigidBody.angularVelocity);
                    body.linearVelocity = rigidBody.linearVelocity;
                    body.angularVelocity = rigidBody.angularVelocity;
                }
            }
        }
        for (auto record = bodies.begin(); record != bodies.end();)
        {
            if (!record->second.seen)
            {
                const auto next = std::next(record);
                removeBody(record);
                record = next;
            }
            else
            {
                ++record;
            }
        }
    }

    void writeBodies(scene::Scene& scene)
    {
        for (auto& [key, record] : bodies)
        {
            if (record.type != BodyType::Dynamic)
            {
                continue;
            }
            record.previousPosition = record.position;
            record.previousAngle = record.angle;
            record.position = fromBox(b2Body_GetPosition(record.body));
            record.angle = b2Rot_GetAngle(b2Body_GetRotation(record.body));
            setWorldPose(scene, record.owner, record.position, record.angle);
            if (const scene::WorldTransform* const transform = scene.tryGet<scene::WorldTransform>(record.owner))
            {
                updateDescendants(scene, record.owner, transform->matrix);
            }
            record.linearVelocity = fromBox(b2Body_GetLinearVelocity(record.body));
            record.angularVelocity = b2Body_GetAngularVelocity(record.body);
            if (scene::RigidBody2D* const rigidBody = scene.tryGet<scene::RigidBody2D>(record.owner))
            {
                rigidBody->linearVelocity = record.linearVelocity;
                rigidBody->angularVelocity = record.angularVelocity;
            }
        }
    }

    // ---- Joints ----

    // The joint components of the scene, by the key of their entity and kind.
    [[nodiscard]] static std::unordered_map<std::uint64_t, JointDescription> describeJoints(scene::Scene& scene)
    {
        std::unordered_map<std::uint64_t, JointDescription> descriptions;
        const auto add = [&](Entity entity, JointKind kind, const scene::WorldTransform& transform, auto& component) {
            JointDescription& joint = descriptions[scene::entityKey(entity) * 4 + static_cast<std::uint64_t>(kind)];
            joint.kind = kind;
            joint.position = math::Vec2(transform.matrix[3]);
            const math::Vec2 across(transform.matrix[0]);
            joint.axis = math::length(across) > 1e-6f ? math::normalize(across) : math::Vec2{1.0f, 0.0f};
            joint.bodyA = &component.bodyA;
            joint.bodyB = &component.bodyB;
            joint.collideConnected = component.collideConnected;
            joint.breakForce = component.breakForce;
            joint.broken = &component.broken;
            return &joint;
        };
        for ([[maybe_unused]] auto [entity, transform, hinge] : scene.view<scene::WorldTransform, scene::HingeJoint2D>())
        {
            JointDescription& joint = *add(entity, JointKind::Hinge, transform, hinge);
            joint.useLimits = hinge.useLimits;
            joint.lower = hinge.lowerAngle;
            joint.upper = hinge.upperAngle;
            joint.useMotor = hinge.useMotor;
            joint.motorSpeed = hinge.motorSpeed;
            joint.motorLimit = hinge.maxMotorTorque;
            joint.breakTorque = hinge.breakTorque;
        }
        for ([[maybe_unused]] auto [entity, transform, slider] : scene.view<scene::WorldTransform, scene::SliderJoint2D>())
        {
            JointDescription& joint = *add(entity, JointKind::Slider, transform, slider);
            joint.useLimits = slider.useLimits;
            joint.lower = slider.lowerLimit;
            joint.upper = slider.upperLimit;
            joint.useMotor = slider.useMotor;
            joint.motorSpeed = slider.motorSpeed;
            joint.motorLimit = slider.maxMotorForce;
            joint.breakTorque = slider.breakTorque;
        }
        for ([[maybe_unused]] auto [entity, transform, distance] : scene.view<scene::WorldTransform, scene::DistanceJoint2D>())
        {
            JointDescription& joint = *add(entity, JointKind::Distance, transform, distance);
            joint.anchor = math::Vec2(transform.matrix * math::Vec4(distance.anchor, 0.0f, 1.0f));
            joint.length = distance.length;
            joint.rope = distance.rope;
            joint.spring = distance.spring;
            joint.damping = distance.damping;
        }
        for ([[maybe_unused]] auto [entity, transform, fixed] : scene.view<scene::WorldTransform, scene::FixedJoint2D>())
        {
            add(entity, JointKind::Fixed, transform, fixed)->breakTorque = fixed.breakTorque;
        }
        return descriptions;
    }

    [[nodiscard]] static std::uint64_t jointSignature(const JointDescription& joint, b2BodyId bodyA, b2BodyId bodyB) noexcept
    {
        std::uint64_t signature = core::hash64(std::as_bytes(std::span(&joint.kind, 1)));
        const auto add = [&](const auto& value) { signature = core::hash64(std::as_bytes(std::span(&value, 1)), signature); };
        add(b2StoreBodyId(bodyA));
        add(b2StoreBodyId(bodyB));
        for (const float value : {joint.lower, joint.upper, joint.motorSpeed, joint.motorLimit, joint.length, joint.spring, joint.damping,
                                  joint.breakForce, joint.breakTorque, joint.anchor.x, joint.anchor.y})
        {
            add(value);
        }
        add(static_cast<std::uint8_t>((joint.collideConnected ? 1 : 0) | (joint.useLimits ? 2 : 0) | (joint.useMotor ? 4 : 0) |
                                      (joint.rope ? 8 : 0)));
        return signature;
    }

    // Makes a joint in the world, body A of Box2D being B or the ground and its body B being A, so that
    // its angle, its translation and its motor are those of A against B.
    [[nodiscard]] b2JointId createJoint(const JointDescription& joint, b2BodyId bodyA, b2BodyId bodyB) const
    {
        const b2Vec2 point = toBox(joint.position);
        const float relativeAngle = b2RelativeAngle(b2Body_GetRotation(bodyA), b2Body_GetRotation(bodyB));
        switch (joint.kind)
        {
        case JointKind::Hinge: {
            b2RevoluteJointDef definition = b2DefaultRevoluteJointDef();
            definition.bodyIdA = bodyB;
            definition.bodyIdB = bodyA;
            definition.localAnchorA = b2Body_GetLocalPoint(bodyB, point);
            definition.localAnchorB = b2Body_GetLocalPoint(bodyA, point);
            definition.referenceAngle = relativeAngle;
            definition.enableLimit = joint.useLimits;
            definition.lowerAngle = std::clamp(std::min(joint.lower, joint.upper), -B2_PI, B2_PI);
            definition.upperAngle = std::clamp(std::max(joint.lower, joint.upper), -B2_PI, B2_PI);
            definition.enableMotor = joint.useMotor;
            definition.motorSpeed = joint.motorSpeed;
            definition.maxMotorTorque = std::max(joint.motorLimit, 0.0f);
            definition.collideConnected = joint.collideConnected;
            return b2CreateRevoluteJoint(world, &definition);
        }
        case JointKind::Slider: {
            b2PrismaticJointDef definition = b2DefaultPrismaticJointDef();
            definition.bodyIdA = bodyB;
            definition.bodyIdB = bodyA;
            definition.localAnchorA = b2Body_GetLocalPoint(bodyB, point);
            definition.localAnchorB = b2Body_GetLocalPoint(bodyA, point);
            definition.localAxisA = b2Normalize(b2Body_GetLocalVector(bodyB, toBox(joint.axis)));
            definition.referenceAngle = relativeAngle;
            definition.enableLimit = joint.useLimits;
            definition.lowerTranslation = std::min(joint.lower, joint.upper);
            definition.upperTranslation = std::max(joint.lower, joint.upper);
            definition.enableMotor = joint.useMotor;
            definition.motorSpeed = joint.motorSpeed;
            definition.maxMotorForce = std::max(joint.motorLimit, 0.0f);
            definition.collideConnected = joint.collideConnected;
            return b2CreatePrismaticJoint(world, &definition);
        }
        case JointKind::Distance: {
            b2DistanceJointDef definition = b2DefaultDistanceJointDef();
            definition.bodyIdA = bodyB;
            definition.bodyIdB = bodyA;
            definition.localAnchorA = b2Body_GetLocalPoint(bodyB, toBox(joint.anchor));
            definition.localAnchorB = b2Body_GetLocalPoint(bodyA, point);
            const float length = std::max(joint.length > 0.0f ? joint.length : math::length(joint.anchor - joint.position), 0.01f);
            definition.length = length;
            // A rope is soft within its limits, from nothing to its length.
            definition.enableLimit = joint.rope;
            definition.minLength = 0.0f;
            definition.maxLength = length;
            definition.enableSpring = joint.rope || joint.spring > 0.0f;
            definition.hertz = std::max(joint.spring, 0.0f);
            definition.dampingRatio = std::max(joint.damping, 0.0f);
            definition.collideConnected = joint.collideConnected;
            return b2CreateDistanceJoint(world, &definition);
        }
        case JointKind::Fixed: {
            b2WeldJointDef definition = b2DefaultWeldJointDef();
            definition.bodyIdA = bodyB;
            definition.bodyIdB = bodyA;
            definition.localAnchorA = b2Body_GetLocalPoint(bodyB, point);
            definition.localAnchorB = b2Body_GetLocalPoint(bodyA, point);
            definition.referenceAngle = relativeAngle;
            definition.collideConnected = joint.collideConnected;
            return b2CreateWeldJoint(world, &definition);
        }
        }
        return b2_nullJointId;
    }

    // Makes the joints of new components and of new bodies, makes again those whose component changed,
    // and removes those whose component or bodies are gone. A broken joint stays broken.
    void syncJoints(scene::Scene& scene)
    {
        for (auto& [key, joint] : joints)
        {
            joint.seen = false;
        }
        for (auto& [key, description] : describeJoints(scene))
        {
            const Entity owner = entityOf(key / 4);
            const auto body = [&](const scene::EntityRef& reference) -> const BodyRecord* {
                const Entity entity = reference.isNil() ? Entity{} : scene.resolve(reference);
                const auto record = entity.isValid() ? bodies.find(scene::entityKey(entity)) : bodies.end();
                return record != bodies.end() ? &record->second : nullptr;
            };
            const BodyRecord* const bodyA = body(*description.bodyA);
            const BodyRecord* const bodyB = body(*description.bodyB);
            if (bodyA == nullptr || (!description.bodyB->isNil() && bodyB == nullptr) || bodyA == bodyB)
            {
                warnOnce(owner, "joint",
                         std::format("the 2D joint of '{}' needs a body A, and a body B other than A when it names one: entities "
                                     "with a RigidBody2D or 2D colliders",
                                     scene.name(owner)));
                continue;
            }
            if (bodyB == nullptr && !b2Body_IsValid(worldBody))
            {
                b2BodyDef definition = b2DefaultBodyDef();
                worldBody = b2CreateBody(world, &definition);
            }
            const b2BodyId idB = bodyB != nullptr ? bodyB->body : worldBody;
            const std::uint64_t signature = jointSignature(description, bodyA->body, idB);
            const auto found = joints.find(key);
            if (found != joints.end() && found->second.signature == signature &&
                (found->second.broken || b2Joint_IsValid(found->second.joint)))
            {
                found->second.seen = true;
                *description.broken = found->second.broken;
                continue;
            }
            if (found != joints.end())
            {
                if (b2Joint_IsValid(found->second.joint))
                {
                    b2DestroyJoint(found->second.joint);
                }
                joints.erase(found);
            }
            // Made again when its component or its bodies change, unbroken.
            *description.broken = false;
            const b2JointId joint = createJoint(description, bodyA->body, idB);
            b2Body_SetAwake(bodyA->body, true);
            joints[key] = JointRecord{
                .owner = owner,
                .entityA = bodyA->owner,
                .entityB = bodyB != nullptr ? bodyB->owner : Entity{},
                .kind = description.kind,
                .joint = joint,
                .breakForce = description.breakForce,
                .breakTorque = description.breakTorque,
                .signature = signature,
                .seen = true,
            };
        }
        for (auto joint = joints.begin(); joint != joints.end();)
        {
            if (!joint->second.seen)
            {
                if (b2Joint_IsValid(joint->second.joint))
                {
                    b2DestroyJoint(joint->second.joint);
                }
                joint = joints.erase(joint);
            }
            else
            {
                ++joint;
            }
        }
    }

    // The joints that held more than they bear during the step come undone.
    void breakJoints(scene::Scene& scene)
    {
        for (auto& [key, joint] : joints)
        {
            if (joint.broken || !b2Joint_IsValid(joint.joint) || (joint.breakForce <= 0.0f && joint.breakTorque <= 0.0f))
            {
                continue;
            }
            const float force = b2Length(b2Joint_GetConstraintForce(joint.joint));
            const float torque = std::abs(b2Joint_GetConstraintTorque(joint.joint));
            if ((joint.breakForce > 0.0f && force > joint.breakForce) || (joint.breakTorque > 0.0f && torque > joint.breakTorque))
            {
                b2DestroyJoint(joint.joint);
                joint.joint = b2_nullJointId;
                joint.broken = true;
                brokenJoints.push_back({joint.owner, joint.entityA, joint.entityB});
                markBroken(scene, joint);
            }
        }
    }

    static void markBroken(scene::Scene& scene, const JointRecord& joint)
    {
        if (!scene.isAlive(joint.owner))
        {
            return;
        }
        switch (joint.kind)
        {
        case JointKind::Hinge:
            if (auto* const hinge = scene.tryGet<scene::HingeJoint2D>(joint.owner))
            {
                hinge->broken = true;
            }
            break;
        case JointKind::Slider:
            if (auto* const slider = scene.tryGet<scene::SliderJoint2D>(joint.owner))
            {
                slider->broken = true;
            }
            break;
        case JointKind::Distance:
            if (auto* const distance = scene.tryGet<scene::DistanceJoint2D>(joint.owner))
            {
                distance->broken = true;
            }
            break;
        case JointKind::Fixed:
            if (auto* const fixed = scene.tryGet<scene::FixedJoint2D>(joint.owner))
            {
                fixed->broken = true;
            }
            break;
        }
    }

    // ---- Characters ----

    [[nodiscard]] static b2Capsule capsuleAt(const scene::CharacterController2D& controller, math::Vec2 feet) noexcept
    {
        const float radius = std::max(controller.radius, 0.01f);
        const float height = std::max(controller.height, radius * 2.0f + 0.01f);
        return b2Capsule{toBox(feet + math::Vec2{0.0f, radius}), toBox(feet + math::Vec2{0.0f, height - radius}), radius};
    }

    void removeCharacter(std::unordered_map<std::uint64_t, CharacterRecord>::iterator record)
    {
        destroyBody(record->second.body);
        characters.erase(record);
    }

    void syncCharacters(scene::Scene& scene)
    {
        for (auto& [key, record] : characters)
        {
            record.seen = false;
        }
        for ([[maybe_unused]] auto [entity, controller] : scene.view<scene::CharacterController2D>())
        {
            const std::uint64_t key = scene::entityKey(entity);
            const std::uint32_t layer = clampLayer(controller.layer);
            Signature signature;
            signature.add(controller.radius);
            signature.add(controller.height);
            signature.add(layer);
            const math::Vec2 position = math::Vec2(worldMatrixOf(scene, entity)[3]);
            auto record = characters.find(key);
            if (record != characters.end() && record->second.signature != signature.value())
            {
                removeCharacter(record);
                record = characters.end();
            }
            if (record == characters.end())
            {
                b2BodyDef definition = b2DefaultBodyDef();
                definition.type = b2_kinematicBody;
                definition.position = toBox(position);
                const b2BodyId body = b2CreateBody(world, &definition);
                b2ShapeDef shapeDefinition = b2DefaultShapeDef();
                // Characters meet the solid shapes and characters of the layers they collide with,
                // and triggers; not ledges, which the mover handles.
                shapeDefinition.filter = b2Filter{.categoryBits = 1ull << layer, .maskBits = collisionsOf(layer) | triggerBit};
                shapeDefinition.enableSensorEvents = true;
                shapeDefinition.enableContactEvents = true;
                shapeDefinition.userData = userDataOf(layer, false, false);
                const b2Capsule capsule = capsuleAt(controller, math::Vec2{0.0f});
                const b2ShapeId shape = b2CreateCapsuleShape(body, &shapeDefinition, &capsule);
                shapeOwners[b2StoreShapeId(shape)] = entity;
                characters[key] = CharacterRecord{.owner = entity,
                                                  .body = body,
                                                  .signature = signature.value(),
                                                  .position = position,
                                                  .previousPosition = position,
                                                  .seen = true};
                b2Body_SetUserData(body, &characters[key].owner);
                continue;
            }
            record->second.seen = true;
            if (math::length(position - record->second.position) > positionTolerance)
            {
                // Game code moved the character: it jumps there.
                b2Body_SetTransform(record->second.body, toBox(position), b2Rot_identity);
                record->second.position = record->second.previousPosition = position;
            }
        }
        for (auto record = characters.begin(); record != characters.end();)
        {
            const auto next = std::next(record);
            if (!record->second.seen)
            {
                removeCharacter(record);
            }
            record = next;
        }
    }

    // The solid shapes and the accepted ledges around the capsule, as planes pushing it out.
    void gatherPlanes(const b2Capsule& capsule, const MoverFilter& filter, math::Vec2 motion, std::vector<b2CollisionPlane>& planes,
                      std::vector<std::pair<b2ShapeId, math::Vec2>>* pushed) const
    {
        planes.clear();
        PlaneGathering gathering{.filter = &filter, .motion = motion, .planes = &planes, .pushed = pushed};
        b2World_CollideMover(world, &capsule, filter.solids, &gatherPlane, &gathering);
        b2World_CollideMover(world, &capsule, filter.ledges, &gatherPlane, &gathering);
    }

    // How far the ground carries the character before a wall or a ceiling stops it.
    [[nodiscard]] float carryFraction(const scene::CharacterController2D& controller, math::Vec2 feet, math::Vec2 carried, const MoverFilter& filter) const
    {
        const b2Capsule capsule = capsuleAt(controller, feet);
        return b2World_CastMover(world, &capsule, toBox(carried), filter.solids);
    }

    // How far along the translation the capsule goes before it touches something it accepts.
    [[nodiscard]] float sweep(const b2Capsule& capsule, math::Vec2 translation, const MoverFilter& filter) const
    {
        float fraction = b2World_CastMover(world, &capsule, toBox(translation), filter.solids);
        // Ledges only stop a fall onto them.
        if (translation.y < 0.0f)
        {
            const std::array<b2Vec2, 2> centers{capsule.center1, capsule.center2};
            const b2ShapeProxy proxy = b2MakeProxy(centers.data(), 2, capsule.radius);
            SweepResult result{.filter = &filter, .motion = translation};
            b2World_CastShape(world, &proxy, toBox(translation), filter.ledges, &sweepHit, &result);
            fraction = std::min(fraction, result.fraction);
        }
        return fraction;
    }

    // Moves the feet by a translation, sliding along what the capsule touches, and leaves the planes
    // it touched last.
    [[nodiscard]] math::Vec2 slide(const scene::CharacterController2D& controller, math::Vec2 feet, math::Vec2 translation,
                                   const MoverFilter& filter, bool walking, std::vector<b2CollisionPlane>& planes,
                                   std::vector<std::pair<b2ShapeId, math::Vec2>>* pushed) const
    {
        const math::Vec2 target = feet + translation;
        for (int iteration = 0; iteration < moverIterations; ++iteration)
        {
            const b2Capsule capsule = capsuleAt(controller, feet);
            gatherPlanes(capsule, filter, target - feet, planes, iteration == 0 ? pushed : nullptr);
            if (walking)
            {
                // Walking, what is too steep to walk on, slopes or the corners of steps, is a wall
                // that the character does not slide up.
                for (b2CollisionPlane& plane : planes)
                {
                    if (plane.plane.normal.y > 0.0f && plane.plane.normal.y < filter.walkable)
                    {
                        // As deep horizontally as along its normal, beyond the slop the solver allows.
                        const float across = std::abs(plane.plane.normal.x);
                        plane.plane = b2Plane{b2Vec2{plane.plane.normal.x < 0.0f ? -1.0f : 1.0f, 0.0f},
                                              (plane.plane.offset - linearSlop) / across + linearSlop};
                    }
                }
            }
            const b2PlaneSolverResult solved = b2SolvePlanes(toBox(target - feet), planes.data(), static_cast<int>(planes.size()));
            const math::Vec2 step = fromBox(solved.translation);
            const math::Vec2 delta = step * sweep(capsule, step, filter);
            feet += delta;
            if (math::dot(delta, delta) < 1e-8f)
            {
                break;
            }
        }
        return feet;
    }

    struct Ground
    {
        math::Vec2 normal{0.0f, 1.0f};
        b2ShapeId shape = b2_nullShapeId;
        // Where the character touches it.
        math::Vec2 point{0.0f};
        // How far below the feet it is.
        float gap = 0.0f;
    };

    // The normal of a walkable top beside a corner, on the side of the corner that the corner does
    // not push the character to.
    [[nodiscard]] static std::optional<math::Vec2> topBeside(b2WorldId world, const MoverFilter& filter, math::Vec2 corner, float side)
    {
        struct Ray
        {
            const MoverFilter* filter = nullptr;
            std::optional<math::Vec2> normal;
            float fraction = 2.0f;
        } ray{.filter = &filter};
        const auto hit = [](b2ShapeId shape, b2Vec2 point, b2Vec2 normal, float fraction, void* context) {
            auto& state = *static_cast<Ray*>(context);
            if (!state.filter->accepts(shape, fromBox(normal), fromBox(point), math::Vec2{0.0f, -1.0f}))
            {
                return -1.0f;
            }
            if (fraction < state.fraction)
            {
                state.fraction = fraction;
                state.normal = fromBox(normal);
            }
            return fraction;
        };
        const math::Vec2 origin{corner.x + side * cornerReach, corner.y + groundProbe};
        b2World_CastRay(world, toBox(origin), b2Vec2{0.0f, -2.0f * groundProbe}, filter.solids, hit, &ray);
        return ray.normal && ray.normal->y >= filter.walkable ? ray.normal : std::nullopt;
    }

    // What walkable the character stands on, if anything: ground, or the edge of ground.
    [[nodiscard]] std::optional<Ground> groundUnder(const scene::CharacterController2D& controller, math::Vec2 feet,
                                                    const MoverFilter& filter) const
    {
        struct Search
        {
            const MoverFilter* filter = nullptr;
            b2WorldId world = b2_nullWorldId;
            std::optional<Ground> found;
        } search{.filter = &filter, .world = world};
        const b2Capsule capsule = capsuleAt(controller, feet - math::Vec2{0.0f, groundProbe});
        const auto gather = [](b2ShapeId shape, const b2PlaneResult* result, void* context) {
            auto& state = *static_cast<Search*>(context);
            math::Vec2 normal = fromBox(result->plane.normal);
            const math::Vec2 point = contactPoint(shape, *result);
            if (!result->hit || normal.y <= 0.0f)
            {
                return true;
            }
            // The offset of the plane is how deep the lowered capsule goes into the ground.
            const float gap = std::max(groundProbe - result->plane.offset / normal.y, 0.0f);
            if (normal.y < state.filter->walkable)
            {
                // The rounded bottom of the capsule on the edge of a walkable top, which a short ray
                // finds beside the corner.
                const std::optional<math::Vec2> top =
                    topBeside(state.world, *state.filter, point, normal.x > 0.0f ? -1.0f : 1.0f);
                if (!top)
                {
                    return true;
                }
                normal = *top;
            }
            if (!state.filter->accepts(shape, normal, point, math::Vec2{0.0f, -1.0f}))
            {
                return true;
            }
            if (!state.found || gap < state.found->gap - 1e-4f || (gap < state.found->gap + 1e-4f && normal.y > state.found->normal.y))
            {
                state.found = Ground{normal, shape, point, gap};
            }
            return true;
        };
        b2World_CollideMover(world, &capsule, filter.solids, gather, &search);
        b2World_CollideMover(world, &capsule, filter.ledges, gather, &search);
        return search.found;
    }

    void moveCharacters(scene::Scene& scene, float seconds)
    {
        std::vector<b2CollisionPlane> planes;
        std::vector<std::pair<b2ShapeId, math::Vec2>> pushed;
        std::vector<b2BodyId> pushedBodies;
        const math::Vec2 worldGravity = fromBox(b2World_GetGravity(world));
        for (auto& [key, record] : characters)
        {
            scene::CharacterController2D* const controller = scene.tryGet<scene::CharacterController2D>(record.owner);
            if (controller == nullptr)
            {
                continue;
            }
            const std::uint32_t layer = clampLayer(controller->layer);
            MoverFilter filter{.self = record.body,
                               .solids = moverFilterOf(layer, false),
                               .ledges = moverFilterOf(layer, true),
                               .feet = record.position.y,
                               .walkable = std::cos(std::clamp(controller->maxSlope, 0.0f, 1.5f))};

            math::Vec2 velocity = controller->velocity;
            const bool standing = controller->grounded && velocity.y <= 0.0f;
            const math::Vec2 before = record.position;
            if (standing)
            {
                // Standing: gravity does not build up, and the ground carries the character, before anything else
                // so that the feet are still on top of it, which is how a one-way ledge tells that it holds them.
                velocity.y = 0.0f;
                if (b2Body_IsValid(record.groundBody))
                {
                    const math::Vec2 carried = fromBox(b2Body_GetWorldPoint(record.groundBody, record.groundAnchor)) - record.groundPoint;
                    if (math::length(carried) > 1e-6f)
                    {
                        // Walls stop it. What moves up under it does not, as the capsule rises with it.
                        record.position += carried * carryFraction(*controller, record.position, carried, filter);
                        filter.feet = record.position.y;
                    }
                }
            }
            else
            {
                velocity += worldGravity * controller->gravityScale * seconds;
            }
            record.groundBody = b2_nullBodyId;
            const math::Vec2 motion = velocity * seconds;
            pushed.clear();
            math::Vec2 feet = slide(*controller, record.position, motion, filter, standing, planes, &pushed);
            bool climbed = false;

            // Blocked by a step no higher than the step height: over it.
            const float wanted = std::abs(motion.x);
            if (standing && controller->stepHeight > 0.0f && wanted > 1e-4f && std::abs(feet.x - record.position.x) < wanted - 1e-4f)
            {
                const math::Vec2 up{0.0f, controller->stepHeight};
                const math::Vec2 raised = record.position + up * sweep(capsuleAt(*controller, record.position), up, filter);
                const math::Vec2 across{motion.x, 0.0f};
                const math::Vec2 moved = raised + across * sweep(capsuleAt(*controller, raised), across, filter);
                const math::Vec2 down{0.0f, -(controller->stepHeight + groundProbe)};
                const math::Vec2 landed = moved + down * sweep(capsuleAt(*controller, moved), down, filter);
                // Further, onto higher ground: the top of the step, or its corner, over which it goes on.
                const std::optional<Ground> top = groundUnder(*controller, landed, filter);
                if (std::abs(landed.x - record.position.x) > std::abs(feet.x - record.position.x) + 1e-3f && top &&
                    top->point.y > record.position.y + 1e-3f)
                {
                    feet = landed;
                    climbed = true;
                }
            }
            // Walking down a slope or off a small step: kept on the ground.
            if (standing && !groundUnder(*controller, feet, filter))
            {
                const math::Vec2 down{0.0f, -controller->stepHeight};
                const math::Vec2 lowered = feet + down * sweep(capsuleAt(*controller, feet), down, filter);
                if (groundUnder(*controller, lowered, filter))
                {
                    feet = lowered;
                }
            }

            // Dynamic bodies in the way are pushed to the speed of the character, with at most its
            // push force.
            pushedBodies.clear();
            for (const auto& [shape, normal] : pushed)
            {
                const b2BodyId body = b2Shape_GetBody(shape);
                const math::Vec2 into = -normal;
                if (std::abs(normal.y) >= 0.7f ||
                    std::ranges::any_of(pushedBodies, [&](b2BodyId other) { return B2_ID_EQUALS(other, body); }))
                {
                    continue;
                }
                pushedBodies.push_back(body);
                const float missing = math::dot(velocity, into) - math::dot(fromBox(b2Body_GetLinearVelocity(body)), into);
                if (missing > 0.0f)
                {
                    const float impulse = std::min(b2Body_GetMass(body) * missing, std::max(controller->pushForce, 0.0f) * seconds);
                    b2Body_ApplyLinearImpulseToCenter(body, toBox(into * impulse), true);
                }
            }

            // What stops the character stops its velocity. Walking, only walls do: the ground it
            // walks along does not send it up slopes.
            if (climbed)
            {
                planes.clear();
            }
            else if (standing)
            {
                std::erase_if(planes, [&](const b2CollisionPlane& plane) { return plane.plane.normal.y >= filter.walkable; });
            }
            velocity = fromBox(b2ClipVector(toBox(velocity), planes.data(), static_cast<int>(planes.size())));
            if (standing)
            {
                velocity.y = std::min(velocity.y, 0.0f);
            }
            const std::optional<Ground> ground = groundUnder(*controller, feet, filter);
            if (ground && velocity.y <= 1e-3f)
            {
                // Down onto the ground the probe found below: a move may end just above it.
                feet.y -= ground->gap;
            }
            controller->grounded = ground.has_value() && velocity.y <= 1e-3f;
            controller->groundNormal = controller->grounded ? ground->normal : math::Vec2{0.0f, 1.0f};
            if (controller->grounded)
            {
                velocity.y = std::max(velocity.y, 0.0f);
                record.groundBody = b2Shape_GetBody(ground->shape);
                record.groundAnchor = b2Body_GetLocalPoint(record.groundBody, toBox(feet));
                record.groundPoint = feet;
            }
            controller->velocity = velocity;
            record.previousPosition = before;
            record.position = feet;
            setWorldPose(scene, record.owner, feet, std::nullopt);
            if (const scene::WorldTransform* const worldTransform = scene.tryGet<scene::WorldTransform>(record.owner))
            {
                updateDescendants(scene, record.owner, worldTransform->matrix);
            }
            // The body of the character follows it, for what it touches during the step.
            b2Body_SetTargetTransform(record.body, b2Transform{toBox(feet), b2Rot_identity}, seconds);
        }
    }

    // ---- Contacts ----

    [[nodiscard]] static std::uint64_t pairOf(const Contact& contact) noexcept
    {
        const std::uint64_t second = scene::entityKey(contact.second);
        return core::hash64(std::as_bytes(std::span(&second, 1)), scene::entityKey(contact.first)) ^ (contact.trigger ? 1u : 0u);
    }

    // Two shapes started touching: the first pair between their entities begins a contact.
    // The stored ids of two shapes, in order. (std::minmax returns references, which must not
    // outlive the values they compare.)
    [[nodiscard]] static std::pair<std::uint64_t, std::uint64_t> shapePair(b2ShapeId shapeA, b2ShapeId shapeB) noexcept
    {
        const std::uint64_t first = b2StoreShapeId(shapeA);
        const std::uint64_t second = b2StoreShapeId(shapeB);
        return {std::min(first, second), std::max(first, second)};
    }

    void hold(b2ShapeId shapeA, b2ShapeId shapeB, bool trigger)
    {
        const std::pair<std::uint64_t, std::uint64_t> shapes = shapePair(shapeA, shapeB);
        const auto ownerA = shapeOwners.find(shapes.first);
        const auto ownerB = shapeOwners.find(shapes.second);
        if (ownerA == shapeOwners.end() || ownerB == shapeOwners.end() || ownerA->second == ownerB->second)
        {
            return;
        }
        const std::uint64_t keyA = scene::entityKey(ownerA->second);
        const std::uint64_t keyB = scene::entityKey(ownerB->second);
        const Contact contact{ContactPhase::Begin, entityOf(std::min(keyA, keyB)), entityOf(std::max(keyA, keyB)), trigger};
        if (touches.emplace(shapes, contact).second && ++contactCounts[pairOf(contact)] == 1)
        {
            contacts.push_back(contact);
        }
    }

    // A pair stopped touching: the last pair between two entities ends their contact.
    void release(const Contact& contact)
    {
        const auto count = contactCounts.find(pairOf(contact));
        if (count != contactCounts.end() && --count->second == 0)
        {
            contactCounts.erase(count);
            contacts.push_back({ContactPhase::End, contact.first, contact.second, contact.trigger});
        }
    }

    void release(b2ShapeId shapeA, b2ShapeId shapeB)
    {
        const auto touch = touches.find(shapePair(shapeA, shapeB));
        if (touch != touches.end())
        {
            release(touch->second);
            touches.erase(touch);
        }
    }

    void gatherContacts()
    {
        const b2ContactEvents events = b2World_GetContactEvents(world);
        for (int index = 0; index < events.beginCount; ++index)
        {
            hold(events.beginEvents[index].shapeIdA, events.beginEvents[index].shapeIdB, false);
        }
        for (int index = 0; index < events.endCount; ++index)
        {
            release(events.endEvents[index].shapeIdA, events.endEvents[index].shapeIdB);
        }
        const b2SensorEvents sensors = b2World_GetSensorEvents(world);
        for (int index = 0; index < sensors.beginCount; ++index)
        {
            hold(sensors.beginEvents[index].sensorShapeId, sensors.beginEvents[index].visitorShapeId, true);
        }
        for (int index = 0; index < sensors.endCount; ++index)
        {
            release(sensors.endEvents[index].sensorShapeId, sensors.endEvents[index].visitorShapeId);
        }
    }

    [[nodiscard]] const BodyRecord* dynamicBody(Entity entity) const
    {
        const auto record = bodies.find(scene::entityKey(entity));
        return record != bodies.end() && record->second.type == BodyType::Dynamic ? &record->second : nullptr;
    }
};

core::Result<std::unique_ptr<Physics2DWorld>> Physics2DWorld::create(Physics2DWorldConfig config)
{
    config.subSteps = std::clamp(config.subSteps, 1, 16);
    return std::unique_ptr<Physics2DWorld>(new Physics2DWorld(std::make_unique<Implementation>(std::move(config))));
}

Physics2DWorld::Physics2DWorld(std::unique_ptr<Implementation> implementation) noexcept
    : m_implementation(std::move(implementation))
{
}

Physics2DWorld::~Physics2DWorld() = default;

void Physics2DWorld::step(scene::Scene& scene, core::Duration delta)
{
    Implementation& world = *m_implementation;
    if (world.simulatedScene != &scene)
    {
        world.clear();
        world.simulatedScene = &scene;
    }
    const auto seconds = static_cast<float>(delta.count());
    if (seconds <= 0.0f)
    {
        return;
    }
    world.syncBodies(scene, seconds);
    world.syncCharacters(scene);
    world.syncJoints(scene);
    // Characters move against the bodies where the last step left them.
    world.moveCharacters(scene, seconds);
    b2World_Step(world.world, seconds, world.config.subSteps);
    world.breakJoints(scene);
    world.writeBodies(scene);
    world.gatherContacts();
}

void Physics2DWorld::interpolate(scene::Scene& scene, float alpha)
{
    Implementation& world = *m_implementation;
    if (world.simulatedScene != &scene)
    {
        return;
    }
    alpha = std::clamp(alpha, 0.0f, 1.0f);
    const auto place = [&](Entity entity, math::Vec2 position, std::optional<float> angle) {
        scene::WorldTransform* const transform = scene.tryGet<scene::WorldTransform>(entity);
        if (transform == nullptr)
        {
            return;
        }
        const math::Trs current = math::decomposeTrs(transform->matrix);
        math::Quat rotation = current.rotation;
        if (angle)
        {
            rotation = math::normalize(math::angleAxis(*angle - angleOf(transform->matrix), math::Vec3{0.0f, 0.0f, 1.0f}) * rotation);
        }
        transform->matrix = math::composeTrs({math::Vec3{position, current.translation.z}, rotation, current.scale});
        updateDescendants(scene, entity, transform->matrix);
    };
    for (const auto& [key, record] : world.bodies)
    {
        if (record.type == BodyType::Static)
        {
            continue;
        }
        const float turn = std::remainder(record.angle - record.previousAngle, 2.0f * 3.14159265358979f);
        place(record.owner, math::mix(record.previousPosition, record.position, alpha), record.previousAngle + turn * alpha);
    }
    for (const auto& [key, record] : world.characters)
    {
        place(record.owner, math::mix(record.previousPosition, record.position, alpha), std::nullopt);
    }
}

std::span<const Contact> Physics2DWorld::contacts() const noexcept
{
    return m_implementation->contacts;
}

std::span<const JointBreak> Physics2DWorld::brokenJoints() const noexcept
{
    return m_implementation->brokenJoints;
}

void Physics2DWorld::clearContacts() noexcept
{
    m_implementation->brokenJoints.clear();
    m_implementation->contacts.clear();
}

namespace {

struct RayQuery
{
    std::uint16_t layers = allLayers;
    Entity ignore;
    std::optional<RayHit> hit;
    float length = 1.0f;
};

float rayHit(b2ShapeId shape, b2Vec2 point, b2Vec2 normal, float fraction, void* context)
{
    auto& query = *static_cast<RayQuery*>(context);
    if ((flagsOf(shape) & triggerFlag) != 0 || !inLayers(shape, query.layers) ||
        (query.ignore.isValid() && ownerOf(shape) == query.ignore))
    {
        return -1.0f;
    }
    query.hit = RayHit{.entity = ownerOf(shape), .point = fromBox(point), .normal = fromBox(normal), .distance = fraction * query.length};
    return fraction;
}

struct OverlapQuery
{
    std::uint16_t layers = allLayers;
    Entity ignore;
    std::vector<Entity> found;
};

bool overlapHit(b2ShapeId shape, void* context)
{
    auto& query = *static_cast<OverlapQuery*>(context);
    const Entity owner = ownerOf(shape);
    if (inLayers(shape, query.layers) && (!query.ignore.isValid() || owner != query.ignore) &&
        std::ranges::find(query.found, owner) == query.found.end())
    {
        query.found.push_back(owner);
    }
    return true;
}

} // namespace

std::optional<RayHit> Physics2DWorld::raycast(math::Vec2 origin, math::Vec2 direction, float maxDistance, std::uint16_t layers,
                                              scene::Entity ignore) const
{
    const float length = math::length(direction);
    if (length <= 0.0f || maxDistance <= 0.0f)
    {
        return std::nullopt;
    }
    RayQuery query{.layers = layers, .ignore = ignore, .length = maxDistance};
    b2World_CastRay(m_implementation->world, toBox(origin), toBox(direction / length * maxDistance), Implementation::everything,
                    &rayHit, &query);
    return query.hit;
}

std::vector<scene::Entity> Physics2DWorld::overlapCircle(math::Vec2 center, float radius, std::uint16_t layers,
                                                         scene::Entity ignore) const
{
    if (radius <= 0.0f)
    {
        return {};
    }
    const b2Vec2 point = toBox(center);
    const b2ShapeProxy proxy = b2MakeProxy(&point, 1, radius);
    OverlapQuery query{.layers = layers, .ignore = ignore};
    b2World_OverlapShape(m_implementation->world, &proxy, Implementation::everything, &overlapHit, &query);
    return query.found;
}

void Physics2DWorld::addForce(scene::Entity entity, math::Vec2 force)
{
    if (const BodyRecord* const record = m_implementation->dynamicBody(entity))
    {
        b2Body_ApplyForceToCenter(record->body, toBox(force), true);
    }
}

void Physics2DWorld::addTorque(scene::Entity entity, float torque)
{
    if (const BodyRecord* const record = m_implementation->dynamicBody(entity))
    {
        b2Body_ApplyTorque(record->body, torque, true);
    }
}

void Physics2DWorld::addImpulse(scene::Entity entity, math::Vec2 impulse)
{
    if (const BodyRecord* const record = m_implementation->dynamicBody(entity))
    {
        b2Body_ApplyLinearImpulseToCenter(record->body, toBox(impulse), true);
    }
}

std::size_t Physics2DWorld::bodyCount() const noexcept
{
    return m_implementation->bodies.size() + m_implementation->characters.size();
}

std::size_t Physics2DWorld::jointCount() const noexcept
{
    return static_cast<std::size_t>(std::ranges::count_if(m_implementation->joints, [](const auto& joint) {
        return b2Joint_IsValid(joint.second.joint);
    }));
}

math::Vec2 Physics2DWorld::gravity() const noexcept
{
    return fromBox(b2World_GetGravity(m_implementation->world));
}

} // namespace devex::physics2d
