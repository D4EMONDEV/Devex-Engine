#pragma once

#include <devex/core/Export.hpp>

#include <devex/math/Math.hpp>
#include <devex/render/RenderWorld.hpp>
#include <devex/runtime/DisplayStretch.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/Entity.hpp>
#include <devex/scene/Scene.hpp>

#include <optional>

// The cameras of 2D games and what scrolls behind them, once a frame while the game plays, when everything else stands
// where the frame shows it.
namespace devex::runtime {

// The first camera the game draws from; invalid for a scene without one.
[[nodiscard]] DEVEX_API scene::Entity primaryCamera(scene::Scene& scene);
// Half the width and the height of what a camera sees of the plane Z = 0, in meters.
[[nodiscard]] DEVEX_API math::Vec2 halfView2D(const scene::Camera& camera, const math::Mat4& world, const GameView2D& view) noexcept;

// Moves the world transform of the cameras that have a Camera2D, and of what is under them, to where they look: at their
// target, with their smoothing, their margins, their limits and their shake. World transforms must be up to date, and
// are again as the scene says with Scene::updateTransforms. Zero seconds, while the game is paused, keep them where they
// were.
DEVEX_API void updateCameras2D(scene::Scene& scene, float seconds, const GameView2D& view);

// Moves the world transforms of what is under each Parallax2D by as much as it scrolls for the primary camera, which
// must be where the frame shows it.
DEVEX_API void updateParallax2D(scene::Scene& scene, float seconds);

// Repeats the sprites, the tilemaps and the shapes of the frame that are under a Parallax2D with a size to repeat after,
// as far as the primary camera sees.
DEVEX_API void repeatParallax2D(scene::Scene& scene, const GameView2D& view, render::RenderWorld& world);

// Adds a shake to a camera that has a Camera2D, from 0 to 1 with the one under way; the primary camera without `camera`.
// False when it has none.
DEVEX_API bool shakeCamera2D(scene::Scene& scene, float strength, scene::Entity camera = {});

// A point of the plane at `z` under a point of the image of the primary camera, from (0, 0) at its top left corner to
// (1, 1), and the other way. Nothing without a camera, or when it does not see the plane there.
[[nodiscard]] DEVEX_API std::optional<math::Vec3> imageToWorld(scene::Scene& scene, math::Vec2 point, float z, const GameView2D& view);
[[nodiscard]] DEVEX_API std::optional<math::Vec2> worldToImage(scene::Scene& scene, math::Vec3 point, const GameView2D& view);

} // namespace devex::runtime
