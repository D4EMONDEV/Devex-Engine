#pragma once

#include <devex/core/Export.hpp>

#include <devex/math/Math.hpp>
#include <devex/reflection/Reflection.hpp>
#include <devex/scene/EntityRef.hpp>

// How the camera of a 2D game moves, and what scrolls behind it, as Godot's Camera2D and Parallax2D.
namespace devex::scene {

// Beside a Camera, makes it follow what it shows the way 2D games do: smoothly, with a margin its target moves in
// before it follows, held between the limits of the level, and shaken by hits. It moves the view once everything else
// has moved, while the game plays: the Transform of its entity stays where the scene or the code puts it, and Center
// tells where it really looks. The limits and margins are those of the plane Z = 0, along X and Y.
struct DEVEX_API Camera2D
{
    bool enabled = true;
    // What it keeps in view; none follows its own entity, so that a camera placed under its hero follows it.
    EntityRef target;
    // Added to where it looks, in meters: a little above its hero, or ahead of where it runs.
    math::Vec2 offset{0.0f};
    // Stays upright when its entity turns, under a hero that rolls.
    bool ignoreRotation = true;

    // Catches up with its target a share of the way each second, rather than holding to it.
    bool positionSmoothing = false;
    float positionSpeed = 5.0f;
    bool rotationSmoothing = false;
    float rotationSpeed = 5.0f;

    // The target moves freely in the middle of the view; the camera follows once it comes closer to a side than these
    // margins leave it: shares of the half of the view, 0 holding it in the middle and 1 letting it reach the edge.
    bool dragHorizontal = false;
    bool dragVertical = false;
    float dragLeft = 0.2f;
    float dragRight = 0.2f;
    float dragTop = 0.2f;
    float dragBottom = 0.2f;

    // Never shows what is beyond these edges of the level, in meters; a level smaller than the view is centered.
    bool limited = false;
    float limitLeft = -20.0f;
    float limitRight = 20.0f;
    float limitBottom = -10.0f;
    float limitTop = 10.0f;
    // Slows down before the limits rather than stopping at them; needs the smoothing.
    bool limitSmoothed = false;

    // How far a shake at its strongest moves the view, in meters and in radians, how many times a second it changes its
    // way, and how much of its strength it loses each second.
    math::Vec2 shakeDistance{0.4f, 0.4f};
    float shakeAngle = 0.03f;
    float shakeFrequency = 14.0f;
    float shakeDecay = 1.6f;

    // The shake under way, from 0 to 1: code adds to it at each hit, and it fades by itself.
    float shake = 0.0f;
    // Where the view is centered, with its smoothing, its limits and its shake.
    math::Vec2 center{0.0f};

    // Whether it has shown its target once, after which it catches up with it; code clears it to jump there.
    bool settled = false;
    // Where the margins brought it, then where the smoothing did, and how far it is turned. Never saved.
    math::Vec2 dragged{0.0f};
    math::Vec2 smoothed{0.0f};
    float angle = 0.0f;
    float shakeTime = 0.0f;
};
DEVEX_DECLARE_ENGINE_REFLECTION(Camera2D);

// Scrolls what is under it at its own speed as the camera moves, for backgrounds that look far away and foregrounds that
// pass close by, and repeats it as far as the camera sees. It moves what it draws, while the game plays: the scene keeps
// its place, which is the one it is seen at when the camera stands at the origin.
struct DEVEX_API Parallax2D
{
    // How much it scrolls when the camera moves: 1 as the rest of the world, less for what is far away, 0 for what the
    // camera never leaves behind, more than 1 for what passes in front.
    math::Vec2 scrollScale{0.5f, 1.0f};
    // Added to its place, in meters.
    math::Vec2 scrollOffset{0.0f};
    // Moves by itself, in meters per second: clouds, stars, a river.
    math::Vec2 autoscroll{0.0f};
    // The width and the height what is under it repeats after, in meters, to fill the view; 0 does not repeat that way.
    math::Vec2 repeatSize{0.0f};

    // How far it moved by itself. Never saved.
    math::Vec2 scrolled{0.0f};
};
DEVEX_DECLARE_ENGINE_REFLECTION(Parallax2D);

// Draws what is under it from the top of the screen to the bottom, so that who stands lower passes in front, as
// Godot's Y Sort: in a game seen from above or at an angle, the hero goes behind a tree, then in front of it. Each child
// counts as one thing, with everything under it, standing at the Y of the child; within it, the order of the sprites
// decides, whatever their order outside. A child with a YSort of its own lends its children to this one, and a Tilemap
// that sorts by Y its rows and its children, such as the prefabs of its tiles. Sorting layers still come first.
struct DEVEX_API YSort
{
    bool enabled = true;
    // Where the whole of it draws among the other sprites of a sorting layer.
    std::int32_t order = 0;
};
DEVEX_DECLARE_ENGINE_REFLECTION(YSort);

} // namespace devex::scene
