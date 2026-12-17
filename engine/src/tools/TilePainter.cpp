// Painting the selected tilemap in the view, with the tools, the brush and the palette of the Tiles panel (TilesPanel.cpp): strokes,
// each one step to undo, the cells selected, the layers of the map, and what the view shows of all that.
#include "EditorLanguage.hpp"
#include "InspectorUi.hpp"
#include "TilePainting.hpp"

#include <devex/asset/import/TilesetFile.hpp>
#include <devex/core/File.hpp>
#include <devex/core/Log.hpp>
#include <devex/runtime/SceneExtraction.hpp>
#include <devex/scene/Camera2DComponents.hpp>
#include <devex/scene/ComponentRegistry.hpp>
#include <devex/scene/FieldValue.hpp>
#include <devex/scene/SceneSerializer.hpp>
#include <devex/scene/TileTerrain.hpp>
#include <devex/tools/SceneCommands.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <set>
#include <utility>

namespace devex::tools::detail {
namespace {

using math::IVec2;
using math::Vec2;

[[nodiscard]] const reflection::FieldInfo* fieldOfTilemap(const char* name)
{
    const scene::ComponentType* const type = scene::componentRegistry().find("Tilemap");
    return type != nullptr ? type->type->findField(name) : nullptr;
}

[[nodiscard]] math::Mat4 worldOf(const scene::Scene& scene, scene::Entity entity)
{
    const scene::WorldTransform* const world = scene.tryGet<scene::WorldTransform>(entity);
    return world != nullptr ? world->matrix : math::Mat4{1.0f};
}

// The cell under a pixel: where its ray meets the plane of the tilemap.
[[nodiscard]] std::optional<IVec2> cellUnder(const scene::Tilemap& tilemap, const asset::TileGridShape& shape, const math::Mat4& world,
                                             const ViewportView& view, Vec2 pixel)
{
    const Ray ray = view.ray(pixel);
    const math::Vec3 normal = math::normalize(math::Mat3(world) * math::Vec3{0.0f, 0.0f, 1.0f});
    const std::optional<math::Vec3> point = intersectPlane(ray, math::Vec3(world[3]), normal);
    if (!point)
    {
        return std::nullopt;
    }
    return scene::cellAt(tilemap, world, *point, shape);
}

// The brush as it is laid from a cell.
[[nodiscard]] TileBrush brushFrom(const TilePainter& painter, const asset::TilesetData* tileset, const asset::TileGridShape& shape, IVec2 anchor)
{
    return TileBrush{.shape = shape, .stamp = &painter.brush, .anchor = anchor, .scatter = painter.scatter, .seed = painter.seed, .tileset = tileset};
}

// The cells of the same terrain as `start` that touch it: of the same tile for one outside the terrains.
[[nodiscard]] std::vector<IVec2> terrainRegion(const scene::TileGrid& grid, const asset::TilesetData& tileset, IVec2 start)
{
    const std::uint32_t first = grid.at(start);
    const std::pair<std::int32_t, std::int32_t> kind = scene::terrainOf(tileset, first);
    return regionOf(grid, tileset.grid, start, [&](std::uint32_t other) {
        if (other == 0 || first == 0)
        {
            return other == first;
        }
        return kind.first != asset::noTerrain ? scene::terrainOf(tileset, other) == kind : other == first;
    });
}

void beginStroke(TilePainter& painter, const scene::Scene& scene, scene::Entity entity, const scene::Tilemap& tilemap, IVec2 cell)
{
    painter.stroking = true;
    painter.target = scene.uuid(entity);
    painter.before = scene::writeFieldValue(*fieldOfTilemap("blocks"), &tilemap.blocks);
    painter.startCell = cell;
    painter.lastCell = cell;
}

// Records the change of a stroke as one undoable step.
void finishStroke(ToolsState& state, scene::Tilemap& tilemap)
{
    TilePainter& painter = state.tilePainter;
    painter.stroking = false;
    // Scattered tiles fall otherwise the next time.
    ++painter.seed;
    serialization::TextValue after = scene::writeFieldValue(*fieldOfTilemap("blocks"), &tilemap.blocks);
    if (after != painter.before)
    {
        state.history.recordApplied(makeSetFieldCommand(painter.target, "Tilemap", "blocks", std::move(painter.before), std::move(after)));
    }
}

// Changes the cells of the tilemap painted as one undoable step.
void changeCells(ToolsState& state, scene::Scene& scene, const std::function<void(scene::TileGrid&)>& change)
{
    scene::Entity entity;
    scene::Tilemap* const tilemap = paintedTilemap(state, scene, entity);
    if (tilemap == nullptr)
    {
        return;
    }
    beginStroke(state.tilePainter, scene, entity, *tilemap, {});
    scene::TileGrid grid = scene::TileGrid::read(*tilemap);
    change(grid);
    grid.write(*tilemap);
    finishStroke(state, *tilemap);
}

// What the tool in hand does with the keys held: Ctrl picks and Shift erases, whatever it is.
struct Gesture
{
    TileTool tool = TileTool::None;
    bool erasing = false;
};

[[nodiscard]] Gesture gestureOf(const ToolsState& state)
{
    const TileTool tool = state.tilePainter.tool;
    if (state.input.ctrl() && tool != TileTool::Fill && tool != TileTool::Select && !state.tilePainter.stroking)
    {
        return {.tool = TileTool::Pick};
    }
    return {.tool = tool, .erasing = tool == TileTool::Erase || (state.input.shift() && tool != TileTool::Select && tool != TileTool::Pick)};
}

// The cells a stroke would change if it ended at a cell.
[[nodiscard]] std::vector<IVec2> cellsReached(const TilePainter& painter, const Gesture& gesture, const asset::TileGridShape& shape, IVec2 cell)
{
    if (painter.stroking && gesture.tool == TileTool::Rectangle)
    {
        return cellsWithin(painter.startCell, cell);
    }
    if (painter.stroking && gesture.tool == TileTool::Line)
    {
        return painter.palette == TilePalette::Terrains && painter.path ? stepsBetween(shape, painter.startCell, cell)
                                                                        : cellsBetween(shape, painter.startCell, cell);
    }
    return {cell};
}

// The Select tool: a rectangle drawn around cells takes those painted, and a drag from one of them moves them all.
void answerSelecting(ToolsState& state, scene::Scene& scene, scene::Entity entity, scene::Tilemap& tilemap, const asset::TileGridShape& shape,
                     bool hovered, std::optional<IVec2> cell)
{
    TilePainter& painter = state.tilePainter;
    if (painter.selectedIn != scene.uuid(entity))
    {
        painter.selection.clear();
        painter.selectedIn = scene.uuid(entity);
    }
    if (!painter.stroking)
    {
        if (!hovered || !cell || !state.input.clicked(Mouse::Left))
        {
            return;
        }
        state.hosts.focusCurrent();
        beginStroke(painter, scene, entity, tilemap, *cell);
        painter.lifted.reset();
        if (!state.input.shift() && std::ranges::find(painter.selection, *cell) != painter.selection.end())
        {
            scene::TileGrid grid = scene::TileGrid::read(tilemap);
            asset::TileStamp lifted;
            for (const IVec2 selected : painter.selection)
            {
                lifted.cells.emplace_back(shape.relativeTo(selected, *cell), grid.at(selected));
                // With Ctrl, a copy goes and the cells stay.
                if (!state.input.ctrl())
                {
                    grid.set(selected, 0);
                }
            }
            grid.write(tilemap);
            painter.lifted = std::move(lifted);
        }
        else if (!state.input.shift())
        {
            painter.selection.clear();
        }
        return;
    }
    painter.lastCell = cell.value_or(painter.lastCell);
    if (state.input.down(Mouse::Left))
    {
        return;
    }
    if (painter.lifted)
    {
        scene::TileGrid grid = scene::TileGrid::read(tilemap);
        painter.selection.clear();
        for (const auto& [place, value] : painter.lifted->cells)
        {
            const IVec2 at = shape.moved(place, painter.lastCell);
            if (value != 0)
            {
                grid.set(at, value);
            }
            painter.selection.push_back(at);
        }
        grid.write(tilemap);
        painter.lifted.reset();
    }
    else
    {
        const scene::TileGrid grid = scene::TileGrid::read(tilemap);
        for (const IVec2 taken : cellsWithin(painter.startCell, painter.lastCell))
        {
            if (grid.at(taken) != 0 && std::ranges::find(painter.selection, taken) == painter.selection.end())
            {
                painter.selection.push_back(taken);
            }
        }
    }
    finishStroke(state, tilemap);
}

// Ctrl or the Pick tool: the terrain of a cell, its tile, or all the tiles of a rectangle as a brush.
void pick(ToolsState& state, const scene::Tilemap& tilemap, const asset::TilesetData* tileset, const asset::TileGridShape& shape, IVec2 from, IVec2 to)
{
    TilePainter& painter = state.tilePainter;
    if (painter.palette == TilePalette::Terrains)
    {
        const auto [set, kind] = tileset != nullptr ? scene::terrainOf(*tileset, scene::tileAt(tilemap, to)) : std::pair(asset::noTerrain, asset::noTerrain);
        if (set != asset::noTerrain && kind != asset::noTerrain)
        {
            painter.terrainSet = set;
            painter.terrain = kind;
            painter.tool = painter.tool == TileTool::Pick || painter.tool == TileTool::Erase ? TileTool::Paint : painter.tool;
        }
        return;
    }
    const std::vector<IVec2> cells = cellsWithin(from, to);
    if (const asset::TileStamp taken = stampOf(scene::TileGrid::read(tilemap), shape, cells); !taken.cells.empty())
    {
        takeBrush(painter, taken, shape);
        painter.palette = taken.cells.size() == 1 ? TilePalette::Tiles : painter.palette;
    }
}

} // namespace

scene::Tilemap* paintedTilemap(const ToolsState& state, scene::Scene& scene, scene::Entity& entity)
{
    entity = scene.findEntity(state.selection.active());
    return entity.isValid() ? scene.tryGet<scene::Tilemap>(entity) : nullptr;
}

std::shared_ptr<const asset::TilesetData> tilesetOf(const ToolsState& state, const scene::Tilemap& tilemap)
{
    return state.tilesets && tilemap.tileset.isValid() ? state.tilesets(tilemap.tileset) : nullptr;
}

void cancelTileStroke(ToolsState& state, scene::Scene& scene)
{
    TilePainter& painter = state.tilePainter;
    const scene::Entity entity = painter.stroking ? scene.findEntity(painter.target) : scene::Entity{};
    if (scene::Tilemap* const tilemap = entity.isValid() ? scene.tryGet<scene::Tilemap>(entity) : nullptr; tilemap != nullptr)
    {
        if (const core::Result<void> restored = scene::readFieldValue(*fieldOfTilemap("blocks"), painter.before, &tilemap->blocks); !restored)
        {
            DEVEX_LOG_ERROR("{}", restored.error());
        }
    }
    painter.stroking = false;
    painter.lifted.reset();
}

std::optional<math::Vec2> cellSizeFor(const ToolsState& state, const asset::TilesetData& tileset)
{
    std::vector<std::pair<math::Vec2, int>> sizes;
    for (const asset::TileData& tile : tileset.tiles)
    {
        const asset::AssetId shown = tile.spriteAt(0.0);
        if (const std::shared_ptr<const asset::SpriteData> sprite = shown.isValid() && state.sprites ? state.sprites(shown) : nullptr)
        {
            const auto found = std::ranges::find(sizes, sprite->size(), &std::pair<math::Vec2, int>::first);
            ++(found != sizes.end() ? *found : sizes.emplace_back(sprite->size(), 0)).second;
        }
    }
    if (sizes.empty())
    {
        return std::nullopt;
    }
    const math::Vec2 size = std::ranges::max_element(sizes, {}, &std::pair<math::Vec2, int>::second)->first;
    // What stands on a diamond goes over it: the diamonds are drawn twice as wide as they are high.
    return tileset.grid.shape == asset::TileShape::Isometric ? math::Vec2{size.x, size.x * 0.5f} : size;
}

void followTileset(TilePainter& painter, const scene::Tilemap& tilemap)
{
    painter.cellSize = tilemap.cellSize;
    if (painter.tileset != tilemap.tileset)
    {
        painter.tileset = tilemap.tileset;
        painter.brush.cells.clear();
        painter.copied.cells.clear();
        painter.terrainSet = 0;
        painter.terrain = 0;
    }
}

void answerTileKeys(ToolsState& state, scene::Scene& scene)
{
    TilePainter& painter = state.tilePainter;
    if (painter.tool == TileTool::None || state.typing || state.flying || painter.stroking)
    {
        return;
    }
    painter.takesKeys = true;
    const auto pressed = [&state](Shortcut shortcut) { return shortcutPressed(state.input, state.shortcuts, shortcut); };
    if (pressed(Shortcut::Copy))
    {
        copyTiles(state, scene);
    }
    else if (pressed(Shortcut::Cut))
    {
        copyTiles(state, scene);
        deleteTiles(state, scene);
    }
    else if (pressed(Shortcut::Paste))
    {
        pasteTiles(state, scene);
    }
    else if (pressed(Shortcut::Delete))
    {
        deleteTiles(state, scene);
    }
    else if (pressed(Shortcut::SelectAll))
    {
        scene::Entity entity;
        if (const scene::Tilemap* const tilemap = paintedTilemap(state, scene, entity); tilemap != nullptr)
        {
            painter.tool = TileTool::Select;
            painter.selectedIn = scene.uuid(entity);
            painter.selection.clear();
            for (const scene::TileCell& cell : scene::TileGrid::read(*tilemap).cells())
            {
                painter.selection.push_back(cell.cell);
            }
        }
    }
    else if (state.input.ctrl() || state.input.alt())
    {
        return;
    }
    else if (state.input.letterPressed('z'))
    {
        turnTiles(state, scene, 1);
    }
    else if (state.input.letterPressed('x'))
    {
        turnTiles(state, scene, -1);
    }
    else if (state.input.letterPressed('c'))
    {
        mirrorTiles(state, scene, true, false);
    }
    else if (state.input.letterPressed('v'))
    {
        mirrorTiles(state, scene, false, true);
    }
}

std::uint32_t brushTile(const TilePainter& painter) noexcept
{
    return painter.brush.cells.size() == 1 ? scene::tileIdOf(painter.brush.cells.front().second) : 0;
}

void takeBrush(TilePainter& painter, const asset::TileStamp& stamp, const asset::TileGridShape& shape)
{
    painter.brush = centered(stamp, shape);
    if (painter.tool == TileTool::None || painter.tool == TileTool::Erase || painter.tool == TileTool::Pick || painter.tool == TileTool::Select)
    {
        painter.tool = TileTool::Paint;
    }
}

namespace {

// Turns the brush, or the cells selected in their place.
void turnWith(ToolsState& state, scene::Scene& scene, const std::function<asset::TileStamp(const asset::TileStamp&, const asset::TileGridShape&)>& turn)
{
    TilePainter& painter = state.tilePainter;
    scene::Entity entity;
    const scene::Tilemap* const tilemap = paintedTilemap(state, scene, entity);
    const std::shared_ptr<const asset::TilesetData> tileset = tilemap != nullptr ? tilesetOf(state, *tilemap) : nullptr;
    const asset::TileGridShape shape = tileset != nullptr ? tileset->grid : asset::TileGridShape{};
    const std::vector<IVec2> selected = selectedCells(state, scene);
    if (painter.tool != TileTool::Select || selected.empty())
    {
        painter.brush = turn(painter.brush, shape);
        return;
    }
    changeCells(state, scene, [&](scene::TileGrid& grid) {
        const asset::TileStamp before = stampOf(grid, shape, selected);
        const asset::TileStamp middle = centered(before, shape);
        if (middle.cells.empty())
        {
            return;
        }
        // Around the cell the middle of the stamp was on.
        const IVec2 low = [&] {
            IVec2 lowest = selected.front();
            for (const IVec2 cell : selected)
            {
                lowest = math::min(lowest, cell);
            }
            return lowest;
        }();
        const IVec2 center = shape.moved(shape.relativeTo(before.cells.front().first, middle.cells.front().first), low);
        for (const IVec2 cell : selected)
        {
            grid.set(cell, 0);
        }
        const asset::TileStamp turned = turn(middle, shape);
        scene::placeStamp(grid, shape, turned, center);
        painter.selection.clear();
        for (const auto& [place, value] : turned.cells)
        {
            painter.selection.push_back(shape.moved(place, center));
        }
    });
}

} // namespace

void turnTiles(ToolsState& state, scene::Scene& scene, std::int32_t quarters)
{
    turnWith(state, scene, [quarters](const asset::TileStamp& stamp, const asset::TileGridShape& shape) { return scene::turnedStamp(stamp, shape, quarters); });
}

void mirrorTiles(ToolsState& state, scene::Scene& scene, bool acrossX, bool acrossY)
{
    turnWith(state, scene,
             [=](const asset::TileStamp& stamp, const asset::TileGridShape& shape) { return scene::mirroredStamp(stamp, shape, acrossX, acrossY); });
}

std::vector<IVec2> selectedCells(const ToolsState& state, scene::Scene& scene)
{
    scene::Entity entity;
    return paintedTilemap(state, scene, entity) != nullptr && state.tilePainter.selectedIn == scene.uuid(entity) ? state.tilePainter.selection
                                                                                                              : std::vector<IVec2>{};
}

void copyTiles(ToolsState& state, scene::Scene& scene)
{
    scene::Entity entity;
    const scene::Tilemap* const tilemap = paintedTilemap(state, scene, entity);
    const std::vector<IVec2> selected = selectedCells(state, scene);
    if (tilemap == nullptr || selected.empty())
    {
        return;
    }
    const std::shared_ptr<const asset::TilesetData> tileset = tilesetOf(state, *tilemap);
    state.tilePainter.copied = stampOf(scene::TileGrid::read(*tilemap), tileset != nullptr ? tileset->grid : asset::TileGridShape{}, selected);
}

void deleteTiles(ToolsState& state, scene::Scene& scene)
{
    const std::vector<IVec2> selected = selectedCells(state, scene);
    if (selected.empty())
    {
        return;
    }
    changeCells(state, scene, [&](scene::TileGrid& grid) {
        for (const IVec2 cell : selected)
        {
            grid.set(cell, 0);
        }
    });
    state.tilePainter.selection.clear();
}

void pasteTiles(ToolsState& state, scene::Scene& scene)
{
    scene::Entity entity;
    const scene::Tilemap* const tilemap = paintedTilemap(state, scene, entity);
    if (tilemap == nullptr || state.tilePainter.copied.cells.empty())
    {
        return;
    }
    // In the hand, to be put where the next click says.
    const std::shared_ptr<const asset::TilesetData> tileset = tilesetOf(state, *tilemap);
    state.tilePainter.scatter = false;
    takeBrush(state.tilePainter, state.tilePainter.copied, tileset != nullptr ? tileset->grid : asset::TileGridShape{});
}

std::vector<scene::Entity> tileLayers(const scene::Scene& scene, scene::Entity tilemap)
{
    // A YSort only groups what stands on the map: its layers are those around it too.
    scene::Entity parent = scene.parent(tilemap);
    while (parent.isValid() && scene.has<scene::YSort>(parent))
    {
        parent = scene.parent(parent);
    }
    std::vector<scene::Entity> layers;
    const math::Vec2 cellSize = scene.get<scene::Tilemap>(tilemap).cellSize;
    const auto gather = [&](const auto& self, scene::Entity first) -> void {
        for (scene::Entity entity = first; entity.isValid(); entity = scene.nextSibling(entity))
        {
            // At the root of a scene, maps with other cells are other maps.
            if (const scene::Tilemap* const layer = scene.tryGet<scene::Tilemap>(entity); layer != nullptr && (parent.isValid() || layer->cellSize == cellSize))
            {
                layers.push_back(entity);
            }
            if (scene.has<scene::YSort>(entity))
            {
                self(self, scene.firstChild(entity));
            }
        }
    };
    gather(gather, parent.isValid() ? scene.firstChild(parent) : scene.firstRoot());
    // Those drawn last are in front; with the same order, what comes after in the scene is.
    std::ranges::reverse(layers);
    std::ranges::stable_sort(layers, std::greater{}, [&scene](scene::Entity entity) { return scene.get<scene::Tilemap>(entity).order; });
    return layers;
}

void addTileLayer(ToolsState& state, scene::Scene& scene, scene::Entity tilemap)
{
    scene::Scene scratch;
    std::set<std::string> taken;
    const std::vector<scene::Entity> layers = tileLayers(scene, tilemap);
    for (const scene::Entity layer : layers)
    {
        taken.insert(std::string(scene.name(layer)));
    }
    std::string name;
    for (std::size_t number = layers.size() + 1; name.empty() || taken.contains(name); ++number)
    {
        name = std::format("Layer {}", number);
    }
    const scene::Entity entity = scratch.createEntity(name);
    const scene::Transform* const place = scene.tryGet<scene::Transform>(tilemap);
    scratch.add<scene::Transform>(entity, place != nullptr ? *place : scene::Transform{});
    scene::Tilemap layer = scene.get<scene::Tilemap>(tilemap);
    layer.blocks.clear();
    ++layer.order;
    scratch.add<scene::Tilemap>(entity, layer);
    const scene::Entity parent = scene.parent(tilemap);
    const scene::Entity next = scene.nextSibling(tilemap);
    const core::Uuid uuid = scratch.uuid(entity);
    state.pendingCommand = makeCreateEntityTreeCommand(scene::saveEntityTree(scratch, entity), uuid, parent.isValid() ? scene.uuid(parent) : core::Uuid{},
                                                       editorFormat("Create {}", name), next.isValid() ? scene.uuid(next) : core::Uuid{});
    state.selection.set(uuid);
}

void moveTileLayer(ToolsState& state, scene::Scene& scene, scene::Entity tilemap, bool forward)
{
    std::vector<scene::Entity> layers = tileLayers(scene, tilemap);
    const auto found = std::ranges::find(layers, tilemap);
    if (found == layers.end() || (forward ? found == layers.begin() : found + 1 == layers.end()))
    {
        return;
    }
    std::iter_swap(found, forward ? found - 1 : found + 1);
    // The orders they have go around again, from the one in front; those that share one are told apart.
    std::vector<std::int32_t> orders;
    for (const scene::Entity layer : layers)
    {
        orders.push_back(scene.get<scene::Tilemap>(layer).order);
    }
    std::ranges::sort(orders, std::greater{});
    for (std::size_t index = orders.size(); index-- > 1;)
    {
        orders[index - 1] = std::max(orders[index - 1], orders[index] + 1);
    }
    const reflection::FieldInfo* const field = fieldOfTilemap("order");
    std::vector<std::unique_ptr<Command>> commands;
    for (std::size_t index = 0; index < layers.size(); ++index)
    {
        const std::int32_t before = scene.get<scene::Tilemap>(layers[index]).order;
        if (before != orders[index])
        {
            commands.push_back(makeSetFieldCommand(scene.uuid(layers[index]), "Tilemap", "order", scene::writeFieldValue(*field, &before),
                                                   scene::writeFieldValue(*field, &orders[index])));
        }
    }
    state.pendingCommand = makeCompositeCommand(std::move(commands), std::string(editorText("Move Layer")));
}

bool editTileset(ToolsState& state, asset::AssetId tileset, const std::function<void(asset::TilesetData&)>& change)
{
    const std::optional<asset::SourceFile> source = state.database != nullptr ? state.database->sourceOf(tileset) : std::nullopt;
    const std::optional<std::filesystem::path> file = source ? state.database->project().absolutePath(source->path) : std::nullopt;
    if (!file || file->extension() != asset::tilesetExtension)
    {
        DEVEX_LOG_WARNING("The tileset comes from another file, which holds no stamps");
        return false;
    }
    const core::Result<std::string> text = core::readTextFile(*file);
    core::Result<asset::TilesetData> data = text ? asset::parseTilesetFile(*text) : core::Result<asset::TilesetData>(std::unexpected(text.error()));
    if (!data)
    {
        DEVEX_LOG_ERROR("Cannot read the tileset: {}", data.error());
        return false;
    }
    change(*data);
    if (core::Result<void> valid = asset::validate(*data); !valid)
    {
        DEVEX_LOG_WARNING("The tileset is not saved: {}", valid.error());
        return false;
    }
    if (core::Result<void> written = core::writeTextFile(*file, asset::writeTilesetFile(*data)); !written)
    {
        DEVEX_LOG_ERROR("Cannot save the tileset: {}", written.error());
        return false;
    }
    if (core::Result<void> queued = state.database->reimport(tileset); !queued)
    {
        DEVEX_LOG_WARNING("{}", queued.error());
    }
    return true;
}

namespace {

// The tiles a stamp would keep.
[[nodiscard]] asset::TileStamp tilesToKeep(const ToolsState& state, scene::Scene& scene)
{
    scene::Entity entity;
    const scene::Tilemap* const tilemap = paintedTilemap(state, scene, entity);
    const std::vector<IVec2> selected = selectedCells(state, scene);
    if (tilemap == nullptr || state.tilePainter.tool != TileTool::Select || selected.empty())
    {
        return state.tilePainter.brush;
    }
    const std::shared_ptr<const asset::TilesetData> tileset = tilesetOf(state, *tilemap);
    const asset::TileGridShape shape = tileset != nullptr ? tileset->grid : asset::TileGridShape{};
    return centered(stampOf(scene::TileGrid::read(*tilemap), shape, selected), shape);
}

} // namespace

bool canKeepStamp(const ToolsState& state, scene::Scene& scene)
{
    const asset::AssetId tileset = state.tilePainter.tileset;
    const std::optional<asset::SourceFile> source = state.database != nullptr && tileset.isValid() ? state.database->sourceOf(tileset) : std::nullopt;
    return source && source->path.ends_with(asset::tilesetExtension) && !tilesToKeep(state, scene).cells.empty();
}

std::string keepStamp(ToolsState& state, scene::Scene& scene)
{
    asset::TileStamp stamp = tilesToKeep(state, scene);
    if (stamp.cells.empty())
    {
        return {};
    }
    const bool kept = editTileset(state, state.tilePainter.tileset, [&stamp](asset::TilesetData& tileset) {
        for (std::size_t number = tileset.stamps.size() + 1; stamp.name.empty() || tileset.findStamp(stamp.name) != nullptr; ++number)
        {
            stamp.name = std::format("Stamp {}", number);
        }
        tileset.stamps.push_back(stamp);
    });
    return kept ? stamp.name : std::string{};
}

bool handleTilePainting(ToolsState& state, scene::Scene& scene, const ViewportView& view, math::Vec2 mouse, bool hovered)
{
    TilePainter& painter = state.tilePainter;
    scene::Entity entity;
    scene::Tilemap* const tilemap = paintedTilemap(state, scene, entity);
    if (painter.tool == TileTool::None || tilemap == nullptr || state.playState != PlayState::Editing || fieldOfTilemap("blocks") == nullptr)
    {
        painter.hovered.reset();
        cancelTileStroke(state, scene);
        return false;
    }
    if (painter.stroking && painter.target != scene.uuid(entity))
    {
        cancelTileStroke(state, scene);
    }
    followTileset(painter, *tilemap);
    if (state.viewportFocused && !painter.stroking && state.input.pressed(platform::Key::Escape, true))
    {
        // The cells selected first, then the tool.
        if (painter.tool == TileTool::Select && !selectedCells(state, scene).empty())
        {
            painter.selection.clear();
            return true;
        }
        painter.tool = TileTool::None;
        painter.hovered.reset();
        return false;
    }
    if (state.viewportFocused)
    {
        answerTileKeys(state, scene);
    }
    const std::shared_ptr<const asset::TilesetData> tileset = tilesetOf(state, *tilemap);
    const asset::TileGridShape shape = tileset != nullptr ? tileset->grid : asset::TileGridShape{};
    const std::optional<IVec2> cell = cellUnder(*tilemap, shape, worldOf(scene, entity), view, mouse);
    painter.hovered = hovered || painter.stroking ? cell : std::nullopt;

    const Gesture gesture = gestureOf(state);
    if (gesture.tool == TileTool::Select)
    {
        answerSelecting(state, scene, entity, *tilemap, shape, hovered, cell);
        return hovered || painter.stroking;
    }
    // Terrains paint with the terrain of the brush, or empty the cells, and the cells around follow.
    const bool terrains = painter.palette == TilePalette::Terrains;
    if (terrains && (tileset == nullptr || tileset->terrainSet(painter.terrainSet) == nullptr))
    {
        return hovered;
    }
    const auto lay = [&](scene::TileGrid& grid, std::span<const IVec2> cells, bool path) {
        if (terrains)
        {
            static_cast<void>(scene::paintTerrain(grid, *tileset, cells, painter.terrainSet, gesture.erasing ? asset::noTerrain : painter.terrain,
                                                  path ? scene::TerrainPaint::Path : scene::TerrainPaint::Connect));
            return;
        }
        if (!gesture.erasing)
        {
            brushFrom(painter, tileset.get(), shape, painter.startCell).paint(grid, cells);
            return;
        }
        for (const IVec2 emptied : cells)
        {
            grid.set(emptied, 0);
        }
    };
    const auto change = [&](const auto& edit) {
        scene::TileGrid grid = scene::TileGrid::read(*tilemap);
        edit(grid);
        grid.write(*tilemap);
    };
    // A stroke of the Paint tool lays the whole brush where it goes; erasing, and painting terrains, go cell by cell.
    const auto stroked = [&](std::span<const IVec2> visited) {
        std::vector<IVec2> cells;
        const TileBrush brush = brushFrom(painter, tileset.get(), shape, painter.startCell);
        for (const IVec2 at : visited)
        {
            const std::vector<IVec2> around = terrains || gesture.erasing ? std::vector{at} : brush.around(at);
            cells.insert(cells.end(), around.begin(), around.end());
        }
        return cells;
    };

    const bool dragged = gesture.tool == TileTool::Rectangle || gesture.tool == TileTool::Line || gesture.tool == TileTool::Pick;
    if (!painter.stroking)
    {
        if (!hovered || !cell || !state.input.clicked(Mouse::Left))
        {
            return hovered;
        }
        state.hosts.focusCurrent();
        if (gesture.tool == TileTool::Pick && painter.tool != TileTool::Pick)
        {
            pick(state, *tilemap, tileset.get(), shape, *cell, *cell);
            return true;
        }
        beginStroke(painter, scene, entity, *tilemap, *cell);
        if (gesture.tool == TileTool::Fill)
        {
            change([&](scene::TileGrid& grid) {
                const std::uint32_t replaced = grid.at(*cell);
                lay(grid, terrains ? terrainRegion(grid, *tileset, *cell) : regionOf(grid, shape, *cell, [replaced](std::uint32_t other) { return other == replaced; }),
                    false);
            });
            finishStroke(state, *tilemap);
        }
        else if (!dragged)
        {
            change([&](scene::TileGrid& grid) { lay(grid, stroked(std::span(&*cell, 1)), false); });
        }
        return true;
    }

    // The stroke goes on while the button is held, and ends as one step.
    if (state.input.down(Mouse::Left))
    {
        if (cell && *cell != painter.lastCell)
        {
            if (!dragged)
            {
                // A path goes on from the cell it reached, which joins the next one.
                const std::vector<IVec2> visited =
                    terrains && painter.path ? stepsBetween(shape, painter.lastCell, *cell) : cellsBetween(shape, painter.lastCell, *cell);
                change([&](scene::TileGrid& grid) { lay(grid, stroked(visited), terrains && painter.path); });
            }
            painter.lastCell = *cell;
        }
        return true;
    }
    if (gesture.tool == TileTool::Pick)
    {
        painter.stroking = false;
        pick(state, *tilemap, tileset.get(), shape, painter.startCell, painter.lastCell);
        return true;
    }
    if (dragged)
    {
        change([&](scene::TileGrid& grid) {
            lay(grid, cellsReached(painter, gesture, shape, painter.lastCell), terrains && painter.path && gesture.tool == TileTool::Line);
        });
    }
    finishStroke(state, *tilemap);
    return true;
}

void addTilePainterOverlay(ToolsState& state, scene::Scene& scene, render::RenderWorld& world)
{
    const TilePainter& painter = state.tilePainter;
    scene::Entity entity;
    const scene::Tilemap* const tilemap = paintedTilemap(state, scene, entity);
    if (painter.tool == TileTool::None || tilemap == nullptr || state.playState != PlayState::Editing)
    {
        return;
    }
    const std::shared_ptr<const asset::TilesetData> tileset = tilesetOf(state, *tilemap);
    const asset::TileGridShape shape = tileset != nullptr ? tileset->grid : asset::TileGridShape{};
    const math::Mat4 plane = worldOf(scene, entity);
    const math::Mat4 cells = plane * math::scale(math::Mat4{1.0f}, math::Vec3{tilemap->cellSize, 1.0f});
    const auto line = [&](Vec2 from, Vec2 to, math::Vec4 color) {
        world.overlayLines.push_back({math::Vec3(cells * math::Vec4(from, 0.0f, 1.0f)), color});
        world.overlayLines.push_back({math::Vec3(cells * math::Vec4(to, 0.0f, 1.0f)), color});
    };
    // Around some cells, unless there are too many for it to be read.
    const auto outline = [&](std::span<const IVec2> region, math::Vec4 color) {
        if (region.size() <= 20000)
        {
            for (const auto& [from, to] : outlineOf(shape, region))
            {
                line(from, to, color);
            }
        }
    };

    // The other layers of the map, faint behind the one painted.
    if (painter.dimOthers)
    {
        const std::vector<scene::Entity> layers = tileLayers(scene, entity);
        for (render::RenderTilemap& drawn : world.tilemaps)
        {
            if (drawn.objectId != entity.index + 1 &&
                std::ranges::any_of(layers, [&](scene::Entity layer) { return layer.index + 1 == drawn.objectId; }))
            {
                drawn.color.a *= 0.35f;
            }
        }
    }

    // A tile as the tilemap would draw it, faint, over everything else.
    const auto showTile = [&](IVec2 cell, std::uint32_t value, float opacity) {
        const asset::TileData* const tile = tileset != nullptr ? tileset->find(scene::tileIdOf(value)) : nullptr;
        const std::shared_ptr<const asset::SpriteData> sprite = tile != nullptr && state.sprites ? state.sprites(tile->spriteAt(0.0)) : nullptr;
        const render::TextureHandle texture = sprite != nullptr && state.textures ? state.textures(sprite->texture) : render::TextureHandle{};
        if (!texture.isValid())
        {
            return;
        }
        const runtime::TileBox box = runtime::tileBox(*tileset, *tile, tilemap->cellSize, {.cell = cell, .value = value}, sprite->size());
        math::Mat4 place = math::translate(math::Mat4{1.0f}, math::Vec3{box.center - box.size * 0.5f, 0.01f});
        math::Vec2 size = box.size;
        if ((value & scene::tileTransposed) != 0)
        {
            std::swap(place[0], place[1]);
            std::swap(size.x, size.y);
        }
        world.sprites.push_back({
            .transform = plane * place,
            .size = size,
            .pivot = Vec2{0.0f},
            .uvRect = runtime::tileCoordinates(sprite->uvRect(), value),
            .naturalSize = size,
            .color = math::Vec4{1.0f, 1.0f, 1.0f, opacity},
            .texture = texture,
            .layer = 1 << 20,
        });
    };

    const math::Vec4 accent = linearColor(themeColors().accent);
    const std::vector<IVec2> selected = selectedCells(state, scene);
    if (painter.tool == TileTool::Select)
    {
        if (!painter.lifted)
        {
            outline(selected, accent);
        }
        if (painter.stroking && painter.lifted)
        {
            std::vector<IVec2> moved;
            for (const auto& [place, value] : painter.lifted->cells)
            {
                moved.push_back(shape.moved(place, painter.lastCell));
                showTile(moved.back(), value, 0.8f);
            }
            outline(moved, accent);
        }
        else if (painter.stroking)
        {
            outline(cellsWithin(painter.startCell, painter.lastCell), {1.0f, 1.0f, 1.0f, 0.8f});
        }
    }
    if (!painter.hovered)
    {
        return;
    }

    // The cells around the mouse, fading out.
    constexpr std::int32_t reach = 8;
    const IVec2 center = *painter.hovered;
    const Vec2 middle = shape.middleOf(center);
    for (const IVec2 cell : cellsWithin(center - reach, center + reach))
    {
        const Vec2 at = shape.middleOf(cell);
        const float fade = 0.2f * (1.0f - math::length(at - middle) / static_cast<float>(reach));
        if (fade <= 0.0f)
        {
            continue;
        }
        // Each side once: those towards the right and the top, which the cells across share.
        for (const asset::TileNeighbor way : {asset::TileNeighbor::Right, asset::TileNeighbor::TopRight, asset::TileNeighbor::Top, asset::TileNeighbor::TopLeft})
        {
            if (shape.isSide(way))
            {
                const auto [from, to] = shape.sideOf(way);
                line(at + from, at + to, {1.0f, 1.0f, 1.0f, fade});
            }
        }
    }
    if (painter.tool == TileTool::Select)
    {
        return;
    }

    // The cells the tool is about to change, and the tiles they would take.
    const Gesture gesture = gestureOf(state);
    const bool terrains = painter.palette == TilePalette::Terrains;
    const IVec2 anchor = painter.stroking ? painter.startCell : center;
    const TileBrush brush = brushFrom(painter, tileset.get(), shape, anchor);
    std::vector<IVec2> reached = cellsReached(painter, gesture, shape, painter.stroking ? painter.lastCell : center);
    const bool laysBrush = gesture.tool == TileTool::Paint && !gesture.erasing && !terrains;
    if (laysBrush)
    {
        reached = brush.around(reached.front());
    }
    outline(reached, gesture.erasing ? math::Vec4{1.0f, 0.3f, 0.25f, 1.0f} : math::Vec4{1.0f, 0.6f, 0.1f, 1.0f});
    if (gesture.tool == TileTool::Pick || gesture.tool == TileTool::Fill || tileset == nullptr || reached.size() > 4096)
    {
        return;
    }
    if (terrains)
    {
        // What the brush would paint, and how the cells around would follow, unless a stroke paints already.
        if ((painter.stroking && gesture.tool != TileTool::Rectangle && gesture.tool != TileTool::Line) ||
            tileset->terrainSet(painter.terrainSet) == nullptr)
        {
            return;
        }
        scene::TileGrid preview = scene::TileGrid::read(*tilemap);
        for (const IVec2 cell : scene::paintTerrain(preview, *tileset, reached, painter.terrainSet, gesture.erasing ? asset::noTerrain : painter.terrain,
                                                    painter.path && gesture.tool == TileTool::Line ? scene::TerrainPaint::Path : scene::TerrainPaint::Connect))
        {
            showTile(cell, preview.at(cell), 0.6f);
        }
        return;
    }
    if (!gesture.erasing)
    {
        // As the tilemap draws them: the highest first.
        std::ranges::stable_sort(reached, std::greater{}, [&shape](IVec2 cell) { return shape.middleOf(cell).y; });
        for (const IVec2 cell : reached)
        {
            showTile(cell, brush.at(cell), 0.6f);
        }
    }
}

// Under the card of a tilemap in the inspector: the way to the panel that paints it, and the cells its tiles are drawn for.
struct TilePainterUi
{
    PanelButton open;
    PanelButton fit;
};

void addTilePainter(InspectorUi& ui, EditorUiKit& kit, Section& section)
{
    auto painter = std::make_shared<TilePainterUi>();
    const scene::Entity actions = ui.actions(&section);
    painter->open = ui.action(kit, actions, Icon::Grid, "Paint Tiles", "primary");
    ui.tooltip(painter->open.entity, "Shows the Tiles panel: the tools, the tiles, the terrains, the stamps and the layers of the map");
    painter->fit = ui.action(kit, actions, Icon::Scan, "Fit Cells");
    ui.tooltip(painter->fit.entity, "Makes the cells as large as the tiles of the tileset are drawn; isometric cells are half as high as they are wide");
    section.painter = std::move(painter);
}

void answerTilePainter(InspectorUi& ui, ToolsState& state, scene::Scene& edited, scene::Entity entity, Section& section)
{
    const ui::UiWorld& world = ui.panel.world();
    if (world.wasClicked(section.painter->open.entity))
    {
        state.showTiles = true;
        state.focusTiles = true;
        state.tilePainter.cameByItself = false;
    }
    const scene::Tilemap* const tilemap = edited.tryGet<scene::Tilemap>(entity);
    if (tilemap != nullptr && world.wasClicked(section.painter->fit.entity))
    {
        const std::shared_ptr<const asset::TilesetData> tileset = tilesetOf(state, *tilemap);
        const std::optional<math::Vec2> size = tileset != nullptr ? cellSizeFor(state, *tileset) : std::nullopt;
        if (size && *size != tilemap->cellSize)
        {
            const reflection::FieldInfo& field = *fieldOfTilemap("cell_size");
            state.pendingCommand = makeSetFieldCommand(edited.uuid(entity), "Tilemap", "cell_size", scene::writeFieldValue(field, &tilemap->cellSize),
                                                       scene::writeFieldValue(field, &*size));
        }
    }
}

} // namespace devex::tools::detail
