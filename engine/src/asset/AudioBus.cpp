#include <devex/asset/AudioBus.hpp>

#include <algorithm>
#include <cmath>

namespace devex::asset {

namespace {

using Parameter = AudioEffectParameter;

constexpr std::array amplify{Parameter{"volume_db", "Volume", 0.0f, -80.0f, 24.0f, "{} dB", 1}};
// The filters cut around a frequency, as sharply as their resonance says: 0.5 is the gentlest that does not ring.
constexpr std::array filter{Parameter{"cutoff_hz", "Cutoff", 2000.0f, 10.0f, 20000.0f, "{} Hz", 0},
                            Parameter{"resonance", "Resonance", 0.5f, 0.0f, 1.0f, "", 2}};
constexpr std::array shelf{Parameter{"cutoff_hz", "Cutoff", 2000.0f, 10.0f, 20000.0f, "{} Hz", 0},
                           Parameter{"resonance", "Resonance", 0.5f, 0.0f, 1.0f, "", 2},
                           Parameter{"gain_db", "Gain", -6.0f, -24.0f, 24.0f, "{} dB", 1}};
constexpr std::array eq{Parameter{"band_32_hz", "32 Hz", 0.0f, -60.0f, 24.0f, "{} dB", 1},
                        Parameter{"band_100_hz", "100 Hz", 0.0f, -60.0f, 24.0f, "{} dB", 1},
                        Parameter{"band_320_hz", "320 Hz", 0.0f, -60.0f, 24.0f, "{} dB", 1},
                        Parameter{"band_1000_hz", "1000 Hz", 0.0f, -60.0f, 24.0f, "{} dB", 1},
                        Parameter{"band_3200_hz", "3200 Hz", 0.0f, -60.0f, 24.0f, "{} dB", 1},
                        Parameter{"band_10000_hz", "10000 Hz", 0.0f, -60.0f, 24.0f, "{} dB", 1}};
constexpr std::array delay{Parameter{"delay_ms", "Delay", 250.0f, 1.0f, 2000.0f, "{} ms", 0},
                           Parameter{"feedback", "Feedback", 0.4f, 0.0f, 0.95f, "", 2},
                           Parameter{"dry", "Dry", 1.0f, 0.0f, 1.0f, "", 2},
                           Parameter{"wet", "Wet", 0.5f, 0.0f, 1.0f, "", 2}};
constexpr std::array reverb{Parameter{"room_size", "Room Size", 0.8f, 0.0f, 1.0f, "", 2},
                            Parameter{"damping", "Damping", 0.5f, 0.0f, 1.0f, "", 2},
                            Parameter{"spread", "Spread", 1.0f, 0.0f, 1.0f, "", 2},
                            Parameter{"predelay_ms", "Predelay", 150.0f, 0.0f, 500.0f, "{} ms", 0},
                            Parameter{"dry", "Dry", 1.0f, 0.0f, 1.0f, "", 2},
                            Parameter{"wet", "Wet", 0.5f, 0.0f, 1.0f, "", 2}};
constexpr std::array compressor{Parameter{"threshold_db", "Threshold", 0.0f, -60.0f, 0.0f, "{} dB", 1},
                                Parameter{"ratio", "Ratio", 4.0f, 1.0f, 48.0f, "", 1},
                                Parameter{"gain_db", "Gain", 0.0f, -20.0f, 20.0f, "{} dB", 1},
                                Parameter{"attack_ms", "Attack", 0.02f, 0.01f, 20.0f, "{} ms", 2},
                                Parameter{"release_ms", "Release", 250.0f, 20.0f, 2000.0f, "{} ms", 0},
                                Parameter{"mix", "Mix", 1.0f, 0.0f, 1.0f, "", 2}};
constexpr std::array limiter{Parameter{"pre_gain_db", "Pre Gain", 0.0f, -24.0f, 24.0f, "{} dB", 1},
                             Parameter{"ceiling_db", "Ceiling", -0.3f, -24.0f, 0.0f, "{} dB", 1},
                             Parameter{"release_ms", "Release", 100.0f, 1.0f, 1000.0f, "{} ms", 0}};
// 0 clips, 1 rounds the peaks, 2 keeps fewer steps of loudness, 3 overdrives.
constexpr std::array distortion{Parameter{"mode", "Mode", 0.0f, 0.0f, 3.0f, "", 0},
                                Parameter{"drive", "Drive", 0.0f, 0.0f, 1.0f, "", 2},
                                Parameter{"pre_gain_db", "Pre Gain", 0.0f, -60.0f, 60.0f, "{} dB", 1},
                                Parameter{"post_gain_db", "Post Gain", 0.0f, -80.0f, 24.0f, "{} dB", 1}};
constexpr std::array panner{Parameter{"pan", "Pan", 0.0f, -1.0f, 1.0f, "", 2}};

struct KindInfo
{
    std::string_view name;
    std::string_view label;
    std::span<const Parameter> parameters;
};

constexpr std::array<KindInfo, audioEffectKindCount> kinds{{
    {"amplify", "Amplify", amplify},
    {"low_pass_filter", "Low Pass Filter", filter},
    {"high_pass_filter", "High Pass Filter", filter},
    {"band_pass_filter", "Band Pass Filter", filter},
    {"notch_filter", "Notch Filter", filter},
    {"low_shelf_filter", "Low Shelf Filter", shelf},
    {"high_shelf_filter", "High Shelf Filter", shelf},
    {"eq", "EQ", eq},
    {"delay", "Delay", delay},
    {"reverb", "Reverb", reverb},
    {"compressor", "Compressor", compressor},
    {"limiter", "Limiter", limiter},
    {"distortion", "Distortion", distortion},
    {"panner", "Panner", panner},
}};

[[nodiscard]] const KindInfo& infoOf(AudioEffectKind kind) noexcept
{
    const auto index = static_cast<std::size_t>(kind);
    return kinds[index < kinds.size() ? index : 0];
}

} // namespace

std::span<const AudioEffectParameter> audioEffectParameters(AudioEffectKind kind) noexcept
{
    return infoOf(kind).parameters;
}

std::string_view audioEffectName(AudioEffectKind kind) noexcept
{
    return infoOf(kind).name;
}

std::string_view audioEffectLabel(AudioEffectKind kind) noexcept
{
    return infoOf(kind).label;
}

std::optional<AudioEffectKind> audioEffectFromName(std::string_view name) noexcept
{
    for (std::size_t index = 0; index < kinds.size(); ++index)
    {
        if (kinds[index].name == name)
        {
            return static_cast<AudioEffectKind>(index);
        }
    }
    return std::nullopt;
}

AudioEffect makeAudioEffect(AudioEffectKind kind) noexcept
{
    AudioEffect effect{.kind = kind};
    const std::span<const AudioEffectParameter> parameters = audioEffectParameters(kind);
    for (std::size_t index = 0; index < parameters.size() && index < effect.values.size(); ++index)
    {
        effect.values[index] = parameters[index].defaultValue;
    }
    return effect;
}

bool setAudioEffectValue(AudioEffect& effect, std::string_view name, float value) noexcept
{
    const std::span<const AudioEffectParameter> parameters = audioEffectParameters(effect.kind);
    for (std::size_t index = 0; index < parameters.size() && index < effect.values.size(); ++index)
    {
        if (parameters[index].name == name)
        {
            effect.values[index] = std::isfinite(value) ? std::clamp(value, parameters[index].minimum, parameters[index].maximum)
                                                        : parameters[index].defaultValue;
            return true;
        }
    }
    return false;
}

std::optional<std::size_t> audioBusTarget(std::span<const AudioBus> buses, std::size_t bus) noexcept
{
    if (bus >= buses.size() || buses[bus].send.empty())
    {
        return std::nullopt;
    }
    for (std::size_t other = 0; other < bus; ++other)
    {
        if (buses[other].name == buses[bus].send)
        {
            return other;
        }
    }
    return std::nullopt;
}

bool audioBusAudible(std::span<const AudioBus> buses, std::size_t bus) noexcept
{
    if (bus >= buses.size() || buses[bus].mute)
    {
        return false;
    }
    const bool anySolo = std::ranges::any_of(buses, [](const AudioBus& each) { return !each.name.empty() && each.solo; });
    if (!anySolo || buses[bus].solo)
    {
        return true;
    }
    // Heard when a solo bus sends its sounds through it.
    for (std::size_t other = 0; other < buses.size(); ++other)
    {
        if (buses[other].name.empty() || !buses[other].solo)
        {
            continue;
        }
        for (std::optional<std::size_t> step = audioBusTarget(buses, other); step; step = audioBusTarget(buses, *step))
        {
            if (*step == bus)
            {
                return true;
            }
        }
    }
    return false;
}

} // namespace devex::asset
