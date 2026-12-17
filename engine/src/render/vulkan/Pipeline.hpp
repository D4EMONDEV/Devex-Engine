#pragma once

#include "Vulkan.hpp"

#include <cstdint>
#include <filesystem>
#include <span>

namespace devex::render::vulkan {

// Owns a graphics or compute pipeline and its layout.
class Pipeline
{
public:
    Pipeline(VkDevice device, VkPipelineLayout layout, VkPipeline pipeline) noexcept;

    Pipeline(Pipeline&& other) noexcept;
    Pipeline& operator=(Pipeline&& other) noexcept;
    ~Pipeline();

    Pipeline(const Pipeline&) = delete;
    Pipeline& operator=(const Pipeline&) = delete;

    [[nodiscard]] VkPipelineLayout layout() const noexcept;
    [[nodiscard]] VkPipeline handle() const noexcept;

private:
    void destroy() noexcept;

    VkDevice m_device = VK_NULL_HANDLE;
    VkPipelineLayout m_layout = VK_NULL_HANDLE;
    VkPipeline m_pipeline = VK_NULL_HANDLE;
};

struct GraphicsPipelineConfig
{
    // A compiled Slang module holding the entry points.
    std::filesystem::path shaderPath;
    // Or its code, which replaces the file when it is not empty: the shaders of projects.
    std::span<const std::uint32_t> code;
    const char* vertexEntry = "vertexMain";
    // Null for a pipeline that only writes depth.
    const char* fragmentEntry = "fragmentMain";
    std::span<const VkDescriptorSetLayout> setLayouts;
    // Push constants visible to both stages; zero for none.
    std::uint32_t pushConstantSize = 0;
    // Undefined for no color attachment.
    VkFormat colorFormat = VK_FORMAT_UNDEFINED;
    // Several attachments, for a pass that writes more than a color; it replaces colorFormat.
    // They all blend the same way, so a pass that writes several of them does not blend.
    std::span<const VkFormat> colorFormats;
    VkFormat depthFormat = VK_FORMAT_UNDEFINED;
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    // Blends straight alpha over the target.
    bool alphaBlend = false;
    // Adds to the target instead, as the steps of the bloom do.
    bool additiveBlend = false;
    // Blends a premultiplied colour: its alpha covers the target, and an alpha of zero adds to it.
    bool premultipliedBlend = false;
    // Two other ways for a premultiplied colour: taken away from the target, or multiplying it as much as its alpha covers it.
    // Both leave the alpha of the target.
    bool subtractiveBlend = false;
    bool multipliedBlend = false;
    // For what filters a light: each channel keeps the least that passes, so that the two faces of a pane count for one, and the
    // alpha the most.
    bool filterBlend = false;
    VkCullModeFlags cullMode = VK_CULL_MODE_BACK_BIT;
    bool depthTest = true;
    bool depthWrite = true;
    VkCompareOp depthCompare = VK_COMPARE_OP_GREATER_OR_EQUAL;
    // Enables depth bias, whose values are set with vkCmdSetDepthBias.
    bool depthBias = false;
    // Clamps depth instead of clipping, for shadow casters beyond the near plane.
    bool depthClamp = false;
};

// Pipelines draw without vertex input: shaders pull vertices from buffers, or generate them, as
// fullscreen passes do. Viewport and scissor are dynamic.
[[nodiscard]] core::Result<Pipeline> createGraphicsPipeline(VkDevice device,
                                                            const GraphicsPipelineConfig& config);

struct ComputePipelineConfig
{
    std::filesystem::path shaderPath;
    const char* entry = "computeMain";
    std::span<const VkDescriptorSetLayout> setLayouts;
    std::uint32_t pushConstantSize = 0;
};

[[nodiscard]] core::Result<Pipeline> createComputePipeline(VkDevice device,
                                                           const ComputePipelineConfig& config);

} // namespace devex::render::vulkan
