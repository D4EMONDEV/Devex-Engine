#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/AnimationLibraryData.hpp>
#include <devex/core/Error.hpp>
#include <devex/scene/AnimationComponents.hpp>
#include <devex/scene/Entity.hpp>
#include <devex/scene/Scene.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// What game code asks of an AnimationPlayer, which the AnimationWorld moves on every frame, and what the editor needs to
// draw its animations: the paths of entities, the value of a field as a key, and a pose at a time.
namespace devex::animation {

// Plays an animation of its library from its start, or from its end at a negative speed, after fading from where things are
// over `fade` seconds, its blendTime when it is negative. The one that plays already goes on, and one that was paused goes
// on from where it was, so that this can be called every frame. What was queued is forgotten.
DEVEX_API void play(scene::AnimationPlayer& player, std::string_view animation, float fade = -1.0f, float speed = 1.0f);
// Plays an animation once the one that plays ends, after those queued before it; at once when none plays.
DEVEX_API void queue(scene::AnimationPlayer& player, std::string_view animation);
// Holds it where it is; play goes on from there.
DEVEX_API void pause(scene::AnimationPlayer& player) noexcept;
// Stops it and forgets the queue, leaving things where they are: play starts it over.
DEVEX_API void stop(scene::AnimationPlayer& player) noexcept;
// Moves it to a time of its animation, without passing the events on the way. A player that does not play poses things
// there too.
DEVEX_API void seek(scene::AnimationPlayer& player, float seconds) noexcept;

// The entity its tracks start from: its root, or its own entity.
[[nodiscard]] DEVEX_API scene::Entity rootOf(const scene::Scene& scene, scene::Entity player) noexcept;
// The entity a track names from a root: "Frame/Door", "" for the root itself, "../Lamp" beside it, "Coin#2" for the second
// child of that name. Invalid when there is none.
[[nodiscard]] DEVEX_API scene::Entity findTarget(const scene::Scene& scene, scene::Entity root, std::string_view path);
// The path findTarget finds an entity by.
[[nodiscard]] DEVEX_API std::string targetPath(const scene::Scene& scene, scene::Entity root, scene::Entity entity);

// What a key of a track would hold for a field as it is now. Fails for a field that cannot be animated. `value` is not set
// for a uniform the renderer gives no value yet.
struct DEVEX_API FieldState
{
    asset::AnimationValueKind kind = asset::AnimationValueKind::Number;
    std::uint32_t components = 1;
    std::optional<asset::AnimationKey> value;
};
[[nodiscard]] DEVEX_API core::Result<FieldState> fieldState(scene::Scene& scene, scene::Entity entity, std::string_view field);

// Gives the fields its tracks name their values at a time, without any playback: what the editor shows.
DEVEX_API void applyAnimation(scene::Scene& scene, scene::Entity root, const asset::LibraryAnimation& animation, float time);

} // namespace devex::animation
