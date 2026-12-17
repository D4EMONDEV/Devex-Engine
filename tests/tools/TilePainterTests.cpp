#include "tools/TileBrushes.hpp"
#include "tools/TilePainting.hpp"
#include "tools/ToolsState.hpp"

#include <devex/scene/Camera2DComponents.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/TilemapComponents.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <map>
#include <set>
#include <vector>

using namespace devex;
using namespace devex::tools::detail;
using asset::TileAxis;
using asset::TileGridShape;
using asset::TileLayout;
using asset::TileShape;
using math::IVec2;
using math::Vec2;

namespace {

constexpr std::array<TileGridShape, 7> everyShape{{
    {},
    {.shape = TileShape::Isometric, .layout = TileLayout::Diamond},
    {.shape = TileShape::Isometric, .layout = TileLayout::Staggered},
    {.shape = TileShape::HalfOffset, .axis = TileAxis::Horizontal},
    {.shape = TileShape::HalfOffset, .axis = TileAxis::Vertical},
    {.shape = TileShape::Hexagon, .axis = TileAxis::Horizontal},
    {.shape = TileShape::Hexagon, .axis = TileAxis::Vertical},
}};

[[nodiscard]] bool touch(const TileGridShape& shape, IVec2 one, IVec2 other, bool corners)
{
    for (std::size_t index = 0; index < asset::tileNeighborCount; ++index)
    {
        const auto way = static_cast<asset::TileNeighbor>(index);
        if ((shape.isSide(way) || (corners && shape.isCorner(way))) && shape.neighborOf(one, way) == other)
        {
            return true;
        }
    }
    return false;
}

using Cells = std::map<std::pair<int, int>, std::uint32_t>;

[[nodiscard]] Cells cellsOf(const scene::Tilemap& tilemap)
{
    Cells cells;
    for (const scene::TileCell& cell : scene::TileGrid::read(tilemap).cells())
    {
        cells[{cell.cell.x, cell.cell.y}] = cell.value;
    }
    return cells;
}

// A view of a tilemap painted by a mouse that is not there: 100 pixels a meter, the origin in the middle.
struct Painting
{
    explicit Painting(asset::TilesetData tiles = {.tiles = {{.id = 1}, {.id = 2}, {.id = 3}, {.id = 4}}})
        : tileset(std::make_shared<const asset::TilesetData>(std::move(tiles)))
    {
        state.tilesets = [this](asset::AssetId id) { return id == tilesetId ? tileset : nullptr; };
        map = scene.createEntity("Ground");
        scene.add<scene::Transform>(map);
        scene.add<scene::Tilemap>(map, scene::Tilemap{.tileset = tilesetId});
        scene.updateTransforms();
        state.selection.set(scene.uuid(map));
        state.viewportFocused = true;
        // As the panel does: a brush of another tileset is dropped.
        followTileset(state.tilePainter, tilemap());
    }

    bool frame(bool down, bool hovered = true)
    {
        platform.pollEvents([](const platform::Event&) {});
        auto& input = const_cast<platform::Input&>(platform.toolsInput());
        input.moveMouse(mouse, {});
        input.setMouseButtonDown(platform::MouseButton::Left, down);
        input.setKeyDown(platform::Key::LeftControl, ctrl);
        input.setKeyDown(platform::Key::LeftShift, shift);
        for (const platform::Key each : {platform::Key::Delete, platform::Key::Escape})
        {
            input.setKeyDown(each, key == each);
        }
        time += 0.5;
        state.input.begin(input, time, 0.05f);
        return handleTilePainting(state, scene, view, mouse, hovered);
    }
    void to(IVec2 cell)
    {
        const Vec2 at = tileset->grid.middleOf(cell) * tilemap().cellSize;
        mouse = {400.0f + at.x * 100.0f, 300.0f - at.y * 100.0f};
    }
    void drag(IVec2 from, IVec2 through)
    {
        to(from);
        frame(true);
        to(through);
        frame(true);
        frame(false);
    }
    void click(IVec2 cell)
    {
        to(cell);
        frame(true);
        frame(false);
    }
    void press(platform::Key wanted)
    {
        key = wanted;
        frame(false);
        key.reset();
        frame(false);
    }
    [[nodiscard]] scene::Tilemap& tilemap()
    {
        return scene.get<scene::Tilemap>(map);
    }
    [[nodiscard]] Cells cells()
    {
        return cellsOf(tilemap());
    }
    TilePainter& with(TileTool tool, std::vector<std::pair<IVec2, std::uint32_t>> brush)
    {
        state.tilePainter.brush.cells = std::move(brush);
        state.tilePainter.tool = tool;
        return state.tilePainter;
    }

    platform::Platform platform = platform::Platform::create().value();
    platform::Window window = platform.createWindow({.width = 800, .height = 600, .vulkan = true, .hidden = true}).value();
    render::Renderer renderer = render::Renderer::create(platform, window, {.validation = true}).value();
    ToolsState state{platform, window, renderer, tools::ToolsMode::Editor};
    const asset::AssetId tilesetId = asset::AssetId::generate();
    std::shared_ptr<const asset::TilesetData> tileset;
    scene::Scene scene;
    scene::Entity map;
    const ViewportView view{.view = math::inverse(math::translate(math::Mat4{1.0f}, math::Vec3{0.0f, 0.0f, 10.0f})),
                            .size = {800.0f, 600.0f},
                            .orthographic = true,
                            .orthographicSize = 3.0f};
    Vec2 mouse{0.0f};
    double time = 0.0;
    bool ctrl = false;
    bool shift = false;
    std::optional<platform::Key> key;
};

} // namespace

TEST_CASE("Lines and paths of tiles go from a cell to another without gaps, whatever the shape of the cells", "[tools][tilepainter]")
{
    for (const TileGridShape& shape : everyShape)
    {
        for (const IVec2 from : {IVec2{0, 0}, IVec2{-3, 5}, IVec2{1, -2}})
        {
            for (const IVec2 to : {IVec2{0, 0}, IVec2{6, 1}, IVec2{-5, -7}, IVec2{2, 9}, IVec2{-4, 4}, IVec2{1, -9}})
            {
                const std::vector<IVec2> line = cellsBetween(shape, from, to);
                REQUIRE(line.front() == from);
                REQUIRE(line.back() == to);
                for (std::size_t index = 1; index < line.size(); ++index)
                {
                    REQUIRE(touch(shape, line[index - 1], line[index], true));
                }
                const std::vector<IVec2> path = stepsBetween(shape, from, to);
                REQUIRE(path.front() == from);
                REQUIRE(path.back() == to);
                for (std::size_t index = 1; index < path.size(); ++index)
                {
                    REQUIRE(touch(shape, path[index - 1], path[index], false));
                }
                // No detour.
                CHECK(path.size() <= line.size() * 2 + 1);
            }
        }
    }
}

TEST_CASE("A region of tiles spreads through the sides of its cells, and empty ones stay inside the map", "[tools][tilepainter]")
{
    for (const TileGridShape& shape : everyShape)
    {
        // A ring of tiles around a cell, through its sides and its corners.
        scene::TileGrid grid;
        const IVec2 center{2, 3};
        std::size_t around = 0;
        for (std::size_t index = 0; index < asset::tileNeighborCount; ++index)
        {
            if (const auto neighbor = shape.neighborOf(center, static_cast<asset::TileNeighbor>(index)))
            {
                grid.set(*neighbor, 1);
                ++around;
            }
        }
        const auto same = [](std::uint32_t wanted) { return [wanted](std::uint32_t cell) { return cell == wanted; }; };
        CHECK(regionOf(grid, shape, center, same(0)).size() == 1);
        CHECK(regionOf(grid, shape, {40, 40}, same(0)).size() == 1);
        const auto first = shape.neighborOf(center, shape.axis == TileAxis::Vertical && shape.hasSixSides() ? asset::TileNeighbor::Top : asset::TileNeighbor::Right);
        REQUIRE(first);
        CHECK(regionOf(grid, shape, *first, same(1)).size() == around);

        // The outline of one cell is its own; that of a cell and its neighbour leaves out the side between them.
        const std::size_t sides = outlineOf(shape, std::array{center}).size();
        CHECK(sides == (shape.hasSixSides() ? 6U : 4U));
        for (std::size_t index = 0; index < asset::tileNeighborCount; ++index)
        {
            const auto way = static_cast<asset::TileNeighbor>(index);
            if (shape.isSide(way))
            {
                CHECK(outlineOf(shape, std::array{center, *shape.neighborOf(center, way)}).size() == sides * 2 - 2);
            }
        }
    }
}

TEST_CASE("A brush of several tiles repeats around the cell a stroke starts at", "[tools][tilepainter]")
{
    const asset::TileStamp stamp{.cells = {{{0, 0}, 1}, {{1, 0}, 2}, {{0, 1}, 3}}};
    for (const TileGridShape& shape : everyShape)
    {
        const TileBrush brush{.shape = shape, .stamp = &stamp, .anchor = {5, 3}};
        CHECK(brush.at({5, 3}) == 1);
        for (const auto& [place, value] : stamp.cells)
        {
            CHECK(brush.at(shape.moved(place, {5, 3})) == value);
            // Two by two further, the same drawing again.
            CHECK(brush.at(shape.moved(place + IVec2{2, -4}, {5, 3})) == value);
        }
        CHECK(brush.at(shape.moved({1, 1}, {5, 3})) == 0);
        const std::vector<IVec2> around = brush.around({5, 3});
        CHECK(around.size() == 3);
        CHECK(std::ranges::find(around, IVec2{5, 3}) != around.end());

        // What is empty in the stamp leaves the map as it is.
        scene::TileGrid grid;
        grid.set(shape.moved({1, 1}, {5, 3}), 9);
        brush.paint(grid, std::array{IVec2{5, 3}, shape.moved({1, 0}, {5, 3}), shape.moved({0, 1}, {5, 3}), shape.moved({1, 1}, {5, 3})});
        CHECK(grid.count() == 4);
        CHECK(grid.at(shape.moved({1, 1}, {5, 3})) == 9);
        // Copied, it is the stamp again, wherever it was.
        grid.set(shape.moved({1, 1}, {5, 3}), 0);
        std::vector<IVec2> cells;
        for (const scene::TileCell& cell : grid.cells())
        {
            cells.push_back(cell.cell);
        }
        const asset::TileStamp copied = centered(stampOf(grid, shape, cells), shape);
        scene::TileGrid pasted;
        scene::placeStamp(pasted, shape, copied, {-4, 7});
        CHECK(pasted.count() == 3);
    }
}

TEST_CASE("A scattered brush follows the probabilities of its tiles, the same way for the same seed", "[tools][tilepainter]")
{
    const asset::TilesetData tileset{.tiles = {{.id = 1, .probability = 3.0f}, {.id = 2}, {.id = 3, .probability = 0.0f}}};
    const asset::TileStamp stamp{.cells = {{{0, 0}, 1}, {{1, 0}, 2}, {{2, 0}, 3}}};
    const TileBrush brush{.stamp = &stamp, .scatter = true, .seed = 7, .tileset = &tileset};
    TileBrush other = brush;
    other.seed = 8;
    std::array<int, 4> counts{};
    int moved = 0;
    for (const IVec2 cell : cellsWithin({-30, -30}, {29, 29}))
    {
        const std::uint32_t tile = brush.at(cell);
        REQUIRE(tile >= 1);
        REQUIRE(tile <= 2);
        ++counts[tile];
        moved += other.at(cell) != tile ? 1 : 0;
        CHECK(brush.at(cell) == tile);
    }
    CHECK(counts[1] > 2500);
    CHECK(counts[1] < 2900);
    CHECK(moved > 800);
    CHECK(brush.around({3, 3}) == std::vector{IVec2{3, 3}});
}

TEST_CASE("The tools of the Tiles panel paint, fill, erase and pick, a step of the history at a time", "[tools][tilepainter][gpu]")
{
    Painting painting;
    ToolsState& state = painting.state;
    // Without a tool, the view selects as usual.
    CHECK_FALSE(painting.frame(false));

    painting.with(TileTool::Paint, {{{0, 0}, 1}});
    painting.drag({-2, 0}, {1, 0});
    CHECK(painting.cells() == Cells{{{-2, 0}, 1}, {{-1, 0}, 1}, {{0, 0}, 1}, {{1, 0}, 1}});
    CHECK(state.history.undoCount() == 1);

    painting.with(TileTool::Rectangle, {{{0, 0}, 2}});
    painting.drag({1, 1}, {0, 2});
    CHECK(painting.cells().size() == 8);
    CHECK(state.history.undoCount() == 2);

    painting.with(TileTool::Line, {{{0, 0}, 3}});
    painting.drag({-2, -2}, {1, 1});
    CHECK(painting.cells().at({-1, -1}) == 3);
    CHECK(painting.cells().at({1, 1}) == 3);
    CHECK(painting.cells().at({0, 0}) == 3);

    // Filled: the cells like the one clicked that touch it, through their sides.
    painting.with(TileTool::Fill, {{{0, 0}, 4}});
    painting.click({1, 2});
    CHECK(painting.cells().at({0, 1}) == 4);
    CHECK(painting.cells().at({1, 2}) == 4);
    CHECK(painting.cells().at({1, 1}) == 3);
    CHECK(painting.cells().at({1, 0}) == 1);

    // Ctrl picks the tile of a cell, turned as it is there, and Shift erases, whatever the tool.
    painting.with(TileTool::Paint, {{{0, 0}, 1 | scene::tileTransposed | scene::tileFlipX}});
    painting.click({2, -2});
    painting.with(TileTool::Line, {{{0, 0}, 3}});
    painting.ctrl = true;
    painting.click({2, -2});
    painting.ctrl = false;
    REQUIRE(state.tilePainter.brush.cells.size() == 1);
    CHECK(state.tilePainter.brush.cells.front().second == (1 | scene::tileTransposed | scene::tileFlipX));
    CHECK(state.tilePainter.tool == TileTool::Line);
    const std::size_t steps = state.history.undoCount();
    painting.shift = true;
    painting.click({2, -2});
    painting.shift = false;
    CHECK_FALSE(painting.cells().contains({2, -2}));
    CHECK(state.history.undoCount() == steps + 1);
    REQUIRE(state.history.undo(painting.scene).has_value());
    CHECK(painting.cells().contains({2, -2}));

    // The Pick tool takes the tiles of a rectangle and paints with them from then on.
    painting.with(TileTool::Pick, {});
    painting.drag({0, 1}, {1, 2});
    CHECK(state.tilePainter.brush.cells.size() == 4);
    CHECK(state.tilePainter.tool == TileTool::Paint);
    painting.with(TileTool::Erase, {});
    painting.drag({-3, 0}, {3, 0});
    CHECK(std::ranges::none_of(painting.cells(), [](const auto& cell) { return cell.first.second == 0; }));

    // Nothing changes without a change, and Escape puts the tool down.
    const std::size_t before = state.history.undoCount();
    painting.drag({-3, 0}, {3, 0});
    CHECK(state.history.undoCount() == before);
    painting.press(platform::Key::Escape);
    CHECK(state.tilePainter.tool == TileTool::None);
}

TEST_CASE("Tiles selected in the view move, copy, turn, go and come back, a step of the history at a time", "[tools][tilepainter][gpu]")
{
    Painting painting;
    ToolsState& state = painting.state;
    painting.with(TileTool::Paint, {{{0, 0}, 1}});
    painting.click({0, 0});
    painting.with(TileTool::Paint, {{{0, 0}, 2}});
    painting.click({1, 0});
    painting.with(TileTool::Paint, {{{0, 0}, 3}});
    painting.click({2, 2});

    painting.with(TileTool::Select, {});
    painting.drag({0, 0}, {1, 1});
    CHECK(selectedCells(state, painting.scene).size() == 2);
    CHECK(state.history.undoCount() == 3);
    // A drag from one of them takes them all.
    painting.drag({0, 0}, {-2, 1});
    CHECK(painting.cells() == Cells{{{-2, 1}, 1}, {{-1, 1}, 2}, {{2, 2}, 3}});
    CHECK(state.history.undoCount() == 4);
    // With Ctrl, a copy goes, and the cells stay.
    painting.ctrl = true;
    painting.drag({-2, 1}, {-2, -1});
    painting.ctrl = false;
    CHECK(painting.cells().size() == 5);
    CHECK(painting.cells().at({-1, -1}) == 2);
    CHECK(selectedCells(state, painting.scene).size() == 2);

    // Turned by a quarter to the left around the first of them, the second goes over it.
    turnTiles(state, painting.scene, 1);
    CHECK(painting.cells().at({-2, 0}) == scene::turnedTile(2, 1));
    CHECK(painting.cells().at({-2, -1}) == scene::turnedTile(1, 1));
    CHECK(painting.cells().size() == 5);
    turnTiles(state, painting.scene, -1);
    CHECK(painting.cells().at({-1, -1}) == 2);
    mirrorTiles(state, painting.scene, true, false);
    CHECK(painting.cells().size() == 5);

    // Delete empties them, and leaves the entity.
    painting.press(platform::Key::Delete);
    CHECK(painting.cells().size() == 3);
    CHECK(selectedCells(state, painting.scene).empty());
    CHECK(state.tilePainter.takesKeys);
    const std::size_t steps = state.history.undoCount();
    REQUIRE(state.history.undo(painting.scene).has_value());
    CHECK(painting.cells().size() == 5);
    CHECK(state.history.undoCount() == steps - 1);

    // Copied, they come in the hand, to be put where the next click says.
    painting.drag({-2, 1}, {-1, 1});
    copyTiles(state, painting.scene);
    pasteTiles(state, painting.scene);
    CHECK(state.tilePainter.tool == TileTool::Paint);
    CHECK(state.tilePainter.brush.cells.size() == 2);
    painting.click({-3, -2});
    CHECK(painting.cells().at({-3, -2}) == 1);
    CHECK(painting.cells().at({-2, -2}) == 2);

    // Let go of by the editor while they are carried, they are where they were.
    painting.with(TileTool::Select, {});
    const Cells settled = painting.cells();
    painting.drag({-3, -2}, {-2, -2});
    painting.to({-3, -2});
    painting.frame(true);
    painting.to({0, -1});
    painting.frame(true);
    CHECK(painting.cells().size() == settled.size() - 2);
    state.playState = tools::PlayState::Playing;
    painting.frame(true);
    CHECK(painting.cells() == settled);
    state.playState = tools::PlayState::Editing;
    painting.frame(false);

    // Those of another tilemap are its own.
    painting.with(TileTool::Select, {});
    painting.drag({-3, -2}, {-2, -2});
    const scene::Entity other = painting.scene.createEntity("Other");
    painting.scene.add<scene::Transform>(other);
    painting.scene.add<scene::Tilemap>(other);
    state.selection.set(painting.scene.uuid(other));
    CHECK(selectedCells(state, painting.scene).empty());
}

TEST_CASE("Isometric and six-sided tilemaps are painted through their own cells", "[tools][tilepainter][gpu]")
{
    for (const TileGridShape& shape : everyShape)
    {
        Painting painting({.grid = shape, .tiles = {{.id = 1}, {.id = 2}}});
        painting.tilemap().cellSize = {0.5f, 0.3f};
        painting.with(TileTool::Paint, {{{0, 0}, 1}});
        painting.drag({-3, 2}, {3, -1});
        const std::vector<IVec2> line = cellsBetween(shape, {-3, 2}, {3, -1});
        CHECK(painting.cells().size() == line.size());
        for (const IVec2 cell : line)
        {
            CHECK(painting.cells().contains({cell.x, cell.y}));
        }
        // Selected and moved, the drawing stays the same from a shifted row to another.
        painting.with(TileTool::Paint, {{{0, 0}, 1}});
        painting.state.history.clear();
        painting.tilemap().blocks.clear();
        painting.click({0, 0});
        const auto neighbor = shape.neighborOf({0, 0}, shape.isSide(asset::TileNeighbor::TopRight) ? asset::TileNeighbor::TopRight : asset::TileNeighbor::Right);
        REQUIRE(neighbor);
        painting.with(TileTool::Paint, {{{0, 0}, 2}});
        painting.click(*neighbor);
        painting.with(TileTool::Select, {});
        painting.drag(math::min({0, 0}, *neighbor), math::max({0, 0}, *neighbor));
        REQUIRE(selectedCells(painting.state, painting.scene).size() == 2);
        painting.drag({0, 0}, {1, 1});
        const Cells cells = painting.cells();
        REQUIRE(cells.size() == 2);
        const auto find = [&](std::uint32_t tile) {
            const auto found = std::ranges::find(cells, tile, &Cells::value_type::second);
            return shape.middleOf({found->first.first, found->first.second});
        };
        CHECK(math::length((find(2) - find(1)) - (shape.middleOf(*neighbor) - shape.middleOf({0, 0}))) < 1.0e-4f);
    }
}

TEST_CASE("The layers of a map are listed from the one in front, added and moved by their orders", "[tools][tilepainter][gpu]")
{
    Painting painting;
    ToolsState& state = painting.state;
    scene::Scene& scene = painting.scene;
    const auto layer = [&](const char* name, std::int32_t order, scene::Entity parent) {
        const scene::Entity made = scene.createEntity(name);
        scene.add<scene::Transform>(made);
        scene.add<scene::Tilemap>(made, scene::Tilemap{.tileset = painting.tilesetId, .order = order});
        if (parent.isValid())
        {
            REQUIRE(scene.setParent(made, parent));
        }
        return made;
    };
    const scene::Entity map = scene.createEntity("Map");
    scene.add<scene::Transform>(map);
    const scene::Entity sorted = scene.createEntity("Sorted");
    scene.add<scene::Transform>(sorted);
    scene.add<scene::YSort>(sorted);
    REQUIRE(scene.setParent(sorted, map));
    const scene::Entity ground = layer("Ground", 0, map);
    const scene::Entity paths = layer("Paths", 0, map);
    const scene::Entity trees = layer("Trees", 3, sorted);
    // Those under a YSort of the map are layers of it too; those elsewhere are not.
    CHECK(tileLayers(scene, ground) == std::vector{trees, paths, ground});
    CHECK(tileLayers(scene, trees) == std::vector{trees, paths, ground});
    CHECK(tileLayers(scene, painting.map) == std::vector{painting.map});
    const scene::Entity fine = layer("Fine", 0, {});
    scene.get<scene::Tilemap>(fine).cellSize = {0.5f, 0.5f};
    CHECK(tileLayers(scene, painting.map) == std::vector{painting.map});

    const auto carryOut = [&] {
        REQUIRE(state.pendingCommand != nullptr);
        REQUIRE(state.history.execute(scene, std::exchange(state.pendingCommand, nullptr)).has_value());
    };
    moveTileLayer(state, scene, ground, true);
    carryOut();
    CHECK(tileLayers(scene, ground) == std::vector{trees, ground, paths});
    CHECK(scene.get<scene::Tilemap>(ground).order > scene.get<scene::Tilemap>(paths).order);
    REQUIRE(state.history.undo(scene).has_value());
    CHECK(tileLayers(scene, ground) == std::vector{trees, paths, ground});
    moveTileLayer(state, scene, trees, true);
    CHECK(state.pendingCommand == nullptr);

    addTileLayer(state, scene, paths);
    carryOut();
    const scene::Entity added = scene.findEntity(state.selection.active());
    REQUIRE(added.isValid());
    CHECK(scene.parent(added) == map);
    CHECK(scene.get<scene::Tilemap>(added).tileset == painting.tilesetId);
    CHECK(scene.get<scene::Tilemap>(added).order == 1);
    CHECK(tileLayers(scene, ground) == std::vector{trees, added, paths, ground});
}
