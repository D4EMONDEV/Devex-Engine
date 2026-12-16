// Draws meshes for OpenGL, translated into GLSL ES 3.00 and GLSL 3.30, as webgpu_mesh.slang does for WebGPU: the surfaces
// of geometry.slang lit by the sun, the local lights the object was given and the environment, with their shadows, and
// veiled by the fog. Each instance arrives as attributes, since OpenGL ES 3.0 has no storage buffers: the columns of its
// matrix, the bytes of its lights, and where its bones start in the texture that holds those of the frame, four texels
// a bone. The decals lie in a uniform block, at most 64 a frame and 8 an object, a byte each in its attributes, as the
// local lights; their textures in two atlases, colours and data, as WebGPU's.

import decal_layer;
import gl_scene;
import surface_details;
import surface_shading;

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

ConstantBuffer<MaterialData> material;
Sampler2D baseColorTexture;
Sampler2D metallicRoughnessTexture;
Sampler2D normalTexture;
Sampler2D occlusionTexture;
Sampler2D emissiveTexture;
// The bones of the frame, which already reach the world: the four columns of each, one a texel.
Sampler2D boneTexture;

static const uint maxDecals = 64;
static const uint decalsPerObject = 8;
static const uint noDecal = 0xFF;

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

struct DecalData
{
    AtlasDecal decals[maxDecals];
};

ConstantBuffer<DecalData> decalData;
// The albedo and emission of the decals, in sRGB, and their normal and ORM maps.
Sampler2D decalColors;
Sampler2D decalSurfaces;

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
            return decalColors.SampleGrad(inside, slopeX * rect.zw, slopeY * rect.zw);
        }
        return decalSurfaces.SampleGrad(inside, slopeX * rect.zw, slopeY * rect.zw);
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
// How many bones a row of the texture of bones holds.
static const uint bonesPerRow = 256;

struct SurfaceVertex
{
    float4 position : SV_Position;
    float3 worldPosition : POSITION;
    float3 normal : NORMAL;
    float4 tangent : TANGENT;
    float2 uv : TEXCOORD0;
    nointerpolation uint2 lights : TEXCOORD1;
    nointerpolation uint2 decals : TEXCOORD2;
};

// Every attribute of a draw in one structure, at the locations the vertex arrays give them: Slang counts the locations
// of each parameter from where the one before ends. The vertex, then the skin of a skinned one, then the instance: the
// columns of its matrix, the bytes of its local lights, its first bone and how many it has, and the bytes of its decals.
struct MeshInput
{
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float3 normal : NORMAL;
    [[vk::location(2)]] float2 uv : TEXCOORD0;
    [[vk::location(3)]] float4 tangent : TANGENT;
    [[vk::location(6)]] float4 world0 : WORLD0;
    [[vk::location(7)]] float4 world1 : WORLD1;
    [[vk::location(8)]] float4 world2 : WORLD2;
    [[vk::location(9)]] float4 world3 : WORLD3;
    [[vk::location(10)]] uint2 lights : LIGHTS;
    [[vk::location(11)]] uint2 bones : BONES;
    [[vk::location(12)]] uint2 decals : DECALS;
};

struct SkinnedInput
{
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float3 normal : NORMAL;
    [[vk::location(2)]] float2 uv : TEXCOORD0;
    [[vk::location(3)]] float4 tangent : TANGENT;
    [[vk::location(4)]] uint4 joints : BLENDINDICES;
    [[vk::location(5)]] float4 weights : BLENDWEIGHT;
    [[vk::location(6)]] float4 world0 : WORLD0;
    [[vk::location(7)]] float4 world1 : WORLD1;
    [[vk::location(8)]] float4 world2 : WORLD2;
    [[vk::location(9)]] float4 world3 : WORLD3;
    [[vk::location(10)]] uint2 lights : LIGHTS;
    [[vk::location(11)]] uint2 bones : BONES;
    [[vk::location(12)]] uint2 decals : DECALS;
};

// The matrix of an instance, from its columns.
float4x4 worldOf(float4 world0, float4 world1, float4 world2, float4 world3)
{
    return transpose(float4x4(world0, world1, world2, world3));
}

float4x4 boneAt(uint index)
{
    const int x = int((index % bonesPerRow) * 4);
    const int y = int(index / bonesPerRow);
    return transpose(float4x4(boneTexture.Load(int3(x, y, 0)), boneTexture.Load(int3(x + 1, y, 0)),
                              boneTexture.Load(int3(x + 2, y, 0)), boneTexture.Load(int3(x + 3, y, 0))));
}

// The matrix of a skinned vertex: its bones blended by its weights; where the instance is, without weights.
float4x4 skinnedWorld(SkinnedInput input)
{
    const uint first = input.bones.x;
    float4x4 blended = boneAt(first + input.joints.x) * input.weights.x;
    blended += boneAt(first + input.joints.y) * input.weights.y;
    blended += boneAt(first + input.joints.z) * input.weights.z;
    blended += boneAt(first + input.joints.w) * input.weights.w;
    const float total = input.weights.x + input.weights.y + input.weights.z + input.weights.w;
    return total > 0.0001 ? blended : worldOf(input.world0, input.world1, input.world2, input.world3);
}

SurfaceVertex surfaceVertex(float4x4 world, float3 position, float3 normal, float2 uv, float4 tangent, uint2 lights, uint2 decals)
{
    const float4 worldPosition = mul(world, float4(position, 1.0));
    SurfaceVertex output;
    output.position = mul(scene.viewProjection, worldPosition);
    output.worldPosition = worldPosition.xyz;
    output.normal = transformNormal(world, normal);
    output.tangent = float4(mul(float3x3(world), tangent.xyz), tangent.w * handedness(world));
    output.uv = uv;
    output.lights = lights;
    output.decals = decals;
    return output;
}

[shader("vertex")]
SurfaceVertex meshVertex(MeshInput input)
{
    return surfaceVertex(worldOf(input.world0, input.world1, input.world2, input.world3), input.position, input.normal, input.uv,
                         input.tangent, input.lights, input.decals);
}

[shader("vertex")]
SurfaceVertex skinnedVertex(SkinnedInput input)
{
    return surfaceVertex(skinnedWorld(input), input.position, input.normal, input.uv, input.tangent, input.lights, input.decals);
}

// Lays the decals an object was given on its surface, in the order of the frame.
void layDecals(uint2 given, float3 position, float3 facing, float viewDistance, float3 positionDx, float3 positionDy, inout DecalLayer layer)
{
    for (uint slot = 0; slot < decalsPerObject; ++slot)
    {
        const uint index = ((slot < 4 ? given.x : given.y) >> ((slot % 4) * 8)) & 0xFF;
        if (index == noDecal)
        {
            break;
        }
        const AtlasDecal decal = decalData.decals[index];
        AtlasTextures textures;
        textures.rects = decal.rects;
        layDecal(shapeOf(decal), textures, position, facing, viewDistance, positionDx, positionDy, layer);
    }
}

[shader("fragment")]
float4 meshFragment(SurfaceVertex input, bool frontFacing : SV_IsFrontFace) : SV_Target
{
    // The slopes of the position, which the decals read their textures with, taken where every pixel of a quad is.
    const float3 positionDx = ddx(input.worldPosition);
    const float3 positionDy = ddy(input.worldPosition);
    const float4 baseColor = material.baseColorFactor * baseColorTexture.Sample(input.uv);
    if (material.alphaMode == alphaModeMask && baseColor.a < material.alphaCutoff)
    {
        discard;
    }
    const float4 metallicRoughness = metallicRoughnessTexture.Sample(input.uv);
    const float2 mappedNormal = normalTexture.Sample(input.uv).rg;
    const float occlusionSample = occlusionTexture.Sample(input.uv).r;
    const float3 emissiveSample = emissiveTexture.Sample(input.uv).rgb;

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

    // The material, then the decals laid on it before the light falls on them, in the order of the frame.
    DecalLayer layer;
    layer.baseColor = baseColor.rgb;
    layer.normal = normal;
    layer.metallic = saturate(material.metallicFactor * metallicRoughness.b);
    // Very low roughness makes highlights too small to sample: clamp it.
    layer.roughness = clamp(material.roughnessFactor * metallicRoughness.g, 0.045, 1.0);
    layer.occlusion = lerp(1.0, occlusionSample, material.occlusionStrength);
    // Emission is relative to the exposure: an emissive colour of 1 shows as white-ish on screen.
    layer.emission = material.emissiveFactor * emissiveSample;
    layDecals(input.decals, input.worldPosition, facing, viewDistance, positionDx, positionDy, layer);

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

    const float3 luminance = surfaceLight(surface, input.lights);
    // A blended surface lets (1 - alpha) of what is behind it through; everything else covers it.
    const float alpha = material.alphaMode == alphaModeBlend ? saturate(baseColor.a) : 1.0;
    // Veiled by the fog between it and the camera.
    return float4(applyFog(luminance * scene.exposure + layer.emission, surface.position), alpha);
}

// ---- The surfaces with details (surface_details.slang) ----

// The textures of the details, and what is behind a blended surface: the scene before it, blurrier at every level, and its
// depth.
Sampler2D heightTexture;
Sampler2D clearcoatTexture;
Sampler2D anisotropyTexture;
Sampler2D subsurfaceTexture;
Sampler2D backlightTexture;
Sampler2D detailMaskTexture;
Sampler2D detailAlbedoTexture;
Sampler2D detailNormalTexture;
Sampler2D screenImage;
Sampler2D sceneDepth;

struct LayeredVertex
{
    float4 position : SV_Position;
    float3 worldPosition : POSITION;
    float3 normal : NORMAL;
    float4 tangent : TANGENT;
    float4 uvs : TEXCOORD0;
    nointerpolation uint2 lights : TEXCOORD1;
    nointerpolation uint2 decals : TEXCOORD2;
    float4 color : COLOR;
    float3 projected : TEXCOORD3;
    float3 projectedNormal : TEXCOORD4;
};

// The attributes of gl_mesh.slang, then the second coordinates and the colour of the vertices that have them.
struct LayeredMeshInput
{
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float3 normal : NORMAL;
    [[vk::location(2)]] float2 uv : TEXCOORD0;
    [[vk::location(3)]] float4 tangent : TANGENT;
    [[vk::location(6)]] float4 world0 : WORLD0;
    [[vk::location(7)]] float4 world1 : WORLD1;
    [[vk::location(8)]] float4 world2 : WORLD2;
    [[vk::location(9)]] float4 world3 : WORLD3;
    [[vk::location(10)]] uint2 lights : LIGHTS;
    [[vk::location(11)]] uint2 bones : BONES;
    [[vk::location(12)]] uint2 decals : DECALS;
    [[vk::location(14)]] float2 uv2 : TEXCOORD1;
    [[vk::location(15)]] float4 color : COLOR;
};

struct LayeredSkinnedInput
{
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float3 normal : NORMAL;
    [[vk::location(2)]] float2 uv : TEXCOORD0;
    [[vk::location(3)]] float4 tangent : TANGENT;
    [[vk::location(4)]] uint4 joints : BLENDINDICES;
    [[vk::location(5)]] float4 weights : BLENDWEIGHT;
    [[vk::location(6)]] float4 world0 : WORLD0;
    [[vk::location(7)]] float4 world1 : WORLD1;
    [[vk::location(8)]] float4 world2 : WORLD2;
    [[vk::location(9)]] float4 world3 : WORLD3;
    [[vk::location(10)]] uint2 lights : LIGHTS;
    [[vk::location(11)]] uint2 bones : BONES;
    [[vk::location(12)]] uint2 decals : DECALS;
    [[vk::location(14)]] float2 uv2 : TEXCOORD1;
    [[vk::location(15)]] float4 color : COLOR;
};

LayeredVertex layeredOf(SurfaceVertex surface, float4x4 world, float3 position, float3 normal, float2 uv2, float4 color)
{
    LayeredVertex output;
    output.position = surface.position;
    output.worldPosition = surface.worldPosition;
    output.normal = surface.normal;
    output.tangent = surface.tangent;
    output.uvs = float4(surface.uv, uv2);
    output.lights = surface.lights;
    output.decals = surface.decals;
    output.color = color;
    const bool inWorld = (material.features & featureTriplanarWorld) != 0;
    output.projected = inWorld ? surface.worldPosition : position;
    output.projectedNormal = inWorld ? surface.normal : normal;
    if ((material.features & featureTriplanar) != 0)
    {
        const float3 along = projectedTangent(normalize(output.projectedNormal));
        output.tangent.xyz = inWorld ? along : mul(float3x3(world), along);
    }
    return output;
}

[shader("vertex")]
LayeredVertex layeredMeshVertex(LayeredMeshInput input)
{
    const float4x4 world = worldOf(input.world0, input.world1, input.world2, input.world3);
    return layeredOf(surfaceVertex(world, input.position, input.normal, input.uv, input.tangent, input.lights, input.decals), world,
                     input.position, input.normal, input.uv2, input.color);
}

[shader("vertex")]
LayeredVertex layeredSkinnedVertex(LayeredSkinnedInput input)
{
    SkinnedInput skinned;
    skinned.position = input.position;
    skinned.normal = input.normal;
    skinned.uv = input.uv;
    skinned.tangent = input.tangent;
    skinned.joints = input.joints;
    skinned.weights = input.weights;
    skinned.world0 = input.world0;
    skinned.world1 = input.world1;
    skinned.world2 = input.world2;
    skinned.world3 = input.world3;
    skinned.lights = input.lights;
    skinned.bones = input.bones;
    skinned.decals = input.decals;
    const float4x4 world = skinnedWorld(skinned);
    return layeredOf(surfaceVertex(world, input.position, input.normal, input.uv, input.tangent, input.lights, input.decals), world,
                     input.position, input.normal, input.uv2, input.color);
}

float4 plainMap(uint map, float2 uv, float2 slopeX, float2 slopeY)
{
    if (map == mapBaseColor)
    {
        return baseColorTexture.SampleGrad(uv, slopeX, slopeY);
    }
    if (map == mapMetallicRoughness)
    {
        return metallicRoughnessTexture.SampleGrad(uv, slopeX, slopeY);
    }
    if (map == mapNormal)
    {
        return normalTexture.SampleGrad(uv, slopeX, slopeY);
    }
    if (map == mapOcclusion)
    {
        return occlusionTexture.SampleGrad(uv, slopeX, slopeY);
    }
    if (map == mapEmissive)
    {
        return emissiveTexture.SampleGrad(uv, slopeX, slopeY);
    }
    if (map == mapHeight)
    {
        return heightTexture.SampleGrad(uv, slopeX, slopeY);
    }
    if (map == mapClearcoat)
    {
        return clearcoatTexture.SampleGrad(uv, slopeX, slopeY);
    }
    if (map == mapDetailMask)
    {
        return detailMaskTexture.SampleGrad(uv, slopeX, slopeY);
    }
    if (map == mapDetailAlbedo)
    {
        return detailAlbedoTexture.SampleGrad(uv, slopeX, slopeY);
    }
    if (map == mapDetailNormal)
    {
        return detailNormalTexture.SampleGrad(uv, slopeX, slopeY);
    }
    return float4(1.0);
}

// Every texture of the details, for a system whose fragment shaders read more than sixteen.
struct AllTextures : ISurfaceTextures
{
    float4 read(uint map, float2 uv, float2 slopeX, float2 slopeY)
    {
        if (map == mapAnisotropy)
        {
            return anisotropyTexture.SampleGrad(uv, slopeX, slopeY);
        }
        if (map == mapSubsurface)
        {
            return subsurfaceTexture.SampleGrad(uv, slopeX, slopeY);
        }
        if (map == mapBacklight)
        {
            return backlightTexture.SampleGrad(uv, slopeX, slopeY);
        }
        return plainMap(map, uv, slopeX, slopeY);
    }
};

// Those OpenGL ES 3.0 and WebGL2 have room for, sixteen with the light and the shadows: without the three others, the decals
// and the depth of the scene.
struct FewTextures : ISurfaceTextures
{
    float4 read(uint map, float2 uv, float2 slopeX, float2 slopeY)
    {
        return plainMap(map, uv, slopeX, slopeY);
    }
};

// How far behind a blended surface the scene is at a place of the screen, in meters along the view.
float distanceBehind(float2 uv, float viewDistance)
{
    uint width;
    uint height;
    sceneDepth.GetDimensions(width, height);
    const float2 size = float2(float(width), float(height));
    const float depth = sceneDepth.Load(int3(min(int2(uv * size), int2(size) - 1), 0)).r;
    const float4 world = mul(scene.inverseViewProjection, float4(uv * 2.0 - 1.0, max(depth, 1e-7) * 2.0 - 1.0, 1.0));
    return -mul(scene.view, float4(world.xyz / world.w, 1.0)).z - viewDistance;
}

float4 layeredColor<T : ISurfaceTextures>(T textures, LayeredVertex input, bool frontFacing, SurfaceLayers layers, DecalLayer layer, float behind,
                                          bool checked)
{
    SurfaceNumbers numbers;
    numbers.slots = material.details;
    const float viewDistance = -mul(scene.view, float4(input.worldPosition, 1.0)).z;
    const float opacity = material.alphaMode == alphaModeBlend ? saturate(layers.baseColor.a) : 1.0;
    float fade = 1.0;
    if ((material.features & featureDistanceFade) != 0)
    {
        fade *= distanceFade(numbers, viewDistance);
    }
    if ((material.features & featureProximityFade) != 0 && checked)
    {
        fade *= smoothstep(0.0, 1.0, saturate(behind / numbers.proximityFade()));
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
    const float3 luminance = layeredLight(surface, layers, input.lights, (material.features & featureNoShadows) == 0);
    const float3 lit = applyFog(luminance * scene.exposure + layer.emission, surface.position);
    if (!bends)
    {
        return float4(lit, opacity * fade);
    }
    const float2 screenUv = input.position.xy / float2(scene.viewportWidth, scene.viewportHeight);
    const float4 clip = mul(scene.viewProjection, float4(bentPoint(surface, numbers.refraction(), clamp(behind, 0.0, 4.0)), 1.0));
    float2 uv = clip.w > 1e-4 ? clip.xy / clip.w * 0.5 + 0.5 : screenUv;
    if (any(uv < 0.0) || any(uv > 1.0))
    {
        uv = screenUv;
    }
    if (checked)
    {
        // Never what stands before the surface.
        uv = distanceBehind(uv, viewDistance) < 0.0 ? screenUv : uv;
    }
    const ScreenTaps taps = screenTaps(uv, surface.roughness, float2(scene.viewportWidth, scene.viewportHeight), max(scene.screenLevels, 1u));
    const float3 seen = (screenImage.SampleLevel(taps.uv[0], taps.level).rgb + screenImage.SampleLevel(taps.uv[1], taps.level).rgb +
                         screenImage.SampleLevel(taps.uv[2], taps.level).rgb + screenImage.SampleLevel(taps.uv[3], taps.level).rgb) *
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

// Cut out by the coordinates of the mesh, as the shadows cut it, whatever its parallax or its projections.
void cutLayered(LayeredVertex input)
{
    const float2 uv = input.uvs.xy * material.details[0].xy + material.details[0].zw;
    const float opacity = (material.features & featureVertexColor) != 0 ? input.color.a : 1.0;
    const float alpha = material.baseColorFactor.a * baseColorTexture.Sample(uv).a * opacity;
    if (material.alphaMode == alphaModeMask && alpha < material.alphaCutoff)
    {
        discard;
    }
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
    const float3 positionDx = ddx(input.worldPosition);
    const float3 positionDy = ddy(input.worldPosition);
    cutLayered(input);
    SurfaceNumbers numbers;
    numbers.slots = material.details;
    AllTextures textures;
    const SurfaceLayers layers = readSurface(factorsOf(), numbers, material.features, textures, pointOf(input, frontFacing));
    DecalLayer layer = decalLayerOf(layers);
    const float viewDistance = -mul(scene.view, float4(input.worldPosition, 1.0)).z;
    layDecals(input.decals, input.worldPosition, layers.facing, viewDistance, positionDx, positionDy, layer);
    float behind = 0.0;
    if ((material.features & (featureProximityFade | featureRefraction)) != 0)
    {
        behind = distanceBehind(input.position.xy / float2(scene.viewportWidth, scene.viewportHeight), viewDistance);
    }
    return layeredColor(textures, input, frontFacing, layers, layer, behind, true);
}

[shader("fragment")]
float4 fewLayeredFragment(LayeredVertex input, bool frontFacing : SV_IsFrontFace) : SV_Target
{
    cutLayered(input);
    SurfaceNumbers numbers;
    numbers.slots = material.details;
    FewTextures textures;
    const SurfaceLayers layers = readSurface(factorsOf(), numbers, material.features, textures, pointOf(input, frontFacing));
    return layeredColor(textures, input, frontFacing, layers, decalLayerOf(layers), 1.0, false);
}
