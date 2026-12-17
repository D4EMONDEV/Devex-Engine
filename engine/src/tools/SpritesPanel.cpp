// The Sprites panel: an image cut into sprites by hand, as Godot cuts regions and Unity sheets. Rectangles drawn on it with the
// mouse, moved and resized by their edges, or found at once: cells of a size, or the drawings that clear pixels part. The
// inspector shows the one chosen, and Apply imports them.
#include "EditorFrame.hpp"
#include "EditorLanguage.hpp"
#include "FormUi.hpp"
#include "SettingsUi.hpp"
#include "SpriteSheetEditing.hpp"
#include "TileAtlasPalette.hpp"
#include "ToolsState.hpp"

#include <devex/core/Profiler.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace devex::tools::detail {

using asset::PixelRect;
using asset::SpriteSlice;
using scene::Entity;
using scene::UiRect;
using namespace rects;
using Button = PanelButton;

namespace {

constexpr std::uint32_t spritesSurface = 28;
// Outlines drawn at once, at most.
constexpr std::size_t maxOutlines = 2048;
// How far a press goes before it draws or moves, in the units of the panel.
constexpr float dragThreshold = 3.0f;

// An edge or a corner of the slice chosen: -1 for its left or its top, 1 for its right or its bottom.
struct Grip
{
    int x = 0;
    int y = 0;
};

constexpr std::array<Grip, 8> grips{{{-1, -1}, {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}}};

[[nodiscard]] platform::Cursor cursorOf(Grip grip) noexcept
{
    if (grip.x == 0)
    {
        return platform::Cursor::ResizeVertical;
    }
    if (grip.y == 0)
    {
        return platform::Cursor::ResizeHorizontal;
    }
    return grip.x == grip.y ? platform::Cursor::ResizeDiagonalDown : platform::Cursor::ResizeDiagonalUp;
}

[[nodiscard]] math::Vec2 lowOf(const PixelRect& rect) noexcept
{
    return {static_cast<float>(rect.x), static_cast<float>(rect.y)};
}

[[nodiscard]] math::Vec2 sizeOf(const PixelRect& rect) noexcept
{
    return {static_cast<float>(rect.width), static_cast<float>(rect.height)};
}

// The slice with one of its edges, or two, where the pointer is.
[[nodiscard]] PixelRect resized(const PixelRect& rect, Grip grip, math::Vec2 pointer, math::Extent2D size) noexcept
{
    const auto edges = [](std::uint32_t low, std::uint32_t length, int side, float at, std::uint32_t limit) {
        const auto wanted = static_cast<std::int64_t>(std::lround(at));
        std::int64_t from = low;
        std::int64_t to = static_cast<std::int64_t>(low) + length;
        if (side < 0)
        {
            from = std::clamp<std::int64_t>(wanted, 0, to - 1);
        }
        else if (side > 0)
        {
            to = std::clamp<std::int64_t>(wanted, from + 1, std::max<std::int64_t>(limit, from + 1));
        }
        return std::pair(static_cast<std::uint32_t>(from), static_cast<std::uint32_t>(to - from));
    };
    const auto [x, width] = edges(rect.x, rect.width, grip.x, pointer.x, size.width);
    const auto [y, height] = edges(rect.y, rect.height, grip.y, pointer.y, size.height);
    return {.x = x, .y = y, .width = width, .height = height};
}

} // namespace

struct SpritesUi : FormUi
{
    SpritesUi()
        : FormUi(spritesSurface)
    {
    }

    enum class Drag : std::uint8_t
    {
        None,
        // Pressed, not moved yet: a click so far.
        Press,
        Draw,
        Move,
        Resize,
    };

    bool built = false;
    float builtFont = 0.0f;
    asset::AssetId shown;

    Entity message;
    Entity toolbar;
    Entity title;
    Button trim;
    Button remove;
    Button undo;
    Button redo;
    Button zoomOut;
    Entity percent;
    Button zoomIn;
    Button fit;
    Entity hint;
    Button revert;
    Button apply;

    Entity tools;
    std::vector<Entity> cellSize;
    std::vector<Entity> cellOffset;
    std::vector<Entity> cellGap;
    Button cutCells;
    Entity distance;
    Button cutDrawings;
    // In their place when the sprites come from the file.
    Entity locked;

    Entity pane;
    Entity sheetBox;
    Entity image;
    Entity outlines;
    std::vector<Entity> outlineViews;
    Entity chosen;
    Entity pivot;
    Entity drawing;
    std::array<Entity, grips.size()> gripViews{};

    TileAtlasView view;
    std::optional<Mouse> panning;
    math::Vec2 lastPointer{0.0f};

    Drag drag = Drag::None;
    // Where the press was, in the pane and in the sheet.
    math::Vec2 pressedAt{0.0f};
    math::Vec2 pressedPixel{0.0f};
    // What the drag moves, as it was.
    std::string dragged;
    PixelRect draggedRect;
    std::optional<Grip> draggedGrip;
    std::optional<PixelRect> drawn;

    [[nodiscard]] float barHeight() const noexcept
    {
        return std::round(font * 2.5f);
    }
    [[nodiscard]] float toolsWidth() const noexcept
    {
        return std::round(font * 18.5f);
    }

    void build(EditorUiKit& kit);
    void say(std::string sentence);
    void syncToolbar(const ToolsState& state, EditorUiKit& kit, const SpriteSheet& sheet);
    void place(const ToolsState& state, const SpriteSheet& sheet);
    void outline(Entity entity, const PixelRect& rect, math::Vec4 color, float width);
    [[nodiscard]] const SpriteSlice* sliceAt(const SpriteSheet& sheet, math::Vec2 pixel) const;
    [[nodiscard]] std::optional<Grip> gripAt(const SpriteSheet& sheet, math::Vec2 at) const;
    void answerTools(ToolsState& state, SpriteSheet& sheet);
    void answerPane(ToolsState& state, SpriteSheet& sheet);
    void answerKeyboard(ToolsState& state, SpriteSheet& sheet);
    void endDrag(const ToolsState& state, SpriteSheet& sheet, bool cancelled);
    void update(ToolsState& state, EditorUiKit& kit, core::Duration delta);
};

void SpritesUi::build(EditorUiKit& kit)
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
    panel.setKeyboardNavigation(false);

    const float edge = std::round(font * 0.5f);
    const float tall = std::round(font * 1.85f);
    const float tool = std::round(font * 1.75f);
    message = text({}, whole(math::Vec4{edge}), "", "dim", false, scene::TextAlign::Center);
    scene().get<scene::UiText>(message).wrap = true;

    // The toolbar: the image, what is done to the sprite chosen, undo, the zoom, what is under the pointer, and Apply.
    toolbar = add({}, "Toolbar", UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 0.0f}, .offsetMin = {edge, 0.0f}, .offsetMax = {-edge, barHeight()}});
    scene().add<scene::UiLayout>(toolbar, scene::UiLayout{.kind = scene::UiLayoutKind::Row, .spacing = font * 0.5f, .align = scene::TextAlign::Left});
    const Entity glyph = icon(kit, toolbar, middle({std::round(font * 1.2f), std::round(font * 1.2f)}), Icon::Scissors, {});
    scene().get<scene::UiImage>(glyph).color = linearColor(themeColors().texture);
    title = asWritten(text(toolbar, middle({font * 6.0f, tall}), "", "text", true));
    trim = toolButton(kit, toolbar, Icon::Scan, middle({tool, tool}));
    tooltip(trim.entity, "Trim the sprite to its visible pixels");
    remove = toolButton(kit, toolbar, Icon::Trash, middle({tool, tool}));
    tooltip(remove.entity, "Delete the sprite (Delete)");
    undo = toolButton(kit, toolbar, Icon::Undo, middle({tool, tool}));
    tooltip(undo.entity, "Undo (Ctrl+Z)");
    redo = toolButton(kit, toolbar, Icon::Redo, middle({tool, tool}));
    tooltip(redo.entity, "Redo (Ctrl+Y)");
    zoomOut = toolButton(kit, toolbar, Icon::Minus, middle({tool, tool}));
    tooltip(zoomOut.entity, "Zoom out");
    percent = text(toolbar, middle({font * 3.6f, tall}), "", "dim", false, scene::TextAlign::Center);
    zoomIn = toolButton(kit, toolbar, Icon::Plus, middle({tool, tool}));
    tooltip(zoomIn.entity, "Zoom in");
    fit = button(kit, toolbar, std::nullopt, "Fit", "button", 0.0f, tall);
    tooltip(fit.entity, "Show the whole image");
    // What is said takes the room left, and is cut where the buttons begin.
    const Entity said = add(toolbar, "Said", grow(tall));
    scene().get<UiRect>(said).clipChildren = true;
    hint = text(said, whole(), "", "dim");
    revert = button(kit, toolbar, Icon::Undo, "Revert", "button", 0.0f, tall);
    tooltip(revert.entity, "Forgets the sprites that are not applied yet");
    apply = button(kit, toolbar, Icon::Check, "Apply", "primary", 0.0f, tall);
    tooltip(apply.entity, "Imports the image again with these sprites");

    // At the left, what cuts the whole image at once.
    tools = add({}, "Tools", UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {0.0f, 1.0f}, .offsetMin = {0.0f, barHeight()}, .offsetMax = {toolsWidth(), 0.0f}});
    buildForm(tools, whole());
    labelWidth = std::round(font * 6.5f);
    const std::array<std::string_view, 2> sides{"w", "h"};
    const std::array<std::string_view, 2> axes{"x", "y"};
    const std::array<std::string_view, 1> one{""};
    const scene::UiNumberField pixels{.minValue = 0.0f, .maxValue = 16384.0f, .step = 1.0f, .dragSpeed = 0.1f, .decimals = 0};
    scene::UiNumberField size = pixels;
    size.minValue = 1.0f;
    {
        Section& cells = card(kit, "Cells");
        makePlain(cells);
        const FormRow sizeRow = formRow(cells, "Size");
        cellSize = numbers(sizeRow.editor, sides, size);
        tooltip(sizeRow.editor, "The pixels of a cell");
        const FormRow offsetRow = formRow(cells, "Start");
        cellOffset = numbers(offsetRow.editor, axes, pixels);
        tooltip(offsetRow.editor, "Where the first cell is, from the top left of the image");
        const FormRow gapRow = formRow(cells, "Spacing");
        cellGap = numbers(gapRow.editor, axes, pixels);
        tooltip(gapRow.editor, "The pixels between two cells");
        cutCells = action(kit, actions(&cells), Icon::Grid, "Cut into Cells");
        tooltip(cutCells.entity, "Cuts the whole image into cells of this size; empty cells are left out");
    }
    {
        Section& drawings = card(kit, "Drawings");
        makePlain(drawings);
        const FormRow gapRow = formRow(drawings, "Distance");
        distance = numbers(gapRow.editor, one, pixels).front();
        tooltip(gapRow.editor, "Drawings that are closer than this, in pixels, are one sprite");
        cutDrawings = action(kit, actions(&drawings), Icon::Sparkles, "Find the Sprites");
        tooltip(cutDrawings.entity, "Makes a sprite of each drawing that clear pixels part from the others");
    }

    locked = text(tools, whole(math::Vec4{edge}), "The sprites are the frames and the slices of the Aseprite file. To cut it here, choose another mode in the inspector.",
                  "dim");
    scene().get<scene::UiText>(locked).wrap = true;
    scene().get<scene::UiText>(locked).verticalAlign = scene::TextVerticalAlign::Top;

    // The image over a checkerboard, the sprites over it, and the one chosen over them all.
    pane = add({}, "Image", UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 1.0f}, .offsetMin = {toolsWidth(), barHeight()}, .offsetMax = {0.0f, 0.0f}, .clipChildren = true},
               "window");
    scene().add<scene::UiImage>(pane);
    // It takes the pointer, with none of the colours of a button.
    scene().add<scene::UiButton>(pane, scene::UiButton{.hoverColor = {1, 1, 1, 1}, .pressedColor = {1, 1, 1, 1}, .disabledColor = {1, 1, 1, 1}, .fadeTime = 0});
    sheetBox = add(pane, "Sheet", whole());
    scene().add<scene::UiImage>(sheetBox, scene::UiImage{.texture = kit.checker(), .raycastTarget = false});
    image = add(sheetBox, "Pixels", whole());
    scene().add<scene::UiImage>(image, scene::UiImage{.raycastTarget = false});
    outlines = add(pane, "Sprites", whole());
    for (Entity* const made : {&chosen, &drawing})
    {
        *made = add(pane, "Sprite", whole());
        scene().add<scene::UiLine>(*made, scene::UiLine{.width = 2.0f, .closed = true});
    }
    for (Entity& made : gripViews)
    {
        made = add(pane, "Edge", UiRect{.visible = false});
        scene().add<scene::UiImage>(made, scene::UiImage{.cornerRadius = 2.0f, .outlineWidth = 1.0f, .raycastTarget = false});
    }
    pivot = add(pane, "Pivot", UiRect{.visible = false});
    scene().add<scene::UiImage>(pivot, scene::UiImage{.cornerRadius = 4.0f, .outlineWidth = 1.0f, .raycastTarget = false});
}

void SpritesUi::say(std::string sentence)
{
    const bool empty = !sentence.empty();
    scene().get<UiRect>(message).visible = empty;
    for (const Entity part : {toolbar, tools, pane})
    {
        scene().get<UiRect>(part).visible = !empty;
    }
    scene().get<scene::UiText>(message).text = std::move(sentence);
}

void SpritesUi::syncToolbar(const ToolsState& state, EditorUiKit& kit, const SpriteSheet& sheet)
{
    const asset::AssetInfo* const info = state.database->find(sheet.texture);
    fitText(kit, title, info != nullptr ? info->name : std::string{}, true);
    const SpriteSlice* const slice = sheet.find(sheet.selected);
    enable(trim, slice != nullptr && !sheet.locked);
    enable(remove, slice != nullptr && !sheet.locked);
    enable(undo, !sheet.undo.empty());
    enable(redo, !sheet.redo.empty());
    enable(revert, sheet.changed());
    enable(apply, sheet.changed());
    scene().get<UiRect>(scroll).visible = !sheet.locked;
    scene().get<UiRect>(locked).visible = sheet.locked;
    scene().get<scene::UiText>(percent).text = std::format("{:.0f}%", view.scale * 100.0f);

    std::string said;
    std::string_view style = "dim";
    if (drawn)
    {
        said = editorFormat("{} x {} pixels", drawn->width, drawn->height);
    }
    else if (!sheet.message.empty())
    {
        said = sheet.message;
        style = "warning";
    }
    else if (slice != nullptr)
    {
        said = std::format("{}: {} x {} ({}, {})", slice->name, slice->rect.width, slice->rect.height, slice->rect.x, slice->rect.y);
    }
    else if (sheet.cut.slices.empty() && !sheet.locked)
    {
        said = editorText("Drag on the image to draw a sprite, or cut it whole at the left.");
    }
    else
    {
        said = editorFormat("{} sprites", sheet.cut.slices.size());
    }
    scene().get<scene::UiText>(asWritten(hint)).text = std::move(said);
    scene().get<UiRect>(hint).style = style;

    const asset::SpriteCells& cells = state.spriteSheetEditor.cells;
    setNumber(cellSize[0], static_cast<float>(cells.width));
    setNumber(cellSize[1], static_cast<float>(cells.height));
    setNumber(cellOffset[0], static_cast<float>(cells.offsetX));
    setNumber(cellOffset[1], static_cast<float>(cells.offsetY));
    setNumber(cellGap[0], static_cast<float>(cells.gapX));
    setNumber(cellGap[1], static_cast<float>(cells.gapY));
    setNumber(distance, static_cast<float>(state.spriteSheetEditor.gap));
}

void SpritesUi::outline(Entity entity, const PixelRect& rect, math::Vec4 color, float width)
{
    const math::Vec2 low = view.offset + lowOf(rect) * view.scale;
    const math::Vec2 size = sizeOf(rect) * view.scale;
    UiRect& box = scene().get<UiRect>(entity);
    box.visible = true;
    box.anchorMin = box.anchorMax = {0.0f, 0.0f};
    box.offsetMin = low;
    box.offsetMax = low + size;
    scene::UiLine& edges = scene().get<scene::UiLine>(entity);
    edges.points = {{0.0f, 0.0f}, {size.x, 0.0f}, size, {0.0f, size.y}};
    edges.color = color;
    edges.width = width;
}

void SpritesUi::place(const ToolsState& state, const SpriteSheet& sheet)
{
    const ThemeColors& colors = themeColors();
    UiRect& box = scene().get<UiRect>(sheetBox);
    box.anchorMin = box.anchorMax = {0.0f, 0.0f};
    box.offsetMin = view.offset;
    box.offsetMax = view.offset + view.pixels * view.scale;
    scene().get<scene::UiImage>(image).texture = sheet.texture;

    // Those in view, the one chosen left for the end.
    const math::Vec4 accent = linearColor(colors.accent);
    std::size_t used = 0;
    for (const SpriteSlice& slice : sheet.cut.slices)
    {
        const math::Vec2 low = view.offset + lowOf(slice.rect) * view.scale;
        const math::Vec2 high = low + sizeOf(slice.rect) * view.scale;
        if (slice.key == sheet.selected || high.x < 0.0f || high.y < 0.0f || low.x > view.viewport.x || low.y > view.viewport.y || used == maxOutlines)
        {
            continue;
        }
        if (used == outlineViews.size())
        {
            const Entity made = add(outlines, "Outline", whole());
            scene().add<scene::UiLine>(made, scene::UiLine{.closed = true});
            outlineViews.push_back(made);
        }
        outline(outlineViews[used++], slice.rect, math::Vec4{accent.x, accent.y, accent.z, 0.6f}, 1.0f);
    }
    for (std::size_t index = used; index < outlineViews.size(); ++index)
    {
        scene().get<UiRect>(outlineViews[index]).visible = false;
    }

    const SpriteSlice* const slice = sheet.find(sheet.selected);
    scene().get<UiRect>(chosen).visible = false;
    scene().get<UiRect>(pivot).visible = false;
    if (slice != nullptr)
    {
        outline(chosen, slice->rect, accent, 2.0f);
        // Where its entity stands, from its bottom-left corner.
        math::Vec2 at{0.5f};
        if (slice->pivot)
        {
            at = *slice->pivot;
        }
        else if (const std::optional<serialization::TextValue> common = state.database->importOption(sheet.texture, "pivot"))
        {
            if (const serialization::TextCall* const call = serialization::asCall(*common, "vec2"); call != nullptr && call->arguments.size() == 2)
            {
                at = {static_cast<float>(serialization::asNumber(call->arguments[0]).value_or(0.5)),
                      static_cast<float>(serialization::asNumber(call->arguments[1]).value_or(0.5))};
            }
        }
        const math::Vec2 center = view.offset + (lowOf(slice->rect) + sizeOf(slice->rect) * math::Vec2{at.x, 1.0f - at.y}) * view.scale;
        UiRect& dot = scene().get<UiRect>(pivot);
        dot.visible = !sheet.locked;
        dot.anchorMin = dot.anchorMax = {0.0f, 0.0f};
        dot.offsetMin = center - math::Vec2{4.0f};
        dot.offsetMax = center + math::Vec2{4.0f};
        scene::UiImage& painted = scene().get<scene::UiImage>(pivot);
        painted.color = accent;
        painted.outlineColor = linearColor(colors.field);
    }
    const float half = std::max(std::round(font * 0.28f), 3.0f);
    for (std::size_t index = 0; index < grips.size(); ++index)
    {
        UiRect& rect = scene().get<UiRect>(gripViews[index]);
        rect.visible = slice != nullptr && !sheet.locked;
        if (!rect.visible)
        {
            continue;
        }
        const math::Vec2 side{static_cast<float>(grips[index].x) * 0.5f + 0.5f, static_cast<float>(grips[index].y) * 0.5f + 0.5f};
        const math::Vec2 center = view.offset + (lowOf(slice->rect) + sizeOf(slice->rect) * side) * view.scale;
        rect.anchorMin = rect.anchorMax = {0.0f, 0.0f};
        rect.offsetMin = center - math::Vec2{half};
        rect.offsetMax = center + math::Vec2{half};
        scene::UiImage& painted = scene().get<scene::UiImage>(gripViews[index]);
        painted.color = linearColor(colors.text);
        painted.outlineColor = accent;
    }
    scene().get<UiRect>(drawing).visible = false;
    if (drawn)
    {
        outline(drawing, *drawn, linearColor(colors.warning), 2.0f);
    }
}

const SpriteSlice* SpritesUi::sliceAt(const SpriteSheet& sheet, math::Vec2 pixel) const
{
    // The smallest one there, so that one inside another can be chosen; the one chosen already when it is there too.
    const SpriteSlice* found = nullptr;
    float smallest = std::numeric_limits<float>::max();
    for (const SpriteSlice& slice : sheet.cut.slices)
    {
        const math::Vec2 low = lowOf(slice.rect);
        const math::Vec2 size = sizeOf(slice.rect);
        if (pixel.x >= low.x && pixel.y >= low.y && pixel.x < low.x + size.x && pixel.y < low.y + size.y && size.x * size.y < smallest)
        {
            found = &slice;
            smallest = size.x * size.y;
        }
    }
    return found;
}

std::optional<Grip> SpritesUi::gripAt(const SpriteSheet& sheet, math::Vec2 at) const
{
    const SpriteSlice* const slice = sheet.locked ? nullptr : sheet.find(sheet.selected);
    if (slice == nullptr)
    {
        return std::nullopt;
    }
    const math::Vec2 low = view.offset + lowOf(slice->rect) * view.scale;
    const math::Vec2 size = sizeOf(slice->rect) * view.scale;
    // Half of a small sprite at most is left to its edges, so that it can still be moved.
    const math::Vec2 inside = math::min(size * 0.2f, math::Vec2{font * 0.5f});
    const float outside = font * 0.5f;
    const auto side = [](float from, float length, float position, float in, float out) -> std::optional<int> {
        if (position < from - out || position > from + length + out)
        {
            return std::nullopt;
        }
        return position < from + in ? -1 : position > from + length - in ? 1 : 0;
    };
    const std::optional<int> x = side(low.x, size.x, at.x, inside.x, outside);
    const std::optional<int> y = side(low.y, size.y, at.y, inside.y, outside);
    return x && y && (*x != 0 || *y != 0) ? std::optional(Grip{*x, *y}) : std::nullopt;
}

void SpritesUi::answerTools(ToolsState& state, SpriteSheet& sheet)
{
    const ui::UiWorld& world = panel.world();
    asset::SpriteCells& cells = state.spriteSheetEditor.cells;
    const auto take = [&](Entity number, std::uint32_t& value, float least) {
        if (world.wasChanged(number))
        {
            value = static_cast<std::uint32_t>(std::lround(std::max(scene().get<scene::UiNumberField>(number).value, least)));
        }
    };
    take(cellSize[0], cells.width, 1.0f);
    take(cellSize[1], cells.height, 1.0f);
    take(cellOffset[0], cells.offsetX, 0.0f);
    take(cellOffset[1], cells.offsetY, 0.0f);
    take(cellGap[0], cells.gapX, 0.0f);
    take(cellGap[1], cells.gapY, 0.0f);
    take(distance, state.spriteSheetEditor.gap, 0.0f);

    const math::Vec2 center = view.viewport * 0.5f;
    if (world.wasClicked(zoomOut.entity))
    {
        view.zoom(1.0f / 1.25f, center);
    }
    else if (world.wasClicked(zoomIn.entity))
    {
        view.zoom(1.25f, center);
    }
    else if (world.wasClicked(fit.entity))
    {
        view.fit();
    }
    else if (world.wasClicked(cutCells.entity))
    {
        static_cast<void>(cutSheetByCells(state, sheet, cells));
    }
    else if (world.wasClicked(cutDrawings.entity))
    {
        static_cast<void>(cutSheetByDrawings(state, sheet, state.spriteSheetEditor.gap));
    }
    else if (world.wasClicked(trim.entity))
    {
        static_cast<void>(trimSlice(state, sheet, sheet.selected));
    }
    else if (world.wasClicked(remove.entity))
    {
        removeSlice(sheet, std::string(sheet.selected));
    }
    else if (world.wasClicked(undo.entity))
    {
        undoSheet(sheet);
    }
    else if (world.wasClicked(redo.entity))
    {
        redoSheet(sheet);
    }
    else if (world.wasClicked(revert.entity))
    {
        revertSheet(sheet);
    }
    else if (world.wasClicked(apply.entity))
    {
        static_cast<void>(applySheet(state, sheet));
    }
    else
    {
        return;
    }
    state.animating = true;
}

void SpritesUi::endDrag(const ToolsState& state, SpriteSheet& sheet, bool cancelled)
{
    if (drag == Drag::Draw && drawn && !cancelled)
    {
        static_cast<void>(addSlice(state, sheet, *drawn));
    }
    else if (drag == Drag::Move || drag == Drag::Resize)
    {
        if (cancelled && !sheet.undo.empty())
        {
            sheet.cut = std::move(sheet.undo.back());
            sheet.undo.pop_back();
        }
        else
        {
            endSheetEdit(sheet);
        }
    }
    drag = Drag::None;
    drawn.reset();
}

void SpritesUi::answerPane(ToolsState& state, SpriteSheet& sheet)
{
    const ui::UiWorld& world = panel.world();
    const ui::LaidOutRect* const area = world.canvases().empty() ? nullptr : world.canvases().front().layout.find(pane);
    if (area == nullptr || !area->visible)
    {
        panning.reset();
        endDrag(state, sheet, true);
        return;
    }
    const ui::UiInput& input = panel.input();
    const math::Vec2 at = input.pointer - area->min;
    const bool over = world.hovered() == pane;
    if (over && input.wheel != 0.0f)
    {
        view.zoom(std::pow(1.25f, input.wheel), at);
        state.animating = true;
    }
    for (const Mouse button : {Mouse::Middle, Mouse::Right})
    {
        if (over && drag == Drag::None && state.input.clicked(button))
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

    const math::Vec2 pixel = view.pixelAt(at);
    if (drag == Drag::None)
    {
        const std::optional<Grip> grip = over ? gripAt(sheet, at) : std::nullopt;
        const SpriteSlice* const under = over ? sliceAt(sheet, pixel) : nullptr;
        if (grip)
        {
            state.input.cursor = cursorOf(*grip);
        }
        tooltip(pane, under != nullptr && !grip ? std::format("{}: {} x {}", under->name, under->rect.width, under->rect.height)
                      : sheet.locked            ? std::string("Wheel: zoom. Middle or right drag: move the image.")
                                                : std::string("Drag: draw a sprite, or move the one there; with Ctrl, always draw. "
                                                              "Wheel: zoom. Middle or right drag: move the image."));
        if (!over || !input.pointerPressed)
        {
            return;
        }
        pressedAt = at;
        pressedPixel = pixel;
        draggedGrip = grip;
        sheet.message.clear();
        if (!grip)
        {
            // With Ctrl, a new sprite is drawn over those there.
            sheet.selected = under != nullptr && !state.input.ctrl() ? under->key : std::string{};
        }
        dragged = sheet.selected;
        const SpriteSlice* const slice = sheet.find(dragged);
        draggedRect = slice != nullptr ? slice->rect : PixelRect{};
        drag = Drag::Press;
        state.animating = true;
        return;
    }

    if (state.input.pressed(platform::Key::Escape, false))
    {
        endDrag(state, sheet, true);
        state.animating = true;
        return;
    }
    if (drag == Drag::Press && math::length(at - pressedAt) > dragThreshold && !sheet.locked)
    {
        drag = draggedGrip ? Drag::Resize : dragged.empty() ? Drag::Draw : Drag::Move;
        if (drag != Drag::Draw)
        {
            beginSheetEdit(sheet);
        }
    }
    if (drag == Drag::Draw)
    {
        drawn = rectBetween(pressedPixel, pixel, sheet.size);
    }
    else if (drag == Drag::Move || drag == Drag::Resize)
    {
        const auto slice = std::ranges::find(sheet.cut.slices, dragged, &SpriteSlice::key);
        if (slice == sheet.cut.slices.end())
        {
            endDrag(state, sheet, true);
            return;
        }
        if (drag == Drag::Move)
        {
            const math::Vec2 moved = pixel - pressedPixel;
            slice->rect = moveInside(draggedRect, draggedRect.x + std::lround(moved.x), draggedRect.y + std::lround(moved.y), sheet.size);
            state.input.cursor = platform::Cursor::Move;
        }
        else
        {
            slice->rect = resized(draggedRect, *draggedGrip, pixel, sheet.size);
            state.input.cursor = cursorOf(*draggedGrip);
        }
    }
    state.animating = true;
    if (!input.pointerDown)
    {
        endDrag(state, sheet, false);
    }
}

void SpritesUi::answerKeyboard(ToolsState& state, SpriteSheet& sheet)
{
    if (!panel.focused() || panel.world().isEditing() || drag != Drag::None)
    {
        return;
    }
    if (state.input.chord(KeyModifiers{.ctrl = true}, 'z'))
    {
        undoSheet(sheet);
    }
    else if (state.input.chord(KeyModifiers{.ctrl = true}, 'y') || state.input.chord(KeyModifiers{.ctrl = true, .shift = true}, 'z'))
    {
        redoSheet(sheet);
    }
    else if (state.input.pressed(platform::Key::Delete, false))
    {
        removeSlice(sheet, std::string(sheet.selected));
    }
    else if (state.input.pressed(platform::Key::Escape, false))
    {
        sheet.selected.clear();
    }
    else if (const SpriteSlice* const slice = sheet.find(sheet.selected); slice != nullptr && !sheet.locked)
    {
        // One pixel at a time, or ten with Shift.
        const std::int64_t by = state.input.shift() ? 10 : 1;
        std::int64_t x = 0;
        std::int64_t y = 0;
        x -= state.input.pressed(platform::Key::Left) ? by : 0;
        x += state.input.pressed(platform::Key::Right) ? by : 0;
        y -= state.input.pressed(platform::Key::Up) ? by : 0;
        y += state.input.pressed(platform::Key::Down) ? by : 0;
        if (x != 0 || y != 0)
        {
            const PixelRect moved = moveInside(slice->rect, slice->rect.x + x, slice->rect.y + y, sheet.size);
            beginSheetEdit(sheet);
            std::ranges::find(sheet.cut.slices, sheet.selected, &SpriteSlice::key)->rect = moved;
            endSheetEdit(sheet);
        }
    }
}

void SpritesUi::update(ToolsState& state, EditorUiKit& kit, core::Duration delta)
{
    kit.refreshTheme(themeColors());
    if (!built || builtFont != state.theme.fontSize)
    {
        setFont(state.theme.fontSize);
        build(kit);
    }
    styleTooltips(themeColors());
    SpriteSheetEditor& editor = state.spriteSheetEditor;
    const float zoom = UiPanel::zoomFor(font);

    // The image selected in the FileSystem, else the one it showed.
    if (isSpriteSheet(state, state.selectedAsset))
    {
        editor.shown = state.selectedAsset;
    }
    SpriteSheet* const sheet = spriteSheet(state, editor.shown);
    const bool ready = sheet != nullptr && sheet->size.width > 0 && sheet->size.height > 0;
    if (!ready)
    {
        drag = Drag::None;
        drawn.reset();
        shown = {};
        say(std::string(state.database == nullptr ? editorText("Open a project to cut its images into sprites.")
                        : sheet == nullptr        ? editorText("Select an image in the FileSystem to cut it into sprites.")
                                                  : editorText("Loading the image...")));
        panel.update(kit, delta, zoom);
        editor.focused = panel.focused();
        return;
    }
    say({});
    const math::Vec2 pixels{static_cast<float>(sheet->size.width), static_cast<float>(sheet->size.height)};
    if (shown != sheet->texture || view.pixels != pixels)
    {
        // Cells as large as those it has, to begin with.
        if (shown != sheet->texture && !sheet->cut.free && !sheet->cut.slices.empty())
        {
            editor.cells = {.width = sheet->cut.slices.front().rect.width, .height = sheet->cut.slices.front().rect.height};
        }
        shown = sheet->texture;
        drag = Drag::None;
        drawn.reset();
        view.pixels = pixels;
        view.fit();
    }
    const ui::UiWorld& world = panel.world();
    if (const ui::LaidOutRect* const area = world.canvases().empty() ? nullptr : world.canvases().front().layout.find(pane); area != nullptr)
    {
        view.resize(area->size());
    }
    syncToolbar(state, kit, *sheet);
    place(state, *sheet);
    layoutCards(kit);
    panel.update(kit, delta, zoom);
    editor.focused = panel.focused();
    answerForm();
    answerTools(state, *sheet);
    answerPane(state, *sheet);
    answerKeyboard(state, *sheet);
}

void drawSpritesPanel(ToolsState& state)
{
    DEVEX_PROFILE_SCOPE("Sprites panel");
    state.spriteSheetEditor.focused = false;
    if (!state.showSprites)
    {
        return;
    }
    if (std::exchange(state.focusSprites, false))
    {
        focusPanel(state, spritesWindow);
    }
    if (!beginDockedPanel(state, spritesWindow))
    {
        return;
    }
    EditorUiKit& kit = editorUiKit(state);
    if (!state.spritesUi)
    {
        state.spritesUi = std::make_shared<SpritesUi>();
    }
    state.spritesUi->update(state, kit, core::Duration(state.input.delta()));
    endDockedPanel(state);
}

void renderSpritesPanel(ToolsState& state, render::RenderWorld& world)
{
    if (state.spritesUi && state.uiKit)
    {
        state.spritesUi->panel.render(*state.uiKit, world, linearColor(themeColors().panel));
    }
}

} // namespace devex::tools::detail
