#pragma once

#include <devex/core/Export.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The buses of a project's mixer, as Godot's: each takes the sounds of its AudioSource components, changes them through a
// chain of effects, and sends them on to another bus or to Master, which goes to the speakers.
namespace devex::asset {

// The most buses a project has, Master aside.
inline constexpr std::size_t audioBusLimit = 32;
// The most values an effect has.
inline constexpr std::size_t audioEffectValueCount = 8;

// What an effect does, by the names of Godot's.
enum class AudioEffectKind : std::uint8_t
{
    Amplify,
    LowPassFilter,
    HighPassFilter,
    BandPassFilter,
    NotchFilter,
    LowShelfFilter,
    HighShelfFilter,
    // Six bands, from the low to the high sounds.
    Eq,
    Delay,
    Reverb,
    Compressor,
    Limiter,
    Distortion,
    Panner,
};
inline constexpr std::size_t audioEffectKindCount = 14;

// A value of an effect: the name the project writes it by, what the page shows, and where it is kept.
struct DEVEX_API AudioEffectParameter
{
    std::string_view name;
    std::string_view label;
    float defaultValue = 0.0f;
    float minimum = 0.0f;
    float maximum = 1.0f;
    // How the page writes it, as "{} Hz"; empty for a plain number.
    std::string_view format;
    int decimals = 2;
};

struct DEVEX_API AudioEffect
{
    AudioEffectKind kind = AudioEffectKind::Amplify;
    bool enabled = true;
    // In the order of audioEffectParameters(kind); the rest stays 0.
    std::array<float, audioEffectValueCount> values{};

    bool operator==(const AudioEffect&) const = default;
};

struct DEVEX_API AudioBus
{
    // A bus without a name is unused, its place kept for the sounds that name it by its number.
    std::string name;
    // Linear, as the code sets it: 1 leaves the sounds as they are.
    float volume = 1.0f;
    bool mute = false;
    // While a bus is solo, the others that do not lead to it are silent.
    bool solo = false;
    // The sounds go through without the effects.
    bool bypassEffects = false;
    // The bus the sounds go on to, which must come before this one, as in Godot; empty or any other, Master.
    std::string send;
    std::vector<AudioEffect> effects;

    bool operator==(const AudioBus&) const = default;
};

// The values of an effect, in the order AudioEffect::values keeps them.
[[nodiscard]] DEVEX_API std::span<const AudioEffectParameter> audioEffectParameters(AudioEffectKind kind) noexcept;
// The word the project writes for an effect ("reverb"), and what the page shows ("Reverb").
[[nodiscard]] DEVEX_API std::string_view audioEffectName(AudioEffectKind kind) noexcept;
[[nodiscard]] DEVEX_API std::string_view audioEffectLabel(AudioEffectKind kind) noexcept;
[[nodiscard]] DEVEX_API std::optional<AudioEffectKind> audioEffectFromName(std::string_view name) noexcept;
// An effect of that kind with the values of a new one.
[[nodiscard]] DEVEX_API AudioEffect makeAudioEffect(AudioEffectKind kind) noexcept;
// The value of an effect by its name, kept within its bounds; false for a name it does not have.
DEVEX_API bool setAudioEffectValue(AudioEffect& effect, std::string_view name, float value) noexcept;

// Where the sounds of a bus go: the index of the bus it sends to, or none for Master. A bus sends only to a bus before it,
// which keeps the sounds from going round.
[[nodiscard]] DEVEX_API std::optional<std::size_t> audioBusTarget(std::span<const AudioBus> buses, std::size_t bus) noexcept;
// Whether a bus is heard, with the solos of the others: a bus not solo is silent while another is, unless that one goes
// through it.
[[nodiscard]] DEVEX_API bool audioBusAudible(std::span<const AudioBus> buses, std::size_t bus) noexcept;

} // namespace devex::asset
