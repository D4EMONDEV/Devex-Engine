#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/AssetId.hpp>
#include <devex/core/Error.hpp>
#include <devex/math/Easing.hpp>
#include <devex/math/Math.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// The animations made by hand in the editor, as the AnimationLibrary of Godot: each moves any fields of the entities under
// an AnimationPlayer, a door that opens, a menu that slides in, a cutscene. The clips of models animate skeletons and come
// from their files; these are drawn on a timeline and shared by every AnimationPlayer that names their file.
namespace devex::asset {

inline constexpr std::string_view animationLibraryExtension = ".dvxanims";

enum class AnimationTrackKind : std::uint8_t
{
    // Gives a field of a component its values.
    Value = 1,
    // Tells the code of the game a name, as the events of clips.
    Event = 2,
    // Plays sounds.
    Audio = 3,
    // Plays the clip of a model on an Animator, or an animation on another AnimationPlayer.
    Clip = 4,
};

// What the keys of a track of values hold.
enum class AnimationValueKind : std::uint8_t
{
    // One to four numbers, mixed from a key to the next.
    Number = 1,
    // A quaternion, x, y, z, w, turned the short way round.
    Rotation = 2,
    // These change at once, on their key.
    Flag = 3,
    Integer = 4,
    // A text, or the name of a value of an enumeration.
    Text = 5,
    Asset = 6,
};

// How a value goes from a key to the next one.
enum class KeyCurve : std::uint8_t
{
    // By the ease of the key: linear, or one of the easing curves of tweens.
    Eased = 0,
    // Holds its value until the next key.
    Step = 1,
    // Passes through the keys without a corner.
    Smooth = 2,
};

struct DEVEX_API AnimationKey
{
    // Seconds from the start of the animation.
    float time = 0.0f;
    // A number, a rotation, 0 or 1 for a flag, an integer. The volume of a sound, or the fade of a clip in seconds.
    math::Vec4 value{0.0f};
    // A text, the name of an event, or of an animation of another AnimationPlayer.
    std::string text;
    // An asset, a sound or a clip.
    AssetId asset;
    KeyCurve curve = KeyCurve::Eased;
    math::Ease ease = math::Ease::Linear;

    bool operator==(const AnimationKey&) const = default;
};

struct DEVEX_API AnimationTrack
{
    AnimationTrackKind kind = AnimationTrackKind::Value;
    // The entity it is about, by the names from the root of the player down to it: "Frame/Door". Empty for the root, ".."
    // for a parent, and "Coin#2" for the second of several children of the same name.
    std::string target;
    // Values: the field, as "Component.field", which the tweens name the same way.
    std::string field;
    AnimationValueKind value = AnimationValueKind::Number;
    // Values: how many numbers a key holds, one to four.
    std::uint32_t components = 1;
    // A track turned off keeps its keys.
    bool enabled = true;
    // By their time.
    std::vector<AnimationKey> keys;

    bool operator==(const AnimationTrack&) const = default;
};

enum class AnimationLoop : std::uint8_t
{
    None = 0,
    // From its end to its start.
    Loop = 1,
    // Back and forth.
    PingPong = 2,
};

struct DEVEX_API LibraryAnimation
{
    std::string name;
    // In seconds. Keys past its end are kept, and never reached.
    float length = 1.0f;
    AnimationLoop loop = AnimationLoop::None;
    // What the keys snap to in the editor, in seconds.
    float step = 0.05f;
    std::vector<AnimationTrack> tracks;

    bool operator==(const LibraryAnimation&) const = default;
};

struct DEVEX_API AnimationLibraryData
{
    std::vector<LibraryAnimation> animations;

    // Null when no animation has the name.
    [[nodiscard]] const LibraryAnimation* find(std::string_view name) const noexcept;

    bool operator==(const AnimationLibraryData&) const = default;
};

// Names that are there and differ, lengths above zero, keys in order, finite values that match their track.
[[nodiscard]] DEVEX_API core::Result<void> validate(const AnimationLibraryData& library);

// Whether the values of the kind mix from a key to the next.
[[nodiscard]] constexpr bool mixes(AnimationValueKind kind) noexcept
{
    return kind == AnimationValueKind::Number || kind == AnimationValueKind::Rotation;
}

// The key that holds at a time, the last one that is not after it; the first one before them all. Null without keys.
[[nodiscard]] DEVEX_API const AnimationKey* keyAt(const AnimationTrack& track, float time) noexcept;
// The value of a track of numbers or rotations at a time. An animation that loops goes on from its last key to its first
// one, around its end.
[[nodiscard]] DEVEX_API math::Vec4 sampleTrack(const AnimationTrack& track, float time, float length, AnimationLoop loop) noexcept;

// "linear", "step", "smooth" or an easing curve such as "in_out_sine", as files write the curve of a key.
[[nodiscard]] DEVEX_API std::string_view curveName(const AnimationKey& key) noexcept;
// False for a name that is none of them.
DEVEX_API bool setCurve(AnimationKey& key, std::string_view name) noexcept;

} // namespace devex::asset
