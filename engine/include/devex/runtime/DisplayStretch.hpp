#pragma once

#include <devex/asset/Project.hpp>
#include <devex/core/Export.hpp>
#include <devex/math/Math.hpp>
#include <devex/render/RenderWorld.hpp>

// Where a game shows in its window, and at what size, as the stretch of its project asks, as Godot's does. A game that
// stretches has units of its own, the pixels of its base size, which its project gives its window: its interface is laid
// out in them, its code is given the pointer and the size of the window in them, and its scene is shown in a rectangle of
// the window, black around it, or drawn at that size and stretched for the viewport mode.
namespace devex::runtime {

struct DEVEX_API DisplayStretch
{
    // The rectangle of the window the game shows in, in pixels of the window.
    math::Vec2 offset{0.0f};
    math::Vec2 size{0.0f};
    // The size of the game in its own units.
    math::Vec2 logicalSize{0.0f};
    // Pixels of the window for one unit of the game, across and down: the same both ways unless the aspect is ignored.
    math::Vec2 scale{1.0f};
    // The size the scene is drawn at before it is stretched over the rectangle: empty follows the rectangle.
    math::Extent2D sceneSize;
    // The pixels of the scene are stretched as squares, for pixel art.
    bool nearest = false;
    // How much more of the world an orthographic camera shows up and down than its size says: more than 1 when the
    // window is taller than the base and the aspect shows more of the game there.
    float orthographicFactor = 1.0f;
    // The game fits the window as its project asks; without, its scene fills the window and only its interface is scaled.
    bool enabled = false;

    // A point of the window, in its pixels, in the units of the game.
    [[nodiscard]] math::Vec2 toGame(math::Vec2 windowPixel) const noexcept;
    // What the renderer is told: nothing without a stretch.
    [[nodiscard]] render::RenderStretch renderStretch() const noexcept;
    // Whether the interface is drawn at another size or place than it is laid out.
    [[nodiscard]] bool movesInterface() const noexcept;

    bool operator==(const DisplayStretch&) const = default;
};

// The view a game shows, for the cameras that follow in it and for what finds a place of the image in the world.
struct DEVEX_API GameView2D
{
    // Its width for a height of 1.
    float aspect = 16.0f / 9.0f;
    // How much more of the world an orthographic camera shows up and down than its size says.
    float heightFactor = 1.0f;

    bool operator==(const GameView2D&) const = default;
};
[[nodiscard]] DEVEX_API GameView2D gameViewOf(const DisplayStretch& stretch) noexcept;

// The stretch of a game whose window is `window` pixels; `nearestTextures` stretches the image of the viewport mode with
// its pixels as squares, as its textures are drawn.
[[nodiscard]] DEVEX_API DisplayStretch computeStretch(math::Extent2D window, const asset::WindowSettings& settings,
                                                    bool nearestTextures) noexcept;

} // namespace devex::runtime
