#include "tools/ToolsState.hpp"

#include <devex/scene/Components.hpp>
#include <devex/scene/Light2DComponents.hpp>
#include <devex/scene/Shape2DComponents.hpp>

#include <catch2/catch_test_macros.hpp>

#include <vector>

using namespace devex;
using namespace devex::tools::detail;
using math::Vec2;

TEST_CASE("The points of a line and of a polygon are drawn in the view, a step of the history at a time", "[tools][shapes][gpu]")
{
    auto platform = platform::Platform::create();
    REQUIRE(platform);
    auto window = platform->createWindow({.width = 800, .height = 600, .vulkan = true, .hidden = true});
    REQUIRE(window);
    auto renderer = render::Renderer::create(*platform, *window, {.validation = true});
    REQUIRE(renderer);
    ToolsState state(*platform, *window, *renderer, tools::ToolsMode::Editor);

    scene::Scene scene;
    const scene::Entity rope = scene.createEntity("Rope");
    scene.add<scene::Transform>(rope).position = {1.0f, 0.0f, 0.0f};
    scene.add<scene::Line2D>(rope).points.clear();
    const scene::Entity ground = scene.createEntity("Ground");
    scene.add<scene::Transform>(ground);
    auto& polygon = scene.add<scene::Polygon2D>(ground);
    polygon.vertexColors.resize(4, math::Vec4{1.0f});
    polygon.vertexColors[1] = {0.0f, 0.0f, 0.0f, 1.0f};
    scene.updateTransforms();
    state.selection.set(scene.uuid(rope));

    // Facing the plane, 100 pixels a meter, the origin in the middle.
    const ViewportView view{.view = math::inverse(math::translate(math::Mat4{1.0f}, math::Vec3{0.0f, 0.0f, 10.0f})),
                            .size = {800.0f, 600.0f},
                            .orthographic = true,
                            .orthographicSize = 3.0f};
    auto& input = const_cast<platform::Input&>(platform->toolsInput());
    double time = 0.0;
    Vec2 mouse{0.0f};
    const auto frame = [&](bool down, bool ctrl = false) {
        platform->pollEvents([](const platform::Event&) {});
        input.moveMouse(mouse, {});
        input.setMouseButtonDown(platform::MouseButton::Left, down);
        input.setKeyDown(platform::Key::LeftControl, ctrl);
        time += 0.5;
        state.input.begin(input, time, 0.05f);
        return handlePointsEditing(state, scene, view, mouse, true);
    };
    const auto to = [&mouse](float x, float y) { mouse = {400.0f + x * 100.0f, 300.0f - y * 100.0f}; };
    const auto click = [&](float x, float y) {
        to(x, y);
        frame(true);
        frame(false);
    };
    const auto near = [](Vec2 point, float x, float y) { return math::length(point - Vec2{x, y}) < 0.02f; };
    const auto& points = scene.get<scene::Line2D>(rope).points;

    // Without a tool, the view selects as usual.
    CHECK_FALSE(frame(false));

    // Each click adds a point, where it is in the space of the entity.
    state.pointsEditor.component = "Line2D";
    state.pointsEditor.tool = PointsTool::Add;
    click(1.0f, 1.0f);
    click(2.0f, 1.0f);
    click(2.0f, 2.0f);
    REQUIRE(points.size() == 3);
    CHECK(near(points[0], 0.0f, 1.0f));
    CHECK(near(points[2], 1.0f, 2.0f));
    CHECK(state.history.undoCount() == 3);
    // On a side, it goes between its two ends.
    click(1.5f, 1.0f);
    REQUIRE(points.size() == 4);
    CHECK(near(points[1], 0.5f, 1.0f));
    // On the first one, the line closes and the tool moves points.
    click(1.0f, 1.0f);
    CHECK(points.size() == 4);
    CHECK(scene.get<scene::Line2D>(rope).closed);
    CHECK(state.pointsEditor.tool == PointsTool::Move);

    // A drag is one step, by half meters with Ctrl.
    to(2.0f, 2.0f);
    frame(true);
    to(2.6f, 2.7f);
    frame(true);
    CHECK(near(points[3], 1.6f, 2.7f));
    frame(true, true);
    frame(false, true);
    CHECK(near(points[3], 1.5f, 2.5f));
    const std::size_t steps = state.history.undoCount();
    REQUIRE(state.history.undo(scene).has_value());
    CHECK(near(points[3], 1.0f, 2.0f));
    CHECK(state.history.undoCount() == steps - 1);

    // What a point carries follows it: a colour between its neighbours', gone with it.
    state.selection.set(scene.uuid(ground));
    CHECK_FALSE(frame(false));
    CHECK(state.pointsEditor.tool == PointsTool::None);
    state.pointsEditor.component = "Polygon2D";
    state.pointsEditor.tool = PointsTool::Add;
    click(0.0f, -1.0f);
    REQUIRE(polygon.points.size() == 5);
    REQUIRE(polygon.vertexColors.size() == 5);
    CHECK(polygon.vertexColors[1] == math::Vec4{0.5f, 0.5f, 0.5f, 1.0f});
    state.pointsEditor.tool = PointsTool::Remove;
    click(1.0f, -1.0f);
    REQUIRE(polygon.points.size() == 4);
    CHECK(polygon.vertexColors.size() == 4);
    CHECK(polygon.vertexColors[1] == math::Vec4{0.5f, 0.5f, 0.5f, 1.0f});

    // The overlay shows the outline and a mark for each point.
    std::vector<render::OverlayVertex> lines;
    addPointsOverlay(state, scene, view, lines);
    CHECK(lines.size() == 2 * 4 + 4 * 8);

    // Escape stops drawing.
    state.viewportFocused = true;
    platform->pollEvents([](const platform::Event&) {});
    input.setKeyDown(platform::Key::Escape, true);
    state.input.begin(input, time + 0.5, 0.05f);
    CHECK_FALSE(handlePointsEditing(state, scene, view, mouse, true));
    CHECK(state.pointsEditor.tool == PointsTool::None);
    CHECK(hasEditablePoints("PolygonCollider2D"));
    CHECK(hasEditablePoints("LightOccluder2D"));
    CHECK_FALSE(hasEditablePoints("SpriteRenderer"));
}
