// The passes that draw the meshes of the scene with their standard materials: the shading, the
// prepass, the shadows and the picking. Shared by the draws of one instance at a time (mesh.slang,
// prepass.slang, shadow.slang, pick.slang) and the draws of the instances the GPU culled
// (instanced.slang), which read what an instance needs from the buffer of the frame.

module geometry;

import common;
import decal_layer;
import pbr;
import surface_details;

// The compute skinning keeps both positions for motion, and transformed normals and tangents.
public struct SkinnedVertex
{
    public float4 position;
    public float4 previous;
    public float3 normal;
    public float padding;
    public float4 tangent;
};

public struct SkinBounds
{
    public float3 minimum;
    public float padding0;
    public float3 maximum;
    public float padding1;
};

// An instance the GPU culls and draws, as the buffer of the frame holds it.
public struct GpuInstance
{
    public float4x4 world;
    // Where it stood on the previous frame, for the motion of its pixels.
    public float4x4 previousWorld;
    // The box of its mesh, in the space of the mesh, which the culling turns into the world. Each
    // vector stays within 16 bytes, as the layout of buffers wants it without scalar layouts.
    public float3 boundsMin;
    public uint objectId;
    public float3 boundsMax;
    // Its batch: the submesh, the material and the sides drawn.
    public uint batch;
    public Vertex* vertices;
    // What the culling looks for it in: 1 in the views of the camera, 2 in those of shadows.
    public uint flags;
    // Where its vertices keep their second coordinates and colours, as DrawData::extras.
    public uint extras;
    public SkinnedVertex* skinnedVertices;
    public SkinBounds* skinnedBounds;
};

public static const uint cullSkinned = 8u;

// Static boxes follow the instance; a prepared pose already has a world-space box.
public bool instanceBounds(GpuInstance instance, out float3 center, out float3 halfSize)
{
    if ((instance.flags & cullSkinned) != 0)
    {
        const SkinBounds bounds = instance.skinnedBounds[0];
        center = (bounds.minimum + bounds.maximum) * 0.5;
        halfSize = (bounds.maximum - bounds.minimum) * 0.5;
        return all(bounds.minimum <= bounds.maximum);
    }
    const float3 localCenter = (instance.boundsMin + instance.boundsMax) * 0.5;
    const float3 localHalf = (instance.boundsMax - instance.boundsMin) * 0.5;
    center = mul(instance.world, float4(localCenter, 1.0)).xyz;
    halfSize = mul(abs(float3x3(instance.world)), localHalf);
    return all(instance.boundsMin <= instance.boundsMax);
}

// What the draws of the instances of a batch read: the instances of the frame, and the slots the
// culling filled for a view, each naming an instance. The material is that of the batch, the same
// for every fragment of the draw, which keeps its reads uniform.
public struct InstancedData
{
    public SceneData* scene;
    public GpuInstance* instances;
    public uint* visible;
    public uint cascade;
    public uint material;
};

// The draw of one instance of a batch, as a draw of its own would give it.
public DrawData instanceDraw(InstancedData data, uint slot, out GpuInstance instance)
{
    instance = data.instances[data.visible[slot]];
    DrawData draw;
    draw.scene = data.scene;
    draw.vertices = instance.vertices;
    draw.world = instance.world;
    draw.material = data.material;
    draw.cascade = data.cascade;
    draw.objectId = instance.objectId;
    // Its skin and bones are left unset: never read without bones, and a null address would need
    // 64-bit integers in SPIR-V.
    draw.skinned = 0;
    draw.instanceParameters = 0xFFFFFFFFu;
    draw.extras = instance.extras;
    draw.padding1 = 0;
    draw.padding2 = 0;
    return draw;
}

// The numbers of the details of a surface.
SurfaceNumbers numbersOf(SceneData* scene, uint materialIndex)
{
    const uint first = scene->materials[materialIndex].parameterOffset;
    SurfaceNumbers numbers;
    for (uint slot = 0; slot < surfaceNumberSlots; ++slot)
    {
        numbers.slots[slot] = scene->materialParameters[first + slot];
    }
    return numbers;
}

// What the passes of depth cut a material out by: the coordinates it reads its colour at, moved and repeated as it says, and
// the opacity of its vertices.
float3 cutoutOf(DrawData draw, Vertex vertex, uint vertexIndex)
{
    const Material material = draw.scene->materials[draw.material];
    float3 cutout = float3(vertex.u, vertex.v, 1.0);
    if (material.features == 0)
    {
        return cutout;
    }
    if ((material.features & featureUvTransform) != 0)
    {
        const float4 transform = draw.scene->materialParameters[material.parameterOffset];
        cutout.xy = cutout.xy * transform.xy + transform.zw;
    }
    if ((material.features & featureVertexColor) != 0)
    {
        float2 uv2;
        float4 color;
        vertexExtra(draw.vertices, draw.extras, vertexIndex, uv2, color);
        cutout.z = color.a;
    }
    return cutout;
}

// What a blended material lets through of the light that meets it in a view of shadows, and how near the light it is.
public float4 shadowTintOf(SceneData* scene, uint materialIndex, ShadowVertex input)
{
    let material = scene->materials[materialIndex];
    const float4 color = material.baseColorFactor * sampleTexture(material.baseColorTexture, input.cutout.xy);
    return float4(transmitted(color.rgb, color.a * input.cutout.z), 1.0 - input.position.z);
}

// Cut-out materials keep only what is opaque, in every pass.
public void discardCutout(SceneData* scene, uint materialIndex, float3 cutout)
{
    let material = scene->materials[materialIndex];
    if (material.alphaMode == alphaModeMask)
    {
        const float alpha = material.baseColorFactor.a * sampleTexture(material.baseColorTexture, cutout.xy).a * cutout.z;
        if (alpha < material.alphaCutoff)
        {
            discard;
        }
    }
}

// The shading of a surface.

public struct SurfaceVertex
{
    public float4 position : SV_Position;
    public float3 worldPosition : POSITION;
    public float3 normal : NORMAL;
    public float4 tangent : TANGENT;
    public float2 uv : TEXCOORD0;
};

public SurfaceVertex surfaceVertex(DrawData draw, uint vertexIndex)
{
    const Vertex vertex = draw.vertices[vertexIndex];
    const float4x4 world = vertexTransform(draw, vertexIndex);
    const float4 worldPosition = mul(world, float4(vertex.position, 1.0));

    SurfaceVertex output;
    output.position = mul(draw.scene->viewProjection, worldPosition);
    output.worldPosition = worldPosition.xyz;
    // Normals transform with the cofactor matrix, which stays correct under non-uniform scales.
    output.normal = transformNormal(world, vertex.normal);
    output.tangent = float4(mul(float3x3(world), vertex.tangent.xyz), vertex.tangent.w * handedness(world));
    output.uv = float2(vertex.u, vertex.v);
    return output;
}

public SurfaceVertex posedSurfaceVertex(DrawData draw, SkinnedVertex vertex, uint vertexIndex)
{
    const Vertex source = draw.vertices[vertexIndex];
    SurfaceVertex output;
    output.position = mul(draw.scene->viewProjection, vertex.position);
    output.worldPosition = vertex.position.xyz;
    output.normal = vertex.normal;
    output.tangent = vertex.tangent;
    output.uv = float2(source.u, source.v);
    return output;
}

// The textures of a decal among those of the scene.
struct BindlessDecal : IDecalTextures
{
    uint4 slots;

    bool has(uint kind)
    {
        return slots[kind] != noDecalTexture;
    }

    float4 read(uint kind, float2 uv, float2 slopeX, float2 slopeY)
    {
        return sampleTextureGrad(slots[kind], uv, slopeX, slopeY);
    }
};

DecalShape shapeOf(Decal decal)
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

// Lays the decals of the cluster of the pixel on its material, in their order, as Godot's decals:
// each covers by its albedo's alpha, faded towards the top and the bottom of its box, on surfaces
// turning away from it and far from the camera.
void applyDecals(SceneData* scene, float3 position, float3 facing, float2 fragmentCoordinate, float viewDistance,
                 inout DecalLayer layer)
{
    if (scene->decalCount == 0)
    {
        return;
    }
    const uint tileX = min(uint(fragmentCoordinate.x / scene->viewportWidth * scene->clusterCountX), scene->clusterCountX - 1);
    const uint tileY = min(uint(fragmentCoordinate.y / scene->viewportHeight * scene->clusterCountY), scene->clusterCountY - 1);
    const float slice = floor(log2(max(viewDistance, 1e-4)) * scene->clusterSliceScale + scene->clusterSliceBias);
    const uint sliceIndex = uint(clamp(slice, 0.0, float(scene->clusterCountZ - 1)));
    const Cluster cluster = scene->decalClusters[(sliceIndex * scene->clusterCountY + tileY) * scene->clusterCountX + tileX];

    // The slopes of the position, taken before the loop where neighbouring pixels may part.
    const float3 positionDx = ddx(position);
    const float3 positionDy = ddy(position);
    for (uint entry = 0; entry < cluster.count; ++entry)
    {
        const Decal decal = scene->decals[scene->clusterDecals[cluster.offset + entry]];
        BindlessDecal textures;
        textures.slots = uint4(decal.albedoTexture, decal.normalTexture, decal.ormTexture, decal.emissionTexture);
        layDecal(shapeOf(decal), textures, position, facing, viewDistance, positionDx, positionDy, layer);
    }
}

public float4 surfaceFragment(SceneData* scene, uint materialIndex, SurfaceVertex input, bool frontFacing)
{
    let material = scene->materials[materialIndex];

    const float4 baseColor = material.baseColorFactor * sampleTexture(material.baseColorTexture, input.uv);
    if (material.alphaMode == alphaModeMask && baseColor.a < material.alphaCutoff)
    {
        discard;
    }

    float3 normal = normalize(input.normal);
    float3 tangent = input.tangent.xyz - normal * dot(normal, input.tangent.xyz);
    // Back faces of double-sided materials are lit as seen from their side.
    if (!frontFacing)
    {
        normal = -normal;
    }
    // Which way the surface itself faces, before its normal map: decals fade by it.
    const float3 facing = normal;

    normal = normalMapped(normal, tangent, input.tangent.w, sampleTexture(material.normalTexture, input.uv).rg,
                          material.normalScale);

    const float4 metallicRoughness = sampleTexture(material.metallicRoughnessTexture, input.uv);
    const float3 toCamera = scene->cameraPosition - input.worldPosition;
    const float viewDistance = -mul(scene->view, float4(input.worldPosition, 1.0)).z;

    // The material, then the decals laid on it before the light falls on them.
    DecalLayer layer;
    layer.baseColor = baseColor.rgb;
    layer.normal = normal;
    layer.metallic = saturate(material.metallicFactor * metallicRoughness.b);
    // Very low roughness makes highlights too small to sample: clamp it.
    layer.roughness = clamp(material.roughnessFactor * metallicRoughness.g, 0.045, 1.0);
    layer.occlusion = lerp(1.0, sampleTexture(material.occlusionTexture, input.uv).r, material.occlusionStrength);
    // Emission is relative to the exposure: an emissive color of 1 shows as white-ish on screen,
    // whatever the lighting.
    layer.emission = material.emissiveFactor * sampleTexture(material.emissiveTexture, input.uv).rgb;
    applyDecals(scene, input.worldPosition, facing, input.position.xy, viewDistance, layer);

    // What the screen measured of the corners the surface sits in, which the pass before drew.
    const float2 screenUv = input.position.xy / float2(scene->viewportWidth, scene->viewportHeight);
    const float occlusion = layer.occlusion * ambientOcclusionTexture.Sample(clampSampler, screenUv).r;

    Surface surface;
    surface.position = input.worldPosition;
    surface.normal = layer.normal;
    surface.view = normalize(toCamera);
    surface.diffuseColor = layer.baseColor * (1.0 - layer.metallic);
    surface.f0 = lerp(float3(0.04), layer.baseColor, layer.metallic);
    surface.roughness = layer.roughness;
    surface.alpha = layer.roughness * layer.roughness;
    surface.occlusion = occlusion;
    surface.viewDistance = viewDistance;
    surface.fragmentCoordinate = input.position.xy;

    const float3 luminance = shadeSurface(scene, surface) * scene->exposure;
    const float3 emission = layer.emission;
    // A blended surface lets (1 - alpha) of what is behind it through; everything else covers it.
    const float alpha = material.alphaMode == alphaModeBlend ? saturate(baseColor.a) : 1.0;
    // Hazed by the air and veiled by the fog between it and the camera.
    return float4(applyAtmosphere(scene, luminance + emission, surface.position), alpha);
}

// A surface with details (surface_details.slang): the same, with what its details are read by.
public struct LayeredVertex
{
    public float4 position : SV_Position;
    public float3 worldPosition : POSITION;
    public float3 normal : NORMAL;
    public float4 tangent : TANGENT;
    public float4 uvs : TEXCOORD0;
    public float4 color : COLOR;
    public float3 projected : TEXCOORD1;
    public float3 projectedNormal : TEXCOORD2;
};

LayeredVertex layered(DrawData draw, SurfaceVertex surface, uint vertexIndex)
{
    const Vertex vertex = draw.vertices[vertexIndex];
    const uint features = draw.scene->materials[draw.material].features;
    LayeredVertex output;
    output.position = surface.position;
    output.worldPosition = surface.worldPosition;
    output.normal = surface.normal;
    output.tangent = surface.tangent;
    float2 uv2;
    vertexExtra(draw.vertices, draw.extras, vertexIndex, uv2, output.color);
    output.uvs = float4(surface.uv, uv2);
    const bool inWorld = (features & featureTriplanarWorld) != 0;
    output.projected = inWorld ? surface.worldPosition : vertex.position;
    output.projectedNormal = inWorld ? surface.normal : vertex.normal;
    if ((features & featureTriplanar) != 0)
    {
        const float3 along = projectedTangent(normalize(output.projectedNormal));
        output.tangent.xyz = inWorld ? along : mul(float3x3(vertexTransform(draw, vertexIndex)), along);
    }
    return output;
}

public LayeredVertex layeredVertex(DrawData draw, uint vertexIndex)
{
    return layered(draw, surfaceVertex(draw, vertexIndex), vertexIndex);
}

public LayeredVertex posedLayeredVertex(DrawData draw, SkinnedVertex vertex, uint vertexIndex)
{
    return layered(draw, posedSurfaceVertex(draw, vertex, vertexIndex), vertexIndex);
}

// The textures of a material: the five of glTF, then those its slots name.
struct MaterialTextures : ISurfaceTextures
{
    uint slots[13];

    float4 read(uint map, float2 uv, float2 slopeX, float2 slopeY)
    {
        return sampleTextureGrad(slots[map], uv, slopeX, slopeY);
    }
};

// How far behind a blended surface the scene is, where the passes before drew it, in meters along the view.
float distanceBehind(SceneData* scene, float2 screenUv, float viewDistance)
{
    const float2 size = float2(scene->viewportWidth, scene->viewportHeight);
    const float depth = sceneDepth.Load(int3(min(int2(screenUv * size), int2(size) - 1), 0)).r;
    const float3 met = worldFromSceneDepth(scene, screenUv, max(depth, 1e-7));
    return -mul(scene->view, float4(met, 1.0)).z - viewDistance;
}

// What is behind a surface, bent as the light that crosses it: the farther it stands, the more it moves, up to a few meters,
// so that the edge of water stays where it meets the ground. Blurred as rough as the surface is.
float3 refracted(SceneData* scene, Surface surface, float strength, float2 screenUv)
{
    const float behind = clamp(distanceBehind(scene, screenUv, surface.viewDistance), 0.0, 4.0);
    const float3 reached = bentPoint(surface, strength, behind);
    const float4 clip = mul(scene->viewProjection, float4(reached, 1.0));
    float2 uv = clip.w > 1e-4 ? clip.xy / clip.w * 0.5 + 0.5 : screenUv;
    // Never what stands before the surface.
    if (any(uv < 0.0) || any(uv > 1.0) || distanceBehind(scene, uv, surface.viewDistance) < 0.0)
    {
        uv = screenUv;
    }
    uint width;
    uint height;
    uint levels;
    screenImage.GetDimensions(0, width, height, levels);
    const ScreenTaps taps = screenTaps(uv, surface.roughness, float2(float(width), float(height)), levels);
    float3 seen = float3(0.0);
    for (uint tap = 0; tap < 4; ++tap)
    {
        seen += screenImage.SampleLevel(clampSampler, taps.uv[tap], taps.level).rgb;
    }
    return seen * 0.25;
}

public float4 layeredFragment(SceneData* scene, uint materialIndex, LayeredVertex input, bool frontFacing)
{
    let material = scene->materials[materialIndex];
    const SurfaceNumbers numbers = numbersOf(scene, materialIndex);
    SurfaceFactors factors;
    factors.baseColor = material.baseColorFactor;
    factors.emissive = material.emissiveFactor;
    factors.metallic = material.metallicFactor;
    factors.roughness = material.roughnessFactor;
    factors.normalScale = material.normalScale;
    factors.occlusionStrength = material.occlusionStrength;
    MaterialTextures textures;
    textures.slots[mapBaseColor] = material.baseColorTexture;
    textures.slots[mapMetallicRoughness] = material.metallicRoughnessTexture;
    textures.slots[mapNormal] = material.normalTexture;
    textures.slots[mapOcclusion] = material.occlusionTexture;
    textures.slots[mapEmissive] = material.emissiveTexture;
    for (uint map = 0; map < 8; ++map)
    {
        textures.slots[mapHeight + map] = asuint(scene->materialParameters[material.parameterOffset + surfaceNumberSlots + map].x);
    }

    const float3 toCamera = scene->cameraPosition - input.worldPosition;
    const float viewDistance = -mul(scene->view, float4(input.worldPosition, 1.0)).z;
    const float2 screenUv = input.position.xy / float2(scene->viewportWidth, scene->viewportHeight);
    SurfacePoint point;
    point.view = normalize(toCamera);
    point.normal = input.normal;
    point.tangent = input.tangent;
    point.uv = input.uvs.xy;
    point.uv2 = input.uvs.zw;
    point.color = input.color;
    point.projected = input.projected;
    point.projectedNormal = input.projectedNormal;
    point.frontFacing = frontFacing;
    SurfaceLayers layers = readSurface(factors, numbers, material.features, textures, point);

    // Cut out by the coordinates of the mesh, as the passes of depth cut it, whatever its parallax or its projections.
    if (material.alphaMode == alphaModeMask)
    {
        const float2 uv = input.uvs.xy * numbers.uvScale() + numbers.uvOffset();
        const float opacity = (material.features & featureVertexColor) != 0 ? input.color.a : 1.0;
        if (material.baseColorFactor.a * sampleTexture(material.baseColorTexture, uv).a * opacity < material.alphaCutoff)
        {
            discard;
        }
    }

    DecalLayer layer;
    layer.baseColor = layers.baseColor.rgb;
    layer.normal = layers.normal;
    layer.metallic = layers.metallic;
    layer.roughness = clamp(layers.roughness, 0.045, 1.0);
    layer.occlusion = layers.occlusion;
    layer.emission = layers.emission;
    applyDecals(scene, input.worldPosition, layers.facing, input.position.xy, viewDistance, layer);

    const float opacity = material.alphaMode == alphaModeBlend ? saturate(layers.baseColor.a) : 1.0;
    float fade = 1.0;
    if ((material.features & featureDistanceFade) != 0)
    {
        fade *= distanceFade(numbers, viewDistance);
    }
    if ((material.features & featureProximityFade) != 0)
    {
        fade *= smoothstep(0.0, 1.0, saturate(distanceBehind(scene, screenUv, viewDistance) / numbers.proximityFade()));
    }
    const float alpha = opacity * fade;
    if ((material.features & featureUnshaded) != 0)
    {
        return float4(applyAtmosphere(scene, layer.baseColor + layer.emission, input.worldPosition), alpha);
    }

    Surface surface;
    surface.position = input.worldPosition;
    surface.normal = layer.normal;
    surface.view = point.view;
    surface.diffuseColor = layer.baseColor * (1.0 - layer.metallic);
    surface.f0 = reflectance(layer.baseColor, layer.metallic, layers.specular);
    surface.roughness = layer.roughness;
    surface.alpha = layer.roughness * layer.roughness;
    surface.occlusion = layer.occlusion * ambientOcclusionTexture.Sample(clampSampler, screenUv).r;
    surface.viewDistance = viewDistance;
    surface.fragmentCoordinate = input.position.xy;

    const bool bends = (material.features & featureRefraction) != 0;
    if (bends)
    {
        // What it lets through takes the place of its own colour; its reflections stay whole.
        surface.diffuseColor *= opacity;
    }
    const float3 luminance = shadeLayeredSurface(scene, surface, layers, (material.features & featureNoShadows) == 0) * scene->exposure;
    const float3 lit = applyAtmosphere(scene, luminance + layer.emission, surface.position);
    if (bends)
    {
        return float4(lit + refracted(scene, surface, numbers.refraction(), screenUv) * throughSurface(surface, layer.baseColor, opacity), fade);
    }
    return float4(lit, alpha);
}

// The prepass: the depth, the motion of the pixels and the normals.

public struct DepthVertex
{
    public float4 position : SV_Position;
    // Clip positions without the jitter, whose difference is the motion of the pixel.
    public float4 current : TEXCOORD0;
    public float4 previous : TEXCOORD1;
    public float3 normal : NORMAL;
    // What a cut-out material is cut by: coordinates and opacity.
    public float3 cutout : TEXCOORD2;
};

// Where the vertex stood on the previous frame: the same blend of bones, posed as they were.
public float4x4 previousVertexTransform(DrawData draw, float4x4 previousWorld, float4x4* previousBones, uint vertexIndex)
{
    if (draw.skinned == 0)
    {
        return previousWorld;
    }
    const VertexSkin skin = draw.skin[vertexIndex];
    float4x4 blended = previousBones[skin.joints.x] * skin.weights.x;
    blended += previousBones[skin.joints.y] * skin.weights.y;
    blended += previousBones[skin.joints.z] * skin.weights.z;
    blended += previousBones[skin.joints.w] * skin.weights.w;
    const float total = skin.weights.x + skin.weights.y + skin.weights.z + skin.weights.w;
    return total > 0.0001 ? blended : previousWorld;
}

public DepthVertex depthVertex(DrawData draw, float4x4 previousWorld, float4x4* previousBones, uint vertexIndex)
{
    return movedDepthVertex(draw, previousVertexTransform(draw, previousWorld, previousBones, vertexIndex), vertexIndex);
}

// The same, given where the vertex stood on the previous frame.
public DepthVertex movedDepthVertex(DrawData draw, float4x4 previousTransform, uint vertexIndex)
{
    const Vertex vertex = draw.vertices[vertexIndex];
    const float4x4 world = vertexTransform(draw, vertexIndex);
    const float4 worldPosition = mul(world, float4(vertex.position, 1.0));
    const float4 previousWorldPosition = mul(previousTransform, float4(vertex.position, 1.0));

    DepthVertex output;
    output.position = mul(draw.scene->viewProjection, worldPosition);
    output.current = mul(draw.scene->unjitteredViewProjection, worldPosition);
    output.previous = mul(draw.scene->previousViewProjection, previousWorldPosition);
    // Normals transform with the cofactor matrix, as they do when the surface is shaded.
    output.normal = transformNormal(world, vertex.normal);
    output.cutout = cutoutOf(draw, vertex, vertexIndex);
    return output;
}

public DepthVertex posedDepthVertex(DrawData draw, SkinnedVertex vertex, uint vertexIndex)
{
    const Vertex source = draw.vertices[vertexIndex];
    DepthVertex output;
    output.position = mul(draw.scene->viewProjection, vertex.position);
    output.current = mul(draw.scene->unjitteredViewProjection, vertex.position);
    output.previous = mul(draw.scene->previousViewProjection, vertex.previous);
    output.normal = vertex.normal;
    output.cutout = cutoutOf(draw, source, vertexIndex);
    return output;
}

public struct DepthTargets
{
    // Where the pixel was on the previous frame, as a distance in texture coordinates.
    public float2 velocity : SV_Target0;
    // The normal of the surface, folded into two numbers.
    public float2 normal : SV_Target1;
};

public DepthTargets depthFragment(SceneData* scene, uint materialIndex, DepthVertex input, bool frontFacing)
{
    discardCutout(scene, materialIndex, input.cutout);
    const float2 current = input.current.xy / input.current.w;
    const float2 previous = input.previous.xy / input.previous.w;
    const float3 normal = frontFacing ? input.normal : -input.normal;

    DepthTargets output;
    // Clip space spans two units where texture coordinates span one.
    output.velocity = (current - previous) * 0.5;
    output.normal = encodeNormal(normalize(normal));
    return output;
}

// The shadows, and the picking: positions in a view, and what the fragments need.

public struct ShadowVertex
{
    public float4 position : SV_Position;
    public float3 cutout : TEXCOORD0;
    // The object picked; unused by the shadows.
    public nointerpolation uint objectId : OBJECT;
};

public ShadowVertex viewVertex(DrawData draw, float4x4 viewProjection, uint vertexIndex)
{
    const Vertex vertex = draw.vertices[vertexIndex];
    ShadowVertex output;
    output.position = mul(viewProjection, mul(vertexTransform(draw, vertexIndex), float4(vertex.position, 1.0)));
    output.cutout = cutoutOf(draw, vertex, vertexIndex);
    output.objectId = draw.objectId;
    return output;
}

public ShadowVertex posedViewVertex(DrawData draw, SkinnedVertex vertex, float4x4 viewProjection,
                                   uint vertexIndex)
{
    const Vertex source = draw.vertices[vertexIndex];
    ShadowVertex output;
    output.position = mul(viewProjection, vertex.position);
    output.cutout = cutoutOf(draw, source, vertexIndex);
    output.objectId = draw.objectId;
    return output;
}
