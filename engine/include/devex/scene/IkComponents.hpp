#pragma once

#include <devex/core/Export.hpp>

#include <devex/math/Math.hpp>
#include <devex/reflection/Reflection.hpp>
#include <devex/scene/EntityRef.hpp>

#include <array>
#include <cstdint>
#include <string_view>

// Inverse kinematics: what bones do to reach something, over the pose their animation gives them, as the IK modifiers of
// Godot. Each component stands on any entity, most often the target itself, an empty entity that is moved, animated or
// parented to a handle. It turns the bones where the frame shows them and leaves their Transforms as the animation wrote
// them, in the editor as in the game. The solver is in animation/InverseKinematics.hpp.
namespace devex::scene {

// An arm or a leg: two bones that bend to bring their end, a hand or a foot, where the target is.
struct DEVEX_API TwoBoneIk
{
    // The entity at the end of the two bones: the hand, the foot. A skeleton without one takes an empty entity placed at the
    // end of its forearm.
    EntityRef tip;
    // The elbow and the shoulder; none takes the parent of the tip and that of the elbow.
    EntityRef middle;
    EntityRef root;
    // Where the tip goes; none is the entity of this component.
    EntityRef target;
    // The elbow or the knee points towards it; without one it keeps the side its animation bends to.
    EntityRef pole;
    // How much of it shows over the animation, from 0 to 1.
    float weight = 1.0f;
    // How much the tip turns as the target is turned: a hand flat on a wall, a foot on a slope.
    float tipRotation = 0.0f;
    // Those of a lower order go first: the spine before the arms it carries.
    std::int32_t order = 0;
};
DEVEX_DECLARE_ENGINE_REFLECTION(TwoBoneIk);

// A tail, a tentacle, a chain: bones that curl together to bring their end to the target.
struct DEVEX_API ChainIk
{
    // The entity at the end of the chain.
    EntityRef tip;
    // How many bones turn, from the parent of the tip up.
    std::int32_t bones = 3;
    // Where the tip goes; none is the entity of this component.
    EntityRef target;
    float weight = 1.0f;
    // How much the tip turns as the target is turned.
    float tipRotation = 0.0f;
    // How many times it looks for a better pose each frame, until the tip is this close, in meters.
    std::int32_t iterations = 12;
    float tolerance = 0.001f;
    std::int32_t order = 0;
};
DEVEX_DECLARE_ENGINE_REFLECTION(ChainIk);

// The side of a bone that faces what it looks at.
enum class BoneAxis : std::uint8_t
{
    X,
    MinusX,
    Y,
    MinusY,
    Z,
    MinusZ,
};

// A head, an eye, a turret: a bone that turns towards the target, as far as its neck lets it.
struct DEVEX_API LookAtIk
{
    // The bone that turns; none is the entity of this component.
    EntityRef bone;
    // What it looks at; none is the entity of this component.
    EntityRef target;
    BoneAxis axis = BoneAxis::Z;
    // How far it turns from where its animation faces, in radians, at most.
    float limit = 1.3962634f;
    // Keeps its sides level as it looks around, as a head does; off, it takes the shortest way, as an eye or a turret of a 2D
    // game.
    bool upright = true;
    float weight = 1.0f;
    // Seconds it takes to come around; 0 turns at once. The editor never waits.
    float smoothing = 0.15f;
    std::int32_t order = 0;

    // How it is turned from its animation now, in the world.
    math::Quat turned{1.0f, 0.0f, 0.0f, 0.0f};
};
DEVEX_DECLARE_ENGINE_REFLECTION(LookAtIk);

} // namespace devex::scene

template <>
struct devex::reflection::EnumNames<devex::scene::BoneAxis>
{
    static constexpr std::array<std::string_view, 6> names{"x", "minus_x", "y", "minus_y", "z", "minus_z"};
};
