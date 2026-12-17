#pragma once

#include <devex/core/Export.hpp>

#include <devex/core/SlotMap.hpp>
#include <devex/math/Math.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace devex::render {

struct MeshTag;
struct TextureTag;
struct MaterialTag;
struct ShaderTag;
struct ReflectionProbeTag;
struct IrradianceVolumeTag;
// Refers to a mesh uploaded with Renderer::createMesh.
using MeshHandle = core::Handle<MeshTag>;
// Refers to a texture uploaded with Renderer::createTexture.
using TextureHandle = core::Handle<TextureTag>;
// Refers to a material created with Renderer::createMaterial.
using MaterialHandle = core::Handle<MaterialTag>;
// Refers to a shader of a project created with Renderer::createShader.
using ShaderHandle = core::Handle<ShaderTag>;
// Refers to the reflections of a probe created with Renderer::createReflectionProbe.
using ReflectionProbeHandle = core::Handle<ReflectionProbeTag>;
// Refers to the light of a volume created with Renderer::createIrradianceVolume.
using IrradianceVolumeHandle = core::Handle<IrradianceVolumeTag>;

// How the jagged edges of the image are smoothed.
enum class Antialiasing : std::uint8_t
{
    None,
    // Every frame is drawn a fraction of a pixel aside and mixed with the previous ones.
    Temporal,
};

enum class Tonemapper : std::uint8_t
{
    AgX,
    PbrNeutral,
    Aces,
    None,
};

enum class Projection : std::uint8_t
{
    Perspective,
    // Things keep their size whatever their distance, as in 2D games.
    Orthographic,
};

struct DEVEX_API RenderCamera
{
    // World to view transform: the inverse of the camera's world transform.
    math::Mat4 view{1.0f};
    Projection projection = Projection::Perspective;
    float verticalFov = math::radians(60.0f);
    // Orthographic: half the height of the image, in meters.
    float orthographicSize = 5.0f;
    // Distance of the near plane. Depth is reversed: a perspective has no far plane and sees
    // infinitely far, an orthographic view stops at its far plane.
    float nearPlane = 0.1f;
    float farPlane = 1000.0f;
    // Exposure in photographic units: see Camera in the scene module.
    bool autoExposure = true;
    float ev100 = 14.0f;
    float exposureCompensation = 0.0f;
    float minEv100 = -2.0f;
    float maxEv100 = 18.0f;
    float adaptationSpeed = 1.5f;
    Tonemapper tonemapper = Tonemapper::AgX;
    Antialiasing antialiasing = Antialiasing::Temporal;
    // FXAA smooths the edges of the image as it is shown, as Godot's screen space antialiasing, with or without the
    // temporal antialiasing.
    bool fxaa = false;
    // Darkens the ambient light in the corners of the scene; 0 turns it off.
    float ambientOcclusion = 1.0f;
    // How far, in meters, a surface looks for what hides it.
    float ambientOcclusionRadius = 0.5f;
    // How much of what the screen shows smooth surfaces reflect; 0 turns it off.
    float screenReflections = 0.0f;
    // How many steps a ray takes at most.
    std::int32_t screenReflectionSteps = 64;
    // How reflections fade in leaving a surface and out towards the end of the ray.
    float screenReflectionFadeIn = 0.15f;
    float screenReflectionFadeOut = 0.5f;
    // How far behind something a ray may pass, in meters, and still meet it.
    float screenReflectionTolerance = 0.2f;
    // How much of the halo of bright things is added to the image; 0 turns it off.
    float bloom = 0.05f;
    // The brightness, after exposure, a pixel must pass before it glows.
    float bloomThreshold = 1.0f;
    // Darkens the corners of the image, from 0 to 1.
    float vignette = 0.0f;
    // Adds noise to the image, as film does.
    float grain = 0.0f;
    // Pulls red and blue apart towards the edges of the image, as a lens does.
    float chromaticAberration = 0.0f;
    // A table of colors kept as a strip of squares, applied to the tonemapped image. The texture
    // must be imported without the sRGB encoding, so that its values pass through untouched.
    TextureHandle colorTable;
    // Depth of field: how much of it, from 0 to 1, the focus distance in meters, the f-number of the
    // aperture, and whether it focuses on what the middle of the image shows.
    float depthOfField = 0.0f;
    float focusDistance = 10.0f;
    float aperture = 2.8f;
    bool autoFocus = false;
    // The share of a frame the shutter stays open for the motion blur; 0 turns it off.
    float motionBlur = 0.0f;
    // Off for the editor's own camera, which goes without depth of field and motion blur, as the
    // post-process volumes would give them.
    bool lensEffects = true;
    // The colour grading, before the tonemapping; see scene::Camera.
    float saturation = 1.0f;
    float contrast = 1.0f;
    math::Vec3 colorFilter{1.0f};
    float temperature = 0.0f;
    float tint = 0.0f;
};

// What a post-process volume changes of the camera's settings.
enum class PostOverride : std::uint32_t
{
    Exposure = 1u << 0,
    Bloom = 1u << 1,
    Vignette = 1u << 2,
    Grain = 1u << 3,
    ChromaticAberration = 1u << 4,
    AmbientOcclusion = 1u << 5,
    DepthOfField = 1u << 6,
    MotionBlur = 1u << 7,
    Saturation = 1u << 8,
    Contrast = 1u << 9,
    ColorFilter = 1u << 10,
    WhiteBalance = 1u << 11,
    ScreenReflections = 1u << 12,
};

// Settings that take the place of the camera's where the camera stands in or near the box. See
// scene::PostProcessVolume.
struct DEVEX_API RenderPostVolume
{
    // From the world into the box, in the units of its entity, centered on it.
    math::Mat4 worldToBox{1.0f};
    math::Vec3 halfSize{5.0f};
    // Meters in a unit of the box, which the blend distance is measured in.
    float scale = 1.0f;
    bool global = false;
    float blendDistance = 2.0f;
    float weight = 1.0f;
    std::int32_t priority = 0;
    // PostOverride bits.
    std::uint32_t overrides = 0;
    // The values of what it overrides, in the fields of a camera.
    RenderCamera settings;
};

// The directional light, which may cast shadows.
struct DEVEX_API RenderSun
{
    // Direction in which the light travels, in world space.
    math::Vec3 direction{-0.4f, -1.0f, -0.3f};
    // Linear RGB illuminance in lux; zero disables the sun.
    math::Vec3 illuminance{0.0f};
    bool castShadows = true;
    float shadowDistance = 80.0f;
    // The angle its disk takes in the sky, in radians: its shadows soften as they leave what casts them. 0 for sharp ones.
    float angularSize = 0.0f;
    // With an atmosphere, the illuminance is the one above the air, and the light that reaches the
    // scene takes the colour and the strength the air lets through.
    bool followAtmosphere = true;
};

enum class LightType : std::uint8_t
{
    Point,
    Spot,
};

struct DEVEX_API RenderLight
{
    LightType type = LightType::Point;
    math::Vec3 position{0.0f};
    // Direction in which a spot light shines, normalized.
    math::Vec3 direction{0.0f, 0.0f, -1.0f};
    // Linear RGB luminous intensity in candelas.
    math::Vec3 intensity{0.0f};
    float range = 10.0f;
    // Half angles of a spot light's full and fading cones, in radians.
    float innerAngle = 0.0f;
    float outerAngle = 0.0f;
    // Whether the light darkens what stands behind what it lights. A spot takes one view of the
    // shadow atlas, a point light six; lights that do not fit keep their light without a shadow.
    bool castShadows = false;
    // Its diameter in meters: its shadows soften as they leave what casts them. 0 for sharp ones.
    float size = 0.0f;
};

// A box that projects its textures onto the surfaces it holds, along its -Y, before they are lit.
// See scene::Decal.
struct DEVEX_API RenderDecal
{
    // The box in the world: `size` across, centred on the origin of this transform.
    math::Mat4 transform{1.0f};
    math::Vec3 size{2.0f};
    // Invalid textures leave their part of the surface as it is.
    TextureHandle albedo;
    TextureHandle normal;
    TextureHandle orm;
    TextureHandle emission;
    // Tints the albedo and the emission; its alpha scales the whole decal.
    math::Vec4 modulate{1.0f};
    float albedoMix = 1.0f;
    float emissionEnergy = 1.0f;
    // Above 0, it fades on surfaces turning away from its projection, as Godot's.
    float normalFade = 0.0f;
    // The exponents of its fades from the middle of the box towards its top and its bottom.
    float upperFade = 0.3f;
    float lowerFade = 0.3f;
    // From fadeBegin meters from the camera, it fades out over fadeLength; 0 keeps it at any distance.
    float fadeBegin = 0.0f;
    float fadeLength = 0.0f;
};

struct DEVEX_API RenderEnvironment
{
    // An equirectangular high dynamic range texture; invalid for a uniform sky of `color`.
    TextureHandle sky;
    math::Vec3 color{1.0f};
    // Luminance of a sky texel of value 1, in nits.
    float intensity = 8000.0f;
    // Rotation around the vertical axis, in radians.
    float rotation = 0.0f;
    // A material whose sky shader draws the sky in place of the texture or the colour, which still
    // tint it.
    MaterialHandle skyMaterial;
};

// The air of a planet lit by the sun, which draws the sky, lights the scene and hazes the distance;
// lengths in kilometers, scattering and absorption per kilometer. See scene::Atmosphere.
struct DEVEX_API RenderAtmosphere
{
    bool enabled = false;
    float planetRadius = 6360.0f;
    float height = 100.0f;
    math::Vec3 rayleighScattering{0.005802f, 0.013558f, 0.0331f};
    float rayleighHeight = 8.0f;
    float mieScattering = 0.003996f;
    float mieAbsorption = 0.000444f;
    float mieAnisotropy = 0.8f;
    float mieHeight = 1.2f;
    math::Vec3 ozoneAbsorption{0.00065f, 0.001881f, 0.000085f};
    math::Vec3 groundAlbedo{0.3f};
    // Angular diameter, in radians.
    float sunDiskSize = 0.0095f;
    float sunDiskIntensity = 1.0f;
    float aerialPerspective = 1.0f;
    float intensity = 1.0f;
};

// Fog thickening towards the ground; lengths in meters. See scene::Fog.
struct DEVEX_API RenderFog
{
    bool enabled = false;
    math::Vec3 color{0.75f, 0.8f, 0.9f};
    float density = 0.01f;
    float height = 0.0f;
    float falloff = 20.0f;
    float startDistance = 0.0f;
    float maxOpacity = 1.0f;
    float sunScattering = 1.0f;
    float sunAnisotropy = 0.6f;
    float skyBlend = 0.5f;
};

// Fog filling the air around the camera, lit with shadows; see scene::VolumetricFog.
struct DEVEX_API RenderVolumetricFog
{
    bool enabled = false;
    float density = 0.05f;
    math::Vec3 albedo{1.0f};
    // Already multiplied by its energy.
    math::Vec3 emission{0.0f};
    float anisotropy = 0.2f;
    float length = 64.0f;
    float detailSpread = 2.0f;
    // How much the light of the sky lights it, and how much it veils the sky.
    float ambientInject = 0.0f;
    float skyAffect = 1.0f;
    // The share of the previous frames kept, 0 for none.
    float temporalAmount = 0.9f;
};

// The light the surfaces send each other, updated as the scene changes; see scene::GlobalIllumination.
struct DEVEX_API RenderGlobalIllumination
{
    bool enabled = false;
    // The meters of a voxel near the camera; each of the cascades that follow is twice as coarse and reaches twice as far.
    float cellSize = 0.2f;
    std::uint32_t cascades = 4;
    float energy = 1.0f;
    // How much of the light that bounced once bounces again.
    float bounceFeedback = 1.0f;
    bool readSkyLight = true;
    // How far off itself a surface reads the probes.
    float normalBias = 1.0f;
    // The rays of each probe, in sixty-fours.
    std::uint32_t rayGroups = 2;
};

enum class FogVolumeShape : std::uint8_t
{
    Box,
    Ellipsoid,
    World,
};

// Fog added or carved out locally; see scene::FogVolume.
struct DEVEX_API RenderFogVolume
{
    FogVolumeShape shape = FogVolumeShape::Box;
    // The volume in the world: `size` across, centred on the origin of this transform.
    math::Mat4 transform{1.0f};
    math::Vec3 size{2.0f};
    float density = 1.0f;
    math::Vec3 albedo{1.0f};
    math::Vec3 emission{0.0f};
    float heightFalloff = 0.0f;
    float edgeFade = 0.1f;
};

// The maps of a terrain on the GPU, which the asset manager keeps: its heights (one float a sample),
// the slopes between them (meters of height per cell along X and Z, in half floats), the shares of
// layers 0 to 3 and 4 to 7 painted, and its holes and grass (red and green).
struct DEVEX_API TerrainTextures
{
    TextureHandle heights;
    TextureHandle slopes;
    TextureHandle paint0;
    TextureHandle paint1;
    TextureHandle detail;
};

// The cells on a side of the smallest blocks a terrain is drawn by, whose heights it is culled by.
inline constexpr std::uint32_t terrainBlockCells = 32;

// A terrain to draw: its maps over a square of `size` meters from `origin` along +X and +Z, shaded by
// up to eight material layers, with grass where it was painted.
struct DEVEX_API RenderTerrain
{
    TerrainTextures textures;
    // Samples on a side: a power of two plus one.
    std::uint32_t resolution = 0;
    math::Vec3 origin{0.0f};
    float size = 256.0f;
    // The lowest and the highest height of each block of terrainBlockCells cells, row after row, and
    // the most grass painted in it.
    std::vector<math::Vec2> blockHeights;
    std::vector<std::uint8_t> blockGrass;
    // Changes whenever its maps change, for the shadows kept from a frame to the next.
    std::uint64_t version = 0;
    std::array<MaterialHandle, 8> layers{};
    std::uint32_t layerCount = 0;
    float textureSize = 4.0f;
    float blendSharpness = 0.5f;
    bool triplanar = true;
    // The rules where nothing is painted, as scene::Terrain has them; -1 leaves a rule out.
    std::int32_t autoBaseLayer = 0;
    std::int32_t autoSlopeLayer = -1;
    float autoSlope = 0.55f;
    std::int32_t autoHeightLayer = -1;
    float autoHeight = 60.0f;
    float autoBlend = 0.25f;
    math::Vec3 grassColor{0.06f, 0.16f, 0.03f};
    math::Vec3 grassTipColor{0.32f, 0.48f, 0.12f};
    float grassHeight = 0.5f;
    float grassWidth = 0.05f;
    float grassDensity = 24.0f;
    float grassDistance = 30.0f;
    float windStrength = 0.25f;
    float windSpeed = 1.2f;
    bool castShadows = true;
    // Reported by picking; 0 for none.
    std::uint32_t objectId = 0;
};

// The light captured around a point, which the surfaces inside the box of the probe reflect in place
// of the sky. Where boxes overlap, the smallest one comes first; each fades towards its edges over its
// blend distance into the probes around it and the sky.
struct DEVEX_API RenderReflectionProbe
{
    ReflectionProbeHandle probe;
    // Where the box stands and how it is turned; a scale grows it.
    math::Mat4 transform{1.0f};
    // In meters along the axes of the transform, centered on it.
    math::Vec3 size{10.0f};
    // Where it was captured from, in the space of the box.
    math::Vec3 captureOffset{0.0f};
    float blendDistance = 1.0f;
    float intensity = 1.0f;
    // Reflects what the walls of the box hold where they stand, rather than infinitely far.
    bool boxProjection = true;
};

// The light baked at the points of a grid in a box, which lights the surfaces inside it in place of the
// sky. The grid spans the box from corner to corner. Where boxes overlap, the smallest one comes first;
// each fades towards its edges over its blend distance into the volumes around it and the sky.
struct DEVEX_API RenderIrradianceVolume
{
    IrradianceVolumeHandle volume;
    // Where the box stands and how it is turned; a scale grows it.
    math::Mat4 transform{1.0f};
    // In meters along the axes of the transform, centered on it.
    math::Vec3 size{10.0f};
    float blendDistance = 0.5f;
    float intensity = 1.0f;
};

// What an instance gives the instance uniforms of the shader of its material: nothing, so that
// they keep their defaults.
inline constexpr std::uint32_t noInstanceParameters = 0xFFFFFFFFU;

// One submesh of a mesh, drawn with a material.
struct DEVEX_API MeshInstance
{
    MeshHandle mesh;
    std::uint32_t submesh = 0;
    // An invalid or destroyed material draws with the default material.
    MaterialHandle material;
    math::Mat4 transform{1.0f};
    // Bones of a skinned mesh, in RenderWorld::boneMatrices. The transform is then the one of the
    // space the bones are given in, usually the identity of the world.
    std::uint32_t firstBone = 0;
    std::uint32_t boneCount = 0;
    // Reported by picking where the instance is visible; 0 for none.
    std::uint32_t objectId = 0;
    // Draws an outline around the instance, as the editor does for the selection.
    bool outlined = false;
    // Where the values it gives the instance uniforms of its shader start in
    // RenderWorld::instanceParameters, one for each in the order the shader declares them.
    std::uint32_t instanceParameters = noInstanceParameters;
    // Multiplies the pixel error budget; zero keeps full detail, larger permits coarser meshes.
    float lodBias = 1.0f;
    // Darkens what stands behind it in the light; a blended surface tints the light with its colour.
    bool castShadows = true;
    // Stops, colours and gives light in the global illumination, which it receives all the same without.
    bool globalIllumination = true;
};

// A particle as the renderer draws it: a quad facing the camera, or lying as its batch says.
struct DEVEX_API RenderParticle
{
    math::Vec3 position{0.0f};
    // Width in meters.
    float size = 1.0f;
    // Linear color relative to the exposure, as the emission of materials, with straight alpha.
    math::Vec4 color{1.0f};
    // For stretched particles: from the tail of the particle to its head, in the world.
    math::Vec3 stretch{0.0f};
    // Around the axis the particle faces, in radians.
    float rotation = 0.0f;
    // The frame of the sheet of its texture.
    float frame = 0.0f;
};

// A point of a ribbon: a trail behind a particle or an entity.
struct DEVEX_API RenderTrailPoint
{
    math::Vec3 position{0.0f};
    float width = 0.0f;
    math::Vec4 color{1.0f};
    // Along the ribbon, from its head towards its tail, normalized.
    math::Vec3 direction{0.0f, 0.0f, 1.0f};
    // Across the texture, 0 at the head of the ribbon and 1 at its tail.
    float u = 0.0f;
};

enum class ParticleBlend : std::uint8_t
{
    // Covers by alpha; the particles of a batch are drawn from the farthest.
    Alpha,
    // Adds its light, in any order.
    Additive,
};

enum class ParticleFacing : std::uint8_t
{
    Billboard,
    Stretched,
    Horizontal,
    Vertical,
};

// Particles or ribbons drawn together, sorted as a whole with the blended surfaces of the scene.
struct DEVEX_API ParticleDraw
{
    // Ribbons: segments of RenderWorld::trailSegments; otherwise RenderWorld::particles.
    bool ribbons = false;
    std::uint32_t first = 0;
    std::uint32_t count = 0;
    // Invalid draws a soft disc for particles, and plain ribbons.
    TextureHandle texture;
    ParticleBlend blend = ParticleBlend::Alpha;
    ParticleFacing facing = ParticleFacing::Billboard;
    // The frames of the texture, side by side.
    std::uint32_t sheetColumns = 1;
    std::uint32_t sheetRows = 1;
    // Lit as a matte surface by the sun, the sky and the lights; otherwise shines alone.
    bool lit = false;
    // Meters over which particles fade into the surfaces they cross.
    float softness = 0.0f;
    // Where the batch stands, to order it among the blended surfaces.
    math::Vec3 center{0.0f};
    // A material whose particles shader draws the particles; ribbons keep the standard one.
    MaterialHandle material;
};

enum class SpriteMode : std::uint8_t
{
    // Its rectangle stretched over the quad.
    Simple,
    // Its borders kept at their size and its middle stretched.
    Sliced,
    // Its borders kept at their size and its middle repeated.
    Tiled,
};

// How a sprite, a tilemap or a shape covers what is behind it, in the order of scene::SpriteBlend.
enum class SpriteBlend : std::uint8_t
{
    Alpha,
    // Adds its light.
    Additive,
    // Takes its light away.
    Subtract,
    // Multiplies what is behind by its colors, out of reach of the 2D lights and of the canvas modulation.
    Multiply,
    // By its alpha, its colors already multiplied by it.
    Premultiplied,
};

// The place of something drawn under a Y sort: what is in a group draws from the highest to the lowest block, and the
// group itself among the rest as one sprite would.
struct DEVEX_API RenderYSort
{
    // The entity that sorts, plus one; 0 sorts as everything else does.
    std::uint32_t group = 0;
    // The order of the group within the layer, and where it stands, for its distance to the camera.
    std::int32_t order = 0;
    math::Vec3 center{0.0f};
    // How high the block stands in the world, and which one it is: what stands as high keeps together.
    float y = 0.0f;
    std::uint32_t block = 0;
};

// A rectangle of a texture lying in the XY plane of its transform and facing +Z, drawn among the
// blended surfaces: by layer, then by order, then from the farthest.
struct DEVEX_API RenderSprite
{
    math::Mat4 transform{1.0f};
    // The rectangle drawn, in meters, and the point of it at the origin of the transform, from its
    // bottom-left corner (0, 0) to its top-right one (1, 1).
    math::Vec2 size{1.0f};
    math::Vec2 pivot{0.5f};
    // Texture coordinates of the top-left corner of the sprite, then of its bottom-right one.
    math::Vec4 uvRect{0.0f, 0.0f, 1.0f, 1.0f};
    // The size of the sprite at its pixels, and the borders a sliced or tiled one keeps at their
    // size: left, bottom, right and top, in meters.
    math::Vec2 naturalSize{1.0f};
    math::Vec4 border{0.0f};
    // Linear color with straight alpha, relative to the exposure unless lit.
    math::Vec4 color{1.0f};
    // Invalid fills the rectangle with the color.
    TextureHandle texture;
    SpriteMode mode = SpriteMode::Simple;
    // Mirrors the sprite around its pivot.
    bool flipX = false;
    bool flipY = false;
    SpriteBlend blend = SpriteBlend::Alpha;
    // Lit as a matte surface by the sun, the sky and the lights; otherwise shines alone.
    bool lit = false;
    // Out of reach of the 2D lights and of the canvas modulation; otherwise lit by the 2D lights whose
    // item mask shares a bit with its light mask, through its normal map when it has one.
    bool unshaded = false;
    std::uint32_t lightMask = 1;
    TextureHandle normalTexture;
    // A material whose canvas_item shader draws the sprite.
    MaterialHandle material;
    // The sorting layer, counted from the one of the blended surfaces and the particles, then the
    // order within it: higher ones draw over lower ones, whatever their distance.
    std::int32_t layer = 0;
    std::int32_t order = 0;
    RenderYSort ySort;
    // As for a mesh instance: reported by picking, and outlined for the selection.
    std::uint32_t objectId = 0;
    bool outlined = false;
    // As for a mesh instance: the values it gives the instance uniforms of its shader.
    std::uint32_t instanceParameters = noInstanceParameters;
};

// A tile as the renderer draws it, in meters of the plane of its tilemap.
struct DEVEX_API RenderTile
{
    // The middle and the size of the box it fills, as it is seen.
    math::Vec2 center{0.0f};
    math::Vec2 size{1.0f};
    // Texture coordinates of the top-left corner, then of the bottom-right one; swapped to mirror.
    math::Vec4 uvRect{0.0f, 0.0f, 1.0f, 1.0f};
    TextureHandle texture;
    TextureHandle normalTexture;
    // Where it meets the ground: the tiles of a map that overlap, and the rows of one under a Y sort, are drawn from the highest to
    // the lowest.
    float ground = 0.0f;
    // Whether it is then swapped across its diagonal, its right becoming its top.
    bool transposed = false;
};

// Tiles that stay together: those of a block of cells, made again only when one of them changes.
struct DEVEX_API RenderTileBlock
{
    std::vector<RenderTile> tiles;
    // The box that holds them all.
    math::Vec2 low{0.0f};
    math::Vec2 high{0.0f};
};

// What a tilemap draws, shared with the frames that come as long as it stays the same.
struct DEVEX_API RenderTiles
{
    std::vector<std::shared_ptr<const RenderTileBlock>> blocks;
    math::Vec2 low{0.0f};
    math::Vec2 high{0.0f};
    // Whether some reach past their cell, over those beside it.
    bool overlap = false;
};

// Makes a block of tiles, with the box around them, and a tilemap of blocks.
[[nodiscard]] DEVEX_API std::shared_ptr<const RenderTileBlock> makeTileBlock(std::vector<RenderTile> tiles);
[[nodiscard]] DEVEX_API std::shared_ptr<const RenderTiles> makeTiles(std::vector<std::shared_ptr<const RenderTileBlock>> blocks, bool overlap);

// Tiles in the XY plane of its transform. It sorts among the sprites as one of them.
struct DEVEX_API RenderTilemap
{
    math::Mat4 transform{1.0f};
    // Linear color with straight alpha, relative to the exposure unless lit.
    math::Vec4 color{1.0f};
    std::shared_ptr<const RenderTiles> tiles;
    SpriteBlend blend = SpriteBlend::Alpha;
    bool lit = false;
    bool unshaded = false;
    std::uint32_t lightMask = 1;
    // A material whose canvas_item shader draws the tiles.
    MaterialHandle material;
    std::int32_t layer = 0;
    std::int32_t order = 0;
    // Under a Y sort: each row of tiles is a block of its own when it says so, as high as their ground; otherwise the whole of it is
    // one, as ySort says.
    RenderYSort ySort;
    bool sortRows = false;
    std::uint32_t objectId = 0;
    bool outlined = false;
    // The values its tiles give the instance uniforms of its shader.
    std::uint32_t instanceParameters = noInstanceParameters;
};

// A piece of a shape: a quad of four corners that follow each other around it, or a triangle whose fourth corner is its
// third one. Texture coordinates and colors are given at the first three; the fourth one has those of a parallelogram,
// the first plus the third less the second.
struct DEVEX_API RenderShapePatch
{
    std::array<math::Vec2, 4> points{};
    std::array<math::Vec2, 3> uvs{};
    // Linear, straight alpha, from 0 to 1.
    std::array<math::Vec4, 3> colors{math::Vec4{1.0f}, math::Vec4{1.0f}, math::Vec4{1.0f}};
    // The edges that fade out over a pixel, a bit each: from the first corner to the second, from the second to the third,
    // from the third to the fourth, from the fourth to the first, and from the third to the first.
    std::uint8_t fadedEdges = 0;
};

// A line or a filled outline in the XY plane of its transform, in patches. It sorts among the sprites as one of them.
struct DEVEX_API RenderShape
{
    math::Mat4 transform{1.0f};
    // Linear color with straight alpha, relative to the exposure unless lit.
    math::Vec4 color{1.0f};
    // Its patches, in RenderWorld::shapePatches, and the rectangle that holds them.
    std::uint32_t firstPatch = 0;
    std::uint32_t patchCount = 0;
    math::Vec2 low{0.0f};
    math::Vec2 high{0.0f};
    // Invalid fills it with the color. It repeats, except across a line, whose edges keep to their own side of the image.
    TextureHandle texture;
    bool clampAcross = false;
    SpriteBlend blend = SpriteBlend::Alpha;
    bool lit = false;
    bool unshaded = false;
    std::uint32_t lightMask = 1;
    // A material whose canvas_item shader draws it.
    MaterialHandle material;
    std::int32_t layer = 0;
    std::int32_t order = 0;
    RenderYSort ySort;
    std::uint32_t objectId = 0;
    bool outlined = false;
    std::uint32_t instanceParameters = noInstanceParameters;
};

// A light of the 2D plane: it shines on the sprites and the tilemaps in the XY plane of the world,
// whatever their depth.
struct DEVEX_API RenderLight2D
{
    // A point light shines around its position to its radius; a directional one, along its direction.
    bool directional = false;
    math::Vec2 position{0.0f};
    math::Vec2 direction{0.0f, -1.0f};
    // Linear colour times its energy, relative to the exposure as the sprites it shines on.
    math::Vec3 color{1.0f};
    float radius = 4.0f;
    float falloff = 1.0f;
    // Meters above the plane for a point light, from 0 to 1 for a directional one: the normal maps
    // read it.
    float height = 0.5f;
    std::uint32_t itemMask = 1;
    // Hidden by the occluders whose mask shares a bit with its shadow mask.
    bool shadows = false;
    std::uint32_t shadowMask = 1;
    float shadowSoftness = 0.05f;
    // How far beyond an occluder the shadows of a directional light reach, in meters.
    float shadowDistance = 20.0f;
};

// An edge of what hides the 2D lights, in the XY plane of the world.
struct DEVEX_API RenderOccluder2D
{
    math::Vec2 from{0.0f};
    math::Vec2 to{0.0f};
    std::uint32_t mask = 1;
};

// A vertex of the lines and triangles the tools draw over the scene, such as grids and gizmos.
struct DEVEX_API OverlayVertex
{
    math::Vec3 position{0.0f};
    // Linear RGB and straight alpha, blended over the displayed image.
    math::Vec4 color{1.0f};
};

// A vertex of the interface, in pixels of the image, with straight alpha.
struct DEVEX_API UiVertex
{
    math::Vec2 position{0.0f};
    math::Vec2 uv{0.0f};
    math::Vec4 color{1.0f};
};

enum class UiDrawKind : std::uint8_t
{
    // A rectangle, filled with its color and its texture when it has one.
    Quad,
    // The same, with its corners rounded.
    RoundedQuad,
    // Letters read from the atlas of distances of a font.
    Text,
    // Letters drawn at their size, whose texture holds how much of each pixel they cover.
    Glyph,
    // The soft shadow of a rectangle with rounded corners, fading over `sharpness` pixels each side
    // of its outline.
    Shadow,
    // The inner border of a rectangle with rounded corners, `sharpness` pixels wide.
    Outline,
    // The tick of a check box in the square of its rectangle, `sharpness` pixels thick, drawn along
    // its two strokes as far as `radius` says, from 0 to 1.
    Check,
};

// What a batch of the interface reads its texture from: a texture of the renderer, or an image the
// frame draws for the tools, which they place on the screen.
enum class UiSource : std::uint8_t
{
    Texture,
    // The scene drawn for the tools, when RenderWorld::viewport is set.
    SceneImage,
    // The image of the RenderWorld::uiSurfaces entry whose id is UiDraw::surface.
    Surface,
    // The image of the RenderWorld::views entry whose id is UiDraw::surface.
    View,
};

// One batch of the interface: the triangles that share a texture and a shape.
struct DEVEX_API UiDraw
{
    UiDrawKind kind = UiDrawKind::Quad;
    // Invalid draws the color alone.
    TextureHandle texture;
    // The images of the scene and of the surfaces hold the colours of the display, which a batch
    // shows as they are; one whose image was not drawn this frame shows nothing.
    UiSource source = UiSource::Texture;
    std::uint32_t surface = 0;
    std::uint32_t firstIndex = 0;
    std::uint32_t indexCount = 0;
    // The rectangle the corners are rounded on, and by how much, in pixels.
    math::Vec4 rect{0.0f};
    float radius = 0.0f;
    // For text: how many texels of the atlas one pixel covers, which keeps the edges sharp.
    float sharpness = 1.0f;
    // What the batch is cut to, in pixels: left, top, right and bottom. An empty rectangle, with
    // its right at or before its left, draws the whole image.
    math::Vec4 clip{0.0f};
};

// An interface drawn into an image of its own rather than over the scene, which the tools show with
// UiSource::Surface: the panels of the editor made with the interface of the engine. Positions are
// in pixels of that image; indices count from its own first vertex.
struct DEVEX_API UiSurface
{
    std::uint32_t id = 0;
    math::Extent2D size;
    // Linear RGB, what the image holds under the interface.
    math::Vec4 clearColor{0.0f, 0.0f, 0.0f, 1.0f};
    std::vector<UiVertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<UiDraw> draws;
};

// A surface shown in another window of the system than the main one, instead of through the tools.
struct DEVEX_API UiWindowImage
{
    std::uint32_t target = 0;
    std::uint32_t surface = 0;
};

// How the scene fits the image it is shown in, as the stretch of a project asks: drawn at a size of its own, then stretched
// over a rectangle of the image, black around it. The interface is drawn over the whole image, where it was placed.
struct DEVEX_API RenderStretch
{
    // Left, top, width and height of the rectangle, in pixels of the image; an empty one is the whole image.
    math::Vec4 output{0.0f};
    // The size in pixels the scene is drawn at; empty follows the rectangle, and the render scale without a view.
    math::Extent2D sceneSize;
    // The pixels of the scene are stretched as squares, for pixel art, rather than blended.
    bool nearest = false;

    [[nodiscard]] bool empty() const noexcept
    {
        return output.z <= 0.0f || output.w <= 0.0f;
    }
};

// The scene seen through another camera, into an image of its own that the tools show with
// UiSource::View: the game the editor plays, beside the scene its viewport shows. The view draws
// the scene as the main image does, without the lines, outlines and picking of the tools.
struct DEVEX_API RenderView
{
    // Chosen by the caller and kept from frame to frame: a view keeps what it carries between
    // frames by it, such as the history of its antialiasing and its exposure.
    std::uint32_t id = 0;
    RenderCamera camera;
    // In pixels, at most 8192 on each side.
    math::Extent2D extent;
    // Draws the interface of RenderWorld::uiDraws over this view rather than over the main image.
    bool interface = false;
    // How the scene fits the image of the view: the game the editor plays, stretched as its window would be.
    RenderStretch stretch;
    // Draws the light of the scene for the reflection probes the tools capture: without the
    // reflection probes, and captured in nits rather than as the screen shows it. The camera
    // should leave the antialiasing, the ambient occlusion and the bloom off.
    bool radiance = false;
};

// Asks which objects are visible in a rectangle of the scene image, one pixel for a click.
struct DEVEX_API PickRequest
{
    // The top-left corner of the rectangle, from the top-left corner of the scene image.
    std::uint32_t x = 0;
    std::uint32_t y = 0;
    // Returned with the result, to match it with its request.
    std::uint64_t id = 0;
    std::uint32_t width = 1;
    std::uint32_t height = 1;
};

struct DEVEX_API PickResult
{
    std::uint64_t request = 0;
    // MeshInstance::objectId of the surface at the middle of the rectangle, 0 when none is there.
    std::uint32_t objectId = 0;
    // Every object visible in the rectangle, once each, in increasing order. A large rectangle is
    // looked at in fewer pixels than it covers, which may miss objects smaller than a few pixels.
    std::vector<std::uint32_t> objectIds;
};

// A small picture of a frame as the game shows it, without its interface nor the tools, such as
// the thumbnail of a save.
struct DEVEX_API CapturedImage
{
    std::uint64_t request = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    // Four bytes per pixel, red first, in sRGB as the display shows them; opaque.
    std::vector<std::uint8_t> rgba;
    // For a radiance view, at its size: the light of each pixel in nits, red, green and blue, from
    // the top row down; rgba is then empty.
    std::vector<float> radiance;
};

// Snapshot of everything the renderer draws in one frame. Gameplay fills it between
// Renderer::beginFrame and Renderer::endFrame, and the renderer never reads gameplay state
// directly, so rendering can later move to its own thread without changing this contract.
struct DEVEX_API RenderWorld
{
    RenderCamera camera;
    RenderSun sun;
    std::vector<RenderLight> lights;
    // Applied in this order: a later decal covers an earlier one.
    std::vector<RenderDecal> decals;
    RenderEnvironment environment;
    RenderAtmosphere atmosphere;
    RenderFog fog;
    RenderVolumetricFog volumetricFog;
    std::vector<RenderFogVolume> fogVolumes;
    RenderGlobalIllumination globalIllumination;
    // The post-process volumes of the scene, the lowest priority first.
    std::vector<RenderPostVolume> postVolumes;
    std::vector<RenderReflectionProbe> reflectionProbes;
    std::vector<RenderIrradianceVolume> irradianceVolumes;
    std::vector<RenderTerrain> terrains;
    std::vector<MeshInstance> meshes;
    // The bones of the skinned instances of the frame, each already holding the transform from the
    // space of its mesh to the world.
    std::vector<math::Mat4> boneMatrices;
    // The values instances, sprites and tilemaps give the instance uniforms of their shaders.
    std::vector<math::Vec4> instanceParameters;
    // Particles and ribbons, drawn batch by batch among the blended surfaces. A ribbon segment is
    // the index of the trail point it starts at; it ends at the next one.
    std::vector<RenderParticle> particles;
    std::vector<RenderTrailPoint> trailPoints;
    std::vector<std::uint32_t> trailSegments;
    std::vector<ParticleDraw> particleDraws;
    std::vector<RenderSprite> sprites;
    std::vector<RenderTilemap> tilemaps;
    std::vector<RenderShape> shapes;
    std::vector<RenderShapePatch> shapePatches;
    // The light of the 2D plane: its lights, the edges that hide them, and the tint of every sprite
    // and tilemap that is not unshaded.
    std::vector<RenderLight2D> lights2D;
    std::vector<RenderOccluder2D> occluders2D;
    math::Vec3 canvasModulate{1.0f};

    // Size in pixels of the image the scene is drawn into for the tools, which show it with
    // UiSource::SceneImage. Zero draws the scene over the whole window.
    math::Extent2D viewport;
    // Without a viewport, the share of the pixels of the window, across and down, the scene is drawn with before it is
    // stretched over the window, from 0.25 to 1; the interface keeps every pixel. Vulkan keeps them all in a frame the
    // tools draw over, which tests the depth of the scene.
    float renderScale = 1.0f;
    // Without a viewport, how the scene fits the window: the stretch of the project.
    RenderStretch stretch;
    // Where nothing of the scene is drawn, this colour shows as it is, in the light of the display (linear), past the
    // exposure and the tonemapping: the default clear colour of a project, for a scene without a sky of its own.
    // Nothing shows the sky there.
    std::optional<math::Vec3> clearColor;
    // Other cameras, each drawn into an image of its own before the main image, for the tools: at
    // most four.
    std::vector<RenderView> views;
    // Pairs of vertices drawn as lines over the scene, hidden behind nearer surfaces.
    std::vector<OverlayVertex> sceneLines;
    // Pairs of vertices drawn as lines over everything.
    std::vector<OverlayVertex> overlayLines;
    // Triples of vertices drawn as triangles over everything, after the lines.
    std::vector<OverlayVertex> overlayTriangles;
    // Width of tool lines in viewport pixels. Triangles keep their own geometry.
    float lineWidth = 1.5f;
    // Optional plane (unit normal.xyz, distance) for scene lines that lie on a surface, such as the
    // editor grid. Their depth follows the scene's jittered ray while their colour stays still.
    // A zero normal keeps ordinary line depth.
    math::Vec4 sceneLineDepthPlane{0.0f};
    // Answered some frames later by Renderer::takePickResults.
    std::optional<PickRequest> pick;

    // The interface, drawn over everything in the order it is filled. Positions are in pixels of
    // the image, from its top left corner.
    std::vector<UiVertex> uiVertices;
    std::vector<std::uint32_t> uiIndices;
    std::vector<UiDraw> uiDraws;
    // Interfaces drawn into images of their own, for the tools; only drawn with them.
    std::vector<UiSurface> uiSurfaces;
    // The surfaces shown in windows of their own, by what Renderer::addWindowTarget gave.
    std::vector<UiWindowImage> uiWindowImages;
    // The tools over the whole window, drawn last in the colours of the display: the images of the
    // scene and of the surfaces where the editor shows them, and what it paints around them.
    // Positions are in pixels of the window.
    std::vector<UiVertex> toolsVertices;
    std::vector<std::uint32_t> toolsIndices;
    std::vector<UiDraw> toolsDraws;

    // What the Compatibility renderer of a project leaves out, which not every system can do: ambient occlusion,
    // reflections of the screen, volumetric fog and global illumination.
    // What a platform turns off of what the cameras, the volumes and the lights ask for.
    struct DEVEX_API Limits
    {
        bool temporalAntialiasing = true;
        bool ambientOcclusion = true;
        bool screenReflections = true;
        bool bloom = true;
        // Depth of field, motion blur, grain and chromatic aberration.
        bool lensEffects = true;
        bool volumetricFog = true;
        bool globalIllumination = true;
        // The shadows of the spot and point lights.
        bool lightShadows = true;
    };
    void limit(const Limits& limits) noexcept
    {
        const auto cut = [&](RenderCamera& settings) {
            if (!limits.temporalAntialiasing)
            {
                settings.antialiasing = Antialiasing::None;
            }
            if (!limits.ambientOcclusion)
            {
                settings.ambientOcclusion = 0.0f;
            }
            if (!limits.screenReflections)
            {
                settings.screenReflections = 0.0f;
            }
            if (!limits.bloom)
            {
                settings.bloom = 0.0f;
            }
            if (!limits.lensEffects)
            {
                settings.depthOfField = 0.0f;
                settings.motionBlur = 0.0f;
                settings.grain = 0.0f;
                settings.chromaticAberration = 0.0f;
            }
        };
        cut(camera);
        for (RenderView& view : views)
        {
            cut(view.camera);
        }
        for (RenderPostVolume& volume : postVolumes)
        {
            cut(volume.settings);
        }
        if (!limits.volumetricFog)
        {
            volumetricFog.enabled = false;
        }
        if (!limits.globalIllumination)
        {
            globalIllumination.enabled = false;
        }
        if (!limits.lightShadows)
        {
            for (RenderLight& light : lights)
            {
                light.castShadows = false;
            }
        }
    }

    void limitToCompatibility() noexcept
    {
        const auto limit = [](RenderCamera& settings) {
            settings.ambientOcclusion = 0.0f;
            settings.screenReflections = 0.0f;
        };
        limit(camera);
        for (RenderView& view : views)
        {
            limit(view.camera);
        }
        for (RenderPostVolume& volume : postVolumes)
        {
            limit(volume.settings);
        }
        volumetricFog.enabled = false;
        globalIllumination.enabled = false;
    }

    // Restores the defaults while keeping allocated storage.
    void reset() noexcept
    {
        std::vector<RenderLight> lightStorage = std::move(lights);
        std::vector<RenderDecal> decalStorage = std::move(decals);
        decalStorage.clear();
        std::vector<RenderFogVolume> fogVolumeStorage = std::move(fogVolumes);
        fogVolumeStorage.clear();
        std::vector<RenderReflectionProbe> probeStorage = std::move(reflectionProbes);
        probeStorage.clear();
        std::vector<RenderIrradianceVolume> volumeStorage = std::move(irradianceVolumes);
        volumeStorage.clear();
        std::vector<MeshInstance> meshStorage = std::move(meshes);
        std::vector<math::Mat4> boneStorage = std::move(boneMatrices);
        std::vector<math::Vec4> instanceParameterStorage = std::move(instanceParameters);
        instanceParameterStorage.clear();
        std::vector<RenderParticle> particleStorage = std::move(particles);
        std::vector<RenderTrailPoint> trailPointStorage = std::move(trailPoints);
        std::vector<std::uint32_t> trailSegmentStorage = std::move(trailSegments);
        std::vector<ParticleDraw> particleDrawStorage = std::move(particleDraws);
        std::vector<RenderSprite> spriteStorage = std::move(sprites);
        std::vector<RenderTilemap> tilemapStorage = std::move(tilemaps);
        std::vector<RenderShape> shapeStorage = std::move(shapes);
        std::vector<RenderShapePatch> shapePatchStorage = std::move(shapePatches);
        shapeStorage.clear();
        shapePatchStorage.clear();
        spriteStorage.clear();
        tilemapStorage.clear();
        particleStorage.clear();
        trailPointStorage.clear();
        trailSegmentStorage.clear();
        particleDrawStorage.clear();
        std::vector<OverlayVertex> sceneLineStorage = std::move(sceneLines);
        std::vector<OverlayVertex> overlayLineStorage = std::move(overlayLines);
        std::vector<OverlayVertex> overlayTriangleStorage = std::move(overlayTriangles);
        std::vector<UiVertex> uiVertexStorage = std::move(uiVertices);
        std::vector<std::uint32_t> uiIndexStorage = std::move(uiIndices);
        std::vector<UiDraw> uiDrawStorage = std::move(uiDraws);
        uiVertexStorage.clear();
        uiIndexStorage.clear();
        uiDrawStorage.clear();
        std::vector<UiVertex> toolsVertexStorage = std::move(toolsVertices);
        std::vector<std::uint32_t> toolsIndexStorage = std::move(toolsIndices);
        std::vector<UiDraw> toolsDrawStorage = std::move(toolsDraws);
        toolsVertexStorage.clear();
        toolsIndexStorage.clear();
        toolsDrawStorage.clear();
        lightStorage.clear();
        meshStorage.clear();
        boneStorage.clear();
        sceneLineStorage.clear();
        overlayLineStorage.clear();
        overlayTriangleStorage.clear();
        *this = RenderWorld{};
        lights = std::move(lightStorage);
        decals = std::move(decalStorage);
        fogVolumes = std::move(fogVolumeStorage);
        reflectionProbes = std::move(probeStorage);
        irradianceVolumes = std::move(volumeStorage);
        meshes = std::move(meshStorage);
        boneMatrices = std::move(boneStorage);
        instanceParameters = std::move(instanceParameterStorage);
        particles = std::move(particleStorage);
        trailPoints = std::move(trailPointStorage);
        trailSegments = std::move(trailSegmentStorage);
        particleDraws = std::move(particleDrawStorage);
        sprites = std::move(spriteStorage);
        tilemaps = std::move(tilemapStorage);
        shapes = std::move(shapeStorage);
        shapePatches = std::move(shapePatchStorage);
        sceneLines = std::move(sceneLineStorage);
        overlayLines = std::move(overlayLineStorage);
        overlayTriangles = std::move(overlayTriangleStorage);
        uiVertices = std::move(uiVertexStorage);
        uiIndices = std::move(uiIndexStorage);
        uiDraws = std::move(uiDrawStorage);
        toolsVertices = std::move(toolsVertexStorage);
        toolsIndices = std::move(toolsIndexStorage);
        toolsDraws = std::move(toolsDrawStorage);
    }
};

// The size of a scene drawn with `scale` of the pixels of `window`, across and down: from a quarter of them to all, and one
// pixel at least.
[[nodiscard]] inline math::Extent2D scaledExtent(math::Extent2D window, float scale) noexcept
{
    const float kept = std::isfinite(scale) ? std::clamp(scale, 0.25f, 1.0f) : 1.0f;
    const auto side = [kept](std::uint32_t pixels) {
        return std::max(1U, static_cast<std::uint32_t>(std::lround(static_cast<float>(pixels) * kept)));
    };
    return {side(window.width), side(window.height)};
}

// The rectangle of an image of `image` pixels a stretch shows the scene in, in whole pixels inside it: x, y, width, height.
[[nodiscard]] inline std::array<std::uint32_t, 4> stretchRectangle(math::Extent2D image, const RenderStretch& stretch) noexcept
{
    if (stretch.empty() || !std::isfinite(stretch.output.x) || !std::isfinite(stretch.output.y) ||
        !std::isfinite(stretch.output.z) || !std::isfinite(stretch.output.w))
    {
        return {0, 0, image.width, image.height};
    }
    const auto edge = [](float value, std::uint32_t size) {
        return static_cast<std::uint32_t>(std::clamp(std::lround(value), 0L, static_cast<long>(size)));
    };
    const std::uint32_t left = edge(stretch.output.x, image.width);
    const std::uint32_t top = edge(stretch.output.y, image.height);
    const std::uint32_t right = std::max(left + 1, edge(stretch.output.x + stretch.output.z, image.width));
    const std::uint32_t bottom = std::max(top + 1, edge(stretch.output.y + stretch.output.w, image.height));
    const std::uint32_t x = std::min(left, image.width > 0 ? image.width - 1 : 0);
    const std::uint32_t y = std::min(top, image.height > 0 ? image.height - 1 : 0);
    return {x, y, std::max(1U, std::min(right, image.width) - x), std::max(1U, std::min(bottom, image.height) - y)};
}

// The size the scene is drawn at when a stretch shows it in an image of `image` pixels: its own, or that of its rectangle
// with `scale` of the pixels.
[[nodiscard]] inline math::Extent2D stretchedSceneExtent(math::Extent2D image, const RenderStretch& stretch, float scale) noexcept
{
    if (stretch.sceneSize.width > 0 && stretch.sceneSize.height > 0)
    {
        return stretch.sceneSize;
    }
    const std::array<std::uint32_t, 4> rectangle = stretchRectangle(image, stretch);
    return scaledExtent({rectangle[2], rectangle[3]}, scale);
}

} // namespace devex::render
