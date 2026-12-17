#include "FramePreparation.hpp"

#include <devex/asset/SurfaceDetails.hpp>
#include <devex/render/Light2D.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <utility>

namespace devex::render {

void gatherLights2D(const RenderWorld& world, math::Vec2 cameraPosition, const math::Mat4& viewProjection, std::vector<GpuLight2D>& lights,
                    std::vector<float>& shadows)
{
    lights.clear();
    shadows.clear();
    // What the camera sees of the plane of the sprites: lights beyond it light nothing seen, and the shadows of directional
    // lights cover it. A camera looking along the plane keeps a wide square.
    std::pair<math::Vec2, math::Vec2> view{cameraPosition - math::Vec2{100.0f}, cameraPosition + math::Vec2{100.0f}};
    if (const std::optional<std::pair<math::Vec2, math::Vec2>> seen = visiblePlane2D(viewProjection))
    {
        view = *seen;
    }
    std::uint32_t shadowed = 0;
    const auto shadowSpan = [&shadows, &shadowed]() -> std::span<float> {
        ++shadowed;
        shadows.resize(shadows.size() + shadow2DResolution);
        return std::span(shadows).last(shadow2DResolution);
    };
    for (const RenderLight2D& light : world.lights2D)
    {
        if (lights.size() >= maxLights2D)
        {
            break;
        }
        GpuLight2D gpu{.color = math::Vec4(light.color, std::max(light.falloff, 0.01f)), .itemMask = light.itemMask};
        const bool casts = light.shadows && shadowed < maxShadowedLights2D;
        if (!light.directional)
        {
            const float radius = std::max(light.radius, 0.0f);
            if (radius <= 0.0f || light.position.x + radius < view.first.x || light.position.y + radius < view.first.y ||
                light.position.x - radius > view.second.x || light.position.y - radius > view.second.y)
            {
                continue;
            }
            gpu.kind = 0;
            gpu.position = math::Vec4(light.position, std::max(light.height, 0.0f), radius);
            gpu.shadow = math::Vec4(std::max(light.shadowSoftness, 0.0f), 0.0f, 0.0f, 0.0f);
            if (casts)
            {
                gpu.shadowOffset = static_cast<std::int32_t>(shadows.size());
                pointShadow2D(light.position, radius, world.occluders2D, light.shadowMask, shadowSpan());
            }
        }
        else
        {
            const DirectionalShadowFrame2D frame =
                directionalShadowFrame(light.direction, view.first, view.second, casts ? std::max(light.shadowDistance, 0.0f) : 0.0f);
            gpu.kind = 1;
            gpu.position = math::Vec4(frame.origin, std::clamp(light.height, 0.0f, 1.0f), frame.width);
            gpu.direction = math::Vec4(frame.direction, frame.across);
            gpu.shadow = math::Vec4(std::max(light.shadowSoftness, 0.0f), std::max(light.shadowDistance, 0.0f), frame.length, 0.0f);
            if (casts)
            {
                gpu.shadowOffset = static_cast<std::int32_t>(shadows.size());
                directionalShadow2D(frame, world.occluders2D, light.shadowMask, shadowSpan());
            }
        }
        lights.push_back(gpu);
    }
}

math::Mat4 projectionMatrix(const RenderCamera& camera, float aspectRatio, const math::Mat4& clipCorrection) noexcept
{
    if (camera.projection == Projection::Orthographic)
    {
        return clipCorrection * math::orthographicReverseZ(camera.orthographicSize, aspectRatio, camera.nearPlane, camera.farPlane);
    }
    return clipCorrection * math::perspectiveReverseZ(camera.verticalFov, aspectRatio, camera.nearPlane);
}

namespace {

// The n-th point of the Halton sequence in a base, which fills an interval without clumping.
float haltonPoint(std::uint32_t index, std::uint32_t base) noexcept
{
    float result = 0.0f;
    float fraction = 1.0f;
    while (index > 0)
    {
        fraction /= static_cast<float>(base);
        result += fraction * static_cast<float>(index % base);
        index /= base;
    }
    return result;
}

} // namespace

math::Vec2 temporalJitter(std::uint64_t frame, math::Extent2D extent) noexcept
{
    const auto sample = static_cast<std::uint32_t>(frame % 8);
    return {(haltonPoint(sample + 1, 2) - 0.5f) * 2.0f / static_cast<float>(std::max(extent.width, 1U)),
            (haltonPoint(sample + 1, 3) - 0.5f) * 2.0f / static_cast<float>(std::max(extent.height, 1U))};
}

std::optional<TerrainSelection> selectTerrain(const RenderTerrain& terrain, math::Vec3 eye, const Frustum& frustum)
{
    const std::uint32_t cells = terrain.resolution > 0 ? terrain.resolution - 1 : 0;
    const std::uint32_t blocks = cells / terrainBlockCells;
    if (blocks == 0 || !std::has_single_bit(blocks) || terrain.blockHeights.size() != std::size_t{blocks} * blocks)
    {
        return std::nullopt;
    }
    // Whether any part of a box lies within a distance of the eye.
    const auto reaches = [&eye](const math::Aabb& box, float distance) {
        const math::Vec3 nearest = math::clamp(eye, box.min, box.max);
        const math::Vec3 offset = nearest - eye;
        return math::dot(offset, offset) <= distance * distance;
    };
    const float blockSize = terrain.size / static_cast<float>(blocks);
    const auto levels = static_cast<std::uint32_t>(std::countr_zero(blocks)) + 1;
    TerrainSelection selection;
    // Three times the side of the finest blocks keeps the levels of neighbouring blocks within one of each other, with
    // their vertices slid together before they meet.
    selection.leafRange = blockSize * 3.0f;

    // The lowest and highest heights of the blocks of every level, the finest first.
    std::vector<std::vector<math::Vec2>> heights{terrain.blockHeights};
    for (std::uint32_t level = 1; level < levels; ++level)
    {
        const std::uint32_t side = blocks >> level;
        const std::vector<math::Vec2>& finer = heights.back();
        std::vector<math::Vec2> coarser(std::size_t{side} * side);
        for (std::uint32_t z = 0; z < side; ++z)
        {
            for (std::uint32_t x = 0; x < side; ++x)
            {
                math::Vec2 range{std::numeric_limits<float>::max(), std::numeric_limits<float>::lowest()};
                for (std::uint32_t child = 0; child < 4; ++child)
                {
                    const math::Vec2& part = finer[std::size_t{z * 2 + (child >> 1u)} * (side * 2) + x * 2 + (child & 1u)];
                    range = {std::min(range.x, part.x), std::max(range.y, part.y)};
                }
                coarser[std::size_t{z} * side + x] = range;
            }
        }
        heights.push_back(std::move(coarser));
    }
    const auto bounds = [&](std::uint32_t level, std::uint32_t x, std::uint32_t z) {
        const float side = blockSize * static_cast<float>(1u << level);
        const math::Vec2 range = heights[level][std::size_t{z} * (blocks >> level) + x];
        const math::Vec3 corner = terrain.origin + math::Vec3{static_cast<float>(x) * side, 0.0f, static_cast<float>(z) * side};
        return math::Aabb{.min = corner + math::Vec3{0.0f, range.x, 0.0f}, .max = corner + math::Vec3{side, range.y, side}};
    };
    // The coarsest level reaches everywhere: the whole terrain is drawn, however far.
    const auto range = [&](std::uint32_t level) {
        return level + 1 == levels ? std::numeric_limits<float>::max() : selection.leafRange * static_cast<float>(1u << level);
    };
    const auto add = [&](std::size_t group, std::uint32_t level, std::uint32_t x, std::uint32_t z) {
        const float side = blockSize * static_cast<float>(1u << level);
        selection.nodes[group].push_back({.corner = {static_cast<float>(x) * side, static_cast<float>(z) * side}, .size = side, .level = level});
    };
    // Strugar's selection: a block within the range of the level below splits into its four smaller ones, and draws
    // itself the quarters of those beyond their range. Returns false when the block lies beyond the range of its own
    // level, for its parent to draw its area.
    const auto select = [&](const auto& self, std::uint32_t level, std::uint32_t x, std::uint32_t z) -> bool {
        const math::Aabb box = bounds(level, x, z);
        if (!reaches(box, range(level)))
        {
            return false;
        }
        if (!frustum.intersects(box))
        {
            return true;
        }
        if (level == 0 || !reaches(box, range(level - 1)))
        {
            add(0, level, x, z);
            return true;
        }
        for (std::uint32_t quarter = 0; quarter < 4; ++quarter)
        {
            if (!self(self, level - 1, x * 2 + (quarter & 1u), z * 2 + (quarter >> 1u)))
            {
                add(1 + quarter, level, x, z);
            }
        }
        return true;
    };
    static_cast<void>(select(select, levels - 1, 0, 0));

    // Grass grows on the tiles around the camera that were painted with some, fewer blades on those farther away.
    if (terrain.grassDensity > 0.0f && terrain.grassHeight > 0.0f && terrain.grassDistance > 0.0f &&
        terrain.blockGrass.size() == terrain.blockHeights.size())
    {
        // Static, so that the lambda reads it without a capture, which Clang finds superfluous.
        static constexpr float tile = 4.0f;
        const float reach = terrain.grassDistance;
        const math::Vec3 local = eye - terrain.origin;
        const auto firstTile = [](float value) { return static_cast<std::int32_t>(std::floor(value / tile)); };
        const auto full = static_cast<std::uint32_t>(std::clamp(std::round(terrain.grassDensity * tile * tile), 1.0f, 4096.0f));
        for (std::int32_t z = firstTile(local.z - reach); z <= firstTile(local.z + reach); ++z)
        {
            for (std::int32_t x = firstTile(local.x - reach); x <= firstTile(local.x + reach); ++x)
            {
                const math::Vec2 corner{static_cast<float>(x) * tile, static_cast<float>(z) * tile};
                if (corner.x < 0.0f || corner.y < 0.0f || corner.x >= terrain.size || corner.y >= terrain.size)
                {
                    continue;
                }
                const math::Vec2 center = corner + math::Vec2{tile * 0.5f};
                const float distance = math::length(center - math::Vec2{local.x, local.z});
                if (distance > reach + tile * 0.71f)
                {
                    continue;
                }
                const auto blockX = std::min(static_cast<std::uint32_t>(center.x / blockSize), blocks - 1);
                const auto blockZ = std::min(static_cast<std::uint32_t>(center.y / blockSize), blocks - 1);
                const std::size_t block = std::size_t{blockZ} * blocks + blockX;
                if (terrain.blockGrass[block] == 0)
                {
                    continue;
                }
                const math::Vec2 height = terrain.blockHeights[block];
                const math::Vec3 low = terrain.origin + math::Vec3{corner.x, height.x, corner.y};
                if (!frustum.intersects({.min = low, .max = low + math::Vec3{tile, height.y - height.x + terrain.grassHeight * 1.5f, tile}}))
                {
                    continue;
                }
                const std::size_t band = distance < reach * 0.35f ? 0 : distance < reach * 0.65f ? 1 : 2;
                selection.tiles[band].push_back({.corner = corner, .size = tile});
            }
        }
        for (std::size_t band = 0; band < selection.tiles.size(); ++band)
        {
            selection.blades[band] = std::max(full >> band, 1u);
            selection.bladeWidth[band] = band == 0 ? 1.0f : band == 1 ? 1.4f : 2.0f;
        }
    }
    return selection;
}

std::optional<DecalBox> decalBox(const RenderDecal& decal) noexcept
{
    // The box from -1 to 1 along its axes: the transform of the decal, scaled to half its size.
    const math::Mat4 boxToWorld = decal.transform * math::scale(math::Mat4{1.0f}, decal.size * 0.5f);
    if (std::abs(glm::determinant(boxToWorld)) < 1e-12f)
    {
        return std::nullopt;
    }
    const auto axis = [&decal](int column) {
        const math::Vec3 direction = math::Vec3(decal.transform[column]);
        const float length = math::length(direction);
        return math::Vec4(length > 0.0f ? direction / length : direction, 0.0f);
    };
    return DecalBox{.worldToDecal = math::inverse(boxToWorld), .axisX = axis(0), .axisY = axis(1), .axisZ = axis(2)};
}

ViewMatrices prepareView(const RenderCamera& camera, math::Extent2D extent, math::Vec2 jitter, const math::Mat4& clipCorrection)
{
    const float aspectRatio = static_cast<float>(extent.width) / static_cast<float>(std::max(extent.height, 1U));
    const math::Mat4 projection = projectionMatrix(camera, aspectRatio, clipCorrection);
    // Shift clip XY by a fraction of clip W so the offset on the screen does not depend on depth, for both projections.
    // Changing the Z column directly only works for a perspective: in an orthographic view it multiplies the jitter by the
    // distance from the camera.
    const math::Mat4 jittered = math::translate(math::Mat4{1.0f}, math::Vec3{-jitter.x, -jitter.y, 0.0f}) * projection;
    ViewMatrices view;
    view.viewProjection = jittered * camera.view;
    view.unjitteredViewProjection = projection * camera.view;
    view.inverseViewProjection = math::inverse(view.unjitteredViewProjection);
    math::Mat4 rotationOnly = camera.view;
    rotationOnly[3] = math::Vec4{0.0f, 0.0f, 0.0f, 1.0f};
    RenderCamera skyCamera = camera;
    skyCamera.projection = Projection::Perspective;
    skyCamera.verticalFov = camera.projection == Projection::Orthographic ? math::radians(60.0f) : camera.verticalFov;
    view.skyViewProjection = projectionMatrix(skyCamera, aspectRatio, clipCorrection) * rotationOnly;
    view.cameraPosition = math::Vec3(math::inverse(camera.view)[3]);
    return view;
}

std::uint32_t instanceParametersOf(const RenderWorld& world, std::uint32_t first) noexcept
{
    return first < world.instanceParameters.size() ? first : noInstanceParameters;
}

PackedAtmosphere packAtmosphere(const RenderWorld& world, float cameraHeight)
{
    const RenderAtmosphere& air = world.atmosphere;
    const RenderFog& fog = world.fog;
    PackedAtmosphere packed;
    GpuAtmosphere& gpu = packed.gpu;
    gpu.bottomRadius = std::max(air.planetRadius, 1.0f);
    gpu.topRadius = gpu.bottomRadius + std::max(air.height, 1.0f);
    gpu.rayleighHeight = air.rayleighHeight;
    gpu.mieHeight = air.mieHeight;
    gpu.rayleighScattering = air.rayleighScattering;
    gpu.mieScattering = air.mieScattering;
    gpu.ozoneAbsorption = air.ozoneAbsorption;
    gpu.mieAbsorption = air.mieAbsorption;
    gpu.groundAlbedo = air.groundAlbedo;
    gpu.mieAnisotropy = std::clamp(air.mieAnisotropy, -0.99f, 0.99f);
    // The camera stands in the air, a meter above the ground at least; the ground of the scene is the planet's.
    packed.altitude = std::clamp(cameraHeight * 0.001f, 0.001f, gpu.topRadius - gpu.bottomRadius - 0.01f);
    gpu.cameraRadius = gpu.bottomRadius + packed.altitude;
    const float sunLength = math::length(world.sun.direction);
    gpu.sunDirection = sunLength > 0.0f ? -world.sun.direction / sunLength : math::Vec3{0.0f, 1.0f, 0.0f};
    gpu.sunIlluminance = world.sun.illuminance * air.intensity;
    gpu.sunCosRadius = std::cos(std::clamp(air.sunDiskSize, 0.0f, 0.5f) * 0.5f);
    gpu.sunDiskIntensity = air.sunDiskIntensity;
    gpu.aerialScale = std::max(air.aerialPerspective, 0.0f);
    gpu.aerialDistance = 32.0f;
    gpu.fogColor = fog.color;
    gpu.fogDensity = fog.enabled ? std::max(fog.density, 0.0f) : 0.0f;
    gpu.fogHeight = fog.height;
    gpu.fogFalloff = std::max(fog.falloff, 0.01f);
    gpu.fogStart = std::max(fog.startDistance, 0.0f);
    gpu.fogMaxOpacity = std::clamp(fog.maxOpacity, 0.0f, 1.0f);
    gpu.fogSunScattering = std::max(fog.sunScattering, 0.0f);
    gpu.fogSunAnisotropy = std::clamp(fog.sunAnisotropy, -0.99f, 0.99f);
    gpu.fogSkyBlend = std::clamp(fog.skyBlend, 0.0f, 1.0f);
    return packed;
}

float shadowSoftness(const RenderSun& sun) noexcept
{
    return std::tan(std::clamp(sun.angularSize, 0.0f, math::radians(60.0f)) * 0.5f);
}

bool isUnshadedBlend(const MaterialDesc& material) noexcept
{
    return material.alphaMode == asset::AlphaMode::Blend && (material.features & asset::surface::unshaded) != 0;
}

void packLights(const RenderWorld& world, std::vector<GpuLight>& lights)
{
    lights.clear();
    for (const RenderLight& light : world.lights)
    {
        GpuLight gpuLight{
            .position = light.position,
            .range = std::max(light.range, 1e-3f),
            .direction = math::length(light.direction) > 0.0f ? math::normalize(light.direction) : math::Vec3{0.0f, 0.0f, -1.0f},
            .intensity = light.intensity,
            .size = std::max(light.size, 0.0f),
        };
        if (light.type == LightType::Spot)
        {
            const float cosOuter = std::cos(std::max(light.outerAngle, 1e-3f));
            const float cosInner = std::cos(std::clamp(light.innerAngle, 0.0f, light.outerAngle));
            gpuLight.spotScale = 1.0f / std::max(cosInner - cosOuter, 1e-4f);
            gpuLight.spotOffset = -cosOuter * gpuLight.spotScale;
        }
        lights.push_back(gpuLight);
    }
}

void packParticles(const RenderWorld& world, math::Vec3 camera, std::vector<GpuParticle>& packed, std::vector<GpuTrailPoint>& points)
{
    const std::vector<RenderParticle>& particles = world.particles;
    packed.resize(particles.size());
    std::vector<std::pair<float, std::uint32_t>> order;
    const auto convert = [](const RenderParticle& particle) {
        return GpuParticle{
            .position = particle.position,
            .size = particle.size,
            .color = particle.color,
            .stretch = particle.stretch,
            .rotation = particle.rotation,
            .frame = particle.frame,
        };
    };
    for (const ParticleDraw& draw : world.particleDraws)
    {
        if (draw.ribbons || draw.first >= particles.size())
        {
            continue;
        }
        const std::uint32_t end = std::min<std::uint32_t>(draw.first + draw.count, static_cast<std::uint32_t>(particles.size()));
        if (draw.blend == ParticleBlend::Additive)
        {
            for (std::uint32_t index = draw.first; index < end; ++index)
            {
                packed[index] = convert(particles[index]);
            }
            continue;
        }
        order.clear();
        for (std::uint32_t index = draw.first; index < end; ++index)
        {
            const math::Vec3 toCamera = particles[index].position - camera;
            order.emplace_back(math::dot(toCamera, toCamera), index);
        }
        std::ranges::sort(order, std::greater{}, &std::pair<float, std::uint32_t>::first);
        std::uint32_t slot = draw.first;
        for (const auto& [distance, index] : order)
        {
            static_cast<void>(distance);
            packed[slot++] = convert(particles[index]);
        }
    }

    points.resize(world.trailPoints.size());
    for (std::size_t index = 0; index < world.trailPoints.size(); ++index)
    {
        const RenderTrailPoint& point = world.trailPoints[index];
        points[index] = GpuTrailPoint{
            .position = point.position,
            .width = point.width,
            .color = point.color,
            .direction = point.direction,
            .u = point.u,
        };
    }
}

void packUi(const RenderWorld& world, bool tools, PackedUi& packed)
{
    packed.vertices.clear();
    packed.indices.clear();
    packed.surfaceStarts.clear();
    const auto vertexOf = [](const UiVertex& vertex) { return GpuUiVertex{.position = vertex.position, .uv = vertex.uv, .color = vertex.color}; };
    for (const UiVertex& vertex : world.uiVertices)
    {
        packed.vertices.push_back(vertexOf(vertex));
    }
    packed.indices.assign(world.uiIndices.begin(), world.uiIndices.end());
    const auto append = [&](std::span<const UiVertex> layerVertices, std::span<const std::uint32_t> layerIndices) {
        const auto vertexBase = static_cast<std::uint32_t>(packed.vertices.size());
        const auto first = static_cast<std::uint32_t>(packed.indices.size());
        for (const UiVertex& vertex : layerVertices)
        {
            packed.vertices.push_back(vertexOf(vertex));
        }
        for (const std::uint32_t index : layerIndices)
        {
            packed.indices.push_back(vertexBase + index);
        }
        return first;
    };
    // The surfaces and the layer of the tools are drawn only with the tools.
    if (tools)
    {
        for (const UiSurface& surface : world.uiSurfaces)
        {
            packed.surfaceStarts.push_back(append(surface.vertices, surface.indices));
        }
    }
    packed.toolsStart = tools ? append(world.toolsVertices, world.toolsIndices) : static_cast<std::uint32_t>(packed.indices.size());
}

namespace {

[[nodiscard]] math::Aabb boxOf(const math::Mat4& transform, math::Vec2 low, math::Vec2 high)
{
    math::Aabb bounds;
    for (const float x : {low.x, high.x})
    {
        for (const float y : {low.y, high.y})
        {
            bounds.add(math::Vec3(transform * math::Vec4(x, y, 0.0f, 1.0f)));
        }
    }
    return bounds;
}

// How a sprite blends: its flags, and the equation of its pipeline.
struct BlendChoice
{
    std::uint32_t flags = 0;
    SpriteEquation equation = SpriteEquation::Cover;
    bool premultiplied = false;
};

// Its own way comes first; a sprite that blends by its alpha follows its shader.
[[nodiscard]] BlendChoice blendOf(SpriteBlend own, ShaderHandle shader, const SpriteResources& resources)
{
    SpriteBlend blend = own;
    if (own == SpriteBlend::Alpha && shader.isValid() && resources.shaderBlend)
    {
        switch (resources.shaderBlend(shader))
        {
        case asset::ShaderBlend::Mix:
            break;
        case asset::ShaderBlend::Add:
            blend = SpriteBlend::Additive;
            break;
        case asset::ShaderBlend::Subtract:
            blend = SpriteBlend::Subtract;
            break;
        case asset::ShaderBlend::Multiply:
            blend = SpriteBlend::Multiply;
            break;
        case asset::ShaderBlend::Premultiplied:
            blend = SpriteBlend::Premultiplied;
            break;
        }
    }
    switch (blend)
    {
    case SpriteBlend::Alpha:
        break;
    case SpriteBlend::Additive:
        return {.flags = spriteAdditive};
    case SpriteBlend::Subtract:
        return {.equation = SpriteEquation::Subtract};
    case SpriteBlend::Multiply:
        // A shadow stays as dark by night, and under a light.
        return {.flags = spriteUnshaded, .equation = SpriteEquation::Multiply};
    case SpriteBlend::Premultiplied:
        return {.flags = spritePremultiplied, .premultiplied = true};
    }
    return {};
}

// A colour of a shape in four bytes, its light as its square root, which keeps dark ones apart.
[[nodiscard]] std::uint32_t packCorner(math::Vec4 color, bool premultiplied) noexcept
{
    const float alpha = std::clamp(color.a, 0.0f, 1.0f);
    const auto byte = [](float value) { return static_cast<std::uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f)); };
    const auto light = [&](float value) { return byte(std::sqrt(std::max(premultiplied ? value * alpha : value, 0.0f))); };
    return light(color.r) | (light(color.g) << 8) | (light(color.b) << 16) | (byte(alpha) << 24);
}

// The place of something among the sprites: its own, or that of its group and its block under a Y sort.
[[nodiscard]] SpriteBatch placeOf(std::int32_t layer, std::int32_t order, const RenderYSort& ySort, float distance, const SpriteResources& resources)
{
    if (ySort.group == 0)
    {
        return {.layer = layer, .order = order, .distance = distance};
    }
    return {.layer = layer,
            .order = ySort.order,
            .distance = resources.sortDistance(ySort.center),
            .group = ySort.group,
            .y = ySort.y,
            .block = ySort.block,
            .blockOrder = order,
            .blockDistance = distance};
}

[[nodiscard]] bool drawnBefore(const SpriteBatch& a, const SpriteBatch& b) noexcept
{
    if (a.layer != b.layer)
    {
        return a.layer < b.layer;
    }
    if (a.order != b.order)
    {
        return a.order < b.order;
    }
    if (a.distance != b.distance)
    {
        return a.distance > b.distance;
    }
    if (a.group != b.group)
    {
        return a.group < b.group;
    }
    if (a.y != b.y)
    {
        return a.y > b.y;
    }
    if (a.block != b.block)
    {
        return a.block < b.block;
    }
    if (a.blockOrder != b.blockOrder)
    {
        return a.blockOrder < b.blockOrder;
    }
    return a.blockDistance > b.blockDistance;
}

} // namespace

std::shared_ptr<const RenderTileBlock> makeTileBlock(std::vector<RenderTile> tiles)
{
    auto block = std::make_shared<RenderTileBlock>();
    block->tiles = std::move(tiles);
    if (!block->tiles.empty())
    {
        block->low = math::Vec2{std::numeric_limits<float>::max()};
        block->high = math::Vec2{std::numeric_limits<float>::lowest()};
    }
    for (const RenderTile& tile : block->tiles)
    {
        block->low = math::min(block->low, tile.center - tile.size * 0.5f);
        block->high = math::max(block->high, tile.center + tile.size * 0.5f);
    }
    return block;
}

std::shared_ptr<const RenderTiles> makeTiles(std::vector<std::shared_ptr<const RenderTileBlock>> blocks, bool overlap)
{
    auto tiles = std::make_shared<RenderTiles>();
    std::erase_if(blocks, [](const std::shared_ptr<const RenderTileBlock>& block) { return block == nullptr || block->tiles.empty(); });
    tiles->blocks = std::move(blocks);
    tiles->overlap = overlap;
    if (!tiles->blocks.empty())
    {
        tiles->low = tiles->blocks.front()->low;
        tiles->high = tiles->blocks.front()->high;
    }
    for (const std::shared_ptr<const RenderTileBlock>& block : tiles->blocks)
    {
        tiles->low = math::min(tiles->low, block->low);
        tiles->high = math::max(tiles->high, block->high);
    }
    return tiles;
}

void gatherSprites(const RenderWorld& world, const Frustum& camera, const SpriteResources& resources, SpriteFrame& frame)
{
    frame.batches.clear();
    frame.sprites.clear();
    frame.outlined.clear();
    frame.shaders.clear();
    frame.equations.clear();
    frame.tiles.clear();
    for (std::uint32_t index = 0; index < world.sprites.size(); ++index)
    {
        const RenderSprite& sprite = world.sprites[index];
        // The box of the four corners, flipped or not: the flip mirrors around the pivot.
        const math::Vec2 low = -sprite.pivot * sprite.size;
        const math::Vec2 high = (math::Vec2{1.0f} - sprite.pivot) * sprite.size;
        const math::Vec2 extent = math::max(math::abs(low), math::abs(high));
        if (!camera.intersects(boxOf(sprite.transform, -extent, extent)))
        {
            continue;
        }
        const math::Vec2 middle = (low + high) * 0.5f;
        const math::Vec3 center = math::Vec3(sprite.transform * math::Vec4(middle, 0.0f, 1.0f));
        SpriteBatch batch = placeOf(sprite.layer, sprite.order, sprite.ySort, resources.sortDistance(center), resources);
        batch.source = index;
        frame.batches.push_back(batch);
    }
    // A tilemap sorts as a whole, from the middle of its tiles, or row by row under a Y sort.
    for (std::uint32_t index = 0; index < world.tilemaps.size(); ++index)
    {
        const RenderTilemap& tilemap = world.tilemaps[index];
        if (tilemap.tiles == nullptr || !camera.intersects(boxOf(tilemap.transform, tilemap.tiles->low, tilemap.tiles->high)))
        {
            continue;
        }
        // Its blocks the camera sees, then their tiles.
        const auto first = static_cast<std::uint32_t>(frame.tiles.size());
        for (const std::shared_ptr<const RenderTileBlock>& block : tilemap.tiles->blocks)
        {
            if (!camera.intersects(boxOf(tilemap.transform, block->low, block->high)))
            {
                continue;
            }
            for (const RenderTile& tile : block->tiles)
            {
                if (camera.intersects(boxOf(tilemap.transform, tile.center - tile.size * 0.5f, tile.center + tile.size * 0.5f)))
                {
                    frame.tiles.push_back(&tile);
                }
            }
        }
        const auto end = static_cast<std::uint32_t>(frame.tiles.size());
        if (first == end)
        {
            continue;
        }
        const bool rows = tilemap.ySort.group != 0 && tilemap.sortRows;
        if (rows || tilemap.tiles->overlap)
        {
            // The highest first: those lower on the screen stand in front of them.
            std::stable_sort(frame.tiles.begin() + first, frame.tiles.end(),
                             [](const RenderTile* a, const RenderTile* b) { return a->ground > b->ground; });
        }
        const math::Vec3 center =
            math::Vec3(tilemap.transform * math::Vec4((tilemap.tiles->low + tilemap.tiles->high) * 0.5f, 0.0f, 1.0f));
        SpriteBatch batch = placeOf(tilemap.layer, tilemap.order, tilemap.ySort, resources.sortDistance(center), resources);
        batch.kind = SpriteSource::Tilemap;
        batch.source = index;
        batch.firstTile = first;
        batch.tileCount = end - first;
        if (!rows)
        {
            frame.batches.push_back(batch);
            continue;
        }
        for (std::uint32_t at = first; at < end;)
        {
            const float ground = frame.tiles[at]->ground;
            std::uint32_t next = at + 1;
            while (next < end && frame.tiles[next]->ground == ground)
            {
                ++next;
            }
            batch.kind = SpriteSource::TileRow;
            batch.y = (tilemap.transform * math::Vec4(0.0f, ground, 0.0f, 1.0f)).y;
            batch.firstTile = at;
            batch.tileCount = next - at;
            frame.batches.push_back(batch);
            at = next;
        }
    }
    for (std::uint32_t index = 0; index < world.shapes.size(); ++index)
    {
        const RenderShape& shape = world.shapes[index];
        if (shape.patchCount == 0 || std::size_t{shape.firstPatch} + shape.patchCount > world.shapePatches.size() ||
            !camera.intersects(boxOf(shape.transform, shape.low, shape.high)))
        {
            continue;
        }
        const math::Vec3 center = math::Vec3(shape.transform * math::Vec4((shape.low + shape.high) * 0.5f, 0.0f, 1.0f));
        SpriteBatch batch = placeOf(shape.layer, shape.order, shape.ySort, resources.sortDistance(center), resources);
        batch.kind = SpriteSource::Shape;
        batch.source = index;
        frame.batches.push_back(batch);
    }
    std::ranges::stable_sort(frame.batches, drawnBefore);

    const auto add = [&frame](const GpuSprite& sprite, bool waits, bool outlined, ShaderHandle shader, SpriteEquation equation) {
        GpuSprite& gpu = frame.sprites.emplace_back(sprite);
        // What waits for its texture shows nothing rather than a plain shape.
        if (waits)
        {
            gpu.color = math::Vec4{0.0f};
        }
        frame.outlined.push_back(outlined ? 1 : 0);
        frame.shaders.push_back(shader);
        frame.equations.push_back(equation);
    };
    const auto colorOf = [](math::Vec4 color, const BlendChoice& blend) {
        return blend.premultiplied ? math::Vec4(math::Vec3(color) * color.a, color.a) : color;
    };
    for (SpriteBatch& batch : frame.batches)
    {
        batch.first = static_cast<std::uint32_t>(frame.sprites.size());
        switch (batch.kind)
        {
        case SpriteSource::Sprite:
        {
            const RenderSprite& sprite = world.sprites[batch.source];
            const ShaderHandle shader = resources.canvasShader(sprite.material);
            const BlendChoice blend = blendOf(sprite.blend, shader, resources);
            std::uint32_t flags = static_cast<std::uint32_t>(sprite.mode) & 3U;
            flags |= (sprite.flipX ? spriteFlipX : 0U) | (sprite.flipY ? spriteFlipY : 0U);
            flags |= blend.flags | (sprite.lit && blend.equation != SpriteEquation::Multiply ? spriteLit : 0U);
            flags |= sprite.unshaded ? spriteUnshaded : 0U;
            const std::uint32_t texture = resources.textureSlot(sprite.texture);
            add(
                GpuSprite{
                    .world = sprite.transform,
                    .uvRect = sprite.uvRect,
                    .color = colorOf(sprite.color, blend),
                    .border = sprite.border,
                    .size = sprite.size,
                    .pivot = sprite.pivot,
                    .naturalSize = sprite.naturalSize,
                    .texture = texture,
                    .flags = flags,
                    .objectId = sprite.objectId,
                    .lightMask = sprite.lightMask,
                    .normalTexture = resources.textureSlot(sprite.normalTexture),
                    .material = resources.materialIndex(sprite.material),
                    .instanceParameters = instanceParametersOf(world, sprite.instanceParameters),
                },
                sprite.texture.isValid() && texture == noParticleTexture, sprite.outlined, shader, blend.equation);
            break;
        }
        case SpriteSource::Tilemap:
        case SpriteSource::TileRow:
        {
            // The tiles the camera sees.
            const RenderTilemap& tilemap = world.tilemaps[batch.source];
            const ShaderHandle shader = resources.canvasShader(tilemap.material);
            const BlendChoice blend = blendOf(tilemap.blend, shader, resources);
            const std::uint32_t flags = blend.flags | (tilemap.lit && blend.equation != SpriteEquation::Multiply ? spriteLit : 0U) |
                                        (tilemap.unshaded ? spriteUnshaded : 0U);
            const std::uint32_t material = resources.materialIndex(tilemap.material);
            const std::uint32_t parameters = instanceParametersOf(world, tilemap.instanceParameters);
            for (std::uint32_t at = batch.firstTile; at < batch.firstTile + batch.tileCount; ++at)
            {
                const RenderTile& tile = *frame.tiles[at];
                const std::uint32_t texture = resources.textureSlot(tile.texture);
                // One swapped across its diagonal is drawn upright, in a plane whose axes are swapped.
                math::Vec2 size = tile.size;
                math::Mat4 place = math::translate(math::Mat4{1.0f}, math::Vec3(tile.center - tile.size * 0.5f, 0.0f));
                if (tile.transposed)
                {
                    std::swap(size.x, size.y);
                    std::swap(place[0], place[1]);
                }
                add(
                    GpuSprite{
                        .world = tilemap.transform * place,
                        .uvRect = tile.uvRect,
                        .color = colorOf(tilemap.color, blend),
                        .size = size,
                        .pivot = math::Vec2{0.0f},
                        .naturalSize = size,
                        .texture = texture,
                        .flags = flags,
                        .objectId = tilemap.objectId,
                        .lightMask = tilemap.lightMask,
                        .normalTexture = resources.textureSlot(tile.normalTexture),
                        .material = material,
                        .instanceParameters = parameters,
                    },
                    tile.texture.isValid() && texture == noParticleTexture, tilemap.outlined, shader, blend.equation);
            }
            break;
        }
        case SpriteSource::Shape:
        {
            const RenderShape& shape = world.shapes[batch.source];
            const ShaderHandle shader = resources.canvasShader(shape.material);
            const BlendChoice blend = blendOf(shape.blend, shader, resources);
            const std::uint32_t flags = spriteShape | blend.flags | (shape.lit && blend.equation != SpriteEquation::Multiply ? spriteLit : 0U) |
                                        (shape.unshaded ? spriteUnshaded : 0U) | (shape.clampAcross ? spriteClampAcross : 0U);
            const std::uint32_t texture = resources.textureSlot(shape.texture);
            const std::uint32_t material = resources.materialIndex(shape.material);
            const std::uint32_t parameters = instanceParametersOf(world, shape.instanceParameters);
            for (std::uint32_t index = shape.firstPatch; index < shape.firstPatch + shape.patchCount; ++index)
            {
                const RenderShapePatch& patch = world.shapePatches[index];
                add(
                    GpuSprite{
                        .world = shape.transform,
                        .uvRect = math::Vec4(patch.uvs[0], patch.uvs[1]),
                        .color = colorOf(shape.color, blend),
                        .border = math::Vec4(patch.points[0], patch.points[1]),
                        .size = patch.points[3],
                        .pivot = patch.points[2],
                        .naturalSize = patch.uvs[2],
                        .texture = texture,
                        .flags = flags | (static_cast<std::uint32_t>(patch.fadedEdges & 31U) << spriteFadedEdgesShift),
                        .objectId = shape.objectId,
                        .lightMask = shape.lightMask,
                        .normalTexture = noParticleTexture,
                        .material = material,
                        .instanceParameters = parameters,
                        .cornerColors = {packCorner(patch.colors[0], blend.premultiplied), packCorner(patch.colors[1], blend.premultiplied),
                                         packCorner(patch.colors[2], blend.premultiplied)},
                    },
                    shape.texture.isValid() && texture == noParticleTexture, shape.outlined, shader, blend.equation);
            }
            break;
        }
        }
        batch.count = static_cast<std::uint32_t>(frame.sprites.size()) - batch.first;
    }
}

} // namespace devex::render
