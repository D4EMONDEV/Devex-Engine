#pragma once

// The AnimationPlayer components of a scene, as the AnimationWorld moves them on.

#include "FieldAccess.hpp"

#include <devex/animation/AnimationWorld.hpp>
#include <devex/asset/AnimationLibraryData.hpp>
#include <devex/scene/AnimationComponents.hpp>
#include <devex/scene/Scene.hpp>

#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace devex::animation::detail {

// A clip the track of an animation starts on an Animator.
struct AnimationClipStart
{
    scene::Entity entity;
    asset::AssetId clip;
    float fade = -1.0f;
};

class PlayerSystem
{
public:
    using LibrarySource = AnimationWorld::LibrarySource;

    LibrarySource libraries;

    // What the tracks passed: names for the code, sounds, clips for Animators, and the animations that ended.
    struct Passed
    {
        std::vector<FiredAnimationEvent>& events;
        std::vector<FiredAnimationEvent>& finished;
        std::vector<AnimationSound>& sounds;
        std::vector<AnimationClipStart>& clips;
    };

    void update(scene::Scene& scene, float seconds, const Passed& passed);
    void clear();

private:
    // A track with the entity and the field it names, found once and again when they go.
    struct Bound
    {
        scene::Entity entity;
        FieldTarget target;
        bool found = false;
        // The value the field had when the animation started, which it fades from.
        std::optional<math::Vec4> from;
    };

    struct Run
    {
        bool seen = false;
        // The start the component asked for last.
        std::uint32_t plays = 0;
        // The library and the animation the tracks were found for.
        std::shared_ptr<const asset::AnimationLibraryData> library;
        std::string animation;
        scene::Entity root;
        std::uint64_t generation = 0;
        std::vector<Bound> bound;
        float fade = 0.0f;
        float faded = 0.0f;
        // Of an animation that goes back and forth.
        bool forward = true;
        // The keys on the time it starts from are still to pass.
        bool fresh = false;
        bool warned = false;
    };

    void bind(scene::Scene& scene, scene::Entity entity, Run& run, const asset::LibraryAnimation& animation);
    void apply(scene::Scene& scene, Run& run, const asset::LibraryAnimation& animation, float time);
    // Moves on by some seconds of the animation, with what it passes; true once it ended.
    [[nodiscard]] bool advance(scene::Scene& scene, scene::Entity entity, scene::AnimationPlayer& player, Run& run,
                               const asset::LibraryAnimation& animation, float seconds, const Passed& passed);

    std::unordered_map<std::uint64_t, Run> m_runs;
};

} // namespace devex::animation::detail
