#include "EditorFrame.hpp"
#include "EditorLanguage.hpp"
#include "SettingsUi.hpp"
#include "ToolsState.hpp"
#include "TwoDScreen.hpp"

#include <devex/core/Profiler.hpp>
#include <devex/asset/Project.hpp>
#include <devex/core/Log.hpp>
#include <devex/core/Path.hpp>
#include <devex/platform/Input.hpp>
#include <devex/scene/ComponentRegistry.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/Shape2DComponents.hpp>
#include <devex/scene/FieldValue.hpp>
#include <devex/scene/Prefab.hpp>
#include <devex/scene/UiComponents.hpp>
#include <devex/tools/SceneCommands.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <cmath>
#include <format>
#include <limits>
#include <utility>

namespace devex::tools::detail {
namespace {

using platform::Key;
using platform::MouseButton;

// Icons of entities without a mesh are selected within this distance of their position.
constexpr float iconPickRadius = 14.0f;
// A press that moves less than this is a click.
constexpr float clickTolerance = 4.0f;

[[nodiscard]] math::Mat4 worldMatrixOf(const scene::Scene& scene, scene::Entity entity)
{
    const scene::WorldTransform* const world = entity.isValid() ? scene.tryGet<scene::WorldTransform>(entity) : nullptr;
    return world != nullptr ? world->matrix : math::Mat4{1.0f};
}

// Calls the function with the entities that show an icon in the viewport, and where.
template <typename Function>
void forEachIcon(const ToolsState& state, scene::Scene& scene, Function&& function)
{
    const auto consider = [&](scene::Entity entity, const scene::WorldTransform& world) {
        if (!isHidden(state, scene, entity))
        {
            function(entity, math::Vec3(world.matrix[3]));
        }
    };
    for ([[maybe_unused]] auto [entity, world, light] : scene.view<scene::WorldTransform, scene::DirectionalLight>())
    {
        consider(entity, world);
    }
    for ([[maybe_unused]] auto [entity, world, light] : scene.view<scene::WorldTransform, scene::PointLight>())
    {
        consider(entity, world);
    }
    for ([[maybe_unused]] auto [entity, world, light] : scene.view<scene::WorldTransform, scene::SpotLight>())
    {
        consider(entity, world);
    }
    for ([[maybe_unused]] auto [entity, world, camera] : scene.view<scene::WorldTransform, scene::Camera>())
    {
        consider(entity, world);
    }
}

// The light or camera whose icon is under the mouse, or an invalid entity.
[[nodiscard]] scene::Entity iconAt(const ToolsState& state, scene::Scene& scene, const ViewportView& view, math::Vec2 mouse)
{
    scene::Entity closest;
    float closestDistance = iconPickRadius * state.pixelsPerPoint;
    forEachIcon(state, scene, [&](scene::Entity entity, math::Vec3 position) {
        const std::optional<math::Vec2> pixel = view.project(position);
        if (const float distance = pixel ? math::length(*pixel - mouse) : std::numeric_limits<float>::max();
            distance < closestDistance)
        {
            closest = entity;
            closestDistance = distance;
        }
    });
    return closest;
}

// The lights and cameras whose icons are inside a rectangle of viewport pixels.
[[nodiscard]] std::vector<core::Uuid> iconsIn(const ToolsState& state, scene::Scene& scene, const ViewportView& view,
                                              math::Vec2 min, math::Vec2 max)
{
    std::vector<core::Uuid> found;
    forEachIcon(state, scene, [&](scene::Entity entity, math::Vec3 position) {
        if (const std::optional<math::Vec2> pixel = view.project(position);
            pixel && pixel->x >= min.x && pixel->x <= max.x && pixel->y >= min.y && pixel->y <= max.y)
        {
            found.push_back(scene.uuid(outermostTarget(scene, entity)));
        }
    });
    return found;
}

// How the modifier keys change what a click selects.
[[nodiscard]] SelectMode selectMode(const ToolsState& state)
{
    return state.input.ctrl() ? SelectMode::Toggle : state.input.shift() ? SelectMode::Add : SelectMode::Replace;
}

// Where a dropped model goes: on the ground under the mouse, or in front of the camera.
[[nodiscard]] math::Vec3 dropPosition(const ToolsState& state, const ViewportView& view, math::Vec2 mouse)
{
    const Ray ray = view.ray(mouse);
    // The 2D view places things on the XY plane, under the mouse.
    if (state.camera.isTwoD())
    {
        const std::optional<math::Vec3> plane = intersectPlane(ray, math::Vec3{0.0f}, math::Vec3{0.0f, 0.0f, 1.0f});
        return plane.value_or(math::Vec3{state.camera.pivot().x, state.camera.pivot().y, 0.0f});
    }
    if (const std::optional<math::Vec3> ground = intersectPlane(ray, math::Vec3{0.0f}, math::Vec3{0.0f, 1.0f, 0.0f});
        ground && math::length(*ground - ray.origin) < 500.0f)
    {
        return *ground;
    }
    return state.camera.position() + state.camera.forward() * 8.0f;
}

// Adds the fields a drag changed, already applied, to the commands of one undo step.
void addTransformEdit(std::vector<std::unique_ptr<Command>>& commands, core::Uuid entity, const scene::Transform& before,
                      const scene::Transform& after)
{
    const auto add = [&](const char* field, reflection::ValueKind kind, const void* from, const void* to) {
        commands.push_back(makeSetFieldCommand(entity, "Transform", field, scene::writeFieldValue(kind, from),
                                               scene::writeFieldValue(kind, to)));
    };
    if (before.position != after.position)
    {
        add("position", reflection::ValueKind::Vec3, &before.position, &after.position);
    }
    if (before.rotation != after.rotation)
    {
        add("rotation", reflection::ValueKind::Quat, &before.rotation, &after.rotation);
    }
    if (before.scale != after.scale)
    {
        add("scale", reflection::ValueKind::Vec3, &before.scale, &after.scale);
    }
}

// Records what the gizmo did to the active entity and to the others, as one undo step.
void finishGizmoDrag(ToolsState& state, scene::Scene& scene, core::Uuid active)
{
    std::vector<std::unique_ptr<Command>> commands;
    if (const scene::Transform* const local = scene.tryGet<scene::Transform>(scene.findEntity(active)))
    {
        addTransformEdit(commands, active, state.gizmo.startTransform(), *local);
    }
    for (const GizmoFollower& follower : state.gizmoFollowers)
    {
        if (const scene::Transform* const local = scene.tryGet<scene::Transform>(scene.findEntity(follower.entity)))
        {
            addTransformEdit(commands, follower.entity, follower.local, *local);
        }
    }
    const std::size_t moved = state.gizmoFollowers.size() + 1;
    if (commands.size() == 1)
    {
        recordEdit(state, scene, std::move(commands.front()));
    }
    else if (!commands.empty())
    {
        recordEdit(state, scene, makeCompositeCommand(std::move(commands), editorFormat("Transform {} entities", moved)));
    }
    state.gizmoFollowers.clear();
    state.gizmo.end();
}

// Moves, turns or scales the other selected entities as the gizmo does the active one, each about
// its own origin, as Unity's Pivot mode does.
void moveFollowers(ToolsState& state, scene::Scene& scene, const math::Mat4& activeParentWorld,
                   const scene::Transform& activeLocal)
{
    const scene::Transform& start = state.gizmo.startTransform();
    const math::Mat4 startWorld = activeParentWorld * start.matrix();
    const math::Mat4 newWorld = activeParentWorld * activeLocal.matrix();
    const math::Trs startTrs = math::decomposeTrs(startWorld);
    const math::Trs newTrs = math::decomposeTrs(newWorld);
    for (const GizmoFollower& follower : state.gizmoFollowers)
    {
        scene::Transform* const local = scene.tryGet<scene::Transform>(scene.findEntity(follower.entity));
        if (local == nullptr)
        {
            continue;
        }
        scene::Transform moved = follower.local;
        switch (state.gizmo.mode)
        {
        case GizmoMode::Translate: {
            const math::Vec3 position = math::Vec3(follower.world[3]) + (newTrs.translation - startTrs.translation);
            moved.position = math::Vec3(math::inverse(follower.parentWorld) * math::Vec4(position, 1.0f));
            break;
        }
        case GizmoMode::Rotate: {
            const math::Quat turn = newTrs.rotation * math::conjugate(startTrs.rotation);
            const math::Quat parentRotation = math::decomposeTrs(follower.parentWorld).rotation;
            const math::Quat world = turn * math::decomposeTrs(follower.world).rotation;
            moved.rotation = math::normalize(math::conjugate(parentRotation) * world);
            break;
        }
        case GizmoMode::Scale: {
            const auto ratio = [](float to, float from) { return std::abs(from) > 1e-6f ? to / from : 1.0f; };
            moved.scale *= math::Vec3{ratio(activeLocal.scale.x, start.scale.x), ratio(activeLocal.scale.y, start.scale.y),
                                      ratio(activeLocal.scale.z, start.scale.z)};
            break;
        }
        }
        *local = moved;
    }
}

void handleCamera(ToolsState& state, bool hovered, math::Vec2 size, math::Vec2 mouse)
{
    const platform::Input& input = state.platform.input();

    // In 2D, the right and the middle buttons slide the view, and the wheel zooms at the mouse.
    if (state.camera.isTwoD())
    {
        if (hovered && (state.input.clicked(Mouse::Right) || state.input.clicked(Mouse::Middle)))
        {
            state.panning = true;
            state.hosts.focusCurrent();
        }
        if (state.panning)
        {
            state.panning = state.input.down(Mouse::Right) || state.input.down(Mouse::Middle);
            state.camera.pan(math::Vec2(state.input.mouseDelta().x, state.input.mouseDelta().y) * state.pixelsPerPoint *
                                 state.viewportSettings.panSpeed,
                             size.y);
        }
        if (hovered && state.input.wheel().y != 0.0f)
        {
            state.camera.zoomAt(state.input.wheel().y * state.viewportSettings.zoomSpeed, mouse, size);
        }
        return;
    }

    // The mouse as the settings of the editor ask: faster or slower, either axis turned over.
    const ViewportSettings& navigation = state.viewportSettings;
    const auto turned = [&](math::Vec2 delta, float sensitivity) {
        return math::Vec2{delta.x * (navigation.invertXAxis ? -1.0f : 1.0f), delta.y * (navigation.invertYAxis ? -1.0f : 1.0f)} * sensitivity;
    };
    if (hovered && state.input.clicked(Mouse::Right))
    {
        // Flying starts from the base speed, which the wheel changes until it ends.
        state.camera.setSpeed(navigation.freelookBaseSpeed);
        state.flying = true;
        state.window.setMouseCaptured(true);
        state.hosts.focusCurrent();
    }
    if (state.flying)
    {
        if (!state.input.down(Mouse::Right) && !input.isMouseButtonDown(MouseButton::Right))
        {
            state.flying = false;
            state.window.setMouseCaptured(false);
        }
        else
        {
            state.camera.look(turned(input.mouseDelta(), navigation.freelookSensitivity));
            const auto axis = [&](Key positive, Key negative) {
                return (input.isKeyDown(positive) ? 1.0f : 0.0f) - (input.isKeyDown(negative) ? 1.0f : 0.0f);
            };
            state.camera.fly(math::Vec3{axis(Key::D, Key::A), axis(Key::E, Key::Q), axis(Key::S, Key::W)}, state.input.delta(),
                             input.isKeyDown(Key::LeftShift) || input.isKeyDown(Key::RightShift));
            if (state.input.wheel().y != 0.0f)
            {
                state.camera.changeSpeed(state.input.wheel().y);
            }
        }
    }

    if (hovered && state.input.clicked(Mouse::Middle))
    {
        state.panning = true;
    }
    if (state.panning)
    {
        state.panning = state.input.down(Mouse::Middle);
        state.camera.pan(math::Vec2(state.input.mouseDelta().x, state.input.mouseDelta().y) * state.pixelsPerPoint * navigation.panSpeed,
                         size.y);
    }

    if (hovered && state.input.alt() && state.input.clicked(Mouse::Left))
    {
        state.orbiting = true;
    }
    if (state.orbiting)
    {
        state.orbiting = state.input.down(Mouse::Left);
        state.camera.orbit(turned(math::Vec2(state.input.mouseDelta().x, state.input.mouseDelta().y), navigation.orbitSensitivity));
    }

    if (hovered && !state.flying && state.input.wheel().y != 0.0f)
    {
        state.camera.dolly(state.input.wheel().y * navigation.zoomSpeed);
    }
}

void handleGizmoAndSelection(ToolsState& state, scene::Scene& scene, const ViewportView& view, math::Vec2 mouse,
                             bool hovered)
{
    applyGizmoSettings(state.gizmo, state.viewportSettings);
    if (!state.gizmo.isDragging())
    {
        state.gizmo.mode = state.tool == EditorTool::Rotate ? GizmoMode::Rotate
                           : state.tool == EditorTool::Scale ? GizmoMode::Scale
                                                             : GizmoMode::Translate;
    }
    const bool navigating = state.flying || state.orbiting || state.panning;
    const core::Uuid activeUuid = state.selection.active();
    const scene::Entity active = scene.findEntity(activeUuid);
    scene::Transform* const local = active.isValid() ? scene.tryGet<scene::Transform>(active) : nullptr;

    if (local != nullptr && scene.has<scene::WorldTransform>(active) && !navigating && state.tool != EditorTool::Select)
    {
        const math::Mat4 world = worldMatrixOf(scene, active);
        const math::Mat4 parentWorld = worldMatrixOf(scene, scene.parent(active));
        if (!state.gizmo.isDragging())
        {
            state.hoveredHandle = hovered ? state.gizmo.hitTest(view, world, mouse) : GizmoHandle::None;
            if (hovered && !state.input.alt() && state.hoveredHandle != GizmoHandle::None && state.input.clicked(Mouse::Left))
            {
                state.gizmo.begin(state.hoveredHandle, view, world, parentWorld, *local, mouse);
                // The other selected entities follow, except those that their ancestors carry. When
                // the active entity is carried by a selected ancestor, the gizmo moves the ancestors.
                state.gizmoFollowers.clear();
                for (const scene::Entity root : selectedRoots(scene, state.selection))
                {
                    if (root != active && scene.has<scene::Transform>(root) && !scene::isInsidePrefabInstance(scene, root))
                    {
                        state.gizmoFollowers.push_back({.entity = scene.uuid(root),
                                                        .local = scene.get<scene::Transform>(root),
                                                        .world = worldMatrixOf(scene, root),
                                                        .parentWorld = worldMatrixOf(scene, scene.parent(root))});
                    }
                }
            }
        }
        if (state.gizmo.isDragging())
        {
            if (state.input.down(Mouse::Left))
            {
                const scene::Transform dragged = state.gizmo.drag(view, mouse, state.input.ctrl() != state.snap);
                const bool carried = isUnderAny(scene, scene.parent(active), state.selection);
                *local = carried ? state.gizmo.startTransform() : dragged;
                moveFollowers(state, scene, parentWorld, dragged);
            }
            else
            {
                finishGizmoDrag(state, scene, activeUuid);
            }
            return;
        }
    }
    else
    {
        state.hoveredHandle = GizmoHandle::None;
        if (state.gizmo.isDragging())
        {
            // The entity disappeared while dragging, or navigation took over.
            finishGizmoDrag(state, scene, activeUuid);
        }
    }

    if (hovered && !state.input.alt() && !navigating && state.hoveredHandle == GizmoHandle::None &&
        state.input.clicked(Mouse::Left))
    {
        state.clickStart = mouse;
        state.drawingRectangle = false;
    }
    if (!state.clickStart)
    {
        return;
    }
    const float tolerance = clickTolerance * state.pixelsPerPoint;
    if (state.input.down(Mouse::Left))
    {
        // A press that moves draws a rectangle.
        state.drawingRectangle |= math::length(mouse - *state.clickStart) > tolerance;
        if (state.drawingRectangle)
        {
            const math::Vec2 from(state.viewportOrigin.x + state.clickStart->x / state.pixelsPerPoint,
                              state.viewportOrigin.y + state.clickStart->y / state.pixelsPerPoint);
            const math::Vec2 to = state.input.mouse();
            state.viewportMarks.selecting =
                std::pair{math::Vec2(std::min(from.x, to.x), std::min(from.y, to.y)), math::Vec2(std::max(from.x, to.x), std::max(from.y, to.y))};
        }
        return;
    }

    const SelectMode mode = selectMode(state);
    if (state.drawingRectangle)
    {
        const math::Vec2 min = math::min(*state.clickStart, mouse);
        const math::Vec2 max = math::max(*state.clickStart, mouse);
        state.pickQuery = PickQuery{.purpose = PickQuery::Purpose::Rectangle,
                                    .min = min,
                                    .max = max,
                                    .mode = mode,
                                    .icons = iconsIn(state, scene, view, min, max)};
    }
    else if (const scene::Entity icon = iconAt(state, scene, view, mouse); icon.isValid())
    {
        const std::array picked{scene.uuid(clickTarget(scene, icon, state.selection.active()))};
        selectEntities(state, picked, mode);
    }
    else
    {
        state.pickQuery = PickQuery{.purpose = PickQuery::Purpose::Click, .min = mouse, .max = mouse, .mode = mode};
    }
    state.clickStart.reset();
    state.drawingRectangle = false;
}

// A material dragged over the viewport goes to the surface under the mouse, which is outlined
// until it is dropped.
void handleMaterialDrop(ToolsState& state, scene::Scene& scene, math::Vec2 mouse, bool hovered)
{
    const EditorDrag* const payload = editorUiKit(state).carried();
    AssetPayload dragged{};
    const bool material = payload != nullptr && payload->is(assetPayload, sizeof(AssetPayload)) &&
                          (std::memcpy(&dragged, payload->payload.data(), sizeof(dragged)), dragged.type == asset::AssetType::Material);
    if (!material || !hovered)
    {
        state.materialTarget = {};
        return;
    }
    // The surface under the mouse, asked again as soon as the previous answer came.
    if (state.awaitedPick == 0 && !state.pickQuery)
    {
        state.pickQuery = PickQuery{.purpose = PickQuery::Purpose::MaterialTarget, .min = mouse, .max = mouse};
    }
    const std::optional<asset::AssetId> dropped = acceptDroppedAsset(state, asset::AssetType::Material);
    const scene::Entity target = scene.findEntity(state.materialTarget);
    if (!dropped || !target.isValid())
    {
        return;
    }
    // The first field of the entity's components that holds a material.
    for (const scene::ComponentType& type : scene::componentRegistry().types())
    {
        const void* const component = type.find(scene, target);
        if (component == nullptr)
        {
            continue;
        }
        for (const reflection::FieldInfo& field : type.type->fields)
        {
            if (field.kind != reflection::ValueKind::AssetId || field.list != nullptr ||
                asset::parseAssetType(field.assetType) != asset::AssetType::Material)
            {
                continue;
            }
            const serialization::TextValue before = scene::writeFieldValue(field, field.address(component));
            const serialization::TextValue after = scene::writeFieldValue(reflection::ValueKind::AssetId, &*dropped);
            if (before != after)
            {
                state.pendingCommand =
                    makeSetFieldCommand(state.materialTarget, std::string(type.name()), field.name, before, after);
            }
            state.selection.set(state.materialTarget);
            state.materialTarget = {};
            return;
        }
    }
    DEVEX_LOG_WARNING("{} has no material to replace", scene.name(target));
    state.materialTarget = {};
}

void handleKeys(ToolsState& state, scene::Scene& scene)
{
    // The tools take their keys while nothing is typed: Ctrl and a letter belong to the editing shortcuts unless the user
    // gave them to a tool.
    if (state.flying || state.typing)
    {
        return;
    }
    const auto pressed = [&state](Shortcut shortcut) { return shortcutPressed(state.input, state.shortcuts, shortcut); };
    // A tool of the entities puts down the one of the tiles.
    if (pressed(Shortcut::SelectTool) || pressed(Shortcut::MoveTool) || pressed(Shortcut::RotateTool) || pressed(Shortcut::ScaleTool))
    {
        state.tilePainter.tool = TileTool::None;
    }
    if (pressed(Shortcut::SelectTool))
    {
        state.tool = EditorTool::Select;
    }
    if (pressed(Shortcut::MoveTool))
    {
        state.tool = EditorTool::Move;
    }
    if (pressed(Shortcut::RotateTool))
    {
        state.tool = EditorTool::Rotate;
    }
    if (pressed(Shortcut::ScaleTool))
    {
        state.tool = EditorTool::Scale;
    }
    if (pressed(Shortcut::ToggleLocalSpace) && !state.tilePainter.takesKeys)
    {
        state.gizmo.space = state.gizmo.space == GizmoSpace::World ? GizmoSpace::Local : GizmoSpace::World;
    }
    if (pressed(Shortcut::FrameSelection))
    {
        frameSelection(state, scene);
    }
}

// Over the screen of the other kind, which shows nothing of the scene: why, and where it is edited.
void markOtherKindHint(ToolsState& state, const scene::Scene& scene, ScreenContent content)
{
    const char* hint = nullptr;
    if (content == ScreenContent::Nothing)
    {
        hint = "A 2D scene: it is edited in the 2D screen";
    }
    else if (!state.interfaceFrame || scene.view<scene::Canvas>().begin() == scene.view<scene::Canvas>().end())
    {
        hint = "A 3D scene: its interfaces are edited here, and the scene in the 3D screen";
    }
    if (hint != nullptr)
    {
        state.viewportMarks.hint = hint;
    }
}

// The ratio of width to height the game is shown in, or nothing for the room of its view.
[[nodiscard]] std::optional<float> gameAspectRatio(const ToolsState& state)
{
    switch (state.gameAspect)
    {
    case GameAspect::Free:
        return std::nullopt;
    case GameAspect::Project:
        if (state.database != nullptr)
        {
            const asset::WindowSettings& window = state.database->project().window;
            if (window.width > 0 && window.height > 0)
            {
                return static_cast<float>(window.width) / static_cast<float>(window.height);
            }
        }
        return std::nullopt;
    case GameAspect::Wide:
        return 16.0f / 9.0f;
    case GameAspect::Wider:
        return 16.0f / 10.0f;
    case GameAspect::Standard:
        return 4.0f / 3.0f;
    }
    return std::nullopt;
}

// While the game plays, the center shows the scene through the editor camera beside the game, with a
// bar between them that a drag moves, or one of them alone. The scene is edited as when the game
// does not run, on the played copy; the game takes the keyboard and the mouse once it is clicked.
void drawPlayViews(ToolsState& state, scene::Scene& scene, math::Vec2 available)
{
    const float pixelsPerPoint = state.pixelsPerPoint;
    const math::Vec2 origin = state.hosts.cursor();
    const float bar = 6.0f;
    float sceneWidth = 0.0f;
    float gameWidth = 0.0f;
    switch (state.playLayout)
    {
    case PlayLayout::Scene:
        sceneWidth = available.x;
        break;
    case PlayLayout::Game:
        gameWidth = available.x;
        break;
    case PlayLayout::Split:
        sceneWidth = std::round(std::clamp(state.playSplit, 0.1f, 0.9f) * std::max(available.x - bar, 0.0f));
        gameWidth = std::max(available.x - bar - sceneWidth, 0.0f);
        break;
    }

    // The bar between them follows the mouse that holds it.
    if (state.playLayout == PlayLayout::Split)
    {
        const math::Vec2 mouse = state.input.mouse();
        const float left = origin.x + sceneWidth;
        const bool overBar = state.hosts.hovered() && mouse.x >= left - 2.0f && mouse.x <= left + bar + 2.0f &&
                             mouse.y >= origin.y && mouse.y <= origin.y + available.y;
        if (overBar && state.input.clicked(Mouse::Left))
        {
            state.draggingPlaySplit = true;
        }
        if (state.draggingPlaySplit && !state.input.down(Mouse::Left))
        {
            state.draggingPlaySplit = false;
        }
        if (state.draggingPlaySplit && available.x > bar)
        {
            state.playSplit = std::clamp((mouse.x - origin.x - bar * 0.5f) / (available.x - bar), 0.1f, 0.9f);
        }
        if (overBar || state.draggingPlaySplit)
        {
            state.input.cursor = platform::Cursor::ResizeHorizontal;
        }
    }

    // The scene, through the editor camera.
    const auto sceneWide = static_cast<std::uint32_t>(std::max(0.0f, std::floor(sceneWidth * pixelsPerPoint)));
    const auto sceneHigh = static_cast<std::uint32_t>(std::max(0.0f, std::floor(available.y * pixelsPerPoint)));
    if (sceneWide >= 8 && sceneHigh >= 8)
    {
        state.viewportPixels = {sceneWide, sceneHigh};
        state.viewportOrigin = origin;
        state.hosts.image(HostImage{.source = render::UiSource::SceneImage},
                          math::Vec2(static_cast<float>(sceneWide) / pixelsPerPoint, static_cast<float>(sceneHigh) / pixelsPerPoint));
        const bool hovered = state.hosts.itemHovered() && !state.draggingPlaySplit;
        if (hovered && (state.input.clicked(Mouse::Left) || state.input.clicked(Mouse::Middle) || state.input.clicked(Mouse::Right)))
        {
            state.hosts.focusCurrent();
            state.gameHasKeyboard = false;
        }
        state.viewportHovered = hovered;
        state.viewportFocused = state.hosts.focused() && !state.gameHasKeyboard;
        // Framed in the accent colour: what is changed here is the game that runs.
        state.viewportMarks.playing = true;

        const math::Vec2 size{static_cast<float>(sceneWide), static_cast<float>(sceneHigh)};
        const math::Vec2 mouse = (state.input.mouse() - state.viewportOrigin) * pixelsPerPoint;
        const ViewportView view{.view = state.camera.view(),
                                .verticalFov = EditorCamera::verticalFov,
                                .size = size,
                                .orthographic = state.camera.isTwoD(),
                                .orthographicSize = state.camera.orthographicSize()};
        state.gizmo.twoD = state.camera.isTwoD();
        handleCamera(state, hovered, size, mouse);
        if (screenContent(state.camera.isTwoD(), scene) == ScreenContent::Scene)
        {
            handleGizmoAndSelection(state, scene, view, mouse, hovered);
        }
        if (state.viewportFocused || (hovered && !state.gameFocused))
        {
            handleKeys(state, scene);
        }
    }
    else
    {
        state.viewportPixels = {};
    }

    // The game, in the shape asked for, in the middle of its room.
    if (gameWidth >= 8.0f && available.y >= 8.0f)
    {
        const math::Vec2 room{gameWidth, available.y};
        const math::Vec2 roomOrigin{origin.x + (state.playLayout == PlayLayout::Split ? sceneWidth + bar : 0.0f), origin.y};
        math::Vec2 shown = room;
        if (const std::optional<float> ratio = gameAspectRatio(state))
        {
            shown = room.x / room.y > *ratio ? math::Vec2{room.y * *ratio, room.y} : math::Vec2{room.x, room.x / *ratio};
        }
        const auto gameWide = static_cast<std::uint32_t>(std::max(1.0f, std::floor(shown.x * pixelsPerPoint)));
        const auto gameHigh = static_cast<std::uint32_t>(std::max(1.0f, std::floor(shown.y * pixelsPerPoint)));
        const math::Vec2 at = roomOrigin + math::Vec2{std::round((room.x - shown.x) * 0.5f), std::round((room.y - shown.y) * 0.5f)};
        state.hosts.setCursor(at);
        state.hosts.image(HostImage{.source = render::UiSource::View, .surface = gameViewId},
                          math::Vec2(static_cast<float>(gameWide) / pixelsPerPoint, static_cast<float>(gameHigh) / pixelsPerPoint));
        state.gamePixels = {gameWide, gameHigh};
        state.gameOrigin = at;
        state.gameHovered = state.hosts.itemHovered() && !state.draggingPlaySplit;
        // Clicking the game gives it the keyboard.
        if (state.gameHovered && state.input.clicked(Mouse::Left))
        {
            state.hosts.focusCurrent();
            state.gameHasKeyboard = true;
        }
        state.gameFocused = state.hosts.focused() && state.gameHasKeyboard;
    }
}

} // namespace

void frameSelection(ToolsState& state, const scene::Scene& scene)
{
    // The elements of an interface, where the 2D screen draws them.
    if (const std::optional<std::pair<math::Vec2, math::Vec2>> elements = selectedInterfaceBounds(state, scene))
    {
        const math::Vec2 center = (elements->first + elements->second) * 0.5f;
        state.camera.frame(math::Vec3(center, 0.0f), math::length(elements->second - elements->first) * 0.5f);
        return;
    }
    // A sphere around every selected entity, each as large as it looks.
    std::optional<std::pair<math::Vec3, math::Vec3>> bounds;
    for (const core::Uuid uuid : state.selection.entities())
    {
        const scene::Entity entity = scene.findEntity(uuid);
        if (!entity.isValid())
        {
            continue;
        }
        const math::Trs world = math::decomposeTrs(worldMatrixOf(scene, entity));
        const float largest = std::max({std::abs(world.scale.x), std::abs(world.scale.y), std::abs(world.scale.z)});
        // Built-in meshes span one unit; hierarchies such as models are usually larger.
        const float radius = scene.has<scene::MeshRenderer>(entity) ? largest * 0.87f
                             : scene.firstChild(entity).isValid() ? std::max(largest, 1.0f) * 2.0f
                                                                  : 1.0f;
        math::Vec3 low = world.translation - math::Vec3{radius};
        math::Vec3 high = world.translation + math::Vec3{radius};
        // Lines and polygons reach as far as their points, wherever their entity stands.
        const scene::Line2D* const line = scene.tryGet<scene::Line2D>(entity);
        const scene::Polygon2D* const polygon = scene.tryGet<scene::Polygon2D>(entity);
        if (const std::vector<math::Vec2>* const points = line != nullptr ? &line->points : polygon != nullptr ? &polygon->points : nullptr;
            points != nullptr && !points->empty())
        {
            low = math::Vec3{std::numeric_limits<float>::max()};
            high = math::Vec3{std::numeric_limits<float>::lowest()};
            for (const math::Vec2 point : *points)
            {
                const auto at = math::Vec3(worldMatrixOf(scene, entity) * math::Vec4(point, 0.0f, 1.0f));
                low = math::min(low, at - math::Vec3{0.5f});
                high = math::max(high, at + math::Vec3{0.5f});
            }
        }
        bounds = bounds ? std::pair{math::min(bounds->first, low), math::max(bounds->second, high)} : std::pair{low, high};
    }
    if (bounds)
    {
        state.camera.frame((bounds->first + bounds->second) * 0.5f, math::length(bounds->second - bounds->first) * 0.5f);
    }
}

void drawViewportPanel(ToolsState& state, scene::Scene& scene)
{
    DEVEX_PROFILE_SCOPE("Viewport panel");
    state.viewportMarks = ViewportMarks{};
    state.viewportHovered = false;
    state.viewportFocused = false;
    state.interfaceFrame.reset();
    state.gamePixels = {};
    state.gameHovered = false;
    state.gameFocused = false;
    if (!state.showViewport)
    {
        state.viewportPixels = {};
        return;
    }

    if (std::exchange(state.focusViewport, false))
    {
        focusPanel(state, viewportWindow);
    }
    if (!beginDockedPanel(state, viewportWindow, true))
    {
        state.viewportPixels = {};
        return;
    }

    const bool editing = state.playState == PlayState::Editing;
    // The tabs of the scenes, and the toolbar under them.
    drawViewportHeader(state, scene);

    const math::Vec2 available = state.hosts.available();
    state.pixelsPerPoint = editorScreen().pixelsPerPoint;
    if (!editing)
    {
        drawPlayViews(state, scene, available);
        drawViewportOverlay(state);
        endDockedPanel(state);
        return;
    }
    const auto width = static_cast<std::uint32_t>(std::max(0.0f, std::floor(available.x * state.pixelsPerPoint)));
    const auto height = static_cast<std::uint32_t>(std::max(0.0f, std::floor(available.y * state.pixelsPerPoint)));
    if (width < 8 || height < 8)
    {
        state.viewportPixels = {};
        endDockedPanel(state);
        return;
    }
    state.viewportPixels = {width, height};
    const math::Vec2 origin = state.hosts.cursor();
    state.viewportOrigin = {origin.x, origin.y};

    // The scene image, pixel for pixel.
    state.hosts.image(HostImage{.source = render::UiSource::SceneImage},
                      math::Vec2(static_cast<float>(width) / state.pixelsPerPoint, static_cast<float>(height) / state.pixelsPerPoint));
    const bool hovered = state.hosts.itemHovered();
    state.viewportHovered = hovered;
    state.viewportFocused = state.hosts.focused();

    const math::Vec2 size{static_cast<float>(width), static_cast<float>(height)};
    const math::Vec2 mouse = (state.input.mouse() - state.viewportOrigin) * state.pixelsPerPoint;
    const ScreenContent content = screenContent(state.camera.isTwoD(), scene);
    const ViewportView view{.view = state.camera.view(),
                            .verticalFov = EditorCamera::verticalFov,
                            .size = size,
                            .orthographic = state.camera.isTwoD(),
                            .orthographicSize = state.camera.orthographicSize()};
    state.gizmo.twoD = state.camera.isTwoD();
    // The 2D screen draws the interfaces in the frame of what the game shows, and the 3D screen of a
    // 3D scene over the whole view, as the game will.
    if (state.camera.isTwoD())
    {
        state.interfaceFrame = interfaceFrame(gameFrame(scene, size.x / size.y), view);
    }
    else if (content == ScreenContent::Scene && state.showInterfaces)
    {
        state.interfaceFrame = InterfaceFrame{.layoutSize = size, .offset = {0.0f, 0.0f}, .scale = 1.0f};
    }

    if (editing && content != ScreenContent::Scene)
    {
        if (hovered && (state.input.clicked(Mouse::Left) || state.input.clicked(Mouse::Middle)))
        {
            state.hosts.focusCurrent();
        }
        handleCamera(state, hovered, size, mouse);
        if (content == ScreenContent::Interfaces)
        {
            static_cast<void>(handleInterfaceEditing(state, scene, hovered));
            if (state.viewportFocused || hovered)
            {
                handleKeys(state, scene);
            }
        }
        drawInterfaceOverlay(state, scene);
        markOtherKindHint(state, scene, content);
    }
    else if (editing)
    {
        if (const std::optional<asset::AssetId> model = acceptDroppedAsset(state, asset::AssetType::Model))
        {
            requestInstantiateModel(state, *model, core::Uuid{}, dropPosition(state, view, mouse));
        }
        if (const std::optional<asset::AssetId> prefab = acceptDroppedAsset(state, asset::AssetType::Scene))
        {
            requestInstantiatePrefab(state, *prefab, core::Uuid{}, dropPosition(state, view, mouse));
        }
        if (const std::optional<asset::AssetId> sprite = acceptDroppedAsset(state, asset::AssetType::Sprite))
        {
            requestCreateSprite(state, *sprite, dropPosition(state, view, mouse));
        }
        if (const std::optional<asset::AssetId> frames = acceptDroppedAsset(state, asset::AssetType::SpriteFrames))
        {
            const asset::AssetInfo* const info = state.database != nullptr ? state.database->find(*frames) : nullptr;
            requestCreateAnimatedSprite(state, std::array{*frames}, info != nullptr ? info->name : std::string("Sprite"),
                                        dropPosition(state, view, mouse));
        }
        if (const std::optional<asset::AssetId> texture = acceptDroppedAsset(state, asset::AssetType::Texture))
        {
            requestCreateFromTexture(state, *texture, dropPosition(state, view, mouse));
        }
        if (hovered && (state.input.clicked(Mouse::Left) || state.input.clicked(Mouse::Middle)))
        {
            state.hosts.focusCurrent();
        }
        // A drag from another panel holds the mouse: the view counts as hovered all the same.
        handleMaterialDrop(state, scene, mouse, state.hosts.itemHovered());
        handleCamera(state, hovered, size, mouse);
        // A tile or terrain tool takes the left button from the selection and the gizmo, and the
        // elements of the interfaces take it from the world under them.
        if (!handleTilePainting(state, scene, view, mouse, hovered) && !handlePathEditing(state, scene, view, mouse, hovered) &&
            !handlePointsEditing(state, scene, view, mouse, hovered) && !handleGridPainting(state, scene, view, mouse, hovered) &&
            !handleTerrainPainting(state, scene, view, mouse, hovered) &&
            !handleInterfaceEditing(state, scene, hovered))
        {
            handleGizmoAndSelection(state, scene, view, mouse, hovered);
        }
        drawInterfaceOverlay(state, scene);
        if (state.viewportFocused || hovered)
        {
            handleKeys(state, scene);
        }
    }
    // Over everything that answered the mouse over the view.
    drawViewportOverlay(state);
    endDockedPanel(state);
}

} // namespace devex::tools::detail
