// Shadows that soften as they leave what casts them: those of a light that has a size (percentage closer soft shadows). The
// depths around the point say how far what hides the light stands, which says how wide the edge of the shadow is, then the
// light is measured over that width. Shared by Vulkan and WebGPU, which read their maps each in its way.
module soft_shadow;

// A view of a shadow map, read by texture coordinates.
public interface IShadowMap
{
    // The depth of the nearest texel; 1 outside the view.
    float depthAt(float2 uv);
    // How much light passes at a depth, from 0 to 1, between the texels around; 1 outside the view.
    float litAt(float2 uv, float depth);
};

// A point of a surface as a view of shadows sees it.
public struct ShadowReceiver
{
    public float2 uv;
    public float depth;
    // How the depth of the surface changes with the coordinates: a plane keeps straight in every projection. Without it, a wide
    // filter would find the surface itself in front of the point.
    public float2 slope;
    // From a depth to meters away from the light: a share of `far` for parallel rays, b / (depth - a) for a light at a point.
    public bool parallel;
    public float far;
    public float a;
    public float b;

    public float distanceAt(float value)
    {
        return parallel ? value * far : b / min(value - a, -1e-6);
    }
};

// How steep a surface may be to the light before its slope is held: past it, its light is nearly gone.
static const float steepest = 5.0;

float2 heldSlope(float2 slope, float most)
{
    const float size = length(slope);
    return size > most ? slope * (most / size) : slope;
}

// Through a view of parallel rays, such as a cascade of the sun.
public ShadowReceiver parallelReceiver(float4x4 viewProjection, float3 position, float3 normal, float bias)
{
    const float4 clip = mul(viewProjection, float4(position, 1.0));
    const float3 across = viewProjection[0].xyz;
    const float3 down = viewProjection[1].xyz;
    const float3 away = viewProjection[2].xyz;
    ShadowReceiver receiver;
    receiver.uv = clip.xy * 0.5 + 0.5;
    receiver.depth = clip.z - bias;
    receiver.parallel = true;
    receiver.far = rsqrt(dot(away, away));
    receiver.a = 0.0;
    receiver.b = 0.0;
    const float2 turned = float2(dot(normal, across) / dot(across, across), dot(normal, down) / dot(down, down));
    const float facing = dot(normal, away) / dot(away, away);
    const float most = steepest * 2.0 * rsqrt(dot(across, across)) / receiver.far;
    receiver.slope = heldSlope(-2.0 * turned / (abs(facing) > 1e-6 ? facing : 1e-6), most);
    return receiver;
}

// Through a view from a point: a spot light, or a face of the cube around a point light. `fromLight` goes from the light to the
// position, whose depth is `depth` at the coordinates `clip` gives.
public ShadowReceiver perspectiveReceiver(float4x4 viewProjection, float4 clip, float depth, float3 fromLight, float3 normal)
{
    const float3 across = viewProjection[0].xyz;
    const float3 down = viewProjection[1].xyz;
    const float3 away = viewProjection[3].xyz;
    ShadowReceiver receiver;
    receiver.uv = clip.xy / clip.w * 0.5 + 0.5;
    receiver.depth = depth;
    receiver.parallel = false;
    receiver.far = 0.0;
    // The row of the depth is a times that of the distance, and b more.
    receiver.a = dot(viewProjection[2].xyz, away) / dot(away, away);
    receiver.b = viewProjection[2].w - receiver.a * viewProjection[3].w;
    const float2 turned = float2(dot(normal, across) / dot(across, across), dot(normal, down) / dot(down, down));
    const float facing = dot(normal, fromLight);
    const float most = steepest * 2.0 * rsqrt(dot(across, across)) * abs(receiver.b) / clip.w;
    receiver.slope = heldSlope(2.0 * receiver.b * turned / (abs(facing) > 1e-6 ? facing : 1e-6), most);
    return receiver;
}

static const uint searchTaps = 16;
static const uint filterTaps = 28;
static const float goldenAngle = 2.39996323;

// Taps spread evenly over a disk, turned by an angle.
float2 diskTap(uint tap, uint count, float turn)
{
    const float radius = sqrt((float(tap) + 0.5) / float(count));
    const float angle = float(tap) * goldenAngle + turn;
    return float2(cos(angle), sin(angle)) * radius;
}

// A turn of its own for each pixel, and for each frame where the frames are mixed, so that the taps make noise rather than
// bands.
public float tapTurn(float2 pixel, float frame)
{
    const float2 moved = floor(pixel) + 5.588238 * frame;
    return 6.2831853 * frac(52.9829189 * frac(dot(moved, float2(0.06711056, 0.00583715))));
}

// How much of the light reaches the point, from 0 to 1. `reach` is how far around it something may hide the light, `wide` how
// much the edge widens: for each meter between what casts it and the point for parallel rays, or as many times as that gap
// holds the distance to the light for a light at a point; all in texture coordinates, as `texel` is.
public float softShadow<Map : IShadowMap>(Map map, ShadowReceiver receiver, float reach, float wide, float texel, float turn)
{
    const float around = clamp(reach, texel * 1.5, 0.1);
    float gaps = 0.0;
    float distances = 0.0;
    float found = 0.0;
    for (uint tap = 0; tap < searchTaps; ++tap)
    {
        const float2 offset = diskTap(tap, searchTaps, turn) * around;
        const float depth = receiver.depth + dot(receiver.slope, offset);
        const float kept = map.depthAt(receiver.uv + offset);
        if (kept < depth)
        {
            const float away = receiver.distanceAt(kept);
            gaps += max(receiver.distanceAt(depth) - away, 0.0);
            distances += away;
            found += 1.0;
        }
    }
    if (found == 0.0)
    {
        return 1.0;
    }
    const float spread = receiver.parallel ? gaps / found : gaps / max(distances, 1e-4);
    const float radius = clamp(spread * wide, texel * 1.25, around);
    float lit = 0.0;
    for (uint tap = 0; tap < filterTaps; ++tap)
    {
        const float2 offset = diskTap(tap, filterTaps, turn) * radius;
        lit += map.litAt(receiver.uv + offset, receiver.depth + dot(receiver.slope, offset));
    }
    return lit / float(filterTaps);
}

// What the blended surfaces before a point let through of a light: the least of each channel, and how near the light the nearest
// one is, from 0 for none to 1 at the light.
public interface ITintMap
{
    float4 tintAt(float2 uv);
};

// The colour the light reaches the point with, softened as its shadow is. `margin` is how much nearer than the point a surface
// is to tint it, so that none tints itself.
public float3 shadowTint<Map : ITintMap>(Map map, ShadowReceiver receiver, float margin, float reach, float wide, float texel, float turn)
{
    float radius = texel;
    if (wide > 0.0)
    {
        const float around = clamp(reach, texel, 0.1);
        float gaps = 0.0;
        float distances = 0.0;
        for (uint tap = 0; tap < 8; ++tap)
        {
            const float2 offset = diskTap(tap, 8, turn) * around;
            const float depth = receiver.depth + dot(receiver.slope, offset);
            const float4 kept = map.tintAt(receiver.uv + offset);
            if (kept.a > (1.0 - depth) * 1.002 + margin)
            {
                const float away = receiver.distanceAt(1.0 - kept.a);
                gaps += max(receiver.distanceAt(depth) - away, 0.0);
                distances += receiver.parallel ? 1.0 : away;
            }
        }
        radius = clamp(gaps / max(distances, 1e-4) * wide, texel, around);
    }
    float3 tint = float3(0.0);
    for (uint tap = 0; tap < 12; ++tap)
    {
        const float2 offset = diskTap(tap, 12, turn) * radius;
        const float depth = receiver.depth + dot(receiver.slope, offset);
        const float4 kept = map.tintAt(receiver.uv + offset);
        tint += kept.a > (1.0 - depth) * 1.002 + margin ? kept.rgb : float3(1.0);
    }
    return tint / 12.0;
}
