#include <devex/scene/Components.hpp>
#include <devex/scene/Scene.hpp>
#include <devex/scene/SceneSerializer.hpp>
#include <devex/scene/TilemapComponents.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <optional>
#include <string>

using Catch::Matchers::WithinAbs;
using devex::math::IVec2;
using devex::scene::TileGrid;
using devex::scene::Tilemap;

TEST_CASE("A tile grid keeps its cells in blocks, negative ones included", "[scene][tilemap]")
{
    TileGrid grid;
    grid.set({0, 0}, 1);
    grid.set({15, 15}, 2);
    grid.set({16, 0}, 3);
    grid.set({-1, -1}, 4 | devex::scene::tileFlipX);
    grid.set({-17, 3}, 5);
    CHECK(grid.at({0, 0}) == 1);
    CHECK(grid.at({15, 15}) == 2);
    CHECK(grid.at({16, 0}) == 3);
    CHECK(devex::scene::tileIdOf(grid.at({-1, -1})) == 4);
    CHECK((grid.at({-1, -1}) & devex::scene::tileFlipX) != 0);
    CHECK(grid.at({1, 0}) == 0);
    CHECK(grid.count() == 5);
    const auto bounds = grid.bounds();
    REQUIRE(bounds.has_value());
    CHECK(bounds->first == IVec2{-17, -1});
    CHECK(bounds->second == IVec2{16, 15});

    // Written as one block per 16 by 16 cells, by rows then columns, and read back the same.
    Tilemap tilemap;
    grid.write(tilemap);
    REQUIRE(tilemap.blocks.size() == 4);
    CHECK(tilemap.blocks[0].starts_with("-1,-1:"));
    CHECK(tilemap.blocks[1].starts_with("-2,0:"));
    CHECK(tilemap.blocks[1].size() == 5 + 684);
    const TileGrid read = TileGrid::read(tilemap);
    CHECK(read == grid);
    CHECK(read.cells().size() == 5);

    // An emptied block goes away.
    grid.set({16, 0}, 0);
    grid.write(tilemap);
    CHECK(tilemap.blocks.size() == 3);
    grid.clear();
    CHECK(grid.count() == 0);
    CHECK_FALSE(grid.bounds().has_value());
}

TEST_CASE("Single cells change without decoding the whole map, and bad blocks are skipped", "[scene][tilemap]")
{
    Tilemap tilemap;
    devex::scene::setTile(tilemap, {3, 4}, 7);
    devex::scene::setTile(tilemap, {40, -2}, 9);
    CHECK(devex::scene::tileAt(tilemap, {3, 4}) == 7);
    CHECK(devex::scene::tileAt(tilemap, {40, -2}) == 9);
    CHECK(devex::scene::tileAt(tilemap, {5, 5}) == 0);
    CHECK(tilemap.blocks.size() == 2);
    devex::scene::setTile(tilemap, {3, 4}, 0);
    CHECK(tilemap.blocks.size() == 1);

    tilemap.blocks.push_back("not a block");
    tilemap.blocks.push_back("1,1:AAAA");
    const TileGrid grid = TileGrid::read(tilemap);
    CHECK(grid.skippedBlocks() == 2);
    CHECK(grid.count() == 1);
}

TEST_CASE("Cells are found under points of the world and have their middle there", "[scene][tilemap]")
{
    const Tilemap tilemap{.cellSize = {0.5f, 2.0f}};
    const devex::math::Mat4 world = devex::math::translate(devex::math::Mat4{1.0f}, devex::math::Vec3{10.0f, -4.0f, 3.0f});
    CHECK(devex::scene::cellAt(tilemap, world, {10.1f, -3.9f, 3.0f}) == IVec2{0, 0});
    CHECK(devex::scene::cellAt(tilemap, world, {11.2f, 0.5f, 3.0f}) == IVec2{2, 2});
    CHECK(devex::scene::cellAt(tilemap, world, {9.9f, -4.1f, 3.0f}) == IVec2{-1, -1});
    const devex::math::Vec3 center = devex::scene::cellCenter(tilemap, world, {2, 2});
    CHECK_THAT(center.x, WithinAbs(11.25, 1e-5));
    CHECK_THAT(center.y, WithinAbs(1.0, 1e-5));
    CHECK_THAT(center.z, WithinAbs(3.0, 1e-5));
}

TEST_CASE("Tilemaps are saved with their cells and loaded back", "[scene][tilemap]")
{
    devex::scene::Scene scene;
    const devex::scene::Entity entity = scene.createEntity("Level");
    scene.add<devex::scene::Transform>(entity);
    Tilemap tilemap{.cellSize = {0.5f, 0.5f}, .sortingLayer = "Foreground", .order = 2};
    for (int x = -3; x < 20; ++x)
    {
        devex::scene::setTile(tilemap, {x, 0}, static_cast<std::uint32_t>(1 + (x & 3)));
    }
    scene.add<Tilemap>(entity, tilemap);

    const std::string text = devex::scene::saveScene(scene);
    CHECK(text.find("blocks = list(\"-1,0:") != std::string::npos);
    auto loaded = devex::scene::loadScene(text);
    REQUIRE(loaded.has_value());
    const devex::scene::Entity again = loaded->findEntity(scene.uuid(entity));
    REQUIRE(again.isValid());
    const Tilemap& read = loaded->get<Tilemap>(again);
    CHECK(read.blocks == tilemap.blocks);
    CHECK(read.sortingLayer == "Foreground");
    CHECK(devex::scene::tileAt(read, {19, 0}) == 4);
    CHECK(TileGrid::read(read).count() == 23);
}

TEST_CASE("Turned tiles take four bytes a cell, and the other blocks keep two", "[scene][tilemap]")
{
    using namespace devex::scene;
    Tilemap tilemap;
    setTile(tilemap, {0, 0}, 5);
    setTile(tilemap, {20, 0}, turnedTile(6, 1));
    REQUIRE(tilemap.blocks.size() == 2);
    CHECK(tilemap.blocks[0].starts_with("0,0:"));
    CHECK(tilemap.blocks[1].starts_with("1,0,32:"));
    CHECK(blockPlace(tilemap.blocks[1]) == IVec2{1, 0});
    CHECK_FALSE(blockPlace("nothing").has_value());
    CHECK(tileAt(tilemap, {20, 0}) == (6 | tileTransposed | tileFlipX));
    CHECK(TileGrid::read(tilemap).count() == 2);
    REQUIRE(blockCells(tilemap.blocks[1]).size() == 1);
    CHECK(blockCells(tilemap.blocks[1]).front() == TileCell{.cell = {20, 0}, .value = turnedTile(6, 1)});
    // Set straight again, its block is as it would always have been.
    setTile(tilemap, {20, 0}, 6);
    CHECK(tilemap.blocks[1].starts_with("1,0:"));
}

TEST_CASE("Tiles turn by quarters and mirror as they are seen", "[scene][tilemap]")
{
    using namespace devex::scene;
    for (const std::uint32_t mirror : {0U, tileFlipX, tileFlipY, tileFlipX | tileFlipY})
    {
        const std::uint32_t cell = 9 | mirror;
        CHECK(turnedTile(cell, 4) == cell);
        CHECK(turnedTile(turnedTile(cell, 1), 3) == cell);
        CHECK(turnedTile(cell, -1) == turnedTile(cell, 3));
        CHECK(turnedTile(cell, 2) == mirroredTile(cell, true, true));
        // A quarter takes what was on the right to the top, wherever the tile already had it.
        const devex::math::Vec2 before = turnedPoint(cell, {0.5f, 0.25f});
        const devex::math::Vec2 after = turnedPoint(turnedTile(cell, 1), {0.5f, 0.25f});
        CHECK(after == devex::math::Vec2{-before.y, before.x});
        const devex::math::Vec2 mirrored = turnedPoint(mirroredTile(turnedTile(cell, 1), true, false), {0.5f, 0.25f});
        CHECK(mirrored == devex::math::Vec2{-after.x, after.y});
    }
}

TEST_CASE("Cells of every shape find their points, their neighbours and their way back", "[scene][tilemap]")
{
    using namespace devex::asset;
    for (const TileGridShape& shape :
         {TileGridShape{}, TileGridShape{TileShape::Isometric}, TileGridShape{TileShape::Isometric, TileLayout::Staggered},
          TileGridShape{.shape = TileShape::HalfOffset}, TileGridShape{.shape = TileShape::HalfOffset, .axis = TileAxis::Vertical},
          TileGridShape{.shape = TileShape::Hexagon}, TileGridShape{.shape = TileShape::Hexagon, .axis = TileAxis::Vertical}})
    {
        CAPTURE(shape.shape, shape.layout, shape.axis);
        for (int y = -5; y <= 5; ++y)
        {
            for (int x = -5; x <= 5; ++x)
            {
                const IVec2 cell{x, y};
                CAPTURE(x, y);
                const devex::math::Vec2 middle = shape.middleOf(cell);
                REQUIRE(shape.cellAt(middle) == cell);
                // Just inside of each corner and of each side, still the cell; just past a side, the cell across.
                for (const devex::math::Vec2 corner : shape.outline())
                {
                    REQUIRE(shape.cellAt(middle + corner * 0.98f) == cell);
                }
                int sides = 0;
                for (std::size_t index = 0; index < tileNeighborCount; ++index)
                {
                    const auto way = static_cast<TileNeighbor>(index);
                    const std::optional<IVec2> across = shape.neighborOf(cell, way);
                    if (!shape.isSide(way))
                    {
                        CHECK(across.has_value() == shape.isCorner(way));
                        continue;
                    }
                    ++sides;
                    REQUIRE(across.has_value());
                    CHECK(shape.cellAt(middle + shape.directionOf(way) * 1.02f) == *across);
                    CHECK(shape.neighborOf(*across, static_cast<TileNeighbor>((index + 4) % tileNeighborCount)) == cell);
                    // Both name the same side, whose middle is where they meet.
                    const devex::math::Vec2 met = shape.middleOf(*across) + shape.directionOf(static_cast<TileNeighbor>((index + 4) % tileNeighborCount));
                    CHECK_THAT(devex::math::length(met - middle - shape.directionOf(way)), WithinAbs(0.0, 1e-4));
                    const auto [from, to] = shape.sideOf(way);
                    CHECK_THAT(devex::math::length((from + to) * 0.5f - shape.directionOf(way)), WithinAbs(0.0, 1e-4));
                }
                CHECK(sides == (shape.hasSixSides() ? 6 : 4));
                // What is drawn around a cell keeps its drawing around another.
                for (const IVec2 to : {IVec2{0, 0}, IVec2{3, 1}, IVec2{-2, -3}, IVec2{1, 4}})
                {
                    const IVec2 moved = shape.moved(cell, to);
                    CHECK_THAT(devex::math::length((shape.middleOf(moved) - shape.middleOf(to)) - (middle - shape.middleOf({0, 0}))), WithinAbs(0.0, 1e-4));
                    CHECK(shape.relativeTo(moved, to) == cell);
                }
            }
        }
    }
}

TEST_CASE("A stamp keeps its drawing wherever it is put, turned and mirrored", "[scene][tilemap]")
{
    using namespace devex::scene;
    using devex::asset::TileGridShape;
    using devex::asset::TileShape;
    const devex::asset::TileStamp stamp{.name = "Corner", .cells = {{{0, 0}, 1}, {{1, 0}, 2}, {{0, 1}, 3}}};
    Tilemap tilemap;
    setTile(tilemap, {5, 5}, 8);
    placeStamp(tilemap, {}, stamp, {4, 4});
    CHECK(tileAt(tilemap, {4, 4}) == 1);
    CHECK(tileAt(tilemap, {5, 4}) == 2);
    CHECK(tileAt(tilemap, {4, 5}) == 3);
    // What the stamp leaves empty stays.
    CHECK(tileAt(tilemap, {5, 5}) == 8);

    const devex::asset::TileStamp turned = turnedStamp(stamp, {}, 1);
    CHECK(turned.cells[1].first == IVec2{0, 1});
    CHECK(turned.cells[1].second == turnedTile(2, 1));
    CHECK(turned.cells[2].first == IVec2{-1, 0});
    const devex::asset::TileStamp mirrored = mirroredStamp(stamp, {}, true, false);
    CHECK(mirrored.cells[1].first == IVec2{-1, 0});
    CHECK(mirrored.cells[1].second == mirroredTile(2, true, false));
    // Hexagons do not turn by quarters, but mirror.
    const TileGridShape hexagons{.shape = TileShape::Hexagon};
    CHECK(turnedStamp(stamp, hexagons, 1) == stamp);
    const devex::asset::TileStamp hexagon = mirroredStamp(stamp, hexagons, true, false);
    CHECK(hexagon.cells[2].first == IVec2{-1, 1});
}
