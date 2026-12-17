#pragma once

#include "Device.hpp"
#include "Vulkan.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace devex::render::vulkan {

// The descriptor sets shared by the frame's shaders.
//
// Set 0, global and updated while frames using it are in flight: every texture in one array
// indexed by materials, the sampler of each texture beside it, the image based lighting maps, the
// sky, and their samplers.
// Set 1, one per frame context: the images produced earlier in the same frame, namely the shadow
// map, the scene color, the mask of the selected objects, the motion and the normals of the
// prepass, the ambient occlusion, and the image the previous frame resolved.
class DescriptorSets
{
public:
    // Global set bindings, matching shaders/common.slang.
    static constexpr std::uint32_t texturesBinding = 0;
    static constexpr std::uint32_t materialSamplerBinding = 1;
    static constexpr std::uint32_t specularBinding = 2;
    static constexpr std::uint32_t irradianceBinding = 3;
    static constexpr std::uint32_t brdfBinding = 4;
    static constexpr std::uint32_t clampSamplerBinding = 5;
    static constexpr std::uint32_t skyBinding = 6;
    static constexpr std::uint32_t skySamplerBinding = 7;
    // The sampler of each texture, at the same index: smooth, or the nearest pixel.
    static constexpr std::uint32_t textureSamplersBinding = 8;
    // The reflections of the probes, each prefiltered for every roughness.
    static constexpr std::uint32_t reflectionProbesBinding = 9;
    // The tables of the atmosphere, in the general layout their passes write them in.
    static constexpr std::uint32_t atmosphereTransmittanceBinding = 10;
    static constexpr std::uint32_t skyViewBinding = 11;
    static constexpr std::uint32_t aerialPerspectiveBinding = 12;
    static constexpr std::uint32_t volumetricFogBinding = 13;
    // The probes of the global illumination: the light around them, and how far their surroundings are.
    static constexpr std::uint32_t probeLightsBinding = 14;
    static constexpr std::uint32_t probeDistancesBinding = 15;
    // Frame set bindings.
    static constexpr std::uint32_t shadowMapBinding = 0;
    static constexpr std::uint32_t shadowSamplerBinding = 1;
    static constexpr std::uint32_t sceneColorBinding = 2;
    static constexpr std::uint32_t selectionMaskBinding = 3;
    static constexpr std::uint32_t velocityBinding = 4;
    static constexpr std::uint32_t normalBinding = 5;
    static constexpr std::uint32_t ambientOcclusionBinding = 6;
    static constexpr std::uint32_t historyBinding = 7;
    static constexpr std::uint32_t depthBinding = 8;
    static constexpr std::uint32_t resolvedBinding = 9;
    static constexpr std::uint32_t bloomBinding = 10;
    static constexpr std::uint32_t localShadowBinding = 11;
    // The depth of the scene again, while the blended surfaces and the particles test against it:
    // the depth attachment in its read-only layout, which particles read to fade into surfaces.
    static constexpr std::uint32_t depthReadOnlyBinding = 12;
    // What the depth of field and the motion blur read, and the images they pass along, in the
    // general layout (see shaders/lens.slang).
    static constexpr std::uint32_t postSourceBinding = 13;
    static constexpr std::uint32_t postChainBinding = 14;
    // The scene of the previous frame, which surfaces reflect, in the general layout.
    static constexpr std::uint32_t screenReflectionBinding = 15;
    // The scene of the frame before its blended surfaces, which those that bend it read.
    static constexpr std::uint32_t screenBinding = 16;
    // What blended surfaces let through of the lights, beside their shadow maps.
    static constexpr std::uint32_t shadowTintsBinding = 17;
    static constexpr std::uint32_t localShadowTintsBinding = 18;
    static constexpr std::uint32_t postChainLength = 7;
    // How many halvings the bloom is built from.
    static constexpr std::uint32_t bloomLevels = 5;

    // The images of one frame context, all of them sampled by later passes of the frame.
    struct FrameImages
    {
        VkImageView shadowMap = VK_NULL_HANDLE;
        VkImageView sceneColor = VK_NULL_HANDLE;
        VkImageView selectionMask = VK_NULL_HANDLE;
        VkImageView velocity = VK_NULL_HANDLE;
        VkImageView normal = VK_NULL_HANDLE;
        VkImageView ambientOcclusion = VK_NULL_HANDLE;
        VkImageView history = VK_NULL_HANDLE;
        VkImageView depth = VK_NULL_HANDLE;
        // What the tonemapping reads: the image the antialiasing resolved, or the scene itself.
        VkImageView resolved = VK_NULL_HANDLE;
        std::array<VkImageView, bloomLevels> bloom{};
        // The shadows of the local lights, side by side in one image.
        VkImageView localShadowMap = VK_NULL_HANDLE;
        VkImageView postSource = VK_NULL_HANDLE;
        std::array<VkImageView, postChainLength> post{};
        VkImageView screenReflection = VK_NULL_HANDLE;
        VkImageView screen = VK_NULL_HANDLE;
        VkImageView shadowTints = VK_NULL_HANDLE;
        VkImageView localShadowTints = VK_NULL_HANDLE;

        [[nodiscard]] bool operator==(const FrameImages&) const noexcept = default;
    };

    [[nodiscard]] static core::Result<DescriptorSets> create(const Device& device,
                                                             std::uint32_t textureCapacity,
                                                             std::uint32_t frameCount,
                                                             std::uint32_t probeCapacity);

    DescriptorSets(DescriptorSets&& other) noexcept;
    DescriptorSets& operator=(DescriptorSets&& other) noexcept;
    ~DescriptorSets();

    DescriptorSets(const DescriptorSets&) = delete;
    DescriptorSets& operator=(const DescriptorSets&) = delete;

    [[nodiscard]] VkDescriptorSetLayout globalLayout() const noexcept;
    [[nodiscard]] VkDescriptorSetLayout frameLayout() const noexcept;
    [[nodiscard]] VkDescriptorSet global() const noexcept;
    [[nodiscard]] VkDescriptorSet frame(std::uint32_t index) const noexcept;
    [[nodiscard]] std::uint32_t textureCapacity() const noexcept;

    // Views must be in the shader read-only layout whenever a frame samples them. Nearest textures
    // are read at their nearest pixel, which keeps pixel art sharp.
    void setTexture(std::uint32_t slot, VkImageView view, bool nearest = false) noexcept;
    // The maps of the light of the environment: in the shader read-only layout, or in the general one
    // for those the frames write themselves.
    void setEnvironment(VkImageView specular, VkImageView irradiance, VkImageView sky,
                        VkImageLayout layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) noexcept;
    // The tables of the atmosphere, in the general layout.
    void setAtmosphere(VkImageView transmittance, VkImageView skyView, VkImageView aerialPerspective) noexcept;
    // The volumetric fog integrated along the view, in the general layout.
    void setVolumetricFog(VkImageView integrated) noexcept;
    // The probes of the global illumination, in the general layout.
    void setProbes(VkImageView lights, VkImageView distances) noexcept;
    void setBrdfLut(VkImageView view) noexcept;
    // A cube map in the shader read-only layout.
    void setReflectionProbe(std::uint32_t slot, VkImageView view) noexcept;
    // Only while no frame using the set is in flight.
    void setFrameImages(std::uint32_t frame, const FrameImages& images) noexcept;

private:
    DescriptorSets() = default;
    void destroy() noexcept;
    void writeImage(VkDescriptorSet set, std::uint32_t binding, std::uint32_t element,
                    VkImageView view,
                    VkImageLayout layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) const noexcept;

    VkDevice m_device = VK_NULL_HANDLE;
    VkSampler m_materialSampler = VK_NULL_HANDLE;
    VkSampler m_pixelSampler = VK_NULL_HANDLE;
    VkSampler m_clampSampler = VK_NULL_HANDLE;
    VkSampler m_skySampler = VK_NULL_HANDLE;
    VkSampler m_shadowSampler = VK_NULL_HANDLE;
    VkDescriptorSetLayout m_globalLayout = VK_NULL_HANDLE;
    VkDescriptorSetLayout m_frameLayout = VK_NULL_HANDLE;
    VkDescriptorPool m_globalPool = VK_NULL_HANDLE;
    VkDescriptorPool m_framePool = VK_NULL_HANDLE;
    VkDescriptorSet m_global = VK_NULL_HANDLE;
    std::vector<VkDescriptorSet> m_frames;
    std::uint32_t m_textureCapacity = 0;
};

} // namespace devex::render::vulkan
