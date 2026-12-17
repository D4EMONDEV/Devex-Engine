#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/MaterialData.hpp>
#include <devex/asset/IrradianceVolumeData.hpp>
#include <devex/asset/MeshData.hpp>
#include <devex/asset/ReflectionProbeData.hpp>
#include <devex/asset/ShaderData.hpp>
#include <devex/asset/TextureData.hpp>
#include <devex/core/Assert.hpp>
#include <devex/core/Error.hpp>
#include <devex/platform/Platform.hpp>
#include <devex/platform/Window.hpp>
#include <devex/render/Gpu.hpp>
#include <devex/render/RenderWorld.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace devex::render {

enum class PresentMode : std::uint8_t
{
    // Waits for the display refresh: no tearing, lowest power. Always available.
    Fifo,
    // Replaces the queued image with the newest one: low latency without tearing.
    Mailbox,
    // Waits for the display, unless the frame is late: it then tears rather than waits a whole refresh.
    FifoRelaxed,
    // Presents as soon as possible: lowest latency, with tearing.
    Immediate,
};

[[nodiscard]] DEVEX_API std::string_view toString(PresentMode mode) noexcept;

// The API a renderer draws with.
enum class RenderApi : std::uint8_t
{
    // Vulkan where there is Vulkan, WebGPU in a browser.
    Automatic,
    Vulkan,
    // Dawn's WebGPU: in a browser, and on a computer built with DEVEX_WEBGPU, for its tests.
    WebGpu,
    // OpenGL 3.3, or OpenGL ES 3.0 with RendererConfig::openGlEs, into a window created with WindowConfig::openGl. It
    // draws the 2D and the interface so far, for its tests.
    OpenGl,
};

struct DEVEX_API RendererConfig
{
    std::string applicationName = "Devex";
    // Falls back to Fifo when the display does not support the requested mode.
    PresentMode presentMode = PresentMode::Fifo;
    // Case-insensitive part of the GPU name to use; empty selects the most capable GPU.
    std::string preferredGpu;
    // Enables the Khronos validation layer when the Vulkan SDK is installed.
    bool validation = core::assertsEnabled;
    // Directory of the compiled .spv shaders; empty uses "shaders" next to the executable.
    std::filesystem::path shaderDirectory;
    // What a frame copies to the GPU at most for the meshes and textures created since the
    // previous one. The first copy of a frame always goes, so that a larger texture never waits.
    std::uint64_t uploadBytesPerFrame = std::uint64_t{64} << 20;
    // The GPU culls the instances drawn by the standard materials and draws them by batches of the
    // same mesh, when the device can: the CPU then records a few draws rather than one per instance.
    // Off, or on a device without drawIndirectFirstInstance, the CPU culls and draws each.
    bool gpuCulling = true;
    // Tests the standard GPU instances against the current frame's hierarchical depth. Previously
    // hidden instances are tested again before drawing, so camera cuts and moving occluders are
    // safe.
    bool gpuOcclusion = true;
    // Prepares standard skinned meshes once in compute, then culls and draws their instances by
    // batches. Requires gpuCulling; off keeps skinning in each individual vertex draw.
    bool gpuSkinning = true;
    // Maximum projected simplification error in pixels. Zero keeps original geometry.
    float meshLodError = 1.0f;
    RenderApi api = RenderApi::Automatic;
    // With OpenGL on a computer, OpenGL ES 3.0 as a phone and a browser have it, where the driver offers it: for the tests.
    bool openGlEs = false;
    // With OpenGL and WebGPU, how many textures a fragment shader reads at most, under what the driver offers: for the tests, which see
    // what a phone or a browser draws with sixteen. 0 leaves the driver alone.
    std::uint32_t textureUnits = 0;
};

// What a sampler2D uniform samples while its texture is missing or still loading.
enum class TextureFallback : std::uint8_t
{
    White,
    Black,
    // A flat normal.
    Normal,
    // What was drawn before the blended surfaces, blurrier at every level, or its depth: never a texture of the project.
    Screen,
    Depth,
};

// A texture a uniform of a shader samples: the slot of the uniform in MaterialDesc::parameters.
struct DEVEX_API MaterialTexture
{
    std::uint32_t slot = 0;
    TextureHandle texture;
    TextureFallback fallback = TextureFallback::White;
};

// Parameters of a material, with textures already uploaded. Invalid or destroyed textures sample as
// white, or as a flat normal for the normal texture.
struct DEVEX_API MaterialDesc
{
    // Linear RGBA.
    math::Vec4 baseColorFactor{1.0f};
    TextureHandle baseColorTexture;
    float metallicFactor = 0.0f;
    float roughnessFactor = 1.0f;
    TextureHandle metallicRoughnessTexture;
    TextureHandle normalTexture;
    float normalScale = 1.0f;
    TextureHandle occlusionTexture;
    float occlusionStrength = 1.0f;
    math::Vec3 emissiveFactor{0.0f};
    TextureHandle emissiveTexture;
    asset::AlphaMode alphaMode = asset::AlphaMode::Opaque;
    float alphaCutoff = 0.5f;
    bool doubleSided = false;
    // What the standard surface does past the simple one (asset::surface), whose numbers and textures take the slots of
    // `parameters` and `textures` as asset::packSurface lays them; 0 leaves both unread.
    std::uint32_t features = 0;
    // A shader of the project that draws the material in place of the standard one, for what its
    // kind draws: meshes, sprites, particles or the sky. An invalid or destroyed shader, or one of
    // another kind than what the material draws, leaves the standard one.
    ShaderHandle shader;
    // The values of its uniforms, one slot each in the order of asset::ShaderData::parameters; the
    // slots it leaves out read zero. Textures take theirs from `textures`.
    std::vector<math::Vec4> parameters;
    std::vector<MaterialTexture> textures;
};

// Gives a material of the standard shader the details of its surface, its textures found by `textureOf`.
DEVEX_API void setSurface(MaterialDesc& material, const asset::PackedSurface& surface,
                          const std::function<TextureHandle(asset::AssetId)>& textureOf);

struct DEVEX_API RendererStats
{
    // Draw calls of the last presented frame.
    std::uint32_t drawCalls = 0;
    // Instances the frustums dropped, over every pass of the frame.
    std::uint32_t culledInstances = 0;
    // The main camera's standard GPU instances, read without waiting from a completed frame.
    std::uint32_t gpuInstancesTested = 0;
    std::uint32_t gpuFrustumCulled = 0;
    std::uint32_t gpuOccludedInstances = 0;
    // Unique mesh poses computed across all views of the frame, shared by their submeshes.
    std::uint32_t gpuSkinnedPoses = 0;
    std::uint64_t gpuSkinnedVertices = 0;
    // Per-view poses skipped before skinning, or reused from an earlier view (not submeshes).
    std::uint32_t gpuSkinningCulledPoses = 0;
    std::uint32_t gpuSkinningReusedPoses = 0;
    // Reserved output and bounds, over all views and frame contexts; excludes meshes and bones.
    std::uint64_t gpuSkinningBytes = 0;
    // Selected geometry across all views before visibility tests, counting submesh instances.
    std::uint32_t meshLodInstances = 0;
    std::uint64_t meshLodTrianglesSaved = 0;
    std::size_t meshCount = 0;
    std::size_t textureCount = 0;
    std::size_t materialCount = 0;
    std::size_t shaderCount = 0;
    std::uint32_t lightCount = 0;
    // Exposure of the last frame, including automatic exposure.
    float ev100 = 0.0f;
    math::Extent2D swapchainExtent;
    // The size the scene was drawn at: the viewport, or the swapchain.
    math::Extent2D sceneExtent;
    // Bytes of device-local memory used by the process, and how much it may use before the
    // operating system starts evicting memory.
    std::uint64_t gpuMemoryUsage = 0;
    std::uint64_t gpuMemoryBudget = 0;
    // Meshes and textures created and not yet copied to the GPU, and what the last frame copied.
    std::size_t pendingUploads = 0;
    std::uint64_t pendingUploadBytes = 0;
    std::uint64_t uploadedBytes = 0;
    // Passes of shadows (the cascades of the sun, the atlas of the local lights) the last frame
    // kept from the frame before rather than drawing them again: nothing they depend on changed.
    std::uint32_t keptShadowPasses = 0;
    // The light the surfaces send each other still follows a change: the frames that come differ from this one.
    bool globalIlluminationSettles = false;
};

// The renderer of an API, behind the facade.
class RenderBackend;

#if defined(__EMSCRIPTEN__)
// Asks the browser for its GPU for WebGPU, which answers once the page goes back to it: `ready` receives whether it gave
// one. A game draws with WebGPU where it did, and with WebGL2 otherwise. In a browser only.
DEVEX_API void requestBrowserDevice(std::function<void(core::Result<void>)> ready);
// Whether the browser gave its GPU for WebGPU.
[[nodiscard]] DEVEX_API bool browserDeviceReady() noexcept;
#endif

// Draws RenderWorld snapshots into a window. Only one renderer may exist at a time, and the
// window must outlive it.
class DEVEX_API Renderer
{
public:
    [[nodiscard]] static core::Result<Renderer> create(const platform::Platform& platform,
                                                       platform::Window& window,
                                                       const RendererConfig& config);
    // The API a renderer draws with on this machine, chosen before its window, which a phone makes for Vulkan or for
    // OpenGL ES, not both: Vulkan where a GPU has Vulkan 1.3 and what the renderer needs of it; otherwise OpenGL when
    // `openGlFallback`, as a game takes it and the editor does not. In a browser, WebGPU where it gave its GPU, WebGL2
    // otherwise. On Android, `adb shell setprop debug.devex.renderer opengl` chooses OpenGL ES.
    [[nodiscard]] static RenderApi chooseApi(const platform::Platform& platform, bool openGlFallback);

    Renderer(Renderer&& other) noexcept;
    Renderer& operator=(Renderer&& other) noexcept;
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    [[nodiscard]] const GpuInfo& gpu() const noexcept;
    // The present mode in use, which may differ from the requested one.
    [[nodiscard]] PresentMode presentMode() const noexcept;
    // Asks for another present mode, from the next frame.
    void setPresentMode(PresentMode mode);
    // Another window of the system to show an interface surface in, through RenderWorld::uiWindowImages. The window must
    // have been created with WindowConfig::vulkan and outlive what this gives, which removeWindowTarget ends.
    [[nodiscard]] core::Result<std::uint32_t> addWindowTarget(platform::Window& window);
    void removeWindowTarget(std::uint32_t target);
    // What the machine offers for drawing, in words, for a bug report.
    [[nodiscard]] core::Result<std::string> describeGraphics() const;
    // The same with no renderer: a machine that cannot make one is the first to need a report. Refused while a renderer
    // exists. The window must have been created with WindowConfig::vulkan.
    [[nodiscard]] static core::Result<std::string> describeGraphicsWithoutRenderer(const platform::Platform& platform,
                                                                                   platform::Window& window);

    // Creates the mesh at once; its data reaches the GPU with the next frames, within the upload
    // budget of each (RendererConfig::uploadBytesPerFrame). Until then it is not drawn.
    [[nodiscard]] core::Result<MeshHandle> createMesh(const asset::MeshData& mesh);
    // Gives the vertices of the mesh other places, as many as it has, for the next frame: a face that smiles. Its
    // triangles, its skin and its colours stay; its levels of detail go unused. `reach` is how far a vertex may be from
    // where createMesh had it, for what tells whether the mesh is in view.
    [[nodiscard]] core::Result<void> updateMesh(MeshHandle mesh, std::span<const asset::Vertex> vertices, float reach);
    // Whether the data of the mesh is on the GPU, so that it is drawn. False for a stale handle.
    [[nodiscard]] bool isReady(MeshHandle mesh) const noexcept;
    // Releases the mesh once no frame in flight uses it. Stale handles are ignored.
    void destroyMesh(MeshHandle mesh);
    // Zero for a stale handle.
    [[nodiscard]] std::uint32_t submeshCount(MeshHandle mesh) const noexcept;

    // Creates the texture with its mip levels at once; they reach the GPU as a mesh's data does.
    // Until then materials use the default texture, and interfaces leave out what it draws.
    [[nodiscard]] core::Result<TextureHandle> createTexture(const asset::TextureData& texture);
    [[nodiscard]] bool isReady(TextureHandle texture) const noexcept;
    // Releases the texture once no frame in flight uses it. Materials using it sample the
    // default texture from the next frame on. Stale handles are ignored.
    void destroyTexture(TextureHandle texture);
    // Replaces whole rows of the first level of a texture of one level, as the glyphs of fonts fill
    // their pages: they reach the GPU before the next frame draws, which keeps showing the texture
    // meanwhile. Only for uncompressed formats.
    [[nodiscard]] core::Result<void> updateTexture(TextureHandle texture, std::uint32_t top, std::uint32_t height,
                                                   std::span<const std::byte> rows);

    // Prefilters the reflections of a captured probe for every roughness, at once, as the sky's are.
    [[nodiscard]] core::Result<ReflectionProbeHandle> createReflectionProbe(const asset::ReflectionProbeData& probe);
    // Releases the probe once no frame in flight uses it. Stale handles are ignored.
    void destroyReflectionProbe(ReflectionProbeHandle probe);
    // Copies the light of the probes of a volume for the shaders, at once.
    [[nodiscard]] core::Result<IrradianceVolumeHandle> createIrradianceVolume(const asset::IrradianceVolumeData& volume);
    // Releases the volume once no frame in flight uses it. Stale handles are ignored.
    void destroyIrradianceVolume(IrradianceVolumeHandle volume);

    [[nodiscard]] MaterialHandle createMaterial(const MaterialDesc& material);
    // Changes a material from the next frame on. Stale handles are ignored.
    void updateMaterial(MaterialHandle handle, const MaterialDesc& material);
    void destroyMaterial(MaterialHandle material);

    // Builds the pipelines of a compiled shader of a project, for every pass its kind draws in.
    [[nodiscard]] core::Result<ShaderHandle> createShader(const asset::ShaderData& shader);
    // Replaces them, as a new import of the shader does: the materials using it draw with the new
    // ones from the next frame on. On failure the shader keeps its pipelines.
    [[nodiscard]] core::Result<void> updateShader(ShaderHandle handle, const asset::ShaderData& shader);
    // Releases the pipelines once no frame in flight uses them; materials using the shader then
    // draw with the standard one. Stale handles are ignored.
    void destroyShader(ShaderHandle shader);

    // Starts a frame with an empty snapshot to fill.
    [[nodiscard]] RenderWorld& beginFrame() noexcept;
    // A cut to another scene in the main image: discard temporal image/motion history and old
    // luminance measurements. The first measurement of the new scene sets exposure immediately.
    void resetSceneHistory() noexcept;
    // Draws and presents the snapshot. Skips the frame while the window has no drawable area.
    [[nodiscard]] core::Result<void> endFrame();

    // The answers to RenderWorld::pick received since the last call, oldest first. A request is
    // answered once the GPU has completed its frame, usually two frames later; a frame skipped
    // while the window has no drawable area drops its request.
    [[nodiscard]] std::vector<PickResult> takePickResults();

    // Asks for a picture of the next frame drawn, scaled down to fit the size and keeping the
    // shape of the scene, with the scene alone: no interface, no tools. Returns the request the
    // answer carries.
    [[nodiscard]] std::uint64_t requestCapture(std::uint32_t maxWidth, std::uint32_t maxHeight);
    // The same, of the RenderWorld::views entry of that id, the next frame that draws it.
    [[nodiscard]] std::uint64_t requestViewCapture(std::uint32_t view, std::uint32_t maxWidth, std::uint32_t maxHeight);
    // A picture of the whole window as the next frame presents it, interface and tools included, at
    // its size; an empty picture where the display cannot be read back.
    [[nodiscard]] std::uint64_t requestWindowCapture();
    // The pictures received since the last call, once the GPU has completed their frames, usually
    // two frames later.
    [[nodiscard]] std::vector<CapturedImage> takeCaptures();

    [[nodiscard]] RendererStats stats() const noexcept;

private:
    explicit Renderer(std::unique_ptr<RenderBackend> implementation) noexcept;

    std::unique_ptr<RenderBackend> m_implementation;
};

} // namespace devex::render
