// The light the surfaces send each other, in real time, as Godot's SDFGI gives it: around the camera, the scene is kept as
// cubes, voxels, in a few grids each twice as coarse as the one before it (voxelize.slang); probes between them throw rays
// through the voxels and keep the light that comes back, and the distance it comes from, which tells the surfaces the probes
// they see from those behind a wall (after Majercik et al., "Dynamic Diffuse Global Illumination", 2019). What the updates
// (probes.slang) and the surfaces share: the voxels, the rays, and the reading of the probes.
module global_illumination;

import common;

// Voxels, bricks and blocks on a side of a cascade.
public static const int voxelSide = 128;
public static const int brickSide = 32;
public static const int blockSide = 8;
// Probes on a side, 8 voxels apart, and the texels of one in the images: an octahedron, with a border so that filtering never
// reads the probe beside it.
public static const int probeSide = 16;
public static const float probeSpacing = 8.0;
public static const uint probeLightTexels = 8;
public static const uint probeDistanceTexels = 16;

public uint brickIndex(int3 brick)
{
    return uint(brick.x + brickSide * (brick.y + brickSide * brick.z));
}

// Where a voxel is in its brick, from 0 to 63.
public uint localIndex(int3 voxel)
{
    return uint((voxel.x & 3) + 4 * ((voxel.y & 3) + 4 * (voxel.z & 3)));
}

public uint voxelIndex(int3 voxel)
{
    return brickIndex(voxel >> 2) * 64 + localIndex(voxel);
}

public uint blockIndex(int3 block)
{
    return uint(block.x + blockSide * (block.y + blockSide * block.z));
}

public bool isInside(int3 voxel)
{
    return all(voxel >= 0) && all(voxel < voxelSide);
}

// Whether a voxel holds a surface; nothing does outside the grid.
public bool isSolid(VoxelCascade cascade, int3 voxel)
{
    if (!isInside(voxel))
    {
        return false;
    }
    const uint local = localIndex(voxel);
    return ((cascade.bricks[brickIndex(voxel >> 2) * 2 + (local >> 5)] >> (local & 31)) & 1) != 0;
}

// The ways the surfaces of a voxel face: +X, -X, +Y, -Y, +Z and -Z.
public uint facesOf(VoxelCascade cascade, int3 voxel)
{
    const uint brick = brickIndex(voxel >> 2);
    const uint local = localIndex(voxel);
    uint faces = 0;
    for (uint face = 0; face < 6; ++face)
    {
        faces |= ((cascade.faces[(brick * 6 + face) * 2 + (local >> 5)] >> (local & 31)) & 1) << face;
    }
    return faces;
}

// Walls thinner than a voxel, and surfaces drawn on both sides, are lit on both.
public bool isTwoSided(uint faces)
{
    return (faces & (faces >> 1) & 0x15) != 0;
}

// A surface in 32 bits, above 0: its colour, then its normal. The greatest of those that meet in a voxel stays, whatever their
// order.
public uint packSurface(float3 albedo, float3 normal)
{
    const float3 color = sqrt(saturate(albedo));
    const float2 folded = encodeNormal(normal) * 0.5 + 0.5;
    return 0x80000000u | (uint(color.g * 63.0 + 0.5) << 25) | (uint(color.r * 31.0 + 0.5) << 20) | (uint(color.b * 31.0 + 0.5) << 15) |
           (uint(folded.x * 255.0 + 0.5) << 7) | uint(folded.y * 127.0 + 0.5);
}

public void unpackSurface(uint packed, out float3 albedo, out float3 normal)
{
    const float3 color = float3(float((packed >> 20) & 31) / 31.0, float((packed >> 25) & 63) / 63.0, float((packed >> 15) & 31) / 31.0);
    albedo = color * color;
    normal = decodeNormal(float2(float((packed >> 7) & 255) / 255.0, float(packed & 127) / 127.0) * 2.0 - 1.0);
}

// A light in 32 bits, its exponent first, so that the greatest of two is the brightest.
public uint packLight(float3 light)
{
    const float3 kept = clamp(light, 0.0, 65408.0);
    const float greatest = max(kept.r, max(kept.g, kept.b));
    if (greatest < 1e-7)
    {
        return 0;
    }
    float exponent = max(-16.0, floor(log2(greatest))) + 1.0;
    float scale = exp2(exponent - 9.0);
    if (floor(greatest / scale + 0.5) >= 512.0)
    {
        exponent += 1.0;
        scale *= 2.0;
    }
    const uint3 mantissa = uint3(kept / scale + 0.5);
    return (uint(exponent + 15.0) << 27) | (mantissa.b << 18) | (mantissa.g << 9) | mantissa.r;
}

public float3 unpackLight(uint packed)
{
    const float scale = exp2(float(packed >> 27) - 15.0 - 9.0);
    return float3(float(packed & 511), float((packed >> 9) & 511), float((packed >> 18) & 511)) * scale;
}

public struct VoxelHit
{
    public bool found;
    // The cascade and the voxel it met, and the meters it went.
    public uint cascade;
    public int3 voxel;
    public float distance;
};

// Follows a ray through the voxels, from a cascade to the coarser ones as it leaves each, up to a number of meters. It steps
// over the blocks and the bricks that hold nothing at once.
public VoxelHit traceVoxels(GlobalIllumination* gi, uint first, float3 origin, float3 direction, float farthest)
{
    VoxelHit hit;
    hit.found = false;
    hit.cascade = first;
    hit.voxel = int3(0);
    hit.distance = farthest;
    // No component at 0, which would never leave a voxel that way.
    const float3 way = select(abs(direction) < 1e-6, float3(1e-6), direction);
    const float3 inverse = 1.0 / way;
    const float3 ahead = select(way > 0.0, float3(1.0), float3(0.0));
    float travelled = 0.0;
    for (uint index = first; index < gi->cascadeCount; ++index)
    {
        const VoxelCascade cascade = gi->cascades[index];
        const float3 start = (origin - cascade.origin) / cascade.cellSize;
        const float last = farthest / cascade.cellSize;
        float along = travelled / cascade.cellSize;
        // A ray crosses at most three voxels a layer; most steps go much farther.
        for (int step = 0; step < voxelSide * 3; ++step)
        {
            if (along >= last)
            {
                return hit;
            }
            const int3 voxel = int3(floor(start + way * along));
            if (!isInside(voxel))
            {
                break;
            }
            const int3 brick = voxel >> 2;
            const int3 block = brick >> 2;
            int3 corner = block << 4;
            float size = 16.0;
            const uint inBlock = localIndex(brick);
            if (((cascade.blocks[blockIndex(block) * 2 + (inBlock >> 5)] >> (inBlock & 31)) & 1) != 0)
            {
                const uint local = localIndex(voxel);
                const uint2 mask = uint2(cascade.bricks[brickIndex(brick) * 2], cascade.bricks[brickIndex(brick) * 2 + 1]);
                if (((mask[local >> 5] >> (local & 31)) & 1) != 0)
                {
                    hit.found = true;
                    hit.cascade = index;
                    hit.voxel = voxel;
                    hit.distance = along * cascade.cellSize;
                    return hit;
                }
                corner = voxel;
                size = 1.0;
            }
            else if (any(uint2(cascade.blocks[blockIndex(block) * 2], cascade.blocks[blockIndex(block) * 2 + 1]) != 0))
            {
                corner = brick << 2;
                size = 4.0;
            }
            const float3 exits = (float3(corner) + ahead * size - start) * inverse;
            along = max(along, min(exits.x, min(exits.y, exits.z))) + 1e-3;
        }
        travelled = along * cascade.cellSize;
    }
    return hit;
}

// The place of a probe of the world in the images and among the probes of its cascade: it keeps it as long as the cascade holds
// it, while the camera moves.
public int3 probeSlot(int3 probe)
{
    return probe & (probeSide - 1);
}

public uint probeIndex(int3 slot)
{
    return uint(slot.x + probeSide * (slot.y + probeSide * slot.z));
}

// Where a probe stands in the world, before it was moved away from walls.
public float3 probePlace(VoxelCascade cascade, int3 probe)
{
    return (float3(probe) + 0.5) * probeSpacing * cascade.cellSize;
}

// The texture coordinates of a direction around a probe, in images that give it `texels` a side with its border.
public float2 probeUv(int3 slot, float3 direction, uint texels)
{
    const float2 folded = encodeNormal(direction) * 0.5 + 0.5;
    const float2 corner = float2(float(slot.x + slot.z * probeSide), float(slot.y)) * float(texels);
    return (corner + 1.0 + folded * float(texels - 2)) / (float2(float(probeSide * probeSide), float(probeSide)) * float(texels));
}

// Whether a voxel stops what goes a way, having its surface in front of it. What leaves a surface goes on, as the walls of the corner
// it starts from; those with two sides show the one that faces whoever looks, `view` being the way to it.
bool stops(VoxelCascade cascade, int3 voxel, float3 way, float3 view)
{
    if (!isSolid(cascade, voxel))
    {
        return false;
    }
    float3 albedo;
    float3 normal;
    unpackSurface(cascade.surfaces[voxelIndex(voxel)], albedo, normal);
    if (dot(normal, view) < 0.0 && isTwoSided(facesOf(cascade, voxel)))
    {
        normal = -normal;
    }
    return dot(normal, way) < 0.0;
}

// How much a place just off a surface sees a probe, a few voxels away: 1 with no surface between them and 0 past one; next to nothing
// past one that stands against the place, which may be the surface itself or the corner it makes.
float sightOf(VoxelCascade cascade, float3 from, float3 to, float3 view)
{
    const float3 start = (from - cascade.origin) / cascade.cellSize;
    const float3 across = (to - from) / cascade.cellSize;
    const float3 way = select(abs(across) < 1e-5, float3(1e-5), across);
    const float3 inverse = 1.0 / way;
    const float3 ahead = select(way > 0.0, float3(1.0), float3(0.0));
    const float size = max(length(way), 1e-3);
    const float nudge = 1e-3 / size;
    float along = 0.0;
    for (int step = 0; step < 48; ++step)
    {
        const int3 voxel = int3(floor(start + way * along));
        if (stops(cascade, voxel, way, view))
        {
            return along * size < 1.5 ? 0.02 : 0.0;
        }
        const float3 exits = (float3(voxel) + ahead - start) * inverse;
        along = max(along, min(exits.x, min(exits.y, exits.z))) + nudge;
        if (along >= 1.0)
        {
            break;
        }
    }
    return 1.0;
}

// The light the probes of a cascade give a surface facing a direction, over pi, and whether any saw it (a).
// `turn` is a number of the pixel and of the frame, from 0 to 1, where the frames are mixed: it blurs the edges of what the voxels
// hide.
float4 cascadeLight(GlobalIllumination* gi, uint index, float3 position, float3 normal, float3 view, float turn)
{
    const VoxelCascade cascade = gi->cascades[index];
    const float spacing = probeSpacing * cascade.cellSize;
    const float3 read = position + (normal * 0.4 + view * 0.6) * gi->normalBias * spacing;
    const float3 grid = read / spacing - 0.5;
    const int3 base = int3(floor(grid));
    const float3 fraction = grid - float3(base);
    const float3 blur = turn > 0.0 ? (frac(turn * float3(1.0, 7.31, 23.7)) - 0.5) * cascade.cellSize : float3(0.0);
    float3 light = float3(0.0);
    float total = 0.0;
    for (uint corner = 0; corner < 8; ++corner)
    {
        const int3 offset = int3(corner & 1, (corner >> 1) & 1, (corner >> 2) & 1);
        const int3 probe = base + offset;
        const int3 slot = probeSlot(probe);
        const float4 state = cascade.probes[probeIndex(slot)];
        if (any(probe < cascade.firstProbe) || any(probe >= cascade.firstProbe + probeSide) || state.w <= 0.0)
        {
            continue;
        }
        const float3 place = probePlace(cascade, probe) + state.xyz;
        // Less from the probes beside the surface, and next to nothing from those behind it.
        const float facing = saturate(dot(normalize(place - position), normal) * 0.8 + 0.2);
        float weight = facing * facing + 0.002;
        // And next to nothing from those that see something nearer than it that way: there is a wall between them.
        const float3 fromProbe = read - place;
        const float away = length(fromProbe);
        const float3 toSurface = away > 1e-5 ? fromProbe / away : normal;
        const float2 seen = probeDistances.SampleLevel(clampSampler, float3(probeUv(slot, toSurface, probeDistanceTexels), float(index)), 0.0).rg;
        const float beyond = away - seen.x;
        if (beyond > -0.3 * spacing)
        {
            // These distances are those of the voxels, a little nearer than the surfaces, and spread too much to tell where a wall is
            // seen at a low angle: around them, the voxels say which of the probes the surface sees.
            const float spread = max(seen.y - seen.x * seen.x, 1e-4 * spacing * spacing);
            const float chance = beyond > 0.0 ? spread / (spread + beyond * beyond) : 1.0;
            const float passed = chance * chance * chance;
            const bool near = beyond < 0.25 * spacing;
            const float sight = near || passed > 1e-3 ? sightOf(cascade, read + blur, place, view) : 0.0;
            // All of it a little before the distance, and none a little past it.
            const float hidden = saturate(-beyond / (0.2 * spacing) - 0.5);
            weight *= sight >= 1.0 ? max(passed, near ? 0.1 : 0.0) : max(hidden, sight);
        }
        // Small weights vanish faster, smoothly.
        weight = max(weight, 1e-4);
        if (weight < 0.2)
        {
            weight *= weight * weight / 0.04;
        }
        const float3 trilinear = max(select(offset == int3(1), fraction, 1.0 - fraction), 1e-3);
        weight *= trilinear.x * trilinear.y * trilinear.z;
        light += probeLights.SampleLevel(clampSampler, float3(probeUv(slot, normal, probeLightTexels), float(index)), 0.0).rgb * weight;
        total += weight;
    }
    return total > 0.0 ? float4(light / total, 1.0) : float4(0.0);
}

// The light the surfaces around send a surface facing a direction, over pi as the irradiance of the sky is, and how much of it
// the cascades from `first` cover, from 0 to 1. `view` is the way to whoever sees it, and `turn` as in cascadeLight.
public float4 globalLight(GlobalIllumination* gi, uint first, float3 position, float3 normal, float3 view, float turn)
{
    float3 light = float3(0.0);
    float left = 1.0;
    for (uint index = first; index < gi->cascadeCount && left > 0.005; ++index)
    {
        const float spacing = probeSpacing * gi->cascades[index].cellSize;
        // In cells, from the nearest side of the box its probes fill; it fades over two into the next.
        const float3 grid = position / spacing - 0.5 - float3(gi->cascades[index].firstProbe);
        const float3 inside = min(grid, float(probeSide - 1) - grid);
        const float edge = min(inside.x, min(inside.y, inside.z));
        if (edge <= 0.0)
        {
            continue;
        }
        const float4 found = cascadeLight(gi, index, position, normal, view, turn);
        const float share = found.a * smoothstep(0.0, 1.0, saturate(edge * 0.5)) * left;
        light += found.rgb * share;
        left -= share;
    }
    return float4(light, 1.0 - left);
}
