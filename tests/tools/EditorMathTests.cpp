#include "tools/EditorCamera.hpp"
#include "tools/EditorUi.hpp"
#include "tools/EditorView.hpp"
#include "tools/Gizmo.hpp"
#include "tools/ToolsState.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <numbers>

using Catch::Matchers::WithinAbs;
using devex::math::Mat4;
using devex::math::Vec2;
using devex::math::Vec3;
using devex::tools::detail::EditorCamera;
using devex::tools::detail::Gizmo;
using devex::tools::detail::GizmoHandle;
using devex::tools::detail::GizmoMode;
using devex::tools::detail::GizmoSpace;
using devex::tools::detail::ViewportView;

namespace {

// A 800x600 view from 10 m along +Z, looking at the origin.
[[nodiscard]] ViewportView frontView()
{
    EditorCamera camera;
    camera.lookAt(Vec3{0.0f, 0.0f, 10.0f}, Vec3{0.0f});
    return ViewportView{.view = camera.view(), .verticalFov = EditorCamera::verticalFov, .size = {800.0f, 600.0f}};
}

void checkNear(Vec3 actual, Vec3 expected, float margin = 1e-3f)
{
    CHECK_THAT(actual.x, WithinAbs(expected.x, margin));
    CHECK_THAT(actual.y, WithinAbs(expected.y, margin));
    CHECK_THAT(actual.z, WithinAbs(expected.z, margin));
}

} // namespace

TEST_CASE("Panel images keep one texel per framebuffer pixel at fractional display scales", "[tools][editor][ui]")
{
    for (const float scale : {1.0f, 1.25f, 1.5f, 2.0f})
    {
        for (const devex::math::Vec2 viewport : {devex::math::Vec2(0.0f, 0.0f), devex::math::Vec2(-301.25f, 40.5f)})
        {
            CAPTURE(scale, viewport.x, viewport.y);
            const devex::math::Vec2 origin(viewport.x + 12.3f, viewport.y + 27.7f);
            const devex::math::Vec2 size(400.8f, 182.35f);
            const auto placed = devex::tools::detail::placePanelImage(origin, size, viewport, scale);
            const float x = (placed.origin.x - viewport.x) * scale;
            const float y = (placed.origin.y - viewport.y) * scale;
            CHECK_THAT(x, WithinAbs(std::round(x), 0.0001));
            CHECK_THAT(y, WithinAbs(std::round(y), 0.0001));
            // No stretch of the rendered image, nor a subpixel shift at composition time.
            CHECK_THAT(placed.size.x * scale, WithinAbs(placed.pixels.width, 0.0001));
            CHECK_THAT(placed.size.y * scale, WithinAbs(placed.pixels.height, 0.0001));
            CHECK(std::abs((placed.origin.x - origin.x) * scale) <= 0.501f);
            CHECK(std::abs((placed.origin.y - origin.y) * scale) <= 0.501f);
            CHECK(std::abs((placed.origin.x + placed.size.x - origin.x - size.x) * scale) <= 0.501f);
            CHECK(std::abs((placed.origin.y + placed.size.y - origin.y - size.y) * scale) <= 0.501f);
        }
    }
    const auto tiny = devex::tools::detail::placePanelImage(devex::math::Vec2(0.0f, 0.0f), devex::math::Vec2(0.1f, 0.1f), devex::math::Vec2(0.0f, 0.0f), 1.0f);
    CHECK(tiny.pixels.width == 1);
    CHECK(tiny.pixels.height == 1);
}

TEST_CASE("Viewport views project points and cast rays through pixels", "[tools][editor]")
{
    const ViewportView view = frontView();
    checkNear(view.cameraPosition(), Vec3{0.0f, 0.0f, 10.0f});
    checkNear(view.cameraForward(), Vec3{0.0f, 0.0f, -1.0f});

    const auto center = view.project(Vec3{0.0f});
    REQUIRE(center.has_value());
    CHECK_THAT(center->x, WithinAbs(400.0f, 1e-2f));
    CHECK_THAT(center->y, WithinAbs(300.0f, 1e-2f));
    // Up in the world is up on screen, where pixel rows grow downwards.
    CHECK(view.project(Vec3{0.0f, 1.0f, 0.0f})->y < 300.0f);
    CHECK(view.project(Vec3{1.0f, 0.0f, 0.0f})->x > 400.0f);
    CHECK_FALSE(view.project(Vec3{0.0f, 0.0f, 20.0f}).has_value());

    // A ray through a projected pixel passes through the point.
    const Vec3 point{1.5f, -0.75f, 2.0f};
    const auto pixel = view.project(point);
    REQUIRE(pixel.has_value());
    const devex::tools::detail::Ray ray = view.ray(*pixel);
    const float distance = devex::math::length(point - ray.origin);
    checkNear(ray.origin + ray.direction * distance, point, 1e-2f);

    // At 10 m with a 60 degree field of view, the 600 pixels cover 2 * 10 * tan(30) meters.
    CHECK_THAT(view.worldSize(Vec3{0.0f}, 600.0f), WithinAbs(20.0f * std::tan(std::numbers::pi_v<float> / 6.0f), 1e-3f));
}

TEST_CASE("Lines and planes meet rays where expected", "[tools][editor]")
{
    const devex::tools::detail::Ray ray{Vec3{0.0f, 1.0f, 5.0f}, Vec3{0.0f, 0.0f, -1.0f}};
    const auto parameter = devex::tools::detail::closestParameterOnLine(Vec3{-3.0f, 0.0f, 0.0f}, Vec3{1.0f, 0.0f, 0.0f}, ray);
    REQUIRE(parameter.has_value());
    CHECK_THAT(*parameter, WithinAbs(3.0f, 1e-4f));
    CHECK_FALSE(devex::tools::detail::closestParameterOnLine(Vec3{0.0f}, Vec3{0.0f, 0.0f, 1.0f}, ray).has_value());

    const auto hit = devex::tools::detail::intersectPlane(ray, Vec3{0.0f, 0.0f, -2.0f}, Vec3{0.0f, 0.0f, 1.0f});
    REQUIRE(hit.has_value());
    checkNear(*hit, Vec3{0.0f, 1.0f, -2.0f});
    CHECK_FALSE(devex::tools::detail::intersectPlane(ray, Vec3{0.0f, 0.0f, 9.0f}, Vec3{0.0f, 0.0f, 1.0f}).has_value());

    CHECK_THAT(devex::tools::detail::distanceToSegment(Vec2{5.0f, 3.0f}, Vec2{0.0f}, Vec2{10.0f, 0.0f}), WithinAbs(3.0f, 1e-5f));
    CHECK_THAT(devex::tools::detail::distanceToSegment(Vec2{-4.0f, 3.0f}, Vec2{0.0f}, Vec2{10.0f, 0.0f}), WithinAbs(5.0f, 1e-5f));
}

TEST_CASE("The editor camera looks, orbits, pans and frames", "[tools][editor]")
{
    EditorCamera camera;
    camera.lookAt(Vec3{0.0f, 5.0f, 10.0f}, Vec3{0.0f});
    checkNear(camera.position(), Vec3{0.0f, 5.0f, 10.0f});
    checkNear(camera.pivot(), Vec3{0.0f});

    // Orbiting keeps the pivot and the distance.
    const float distance = camera.distance();
    camera.orbit(Vec2{120.0f, 30.0f});
    checkNear(camera.pivot(), Vec3{0.0f});
    CHECK_THAT(devex::math::length(camera.position() - camera.pivot()), WithinAbs(distance, 1e-3f));

    // Looking around keeps the position.
    const Vec3 position = camera.position();
    camera.look(Vec2{-40.0f, 10.0f});
    checkNear(camera.position(), position);

    // Flying forward moves along the view direction.
    const Vec3 forward = camera.forward();
    camera.fly(Vec3{0.0f, 0.0f, -1.0f}, 1.0f, false);
    checkNear(camera.position(), position + forward * camera.speed());

    camera.frame(Vec3{3.0f, 1.0f, -2.0f}, 1.0f);
    checkNear(camera.pivot(), Vec3{3.0f, 1.0f, -2.0f});
    CHECK(camera.distance() > 1.0f);

    // The view matrix maps the pivot straight ahead.
    const devex::math::Vec4 pivotInView = camera.view() * devex::math::Vec4(camera.pivot(), 1.0f);
    CHECK_THAT(pivotInView.x, WithinAbs(0.0f, 1e-3f));
    CHECK_THAT(pivotInView.y, WithinAbs(0.0f, 1e-3f));
    CHECK_THAT(pivotInView.z, WithinAbs(-camera.distance(), 1e-3f));
}

TEST_CASE("Translation handles are hit on screen and move along their axis", "[tools][editor]")
{
    const ViewportView view = frontView();
    Gizmo gizmo;
    const Mat4 world{1.0f};
    const Vec2 center = *view.project(Vec3{0.0f});

    CHECK(gizmo.hitTest(view, world, center) == GizmoHandle::View);
    CHECK(gizmo.hitTest(view, world, center + Vec2{60.0f, 1.0f}) == GizmoHandle::X);
    CHECK(gizmo.hitTest(view, world, center + Vec2{1.0f, -60.0f}) == GizmoHandle::Y);
    CHECK(gizmo.hitTest(view, world, center + Vec2{30.0f, -30.0f}) == GizmoHandle::XY);
    CHECK(gizmo.hitTest(view, world, center + Vec2{200.0f, 200.0f}) == GizmoHandle::None);

    // Dragging the X arrow 1 m to the right, under a parent scaled twice, moves 0.5 m locally.
    const Mat4 parent = devex::math::scale(Mat4{1.0f}, Vec3{2.0f});
    const devex::scene::Transform local{.position = {0.0f, 0.0f, 0.0f}};
    const Vec2 start = center + Vec2{60.0f, 0.0f};
    gizmo.begin(GizmoHandle::X, view, world, parent, local, start);
    REQUIRE(gizmo.isDragging());
    const Vec2 oneMeterRight = *view.project(Vec3{1.0f, 0.0f, 0.0f}) - center;
    const devex::scene::Transform moved = gizmo.drag(view, start + oneMeterRight + Vec2{0.0f, 25.0f}, false);
    checkNear(moved.position, Vec3{0.5f, 0.0f, 0.0f}, 1e-2f);

    // Snapping rounds the world movement to half meters.
    const Vec2 almost = *view.project(Vec3{0.7f, 0.0f, 0.0f}) - center;
    checkNear(gizmo.drag(view, start + almost, true).position, Vec3{0.25f, 0.0f, 0.0f}, 1e-3f);
    gizmo.end();
    CHECK_FALSE(gizmo.isDragging());
}

TEST_CASE("Rotation and scale handles change the local transform", "[tools][editor]")
{
    const ViewportView view = frontView();
    const Mat4 world{1.0f};
    const Vec2 center = *view.project(Vec3{0.0f});

    SECTION("Rotating around Z, which faces the camera")
    {
        Gizmo gizmo;
        gizmo.mode = GizmoMode::Rotate;
        const float radius = Gizmo::sizeInPixels;
        const auto onRing = [&](float degrees) {
            const float angle = devex::math::radians(degrees);
            return center + Vec2{std::cos(angle), -std::sin(angle)} * radius;
        };
        // The Z ring faces the camera, inside the larger view ring. The X and Y rings are seen
        // edge-on, as lines through the center.
        CHECK(gizmo.hitTest(view, world, onRing(45.0f)) == GizmoHandle::Z);
        CHECK(gizmo.hitTest(view, world, center + Vec2{radius * 1.15f, 0.0f}) == GizmoHandle::View);

        gizmo.begin(GizmoHandle::Z, view, world, Mat4{1.0f}, devex::scene::Transform{}, onRing(45.0f));
        // A quarter turn counterclockwise on screen.
        const devex::scene::Transform turned = gizmo.drag(view, onRing(135.0f), false);
        checkNear(turned.rotation * Vec3{1.0f, 0.0f, 0.0f}, Vec3{0.0f, 1.0f, 0.0f}, 1e-2f);

        // Snapping rounds to 15 degrees.
        const float angle = devex::math::radians(85.0f);
        const devex::scene::Transform snapped =
            gizmo.drag(view, center + Vec2{std::cos(angle), -std::sin(angle)} * radius, true);
        const Vec3 axis = snapped.rotation * Vec3{1.0f, 0.0f, 0.0f};
        CHECK_THAT(std::atan2(axis.y, axis.x), WithinAbs(devex::math::radians(45.0f), 1e-3f));
    }

    SECTION("Scaling along local X")
    {
        Gizmo gizmo;
        gizmo.mode = GizmoMode::Scale;
        gizmo.space = GizmoSpace::World;
        const devex::scene::Transform local{.scale = {2.0f, 1.0f, 1.0f}};
        const Mat4 scaledWorld = local.matrix();
        const Vec2 tip = center + Vec2{Gizmo::sizeInPixels * 0.9f, 0.0f};
        CHECK(gizmo.hitTest(view, scaledWorld, tip) == GizmoHandle::X);

        gizmo.begin(GizmoHandle::X, view, scaledWorld, Mat4{1.0f}, local, tip);
        // Dragging by the gizmo's length doubles the scale.
        const devex::scene::Transform scaled = gizmo.drag(view, tip + Vec2{Gizmo::sizeInPixels, 0.0f}, false);
        CHECK_THAT(scaled.scale.x, WithinAbs(4.0f, 1e-2f));
        CHECK(scaled.scale.y == 1.0f);
        CHECK(scaled.position == local.position);
    }
}

TEST_CASE("The 2D camera slides and zooms over the XY plane without perspective", "[tools][editor]")
{
    EditorCamera camera;
    camera.setView2D(Vec2{2.0f, 1.0f}, 5.77f);
    camera.setTwoD(true);
    REQUIRE(camera.isTwoD());
    CHECK_THAT(camera.pivot().x, WithinAbs(2.0, 1e-6));
    CHECK_THAT(camera.pivot().y, WithinAbs(1.0, 1e-6));
    CHECK_THAT(camera.pivot().z, WithinAbs(0.0, 1e-6));
    CHECK_THAT(camera.forward().z, WithinAbs(-1.0, 1e-6));
    // Looking and orbiting do nothing in 2D.
    camera.look(Vec2{100.0f, 50.0f});
    camera.orbit(Vec2{100.0f, 50.0f});
    CHECK_THAT(camera.forward().z, WithinAbs(-1.0, 1e-6));

    const Vec2 size{800.0f, 600.0f};
    const auto viewOf = [&] {
        return ViewportView{.view = camera.view(),
                            .verticalFov = EditorCamera::verticalFov,
                            .size = size,
                            .orthographic = true,
                            .orthographicSize = camera.orthographicSize()};
    };
    // Parallel rays: two pixels send rays in the same direction, from different places.
    const ViewportView view = viewOf();
    const auto left = view.ray(Vec2{100.0f, 300.0f});
    const auto right = view.ray(Vec2{700.0f, 300.0f});
    CHECK_THAT(left.direction.z, WithinAbs(-1.0, 1e-6));
    CHECK_THAT(right.direction.z, WithinAbs(-1.0, 1e-6));
    CHECK(right.origin.x > left.origin.x);
    // A point projects to the same pixel whatever its depth, and back.
    const auto near = view.project(Vec3{3.0f, 2.0f, 0.0f});
    const auto far = view.project(Vec3{3.0f, 2.0f, -50.0f});
    REQUIRE(near.has_value());
    REQUIRE(far.has_value());
    CHECK_THAT(near->x, WithinAbs(far->x, 1e-3));
    const auto back = view.ray(*near);
    CHECK_THAT(back.origin.x, WithinAbs(3.0, 1e-3));
    CHECK_THAT(back.origin.y, WithinAbs(2.0, 1e-3));
    CHECK_THAT(view.worldSize(Vec3{0.0f}, 600.0f), WithinAbs(2.0 * camera.orthographicSize(), 1e-4));

    // Zooming keeps the point under the mouse where it is.
    const Vec2 mouse{650.0f, 150.0f};
    const Vec3 before = viewOf().ray(mouse).origin;
    camera.zoomAt(3.0f, mouse, size);
    const Vec3 after = viewOf().ray(mouse).origin;
    CHECK_THAT(after.x, WithinAbs(before.x, 1e-3));
    CHECK_THAT(after.y, WithinAbs(before.y, 1e-3));
    CHECK(camera.orthographicSize() < 5.0f);

    // Framing centers the plane on the box.
    camera.frame(Vec3{-4.0f, 3.0f, 7.0f}, 2.0f);
    CHECK_THAT(camera.pivot().x, WithinAbs(-4.0, 1e-5));
    CHECK_THAT(camera.pivot().z, WithinAbs(0.0, 1e-5));
    CHECK_THAT(camera.orthographicSize(), WithinAbs(2.4, 1e-5));
}

TEST_CASE("The 2D and the 3D views of the editor each stay where they were left", "[tools][editor]")
{
    EditorCamera camera;
    camera.lookAt(Vec3{6.0f, 4.0f, 8.0f}, Vec3{0.0f, 0.5f, 0.0f});
    const Vec3 pivot = camera.pivot();
    const float yaw = camera.yaw();
    const float distance = camera.distance();

    // The 2D screen slides and zooms its own view.
    camera.setTwoD(true);
    camera.pan(Vec2{100.0f, -50.0f}, 600.0f);
    camera.zoomAt(2.0f, Vec2{650.0f, 150.0f}, Vec2{800.0f, 600.0f});
    camera.fly(Vec3{1.0f, 0.0f, 0.0f}, 0.5f, false);
    const Vec2 center = camera.center();
    const float size = camera.orthographicSize();
    CHECK(camera.pivot3D() == pivot);

    // The 3D screen finds its view as it was, and orbiting there leaves the 2D view alone.
    camera.setTwoD(false);
    CHECK(camera.pivot() == pivot);
    CHECK(camera.yaw() == yaw);
    CHECK(camera.distance() == distance);
    camera.orbit(Vec2{50.0f, 20.0f});
    camera.frame(Vec3{10.0f, 0.0f, 0.0f}, 1.0f);
    camera.setTwoD(true);
    CHECK(camera.center() == center);
    CHECK(camera.orthographicSize() == size);
}

TEST_CASE("In 2D, the gizmo keeps the handles of the XY plane", "[tools][editor]")
{
    EditorCamera camera;
    camera.setTwoD(true);
    camera.setOrthographicSize(5.0f);
    const ViewportView view{.view = camera.view(),
                            .verticalFov = EditorCamera::verticalFov,
                            .size = {800.0f, 600.0f},
                            .orthographic = true,
                            .orthographicSize = 5.0f};
    Gizmo gizmo;
    gizmo.twoD = true;
    const Mat4 world{1.0f};
    const auto center = view.project(Vec3{0.0f});
    REQUIRE(center.has_value());
    const float handle = view.worldSize(Vec3{0.0f}, Gizmo::sizeInPixels);
    // Along X, then the plane between X and Y; the center moves in the view plane.
    const auto alongX = view.project(Vec3{handle * 0.9f, 0.0f, 0.0f});
    REQUIRE(alongX.has_value());
    CHECK(gizmo.hitTest(view, world, *alongX) == GizmoHandle::X);
    CHECK(gizmo.hitTest(view, world, *center) == GizmoHandle::View);
    const auto inPlane = view.project(Vec3{handle * 0.3f, handle * 0.3f, 0.0f});
    REQUIRE(inPlane.has_value());
    CHECK(gizmo.hitTest(view, world, *inPlane) == GizmoHandle::XY);

    // Dragging X moves along X only.
    gizmo.begin(GizmoHandle::X, view, world, Mat4{1.0f}, devex::scene::Transform{}, *alongX);
    const devex::scene::Transform moved = gizmo.drag(view, *alongX + Vec2{80.0f, 40.0f}, false);
    CHECK(moved.position.x > 0.5f);
    CHECK_THAT(moved.position.y, WithinAbs(0.0, 1e-4));
    gizmo.end();

    // Rotation turns around Z only.
    gizmo.mode = GizmoMode::Rotate;
    const auto ring = view.project(Vec3{0.0f, handle, 0.0f});
    REQUIRE(ring.has_value());
    const GizmoHandle hit = gizmo.hitTest(view, world, *ring);
    CHECK((hit == GizmoHandle::Z || hit == GizmoHandle::View));
}

TEST_CASE("A turn around Y shows as one, however far it goes", "[tools][math]")
{
    using devex::math::Quat;
    using devex::math::Vec3;
    for (const float yaw : {0.0f, 45.0f, 105.0f, 170.0f, -105.0f, -60.0f})
    {
        const Quat rotation = devex::math::quatFromEulerAngles(devex::math::radians(Vec3{0.0f, yaw, 0.0f}));
        const Vec3 shown = devex::tools::detail::shownAngles(rotation);
        CAPTURE(yaw, shown.x, shown.y, shown.z);
        CHECK(std::abs(shown.x) < 0.01f);
        CHECK(std::abs(shown.y - yaw) < 0.01f);
        CHECK(std::abs(shown.z) < 0.01f);
    }
    // Whatever is shown is the same rotation.
    for (const Vec3 angles : {Vec3{30.0f, 120.0f, -40.0f}, Vec3{170.0f, 20.0f, 160.0f}, Vec3{-100.0f, -80.0f, 95.0f}})
    {
        const Quat rotation = devex::math::quatFromEulerAngles(devex::math::radians(angles));
        const Quat back = devex::math::quatFromEulerAngles(devex::math::radians(devex::tools::detail::shownAngles(rotation)));
        CHECK(std::abs(devex::math::dot(rotation, back)) > 0.9999f);
    }
}
