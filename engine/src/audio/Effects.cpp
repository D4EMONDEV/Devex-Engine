#include "Effects.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>
#include <vector>

namespace devex::audio::detail {

namespace {

constexpr std::uint32_t maxChannels = 8;

[[nodiscard]] float linearFromDecibels(float decibels) noexcept
{
    return std::pow(10.0f, decibels / 20.0f);
}

// A filter of two poles and two zeros, from the cookbook of Robert Bristow-Johnson, one state for each channel.
struct Biquad
{
    enum class Shape : std::uint8_t
    {
        LowPass,
        HighPass,
        BandPass,
        Notch,
        Peak,
        LowShelf,
        HighShelf,
    };

    float b0 = 1.0f;
    float b1 = 0.0f;
    float b2 = 0.0f;
    float a1 = 0.0f;
    float a2 = 0.0f;
    std::array<std::array<float, 2>, maxChannels> state{};

    void design(Shape shape, float frequency, float q, float gainDecibels, float sampleRate) noexcept
    {
        const float nyquist = sampleRate * 0.49f;
        const float omega = 2.0f * std::numbers::pi_v<float> * std::clamp(frequency, 5.0f, nyquist) / sampleRate;
        const float cosine = std::cos(omega);
        const float alpha = std::sin(omega) / (2.0f * std::max(q, 0.05f));
        const float amplitude = std::pow(10.0f, gainDecibels / 40.0f);
        const float root = 2.0f * std::sqrt(amplitude) * alpha;
        float c0 = 1.0f;
        float c1 = 0.0f;
        float c2 = 0.0f;
        float d0 = 1.0f + alpha;
        float d1 = -2.0f * cosine;
        float d2 = 1.0f - alpha;
        switch (shape)
        {
        case Shape::LowPass:
            c0 = (1.0f - cosine) * 0.5f;
            c1 = 1.0f - cosine;
            c2 = c0;
            break;
        case Shape::HighPass:
            c0 = (1.0f + cosine) * 0.5f;
            c1 = -(1.0f + cosine);
            c2 = c0;
            break;
        case Shape::BandPass:
            c0 = alpha;
            c2 = -alpha;
            break;
        case Shape::Notch:
            c0 = 1.0f;
            c1 = -2.0f * cosine;
            c2 = 1.0f;
            break;
        case Shape::Peak:
            c0 = 1.0f + alpha * amplitude;
            c1 = -2.0f * cosine;
            c2 = 1.0f - alpha * amplitude;
            d0 = 1.0f + alpha / amplitude;
            d2 = 1.0f - alpha / amplitude;
            break;
        case Shape::LowShelf:
            c0 = amplitude * ((amplitude + 1.0f) - (amplitude - 1.0f) * cosine + root);
            c1 = 2.0f * amplitude * ((amplitude - 1.0f) - (amplitude + 1.0f) * cosine);
            c2 = amplitude * ((amplitude + 1.0f) - (amplitude - 1.0f) * cosine - root);
            d0 = (amplitude + 1.0f) + (amplitude - 1.0f) * cosine + root;
            d1 = -2.0f * ((amplitude - 1.0f) + (amplitude + 1.0f) * cosine);
            d2 = (amplitude + 1.0f) + (amplitude - 1.0f) * cosine - root;
            break;
        case Shape::HighShelf:
            c0 = amplitude * ((amplitude + 1.0f) + (amplitude - 1.0f) * cosine + root);
            c1 = -2.0f * amplitude * ((amplitude - 1.0f) + (amplitude + 1.0f) * cosine);
            c2 = amplitude * ((amplitude + 1.0f) + (amplitude - 1.0f) * cosine - root);
            d0 = (amplitude + 1.0f) - (amplitude - 1.0f) * cosine + root;
            d1 = 2.0f * ((amplitude - 1.0f) - (amplitude + 1.0f) * cosine);
            d2 = (amplitude + 1.0f) - (amplitude - 1.0f) * cosine - root;
            break;
        }
        b0 = c0 / d0;
        b1 = c1 / d0;
        b2 = c2 / d0;
        a1 = d1 / d0;
        a2 = d2 / d0;
    }

    [[nodiscard]] float run(float input, std::uint32_t channel) noexcept
    {
        std::array<float, 2>& memory = state[channel];
        const float output = b0 * input + memory[0];
        memory[0] = b1 * input - a1 * output + memory[1];
        memory[1] = b2 * input - a2 * output;
        return output;
    }
};

// Whether the values changed since a block, which says when to compute again what they give.
class Remembered
{
public:
    [[nodiscard]] bool changed(const std::array<float, asset::audioEffectValueCount>& values) noexcept
    {
        if (m_known && values == m_values)
        {
            return false;
        }
        m_known = true;
        m_values = values;
        return true;
    }

private:
    bool m_known = false;
    std::array<float, asset::audioEffectValueCount> m_values{};
};

class Amplify final : public EffectProcessor
{
public:
    explicit Amplify(std::uint32_t channels) : m_channels(channels) {}

    void process(float* samples, std::uint32_t frames, const std::array<float, asset::audioEffectValueCount>& values) noexcept override
    {
        const float gain = linearFromDecibels(values[0]);
        for (std::uint32_t index = 0; index < frames * m_channels; ++index)
        {
            samples[index] *= gain;
        }
    }

private:
    std::uint32_t m_channels;
};

class Filter final : public EffectProcessor
{
public:
    Filter(Biquad::Shape shape, std::uint32_t sampleRate, std::uint32_t channels)
        : m_shape(shape), m_sampleRate(static_cast<float>(sampleRate)), m_channels(std::min(channels, maxChannels))
    {
    }

    void process(float* samples, std::uint32_t frames, const std::array<float, asset::audioEffectValueCount>& values) noexcept override
    {
        if (m_remembered.changed(values))
        {
            // The gentlest filter that does not ring at a resonance of 0.5.
            const float q = std::max(0.1f, values[1] * std::numbers::sqrt2_v<float>);
            m_filter.design(m_shape, values[0], q, values[2], m_sampleRate);
        }
        for (std::uint32_t frame = 0; frame < frames; ++frame)
        {
            for (std::uint32_t channel = 0; channel < m_channels; ++channel)
            {
                float& sample = samples[frame * m_channels + channel];
                sample = m_filter.run(sample, channel);
            }
        }
    }

private:
    Biquad::Shape m_shape;
    float m_sampleRate;
    std::uint32_t m_channels;
    Biquad m_filter;
    Remembered m_remembered;
};

class Equalizer final : public EffectProcessor
{
public:
    Equalizer(std::uint32_t sampleRate, std::uint32_t channels)
        : m_sampleRate(static_cast<float>(sampleRate)), m_channels(std::min(channels, maxChannels))
    {
    }

    void process(float* samples, std::uint32_t frames, const std::array<float, asset::audioEffectValueCount>& values) noexcept override
    {
        constexpr std::array<float, 6> frequencies{32.0f, 100.0f, 320.0f, 1000.0f, 3200.0f, 10000.0f};
        if (m_remembered.changed(values))
        {
            for (std::size_t band = 0; band < m_bands.size(); ++band)
            {
                m_active[band] = std::abs(values[band]) > 0.01f;
                m_bands[band].design(Biquad::Shape::Peak, frequencies[band], 1.0f, values[band], m_sampleRate);
            }
        }
        for (std::size_t band = 0; band < m_bands.size(); ++band)
        {
            if (!m_active[band])
            {
                continue;
            }
            for (std::uint32_t frame = 0; frame < frames; ++frame)
            {
                for (std::uint32_t channel = 0; channel < m_channels; ++channel)
                {
                    float& sample = samples[frame * m_channels + channel];
                    sample = m_bands[band].run(sample, channel);
                }
            }
        }
    }

private:
    float m_sampleRate;
    std::uint32_t m_channels;
    std::array<Biquad, 6> m_bands;
    std::array<bool, 6> m_active{};
    Remembered m_remembered;
};

class Delay final : public EffectProcessor
{
public:
    Delay(std::uint32_t sampleRate, std::uint32_t channels)
        : m_sampleRate(static_cast<float>(sampleRate)), m_channels(channels),
          m_length(static_cast<std::size_t>(sampleRate) * 2 + 1), m_buffer(m_length * channels, 0.0f)
    {
    }

    void process(float* samples, std::uint32_t frames, const std::array<float, asset::audioEffectValueCount>& values) noexcept override
    {
        const auto delay = std::clamp<std::size_t>(static_cast<std::size_t>(values[0] * m_sampleRate / 1000.0f), 1, m_length - 1);
        const float feedback = std::clamp(values[1], 0.0f, 0.95f);
        for (std::uint32_t frame = 0; frame < frames; ++frame)
        {
            const std::size_t read = (m_position + m_length - delay) % m_length;
            for (std::uint32_t channel = 0; channel < m_channels; ++channel)
            {
                float& sample = samples[frame * m_channels + channel];
                const float delayed = m_buffer[read * m_channels + channel];
                m_buffer[m_position * m_channels + channel] = sample + delayed * feedback;
                sample = sample * values[2] + delayed * values[3];
            }
            m_position = (m_position + 1) % m_length;
        }
    }

private:
    float m_sampleRate;
    std::uint32_t m_channels;
    std::size_t m_length;
    std::vector<float> m_buffer;
    std::size_t m_position = 0;
};

// Freeverb, by Jezar at Dreampoint: eight combs and four all-passes for each side, the right side a little longer.
class Reverb final : public EffectProcessor
{
public:
    Reverb(std::uint32_t sampleRate, std::uint32_t channels) : m_sampleRate(static_cast<float>(sampleRate)), m_channels(channels)
    {
        constexpr std::array<int, 8> combs{1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
        constexpr std::array<int, 4> allPasses{556, 441, 341, 225};
        constexpr int spread = 23;
        const float scale = m_sampleRate / 44100.0f;
        const auto scaled = [scale](int length) { return std::max<std::size_t>(1, static_cast<std::size_t>(static_cast<float>(length) * scale)); };
        for (std::size_t side = 0; side < 2; ++side)
        {
            for (std::size_t index = 0; index < combs.size(); ++index)
            {
                m_combs[side][index].buffer.assign(scaled(combs[index] + (side == 1 ? spread : 0)), 0.0f);
            }
            for (std::size_t index = 0; index < allPasses.size(); ++index)
            {
                m_allPasses[side][index].buffer.assign(scaled(allPasses[index] + (side == 1 ? spread : 0)), 0.0f);
            }
        }
        m_predelay.assign(static_cast<std::size_t>(m_sampleRate * 0.5f) + 1, 0.0f);
    }

    void process(float* samples, std::uint32_t frames, const std::array<float, asset::audioEffectValueCount>& values) noexcept override
    {
        const float feedback = std::clamp(values[0], 0.0f, 1.0f) * 0.28f + 0.7f;
        const float damping = std::clamp(values[1], 0.0f, 1.0f) * 0.4f;
        const float width = std::clamp(values[2], 0.0f, 1.0f);
        const auto predelay =
            std::min(static_cast<std::size_t>(values[3] * m_sampleRate / 1000.0f), m_predelay.size() - 1);
        const float dry = values[4];
        const float wet = values[5] * 3.0f;
        const float wetSame = wet * (width * 0.5f + 0.5f);
        const float wetOther = wet * ((1.0f - width) * 0.5f);
        const bool stereo = m_channels >= 2;
        for (std::uint32_t frame = 0; frame < frames; ++frame)
        {
            float* const at = samples + static_cast<std::size_t>(frame) * m_channels;
            const float left = at[0];
            const float right = stereo ? at[1] : left;
            // Both sides heard, a little, and as late as the room is far.
            m_predelay[m_predelayPosition] = (left + right) * 0.015f;
            const float input = m_predelay[(m_predelayPosition + m_predelay.size() - predelay) % m_predelay.size()];
            m_predelayPosition = (m_predelayPosition + 1) % m_predelay.size();
            std::array<float, 2> out{};
            for (std::size_t side = 0; side < 2; ++side)
            {
                for (Comb& comb : m_combs[side])
                {
                    out[side] += comb.run(input, feedback, damping);
                }
                for (AllPass& pass : m_allPasses[side])
                {
                    out[side] = pass.run(out[side]);
                }
            }
            at[0] = left * dry + out[0] * wetSame + out[1] * wetOther;
            if (stereo)
            {
                at[1] = right * dry + out[1] * wetSame + out[0] * wetOther;
            }
        }
    }

private:
    struct Comb
    {
        std::vector<float> buffer;
        std::size_t position = 0;
        float filtered = 0.0f;

        [[nodiscard]] float run(float input, float feedback, float damping) noexcept
        {
            const float output = buffer[position];
            filtered = output * (1.0f - damping) + filtered * damping;
            buffer[position] = input + filtered * feedback;
            position = (position + 1) % buffer.size();
            return output;
        }
    };

    struct AllPass
    {
        std::vector<float> buffer;
        std::size_t position = 0;

        [[nodiscard]] float run(float input) noexcept
        {
            const float kept = buffer[position];
            buffer[position] = input + kept * 0.5f;
            position = (position + 1) % buffer.size();
            return kept - input;
        }
    };

    float m_sampleRate;
    std::uint32_t m_channels;
    std::array<std::array<Comb, 8>, 2> m_combs;
    std::array<std::array<AllPass, 4>, 2> m_allPasses;
    std::vector<float> m_predelay;
    std::size_t m_predelayPosition = 0;
};

// How loud the samples were, rising and falling as fast as an attack and a release say.
[[nodiscard]] float follow(float envelope, float level, float attack, float release) noexcept
{
    const float coefficient = level > envelope ? attack : release;
    return coefficient * envelope + (1.0f - coefficient) * level;
}

[[nodiscard]] float coefficientOf(float milliseconds, float sampleRate) noexcept
{
    return std::exp(-1.0f / std::max(milliseconds * sampleRate / 1000.0f, 1e-3f));
}

class Compressor final : public EffectProcessor
{
public:
    Compressor(std::uint32_t sampleRate, std::uint32_t channels) : m_sampleRate(static_cast<float>(sampleRate)), m_channels(channels) {}

    void process(float* samples, std::uint32_t frames, const std::array<float, asset::audioEffectValueCount>& values) noexcept override
    {
        const float threshold = values[0];
        const float slope = 1.0f - 1.0f / std::max(values[1], 1.0f);
        const float makeup = values[2];
        const float attack = coefficientOf(values[3], m_sampleRate);
        const float release = coefficientOf(values[4], m_sampleRate);
        const float mix = std::clamp(values[5], 0.0f, 1.0f);
        for (std::uint32_t frame = 0; frame < frames; ++frame)
        {
            float* const at = samples + static_cast<std::size_t>(frame) * m_channels;
            float peak = 0.0f;
            for (std::uint32_t channel = 0; channel < m_channels; ++channel)
            {
                peak = std::max(peak, std::abs(at[channel]));
            }
            m_envelope = follow(m_envelope, peak, attack, release);
            const float level = 20.0f * std::log10(std::max(m_envelope, 1e-6f));
            const float over = level - threshold;
            const float gain = linearFromDecibels((over > 0.0f ? -over * slope : 0.0f) + makeup);
            const float applied = mix * gain + (1.0f - mix);
            for (std::uint32_t channel = 0; channel < m_channels; ++channel)
            {
                at[channel] *= applied;
            }
        }
    }

private:
    float m_sampleRate;
    std::uint32_t m_channels;
    float m_envelope = 0.0f;
};

class Limiter final : public EffectProcessor
{
public:
    Limiter(std::uint32_t sampleRate, std::uint32_t channels) : m_sampleRate(static_cast<float>(sampleRate)), m_channels(channels) {}

    void process(float* samples, std::uint32_t frames, const std::array<float, asset::audioEffectValueCount>& values) noexcept override
    {
        const float preGain = linearFromDecibels(values[0]);
        const float ceiling = linearFromDecibels(values[1]);
        const float release = coefficientOf(values[2], m_sampleRate);
        for (std::uint32_t frame = 0; frame < frames; ++frame)
        {
            float* const at = samples + static_cast<std::size_t>(frame) * m_channels;
            float peak = 0.0f;
            for (std::uint32_t channel = 0; channel < m_channels; ++channel)
            {
                peak = std::max(peak, std::abs(at[channel] * preGain));
            }
            // Down at once, up again slowly.
            const float needed = peak > ceiling ? ceiling / peak : 1.0f;
            m_gain = needed < m_gain ? needed : release * m_gain + (1.0f - release) * needed;
            for (std::uint32_t channel = 0; channel < m_channels; ++channel)
            {
                at[channel] = std::clamp(at[channel] * preGain * m_gain, -ceiling, ceiling);
            }
        }
    }

private:
    float m_sampleRate;
    std::uint32_t m_channels;
    float m_gain = 1.0f;
};

class Distortion final : public EffectProcessor
{
public:
    explicit Distortion(std::uint32_t channels) : m_channels(channels) {}

    void process(float* samples, std::uint32_t frames, const std::array<float, asset::audioEffectValueCount>& values) noexcept override
    {
        const int mode = static_cast<int>(std::lround(values[0]));
        const float drive = std::clamp(values[1], 0.0f, 1.0f);
        const float preGain = linearFromDecibels(values[2]);
        const float postGain = linearFromDecibels(values[3]);
        const float push = 1.0f + drive * 29.0f;
        // Fewer steps of loudness the more it is driven: from 16 bits to 2.
        const float step = std::pow(2.0f, -(16.0f - drive * 14.0f - 1.0f));
        for (std::uint32_t index = 0; index < frames * m_channels; ++index)
        {
            const float sample = samples[index] * preGain;
            float shaped = sample;
            switch (mode)
            {
            case 1:
                shaped = std::atan(sample * push) * (2.0f / std::numbers::pi_v<float>);
                break;
            case 2:
                shaped = std::round(sample / step) * step;
                break;
            case 3:
                shaped = std::tanh(sample * push);
                break;
            default:
                shaped = std::clamp(sample * push, -1.0f, 1.0f);
                break;
            }
            samples[index] = shaped * postGain;
        }
    }

private:
    std::uint32_t m_channels;
};

class Panner final : public EffectProcessor
{
public:
    explicit Panner(std::uint32_t channels) : m_channels(channels) {}

    void process(float* samples, std::uint32_t frames, const std::array<float, asset::audioEffectValueCount>& values) noexcept override
    {
        if (m_channels < 2)
        {
            return;
        }
        const float pan = std::clamp(values[0], -1.0f, 1.0f);
        const float left = std::min(1.0f, 1.0f - pan);
        const float right = std::min(1.0f, 1.0f + pan);
        for (std::uint32_t frame = 0; frame < frames; ++frame)
        {
            samples[frame * m_channels] *= left;
            samples[frame * m_channels + 1] *= right;
        }
    }

private:
    std::uint32_t m_channels;
};

} // namespace

std::unique_ptr<EffectProcessor> makeEffectProcessor(asset::AudioEffectKind kind, std::uint32_t sampleRate, std::uint32_t channels)
{
    using Kind = asset::AudioEffectKind;
    sampleRate = std::max(sampleRate, 8000u);
    channels = std::clamp(channels, 1u, maxChannels);
    switch (kind)
    {
    case Kind::Amplify:
        return std::make_unique<Amplify>(channels);
    case Kind::LowPassFilter:
        return std::make_unique<Filter>(Biquad::Shape::LowPass, sampleRate, channels);
    case Kind::HighPassFilter:
        return std::make_unique<Filter>(Biquad::Shape::HighPass, sampleRate, channels);
    case Kind::BandPassFilter:
        return std::make_unique<Filter>(Biquad::Shape::BandPass, sampleRate, channels);
    case Kind::NotchFilter:
        return std::make_unique<Filter>(Biquad::Shape::Notch, sampleRate, channels);
    case Kind::LowShelfFilter:
        return std::make_unique<Filter>(Biquad::Shape::LowShelf, sampleRate, channels);
    case Kind::HighShelfFilter:
        return std::make_unique<Filter>(Biquad::Shape::HighShelf, sampleRate, channels);
    case Kind::Eq:
        return std::make_unique<Equalizer>(sampleRate, channels);
    case Kind::Delay:
        return std::make_unique<Delay>(sampleRate, channels);
    case Kind::Reverb:
        return std::make_unique<Reverb>(sampleRate, channels);
    case Kind::Compressor:
        return std::make_unique<Compressor>(sampleRate, channels);
    case Kind::Limiter:
        return std::make_unique<Limiter>(sampleRate, channels);
    case Kind::Distortion:
        return std::make_unique<Distortion>(channels);
    case Kind::Panner:
        return std::make_unique<Panner>(channels);
    }
    return std::make_unique<Amplify>(channels);
}

std::unique_ptr<EffectNode> EffectNode::create(ma_engine& engine, asset::AudioEffectKind kind)
{
    std::unique_ptr<EffectNode> made(new EffectNode());
    made->m_kind = kind;
    made->m_channels = std::clamp(ma_engine_get_channels(&engine), 1u, maxChannels);
    made->m_processor = makeEffectProcessor(kind, ma_engine_get_sample_rate(&engine), made->m_channels);
    made->setValues(asset::makeAudioEffect(kind).values);
    made->m_node.owner = made.get();
    // Processed even while nothing plays into it, for the tails of the delays and the reverbs.
    static ma_node_vtable vtable{&EffectNode::processNode, nullptr, 1, 1, MA_NODE_FLAG_CONTINUOUS_PROCESSING};
    const ma_uint32 channels = made->m_channels;
    ma_node_config config = ma_node_config_init();
    config.vtable = &vtable;
    config.pInputChannels = &channels;
    config.pOutputChannels = &channels;
    if (ma_node_init(ma_engine_get_node_graph(&engine), &config, nullptr, &made->m_node.base) != MA_SUCCESS)
    {
        return nullptr;
    }
    made->m_initialized = true;
    return made;
}

EffectNode::~EffectNode()
{
    // Detached first: the thread of the sound no longer reads it once this returns.
    if (m_initialized)
    {
        ma_node_uninit(&m_node.base, nullptr);
    }
}

void EffectNode::setValues(const std::array<float, asset::audioEffectValueCount>& values) noexcept
{
    for (std::size_t index = 0; index < values.size(); ++index)
    {
        m_values[index].store(values[index], std::memory_order_relaxed);
    }
}

void EffectNode::processNode(ma_node* node, const float** framesIn, ma_uint32* frameCountIn, float** framesOut, ma_uint32* frameCountOut)
{
    EffectNode& self = *reinterpret_cast<Node*>(node)->owner;
    const ma_uint32 frames = std::min(*frameCountIn, *frameCountOut);
    if (framesIn != nullptr && framesIn[0] != nullptr)
    {
        std::memcpy(framesOut[0], framesIn[0], sizeof(float) * frames * self.m_channels);
    }
    else
    {
        std::memset(framesOut[0], 0, sizeof(float) * frames * self.m_channels);
    }
    std::array<float, asset::audioEffectValueCount> values{};
    for (std::size_t index = 0; index < values.size(); ++index)
    {
        values[index] = self.m_values[index].load(std::memory_order_relaxed);
    }
    self.m_processor->process(framesOut[0], frames, values);
    *frameCountOut = frames;
}

} // namespace devex::audio::detail
