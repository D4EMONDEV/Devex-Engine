// The Tiles panel: what paints the selected tilemap, as the TileMap panel of Godot. Its tools at the top, the layers of the map at the
// left, and at the right the tiles of the tileset on their image, its terrains, or its stamps. The painting itself is in
// TilePainter.cpp.
#include "EditorDock.hpp"
#include "EditorFrame.hpp"
#include "EditorLanguage.hpp"
#include "FormUi.hpp"
#include "SettingsUi.hpp"
#include "TileAtlasPalette.hpp"
#include "TilePainting.hpp"
#include "ToolsState.hpp"

#include <devex/core/Profiler.hpp>
#include <devex/runtime/SceneExtraction.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace devex::tools::detail {

using scene::Entity;
using scene::UiRect;
using namespace rects;
using Button = PanelButton;

namespace {

constexpr std::uint32_t tilesSurface = 29;
// Outlines of tiles drawn at once over their image, and tiles drawn in the picture of a stamp, at most.
constexpr std::size_t maxOutlines = 1024;
constexpr std::size_t maxPictureTiles = 256;
// How far a press goes before it takes several tiles, in the units of the panel.
constexpr float dragThreshold = 3.0f;

struct ToolEntry
{
    TileTool tool;
    Icon icon;
    const char* tip;
    const char* hint;
};

constexpr std::array<ToolEntry, 8> toolEntries{{
    {TileTool::None, Icon::Pointer, "Select entities: the tiles are left alone", "Choose a tile, then paint it in the view."},
    {TileTool::Paint, Icon::Pencil, "Paint", "Drag to paint. Ctrl: pick a tile. Shift: erase."},
    {TileTool::Line, Icon::LineTool, "Line", "Drag a line of tiles. Ctrl: pick a tile. Shift: erase."},
    {TileTool::Rectangle, Icon::Square, "Rectangle", "Drag a rectangle of tiles. Ctrl: pick a tile. Shift: erase."},
    {TileTool::Fill, Icon::Bucket, "Fill", "Click cells that touch each other to fill them. Shift: empty them."},
    {TileTool::Erase, Icon::Eraser, "Erase", "Drag to erase."},
    {TileTool::Pick, Icon::Pipette, "Pick", "Click a tile, or drag around several, to paint with them."},
    {TileTool::Select, Icon::SquareDashed, "Select tiles", "Drag around tiles to select them. Shift: add to the selection."},
}};

constexpr std::array<std::pair<TilePalette, const char*>, 3> paletteTabs{{
    {TilePalette::Tiles, "Tiles"},
    {TilePalette::Terrains, "Terrains"},
    {TilePalette::Stamps, "Stamps"},
}};

// What a card of the terrains, of the stamps or of the tiles without an image shows.
struct CardItem
{
    // The terrain set and its terrain, the index of the stamp, or the tile.
    std::int32_t set = 0;
    std::int32_t index = 0;
    std::string label;
    std::string tip;
    asset::TileStamp picture;
    std::optional<math::Vec4> color;
    // A title over the cards that follow, when they come in several groups.
    std::string heading;
};

// The tile that shows a terrain: the one with the most of it around, and the likeliest of those.
[[nodiscard]] std::uint32_t tileOfTerrain(const asset::TilesetData& tileset, std::int32_t set, std::int32_t terrain)
{
    std::uint32_t best = 0;
    std::pair<std::ptrdiff_t, float> most{-1, 0.0f};
    for (const asset::TileData& tile : tileset.tiles)
    {
        if (tile.terrainSet == set && tile.terrain == terrain)
        {
            const std::pair<std::ptrdiff_t, float> score{std::ranges::count(tile.terrainBits, terrain), tile.probability};
            if (score > most)
            {
                most = score;
                best = tile.id;
            }
        }
    }
    return best;
}

} // namespace

struct TilesUi : FormUi
{
    TilesUi()
        : FormUi(tilesSurface)
    {
    }

    bool built = false;
    float builtFont = 0.0f;

    Entity message;
    Entity toolbar;
    std::array<Button, toolEntries.size()> tools{};
    Button turnLeft;
    Button turnRight;
    Button mirrorX;
    Button mirrorY;
    Button scatter;
    Entity hint;
    Entity place;

    // The layers of the map.
    struct LayerRow
    {
        Entity row;
        Button eye;
        Entity name;
        Entity order;
        core::Uuid uuid;
    };
    Entity layersSide;
    Button dim;
    Button lower;
    Button raise;
    Button addLayer;
    Entity layerList;
    Entity layerRows;
    std::vector<LayerRow> layers;
    std::string layersKey;

    // The palette.
    Entity palette;
    std::array<Button, paletteTabs.size()> tabs{};
    Entity said;
    // Of the tiles.
    Entity tileControls;
    Entity source;
    Button zoomOut;
    Entity percent;
    Button zoomIn;
    Button fit;
    // Of the terrains.
    Entity terrainControls;
    Button connect;
    Button path;
    // Of the stamps.
    Entity stampControls;
    Button keep;
    Entity stampName;
    Button removeStamp;

    Entity pane;
    Entity sheet;
    Entity image;
    Entity outlines;
    std::vector<Entity> outlineViews;
    Entity hover;
    Entity taken;

    struct Card
    {
        Entity entity;
        Entity picture;
        std::vector<Entity> images;
        Entity label;
        // The title over it, for the first card of a group.
        Entity heading;
    };
    Entity cardList;
    Entity cardContent;
    Entity cardNote;
    std::vector<Card> cards;
    std::vector<CardItem> items;

    // What the palette was read from.
    std::shared_ptr<const asset::TilesetData> tileset;
    asset::AssetId tilesetId;
    std::uint64_t revision = 0;
    double retryAt = 0.0;
    bool missing = false;
    math::Vec2 cellSize{1.0f};
    std::optional<TilePalette> shownPalette;
    float shownWidth = 0.0f;

    std::vector<TileAtlasSource> sources;
    std::size_t sourceIndex = 0;
    std::uint32_t followed = 0;
    TileAtlasView view;
    std::optional<Mouse> panning;
    math::Vec2 lastPointer{0.0f};
    std::uint32_t hovered = 0;
    // Where a press on the image started, in its pixels and in the pane, while it lasts.
    std::optional<math::Vec2> pressedPixel;
    math::Vec2 pressedAt{0.0f};
    bool dragging = false;

    // The stamp whose name shows.
    std::string chosenStamp;

    [[nodiscard]] float barHeight() const noexcept
    {
        return std::round(font * 2.5f);
    }
    [[nodiscard]] float sideWidth() const noexcept
    {
        return std::round(font * 15.0f);
    }
    [[nodiscard]] const TileAtlasSource* atlas() const noexcept
    {
        return sourceIndex < sources.size() ? &sources[sourceIndex] : nullptr;
    }
    // Whether the palette is the image of the tiles, rather than cards.
    [[nodiscard]] bool showsImage(const TilePainter& painter) const noexcept
    {
        return painter.palette == TilePalette::Tiles && atlas() != nullptr && atlas()->texture.isValid();
    }
    [[nodiscard]] std::optional<ui::LaidOutRect> placed(Entity entity)
    {
        const ui::UiWorld& world = panel.world();
        const ui::LaidOutRect* const rect = world.canvases().empty() ? nullptr : world.canvases().front().layout.find(entity);
        return rect != nullptr ? std::optional(*rect) : std::nullopt;
    }

    void build(EditorUiKit& kit);
    void buildToolbar(EditorUiKit& kit);
    void buildLayers(EditorUiKit& kit);
    void buildPalette(EditorUiKit& kit);
    void say(std::string_view sentence);
    void choose(const Button& target, bool chosen);

    void syncToolbar(const ToolsState& state, scene::Scene& edited);
    void syncLayers(const ToolsState& state, EditorUiKit& kit, scene::Scene& edited, Entity tilemap);
    void read(const ToolsState& state, const std::shared_ptr<const asset::TilesetData>& from, asset::AssetId id, math::Vec2 size);
    void syncPalette(const ToolsState& state, EditorUiKit& kit);
    void makeItems(const ToolsState& state);
    void syncCards(const ToolsState& state, EditorUiKit& kit);
    void drawPicture(const ToolsState& state, Card& card, const CardItem& item, float size);
    void placeImage(const ToolsState& state);
    void outline(Entity entity, math::Vec2 low, math::Vec2 high, math::Vec4 color, float width);

    void answerToolbar(ToolsState& state, scene::Scene& edited);
    void answerLayers(ToolsState& state, scene::Scene& edited, Entity tilemap);
    void answerPalette(ToolsState& state, scene::Scene& edited);
    void answerImage(ToolsState& state);
    void answerCards(ToolsState& state);
    void answerStamps(ToolsState& state, scene::Scene& edited);
    void update(ToolsState& state, scene::Scene& edited, EditorUiKit& kit, core::Duration delta);
};

void TilesUi::build(EditorUiKit& kit)
{
    std::vector<Entity> children;
    for (Entity child = scene().firstChild(panel.canvas()); child.isValid(); child = scene().nextSibling(child))
    {
        children.push_back(child);
    }
    for (const Entity child : children)
    {
        scene().destroyEntity(child);
    }
    built = true;
    builtFont = font;
    sections.clear();
    formRows.clear();
    notes.clear();
    grids.clear();
    outlineViews.clear();
    cards.clear();
    layers.clear();
    layersKey.clear();
    shownPalette.reset();
    panel.setKeyboardNavigation(false);

    message = text({}, whole(math::Vec4{std::round(font * 0.5f)}), "", "dim", false, scene::TextAlign::Center);
    scene().get<scene::UiText>(message).wrap = true;
    buildToolbar(kit);
    buildLayers(kit);
    buildPalette(kit);
}

void TilesUi::buildToolbar(EditorUiKit& kit)
{
    const float edge = std::round(font * 0.5f);
    const float tall = std::round(font * 1.85f);
    const float tool = std::round(font * 1.75f);
    toolbar = add({}, "Toolbar", UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 0.0f}, .offsetMin = {edge, 0.0f}, .offsetMax = {-edge, barHeight()}});
    scene().add<scene::UiLayout>(toolbar, scene::UiLayout{.kind = scene::UiLayoutKind::Row, .spacing = font * 0.35f, .align = scene::TextAlign::Left});
    for (std::size_t index = 0; index < toolEntries.size(); ++index)
    {
        tools[index] = toolButton(kit, toolbar, toolEntries[index].icon, middle({tool, tool}));
        tooltip(tools[index].entity, toolEntries[index].tip);
    }
    const auto between = [&] {
        const Entity separator = add(toolbar, "Separator", middle({1.0f, std::round(font * 1.3f)}), "group_separator");
        scene().add<scene::UiImage>(separator, scene::UiImage{.raycastTarget = false});
    };
    between();
    turnLeft = toolButton(kit, toolbar, Icon::TurnLeft, middle({tool, tool}));
    tooltip(turnLeft.entity, "Turn left, by a quarter (Z)");
    turnRight = toolButton(kit, toolbar, Icon::TurnRight, middle({tool, tool}));
    tooltip(turnRight.entity, "Turn right, by a quarter (X)");
    mirrorX = toolButton(kit, toolbar, Icon::MirrorX, middle({tool, tool}));
    tooltip(mirrorX.entity, "Mirror from left to right (C)");
    mirrorY = toolButton(kit, toolbar, Icon::MirrorY, middle({tool, tool}));
    tooltip(mirrorY.entity, "Mirror from top to bottom (V)");
    scatter = toolButton(kit, toolbar, Icon::Dice, middle({tool, tool}));
    tooltip(scatter.entity, "Scatter: each cell takes one of the tiles chosen by chance, as often as their probability says");
    between();
    // What is said takes the room left, and is cut where the place under the mouse begins.
    said = add(toolbar, "Said", grow(tall));
    scene().get<UiRect>(said).clipChildren = true;
    hint = text(said, whole(), "", "dim");
    place = asWritten(text(toolbar, middle({font * 6.0f, tall}), "", "dim", false, scene::TextAlign::Right));
}

void TilesUi::buildLayers(EditorUiKit& kit)
{
    const float edge = std::round(font * 0.5f);
    const float tall = std::round(font * 1.85f);
    const float tool = std::round(font * 1.55f);
    layersSide = add({}, "Layers", UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {0.0f, 1.0f}, .offsetMin = {0.0f, barHeight()}, .offsetMax = {sideWidth(), 0.0f}});
    const Entity header = add(layersSide, "Header", UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 0.0f}, .offsetMin = {edge, 0.0f}, .offsetMax = {-edge, tall}});
    scene().add<scene::UiLayout>(header, scene::UiLayout{.kind = scene::UiLayoutKind::Row, .spacing = font * 0.25f, .align = scene::TextAlign::Left});
    text(header, grow(tall), "Map Layers", "text", true);
    dim = toolButton(kit, header, Icon::Layers, middle({tool, tool}));
    tooltip(dim.entity, "Show the other layers faint while this one is painted");
    raise = toolButton(kit, header, Icon::ChevronUp, middle({tool, tool}));
    tooltip(raise.entity, "Bring the layer forward");
    lower = toolButton(kit, header, Icon::ChevronDown, middle({tool, tool}));
    tooltip(lower.entity, "Send the layer backward");
    addLayer = toolButton(kit, header, Icon::Plus, middle({tool, tool}));
    tooltip(addLayer.entity, "Add an empty layer in front of this one: a Tilemap with the same tileset");
    layerList = add(layersSide, "List",
                    UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 1.0f}, .offsetMin = {0.0f, tall + 2.0f}, .offsetMax = {0.0f, 0.0f}, .clipChildren = true}, "scroll");
    scene().add<scene::UiScroll>(layerList, scene::UiScroll{});
    layerRows = add(layerList, "Rows", UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 0.0f}, .offsetMin = {edge, 0.0f}, .offsetMax = {-edge - 6.0f, 1.0f}});
    scene().add<scene::UiLayout>(layerRows, scene::UiLayout{.kind = scene::UiLayoutKind::Column, .spacing = 2.0f, .align = scene::TextAlign::Left});
}

void TilesUi::buildPalette(EditorUiKit& kit)
{
    const float edge = std::round(font * 0.5f);
    const float tall = std::round(font * 1.85f);
    const float tool = std::round(font * 1.55f);
    palette = add({}, "Palette", UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 1.0f}, .offsetMin = {sideWidth(), barHeight()}, .offsetMax = {0.0f, 0.0f}});
    const Entity header = add(palette, "Header", UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 0.0f}, .offsetMin = {0.0f, 0.0f}, .offsetMax = {-edge, tall}});
    scene().add<scene::UiLayout>(header, scene::UiLayout{.kind = scene::UiLayoutKind::Row, .spacing = font * 0.35f, .align = scene::TextAlign::Left});
    for (std::size_t index = 0; index < paletteTabs.size(); ++index)
    {
        tabs[index] = button(kit, header, std::nullopt, paletteTabs[index].second, "button", 0.0f, tall - 4.0f);
    }
    tooltip(tabs[0].entity, "Paints tiles as they are");
    tooltip(tabs[1].entity, "Paints terrains, whose tiles join those around");
    tooltip(tabs[2].entity, "Paints groups of tiles kept in the tileset");
    const auto controls = [&](const char* name) {
        const Entity made = add(header, name, grow(tall));
        scene().add<scene::UiLayout>(made, scene::UiLayout{.kind = scene::UiLayoutKind::Row, .spacing = font * 0.35f, .align = scene::TextAlign::Right});
        return made;
    };

    tileControls = controls("Tile Controls");
    const Entity box = add(tileControls, "Source", middle({std::round(font * 14.0f), tall - 4.0f}));
    source = asWritten(choice(box));
    tooltip(source, "The image the tiles come from");
    zoomOut = toolButton(kit, tileControls, Icon::Minus, middle({tool, tool}));
    tooltip(zoomOut.entity, "Zoom out");
    percent = text(tileControls, middle({font * 3.6f, tall}), "", "dim", false, scene::TextAlign::Center);
    zoomIn = toolButton(kit, tileControls, Icon::Plus, middle({tool, tool}));
    tooltip(zoomIn.entity, "Zoom in");
    fit = button(kit, tileControls, std::nullopt, "Fit", "button", 0.0f, tall - 4.0f);
    tooltip(fit.entity, "Show the whole image");

    terrainControls = controls("Terrain Controls");
    connect = button(kit, terrainControls, std::nullopt, "Connect", "button", 0.0f, tall - 4.0f);
    tooltip(connect.entity, "The cells painted join every cell of the same terrain around them");
    path = button(kit, terrainControls, std::nullopt, "Path", "button", 0.0f, tall - 4.0f);
    tooltip(path.entity, "The cells join only those painted before and after them in the stroke: roads, rivers, fences");

    stampControls = controls("Stamp Controls");
    const Entity named = add(stampControls, "Name", middle({std::round(font * 12.0f), tall - 4.0f}));
    stampName = textField(named, "Name");
    tooltip(stampName, "The name of the stamp chosen, which game code places it by");
    removeStamp = toolButton(kit, stampControls, Icon::Trash, middle({tool, tool}));
    tooltip(removeStamp.entity, "Delete the stamp chosen");
    keep = button(kit, stampControls, Icon::Stamp, "Keep as Stamp", "button", 0.0f, tall - 4.0f);
    tooltip(keep.entity, "Keeps in the tileset the tiles selected in the view, or those painted with");

    // The image over a checkerboard, and the tiles chosen over it.
    const UiRect below{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 1.0f}, .offsetMin = {0.0f, tall + 2.0f}, .offsetMax = {0.0f, 0.0f}, .clipChildren = true};
    pane = add(palette, "Image", below, "window");
    scene().add<scene::UiImage>(pane);
    // It takes the pointer, with none of the colours of a button.
    scene().add<scene::UiButton>(pane, scene::UiButton{.hoverColor = {1, 1, 1, 1}, .pressedColor = {1, 1, 1, 1}, .disabledColor = {1, 1, 1, 1}, .fadeTime = 0});
    sheet = add(pane, "Sheet", whole());
    scene().add<scene::UiImage>(sheet, scene::UiImage{.texture = kit.checker(), .raycastTarget = false});
    image = add(sheet, "Pixels", whole());
    scene().add<scene::UiImage>(image, scene::UiImage{.raycastTarget = false});
    outlines = add(pane, "Tiles", whole());
    for (Entity* const made : {&hover, &taken})
    {
        *made = add(pane, "Outline", whole());
        scene().add<scene::UiLine>(*made, scene::UiLine{.width = 2.0f, .closed = true});
    }

    // The terrains and the stamps, as cards.
    cardList = add(palette, "Cards", below, "scroll");
    scene().add<scene::UiScroll>(cardList, scene::UiScroll{});
    cardContent = add(cardList, "Content", UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 0.0f}, .offsetMin = {0.0f, 0.0f}, .offsetMax = {-10.0f, 1.0f}});
    cardNote = text(palette, UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 1.0f}, .offsetMin = {edge, tall + edge}, .offsetMax = {-edge, -edge}}, "", "dim");
    scene().get<scene::UiText>(cardNote).wrap = true;
    scene().get<scene::UiText>(cardNote).verticalAlign = scene::TextVerticalAlign::Top;
}

void TilesUi::say(std::string_view sentence)
{
    const bool empty = !sentence.empty();
    scene().get<UiRect>(message).visible = empty;
    for (const Entity part : {toolbar, layersSide, palette})
    {
        scene().get<UiRect>(part).visible = !empty;
    }
    scene().get<scene::UiText>(message).text = std::string(sentence);
}

void TilesUi::choose(const Button& target, bool chosen)
{
    scene().get<UiRect>(target.entity).style = chosen ? "primary" : "button";
}

void TilesUi::syncToolbar(const ToolsState& state, scene::Scene& edited)
{
    const TilePainter& painter = state.tilePainter;
    const bool terrains = painter.palette == TilePalette::Terrains;
    const std::size_t selected = painter.tool == TileTool::Select ? selectedCells(state, edited).size() : 0;
    const bool turns = selected != 0 || (!terrains && !painter.brush.cells.empty());
    for (std::size_t index = 0; index < toolEntries.size(); ++index)
    {
        choose(tools[index], toolEntries[index].tool == painter.tool);
    }
    const bool square = tileset == nullptr || tileset->grid.shape == asset::TileShape::Square;
    enable(turnLeft, turns && square);
    enable(turnRight, turns && square);
    enable(mirrorX, turns);
    enable(mirrorY, turns);
    enable(scatter, !terrains);
    choose(scatter, painter.scatter && !terrains);

    std::string sentence;
    std::string_view style = "dim";
    if (tileset == nullptr)
    {
        sentence = editorText("Give the Tilemap a tileset in the inspector to paint it.");
        style = "warning";
    }
    else if (selected != 0)
    {
        sentence = editorFormat("{} tiles selected. Drag: move. Ctrl: copy. Delete: empty.", selected);
    }
    else if (!terrains && painter.brush.cells.empty() &&
             (painter.tool == TileTool::Paint || painter.tool == TileTool::Line || painter.tool == TileTool::Rectangle || painter.tool == TileTool::Fill))
    {
        sentence = editorText("Choose what to paint with under this.");
        style = "warning";
    }
    else
    {
        const auto entry = std::ranges::find(toolEntries, painter.tool, &ToolEntry::tool);
        sentence = editorText(entry->hint);
    }
    scene().get<scene::UiText>(asWritten(hint)).text = std::move(sentence);
    scene().get<UiRect>(hint).style = style;
    scene().get<scene::UiText>(place).text = painter.hovered ? std::format("({}, {})", painter.hovered->x, painter.hovered->y) : std::string{};
}

void TilesUi::syncLayers(const ToolsState& state, EditorUiKit& kit, scene::Scene& edited, Entity tilemap)
{
    const std::vector<Entity> found = tileLayers(edited, tilemap);
    std::string key;
    for (const Entity layer : found)
    {
        key += edited.uuid(layer).toString() + "|";
    }
    if (key != layersKey)
    {
        for (const LayerRow& row : layers)
        {
            scene().destroyEntity(row.row);
        }
        layers.clear();
        const float tall = line - 4.0f;
        for (const Entity layer : found)
        {
            LayerRow made{.uuid = edited.uuid(layer)};
            made.row = add(layerRows, "Layer", wide(line), "soft_row");
            scene().add<scene::UiImage>(made.row);
            scene().add<scene::UiButton>(made.row);
            scene().add<scene::UiLayout>(
                made.row, scene::UiLayout{.kind = scene::UiLayoutKind::Row, .spacing = font * 0.35f, .padding = {3.0f, 0.0f, font * 0.5f, 0.0f}, .align = scene::TextAlign::Left});
            made.eye = toolButton(kit, made.row, Icon::Eye, middle({tall, tall}));
            scene().get<UiRect>(made.eye.entity).style = "row_button";
            made.name = asWritten(text(made.row, grow(tall), "", "text"));
            made.order = asWritten(text(made.row, middle({font * 2.2f, tall}), "", "dim", false, scene::TextAlign::Right));
            tooltip(made.order, "Its order: the highest is in front");
            layers.push_back(made);
        }
        scene().get<UiRect>(layerRows).offsetMax.y = (line + 2.0f) * static_cast<float>(layers.size());
        layersKey = std::move(key);
    }
    for (std::size_t index = 0; index < layers.size(); ++index)
    {
        const LayerRow& row = layers[index];
        const bool painted = found[index] == tilemap;
        const bool hidden = state.hiddenEntities.contains(row.uuid);
        scene().get<UiRect>(row.row).style = painted ? "soft_row_selected" : "soft_row";
        scene().get<UiRect>(row.eye.entity).style = painted ? "row_button_selected" : "row_button";
        scene().get<scene::UiImage>(row.eye.icon).texture = kit.icon(hidden ? Icon::EyeOff : Icon::Eye);
        tooltip(row.eye.entity, hidden ? "Show in Viewport" : "Hide in Viewport");
        scene().get<scene::UiText>(row.name).text = std::string(edited.name(found[index]));
        scene().get<UiRect>(row.name).style = hidden ? "dim" : "text";
        scene().get<scene::UiText>(row.order).text = std::to_string(edited.get<scene::Tilemap>(found[index]).order);
    }
    choose(dim, state.tilePainter.dimOthers);
    enable(raise, !found.empty() && found.front() != tilemap);
    enable(lower, !found.empty() && found.back() != tilemap);
}

void TilesUi::read(const ToolsState& state, const std::shared_ptr<const asset::TilesetData>& from, asset::AssetId id, math::Vec2 size)
{
    const std::uint64_t now = state.database != nullptr ? state.database->revision() : 0;
    if (tileset == from && tilesetId == id && revision == now && cellSize == size && !(missing && state.input.time() >= retryAt))
    {
        return;
    }
    if (tilesetId != id)
    {
        chosenStamp.clear();
    }
    const asset::AssetId previous = atlas() != nullptr ? atlas()->texture : asset::AssetId{};
    tileset = from;
    tilesetId = id;
    revision = now;
    cellSize = size;
    // Sprites load in the background: those that are not there yet are asked again.
    retryAt = state.input.time() + 0.5;
    sources = from != nullptr ? makeTileAtlases(from->tiles, state.sprites) : std::vector<TileAtlasSource>{};
    missing = std::ranges::any_of(sources, [](const TileAtlasSource& each) {
        return !each.texture.isValid() && std::ranges::any_of(each.regions, [](const TileAtlasRegion& region) { return region.sprite.isValid(); });
    });
    sourceIndex = 0;
    std::vector<std::string> labels;
    for (std::size_t index = 0; index < sources.size(); ++index)
    {
        const asset::AssetInfo* const info = state.database != nullptr ? state.database->find(sources[index].texture) : nullptr;
        labels.push_back(!sources[index].texture.isValid() ? std::string(editorText("Tiles without an image"))
                         : info != nullptr                 ? info->name
                                                           : sources[index].texture.uuid.toString());
        if (sources[index].texture == previous)
        {
            sourceIndex = index;
        }
    }
    setChoice(source, std::move(labels), static_cast<std::int32_t>(sourceIndex));
    if (atlas() != nullptr && (atlas()->texture != previous || view.pixels != atlas()->pixels))
    {
        view.pixels = math::max(atlas()->pixels, math::Vec2{1.0f});
        view.fit();
    }
    followed = 0;
    shownPalette.reset();
}

void TilesUi::makeItems(const ToolsState& state)
{
    items.clear();
    const TilePalette shown = state.tilePainter.palette;
    if (tileset == nullptr)
    {
        return;
    }
    if (shown == TilePalette::Terrains)
    {
        for (std::size_t set = 0; set < tileset->terrainSets.size(); ++set)
        {
            const asset::TerrainSetData& terrains = tileset->terrainSets[set];
            for (std::size_t index = 0; index < terrains.terrains.size(); ++index)
            {
                const asset::TerrainData& terrain = terrains.terrains[index];
                CardItem item{.set = static_cast<std::int32_t>(set),
                              .index = static_cast<std::int32_t>(index),
                              .label = terrain.name.empty() ? editorFormat("Terrain {}", index + 1) : terrain.name,
                              .color = terrain.color};
                if (const std::uint32_t tile = tileOfTerrain(*tileset, item.set, item.index); tile != 0)
                {
                    item.picture.cells = {{math::IVec2{0}, tile}};
                }
                if (index == 0 && tileset->terrainSets.size() > 1)
                {
                    item.heading = editorFormat("Terrain set {}", set + 1);
                }
                item.tip = item.label;
                items.push_back(std::move(item));
            }
        }
    }
    else if (shown == TilePalette::Stamps)
    {
        for (std::size_t index = 0; index < tileset->stamps.size(); ++index)
        {
            const asset::TileStamp& stamp = tileset->stamps[index];
            items.push_back({.index = static_cast<std::int32_t>(index),
                             .label = stamp.name,
                             .tip = std::format("{}: {}", stamp.name, editorFormat("{} tiles", stamp.cells.size())),
                             .picture = stamp});
        }
    }
    else if (atlas() != nullptr && !atlas()->texture.isValid())
    {
        for (const TileAtlasRegion& region : atlas()->regions)
        {
            const asset::TileData* const tile = tileset->find(region.tile);
            const asset::AssetInfo* const prefab = tile != nullptr && state.database != nullptr ? state.database->find(tile->prefab) : nullptr;
            items.push_back({.index = static_cast<std::int32_t>(region.tile),
                             .label = std::format("{}: {}", region.tile, prefab != nullptr ? prefab->name : std::string(editorText("(no sprite)"))),
                             .tip = editorFormat("Tile {}", region.tile)});
        }
    }
}

void TilesUi::drawPicture(const ToolsState& state, Card& card, const CardItem& item, float size)
{
    struct Piece
    {
        runtime::TileBox box;
        std::uint32_t value = 0;
        asset::AssetId sprite;
        float ground = 0.0f;
    };
    std::vector<Piece> pieces;
    math::Vec2 low{std::numeric_limits<float>::max()};
    math::Vec2 high{std::numeric_limits<float>::lowest()};
    for (const auto& [cell, value] : item.picture.cells)
    {
        const asset::TileData* const tile = tileset->find(scene::tileIdOf(value));
        const asset::AssetId shown = tile != nullptr ? tile->spriteAt(0.0) : asset::AssetId{};
        const std::shared_ptr<const asset::SpriteData> sprite = shown.isValid() && state.sprites ? state.sprites(shown) : nullptr;
        if (sprite == nullptr || pieces.size() == maxPictureTiles)
        {
            missing = missing || shown.isValid();
            continue;
        }
        const runtime::TileBox box = runtime::tileBox(*tileset, *tile, cellSize, {.cell = cell, .value = value}, sprite->size());
        low = math::min(low, box.center - box.size * 0.5f);
        high = math::max(high, box.center + box.size * 0.5f);
        pieces.push_back({.box = box, .value = value, .sprite = shown, .ground = tileset->grid.middleOf(cell).y});
    }
    // As the tilemap draws them: the highest first.
    std::ranges::stable_sort(pieces, std::greater{}, &Piece::ground);
    const math::Vec2 whole = high - low;
    const float scale = pieces.empty() ? 1.0f : size / std::max({whole.x, whole.y, 0.0001f});
    while (card.images.size() < pieces.size())
    {
        const Entity made = add(card.picture, "Tile", UiRect{.anchorMin = {0.5f, 0.5f}, .anchorMax = {0.5f, 0.5f}});
        scene().add<scene::UiImage>(made, scene::UiImage{.raycastTarget = false});
        card.images.push_back(made);
    }
    for (std::size_t index = 0; index < card.images.size(); ++index)
    {
        UiRect& rect = scene().get<UiRect>(card.images[index]);
        rect.visible = index < pieces.size();
        if (!rect.visible)
        {
            continue;
        }
        const Piece& piece = pieces[index];
        const bool transposed = (piece.value & scene::tileTransposed) != 0;
        const float flipX = (piece.value & scene::tileFlipX) != 0 ? -1.0f : 1.0f;
        const float flipY = (piece.value & scene::tileFlipY) != 0 ? -1.0f : 1.0f;
        const math::Vec2 away = (piece.box.center - (low + high) * 0.5f) * scale;
        const math::Vec2 half = (transposed ? math::Vec2{piece.box.size.y, piece.box.size.x} : piece.box.size) * scale * 0.5f;
        rect.offsetMin = math::Vec2{away.x, -away.y} - half;
        rect.offsetMax = math::Vec2{away.x, -away.y} + half;
        // Transposed is turned by a quarter to the left, after a mirror.
        rect.rotation = transposed ? -std::numbers::pi_v<float> * 0.5f : 0.0f;
        rect.scale = transposed ? math::Vec2{flipY, -flipX} : math::Vec2{flipX, flipY};
        scene().get<scene::UiImage>(card.images[index]).texture = piece.sprite;
    }
}

void TilesUi::syncCards(const ToolsState& state, EditorUiKit& kit)
{
    static_cast<void>(kit);
    const std::optional<ui::LaidOutRect> area = placed(cardList);
    const float width = area ? area->size().x : 0.0f;
    if (shownPalette != state.tilePainter.palette || std::abs(width - shownWidth) > 0.5f)
    {
        if (shownPalette != state.tilePainter.palette)
        {
            makeItems(state);
        }
        shownPalette = state.tilePainter.palette;
        shownWidth = width;
        const bool stamps = state.tilePainter.palette == TilePalette::Stamps;
        const float picture = std::round(font * (stamps ? 4.6f : 2.8f));
        const float gapBetween = std::round(font * 0.35f);
        const math::Vec2 size{std::round(font * (stamps ? 13.0f : 11.0f)), picture + gapBetween * 2.0f};
        const auto columns = static_cast<std::size_t>(std::max(1.0f, std::floor((width - 10.0f) / (size.x + gapBetween))));
        while (cards.size() < items.size())
        {
            Card made;
            made.entity = add(cardContent, "Card", whole(), "soft_row");
            scene().add<scene::UiImage>(made.entity);
            scene().add<scene::UiButton>(made.entity);
            made.picture = add(made.entity, "Picture", whole());
            scene().add<scene::UiImage>(made.picture, scene::UiImage{.color = math::Vec4{0.0f}, .cornerRadius = 3.0f, .raycastTarget = false});
            made.label = asWritten(text(made.entity, whole(), "", "text"));
            scene().get<scene::UiText>(made.label).wrap = true;
            made.heading = asWritten(text(cardContent, whole(), "", "dim", true));
            cards.push_back(made);
        }
        float top = gapBetween;
        std::size_t column = 0;
        for (std::size_t index = 0; index < cards.size(); ++index)
        {
            Card& card = cards[index];
            const bool used = index < items.size();
            scene().get<UiRect>(card.entity).visible = used;
            scene().get<UiRect>(card.heading).visible = used && !items[index].heading.empty();
            if (!used)
            {
                continue;
            }
            const CardItem& item = items[index];
            if (!item.heading.empty())
            {
                top += column != 0 ? size.y + gapBetween : 0.0f;
                column = 0;
                UiRect& title = scene().get<UiRect>(card.heading);
                title.anchorMin = {0.0f, 0.0f};
                title.anchorMax = {1.0f, 0.0f};
                title.offsetMin = {gapBetween, top};
                title.offsetMax = {0.0f, top + line};
                scene().get<scene::UiText>(card.heading).text = item.heading;
                top += line;
            }
            else if (column == columns)
            {
                top += size.y + gapBetween;
                column = 0;
            }
            UiRect& rect = scene().get<UiRect>(card.entity);
            rect.anchorMin = rect.anchorMax = {0.0f, 0.0f};
            rect.offsetMin = {gapBetween + static_cast<float>(column) * (size.x + gapBetween), top};
            rect.offsetMax = rect.offsetMin + size;
            ++column;
            const bool pictured = !item.picture.cells.empty() || item.color;
            UiRect& drawn = scene().get<UiRect>(card.picture);
            drawn.visible = pictured;
            drawn.anchorMin = drawn.anchorMax = {0.0f, 0.0f};
            drawn.offsetMin = math::Vec2{gapBetween};
            drawn.offsetMax = math::Vec2{gapBetween + picture};
            scene::UiImage& frame = scene().get<scene::UiImage>(card.picture);
            frame.outlineWidth = item.color ? 2.0f : 0.0f;
            frame.outlineColor = item.color.value_or(math::Vec4{0.0f});
            UiRect& label = scene().get<UiRect>(card.label);
            label.anchorMin = {0.0f, 0.0f};
            label.anchorMax = {1.0f, 1.0f};
            label.offsetMin = {pictured ? picture + gapBetween * 2.5f : gapBetween * 1.5f, 0.0f};
            label.offsetMax = {-gapBetween, 0.0f};
            scene().get<scene::UiText>(card.label).text = item.label;
            tooltip(card.entity, item.tip);
            drawPicture(state, card, item, picture - (item.color ? font * 0.5f : 0.0f));
        }
        scene().get<UiRect>(cardContent).offsetMax.y = top + (column != 0 ? size.y + gapBetween : 0.0f);
    }
    const TilePainter& painter = state.tilePainter;
    for (std::size_t index = 0; index < items.size() && index < cards.size(); ++index)
    {
        const CardItem& item = items[index];
        const bool chosen = painter.palette == TilePalette::Terrains ? painter.terrainSet == item.set && painter.terrain == item.index
                            : painter.palette == TilePalette::Stamps ? !chosenStamp.empty() && item.label == chosenStamp
                                                                     : brushTile(painter) == static_cast<std::uint32_t>(item.index);
        scene().get<UiRect>(cards[index].entity).style = chosen ? "soft_row_selected" : "soft_row";
    }
}

void TilesUi::syncPalette(const ToolsState& state, EditorUiKit& kit)
{
    const TilePainter& painter = state.tilePainter;
    for (std::size_t index = 0; index < paletteTabs.size(); ++index)
    {
        choose(tabs[index], paletteTabs[index].first == painter.palette);
    }
    // A tile picked in the view shows on the image it comes from.
    if (const std::uint32_t tile = brushTile(painter); tile != followed)
    {
        followed = tile;
        const auto found = std::ranges::find_if(sources, [tile](const TileAtlasSource& each) {
            return std::ranges::find(each.regions, tile, &TileAtlasRegion::tile) != each.regions.end();
        });
        if (tile != 0 && found != sources.end() && static_cast<std::size_t>(found - sources.begin()) != sourceIndex)
        {
            sourceIndex = static_cast<std::size_t>(found - sources.begin());
            view.pixels = math::max(found->pixels, math::Vec2{1.0f});
            view.fit();
            shownPalette.reset();
        }
    }
    const bool pictured = showsImage(painter);
    scene().get<UiRect>(tileControls).visible = painter.palette == TilePalette::Tiles;
    scene().get<UiRect>(terrainControls).visible = painter.palette == TilePalette::Terrains;
    scene().get<UiRect>(stampControls).visible = painter.palette == TilePalette::Stamps;
    scene().get<UiRect>(scene().parent(source)).visible = sources.size() > 1;
    scene().get<scene::UiDropdown>(source).selected = static_cast<std::int32_t>(sourceIndex);
    for (const Entity part : {zoomOut.entity, percent, zoomIn.entity, fit.entity})
    {
        scene().get<UiRect>(part).visible = pictured;
    }
    scene().get<scene::UiText>(percent).text = std::format("{:.0f}%", view.scale * 100.0f);
    choose(connect, !painter.path);
    choose(path, painter.path);

    scene().get<UiRect>(pane).visible = pictured;
    scene().get<UiRect>(cardList).visible = !pictured;
    if (pictured)
    {
        placeImage(state);
    }
    else
    {
        syncCards(state, kit);
    }
    std::string_view note;
    if (tileset != nullptr && !pictured && items.empty())
    {
        note = painter.palette == TilePalette::Terrains ? "The tileset has no terrain. Select it in the FileSystem: the inspector adds terrain sets and paints them on its tiles."
               : painter.palette == TilePalette::Stamps ? "No stamp yet. Select tiles in the view with the Select tool, or several in the palette, then keep them as a stamp."
                                                        : "The tileset has no tile. Select it in the FileSystem: the inspector adds the sprites of an image.";
    }
    scene().get<UiRect>(cardNote).visible = !note.empty();
    scene().get<scene::UiText>(cardNote).text = std::string(note);

    const asset::TileStamp* const stamp = tileset != nullptr ? tileset->findStamp(chosenStamp) : nullptr;
    setText(stampName, stamp != nullptr ? stamp->name : std::string{});
    scene().get<scene::UiInput>(stampName).interactable = stamp != nullptr;
    scene().get<UiRect>(stampName).opacity = stamp != nullptr ? 1.0f : 0.45f;
    enable(removeStamp, stamp != nullptr);
}

void TilesUi::outline(Entity entity, math::Vec2 low, math::Vec2 high, math::Vec4 color, float width)
{
    UiRect& box = scene().get<UiRect>(entity);
    box.visible = true;
    box.anchorMin = box.anchorMax = {0.0f, 0.0f};
    box.offsetMin = view.offset + low * view.scale;
    box.offsetMax = view.offset + high * view.scale;
    const math::Vec2 size = box.offsetMax - box.offsetMin;
    scene::UiLine& edges = scene().get<scene::UiLine>(entity);
    edges.points = {{0.0f, 0.0f}, {size.x, 0.0f}, size, {0.0f, size.y}};
    edges.color = color;
    edges.width = width;
}

void TilesUi::placeImage(const ToolsState& state)
{
    const TileAtlasSource& shown = *atlas();
    const std::optional<ui::LaidOutRect> area = placed(pane);
    if (area)
    {
        view.resize(area->size());
    }
    UiRect& box = scene().get<UiRect>(sheet);
    box.anchorMin = box.anchorMax = {0.0f, 0.0f};
    box.offsetMin = view.offset;
    box.offsetMax = view.offset + view.pixels * view.scale;
    scene().get<scene::UiImage>(image).texture = shown.texture;

    // The tiles painted with stand out; the others are parted by thin lines once they are large enough.
    const math::Vec4 accent = linearColor(themeColors().accent);
    std::size_t used = 0;
    const auto next = [&] {
        if (used == outlineViews.size())
        {
            const Entity made = add(outlines, "Outline", whole());
            scene().add<scene::UiLine>(made, scene::UiLine{.closed = true});
            outlineViews.push_back(made);
        }
        return outlineViews[used++];
    };
    const auto inView = [&](const TileAtlasRegion& region) {
        const math::Vec2 low = view.offset + region.min * view.scale;
        const math::Vec2 high = view.offset + region.max * view.scale;
        return high.x >= 0.0f && high.y >= 0.0f && low.x <= view.viewport.x && low.y <= view.viewport.y;
    };
    const auto painted = [&](const TileAtlasRegion& region) {
        return std::ranges::any_of(state.tilePainter.brush.cells, [&](const auto& entry) { return scene::tileIdOf(entry.second) == region.tile; });
    };
    for (const bool chosen : {false, true})
    {
        for (const TileAtlasRegion& region : shown.regions)
        {
            if (used == maxOutlines || !inView(region) || (!chosen && (region.max.x - region.min.x) * view.scale < 12.0f) || painted(region) != chosen)
            {
                continue;
            }
            outline(next(), region.min, region.max, chosen ? accent : math::Vec4{accent.x, accent.y, accent.z, 0.18f}, chosen ? 2.0f : 1.0f);
        }
    }
    for (std::size_t index = used; index < outlineViews.size(); ++index)
    {
        scene().get<UiRect>(outlineViews[index]).visible = false;
    }
    scene().get<UiRect>(hover).visible = false;
    scene().get<UiRect>(taken).visible = false;
    if (const auto region = std::ranges::find(shown.regions, hovered, &TileAtlasRegion::tile); hovered != 0 && region != shown.regions.end() && !dragging)
    {
        outline(hover, region->min, region->max, math::Vec4{accent.x, accent.y, accent.z, 0.6f}, 2.0f);
    }
    if (dragging && pressedPixel)
    {
        const math::Vec2 pointer = view.pixelAt(lastPointer);
        outline(taken, math::min(*pressedPixel, pointer), math::max(*pressedPixel, pointer), linearColor(themeColors().warning), 2.0f);
    }
}

void TilesUi::answerToolbar(ToolsState& state, scene::Scene& edited)
{
    const ui::UiWorld& world = panel.world();
    TilePainter& painter = state.tilePainter;
    for (std::size_t index = 0; index < toolEntries.size(); ++index)
    {
        if (world.wasClicked(tools[index].entity))
        {
            painter.tool = toolEntries[index].tool;
            state.animating = true;
        }
    }
    if (world.wasClicked(turnLeft.entity))
    {
        turnTiles(state, edited, 1);
    }
    else if (world.wasClicked(turnRight.entity))
    {
        turnTiles(state, edited, -1);
    }
    else if (world.wasClicked(mirrorX.entity))
    {
        mirrorTiles(state, edited, true, false);
    }
    else if (world.wasClicked(mirrorY.entity))
    {
        mirrorTiles(state, edited, false, true);
    }
    else if (world.wasClicked(scatter.entity))
    {
        painter.scatter = !painter.scatter;
    }
    else
    {
        return;
    }
    state.animating = true;
}

void TilesUi::answerLayers(ToolsState& state, scene::Scene& edited, Entity tilemap)
{
    const ui::UiWorld& world = panel.world();
    for (const LayerRow& row : layers)
    {
        if (world.wasClicked(row.eye.entity))
        {
            if (!state.hiddenEntities.erase(row.uuid))
            {
                state.hiddenEntities.insert(row.uuid);
            }
            state.animating = true;
            return;
        }
        if (world.wasClicked(row.row) && !state.selection.contains(row.uuid))
        {
            state.selection.set(row.uuid);
            state.animating = true;
            return;
        }
        if (world.wasDoubleClicked(row.row))
        {
            // The scene tree edits the name in place.
            startRename(state, row.uuid);
            return;
        }
    }
    if (world.wasClicked(dim.entity))
    {
        state.tilePainter.dimOthers = !state.tilePainter.dimOthers;
    }
    else if (world.wasClicked(addLayer.entity))
    {
        addTileLayer(state, edited, tilemap);
    }
    else if (world.wasClicked(raise.entity))
    {
        moveTileLayer(state, edited, tilemap, true);
    }
    else if (world.wasClicked(lower.entity))
    {
        moveTileLayer(state, edited, tilemap, false);
    }
    else
    {
        return;
    }
    state.animating = true;
}

void TilesUi::answerImage(ToolsState& state)
{
    TilePainter& painter = state.tilePainter;
    const std::optional<ui::LaidOutRect> area = placed(pane);
    if (!area || !area->visible || !showsImage(painter))
    {
        panning.reset();
        pressedPixel.reset();
        dragging = false;
        hovered = 0;
        return;
    }
    const ui::UiInput& input = panel.input();
    const ui::UiWorld& world = panel.world();
    const math::Vec2 at = input.pointer - area->min;
    const bool over = world.hovered() == pane;
    if (over && input.wheel != 0.0f)
    {
        view.zoom(std::pow(1.25f, input.wheel), at);
        state.animating = true;
    }
    for (const Mouse button : {Mouse::Middle, Mouse::Right})
    {
        if (over && !pressedPixel && state.input.clicked(button))
        {
            panning = button;
            lastPointer = panel.unitsOf(state.input.mouse());
        }
    }
    if (panning)
    {
        if (!state.input.down(*panning))
        {
            panning.reset();
        }
        else
        {
            const math::Vec2 pointer = panel.unitsOf(state.input.mouse());
            view.pan(pointer - lastPointer);
            lastPointer = pointer;
            state.input.cursor = platform::Cursor::Move;
            state.animating = true;
        }
        return;
    }

    const TileAtlasSource& shown = *atlas();
    const math::Vec2 pixel = view.pixelAt(at);
    const std::uint32_t under = over ? shown.tileAt(pixel) : 0;
    if (under != hovered)
    {
        hovered = under;
        state.animating = true;
    }
    const auto region = std::ranges::find(shown.regions, under, &TileAtlasRegion::tile);
    const asset::AssetInfo* const info = region != shown.regions.end() && state.database != nullptr ? state.database->find(region->sprite) : nullptr;
    tooltip(pane, under != 0 ? editorFormat("Tile {}: {}", under, info != nullptr ? info->name : std::string{})
                             : std::string("Drag: take several tiles. Shift: add one, or leave one out. Wheel: zoom. Middle or right drag: move the image."));
    if (!pressedPixel)
    {
        if (over && input.pointerPressed)
        {
            pressedPixel = pixel;
            pressedAt = at;
            dragging = false;
            state.animating = true;
        }
        return;
    }
    if (state.input.pressed(platform::Key::Escape, false))
    {
        pressedPixel.reset();
        dragging = false;
        state.animating = true;
        return;
    }
    dragging = dragging || math::length(at - pressedAt) > dragThreshold;
    lastPointer = at;
    state.animating = true;
    if (input.pointerDown)
    {
        return;
    }

    std::vector<std::uint32_t> chosen;
    if (state.input.shift())
    {
        for (const auto& [cell, value] : painter.brush.cells)
        {
            chosen.push_back(scene::tileIdOf(value));
        }
    }
    if (dragging)
    {
        for (const std::uint32_t tile : shown.tilesWithin(*pressedPixel, pixel))
        {
            if (std::ranges::find(chosen, tile) == chosen.end())
            {
                chosen.push_back(tile);
            }
        }
    }
    else if (const std::vector<std::uint32_t> there = shown.tilesAt(*pressedPixel); !there.empty())
    {
        // Variants that share their place in the image come one after the other.
        const auto current = std::ranges::find(there, brushTile(painter));
        const std::uint32_t tile = state.input.shift() || current == there.end() ? there.front()
                                   : current + 1 == there.end()                  ? there.front()
                                                                                : *(current + 1);
        if (std::erase(chosen, tile) == 0)
        {
            chosen.push_back(tile);
        }
    }
    pressedPixel.reset();
    dragging = false;
    if (const asset::TileStamp taken_ = stampFromAtlas(shown, chosen); !taken_.cells.empty())
    {
        takeBrush(painter, taken_, tileset->grid);
        followed = brushTile(painter);
    }
}

void TilesUi::answerCards(ToolsState& state)
{
    const ui::UiWorld& world = panel.world();
    TilePainter& painter = state.tilePainter;
    for (std::size_t index = 0; index < items.size() && index < cards.size(); ++index)
    {
        if (!world.wasClicked(cards[index].entity))
        {
            continue;
        }
        const CardItem& item = items[index];
        if (painter.palette == TilePalette::Terrains)
        {
            painter.terrainSet = item.set;
            painter.terrain = item.index;
            if (painter.tool == TileTool::None || painter.tool == TileTool::Erase || painter.tool == TileTool::Pick || painter.tool == TileTool::Select)
            {
                painter.tool = TileTool::Paint;
            }
        }
        else if (painter.palette == TilePalette::Stamps)
        {
            chosenStamp = item.label;
            painter.scatter = false;
            takeBrush(painter, item.picture, tileset->grid);
        }
        else
        {
            takeBrush(painter, asset::TileStamp{.cells = {{math::IVec2{0}, static_cast<std::uint32_t>(item.index)}}}, tileset->grid);
        }
        state.animating = true;
        return;
    }
}

void TilesUi::answerStamps(ToolsState& state, scene::Scene& edited)
{
    const ui::UiWorld& world = panel.world();
    if (tileset == nullptr)
    {
        return;
    }
    if (world.wasClicked(keep.entity))
    {
        const std::string made = keepStamp(state, edited);
        chosenStamp = made.empty() ? chosenStamp : made;
        state.animating = true;
    }
    else if (world.wasClicked(removeStamp.entity))
    {
        static_cast<void>(editTileset(state, tilesetId, [&](asset::TilesetData& data) { std::erase_if(data.stamps, [&](const asset::TileStamp& each) { return each.name == chosenStamp; }); }));
        chosenStamp.clear();
        state.animating = true;
    }
    else if (endedField.isValid() && endedField == stampName)
    {
        const std::string wanted = scene().get<scene::UiText>(stampName).text;
        if (!wanted.empty() && wanted != chosenStamp && tileset->findStamp(wanted) == nullptr &&
            editTileset(state, tilesetId, [&](asset::TilesetData& data) {
                for (asset::TileStamp& each : data.stamps)
                {
                    each.name = each.name == chosenStamp ? wanted : each.name;
                }
            }))
        {
            chosenStamp = wanted;
        }
        state.animating = true;
    }
}

void TilesUi::answerPalette(ToolsState& state, scene::Scene& edited)
{
    const ui::UiWorld& world = panel.world();
    TilePainter& painter = state.tilePainter;
    for (std::size_t index = 0; index < paletteTabs.size(); ++index)
    {
        if (world.wasClicked(tabs[index].entity))
        {
            painter.palette = paletteTabs[index].first;
            state.animating = true;
        }
    }
    const math::Vec2 center = view.viewport * 0.5f;
    if (world.wasChanged(source))
    {
        const std::int32_t wanted = scene().get<scene::UiDropdown>(source).selected;
        if (wanted >= 0 && static_cast<std::size_t>(wanted) < sources.size())
        {
            sourceIndex = static_cast<std::size_t>(wanted);
            view.pixels = math::max(sources[sourceIndex].pixels, math::Vec2{1.0f});
            view.fit();
            shownPalette.reset();
            state.animating = true;
        }
    }
    else if (world.wasClicked(zoomOut.entity))
    {
        view.zoom(1.0f / 1.25f, center);
        state.animating = true;
    }
    else if (world.wasClicked(zoomIn.entity))
    {
        view.zoom(1.25f, center);
        state.animating = true;
    }
    else if (world.wasClicked(fit.entity))
    {
        view.fit();
        state.animating = true;
    }
    else if (world.wasClicked(connect.entity) || world.wasClicked(path.entity))
    {
        painter.path = world.wasClicked(path.entity);
        state.animating = true;
    }
    answerImage(state);
    answerCards(state);
    answerStamps(state, edited);
}

void TilesUi::update(ToolsState& state, scene::Scene& edited, EditorUiKit& kit, core::Duration delta)
{
    kit.refreshTheme(themeColors());
    if (!built || builtFont != state.theme.fontSize)
    {
        setFont(state.theme.fontSize);
        build(kit);
    }
    styleTooltips(themeColors());
    const float zoom = UiPanel::zoomFor(font);

    Entity entity;
    const scene::Tilemap* const tilemap = paintedTilemap(state, edited, entity);
    if (tilemap == nullptr || state.playState != PlayState::Editing)
    {
        pressedPixel.reset();
        dragging = false;
        say(state.database == nullptr                  ? "Open a project to paint its tilemaps."
            : state.playState != PlayState::Editing ? "Stop the game to paint its tilemaps."
                                                    : "Select a Tilemap to paint it, or add one from the 2D entities.");
        panel.update(kit, delta, zoom);
        return;
    }
    say({});
    followTileset(state.tilePainter, *tilemap);
    read(state, tilesetOf(state, *tilemap), tilemap->tileset, tilemap->cellSize);
    syncToolbar(state, edited);
    syncLayers(state, kit, edited, entity);
    syncPalette(state, kit);
    enable(keep, canKeepStamp(state, edited));
    panel.update(kit, delta, zoom);
    if (panel.focused() && !panel.world().isEditing())
    {
        answerTileKeys(state, edited);
    }
    answerForm();
    answerToolbar(state, edited);
    answerPalette(state, edited);
    // Last: another layer, or a new one, takes the place of what is painted.
    answerLayers(state, edited, entity);
}

namespace {

// The panel comes as a tilemap is selected and gives its place back when it no longer is, as Godot does with those of its bottom dock.
void followSelection(ToolsState& state, scene::Scene& scene)
{
    TilePainter& painter = state.tilePainter;
    if (!state.showTiles)
    {
        painter.cameByItself = false;
        painter.frontBefore.clear();
    }
    const core::Uuid active = state.selection.active();
    if (active == painter.shownFor || state.playState != PlayState::Editing || state.database == nullptr)
    {
        return;
    }
    painter.shownFor = active;
    Entity entity;
    const bool tilemap = paintedTilemap(state, scene, entity) != nullptr;
    const std::optional<DockSlot> slot = state.dock.slotOf(tilesWindow);
    if (!slot)
    {
        return;
    }
    std::string& front = state.dock.front[static_cast<std::size_t>(*slot)];
    if (tilemap && (!state.showTiles || front != tilesWindow))
    {
        painter.cameByItself = !state.showTiles;
        painter.frontBefore = front;
        state.showTiles = true;
        front = tilesWindow;
        state.animating = true;
    }
    else if (!tilemap)
    {
        if (!painter.frontBefore.empty() && front == tilesWindow)
        {
            front = painter.frontBefore;
        }
        state.showTiles = state.showTiles && !painter.cameByItself;
        painter.cameByItself = false;
        painter.frontBefore.clear();
        state.animating = true;
    }
}

} // namespace

void drawTilesPanel(ToolsState& state, scene::Scene& scene)
{
    DEVEX_PROFILE_SCOPE("Tiles panel");
    followSelection(state, scene);
    if (!state.showTiles)
    {
        return;
    }
    if (std::exchange(state.focusTiles, false))
    {
        focusPanel(state, tilesWindow);
    }
    if (!beginDockedPanel(state, tilesWindow))
    {
        return;
    }
    EditorUiKit& kit = editorUiKit(state);
    if (!state.tilesUi)
    {
        state.tilesUi = std::make_shared<TilesUi>();
    }
    state.tilesUi->update(state, scene, kit, core::Duration(state.input.delta()));
    endDockedPanel(state);
}

void renderTilesPanel(ToolsState& state, render::RenderWorld& world)
{
    if (state.tilesUi && state.uiKit)
    {
        state.tilesUi->panel.render(*state.uiKit, world, linearColor(themeColors().panel));
    }
}

} // namespace devex::tools::detail
