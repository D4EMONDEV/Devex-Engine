// Drawing the points of a component of the 2D plane in the view, as Godot's editors of Line2D and Polygon2D: a line, a
// filled outline, what hides the 2D lights, the outline of a collider. Anything whose component has a list of points goes.
#include "EditorLanguage.hpp"
#include "InspectorUi.hpp"
#include "ToolsState.hpp"

#include <devex/scene/Components.hpp>
#include <devex/scene/FieldValue.hpp>
#include <devex/scene/Physics2DComponents.hpp>
#include <devex/tools/SceneCommands.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace devex::tools::detail {

namespace {

// How close to a point or a side the mouse must be to take it, in pixels.
constexpr float pickDistance = 9.0f;
constexpr math::Vec4 outlineColor{0.3f, 0.85f, 0.75f, 0.9f};
constexpr math::Vec4 pointColor{1.0f, 0.75f, 0.2f, 1.0f};
constexpr math::Vec4 selectedColor{1.0f, 1.0f, 1.0f, 1.0f};

struct ToolChoice
{
    PointsTool tool;
    std::string_view label;
    std::string_view tooltip;
};
constexpr std::array<ToolChoice, 4> toolChoices{{
    {PointsTool::Move, "Move", "Drag a point in the view. Ctrl, or the snapping of the view, moves it by steps"},
    {PointsTool::Add, "Add", "Click in the view to add a point at the end, or on a side to add one there. Clicking on the first point ends the outline"},
    {PointsTool::Remove, "Remove", "Click on a point in the view to take it away"},
    {PointsTool::Redraw, "Redraw", "Takes every point away, to draw them again with a click each"},
}};

// The lists a component keeps for its points, one value each: its points, then what follows them when it has as many.
struct Points
{
    const scene::ComponentType* type = nullptr;
    void* component = nullptr;
    std::vector<math::Vec2>* points = nullptr;
    std::vector<math::Vec2>* uvs = nullptr;
    std::vector<math::Vec4>* colors = nullptr;
    bool* closed = nullptr;

    [[nodiscard]] bool isValid() const noexcept
    {
        return points != nullptr;
    }
    // Whether its last point joins the first: a fill, or a line that says so.
    [[nodiscard]] bool joins() const noexcept
    {
        return closed == nullptr || *closed;
    }
    // Box2D takes no more.
    [[nodiscard]] std::size_t most() const noexcept
    {
        return type->name() == "PolygonCollider2D" ? std::size_t{8} : std::numeric_limits<std::size_t>::max();
    }
};

template <typename T>
[[nodiscard]] std::vector<T>* listOf(const scene::ComponentType& type, void* component, const char* name, reflection::ValueKind kind)
{
    const reflection::FieldInfo* const field = type.type->findField(name);
    return field != nullptr && field->list != nullptr && field->kind == kind ? static_cast<std::vector<T>*>(field->address(component)) : nullptr;
}

[[nodiscard]] Points pointsOf(scene::Scene& scene, scene::Entity entity, std::string_view name)
{
    const scene::ComponentType* const type = entity.isValid() ? scene::componentRegistry().find(name) : nullptr;
    void* const component = type != nullptr ? type->findMutable(scene, entity) : nullptr;
    if (component == nullptr)
    {
        return {};
    }
    const reflection::FieldInfo* const closed = type->type->findField("closed");
    return {.type = type,
            .component = component,
            .points = listOf<math::Vec2>(*type, component, "points", reflection::ValueKind::Vec2),
            .uvs = listOf<math::Vec2>(*type, component, "uvs", reflection::ValueKind::Vec2),
            .colors = listOf<math::Vec4>(*type, component, "vertex_colors", reflection::ValueKind::Vec4),
            .closed = closed != nullptr && closed->kind == reflection::ValueKind::Bool ? static_cast<bool*>(closed->address(component)) : nullptr};
}

constexpr std::array<const char*, 4> editedFields{"points", "uvs", "vertex_colors", "closed"};

void remember(PointsEditor& editor, const scene::Scene& scene, scene::Entity entity, const Points& edited)
{
    editor.target = scene.uuid(entity);
    editor.before.clear();
    for (const char* const name : editedFields)
    {
        const reflection::FieldInfo* const field = edited.type->type->findField(name);
        editor.before.push_back(field != nullptr ? scene::writeFieldValue(*field, field->address(edited.component)) : serialization::TextValue{});
    }
}

// One step of the history, from what the lists were to what they are.
void commit(ToolsState& state, scene::Scene& scene)
{
    PointsEditor& editor = state.pointsEditor;
    const Points edited = pointsOf(scene, scene.findEntity(editor.target), editor.component);
    if (!edited.isValid() || editor.before.size() != editedFields.size())
    {
        return;
    }
    std::vector<std::unique_ptr<Command>> commands;
    for (std::size_t index = 0; index < editedFields.size(); ++index)
    {
        const reflection::FieldInfo* const field = edited.type->type->findField(editedFields[index]);
        if (field == nullptr)
        {
            continue;
        }
        serialization::TextValue after = scene::writeFieldValue(*field, field->address(edited.component));
        if (after != editor.before[index])
        {
            commands.push_back(makeSetFieldCommand(editor.target, editor.component, editedFields[index], editor.before[index], std::move(after)));
        }
    }
    editor.before.clear();
    if (!commands.empty())
    {
        state.history.recordApplied(makeCompositeCommand(std::move(commands), "Edit Points"));
    }
}

// Puts a point in the lists, with what its neighbours have between them.
void insertPoint(const Points& edited, std::size_t index, math::Vec2 point)
{
    const std::size_t count = edited.points->size();
    const auto at = static_cast<std::ptrdiff_t>(index);
    const auto follow = [&]<typename T>(std::vector<T>* list) {
        if (list != nullptr && list->size() == count && count > 0)
        {
            const T before = (*list)[(index + count - 1) % count];
            const T after = (*list)[index % count];
            list->insert(list->begin() + at, (before + after) * 0.5f);
        }
    };
    follow(edited.uvs);
    follow(edited.colors);
    edited.points->insert(edited.points->begin() + at, point);
}

void erasePoint(const Points& edited, std::size_t index)
{
    const std::size_t count = edited.points->size();
    const auto at = static_cast<std::ptrdiff_t>(index);
    const auto follow = [&]<typename T>(std::vector<T>* list) {
        if (list != nullptr && list->size() == count)
        {
            list->erase(list->begin() + at);
        }
    };
    follow(edited.uvs);
    follow(edited.colors);
    edited.points->erase(edited.points->begin() + at);
}

[[nodiscard]] math::Mat4 worldOf(const scene::Scene& scene, scene::Entity entity)
{
    const scene::WorldTransform* const world = scene.tryGet<scene::WorldTransform>(entity);
    return world != nullptr ? world->matrix : math::Mat4{1.0f};
}

[[nodiscard]] math::Vec3 place(const math::Mat4& world, math::Vec2 local)
{
    return math::Vec3(world * math::Vec4(local, 0.0f, 1.0f));
}

[[nodiscard]] std::optional<std::size_t> pointUnder(const std::vector<math::Vec2>& points, const math::Mat4& world, const ViewportView& view, math::Vec2 mouse)
{
    float best = pickDistance;
    std::optional<std::size_t> found;
    for (std::size_t index = 0; index < points.size(); ++index)
    {
        if (const std::optional<math::Vec2> pixel = view.project(place(world, points[index])))
        {
            if (const float away = math::length(*pixel - mouse); away < best)
            {
                best = away;
                found = index;
            }
        }
    }
    return found;
}

// The side under the mouse, as the index a point put there takes.
[[nodiscard]] std::optional<std::size_t> sideUnder(const std::vector<math::Vec2>& points, bool joins, const math::Mat4& world, const ViewportView& view,
                                                   math::Vec2 mouse)
{
    float best = pickDistance;
    std::optional<std::size_t> found;
    const std::size_t sides = points.size() < 2 ? 0 : points.size() > 2 && joins ? points.size() : points.size() - 1;
    for (std::size_t side = 0; side < sides; ++side)
    {
        const std::optional<math::Vec2> from = view.project(place(world, points[side]));
        const std::optional<math::Vec2> to = view.project(place(world, points[(side + 1) % points.size()]));
        if (from && to)
        {
            if (const float away = distanceToSegment(mouse, *from, *to); away < best)
            {
                best = away;
                found = side + 1;
            }
        }
    }
    return found;
}

// Where the mouse is in the plane of the component, by steps when it snaps.
[[nodiscard]] std::optional<math::Vec2> pointed(const ToolsState& state, const math::Mat4& world, const ViewportView& view, math::Vec2 mouse)
{
    const std::optional<math::Vec3> met = intersectPlane(view.ray(mouse), math::Vec3(world[3]), math::Vec3(world[2]));
    if (!met)
    {
        return std::nullopt;
    }
    math::Vec3 at = *met;
    if (state.input.ctrl() != state.snap)
    {
        at = {std::round(at.x / Gizmo::translationSnap) * Gizmo::translationSnap, std::round(at.y / Gizmo::translationSnap) * Gizmo::translationSnap, at.z};
    }
    return math::Vec2(math::inverse(world) * math::Vec4(at, 1.0f));
}

} // namespace

struct PointsEditorUi
{
    std::string component;
    std::array<PanelButton, toolChoices.size()> tools;
    scene::Entity hint;
};

bool hasEditablePoints(std::string_view component) noexcept
{
    return component == "Line2D" || component == "Polygon2D" || component == "LightOccluder2D" || component == "PolygonCollider2D";
}

void addPointsEditor(InspectorUi& ui, EditorUiKit& kit, Section& section, std::string_view component)
{
    auto editor = std::make_shared<PointsEditorUi>();
    editor->component = component;
    const int group = ui.addGroup(section, "Draw in the View");
    const auto firstLine = section.lines.size();
    const scene::Entity row = ui.actions(&section);
    for (std::size_t index = 0; index < toolChoices.size(); ++index)
    {
        editor->tools[index] = ui.action(kit, row, std::nullopt, toolChoices[index].label);
        ui.tooltip(editor->tools[index].entity, std::string(toolChoices[index].tooltip));
    }
    editor->hint = ui.note(&section, "", "dim", 2.0f);
    for (std::size_t index = firstLine; index < section.lines.size(); ++index)
    {
        section.lines[index].group = group;
    }
    section.pointsEditor = std::move(editor);
}

void syncPointsEditor(InspectorUi& ui, const ToolsState& state, const scene::Scene& edited, scene::Entity entity, Section& section)
{
    PointsEditorUi& shown = *section.pointsEditor;
    const bool mine = state.pointsEditor.component == shown.component;
    for (std::size_t index = 0; index < toolChoices.size(); ++index)
    {
        ui.scene().get<scene::UiRect>(shown.tools[index].entity).style = mine && state.pointsEditor.tool == toolChoices[index].tool ? "primary" : "button";
    }
    // Only read here.
    const Points points = pointsOf(const_cast<scene::Scene&>(edited), entity, shown.component);
    ui.scene().get<scene::UiText>(shown.hint).text =
        points.isValid() ? editorFormat("{} points. Escape stops drawing.", points.points->size()) : std::string{};
}

void answerPointsEditor(InspectorUi& ui, ToolsState& state, scene::Scene& scene, Section& section)
{
    const PointsEditorUi& shown = *section.pointsEditor;
    const ui::UiWorld& world = ui.panel.world();
    PointsEditor& editor = state.pointsEditor;
    for (std::size_t index = 0; index < toolChoices.size(); ++index)
    {
        if (!world.wasClicked(shown.tools[index].entity))
        {
            continue;
        }
        const PointsTool tool = toolChoices[index].tool;
        const bool same = editor.component == shown.component && editor.tool == tool;
        editor.component = shown.component;
        editor.tool = same ? PointsTool::None : tool;
        editor.selected.reset();
        if (tool != PointsTool::Redraw)
        {
            continue;
        }
        // From nothing, one point after the other.
        editor.tool = PointsTool::Add;
        const scene::Entity entity = scene.findEntity(state.selection.active());
        if (const Points points = pointsOf(scene, entity, editor.component); points.isValid())
        {
            remember(editor, scene, entity, points);
            points.points->clear();
            if (points.uvs != nullptr)
            {
                points.uvs->clear();
            }
            if (points.colors != nullptr)
            {
                points.colors->clear();
            }
            commit(state, scene);
        }
    }
}

bool handlePointsEditing(ToolsState& state, scene::Scene& scene, const ViewportView& view, math::Vec2 mouse, bool hovered)
{
    PointsEditor& editor = state.pointsEditor;
    const scene::Entity entity = scene.findEntity(state.selection.active());
    const Points edited = editor.tool != PointsTool::None ? pointsOf(scene, entity, editor.component) : Points{};
    if (!edited.isValid() || state.playState != PlayState::Editing)
    {
        if (editor.dragging)
        {
            editor.dragging = false;
            commit(state, scene);
        }
        editor.selected.reset();
        if (editor.tool != PointsTool::None && entity.isValid() && !edited.isValid())
        {
            // Another kind of entity: what it is drawn with is chosen again.
            editor.tool = PointsTool::None;
        }
        return false;
    }
    if (state.viewportFocused && !editor.dragging && state.input.pressed(platform::Key::Escape, true))
    {
        editor.tool = PointsTool::None;
        return false;
    }
    const math::Mat4 world = worldOf(scene, entity);
    if (editor.dragging)
    {
        if (const std::optional<math::Vec2> at = pointed(state, world, view, mouse); at && editor.selected && *editor.selected < edited.points->size())
        {
            (*edited.points)[*editor.selected] = *at;
        }
        if (state.input.released(Mouse::Left))
        {
            editor.dragging = false;
            commit(state, scene);
        }
        return true;
    }
    if (!hovered || !state.input.clicked(Mouse::Left))
    {
        return true;
    }
    state.viewportFocused = true;
    const std::optional<std::size_t> under = pointUnder(*edited.points, world, view, mouse);
    remember(editor, scene, entity, edited);
    switch (editor.tool)
    {
    case PointsTool::Move:
        editor.selected = under;
        editor.dragging = under.has_value();
        break;
    case PointsTool::Add:
        if (under && *under == 0 && edited.points->size() >= 3)
        {
            // Back to the first one: the outline is whole.
            if (edited.closed != nullptr)
            {
                *edited.closed = true;
            }
            editor.tool = PointsTool::Move;
            commit(state, scene);
            break;
        }
        if (under)
        {
            editor.selected = under;
            editor.dragging = true;
            break;
        }
        if (edited.points->size() >= edited.most())
        {
            break;
        }
        if (const std::optional<math::Vec2> at = pointed(state, world, view, mouse))
        {
            const std::size_t index = sideUnder(*edited.points, edited.joins(), world, view, mouse).value_or(edited.points->size());
            insertPoint(edited, index, *at);
            editor.selected = index;
            editor.dragging = true;
        }
        break;
    case PointsTool::Remove:
        if (under)
        {
            erasePoint(edited, *under);
            editor.selected.reset();
            commit(state, scene);
        }
        break;
    case PointsTool::Redraw:
    case PointsTool::None:
        break;
    }
    return true;
}

void addPointsOverlay(const ToolsState& state, scene::Scene& scene, const ViewportView& view, std::vector<render::OverlayVertex>& lines)
{
    const PointsEditor& editor = state.pointsEditor;
    const scene::Entity entity = scene.findEntity(state.selection.active());
    const Points edited = editor.tool != PointsTool::None ? pointsOf(scene, entity, editor.component) : Points{};
    if (!edited.isValid())
    {
        return;
    }
    const math::Mat4 world = worldOf(scene, entity);
    const std::vector<math::Vec2>& points = *edited.points;
    const std::size_t sides = points.size() < 2 ? 0 : points.size() > 2 && edited.joins() ? points.size() : points.size() - 1;
    for (std::size_t side = 0; side < sides; ++side)
    {
        lines.push_back({place(world, points[side]), outlineColor});
        lines.push_back({place(world, points[(side + 1) % points.size()]), outlineColor});
    }
    for (std::size_t index = 0; index < points.size(); ++index)
    {
        const math::Vec3 at = place(world, points[index]);
        const float size = view.worldSize(at, index == 0 ? 6.0f : 4.5f);
        const math::Vec4 color = editor.selected == index ? selectedColor : pointColor;
        // A square around each, the first one larger: where the outline ends.
        const std::array<math::Vec3, 4> corners{at + math::Vec3{-size, -size, 0.0f}, at + math::Vec3{size, -size, 0.0f}, at + math::Vec3{size, size, 0.0f},
                                                at + math::Vec3{-size, size, 0.0f}};
        for (std::size_t corner = 0; corner < corners.size(); ++corner)
        {
            lines.push_back({corners[corner], color});
            lines.push_back({corners[(corner + 1) % corners.size()], color});
        }
    }
}

} // namespace devex::tools::detail
