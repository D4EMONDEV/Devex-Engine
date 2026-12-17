// The triangles of lines and polygons, and how sprites, tilemaps and shapes take their place among each other.
#include "render/FramePreparation.hpp"

#include <devex/render/Shapes2D.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

namespace math = devex::math;
namespace render = devex::render;
using Catch::Matchers::WithinAbs;
using math::Vec2;
using math::Vec4;

namespace {

[[nodiscard]] float areaOf(Vec2 a, Vec2 b, Vec2 c)
{
    return std::abs((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x)) * 0.5f;
}

[[nodiscard]] float areaOf(const std::vector<Vec2>& outline, const std::vector<std::uint32_t>& triangles)
{
    float area = 0.0f;
    for (std::size_t index = 0; index + 2 < triangles.size(); index += 3)
    {
        area += areaOf(outline[triangles[index]], outline[triangles[index + 1]], outline[triangles[index + 2]]);
    }
    return area;
}

// The patches as they are drawn: two triangles each, so that what covers itself counts twice.
[[nodiscard]] float areaOf(const std::vector<render::RenderShapePatch>& patches)
{
    float area = 0.0f;
    for (const render::RenderShapePatch& patch : patches)
    {
        area += areaOf(patch.points[0], patch.points[1], patch.points[2]) + areaOf(patch.points[0], patch.points[2], patch.points[3]);
    }
    return area;
}

[[nodiscard]] std::vector<render::RenderShapePatch> lineOf(const std::vector<Vec2>& points, const render::LineShape& shape)
{
    std::vector<render::RenderShapePatch> patches;
    render::buildLine(points, shape, patches);
    return patches;
}

[[nodiscard]] render::Frustum seeing()
{
    const math::Mat4 view = math::lookAt(math::Vec3{0.0f, 0.0f, 50.0f}, math::Vec3{0.0f}, math::Vec3{0.0f, 1.0f, 0.0f});
    return render::frustumOf(math::perspective(math::radians(90.0f), 1.0f, 0.1f, 500.0f) * view);
}

[[nodiscard]] render::SpriteResources resources()
{
    return {.textureSlot = [](render::TextureHandle) { return render::noParticleTexture; },
            .materialIndex = [](render::MaterialHandle) { return 0U; },
            .canvasShader = [](render::MaterialHandle material) { return material.isValid() ? render::ShaderHandle{1, 1} : render::ShaderHandle{}; },
            .shaderBlend = [](render::ShaderHandle) { return devex::asset::ShaderBlend::Multiply; },
            .sortDistance = [](math::Vec3 point) { return 50.0f - point.z; }};
}

[[nodiscard]] render::RenderSprite standingAt(float y, std::uint32_t group, std::uint32_t block, std::uint32_t objectId, std::int32_t order = 0)
{
    render::RenderSprite sprite;
    sprite.transform = math::translate(math::Mat4{1.0f}, math::Vec3{0.0f, y, 0.0f});
    sprite.order = order;
    sprite.objectId = objectId;
    if (group != 0)
    {
        sprite.ySort = {.group = group, .y = y, .block = block};
    }
    return sprite;
}

[[nodiscard]] std::vector<std::uint32_t> drawnOrder(const render::RenderWorld& world)
{
    render::SpriteFrame frame;
    render::gatherSprites(world, seeing(), resources(), frame);
    std::vector<std::uint32_t> order;
    for (const render::GpuSprite& sprite : frame.sprites)
    {
        order.push_back(sprite.objectId);
    }
    return order;
}

} // namespace

TEST_CASE("An outline is cut into triangles that cover it once, hollow or not and whatever way it turns", "[render][shapes]")
{
    const std::vector<Vec2> square{{0.0f, 0.0f}, {2.0f, 0.0f}, {2.0f, 2.0f}, {0.0f, 2.0f}};
    CHECK(render::triangulate(square).size() == 6);
    CHECK_THAT(areaOf(square, render::triangulate(square)), WithinAbs(4.0, 1e-5));

    // An L, whose inner corner no triangle may cross, with a point in the middle of a side.
    std::vector<Vec2> corner{{0.0f, 0.0f}, {1.5f, 0.0f}, {3.0f, 0.0f}, {3.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 3.0f}, {0.0f, 3.0f}};
    CHECK_THAT(areaOf(corner, render::triangulate(corner)), WithinAbs(5.0, 1e-5));
    std::ranges::reverse(corner);
    CHECK_THAT(areaOf(corner, render::triangulate(corner)), WithinAbs(5.0, 1e-5));

    // A star of many points.
    std::vector<Vec2> star;
    double expected = 0.0;
    for (int point = 0; point < 200; ++point)
    {
        const float angle = 2.0f * std::numbers::pi_v<float> * static_cast<float>(point) / 200.0f;
        star.push_back(Vec2{std::cos(angle), std::sin(angle)} * (point % 2 == 0 ? 2.0f : 1.0f));
    }
    for (std::size_t point = 0; point < star.size(); ++point)
    {
        const Vec2 next = star[(point + 1) % star.size()];
        expected += (static_cast<double>(star[point].x) * next.y - static_cast<double>(star[point].y) * next.x) * 0.5;
    }
    CHECK_THAT(areaOf(star, render::triangulate(star)), WithinAbs(expected, 1e-3));

    CHECK(render::triangulate(std::vector<Vec2>{{0.0f, 0.0f}, {1.0f, 0.0f}}).empty());
    CHECK(render::triangulate(std::vector<Vec2>{{0.0f, 0.0f}, {1.0f, 0.0f}, {2.0f, 0.0f}}).empty());
    // One that crosses itself still ends.
    const std::vector<Vec2> crossed{{0.0f, 0.0f}, {2.0f, 2.0f}, {2.0f, 0.0f}, {0.0f, 2.5f}, {1.0f, -1.0f}};
    CHECK(render::triangulate(crossed).size() % 3 == 0);
}

TEST_CASE("A line is as long and as wide as it says, and its corners do not cover themselves", "[render][shapes]")
{
    const std::vector<Vec2> straight{{0.0f, 0.0f}, {4.0f, 0.0f}};
    const auto plain = lineOf(straight, {.width = 0.5f});
    REQUIRE(plain.size() == 1);
    CHECK_THAT(areaOf(plain), WithinAbs(2.0, 1e-5));
    // U goes along it, V from its left to its right.
    CHECK(plain[0].points[0] == Vec2{0.0f, 0.25f});
    CHECK(plain[0].uvs[0] == Vec2{0.0f, 0.0f});
    CHECK(plain[0].uvs[2] == Vec2{1.0f, 1.0f});

    // A right angle: two arms of 2 by 0.5 and the square they share.
    const std::vector<Vec2> elbow{{0.0f, 0.0f}, {2.0f, 0.0f}, {2.0f, 2.0f}};
    CHECK_THAT(areaOf(lineOf(elbow, {.width = 0.5f})), WithinAbs(2.0, 1e-4));
    // Cut across the outer corner: a triangle of half a square of 0.25 less.
    CHECK_THAT(areaOf(lineOf(elbow, {.width = 0.5f, .joint = render::ShapeJoint::Bevel})), WithinAbs(2.0 - 0.03125, 1e-4));
    const double rounded = 2.0 - 0.0625 + std::numbers::pi * 0.0625 / 4.0;
    CHECK_THAT(areaOf(lineOf(elbow, {.width = 0.5f, .joint = render::ShapeJoint::Round, .roundPrecision = 64})), WithinAbs(rounded, 1e-3));
    // The other way round the same.
    const std::vector<Vec2> right{{0.0f, 0.0f}, {2.0f, 0.0f}, {2.0f, -2.0f}};
    CHECK_THAT(areaOf(lineOf(right, {.width = 0.5f, .joint = render::ShapeJoint::Bevel})), WithinAbs(2.0 - 0.03125, 1e-4));

    // A corner sharper than its limit is cut rather than pulled out far away.
    const std::vector<Vec2> sharp{{0.0f, 0.0f}, {3.0f, 0.0f}, {0.0f, 0.3f}};
    for (const render::RenderShapePatch& patch : lineOf(sharp, {.width = 0.2f}))
    {
        for (const Vec2 point : patch.points)
        {
            CHECK(point.x < 3.3f);
        }
    }

    // A closed one: a frame of 2 by 2 whose sides are 0.2 wide.
    const std::vector<Vec2> loop{{0.0f, 0.0f}, {2.0f, 0.0f}, {2.0f, 2.0f}, {0.0f, 2.0f}};
    CHECK_THAT(areaOf(lineOf(loop, {.closed = true, .width = 0.2f})), WithinAbs(2.2 * 2.2 - 1.8 * 1.8, 1e-4));
}

TEST_CASE("The ends, the width and the colours of a line follow what it asks", "[render][shapes]")
{
    const std::vector<Vec2> straight{{0.0f, 0.0f}, {4.0f, 0.0f}};
    CHECK_THAT(areaOf(lineOf(straight, {.width = 0.5f, .beginCap = render::ShapeCap::Box, .endCap = render::ShapeCap::Box})),
               WithinAbs(2.25, 1e-5));
    const auto rounded = lineOf(straight, {.width = 1.0f, .beginCap = render::ShapeCap::Round, .endCap = render::ShapeCap::Round, .roundPrecision = 64});
    CHECK_THAT(areaOf(rounded), WithinAbs(4.0 + std::numbers::pi * 0.25, 1e-3));
    float lowest = 0.0f;
    float highest = 0.0f;
    for (const render::RenderShapePatch& patch : rounded)
    {
        for (const Vec2 point : patch.points)
        {
            lowest = std::min(lowest, point.x);
            highest = std::max(highest, point.x);
        }
    }
    CHECK_THAT(lowest, WithinAbs(-0.5, 1e-3));
    CHECK_THAT(highest, WithinAbs(4.5, 1e-3));

    // Thinner towards its end, with the points between that show it.
    const auto tapered = lineOf(straight, {.width = 1.0f, .widthAt = [](float share) { return 1.0f - share; }});
    CHECK(tapered.size() > 8);
    CHECK_THAT(areaOf(tapered), WithinAbs(2.0, 1e-3));

    // Three colours: the middle one falls on a point of its own.
    const std::array<Vec4, 3> colors{Vec4{1.0f, 0.0f, 0.0f, 1.0f}, Vec4{0.0f, 1.0f, 0.0f, 1.0f}, Vec4{0.0f, 0.0f, 1.0f, 0.0f}};
    const auto colored = lineOf(straight, {.width = 1.0f, .gradient = colors});
    REQUIRE(colored.size() == 2);
    CHECK(colored[0].colors[0] == colors[0]);
    CHECK(colored[0].colors[1] == colors[1]);
    CHECK(colored[1].colors[0] == colors[1]);
    CHECK(colored[1].colors[2] == colors[2]);

    // A texture repeats every tile; around a loop, a whole number of times.
    CHECK_THAT(lineOf(straight, {.width = 1.0f, .tileLength = 0.5f})[0].uvs[1].x, WithinAbs(8.0, 1e-5));
    const std::vector<Vec2> loop{{0.0f, 0.0f}, {2.0f, 0.0f}, {2.0f, 2.0f}, {0.0f, 2.0f}};
    CHECK_THAT(lineOf(loop, {.closed = true, .width = 0.1f, .tileLength = 1.1f}).back().uvs[1].x, WithinAbs(7.0, 1e-4));

    // Nothing to draw.
    CHECK(lineOf({{1.0f, 1.0f}, {1.0f, 1.0f}}, {}).empty());
    CHECK(lineOf(straight, {.width = 0.0f}).empty());
    // A line that comes back over itself has no side to its turn: it still draws.
    CHECK_FALSE(lineOf({{0.0f, 0.0f}, {2.0f, 0.0f}, {0.0f, 0.0f}}, {.width = 0.5f, .joint = render::ShapeJoint::Round}).empty());
}

TEST_CASE("Under a Y sort, what stands lower draws later, and each block keeps together", "[render][sprites][shapes]")
{
    render::RenderWorld world;
    // A tree at the top, a hero of two sprites in front of it, whose sword is above his body, and a bush at his feet.
    world.sprites = {standingAt(-2.0f, 9, 3, 30), standingAt(0.5f, 9, 2, 21, 1), standingAt(0.0f, 9, 2, 20), standingAt(3.0f, 9, 1, 10)};
    world.sprites[1].ySort.y = 0.0f;
    CHECK(drawnOrder(world) == std::vector<std::uint32_t>{10, 20, 21, 30});

    // What is not under it goes before or after the whole group, by its order.
    world.sprites.push_back(standingAt(-9.0f, 0, 0, 1, -1));
    world.sprites.push_back(standingAt(9.0f, 0, 0, 99, 1));
    CHECK(drawnOrder(world) == std::vector<std::uint32_t>{1, 10, 20, 21, 30, 99});

    // The rows of a tilemap stand each on their own bottom edge, the hero between two of them.
    world.sprites = {standingAt(0.5f, 9, 2, 20)};
    render::RenderTilemap walls;
    walls.tiles = render::makeTiles({render::makeTileBlock({{.center = {0.5f, 0.5f}, .ground = 0.0f}, {.center = {0.5f, 1.5f}, .ground = 1.0f}, {.center = {1.5f, 0.5f}, .ground = 0.0f}})}, false);
    walls.ySort = {.group = 9, .y = 0.0f, .block = 4};
    walls.sortRows = true;
    walls.objectId = 40;
    world.tilemaps.push_back(walls);
    CHECK(drawnOrder(world) == std::vector<std::uint32_t>{40, 20, 40, 40});
    world.tilemaps[0].sortRows = false;
    CHECK(drawnOrder(world) == std::vector<std::uint32_t>{20, 40, 40, 40});
}

TEST_CASE("Shapes are pieces among the sprites, and each way to blend has its equation", "[render][sprites][shapes]")
{
    render::RenderWorld world;
    const std::vector<Vec2> elbow{{0.0f, 0.0f}, {2.0f, 0.0f}, {2.0f, 2.0f}};
    render::buildLine(elbow, {.width = 0.5f, .joint = render::ShapeJoint::Bevel, .faded = true}, world.shapePatches);
    world.shapes.push_back({.color = {0.5f, 0.5f, 0.5f, 0.5f},
                            .patchCount = static_cast<std::uint32_t>(world.shapePatches.size()),
                            .low = {-1.0f, -1.0f},
                            .high = {3.0f, 3.0f},
                            .clampAcross = true,
                            .blend = render::SpriteBlend::Premultiplied,
                            .objectId = 5});
    render::RenderSprite sprite;
    sprite.blend = render::SpriteBlend::Subtract;
    sprite.order = 1;
    world.sprites.push_back(sprite);
    // By its alpha, it follows its shader, which multiplies here.
    sprite.blend = render::SpriteBlend::Alpha;
    sprite.lit = true;
    sprite.order = 2;
    sprite.material = render::MaterialHandle{1, 1};
    world.sprites.push_back(sprite);
    sprite.blend = render::SpriteBlend::Additive;
    sprite.order = 3;
    world.sprites.push_back(sprite);

    render::SpriteFrame frame;
    render::gatherSprites(world, seeing(), resources(), frame);
    REQUIRE(frame.batches.size() == 4);
    CHECK(frame.batches[0].kind == render::SpriteSource::Shape);
    REQUIRE(frame.sprites.size() == world.shapePatches.size() + 3);
    const render::GpuSprite& piece = frame.sprites[0];
    CHECK((piece.flags & 3U) == render::spriteShape);
    CHECK((piece.flags & render::spritePremultiplied) != 0);
    CHECK((piece.flags & render::spriteClampAcross) != 0);
    CHECK((piece.flags & (render::patchSecondEdge << render::spriteFadedEdgesShift)) != 0);
    CHECK(piece.color == Vec4{0.25f, 0.25f, 0.25f, 0.5f});
    CHECK(piece.cornerColors[0] == 0xFFFFFFFFU);

    using Equation = render::SpriteEquation;
    const std::size_t after = world.shapePatches.size();
    CHECK(frame.equations[0] == Equation::Cover);
    CHECK(frame.equations[after] == Equation::Subtract);
    CHECK(frame.equations[after + 1] == Equation::Multiply);
    CHECK((frame.sprites[after + 1].flags & render::spriteUnshaded) != 0);
    CHECK((frame.sprites[after + 1].flags & render::spriteLit) == 0);
    CHECK(frame.equations[after + 2] == Equation::Cover);
    CHECK((frame.sprites[after + 2].flags & render::spriteAdditive) != 0);
}
