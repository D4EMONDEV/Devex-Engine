// What the standard surface does past its colour, its metal and its relief (asset::SurfaceDetails): coordinates that repeat or
// project along three axes, parallax, varnish, stretched reflections, rim, light under the skin and through leaves, detail.
// Shared by the meshes of Vulkan (geometry.slang), of OpenGL (gl_mesh.slang) and of WebGPU (webgpu_mesh.slang), generic over
// where the textures are read. After the StandardMaterial3D of Godot, and Filament for the varnish and the anisotropy.
module surface_details;

import surface_shading;

// The bits of asset::surface.
public static const uint featureUvTransform = 1u << 0;
public static const uint featureTriplanarLocal = 1u << 1;
public static const uint featureTriplanarWorld = 1u << 2;
public static const uint featureVertexColor = 1u << 3;
public static const uint featureUnshaded = 1u << 4;
public static const uint featureNoShadows = 1u << 5;
public static const uint featureSpecular = 1u << 6;
public static const uint featureClearcoat = 1u << 7;
public static const uint featureAnisotropy = 1u << 8;
public static const uint featureRim = 1u << 9;
public static const uint featureHeight = 1u << 10;
public static const uint featureSubsurface = 1u << 11;
public static const uint featureBacklight = 1u << 12;
public static const uint featureRefraction = 1u << 13;
public static const uint featureDetail = 1u << 14;
public static const uint featureDetailUv2 = 1u << 15;
public static const uint featureProximityFade = 1u << 16;
public static const uint featureDistanceFade = 1u << 17;
public static const uint featureTriplanar = featureTriplanarLocal | featureTriplanarWorld;

// How many slots of numbers a material has before those of its textures (asset::surfaceNumberSlots).
public static const uint surfaceNumberSlots = 8;

// The numbers of the details, as asset::packSurface lays them.
public struct SurfaceNumbers
{
    public float4 slots[surfaceNumberSlots];

    public float2 uvScale() { return slots[0].xy; }
    public float2 uvOffset() { return slots[0].zw; }
    public float triplanarSharpness() { return slots[1].x; }
    public float specular() { return slots[1].y; }
    public float rim() { return slots[1].z; }
    public float rimTint() { return slots[1].w; }
    public float clearcoat() { return slots[2].x; }
    public float clearcoatRoughness() { return slots[2].y; }
    public float anisotropy() { return slots[2].z; }
    public float anisotropyRotation() { return slots[2].w; }
    public float3 subsurfaceColor() { return slots[3].rgb; }
    public float subsurface() { return slots[3].w; }
    public float3 backlight() { return slots[4].rgb; }
    public float refraction() { return slots[4].w; }
    public float heightScale() { return slots[5].x; }
    public float heightSteps() { return slots[5].y; }
    public float proximityFade() { return slots[5].z; }
    public uint detailBlend() { return uint(slots[5].w + 0.5); }
    public float distanceFadeBegin() { return slots[6].x; }
    public float distanceFadeEnd() { return slots[6].y; }
    public float2 detailScale() { return slots[7].xy; }
    public float2 detailOffset() { return slots[7].zw; }
};

// The textures of a surface: those of glTF, then those of its details in the order of asset::PackedSurface.
public static const uint mapBaseColor = 0;
public static const uint mapMetallicRoughness = 1;
public static const uint mapNormal = 2;
public static const uint mapOcclusion = 3;
public static const uint mapEmissive = 4;
public static const uint mapHeight = 5;
public static const uint mapClearcoat = 6;
public static const uint mapAnisotropy = 7;
public static const uint mapSubsurface = 8;
public static const uint mapBacklight = 9;
public static const uint mapDetailMask = 10;
public static const uint mapDetailAlbedo = 11;
public static const uint mapDetailNormal = 12;

public interface ISurfaceTextures
{
    float4 read(uint map, float2 uv, float2 slopeX, float2 slopeY);
};

// The factors of glTF, which every material has.
public struct SurfaceFactors
{
    public float4 baseColor;
    public float3 emissive;
    public float metallic;
    public float roughness;
    public float normalScale;
    public float occlusionStrength;
};

// A point of the surface, as the vertices give it.
public struct SurfacePoint
{
    // Towards the viewer, of unit length.
    public float3 view;
    public float3 normal;
    public float4 tangent;
    public float2 uv;
    public float2 uv2;
    public float4 color;
    // Where the projections of a triplanar surface read their textures from, and the normal that shares them: in the space of
    // the object, or of the world.
    public float3 projected;
    public float3 projectedNormal;
    public bool frontFacing;
};

// The surface once its textures are read, before decals and light.
public struct SurfaceLayers
{
    public float4 baseColor;
    public float3 normal;
    // Which way the surface itself faces, before its normal map.
    public float3 facing;
    public float metallic;
    public float roughness;
    public float occlusion;
    public float3 emission;
    public float specular;
    public float clearcoat;
    public float clearcoatRoughness;
    // The direction the reflections stretch along, across the normal, and how much.
    public float3 stretch;
    public float anisotropy;
    public float rim;
    public float rimTint;
    public float3 subsurface;
    public float3 backlight;
};

// Where the textures are read: once by the coordinates of the mesh, or three times along the axes.
struct SurfaceMapping
{
    bool projected;
    float2 uv[3];
    float2 slopeX[3];
    float2 slopeY[3];
    float3 weights;

    float4 read<T : ISurfaceTextures>(T textures, uint map)
    {
        if (!projected)
        {
            return textures.read(map, uv[0], slopeX[0], slopeY[0]);
        }
        return textures.read(map, uv[0], slopeX[0], slopeY[0]) * weights.x +
               textures.read(map, uv[1], slopeX[1], slopeY[1]) * weights.y +
               textures.read(map, uv[2], slopeX[2], slopeY[2]) * weights.z;
    }
};

// The coordinates of a point seen along an axis: right and down, as a texture lies, on the side it faces.
float2 projectedUv(float3 position, uint axis)
{
    return axis == 0 ? float2(-position.z, -position.y) : axis == 1 ? float2(position.x, position.z) : float2(position.x, -position.y);
}

SurfaceMapping projectedMapping(SurfacePoint point, float3 slopeX, float3 slopeY, float2 scale, float2 offset, float sharpness)
{
    SurfaceMapping mapping;
    mapping.projected = true;
    for (uint axis = 0; axis < 3; ++axis)
    {
        mapping.uv[axis] = projectedUv(point.projected, axis) * scale + offset;
        mapping.slopeX[axis] = projectedUv(slopeX, axis) * scale;
        mapping.slopeY[axis] = projectedUv(slopeY, axis) * scale;
    }
    const float3 shares = pow(abs(normalize(point.projectedNormal)) + 1e-4, float3(sharpness));
    mapping.weights = shares / (shares.x + shares.y + shares.z);
    return mapping;
}

SurfaceMapping meshMapping(float2 uv, float2 slopeX, float2 slopeY)
{
    SurfaceMapping mapping;
    mapping.projected = false;
    for (uint axis = 0; axis < 3; ++axis)
    {
        mapping.uv[axis] = uv;
        mapping.slopeX[axis] = slopeX;
        mapping.slopeY[axis] = slopeY;
    }
    mapping.weights = float3(1.0, 0.0, 0.0);
    return mapping;
}

// The tangent of a triplanar surface in the space it is projected in, for its vertices: to the right of the texture on the
// axis the normal is nearest to.
public float3 projectedTangent(float3 normal)
{
    const float3 shares = abs(normal);
    return float3(0.0, 0.0, -1.0) * shares.x + float3(1.0, 0.0, 0.0) * (shares.y + shares.z) + float3(0.0, 1e-5, 0.0);
}

// 1 where the bitangent of that tangent is their cross product, -1 on the sides that face the other way.
float projectedSign(float3 normal)
{
    const float3 shares = abs(normal);
    const float along = shares.x > shares.y && shares.x > shares.z ? normal.x : shares.y > shares.z ? normal.y : normal.z;
    return along < 0.0 ? -1.0 : 1.0;
}

// Follows the view into the relief of a height map, and gives back where it meets it: white is the surface, black as deep as
// `scale`, in texture coordinates. `view` is in the frame of the surface: right, up, out.
float2 parallax<T : ISurfaceTextures>(T textures, float2 uv, float2 slopeX, float2 slopeY, float3 view, float scale, float steps)
{
    // Grazing views cross more of the relief.
    const uint count = uint(clamp(lerp(steps, steps * 0.5, saturate(view.z)), 4.0, 64.0));
    const float layer = 1.0 / float(count);
    // Into the surface, away from the viewer; down the texture where the view comes from above.
    const float2 slide = float2(-view.x, view.y) / max(view.z, 0.15) * scale * layer;
    float2 at = uv;
    float ray = 0.0;
    float depth = 1.0 - textures.read(mapHeight, at, slopeX, slopeY).r;
    float2 before = at;
    float depthBefore = depth;
    for (uint step = 0; step < count; ++step)
    {
        if (ray >= depth)
        {
            break;
        }
        before = at;
        depthBefore = depth;
        at += slide;
        ray += layer;
        depth = 1.0 - textures.read(mapHeight, at, slopeX, slopeY).r;
    }
    // Between the last step over the relief and the first under it.
    const float under = ray - depth;
    const float over = depthBefore - (ray - layer);
    return under > 0.0 ? lerp(at, before, saturate(under / max(under + over, 1e-5))) : at;
}

// Reads the textures of a surface and lays its details over them.
public SurfaceLayers readSurface<T : ISurfaceTextures>(SurfaceFactors factors, SurfaceNumbers numbers, uint features, T textures,
                                                       SurfacePoint point)
{
    // The slopes are taken before anything parts neighbouring pixels.
    const float2 uv = point.uv * numbers.uvScale() + numbers.uvOffset();
    const float2 uvDx = ddx(uv);
    const float2 uvDy = ddy(uv);
    const float2 detailUv = ((features & featureDetailUv2) != 0 ? point.uv2 : point.uv) * numbers.detailScale() + numbers.detailOffset();
    const float2 detailDx = ddx(detailUv);
    const float2 detailDy = ddy(detailUv);
    const float3 projectedDx = ddx(point.projected);
    const float3 projectedDy = ddy(point.projected);

    SurfaceLayers layers;
    const bool triplanar = (features & featureTriplanar) != 0;
    float3 normal = normalize(point.normal);
    float3 tangent = point.tangent.xyz - normal * dot(normal, point.tangent.xyz);
    float bitangentSign = triplanar ? projectedSign(point.projectedNormal) : point.tangent.w;
    const bool framed = dot(tangent, tangent) > 1e-10;
    tangent = framed ? normalize(tangent) : float3(0.0);
    // Back faces of double-sided materials are lit as seen from their side.
    if (!point.frontFacing)
    {
        normal = -normal;
    }
    const float3 bitangent = cross(normal, tangent) * (bitangentSign < 0.0 ? -1.0 : 1.0);

    SurfaceMapping mapping;
    if (triplanar)
    {
        mapping = projectedMapping(point, projectedDx, projectedDy, numbers.uvScale(), numbers.uvOffset(), numbers.triplanarSharpness());
    }
    else
    {
        float2 at = uv;
        if ((features & featureHeight) != 0 && framed)
        {
            const float3 view = float3(dot(tangent, point.view), dot(bitangent, point.view), dot(normal, point.view));
            at = parallax(textures, uv, uvDx, uvDy, view, numbers.heightScale(), numbers.heightSteps());
        }
        mapping = meshMapping(at, uvDx, uvDy);
    }

    layers.baseColor = factors.baseColor * mapping.read(textures, mapBaseColor);
    if ((features & featureVertexColor) != 0)
    {
        layers.baseColor *= point.color;
    }
    const float4 metallicRoughness = mapping.read(textures, mapMetallicRoughness);
    layers.metallic = saturate(factors.metallic * metallicRoughness.b);
    layers.roughness = factors.roughness * metallicRoughness.g;
    layers.occlusion = lerp(1.0, mapping.read(textures, mapOcclusion).r, factors.occlusionStrength);
    layers.emission = factors.emissive * mapping.read(textures, mapEmissive).rgb;
    const float2 encoded = mapping.read(textures, mapNormal).rg * 2.0 - 1.0;
    float2 relief = encoded * factors.normalScale;

    if ((features & featureDetail) != 0)
    {
        SurfaceMapping detail;
        if (triplanar)
        {
            detail = projectedMapping(point, projectedDx, projectedDy, numbers.detailScale(), numbers.detailOffset(), numbers.triplanarSharpness());
        }
        else
        {
            detail = meshMapping(detailUv, detailDx, detailDy);
        }
        const float mask = mapping.read(textures, mapDetailMask).r;
        const uint blend = numbers.detailBlend();
        if (blend < 4)
        {
            const float4 over = detail.read(textures, mapDetailAlbedo);
            const float share = mask * over.a;
            const float3 under = layers.baseColor.rgb;
            layers.baseColor.rgb = blend == 0   ? lerp(under, over.rgb, share)
                                   : blend == 1 ? under + over.rgb * share
                                   : blend == 2 ? max(under - over.rgb * share, float3(0.0))
                                                : lerp(under, under * over.rgb, share);
        }
        relief += (detail.read(textures, mapDetailNormal).rg * 2.0 - 1.0) * mask;
    }

    layers.facing = normal;
    layers.normal = normal;
    if (framed)
    {
        // As the simple surface reads its normal map: its scale tilts it without flattening it.
        const float up = max(sqrt(saturate(1.0 - dot(encoded, encoded))), 1e-3);
        layers.normal = normalize(tangent * relief.x + bitangent * relief.y + normal * up);
    }

    layers.specular = (features & featureSpecular) != 0 ? numbers.specular() : 0.5;
    layers.clearcoat = 0.0;
    layers.clearcoatRoughness = 0.1;
    if ((features & featureClearcoat) != 0)
    {
        const float2 varnish = mapping.read(textures, mapClearcoat).rg;
        layers.clearcoat = saturate(numbers.clearcoat() * varnish.r);
        layers.clearcoatRoughness = clamp(numbers.clearcoatRoughness() * varnish.g, 0.045, 1.0);
    }
    layers.stretch = float3(0.0);
    layers.anisotropy = 0.0;
    if ((features & featureAnisotropy) != 0 && framed)
    {
        // A white texture means none was given: the direction of the tangent, at full strength.
        const float3 given = mapping.read(textures, mapAnisotropy).rgb;
        const float2 flow = all(given > 0.999) ? float2(1.0, 0.0) : given.rg * 2.0 - 1.0;
        const float turned = numbers.anisotropyRotation();
        const float2 along = float2(flow.x * cos(turned) - flow.y * sin(turned), flow.x * sin(turned) + flow.y * cos(turned));
        const float3 stretch = tangent * along.x + bitangent * along.y;
        const float3 flat = stretch - layers.normal * dot(layers.normal, stretch);
        layers.stretch = normalize(flat + tangent * 1e-4);
        layers.anisotropy = clamp(numbers.anisotropy() * given.b, -0.98, 0.98);
    }
    layers.rim = (features & featureRim) != 0 ? numbers.rim() : 0.0;
    layers.rimTint = numbers.rimTint();
    layers.subsurface = float3(0.0);
    if ((features & featureSubsurface) != 0)
    {
        layers.subsurface = saturate(numbers.subsurfaceColor() * numbers.subsurface() * mapping.read(textures, mapSubsurface).r);
    }
    layers.backlight = float3(0.0);
    if ((features & featureBacklight) != 0)
    {
        layers.backlight = numbers.backlight() * mapping.read(textures, mapBacklight).rgb;
    }
    return layers;
}

// Where the light that crosses a blended surface comes from, `behind` meters further: bent as it enters, the other way for a
// strength below zero.
public float3 bentPoint(Surface surface, float strength, float behind)
{
    const float3 straight = -surface.view;
    const float3 bent = refract(straight, surface.normal, 1.0 / (1.0 + abs(strength)));
    return surface.position + (straight + (bent - straight) * sign(strength)) * behind;
}

// How much of what is behind a blended surface goes through it: tinted by its colour, less where it reflects more.
public float3 throughSurface(Surface surface, float3 baseColor, float opacity)
{
    const float grazing = pow(1.0 - saturate(dot(surface.normal, surface.view)), 5.0);
    return baseColor * (1.0 - opacity) * (1.0 - lerp(surface.f0, float3(1.0), grazing));
}

// Where to read the scene behind a surface as blurred as it is rough: four places of one level, which hide the squares of the
// smaller ones.
public struct ScreenTaps
{
    public float2 uv[4];
    public float level;
};

public ScreenTaps screenTaps(float2 uv, float roughness, float2 size, uint levels)
{
    ScreenTaps taps;
    taps.level = roughness * float(levels - 1);
    const float2 spread = 0.5 * exp2(taps.level) / size * saturate(taps.level);
    taps.uv[0] = uv + float2(spread.x, spread.y * 0.5);
    taps.uv[1] = uv + float2(-spread.x * 0.5, spread.y);
    taps.uv[2] = uv + float2(-spread.x, -spread.y * 0.5);
    taps.uv[3] = uv + float2(spread.x * 0.5, -spread.y);
    return taps;
}

// How much of a blended surface is left at a distance from the camera, between the two its fade is given.
public float distanceFade(SurfaceNumbers numbers, float viewDistance)
{
    const float begin = numbers.distanceFadeBegin();
    const float end = numbers.distanceFadeEnd();
    return smoothstep(0.0, 1.0, saturate((viewDistance - begin) / (end - begin)));
}

// The colour a surface reflects facing the viewer: a little white for what is no metal, its own colour for metals.
public float3 reflectance(float3 baseColor, float metallic, float specular)
{
    return lerp(float3(0.16 * specular * specular), baseColor, metallic);
}

// How much of the light the varnish keeps for itself, seen from a direction whose cosine with the half vector is given.
public float clearcoatFresnel(SurfaceLayers layers, float cosine)
{
    return (0.04 + 0.96 * pow(1.0 - saturate(cosine), 5.0)) * layers.clearcoat;
}

// The roughness along the stretch and across it.
float2 stretchedAlpha(SurfaceLayers layers, float alpha)
{
    return max(float2(alpha * (1.0 + layers.anisotropy), alpha * (1.0 - layers.anisotropy)), float2(0.002));
}

// Anisotropic GGX, after Burley.
float distributionStretched(float NoH, float ToH, float BoH, float2 alpha)
{
    const float a2 = alpha.x * alpha.y;
    const float3 v = float3(alpha.y * ToH, alpha.x * BoH, a2 * NoH);
    const float w2 = a2 / max(dot(v, v), 1e-8);
    return a2 * w2 * w2 / 3.14159265358979;
}

float visibilityStretched(float2 alpha, float ToV, float BoV, float NoV, float ToL, float BoL, float NoL)
{
    const float lambdaV = NoL * length(float3(alpha.x * ToV, alpha.y * BoV, NoV));
    const float lambdaL = NoV * length(float3(alpha.x * ToL, alpha.y * BoL, NoL));
    return 0.5 / max(lambdaV + lambdaL, 1e-5);
}

// The luminance a light gives the surface: it comes from `toLight`, bringing `illuminance` at normal incidence, past its range,
// its cone and the shadows.
public float3 shadeLayers(Surface surface, SurfaceLayers layers, float3 toLight, float3 illuminance)
{
    const float3 N = surface.normal;
    const float3 V = surface.view;
    const float facing = dot(N, toLight);
    const float NoL = saturate(facing);
    const float NoV = abs(dot(N, V)) + 1e-5;
    const float inversePi = 1.0 / 3.14159265358979;

    // Under the skin, the light goes round the edge of the shadow, each colour as far as it travels.
    const float3 wrapped = saturate((facing + layers.subsurface) / ((1.0 + layers.subsurface) * (1.0 + layers.subsurface)));
    float3 diffuse = any(layers.subsurface > 0.0) ? wrapped : float3(NoL);
    // What comes from behind goes through.
    diffuse += layers.backlight * saturate((0.25 - facing) / 1.25);
    if (layers.rim > 0.0)
    {
        const float edge = pow(max(1.0 - NoV, 1e-4), max((1.0 - surface.roughness) * 16.0, 1.0));
        const float3 tint = lerp(float3(1.0), surface.diffuseColor, layers.rimTint);
        // The surface multiplies the diffuse light by its colour: the rim is given what cancels it.
        diffuse += edge * layers.rim * tint / max(surface.diffuseColor, float3(1e-3)) * saturate(facing + 0.5);
    }
    float3 light = surface.diffuseColor * diffuse * inversePi;

    if (NoL > 0.0)
    {
        const float3 H = normalize(V + toLight);
        const float NoH = saturate(dot(N, H));
        const float VoH = saturate(dot(V, H));
        const float3 fresnel = fresnelSchlick(surface.f0, VoH);
        float reflected;
        if (layers.anisotropy != 0.0)
        {
            const float3 T = layers.stretch;
            const float3 B = cross(N, T);
            const float2 alpha = stretchedAlpha(layers, surface.alpha);
            reflected = distributionStretched(NoH, dot(T, H), dot(B, H), alpha) *
                        visibilityStretched(alpha, dot(T, V), dot(B, V), NoV, dot(T, toLight), dot(B, toLight), NoL);
        }
        else
        {
            reflected = distributionGgx(NoH, surface.alpha) * visibilitySmithGgxCorrelated(NoV, NoL, surface.alpha);
        }
        light += fresnel * reflected * NoL;
    }

    if (layers.clearcoat > 0.0)
    {
        // The varnish is smooth over the relief of what it covers.
        const float3 H = normalize(V + toLight);
        const float coatNoL = saturate(dot(layers.facing, toLight));
        const float VoH = saturate(dot(V, H));
        const float coatFresnel = clearcoatFresnel(layers, VoH);
        const float alpha = layers.clearcoatRoughness * layers.clearcoatRoughness;
        // Kelemen's visibility, which a thin layer can afford.
        const float visibility = 0.25 / max(VoH * VoH, 1e-3);
        light *= 1.0 - coatFresnel;
        light += distributionGgx(saturate(dot(layers.facing, H)), alpha) * visibility * coatFresnel * coatNoL;
    }
    return light * illuminance;
}

// The side of the surface its shadows are looked for from: light that goes through a leaf comes from behind it, where the leaf
// itself would otherwise shadow it.
public float3 litSide(SurfaceLayers layers, float3 normal, float3 toLight)
{
    return any(layers.backlight > 0.0) && dot(normal, toLight) < 0.0 ? -normal : normal;
}

// The direction a surface reflects its surroundings from: stretched reflections bend towards the stretch, after Filament.
public float3 reflectedDirection(Surface surface, SurfaceLayers layers)
{
    if (layers.anisotropy == 0.0)
    {
        return reflect(-surface.view, surface.normal);
    }
    const float3 across = layers.anisotropy >= 0.0 ? cross(surface.normal, layers.stretch) : layers.stretch;
    const float3 side = cross(across, surface.view);
    const float3 bent = normalize(lerp(surface.normal, cross(side, across), abs(layers.anisotropy) * saturate(5.0 * surface.roughness)));
    return reflect(-surface.view, bent);
}

// The light of the environment the surface sends back: its irradiance from the side it faces and from behind, what it reflects
// prefiltered at its roughness, the scale and bias of the split-sum table, and what its varnish reflects.
public float3 ambientLayers(Surface surface, SurfaceLayers layers, float3 irradiance, float3 behind, float3 prefiltered, float2 brdf,
                            float3 varnish)
{
    // Light under the skin comes from further round than the surface faces.
    const float3 around = lerp(irradiance, (irradiance + behind) * 0.5, layers.subsurface * 0.5);
    float3 light = surface.diffuseColor * (around + behind * layers.backlight) + prefiltered * (surface.f0 * brdf.x + brdf.y);
    if (layers.clearcoat > 0.0)
    {
        const float kept = clearcoatFresnel(layers, dot(layers.facing, surface.view));
        light = light * (1.0 - kept) + varnish * kept;
    }
    return light * surface.occlusion;
}
