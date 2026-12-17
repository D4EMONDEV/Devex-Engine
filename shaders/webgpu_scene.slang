// The scene of the WebGPU renderer, compiled to WGSL with the shaders that import it: what a frame binds in its group 0,
// the light the sun, the local lights and the environment give a surface, with their shadows, and the height fog, as
// pbr.slang and common.slang give them in Vulkan. The matrices of the shadows read here are those of Vulkan's clip
// space, Y down, whose texture coordinates go down too: the shadow maps were drawn with the same matrices turned to
// WebGPU's.
module webgpu_scene;

import soft_shadow;
import surface_details;
import surface_shading;

public struct SceneData
{
    public float4x4 viewProjection;
    public float4x4 view;
    public float3 cameraPosition;
    public float exposure;
    // The way the light of the sun goes, and its illuminance; 1 when there is a sun.
    public float3 sunDirection;
    public uint sunEnabled;
    public float3 sunIlluminance;
    public uint lightCount;
    // The colour times the intensity of the environment, and its rotation around Y.
    public float3 sky;
    public float environmentRotation;
    public float specularMipCount;
    // How many decals the frame lays on its surfaces.
    public uint decalCount;
    // The size of the image in pixels, which the shaders of the project read.
    public float viewportWidth;
    public float viewportHeight;
    // The cascades of the sun's shadow: where each ends, how wide its texels are, and how far the shadows go; 1 when
    // the sun casts them.
    public float4x4 cascadeViewProjections[4];
    public float4 cascadeSplits;
    public float4 cascadeTexelSizes;
    public float shadowDistance;
    public uint sunCastsShadows;
    // The time of the game in seconds, which the shaders of the project read.
    public float time;
    // The tangent of half the angle the sun takes in the sky, 0 for shadows that stay sharp.
    public float sunSoftness;
    // The sky's directions from the clip space of the image.
    public float4x4 skyInverseViewProjection;
    // The height fog, as render::GpuAtmosphere packs it; a density of 0 for none.
    public float3 fogColor;
    public float fogDensity;
    public float fogHeight;
    public float fogFalloff;
    public float fogStart;
    public float fogMaxOpacity;
    public float fogSunScattering;
    public float fogSunAnisotropy;
    public float fogSkyBlend;
    public float padding5;
    // The world from the clip space of the image, for the surfaces the depth of the scene keeps.
    public float4x4 inverseViewProjection;
};

// One view of the atlas of the local lights' shadows, and where its tile lies in the atlas.
public struct ShadowView
{
    public float4x4 viewProjection;
    public float4 tile;
};

// A light as render::GpuLight lays it out.
public struct Light
{
    public float3 position;
    public float range;
    public float3 direction;
    public float spotScale;
    public float3 intensity;
    public float spotOffset;
    public int firstShadowView;
    public float size;
    public float padding0;
    public float padding1;
};

[[vk::binding(0, 0)]]
public ConstantBuffer<SceneData> scene;
[[vk::binding(1, 0)]]
public StructuredBuffer<Light> lights;
[[vk::binding(4, 0)]]
public TextureCube irradianceEnvironment;
[[vk::binding(5, 0)]]
public TextureCube specularEnvironment;
[[vk::binding(6, 0)]]
public Texture2D brdfLut;
[[vk::binding(7, 0)]]
public SamplerState clampSampler;
[[vk::binding(8, 0)]]
public StructuredBuffer<ShadowView> shadowViews;
[[vk::binding(9, 0)]]
public DepthTexture2DArray shadowMap;
[[vk::binding(10, 0)]]
public DepthTexture2D localShadowMap;
[[vk::binding(11, 0)]]
public SamplerComparisonState shadowSampler;
[[vk::binding(12, 0)]]
public Texture2D skyTexture;
[[vk::binding(13, 0)]]
public SamplerState skySampler;

// A cascade of the sun, and the tile of a local light, as soft_shadow.slang reads them.
struct CascadeMap : IShadowMap
{
    uint cascade;
    float size;

    float depthAt(float2 uv)
    {
        if (any(uv < 0.0) || any(uv >= 1.0))
        {
            return 1.0;
        }
        return shadowMap.Load(int4(int2(uv * size), int(cascade), 0));
    }

    float litAt(float2 uv, float depth)
    {
        if (any(uv < 0.0) || any(uv > 1.0))
        {
            return 1.0;
        }
        return shadowMap.SampleCmpLevelZero(shadowSampler, float3(uv, float(cascade)), depth);
    }
};

struct AtlasMap : IShadowMap
{
    // Every tap stays inside the tile, so that a shadow never leaks into its neighbour.
    float4 tile;
    float2 size;

    float2 inTile(float2 uv)
    {
        return tile.xy + clamp(uv, float2(0.001), float2(0.999)) * tile.zw;
    }

    float depthAt(float2 uv)
    {
        return localShadowMap.Load(int3(int2(inTile(uv) * size), 0));
    }

    float litAt(float2 uv, float depth)
    {
        return localShadowMap.SampleCmpLevelZero(shadowSampler, inTile(uv), depth);
    }
};

// The same through a sun that has a size.
float softCascadeShadow(Surface surface, uint cascade)
{
    const float texelSize = scene.cascadeTexelSizes[cascade];
    const float3 position = surface.position + surface.normal * texelSize * 1.5;
    const ShadowReceiver receiver = parallelReceiver(scene.cascadeViewProjections[cascade], position, surface.normal, 0.0005);
    if (any(receiver.uv < 0.0) || any(receiver.uv > 1.0) || receiver.depth > 1.0)
    {
        return 1.0;
    }
    uint width;
    uint height;
    uint layers;
    shadowMap.GetDimensions(width, height, layers);
    CascadeMap map;
    map.cascade = cascade;
    map.size = float(width);
    const float wide = scene.sunSoftness / (texelSize * float(width));
    return softShadow(map, receiver, wide * max(receiver.distanceAt(receiver.depth), 0.0), wide, 1.0 / float(width),
                      tapTurn(surface.fragmentCoordinate, 0.0));
}

float cascadeShadow(Surface surface, uint cascade)
{
    if (scene.sunSoftness > 0.0)
    {
        return softCascadeShadow(surface, cascade);
    }
    // Moving the point along its normal by a texel keeps surfaces from shadowing themselves.
    const float texelSize = scene.cascadeTexelSizes[cascade];
    const float3 offsetPosition = surface.position + surface.normal * texelSize * 1.5;
    const float4 clip = mul(scene.cascadeViewProjections[cascade], float4(offsetPosition, 1.0));
    const float2 uv = clip.xy * 0.5 + 0.5;
    // 3x3 bilinear comparisons, read before anything leaves: WGSL wants every pixel to read its texture.
    uint width;
    uint height;
    uint layers;
    shadowMap.GetDimensions(width, height, layers);
    const float2 texel = 1.0 / float2(float(width), float(height));
    const float reference = clip.z - 0.0005;
    float lit = 0.0;
    for (int y = -1; y <= 1; ++y)
    {
        for (int x = -1; x <= 1; ++x)
        {
            lit += shadowMap.SampleCmpLevelZero(shadowSampler, float3(uv + float2(float(x), float(y)) * texel, float(cascade)),
                                                reference);
        }
    }
    if (any(uv < 0.0) || any(uv > 1.0) || clip.z > 1.0)
    {
        return 1.0;
    }
    return lit / 9.0;
}

public float sunShadow(Surface surface)
{
    if (scene.sunCastsShadows == 0 || surface.viewDistance >= scene.shadowDistance)
    {
        return 1.0;
    }
    for (uint cascade = 0; cascade < 4; ++cascade)
    {
        if (surface.viewDistance < scene.cascadeSplits[cascade])
        {
            const float shadow = cascadeShadow(surface, cascade);
            // Shadows fade out over the last tenth of their distance.
            const float fade = saturate((scene.shadowDistance - surface.viewDistance) / (0.1 * scene.shadowDistance));
            return lerp(1.0, shadow, fade);
        }
    }
    return 1.0;
}

// How much of a local light reaches the surface: 1 in the open, 0 behind something it lights.
public float localShadow(Surface surface, Light light, float3 toSurface)
{
    if (light.firstShadowView < 0)
    {
        return 1.0;
    }
    // A point light looks at the surface through the face of its cube that holds it.
    const uint view = uint(light.firstShadowView) + (light.spotScale == 0.0 ? cubeFace(toSurface) : 0);
    const ShadowView shadow = shadowViews[view];
    uint width;
    uint height;
    localShadowMap.GetDimensions(width, height);
    const LocalShadowPoint point = localShadowPoint(shadow.viewProjection, surface.position, surface.normal, shadow.tile.z * float(width));
    const float4 clip = point.clip;
    const float2 uv = clip.xy / max(abs(clip.w), 1e-6) * 0.5 + 0.5;
    const float2 atlasTexel = 1.0 / float2(float(width), float(height));
    if (light.size > 0.0)
    {
        if (clip.w <= 0.0 || any(uv < 0.0) || any(uv > 1.0) || clip.z > clip.w)
        {
            return 1.0;
        }
        const ShadowReceiver receiver =
            perspectiveReceiver(shadow.viewProjection, clip, point.depth, point.position - light.position, surface.normal);
        AtlasMap map;
        map.tile = shadow.tile;
        map.size = float2(float(width), float(height));
        // Half the light, seen from the point at its distance.
        const float wide = light.size * 0.25 * length(shadow.viewProjection[0].xyz) / clip.w;
        return softShadow(map, receiver, wide * 3.0, wide, atlasTexel.x / max(shadow.tile.z, 1e-6), tapTurn(surface.fragmentCoordinate, 0.0));
    }
    const float reference = point.depth;
    float lit = 0.0;
    for (int y = -1; y <= 1; ++y)
    {
        for (int x = -1; x <= 1; ++x)
        {
            // Every tap stays inside the tile, so that a shadow never leaks into its neighbour.
            const float2 tileUv = clamp(uv + float2(float(x), float(y)) * atlasTexel / max(shadow.tile.z, 1e-6), 0.001, 0.999);
            lit += localShadowMap.SampleCmpLevelZero(shadowSampler, shadow.tile.xy + tileUv * shadow.tile.zw, reference);
        }
    }
    if (clip.w <= 0.0 || any(uv < 0.0) || any(uv > 1.0) || clip.z > clip.w)
    {
        return 1.0;
    }
    return lit / 9.0;
}

// What a light gives a surface: the physical one, or the light() of a shader of the project in its place, as pbr.slang
// has it for Vulkan.
public interface IWebLight
{
    // The luminance a light adds: it comes from `toLight`, with `color` the illuminance it brings at normal incidence, of
    // which `attenuation` reaches the surface past its range, its cone and the shadows.
    float3 shade(Surface surface, float3 toLight, float3 color, float attenuation, bool directional);
    // Whether shadows fall on it, and the side of the surface they are looked for from, as pbr.slang's ILightModel.
    bool shadowed();
    float3 shadowSide(Surface surface, float3 toLight);
};

public struct WebPhysicalLight : IWebLight
{
    public float3 shade(Surface surface, float3 toLight, float3 color, float attenuation, bool directional)
    {
        return shadeLight(surface, toLight, color * attenuation);
    }

    public bool shadowed()
    {
        return true;
    }

    public float3 shadowSide(Surface surface, float3 toLight)
    {
        return surface.normal;
    }
};

// The light of a surface with details (surface_details.slang).
public struct WebLayeredLight : IWebLight
{
    public SurfaceLayers layers;
    public bool receivesShadows;

    public float3 shade(Surface surface, float3 toLight, float3 color, float attenuation, bool directional)
    {
        return attenuation > 0.0 ? shadeLayers(surface, layers, toLight, color * attenuation) : float3(0.0);
    }

    public bool shadowed()
    {
        return receivesShadows;
    }

    public float3 shadowSide(Surface surface, float3 toLight)
    {
        return litSide(layers, surface.normal, toLight);
    }
};

Surface seenFrom<Model : IWebLight>(Surface surface, Model model, float3 toLight)
{
    Surface seen = surface;
    seen.normal = model.shadowSide(surface, toLight);
    return seen;
}

// The light of the environment, from its baked maps.
public float3 environmentLuminance(Surface surface)
{
    const float NoV = saturate(dot(surface.normal, surface.view));
    const float3 reflected = reflect(-surface.view, surface.normal);
    const float angle = -scene.environmentRotation;
    const float3 irradiance =
        irradianceEnvironment.SampleLevel(clampSampler, rotateAroundY(surface.normal, angle), 0.0).rgb * scene.sky;
    const float lod = surface.roughness * (scene.specularMipCount - 1.0);
    const float3 prefiltered =
        specularEnvironment.SampleLevel(clampSampler, rotateAroundY(reflected, angle), lod).rgb * scene.sky;
    const float2 brdf = brdfLut.SampleLevel(clampSampler, float2(NoV, surface.roughness), 0.0).rg;
    return ambientLight(surface, irradiance, prefiltered, brdf);
}

// The light of the local lights, all of them, and of the sun, through a light model.
public float3 directLuminance<Model : IWebLight>(Surface surface, Model model)
{
    float3 luminance = float3(0.0);
    for (uint index = 0; index < scene.lightCount; ++index)
    {
        const Light light = lights[index];
        const float3 toLight = light.position - surface.position;
        const float3 direction = toLight * rsqrt(max(dot(toLight, toLight), 1e-8));
        float attenuation = localAttenuation(toLight, light.range, light.direction, light.spotScale, light.spotOffset);
        if (model.shadowed())
        {
            attenuation *= localShadow(seenFrom(surface, model, direction), light, -toLight);
        }
        luminance += model.shade(surface, direction, light.intensity, attenuation, false);
    }
    if (scene.sunEnabled != 0)
    {
        const float3 toSun = -scene.sunDirection;
        const float lit = model.shadowed() ? sunShadow(seenFrom(surface, model, toSun)) : 1.0;
        luminance += model.shade(surface, toSun, scene.sunIlluminance, lit, true);
    }
    return luminance;
}

// The luminance leaving a surface towards the viewer, before exposure: the environment from its baked maps, the local
// lights, all of them, and the sun.
public float3 surfaceLight(Surface surface)
{
    // The environment, from its baked maps.
    const float NoV = saturate(dot(surface.normal, surface.view));
    const float3 reflected = reflect(-surface.view, surface.normal);
    const float angle = -scene.environmentRotation;
    const float3 irradiance =
        irradianceEnvironment.SampleLevel(clampSampler, rotateAroundY(surface.normal, angle), 0.0).rgb * scene.sky;
    const float lod = surface.roughness * (scene.specularMipCount - 1.0);
    const float3 prefiltered =
        specularEnvironment.SampleLevel(clampSampler, rotateAroundY(reflected, angle), lod).rgb * scene.sky;
    const float2 brdf = brdfLut.SampleLevel(clampSampler, float2(NoV, surface.roughness), 0.0).rg;
    float3 luminance = ambientLight(surface, irradiance, prefiltered, brdf);

    // The local lights, all of them, and the sun.
    for (uint index = 0; index < scene.lightCount; ++index)
    {
        const Light light = lights[index];
        const float3 toLight = light.position - surface.position;
        const float3 direction = toLight * rsqrt(max(dot(toLight, toLight), 1e-8));
        const float attenuation = localAttenuation(toLight, light.range, light.direction, light.spotScale, light.spotOffset) *
                                  localShadow(surface, light, -toLight);
        luminance += shadeLight(surface, direction, light.intensity * attenuation);
    }
    if (scene.sunEnabled != 0)
    {
        luminance += shadeLight(surface, -scene.sunDirection, scene.sunIlluminance * sunShadow(surface));
    }
    return luminance;
}

// The light of the environment on a surface with details: its varnish, its stretched reflections, what goes through it...
public float3 layeredEnvironment(Surface surface, SurfaceLayers layers)
{
    const float NoV = saturate(dot(surface.normal, surface.view));
    const float angle = -scene.environmentRotation;
    const float3 irradiance = irradianceEnvironment.SampleLevel(clampSampler, rotateAroundY(surface.normal, angle), 0.0).rgb * scene.sky;
    const float3 behind = irradianceEnvironment.SampleLevel(clampSampler, rotateAroundY(-surface.normal, angle), 0.0).rgb * scene.sky;
    const float levels = scene.specularMipCount - 1.0;
    const float3 prefiltered =
        specularEnvironment.SampleLevel(clampSampler, rotateAroundY(reflectedDirection(surface, layers), angle), surface.roughness * levels).rgb * scene.sky;
    const float3 varnish =
        specularEnvironment.SampleLevel(clampSampler, rotateAroundY(reflect(-surface.view, layers.facing), angle), layers.clearcoatRoughness * levels).rgb *
        scene.sky;
    const float2 brdf = brdfLut.SampleLevel(clampSampler, float2(NoV, surface.roughness), 0.0).rg;
    return ambientLayers(surface, layers, irradiance, behind, prefiltered, brdf, varnish);
}

// The light of the local lights and of the sun on it.
public float3 layeredLights(Surface surface, SurfaceLayers layers, bool receivesShadows)
{
    WebLayeredLight model;
    model.layers = layers;
    model.receivesShadows = receivesShadows;
    return directLuminance(surface, model);
}

// Both, as surfaceLight.
public float3 layeredLight(Surface surface, SurfaceLayers layers, bool receivesShadows)
{
    return layeredEnvironment(surface, layers) + layeredLights(surface, layers, receivesShadows);
}

// How far the fog is looked through towards the sky, in meters.
public static const float skyFogDistance = 20000.0;

// The light the fog sends towards the camera, in nits: the sky around it and the sun through it.
public float3 fogLight(float3 direction)
{
    const float3 flat = normalize(float3(direction.x, 0.0, direction.z) + float3(0.0, 1e-4, 0.0));
    const float angle = -scene.environmentRotation;
    const float3 ambient = (irradianceEnvironment.SampleLevel(clampSampler, rotateAroundY(float3(0.0, 1.0, 0.0), angle), 0.0).rgb +
                            irradianceEnvironment.SampleLevel(clampSampler, rotateAroundY(flat, angle), 0.0).rgb) *
                           0.5 * scene.sky;
    float3 sun = float3(0.0);
    if (scene.sunEnabled != 0)
    {
        sun = scene.sunIlluminance * henyeyGreenstein(dot(direction, -scene.sunDirection), scene.fogSunAnisotropy) *
              scene.fogSunScattering;
    }
    const float3 lit = scene.fogColor * (ambient + sun);
    if (scene.fogSkyBlend <= 0.0)
    {
        return lit;
    }
    // The sky at the horizon behind it, which the far fog melts into.
    const float3 level = normalize(float3(direction.x, max(direction.y, 0.02), direction.z));
    const float3 behind = specularEnvironment.SampleLevel(clampSampler, rotateAroundY(level, angle), 2.0).rgb * scene.sky;
    return lerp(lit, behind, saturate(scene.fogSkyBlend));
}

// What the fog makes of a point `exposed` shows: hidden by it, as far as it lies from the camera. Takes and gives
// colours already exposed.
public float3 applyFog(float3 exposed, float3 position)
{
    if (scene.fogDensity <= 0.0)
    {
        return exposed;
    }
    const float3 offset = position - scene.cameraPosition;
    const float distance = length(offset);
    const float3 direction = offset / max(distance, 1e-4);
    const float opacity = heightFogOpacity(scene.cameraPosition, direction, distance, scene.fogStart, scene.fogDensity,
                                           scene.fogFalloff, scene.fogHeight, scene.fogMaxOpacity);
    return lerp(exposed, fogLight(direction) * scene.exposure, opacity);
}
