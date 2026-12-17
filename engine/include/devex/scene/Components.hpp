#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/AssetId.hpp>
#include <devex/math/Math.hpp>
#include <devex/reflection/Reflection.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Components provided by the engine. Game code defines its own the same way: a plain struct and
// its reflection, then registerComponent<T>() to make it saveable.
namespace devex::scene {

// Position, rotation and scale relative to the parent entity.
struct DEVEX_API Transform
{
    math::Vec3 position{0.0f};
    math::Quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    math::Vec3 scale{1.0f};

    [[nodiscard]] math::Mat4 matrix() const noexcept
    {
        return math::composeTrs({position, rotation, scale});
    }
};
DEVEX_DECLARE_ENGINE_REFLECTION(Transform);

// Transform relative to the world, computed by Scene::updateTransforms. It is never saved.
struct DEVEX_API WorldTransform
{
    math::Mat4 matrix{1.0f};
};

// Draws a mesh asset. Each submesh uses its own material unless `material` replaces them all.
struct DEVEX_API MeshRenderer
{
    asset::AssetId mesh;
    asset::AssetId material;
    // The values it gives the instance uniforms of the shader of its material, by name; the others
    // keep their defaults. Edited under Instance Shader Parameters, or by setInstanceShaderParameter.
    std::vector<std::string> instanceShaderParameters;
    std::vector<math::Vec4> instanceShaderValues;
    // The weights it gives the blend shapes of its mesh, by name, 1 for the whole shape; the others keep those of their file.
    // Edited under Blend Shapes, or by setBlendShape.
    std::vector<std::string> blendShapeNames;
    std::vector<float> blendShapeWeights;
    // LOD pixel budget multiplier: zero forces full detail.
    float lodBias = 1.0f;
    // Whether it hides the light from what is behind it. Through a blended material, the light takes its colour.
    bool castShadows = true;
    // Whether it stops, colours and gives light in the GlobalIllumination of the scene. It receives its light all the same without.
    bool globalIllumination = true;
};
DEVEX_DECLARE_ENGINE_REFLECTION(MeshRenderer);

// How the jagged edges of the image are smoothed.
enum class Antialiasing : std::uint8_t
{
    None,
    // Every frame is drawn a fraction of a pixel aside and mixed with the previous ones, which
    // smooths the edges without drawing anything twice.
    Temporal,
    // As the project says, in Project Settings > Rendering > Anti Aliasing: temporal unless it says otherwise.
    Project,
};

// Maps high dynamic range scene colors to the display.
enum class Tonemapper : std::uint8_t
{
    // Desaturates bright saturated colors towards white without shifting their hue.
    AgX,
    // Keeps base colors faithful under normal lighting.
    PbrNeutral,
    // Contrasted filmic look, which shifts saturated hues.
    Aces,
    // Clamps: for debugging.
    None,
};

// How a camera projects the world onto the image.
enum class Projection : std::uint8_t
{
    // Farther things look smaller, as the eye sees them.
    Perspective,
    // Everything keeps its size whatever its distance: 2D games, maps, isometric views.
    Orthographic,
};

// Camera looking along -Z of its entity. The renderer uses the first primary camera. Exposure
// follows photographic units: an EV100 of 15 suits direct sunlight, 7 a lit interior.
struct DEVEX_API Camera
{
    Projection projection = Projection::Perspective;
    float verticalFov = math::radians(60.0f);
    // Orthographic: half the height the image shows, in meters.
    float orthographicSize = 5.0f;
    float nearPlane = 0.1f;
    // Orthographic: what stands farther than this is not drawn. A perspective sees infinitely far.
    float farPlane = 1000.0f;
    bool primary = true;
    // Adapts the exposure to the average luminance of the image, between the limits below.
    bool autoExposure = true;
    // The exposure used when automatic exposure is off, and the starting point when it is on.
    float ev100 = 14.0f;
    // Added to the exposure, in stops: positive values brighten the image.
    float exposureCompensation = 0.0f;
    float minEv100 = -2.0f;
    float maxEv100 = 18.0f;
    // How fast automatic exposure converges, as a rate per second.
    float adaptationSpeed = 1.5f;
    Tonemapper tonemapper = Tonemapper::AgX;
    Antialiasing antialiasing = Antialiasing::Project;

    // Darkens the ambient light where a surface sits in a corner; 0 turns it off.
    float ambientOcclusion = 1.0f;
    // How far, in meters, a surface looks around itself for what hides the sky.
    float ambientOcclusionRadius = 0.5f;
    // How much of what the screen shows smooth surfaces reflect; 0 turns it off.
    float screenReflections = 0.0f;
    // How many steps a ray takes at most: more find thinner things, and cost more.
    std::int32_t screenReflectionSteps = 64;
    // How reflections fade in leaving a surface and out towards the end of the ray, as powers.
    float screenReflectionFadeIn = 0.15f;
    float screenReflectionFadeOut = 0.5f;
    // How far behind something a ray may pass, in meters, and still meet it.
    float screenReflectionTolerance = 0.2f;
    // How much of the halo of very bright things is added back to the image; 0 turns it off.
    float bloom = 0.05f;
    // The brightness, after exposure, a pixel must pass before it glows.
    float bloomThreshold = 1.0f;
    // Darkens the corners of the image, from 0 to 1.
    float vignette = 0.0f;
    // Adds noise to the image, as film does.
    float grain = 0.0f;
    // Pulls red and blue apart towards the edges, as a lens does.
    float chromaticAberration = 0.0f;
    // A table of colors, kept as a strip of squares, applied to the image once it is tonemapped.
    // The texture must be imported without the sRGB encoding.
    asset::AssetId colorTable;
    // Depth of field, as a lens gives it: sharp at the focus distance, in meters, blurred before and
    // after it, the more so the wider the aperture (the smaller its f-number), bright points spread
    // into disks. The focal length follows the field of view, on a full-frame sensor. With auto
    // focus, it focuses on what the middle of the image shows.
    bool depthOfField = false;
    float focusDistance = 10.0f;
    float aperture = 2.8f;
    bool autoFocus = false;
    // Blurs what moves across the image while the shutter is open, the camera included: the share of
    // a frame it stays open, 0.5 for a shutter of 180 degrees; 0 turns it off.
    float motionBlur = 0.0f;
    // The colour grading, before the tonemapping. A saturation and a contrast of 1 and a white filter
    // leave the image as it is; the temperature cools (towards -1) or warms (towards 1) its white
    // balance, the tint greens (towards -1) or purples (towards 1) it.
    float saturation = 1.0f;
    float contrast = 1.0f;
    math::Vec3 colorFilter{1.0f};
    float temperature = 0.0f;
    float tint = 0.0f;
};
DEVEX_DECLARE_ENGINE_REFLECTION(Camera);

// Sunlight travelling along -Z of its entity.
struct DEVEX_API DirectionalLight
{
    // Linear color, multiplied by the color of the temperature.
    math::Vec3 color{1.0f};
    // In kelvins; 6500 is neutral white, lower is warmer, higher is cooler.
    float temperature = 6500.0f;
    // In lux: about 100000 for direct sunlight, 400 at sunrise.
    float illuminance = 100000.0f;
    // Cascaded shadow maps; only the first directional light casts shadows.
    bool castShadows = true;
    // Distance from the camera, in meters, beyond which nothing is shadowed.
    float shadowDistance = 80.0f;
    // The angle its disk takes in the sky, in radians, as Godot's light_angular_distance: above 0, its shadows are sharp at the
    // foot of what casts them and soften as they leave it. The real sun takes half a degree.
    float angularSize = 0.0f;
    // With an Atmosphere in the scene, the light takes the colour and the strength the air lets
    // through towards the camera: white at noon, orange and faint at sunset, gone at night. Its
    // illuminance is then the one above the air.
    bool followAtmosphere = true;
};
DEVEX_DECLARE_ENGINE_REFLECTION(DirectionalLight);

// Light emitted in every direction from the position of its entity.
struct DEVEX_API PointLight
{
    math::Vec3 color{1.0f};
    float temperature = 6500.0f;
    // Luminous power in lumens: about 800 for a household bulb.
    float intensity = 800.0f;
    // Distance in meters at which the light fades out entirely.
    float range = 10.0f;
    // Casts a shadow all around it, which costs six views of the shadow atlas. Lights that do not
    // fit in the atlas keep their light and lose their shadow.
    bool castShadows = false;
    // Its diameter in meters, as Godot's light_size: above 0, its shadows soften as they leave what casts them.
    float size = 0.0f;
};
DEVEX_DECLARE_ENGINE_REFLECTION(PointLight);

// Light emitted in a cone along -Z of its entity.
struct DEVEX_API SpotLight
{
    math::Vec3 color{1.0f};
    float temperature = 6500.0f;
    // Luminous power in lumens, as if the light shone in every direction.
    float intensity = 800.0f;
    float range = 10.0f;
    // Half angles of the fully lit cone and of the cone where the light ends.
    float innerAngle = math::radians(20.0f);
    float outerAngle = math::radians(30.0f);
    // Casts a shadow inside its cone, which costs one view of the shadow atlas.
    bool castShadows = false;
    // Its diameter in meters, as the one of a PointLight.
    float size = 0.0f;
};
DEVEX_DECLARE_ENGINE_REFLECTION(SpotLight);

// The sky around the scene, which also lights it and appears in reflections. The renderer uses
// the first environment.
struct DEVEX_API Environment
{
    // An equirectangular high dynamic range texture; without one, the sky is a uniform color.
    asset::AssetId sky;
    // A material whose sky shader draws the sky in place of the texture; the color and the
    // intensity still tint and scale it.
    asset::AssetId skyMaterial;
    // Linear color of the uniform sky, and tint of the texture.
    math::Vec3 color{1.0f};
    // Luminance of a texel of value 1, in nits: about 10000 for a daylight sky.
    float intensity = 8000.0f;
    // Rotation of the sky around the vertical axis.
    float rotation = 0.0f;
};
DEVEX_DECLARE_ENGINE_REFLECTION(Environment);

// The air of a planet lit by the sun (the first DirectionalLight), as Unreal's SkyAtmosphere: it
// draws the sky in place of the Environment's, lights the scene with it, and hazes what is far
// away. The air scatters the light by its molecules (Rayleigh: blue sky, red sunsets) and its
// aerosols (Mie: the glow around the sun), and its ozone absorbs some, each thinning with
// altitude. The defaults are the Earth's; the ground of the scene, at height 0, is the planet's.
struct DEVEX_API Atmosphere
{
    // In kilometers: the radius of the planet, and how high the air reaches above its ground.
    float planetRadius = 6360.0f;
    float height = 100.0f;
    // Scattering by the molecules at the ground, per kilometer, for red, green and blue, and the
    // altitude in kilometers over which it falls by e.
    math::Vec3 rayleighScattering{0.005802f, 0.013558f, 0.0331f};
    float rayleighHeight = 8.0f;
    // Scattering and absorption by the aerosols at the ground, per kilometer, how much they throw
    // the light forward (from 0, in every direction, towards 1) and the altitude of their fall.
    float mieScattering = 0.003996f;
    float mieAbsorption = 0.000444f;
    float mieAnisotropy = 0.8f;
    float mieHeight = 1.2f;
    // Absorption by the ozone at the middle of its layer, per kilometer, which keeps the zenith
    // blue at dusk.
    math::Vec3 ozoneAbsorption{0.00065f, 0.001881f, 0.000085f};
    // The colour of the ground seen from above, which lights the air from below.
    math::Vec3 groundAlbedo{0.3f};
    // The disk of the sun in the sky: its angular diameter, and a factor of its brightness.
    float sunDiskSize = 0.0095f;
    float sunDiskIntensity = 1.0f;
    // Times the distance over which what is far away is hazed: above 1 for a scene smaller than
    // the world it shows; 0 hazes nothing.
    float aerialPerspective = 1.0f;
    // Times the light of the sky.
    float intensity = 1.0f;
};
DEVEX_DECLARE_ENGINE_REFLECTION(Atmosphere);

// Fog thickening towards the ground, lit by the sky and the sun, as Godot's and Unreal's height fog:
// what is far away fades into it, and the sky near the horizon too.
struct DEVEX_API Fog
{
    // The share of the light falling on the fog that it sends on, for red, green and blue.
    math::Vec3 color{0.75f, 0.8f, 0.9f};
    // How much of the light it stops per meter at `height`, and the height in meters over which
    // it thins out by e above it.
    float density = 0.01f;
    float height = 0.0f;
    float falloff = 20.0f;
    // Meters from the camera before which there is no fog.
    float startDistance = 0.0f;
    // The most of the view it can hide, from 0 to 1.
    float maxOpacity = 1.0f;
    // How much it glows around the sun, and how tightly (from 0, evenly, towards 1).
    float sunScattering = 1.0f;
    float sunAnisotropy = 0.6f;
    // How much it takes the colour of the sky behind it, from 0 to 1, as Godot's aerial perspective:
    // far away, it melts into the horizon.
    float skyBlend = 0.5f;
};
DEVEX_DECLARE_ENGINE_REFLECTION(Fog);

// A box that projects its textures onto the surfaces it holds, along its -Y, as Godot's Decal: they
// change before the light falls on them, and are lit and shaded with them. Scaled by its entity.
struct DEVEX_API Decal
{
    // Meters across X and Z, and along Y, the depth it projects through.
    math::Vec3 size{2.0f};
    // The colour laid on the surfaces, its alpha how much it covers.
    asset::AssetId albedo;
    // A normal map, in the tangent space of the box: X along its X, Y along its Z.
    asset::AssetId normal;
    // Occlusion, roughness and metalness in red, green and blue, as glTF's textures.
    asset::AssetId orm;
    asset::AssetId emission;
    // Tints the albedo and the emission; its alpha scales the whole decal.
    math::Vec4 modulate{1.0f};
    // How much of the colour it replaces, from 0 (only the other textures) to 1.
    float albedoMix = 1.0f;
    float emissionEnergy = 1.0f;
    // Fades it on surfaces turning away from its projection, as Godot's: 0 keeps it on all of them,
    // towards 1 only on those facing it.
    float normalFade = 0.0f;
    // How it fades from the middle of the box towards its top and its bottom: 0 not at all, higher
    // more and sooner (the exponent of Godot's fade curves).
    float upperFade = 0.3f;
    float lowerFade = 0.3f;
    // Fades it out from `distanceFadeBegin` meters from the camera, over `distanceFadeLength`.
    bool distanceFade = false;
    float distanceFadeBegin = 40.0f;
    float distanceFadeLength = 10.0f;
};
DEVEX_DECLARE_ENGINE_REFLECTION(Decal);

// Fog that fills the air around the camera and catches the light, as the Volumetric Fog of Godot's
// Environment: the sun shines through it in shafts past what casts shadows, local lights glow in
// it. It reaches `length` meters from the camera, beyond which the Fog of the scene takes over. The
// renderer uses the first one; FogVolume adds or removes fog here and there.
struct DEVEX_API VolumetricFog
{
    // How much light it stops per meter, everywhere.
    float density = 0.05f;
    // The share of the light it stops that it sends on, for red, green and blue.
    math::Vec3 albedo{1.0f};
    // Light it gives by itself, in nits per meter of fog, as a glowing mist.
    math::Vec3 emission{0.0f};
    float emissionEnergy = 1.0f;
    // Where the light it scatters goes: 0 evenly, towards 1 on along the light, below 0 back.
    float anisotropy = 0.2f;
    // How far from the camera it is computed, in meters, and how its slices crowd near the camera
    // (1 evenly, higher closer).
    float length = 64.0f;
    float detailSpread = 2.0f;
    // How much the light of the sky lights it, from 0, as Godot's ambient_inject.
    float ambientInject = 0.0f;
    // How much of it veils the sky, from 0 to 1, as Godot's sky_affect.
    float skyAffect = 1.0f;
    // Mixes each frame with the previous ones, which smooths its noise; 0 keeps every frame alone.
    bool temporalReprojection = true;
    float temporalAmount = 0.9f;
};
DEVEX_DECLARE_ENGINE_REFLECTION(VolumetricFog);

// How many rays the probes of a GlobalIllumination throw: more make a steadier light, for more of the time of the GPU.
enum class GlobalIlluminationQuality : std::uint8_t
{
    Low,
    Medium,
    High,
};

// The light the surfaces send each other, worked out as the game runs, as the SDFGI of Godot's Environment: a lamp lights a room by
// its walls, a red curtain reddens the floor, and a door that opens lets the day in, all within about a second. Around the camera,
// the scene is kept as small cubes the light bounces between; meshes, solids and terrains take part in it, while what follows bones
// only receives it. The baked light of a LightProbeVolume comes before it. The renderer uses the first one; Forward+ only.
struct DEVEX_API GlobalIllumination
{
    // The meters of a cube near the camera: walls thinner than it may let some light through. Smaller ones reach less far.
    float cellSize = 0.2f;
    // How many grids of cubes there are around the camera, from 1 to 6, each twice as coarse and reaching twice as far as the one
    // before it: the first ones 13 meters away, the fourth 102.
    std::int32_t cascades = 4;
    GlobalIlluminationQuality quality = GlobalIlluminationQuality::Medium;
    // Multiplies the light it gives.
    float energy = 1.0f;
    // How much of the light that bounced once bounces again, from 0 for a single bounce to 1 for all of them.
    float bounceFeedback = 1.0f;
    // Whether the sky gives its light through what is open to it; without, only the lights and what glows do.
    bool readSkyLight = true;
    // How far off itself a surface reads the light around it: more where the light leaks through walls, less where it misses
    // small things.
    float normalBias = 1.0f;
};
DEVEX_DECLARE_ENGINE_REFLECTION(GlobalIllumination);

enum class FogVolumeShape : std::uint8_t
{
    Box,
    Ellipsoid,
    // Everywhere, to change the fog of the whole scene.
    World,
};

// Fog added in a box or an ellipsoid, or taken away with a negative density, as Godot's FogVolume.
// Seen only where a VolumetricFog is computed. Scaled by its entity.
struct DEVEX_API FogVolume
{
    FogVolumeShape shape = FogVolumeShape::Box;
    // Meters along the axes of its entity, centred on it.
    math::Vec3 size{2.0f};
    // Added to the density of the VolumetricFog; negative carves it out.
    float density = 1.0f;
    math::Vec3 albedo{1.0f};
    math::Vec3 emission{0.0f};
    // Thins it out going up from its centre, by e every 1/heightFalloff meters; 0 keeps it even.
    float heightFalloff = 0.0f;
    // The share of its size over which it fades at its edges.
    float edgeFade = 0.1f;
};
DEVEX_DECLARE_ENGINE_REFLECTION(FogVolume);

// Settings of the image that take the place of the camera's where the camera stands in its box,
// fading in over the blend distance around it, as Unreal's PostProcessVolume and Unity's Volume: a
// cave greyer and bluer, a hall warmer. A global one acts everywhere. Each setting it changes has an
// override that says so; where volumes overlap, those of higher priority come over the others.
struct DEVEX_API PostProcessVolume
{
    bool global = false;
    // The box, in meters along the axes of its entity, centered on it; a scale grows it.
    math::Vec3 size{10.0f};
    float blendDistance = 2.0f;
    // How much of its settings it gives at most, from 0 to 1.
    float weight = 1.0f;
    std::int32_t priority = 0;
    bool overrideExposure = false;
    float exposureCompensation = 0.0f;
    bool overrideBloom = false;
    float bloom = 0.05f;
    float bloomThreshold = 1.0f;
    bool overrideVignette = false;
    float vignette = 0.0f;
    bool overrideGrain = false;
    float grain = 0.0f;
    bool overrideChromaticAberration = false;
    float chromaticAberration = 0.0f;
    bool overrideAmbientOcclusion = false;
    float ambientOcclusion = 1.0f;
    bool overrideScreenReflections = false;
    float screenReflections = 1.0f;
    bool overrideDepthOfField = false;
    bool depthOfField = true;
    float focusDistance = 10.0f;
    float aperture = 2.8f;
    bool autoFocus = false;
    bool overrideMotionBlur = false;
    float motionBlur = 0.5f;
    bool overrideSaturation = false;
    float saturation = 1.0f;
    bool overrideContrast = false;
    float contrast = 1.0f;
    bool overrideColorFilter = false;
    math::Vec3 colorFilter{1.0f};
    bool overrideWhiteBalance = false;
    float temperature = 0.0f;
    float tint = 0.0f;
};
DEVEX_DECLARE_ENGINE_REFLECTION(PostProcessVolume);

// A terrain: the relief and the paint of its data, a .dvxterrain file the editor sculpts, laid over
// a square of `size` meters from the position of its entity along +X and +Z; its rotation and scale
// are ignored, as Unity's terrains do. Its layers are materials, painted or laid by rules on what is
// not painted; grass grows where it was painted. It collides as static ground.
struct DEVEX_API Terrain
{
    asset::AssetId data;
    float size = 256.0f;
    bool collision = true;
    bool castShadows = true;
    // The materials of the layers, at most eight: their colour, textures, roughness and normal
    // strength. The first one covers what nothing else does.
    std::vector<asset::AssetId> layers;
    // The meters one repeat of the textures of the layers covers.
    float textureSize = 4.0f;
    // How sharply two layers meet, the brighter texels of each showing through first.
    float blendSharpness = 0.5f;
    // On slopes, the textures are projected along the three axes rather than stretched.
    bool triplanar = true;
    // What lies where nothing is painted: the slope layer on slopes steeper than the angle, the
    // height layer above the height, the base layer elsewhere; -1 leaves a rule out. The transition
    // takes autoBlend of the angle or of the height.
    std::int32_t autoBaseLayer = 0;
    std::int32_t autoSlopeLayer = 1;
    float autoSlope = math::radians(32.0f);
    std::int32_t autoHeightLayer = -1;
    float autoHeight = 60.0f;
    float autoBlend = 0.25f;
    // Blades of grass where it was painted, each as tall and wide as this, from the colour at its
    // foot to the colour at its tip, so many per square meter where it was painted fully, as far
    // as this from the camera, bending in the wind.
    math::Vec3 grassColor{0.06f, 0.16f, 0.03f};
    math::Vec3 grassTipColor{0.32f, 0.48f, 0.12f};
    float grassHeight = 0.5f;
    float grassWidth = 0.05f;
    float grassDensity = 24.0f;
    float grassDistance = 30.0f;
    float windStrength = 0.25f;
    float windSpeed = 1.2f;
};
DEVEX_DECLARE_ENGINE_REFLECTION(Terrain);

// The width of each face of the capture of a reflection probe. The values are stored in scenes: never
// reorder them.
enum class ProbeResolution : std::uint8_t
{
    // 128 pixels: rough surfaces, small rooms.
    Low,
    // 256 pixels.
    Medium,
    // 512 pixels: mirrors and polished floors.
    High,
};

[[nodiscard]] constexpr std::uint32_t probePixels(ProbeResolution resolution) noexcept
{
    return resolution == ProbeResolution::Low ? 128 : resolution == ProbeResolution::High ? 512 : 256;
}

// The light around a point, captured by the editor as a cube map, which the surfaces inside the box
// of the probe reflect in place of the sky: a room reflects its walls rather than the sky outside,
// as Godot's ReflectionProbe. Where boxes overlap, the smallest one wins, and each fades towards its
// edges into the probes around it and the sky. Baking writes the capture next to the scene.
struct DEVEX_API ReflectionProbe
{
    // The box it reaches, in meters, centered on its entity and turned with it.
    math::Vec3 size{10.0f, 5.0f, 10.0f};
    // Where it captures from, from the center of the box, in its axes.
    math::Vec3 captureOffset{0.0f};
    // How far inside its box it fades out, in meters.
    float blendDistance = 1.0f;
    // Times the light it reflects.
    float intensity = 1.0f;
    // Corrects what it reflects for the walls of its box (parallax), as for a room; off, reflections
    // seem infinitely far, as for an open space.
    bool boxProjection = true;
    ProbeResolution resolution = ProbeResolution::Medium;
    // The capture baked by the editor.
    asset::AssetId capture;
};
DEVEX_DECLARE_ENGINE_REFLECTION(ReflectionProbe);

// The light at the points of a grid in a box, baked by the editor, which lights the surfaces inside
// the box in place of the sky: a closed room grows dark, a red wall reddens the floor, as Unity's light
// probe volumes. Where boxes overlap, the smallest one wins, and each fades towards its edges into the
// volumes around it and the sky. Baking writes the light next to the scene.
struct DEVEX_API LightProbeVolume
{
    // The box it fills, in meters, centered on its entity and turned with it.
    math::Vec3 size{10.0f, 4.0f, 10.0f};
    // Meters between two probes: the box takes as many as fit, two at least along each axis. Closer
    // probes follow light that changes quickly, and take longer to bake.
    float spacing = 1.0f;
    // How far inside its box it fades out, in meters.
    float blendDistance = 0.5f;
    // Times the light it gives.
    float intensity = 1.0f;
    // How many times the light bounces off the surfaces when baked: 1 brings the light that reached a
    // surface once, each more one bake of every probe more.
    std::int32_t bounces = 2;
    // The light baked by the editor.
    asset::AssetId irradiance;
};
DEVEX_DECLARE_ENGINE_REFLECTION(LightProbeVolume);

// The probes of a volume along each axis, for its box and its spacing, as baking places them.
[[nodiscard]] DEVEX_API std::array<std::uint32_t, 3> probeCounts(const LightProbeVolume& volume) noexcept;

} // namespace devex::scene

template <>
struct devex::reflection::EnumNames<devex::scene::Tonemapper>
{
    static constexpr std::array<std::string_view, 4> names{"agx", "pbr_neutral", "aces", "none"};
};

template <>
struct devex::reflection::EnumNames<devex::scene::Antialiasing>
{
    static constexpr std::array<std::string_view, 3> names{"none", "temporal", "project"};
};

template <>
struct devex::reflection::EnumNames<devex::scene::GlobalIlluminationQuality>
{
    static constexpr std::array<std::string_view, 3> names{"low", "medium", "high"};
};

template <>
struct devex::reflection::EnumNames<devex::scene::FogVolumeShape>
{
    static constexpr std::array<std::string_view, 3> names{"box", "ellipsoid", "world"};
};

template <>
struct devex::reflection::EnumNames<devex::scene::Projection>
{
    static constexpr std::array<std::string_view, 2> names{"perspective", "orthographic"};
};

template <>
struct devex::reflection::EnumNames<devex::scene::ProbeResolution>
{
    static constexpr std::array<std::string_view, 3> names{"128", "256", "512"};
};
