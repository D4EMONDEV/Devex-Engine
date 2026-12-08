#include <devex/asset/AssetId.hpp>
#include <devex/runtime/SceneExtraction.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/Light2DComponents.hpp>
#include <devex/scene/TilemapComponents.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <array>
#include <numbers>
#include <utility>
#include <vector>

using Catch::Matchers::WithinAbs;
using devex::math::Vec3;
using devex::scene::Entity;
using devex::scene::Scene;
using devex::scene::Transform;

TEST_CASE("Pixel art snaps to whole pixels of the screen through an orthographic camera", "[runtime][extraction]")
{
    devex::render::RenderWorld world;
    // 180 pixels high for 5.625 meters on each side of the middle: 16 pixels a meter.
    world.camera.projection = devex::render::Projection::Orthographic;
    world.camera.orthographicSize = 5.625f;
    world.camera.view = devex::math::inverse(devex::math::translate(devex::math::Mat4{1.0f}, Vec3{1.03f, 2.0f, 10.0f}));
    devex::render::RenderSprite sprite;
    sprite.transform = devex::math::translate(devex::math::Mat4{1.0f}, Vec3{0.53f, -0.47f, 0.0f});
    world.sprites.push_back(sprite);
    devex::render::RenderTilemap tilemap;
    tilemap.transform = devex::math::translate(devex::math::Mat4{1.0f}, Vec3{0.01f, 0.0f, 0.0f});
    world.tilemaps.push_back(tilemap);

    devex::runtime::snapToPixels(world, 180.0f);
    const devex::math::Mat4 camera = devex::math::inverse(world.camera.view);
    CHECK_THAT(camera[3].x, WithinAbs(1.0, 1e-5));
    CHECK_THAT(camera[3].y, WithinAbs(2.0, 1e-5));
    // The depth is not a pixel of the screen.
    CHECK_THAT(camera[3].z, WithinAbs(10.0, 1e-5));
    CHECK_THAT(world.sprites[0].transform[3].x, WithinAbs(0.5, 1e-5));
    CHECK_THAT(world.sprites[0].transform[3].y, WithinAbs(-0.5, 1e-5));
    CHECK_THAT(world.tilemaps[0].transform[3].x, WithinAbs(0.0, 1e-5));

    // In perspective, nothing moves.
    world.camera.projection = devex::render::Projection::Perspective;
    world.sprites[0].transform[3].x = 0.53f;
    devex::runtime::snapToPixels(world, 180.0f);
    CHECK_THAT(world.sprites[0].transform[3].x, WithinAbs(0.53, 1e-5));
}

TEST_CASE("Compatibility leaves out what does not run everywhere", "[runtime][extraction]")
{
    devex::render::RenderWorld world;
    world.camera.ambientOcclusion = 1.0f;
    world.camera.screenReflections = 0.5f;
    world.camera.bloom = 0.2f;
    world.views.push_back({});
    world.views.back().camera.ambientOcclusion = 1.0f;
    world.views.back().camera.screenReflections = 1.0f;
    world.postVolumes.push_back({});
    world.postVolumes.back().settings.ambientOcclusion = 1.0f;
    world.postVolumes.back().settings.screenReflections = 1.0f;
    world.volumetricFog.enabled = true;

    world.limitToCompatibility();
    CHECK(world.camera.ambientOcclusion == 0.0f);
    CHECK(world.camera.screenReflections == 0.0f);
    CHECK(world.views.back().camera.ambientOcclusion == 0.0f);
    CHECK(world.views.back().camera.screenReflections == 0.0f);
    CHECK(world.postVolumes.back().settings.ambientOcclusion == 0.0f);
    CHECK(world.postVolumes.back().settings.screenReflections == 0.0f);
    CHECK_FALSE(world.volumetricFog.enabled);
    // What runs everywhere stays.
    CHECK(world.camera.bloom == 0.2f);
}

TEST_CASE("A platform turns off the effects it is told to, and keeps the others", "[runtime][extraction]")
{
    devex::render::RenderWorld world;
    world.camera.bloom = 0.2f;
    world.camera.grain = 0.3f;
    world.camera.ambientOcclusion = 1.0f;
    world.postVolumes.push_back({});
    world.postVolumes.back().settings.bloom = 0.5f;
    world.lights.push_back({.castShadows = true});
    world.volumetricFog.enabled = true;

    world.limit({.temporalAntialiasing = false, .bloom = false, .lensEffects = false, .lightShadows = false});
    CHECK(world.camera.antialiasing == devex::render::Antialiasing::None);
    CHECK(world.camera.bloom == 0.0f);
    CHECK(world.camera.grain == 0.0f);
    CHECK(world.postVolumes.back().settings.bloom == 0.0f);
    CHECK_FALSE(world.lights.back().castShadows);
    CHECK(world.camera.ambientOcclusion == 1.0f);
    CHECK(world.volumetricFog.enabled);
}

TEST_CASE("Extraction copies the camera, the lights and the loaded meshes", "[runtime][extraction]")
{
    Scene scene;
    devex::runtime::AssetManager assets(nullptr, nullptr);
    const devex::render::MeshHandle cubeHandle{4, 1};
    assets.registerMesh(devex::asset::builtin::cubeMesh, cubeHandle);
    // Two submeshes, drawn as two instances.
    const devex::render::MeshHandle pairHandle{5, 1};
    const devex::asset::AssetId pairMesh = devex::asset::AssetId::generate();
    assets.registerMesh(pairMesh, pairHandle, {devex::asset::AssetId{}, devex::asset::AssetId{}});

    const Entity camera = scene.createEntity("Camera");
    scene.add<Transform>(camera, Transform{.position = {0.0f, 2.0f, 5.0f}});
    scene.add<devex::scene::Camera>(camera, devex::scene::Camera{
                                                .verticalFov = 1.0f,
                                                .autoExposure = false,
                                                .ev100 = 9.0f,
                                                .tonemapper = devex::scene::Tonemapper::Aces,
                                            });

    const Entity sun = scene.createEntity("Sun");
    scene.add<Transform>(sun, Transform{.rotation = devex::math::angleAxis(
                                            devex::math::radians(-90.0f), Vec3{1.0f, 0.0f, 0.0f})});
    scene.add<devex::scene::DirectionalLight>(
        sun, devex::scene::DirectionalLight{.color = {1.0f, 0.5f, 1.0f}, .illuminance = 1000.0f, .castShadows = false});

    // 4 pi lumens emit one candela in every direction.
    const Entity lamp = scene.createEntity("Lamp");
    scene.add<Transform>(lamp, Transform{.position = {1.0f, 2.0f, 3.0f}});
    scene.add<devex::scene::PointLight>(
        lamp, devex::scene::PointLight{.intensity = 4.0f * std::numbers::pi_v<float>, .range = 6.0f});
    const Entity spot = scene.createEntity("Spot");
    scene.add<Transform>(spot);
    scene.add<devex::scene::SpotLight>(spot, devex::scene::SpotLight{.innerAngle = 0.1f, .outerAngle = 0.2f});

    // The sky texture is not loaded: the environment keeps a uniform sky.
    const Entity sky = scene.createEntity("Sky");
    scene.add<devex::scene::Environment>(sky, devex::scene::Environment{
                                                  .sky = devex::asset::AssetId::generate(),
                                                  .intensity = 500.0f,
                                                  .rotation = 1.0f,
                                              });

    const Entity cube = scene.createEntity("Cube");
    scene.add<Transform>(cube, Transform{.position = {3.0f, 0.0f, 0.0f}});
    scene.add<devex::scene::MeshRenderer>(cube, devex::asset::builtin::cubeMesh);

    const Entity pair = scene.createEntity("Pair");
    scene.add<Transform>(pair);
    scene.add<devex::scene::MeshRenderer>(pair, pairMesh);

    // A mesh that is not loaded is not drawn.
    const Entity missing = scene.createEntity("Missing");
    scene.add<Transform>(missing);
    scene.add<devex::scene::MeshRenderer>(missing, devex::asset::AssetId::generate());

    scene.updateTransforms();
    devex::render::RenderWorld world;
    devex::runtime::extractScene(scene, assets, world);

    CHECK(world.camera.verticalFov == 1.0f);
    CHECK_THAT(world.camera.view[3].y, WithinAbs(-2.0, 1e-5));
    CHECK_THAT(world.camera.view[3].z, WithinAbs(-5.0, 1e-5));
    CHECK_FALSE(world.camera.autoExposure);
    CHECK(world.camera.ev100 == 9.0f);
    CHECK(world.camera.tonemapper == devex::render::Tonemapper::Aces);

    // The sun is pitched down by 90 degrees, so its -Z axis points to -Y. The default
    // temperature of 6500 K is white.
    CHECK_THAT(world.sun.direction.y, WithinAbs(-1.0, 1e-5));
    CHECK_THAT(world.sun.illuminance.g, WithinAbs(500.0, 0.5));
    CHECK_FALSE(world.sun.castShadows);

    REQUIRE(world.lights.size() == 2);
    CHECK(world.lights[0].type == devex::render::LightType::Point);
    CHECK(world.lights[0].position == Vec3{1.0f, 2.0f, 3.0f});
    CHECK_THAT(world.lights[0].intensity.r, WithinAbs(1.0, 1e-3));
    CHECK(world.lights[0].range == 6.0f);
    CHECK(world.lights[1].type == devex::render::LightType::Spot);
    CHECK_THAT(world.lights[1].direction.z, WithinAbs(-1.0, 1e-5));
    CHECK(world.lights[1].outerAngle == 0.2f);

    CHECK_FALSE(world.environment.sky.isValid());
    CHECK(world.environment.intensity == 500.0f);
    CHECK(world.environment.rotation == 1.0f);

    REQUIRE(world.meshes.size() == 3);
    CHECK(world.meshes[0].mesh == cubeHandle);
    CHECK(world.meshes[0].submesh == 0);
    CHECK_FALSE(world.meshes[0].material.isValid());
    CHECK(world.meshes[0].transform[3].x == 3.0f);
    CHECK(world.meshes[1].mesh == pairHandle);
    CHECK(world.meshes[2].submesh == 1);
}

TEST_CASE("Extraction copies the atmosphere and the fog, and tells the sun to follow the air", "[runtime][extraction][atmosphere]")
{
    devex::runtime::AssetManager assets(nullptr, nullptr);
    Scene scene;
    devex::render::RenderWorld world;
    devex::runtime::extractScene(scene, assets, world);
    CHECK_FALSE(world.atmosphere.enabled);
    CHECK_FALSE(world.fog.enabled);

    const Entity sky = scene.createEntity("Sky");
    scene.add<devex::scene::Atmosphere>(sky, devex::scene::Atmosphere{.mieAnisotropy = 0.7f, .aerialPerspective = 3.0f});
    scene.add<devex::scene::Fog>(sky, devex::scene::Fog{.density = 0.02f, .height = 5.0f, .skyBlend = 0.25f});
    const Entity sun = scene.createEntity("Sun");
    scene.add<Transform>(sun);
    scene.add<devex::scene::DirectionalLight>(sun, devex::scene::DirectionalLight{.followAtmosphere = false});
    scene.updateTransforms();
    world = devex::render::RenderWorld{};
    devex::runtime::extractScene(scene, assets, world);

    CHECK(world.atmosphere.enabled);
    CHECK(world.atmosphere.planetRadius == 6360.0f);
    CHECK(world.atmosphere.mieAnisotropy == 0.7f);
    CHECK(world.atmosphere.aerialPerspective == 3.0f);
    CHECK(world.fog.enabled);
    CHECK(world.fog.density == 0.02f);
    CHECK(world.fog.height == 5.0f);
    CHECK(world.fog.skyBlend == 0.25f);
    CHECK_FALSE(world.sun.followAtmosphere);
}

TEST_CASE("Extraction copies the decals with their box and their fades", "[runtime][extraction][decal]")
{
    devex::runtime::AssetManager assets(nullptr, nullptr);
    Scene scene;
    const Entity near = scene.createEntity("Near");
    scene.add<Transform>(near, Transform{.position = {1.0f, 2.0f, 3.0f}});
    scene.add<devex::scene::Decal>(near, devex::scene::Decal{.size = {4.0f, 1.0f, 2.0f}, .modulate = {1.0f, 0.5f, 0.5f, 0.75f},
                                                             .albedoMix = 0.5f, .normalFade = 0.4f, .upperFade = 0.0f});
    const Entity far = scene.createEntity("Far");
    scene.add<Transform>(far);
    scene.add<devex::scene::Decal>(far, devex::scene::Decal{.distanceFade = true, .distanceFadeBegin = 20.0f,
                                                            .distanceFadeLength = 5.0f});
    scene.updateTransforms();
    devex::render::RenderWorld world;
    devex::runtime::extractScene(scene, assets, world);

    REQUIRE(world.decals.size() == 2);
    // In the order of the components, which is not the order the entities were made in.
    const bool nearFirst = world.decals[0].transform[3].x == 1.0f;
    const devex::render::RenderDecal& first = world.decals[nearFirst ? 0 : 1];
    const devex::render::RenderDecal& second = world.decals[nearFirst ? 1 : 0];
    CHECK(devex::math::Vec3(first.transform[3]) == devex::math::Vec3{1.0f, 2.0f, 3.0f});
    CHECK(first.size == devex::math::Vec3{4.0f, 1.0f, 2.0f});
    CHECK(first.modulate.w == 0.75f);
    CHECK(first.albedoMix == 0.5f);
    CHECK(first.normalFade == 0.4f);
    CHECK(first.upperFade == 0.0f);
    // Without textures, nothing to lay; without a distance fade, kept at any distance.
    CHECK_FALSE(first.albedo.isValid());
    CHECK(first.fadeLength == 0.0f);
    CHECK(second.fadeBegin == 20.0f);
    CHECK(second.fadeLength == 5.0f);
}

TEST_CASE("Extraction copies the reflections of the screen, from the camera and from volumes", "[runtime][extraction][reflections]")
{
    devex::runtime::AssetManager assets(nullptr, nullptr);
    Scene scene;
    const Entity viewer = scene.createEntity("Camera");
    scene.add<Transform>(viewer);
    scene.add<devex::scene::Camera>(viewer, devex::scene::Camera{.screenReflections = 0.5f,
                                                                 .screenReflectionSteps = 32,
                                                                 .screenReflectionFadeIn = 0.25f,
                                                                 .screenReflectionFadeOut = 1.5f,
                                                                 .screenReflectionTolerance = 0.75f});
    const Entity room = scene.createEntity("Room");
    scene.add<Transform>(room);
    scene.add<devex::scene::PostProcessVolume>(room, devex::scene::PostProcessVolume{.global = true,
                                                                                     .overrideScreenReflections = true,
                                                                                     .screenReflections = 0.25f});
    scene.updateTransforms();
    devex::render::RenderWorld world;
    devex::runtime::extractScene(scene, assets, world);
    CHECK(world.camera.screenReflections == 0.5f);
    CHECK(world.camera.screenReflectionSteps == 32);
    CHECK(world.camera.screenReflectionFadeIn == 0.25f);
    CHECK(world.camera.screenReflectionFadeOut == 1.5f);
    CHECK(world.camera.screenReflectionTolerance == 0.75f);
    REQUIRE(world.postVolumes.size() == 1);
    CHECK((world.postVolumes[0].overrides & static_cast<std::uint32_t>(devex::render::PostOverride::ScreenReflections)) != 0);
    CHECK(world.postVolumes[0].settings.screenReflections == 0.25f);
}

TEST_CASE("Extraction copies the volumetric fog and its volumes, which need it", "[runtime][extraction][fog]")
{
    devex::runtime::AssetManager assets(nullptr, nullptr);
    Scene scene;
    const Entity volume = scene.createEntity("Volume");
    scene.add<Transform>(volume, Transform{.position = {0.0f, 3.0f, 0.0f}});
    scene.add<devex::scene::FogVolume>(volume, devex::scene::FogVolume{.shape = devex::scene::FogVolumeShape::Ellipsoid, .density = -2.0f});
    scene.updateTransforms();
    devex::render::RenderWorld world;
    devex::runtime::extractScene(scene, assets, world);
    // Without a VolumetricFog, no froxels and no volumes.
    CHECK_FALSE(world.volumetricFog.enabled);
    CHECK(world.fogVolumes.empty());

    const Entity air = scene.createEntity("Air");
    scene.add<devex::scene::VolumetricFog>(air, devex::scene::VolumetricFog{.density = 0.02f, .emission = {1.0f, 0.5f, 0.0f},
                                                                            .emissionEnergy = 2.0f, .temporalReprojection = false});
    world = devex::render::RenderWorld{};
    devex::runtime::extractScene(scene, assets, world);
    CHECK(world.volumetricFog.enabled);
    CHECK(world.volumetricFog.density == 0.02f);
    CHECK(world.volumetricFog.emission == devex::math::Vec3{2.0f, 1.0f, 0.0f});
    CHECK(world.volumetricFog.temporalAmount == 0.0f);
    REQUIRE(world.fogVolumes.size() == 1);
    CHECK(world.fogVolumes[0].shape == devex::render::FogVolumeShape::Ellipsoid);
    CHECK(world.fogVolumes[0].density == -2.0f);
    CHECK(world.fogVolumes[0].transform[3].y == 3.0f);
}

TEST_CASE("Extraction copies the lens and the grading of the camera, and the post-process volumes by priority", "[runtime][extraction][post]")
{
    devex::runtime::AssetManager assets(nullptr, nullptr);
    Scene scene;
    const Entity eye = scene.createEntity("Eye");
    scene.add<Transform>(eye);
    scene.add<devex::scene::Camera>(eye, devex::scene::Camera{.depthOfField = true,
                                                              .focusDistance = 4.0f,
                                                              .aperture = 1.8f,
                                                              .motionBlur = 0.5f,
                                                              .saturation = 1.2f,
                                                              .colorFilter = {1.0f, 0.9f, 0.8f},
                                                              .temperature = 0.3f});

    const Entity room = scene.createEntity("Room");
    scene.add<Transform>(room, Transform{.position = {5.0f, 0.0f, 0.0f}, .scale = Vec3{2.0f}});
    scene.add<devex::scene::PostProcessVolume>(room, devex::scene::PostProcessVolume{.size = {4.0f, 3.0f, 6.0f},
                                                                                      .priority = 2,
                                                                                      .overrideContrast = true,
                                                                                      .contrast = 1.3f,
                                                                                      .overrideWhiteBalance = true,
                                                                                      .tint = -0.2f});
    // A global volume, with no place in the world.
    const Entity everywhere = scene.createEntity("Everywhere");
    scene.add<devex::scene::PostProcessVolume>(everywhere, devex::scene::PostProcessVolume{.global = true,
                                                                                            .weight = 1.5f,
                                                                                            .priority = -1,
                                                                                            .overrideSaturation = true,
                                                                                            .saturation = 0.0f});
    scene.updateTransforms();
    devex::render::RenderWorld world;
    devex::runtime::extractScene(scene, assets, world);

    CHECK(world.camera.depthOfField == 1.0f);
    CHECK(world.camera.focusDistance == 4.0f);
    CHECK(world.camera.aperture == 1.8f);
    CHECK(world.camera.motionBlur == 0.5f);
    CHECK(world.camera.saturation == 1.2f);
    CHECK(world.camera.colorFilter == Vec3{1.0f, 0.9f, 0.8f});
    CHECK(world.camera.temperature == 0.3f);

    REQUIRE(world.postVolumes.size() == 2);
    const devex::render::RenderPostVolume& first = world.postVolumes[0];
    CHECK(first.global);
    CHECK(first.weight == 1.0f);
    CHECK(first.overrides == static_cast<std::uint32_t>(devex::render::PostOverride::Saturation));
    CHECK(first.settings.saturation == 0.0f);
    const devex::render::RenderPostVolume& second = world.postVolumes[1];
    CHECK_FALSE(second.global);
    CHECK(second.priority == 2);
    CHECK(second.halfSize == Vec3{2.0f, 1.5f, 3.0f});
    CHECK_THAT(second.scale, WithinAbs(2.0, 1e-5));
    CHECK(second.overrides == (static_cast<std::uint32_t>(devex::render::PostOverride::Contrast) |
                               static_cast<std::uint32_t>(devex::render::PostOverride::WhiteBalance)));
    CHECK(second.settings.contrast == 1.3f);
    CHECK(second.settings.tint == -0.2f);
    // The box in its own space: the corner of the room at its half size.
    const Vec3 corner = Vec3(second.worldToBox * devex::math::Vec4(9.0f, 3.0f, 6.0f, 1.0f));
    CHECK_THAT(corner.x, WithinAbs(2.0, 1e-4));
    CHECK_THAT(corner.y, WithinAbs(1.5, 1e-4));
    CHECK_THAT(corner.z, WithinAbs(3.0, 1e-4));
}

TEST_CASE("Extraction adds the particles of the emitters and the ribbons of the trails", "[runtime][extraction][particles]")
{
    Scene scene;
    devex::runtime::AssetManager assets(nullptr, nullptr);
    devex::particles::ParticleWorld particles;

    devex::scene::ParticleEmitter settings;
    settings.rate = 0.0f;
    settings.burst = 4;
    settings.looping = false;
    settings.lifetime = {10.0f, 10.0f};
    settings.speed = {1.0f, 1.0f};
    settings.shape = devex::scene::ParticleShape::Cone;
    settings.radius = 0.0f;
    settings.angle = 0.0f;
    settings.space = devex::scene::ParticleSpace::Local;
    settings.blend = devex::scene::ParticleBlend::Additive;
    settings.renderMode = devex::scene::ParticleRenderMode::Stretched;
    settings.trails = true;
    settings.trailTime = 1.0f;
    const Entity emitter = scene.createEntity("Sparks");
    scene.add<Transform>(emitter, Transform{.position = {2.0f, 0.0f, 0.0f}});
    scene.add<devex::scene::ParticleEmitter>(emitter, settings);

    const Entity ball = scene.createEntity("Ball");
    scene.add<Transform>(ball);
    scene.add<devex::scene::TrailRenderer>(ball, devex::scene::TrailRenderer{.minDistance = 0.1f, .width = 0.3f});

    for (int frame = 0; frame < 8; ++frame)
    {
        scene.get<Transform>(ball).position.y = static_cast<float>(frame) * 0.5f;
        scene.updateTransforms();
        particles.update(scene, devex::core::Duration(0.05));
    }

    devex::render::RenderWorld world;
    devex::runtime::extractParticles(particles, assets, world);
    REQUIRE(world.particles.size() == 4);
    for (const devex::render::RenderParticle& particle : world.particles)
    {
        // In local space, placed where the emitter stands, and streaked along their motion.
        CHECK_THAT(particle.position.x, WithinAbs(2.0, 1e-4));
        CHECK(particle.stretch.z < 0.0f);
    }
    std::size_t batches = 0;
    std::size_t ribbons = 0;
    for (const devex::render::ParticleDraw& draw : world.particleDraws)
    {
        if (draw.ribbons)
        {
            ++ribbons;
            CHECK(draw.count > 0);
            for (std::uint32_t segment = draw.first; segment < draw.first + draw.count; ++segment)
            {
                CHECK(world.trailSegments[segment] + 1 < world.trailPoints.size());
            }
        }
        else
        {
            ++batches;
            CHECK(draw.count == 4);
            CHECK(draw.blend == devex::render::ParticleBlend::Additive);
            CHECK(draw.facing == devex::render::ParticleFacing::Stretched);
            CHECK_THAT(draw.center.x, WithinAbs(2.0, 1e-4));
        }
    }
    CHECK(batches == 1);
    // The trails of the particles, and the ribbon of the ball.
    CHECK(ribbons == 2);
}

TEST_CASE("Extraction adds the 2D lights, the tint of the canvas and the occluders", "[runtime][extraction][light2d]")
{
    Scene scene;
    devex::runtime::AssetManager assets(nullptr, nullptr);
    const Entity lamp = scene.createEntity("Lamp");
    scene.add<Transform>(lamp, Transform{.position = {1.0f, 2.0f, 3.0f}});
    scene.add<devex::scene::PointLight2D>(lamp, devex::scene::PointLight2D{.color = {1.0f, 0.5f, 0.25f}, .energy = 2.0f, .radius = 3.0f});
    // Turned a quarter of a turn, the light that goes down goes to the right.
    const Entity moon = scene.createEntity("Moon");
    scene.add<Transform>(moon, Transform{.rotation = devex::math::angleAxis(devex::math::radians(90.0f), Vec3{0.0f, 0.0f, 1.0f})});
    scene.add<devex::scene::DirectionalLight2D>(moon, devex::scene::DirectionalLight2D{.height = 0.25f});
    const Entity box = scene.createEntity("Box");
    scene.add<Transform>(box, Transform{.position = {5.0f, 0.0f, 0.0f}});
    scene.add<devex::scene::LightOccluder2D>(box);
    const Entity night = scene.createEntity("Night");
    scene.add<devex::scene::CanvasModulate>(night, devex::scene::CanvasModulate{.color = {0.2f, 0.3f, 0.4f}});
    scene.add<devex::scene::CanvasModulate>(scene.createEntity("Second"), devex::scene::CanvasModulate{.color = {1.0f, 0.0f, 0.0f}});
    scene.updateTransforms();

    devex::render::RenderWorld world;
    devex::runtime::extractLights2D(scene, assets, world);
    REQUIRE(world.lights2D.size() == 2);
    const devex::render::RenderLight2D& point = world.lights2D[0];
    CHECK_FALSE(point.directional);
    CHECK(point.position == devex::math::Vec2{1.0f, 2.0f});
    CHECK(point.color == Vec3{2.0f, 1.0f, 0.5f});
    CHECK(point.radius == 3.0f);
    const devex::render::RenderLight2D& directional = world.lights2D[1];
    CHECK(directional.directional);
    CHECK_THAT(directional.direction.x, WithinAbs(1.0, 1e-5));
    CHECK_THAT(directional.direction.y, WithinAbs(0.0, 1e-5));
    CHECK(directional.height == 0.25f);
    CHECK(world.canvasModulate == Vec3{0.2f, 0.3f, 0.4f});
    // No light casts shadows: the occluders are left out.
    CHECK(world.occluders2D.empty());

    // Once one does, the square gives its four edges where its entity stands; open, it gives three.
    scene.get<devex::scene::PointLight2D>(lamp).shadows = true;
    world = {};
    devex::runtime::extractLights2D(scene, assets, world);
    REQUIRE(world.occluders2D.size() == 4);
    CHECK(world.occluders2D[0].from == devex::math::Vec2{4.5f, -0.5f});
    CHECK(world.occluders2D[0].to == devex::math::Vec2{5.5f, -0.5f});
    CHECK(world.occluders2D[3].to == devex::math::Vec2{4.5f, -0.5f});
    scene.get<devex::scene::LightOccluder2D>(box).closed = false;
    scene.get<devex::scene::LightOccluder2D>(box).mask = 6;
    world = {};
    devex::runtime::extractLights2D(scene, assets, world);
    REQUIRE(world.occluders2D.size() == 3);
    CHECK(world.occluders2D[0].mask == 6);
}

TEST_CASE("The tiles that occlude make one outline, joined along rows and columns", "[runtime][extraction][light2d]")
{
    devex::asset::TilesetData tileset;
    tileset.tiles = {{.id = 1, .occluder = true}, {.id = 2}};
    // An L of occluding tiles, with a tile that does not in its corner.
    devex::scene::TileGrid grid;
    for (const devex::math::IVec2 cell : {devex::math::IVec2{0, 0}, devex::math::IVec2{1, 0}, devex::math::IVec2{2, 0}, devex::math::IVec2{0, 1}})
    {
        grid.set(cell, 1);
    }
    grid.set({1, 1}, 2);
    std::vector<std::pair<devex::math::IVec2, devex::math::IVec2>> outline = devex::runtime::tileOccluderOutline(grid, tileset);
    const auto key = [](const std::pair<devex::math::IVec2, devex::math::IVec2>& edge) {
        return std::array{edge.first.x, edge.first.y, edge.second.x, edge.second.y};
    };
    std::ranges::sort(outline, {}, key);
    const std::vector<std::pair<devex::math::IVec2, devex::math::IVec2>> expected{
        {{0, 0}, {0, 2}}, {{0, 0}, {3, 0}}, {{0, 2}, {1, 2}}, {{1, 1}, {1, 2}}, {{1, 1}, {3, 1}}, {{3, 0}, {3, 1}},
    };
    CHECK(outline == expected);
}

TEST_CASE("A scene without a sky shows the clear colour of the project, and its cameras its antialiasing", "[runtime][extraction]")
{
    Scene scene;
    const Entity camera = scene.createEntity("Camera");
    scene.add<devex::scene::Camera>(camera);
    devex::asset::RenderingSettings rendering;
    rendering.defaultClearColor = devex::math::Vec4{1.0f, 0.5f, 0.0f, 1.0f};
    rendering.screenSpaceAntialiasing = devex::asset::ScreenAntialiasing::Fxaa;

    // Without an Environment, the colour of the project, in the light of the display, and a sky that lights nothing.
    devex::render::RenderWorld world;
    devex::runtime::applyProjectRendering(scene, rendering, world);
    REQUIRE(world.clearColor.has_value());
    CHECK_THAT(world.clearColor->r, WithinAbs(1.0, 1e-5));
    CHECK_THAT(world.clearColor->g, WithinAbs(0.214, 1e-3));
    CHECK(world.environment.color == Vec3{0.0f});
    // A new camera leaves its antialiasing to the project, temporal unless it says otherwise, and FXAA is the project's.
    CHECK(scene.get<devex::scene::Camera>(camera).antialiasing == devex::scene::Antialiasing::Project);
    CHECK(world.camera.antialiasing == devex::render::Antialiasing::Temporal);
    CHECK(world.camera.fxaa);
    rendering.useTaa = false;
    devex::render::RenderWorld without;
    devex::runtime::applyProjectRendering(scene, rendering, without);
    CHECK(without.camera.antialiasing == devex::render::Antialiasing::None);
    // A camera that chose keeps its choice.
    scene.get<devex::scene::Camera>(camera).antialiasing = devex::scene::Antialiasing::Temporal;
    devex::runtime::applyProjectRendering(scene, rendering, without);
    CHECK(without.camera.antialiasing == devex::render::Antialiasing::Temporal);

    // With an Environment, its sky shows and lights the scene.
    const Entity sky = scene.createEntity("Sky");
    scene.add<devex::scene::Environment>(sky);
    devex::render::RenderWorld lit;
    devex::runtime::applyProjectRendering(scene, rendering, lit);
    CHECK_FALSE(lit.clearColor.has_value());
    CHECK(lit.environment.color == Vec3{1.0f});
}
