#include "RenderBackend.hpp"
#if DEVEX_RENDERER_VULKAN
#include "vulkan/VulkanRenderer.hpp"
#endif
#if DEVEX_RENDERER_WEBGPU
#include "webgpu/WebGpuRenderer.hpp"
#endif
#if DEVEX_RENDERER_OPENGL
#include "opengl/GlRenderer.hpp"
#endif

#include <devex/core/Assert.hpp>
#include <devex/core/Log.hpp>
#include <devex/render/Renderer.hpp>

#if defined(__ANDROID__)
#include <sys/system_properties.h>
#endif

#include <string>
#include <string_view>
#include <utility>

namespace devex::render {

namespace {

#if DEVEX_RENDERER_VULKAN
[[maybe_unused]] constexpr bool hasVulkan = true;
#else
[[maybe_unused]] constexpr bool hasVulkan = false;
#endif

// What a developer asks of a phone, to try OpenGL ES on one that has Vulkan 1.3:
// adb shell setprop debug.devex.renderer opengl
[[nodiscard]] std::string askedRenderer()
{
#if defined(__ANDROID__)
    char value[PROP_VALUE_MAX]{};
    return __system_property_get("debug.devex.renderer", value) > 0 ? std::string(value) : std::string{};
#else
    return {};
#endif
}

} // namespace

void setSurface(MaterialDesc& material, const asset::PackedSurface& surface, const std::function<TextureHandle(asset::AssetId)>& textureOf)
{
    material.features = surface.features;
    material.parameters.clear();
    material.textures.clear();
    if (surface.features == 0)
    {
        return;
    }
    // Where the uniforms of a shader would go: its numbers, then a slot a texture.
    material.parameters.assign(surface.numbers.begin(), surface.numbers.end());
    material.parameters.resize(asset::surfaceSlots, math::Vec4{0.0f});
    for (std::size_t index = 0; index < surface.textures.size(); ++index)
    {
        material.textures.push_back({
            .slot = static_cast<std::uint32_t>(asset::surfaceNumberSlots + index),
            .texture = surface.textures[index].isValid() ? textureOf(surface.textures[index]) : TextureHandle{},
            .fallback = index == asset::surfaceDetailNormal ? TextureFallback::Normal : TextureFallback::White,
        });
    }
}

#if defined(__EMSCRIPTEN__) && !DEVEX_RENDERER_WEBGPU
// A player without WebGPU draws with WebGL2 at once.
void requestBrowserDevice(std::function<void(core::Result<void>)> ready)
{
    ready(core::makeError(core::ErrorCode::Unsupported, "this player draws without WebGPU"));
}

bool browserDeviceReady() noexcept
{
    return false;
}
#endif

RenderApi Renderer::chooseApi(const platform::Platform& platform, bool openGlFallback)
{
    static_cast<void>(platform);
    static_cast<void>(openGlFallback);
    const std::string asked = askedRenderer();
    static_cast<void>(asked);
#if defined(__EMSCRIPTEN__)
    // A browser draws with WebGPU where it gave its GPU, and with WebGL2, which every browser has, otherwise.
#if DEVEX_RENDERER_WEBGPU
    if (browserDeviceReady())
    {
        return RenderApi::WebGpu;
    }
#endif
#if DEVEX_RENDERER_OPENGL
    return RenderApi::OpenGl;
#else
    return RenderApi::WebGpu;
#endif
#else
#if DEVEX_RENDERER_OPENGL
    if (asked == "opengl")
    {
        return RenderApi::OpenGl;
    }
#endif
#if DEVEX_RENDERER_VULKAN
    const core::Result<void> probed = vulkan::VulkanRenderer::probe(platform);
    if (probed)
    {
        return RenderApi::Vulkan;
    }
#if DEVEX_RENDERER_OPENGL
    if (openGlFallback)
    {
        DEVEX_LOG_WARNING("Vulkan cannot draw here ({}): drawing with OpenGL", probed.error());
        return RenderApi::OpenGl;
    }
#endif
    return RenderApi::Vulkan;
#else
    return RenderApi::Automatic;
#endif
#endif
}

core::Result<Renderer> Renderer::create(const platform::Platform& platform,
                                        platform::Window& window, const RendererConfig& config)
{
#if DEVEX_RENDERER_OPENGL
    // Where Renderer::chooseApi took it, or when asked.
    if (config.api == RenderApi::OpenGl)
    {
        core::Result<std::unique_ptr<opengl::GlRenderer>> implementation = opengl::GlRenderer::create(platform, window, config);
        if (!implementation)
        {
            return std::unexpected(implementation.error());
        }
        return Renderer(std::unique_ptr<RenderBackend>(std::move(*implementation)));
    }
#endif
#if DEVEX_RENDERER_WEBGPU
    const auto webGpu = [&]() -> core::Result<Renderer> {
        core::Result<std::unique_ptr<webgpu::WebGpuRenderer>> implementation = webgpu::WebGpuRenderer::create(platform, window, config);
        if (!implementation)
        {
            return std::unexpected(implementation.error());
        }
        return Renderer(std::unique_ptr<RenderBackend>(std::move(*implementation)));
    };
    // WebGPU when asked, or when there is no Vulkan: in a browser.
    if (config.api == RenderApi::WebGpu || (config.api == RenderApi::Automatic && !hasVulkan))
    {
        return webGpu();
    }
#endif
#if DEVEX_RENDERER_VULKAN
    if (config.api != RenderApi::WebGpu && config.api != RenderApi::OpenGl)
    {
        core::Result<std::unique_ptr<vulkan::VulkanRenderer>> implementation =
            vulkan::VulkanRenderer::create(platform, window, config);
        if (!implementation)
        {
            return std::unexpected(implementation.error());
        }
        return Renderer(std::unique_ptr<RenderBackend>(std::move(*implementation)));
    }
#endif
    static_cast<void>(platform);
    static_cast<void>(window);
    return core::makeError(core::ErrorCode::Unsupported, "this build of Devex has no renderer for {}",
                           config.api == RenderApi::WebGpu   ? "WebGPU"
                           : config.api == RenderApi::OpenGl ? "OpenGL"
                                                             : "this platform");
}

Renderer::Renderer(std::unique_ptr<RenderBackend> implementation) noexcept
    : m_implementation(std::move(implementation))
{
}

Renderer::Renderer(Renderer&& other) noexcept = default;
Renderer& Renderer::operator=(Renderer&& other) noexcept = default;
Renderer::~Renderer() = default;

const GpuInfo& Renderer::gpu() const noexcept
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->gpu();
}

PresentMode Renderer::presentMode() const noexcept
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->presentMode();
}

void Renderer::setPresentMode(PresentMode mode)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    m_implementation->setPresentMode(mode);
}

core::Result<std::uint32_t> Renderer::addWindowTarget(platform::Window& window)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->addWindowTarget(window);
}

void Renderer::removeWindowTarget(std::uint32_t target)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    m_implementation->removeWindowTarget(target);
}

core::Result<std::string> Renderer::describeGraphics() const
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->describeGraphics();
}

core::Result<std::string> Renderer::describeGraphicsWithoutRenderer(const platform::Platform& platform, platform::Window& window)
{
#if DEVEX_RENDERER_VULKAN
    return vulkan::VulkanRenderer::describeGraphicsWithoutRenderer(platform, window);
#else
    static_cast<void>(platform);
    static_cast<void>(window);
    return core::makeError(core::ErrorCode::Unsupported, "this platform has no renderer yet");
#endif
}

core::Result<MeshHandle> Renderer::createMesh(const asset::MeshData& mesh)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->createMesh(mesh);
}

core::Result<void> Renderer::updateMesh(MeshHandle mesh, std::span<const asset::Vertex> vertices, float reach)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->updateMesh(mesh, vertices, reach);
}

bool Renderer::isReady(MeshHandle mesh) const noexcept
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->isReady(mesh);
}

bool Renderer::isReady(TextureHandle texture) const noexcept
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->isReady(texture);
}

void Renderer::destroyMesh(MeshHandle mesh)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    m_implementation->destroyMesh(mesh);
}

std::uint32_t Renderer::submeshCount(MeshHandle mesh) const noexcept
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->submeshCount(mesh);
}

core::Result<TextureHandle> Renderer::createTexture(const asset::TextureData& texture)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->createTexture(texture);
}

void Renderer::destroyTexture(TextureHandle texture)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    m_implementation->destroyTexture(texture);
}

core::Result<void> Renderer::updateTexture(TextureHandle texture, std::uint32_t top, std::uint32_t height,
                                           std::span<const std::byte> rows)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->updateTexture(texture, top, height, rows);
}

core::Result<ReflectionProbeHandle> Renderer::createReflectionProbe(const asset::ReflectionProbeData& probe)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->createReflectionProbe(probe);
}

void Renderer::destroyReflectionProbe(ReflectionProbeHandle probe)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    m_implementation->destroyReflectionProbe(probe);
}

core::Result<IrradianceVolumeHandle> Renderer::createIrradianceVolume(const asset::IrradianceVolumeData& volume)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->createIrradianceVolume(volume);
}

void Renderer::destroyIrradianceVolume(IrradianceVolumeHandle volume)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    m_implementation->destroyIrradianceVolume(volume);
}

MaterialHandle Renderer::createMaterial(const MaterialDesc& material)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->createMaterial(material);
}

void Renderer::updateMaterial(MaterialHandle handle, const MaterialDesc& material)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    m_implementation->updateMaterial(handle, material);
}

void Renderer::destroyMaterial(MaterialHandle material)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    m_implementation->destroyMaterial(material);
}

core::Result<ShaderHandle> Renderer::createShader(const asset::ShaderData& shader)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->createShader(shader);
}

core::Result<void> Renderer::updateShader(ShaderHandle handle, const asset::ShaderData& shader)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->updateShader(handle, shader);
}

void Renderer::destroyShader(ShaderHandle shader)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    m_implementation->destroyShader(shader);
}

RenderWorld& Renderer::beginFrame() noexcept
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->beginFrame();
}

void Renderer::resetSceneHistory() noexcept
{
    DEVEX_ASSERT(m_implementation != nullptr);
    m_implementation->resetSceneHistory();
}

core::Result<void> Renderer::endFrame()
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->endFrame();
}

std::vector<PickResult> Renderer::takePickResults()
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->takePickResults();
}

std::uint64_t Renderer::requestCapture(std::uint32_t maxWidth, std::uint32_t maxHeight)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->requestCapture(maxWidth, maxHeight, std::nullopt);
}

std::uint64_t Renderer::requestViewCapture(std::uint32_t view, std::uint32_t maxWidth, std::uint32_t maxHeight)
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->requestCapture(maxWidth, maxHeight, view);
}

std::uint64_t Renderer::requestWindowCapture()
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->requestWindowCapture();
}

std::vector<CapturedImage> Renderer::takeCaptures()
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->takeCaptures();
}

RendererStats Renderer::stats() const noexcept
{
    DEVEX_ASSERT(m_implementation != nullptr);
    return m_implementation->stats();
}

} // namespace devex::render
