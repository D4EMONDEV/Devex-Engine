#include "Effects.hpp"
#include "Voice.hpp"

#include <devex/audio/AudioEngine.hpp>
#include <devex/core/Log.hpp>

#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace devex::audio {

namespace {

// A bus of the mixer: the group its sounds play in, which holds its volume, and its effects, kept as long as their kinds
// stay the same so that their tails go on.
struct BusNodes
{
    std::unique_ptr<ma_sound_group> group;
    std::vector<std::unique_ptr<detail::EffectNode>> effects;
};

} // namespace

struct AudioEngine::Implementation
{
    ma_engine engine{};
    bool initialized = false;
    bool device = false;
    // Every bus goes into Master, whose effects lead to the speakers.
    std::unique_ptr<ma_sound_group> master;
    std::vector<std::unique_ptr<detail::EffectNode>> masterEffects;
    // Made as sounds or the project ask for them, at stable addresses, so that sounds can always play in them.
    std::vector<BusNodes> buses;
    asset::AudioSettings settings;
    // The volumes of the game, and those of the player that multiply them.
    std::array<float, asset::audioBusLimit> volumes = [] {
        std::array<float, asset::audioBusLimit> all{};
        all.fill(1.0f);
        return all;
    }();
    std::array<float, asset::audioBusLimit> playerVolumes = volumes;
    float masterVolume = 1.0f;
    float playerMasterVolume = 1.0f;
    std::unique_ptr<detail::Voice> preview;

    ~Implementation()
    {
        preview.reset();
        // The effects first, while the groups they follow still exist.
        masterEffects.clear();
        for (BusNodes& bus : buses)
        {
            bus.effects.clear();
            if (bus.group != nullptr)
            {
                ma_sound_group_uninit(bus.group.get());
            }
        }
        if (master != nullptr)
        {
            ma_sound_group_uninit(master.get());
        }
        if (initialized)
        {
            ma_engine_uninit(&engine);
        }
    }

    [[nodiscard]] static ma_node* nodeOf(ma_sound_group* group) noexcept
    {
        return reinterpret_cast<ma_node*>(group);
    }

    // The bus of that number, made when it is not yet.
    [[nodiscard]] BusNodes* bus(std::uint32_t index)
    {
        if (index >= asset::audioBusLimit)
        {
            return nullptr;
        }
        while (buses.size() <= index)
        {
            BusNodes made;
            made.group = std::make_unique<ma_sound_group>();
            if (ma_sound_group_init(&engine, 0, master.get(), made.group.get()) != MA_SUCCESS)
            {
                return nullptr;
            }
            buses.push_back(std::move(made));
            wire();
        }
        return &buses[index];
    }

    // The effects of a chain as the settings list them: made again only when their kinds change.
    void makeEffects(std::vector<std::unique_ptr<detail::EffectNode>>& made, const std::vector<asset::AudioEffect>& wanted)
    {
        const bool same = made.size() == wanted.size() &&
                          std::ranges::equal(made, wanted, {}, &detail::EffectNode::kind, &asset::AudioEffect::kind);
        if (!same)
        {
            made.clear();
            for (const asset::AudioEffect& effect : wanted)
            {
                std::unique_ptr<detail::EffectNode> node = detail::EffectNode::create(engine, effect.kind);
                if (node == nullptr)
                {
                    DEVEX_LOG_WARNING("Cannot make the {} effect of the mixer", asset::audioEffectName(effect.kind));
                    made.clear();
                    return;
                }
                made.push_back(std::move(node));
            }
        }
        for (std::size_t index = 0; index < made.size(); ++index)
        {
            made[index]->setValues(wanted[index].values);
        }
    }

    // A group, then the effects that are on, then where the sounds go on to.
    static void chain(ma_node* from, std::vector<std::unique_ptr<detail::EffectNode>>& effects,
                      const std::vector<asset::AudioEffect>& wanted, bool bypass, ma_node* to)
    {
        for (std::size_t index = 0; index < effects.size(); ++index)
        {
            ma_node_detach_output_bus(effects[index]->node(), 0);
            if (!bypass && index < wanted.size() && wanted[index].enabled)
            {
                ma_node_attach_output_bus(from, 0, effects[index]->node(), 0);
                from = effects[index]->node();
            }
        }
        ma_node_attach_output_bus(from, 0, to, 0);
    }

    // Where every bus sends its sounds, through its effects.
    void wire()
    {
        if (master == nullptr)
        {
            return;
        }
        chain(nodeOf(master.get()), masterEffects, settings.masterEffects, false, ma_engine_get_endpoint(&engine));
        // Without an effect on, the buses go straight to the speakers: every node a sound passes holds a few frames back.
        const bool masterEffectsOn = std::ranges::any_of(settings.masterEffects, &asset::AudioEffect::enabled) && !masterEffects.empty();
        ma_node* const toMaster = masterEffectsOn ? nodeOf(master.get()) : ma_engine_get_endpoint(&engine);
        static const std::vector<asset::AudioEffect> none;
        for (std::size_t index = 0; index < buses.size(); ++index)
        {
            const bool known = index < settings.buses.size();
            const std::optional<std::size_t> target = known ? asset::audioBusTarget(settings.buses, index) : std::nullopt;
            ma_node* const to = target && *target < buses.size() ? nodeOf(buses[*target].group.get()) : toMaster;
            chain(nodeOf(buses[index].group.get()), buses[index].effects, known ? settings.buses[index].effects : none,
                  known && settings.buses[index].bypassEffects, to);
        }
        applyVolumes();
    }

    // The volume of each bus: the game's times the player's, nothing while it is muted or another is solo.
    void applyVolumes()
    {
        for (std::size_t index = 0; index < buses.size(); ++index)
        {
            const bool audible = index >= settings.buses.size() || asset::audioBusAudible(settings.buses, index);
            ma_sound_group_set_volume(buses[index].group.get(), audible ? volumes[index] * playerVolumes[index] : 0.0f);
        }
        ma_engine_set_volume(&engine, masterVolume * playerMasterVolume);
    }
};

AudioEngine::AudioEngine(std::unique_ptr<Implementation> implementation) noexcept
    : m_implementation(std::move(implementation))
{
}

AudioEngine::~AudioEngine() = default;

core::Result<std::unique_ptr<AudioEngine>> AudioEngine::create(Config config)
{
    auto implementation = std::make_unique<Implementation>();
    ma_engine_config engineConfig = ma_engine_config_init();
    engineConfig.periodSizeInFrames = config.periodFrames;
    if (config.device)
    {
        if (ma_engine_init(&engineConfig, &implementation->engine) == MA_SUCCESS)
        {
            implementation->device = true;
        }
        else
        {
            DEVEX_LOG_WARNING("No sound output could be opened: the game plays without sound");
        }
    }
    if (!implementation->device)
    {
        // Without a device, the format of the mix has to be given.
        engineConfig.noDevice = MA_TRUE;
        engineConfig.channels = std::max(config.channels, 1u);
        engineConfig.sampleRate = std::max(config.sampleRate, 8000u);
        if (ma_engine_init(&engineConfig, &implementation->engine) != MA_SUCCESS)
        {
            return core::makeError(core::ErrorCode::Platform, "cannot start the audio mixer");
        }
    }
    implementation->initialized = true;
    implementation->master = std::make_unique<ma_sound_group>();
    if (ma_sound_group_init(&implementation->engine, 0, nullptr, implementation->master.get()) != MA_SUCCESS)
    {
        implementation->master.reset();
        return core::makeError(core::ErrorCode::Platform, "cannot create the master bus of the mixer");
    }
    std::unique_ptr<AudioEngine> engine(new AudioEngine(std::move(implementation)));
    engine->configure({});
    if (engine->hasDevice())
    {
        DEVEX_LOG_DEBUG("Audio output: {} channels at {} Hz", engine->channels(), engine->sampleRate());
    }
    return engine;
}

bool AudioEngine::hasDevice() const noexcept
{
    return m_implementation->device;
}

std::uint32_t AudioEngine::sampleRate() const noexcept
{
    return ma_engine_get_sample_rate(&m_implementation->engine);
}

std::uint32_t AudioEngine::channels() const noexcept
{
    return ma_engine_get_channels(&m_implementation->engine);
}

void AudioEngine::configure(const asset::AudioSettings& settings)
{
    Implementation& state = *m_implementation;
    state.settings = settings;
    if (state.settings.buses.size() > asset::audioBusLimit)
    {
        state.settings.buses.resize(asset::audioBusLimit);
    }
    state.masterVolume = std::max(settings.masterVolume, 0.0f);
    state.makeEffects(state.masterEffects, state.settings.masterEffects);
    for (std::uint32_t index = 0; index < state.settings.buses.size(); ++index)
    {
        state.volumes[index] = std::max(state.settings.buses[index].volume, 0.0f);
        if (BusNodes* const bus = state.bus(index))
        {
            state.makeEffects(bus->effects, state.settings.buses[index].effects);
        }
    }
    state.wire();
}

const asset::AudioSettings& AudioEngine::settings() const noexcept
{
    return m_implementation->settings;
}

std::optional<std::uint32_t> AudioEngine::findGroup(std::string_view name) const noexcept
{
    const std::vector<asset::AudioBus>& buses = m_implementation->settings.buses;
    for (std::size_t index = 0; index < buses.size(); ++index)
    {
        if (!name.empty() && buses[index].name == name)
        {
            return static_cast<std::uint32_t>(index);
        }
    }
    return std::nullopt;
}

void AudioEngine::setGroupVolume(std::uint32_t group, float volume)
{
    if (group < asset::audioBusLimit)
    {
        m_implementation->volumes[group] = std::max(volume, 0.0f);
        m_implementation->applyVolumes();
    }
}

float AudioEngine::groupVolume(std::uint32_t group) const noexcept
{
    return group < asset::audioBusLimit ? m_implementation->volumes[group] : 0.0f;
}

void AudioEngine::setMasterVolume(float volume)
{
    m_implementation->masterVolume = std::max(volume, 0.0f);
    m_implementation->applyVolumes();
}

float AudioEngine::masterVolume() const noexcept
{
    return m_implementation->masterVolume;
}

void AudioEngine::setPlayerMasterVolume(float volume)
{
    m_implementation->playerMasterVolume = std::max(volume, 0.0f);
    m_implementation->applyVolumes();
}

float AudioEngine::playerMasterVolume() const noexcept
{
    return m_implementation->playerMasterVolume;
}

void AudioEngine::setPlayerGroupVolume(std::uint32_t group, float volume)
{
    if (group < asset::audioBusLimit)
    {
        m_implementation->playerVolumes[group] = std::max(volume, 0.0f);
        m_implementation->applyVolumes();
    }
}

float AudioEngine::playerGroupVolume(std::uint32_t group) const noexcept
{
    return group < asset::audioBusLimit ? m_implementation->playerVolumes[group] : 0.0f;
}

void AudioEngine::setBusMute(std::uint32_t bus, bool mute)
{
    Implementation& state = *m_implementation;
    if (bus < state.settings.buses.size())
    {
        state.settings.buses[bus].mute = mute;
        state.applyVolumes();
    }
}

bool AudioEngine::busMute(std::uint32_t bus) const noexcept
{
    const std::vector<asset::AudioBus>& buses = m_implementation->settings.buses;
    return bus < buses.size() && buses[bus].mute;
}

void AudioEngine::setBusEffectEnabled(std::uint32_t bus, std::size_t effect, bool enabled)
{
    Implementation& state = *m_implementation;
    std::vector<asset::AudioEffect>* const effects = bus == masterBus             ? &state.settings.masterEffects
                                                     : bus < state.settings.buses.size() ? &state.settings.buses[bus].effects
                                                                                          : nullptr;
    if (effects != nullptr && effect < effects->size() && (*effects)[effect].enabled != enabled)
    {
        (*effects)[effect].enabled = enabled;
        state.wire();
    }
}

bool AudioEngine::busEffectEnabled(std::uint32_t bus, std::size_t effect) const noexcept
{
    const asset::AudioSettings& settings = m_implementation->settings;
    const std::vector<asset::AudioEffect>* const effects = bus == masterBus             ? &settings.masterEffects
                                                           : bus < settings.buses.size() ? &settings.buses[bus].effects
                                                                                         : nullptr;
    return effects != nullptr && effect < effects->size() && (*effects)[effect].enabled;
}

void AudioEngine::read(std::span<float> samples)
{
    const ma_uint32 channelCount = channels();
    if (m_implementation->device || channelCount == 0)
    {
        return;
    }
    ma_uint64 read = 0;
    ma_engine_read_pcm_frames(&m_implementation->engine, samples.data(), samples.size() / channelCount, &read);
    std::fill(samples.begin() + static_cast<std::ptrdiff_t>(read * channelCount), samples.end(), 0.0f);
}

void AudioEngine::preview(std::shared_ptr<const Clip> clip)
{
    stopPreview();
    if (clip == nullptr)
    {
        return;
    }
    core::Result<std::unique_ptr<detail::Voice>> voice = detail::Voice::create(m_implementation->engine, std::move(clip), nullptr);
    if (!voice)
    {
        DEVEX_LOG_WARNING("Cannot preview the clip: {}", voice.error());
        return;
    }
    m_implementation->preview = std::move(*voice);
    ma_sound_set_spatialization_enabled(&m_implementation->preview->sound(), MA_FALSE);
    ma_sound_start(&m_implementation->preview->sound());
}

void AudioEngine::stopPreview()
{
    m_implementation->preview.reset();
}

bool AudioEngine::isPreviewing() const
{
    return m_implementation->preview != nullptr && ma_sound_is_playing(&m_implementation->preview->sound()) &&
           !ma_sound_at_end(&m_implementation->preview->sound());
}

double AudioEngine::previewSeconds() const
{
    if (m_implementation->preview == nullptr)
    {
        return 0.0;
    }
    float seconds = 0.0f;
    ma_sound_get_cursor_in_seconds(&m_implementation->preview->sound(), &seconds);
    return seconds;
}

void* AudioEngine::handle() noexcept
{
    return &m_implementation->engine;
}

void* AudioEngine::groupHandle(std::uint32_t group) noexcept
{
    BusNodes* const bus = m_implementation->bus(group < asset::audioBusLimit ? group : 0);
    return bus != nullptr ? bus->group.get() : nullptr;
}

} // namespace devex::audio
