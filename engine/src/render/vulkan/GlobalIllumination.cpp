#include "GlobalIllumination.hpp"

#include "Commands.hpp"
#include "DescriptorSets.hpp"
#include "VulkanRenderer.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <numbers>
#include <utility>

namespace devex::render::vulkan {

namespace {

constexpr VkFormat lightFormat = VK_FORMAT_R16G16B16A16_SFLOAT;
constexpr VkFormat distanceFormat = VK_FORMAT_R16G16_SFLOAT;
constexpr std::uint32_t lightTexels = 8;
constexpr std::uint32_t distanceTexels = 16;

// What the buffer of a cascade holds, one part after the other; those before the lights are drawn again with the voxels.
constexpr VkDeviceSize voxelCount = VkDeviceSize{128} * 128 * 128;
constexpr VkDeviceSize brickCount = voxelCount / 64;
constexpr VkDeviceSize blockCount = brickCount / 64;
constexpr VkDeviceSize word = sizeof(std::uint32_t);
constexpr VkDeviceSize bricksAt = 0;
constexpr VkDeviceSize blocksAt = bricksAt + brickCount * 2 * word;
constexpr VkDeviceSize facesAt = blocksAt + blockCount * 2 * word;
constexpr VkDeviceSize surfacesAt = facesAt + brickCount * 12 * word;
constexpr VkDeviceSize emissionsAt = surfacesAt + voxelCount * word;
constexpr VkDeviceSize lightsAt = emissionsAt + voxelCount * word;
constexpr VkDeviceSize probesAt = lightsAt + voxelCount * 2 * word;
constexpr VkDeviceSize cascadeBytes = probesAt + VkDeviceSize{16} * 16 * 16 * sizeof(math::Vec4);

// Twice as many pixels as voxels a side, so that small triangles are not missed.
constexpr std::uint32_t voxelViewSize = 256;

// A probe follows a change as the mean of a few updates for a while, then settles on that of many.
constexpr std::uint32_t quickUpdates = 8;
constexpr std::uint32_t slowUpdates = 48;
constexpr std::uint32_t quickTurns = 30;
// Every cascade is updated by each of the first frames, so that the light is there at once.
constexpr std::uint32_t openingTurns = 24;
// Frames without global illumination before its memory is given back.
constexpr std::uint32_t patience = 120;

struct ProbePushConstants
{
    VkDeviceAddress scene = 0;
    std::uint32_t cascade = 0;
    std::uint32_t mostLit = 0;
    math::IVec3 previousFirst{0};
    std::uint32_t fresh = 0;
};
static_assert(sizeof(ProbePushConstants) == 32);

[[nodiscard]] math::Aabb boxOf(math::IVec3 first, float cellSize) noexcept
{
    const float spacing = cellSize * static_cast<float>(GlobalIlluminationRenderer::probeSpacing);
    math::Aabb box;
    box.min = math::Vec3(first) * spacing;
    box.max = math::Vec3(first + math::IVec3{GlobalIlluminationRenderer::probeSide}) * spacing;
    return box;
}

} // namespace

bool GlobalIlluminationRenderer::isSupported(const Device& device) noexcept
{
    return device.drawsIntoBuffers();
}

GlobalIlluminationRenderer::GlobalIlluminationRenderer(const Device& device, const Allocator& allocator, UploadContext& upload,
                                                       DescriptorSets& descriptors, const std::filesystem::path& shaderDirectory)
    : m_device(device), m_allocator(allocator), m_upload(upload), m_descriptors(descriptors), m_shaderDirectory(shaderDirectory)
{
}

GlobalIlluminationRenderer::~GlobalIlluminationRenderer()
{
    const VkDevice device = m_device.handle();
    vkDestroyDescriptorPool(device, m_pool, nullptr);
    vkDestroyDescriptorSetLayout(device, m_layout, nullptr);
}

core::Result<std::unique_ptr<GlobalIlluminationRenderer>> GlobalIlluminationRenderer::create(const Device& device, const Allocator& allocator,
                                                                                             UploadContext& upload, DescriptorSets& descriptors,
                                                                                             const std::filesystem::path& shaderDirectory)
{
    std::unique_ptr<GlobalIlluminationRenderer> created(
        new GlobalIlluminationRenderer(device, allocator, upload, descriptors, shaderDirectory));
    const VkDevice handle = device.handle();
    const auto written = [](std::uint32_t binding) {
        return VkDescriptorSetLayoutBinding{.binding = binding,
                                            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                                            .descriptorCount = 1,
                                            .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT};
    };
    const std::array bindings{written(0), written(1)};
    const VkDescriptorSetLayoutCreateInfo layoutInfo{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = static_cast<std::uint32_t>(bindings.size()),
        .pBindings = bindings.data(),
    };
    DEVEX_VK_TRY(vkCreateDescriptorSetLayout, handle, &layoutInfo, nullptr, &created->m_layout);
    const VkDescriptorPoolSize poolSize{.type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .descriptorCount = 2};
    const VkDescriptorPoolCreateInfo poolInfo{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 1,
        .poolSizeCount = 1,
        .pPoolSizes = &poolSize,
    };
    DEVEX_VK_TRY(vkCreateDescriptorPool, handle, &poolInfo, nullptr, &created->m_pool);
    const VkDescriptorSetAllocateInfo allocateInfo{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = created->m_pool,
        .descriptorSetCount = 1,
        .pSetLayouts = &created->m_layout,
    };
    DEVEX_VK_TRY(vkAllocateDescriptorSets, handle, &allocateInfo, &created->m_set);

    return created;
}

core::Result<void> GlobalIlluminationRenderer::ensurePipelines()
{
    if (m_ground)
    {
        return {};
    }
    const VkDevice handle = m_device.handle();
    const std::array setLayouts{m_descriptors.globalLayout(), m_descriptors.frameLayout(), m_layout};
    for (const auto& [entry, pipeline] :
         {std::pair<const char*, std::optional<Pipeline>*>{"placeProbes", &m_place}, {"lightVoxels", &m_light},
          {"updateProbes", &m_probes}})
    {
        core::Result<Pipeline> made = createComputePipeline(handle, {
                                                                        .shaderPath = m_shaderDirectory / "probes.spv",
                                                                        .entry = entry,
                                                                        .setLayouts = setLayouts,
                                                                        .pushConstantSize = sizeof(ProbePushConstants),
                                                                    });
        if (!made)
        {
            return std::unexpected(made.error());
        }
        *pipeline = std::move(*made);
    }
    core::Result<Pipeline> voxelize = createGraphicsPipeline(handle, {
                                                                         .shaderPath = m_shaderDirectory / "voxelize.spv",
                                                                         .setLayouts = std::span(setLayouts).first(1),
                                                                         .pushConstantSize = sizeof(DrawPushConstants),
                                                                         .cullMode = VK_CULL_MODE_NONE,
                                                                         .depthTest = false,
                                                                         .depthWrite = false,
                                                                     });
    if (!voxelize)
    {
        return std::unexpected(voxelize.error());
    }
    m_voxelize = std::move(*voxelize);
    core::Result<Pipeline> ground = createGraphicsPipeline(handle, {
                                                                       .shaderPath = m_shaderDirectory / "terrain.spv",
                                                                       .vertexEntry = "voxelVertex",
                                                                       .fragmentEntry = "voxelFragment",
                                                                       .setLayouts = std::span(setLayouts).first(1),
                                                                       .pushConstantSize = sizeof(TerrainPushConstants),
                                                                       .cullMode = VK_CULL_MODE_NONE,
                                                                       .depthTest = false,
                                                                       .depthWrite = false,
                                                                   });
    if (!ground)
    {
        return std::unexpected(ground.error());
    }
    m_ground = std::move(*ground);
    return {};
}

core::Result<void> GlobalIlluminationRenderer::ensure(std::uint32_t cascades)
{
    if (m_cascades.size() == cascades)
    {
        return {};
    }
    // Frames in flight read what goes away; the number of cascades hardly ever changes.
    DEVEX_VK_TRY(vkDeviceWaitIdle, m_device.handle());
    m_cascades.clear();
    m_lights.reset();
    m_distances.reset();
    std::vector<Cascade> made(cascades);
    for (Cascade& cascade : made)
    {
        core::Result<Buffer> memory =
            Buffer::create(m_allocator, {.size = cascadeBytes,
                                         .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT |
                                                  VK_BUFFER_USAGE_TRANSFER_DST_BIT});
        if (!memory)
        {
            return std::unexpected(memory.error());
        }
        cascade.memory = std::move(*memory);
    }
    constexpr VkImageUsageFlags usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    constexpr std::uint32_t side = probeSide;
    for (const auto& [image, format, texels] : {std::tuple{&m_lights, lightFormat, lightTexels}, {&m_distances, distanceFormat, distanceTexels}})
    {
        core::Result<Image> created =
            Image::create(m_device, m_allocator,
                          {.format = format, .extent = {side * side * texels, side * texels}, .usage = usage, .layers = std::max(cascades, 2u)});
        if (!created)
        {
            return std::unexpected(created.error());
        }
        *image = std::move(*created);
    }
    // Empty, and in the general layout from now on.
    if (core::Result<void> ready = m_upload.submit([&](VkCommandBuffer commands) {
            for (const VkImage image : {m_lights->handle(), m_distances->handle()})
            {
                transitionImage(commands, image, ImageState::Undefined, ImageState::TransferDestination);
                const VkClearColorValue empty{};
                const VkImageSubresourceRange range{.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                                                    .levelCount = VK_REMAINING_MIP_LEVELS,
                                                    .layerCount = VK_REMAINING_ARRAY_LAYERS};
                vkCmdClearColorImage(commands, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &empty, 1, &range);
                transitionImage(commands, image, ImageState::TransferDestination, ImageState::ComputeStorage);
            }
            for (const Cascade& cascade : made)
            {
                vkCmdFillBuffer(commands, cascade.memory->handle(), 0, VK_WHOLE_SIZE, 0);
            }
        });
        !ready)
    {
        return std::unexpected(ready.error());
    }
    const std::array images{VkDescriptorImageInfo{.imageView = m_lights->view(), .imageLayout = VK_IMAGE_LAYOUT_GENERAL},
                            VkDescriptorImageInfo{.imageView = m_distances->view(), .imageLayout = VK_IMAGE_LAYOUT_GENERAL}};
    for (std::uint32_t binding = 0; binding < images.size(); ++binding)
    {
        const VkWriteDescriptorSet write{.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                                         .dstSet = m_set,
                                         .dstBinding = binding,
                                         .descriptorCount = 1,
                                         .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                                         .pImageInfo = &images[binding]};
        vkUpdateDescriptorSets(m_device.handle(), 1, &write, 0, nullptr);
    }
    m_descriptors.setProbes(m_lights->view(), m_distances->view());
    m_cascades = std::move(made);
    m_frame = 0;
    return {};
}

void GlobalIlluminationRenderer::plan(std::uint32_t index, const RenderGlobalIllumination& settings, math::Vec3 camera, std::uint64_t light,
                                      const Gather& gather)
{
    Cascade& cascade = m_cascades[index];
    if (m_turns.size() == m_turnCount)
    {
        m_turns.emplace_back();
    }
    Turn& turn = m_turns[m_turnCount++];
    turn.cascade = index;
    turn.draws.clear();

    const float cellSize = std::max(settings.cellSize, 0.01f) * static_cast<float>(1u << index);
    const float spacing = cellSize * static_cast<float>(probeSpacing);
    turn.fresh = !cascade.lit || cascade.cellSize != cellSize;
    turn.previousFirst = cascade.first;
    // The camera in the middle, which the cascade follows by whole probes once it went far enough.
    const math::Vec3 place = camera / spacing;
    const math::Vec3 away = place - math::Vec3(cascade.first + math::IVec3{probeSide / 2});
    if (turn.fresh || std::max({std::abs(away.x), std::abs(away.y), std::abs(away.z)}) > 0.9f)
    {
        cascade.first = math::IVec3(math::floor(place + 0.5f)) - math::IVec3{probeSide / 2};
    }
    cascade.cellSize = cellSize;

    const std::uint64_t held = gather(boxOf(cascade.first, cellSize), cellSize, turn.draws);
    // What comes in and goes out as it follows the camera changes next to nothing in the light of the rest.
    const bool followed = cascade.first != turn.previousFirst;
    const bool changed = turn.fresh || (held != cascade.held && !followed);
    turn.voxelize = changed || followed;
    cascade.held = held;
    cascade.quiet = changed || cascade.light != light ? 0 : cascade.quiet + 1;
    cascade.light = light;
    cascade.lit = true;
    turn.mostLit = cascade.quiet < quickTurns ? quickUpdates : std::min(quickUpdates + cascade.quiet - quickTurns, slowUpdates);
}

core::Result<void> GlobalIlluminationRenderer::prepare(const RenderGlobalIllumination& settings, math::Vec3 camera, std::uint64_t light,
                                                       const Gather& gather)
{
    m_turnCount = 0;
    m_unused = 0;
    const std::uint32_t count = std::clamp(settings.cascades, 1u, maxCascades);
    if (core::Result<void> ensured = ensurePipelines(); !ensured)
    {
        return ensured;
    }
    if (core::Result<void> ensured = ensure(count); !ensured)
    {
        return ensured;
    }
    if (m_frame < openingTurns)
    {
        // The coarse ones first, which the rays of the others go on through.
        for (std::uint32_t index = count; index-- > 0;)
        {
            plan(index, settings, camera, light, gather);
        }
    }
    else
    {
        // The finest every other frame, the next every fourth, and so on.
        const auto step = static_cast<std::uint32_t>(m_frame % (std::uint64_t{1} << (count - 1)));
        plan(std::min(static_cast<std::uint32_t>(std::countr_zero(step + 1)), count - 1), settings, camera, light, gather);
    }
    ++m_frame;
    return {};
}

core::Result<void> GlobalIlluminationRenderer::rest()
{
    m_turnCount = 0;
    m_frame = 0;
    for (Cascade& cascade : m_cascades)
    {
        cascade.lit = false;
    }
    if (!m_cascades.empty() && ++m_unused > patience)
    {
        DEVEX_VK_TRY(vkDeviceWaitIdle, m_device.handle());
        m_cascades.clear();
        m_lights.reset();
        m_distances.reset();
    }
    return {};
}

bool GlobalIlluminationRenderer::isLit() const noexcept
{
    return !m_cascades.empty() && m_cascades.front().lit;
}

bool GlobalIlluminationRenderer::isSettling() const noexcept
{
    return std::ranges::any_of(m_cascades, [](const Cascade& cascade) { return cascade.lit && cascade.quiet < quickTurns; });
}

GpuGlobalIllumination GlobalIlluminationRenderer::describe(const RenderGlobalIllumination& settings) const noexcept
{
    GpuGlobalIllumination described;
    described.cascadeCount = static_cast<std::uint32_t>(m_cascades.size());
    described.energy = std::max(settings.energy, 0.0f);
    described.normalBias = std::max(settings.normalBias, 0.0f) * 0.25f;
    described.bounce = std::clamp(settings.bounceFeedback, 0.0f, 1.0f);
    described.raysPerThread = std::clamp(settings.rayGroups, 1u, 4u);
    described.readsSky = settings.readSkyLight ? 1u : 0u;
    for (std::size_t index = 0; index < m_cascades.size(); ++index)
    {
        const Cascade& cascade = m_cascades[index];
        const VkDeviceAddress memory = cascade.memory->deviceAddress();
        described.cascades[index] = {
            .origin = boxOf(cascade.first, cascade.cellSize).min,
            .cellSize = cascade.cellSize,
            .firstProbe = cascade.first,
            .bricks = memory + bricksAt,
            .blocks = memory + blocksAt,
            .faces = memory + facesAt,
            .surfaces = memory + surfacesAt,
            .emissions = memory + emissionsAt,
            .lights = memory + lightsAt,
            .probes = memory + probesAt,
        };
    }
    // A turn of its own each frame, from three numbers that fill their ranges evenly (Shoemake, 1992).
    const auto share = [this](double step) { return static_cast<float>(std::fmod(static_cast<double>(m_frame) * step, 1.0)); };
    const float first = share(0.8191725134);
    const float second = share(0.6710436067) * 2.0f * std::numbers::pi_v<float>;
    const float third = share(0.5497004779) * 2.0f * std::numbers::pi_v<float>;
    const math::Quat turn(std::sqrt(first) * std::cos(third), std::sqrt(1.0f - first) * std::sin(second),
                          std::sqrt(1.0f - first) * std::cos(second), std::sqrt(first) * std::sin(third));
    const math::Mat3 rotation(turn);
    for (int row = 0; row < 3; ++row)
    {
        described.turn[static_cast<std::size_t>(row)] = {rotation[0][row], rotation[1][row], rotation[2][row], 0.0f};
    }
    return described;
}

void GlobalIlluminationRenderer::record(VkCommandBuffer commands, VkDescriptorSet global, VkDescriptorSet frame, VkDeviceAddress scene,
                                        const Draw& draw)
{
    constexpr VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    constexpr VkPipelineStageFlags2 fragment = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    constexpr VkAccessFlags2 read = VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
    constexpr VkAccessFlags2 write = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    const std::array sets{global, frame, m_set};
    for (const Turn& turn : std::span(m_turns).first(m_turnCount))
    {
        const Cascade& cascade = m_cascades[turn.cascade];
        const ProbePushConstants constants{
            .scene = scene,
            .cascade = turn.cascade,
            .mostLit = turn.mostLit,
            .previousFirst = turn.previousFirst,
            .fresh = turn.fresh ? 1u : 0u,
        };
        const auto dispatch = [&](const Pipeline& pipeline, std::uint32_t x, std::uint32_t y, std::uint32_t z) {
            vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline.handle());
            vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline.layout(), 0, static_cast<std::uint32_t>(sets.size()),
                                    sets.data(), 0, nullptr);
            vkCmdPushConstants(commands, pipeline.layout(), VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(constants), &constants);
            vkCmdDispatch(commands, x, y, z);
        };
        if (turn.voxelize)
        {
            // The frames and the updates before may still read what this one empties.
            memoryBarrier(commands, compute | fragment, write, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
            vkCmdFillBuffer(commands, cascade.memory->handle(), 0, lightsAt, 0);
            memoryBarrier(commands, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, fragment, read | write);
            // Nothing to draw into but the buffer.
            const VkRenderingInfo renderingInfo{
                .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
                .renderArea = {.extent = {voxelViewSize, voxelViewSize}},
                .layerCount = 1,
            };
            vkCmdBeginRendering(commands, &renderingInfo);
            const VkViewport viewport{
                .width = static_cast<float>(voxelViewSize), .height = static_cast<float>(voxelViewSize), .minDepth = 0.0f, .maxDepth = 1.0f};
            const VkRect2D scissor{.extent = {voxelViewSize, voxelViewSize}};
            vkCmdSetViewport(commands, 0, 1, &viewport);
            vkCmdSetScissor(commands, 0, 1, &scissor);
            draw(commands, turn.cascade, turn.draws);
            vkCmdEndRendering(commands);
            memoryBarrier(commands, fragment, write, compute, read | write);
            dispatch(*m_place, probeSide / 4, probeSide / 4, probeSide / 4);
        }
        memoryBarrier(commands, compute | fragment, write, compute, read | write);
        dispatch(*m_light, voxelSide / 4, voxelSide / 4, voxelSide / 4);
        memoryBarrier(commands, compute, write, compute, read | write);
        dispatch(*m_probes, probeSide * probeSide, probeSide, 1);
        memoryBarrier(commands, compute, write, compute | fragment, read | write);
    }
}

const Pipeline& GlobalIlluminationRenderer::meshPipeline() const noexcept
{
    return *m_voxelize;
}

const Pipeline& GlobalIlluminationRenderer::terrainPipeline() const noexcept
{
    return *m_ground;
}

namespace {

// A number made of others, which changes when any of them does.
class Key
{
public:
    template <typename T>
    void add(const T& value) noexcept
    {
        static_assert(std::is_trivially_copyable_v<T>);
        const auto* const bytes = reinterpret_cast<const std::byte*>(&value);
        std::size_t index = 0;
        for (; index + 4 <= sizeof(T); index += 4)
        {
            std::uint32_t four = 0;
            std::memcpy(&four, bytes + index, 4);
            m_value = (m_value ^ four) * 1099511628211ull;
            m_value ^= m_value >> 29;
        }
        for (; index < sizeof(T); ++index)
        {
            m_value = (m_value ^ static_cast<std::uint64_t>(bytes[index])) * 1099511628211ull;
        }
    }

    [[nodiscard]] std::uint64_t value() const noexcept
    {
        return m_value;
    }

private:
    std::uint64_t m_value = 14695981039346656037ull;
};

} // namespace

core::Result<void> VulkanRenderer::uploadGlobalIllumination(FrameContext& frame, bool main)
{
    const RenderGlobalIllumination& settings = m_world.globalIllumination;
    m_globallyLit = false;
    if (m_globalIllumination == nullptr)
    {
        return {};
    }
    if (main && !settings.enabled)
    {
        return m_globalIllumination->rest();
    }
    if (main)
    {
        // What lights the voxels past the meshes.
        Key light;
        light.add(m_world.sun.direction);
        light.add(m_world.sun.illuminance);
        light.add(m_world.sun.castShadows);
        for (const RenderLight& each : m_world.lights)
        {
            light.add(each.type);
            light.add(each.position);
            light.add(each.direction);
            light.add(each.intensity);
            light.add(each.range);
            light.add(each.outerAngle);
            light.add(each.castShadows);
        }
        const RenderEnvironment& sky = m_world.environment;
        light.add(sky.sky);
        light.add(sky.color);
        light.add(sky.intensity);
        light.add(sky.rotation);
        light.add(sky.skyMaterial);
        light.add(m_world.atmosphere.enabled);
        light.add(settings.bounceFeedback);
        light.add(settings.readSkyLight);
        const math::Vec3 camera(math::inverse(m_world.camera.view)[3]);
        if (core::Result<void> prepared = m_globalIllumination->prepare(
                settings, camera, light.value(),
                [this](const math::Aabb& box, float cellSize, std::vector<VoxelDraw>& draws) { return gatherVoxels(box, cellSize, draws); });
            !prepared)
        {
            return prepared;
        }
    }
    // A radiance view gathers the light that gets baked, which takes the place of this one.
    if (!settings.enabled || m_radianceView || !m_globalIllumination->isLit())
    {
        return {};
    }
    if (core::Result<void> ensured = ensureHostBuffer(frame.globalIllumination, sizeof(GpuGlobalIllumination)); !ensured)
    {
        return ensured;
    }
    const GpuGlobalIllumination described = m_globalIllumination->describe(settings);
    std::memcpy(frame.globalIllumination->mappedBytes().data(), &described, sizeof(described));
    m_globallyLit = true;
    return {};
}

std::uint64_t VulkanRenderer::gatherVoxels(const math::Aabb& box, float cellSize, std::vector<VoxelDraw>& draws) const
{
    Key key;
    key.add(m_materialVersion);
    key.add(m_writtenMeshes);
    for (const MeshInstance& instance : m_world.meshes)
    {
        // What follows bones only receives the light, and what is clear lets it through.
        if (!instance.globalIllumination || instance.boneCount > 0 || isBlended(instance))
        {
            continue;
        }
        const GpuMesh* mesh = m_meshes.find(instance.mesh);
        if (mesh == nullptr || instance.submesh >= mesh->submeshes.size())
        {
            continue;
        }
        const math::Aabb bounds = worldBounds(instance);
        const math::Vec3 size = bounds.max - bounds.min;
        const bool outside = bounds.min.x > box.max.x || bounds.min.y > box.max.y || bounds.min.z > box.max.z || bounds.max.x < box.min.x ||
                             bounds.max.y < box.min.y || bounds.max.z < box.min.z;
        if (bounds.isEmpty() || outside || std::max({size.x, size.y, size.z}) < cellSize * 0.5f)
        {
            continue;
        }
        key.add(instance.mesh);
        key.add(instance.submesh);
        key.add(instance.material);
        key.add(instance.transform);
        // The coarsest level whose error stays within a quarter of a voxel.
        MeshHandle chosen = instance.mesh;
        const float scale = std::max({math::length(math::Vec3(instance.transform[0])), math::length(math::Vec3(instance.transform[1])),
                                      math::length(math::Vec3(instance.transform[2]))});
        for (const GpuMesh::Lod& lod : mesh->lods)
        {
            if (lod.error * scale <= cellSize * 0.25f && isReady(lod.mesh))
            {
                chosen = lod.mesh;
            }
        }
        const MaterialDesc* const material = m_materials.find(instance.material);
        draws.push_back({
            .mesh = chosen,
            .submesh = instance.submesh,
            .material = material != nullptr ? instance.material.index : m_defaultMaterial.index,
            .doubleSided = material != nullptr && material->doubleSided,
            .transform = instance.transform,
        });
    }
    for (const RenderTerrain& terrain : m_world.terrains)
    {
        if (terrain.origin.x < box.max.x && terrain.origin.x + terrain.size > box.min.x && terrain.origin.z < box.max.z &&
            terrain.origin.z + terrain.size > box.min.z)
        {
            key.add(terrain.version);
            key.add(terrain.origin);
            key.add(terrain.size);
        }
    }
    // The terrains whose maps are there.
    key.add(m_terrainDraws.size());
    return key.value();
}

void VulkanRenderer::drawVoxels(VkCommandBuffer commands, VkDeviceAddress sceneData, std::uint32_t cascade,
                                std::span<const VoxelDraw> draws) const
{
    const VkDescriptorSet global = m_descriptors->global();
    const Pipeline& meshes = m_globalIllumination->meshPipeline();
    vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, meshes.handle());
    vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, meshes.layout(), 0, 1, &global, 0, nullptr);
    for (const VoxelDraw& draw : draws)
    {
        const GpuMesh* const mesh = m_meshes.find(draw.mesh);
        if (mesh == nullptr || draw.submesh >= mesh->submeshes.size())
        {
            continue;
        }
        const DrawPushConstants constants{
            .scene = sceneData,
            .vertices = mesh->vertexAddress(),
            .world = draw.transform,
            .material = draw.material,
            .cascade = cascade,
            .objectId = draw.doubleSided ? 1u : 0u,
            .extras = mesh->extras,
        };
        vkCmdPushConstants(commands, meshes.layout(), VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(constants),
                           &constants);
        const SubmeshRange& submesh = mesh->submeshes[draw.submesh];
        vkCmdBindIndexBuffer(commands, mesh->indices.handle(), 0, VK_INDEX_TYPE_UINT32);
        // One instance along each axis.
        vkCmdDrawIndexed(commands, submesh.indexCount, 3, submesh.firstIndex, 0, 0);
    }
    if (m_terrainDraws.empty())
    {
        return;
    }
    const Pipeline& ground = m_globalIllumination->terrainPipeline();
    vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, ground.handle());
    vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, ground.layout(), 0, 1, &global, 0, nullptr);
    for (const TerrainDraw& draw : m_terrainDraws)
    {
        const TerrainPushConstants constants{
            .scene = sceneData,
            .terrain = m_frameTerrains + draw.terrain * sizeof(GpuTerrain),
            .cascade = cascade,
        };
        vkCmdPushConstants(commands, ground.layout(), VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(constants),
                           &constants);
        constexpr auto side = static_cast<std::uint32_t>(GlobalIlluminationRenderer::voxelSide);
        vkCmdDraw(commands, side * side * 6, 3, 0, 0);
    }
}

} // namespace devex::render::vulkan
