#include <devex/runtime/DisplayStretch.hpp>
#include <devex/ui/DrawList.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using devex::asset::StretchAspect;
using devex::asset::StretchMode;
using devex::asset::StretchScaleMode;
using devex::asset::WindowSettings;
using devex::math::Extent2D;
using devex::math::Vec2;
using devex::runtime::computeStretch;
using devex::runtime::DisplayStretch;

namespace {

[[nodiscard]] WindowSettings base(StretchMode mode, StretchAspect aspect)
{
    WindowSettings settings;
    settings.width = 320;
    settings.height = 180;
    settings.stretchMode = mode;
    settings.stretchAspect = aspect;
    return settings;
}

} // namespace

TEST_CASE("Without a stretch the game fills the window, its interface at the scale asked", "[runtime][stretch]")
{
    WindowSettings settings = base(StretchMode::Disabled, StretchAspect::Keep);
    const DisplayStretch plain = computeStretch({1280, 720}, settings, false);
    CHECK_FALSE(plain.enabled);
    CHECK_FALSE(plain.movesInterface());
    CHECK(plain.logicalSize == Vec2{1280.0f, 720.0f});
    CHECK(plain.renderStretch().empty());

    settings.stretchScale = 2.0f;
    const DisplayStretch scaled = computeStretch({1280, 720}, settings, false);
    CHECK(scaled.logicalSize == Vec2{640.0f, 360.0f});
    CHECK(scaled.scale == Vec2{2.0f});
    CHECK(scaled.toGame(Vec2{100.0f, 50.0f}) == Vec2{50.0f, 25.0f});
}

TEST_CASE("Keep shows the base in the largest rectangle of its shape, black bars around", "[runtime][stretch]")
{
    const DisplayStretch wide = computeStretch({1000, 360}, base(StretchMode::CanvasItems, StretchAspect::Keep), false);
    CHECK(wide.enabled);
    CHECK(wide.logicalSize == Vec2{320.0f, 180.0f});
    CHECK(wide.scale == Vec2{2.0f});
    CHECK(wide.size == Vec2{640.0f, 360.0f});
    CHECK(wide.offset == Vec2{180.0f, 0.0f});
    // The pointer in the middle of the window is in the middle of the game.
    CHECK(wide.toGame(Vec2{500.0f, 180.0f}) == Vec2{160.0f, 90.0f});
    // The scene follows the rectangle, at its full resolution.
    CHECK(wide.sceneSize.width == 0);
    const devex::render::RenderStretch drawn = wide.renderStretch();
    CHECK(drawn.output == devex::math::Vec4{180.0f, 0.0f, 640.0f, 360.0f});
    CHECK_THAT(wide.orthographicFactor, WithinAbs(1.0, 1e-6));
}

TEST_CASE("Expand and the kept sides show more of the game where the window has room", "[runtime][stretch]")
{
    // A window twice as wide as the base's shape.
    const DisplayStretch wider = computeStretch({1280, 360}, base(StretchMode::CanvasItems, StretchAspect::Expand), false);
    CHECK(wider.logicalSize == Vec2{640.0f, 180.0f});
    CHECK(wider.size == Vec2{1280.0f, 360.0f});
    CHECK(wider.offset == Vec2{0.0f});
    CHECK_THAT(wider.orthographicFactor, WithinAbs(1.0, 1e-6));

    // Taller: more down, which an orthographic camera shows by seeing higher.
    const DisplayStretch taller = computeStretch({640, 720}, base(StretchMode::CanvasItems, StretchAspect::Expand), false);
    CHECK(taller.logicalSize == Vec2{320.0f, 360.0f});
    CHECK_THAT(taller.orthographicFactor, WithinAbs(2.0, 1e-6));

    // Keep Width grows down only: a wider window gets bars at its sides.
    const DisplayStretch keptWidth = computeStretch({1280, 360}, base(StretchMode::CanvasItems, StretchAspect::KeepWidth), false);
    CHECK(keptWidth.logicalSize == Vec2{320.0f, 180.0f});
    CHECK(keptWidth.offset == Vec2{320.0f, 0.0f});
    const DisplayStretch keptWidthTall = computeStretch({640, 720}, base(StretchMode::CanvasItems, StretchAspect::KeepWidth), false);
    CHECK(keptWidthTall.logicalSize == Vec2{320.0f, 360.0f});

    // Keep Height grows across only: a taller window gets bars above and below.
    const DisplayStretch keptHeight = computeStretch({640, 720}, base(StretchMode::CanvasItems, StretchAspect::KeepHeight), false);
    CHECK(keptHeight.logicalSize == Vec2{320.0f, 180.0f});
    CHECK(keptHeight.offset == Vec2{0.0f, 180.0f});
    const DisplayStretch keptHeightWide = computeStretch({1280, 360}, base(StretchMode::CanvasItems, StretchAspect::KeepHeight), false);
    CHECK(keptHeightWide.logicalSize == Vec2{640.0f, 180.0f});
}

TEST_CASE("Ignore stretches the base over the whole window, out of shape", "[runtime][stretch]")
{
    const DisplayStretch stretched = computeStretch({640, 720}, base(StretchMode::CanvasItems, StretchAspect::Ignore), false);
    CHECK(stretched.logicalSize == Vec2{320.0f, 180.0f});
    CHECK(stretched.scale == Vec2{2.0f, 4.0f});
    CHECK(stretched.size == Vec2{640.0f, 720.0f});
    // The scene keeps the shape of the base, finely enough for the longer side.
    CHECK(stretched.sceneSize == Extent2D{1280, 720});
    CHECK(stretched.toGame(Vec2{320.0f, 360.0f}) == Vec2{160.0f, 90.0f});
}

TEST_CASE("The viewport mode draws the scene at the base size, its pixels squares for pixel art", "[runtime][stretch]")
{
    const DisplayStretch smooth = computeStretch({1000, 600}, base(StretchMode::Viewport, StretchAspect::Keep), false);
    CHECK(smooth.sceneSize == Extent2D{320, 180});
    CHECK_FALSE(smooth.nearest);
    const DisplayStretch pixelArt = computeStretch({1000, 600}, base(StretchMode::Viewport, StretchAspect::Keep), true);
    CHECK(pixelArt.nearest);

    // Whole factors only: three times, the rest black.
    WindowSettings integer = base(StretchMode::Viewport, StretchAspect::Keep);
    integer.stretchScaleMode = StretchScaleMode::Integer;
    const DisplayStretch whole = computeStretch({1000, 600}, integer, false);
    CHECK(whole.scale == Vec2{3.0f});
    CHECK(whole.size == Vec2{960.0f, 540.0f});
    CHECK(whole.offset == Vec2{20.0f, 30.0f});
    CHECK(whole.nearest);

    // A window smaller than the base shrinks the game rather than cutting it.
    const DisplayStretch small = computeStretch({160, 90}, integer, false);
    CHECK(small.scale == Vec2{0.5f});
    CHECK(small.size == Vec2{160.0f, 90.0f});

    // Expanded, the image is as many whole pixels as the window holds.
    integer.stretchAspect = StretchAspect::Expand;
    const DisplayStretch expanded = computeStretch({1000, 600}, integer, false);
    CHECK(expanded.sceneSize == Extent2D{333, 200});
    CHECK(expanded.size == Vec2{999.0f, 600.0f});
    CHECK(expanded.offset == Vec2{0.0f, 0.0f});
}

TEST_CASE("The scale of the stretch makes the game have fewer units across the same window", "[runtime][stretch]")
{
    WindowSettings settings = base(StretchMode::CanvasItems, StretchAspect::Keep);
    settings.stretchScale = 2.0f;
    const DisplayStretch scaled = computeStretch({640, 360}, settings, false);
    CHECK(scaled.logicalSize == Vec2{160.0f, 90.0f});
    CHECK(scaled.scale == Vec2{4.0f});
    CHECK(scaled.size == Vec2{640.0f, 360.0f});
}

TEST_CASE("A stretch is shown in whole pixels inside the image", "[render][stretch]")
{
    using devex::render::RenderStretch;
    using devex::render::stretchRectangle;
    CHECK(stretchRectangle({800, 600}, RenderStretch{}) == std::array<std::uint32_t, 4>{0, 0, 800, 600});
    const RenderStretch bars{.output = devex::math::Vec4{100.4f, 0.0f, 600.2f, 600.0f}};
    CHECK(stretchRectangle({800, 600}, bars) == std::array<std::uint32_t, 4>{100, 0, 601, 600});
    // Never outside the image.
    const RenderStretch outside{.output = devex::math::Vec4{-50.0f, -50.0f, 2000.0f, 2000.0f}};
    CHECK(stretchRectangle({800, 600}, outside) == std::array<std::uint32_t, 4>{0, 0, 800, 600});
    // The scene follows the rectangle and the render scale, or has its own size.
    CHECK(devex::render::stretchedSceneExtent({800, 600}, bars, 0.5f) == Extent2D{301, 300});
    const RenderStretch fixed{.output = devex::math::Vec4{0.0f, 0.0f, 800.0f, 600.0f}, .sceneSize = {320, 240}};
    CHECK(devex::render::stretchedSceneExtent({800, 600}, fixed, 0.5f) == Extent2D{320, 240});
}

TEST_CASE("The interface of a stretched game is placed in its rectangle and cut to it", "[ui][stretch]")
{
    devex::render::RenderWorld world;
    const devex::ui::DrawListMark mark = devex::ui::markDrawList(world);
    devex::ui::drawOverlayBox(world, Vec2{0.0f, 0.0f}, Vec2{100.0f, 50.0f}, devex::math::Vec4{1.0f}, 0.0f);
    // Twice as wide and four times as tall, as a game that ignores the shape of its window.
    devex::ui::placeDrawList(world, mark, Vec2{10.0f, 20.0f}, Vec2{2.0f, 4.0f});
    REQUIRE(world.uiDraws.size() == 1);
    CHECK(world.uiDraws[0].rect == devex::math::Vec4{10.0f, 20.0f, 210.0f, 220.0f});
    devex::ui::clipDrawList(world, mark, devex::math::Vec4{10.0f, 20.0f, 150.0f, 220.0f});
    CHECK(world.uiDraws[0].clip == devex::math::Vec4{10.0f, 20.0f, 150.0f, 220.0f});
}
