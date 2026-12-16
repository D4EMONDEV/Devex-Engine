// Draws meshes for WebGPU, compiled to WGSL: the surfaces of geometry.slang, with the decals of decal_layer.slang laid
// on them, lit by the sun, the local lights and the environment as pbr.slang lights them, with their shadows, and
// veiled by the fog, without the air (after the 1.0). The scene and its light come from webgpu_scene.slang. The
// decals read their textures from two atlases, colours and data, as Godot's mobile renderer does. The
// instances of a draw lie in a storage buffer from the first its draw names; a skinned one blends the bones of its
// pose, which already reach the world, in the vertex shader. Each material binds its textures with their samplers.

import decal_layer;
import surface_details;
import surface_shading;
import webgpu_scene;

struct Instance
{
    float4x4 world;
    // The bones of a skinned instance among those of the frame; 0 bones for a rigid one.
    uint firstBone;
    uint boneCount;
    uint padding0;
    uint padding1;
};

struct MaterialData
{
    float4 baseColorFactor;
    float3 emissiveFactor;
    float alphaCutoff;
    float metallicFactor;
    float roughnessFactor;
    float normalScale;
    float occlusionStrength;
    // 0 opaque, 1 mask, 2 blend.
    uint alphaMode;
    uint doubleSided;
    // What it does past the simple surface (asset::surface), and the numbers of it.
    uint features;
    uint padding1;
    float4 details[8];
};

struct DrawData
{
    uint first;
    uint padding0;
    uint padding1;
    uint padding2;
};

[[vk::binding(2, 0)]]
StructuredBuffer<Instance> instances;
[[vk::binding(3, 0)]]
StructuredBuffer<float4x4> bones;

[[vk::binding(0, 1)]]
ConstantBuffer<MaterialData> material;
[[vk::binding(1, 1)]]
Texture2D baseColorTexture;
[[vk::binding(2, 1)]]
Texture2D metallicRoughnessTexture;
[[vk::binding(3, 1)]]
Texture2D normalTexture;
[[vk::binding(4, 1)]]
Texture2D occlusionTexture;
[[vk::binding(5, 1)]]
Texture2D emissiveTexture;
[[vk::binding(6, 1)]]
SamplerState baseColorSampler;
[[vk::binding(7, 1)]]
SamplerState metallicRoughnessSampler;
[[vk::binding(8, 1)]]
SamplerState normalSampler;
[[vk::binding(9, 1)]]
SamplerState occlusionSampler;
[[vk::binding(10, 1)]]
SamplerState emissiveSampler;

[[vk::binding(0, 2)]]
ConstantBuffer<DrawData> draw;

// A decal of the frame, as the renderer packs it: its box and fades, and where each texture lies in its atlas, its
// corner and its size from 0 to 1; a size of 0 for none.
struct AtlasDecal
{
    float4x4 worldToDecal;
    float4 axisX;
    float4 axisZ;
    float4 axisY;
    float4 modulate;
    float albedoMix;
    float emissionEnergy;
    float normalFade;
    float upperFade;
    float lowerFade;
    float fadeBegin;
    float fadeLength;
    float padding0;
    float4 rects[4];
};

[[vk::binding(14, 0)]]
StructuredBuffer<AtlasDecal> decals;
// The albedo and emission of the decals, in sRGB, and their normal and ORM maps.
[[vk::binding(15, 0)]]
Texture2D decalColors;
[[vk::binding(16, 0)]]
Texture2D decalData;
[[vk::binding(17, 0)]]
SamplerState decalSampler;

static const float decalAtlasSize = 2048.0;

struct AtlasTextures : IDecalTextures
{
    float4 rects[4];

    bool has(uint kind)
    {
        return rects[kind].z > 0.0;
    }

    float4 read(uint kind, float2 uv, float2 slopeX, float2 slopeY)
    {
        const float4 rect = rects[kind];
        // Half a texel inside its rectangle, so that its neighbours never bleed in.
        const float2 margin = 0.5 / (rect.zw * decalAtlasSize);
        const float2 inside = rect.xy + clamp(uv, margin, 1.0 - margin) * rect.zw;
        if (kind == decalAlbedo || kind == decalEmission)
        {
            return decalColors.SampleGrad(decalSampler, inside, slopeX * rect.zw, slopeY * rect.zw);
        }
        return decalData.SampleGrad(decalSampler, inside, slopeX * rect.zw, slopeY * rect.zw);
    }
};

DecalShape shapeOf(AtlasDecal decal)
{
    DecalShape shape;
    shape.worldToDecal = decal.worldToDecal;
    shape.axisX = decal.axisX;
    shape.axisZ = decal.axisZ;
    shape.axisY = decal.axisY;
    shape.modulate = decal.modulate;
    shape.albedoMix = decal.albedoMix;
    shape.emissionEnergy = decal.emissionEnergy;
    shape.normalFade = decal.normalFade;
    shape.upperFade = decal.upperFade;
    shape.lowerFade = decal.lowerFade;
    shape.fadeBegin = decal.fadeBegin;
    shape.fadeLength = decal.fadeLength;
    return shape;
}

static const uint alphaModeMask = 1;
static const uint alphaModeBlend = 2;

struct VertexInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
    float4 tangent : TANGENT;
};

struct SkinnedInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
    float4 tangent : TANGENT;
    uint4 joints : BLENDINDICES;
    float4 weights : BLENDWEIGHT;
};

struct SurfaceVertex
{
    float4 position : SV_Position;
    float3 worldPosition : POSITION;
    float3 normal : NORMAL;
    float4 tangent : TANGENT;
    float2 uv : TEXCOORD0;
};

SurfaceVertex surfaceVertex(float4x4 world, float3 position, float3 normal, float2 uv, float4 tangent)
{
    const float4 worldPosition = mul(world, float4(position, 1.0));
    SurfaceVertex output;
    output.position = mul(scene.viewProjection, worldPosition);
    output.worldPosition = worldPosition.xyz;
    output.normal = transformNormal(world, normal);
    output.tangent = float4(mul(float3x3(world), tangent.xyz), tangent.w * handedness(world));
    output.uv = uv;
    return output;
}

[shader("vertex")]
SurfaceVertex meshVertex(VertexInput vertex, uint instanceIndex : SV_InstanceID)
{
    const Instance instance = instances[draw.first + instanceIndex];
    return surfaceVertex(instance.world, vertex.position, vertex.normal, vertex.uv, vertex.tangent);
}

// Where a vertex of a skinned instance goes: by its bones, which already reach the world.
float4x4 posedWorld(Instance instance, uint4 joints, float4 weights)
{
    const uint first = instance.firstBone;
    float4x4 blended = bones[first + joints.x] * weights.x;
    blended += bones[first + joints.y] * weights.y;
    blended += bones[first + joints.z] * weights.z;
    blended += bones[first + joints.w] * weights.w;
    // Vertices left without weights stay where the instance is.
    const float total = weights.x + weights.y + weights.z + weights.w;
    return total > 0.0001 ? blended : instance.world;
}

[shader("vertex")]
SurfaceVertex skinnedVertex(SkinnedInput vertex, uint instanceIndex : SV_InstanceID)
{
    const Instance instance = instances[draw.first + instanceIndex];
    const float4x4 world = posedWorld(instance, vertex.joints, vertex.weights);
    return surfaceVertex(world, vertex.position, vertex.normal, vertex.uv, vertex.tangent);
}

// Lays the decals of the frame on a surface, in their order.
void layDecals(float3 position, float3 facing, float viewDistance, float3 positionDx, float3 positionDy, inout DecalLayer layer)
{
    for (uint index = 0; index < scene.decalCount; ++index)
    {
        const AtlasDecal decal = decals[index];
        AtlasTextures textures;
        textures.rects = decal.rects;
        layDecal(shapeOf(decal), textures, position, facing, viewDistance, positionDx, positionDy, layer);
    }
}

[shader("fragment")]
float4 meshFragment(SurfaceVertex input, bool frontFacing : SV_IsFrontFace) : SV_Target
{
    // Every texture is read first, where every pixel of a quad goes the same way, as WGSL wants it.
    const float4 baseSample = baseColorTexture.Sample(baseColorSampler, input.uv);
    const float4 metallicRoughness = metallicRoughnessTexture.Sample(metallicRoughnessSampler, input.uv);
    const float2 mappedNormal = normalTexture.Sample(normalSampler, input.uv).rg;
    const float occlusionSample = occlusionTexture.Sample(occlusionSampler, input.uv).r;
    const float3 emissiveSample = emissiveTexture.Sample(emissiveSampler, input.uv).rgb;
    // The slopes of the position, which the decals read their textures with.
    const float3 positionDx = ddx(input.worldPosition);
    const float3 positionDy = ddy(input.worldPosition);

    const float4 baseColor = material.baseColorFactor * baseSample;
    if (material.alphaMode == alphaModeMask && baseColor.a < material.alphaCutoff)
    {
        discard;
    }
    float3 normal = normalize(input.normal);
    const float3 tangent = input.tangent.xyz - normal * dot(normal, input.tangent.xyz);
    // Back faces of double-sided materials are lit as seen from their side.
    if (!frontFacing)
    {
        normal = -normal;
    }
    // Which way the surface itself faces, before its normal map: decals fade by it.
    const float3 facing = normal;
    normal = normalMapped(normal, tangent, input.tangent.w, mappedNormal, material.normalScale);
    const float viewDistance = -mul(scene.view, float4(input.worldPosition, 1.0)).z;

    // The material, then the decals laid on it before the light falls on them.
    DecalLayer layer;
    layer.baseColor = baseColor.rgb;
    layer.normal = normal;
    layer.metallic = saturate(material.metallicFactor * metallicRoughness.b);
    // Very low roughness makes highlights too small to sample: clamp it.
    layer.roughness = clamp(material.roughnessFactor * metallicRoughness.g, 0.045, 1.0);
    layer.occlusion = lerp(1.0, occlusionSample, material.occlusionStrength);
    // Emission is relative to the exposure: an emissive colour of 1 shows as white-ish on screen.
    layer.emission = material.emissiveFactor * emissiveSample;
    layDecals(input.worldPosition, facing, viewDistance, positionDx, positionDy, layer);

    Surface surface;
    surface.position = input.worldPosition;
    surface.normal = layer.normal;
    surface.view = normalize(scene.cameraPosition - input.worldPosition);
    surface.diffuseColor = layer.baseColor * (1.0 - layer.metallic);
    surface.f0 = lerp(float3(0.04), layer.baseColor, layer.metallic);
    surface.roughness = layer.roughness;
    surface.alpha = layer.roughness * layer.roughness;
    surface.occlusion = layer.occlusion;
    surface.viewDistance = viewDistance;
    surface.fragmentCoordinate = input.position.xy;

    const float3 luminance = surfaceLight(surface);
    const float3 emission = layer.emission;
    // A blended surface lets (1 - alpha) of what is behind it through; everything else covers it.
    const float alpha = material.alphaMode == alphaModeBlend ? saturate(baseColor.a) : 1.0;
    // Veiled by the fog between it and the camera.
    return float4(applyFog(luminance * scene.exposure + emission, surface.position), alpha);
}

// ---- The surfaces with details (surface_details.slang) ----

// The textures of the details, read with the sampler of the base colour, and what is behind a blended surface: the scene
// before it, blurrier at every level, and its depth.
[[vk::binding(11, 1)]]
Texture2D heightTexture;
[[vk::binding(12, 1)]]
Texture2D clearcoatTexture;
[[vk::binding(13, 1)]]
Texture2D anisotropyTexture;
[[vk::binding(14, 1)]]
Texture2D subsurfaceTexture;
[[vk::binding(15, 1)]]
Texture2D backlightTexture;
[[vk::binding(16, 1)]]
Texture2D detailMaskTexture;
[[vk::binding(17, 1)]]
Texture2D detailAlbedoTexture;
[[vk::binding(18, 1)]]
Texture2D detailNormalTexture;
[[vk::binding(20, 0)]]
Texture2D screenImage;
[[vk::binding(21, 0)]]
DepthTexture2D sceneDepth;

struct LayeredVertex
{
    float4 position : SV_Position;
    float3 worldPosition : POSITION;
    float3 normal : NORMAL;
    float4 tangent : TANGENT;
    float4 uvs : TEXCOORD0;
    float4 color : COLOR;
    float3 projected : TEXCOORD1;
    float3 projectedNormal : TEXCOORD2;
};

// The attributes of the simple meshes, then the second coordinates and the colour of the vertices: in this order, which slangc
// numbers them by for WGSL.
struct LayeredInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
    float4 tangent : TANGENT;
    float2 uv2 : DETAIL;
    float4 color : COLOR;
};

struct LayeredSkinnedInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
    float4 tangent : TANGENT;
    uint4 joints : BLENDINDICES;
    float4 weights : BLENDWEIGHT;
    float2 uv2 : DETAIL;
    float4 color : COLOR;
};

LayeredVertex layeredVertex(float4x4 world, float3 position, float3 normal, float2 uv, float4 tangent, float2 uv2, float4 color)
{
    const SurfaceVertex surface = surfaceVertex(world, position, normal, uv, tangent);
    LayeredVertex output;
    output.position = surface.position;
    output.worldPosition = surface.worldPosition;
    output.normal = surface.normal;
    output.tangent = surface.tangent;
    output.uvs = float4(uv, uv2);
    output.color = color;
    const bool inWorld = (material.features & featureTriplanarWorld) != 0;
    output.projected = inWorld ? surface.worldPosition : position;
    output.projectedNormal = inWorld ? surface.normal : normal;
    if ((material.features & featureTriplanar) != 0)
    {
        const float3 along = projectedTangent(normalize(output.projectedNormal));
        output.tangent = float4(inWorld ? along : mul(float3x3(world), along), surface.tangent.w);
    }
    return output;
}

[shader("vertex")]
LayeredVertex layeredMeshVertex(LayeredInput vertex, uint instanceIndex : SV_InstanceID)
{
    const Instance instance = instances[draw.first + instanceIndex];
    return layeredVertex(instance.world, vertex.position, vertex.normal, vertex.uv, vertex.tangent, vertex.uv2, vertex.color);
}

[shader("vertex")]
LayeredVertex layeredSkinnedVertex(LayeredSkinnedInput vertex, uint instanceIndex : SV_InstanceID)
{
    const Instance instance = instances[draw.first + instanceIndex];
    const float4x4 world = posedWorld(instance, vertex.joints, vertex.weights);
    return layeredVertex(world, vertex.position, vertex.normal, vertex.uv, vertex.tangent, vertex.uv2, vertex.color);
}

float4 plainMap(uint map, float2 uv, float2 slopeX, float2 slopeY)
{
    if (map == mapBaseColor)
    {
        return baseColorTexture.SampleGrad(baseColorSampler, uv, slopeX, slopeY);
    }
    if (map == mapMetallicRoughness)
    {
        return metallicRoughnessTexture.SampleGrad(metallicRoughnessSampler, uv, slopeX, slopeY);
    }
    if (map == mapNormal)
    {
        return normalTexture.SampleGrad(normalSampler, uv, slopeX, slopeY);
    }
    if (map == mapOcclusion)
    {
        return occlusionTexture.SampleGrad(occlusionSampler, uv, slopeX, slopeY);
    }
    if (map == mapEmissive)
    {
        return emissiveTexture.SampleGrad(emissiveSampler, uv, slopeX, slopeY);
    }
    if (map == mapHeight)
    {
        return heightTexture.SampleGrad(baseColorSampler, uv, slopeX, slopeY);
    }
    if (map == mapClearcoat)
    {
        return clearcoatTexture.SampleGrad(baseColorSampler, uv, slopeX, slopeY);
    }
    if (map == mapDetailMask)
    {
        return detailMaskTexture.SampleGrad(baseColorSampler, uv, slopeX, slopeY);
    }
    if (map == mapDetailAlbedo)
    {
        return detailAlbedoTexture.SampleGrad(baseColorSampler, uv, slopeX, slopeY);
    }
    if (map == mapDetailNormal)
    {
        return detailNormalTexture.SampleGrad(baseColorSampler, uv, slopeX, slopeY);
    }
    return float4(1.0);
}

// Every texture of the details, for a device whose fragment shaders read more than sixteen.
struct AllTextures : ISurfaceTextures
{
    float4 read(uint map, float2 uv, float2 slopeX, float2 slopeY)
    {
        if (map == mapAnisotropy)
        {
            return anisotropyTexture.SampleGrad(baseColorSampler, uv, slopeX, slopeY);
        }
        if (map == mapSubsurface)
        {
            return subsurfaceTexture.SampleGrad(baseColorSampler, uv, slopeX, slopeY);
        }
        if (map == mapBacklight)
        {
            return backlightTexture.SampleGrad(baseColorSampler, uv, slopeX, slopeY);
        }
        return plainMap(map, uv, slopeX, slopeY);
    }
};

// Those every device of WebGPU has room for, sixteen with the light and the shadows: without the three others, the decals and
// the depth of the scene.
struct FewTextures : ISurfaceTextures
{
    float4 read(uint map, float2 uv, float2 slopeX, float2 slopeY)
    {
        return plainMap(map, uv, slopeX, slopeY);
    }
};

// How far behind a blended surface the scene is, as far as the device can tell: WGSL counts what a shader could read even where
// it never goes.
interface IBehind
{
    // In meters along the view, at a place of the screen; below zero for what stands before the surface.
    float distance(float2 uv, float viewDistance);
    bool known();
};

struct DepthBehind : IBehind
{
    float distance(float2 uv, float viewDistance)
    {
        uint width;
        uint height;
        sceneDepth.GetDimensions(width, height);
        const float2 size = float2(float(width), float(height));
        const float depth = sceneDepth.Load(int3(min(int2(uv * size), int2(size) - 1), 0));
        const float4 world = mul(scene.inverseViewProjection, float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, max(depth, 1e-7), 1.0));
        return -mul(scene.view, float4(world.xyz / world.w, 1.0)).z - viewDistance;
    }

    bool known()
    {
        return true;
    }
};

struct NothingBehind : IBehind
{
    float distance(float2 uv, float viewDistance)
    {
        return 1.0;
    }

    bool known()
    {
        return false;
    }
};

float4 layeredColor<B : IBehind>(B behind, LayeredVertex input, SurfaceLayers layers, DecalLayer layer)
{
    SurfaceNumbers numbers;
    numbers.slots = material.details;
    const float viewDistance = -mul(scene.view, float4(input.worldPosition, 1.0)).z;
    const float2 screenUv = input.position.xy / float2(scene.viewportWidth, scene.viewportHeight);
    const float opacity = material.alphaMode == alphaModeBlend ? saturate(layers.baseColor.a) : 1.0;
    float fade = 1.0;
    if ((material.features & featureDistanceFade) != 0)
    {
        fade *= distanceFade(numbers, viewDistance);
    }
    if ((material.features & featureProximityFade) != 0 && behind.known())
    {
        fade *= smoothstep(0.0, 1.0, saturate(behind.distance(screenUv, viewDistance) / numbers.proximityFade()));
    }
    if ((material.features & featureUnshaded) != 0)
    {
        return float4(applyFog(layer.baseColor + layer.emission, input.worldPosition), opacity * fade);
    }
    Surface surface;
    surface.position = input.worldPosition;
    surface.normal = layer.normal;
    surface.view = normalize(scene.cameraPosition - input.worldPosition);
    surface.diffuseColor = layer.baseColor * (1.0 - layer.metallic);
    surface.f0 = reflectance(layer.baseColor, layer.metallic, layers.specular);
    surface.roughness = layer.roughness;
    surface.alpha = layer.roughness * layer.roughness;
    surface.occlusion = layer.occlusion;
    surface.viewDistance = viewDistance;
    surface.fragmentCoordinate = input.position.xy;
    const bool bends = (material.features & featureRefraction) != 0;
    if (bends)
    {
        surface.diffuseColor *= opacity;
    }
    const float3 luminance = layeredLight(surface, layers, (material.features & featureNoShadows) == 0);
    const float3 lit = applyFog(luminance * scene.exposure + layer.emission, surface.position);
    if (!bends)
    {
        return float4(lit, opacity * fade);
    }
    const float reach = clamp(behind.distance(screenUv, viewDistance), 0.0, 4.0);
    const float4 clip = mul(scene.viewProjection, float4(bentPoint(surface, numbers.refraction(), reach), 1.0));
    float2 uv = clip.w > 1e-4 ? float2(clip.x / clip.w * 0.5 + 0.5, 0.5 - clip.y / clip.w * 0.5) : screenUv;
    // Never what stands before the surface, nor past the edges of the screen.
    if (any(uv < 0.0) || any(uv > 1.0) || behind.distance(uv, viewDistance) < 0.0)
    {
        uv = screenUv;
    }
    uint width;
    uint height;
    uint levels;
    screenImage.GetDimensions(0, width, height, levels);
    const ScreenTaps taps = screenTaps(uv, surface.roughness, float2(float(width), float(height)), levels);
    const float3 seen = (screenImage.SampleLevel(clampSampler, taps.uv[0], taps.level).rgb +
                         screenImage.SampleLevel(clampSampler, taps.uv[1], taps.level).rgb +
                         screenImage.SampleLevel(clampSampler, taps.uv[2], taps.level).rgb +
                         screenImage.SampleLevel(clampSampler, taps.uv[3], taps.level).rgb) *
                        0.25;
    return float4(lit + seen * throughSurface(surface, layer.baseColor, opacity), fade);
}

SurfacePoint pointOf(LayeredVertex input, bool frontFacing)
{
    SurfacePoint point;
    point.view = normalize(scene.cameraPosition - input.worldPosition);
    point.normal = input.normal;
    point.tangent = input.tangent;
    point.uv = input.uvs.xy;
    point.uv2 = input.uvs.zw;
    point.color = input.color;
    point.projected = input.projected;
    point.projectedNormal = input.projectedNormal;
    point.frontFacing = frontFacing;
    return point;
}

SurfaceFactors factorsOf()
{
    SurfaceFactors factors;
    factors.baseColor = material.baseColorFactor;
    factors.emissive = material.emissiveFactor;
    factors.metallic = material.metallicFactor;
    factors.roughness = material.roughnessFactor;
    factors.normalScale = material.normalScale;
    factors.occlusionStrength = material.occlusionStrength;
    return factors;
}

// The opacity a cut-out surface is cut by: by the coordinates of the mesh, as the shadows cut it, whatever its parallax or its
// projections.
float cutoutAlpha(LayeredVertex input)
{
    const float2 uv = input.uvs.xy * material.details[0].xy + material.details[0].zw;
    const float opacity = (material.features & featureVertexColor) != 0 ? input.color.a : 1.0;
    return material.baseColorFactor.a * baseColorTexture.Sample(baseColorSampler, uv).a * opacity;
}

DecalLayer decalLayerOf(SurfaceLayers layers)
{
    DecalLayer layer;
    layer.baseColor = layers.baseColor.rgb;
    layer.normal = layers.normal;
    layer.metallic = layers.metallic;
    layer.roughness = clamp(layers.roughness, 0.045, 1.0);
    layer.occlusion = layers.occlusion;
    layer.emission = layers.emission;
    return layer;
}

[shader("fragment")]
float4 layeredFragment(LayeredVertex input, bool frontFacing : SV_IsFrontFace) : SV_Target
{
    // Everything that needs the neighbouring pixels comes first, where they all go the same way, as WGSL wants it.
    const float cutout = cutoutAlpha(input);
    const float3 positionDx = ddx(input.worldPosition);
    const float3 positionDy = ddy(input.worldPosition);
    SurfaceNumbers numbers;
    numbers.slots = material.details;
    AllTextures textures;
    const SurfaceLayers layers = readSurface(factorsOf(), numbers, material.features, textures, pointOf(input, frontFacing));
    if (material.alphaMode == alphaModeMask && cutout < material.alphaCutoff)
    {
        discard;
    }
    DecalLayer layer = decalLayerOf(layers);
    const float viewDistance = -mul(scene.view, float4(input.worldPosition, 1.0)).z;
    layDecals(input.worldPosition, layers.facing, viewDistance, positionDx, positionDy, layer);
    DepthBehind behind;
    return layeredColor(behind, input, layers, layer);
}

[shader("fragment")]
float4 fewLayeredFragment(LayeredVertex input, bool frontFacing : SV_IsFrontFace) : SV_Target
{
    const float cutout = cutoutAlpha(input);
    SurfaceNumbers numbers;
    numbers.slots = material.details;
    FewTextures textures;
    const SurfaceLayers layers = readSurface(factorsOf(), numbers, material.features, textures, pointOf(input, frontFacing));
    if (material.alphaMode == alphaModeMask && cutout < material.alphaCutoff)
    {
        discard;
    }
    NothingBehind behind;
    return layeredColor(behind, input, layers, decalLayerOf(layers));
}
