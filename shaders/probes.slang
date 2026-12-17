// Updates a cascade of the global illumination (global_illumination.slang), in three passes: where its probes stand, the light its
// voxels send, and the light its probes see.

import common;
import global_illumination;

struct ProbeUpdate
{
    SceneData* scene;
    uint cascade;
    // How many times a probe counts as lit at most: the light it keeps is the mean of as many updates, so that fewer follow a
    // change faster.
    uint mostLit;
    // The first probe of the cascade at its last update, whose probes are still there.
    int3 previousFirst;
    // Nothing of the last update holds.
    uint fresh;
};

[[vk::push_constant]]
ConstantBuffer<ProbeUpdate> update;

[[vk::binding(0, 2)]]
[[vk::image_format("rgba16f")]]
RWTexture2DArray<float4> writtenLights;
[[vk::binding(1, 2)]]
[[vk::image_format("rg16f")]]
RWTexture2DArray<float2> writtenDistances;

// The directions of a Fibonacci spiral, which cover the sphere evenly.
float3 spiral(uint index, uint count)
{
    const float golden = 2.39996322972865;
    const float height = 1.0 - (2.0 * float(index) + 1.0) / float(count);
    const float radius = sqrt(saturate(1.0 - height * height));
    const float angle = golden * float(index);
    return float3(cos(angle) * radius, height, sin(angle) * radius);
}

// The probe of the world a slot holds now.
int3 probeOf(VoxelCascade cascade, int3 slot)
{
    return cascade.firstProbe + probeSlot(slot - cascade.firstProbe);
}

// Whether a ray met the back of a surface: the inside of what it belongs to.
bool isBehind(VoxelCascade cascade, VoxelHit hit, float3 direction)
{
    float3 albedo;
    float3 normal;
    unpackSurface(cascade.surfaces[voxelIndex(hit.voxel)], albedo, normal);
    return dot(normal, direction) > 0.25 && !isTwoSided(facesOf(cascade, hit.voxel));
}

// How a probe sees what is around it: how much of it is the back of surfaces, and the way and the distance of the nearest of them.
struct Surroundings
{
    float behind;
    float3 way;
    float distance;
};

Surroundings lookAround(GlobalIllumination* gi, float3 place)
{
    static const uint rays = 32;
    Surroundings around;
    around.behind = 0.0;
    around.way = float3(0.0);
    around.distance = 1e30;
    for (uint ray = 0; ray < rays; ++ray)
    {
        const float3 direction = spiral(ray, rays);
        const VoxelHit hit = traceVoxels(gi, update.cascade, place, direction, 1e30);
        if (hit.found && isBehind(gi->cascades[hit.cascade], hit, direction))
        {
            around.behind += 1.0 / float(rays);
            if (hit.distance < around.distance)
            {
                around.distance = hit.distance;
                around.way = direction;
            }
        }
    }
    return around;
}

// Whether a voxel and all those that touch it are empty.
bool isClear(VoxelCascade cascade, int3 voxel)
{
    for (int index = 0; index < 27; ++index)
    {
        if (isSolid(cascade, voxel + int3(index % 3, (index / 3) % 3, index / 9) - 1))
        {
            return false;
        }
    }
    return true;
}

// Moves the probes out of the surfaces and away from them, and shuts those inside of things, once the voxels changed.
[shader("compute")]
[numthreads(4, 4, 4)]
void placeProbes(uint3 id : SV_DispatchThreadID)
{
    GlobalIllumination* gi = update.scene->globalIllumination;
    const VoxelCascade cascade = gi->cascades[update.cascade];
    const int3 slot = int3(id);
    const int3 probe = probeOf(cascade, slot);
    const uint index = probeIndex(slot);
    const bool kept = update.fresh == 0 && all(probe >= update.previousFirst) && all(probe < update.previousFirst + probeSide);
    const float lit = kept ? abs(cascade.probes[index].w) : 0.0;

    const float cell = cascade.cellSize;
    const float3 place = probePlace(cascade, probe);
    float3 moved = float3(0.0);
    // Inside of something, past the back of the nearest surface if it is near.
    const Surroundings around = lookAround(gi, place);
    bool shut = around.behind > 0.25;
    if (shut)
    {
        const float3 out = around.way * (around.distance + 2.0 * cell);
        if (all(abs(out) < probeSpacing * 0.48 * cell) && lookAround(gi, place + out).behind <= 0.25)
        {
            moved = out;
            shut = false;
        }
    }
    if (!shut)
    {
        // The nearest place around with nothing that touches it; where it is otherwise.
        const int3 center = int3(floor((place + moved - cascade.origin) / cell));
        if (!isClear(cascade, center))
        {
            int best = 1 << 30;
            int3 chosen = int3(0);
            for (int at = 0; at < 125; ++at)
            {
                const int3 offset = int3(at % 5, (at / 5) % 5, at / 25) - 2;
                const int far = offset.x * offset.x + offset.y * offset.y + offset.z * offset.z;
                if (far > 0 && far < best && isClear(cascade, center + offset))
                {
                    best = far;
                    chosen = offset;
                }
            }
            if (best < (1 << 30))
            {
                moved += float3(chosen) * cell;
            }
            else
            {
                shut = isSolid(cascade, center);
            }
        }
    }
    // A probe that was not lit yet has -0.5 when shut, and 0 until its update otherwise.
    cascade.probes[index] = float4(moved, shut ? -max(lit, 0.5) : floor(lit));
}

// The light a side of a voxel sends: that of the sun, of the local lights and of the probes on its colour.
float3 sentLight(SceneData* scene, float3 center, float3 normal, float3 albedo)
{
    GlobalIllumination* gi = scene->globalIllumination;
    const float cell = gi->cascades[update.cascade].cellSize;
    const float3 off = center + normal * 1.5 * cell;
    float3 received = float3(0.0);
    if ((scene->sunFlags & sunEnabled) != 0)
    {
        const float facing = -dot(normal, scene->sunDirection);
        if (facing > 0.0 && ((scene->sunFlags & sunCastsShadows) == 0 ||
                             !traceVoxels(gi, update.cascade, off, -scene->sunDirection, 1e30).found))
        {
            received += scene->sunIlluminance * facing;
        }
    }
    for (uint index = 0; index < scene->lightCount; ++index)
    {
        const Light light = scene->lights[index];
        const float3 toLight = light.position - center;
        const float squared = dot(toLight, toLight);
        if (squared > light.range * light.range)
        {
            continue;
        }
        const float distance = sqrt(max(squared, 1e-8));
        const float3 way = toLight / distance;
        const float facing = dot(normal, way);
        const float ratio = squared / (light.range * light.range);
        const float window = saturate(1.0 - ratio * ratio);
        const float spot = saturate(-dot(light.direction, way) * light.spotScale + light.spotOffset);
        // No closer than half a voxel, whose light is that of its middle.
        const float attenuation = window * window * spot * spot / max(squared, 0.25 * cell * cell);
        if (facing <= 0.0 || attenuation <= 0.0)
        {
            continue;
        }
        if (light.firstShadowView >= 0)
        {
            // Up to the voxels around the lamp, which may hold the light.
            const float3 ray = light.position - off;
            const float reach = length(ray);
            const float most = reach - 1.75 * cell;
            if (most > 0.0 && traceVoxels(gi, update.cascade, off, ray / reach, most).found)
            {
                continue;
            }
        }
        received += light.intensity * attenuation * facing;
    }
    const float3 around = globalLight(gi, update.cascade, center + normal * 0.5 * cell, normal, normal, 0.0).rgb;
    return albedo * (received / pi + around * gi->bounce);
}

// The light the voxels of a cascade send, a brick a group.
[shader("compute")]
[numthreads(4, 4, 4)]
void lightVoxels(uint3 id : SV_DispatchThreadID)
{
    SceneData* scene = update.scene;
    const VoxelCascade cascade = scene->globalIllumination->cascades[update.cascade];
    const int3 voxel = int3(id);
    if (!isSolid(cascade, voxel))
    {
        return;
    }
    const uint index = voxelIndex(voxel);
    float3 albedo;
    float3 normal;
    unpackSurface(cascade.surfaces[index], albedo, normal);
    // Nothing sends all of what it receives, or the light would never settle.
    albedo = min(albedo, float3(0.95));
    // Emissive colours are relative to the exposure, as on the surfaces themselves.
    const float3 emission = unpackLight(cascade.emissions[index]) / scene->exposure;
    const float3 center = cascade.origin + (float3(voxel) + 0.5) * cascade.cellSize;
    cascade.lights[index * 2] = packLight(sentLight(scene, center, normal, albedo) + emission);
    cascade.lights[index * 2 + 1] =
        isTwoSided(facesOf(cascade, voxel)) ? packLight(sentLight(scene, center, -normal, albedo) + emission) : 0;
}

static const uint mostRays = 256;

// What each ray of a probe brought back: the light, and how far it went, below 0 for the back of a surface.
groupshared float4 gathered[mostRays];

// One group a probe: it throws the rays, then each thread fills one texel of its light and four of its distances.
[shader("compute")]
[numthreads(8, 8, 1)]
void updateProbes(uint3 group : SV_GroupID, uint3 local : SV_GroupThreadID, uint thread : SV_GroupIndex)
{
    SceneData* scene = update.scene;
    GlobalIllumination* gi = scene->globalIllumination;
    const VoxelCascade cascade = gi->cascades[update.cascade];
    const int3 slot = int3(int(group.x) & (probeSide - 1), int(group.y), int(group.x) / probeSide);
    const uint probe = probeIndex(slot);
    const float4 state = cascade.probes[probe];
    if (state.w < 0.0)
    {
        return;
    }
    const float3 place = probePlace(cascade, probeOf(cascade, slot)) + state.xyz;
    const uint raysPerThread = min(gi->raysPerThread, mostRays / 64);
    const uint rays = raysPerThread * 64;
    for (uint turn = 0; turn < raysPerThread; ++turn)
    {
        const uint ray = turn * 64 + thread;
        const float3 still = spiral(ray, rays);
        const float3 direction = float3(dot(gi->turn[0].xyz, still), dot(gi->turn[1].xyz, still), dot(gi->turn[2].xyz, still));
        const VoxelHit hit = traceVoxels(gi, update.cascade, place, direction, 1e30);
        float4 result = float4(0.0, 0.0, 0.0, 1e30);
        if (!hit.found)
        {
            if (gi->readsSky != 0)
            {
                // As blurred as the rays are far from each other.
                const float3 sky = rotateAroundY(direction, -scene->environmentRotation);
                result.rgb = specularEnvironment.SampleLevel(clampSampler, sky, 0.35 * (scene->specularMipCount - 1.0)).rgb *
                             scene->environmentColor * scene->environmentIntensity;
            }
        }
        else
        {
            const VoxelCascade met = gi->cascades[hit.cascade];
            const uint index = voxelIndex(hit.voxel);
            float3 albedo;
            float3 normal;
            unpackSurface(met.surfaces[index], albedo, normal);
            const float along = dot(normal, direction);
            const bool twoSided = isTwoSided(facesOf(met, hit.voxel));
            result.w = hit.distance;
            if (along > 0.25 && !twoSided)
            {
                result.w = -hit.distance;
            }
            else
            {
                result.rgb = unpackLight(met.lights[index * 2 + (twoSided && along > 0.0 ? 1 : 0)]);
            }
        }
        gathered[ray] = result;
    }
    GroupMemoryBarrierWithGroupSync();

    // The mean of the updates it counts, of which this is one more.
    const float lit = min(state.w, float(update.mostLit)) + 1.0;
    const float share = 1.0 / lit;
    const int2 corner = int2(slot.x + slot.z * probeSide, slot.y);
    const int layer = int(update.cascade);

    // The border repeats the texels across the edges of the octahedron, which a direction past the edge falls in by itself.
    {
        const int2 texel = int2(local.xy);
        const float3 facing = texelDirection(texel, int(probeLightTexels));
        float3 light = float3(0.0);
        float total = 0.0;
        for (uint ray = 0; ray < rays; ++ray)
        {
            const float3 still = spiral(ray, rays);
            const float3 direction = float3(dot(gi->turn[0].xyz, still), dot(gi->turn[1].xyz, still), dot(gi->turn[2].xyz, still));
            const float weight = dot(direction, facing);
            if (weight > 0.0 && gathered[ray].w > 0.0)
            {
                light += gathered[ray].rgb * weight;
                total += weight;
            }
        }
        light = total > 0.0 ? light / total : float3(0.0);
        const int3 at = int3(corner * int(probeLightTexels) + texel, layer);
        writtenLights[at] = float4(lerp(writtenLights[at].rgb, min(light, 60000.0), share), 1.0);
    }
    const float farthest = probeSpacing * cascade.cellSize * 1.75;
    for (int quarter = 0; quarter < 4; ++quarter)
    {
        const int2 texel = int2(local.xy) + int2(quarter & 1, quarter >> 1) * 8;
        const float3 facing = texelDirection(texel, int(probeDistanceTexels));
        float2 seen = float2(0.0);
        float total = 0.0;
        for (uint ray = 0; ray < rays; ++ray)
        {
            const float3 still = spiral(ray, rays);
            const float3 direction = float3(dot(gi->turn[0].xyz, still), dot(gi->turn[1].xyz, still), dot(gi->turn[2].xyz, still));
            const float weight = pow(saturate(dot(direction, facing)), 50.0);
            if (weight > 1e-5)
            {
                const float distance = min(abs(gathered[ray].w), farthest);
                seen += float2(distance, distance * distance) * weight;
                total += weight;
            }
        }
        if (total > 0.0)
        {
            const int3 at = int3(corner * int(probeDistanceTexels) + texel, layer);
            writtenDistances[at] = lerp(writtenDistances[at], seen / total, share);
        }
    }
    if (thread == 0)
    {
        cascade.probes[probe] = float4(state.xyz, lit);
    }
}

// The direction a texel of a probe keeps, with its border: that of the texel it repeats across the edge.
float3 texelDirection(int2 texel, int texels)
{
    const float inner = float(texels - 2);
    float2 folded = (float2(texel) - 0.5) / inner * 2.0 - 1.0;
    // Past an edge, the octahedron goes on mirrored along it; past a corner, along both.
    if (abs(folded.x) > 1.0)
    {
        folded = float2(sign(folded.x) * (2.0 - abs(folded.x)), -folded.y);
    }
    if (abs(folded.y) > 1.0)
    {
        folded = float2(-folded.x, sign(folded.y) * (2.0 - abs(folded.y)));
    }
    return decodeNormal(folded);
}
