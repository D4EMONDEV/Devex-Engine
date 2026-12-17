#pragma once

#include <devex/core/Export.hpp>

#include <devex/animation/Clip.hpp>
#include <devex/asset/AnimationLibraryData.hpp>
#include <devex/asset/AnimatorData.hpp>
#include <devex/asset/AssetId.hpp>
#include <devex/asset/SpriteData.hpp>
#include <devex/core/Time.hpp>
#include <devex/math/Math.hpp>
#include <devex/scene/Entity.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace devex::scene {
class Scene;
}

namespace devex::animation {

// An event an animation played past during the last update: the entity of its Animator, or of its
// SpriteAnimator, and the name the animation gives the event.
struct DEVEX_API FiredAnimationEvent
{
    scene::Entity entity;
    std::string name;
};

// A sound the track of an animation asked for during the last update, where the entity it names stands.
struct DEVEX_API AnimationSound
{
    scene::Entity entity;
    asset::AssetId sound;
    float volume = 1.0f;
};

// What an animator with a controller is doing, for the tools.
struct DEVEX_API AnimatorStatus
{
    struct DEVEX_API Parameter
    {
        std::string name;
        asset::AnimatorParameterType type = asset::AnimatorParameterType::Float;
        // Bools and triggers are 0 or 1.
        float value = 0.0f;
    };

    // What a layer of the controller is doing.
    struct DEVEX_API Layer
    {
        std::string name;
        std::string state;
        // Since the state started: 1 at its end, more for a state that loops.
        float normalizedTime = 0.0f;
        // The state it crossfades from, empty when none, and how far the crossfade is, from 0 to 1.
        std::string previousState;
        float transitionProgress = 1.0f;
        // How much of its pose shows, its weight parameter included: 1 for the base layer.
        float weight = 1.0f;
    };

    bool playing = false;
    std::vector<Parameter> parameters;
    // The base layer first, in the order of the controller.
    std::vector<Layer> layers;
};

// The animations of a game that plays: the Animator components of its scene, which pose the bones
// under their entity every frame. Clips drive bones by name, so a clip plays on any skeleton whose
// bones carry the same names. An Animator with a controller plays its state machine: game code sets
// its parameters, and its transitions choose the states, whose clips and blend trees pose the bones.
// The other layers of the controller play their own state machines over the base layer, on the bones
// of their masks: in place of its pose, or added to it. A bone that a clip of the controller drives
// goes back to the pose it had before any played, by as much as the states playing leave it free.
// With sprite frames, the SpriteAnimator components move from frame to frame too, and with animation
// libraries, the AnimationPlayer components give the fields of any component their values, after the
// clips. The events the clips, the frames and the tracks pass are gathered for game code.
class DEVEX_API AnimationWorld
{
public:
    // The clip of an asset, loaded once and shared; null when it cannot be loaded.
    using ClipSource = std::function<std::shared_ptr<const Clip>(asset::AssetId clip)>;
    // The controller of an asset; null when it cannot be loaded. Asked every frame: a new pointer
    // means the asset changed, and animators that play it take the new one.
    using AnimatorSource = std::function<std::shared_ptr<const asset::AnimatorData>(asset::AssetId controller)>;
    // The sprite frames of a SpriteAnimator, for the length of the sprite animations of states.
    using SpriteFramesSource = std::function<std::shared_ptr<const asset::SpriteFramesData>(asset::AssetId frames)>;

    // The animations of an AnimationPlayer. Asked every frame, as the controllers are.
    using LibrarySource = std::function<std::shared_ptr<const asset::AnimationLibraryData>(asset::AssetId library)>;

    explicit AnimationWorld(ClipSource clips, AnimatorSource animators = {}, SpriteFramesSource spriteFrames = {}, LibrarySource libraries = {});
    ~AnimationWorld();

    AnimationWorld(const AnimationWorld&) = delete;
    AnimationWorld& operator=(const AnimationWorld&) = delete;

    // Once per frame, before the world transforms are updated: animators that appear with
    // playOnStart start, state machines take their transitions, clips advance and pose their bones,
    // sprite animators move on, and animators that are gone are forgotten. Using the world with
    // another scene starts over from that scene.
    void update(scene::Scene& scene, core::Duration delta);
    // All active viewers; the nearest controls optional Animator LOD. Empty keeps full sampling.
    void setViewPositions(std::span<const math::Vec3> positions);
    struct Stats
    {
        std::uint32_t sampledPoses = 0;
        std::uint32_t heldPoses = 0;
    };
    [[nodiscard]] Stats stats() const noexcept;

    // The events the animations played past during the last update, in the order they came. A clip
    // passes the events from where it was to where it is, around its loop, and backwards when it
    // plays backwards; a state machine passes those of the clip that weighs the most in its state,
    // in each layer whose weight is not 0, and a crossfade only those of the clip it fades to; a sprite animator passes those of the
    // frames it comes to, and of the first frame of an animation that starts.
    [[nodiscard]] std::span<const FiredAnimationEvent> events() const noexcept;
    // The animations of AnimationPlayer components that came to their end during the last update, with the entity of their
    // player. One that loops never does.
    [[nodiscard]] std::span<const FiredAnimationEvent> finished() const noexcept;
    // The sounds their tracks asked for, which the AudioWorld plays.
    [[nodiscard]] std::span<const AnimationSound> sounds() const noexcept;

    // Plays a clip on the animator of the entity, crossfading over fade seconds (its blendTime
    // when fade is negative). The clip becomes the one the Animator holds. An animator with a
    // controller starts its state machine over instead.
    void play(scene::Scene& scene, scene::Entity entity, asset::AssetId clip, float fade = -1.0f);
    // Plays the clip the Animator already holds from its start, or its state machine from its
    // entry state.
    void play(scene::Scene& scene, scene::Entity entity);
    // Stops, back to the start of the clip, or to the entry state.
    void stop(scene::Entity entity);
    void pause(scene::Entity entity);
    void resume(scene::Entity entity);
    [[nodiscard]] bool isPlaying(scene::Entity entity) const;
    // Seconds into the clip, or into the state of the base layer, and where to continue from.
    [[nodiscard]] float time(scene::Entity entity) const;
    void setTime(scene::Scene& scene, scene::Entity entity, float seconds);

    // The parameters of the state machine of the entity, by name. They may be set before the
    // controller loads; the others start from the values of the controller.
    void setFloat(scene::Entity entity, std::string_view parameter, float value);
    void setInteger(scene::Entity entity, std::string_view parameter, std::int32_t value);
    void setBool(scene::Entity entity, std::string_view parameter, bool value);
    // Sets a trigger, which the transition it lets through resets.
    void setTrigger(scene::Entity entity, std::string_view parameter);
    void resetTrigger(scene::Entity entity, std::string_view parameter);
    // Bools and triggers read as 0 or 1; nothing when the parameter is neither set nor known.
    [[nodiscard]] std::optional<float> parameter(scene::Entity entity, std::string_view parameter) const;
    // The state the machine is in, empty without one; how far into it, 1 at its end. Without a
    // layer, those of the base layer.
    [[nodiscard]] std::string_view state(scene::Entity entity, std::string_view layer = {}) const;
    [[nodiscard]] float stateTime(scene::Entity entity, std::string_view layer = {}) const;
    // Sets how much of the pose of a layer shows, from 0 to 1, in place of the weight the controller
    // gives it; its weight parameter still multiplies it. It may be set before the controller loads.
    void setLayerWeight(scene::Entity entity, std::string_view layer, float weight);
    // The weight code gave the layer, or else the controller; nothing for a layer neither knows.
    [[nodiscard]] std::optional<float> layerWeight(scene::Entity entity, std::string_view layer) const;
    [[nodiscard]] std::optional<AnimatorStatus> status(scene::Entity entity) const;

    // Pauses every animator, as the editor does when the game pauses.
    void setPaused(bool paused);
    [[nodiscard]] bool paused() const noexcept;

    // Animators that hold a clip or a controller, playing or paused.
    [[nodiscard]] std::size_t animatorCount() const noexcept;

private:
    struct Implementation;

    std::unique_ptr<Implementation> m_implementation;
};

// Poses the bones under an entity with one clip at one time, without any playback state: what the
// editor shows while it previews a clip. Bones are found by name under the entity.
DEVEX_API void applyClip(scene::Scene& scene, scene::Entity entity, const Clip& clip, float time);

// The weights of the clips of a linear blend tree at a value: the two thresholds around the value
// share it, the first and the last take all of it beyond them. Thresholds need not be sorted.
[[nodiscard]] DEVEX_API std::vector<float> linearBlendWeights(std::span<const float> thresholds, float value);

// The weights of the clips of a planar blend tree at a point, by gradient band interpolation (the
// "freeform cartesian" blend of Unity): a clip takes all the weight on its position, and the
// weights change smoothly between positions. They add up to 1.
[[nodiscard]] DEVEX_API std::vector<float> planarBlendWeights(std::span<const math::Vec2> positions, math::Vec2 value);

} // namespace devex::animation
