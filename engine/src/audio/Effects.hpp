#pragma once

#include <devex/asset/AudioBus.hpp>

#if defined(_MSC_VER)
#pragma warning(push, 0)
#endif
#include <miniaudio.h>
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>

namespace devex::audio::detail {

// What an effect does to the samples of a bus, run by the thread of the sound: interleaved frames, changed in place.
class EffectProcessor
{
public:
    virtual ~EffectProcessor() = default;
    // The values of AudioEffect::values, read once a block.
    virtual void process(float* samples, std::uint32_t frames, const std::array<float, asset::audioEffectValueCount>& values) noexcept = 0;
};

[[nodiscard]] std::unique_ptr<EffectProcessor> makeEffectProcessor(asset::AudioEffectKind kind, std::uint32_t sampleRate,
                                                                   std::uint32_t channels);

// An effect in the graph of miniaudio: a node with one input and one output, whose values the game changes while the
// sound plays, which must not move once made.
class EffectNode
{
public:
    [[nodiscard]] static std::unique_ptr<EffectNode> create(ma_engine& engine, asset::AudioEffectKind kind);
    ~EffectNode();

    EffectNode(const EffectNode&) = delete;
    EffectNode& operator=(const EffectNode&) = delete;

    [[nodiscard]] asset::AudioEffectKind kind() const noexcept
    {
        return m_kind;
    }
    void setValues(const std::array<float, asset::audioEffectValueCount>& values) noexcept;
    [[nodiscard]] ma_node* node() noexcept
    {
        return &m_node.base;
    }

private:
    struct Node
    {
        ma_node_base base;
        EffectNode* owner;
    };

    EffectNode() = default;
    static void processNode(ma_node* node, const float** framesIn, ma_uint32* frameCountIn, float** framesOut, ma_uint32* frameCountOut);

    Node m_node{};
    bool m_initialized = false;
    asset::AudioEffectKind m_kind = asset::AudioEffectKind::Amplify;
    std::uint32_t m_channels = 2;
    std::unique_ptr<EffectProcessor> m_processor;
    std::array<std::atomic<float>, asset::audioEffectValueCount> m_values{};
};

} // namespace devex::audio::detail
