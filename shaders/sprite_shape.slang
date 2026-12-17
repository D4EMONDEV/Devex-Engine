// What a sprite is and where its rectangle samples its texture, shared by the sprites of Vulkan
// (canvas.slang) and of WebGPU (webgpu_sprite.slang): plain arithmetic, without resources. A piece of
// a line or of a polygon goes the same way, its own corners in place of those of a rectangle.
module sprite_shape;

static const float pi = 3.14159265358979;

public struct Sprite
{
    public float4x4 world;
    // Texture coordinates of the top-left corner, then of the bottom-right one.
    public float4 uvRect;
    // Straight alpha.
    public float4 color;
    // Sliced and tiled: the borders kept at their size, in meters: left, bottom, right, top.
    public float4 border;
    // The rectangle drawn, in meters, and the point of it at the origin of the entity.
    public float2 size;
    public float2 pivot;
    // The size of the sprite at its pixels, in meters.
    public float2 naturalSize;
    public uint texture;
    public uint flags;
    public uint objectId;
    // The 2D lights whose item mask shares a bit with it shine on it, through its normal map.
    public uint lightMask;
    public uint normalTexture;
    // The material whose shader draws it; its uniforms, for a shader of the project.
    public uint material;
    // Where the values it gives the instance uniforms of that shader start, or 0xFFFFFFFF for none.
    public uint instanceParameters;
    // A shape: its colours at its first three corners, as shapeColor reads them.
    public uint cornerColor0;
    public uint cornerColor1;
    public uint cornerColor2;
};

public static const uint modeMask = 3;
public static const uint modeSimple = 0;
public static const uint modeSliced = 1;
public static const uint modeTiled = 2;
// A piece of a shape: four corners that follow each other around it, the first two in the border, the
// third in the pivot and the fourth in the size, with texture coordinates at the first three, in uvRect
// and naturalSize. A triangle has its fourth corner on the third.
public static const uint modeShape = 3;
public static const uint flagFlipX = 4;
public static const uint flagFlipY = 8;
public static const uint flagAdditive = 16;
public static const uint flagLit = 32;
public static const uint flagUnshaded = 64;
// The edges of a shape that fade out: from its first corner to the second, from the second to the third,
// from the third to the fourth, from the fourth to the first, and from the third to the first.
public static const uint flagFadedEdges = 128;
// The texture repeats along the shape, not across it.
public static const uint flagClampAcross = 4096;
// The colours are already multiplied by the alpha.
public static const uint flagPremultiplied = 8192;
public static const uint noTexture = 0xFFFFFFFF;

// The two triangles of the rectangle, from its bottom-left corner.
public static const float2 corners[6] = { float2(0.0, 0.0), float2(1.0, 0.0), float2(1.0, 1.0),
                                          float2(0.0, 0.0), float2(1.0, 1.0), float2(0.0, 1.0) };

// Where a point of the rectangle falls on the sprite along one axis, from 0 at its low edge to 1
// at its high edge: borders keep their size, the middle stretches or repeats.
public float spriteFraction(float position, float size, float natural, float low, float high, uint mode)
{
    if (mode == modeSimple || natural <= 0.0)
    {
        return position / max(size, 1e-6);
    }
    // Borders larger than the rectangle shrink together.
    const float scale = min(1.0, size / max(low + high, 1e-6));
    const float drawnLow = low * scale;
    const float drawnHigh = high * scale;
    if (position < drawnLow)
    {
        return position / max(drawnLow, 1e-6) * low / natural;
    }
    if (position > size - drawnHigh)
    {
        return 1.0 - (size - position) / max(drawnHigh, 1e-6) * high / natural;
    }
    const float middle = natural - low - high;
    const float drawnMiddle = max(size - drawnLow - drawnHigh, 1e-6);
    const float into = position - drawnLow;
    if (mode == modeTiled && middle > 1e-6)
    {
        return (low + frac(into / middle) * middle) / natural;
    }
    return (low + into / drawnMiddle * middle) / natural;
}

public bool spriteIsShape(Sprite sprite)
{
    return (sprite.flags & modeMask) == modeShape;
}

// Where a vertex stands in the sprite: meters from the bottom-left corner of its rectangle, or where it
// is between the corners of a shape, from 0 to 1 each way.
public float2 spriteLocal(Sprite sprite, uint vertexIndex)
{
    return spriteIsShape(sprite) ? corners[vertexIndex] : corners[vertexIndex] * sprite.size;
}

// The texture coordinates of a shape between its corners.
float2 shapeUv(Sprite sprite, float2 local)
{
    return sprite.uvRect.xy + local.x * (sprite.uvRect.zw - sprite.uvRect.xy) + local.y * (sprite.naturalSize - sprite.uvRect.zw);
}

float4 shapeColor(uint packed)
{
    const float4 color = float4(float(packed & 255u), float((packed >> 8) & 255u), float((packed >> 16) & 255u), float(packed >> 24)) / 255.0;
    return float4(color.rgb * color.rgb, color.a);
}

// The colour the sprite multiplies its texture by, at a point of it.
public float4 spriteTint(Sprite sprite, float2 local)
{
    if (!spriteIsShape(sprite))
    {
        return sprite.color;
    }
    const float4 first = shapeColor(sprite.cornerColor0);
    const float4 second = shapeColor(sprite.cornerColor1);
    const float4 third = shapeColor(sprite.cornerColor2);
    return sprite.color * (first + local.x * (second - first) + local.y * (third - second));
}

// The texture coordinates of a corner of the sprite; the fragments of sliced and tiled ones map their own.
public float2 spriteCornerUv(Sprite sprite, uint vertexIndex)
{
    const float2 fraction = corners[vertexIndex];
    if (spriteIsShape(sprite))
    {
        return shapeUv(sprite, fraction);
    }
    return float2(lerp(sprite.uvRect.x, sprite.uvRect.z, fraction.x), lerp(sprite.uvRect.w, sprite.uvRect.y, fraction.y));
}

// The texture coordinates of a fragment of a sprite without a texture, for the shaders of projects.
public float2 spritePlainUv(Sprite sprite, float2 local)
{
    return spriteIsShape(sprite) ? shapeUv(sprite, local) : local / max(sprite.size, float2(1e-6));
}

// How much of a fragment the sprite covers: less than 1 on the last pixel before an edge of a shape that fades. It takes
// slopes, so that it is called where every fragment goes the same way.
public float spriteCoverage(Sprite sprite, float2 local)
{
    const float3 perPixel = max(fwidth(float3(local, local.x - local.y)), float3(1e-6));
    if (!spriteIsShape(sprite))
    {
        return 1.0;
    }
    float covered = 1.0;
    if ((sprite.flags & flagFadedEdges) != 0)
    {
        covered = min(covered, local.y / perPixel.y);
    }
    if ((sprite.flags & (flagFadedEdges << 1)) != 0)
    {
        covered = min(covered, (1.0 - local.x) / perPixel.x);
    }
    if ((sprite.flags & (flagFadedEdges << 2)) != 0)
    {
        covered = min(covered, (1.0 - local.y) / perPixel.y);
    }
    if ((sprite.flags & (flagFadedEdges << 3)) != 0)
    {
        covered = min(covered, local.x / perPixel.x);
    }
    if ((sprite.flags & (flagFadedEdges << 4)) != 0)
    {
        covered = min(covered, (local.x - local.y) / perPixel.z);
    }
    return saturate(covered);
}

// A colour of the sprite where it covers `coverage` of a fragment.
public float4 spriteCovered(Sprite sprite, float4 color, float coverage)
{
    return (sprite.flags & flagPremultiplied) != 0 ? color * coverage : float4(color.rgb, color.a * coverage);
}

// What leaves a fragment of a sprite, premultiplied, from its light and its alpha.
public float4 spritePremultiplied(Sprite sprite, float3 luminance, float alpha, bool additive)
{
    const float covered = saturate(alpha);
    return float4((sprite.flags & flagPremultiplied) != 0 ? luminance : luminance * covered,
                  additive || (sprite.flags & flagAdditive) != 0 ? 0.0 : covered);
}

// Where a fragment of the rectangle samples a texture of `textureSize` texels, at `local` meters from
// its bottom-left corner. Texture rows run from the top.
public float2 spriteUv(Sprite sprite, float2 local, float2 textureSize)
{
    const uint mode = sprite.flags & modeMask;
    if (mode == modeShape)
    {
        float2 uv = shapeUv(sprite, local);
        if ((sprite.flags & flagClampAcross) != 0)
        {
            const float halfRow = min(0.5 / textureSize.y, 0.5);
            uv.y = clamp(uv.y, halfRow, 1.0 - halfRow);
        }
        return uv;
    }
    const float2 fraction = float2(
        spriteFraction(local.x, sprite.size.x, sprite.naturalSize.x, sprite.border.x, sprite.border.z, mode),
        spriteFraction(local.y, sprite.size.y, sprite.naturalSize.y, sprite.border.y, sprite.border.w, mode));
    const float2 uv = float2(lerp(sprite.uvRect.x, sprite.uvRect.z, fraction.x),
                             lerp(sprite.uvRect.w, sprite.uvRect.y, fraction.y));
    // Clamp to this sprite's texel centres, not to the full atlas. Raster coverage can
    // interpolate just beyond a quad edge, and a mirrored edge may land exactly on the
    // next tile even with nearest filtering. Clamping the sample (rather than shrinking
    // the UV rectangle) preserves the pixel spacing and the sliced/tiled mapping.
    const float2 halfTexel = 0.5 / textureSize;
    const float2 low = min(sprite.uvRect.xy, sprite.uvRect.zw);
    const float2 high = max(sprite.uvRect.xy, sprite.uvRect.zw);
    const float2 inset = min(halfTexel, (high - low) * 0.5);
    return clamp(uv, low + inset, high - inset);
}

// How the texture coordinates change from a pixel to the next, from how `local` does: the slope of an
// unbroken mapping, so that the seams of the borders and of the tiles pick the same mip level as the rest.
public float2 spriteUvSlope(Sprite sprite, float2 slope)
{
    if (spriteIsShape(sprite))
    {
        return slope.x * (sprite.uvRect.zw - sprite.uvRect.xy) + slope.y * (sprite.naturalSize - sprite.uvRect.zw);
    }
    return slope * float2(sprite.uvRect.z - sprite.uvRect.x, sprite.uvRect.y - sprite.uvRect.w) /
           max(sprite.naturalSize, float2(1e-6));
}

// Where a point of the rectangle of a sprite lies in the plane of its entity, from the meters from
// its bottom-left corner: flipping mirrors the sprite around its pivot. A shape has its corners.
public float2 spritePlanePosition(Sprite sprite, float2 local)
{
    if (spriteIsShape(sprite))
    {
        return local.y < 0.5 ? (local.x < 0.5 ? sprite.border.xy : sprite.border.zw) : (local.x < 0.5 ? sprite.size : sprite.pivot);
    }
    float2 position = local - sprite.pivot * sprite.size;
    if ((sprite.flags & flagFlipX) != 0)
    {
        position.x = -position.x;
    }
    if ((sprite.flags & flagFlipY) != 0)
    {
        position.y = -position.y;
    }
    return position;
}

// A light of the 2D plane, as render::vulkan::GpuLight2D.
public struct Light2D
{
    // A point light: position, height and radius. A directional one: the middle of the line its
    // shadow strips start from, its height, and the width of the strips.
    public float4 position;
    // Colour times energy, and how fast a point light fades.
    public float4 color;
    // A directional light: the way it goes, then the line across it.
    public float4 direction;
    // Softness of the shadows, how far those of a directional light reach, and the length of its strips.
    public float4 shadow;
    public uint kind;
    public uint itemMask;
    // Where its distances start in the shadow buffer; -1 without shadows.
    public int shadowOffset;
    public uint padding;
};

// Where the 2D lights of a frame come from: the pointers of Vulkan, or the storage buffers of WebGPU.
public interface ILights2D
{
    uint count();
    Light2D light(uint index);
    // A distance kept by the shadow of a light, at its shadowOffset plus a place along its line.
    float shadow(int index);
    // How many distances each shadowed light keeps.
    uint shadowResolution();
};

// The normal of the sprite at a fragment, in the world, from the X and Y of its normal map from -1 to
// 1: mirrored as the sprite shows it and turned with its entity.
public float3 spriteNormalOf(Sprite sprite, float2 encoded)
{
    float3 normal = float3(encoded, sqrt(saturate(1.0 - dot(encoded, encoded))));
    if (spriteIsShape(sprite))
    {
        return normalize(mul(sprite.world, float4(normal, 0.0)).xyz);
    }
    // A flipped sprite, or a tile whose coordinates run backwards, shows its normals mirrored.
    if (((sprite.flags & flagFlipX) != 0) != (sprite.uvRect.z < sprite.uvRect.x))
    {
        normal.x = -normal.x;
    }
    if (((sprite.flags & flagFlipY) != 0) != (sprite.uvRect.w < sprite.uvRect.y))
    {
        normal.y = -normal.y;
    }
    return normalize(mul(sprite.world, float4(normal, 0.0)).xyz);
}

static const float shadowBias2D = 0.02;

// The distance a shadowed light keeps nearest to a place along its line of distances.
float occluderAt<L : ILights2D>(L lights, Light2D light, float place, bool wraps)
{
    const int count = int(lights.shadowResolution());
    int index = int(floor(place + 0.5));
    index = wraps ? ((index % count) + count) % count : clamp(index, 0, count - 1);
    return lights.shadow(light.shadowOffset + index);
}

// How much of a point light reaches a point `distance` away along `fromLight`: its edges blur more
// the farther they fall behind the occluder.
float pointShadow<L : ILights2D>(L lights, Light2D light, float2 fromLight, float distance)
{
    const float count = float(lights.shadowResolution());
    float angle = atan2(fromLight.y, fromLight.x);
    angle = angle < 0.0 ? angle + 2.0 * pi : angle;
    const float place = angle / (2.0 * pi) * count - 0.5;
    const float behind = max(distance - occluderAt(lights, light, place, true), 0.0);
    const float spread = light.shadow.x * behind / max(distance, 1e-3) / (2.0 * pi) * count;
    float lit = 0.0;
    for (int tap = -2; tap <= 2; ++tap)
    {
        lit += distance <= occluderAt(lights, light, place + float(tap) * 0.5 * spread, true) + shadowBias2D ? 1.0 : 0.0;
    }
    return lit / 5.0;
}

// The same for a directional light, whose shadows reach `shadow.y` beyond their occluder.
float directionalShadow<L : ILights2D>(L lights, Light2D light, float2 position)
{
    const float count = float(lights.shadowResolution());
    const float2 offset = position - light.position.xy;
    const float width = max(light.position.w, 1e-3);
    const float place = (dot(offset, light.direction.zw) + width * 0.5) / width * count - 0.5;
    if (place < -0.5 || place > count - 0.5)
    {
        return 1.0;
    }
    const float along = dot(offset, light.direction.xy);
    const float reach = light.shadow.y;
    const float behind = max(along - occluderAt(lights, light, place, false), 0.0);
    const float spread = light.shadow.x * behind / width * count;
    float lit = 0.0;
    for (int tap = -2; tap <= 2; ++tap)
    {
        const float occluder = occluderAt(lights, light, place + float(tap) * 0.5 * spread, false);
        lit += along <= occluder + shadowBias2D || along > occluder + reach ? 1.0 : 0.0;
    }
    return lit / 5.0;
}

// The light the 2D lights of `lights` give a point of a sprite, for its light mask and normal.
public float3 spriteLight2D<L : ILights2D>(L lights, float3 position, float3 normal, bool mapped, uint lightMask)
{
    float3 total = float3(0.0);
    for (uint index = 0; index < lights.count(); ++index)
    {
        const Light2D light = lights.light(index);
        if ((light.itemMask & lightMask) == 0)
        {
            continue;
        }
        float3 toLight;
        float amount = 1.0;
        if (light.kind == 0)
        {
            const float2 offset = light.position.xy - position.xy;
            const float distance = length(offset);
            const float radius = light.position.w;
            if (distance >= radius)
            {
                continue;
            }
            amount = pow(saturate(1.0 - distance / radius), light.color.w);
            toLight = normalize(float3(offset, max(light.position.z, 1e-3)));
            if (light.shadowOffset >= 0)
            {
                amount *= pointShadow(lights, light, -offset, distance);
            }
        }
        else
        {
            const float height = light.position.z;
            toLight = normalize(float3(-light.direction.xy * sqrt(max(1.0 - height * height, 0.0)), height));
            if (light.shadowOffset >= 0)
            {
                amount *= directionalShadow(lights, light, position.xy);
            }
        }
        if (mapped)
        {
            amount *= saturate(dot(normal, toLight));
        }
        total += light.color.rgb * amount;
    }
    return total;
}
