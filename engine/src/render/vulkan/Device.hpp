#pragma once

#include "Vulkan.hpp"

#include <devex/render/Gpu.hpp>

#include <cstdint>
#include <string_view>

namespace devex::render::vulkan {

// Owns the logical device and its single queue, which both draws and presents to the surface.
class Device
{
public:
    // Selects a GPU able to present to the surface and creates the logical device on it.
    [[nodiscard]] static core::Result<Device> create(VkInstance instance, VkSurfaceKHR surface,
                                                     std::string_view preferredGpu,
                                                     bool canChooseExclusiveDisplay = false);

    // What each GPU of the machine offers, in words, and whether it can run Devex: what a bug report needs, on the
    // machines where no device can be created too. inUse names the GPU that is running, if any.
    [[nodiscard]] static core::Result<std::string> describeAll(VkInstance instance, VkSurfaceKHR surface,
                                                               std::string_view inUse = {});
    // Why no GPU of the machine can run Devex, before any window: empty when one can.
    [[nodiscard]] static core::Result<std::string> whyNoneCanDraw(VkInstance instance);

    Device(Device&& other) noexcept;
    Device& operator=(Device&& other) noexcept;
    ~Device();

    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;

    [[nodiscard]] VkPhysicalDevice physicalDevice() const noexcept;
    [[nodiscard]] VkDevice handle() const noexcept;
    [[nodiscard]] VkQueue queue() const noexcept;
    [[nodiscard]] std::uint32_t queueFamily() const noexcept;
    [[nodiscard]] const GpuInfo& gpu() const noexcept;
    // 1 when anisotropic filtering is unavailable.
    [[nodiscard]] float maxSamplerAnisotropy() const noexcept;
    // Sampled images a fragment shader may index in a descriptor set updated after binding.
    [[nodiscard]] std::uint32_t maxBindlessTextures() const noexcept;
    // The largest sample count up to `requested` that color and depth attachments both support.
    [[nodiscard]] VkSampleCountFlagBits sampleCount(std::uint32_t requested) const noexcept;
    [[nodiscard]] bool supportsDepthClamp() const noexcept;
    // BC7 and BC5 textures, which desktop GPUs read and phone GPUs do not.
    [[nodiscard]] bool supportsTextureCompressionBC() const noexcept;
    // ASTC textures, which phone GPUs read and most desktop GPUs do not.
    [[nodiscard]] bool supportsTextureCompressionAstc() const noexcept;
    // Indirect draws may start past the first instance, which the draws the GPU culls need.
    [[nodiscard]] bool supportsDrawIndirectFirstInstance() const noexcept;
    // Fragments may write into buffers, and compute into images of every common format, which the global illumination needs.
    [[nodiscard]] bool drawsIntoBuffers() const noexcept;
    // Swapchain images can be viewed in another format than their own (VK_KHR_swapchain_mutable_format).
    [[nodiscard]] bool supportsMutableSwapchainFormat() const noexcept;
    // A swapchain can say whether it may have the display to itself (VK_EXT_full_screen_exclusive).
    [[nodiscard]] bool supportsExclusiveDisplayChoice() const noexcept;

private:
    Device() = default;
    void destroy() noexcept;

    VkPhysicalDevice m_physicalDevice = VK_NULL_HANDLE;
    VkDevice m_device = VK_NULL_HANDLE;
    VkQueue m_queue = VK_NULL_HANDLE;
    std::uint32_t m_queueFamily = 0;
    GpuInfo m_gpu;
    float m_maxSamplerAnisotropy = 1.0f;
    std::uint32_t m_maxBindlessTextures = 0;
    VkSampleCountFlags m_sampleCounts = VK_SAMPLE_COUNT_1_BIT;
    bool m_depthClamp = false;
    bool m_textureCompressionBC = false;
    bool m_textureCompressionAstc = false;
    bool m_drawIndirectFirstInstance = false;
    bool m_drawsIntoBuffers = false;
    bool m_mutableSwapchainFormat = false;
    bool m_exclusiveDisplayChoice = false;
};

} // namespace devex::render::vulkan
