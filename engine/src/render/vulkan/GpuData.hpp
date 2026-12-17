#pragma once

#include "Vulkan.hpp"
#include "../GpuTypes.hpp"

#include <devex/math/Math.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

// CPU mirrors of the structures read by shaders/common.slang and the passes. Every member sits at
// the same offset in the C++ and Slang layouts, which the static assertions below keep true.
namespace devex::render::vulkan {

// An irradiance volume of the frame, in the space of its box.
struct GpuIrradianceVolume
{
    // From the world into the box, in meters along its axes, from its center.
    math::Mat4 worldToBox{1.0f};
    math::Vec3 halfSize{0.0f};
    float blendDistance = 0.0f;
    std::uint32_t countX = 2;
    std::uint32_t countY = 2;
    std::uint32_t countZ = 2;
    float intensity = 1.0f;
    // Seven groups of four numbers a probe: its 27 coefficients, and one unused.
    VkDeviceAddress probes = 0;
    // How far a surface reads the volume off itself along its normal, in cells of the grid.
    float normalBias = 0.0f;
    float padding = 0.0f;
};

// The groups of four numbers each probe of a volume takes.
inline constexpr std::uint32_t irradianceProbeVectors = 7;

inline constexpr std::uint32_t sunEnabledFlag = 1;
inline constexpr std::uint32_t sunCastsShadowsFlag = 2;
// Blended surfaces tint the shadows of the frame, of the sun and of the local lights.
inline constexpr std::uint32_t shadowsTintedFlag = 4;
// The surfaces send each other light.
inline constexpr std::uint32_t globallyLitFlag = 8;

struct GpuSceneData
{
    math::Mat4 viewProjection{1.0f};
    math::Mat4 view{1.0f};
    math::Mat4 skyInverseViewProjection{1.0f};
    math::Vec3 cameraPosition{0.0f};
    float exposure = 1.0f;
    math::Vec3 sunDirection{0.0f, -1.0f, 0.0f};
    std::uint32_t sunFlags = 0;
    math::Vec3 sunIlluminance{0.0f};
    float environmentIntensity = 0.0f;
    math::Vec3 environmentColor{1.0f};
    float environmentRotation = 0.0f;
    math::Vec4 cascadeSplits{0.0f};
    math::Vec4 cascadeTexelSizes{0.0f};
    std::array<math::Mat4, 4> cascadeViewProjections{};
    float shadowDistance = 0.0f;
    float specularMipCount = 1.0f;
    float viewportWidth = 1.0f;
    float viewportHeight = 1.0f;
    std::uint32_t clusterCountX = 1;
    std::uint32_t clusterCountY = 1;
    std::uint32_t clusterCountZ = 1;
    std::uint32_t lightCount = 0;
    float clusterSliceScale = 0.0f;
    float clusterSliceBias = 0.0f;
    // Seconds since the renderer started, the TIME of shaders, and on the previous frame.
    float time = 0.0f;
    float previousTime = 0.0f;
    VkDeviceAddress materials = 0;
    VkDeviceAddress lights = 0;
    VkDeviceAddress clusters = 0;
    VkDeviceAddress clusterLights = 0;
    // Maps the pixel requested for picking to the whole 1x1 pick target.
    math::Mat4 pickViewProjection{1.0f};
    // The same view and projection without the jitter of the temporal antialiasing, and the one of
    // the previous frame: what lies between them is the motion of a pixel.
    math::Mat4 unjitteredViewProjection{1.0f};
    math::Mat4 previousViewProjection{1.0f};
    // Takes a point of clip space back to the world, without the jitter.
    math::Mat4 inverseViewProjection{1.0f};
    // The views the local lights were given in the shadow atlas.
    VkDeviceAddress shadowViews = 0;
    // The uniforms of the materials drawn by shaders of projects, four numbers a slot.
    VkDeviceAddress materialParameters = 0;
    // The values objects give the instance uniforms of their shaders, four numbers each.
    VkDeviceAddress instanceParameters = 0;
    // The reflection probes of the frame, the smallest first.
    VkDeviceAddress reflectionProbes = 0;
    std::uint32_t reflectionProbeCount = 0;
    // The irradiance volumes of the frame, the smallest first.
    std::uint32_t irradianceVolumeCount = 0;
    VkDeviceAddress irradianceVolumes = 0;
    // The air and the fog of the frame, and which of them there are (atmosphereAir, atmosphereFog).
    VkDeviceAddress atmosphere = 0;
    std::uint32_t atmosphereFlags = 0;
    std::uint32_t padding = 0;
    // Add to raster NDC before unprojecting depth with inverseViewProjection.
    math::Vec2 projectionJitter{0.0f};
    // The tangent of half the angle the sun takes in the sky, 0 for shadows that stay sharp; and the number of the frame where
    // the temporal antialiasing mixes the frames.
    float sunSoftness = 0.0f;
    float mixedFrame = 0.0f;
    // The decals of the frame, and for every cluster the range of `clusterDecals` that indexes those
    // touching it, laid out as the clusters of the lights.
    VkDeviceAddress decals = 0;
    VkDeviceAddress decalClusters = 0;
    VkDeviceAddress clusterDecals = 0;
    std::uint32_t decalCount = 0;
    std::uint32_t decalPadding = 0;
    // The volumetric fog of the frame, when atmosphereFlags has atmosphereVolumetricFog.
    VkDeviceAddress volumetricFog = 0;
    // The reflections of the screen, as shaders/pbr.slang reads them: no steps turn them off.
    std::uint32_t screenReflectionSteps = 0;
    std::uint32_t screenReflectionLevels = 1;
    float screenReflectionIntensity = 0.0f;
    float screenReflectionFadeIn = 0.0f;
    float screenReflectionFadeOut = 0.0f;
    float screenReflectionTolerance = 0.0f;
    float screenReflectionExposure = 1.0f;
    std::uint32_t screenReflectionFrame = 0;
    // The light the surfaces send each other, when sunFlags has globallyLitFlag.
    VkDeviceAddress globalIllumination = 0;
};

// A cascade of voxels and its probes, as shaders/global_illumination.slang reads it.
struct GpuVoxelCascade
{
    math::Vec3 origin{0.0f};
    float cellSize = 0.2f;
    // The first of its probes, numbered across the world.
    math::IVec3 firstProbe{0};
    std::uint32_t padding0 = 0;
    VkDeviceAddress bricks = 0;
    VkDeviceAddress blocks = 0;
    VkDeviceAddress faces = 0;
    VkDeviceAddress surfaces = 0;
    VkDeviceAddress emissions = 0;
    VkDeviceAddress lights = 0;
    VkDeviceAddress probes = 0;
    std::uint32_t padding1[2] = {};
};
static_assert(sizeof(GpuVoxelCascade) == 96);

inline constexpr std::uint32_t maxVoxelCascades = 6;

struct GpuGlobalIllumination
{
    std::array<GpuVoxelCascade, maxVoxelCascades> cascades{};
    std::uint32_t cascadeCount = 0;
    float energy = 1.0f;
    float normalBias = 0.25f;
    float bounce = 1.0f;
    // The rows of the matrix that turns the rays of the probes.
    std::array<math::Vec4, 3> turn{};
    std::uint32_t raysPerThread = 2;
    std::uint32_t readsSky = 1;
    std::uint32_t padding[2] = {};
};
static_assert(offsetof(GpuGlobalIllumination, cascadeCount) == 576);
static_assert(offsetof(GpuGlobalIllumination, turn) == 592);
static_assert(sizeof(GpuGlobalIllumination) == 656);

// The volumetric fog of the frame, as shaders/fog.slang and common.slang read it.
struct GpuVolumetricFog
{
    math::Vec3 albedo{1.0f};
    float density = 0.0f;
    math::Vec3 emission{0.0f};
    float anisotropy = 0.2f;
    float length = 64.0f;
    float detailSpread = 2.0f;
    float skyAffect = 1.0f;
    // The share of the reprojected previous frames kept; 0 when there is nothing to reproject.
    float temporalAmount = 0.0f;
    // The froxels: across, up, and slices along the view.
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t depth = 0;
    std::uint32_t volumeCount = 0;
    VkDeviceAddress volumes = 0;
    // Where this frame samples each froxel along the view, from 0 to 1: a sequence the reprojection
    // averages.
    float jitter = 0.5f;
    // How much the light of the sky lights the fog (skyAffect is how much the fog veils the sky).
    float ambientInject = 0.0f;
};


inline constexpr std::uint32_t atmosphereAir = 1;
inline constexpr std::uint32_t atmosphereFog = 2;
inline constexpr std::uint32_t atmosphereVolumetricFog = 4;

struct TerrainPushConstants
{
    VkDeviceAddress scene = 0;
    VkDeviceAddress terrain = 0;
    VkDeviceAddress nodes = 0;
    VkDeviceAddress tiles = 0;
    std::uint32_t cascade = 0;
    std::uint32_t gridCells = 0;
    std::uint32_t bladesPerTile = 0;
    float bladeWidthScale = 1.0f;
};
static_assert(sizeof(TerrainPushConstants) == 48);

struct DrawPushConstants
{
    VkDeviceAddress scene = 0;
    VkDeviceAddress vertices = 0;
    math::Mat4 world{1.0f};
    std::uint32_t material = 0;
    std::uint32_t cascade = 0;
    // Written by the pick pass.
    std::uint32_t objectId = 0;
    // Whether the vertices follow the bones below rather than the world matrix. Shaders read the
    // flag instead of comparing the addresses, which would need 64-bit integers in SPIR-V.
    std::uint32_t skinned = 0;
    VkDeviceAddress skin = 0;
    VkDeviceAddress bones = 0;
    // Where the values of the instance uniforms of the instance start in
    // GpuSceneData::instanceParameters, or noInstanceParameters.
    std::uint32_t instanceParameters = 0xFFFFFFFFU;
    // How many vertices past the first the GpuVertexExtra start, or 0 for a mesh without any.
    std::uint32_t extras = 0;
    std::uint32_t padding1 = 0;
    std::uint32_t padding2 = 0;
};

// The prepass also needs where the instance stood on the previous frame. Vulkan 1.4 guarantees
// 256 bytes of push constants, which these fit in.
struct PrepassPushConstants
{
    DrawPushConstants draw;
    math::Mat4 previousWorld{1.0f};
    VkDeviceAddress previousBones = 0;
};

// An instance the GPU culls and draws, as shaders/geometry.slang reads it.
struct GpuInstance
{
    math::Mat4 world{1.0f};
    // Where it stood on the previous frame, for the motion of its pixels.
    math::Mat4 previousWorld{1.0f};
    // The box of its mesh, in the space of the mesh.
    math::Vec3 boundsMin{0.0f};
    std::uint32_t objectId = 0;
    math::Vec3 boundsMax{0.0f};
    // Its batch: the submesh, the material and the sides drawn.
    std::uint32_t batch = 0;
    VkDeviceAddress vertices = 0;
    // The views it is culled in: cullCamera, cullShadows.
    std::uint32_t flags = 0;
    // As DrawPushConstants::extras.
    std::uint32_t extras = 0;
    VkDeviceAddress skinnedVertices = 0;
    VkDeviceAddress skinnedBounds = 0;
};

inline constexpr std::uint32_t cullCamera = 1;
inline constexpr std::uint32_t cullShadows = 2;
inline constexpr std::uint32_t cullSeed = 4;
inline constexpr std::uint32_t cullSkinned = 8;

struct GpuSkinJob
{
    VkDeviceAddress vertices = 0;
    VkDeviceAddress skin = 0;
    VkDeviceAddress bones = 0;
    VkDeviceAddress previousBones = 0;
    VkDeviceAddress output = 0;
    VkDeviceAddress bounds = 0;
    math::Mat4 world{1.0f};
    math::Mat4 previousWorld{1.0f};
    std::uint32_t vertexCount = 0;
    std::uint32_t padding0 = 0;
    std::uint32_t padding1 = 0;
    std::uint32_t padding2 = 0;
};

struct SkinningPushConstants
{
    VkDeviceAddress jobs = 0;
    std::uint32_t jobCount = 0;
    std::uint32_t dispatchWidth = 0;
};

struct CullPushConstants
{
    VkDeviceAddress instances = 0;
    VkDeviceAddress views = 0;
    VkDeviceAddress commands = 0;
    VkDeviceAddress visible = 0;
    std::uint32_t instanceCount = 0;
    std::uint32_t batchCount = 0;
    std::uint32_t seedsOnly = 0;
    std::uint32_t padding = 0;
    VkDeviceAddress states = 0;
};

// The depth pyramid is a buffer of consecutive levels, each a ceil-halving of the previous one.
// Its first level reduces the full depth image, and subsequent levels read the preceding range.
struct DepthReducePushConstants
{
    VkDeviceAddress pyramid = 0;
    std::uint32_t sourceOffset = 0;
    std::uint32_t targetOffset = 0;
    std::uint32_t sourceWidth = 0;
    std::uint32_t sourceHeight = 0;
    std::uint32_t firstLevel = 0;
    std::uint32_t padding = 0;
};

struct OcclusionPushConstants
{
    VkDeviceAddress instances = 0;
    VkDeviceAddress views = 0;
    VkDeviceAddress commands = 0;
    VkDeviceAddress visible = 0;
    VkDeviceAddress states = 0;
    VkDeviceAddress pyramid = 0;
    VkDeviceAddress scene = 0;
    std::uint32_t instanceCount = 0;
    std::uint32_t batchCount = 0;
    std::uint32_t deferredView = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t padding = 0;
};

// What the draws of the culled instances read, with the material of their batch.
struct InstancedPushConstants
{
    VkDeviceAddress scene = 0;
    VkDeviceAddress instances = 0;
    VkDeviceAddress visible = 0;
    std::uint32_t cascade = 0;
    std::uint32_t material = 0;
};

struct OverlayPushConstants
{
    VkDeviceAddress scene = 0;
    VkDeviceAddress vertices = 0;
    math::Vec4 outlineColor{1.0f};
    float depthScale = 1.0f;
    float lineWidth = 1.5f;
    float viewportWidth = 1.0f;
    float viewportHeight = 1.0f;
    math::Vec4 depthPlane{0.0f};
    math::Vec2 jitter{0.0f};
    math::Vec2 padding{0.0f};
};

struct UiPushConstants
{
    VkDeviceAddress vertices = 0;
    VkDeviceAddress indices = 0;
    math::Vec2 inverseViewport{0.0f};
    std::uint32_t kind = 0;
    std::uint32_t texture = 0;
    math::Vec4 rect{0.0f};
    float radius = 0.0f;
    float sharpness = 1.0f;
    // 1 to write colours encoded for the display, blended in display space as the tools blend them.
    std::uint32_t displaySpace = 0;
    float padding1 = 0.0f;
};

// The flags of ParticlePushConstants.
inline constexpr std::uint32_t particleAdditive = 1;
inline constexpr std::uint32_t particleLit = 2;

struct ParticlePushConstants
{
    VkDeviceAddress scene = 0;
    VkDeviceAddress particles = 0;
    VkDeviceAddress points = 0;
    // Ribbons: the index of the point each segment starts at.
    VkDeviceAddress segments = 0;
    std::uint32_t first = 0;
    std::uint32_t facing = 0;
    std::uint32_t flags = 0;
    // An index of the texture array, or noTexture for a soft disc and plain ribbons.
    std::uint32_t texture = 0;
    math::Vec2 sheet{1.0f};
    float softness = 0.0f;
    // The material whose shader draws them, for the uniforms of a shader of a project.
    std::uint32_t material = 0;
};



// At most this many 2D lights shine in a frame, and this many of them cast shadows.

struct SpritePushConstants
{
    VkDeviceAddress scene = 0;
    VkDeviceAddress sprites = 0;
    // The 2D lights of the frame, and the distances of their shadows.
    VkDeviceAddress lights2D = 0;
    VkDeviceAddress shadows2D = 0;
    // The tint of the canvas, over every sprite that is not unshaded.
    math::Vec4 canvasModulate{1.0f};
    // The first sprite of the draw, in the buffer the frame sorted them into.
    std::uint32_t first = 0;
    std::uint32_t lightCount = 0;
    // How many distances each shadowed light keeps.
    std::uint32_t shadowResolution = 0;
    std::uint32_t padding = 0;
};

struct SkyPushConstants
{
    VkDeviceAddress scene = 0;
    // The material of a sky shader of a project.
    std::uint32_t material = 0;
    std::uint32_t padding = 0;
};

struct AoPushConstants
{
    VkDeviceAddress scene = 0;
    float radius = 0.5f;
    float intensity = 1.0f;
    float frame = 0.0f;
    float padding = 0.0f;
};

struct TaaPushConstants
{
    float blend = 0.9f;
    float historyValid = 0.0f;
    float texelWidth = 0.0f;
    float texelHeight = 0.0f;
    VkDeviceAddress scene = 0;
    math::Vec2 padding{0.0f};
    math::Mat4 previousSkyViewProjection{1.0f};
};

struct BloomPushConstants
{
    std::uint32_t source = 0;
    float texelWidth = 0.0f;
    float texelHeight = 0.0f;
    float strength = 1.0f;
};

struct TonemapPushConstants
{
    std::uint32_t tonemapper = 0;
    // How much of the bloom is added to the image; 0 leaves it alone.
    float bloom = 0.0f;
    float vignette = 0.0f;
    float grain = 0.0f;
    float chromatic = 0.0f;
    float time = 0.0f;
    std::uint32_t colorTable = 0;
    float colorTableSize = 0.0f;
    // The size of the image drawn into, smaller than the scene for a capture.
    float targetWidth = 0.0f;
    float targetHeight = 0.0f;
    // 1 when the image drawn into does not encode sRGB itself, as the swapchain of some displays.
    std::uint32_t encode = 0;
    // The colour grading; see shaders/tonemap.slang.
    float saturation = 1.0f;
    float contrast = 1.0f;
    float filterRed = 1.0f;
    float filterGreen = 1.0f;
    float filterBlue = 1.0f;
    float balanceLong = 1.0f;
    float balanceMedium = 1.0f;
    float balanceShort = 1.0f;
    // The corner of the rectangle of the image the scene is stretched over, and whether its pixels are stretched as
    // squares rather than blended.
    float originX = 0.0f;
    float originY = 0.0f;
    std::uint32_t nearest = 0;
    // The colour shown as it is where nothing of the scene was drawn, when clearShown is 1, and FXAA.
    float clearRed = 0.0f;
    float clearGreen = 0.0f;
    float clearBlue = 0.0f;
    std::uint32_t clearShown = 0;
    std::uint32_t screenAntialiasing = 0;
};

// What the passes of the depth of field and the motion blur need; see shaders/lens.slang.
struct LensPushConstants
{
    VkDeviceAddress scene = 0;
    float targetWidth = 1.0f;
    float targetHeight = 1.0f;
    float imageWidth = 1.0f;
    float imageHeight = 1.0f;
    float aperture = 0.0f;
    float focalLength = 0.05f;
    float focusDistance = 10.0f;
    float amount = 0.0f;
    float maxRadius = 0.0f;
    std::uint32_t autoFocus = 0;
    float shutter = 0.0f;
    float tileSize = 16.0f;
    std::uint32_t fromDepthOfField = 0;
    std::uint32_t frame = 0;
};

struct LuminancePushConstants
{
    VkDeviceAddress output = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
};

struct BakePushConstants
{
    std::uint32_t size = 0;
    float roughness = 0.0f;
    std::uint32_t sampleCount = 0;
    float sourceLod = 0.0f;
    float sourceSize = 0.0f;
    float padding = 0.0f;
};

static_assert(offsetof(GpuSceneData, cameraPosition) == 192);
static_assert(offsetof(GpuSceneData, sunDirection) == 208);
static_assert(offsetof(GpuSceneData, environmentColor) == 240);
static_assert(offsetof(GpuSceneData, cascadeSplits) == 256);
static_assert(offsetof(GpuSceneData, cascadeViewProjections) == 288);
static_assert(offsetof(GpuSceneData, shadowDistance) == 544);
static_assert(offsetof(GpuSceneData, clusterCountX) == 560);
static_assert(offsetof(GpuSceneData, clusterSliceScale) == 576);
static_assert(offsetof(GpuSceneData, materials) == 592);
static_assert(offsetof(GpuSceneData, pickViewProjection) == 624);
static_assert(offsetof(GpuSceneData, unjitteredViewProjection) == 688);
static_assert(offsetof(GpuSceneData, materialParameters) == 888);
static_assert(offsetof(GpuSceneData, instanceParameters) == 896);
static_assert(offsetof(GpuSceneData, reflectionProbes) == 904);
static_assert(offsetof(GpuSceneData, irradianceVolumes) == 920);
static_assert(offsetof(GpuSceneData, atmosphere) == 928);
static_assert(offsetof(GpuSceneData, projectionJitter) == 944);
static_assert(offsetof(GpuSceneData, decals) == 960);
static_assert(offsetof(GpuSceneData, decalCount) == 984);
static_assert(offsetof(GpuSceneData, volumetricFog) == 992);
static_assert(offsetof(GpuSceneData, screenReflectionSteps) == 1000);
static_assert(offsetof(GpuSceneData, globalIllumination) == 1032);
static_assert(sizeof(GpuSceneData) == 1040);
static_assert(offsetof(GpuVolumetricFog, width) == 48);
static_assert(offsetof(GpuVolumetricFog, volumes) == 64);
static_assert(sizeof(GpuVolumetricFog) == 80);
static_assert(offsetof(TaaPushConstants, previousSkyViewProjection) == 32);
static_assert(sizeof(TaaPushConstants) == 96);
static_assert(sizeof(GpuIrradianceVolume) == 112);
static_assert(offsetof(GpuIrradianceVolume, probes) == 96);

// Vulkan guarantees 128 bytes of push constants on every device.
static_assert(sizeof(DrawPushConstants) == 128);
static_assert(offsetof(DrawPushConstants, instanceParameters) == 112);
static_assert(offsetof(PrepassPushConstants, previousWorld) == 128);
static_assert(offsetof(DrawPushConstants, world) == 16);
static_assert(offsetof(DrawPushConstants, material) == 80);
static_assert(offsetof(DrawPushConstants, objectId) == 88);
static_assert(offsetof(DrawPushConstants, skin) == 96);
static_assert(offsetof(DrawPushConstants, bones) == 104);
static_assert(offsetof(OverlayPushConstants, depthScale) == 32);
static_assert(offsetof(OverlayPushConstants, depthPlane) == 48);
static_assert(offsetof(OverlayPushConstants, jitter) == 64);
static_assert(sizeof(OverlayPushConstants) == 80);
static_assert(sizeof(ParticlePushConstants) == 64);
static_assert(sizeof(SpritePushConstants) == 64);
static_assert(sizeof(LuminancePushConstants) == 16);
static_assert(sizeof(GpuInstance) == 192);
static_assert(offsetof(GpuInstance, skinnedVertices) == 176);
static_assert(sizeof(GpuSkinJob) == 192);
static_assert(offsetof(GpuSkinJob, world) == 48);
static_assert(offsetof(GpuSkinJob, vertexCount) == 176);
static_assert(sizeof(SkinningPushConstants) == 16);
static_assert(offsetof(GpuInstance, boundsMin) == 128);
static_assert(offsetof(GpuInstance, boundsMax) == 144);
static_assert(offsetof(GpuInstance, vertices) == 160);
static_assert(offsetof(GpuInstance, batch) == 156);
static_assert(offsetof(GpuInstance, flags) == 168);
static_assert(sizeof(CullPushConstants) == 56);
static_assert(sizeof(DepthReducePushConstants) == 32);
static_assert(sizeof(OcclusionPushConstants) == 80);
static_assert(sizeof(InstancedPushConstants) == 32);
static_assert(sizeof(VkDrawIndexedIndirectCommand) == 20);
static_assert(sizeof(BakePushConstants) == 24);

} // namespace devex::render::vulkan
