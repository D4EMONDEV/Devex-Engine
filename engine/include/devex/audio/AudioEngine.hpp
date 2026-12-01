#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/Project.hpp>
#include <devex/audio/Clip.hpp>
#include <devex/core/Error.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

// Sound, played with miniaudio: one engine per application mixes every sound into the output
// device, through the buses of the project (Effects, Music, Voice...), as Godot's: each with its volume
// and its effects, sending on to another bus or to Master. Code calls the buses groups, as older Devex did.
namespace devex::audio {

class DEVEX_API AudioEngine
{
public:
    struct DEVEX_API Config
    {
        // Without a device, the engine mixes only when read() asks, as tests do.
        bool device = true;
        std::uint32_t sampleRate = 48000;
        std::uint32_t channels = 2;
        // The frames the device is given at a time, 0 for those of the system: more lets a slow frame pass without the
        // sound running dry, at the cost of its delay.
        std::uint32_t periodFrames = 0;
    };

    // Falls back to an engine without a device, with a warning, when the system has no sound output.
    [[nodiscard]] static core::Result<std::unique_ptr<AudioEngine>> create(Config config);

    ~AudioEngine();

    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    [[nodiscard]] bool hasDevice() const noexcept;
    [[nodiscard]] std::uint32_t sampleRate() const noexcept;
    [[nodiscard]] std::uint32_t channels() const noexcept;

    // Takes the buses, effects and volumes of a project. A sound keeps its bus by index.
    void configure(const asset::AudioSettings& settings);
    // The buses as they mix now, with what code changed.
    [[nodiscard]] const asset::AudioSettings& settings() const noexcept;
    // Silences a bus, or lets it be heard again; Master is masterBus.
    static constexpr std::uint32_t masterBus = ~std::uint32_t{0};
    void setBusMute(std::uint32_t bus, bool mute);
    [[nodiscard]] bool busMute(std::uint32_t bus) const noexcept;
    // Turns an effect of a bus on or off, by its place in the chain.
    void setBusEffectEnabled(std::uint32_t bus, std::size_t effect, bool enabled);
    [[nodiscard]] bool busEffectEnabled(std::uint32_t bus, std::size_t effect) const noexcept;
    // The group of that name, "Master" excluded.
    [[nodiscard]] std::optional<std::uint32_t> findGroup(std::string_view name) const noexcept;
    void setGroupVolume(std::uint32_t group, float volume);
    [[nodiscard]] float groupVolume(std::uint32_t group) const noexcept;
    void setMasterVolume(float volume);
    [[nodiscard]] float masterVolume() const noexcept;
    // The volumes the player chose in the settings of the game, which multiply those the project
    // and the game code set: a game may lower its music during a dialogue without losing them.
    // One for all of them, and one for each group.
    void setPlayerMasterVolume(float volume);
    [[nodiscard]] float playerMasterVolume() const noexcept;
    void setPlayerGroupVolume(std::uint32_t group, float volume);
    [[nodiscard]] float playerGroupVolume(std::uint32_t group) const noexcept;

    // Mixes the next frames into interleaved samples, frames times channels, for an engine without
    // a device.
    void read(std::span<float> samples);

    // The clip the editor previews, straight into the master volume, outside any game.
    void preview(std::shared_ptr<const Clip> clip);
    void stopPreview();
    [[nodiscard]] bool isPreviewing() const;
    // Seconds into the previewed clip.
    [[nodiscard]] double previewSeconds() const;

    // The engine of miniaudio, for the audio module.
    [[nodiscard]] void* handle() noexcept;
    // The node of a group of miniaudio, for the audio module; the first group for an unknown index.
    [[nodiscard]] void* groupHandle(std::uint32_t group) noexcept;

private:
    struct Implementation;

    explicit AudioEngine(std::unique_ptr<Implementation> implementation) noexcept;

    std::unique_ptr<Implementation> m_implementation;
};

} // namespace devex::audio
