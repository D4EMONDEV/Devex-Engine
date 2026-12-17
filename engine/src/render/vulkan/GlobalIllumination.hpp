#pragma once

#include "Device.hpp"
#include "GpuData.hpp"
#include "Memory.hpp"
#include "Pipeline.hpp"
#include "Upload.hpp"
#include "Vulkan.hpp"

#include <devex/math/Math.hpp>
#include <devex/render/RenderWorld.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace devex::render::vulkan {

class DescriptorSets;

// A submesh drawn into the voxels of a cascade.
struct VoxelDraw
{
    MeshHandle mesh;
    std::uint32_t submesh = 0;
    std::uint32_t material = 0;
    bool doubleSided = false;
    math::Mat4 transform{1.0f};
};

// The light the surfaces send each other (shaders/global_illumination.slang): the voxels of the scene in cascades around the
// camera, and the probes that throw rays through them. One cascade is updated a frame, the finest every other one; its voxels are
// only drawn again when what it holds changed, or when it followed the camera. What it keeps stays from a frame to the next, in
// buffers and images written by compute and sampled by the frames.
class GlobalIlluminationRenderer
{
public:
    static constexpr std::uint32_t maxCascades = maxVoxelCascades;
    static constexpr std::int32_t voxelSide = 128;
    static constexpr std::int32_t probeSide = 16;
    static constexpr std::int32_t probeSpacing = voxelSide / probeSide;

    // Whether the GPU can do it: it draws into buffers.
    [[nodiscard]] static bool isSupported(const Device& device) noexcept;

    [[nodiscard]] static core::Result<std::unique_ptr<GlobalIlluminationRenderer>> create(const Device& device, const Allocator& allocator,
                                                                                         UploadContext& upload, DescriptorSets& descriptors,
                                                                                         const std::filesystem::path& shaderDirectory);

    ~GlobalIlluminationRenderer();

    GlobalIlluminationRenderer(const GlobalIlluminationRenderer&) = delete;
    GlobalIlluminationRenderer& operator=(const GlobalIlluminationRenderer&) = delete;

    // Lists what a box of the world holds, whose voxels are as large as a size in meters, and returns a number that changes when
    // it does.
    using Gather = std::function<std::uint64_t(const math::Aabb& box, float cellSize, std::vector<VoxelDraw>& draws)>;

    // Chooses what the frame updates, for a camera that stands at a place. `light` is a number that changes when the lights do.
    [[nodiscard]] core::Result<void> prepare(const RenderGlobalIllumination& settings, math::Vec3 camera, std::uint64_t light,
                                             const Gather& gather);

    // A frame whose scene has none: what was kept is forgotten, and its memory given back after a while.
    [[nodiscard]] core::Result<void> rest();

    // Whether there is something for the shaders to read.
    [[nodiscard]] bool isLit() const noexcept;
    // Whether the light still changes much: what shows it should go on drawing.
    [[nodiscard]] bool isSettling() const noexcept;
    [[nodiscard]] GpuGlobalIllumination describe(const RenderGlobalIllumination& settings) const noexcept;

    // Records the updates of the frame. `scene` is the address of its scene data, and `draw` draws some submeshes and the terrains
    // into the voxels of a cascade.
    using Draw = std::function<void(VkCommandBuffer commands, std::uint32_t cascade, std::span<const VoxelDraw> draws)>;
    void record(VkCommandBuffer commands, VkDescriptorSet global, VkDescriptorSet frame, VkDeviceAddress scene, const Draw& draw);

    // Draw submeshes into voxels, with shaders/voxelize.slang, and terrains, with shaders/terrain.slang.
    [[nodiscard]] const Pipeline& meshPipeline() const noexcept;
    [[nodiscard]] const Pipeline& terrainPipeline() const noexcept;

private:
    struct Cascade
    {
        std::optional<Buffer> memory;
        // The first of its probes, numbered across the world, and the size of its voxels.
        math::IVec3 first{0};
        float cellSize = 0.0f;
        std::optional<std::uint64_t> held;
        // Updates since something changed in it, or in the light.
        std::uint32_t quiet = 0;
        std::uint64_t light = 0;
        bool lit = false;
    };
    // The update of a cascade.
    struct Turn
    {
        std::uint32_t cascade = 0;
        bool voxelize = false;
        bool fresh = false;
        math::IVec3 previousFirst{0};
        std::uint32_t mostLit = 0;
        std::vector<VoxelDraw> draws;
    };

    GlobalIlluminationRenderer(const Device& device, const Allocator& allocator, UploadContext& upload, DescriptorSets& descriptors,
                               const std::filesystem::path& shaderDirectory);

    // Made for the first scene that uses them: the driver takes its time to compile them.
    [[nodiscard]] core::Result<void> ensurePipelines();
    [[nodiscard]] core::Result<void> ensure(std::uint32_t cascades);
    void plan(std::uint32_t cascade, const RenderGlobalIllumination& settings, math::Vec3 camera, std::uint64_t light, const Gather& gather);

    const Device& m_device;
    const Allocator& m_allocator;
    UploadContext& m_upload;
    DescriptorSets& m_descriptors;
    std::filesystem::path m_shaderDirectory;
    VkDescriptorSetLayout m_layout = VK_NULL_HANDLE;
    VkDescriptorPool m_pool = VK_NULL_HANDLE;
    VkDescriptorSet m_set = VK_NULL_HANDLE;
    std::optional<Pipeline> m_voxelize;
    std::optional<Pipeline> m_ground;
    std::optional<Pipeline> m_place;
    std::optional<Pipeline> m_light;
    std::optional<Pipeline> m_probes;
    std::optional<Image> m_lights;
    std::optional<Image> m_distances;
    std::vector<Cascade> m_cascades;
    std::vector<Turn> m_turns;
    std::size_t m_turnCount = 0;
    std::uint64_t m_frame = 0;
    std::uint32_t m_unused = 0;
};

} // namespace devex::render::vulkan
