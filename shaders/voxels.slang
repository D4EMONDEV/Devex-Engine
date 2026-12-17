// Writing surfaces into the voxels of a cascade, shared by the meshes (voxelize.slang) and the terrains (terrain.slang).
module voxels;

import common;
import global_illumination;

// A point in voxels, seen along an axis: the cascade fills the view.
public float4 alongAxis(float3 grid, uint axis)
{
    const float3 turned = axis == 0 ? grid.yzx : axis == 1 ? grid.zxy : grid;
    return float4(turned.xy / float(voxelSide) * 2.0 - 1.0, 0.5, 1.0);
}

// Writes a fragment of a surface in its voxel. `across` is the normal of its triangle, of any length and either way; only the view
// along the axis the triangle faces the most keeps it.
public void writeVoxel(VoxelCascade cascade, float3 grid, float3 across, float3 normal, uint axis, float3 albedo, float3 emission,
                       bool bothSides)
{
    const float3 steep = abs(across);
    const uint faced = steep.x >= steep.y && steep.x >= steep.z ? 0 : steep.y >= steep.z ? 1 : 2;
    const float size = length(across);
    if (faced != axis || !(size > 0.0))
    {
        discard;
    }
    const float3 facing = across / (dot(across, normal) < 0.0 ? -size : size);
    // Just under the surface, so that a floor between two layers of voxels falls in the same one everywhere.
    const int3 voxel = int3(floor(grid - facing * 0.02));
    if (!isInside(voxel))
    {
        discard;
    }
    const int3 brick = voxel >> 2;
    const uint brickAt = brickIndex(brick);
    const uint local = localIndex(voxel);
    const uint word = local >> 5;
    const uint bit = 1u << (local & 31);
    const uint inBlock = localIndex(brick);
    uint before;
    InterlockedOr(cascade.bricks[brickAt * 2 + word], bit, before);
    InterlockedOr(cascade.blocks[blockIndex(brick >> 2) * 2 + (inBlock >> 5)], 1u << (inBlock & 31), before);
    for (uint side = 0; side < 3; ++side)
    {
        // The axis it faces the most, and those it clearly leans towards.
        if (side != axis && abs(facing[side]) < 0.35)
        {
            continue;
        }
        if (facing[side] > 0.0 || bothSides)
        {
            InterlockedOr(cascade.faces[(brickAt * 6 + side * 2) * 2 + word], bit, before);
        }
        if (facing[side] <= 0.0 || bothSides)
        {
            InterlockedOr(cascade.faces[(brickAt * 6 + side * 2 + 1) * 2 + word], bit, before);
        }
    }
    InterlockedMax(cascade.surfaces[brickAt * 64 + local], packSurface(albedo, normalize(normal)), before);
    const uint light = packLight(emission);
    if (light != 0)
    {
        InterlockedMax(cascade.emissions[brickAt * 64 + local], light, before);
    }
}
