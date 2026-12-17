#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/AssetId.hpp>
#include <devex/math/Easing.hpp>
#include <devex/math/Math.hpp>
#include <devex/reflection/Reflection.hpp>
#include <devex/scene/EntityRef.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace devex::scene {

// Draws a mesh whose vertices follow bones instead of one transform. The bones are entities of the
// scene, in the order of the joints of the mesh; a missing bone leaves its vertices at the bind
// pose. Instantiating a model with a skin adds this component and its bones.
struct DEVEX_API SkinnedMeshRenderer
{
    asset::AssetId mesh;
    // Overrides the materials of the mesh; invalid keeps them.
    asset::AssetId material;
    std::vector<EntityRef> bones;
    // The values it gives the instance uniforms of the shader of its material, by name; the others
    // keep their defaults. Edited under Instance Shader Parameters, or by setInstanceShaderParameter.
    std::vector<std::string> instanceShaderParameters;
    std::vector<math::Vec4> instanceShaderValues;
    // The weights it gives the blend shapes of its mesh, by name, 1 for the whole shape; the others keep those of their file.
    // Edited under Blend Shapes, or by setBlendShape.
    std::vector<std::string> blendShapeNames;
    std::vector<float> blendShapeWeights;
    float lodBias = 1.0f;
    // As the one of a MeshRenderer.
    bool castShadows = true;
};
DEVEX_DECLARE_ENGINE_REFLECTION(SkinnedMeshRenderer);

// Plays animation clips on the bones under its entity. Clips drive bones by name, so a clip
// imported with one model plays on any skeleton whose bones carry the same names.
struct DEVEX_API Animator
{
    // The state machine that chooses the clips, a .dvxanimator; game code moves it by setting its
    // parameters. Without one, the Animator plays its clip.
    asset::AssetId controller;
    // The clip that plays; changing it from code or from the inspector starts the new one.
    asset::AssetId clip;
    // Times the speed of the clip; 0 holds the current pose.
    float speed = 1.0f;
    bool loop = true;
    // Starts the clip when the entity appears in a game that plays.
    bool playOnStart = true;
    // Seconds of the crossfade from the previous clip to a new one.
    float blendTime = 0.2f;
    // Moves the entity with the root bone of the clip instead of animating it in place. With a
    // CharacterController, the motion is given to it rather than to the Transform.
    bool applyRootMotion = false;
    // Optional distance-based bone sampling. Zero distance keeps every frame; clip time,
    // transitions and events always advance. Root-motion animators always sample every frame.
    float lodDistance = 0.0f;
    float lodFrameRate = 15.0f;
    float lodFarDistance = 60.0f;
    float lodFarFrameRate = 5.0f;
};
DEVEX_DECLARE_ENGINE_REFLECTION(Animator);

// Plays the animations of a .dvxanims file on the entities under it, as Godot's AnimationPlayer: a door that opens, a menu
// that slides in, a cutscene. Each of their tracks gives a field of a component its values, tells the code a name, or plays a
// sound or the clip of an Animator. The functions of animation/AnimationPlayers.hpp play them.
struct DEVEX_API AnimationPlayer
{
    asset::AssetId library;
    // The animation that plays when the entity appears in a game that plays; empty waits for the code.
    std::string autoplay;
    // Times the speed of every animation; negative plays them backwards.
    float speed = 1.0f;
    // Seconds an animation takes to bring things from where they are to where it has them, when it starts.
    float blendTime = 0.0f;
    // The entity the tracks start from; none starts from this one.
    EntityRef root;

    // The animation that plays, or played last, and how far into it in seconds.
    std::string current;
    bool playing = false;
    float time = 0.0f;
    // The speed and the fade it was asked to play at; a negative fade is that of the player.
    float playSpeed = 1.0f;
    float fade = -1.0f;
    // What plays once it ends.
    std::vector<std::string> queue;
    // It reached its end or was stopped, rather than paused.
    bool ended = true;
    // The time was set from outside: things go there at the next update.
    bool moved = false;
    // Grows each time an animation starts, so that one that starts over is noticed.
    std::uint32_t plays = 0;
};
DEVEX_DECLARE_ENGINE_REFLECTION(AnimationPlayer);

// What a tween does once it reaches its end.
enum class TweenLoop : std::uint8_t
{
    // It stops there.
    None,
    // It starts again from its start.
    Restart,
    // It goes back to its start, then forth again.
    PingPong,
};

// Animates a field of a component of its entity between two values, without code: a light that
// pulses, a crate that floats, a sign that blinks. Code starts the same tweens with the TweenWorld,
// on any entity.
struct DEVEX_API Tweener
{
    // The field, as "Component.field": "Transform.position", "UiRect.opacity", "UiImage.color". It
    // holds a number, a vector, a color or a rotation.
    std::string field = "Transform.position";
    // The values, in as many components as the field has: x for a number, xyz for a position, all
    // four for a color. A rotation is written in degrees around x, y and z.
    math::Vec4 from{0.0f};
    math::Vec4 to{0.0f, 1.0f, 0.0f, 0.0f};
    // Starts from the value the field has instead of from.
    bool fromCurrent = true;
    // Adds to to the value it starts from, rather than going to it.
    bool relative = true;
    // In seconds.
    float duration = 1.0f;
    float delay = 0.0f;
    math::Ease ease = math::Ease::InOutSine;
    // A curve drawn by hand, which replaces the ease when set.
    asset::AssetId curve;
    TweenLoop loop = TweenLoop::PingPong;
    // How many times it plays again once over; -1 without end.
    std::int32_t repeats = -1;
    // Starts when the entity appears in a game that plays; otherwise code starts it.
    bool playOnStart = true;
};
DEVEX_DECLARE_ENGINE_REFLECTION(Tweener);

} // namespace devex::scene

template <>
struct devex::reflection::EnumNames<devex::math::Ease>
{
    static constexpr std::array<std::string_view, devex::math::easeCount> names = devex::math::easeNames;
};

template <>
struct devex::reflection::EnumNames<devex::scene::TweenLoop>
{
    static constexpr std::array<std::string_view, 3> names{"none", "restart", "ping_pong"};
};
