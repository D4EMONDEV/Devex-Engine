#include "ManagedGame.hpp"
#include "GlobalScenes.hpp"
#include <devex/runtime/Globals.hpp>
#include <devex/runtime/Cameras2D.hpp>
#include <devex/runtime/DisplayStretch.hpp>
#include <devex/scene/GridMapComponents.hpp>
#include <devex/runtime/NetworkReplication.hpp>
#include <devex/runtime/PathFollowers.hpp>

#include <devex/asset/AssetId.hpp>
#include <devex/asset/Localization.hpp>
#include <devex/core/File.hpp>
#include <devex/core/Log.hpp>
#include <devex/core/Profiler.hpp>
#include <devex/core/Path.hpp>
#include <devex/platform/CrashHandler.hpp>
#include <devex/platform/SharedLibrary.hpp>
#include <devex/runtime/ComponentViews.hpp>
#include <devex/runtime/TerrainQueries.hpp>
#include <devex/scene/AnimationComponents.hpp>
#include <devex/scene/ComponentRegistry.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/DynamicComponent.hpp>
#include <devex/scene/EntityRef.hpp>
#include <devex/scene/InstanceShaderParameters.hpp>
#include <devex/scene/Prefab.hpp>
#include <devex/scene/SceneSerializer.hpp>
#include <devex/scene/SpriteComponents.hpp>
#include <devex/scene/TileTerrain.hpp>
#include <devex/scene/Shape2DComponents.hpp>
#include <devex/runtime/TilePrefabs.hpp>
#include <devex/scene/TilemapComponents.hpp>
#include <devex/scene/UiComponents.hpp>
#include <devex/serialization/Text.hpp>

#if defined(__ANDROID__)
#include <dlfcn.h>
#include <nlohmann/json.hpp>
#endif

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <source_location>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>

namespace devex::runtime::detail {
namespace {

using scene::Entity;

// A UUID as C# passes it: its 16 bytes.
struct UuidBytes
{
    std::uint8_t bytes[16];
};

// A save as C# lists it, in the layout of Devex.Managed's NativeSaveSlot. Its texts live until the
// next list.
struct NativeSaveSlot
{
    const char* name;
    const char* label;
    const char* sceneName;
    const char* type;
    std::int64_t time;
    double playTime;
    UuidBytes scene;
    std::int32_t version;
    std::int32_t hasScene;
    std::int32_t hasThumbnail;
};

// A tween as C# describes it, in the layout of Devex.Managed's NativeTween.
struct NativeTween
{
    Entity entity;
    const char* field;
    float to[4];
    float from[4];
    UuidBytes curve;
    float duration;
    float delay;
    std::int32_t hasFrom;
    std::int32_t relative;
    std::int32_t ease;
    std::int32_t loop;
    std::int32_t repeats;
    // The step of a sequence it plays in.
    std::int32_t step;
};

// A run of the text of an area as C# gives it, in the layout of Devex.Managed's UiTextSpan: from
// `start` up to `end` in characters of the C# string, which counts in UTF-16.
struct NativeTextSpan
{
    std::int32_t start;
    std::int32_t end;
    math::Vec4 color;
};

// A line an area marks, from 0, in the layout of Devex.Managed's UiTextLineMark.
struct NativeTextLineMark
{
    std::int32_t line;
    math::Vec4 color;
};

// The functions the C# runtime calls, in the order of Devex.Managed's NativeApi.
struct NativeApi
{
    void (*log)(int level, const char* message);

    int (*componentEntities)(void* scene, std::size_t typeIndex, const Entity** entities);
    void* (*findComponent)(void* scene, std::size_t typeIndex, Entity entity);
    void* (*addComponent)(void* scene, std::size_t typeIndex, Entity entity);
    void (*removeComponent)(void* scene, std::size_t typeIndex, Entity entity);
    std::int64_t (*componentIndex)(const char* name);
    std::uint64_t (*registryGeneration)();
    std::uint64_t (*componentLayoutHash)(std::size_t typeIndex);
    const char* (*readString)(void* address);
    void (*writeString)(void* address, const char* value);
    std::size_t (*listSize)(std::size_t typeIndex, int field, void* component);
    void* (*listElement)(std::size_t typeIndex, int field, void* component, std::size_t index);
    void (*listResize)(std::size_t typeIndex, int field, void* component, std::size_t size);
    void (*listInsert)(std::size_t typeIndex, int field, void* component, std::size_t index);
    void (*listErase)(std::size_t typeIndex, int field, void* component, std::size_t index);
    Entity (*resolveEntity)(void* scene, const UuidBytes* uuid);
    void (*entityUuid)(void* scene, Entity entity, UuidBytes* uuid);

    Entity (*createEntity)(void* scene, const char* name);
    void (*destroyEntity)(void* scene, Entity entity);
    int (*isAlive)(void* scene, Entity entity);
    const char* (*entityName)(void* scene, Entity entity);
    void (*setEntityName)(void* scene, Entity entity, const char* name);
    Entity (*findEntity)(void* scene, const char* name);
    Entity (*firstRoot)(void* scene);
    Entity (*findGlobal)(void* scene, const char* name);
    Entity (*parent)(void* scene, Entity entity);
    Entity (*firstChild)(void* scene, Entity entity);
    Entity (*nextSibling)(void* scene, Entity entity);
    void (*setParent)(void* scene, Entity child, Entity parent);
    void* (*transformOf)(void* scene, Entity entity);
    const float* (*worldPositionOf)(void* scene, Entity entity);
    const float* (*worldMatrixOf)(void* scene, Entity entity);

    int (*isKeyDown)(int key);
    int (*wasKeyPressed)(int key);
    int (*isMouseButtonDown)(int button);
    int (*wasMouseButtonPressed)(int button);
    void (*mouseDelta)(float* values);
    void (*mousePosition)(float* values);
    int (*isMouseCaptured)();
    void (*setMouseCaptured)(int captured);

    void (*requestQuit)();
    void (*loadScene)(const UuidBytes* scene);
    Entity (*instantiatePrefab)(void* scene, const UuidBytes* prefab, Entity parent);
    int (*findAsset)(const char* path, UuidBytes* asset);
    void (*windowSize)(float* values);

    int (*raycast)(const math::Vec3* origin, const math::Vec3* direction, float maxDistance, std::uint32_t layers,
                   Entity ignore, physics::RayHit* hit);
    int (*sphereCast)(const math::Vec3* origin, float radius, const math::Vec3* direction, float maxDistance,
                      std::uint32_t layers, Entity ignore, physics::RayHit* hit);
    int (*overlapSphere)(const math::Vec3* center, float radius, std::uint32_t layers, Entity ignore,
                         const Entity** entities);
    void (*addForce)(Entity entity, const math::Vec3* force);
    void (*addTorque)(Entity entity, const math::Vec3* torque);
    void (*addImpulse)(Entity entity, const math::Vec3* impulse);
    void (*addImpulseAt)(Entity entity, const math::Vec3* impulse, const math::Vec3* point);
    int (*contacts)(const physics::Contact** contacts);

    void (*playSound)(void* scene, Entity entity);
    void (*stopSound)(Entity entity);
    void (*pauseSound)(Entity entity);
    void (*resumeSound)(Entity entity);
    int (*isSoundPlaying)(Entity entity);
    void (*playOneShot)(const UuidBytes* clip, const math::Vec3* position, float volume, std::uint32_t group,
                        int spatial);
    float (*groupVolume)(const char* group);
    int (*setGroupVolume)(const char* group, float volume);

    void (*playAnimation)(void* scene, Entity entity, const UuidBytes* clip, float fade);
    void (*stopAnimation)(Entity entity);
    void (*pauseAnimation)(Entity entity);
    void (*resumeAnimation)(Entity entity);
    int (*isAnimationPlaying)(Entity entity);
    float (*animationTime)(Entity entity);
    void (*setAnimationTime)(void* scene, Entity entity, float seconds);

    int (*uiClickedAction)(const char* action);
    int (*uiClickedEntity)(Entity entity);
    int (*uiCancelled)();
    Entity (*uiHovered)();
    Entity (*uiFocused)();
    void (*uiSetFocus)(void* scene, Entity entity);
    int (*uiPointerOverInterface)();
    int (*uiChangedAction)(const char* action);
    int (*uiSubmittedAction)(const char* action);
    Entity (*uiEditedField)();
    int (*profileEnabled)();
    void (*profileBegin)(const char* name);
    void (*profileEnd)();
    void (*loadSceneInBackground)(const UuidBytes* scene);
    float (*sceneLoadingProgress)();
    void (*preloadAsset)(const UuidBytes* asset);
    int (*isAssetReady)(const UuidBytes* asset);
    int (*actionState)(const char* action, int query);
    int (*actionAxis)(const char* action, float* value);
    int (*actionVector)(const char* action, float* values);
    int (*setInputContextActive)(const char* context, int active);
    int (*isInputContextActive)(const char* context);
    int (*bindingCount)(const char* action);
    const char* (*bindingLabel)(const char* action, int index);
    int (*listenForBinding)(const char* action, int index);
    int (*isListeningForBinding)();
    void (*stopListeningForBinding)();
    void (*resetBindings)();
    int (*registerSaveType)(const char* description, std::size_t* offsets, int capacity);
    void* (*createSaveObject)(int type);
    void (*destroySaveObject)(int type, void* object);
    int (*writeSave)(const char* slot, int type, const void* object, const char* label, int scene, int thumbnail,
                     int version, const char** error);
    int (*readSave)(const char* slot, int type, void* object, int restoreScene, const char** error);
    int (*saveSlots)();
    int (*saveSlotAt)(int index, struct NativeSaveSlot* slot);
    int (*findSaveSlot)(const char* slot, struct NativeSaveSlot* found);
    int (*deleteSave)(const char* slot);
    const char* (*restoredSlot)();
    double (*playTime)();
    void (*saveThumbnail)(const char* slot, UuidBytes* texture);
    int (*settingsFullscreen)();
    void (*setSettingsFullscreen)(int fullscreen);
    int (*settingsVsync)();
    void (*setSettingsVsync)(int vsync);
    float (*settingsVolume)(const char* group);
    int (*setSettingsVolume)(const char* group, float volume);
    int (*settingsBool)(const char* key, int* value);
    int (*settingsInteger)(const char* key, std::int64_t* value);
    int (*settingsNumber)(const char* key, double* value);
    const char* (*settingsString)(const char* key);
    void (*setSettingsBool)(const char* key, int value);
    void (*setSettingsInteger)(const char* key, std::int64_t value);
    void (*setSettingsNumber)(const char* key, double value);
    void (*setSettingsString)(const char* key, const char* value);
    int (*removeSettingsValue)(const char* key);
    std::uint64_t (*playTween)(void* scene, const NativeTween* tween, const char** error);
    std::uint64_t (*playSequence)(void* scene, const NativeTween* tweens, int count, const float* intervals, int steps,
                                  const char** error);
    std::uint64_t (*playTweener)(void* scene, Entity entity, const char** error);
    void (*killTween)(std::uint64_t handle, int complete);
    void (*pauseTween)(std::uint64_t handle);
    void (*resumeTween)(std::uint64_t handle);
    int (*isTweenPlaying)(std::uint64_t handle);
    void (*playParticles)(void* scene, Entity entity);
    void (*stopParticles)(Entity entity, int clear);
    void (*pauseParticles)(Entity entity);
    void (*resumeParticles)(Entity entity);
    void (*emitParticles)(void* scene, Entity entity, int count);
    int (*areParticlesPlaying)(Entity entity);
    int (*particleCount)(Entity entity);
    int (*tileAt)(void* scene, Entity tilemap, int x, int y);
    void (*setTile)(void* scene, Entity tilemap, int x, int y, int value);
    void (*cellAt)(void* scene, Entity tilemap, const math::Vec3* point, int* x, int* y);
    void (*cellCenter)(void* scene, Entity tilemap, int x, int y, math::Vec3* center);
    int (*tileCollision)(void* scene, Entity tilemap, int x, int y);
    const char* (*tileData)(void* scene, Entity tilemap, int x, int y);
    int (*raycast2D)(const math::Vec2* origin, const math::Vec2* direction, float maxDistance, std::uint32_t layers,
                     Entity ignore, physics2d::RayHit* hit);
    int (*overlapCircle2D)(const math::Vec2* center, float radius, std::uint32_t layers, Entity ignore,
                           const Entity** entities);
    void (*addForce2D)(Entity entity, const math::Vec2* force);
    void (*addTorque2D)(Entity entity, float torque);
    void (*addImpulse2D)(Entity entity, const math::Vec2* impulse);
    void (*setAnimatorParameter)(Entity entity, const char* name, int kind, float value);
    int (*animatorParameter)(Entity entity, const char* name, float* value);
    const char* (*animatorState)(Entity entity, float* normalizedTime);
    int (*navSetDestination)(Entity agent, const math::Vec3* destination);
    void (*navStop)(Entity agent);
    int (*navHasDestination)(Entity agent);
    float (*navRemainingDistance)(Entity agent);
    int (*navFindPath)(const math::Vec3* from, const math::Vec3* to, const math::Vec3** corners);
    int (*navSamplePosition)(const math::Vec3* point, float maxDistance, math::Vec3* position);
    int (*navRaycast)(const math::Vec3* from, const math::Vec3* to, math::Vec3* position, math::Vec3* normal);
    void (*uiOpenPopup)(void* scene, Entity popup, const math::Vec2* at);
    void (*uiClosePopup)(void* scene, Entity popup);
    int (*uiPopupOpen)(void* scene, Entity popup);
    Entity (*uiContextTarget)();
    int (*uiDoubleClickedAction)(const char* action);
    int (*uiDoubleClickedEntity)(Entity entity);
    int (*uiDroppedAction)(const char* action);
    int (*uiDroppedEntity)(Entity target);
    Entity (*uiDropSource)();
    Entity (*uiDropTarget)();
    const char* (*uiDropType)();
    const char* (*uiDropData)();
    Entity (*uiCarried)();
    void (*uiDropPosition)(math::Vec2* at);
    int (*uiPlotValueAt)(void* scene, Entity plot);
    void (*uiSetTextSpans)(void* scene, Entity area, int behind, const NativeTextSpan* spans, int count);
    void (*uiSetTextMarks)(void* scene, Entity area, const NativeTextLineMark* marks, int count);
    void (*uiVisibleTextLines)(void* scene, Entity area, int* first, int* count);
    const char* (*language)();
    void (*setLanguage)(const char* language);
    int (*languageCount)();
    const char* (*languageAt)(int index);
    const char* (*fallbackLanguage)();
    const char* (*translate)(const char* key);
    const char* (*languageName)(const char* code);
    void (*tileTerrain)(void* scene, Entity tilemap, int x, int y, int* set, int* terrain);
    void (*findTerrain)(void* scene, Entity tilemap, const char* name, int* set, int* terrain);
    void (*paintTerrain)(void* scene, Entity tilemap, const int* cells, int count, int set, int terrain, int path);
    int (*brokenJoints)(const physics::JointBreak** joints);
    int (*setShaderParameter)(const UuidBytes* material, const char* name, const math::Vec4* value, const char** error);
    int (*setShaderTexture)(const UuidBytes* material, const char* name, const UuidBytes* texture, const char** error);
    int (*shaderParameter)(const UuidBytes* material, const char* name, math::Vec4* value);
    int (*setInstanceShaderParameter)(void* scene, Entity entity, const char* name, const math::Vec4* value);
    int (*instanceShaderParameter)(void* scene, Entity entity, const char* name, math::Vec4* value);
    int (*resetInstanceShaderParameter)(void* scene, Entity entity, const char* name);
    int (*animationEvents)(const struct NativeAnimationEvent** events);
    void (*setAnimatorLayerWeight)(Entity entity, const char* layer, float weight);
    int (*animatorLayerWeight)(Entity entity, const char* layer, float* weight);
    const char* (*animatorLayerState)(Entity entity, const char* layer, float* normalizedTime);
    int (*finishedAnimations)(const struct NativeAnimationEvent** finished);

    // The window, as the Window of C++ code: its size, title, state and scale.
    void (*setWindowSize)(int width, int height);
    void (*setWindowTitle)(const char* title);
    int (*windowState)();
    void (*setWindowFullscreen)(int fullscreen);
    void (*maximizeWindow)();
    void (*restoreWindow)();
    void (*centerWindow)();
    float (*windowDisplayScale)();
    // The ground of terrains (runtime/TerrainQueries.hpp); an invalid entity looks at every terrain.
    int (*terrainHeight)(void* scene, Entity terrain, const math::Vec3* point, float* height);
    int (*terrainNormal)(void* scene, Entity terrain, const math::Vec3* point, math::Vec3* normal);
    int (*terrainHole)(void* scene, Entity terrain, const math::Vec3* point);
    int (*terrainRaycast)(void* scene, Entity terrain, const math::Vec3* origin, const math::Vec3* direction, float maxDistance,
                          TerrainHit* hit);
    // What the assets hold, as the AssetManager of C++ code reads it.
    const char* (*assetName)(const UuidBytes* asset);
    const char* (*assetTypeName)(const UuidBytes* asset);
    int (*curveValue)(const UuidBytes* curve, float time, float* value);
    int (*meshData)(const UuidBytes* mesh, const asset::Vertex** vertices, int* vertexCount, const std::uint32_t** indices,
                    int* indexCount);
    int (*textureSize)(const UuidBytes* texture, int* size);
    int (*spriteSize)(const UuidBytes* sprite, float* sizeAndPivot);
    double (*audioClipLength)(const UuidBytes* clip);
    void (*particleGravity)(math::Vec3* gravity);
    void (*setParticleGravity)(const math::Vec3* gravity);
    int (*raycastSolid)(const math::Vec3* origin, const math::Vec3* direction, float maxDistance, std::uint32_t layers,
                        physics::RayHit* hit);
    int (*multiplayerHost)(int port, int maxClients);
    int (*multiplayerJoin)(const char* address, int port);
    void (*multiplayerLeave)();
    int (*multiplayerState)();
    int (*multiplayerIsHost)();
    std::uint32_t (*multiplayerLocalPeer)();
    int (*multiplayerPeers)(std::uint32_t* peers, int capacity);
    int (*multiplayerEvent)(int index, int* kind, std::uint32_t* peer);
    int (*multiplayerEventBytes)(int index, std::byte* bytes, int capacity);
    void (*multiplayerDeclareRpc)(const char* name, int flags);
    int (*multiplayerSendRpc)(std::uint32_t to, const std::byte* bytes, int length);
    void (*multiplayerLoopbackRpc)(const std::byte* bytes, int length);
    void (*multiplayerSetAuthority)(void* scene, Entity entity, std::uint32_t peer);
    std::uint32_t (*multiplayerAuthority)(const UuidBytes* entity);
    std::uint32_t (*multiplayerTestInstance)();
    float (*pathLength)(void* scene, Entity entity);
    void (*pathPositionAt)(void* scene, Entity entity, float distance, math::Vec3* position);
    void (*pathDirectionAt)(void* scene, Entity entity, float distance, math::Vec3* direction);
    float (*pathClosestDistance)(void* scene, Entity entity, const math::Vec3* position);
    void (*gridSet)(void* scene, Entity entity, const math::IVec3* cell, int piece, int rotation);
    int (*gridRemove)(void* scene, Entity entity, const math::IVec3* cell);
    int (*gridGet)(void* scene, Entity entity, const math::IVec3* cell, int* piece, int* rotation);
    void (*gridCellAt)(void* scene, Entity entity, const math::Vec3* position, math::IVec3* cell);
    void (*gridPositionOf)(void* scene, Entity entity, const math::IVec3* cell, math::Vec3* position);
    float (*timeScale)();
    void (*setTimeScale)(float scale);
    int (*settingsMaxFrameRate)();
    void (*setSettingsMaxFrameRate)(int framesPerSecond);
    void (*settingsWindowSize)(int* values);
    void (*setSettingsWindowSize)(int width, int height);
    void (*windowUsableSize)(float* values);
    float (*frameRate)();
    int (*settingsWindowMode)();
    void (*setSettingsWindowMode)(int mode);
    int (*mouseMode)();
    void (*setMouseMode)(int mode);
    int (*touchCount)();
    int (*touchAt)(int index, std::uint64_t* id, float* values, int* state);
    int (*componentFieldOffsets)(std::size_t typeIndex, std::int32_t* offsets, int capacity);
    int (*projectSetting)(const char* path, double* numbers, const char** text);
    int (*busMute)(const char* bus);
    int (*setBusMute)(const char* bus, int mute);
    int (*busEffectEnabled)(const char* bus, int effect);
    int (*setBusEffectEnabled)(const char* bus, int effect, int enabled);
    void (*primaryCamera)(void* scene, Entity* camera);
    void (*screenToWorld)(void* scene, const math::Vec2* point, float z, math::Vec3* found);
    int (*worldToScreen)(void* scene, const math::Vec3* point, math::Vec2* found);
    int (*turnedTile)(int cell, int quarters);
    int (*tileNeighbors)(void* scene, Entity tilemap, int x, int y, int* cells);
    int (*placeStamp)(void* scene, Entity tilemap, const char* name, int x, int y);
    Entity (*tilePrefab)(void* scene, Entity tilemap, int x, int y);
};

// The functions the engine calls, in the order of Devex.Managed's ManagedApi.
struct ManagedApi
{
    int (*loadGame)(const char* assemblyPath, const char** description);
    void (*unloadGame)();
    void (*setTypeLayout)(const char* typeName, std::size_t typeIndex, const std::size_t* offsets, int count);
    void (*runPhase)(void* scene, int phase, float delta);
    void (*applyDefaults)(const char* typeName, void* component);
    int (*isDebuggerAttached)();
    int (*runEditorCommand)(void* scene, const char* id, const scene::Entity* selection, int count);
};

// Devex.Managed's Bootstrap.Version: both sides change it with the function tables.
constexpr int bootstrapVersion = 44;

struct BootstrapArguments
{
    int version;
    const NativeApi* native;
    ManagedApi* managed;
};

// The phase being run, which the C# API works on; null outside the phases.
[[nodiscard]] ManagedGame::Frame*& currentFrame() noexcept
{
    static ManagedGame::Frame* frame = nullptr;
    return frame;
}

[[nodiscard]] scene::Scene* toScene(void* scene) noexcept
{
    return static_cast<scene::Scene*>(scene);
}

// C#'s Entity.None is all zeros, which C++ reads as a stale handle rather than as no entity.
[[nodiscard]] Entity optionalEntity(void* scene, Entity entity) noexcept
{
    return scene != nullptr && static_cast<scene::Scene*>(scene)->isAlive(entity) ? entity : Entity{};
}

[[nodiscard]] Entity optionalEntity(Entity entity) noexcept
{
    return entity.generation != 0 ? entity : Entity{};
}

[[nodiscard]] core::Uuid toUuid(const UuidBytes* bytes) noexcept
{
    core::Uuid uuid;
    if (bytes != nullptr)
    {
        std::memcpy(static_cast<void*>(&uuid), bytes, sizeof(uuid));
    }
    return uuid;
}

void writeUuid(core::Uuid uuid, UuidBytes* bytes) noexcept
{
    if (bytes != nullptr)
    {
        std::memcpy(bytes, &uuid, sizeof(uuid));
    }
}

// Layouts shared with the C# structures.
static_assert(sizeof(scene::Transform) == 40);
static_assert(offsetof(scene::Transform, position) == 0);
static_assert(offsetof(scene::Transform, rotation) == 12);
static_assert(offsetof(scene::Transform, scale) == 28);
static_assert(sizeof(Entity) == 8);
static_assert(sizeof(math::Quat) == 16);
static_assert(sizeof(core::Uuid) == 16 && std::is_trivially_copyable_v<core::Uuid>);
static_assert(sizeof(scene::EntityRef) == 16);
static_assert(sizeof(asset::AssetId) == 16);
static_assert(sizeof(physics::RayHit) == 36);
static_assert(offsetof(physics::RayHit, point) == 8 && offsetof(physics::RayHit, normal) == 20 &&
              offsetof(physics::RayHit, distance) == 32);
static_assert(sizeof(physics::Contact) == 24);
static_assert(offsetof(physics::Contact, first) == 4 && offsetof(physics::Contact, second) == 12 &&
              offsetof(physics::Contact, trigger) == 20);
static_assert(sizeof(physics2d::RayHit) == 28);
static_assert(offsetof(physics2d::RayHit, point) == 8 && offsetof(physics2d::RayHit, normal) == 16 &&
              offsetof(physics2d::RayHit, distance) == 24);
static_assert(sizeof(NativeTextSpan) == 24 && offsetof(NativeTextSpan, color) == 8);
static_assert(sizeof(NativeTextLineMark) == 20 && offsetof(NativeTextLineMark, color) == 4);

void apiLog(int level, const char* message)
{
    const auto logLevel = static_cast<core::LogLevel>(std::clamp(level, 0, 5));
    // The C# side names its own place, in the stack of its exceptions.
    core::logMessage(logLevel, message != nullptr ? message : "", std::source_location{}, "game");
}

int apiComponentEntities(void* scene, std::size_t typeIndex, const Entity** entities)
{
    const scene::ComponentPoolBase* const pool = scene != nullptr ? toScene(scene)->componentPool(typeIndex) : nullptr;
    if (pool == nullptr || pool->entities().empty())
    {
        *entities = nullptr;
        return 0;
    }
    *entities = pool->entities().data();
    return static_cast<int>(pool->entities().size());
}

void* apiFindComponent(void* scene, std::size_t typeIndex, Entity entity)
{
    if (scene == nullptr || !toScene(scene)->isAlive(entity))
    {
        return nullptr;
    }
    // The pools of C# components first, which are reached most often.
    if (scene::DynamicComponentPool* const pool = toScene(scene)->dynamicPool(typeIndex))
    {
        return pool->find(entity);
    }
    const scene::ComponentType* const type = scene::componentRegistry().findByIndex(typeIndex);
    return type != nullptr ? const_cast<void*>(type->find(*toScene(scene), entity)) : nullptr;
}

void* apiAddComponent(void* scene, std::size_t typeIndex, Entity entity)
{
    const scene::ComponentType* const type = scene::componentRegistry().findByIndex(typeIndex);
    return type != nullptr && scene != nullptr && toScene(scene)->isAlive(entity) ? type->emplace(*toScene(scene), entity)
                                                                                    : nullptr;
}

void apiRemoveComponent(void* scene, std::size_t typeIndex, Entity entity)
{
    const scene::ComponentType* const type = scene::componentRegistry().findByIndex(typeIndex);
    if (type != nullptr && scene != nullptr && toScene(scene)->isAlive(entity))
    {
        type->remove(*toScene(scene), entity);
    }
}

std::int64_t apiComponentIndex(const char* name)
{
    const scene::ComponentType* const type = scene::componentRegistry().find(name != nullptr ? name : "");
    return type != nullptr ? static_cast<std::int64_t>(type->index) : -1;
}

std::uint64_t apiRegistryGeneration()
{
    return scene::componentRegistry().generation();
}

// Where the fields of a component type are in this build, in the order of its reflection, which views read: a layout
// differs between compilers and processors. Returns how many fields the type has, or -1 for an unknown type.
int apiComponentFieldOffsets(std::size_t typeIndex, std::int32_t* offsets, int capacity)
{
    const scene::ComponentType* const type = scene::componentRegistry().findByIndex(typeIndex);
    if (type == nullptr || type->type == nullptr)
    {
        return -1;
    }
    const std::span<const reflection::FieldInfo> fields = type->type->fields;
    for (std::size_t index = 0; index < fields.size() && index < static_cast<std::size_t>(std::max(capacity, 0)); ++index)
    {
        offsets[index] = fields[index].offset == reflection::FieldInfo::unknownOffset ? -1 : static_cast<std::int32_t>(fields[index].offset);
    }
    return static_cast<int>(fields.size());
}

std::uint64_t apiComponentLayoutHash(std::size_t typeIndex)
{
    const scene::ComponentType* const type = scene::componentRegistry().findByIndex(typeIndex);
    return type != nullptr ? componentLayoutHash(*type->type) : 0;
}

const char* apiReadString(void* address)
{
    return static_cast<const std::string*>(address)->c_str();
}

void apiWriteString(void* address, const char* value)
{
    *static_cast<std::string*>(address) = value != nullptr ? value : "";
}

// The list field of a component type, or null.
// The types of the objects C# saves, described like its components but not components. C# names
// them by their index with saveTypeFlag, where lists find their fields.
constexpr std::size_t saveTypeFlag = std::size_t{1} << 30;

[[nodiscard]] std::vector<std::shared_ptr<const scene::DynamicComponentLayout>>& saveLayouts()
{
    static std::vector<std::shared_ptr<const scene::DynamicComponentLayout>> layouts;
    return layouts;
}

[[nodiscard]] const scene::DynamicComponentLayout* saveLayout(int type) noexcept
{
    return type >= 0 && static_cast<std::size_t>(type) < saveLayouts().size() ? saveLayouts()[static_cast<std::size_t>(type)].get()
                                                                           : nullptr;
}

[[nodiscard]] const reflection::FieldInfo* listField(std::size_t typeIndex, int field)
{
    const reflection::TypeInfo* described = nullptr;
    if ((typeIndex & saveTypeFlag) != 0)
    {
        const scene::DynamicComponentLayout* const layout = saveLayout(static_cast<int>(typeIndex & ~saveTypeFlag));
        described = layout != nullptr ? &layout->type() : nullptr;
    }
    else if (const scene::ComponentType* const type = scene::componentRegistry().findByIndex(typeIndex))
    {
        described = type->type;
    }
    if (described == nullptr || field < 0 || static_cast<std::size_t>(field) >= described->fields.size())
    {
        return nullptr;
    }
    const reflection::FieldInfo& info = described->fields[static_cast<std::size_t>(field)];
    return info.list != nullptr ? &info : nullptr;
}

std::size_t apiListSize(std::size_t typeIndex, int field, void* component)
{
    const reflection::FieldInfo* const info = listField(typeIndex, field);
    return info != nullptr ? info->list->size(info->address(component)) : 0;
}

void* apiListElement(std::size_t typeIndex, int field, void* component, std::size_t index)
{
    const reflection::FieldInfo* const info = listField(typeIndex, field);
    return info != nullptr ? info->list->element(info->address(component), index) : nullptr;
}

void apiListResize(std::size_t typeIndex, int field, void* component, std::size_t size)
{
    if (const reflection::FieldInfo* const info = listField(typeIndex, field))
    {
        info->list->resize(info->address(component), size);
    }
}

void apiListInsert(std::size_t typeIndex, int field, void* component, std::size_t index)
{
    const reflection::FieldInfo* const info = listField(typeIndex, field);
    if (info != nullptr && index <= info->list->size(info->address(component)))
    {
        info->list->insert(info->address(component), index);
    }
}

void apiListErase(std::size_t typeIndex, int field, void* component, std::size_t index)
{
    const reflection::FieldInfo* const info = listField(typeIndex, field);
    if (info != nullptr && index < info->list->size(info->address(component)))
    {
        info->list->erase(info->address(component), index);
    }
}

Entity apiResolveEntity(void* scene, const UuidBytes* uuid)
{
    return scene != nullptr ? toScene(scene)->resolve(scene::EntityRef{toUuid(uuid)}) : Entity{};
}

void apiEntityUuid(void* scene, Entity entity, UuidBytes* uuid)
{
    writeUuid(scene != nullptr ? toScene(scene)->reference(entity).uuid : core::Uuid{}, uuid);
}

Entity apiCreateEntity(void* scene, const char* name)
{
    return scene != nullptr ? toScene(scene)->createEntity(name != nullptr ? name : "") : Entity{};
}

void apiDestroyEntity(void* scene, Entity entity)
{
    if (scene != nullptr && toScene(scene)->isAlive(entity))
    {
        toScene(scene)->destroyEntity(entity);
    }
}

int apiIsAlive(void* scene, Entity entity)
{
    return scene != nullptr && toScene(scene)->isAlive(entity) ? 1 : 0;
}

const char* apiEntityName(void* scene, Entity entity)
{
    if (scene == nullptr || !toScene(scene)->isAlive(entity))
    {
        return "";
    }
    return toScene(scene)->name(entity).c_str();
}

void apiSetEntityName(void* scene, Entity entity, const char* name)
{
    if (scene != nullptr && toScene(scene)->isAlive(entity))
    {
        toScene(scene)->setName(entity, name != nullptr ? name : "");
    }
}

Entity apiFindEntity(void* scene, const char* name)
{
    if (scene == nullptr)
    {
        return {};
    }
    const scene::Scene& current = *toScene(scene);
    const std::string_view wanted = name != nullptr ? name : "";
    for (Entity entity = current.firstRoot(); entity.isValid(); entity = current.nextSibling(entity))
    {
        // Depth-first, so that the search reaches children as well.
        std::vector<Entity> pending{entity};
        while (!pending.empty())
        {
            const Entity next = pending.back();
            pending.pop_back();
            if (current.name(next) == wanted)
            {
                return next;
            }
            for (Entity child = current.firstChild(next); child.isValid(); child = current.nextSibling(child))
            {
                pending.push_back(child);
            }
        }
    }
    return {};
}

Entity apiParent(void* scene, Entity entity)
{
    return scene != nullptr && toScene(scene)->isAlive(entity) ? toScene(scene)->parent(entity) : Entity{};
}

Entity apiFirstRoot(void* scene)
{
    return scene != nullptr ? toScene(scene)->firstRoot() : Entity{};
}
Entity apiFindGlobal(void* scene, const char* name)
{
    return scene != nullptr && name != nullptr ? runtime::findGlobal(*toScene(scene), name)
                                               : Entity{};
}

Entity apiFirstChild(void* scene, Entity entity)
{
    return scene != nullptr && toScene(scene)->isAlive(entity) ? toScene(scene)->firstChild(entity) : Entity{};
}

Entity apiNextSibling(void* scene, Entity entity)
{
    return scene != nullptr && toScene(scene)->isAlive(entity) ? toScene(scene)->nextSibling(entity) : Entity{};
}

void apiSetParent(void* scene, Entity child, Entity parent)
{
    if (scene == nullptr || !toScene(scene)->isAlive(child))
    {
        return;
    }
    if (core::Result<void> moved = toScene(scene)->setParent(child, optionalEntity(scene, parent)); !moved)
    {
        DEVEX_LOG_WARNING("C#: {}", moved.error());
    }
}

void* apiTransformOf(void* scene, Entity entity)
{
    if (scene == nullptr || !toScene(scene)->isAlive(entity))
    {
        return nullptr;
    }
    return toScene(scene)->tryGet<scene::Transform>(entity);
}

const float* apiWorldPositionOf(void* scene, Entity entity)
{
    if (scene == nullptr || !toScene(scene)->isAlive(entity))
    {
        return nullptr;
    }
    const scene::WorldTransform* const world = toScene(scene)->tryGet<scene::WorldTransform>(entity);
    return world != nullptr ? &world->matrix[3][0] : nullptr;
}

const float* apiWorldMatrixOf(void* scene, Entity entity)
{
    if (scene == nullptr || !toScene(scene)->isAlive(entity))
    {
        return nullptr;
    }
    const scene::WorldTransform* const world = toScene(scene)->tryGet<scene::WorldTransform>(entity);
    return world != nullptr ? &world->matrix[0][0] : nullptr;
}

[[nodiscard]] const platform::Input* input() noexcept
{
    return currentFrame() != nullptr ? currentFrame()->input : nullptr;
}

int apiIsKeyDown(int key)
{
    return input() != nullptr && input()->isKeyDown(static_cast<platform::Key>(key)) ? 1 : 0;
}

int apiWasKeyPressed(int key)
{
    return input() != nullptr && input()->wasKeyPressed(static_cast<platform::Key>(key)) ? 1 : 0;
}

int apiIsMouseButtonDown(int button)
{
    return input() != nullptr && input()->isMouseButtonDown(static_cast<platform::MouseButton>(button)) ? 1 : 0;
}

int apiWasMouseButtonPressed(int button)
{
    return input() != nullptr && input()->wasMouseButtonPressed(static_cast<platform::MouseButton>(button)) ? 1 : 0;
}

void apiMouseDelta(float* values)
{
    const math::Vec2 delta = input() != nullptr ? input()->mouseDelta() : math::Vec2{0.0f};
    values[0] = delta.x;
    values[1] = delta.y;
}

[[nodiscard]] platform::Window* window() noexcept
{
    return currentFrame() != nullptr ? currentFrame()->window : nullptr;
}

// The stretch of a game that fits its window as its project asks, which gives positions in the units of the game; null
// without one.
[[nodiscard]] const DisplayStretch* stretched() noexcept
{
    const DisplayStretch* const display = currentFrame() != nullptr ? currentFrame()->display : nullptr;
    return display != nullptr && display->enabled && window() != nullptr ? display : nullptr;
}

// Pixels of the window in one of the points the system gives the pointer and the fingers in.
[[nodiscard]] math::Vec2 pixelsPerPoint() noexcept
{
    const math::Extent2D points = window()->size();
    const math::Extent2D pixels = window()->pixelSize();
    return math::Vec2{points.width > 0 ? static_cast<float>(pixels.width) / static_cast<float>(points.width) : 1.0f,
                      points.height > 0 ? static_cast<float>(pixels.height) / static_cast<float>(points.height) : 1.0f};
}

// A point of the window as the system gives it, in the units of the game when it stretches.
[[nodiscard]] math::Vec2 inGame(math::Vec2 point) noexcept
{
    const DisplayStretch* const display = stretched();
    if (display == nullptr)
    {
        return point;
    }
    const math::Vec2 scale = pixelsPerPoint();
    return display->toGame(math::Vec2{point.x * scale.x, point.y * scale.y});
}

void apiMousePosition(float* values)
{
    const math::Vec2 position = input() != nullptr ? inGame(input()->mousePosition()) : math::Vec2{0.0f};
    values[0] = position.x;
    values[1] = position.y;
}

int apiIsMouseCaptured()
{
    return window() != nullptr && window()->isMouseCaptured() ? 1 : 0;
}

void apiSetMouseCaptured(int captured)
{
    if (window() != nullptr)
    {
        window()->setMouseCaptured(captured != 0);
    }
}

int apiMouseMode()
{
    return static_cast<int>(window() != nullptr ? window()->mouseMode() : platform::MouseMode::Visible);
}

int apiTouchCount()
{
    return input() != nullptr ? static_cast<int>(input()->touches().size()) : 0;
}

// A finger of the frame: its place and motion in `values`, and in `state` 1 when it was pressed, 2 lifted, 3 both.
int apiTouchAt(int index, std::uint64_t* id, float* values, int* state)
{
    if (input() == nullptr || index < 0 || static_cast<std::size_t>(index) >= input()->touches().size())
    {
        return 0;
    }
    const platform::Touch& touch = input()->touches()[static_cast<std::size_t>(index)];
    *id = touch.id;
    const math::Vec2 position = inGame(touch.position);
    // A motion, from where the finger was in the units of the game.
    const math::Vec2 delta = position - inGame(touch.position - touch.delta);
    values[0] = position.x;
    values[1] = position.y;
    values[2] = delta.x;
    values[3] = delta.y;
    *state = (touch.pressed ? 1 : 0) | (touch.released ? 2 : 0);
    return 1;
}

void apiSetMouseMode(int mode)
{
    if (window() != nullptr && mode >= 0 && mode <= static_cast<int>(platform::MouseMode::ConfinedHidden))
    {
        window()->setMouseMode(static_cast<platform::MouseMode>(mode));
    }
}

float apiTimeScale()
{
    return currentFrame() != nullptr && currentFrame()->timeScale != nullptr ? *currentFrame()->timeScale : 1.0f;
}

void apiSetTimeScale(float scale)
{
    if (currentFrame() != nullptr && currentFrame()->timeScale != nullptr)
    {
        *currentFrame()->timeScale = std::max(scale, 0.0f);
    }
}

void apiRequestQuit()
{
    if (currentFrame() != nullptr)
    {
        currentFrame()->quitRequested = true;
    }
}

void apiLoadScene(const UuidBytes* scene)
{
    if (currentFrame() != nullptr)
    {
        currentFrame()->sceneToLoad = asset::AssetId{toUuid(scene)};
    }
}

Entity apiInstantiatePrefab(void* scene, const UuidBytes* prefab, Entity parent)
{
    if (scene == nullptr)
    {
        return {};
    }
    const asset::AssetId id{toUuid(prefab)};
    core::Result<Entity> instance = scene::instantiatePrefab(*toScene(scene), id, optionalEntity(scene, parent));
    if (!instance)
    {
        DEVEX_LOG_ERROR("C#: cannot instantiate prefab {}: {}", id.uuid, instance.error());
        return {};
    }
    return *instance;
}

int apiFindAsset(const char* path, UuidBytes* asset)
{
    const asset::AssetSource* const assets = currentFrame() != nullptr ? currentFrame()->assets : nullptr;
    const std::optional<asset::AssetId> found =
        assets != nullptr && path != nullptr ? assets->findByPath(path) : std::nullopt;
    writeUuid(found ? found->uuid : core::Uuid{}, asset);
    return found ? 1 : 0;
}

void apiWindowSize(float* values)
{
    // The size of the game in its own units when it stretches, as Godot gives that of its viewport.
    if (const DisplayStretch* const display = stretched())
    {
        values[0] = display->logicalSize.x;
        values[1] = display->logicalSize.y;
        return;
    }
    const math::Extent2D size = window() != nullptr ? window()->pixelSize() : math::Extent2D{};
    values[0] = static_cast<float>(size.width);
    values[1] = static_cast<float>(size.height);
}

// The size of the image the pointer moves over, in what its position counts.
[[nodiscard]] math::Vec2 pointerArea() noexcept
{
    if (const DisplayStretch* const display = stretched())
    {
        return display->logicalSize;
    }
    const math::Extent2D size = window() != nullptr ? window()->size() : math::Extent2D{};
    return {static_cast<float>(std::max(size.width, 1U)), static_cast<float>(std::max(size.height, 1U))};
}

void apiPrimaryCamera(void* scene, Entity* camera)
{
    *camera = scene != nullptr ? primaryCamera(*toScene(scene)) : Entity{};
}

void apiScreenToWorld(void* scene, const math::Vec2* point, float z, math::Vec3* found)
{
    *found = math::Vec3{0.0f, 0.0f, z};
    if (scene == nullptr || currentFrame() == nullptr)
    {
        return;
    }
    scene::Scene& shown = *toScene(scene);
    if (const std::optional<math::Vec3> place = imageToWorld(shown, *point / pointerArea(), z, currentFrame()->view))
    {
        *found = *place;
    }
    else if (const Entity camera = primaryCamera(shown); camera.isValid())
    {
        *found = math::Vec3(shown.get<scene::WorldTransform>(camera).matrix[3]);
    }
}

int apiWorldToScreen(void* scene, const math::Vec3* point, math::Vec2* found)
{
    const std::optional<math::Vec2> place =
        scene != nullptr && currentFrame() != nullptr ? worldToImage(*toScene(scene), *point, currentFrame()->view) : std::nullopt;
    *found = place ? *place * pointerArea() : math::Vec2{0.0f};
    return place ? 1 : 0;
}

[[nodiscard]] physics::PhysicsWorld* physicsWorld() noexcept
{
    return currentFrame() != nullptr ? currentFrame()->physics : nullptr;
}

[[nodiscard]] std::uint16_t layerMask(std::uint32_t layers) noexcept
{
    return static_cast<std::uint16_t>(layers & physics::allLayers);
}

int apiRaycast(const math::Vec3* origin, const math::Vec3* direction, float maxDistance, std::uint32_t layers,
               Entity ignore, physics::RayHit* hit)
{
    const std::optional<physics::RayHit> found =
        physicsWorld() != nullptr
            ? physicsWorld()->raycast(*origin, *direction, maxDistance, layerMask(layers), optionalEntity(ignore))
            : std::nullopt;
    if (found)
    {
        *hit = *found;
    }
    return found ? 1 : 0;
}

int apiSphereCast(const math::Vec3* origin, float radius, const math::Vec3* direction, float maxDistance,
                  std::uint32_t layers, Entity ignore, physics::RayHit* hit)
{
    const std::optional<physics::RayHit> found =
        physicsWorld() != nullptr
            ? physicsWorld()->sphereCast(*origin, radius, *direction, maxDistance, layerMask(layers),
                                         optionalEntity(ignore))
            : std::nullopt;
    if (found)
    {
        *hit = *found;
    }
    return found ? 1 : 0;
}

int apiOverlapSphere(const math::Vec3* center, float radius, std::uint32_t layers, Entity ignore,
                     const Entity** entities)
{
    // Kept until the next query, while C# copies it.
    static std::vector<Entity> found;
    found = physicsWorld() != nullptr
                ? physicsWorld()->overlapSphere(*center, radius, layerMask(layers), optionalEntity(ignore))
                : std::vector<Entity>{};
    *entities = found.data();
    return static_cast<int>(found.size());
}

void apiAddForce(Entity entity, const math::Vec3* force)
{
    if (physicsWorld() != nullptr)
    {
        physicsWorld()->addForce(entity, *force);
    }
}

void apiAddTorque(Entity entity, const math::Vec3* torque)
{
    if (physicsWorld() != nullptr)
    {
        physicsWorld()->addTorque(entity, *torque);
    }
}

void apiAddImpulse(Entity entity, const math::Vec3* impulse)
{
    if (physicsWorld() != nullptr)
    {
        physicsWorld()->addImpulse(entity, *impulse);
    }
}

void apiAddImpulseAt(Entity entity, const math::Vec3* impulse, const math::Vec3* point)
{
    if (physicsWorld() != nullptr)
    {
        physicsWorld()->addImpulseAt(entity, *impulse, *point);
    }
}

[[nodiscard]] physics2d::Physics2DWorld* physics2dWorld() noexcept
{
    return currentFrame() != nullptr ? currentFrame()->physics2d : nullptr;
}

// The contacts of both worlds, which C# sees as one list.
int apiContacts(const physics::Contact** contacts)
{
    const std::span<const physics::Contact> contacts3d =
        physicsWorld() != nullptr ? physicsWorld()->contacts() : std::span<const physics::Contact>{};
    const std::span<const physics2d::Contact> contacts2d =
        physics2dWorld() != nullptr ? physics2dWorld()->contacts() : std::span<const physics2d::Contact>{};
    if (contacts2d.empty())
    {
        *contacts = contacts3d.data();
        return static_cast<int>(contacts3d.size());
    }
    // Kept until the next call, while C# reads it.
    static std::vector<physics::Contact> merged;
    merged.assign(contacts3d.begin(), contacts3d.end());
    for (const physics2d::Contact& contact : contacts2d)
    {
        merged.push_back({contact.phase == physics2d::ContactPhase::Begin ? physics::ContactPhase::Begin : physics::ContactPhase::End,
                          contact.first, contact.second, contact.trigger});
    }
    *contacts = merged.data();
    return static_cast<int>(merged.size());
}

// The joints of both worlds that broke, which C# sees as one list.
int apiBrokenJoints(const physics::JointBreak** joints)
{
    const std::span<const physics::JointBreak> joints3d =
        physicsWorld() != nullptr ? physicsWorld()->brokenJoints() : std::span<const physics::JointBreak>{};
    const std::span<const physics2d::JointBreak> joints2d =
        physics2dWorld() != nullptr ? physics2dWorld()->brokenJoints() : std::span<const physics2d::JointBreak>{};
    // Kept until the next call, while C# reads it.
    static std::vector<physics::JointBreak> merged;
    merged.assign(joints3d.begin(), joints3d.end());
    for (const physics2d::JointBreak& joint : joints2d)
    {
        merged.push_back({joint.joint, joint.bodyA, joint.bodyB});
    }
    *joints = merged.data();
    return static_cast<int>(merged.size());
}

int apiRaycast2D(const math::Vec2* origin, const math::Vec2* direction, float maxDistance, std::uint32_t layers,
                 Entity ignore, physics2d::RayHit* hit)
{
    const std::optional<physics2d::RayHit> found =
        physics2dWorld() != nullptr
            ? physics2dWorld()->raycast(*origin, *direction, maxDistance, layerMask(layers), optionalEntity(ignore))
            : std::nullopt;
    if (found)
    {
        *hit = *found;
    }
    return found ? 1 : 0;
}

int apiOverlapCircle2D(const math::Vec2* center, float radius, std::uint32_t layers, Entity ignore,
                       const Entity** entities)
{
    // Kept until the next query, while C# copies it.
    static std::vector<Entity> found;
    found = physics2dWorld() != nullptr
                ? physics2dWorld()->overlapCircle(*center, radius, layerMask(layers), optionalEntity(ignore))
                : std::vector<Entity>{};
    *entities = found.data();
    return static_cast<int>(found.size());
}

void apiAddForce2D(Entity entity, const math::Vec2* force)
{
    if (physics2dWorld() != nullptr)
    {
        physics2dWorld()->addForce(entity, *force);
    }
}

void apiAddTorque2D(Entity entity, float torque)
{
    if (physics2dWorld() != nullptr)
    {
        physics2dWorld()->addTorque(entity, torque);
    }
}

void apiAddImpulse2D(Entity entity, const math::Vec2* impulse)
{
    if (physics2dWorld() != nullptr)
    {
        physics2dWorld()->addImpulse(entity, *impulse);
    }
}

[[nodiscard]] net::Multiplayer* multiplayer() noexcept
{
    return currentFrame() != nullptr ? currentFrame()->multiplayer : nullptr;
}

int apiMultiplayerHost(int port, int maxClients)
{
    if (multiplayer() == nullptr)
    {
        return 0;
    }
    const core::Result<void> started = multiplayer()->host(static_cast<std::uint16_t>(port), static_cast<std::uint32_t>(std::max(maxClients, 1)));
    if (!started)
    {
        DEVEX_LOG_ERROR("{}", started.error());
    }
    return started ? 1 : 0;
}

int apiMultiplayerJoin(const char* address, int port)
{
    if (multiplayer() == nullptr || address == nullptr)
    {
        return 0;
    }
    const core::Result<void> started = multiplayer()->join(address, static_cast<std::uint16_t>(port));
    if (!started)
    {
        DEVEX_LOG_ERROR("{}", started.error());
    }
    return started ? 1 : 0;
}

void apiMultiplayerLeave()
{
    if (multiplayer() != nullptr)
    {
        multiplayer()->leave();
    }
}

int apiMultiplayerState()
{
    return multiplayer() != nullptr ? static_cast<int>(multiplayer()->state()) : 0;
}

int apiMultiplayerIsHost()
{
    return multiplayer() != nullptr && multiplayer()->isHost() ? 1 : 0;
}

std::uint32_t apiMultiplayerLocalPeer()
{
    return multiplayer() != nullptr ? multiplayer()->localPeer() : 0;
}

// How many other players there are, those that fit being written.
int apiMultiplayerPeers(std::uint32_t* peers, int capacity)
{
    if (multiplayer() == nullptr)
    {
        return 0;
    }
    const std::span<const net::PeerId> all = multiplayer()->peers();
    for (std::size_t index = 0; index < all.size() && std::cmp_less(index, capacity); ++index)
    {
        peers[index] = all[index];
    }
    return static_cast<int>(all.size());
}

// An event of this frame, by its place among them; 0 past the last.
int apiMultiplayerEvent(int index, int* kind, std::uint32_t* peer)
{
    if (multiplayer() == nullptr || index < 0 || std::cmp_greater_equal(index, multiplayer()->events().size()))
    {
        return 0;
    }
    const net::NetworkEvent& event = multiplayer()->events()[static_cast<std::size_t>(index)];
    *kind = static_cast<int>(event.kind);
    *peer = event.peer;
    return 1;
}

// The size of what an event carries, which it copies as far as there is room.
int apiMultiplayerEventBytes(int index, std::byte* bytes, int capacity)
{
    if (multiplayer() == nullptr || index < 0 || std::cmp_greater_equal(index, multiplayer()->events().size()))
    {
        return 0;
    }
    const std::vector<std::byte>& carried = multiplayer()->events()[static_cast<std::size_t>(index)].bytes;
    if (bytes != nullptr && capacity > 0)
    {
        std::ranges::copy_n(carried.begin(), static_cast<std::ptrdiff_t>(std::min(carried.size(), static_cast<std::size_t>(capacity))), bytes);
    }
    return static_cast<int>(carried.size());
}

// 1 any player may call, 2 it also runs on the game that calls, 4 it arrives for sure: DeclareRpcs in Rpc.cs.
void apiMultiplayerDeclareRpc(const char* name, int flags)
{
    if (multiplayer() != nullptr)
    {
        multiplayer()->declareRpc(name, {.anyPeer = (flags & 1) != 0, .callLocal = (flags & 2) != 0, .reliable = (flags & 4) != 0});
    }
}

int apiMultiplayerSendRpc(std::uint32_t to, const std::byte* bytes, int length)
{
    return multiplayer() != nullptr && multiplayer()->sendRpc(to, std::span(bytes, static_cast<std::size_t>(length))) ? 1 : 0;
}

void apiMultiplayerLoopbackRpc(const std::byte* bytes, int length)
{
    if (multiplayer() != nullptr)
    {
        multiplayer()->loopbackRpc(std::span(bytes, static_cast<std::size_t>(length)));
    }
}

void apiMultiplayerSetAuthority(void* scene, Entity entity, std::uint32_t peer)
{
    if (multiplayer() != nullptr && scene != nullptr)
    {
        setAuthority(*toScene(scene), *multiplayer(), entity, peer);
    }
}

std::uint32_t apiMultiplayerAuthority(const UuidBytes* entity)
{
    return multiplayer() != nullptr ? multiplayer()->authority(toUuid(entity)) : net::hostPeer;
}

std::uint32_t apiMultiplayerTestInstance()
{
    return multiplayer() != nullptr ? multiplayer()->testInstance() : 0;
}

float apiPathLength(void* scene, Entity entity)
{
    return scene != nullptr ? pathLength(*toScene(scene), entity) : 0.0f;
}

void apiPathPositionAt(void* scene, Entity entity, float distance, math::Vec3* position)
{
    *position = scene != nullptr ? pathPositionAt(*toScene(scene), entity, distance) : math::Vec3{0.0f};
}

void apiPathDirectionAt(void* scene, Entity entity, float distance, math::Vec3* direction)
{
    *direction = scene != nullptr ? pathDirectionAt(*toScene(scene), entity, distance) : math::Vec3{0.0f, 0.0f, -1.0f};
}

[[nodiscard]] scene::GridMap* gridOf(void* scene, Entity entity)
{
    return scene != nullptr && toScene(scene)->isAlive(entity) ? toScene(scene)->tryGet<scene::GridMap>(entity) : nullptr;
}

[[nodiscard]] math::Mat4 worldMatrixOf(void* scene, Entity entity)
{
    const scene::WorldTransform* const world = toScene(scene)->tryGet<scene::WorldTransform>(entity);
    return world != nullptr ? world->matrix : math::Mat4{1.0f};
}

void apiGridSet(void* scene, Entity entity, const math::IVec3* cell, int piece, int rotation)
{
    if (scene::GridMap* const grid = gridOf(scene, entity))
    {
        scene::setGridCell(*grid, *cell, piece, rotation);
    }
}

int apiGridRemove(void* scene, Entity entity, const math::IVec3* cell)
{
    scene::GridMap* const grid = gridOf(scene, entity);
    return grid != nullptr && scene::removeGridCell(*grid, *cell) ? 1 : 0;
}

int apiGridGet(void* scene, Entity entity, const math::IVec3* cell, int* piece, int* rotation)
{
    const scene::GridMap* const grid = gridOf(scene, entity);
    const std::optional<scene::GridCell> found = grid != nullptr ? scene::findGridCell(*grid, *cell) : std::nullopt;
    *piece = found ? found->piece : -1;
    *rotation = found ? found->rotation : 0;
    return found ? 1 : 0;
}

void apiGridCellAt(void* scene, Entity entity, const math::Vec3* position, math::IVec3* cell)
{
    const scene::GridMap* const grid = gridOf(scene, entity);
    *cell = grid != nullptr ? scene::gridCellAt(*grid, math::Vec3(math::inverse(worldMatrixOf(scene, entity)) * math::Vec4(*position, 1.0f))) : math::IVec3{0};
}

void apiGridPositionOf(void* scene, Entity entity, const math::IVec3* cell, math::Vec3* position)
{
    const scene::GridMap* const grid = gridOf(scene, entity);
    *position = grid != nullptr ? math::Vec3(worldMatrixOf(scene, entity) * math::Vec4(scene::gridCellPosition(*grid, *cell), 1.0f)) : math::Vec3{0.0f};
}

float apiPathClosestDistance(void* scene, Entity entity, const math::Vec3* position)
{
    return scene != nullptr ? pathClosestDistance(*toScene(scene), entity, *position) : 0.0f;
}

[[nodiscard]] audio::AudioWorld* audioWorld() noexcept
{
    return currentFrame() != nullptr ? currentFrame()->audio : nullptr;
}

void apiPlaySound(void* scene, Entity entity)
{
    if (audioWorld() != nullptr && scene != nullptr)
    {
        audioWorld()->play(*toScene(scene), entity);
    }
}

void apiStopSound(Entity entity)
{
    if (audioWorld() != nullptr)
    {
        audioWorld()->stop(entity);
    }
}

void apiPauseSound(Entity entity)
{
    if (audioWorld() != nullptr)
    {
        audioWorld()->pause(entity);
    }
}

void apiResumeSound(Entity entity)
{
    if (audioWorld() != nullptr)
    {
        audioWorld()->resume(entity);
    }
}

int apiIsSoundPlaying(Entity entity)
{
    return audioWorld() != nullptr && audioWorld()->isPlaying(entity) ? 1 : 0;
}

void apiPlayOneShot(const UuidBytes* clip, const math::Vec3* position, float volume, std::uint32_t group, int spatial)
{
    if (audioWorld() != nullptr)
    {
        audioWorld()->playOneShot(asset::AssetId{toUuid(clip)}, *position, volume, group, spatial != 0);
    }
}

// "Master" is the volume of every group together.
[[nodiscard]] bool isMaster(std::string_view group) noexcept
{
    return group == "Master";
}

float apiGroupVolume(const char* group)
{
    if (audioWorld() == nullptr || group == nullptr)
    {
        return 1.0f;
    }
    audio::AudioEngine& engine = audioWorld()->engine();
    if (isMaster(group))
    {
        return engine.masterVolume();
    }
    const std::optional<std::uint32_t> index = engine.findGroup(group);
    return index ? engine.groupVolume(*index) : -1.0f;
}

// The bus of a name, Master as AudioEngine::masterBus; none for a name the project does not have.
[[nodiscard]] std::optional<std::uint32_t> busOf(const char* bus)
{
    if (audioWorld() == nullptr || bus == nullptr)
    {
        return std::nullopt;
    }
    return isMaster(bus) ? std::optional(audio::AudioEngine::masterBus) : audioWorld()->engine().findGroup(bus);
}

// -1 for a bus the project does not have; Master is never muted, its volume is.
int apiBusMute(const char* bus)
{
    const std::optional<std::uint32_t> found = busOf(bus);
    if (!found)
    {
        return audioWorld() == nullptr ? 0 : -1;
    }
    return *found != audio::AudioEngine::masterBus && audioWorld()->engine().busMute(*found) ? 1 : 0;
}

int apiSetBusMute(const char* bus, int mute)
{
    const std::optional<std::uint32_t> found = busOf(bus);
    if (!found || *found == audio::AudioEngine::masterBus)
    {
        return audioWorld() == nullptr ? 1 : 0;
    }
    audioWorld()->engine().setBusMute(*found, mute != 0);
    return 1;
}

// -1 for a bus the project does not have, or an effect it has not.
int apiBusEffectEnabled(const char* bus, int effect)
{
    const std::optional<std::uint32_t> found = busOf(bus);
    if (!found)
    {
        return audioWorld() == nullptr ? 0 : -1;
    }
    const asset::AudioSettings& settings = audioWorld()->engine().settings();
    const std::size_t count = *found == audio::AudioEngine::masterBus ? settings.masterEffects.size()
                              : *found < settings.buses.size()          ? settings.buses[*found].effects.size()
                                                                        : 0;
    if (effect < 0 || static_cast<std::size_t>(effect) >= count)
    {
        return -1;
    }
    return audioWorld()->engine().busEffectEnabled(*found, static_cast<std::size_t>(effect)) ? 1 : 0;
}

int apiSetBusEffectEnabled(const char* bus, int effect, int enabled)
{
    if (apiBusEffectEnabled(bus, effect) < 0)
    {
        return 0;
    }
    if (audioWorld() != nullptr)
    {
        audioWorld()->engine().setBusEffectEnabled(*busOf(bus), static_cast<std::size_t>(effect), enabled != 0);
    }
    return 1;
}

int apiSetGroupVolume(const char* group, float volume)
{
    if (audioWorld() == nullptr || group == nullptr)
    {
        return 1;
    }
    audio::AudioEngine& engine = audioWorld()->engine();
    if (isMaster(group))
    {
        engine.setMasterVolume(volume);
        return 1;
    }
    const std::optional<std::uint32_t> index = engine.findGroup(group);
    if (index)
    {
        engine.setGroupVolume(*index, volume);
    }
    return index ? 1 : 0;
}

[[nodiscard]] animation::AnimationWorld* animationWorld() noexcept
{
    return currentFrame() != nullptr ? currentFrame()->animation : nullptr;
}

void apiPlayAnimation(void* scene, Entity entity, const UuidBytes* clip, float fade)
{
    if (animationWorld() != nullptr && scene != nullptr)
    {
        animationWorld()->play(*toScene(scene), entity, asset::AssetId{toUuid(clip)}, fade);
    }
}

void apiStopAnimation(Entity entity)
{
    if (animationWorld() != nullptr)
    {
        animationWorld()->stop(entity);
    }
}

void apiPauseAnimation(Entity entity)
{
    if (animationWorld() != nullptr)
    {
        animationWorld()->pause(entity);
    }
}

void apiResumeAnimation(Entity entity)
{
    if (animationWorld() != nullptr)
    {
        animationWorld()->resume(entity);
    }
}

int apiIsAnimationPlaying(Entity entity)
{
    return animationWorld() != nullptr && animationWorld()->isPlaying(entity) ? 1 : 0;
}

float apiAnimationTime(Entity entity)
{
    return animationWorld() != nullptr ? animationWorld()->time(entity) : 0.0f;
}

void apiSetAnimationTime(void* scene, Entity entity, float seconds)
{
    if (animationWorld() != nullptr && scene != nullptr)
    {
        animationWorld()->setTime(*toScene(scene), entity, seconds);
    }
}

// What C# sets on a state machine: 0 a float, 1 an integer, 2 a bool, 3 sets a trigger, 4 resets it.
void apiSetAnimatorParameter(Entity entity, const char* name, int kind, float value)
{
    animation::AnimationWorld* const world = animationWorld();
    if (world == nullptr || name == nullptr)
    {
        return;
    }
    switch (kind)
    {
    case 0:
        world->setFloat(entity, name, value);
        break;
    case 1:
        world->setInteger(entity, name, static_cast<std::int32_t>(std::lround(value)));
        break;
    case 2:
        world->setBool(entity, name, value != 0.0f);
        break;
    case 3:
        world->setTrigger(entity, name);
        break;
    default:
        world->resetTrigger(entity, name);
        break;
    }
}

// An event an animation passed, as C# reads it: its name stays the world's until the next update.
struct NativeAnimationEvent
{
    Entity entity;
    const char* name;
};

// Into a list kept until the next call, while C# reads it.
int giveAnimationEvents(std::span<const animation::FiredAnimationEvent> events, std::vector<NativeAnimationEvent>& kept,
                        const NativeAnimationEvent** given)
{
    kept.clear();
    for (const animation::FiredAnimationEvent& event : events)
    {
        kept.push_back({event.entity, event.name.c_str()});
    }
    *given = kept.data();
    return static_cast<int>(kept.size());
}

int apiAnimationEvents(const NativeAnimationEvent** events)
{
    static std::vector<NativeAnimationEvent> passed;
    return giveAnimationEvents(animationWorld() != nullptr ? animationWorld()->events() : std::span<const animation::FiredAnimationEvent>{},
                               passed, events);
}

int apiFinishedAnimations(const NativeAnimationEvent** finished)
{
    static std::vector<NativeAnimationEvent> ended;
    return giveAnimationEvents(animationWorld() != nullptr ? animationWorld()->finished() : std::span<const animation::FiredAnimationEvent>{},
                               ended, finished);
}

int apiAnimatorParameter(Entity entity, const char* name, float* value)
{
    const std::optional<float> found =
        animationWorld() != nullptr && name != nullptr ? animationWorld()->parameter(entity, name) : std::nullopt;
    *value = found.value_or(0.0f);
    return found ? 1 : 0;
}

[[nodiscard]] navigation::NavigationWorld* navigationWorld() noexcept
{
    return currentFrame() != nullptr ? currentFrame()->navigation : nullptr;
}

int apiNavSetDestination(Entity agent, const math::Vec3* destination)
{
    return navigationWorld() != nullptr && navigationWorld()->setDestination(agent, *destination) ? 1 : 0;
}

void apiNavStop(Entity agent)
{
    if (navigationWorld() != nullptr)
    {
        navigationWorld()->stop(agent);
    }
}

int apiNavHasDestination(Entity agent)
{
    return navigationWorld() != nullptr && navigationWorld()->hasDestination(agent) ? 1 : 0;
}

float apiNavRemainingDistance(Entity agent)
{
    return navigationWorld() != nullptr ? navigationWorld()->remainingDistance(agent) : 0.0f;
}

int apiNavFindPath(const math::Vec3* from, const math::Vec3* to, const math::Vec3** corners)
{
    // Kept until the next query, while C# copies it.
    static std::vector<math::Vec3> found;
    found = navigationWorld() != nullptr ? navigationWorld()->findPath(*from, *to) : std::vector<math::Vec3>{};
    *corners = found.data();
    return static_cast<int>(found.size());
}

int apiNavSamplePosition(const math::Vec3* point, float maxDistance, math::Vec3* position)
{
    const std::optional<math::Vec3> found =
        navigationWorld() != nullptr ? navigationWorld()->samplePosition(*point, maxDistance) : std::nullopt;
    *position = found.value_or(*point);
    return found ? 1 : 0;
}

int apiNavRaycast(const math::Vec3* from, const math::Vec3* to, math::Vec3* position, math::Vec3* normal)
{
    const std::optional<navigation::NavHit> hit =
        navigationWorld() != nullptr ? navigationWorld()->raycast(*from, *to) : std::nullopt;
    *position = hit ? hit->position : *to;
    *normal = hit ? hit->normal : math::Vec3{0.0f};
    return hit ? 1 : 0;
}

const char* apiAnimatorState(Entity entity, float* normalizedTime)
{
    // Kept until the next call, while C# copies it.
    static std::string state;
    state = animationWorld() != nullptr ? std::string(animationWorld()->state(entity)) : std::string{};
    *normalizedTime = animationWorld() != nullptr ? animationWorld()->stateTime(entity) : 0.0f;
    return state.c_str();
}

void apiSetAnimatorLayerWeight(Entity entity, const char* layer, float weight)
{
    if (animationWorld() != nullptr && layer != nullptr)
    {
        animationWorld()->setLayerWeight(entity, layer, weight);
    }
}

int apiAnimatorLayerWeight(Entity entity, const char* layer, float* weight)
{
    const std::optional<float> found =
        animationWorld() != nullptr && layer != nullptr ? animationWorld()->layerWeight(entity, layer) : std::nullopt;
    *weight = found.value_or(0.0f);
    return found ? 1 : 0;
}

const char* apiAnimatorLayerState(Entity entity, const char* layer, float* normalizedTime)
{
    // Kept until the next call, while C# copies it.
    static std::string state;
    const std::string_view name = layer != nullptr ? std::string_view(layer) : std::string_view{};
    state = animationWorld() != nullptr ? std::string(animationWorld()->state(entity, name)) : std::string{};
    *normalizedTime = animationWorld() != nullptr ? animationWorld()->stateTime(entity, name) : 0.0f;
    return state.c_str();
}

[[nodiscard]] ui::UiWorld* uiWorld() noexcept
{
    return currentFrame() != nullptr ? currentFrame()->ui : nullptr;
}

int apiUiClickedAction(const char* action)
{
    return uiWorld() != nullptr && action != nullptr && uiWorld()->wasClicked(action) ? 1 : 0;
}

int apiUiClickedEntity(Entity entity)
{
    return uiWorld() != nullptr && uiWorld()->wasClicked(entity) ? 1 : 0;
}

int apiUiCancelled()
{
    return uiWorld() != nullptr && uiWorld()->wasCancelled() ? 1 : 0;
}

Entity apiUiHovered()
{
    return uiWorld() != nullptr ? uiWorld()->hovered() : Entity{};
}

Entity apiUiFocused()
{
    return uiWorld() != nullptr ? uiWorld()->focused() : Entity{};
}

void apiUiSetFocus(void* scene, Entity entity)
{
    if (uiWorld() != nullptr && scene != nullptr)
    {
        uiWorld()->setFocus(*toScene(scene), entity);
    }
}

int apiUiPointerOverInterface()
{
    return uiWorld() != nullptr && uiWorld()->pointerOverInterface() ? 1 : 0;
}

int apiUiChangedAction(const char* action)
{
    return uiWorld() != nullptr && action != nullptr && uiWorld()->wasChanged(action) ? 1 : 0;
}

int apiUiSubmittedAction(const char* action)
{
    return uiWorld() != nullptr && action != nullptr && uiWorld()->wasSubmitted(action) ? 1 : 0;
}

Entity apiUiEditedField()
{
    return uiWorld() != nullptr ? uiWorld()->editedField() : Entity{};
}

void apiUiOpenPopup(void* scene, Entity popup, const math::Vec2* at)
{
    if (uiWorld() != nullptr && scene != nullptr)
    {
        uiWorld()->openPopup(*toScene(scene), popup, at != nullptr ? std::optional(*at) : std::nullopt);
    }
}

void apiUiClosePopup(void* scene, Entity popup)
{
    if (uiWorld() != nullptr && scene != nullptr)
    {
        uiWorld()->closePopup(*toScene(scene), popup);
    }
}

int apiUiPopupOpen(void* scene, Entity popup)
{
    return uiWorld() != nullptr && scene != nullptr && uiWorld()->isPopupOpen(*toScene(scene), popup) ? 1 : 0;
}

Entity apiUiContextTarget()
{
    return uiWorld() != nullptr ? uiWorld()->contextTarget() : Entity{};
}

int apiUiDoubleClickedAction(const char* action)
{
    return uiWorld() != nullptr && action != nullptr && uiWorld()->wasDoubleClicked(action) ? 1 : 0;
}

int apiUiDoubleClickedEntity(Entity entity)
{
    return uiWorld() != nullptr && uiWorld()->wasDoubleClicked(entity) ? 1 : 0;
}

int apiUiDroppedAction(const char* action)
{
    return uiWorld() != nullptr && action != nullptr && uiWorld()->wasDropped(action) ? 1 : 0;
}

int apiUiDroppedEntity(Entity target)
{
    return uiWorld() != nullptr && uiWorld()->wasDropped(target) ? 1 : 0;
}

// The last drop, whose strings live in the interface world until its next update.
const ui::Drop* lastDrop()
{
    return uiWorld() != nullptr ? uiWorld()->dropped() : nullptr;
}

Entity apiUiDropSource()
{
    return lastDrop() != nullptr ? lastDrop()->source : Entity{};
}

Entity apiUiDropTarget()
{
    return lastDrop() != nullptr ? lastDrop()->target : Entity{};
}

const char* apiUiDropType()
{
    return lastDrop() != nullptr ? lastDrop()->type.c_str() : "";
}

const char* apiUiDropData()
{
    return lastDrop() != nullptr ? lastDrop()->data.c_str() : "";
}

void apiUiDropPosition(math::Vec2* at)
{
    if (at != nullptr)
    {
        *at = lastDrop() != nullptr ? lastDrop()->at : math::Vec2{0.5f};
    }
}

Entity apiUiCarried()
{
    const ui::Carried* const carried = uiWorld() != nullptr ? uiWorld()->carried() : nullptr;
    return carried != nullptr ? carried->source : Entity{};
}

int apiUiPlotValueAt(void* scene, Entity plot)
{
    return uiWorld() != nullptr && scene != nullptr ? uiWorld()->plotValueAt(*toScene(scene), plot) : -1;
}

// The runs C# gives an area, from characters of its C# string to bytes of its text: their ends are
// sorted once and found in a single walk over the text, those past its end at its end. The colours
// are drawn in the order of the text, whatever the order they came in.
[[nodiscard]] std::vector<ui::TextSpan> textSpansOf(std::string_view text, const NativeTextSpan* given, int count)
{
    std::vector<ui::TextSpan> spans;
    if (given == nullptr || count <= 0)
    {
        return spans;
    }
    spans.reserve(static_cast<std::size_t>(count));
    for (const NativeTextSpan& span : std::span(given, static_cast<std::size_t>(count)))
    {
        if (span.end > span.start && span.end > 0)
        {
            spans.push_back({.begin = static_cast<std::size_t>(std::max(span.start, 0)), .end = static_cast<std::size_t>(span.end), .color = span.color});
        }
    }
    std::vector<std::size_t*> ends;
    ends.reserve(spans.size() * 2);
    for (ui::TextSpan& span : spans)
    {
        ends.push_back(&span.begin);
        ends.push_back(&span.end);
    }
    std::ranges::sort(ends, {}, [](const std::size_t* end) { return *end; });
    std::size_t byte = 0;
    std::size_t character = 0;
    for (std::size_t* const end : ends)
    {
        while (character < *end && byte < text.size())
        {
            const auto lead = static_cast<unsigned char>(text[byte]);
            const std::size_t length = lead < 0xC0 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
            byte = std::min(byte + length, text.size());
            // A letter beyond the first plane is two characters of a C# string.
            character += length == 4 ? 2 : 1;
        }
        *end = byte;
    }
    std::ranges::sort(spans, {}, &ui::TextSpan::begin);
    return spans;
}

void apiUiSetTextSpans(void* scene, Entity area, int behind, const NativeTextSpan* spans, int count)
{
    const scene::Scene* const shown = toScene(scene);
    const auto* const text = uiWorld() != nullptr && shown != nullptr && shown->isAlive(area) ? shown->tryGet<scene::UiText>(area) : nullptr;
    if (text == nullptr)
    {
        return;
    }
    std::vector<ui::TextSpan> converted = textSpansOf(text->text, spans, count);
    if (behind != 0)
    {
        uiWorld()->setTextHighlights(*shown, area, std::move(converted));
    }
    else
    {
        uiWorld()->setTextSpans(*shown, area, std::move(converted));
    }
}

void apiUiSetTextMarks(void* scene, Entity area, const NativeTextLineMark* marks, int count)
{
    if (uiWorld() == nullptr || scene == nullptr)
    {
        return;
    }
    std::vector<ui::TextLineMark> kept;
    if (marks != nullptr && count > 0)
    {
        for (const NativeTextLineMark& mark : std::span(marks, static_cast<std::size_t>(count)))
        {
            if (mark.line >= 0)
            {
                kept.push_back({.line = static_cast<std::uint32_t>(mark.line), .color = mark.color});
            }
        }
    }
    uiWorld()->setTextMarks(*toScene(scene), area, std::move(kept));
}

void apiUiVisibleTextLines(void* scene, Entity area, int* first, int* count)
{
    const auto [from, shown] =
        uiWorld() != nullptr && scene != nullptr ? uiWorld()->visibleTextLines(*toScene(scene), area) : std::pair<std::size_t, std::size_t>{0, 0};
    if (first != nullptr)
    {
        *first = static_cast<int>(from);
    }
    if (count != nullptr)
    {
        *count = static_cast<int>(shown);
    }
}

int apiProfileEnabled()
{
    return core::profiler::isEnabled() ? 1 : 0;
}

void apiProfileBegin(const char* name)
{
    // Names come from C# as text: the profiler keeps each one once.
    if (name != nullptr && core::profiler::isEnabled())
    {
        core::profiler::beginZone(core::profiler::intern(name));
    }
}

void apiProfileEnd()
{
    core::profiler::endZone();
}

void apiLoadSceneInBackground(const UuidBytes* scene)
{
    if (currentFrame() != nullptr)
    {
        currentFrame()->sceneToLoadInBackground = asset::AssetId{toUuid(scene)};
    }
}

float apiSceneLoadingProgress()
{
    return currentFrame() != nullptr ? currentFrame()->loadingProgress : -1.0f;
}

void apiPreloadAsset(const UuidBytes* asset)
{
    if (currentFrame() != nullptr && currentFrame()->assetManager != nullptr)
    {
        currentFrame()->assetManager->preload(asset::AssetId{toUuid(asset)});
    }
}

int apiIsAssetReady(const UuidBytes* asset)
{
    AssetManager* const assets = currentFrame() != nullptr ? currentFrame()->assetManager : nullptr;
    return assets == nullptr || assets->isReady(asset::AssetId{toUuid(asset)}) ? 1 : 0;
}

// A message C# reads before the next call, on the thread of the game.
[[nodiscard]] const char* keepMessage(std::string message)
{
    static std::string kept;
    kept = std::move(message);
    return kept.c_str();
}

[[nodiscard]] AssetManager* assetManager() noexcept
{
    return currentFrame() != nullptr ? currentFrame()->assetManager : nullptr;
}

int apiSetShaderParameter(const UuidBytes* material, const char* name, const math::Vec4* value, const char** error)
{
    if (assetManager() == nullptr || name == nullptr)
    {
        *error = keepMessage("materials change only while the game plays");
        return 0;
    }
    const core::Result<void> set = assetManager()->setShaderParameter(asset::AssetId{toUuid(material)}, name, *value);
    if (!set)
    {
        *error = keepMessage(set.error().message);
    }
    return set ? 1 : 0;
}

int apiSetShaderTexture(const UuidBytes* material, const char* name, const UuidBytes* texture, const char** error)
{
    if (assetManager() == nullptr || name == nullptr)
    {
        *error = keepMessage("materials change only while the game plays");
        return 0;
    }
    const core::Result<void> set =
        assetManager()->setShaderTexture(asset::AssetId{toUuid(material)}, name, asset::AssetId{toUuid(texture)});
    if (!set)
    {
        *error = keepMessage(set.error().message);
    }
    return set ? 1 : 0;
}

int apiShaderParameter(const UuidBytes* material, const char* name, math::Vec4* value)
{
    const std::optional<math::Vec4> found =
        assetManager() != nullptr && name != nullptr ? assetManager()->shaderParameter(asset::AssetId{toUuid(material)}, name)
                                                     : std::nullopt;
    *value = found.value_or(math::Vec4{0.0f});
    return found ? 1 : 0;
}

int apiSetInstanceShaderParameter(void* scene, Entity entity, const char* name, const math::Vec4* value)
{
    return scene != nullptr && name != nullptr && scene::setInstanceShaderParameter(*toScene(scene), entity, name, *value) ? 1 : 0;
}

// The value the renderers of the entity give the uniform, else the default of the shader of their
// material.
int apiInstanceShaderParameter(void* scene, Entity entity, const char* name, math::Vec4* value)
{
    *value = math::Vec4{0.0f};
    if (scene == nullptr || name == nullptr)
    {
        return 0;
    }
    scene::Scene& edited = *toScene(scene);
    if (const std::optional<math::Vec4> given = scene::instanceShaderParameter(edited, entity, name))
    {
        *value = *given;
        return 1;
    }
    if (assetManager() == nullptr || !edited.isAlive(entity))
    {
        return 0;
    }
    for (const asset::AssetId material : {edited.has<scene::MeshRenderer>(entity) ? edited.get<scene::MeshRenderer>(entity).material : asset::AssetId{},
                                          edited.has<scene::SkinnedMeshRenderer>(entity) ? edited.get<scene::SkinnedMeshRenderer>(entity).material
                                                                                         : asset::AssetId{},
                                          edited.has<scene::SpriteRenderer>(entity) ? edited.get<scene::SpriteRenderer>(entity).material
                                                                                    : asset::AssetId{},
                                          edited.has<scene::Tilemap>(entity) ? edited.get<scene::Tilemap>(entity).material : asset::AssetId{},
                                          edited.has<scene::Line2D>(entity) ? edited.get<scene::Line2D>(entity).material : asset::AssetId{},
                                          edited.has<scene::Polygon2D>(entity) ? edited.get<scene::Polygon2D>(entity).material : asset::AssetId{}})
    {
        const std::shared_ptr<const asset::ShaderData> shader = material.isValid() ? assetManager()->materialShader(material) : nullptr;
        if (const asset::ShaderParameter* const uniform = shader != nullptr ? shader->findParameter(name) : nullptr; uniform != nullptr && uniform->instance)
        {
            *value = uniform->defaultValue;
            return 1;
        }
    }
    return 0;
}

int apiResetInstanceShaderParameter(void* scene, Entity entity, const char* name)
{
    return scene != nullptr && name != nullptr && scene::resetInstanceShaderParameter(*toScene(scene), entity, name) ? 1 : 0;
}

[[nodiscard]] InputActions* actions() noexcept
{
    return currentFrame() != nullptr ? currentFrame()->actions : nullptr;
}

// 0 for down, 1 for pressed, 2 for released; -1 for an action the project does not have.
int apiActionState(const char* action, int query)
{
    const InputActions* const input = actions();
    if (input == nullptr || action == nullptr || !input->hasAction(action))
    {
        return -1;
    }
    const bool state = query == 0 ? input->isDown(action) : query == 1 ? input->wasPressed(action) : input->wasReleased(action);
    return state ? 1 : 0;
}

int apiActionAxis(const char* action, float* value)
{
    const InputActions* const input = actions();
    if (input == nullptr || action == nullptr || !input->hasAction(action))
    {
        return 0;
    }
    *value = input->axis(action);
    return 1;
}

int apiActionVector(const char* action, float* values)
{
    const InputActions* const input = actions();
    if (input == nullptr || action == nullptr || !input->hasAction(action))
    {
        return 0;
    }
    const math::Vec2 vector = input->vector(action);
    values[0] = vector.x;
    values[1] = vector.y;
    return 1;
}

int apiSetInputContextActive(const char* context, int active)
{
    InputActions* const input = actions();
    return input != nullptr && context != nullptr && input->setContextActive(context, active != 0) ? 1 : 0;
}

// -1 for a context the project does not have.
int apiIsInputContextActive(const char* context)
{
    InputActions* const input = actions();
    if (input == nullptr || context == nullptr || !input->setContextActive(context, input->isContextActive(context)))
    {
        return -1;
    }
    return input->isContextActive(context) ? 1 : 0;
}

int apiBindingCount(const char* action)
{
    const InputActions* const input = actions();
    if (input == nullptr || action == nullptr || !input->hasAction(action))
    {
        return -1;
    }
    return static_cast<int>(input->bindingCount(action));
}

const char* apiBindingLabel(const char* action, int index)
{
    // Read by C# before the next call, on the thread of the game.
    static std::string label;
    const InputActions* const input = actions();
    label = input != nullptr && action != nullptr && index >= 0 ? input->bindingLabel(action, static_cast<std::size_t>(index))
                                                                : std::string();
    return label.c_str();
}

int apiListenForBinding(const char* action, int index)
{
    InputActions* const input = actions();
    return input != nullptr && action != nullptr && index >= 0 && input->listen(action, static_cast<std::size_t>(index)) ? 1 : 0;
}

int apiIsListeningForBinding()
{
    const InputActions* const input = actions();
    return input != nullptr && input->isListening() ? 1 : 0;
}

void apiStopListeningForBinding()
{
    if (InputActions* const input = actions())
    {
        input->stopListening();
    }
}

void apiResetBindings()
{
    if (InputActions* const input = actions())
    {
        input->resetBindings();
    }
}

// The kinds a C# field can have, as the runtime names them.
[[nodiscard]] std::optional<reflection::ValueKind> parseKind(std::string_view kind) noexcept
{
    using reflection::ValueKind;
    if (kind == "bool") return ValueKind::Bool;
    if (kind == "int") return ValueKind::Int32;
    if (kind == "uint") return ValueKind::UInt32;
    if (kind == "float") return ValueKind::Float;
    if (kind == "string") return ValueKind::String;
    if (kind == "vec2") return ValueKind::Vec2;
    if (kind == "vec3") return ValueKind::Vec3;
    if (kind == "vec4") return ValueKind::Vec4;
    if (kind == "quat") return ValueKind::Quat;
    if (kind == "uuid") return ValueKind::Uuid;
    if (kind == "asset") return ValueKind::AssetId;
    if (kind == "enum") return ValueKind::Enum;
    if (kind == "entity") return ValueKind::Entity;
    return std::nullopt;
}

[[nodiscard]] bool boolAttribute(const serialization::TextSection& section, std::string_view key)
{
    const serialization::TextValue* const value = section.findAttribute(key);
    return value != nullptr && serialization::asBool(*value).value_or(false);
}

[[nodiscard]] std::vector<std::string> splitValues(std::string_view text)
{
    std::vector<std::string> values;
    while (!text.empty())
    {
        const std::size_t comma = text.find(',');
        values.emplace_back(text.substr(0, comma));
        if (comma == std::string_view::npos)
        {
            break;
        }
        text.remove_prefix(comma + 1);
    }
    return values;
}

// A [field] section of the types C# describes.
[[nodiscard]] std::optional<scene::DynamicField> parseField(const serialization::TextSection& section)
{
    const std::string* const name = serialization::stringAttribute(section, "name");
    const std::string* const kind = serialization::stringAttribute(section, "kind");
    const std::optional<reflection::ValueKind> valueKind = kind != nullptr ? parseKind(*kind) : std::nullopt;
    if (name == nullptr || !valueKind)
    {
        return std::nullopt;
    }
    const std::string* const values = serialization::stringAttribute(section, "values");
    const std::string* const assetType = serialization::stringAttribute(section, "asset_type");
    const std::string* const group = serialization::stringAttribute(section, "group");
    const std::string* const was = serialization::stringAttribute(section, "was");
    return scene::DynamicField{
        .name = *name,
        .kind = *valueKind,
        .assetType = assetType != nullptr ? *assetType : std::string(),
        .color = boolAttribute(section, "color"),
        .angle = boolAttribute(section, "angle"),
        .physicsLayer = boolAttribute(section, "physics_layer"),
        .audioGroup = boolAttribute(section, "audio_group"),
        .enumNames = values != nullptr ? splitValues(*values) : std::vector<std::string>{},
        .list = boolAttribute(section, "list"),
        .formerNames = reflection::splitFormerNames(was != nullptr ? *was : std::string()),
        .group = group != nullptr ? *group : std::string(),
    };
}

[[nodiscard]] SaveGames* saves() noexcept
{
    return currentFrame() != nullptr ? currentFrame()->saves : nullptr;
}

[[nodiscard]] PlayerSettings* settings() noexcept
{
    return currentFrame() != nullptr ? currentFrame()->settings : nullptr;
}

[[nodiscard]] asset::Localization* localization() noexcept
{
    return currentFrame() != nullptr ? currentFrame()->localization : nullptr;
}

int apiRegisterSaveType(const char* description, std::size_t* offsets, int capacity)
{
    const core::Result<serialization::TextDocument> document =
        serialization::parseText(description != nullptr ? description : "");
    if (!document || document->sections.empty() || document->sections.front().type != "component")
    {
        DEVEX_LOG_ERROR("A C# save type cannot be read");
        return -1;
    }
    const std::string* const name = serialization::stringAttribute(document->sections.front(), "type");
    std::vector<scene::DynamicField> fields;
    for (const serialization::TextSection& section : document->sections)
    {
        if (std::optional<scene::DynamicField> field = section.type == "field" ? parseField(section) : std::nullopt)
        {
            fields.push_back(std::move(*field));
        }
    }
    core::Result<std::shared_ptr<const scene::DynamicComponentLayout>> layout =
        scene::DynamicComponentLayout::create(name != nullptr ? *name : std::string("Save"), fields);
    if (!layout || static_cast<int>((*layout)->offsets().size()) > capacity)
    {
        DEVEX_LOG_ERROR("The C# save type {} cannot be saved: {}", name != nullptr ? *name : std::string(),
                        layout ? std::string("too many fields") : layout.error().message);
        return -1;
    }
    std::ranges::copy((*layout)->offsets(), offsets);
    saveLayouts().push_back(std::move(*layout));
    return static_cast<int>(saveLayouts().size() - 1);
}

void* apiCreateSaveObject(int type)
{
    const scene::DynamicComponentLayout* const layout = saveLayout(type);
    if (layout == nullptr)
    {
        return nullptr;
    }
    void* const object = ::operator new(std::max<std::size_t>(layout->size(), 1), std::align_val_t{layout->alignment()});
    layout->construct(object);
    return object;
}

void apiDestroySaveObject(int type, void* object)
{
    const scene::DynamicComponentLayout* const layout = saveLayout(type);
    if (layout == nullptr || object == nullptr)
    {
        return;
    }
    layout->destroy(object);
    ::operator delete(object, std::align_val_t{layout->alignment()});
}

int apiWriteSave(const char* slot, int type, const void* object, const char* label, int scene, int thumbnail, int version,
                 const char** error)
{
    SaveGames* const games = saves();
    const scene::DynamicComponentLayout* const layout = saveLayout(type);
    if (games == nullptr || layout == nullptr || slot == nullptr || object == nullptr)
    {
        *error = keepMessage("saves are only available while the game plays");
        return 0;
    }
    const core::Result<void> saved = games->save(slot, layout->type(), object,
                                                 {.label = label != nullptr ? label : "",
                                                  .scene = scene != 0,
                                                  .thumbnail = thumbnail != 0,
                                                  .version = static_cast<std::uint32_t>(std::max(version, 0))});
    if (!saved)
    {
        *error = keepMessage(saved.error().message);
        return 0;
    }
    return 1;
}

// 1 once read, 0 for a slot that has no save, -1 for a save that cannot be read.
int apiReadSave(const char* slot, int type, void* object, int restoreScene, const char** error)
{
    SaveGames* const games = saves();
    const scene::DynamicComponentLayout* const layout = saveLayout(type);
    if (games == nullptr || layout == nullptr || slot == nullptr || object == nullptr)
    {
        *error = keepMessage("saves are only available while the game plays");
        return -1;
    }
    const core::Result<SaveSlot> loaded = games->load(slot, layout->type(), object, restoreScene != 0);
    if (!loaded)
    {
        *error = keepMessage(loaded.error().message);
        return loaded.error().code == core::ErrorCode::NotFound ? 0 : -1;
    }
    return 1;
}

[[nodiscard]] std::vector<SaveSlot>& listedSlots()
{
    static std::vector<SaveSlot> slots;
    return slots;
}

void describeSlot(const SaveSlot& slot, NativeSaveSlot* native)
{
    native->name = slot.name.c_str();
    native->label = slot.label.c_str();
    native->sceneName = slot.sceneName.c_str();
    native->type = slot.type.c_str();
    native->time = slot.time;
    native->playTime = slot.playTime;
    writeUuid(slot.scene.uuid, &native->scene);
    native->version = static_cast<std::int32_t>(slot.version);
    native->hasScene = slot.hasScene ? 1 : 0;
    native->hasThumbnail = slot.thumbnail.has_value() ? 1 : 0;
}

int apiSaveSlots()
{
    listedSlots() = saves() != nullptr ? saves()->slots() : std::vector<SaveSlot>{};
    return static_cast<int>(listedSlots().size());
}

int apiSaveSlotAt(int index, NativeSaveSlot* slot)
{
    if (index < 0 || static_cast<std::size_t>(index) >= listedSlots().size() || slot == nullptr)
    {
        return 0;
    }
    describeSlot(listedSlots()[static_cast<std::size_t>(index)], slot);
    return 1;
}

int apiFindSaveSlot(const char* slot, NativeSaveSlot* found)
{
    std::optional<SaveSlot> save = saves() != nullptr && slot != nullptr ? saves()->find(slot) : std::nullopt;
    if (!save || found == nullptr)
    {
        return 0;
    }
    listedSlots() = {std::move(*save)};
    describeSlot(listedSlots().front(), found);
    return 1;
}

int apiDeleteSave(const char* slot)
{
    if (saves() == nullptr || slot == nullptr)
    {
        return 0;
    }
    if (const core::Result<void> removed = saves()->remove(slot); !removed)
    {
        DEVEX_LOG_ERROR("Cannot delete save '{}': {}", slot, removed.error());
        return 0;
    }
    return 1;
}

const char* apiRestoredSlot()
{
    return saves() != nullptr ? saves()->restoredSlot().c_str() : "";
}

double apiPlayTime()
{
    return saves() != nullptr ? saves()->playTime() : 0.0;
}

void apiSaveThumbnail(const char* slot, UuidBytes* texture)
{
    writeUuid(saves() != nullptr && slot != nullptr ? saves()->thumbnail(slot).uuid : core::Uuid{}, texture);
}

int apiSettingsFullscreen()
{
    const std::optional<bool> chosen = settings() != nullptr ? settings()->fullscreen() : std::nullopt;
    return chosen.value_or(window() != nullptr && window()->isFullscreen()) ? 1 : 0;
}

void apiSetSettingsFullscreen(int fullscreen)
{
    if (settings() != nullptr)
    {
        settings()->setFullscreen(fullscreen != 0);
    }
}

int apiSettingsMaxFrameRate()
{
    const std::uint32_t configured = currentFrame() != nullptr ? currentFrame()->configuredMaxFrameRate : 0;
    return static_cast<int>(settings() != nullptr ? settings()->maxFrameRate().value_or(configured) : configured);
}

void apiSetSettingsMaxFrameRate(int framesPerSecond)
{
    if (settings() != nullptr)
    {
        settings()->setMaxFrameRate(static_cast<std::uint32_t>(std::max(framesPerSecond, 0)));
    }
}

void apiSettingsWindowSize(int* values)
{
    const std::optional<math::Extent2D> size = settings() != nullptr ? settings()->windowSize() : std::nullopt;
    values[0] = size ? static_cast<int>(size->width) : 0;
    values[1] = size ? static_cast<int>(size->height) : 0;
}

void apiSetSettingsWindowSize(int width, int height)
{
    if (settings() != nullptr && width > 0 && height > 0)
    {
        settings()->setWindowSize({static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height)});
    }
}

void apiWindowUsableSize(float* values)
{
    const platform::ScreenArea area = window() != nullptr ? window()->usableArea() : platform::ScreenArea{};
    values[0] = static_cast<float>(area.width);
    values[1] = static_cast<float>(area.height);
}

float apiFrameRate()
{
    return currentFrame() != nullptr ? currentFrame()->framesPerSecond : 0.0f;
}

int apiSettingsWindowMode()
{
    const std::optional<platform::WindowMode> chosen = settings() != nullptr ? settings()->windowMode() : std::nullopt;
    return static_cast<int>(chosen.value_or(window() != nullptr ? window()->mode() : platform::WindowMode::Windowed));
}

void apiSetSettingsWindowMode(int mode)
{
    if (settings() != nullptr && mode >= 0 && mode <= static_cast<int>(platform::WindowMode::Fullscreen))
    {
        settings()->setWindowMode(static_cast<platform::WindowMode>(mode));
    }
}

int apiSettingsVsync()
{
    const bool configured = currentFrame() == nullptr || currentFrame()->configuredVsync;
    return (settings() != nullptr ? settings()->vsync().value_or(configured) : configured) ? 1 : 0;
}

void apiSetSettingsVsync(int vsync)
{
    if (settings() != nullptr)
    {
        settings()->setVsync(vsync != 0);
    }
}

// -1 for a group the project does not have.
float apiSettingsVolume(const char* group)
{
    if (settings() == nullptr || group == nullptr)
    {
        return 1.0f;
    }
    if (!isMaster(group) && audioWorld() != nullptr && !audioWorld()->engine().findGroup(group))
    {
        return -1.0f;
    }
    return settings()->volume(isMaster(group) ? PlayerSettings::master : std::string_view(group));
}

int apiSetSettingsVolume(const char* group, float volume)
{
    if (settings() == nullptr || group == nullptr)
    {
        return 1;
    }
    if (!isMaster(group) && audioWorld() != nullptr && !audioWorld()->engine().findGroup(group))
    {
        return 0;
    }
    settings()->setVolume(isMaster(group) ? PlayerSettings::master : std::string_view(group), volume);
    return 1;
}

int apiSettingsBool(const char* key, int* value)
{
    const serialization::TextValue* const found = settings() != nullptr && key != nullptr ? settings()->value(key) : nullptr;
    const std::optional<bool> read = found != nullptr ? serialization::asBool(*found) : std::nullopt;
    if (!read)
    {
        return 0;
    }
    *value = *read ? 1 : 0;
    return 1;
}

int apiSettingsInteger(const char* key, std::int64_t* value)
{
    const serialization::TextValue* const found = settings() != nullptr && key != nullptr ? settings()->value(key) : nullptr;
    if (found == nullptr || !serialization::asNumber(*found))
    {
        return 0;
    }
    *value = settings()->integerValue(key, 0);
    return 1;
}

int apiSettingsNumber(const char* key, double* value)
{
    const serialization::TextValue* const found = settings() != nullptr && key != nullptr ? settings()->value(key) : nullptr;
    const std::optional<double> read = found != nullptr ? serialization::asNumber(*found) : std::nullopt;
    if (!read)
    {
        return 0;
    }
    *value = *read;
    return 1;
}

const char* apiSettingsString(const char* key)
{
    const serialization::TextValue* const found = settings() != nullptr && key != nullptr ? settings()->value(key) : nullptr;
    const std::string* const text = found != nullptr ? serialization::asString(*found) : nullptr;
    return text != nullptr ? text->c_str() : nullptr;
}

void apiSetSettingsBool(const char* key, int value)
{
    if (settings() != nullptr && key != nullptr)
    {
        settings()->setValue(key, serialization::TextValue(value != 0));
    }
}

void apiSetSettingsInteger(const char* key, std::int64_t value)
{
    if (settings() != nullptr && key != nullptr)
    {
        settings()->setValue(key, serialization::TextValue(value));
    }
}

void apiSetSettingsNumber(const char* key, double value)
{
    if (settings() != nullptr && key != nullptr)
    {
        settings()->setValue(key, serialization::TextValue(value));
    }
}

void apiSetSettingsString(const char* key, const char* value)
{
    if (settings() != nullptr && key != nullptr)
    {
        settings()->setValue(key, serialization::TextValue(std::string(value != nullptr ? value : "")));
    }
}

int apiRemoveSettingsValue(const char* key)
{
    return settings() != nullptr && key != nullptr && settings()->removeValue(key) ? 1 : 0;
}

const char* apiLanguage()
{
    return localization() != nullptr ? localization()->language().c_str() : "";
}

void apiSetLanguage(const char* language)
{
    if (localization() != nullptr && language != nullptr)
    {
        localization()->setLanguage(language);
    }
}

int apiLanguageCount()
{
    return localization() != nullptr ? static_cast<int>(localization()->languages().size()) : 0;
}

const char* apiLanguageAt(int index)
{
    const asset::Localization* const found = localization();
    return found != nullptr && index >= 0 && static_cast<std::size_t>(index) < found->languages().size()
               ? found->languages()[static_cast<std::size_t>(index)].c_str()
               : nullptr;
}

const char* apiFallbackLanguage()
{
    return localization() != nullptr ? localization()->fallbackLanguage().c_str() : "en";
}

// A setting of the project by its path: its kind as asset::SettingKind, its numbers (up to four, a boolean as 0 or 1) and,
// for a text, a choice, a scene or a texture, its text, which lives until the next call; -1 when there is none.
int apiProjectSetting(const char* path, double* numbers, const char** text)
{
    const asset::AssetSource* const assets = currentFrame() != nullptr ? currentFrame()->assets : nullptr;
    if (assets == nullptr || path == nullptr || numbers == nullptr || text == nullptr)
    {
        return -1;
    }
    const std::optional<serialization::TextValue> value = asset::projectSettingValue(assets->project(), path);
    if (!value)
    {
        return -1;
    }
    const asset::SettingInfo* const setting = asset::findProjectSetting(path);
    const asset::SettingKind kind = setting != nullptr ? setting->kind : asset::kindOfValue(*value);
    const math::Vec4 vector = asset::settingVector(assets->project(), path);
    for (std::size_t index = 0; index < 4; ++index)
    {
        numbers[index] = vector[static_cast<math::Vec4::length_type>(index)];
    }
    if (kind == asset::SettingKind::Bool || kind == asset::SettingKind::Integer || kind == asset::SettingKind::Number)
    {
        numbers[0] = asset::settingNumber(assets->project(), path);
    }
    *text = kind == asset::SettingKind::Text || kind == asset::SettingKind::Choice || kind == asset::SettingKind::Scene ||
                    kind == asset::SettingKind::Texture
                ? keepMessage(asset::settingText(assets->project(), path))
                : nullptr;
    return static_cast<int>(kind);
}

// Null when no table has the key: C# keeps the key itself.
const char* apiTranslate(const char* key)
{
    const std::string* const message = localization() != nullptr && key != nullptr ? localization()->find(key) : nullptr;
    return message != nullptr ? message->c_str() : nullptr;
}

const char* apiLanguageName(const char* code)
{
    return keepMessage(asset::nativeLanguageName(code != nullptr ? code : ""));
}

[[nodiscard]] animation::TweenWorld* tweenWorld() noexcept
{
    return currentFrame() != nullptr ? currentFrame()->tweens : nullptr;
}

[[nodiscard]] animation::TweenSpec toTweenSpec(void* scene, const NativeTween& tween)
{
    return animation::TweenSpec{
        .entity = optionalEntity(scene, tween.entity),
        .field = tween.field != nullptr ? tween.field : "",
        .to = {tween.to[0], tween.to[1], tween.to[2], tween.to[3]},
        .from = tween.hasFrom != 0 ? std::optional<math::Vec4>(std::in_place, tween.from[0], tween.from[1], tween.from[2], tween.from[3])
                                   : std::nullopt,
        .relative = tween.relative != 0,
        .duration = tween.duration,
        .delay = tween.delay,
        .ease = static_cast<math::Ease>(std::clamp(tween.ease, 0, static_cast<int>(math::easeCount) - 1)),
        .curve = asset::AssetId{toUuid(&tween.curve)},
        .loop = static_cast<scene::TweenLoop>(std::clamp(tween.loop, 0, 2)),
        .repeats = tween.repeats,
    };
}

// The handle, or 0 with the reason.
std::uint64_t apiPlayTween(void* scene, const NativeTween* tween, const char** error)
{
    animation::TweenWorld* const tweens = tweenWorld();
    if (tweens == nullptr || scene == nullptr || tween == nullptr)
    {
        *error = keepMessage("tweens only play while the game plays");
        return 0;
    }
    const core::Result<animation::TweenHandle> played = tweens->play(*toScene(scene), toTweenSpec(scene, *tween));
    if (!played)
    {
        *error = keepMessage(played.error().message);
        return 0;
    }
    return played->id;
}

std::uint64_t apiPlaySequence(void* scene, const NativeTween* tweens, int count, const float* intervals, int steps,
                              const char** error)
{
    animation::TweenWorld* const world = tweenWorld();
    if (world == nullptr || scene == nullptr || steps < 0 || count < 0)
    {
        *error = keepMessage("tweens only play while the game plays");
        return 0;
    }
    std::vector<animation::SequenceStep> sequence(static_cast<std::size_t>(steps));
    for (int index = 0; index < steps; ++index)
    {
        sequence[static_cast<std::size_t>(index)].interval = std::max(intervals[index], 0.0f);
    }
    for (int index = 0; index < count; ++index)
    {
        const NativeTween& tween = tweens[index];
        if (tween.step < 0 || tween.step >= steps)
        {
            *error = keepMessage("a tween of the sequence is outside its steps");
            return 0;
        }
        sequence[static_cast<std::size_t>(tween.step)].tweens.push_back(toTweenSpec(scene, tween));
    }
    const core::Result<animation::TweenHandle> played = world->playSequence(*toScene(scene), std::move(sequence));
    if (!played)
    {
        *error = keepMessage(played.error().message);
        return 0;
    }
    return played->id;
}

std::uint64_t apiPlayTweener(void* scene, Entity entity, const char** error)
{
    animation::TweenWorld* const tweens = tweenWorld();
    if (tweens == nullptr || scene == nullptr)
    {
        *error = keepMessage("tweens only play while the game plays");
        return 0;
    }
    const core::Result<animation::TweenHandle> played = tweens->playTweener(*toScene(scene), optionalEntity(scene, entity));
    if (!played)
    {
        *error = keepMessage(played.error().message);
        return 0;
    }
    return played->id;
}

void apiKillTween(std::uint64_t handle, int complete)
{
    if (tweenWorld() != nullptr)
    {
        tweenWorld()->kill({handle}, complete != 0);
    }
}

void apiPauseTween(std::uint64_t handle)
{
    if (tweenWorld() != nullptr)
    {
        tweenWorld()->pause({handle});
    }
}

void apiResumeTween(std::uint64_t handle)
{
    if (tweenWorld() != nullptr)
    {
        tweenWorld()->resume({handle});
    }
}

int apiIsTweenPlaying(std::uint64_t handle)
{
    return tweenWorld() != nullptr && tweenWorld()->isPlaying({handle}) ? 1 : 0;
}

[[nodiscard]] particles::ParticleWorld* particleWorld() noexcept
{
    return currentFrame() != nullptr ? currentFrame()->particles : nullptr;
}

void apiPlayParticles(void* scene, Entity entity)
{
    if (particleWorld() != nullptr && scene != nullptr)
    {
        particleWorld()->play(*toScene(scene), optionalEntity(scene, entity));
    }
}

void apiStopParticles(Entity entity, int clear)
{
    if (particleWorld() != nullptr)
    {
        particleWorld()->stop(entity, clear != 0);
    }
}

void apiPauseParticles(Entity entity)
{
    if (particleWorld() != nullptr)
    {
        particleWorld()->pause(entity);
    }
}

void apiResumeParticles(Entity entity)
{
    if (particleWorld() != nullptr)
    {
        particleWorld()->resume(entity);
    }
}

void apiEmitParticles(void* scene, Entity entity, int count)
{
    if (particleWorld() != nullptr && scene != nullptr)
    {
        particleWorld()->emit(*toScene(scene), optionalEntity(scene, entity), count);
    }
}

int apiAreParticlesPlaying(Entity entity)
{
    return particleWorld() != nullptr && particleWorld()->isPlaying(entity) ? 1 : 0;
}

[[nodiscard]] scene::Tilemap* tilemapOf(void* scene, Entity entity) noexcept
{
    return scene != nullptr && toScene(scene)->isAlive(entity) ? toScene(scene)->tryGet<scene::Tilemap>(entity) : nullptr;
}

[[nodiscard]] math::Mat4 worldOf(void* scene, Entity entity) noexcept
{
    const scene::WorldTransform* const world = toScene(scene)->tryGet<scene::WorldTransform>(entity);
    return world != nullptr ? world->matrix : math::Mat4{1.0f};
}

int apiTileAt(void* scene, Entity entity, int x, int y)
{
    const scene::Tilemap* const tilemap = tilemapOf(scene, entity);
    return tilemap != nullptr ? static_cast<int>(scene::tileAt(*tilemap, {x, y})) : 0;
}

// The tileset of a tilemap; null without one, or before its asset loaded.
[[nodiscard]] std::shared_ptr<const asset::TilesetData> tilesetOf(const scene::Tilemap& tilemap)
{
    AssetManager* const assets = currentFrame() != nullptr ? currentFrame()->assetManager : nullptr;
    return assets != nullptr && tilemap.tileset.isValid() ? assets->tileset(tilemap.tileset) : nullptr;
}

// The shape of the cells of a tilemap: squares until its tileset is there.
[[nodiscard]] asset::TileGridShape gridShapeOf(const scene::Tilemap& tilemap)
{
    const std::shared_ptr<const asset::TilesetData> tileset = tilesetOf(tilemap);
    return tileset != nullptr ? tileset->grid : asset::TileGridShape{};
}

void apiSetTile(void* scene, Entity entity, int x, int y, int value)
{
    if (scene::Tilemap* const tilemap = tilemapOf(scene, entity))
    {
        scene::setTile(*tilemap, {x, y}, static_cast<std::uint32_t>(std::max(value, 0)) & (scene::tileIdMask | scene::tileTurnMask));
    }
}

void apiCellAt(void* scene, Entity entity, const math::Vec3* point, int* x, int* y)
{
    const scene::Tilemap* const tilemap = tilemapOf(scene, entity);
    const math::IVec2 cell = tilemap != nullptr && point != nullptr ? scene::cellAt(*tilemap, worldOf(scene, entity), *point, gridShapeOf(*tilemap))
                                                                    : math::IVec2{0};
    *x = cell.x;
    *y = cell.y;
}

void apiCellCenter(void* scene, Entity entity, int x, int y, math::Vec3* center)
{
    const scene::Tilemap* const tilemap = tilemapOf(scene, entity);
    *center = tilemap != nullptr ? scene::cellCenter(*tilemap, worldOf(scene, entity), {x, y}, gridShapeOf(*tilemap)) : math::Vec3{0.0f};
}

// The tile of a cell as its tileset describes it; null without a tile, a tileset or its asset.
[[nodiscard]] const asset::TileData* tileDataOf(void* scene, Entity entity, int x, int y,
                                                std::shared_ptr<const asset::TilesetData>& tileset)
{
    const scene::Tilemap* const tilemap = tilemapOf(scene, entity);
    AssetManager* const assets = currentFrame() != nullptr ? currentFrame()->assetManager : nullptr;
    if (tilemap == nullptr || assets == nullptr)
    {
        return nullptr;
    }
    const std::uint32_t id = scene::tileIdOf(scene::tileAt(*tilemap, {x, y}));
    tileset = id != 0 ? assets->tileset(tilemap->tileset) : nullptr;
    return tileset != nullptr ? tileset->find(id) : nullptr;
}

int apiTileCollision(void* scene, Entity entity, int x, int y)
{
    std::shared_ptr<const asset::TilesetData> tileset;
    const asset::TileData* const tile = tileDataOf(scene, entity, x, y, tileset);
    return tile != nullptr ? static_cast<int>(tile->collision) : 0;
}

const char* apiTileData(void* scene, Entity entity, int x, int y)
{
    // Read by C# before the next call.
    static std::string data;
    std::shared_ptr<const asset::TilesetData> tileset;
    const asset::TileData* const tile = tileDataOf(scene, entity, x, y, tileset);
    data = tile != nullptr ? tile->data : std::string();
    return data.c_str();
}

int apiTurnedTile(int cell, int quarters)
{
    return static_cast<int>(scene::turnedTile(static_cast<std::uint32_t>(std::max(cell, 0)), quarters));
}

// The cells across the sides of a cell, two numbers each, at most eight of them; how many there are.
int apiTileNeighbors(void* scene, Entity entity, int x, int y, int* cells)
{
    const scene::Tilemap* const tilemap = tilemapOf(scene, entity);
    if (tilemap == nullptr)
    {
        return 0;
    }
    const asset::TileGridShape shape = gridShapeOf(*tilemap);
    int count = 0;
    for (std::size_t index = 0; index < asset::tileNeighborCount; ++index)
    {
        const auto way = static_cast<asset::TileNeighbor>(index);
        if (const std::optional<math::IVec2> across = shape.isSide(way) ? shape.neighborOf({x, y}, way) : std::nullopt)
        {
            cells[count * 2] = across->x;
            cells[count * 2 + 1] = across->y;
            ++count;
        }
    }
    return count;
}

int apiPlaceStamp(void* scene, Entity entity, const char* name, int x, int y)
{
    scene::Tilemap* const tilemap = tilemapOf(scene, entity);
    const std::shared_ptr<const asset::TilesetData> tileset = tilemap != nullptr ? tilesetOf(*tilemap) : nullptr;
    const asset::TileStamp* const stamp = tileset != nullptr && name != nullptr ? tileset->findStamp(name) : nullptr;
    if (stamp == nullptr)
    {
        return 0;
    }
    scene::placeStamp(*tilemap, tileset->grid, *stamp, {x, y});
    return 1;
}

Entity apiTilePrefab(void* scene, Entity entity, int x, int y)
{
    return tilemapOf(scene, entity) != nullptr ? toScene(scene)->findEntity(tilePrefabId(toScene(scene)->uuid(entity), {x, y})) : Entity{};
}

void apiTileTerrain(void* scene, Entity entity, int x, int y, int* set, int* terrain)
{
    const scene::Tilemap* const tilemap = tilemapOf(scene, entity);
    const std::shared_ptr<const asset::TilesetData> tileset = tilemap != nullptr ? tilesetOf(*tilemap) : nullptr;
    const auto [found, kind] = tileset != nullptr ? scene::terrainOf(*tileset, scene::tileAt(*tilemap, {x, y}))
                                                  : std::pair{asset::noTerrain, asset::noTerrain};
    *set = found;
    *terrain = kind;
}

void apiFindTerrain(void* scene, Entity entity, const char* name, int* set, int* terrain)
{
    const scene::Tilemap* const tilemap = tilemapOf(scene, entity);
    const std::shared_ptr<const asset::TilesetData> tileset = tilemap != nullptr ? tilesetOf(*tilemap) : nullptr;
    const auto found = tileset != nullptr && name != nullptr ? tileset->findTerrain(name) : std::nullopt;
    *set = found ? found->first : asset::noTerrain;
    *terrain = found ? found->second : asset::noTerrain;
}

void apiPaintTerrain(void* scene, Entity entity, const int* cells, int count, int set, int terrain, int path)
{
    scene::Tilemap* const tilemap = tilemapOf(scene, entity);
    const std::shared_ptr<const asset::TilesetData> tileset = tilemap != nullptr ? tilesetOf(*tilemap) : nullptr;
    if (tileset == nullptr || cells == nullptr || count <= 0)
    {
        return;
    }
    std::vector<math::IVec2> painted;
    painted.reserve(static_cast<std::size_t>(count));
    for (int index = 0; index < count; ++index)
    {
        painted.push_back({cells[index * 2], cells[index * 2 + 1]});
    }
    static_cast<void>(scene::paintTerrain(*tilemap, *tileset, painted, set, terrain,
                                          path != 0 ? scene::TerrainPaint::Path : scene::TerrainPaint::Connect));
}

int apiParticleCount(Entity entity)
{
    return particleWorld() != nullptr ? static_cast<int>(particleWorld()->particleCount(entity)) : 0;
}

void apiSetWindowSize(int width, int height)
{
    if (window() != nullptr && width > 0 && height > 0)
    {
        window()->setSize({static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height)});
    }
}

void apiSetWindowTitle(const char* title)
{
    if (window() != nullptr && title != nullptr)
    {
        window()->setTitle(title);
    }
}

// 1 when fullscreen, 2 when maximized, 4 when minimized.
int apiWindowState()
{
    const platform::Window* const shown = window();
    return shown == nullptr ? 0 : (shown->isFullscreen() ? 1 : 0) | (shown->isMaximized() ? 2 : 0) | (shown->isMinimized() ? 4 : 0);
}

void apiSetWindowFullscreen(int fullscreen)
{
    if (window() != nullptr)
    {
        window()->setFullscreen(fullscreen != 0);
    }
}

void apiMaximizeWindow()
{
    if (window() != nullptr)
    {
        window()->maximize();
    }
}

void apiRestoreWindow()
{
    if (window() != nullptr)
    {
        window()->restore();
    }
}

void apiCenterWindow()
{
    if (window() != nullptr)
    {
        window()->center();
    }
}

float apiWindowDisplayScale()
{
    return window() != nullptr ? window()->displayScale() : 1.0f;
}

int apiTerrainHeight(void* scene, Entity terrain, const math::Vec3* point, float* height)
{
    if (scene == nullptr || assetManager() == nullptr)
    {
        return 0;
    }
    const std::optional<float> found = optionalEntity(terrain).isValid() ? terrainHeightAt(*toScene(scene), *assetManager(), terrain, *point)
                                                         : terrainHeightAt(*toScene(scene), *assetManager(), *point);
    *height = found.value_or(0.0f);
    return found ? 1 : 0;
}

int apiTerrainNormal(void* scene, Entity terrain, const math::Vec3* point, math::Vec3* normal)
{
    if (scene == nullptr || assetManager() == nullptr)
    {
        return 0;
    }
    std::optional<math::Vec3> found;
    if (optionalEntity(terrain).isValid())
    {
        found = terrainNormalAt(*toScene(scene), *assetManager(), terrain, *point);
    }
    else
    {
        // The first terrain that covers the point.
        for ([[maybe_unused]] auto [entity, component] : toScene(scene)->view<scene::Terrain>())
        {
            if ((found = terrainNormalAt(*toScene(scene), *assetManager(), entity, *point)))
            {
                break;
            }
        }
    }
    *normal = found.value_or(math::Vec3{0.0f, 1.0f, 0.0f});
    return found ? 1 : 0;
}

int apiTerrainHole(void* scene, Entity terrain, const math::Vec3* point)
{
    if (scene == nullptr || assetManager() == nullptr)
    {
        return 0;
    }
    if (optionalEntity(terrain).isValid())
    {
        return isTerrainHoleAt(*toScene(scene), *assetManager(), terrain, *point) ? 1 : 0;
    }
    for ([[maybe_unused]] auto [entity, component] : toScene(scene)->view<scene::Terrain>())
    {
        if (isTerrainHoleAt(*toScene(scene), *assetManager(), entity, *point))
        {
            return 1;
        }
    }
    return 0;
}

int apiTerrainRaycast(void* scene, Entity terrain, const math::Vec3* origin, const math::Vec3* direction, float maxDistance, TerrainHit* hit)
{
    if (scene == nullptr || assetManager() == nullptr)
    {
        return 0;
    }
    const std::optional<TerrainHit> found =
        optionalEntity(terrain).isValid() ? raycastTerrain(*toScene(scene), *assetManager(), terrain, *origin, *direction, maxDistance)
                          : raycastTerrain(*toScene(scene), *assetManager(), *origin, *direction, maxDistance);
    if (found)
    {
        *hit = *found;
    }
    return found ? 1 : 0;
}

const char* apiAssetName(const UuidBytes* asset)
{
    const asset::AssetSource* const assets = currentFrame() != nullptr ? currentFrame()->assets : nullptr;
    const asset::AssetInfo* const info = assets != nullptr ? assets->find(asset::AssetId{toUuid(asset)}) : nullptr;
    return info != nullptr ? keepMessage(info->name) : nullptr;
}

const char* apiAssetTypeName(const UuidBytes* asset)
{
    const asset::AssetSource* const assets = currentFrame() != nullptr ? currentFrame()->assets : nullptr;
    const asset::AssetInfo* const info = assets != nullptr ? assets->find(asset::AssetId{toUuid(asset)}) : nullptr;
    return info != nullptr ? keepMessage(std::string(asset::toString(info->type))) : nullptr;
}

int apiCurveValue(const UuidBytes* curve, float time, float* value)
{
    const std::shared_ptr<const asset::CurveData> data =
        assetManager() != nullptr ? assetManager()->curve(asset::AssetId{toUuid(curve)}) : nullptr;
    *value = data != nullptr ? data->evaluate(time) : 0.0f;
    return data != nullptr ? 1 : 0;
}

int apiMeshData(const UuidBytes* mesh, const asset::Vertex** vertices, int* vertexCount, const std::uint32_t** indices, int* indexCount)
{
    const asset::MeshData* const data = assetManager() != nullptr ? assetManager()->meshData(asset::AssetId{toUuid(mesh)}) : nullptr;
    *vertices = data != nullptr ? data->vertices.data() : nullptr;
    *vertexCount = data != nullptr ? static_cast<int>(data->vertices.size()) : 0;
    *indices = data != nullptr ? data->indices.data() : nullptr;
    *indexCount = data != nullptr ? static_cast<int>(data->indices.size()) : 0;
    return data != nullptr ? 1 : 0;
}

int apiTextureSize(const UuidBytes* texture, int* size)
{
    const math::Extent2D extent = assetManager() != nullptr ? assetManager()->textureSize(asset::AssetId{toUuid(texture)}) : math::Extent2D{};
    size[0] = static_cast<int>(extent.width);
    size[1] = static_cast<int>(extent.height);
    return extent.width > 0 ? 1 : 0;
}

int apiSpriteSize(const UuidBytes* sprite, float* sizeAndPivot)
{
    const std::shared_ptr<const asset::SpriteData> data =
        assetManager() != nullptr ? assetManager()->sprite(asset::AssetId{toUuid(sprite)}) : nullptr;
    const math::Vec2 size = data != nullptr ? data->size() : math::Vec2{0.0f};
    const math::Vec2 pivot = data != nullptr ? data->pivot : math::Vec2{0.5f};
    sizeAndPivot[0] = size.x;
    sizeAndPivot[1] = size.y;
    sizeAndPivot[2] = pivot.x;
    sizeAndPivot[3] = pivot.y;
    return data != nullptr ? 1 : 0;
}

double apiAudioClipLength(const UuidBytes* clip)
{
    const std::shared_ptr<const audio::Clip> data =
        assetManager() != nullptr ? assetManager()->audioClip(asset::AssetId{toUuid(clip)}) : nullptr;
    return data != nullptr ? data->data().seconds() : 0.0;
}

void apiParticleGravity(math::Vec3* gravity)
{
    *gravity = particleWorld() != nullptr ? particleWorld()->gravity() : math::Vec3{0.0f, -9.81f, 0.0f};
}

void apiSetParticleGravity(const math::Vec3* gravity)
{
    if (particleWorld() != nullptr)
    {
        particleWorld()->setGravity(*gravity);
    }
}

int apiRaycastSolid(const math::Vec3* origin, const math::Vec3* direction, float maxDistance, std::uint32_t layers, physics::RayHit* hit)
{
    const std::optional<physics::RayHit> found =
        physicsWorld() != nullptr ? physicsWorld()->raycastSolid(*origin, *direction, maxDistance, layerMask(layers)) : std::nullopt;
    if (found)
    {
        *hit = *found;
    }
    return found ? 1 : 0;
}

[[nodiscard]] NativeApi makeNativeApi() noexcept
{
    return NativeApi{
        .log = &apiLog,
        .componentEntities = &apiComponentEntities,
        .findComponent = &apiFindComponent,
        .addComponent = &apiAddComponent,
        .removeComponent = &apiRemoveComponent,
        .componentIndex = &apiComponentIndex,
        .registryGeneration = &apiRegistryGeneration,
        .componentLayoutHash = &apiComponentLayoutHash,
        .readString = &apiReadString,
        .writeString = &apiWriteString,
        .listSize = &apiListSize,
        .listElement = &apiListElement,
        .listResize = &apiListResize,
        .listInsert = &apiListInsert,
        .listErase = &apiListErase,
        .resolveEntity = &apiResolveEntity,
        .entityUuid = &apiEntityUuid,
        .createEntity = &apiCreateEntity,
        .destroyEntity = &apiDestroyEntity,
        .isAlive = &apiIsAlive,
        .entityName = &apiEntityName,
        .setEntityName = &apiSetEntityName,
        .findEntity = &apiFindEntity,
        .firstRoot = &apiFirstRoot,
        .findGlobal = &apiFindGlobal,
        .parent = &apiParent,
        .firstChild = &apiFirstChild,
        .nextSibling = &apiNextSibling,
        .setParent = &apiSetParent,
        .transformOf = &apiTransformOf,
        .worldPositionOf = &apiWorldPositionOf,
        .worldMatrixOf = &apiWorldMatrixOf,
        .isKeyDown = &apiIsKeyDown,
        .wasKeyPressed = &apiWasKeyPressed,
        .isMouseButtonDown = &apiIsMouseButtonDown,
        .wasMouseButtonPressed = &apiWasMouseButtonPressed,
        .mouseDelta = &apiMouseDelta,
        .mousePosition = &apiMousePosition,
        .isMouseCaptured = &apiIsMouseCaptured,
        .setMouseCaptured = &apiSetMouseCaptured,
        .requestQuit = &apiRequestQuit,
        .loadScene = &apiLoadScene,
        .instantiatePrefab = &apiInstantiatePrefab,
        .findAsset = &apiFindAsset,
        .windowSize = &apiWindowSize,
        .raycast = &apiRaycast,
        .sphereCast = &apiSphereCast,
        .overlapSphere = &apiOverlapSphere,
        .addForce = &apiAddForce,
        .addTorque = &apiAddTorque,
        .addImpulse = &apiAddImpulse,
        .addImpulseAt = &apiAddImpulseAt,
        .contacts = &apiContacts,
        .playSound = &apiPlaySound,
        .stopSound = &apiStopSound,
        .pauseSound = &apiPauseSound,
        .resumeSound = &apiResumeSound,
        .isSoundPlaying = &apiIsSoundPlaying,
        .playOneShot = &apiPlayOneShot,
        .groupVolume = &apiGroupVolume,
        .setGroupVolume = &apiSetGroupVolume,
        .playAnimation = &apiPlayAnimation,
        .stopAnimation = &apiStopAnimation,
        .pauseAnimation = &apiPauseAnimation,
        .resumeAnimation = &apiResumeAnimation,
        .isAnimationPlaying = &apiIsAnimationPlaying,
        .animationTime = &apiAnimationTime,
        .setAnimationTime = &apiSetAnimationTime,
        .uiClickedAction = &apiUiClickedAction,
        .uiClickedEntity = &apiUiClickedEntity,
        .uiCancelled = &apiUiCancelled,
        .uiHovered = &apiUiHovered,
        .uiFocused = &apiUiFocused,
        .uiSetFocus = &apiUiSetFocus,
        .uiPointerOverInterface = &apiUiPointerOverInterface,
        .uiChangedAction = &apiUiChangedAction,
        .uiSubmittedAction = &apiUiSubmittedAction,
        .uiEditedField = &apiUiEditedField,
        .profileEnabled = &apiProfileEnabled,
        .profileBegin = &apiProfileBegin,
        .profileEnd = &apiProfileEnd,
        .loadSceneInBackground = &apiLoadSceneInBackground,
        .sceneLoadingProgress = &apiSceneLoadingProgress,
        .preloadAsset = &apiPreloadAsset,
        .isAssetReady = &apiIsAssetReady,
        .actionState = &apiActionState,
        .actionAxis = &apiActionAxis,
        .actionVector = &apiActionVector,
        .setInputContextActive = &apiSetInputContextActive,
        .isInputContextActive = &apiIsInputContextActive,
        .bindingCount = &apiBindingCount,
        .bindingLabel = &apiBindingLabel,
        .listenForBinding = &apiListenForBinding,
        .isListeningForBinding = &apiIsListeningForBinding,
        .stopListeningForBinding = &apiStopListeningForBinding,
        .resetBindings = &apiResetBindings,
        .registerSaveType = &apiRegisterSaveType,
        .createSaveObject = &apiCreateSaveObject,
        .destroySaveObject = &apiDestroySaveObject,
        .writeSave = &apiWriteSave,
        .readSave = &apiReadSave,
        .saveSlots = &apiSaveSlots,
        .saveSlotAt = &apiSaveSlotAt,
        .findSaveSlot = &apiFindSaveSlot,
        .deleteSave = &apiDeleteSave,
        .restoredSlot = &apiRestoredSlot,
        .playTime = &apiPlayTime,
        .saveThumbnail = &apiSaveThumbnail,
        .settingsFullscreen = &apiSettingsFullscreen,
        .setSettingsFullscreen = &apiSetSettingsFullscreen,
        .settingsVsync = &apiSettingsVsync,
        .setSettingsVsync = &apiSetSettingsVsync,
        .settingsVolume = &apiSettingsVolume,
        .setSettingsVolume = &apiSetSettingsVolume,
        .settingsBool = &apiSettingsBool,
        .settingsInteger = &apiSettingsInteger,
        .settingsNumber = &apiSettingsNumber,
        .settingsString = &apiSettingsString,
        .setSettingsBool = &apiSetSettingsBool,
        .setSettingsInteger = &apiSetSettingsInteger,
        .setSettingsNumber = &apiSetSettingsNumber,
        .setSettingsString = &apiSetSettingsString,
        .removeSettingsValue = &apiRemoveSettingsValue,
        .playTween = &apiPlayTween,
        .playSequence = &apiPlaySequence,
        .playTweener = &apiPlayTweener,
        .killTween = &apiKillTween,
        .pauseTween = &apiPauseTween,
        .resumeTween = &apiResumeTween,
        .isTweenPlaying = &apiIsTweenPlaying,
        .playParticles = &apiPlayParticles,
        .stopParticles = &apiStopParticles,
        .pauseParticles = &apiPauseParticles,
        .resumeParticles = &apiResumeParticles,
        .emitParticles = &apiEmitParticles,
        .areParticlesPlaying = &apiAreParticlesPlaying,
        .particleCount = &apiParticleCount,
        .tileAt = &apiTileAt,
        .setTile = &apiSetTile,
        .cellAt = &apiCellAt,
        .cellCenter = &apiCellCenter,
        .tileCollision = &apiTileCollision,
        .tileData = &apiTileData,
        .raycast2D = &apiRaycast2D,
        .overlapCircle2D = &apiOverlapCircle2D,
        .addForce2D = &apiAddForce2D,
        .addTorque2D = &apiAddTorque2D,
        .addImpulse2D = &apiAddImpulse2D,
        .setAnimatorParameter = &apiSetAnimatorParameter,
        .animatorParameter = &apiAnimatorParameter,
        .animatorState = &apiAnimatorState,
        .navSetDestination = &apiNavSetDestination,
        .navStop = &apiNavStop,
        .navHasDestination = &apiNavHasDestination,
        .navRemainingDistance = &apiNavRemainingDistance,
        .navFindPath = &apiNavFindPath,
        .navSamplePosition = &apiNavSamplePosition,
        .navRaycast = &apiNavRaycast,
        .uiOpenPopup = &apiUiOpenPopup,
        .uiClosePopup = &apiUiClosePopup,
        .uiPopupOpen = &apiUiPopupOpen,
        .uiContextTarget = &apiUiContextTarget,
        .uiDoubleClickedAction = &apiUiDoubleClickedAction,
        .uiDoubleClickedEntity = &apiUiDoubleClickedEntity,
        .uiDroppedAction = &apiUiDroppedAction,
        .uiDroppedEntity = &apiUiDroppedEntity,
        .uiDropSource = &apiUiDropSource,
        .uiDropTarget = &apiUiDropTarget,
        .uiDropType = &apiUiDropType,
        .uiDropData = &apiUiDropData,
        .uiCarried = &apiUiCarried,
        .uiDropPosition = &apiUiDropPosition,
        .uiPlotValueAt = &apiUiPlotValueAt,
        .uiSetTextSpans = &apiUiSetTextSpans,
        .uiSetTextMarks = &apiUiSetTextMarks,
        .uiVisibleTextLines = &apiUiVisibleTextLines,
        .language = &apiLanguage,
        .setLanguage = &apiSetLanguage,
        .languageCount = &apiLanguageCount,
        .languageAt = &apiLanguageAt,
        .fallbackLanguage = &apiFallbackLanguage,
        .translate = &apiTranslate,
        .languageName = &apiLanguageName,
        .tileTerrain = &apiTileTerrain,
        .findTerrain = &apiFindTerrain,
        .paintTerrain = &apiPaintTerrain,
        .brokenJoints = &apiBrokenJoints,
        .setShaderParameter = &apiSetShaderParameter,
        .setShaderTexture = &apiSetShaderTexture,
        .shaderParameter = &apiShaderParameter,
        .setInstanceShaderParameter = &apiSetInstanceShaderParameter,
        .instanceShaderParameter = &apiInstanceShaderParameter,
        .resetInstanceShaderParameter = &apiResetInstanceShaderParameter,
        .animationEvents = &apiAnimationEvents,
        .setAnimatorLayerWeight = &apiSetAnimatorLayerWeight,
        .animatorLayerWeight = &apiAnimatorLayerWeight,
        .animatorLayerState = &apiAnimatorLayerState,
        .finishedAnimations = &apiFinishedAnimations,
        .setWindowSize = &apiSetWindowSize,
        .setWindowTitle = &apiSetWindowTitle,
        .windowState = &apiWindowState,
        .setWindowFullscreen = &apiSetWindowFullscreen,
        .maximizeWindow = &apiMaximizeWindow,
        .restoreWindow = &apiRestoreWindow,
        .centerWindow = &apiCenterWindow,
        .windowDisplayScale = &apiWindowDisplayScale,
        .terrainHeight = &apiTerrainHeight,
        .terrainNormal = &apiTerrainNormal,
        .terrainHole = &apiTerrainHole,
        .terrainRaycast = &apiTerrainRaycast,
        .assetName = &apiAssetName,
        .assetTypeName = &apiAssetTypeName,
        .curveValue = &apiCurveValue,
        .meshData = &apiMeshData,
        .textureSize = &apiTextureSize,
        .spriteSize = &apiSpriteSize,
        .audioClipLength = &apiAudioClipLength,
        .particleGravity = &apiParticleGravity,
        .setParticleGravity = &apiSetParticleGravity,
        .raycastSolid = &apiRaycastSolid,
        .multiplayerHost = &apiMultiplayerHost,
        .multiplayerJoin = &apiMultiplayerJoin,
        .multiplayerLeave = &apiMultiplayerLeave,
        .multiplayerState = &apiMultiplayerState,
        .multiplayerIsHost = &apiMultiplayerIsHost,
        .multiplayerLocalPeer = &apiMultiplayerLocalPeer,
        .multiplayerPeers = &apiMultiplayerPeers,
        .multiplayerEvent = &apiMultiplayerEvent,
        .multiplayerEventBytes = &apiMultiplayerEventBytes,
        .multiplayerDeclareRpc = &apiMultiplayerDeclareRpc,
        .multiplayerSendRpc = &apiMultiplayerSendRpc,
        .multiplayerLoopbackRpc = &apiMultiplayerLoopbackRpc,
        .multiplayerSetAuthority = &apiMultiplayerSetAuthority,
        .multiplayerAuthority = &apiMultiplayerAuthority,
        .multiplayerTestInstance = &apiMultiplayerTestInstance,
        .pathLength = &apiPathLength,
        .pathPositionAt = &apiPathPositionAt,
        .pathDirectionAt = &apiPathDirectionAt,
        .pathClosestDistance = &apiPathClosestDistance,
        .gridSet = &apiGridSet,
        .gridRemove = &apiGridRemove,
        .gridGet = &apiGridGet,
        .gridCellAt = &apiGridCellAt,
        .gridPositionOf = &apiGridPositionOf,
        .timeScale = &apiTimeScale,
        .setTimeScale = &apiSetTimeScale,
        .settingsMaxFrameRate = &apiSettingsMaxFrameRate,
        .setSettingsMaxFrameRate = &apiSetSettingsMaxFrameRate,
        .settingsWindowSize = &apiSettingsWindowSize,
        .setSettingsWindowSize = &apiSetSettingsWindowSize,
        .windowUsableSize = &apiWindowUsableSize,
        .frameRate = &apiFrameRate,
        .settingsWindowMode = &apiSettingsWindowMode,
        .setSettingsWindowMode = &apiSetSettingsWindowMode,
        .mouseMode = &apiMouseMode,
        .setMouseMode = &apiSetMouseMode,
        .touchCount = &apiTouchCount,
        .touchAt = &apiTouchAt,
        .componentFieldOffsets = &apiComponentFieldOffsets,
        .projectSetting = &apiProjectSetting,
        .busMute = &apiBusMute,
        .setBusMute = &apiSetBusMute,
        .busEffectEnabled = &apiBusEffectEnabled,
        .setBusEffectEnabled = &apiSetBusEffectEnabled,
        .primaryCamera = &apiPrimaryCamera,
        .screenToWorld = &apiScreenToWorld,
        .worldToScreen = &apiWorldToScreen,
        .turnedTile = &apiTurnedTile,
        .tileNeighbors = &apiTileNeighbors,
        .placeStamp = &apiPlaceStamp,
        .tilePrefab = &apiTilePrefab,
    };
}


} // namespace

// Keeps the two function tables of a runtime.
class ManagedGame::Impl
{
public:
    NativeApi native{};
    ManagedApi managed{};
    std::vector<std::string> types;
    std::vector<asset::AddonCommand> editorCommands;
    bool assemblyLoaded = false;
    // A component type outliving this runtime must not call into .NET any more.
    std::shared_ptr<const bool> alive = std::make_shared<const bool>(true);
};

namespace {

#if !defined(__ANDROID__)
#ifdef _WIN32
using HostChar = wchar_t;
[[nodiscard]] std::wstring hostString(const std::filesystem::path& path)
{
    return path.wstring();
}
#else
using HostChar = char;
[[nodiscard]] std::string hostString(const std::filesystem::path& path)
{
    return path.string();
}
#endif

using InitializeForConfig = int (*)(const HostChar* runtimeConfig, const void* parameters, void** context);
using InitializeForCommandLine = int (*)(int argc, const HostChar** argv, const void* parameters, void** context);
using GetRuntimeDelegate = int (*)(void* context, int type, void** result);
using LoadAssemblyAndGetFunctionPointer = int (*)(const HostChar* assemblyPath, const HostChar* typeName,
                                                  const HostChar* methodName, const HostChar* delegateType,
                                                  void* reserved, void** result);
// hostfxr's hdt_load_assembly_and_get_function_pointer.
constexpr int loadAssemblyDelegate = 5;

[[nodiscard]] std::optional<std::string> environmentVariable(const char* name)
{
#ifdef _MSC_VER
    char* value = nullptr;
    std::size_t size = 0;
    if (_dupenv_s(&value, &size, name) != 0 || value == nullptr)
    {
        return std::nullopt;
    }
    std::string result(value);
    std::free(value);
    return result;
#else
    const char* const value = std::getenv(name);
    return value != nullptr ? std::optional(std::string(value)) : std::nullopt;
#endif
}

// The folder .NET is installed in, where hostfxr lives.
[[nodiscard]] std::optional<std::filesystem::path> dotnetRoot()
{
    std::error_code error;
    if (const std::optional<std::string> root = environmentVariable("DOTNET_ROOT"))
    {
        const std::filesystem::path path = core::pathFromUtf8(*root);
        if (std::filesystem::is_directory(path, error))
        {
            return path;
        }
    }
#ifdef _WIN32
    for (const char* const variable : {"ProgramFiles", "ProgramW6432"})
    {
        const std::optional<std::string> programFiles = environmentVariable(variable);
        if (!programFiles)
        {
            continue;
        }
        const std::filesystem::path path = core::pathFromUtf8(*programFiles) / "dotnet";
        if (std::filesystem::is_directory(path, error))
        {
            return path;
        }
    }
#else
    for (const char* const path : {"/usr/share/dotnet", "/usr/lib/dotnet"})
    {
        if (std::filesystem::is_directory(path, error))
        {
            return std::filesystem::path(path);
        }
    }
#endif
    return std::nullopt;
}

// The newest hostfxr next to the .NET installation, or the one an exported game ships.
[[nodiscard]] core::Result<std::filesystem::path> findHostfxr(const std::filesystem::path& managedDirectory)
{
    std::error_code shipped;
#ifdef _WIN32
    const std::filesystem::path host = managedDirectory / "hostfxr.dll";
#else
    const std::filesystem::path host = managedDirectory / "libhostfxr.so";
#endif
    if (std::filesystem::is_regular_file(host, shipped))
    {
        return host;
    }
    const std::optional<std::filesystem::path> root = dotnetRoot();
    if (!root)
    {
        return core::makeError(core::ErrorCode::NotFound, ".NET is not installed (no dotnet folder)");
    }
    std::error_code error;
    std::filesystem::path newest;
    std::string newestName;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator(*root / "host" / "fxr", error))
    {
        const std::string name = core::toUtf8(entry.path().filename());
        if (entry.is_directory(error) && name > newestName)
        {
            newestName = name;
            newest = entry.path();
        }
    }
    if (newest.empty())
    {
        return core::makeError(core::ErrorCode::NotFound, "no .NET host in '{}'", core::toUtf8(*root));
    }
#ifdef _WIN32
    return newest / "hostfxr.dll";
#else
    return newest / "libhostfxr.so";
#endif
}

// .NET, which starts once per process and stays: the runtime cannot be unloaded. Returns the entry
// point of Devex.Managed, which each ManagedGame calls with its function tables.
[[nodiscard]] core::Result<void*> startDotnet(const std::filesystem::path& managedDirectory)
{
    static std::optional<platform::SharedLibrary> hostfxr;
    static void* entryPoint = nullptr;
    if (entryPoint != nullptr)
    {
        return entryPoint;
    }

    const std::filesystem::path runtimeAssembly = managedDirectory / "Devex.Managed.dll";
    std::error_code error;
    if (!std::filesystem::exists(runtimeAssembly, error))
    {
        return core::makeError(core::ErrorCode::NotFound, "'{}' is missing: C# is unavailable",
                               core::toUtf8(runtimeAssembly));
    }
    // An exported game ships .NET with its own configuration; a project uses the engine's.
    std::filesystem::path runtimeConfig = managedDirectory / "Devex.Managed.runtimeconfig.json";
    if (!std::filesystem::exists(runtimeConfig, error))
    {
        for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(managedDirectory, error))
        {
            if (core::toUtf8(entry.path().filename()).ends_with(".runtimeconfig.json"))
            {
                runtimeConfig = entry.path();
                break;
            }
        }
    }
    if (!std::filesystem::exists(runtimeConfig, error))
    {
        return core::makeError(core::ErrorCode::NotFound, "no .NET configuration in '{}'", core::toUtf8(managedDirectory));
    }
    const core::Result<std::filesystem::path> hostfxrPath = findHostfxr(managedDirectory);
    if (!hostfxrPath)
    {
        return std::unexpected(hostfxrPath.error());
    }
    const bool shippedRuntime = hostfxrPath->parent_path() == managedDirectory;

    core::Result<platform::SharedLibrary> library = platform::SharedLibrary::load(*hostfxrPath);
    if (!library)
    {
        return std::unexpected(library.error());
    }
    hostfxr.emplace(std::move(*library));
    const auto initialize =
        reinterpret_cast<InitializeForConfig>(hostfxr->function("hostfxr_initialize_for_runtime_config"));
    const auto initializeApp =
        reinterpret_cast<InitializeForCommandLine>(hostfxr->function("hostfxr_initialize_for_dotnet_command_line"));
    const auto getDelegate = reinterpret_cast<GetRuntimeDelegate>(hostfxr->function("hostfxr_get_runtime_delegate"));
    if (initialize == nullptr || getDelegate == nullptr)
    {
        return core::makeError(core::ErrorCode::Unsupported, "'{}' is not a usable .NET host",
                               core::toUtf8(*hostfxrPath));
    }

    // A .NET shipped with a game holds the whole runtime, which starts from its application; the
    // .NET installed on the machine starts from the configuration of the engine's own assembly.
    void* context = nullptr;
    int status = 0;
    if (shippedRuntime)
    {
        std::filesystem::path application = runtimeConfig;
        application.replace_extension();
        application.replace_extension(".dll");
        const auto path = hostString(application);
        const HostChar* argv[]{path.c_str()};
        status = initializeApp != nullptr ? initializeApp(1, argv, nullptr, &context) : -1;
    }
    else
    {
        const auto config = hostString(runtimeConfig);
        status = initialize(config.c_str(), nullptr, &context);
    }
    if (status != 0 || context == nullptr)
    {
        return core::makeError(core::ErrorCode::Platform, "cannot start .NET for '{}' (status 0x{:x})",
                               core::toUtf8(runtimeConfig), static_cast<unsigned>(status));
    }
    // The context stays open with the runtime.
    void* loader = nullptr;
    if (const int delegateStatus = getDelegate(context, loadAssemblyDelegate, &loader);
        delegateStatus != 0 || loader == nullptr)
    {
        return core::makeError(core::ErrorCode::Platform, "cannot reach the .NET loader (status 0x{:x})",
                               static_cast<unsigned>(delegateStatus));
    }

    const auto assembly = hostString(runtimeAssembly);
    const auto* const unmanagedOnly = reinterpret_cast<const HostChar*>(-1);
    void* found = nullptr;
#ifdef _WIN32
    const int loaded = reinterpret_cast<LoadAssemblyAndGetFunctionPointer>(loader)(
        assembly.c_str(), L"Devex.Bootstrap, Devex.Managed", L"Initialize", unmanagedOnly, nullptr, &found);
#else
    const int loaded = reinterpret_cast<LoadAssemblyAndGetFunctionPointer>(loader)(
        assembly.c_str(), "Devex.Bootstrap, Devex.Managed", "Initialize", unmanagedOnly, nullptr, &found);
#endif
    if (loaded != 0 || found == nullptr)
    {
        return core::makeError(core::ErrorCode::Platform, "cannot start the C# runtime (status 0x{:x})",
                               static_cast<unsigned>(loaded));
    }
    DEVEX_LOG_DEBUG("C# runtime started from {}", core::toUtf8(runtimeAssembly));
    entryPoint = found;
    return entryPoint;
}
#else
// Mono's hosting API, as libmonosgen-2.0.so of the Android packs of .NET exports it (mono/jit/jit.h and
// mono/metadata/*.h of the packs).
using MonoBool = std::int32_t;
union MonoError
{
    std::uint32_t init;
    struct
    {
        std::uint16_t code;
        std::uint16_t privateFlags;
        void* hidden[12];
    } fields;
};
using MonovmInitialize = int (*)(int count, const char** keys, const char** values);
using MonoSetChaining = void (*)(MonoBool enabled);
using MonoLogCallback = void (*)(const char* domain, const char* level, const char* message, MonoBool fatal, void* user);
using MonoSetLogHandler = void (*)(MonoLogCallback callback, void* user);
using MonoJitInitVersion = void* (*)(const char* domainName, const char* runtimeVersion);
using MonoDomainAssemblyOpen = void* (*)(void* domain, const char* path);
using MonoAssemblyGetImage = void* (*)(void* assembly);
using MonoClassFromName = void* (*)(void* image, const char* nameSpace, const char* name);
using MonoClassGetMethodFromName = void* (*)(void* klass, const char* name, int parameterCount);
using MonoUnmanagedCallersOnlyPointer = void* (*)(void* method, MonoError* error);

#if defined(__aarch64__)
constexpr const char* monoRuntimeIdentifier = "android-arm64";
#elif defined(__arm__)
constexpr const char* monoRuntimeIdentifier = "android-arm";
#else
constexpr const char* monoRuntimeIdentifier = "android-x64";
#endif

void forwardMonoLog(const char* domain, const char* level, const char* message, MonoBool fatal, void* user)
{
    static_cast<void>(domain);
    static_cast<void>(user);
    const std::string_view severity = level != nullptr ? level : "";
    if (fatal != 0 || severity == "error" || severity == "critical")
    {
        DEVEX_LOG_ERROR("Mono: {}", message != nullptr ? message : "");
    }
    else if (severity == "warning")
    {
        DEVEX_LOG_WARNING("Mono: {}", message != nullptr ? message : "");
    }
    else
    {
        DEVEX_LOG_DEBUG("Mono: {}", message != nullptr ? message : "");
    }
}

// The properties .NET starts with: the switches of the published runtime configuration, which the trimming of its
// library relied on, then where the assemblies and the native libraries are.
[[nodiscard]] std::vector<std::pair<std::string, std::string>> monoProperties(const std::filesystem::path& managedDirectory,
                                                                              const std::filesystem::path& nativeDirectory)
{
    std::vector<std::pair<std::string, std::string>> properties;
    std::error_code error;
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(managedDirectory, error))
    {
        if (!core::toUtf8(entry.path().filename()).ends_with(".runtimeconfig.json"))
        {
            continue;
        }
        const core::Result<std::string> text = core::readTextFile(entry.path());
        const nlohmann::json configuration = text ? nlohmann::json::parse(*text, nullptr, false) : nlohmann::json();
        if (configuration.is_object() && configuration.contains("runtimeOptions") &&
            configuration["runtimeOptions"].contains("configProperties"))
        {
            for (const auto& [key, value] : configuration["runtimeOptions"]["configProperties"].items())
            {
                properties.emplace_back(key, value.is_string() ? value.get<std::string>() : value.dump());
            }
        }
        break;
    }
    std::string assemblies;
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(managedDirectory, error))
    {
        if (entry.path().extension() == ".dll")
        {
            assemblies += (assemblies.empty() ? "" : ":") + core::toUtf8(entry.path());
        }
    }
    properties.emplace_back("TRUSTED_PLATFORM_ASSEMBLIES", std::move(assemblies));
    properties.emplace_back("APP_PATHS", core::toUtf8(managedDirectory));
    properties.emplace_back("APP_CONTEXT_BASE_DIRECTORY", core::toUtf8(managedDirectory) + "/");
    properties.emplace_back("NATIVE_DLL_SEARCH_DIRECTORIES", core::toUtf8(nativeDirectory) + ":");
    properties.emplace_back("RUNTIME_IDENTIFIER", monoRuntimeIdentifier);
    return properties;
}

// Mono, which .NET ships for Android in place of CoreCLR, and which starts once per process and stays. The activity
// extracted the assemblies into the managed folder; libmonosgen-2.0.so and the native libraries of .NET are beside
// the engine's. Returns the entry point of Devex.Managed, as hostfxr does on a computer.
[[nodiscard]] core::Result<void*> startDotnet(const std::filesystem::path& managedDirectory)
{
    static void* entryPoint = nullptr;
    if (entryPoint != nullptr)
    {
        return entryPoint;
    }
    const std::filesystem::path runtimeAssembly = managedDirectory / "Devex.Managed.dll";
    std::error_code error;
    if (!std::filesystem::exists(runtimeAssembly, error))
    {
        return core::makeError(core::ErrorCode::NotFound, "'{}' is missing: C# is unavailable", core::toUtf8(runtimeAssembly));
    }
    void* const mono = dlopen("libmonosgen-2.0.so", RTLD_NOW | RTLD_GLOBAL);
    if (mono == nullptr)
    {
        const char* const reason = dlerror();
        return core::makeError(core::ErrorCode::NotFound, "Mono is missing: {}", reason != nullptr ? reason : "");
    }
    const auto initialize = reinterpret_cast<MonovmInitialize>(dlsym(mono, "monovm_initialize"));
    const auto setSignalChaining = reinterpret_cast<MonoSetChaining>(dlsym(mono, "mono_set_signal_chaining"));
    const auto setCrashChaining = reinterpret_cast<MonoSetChaining>(dlsym(mono, "mono_set_crash_chaining"));
    const auto setLogHandler = reinterpret_cast<MonoSetLogHandler>(dlsym(mono, "mono_trace_set_log_handler"));
    const auto jitInit = reinterpret_cast<MonoJitInitVersion>(dlsym(mono, "mono_jit_init_version"));
    const auto openAssembly = reinterpret_cast<MonoDomainAssemblyOpen>(dlsym(mono, "mono_domain_assembly_open"));
    const auto imageOf = reinterpret_cast<MonoAssemblyGetImage>(dlsym(mono, "mono_assembly_get_image"));
    const auto classFromName = reinterpret_cast<MonoClassFromName>(dlsym(mono, "mono_class_from_name"));
    const auto methodFromName = reinterpret_cast<MonoClassGetMethodFromName>(dlsym(mono, "mono_class_get_method_from_name"));
    const auto unmanagedPointer =
        reinterpret_cast<MonoUnmanagedCallersOnlyPointer>(dlsym(mono, "mono_method_get_unmanaged_callers_only_ftnptr"));
    if (initialize == nullptr || jitInit == nullptr || openAssembly == nullptr || imageOf == nullptr || classFromName == nullptr ||
        methodFromName == nullptr || unmanagedPointer == nullptr)
    {
        return core::makeError(core::ErrorCode::Unsupported, "libmonosgen-2.0.so lacks the functions of its hosting API");
    }

    // The folder Android installed the native libraries into, that of Mono.
    Dl_info where{};
    const std::filesystem::path nativeDirectory =
        dladdr(reinterpret_cast<void*>(initialize), &where) != 0 && where.dli_fname != nullptr
            ? std::filesystem::path(where.dli_fname).parent_path()
            : std::filesystem::path();
    const std::vector<std::pair<std::string, std::string>> properties = monoProperties(managedDirectory, nativeDirectory);
    std::vector<const char*> keys;
    std::vector<const char*> values;
    for (const auto& [key, value] : properties)
    {
        keys.push_back(key.c_str());
        values.push_back(value.c_str());
    }
    if (const int status = initialize(static_cast<int>(keys.size()), keys.data(), values.data()); status != 0)
    {
        return core::makeError(core::ErrorCode::Platform, "cannot start Mono (status {})", status);
    }
    // The signals Mono does not handle, and the crashes of native code, go on to the handlers Android and the engine
    // installed before it.
    if (setSignalChaining != nullptr)
    {
        setSignalChaining(1);
    }
    if (setCrashChaining != nullptr)
    {
        setCrashChaining(1);
    }
    if (setLogHandler != nullptr)
    {
        setLogHandler(&forwardMonoLog, nullptr);
    }
    void* const domain = jitInit("devex", "mobile");
    if (domain == nullptr)
    {
        return core::makeError(core::ErrorCode::Platform, "Mono cannot start its runtime");
    }
    const std::string assemblyPath = core::toUtf8(runtimeAssembly);
    void* const assembly = openAssembly(domain, assemblyPath.c_str());
    void* const image = assembly != nullptr ? imageOf(assembly) : nullptr;
    void* const bootstrap = image != nullptr ? classFromName(image, "Devex", "Bootstrap") : nullptr;
    void* const method = bootstrap != nullptr ? methodFromName(bootstrap, "Initialize", 2) : nullptr;
    if (method == nullptr)
    {
        return core::makeError(core::ErrorCode::Platform, "Mono cannot load Devex.Bootstrap.Initialize from '{}'", assemblyPath);
    }
    MonoError failure{};
    void* const found = unmanagedPointer(method, &failure);
    if (found == nullptr || failure.fields.code != 0)
    {
        return core::makeError(core::ErrorCode::Platform, "cannot start the C# runtime (Mono error {})", failure.fields.code);
    }
    DEVEX_LOG_INFO("C# runtime started with Mono ({}) from {}", monoRuntimeIdentifier, core::toUtf8(managedDirectory));
    entryPoint = found;
    return entryPoint;
}
#endif

} // namespace

ManagedGame::ManagedGame(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl))
{
}

ManagedGame::~ManagedGame()
{
    unloadAssembly();
}

core::Result<std::unique_ptr<ManagedGame>> ManagedGame::create(const std::filesystem::path& managedDirectory)
{
    const core::Result<void*> entryPoint = startDotnet(managedDirectory);
    if (!entryPoint)
    {
        return std::unexpected(entryPoint.error());
    }
    auto impl = std::make_unique<Impl>();
    impl->native = makeNativeApi();
    BootstrapArguments arguments{.version = bootstrapVersion, .native = &impl->native, .managed = &impl->managed};
    const auto bootstrap = reinterpret_cast<int (*)(void*, int)>(*entryPoint);
    if (const int started = bootstrap(&arguments, static_cast<int>(sizeof(arguments))); started != 0)
    {
        if (started == -2)
        {
            return core::makeError(core::ErrorCode::Platform, "Devex.Managed.dll belongs to another build of the engine");
        }
        return core::makeError(core::ErrorCode::Platform, "the C# runtime refused to start (status {})", started);
    }
    if (impl->managed.loadGame == nullptr || impl->managed.runPhase == nullptr)
    {
        return core::makeError(core::ErrorCode::Platform, "the C# runtime did not fill its functions");
    }
    return std::unique_ptr<ManagedGame>(new ManagedGame(std::move(impl)));
}

core::Result<void> ManagedGame::loadAssembly(const std::filesystem::path& assembly)
{
    unloadAssembly();
    const std::string path = core::toUtf8(assembly);
    const char* description = nullptr;
    // A guard of the editor never jumps back over the frames of .NET, which would be left broken.
    const platform::CrashGuardBarrier barrier;
    if (m_impl->managed.loadGame(path.c_str(), &description) != 0 || description == nullptr)
    {
        return core::makeError(core::ErrorCode::InvalidState, "cannot load '{}'", path);
    }
    m_impl->assemblyLoaded = true;

    const core::Result<serialization::TextDocument> document = serialization::parseText(description);
    if (!document)
    {
        unloadAssembly();
        return core::makeError(document.error().code, "the C# components cannot be read: {}", document.error().message);
    }

    // Each [component] section and the [field] sections that follow describe one type.
    std::string typeName;
    std::vector<std::string> typeFormerNames;
    std::vector<scene::DynamicField> fields;
    const auto registerType = [&]() {
        if (typeName.empty())
        {
            return;
        }
        // A new component starts with the values the C# class gives its fields.
        auto initialize = [alive = std::weak_ptr<const bool>(m_impl->alive), managed = &m_impl->managed,
                           name = typeName](void* component) {
            if (!alive.expired())
            {
                managed->applyDefaults(name.c_str(), component);
            }
        };
        core::Result<std::shared_ptr<const scene::DynamicComponentLayout>> layout =
            scene::DynamicComponentLayout::create(typeName, fields, std::move(initialize), std::move(typeFormerNames));
        if (!layout)
        {
            DEVEX_LOG_ERROR("The C# component {} is ignored: {}", typeName, layout.error());
        }
        else if (!scene::componentRegistry().addDynamic(*layout))
        {
            DEVEX_LOG_ERROR("The C# component {} is ignored: a component already has this name", typeName);
        }
        else
        {
            const scene::ComponentType& type = *scene::componentRegistry().find(typeName);
            m_impl->managed.setTypeLayout(typeName.c_str(), type.index, (*layout)->offsets().data(),
                                          static_cast<int>((*layout)->offsets().size()));
            m_impl->types.push_back(typeName);
        }
        typeName.clear();
        typeFormerNames.clear();
        fields.clear();
    };

    for (const serialization::TextSection& section : document->sections)
    {
        if (section.type == "editor_command")
        {
            const auto* id = serialization::stringAttribute(section, "id");
            const auto* addon = serialization::stringAttribute(section, "addon");
            const auto* name = serialization::stringAttribute(section, "name");
            if (id != nullptr && addon != nullptr && name != nullptr && asset::validAddonId(*addon))
                m_impl->editorCommands.push_back({*addon, *id, *name});
        }
        if (section.type == "component")
        {
            registerType();
            if (const std::string* const name = serialization::stringAttribute(section, "type"))
            {
                typeName = *name;
            }
            if (const std::string* const was = serialization::stringAttribute(section, "was"))
            {
                typeFormerNames = reflection::splitFormerNames(*was);
            }
        }
        else if (section.type == "field" && !typeName.empty())
        {
            if (std::optional<scene::DynamicField> field = parseField(section))
            {
                fields.push_back(std::move(*field));
            }
        }
    }
    registerType();
    return {};
}

void ManagedGame::unloadAssembly()
{
    if (!m_impl->assemblyLoaded)
    {
        return;
    }
    for (const std::string& name : m_impl->types)
    {
        static_cast<void>(scene::componentRegistry().remove(name));
    }
    m_impl->types.clear();
    m_impl->editorCommands.clear();
    {
        const platform::CrashGuardBarrier barrier;
        m_impl->managed.unloadGame();
    }
    m_impl->assemblyLoaded = false;
}

bool ManagedGame::hasAssembly() const noexcept
{
    return m_impl->assemblyLoaded;
}

std::span<const std::string> ManagedGame::componentTypes() const noexcept
{
    return m_impl->types;
}

void ManagedGame::runPhase(Frame& frame, SystemPhase phase)
{
    if (!m_impl->assemblyLoaded || frame.scene == nullptr)
    {
        return;
    }
    currentFrame() = &frame;
    {
        const platform::CrashGuardBarrier barrier;
        // A private flag in the existing phase word keeps the bootstrap function table unchanged.
        const int phaseWord = static_cast<int>(phase) | (frame.keepInstances ? 0x100 : 0) |
                              (phase == SystemPhase::Start && hasGlobals(*frame.scene) ? 0x200 : 0);
        m_impl->managed.runPhase(frame.scene, phaseWord, static_cast<float>(frame.delta.count()));
    }
    currentFrame() = nullptr;
}

std::span<const asset::AddonCommand> ManagedGame::editorCommands() const noexcept
{
    return m_impl->editorCommands;
}

core::Result<void> ManagedGame::runEditorCommand(Frame& frame, std::string_view id,
                                                 std::span<const scene::Entity> selection)
{
    if (!m_impl->assemblyLoaded || frame.scene == nullptr ||
        m_impl->managed.runEditorCommand == nullptr)
        return core::makeError(core::ErrorCode::InvalidState, "No C# editor commands are loaded");
    currentFrame() = &frame;
    int status = -1;
    {
        const platform::CrashGuardBarrier barrier;
        const std::string key(id);
        status = m_impl->managed.runEditorCommand(frame.scene, key.c_str(), selection.data(),
                                                  static_cast<int>(selection.size()));
    }
    currentFrame() = nullptr;
    if (status != 0)
        return core::makeError(core::ErrorCode::InvalidState,
                               "The addon command failed; its scene changes were discarded");
    return {};
}

std::size_t ManagedGame::release(scene::Scene& scene) const
{
    std::size_t preserved = 0;
    for (const std::string& name : m_impl->types)
    {
        if (const scene::ComponentType* const type = scene::componentRegistry().find(name))
        {
            preserved += scene::preserveComponentPool(scene, type->index);
        }
    }
    return preserved;
}

bool ManagedGame::isDebuggerAttached() const
{
    return m_impl->managed.isDebuggerAttached != nullptr && m_impl->managed.isDebuggerAttached() != 0;
}

} // namespace devex::runtime::detail
