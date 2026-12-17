#include <devex/scene/AnimationComponents.hpp>
#include <devex/scene/ParticleComponents.hpp>
#include <devex/scene/AudioComponents.hpp>
#include <devex/scene/Camera2DComponents.hpp>
#include <devex/scene/IkComponents.hpp>
#include <devex/scene/ComponentRegistry.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/CsgComponents.hpp>
#include <devex/scene/GridMapComponents.hpp>
#include <devex/scene/NavigationComponents.hpp>
#include <devex/scene/NetworkComponents.hpp>
#include <devex/scene/PathComponents.hpp>
#include <devex/scene/Physics2DComponents.hpp>
#include <devex/scene/PhysicsComponents.hpp>
#include <devex/scene/JointComponents.hpp>
#include <devex/scene/Light2DComponents.hpp>
#include <devex/scene/Shape2DComponents.hpp>
#include <devex/scene/SpriteComponents.hpp>
#include <devex/scene/TilemapComponents.hpp>
#include <devex/scene/UiComponents.hpp>

#include <vector>

namespace devex::scene {

const ComponentType* ComponentRegistry::findExact(std::string_view name) const noexcept
{
    for (const ComponentType& type : m_types)
    {
        if (type.name() == name)
        {
            return &type;
        }
    }
    return nullptr;
}

const ComponentType* ComponentRegistry::find(std::string_view name) const noexcept
{
    if (const ComponentType* const exact = findExact(name))
    {
        return exact;
    }
    for (const ComponentType& type : m_types)
    {
        if (std::ranges::find(type.type->formerNames, name) != type.type->formerNames.end())
        {
            return &type;
        }
    }
    return nullptr;
}

bool ComponentRegistry::remove(std::string_view name)
{
    if (std::erase_if(m_types, [name](const ComponentType& type) { return type.name() == name; }) == 0)
    {
        return false;
    }
    ++m_generation;
    return true;
}

const ComponentType* ComponentRegistry::findByIndex(std::size_t index) const noexcept
{
    for (const ComponentType& type : m_types)
    {
        if (type.index == index)
        {
            return &type;
        }
    }
    return nullptr;
}

std::span<const ComponentType> ComponentRegistry::types() const noexcept
{
    return m_types;
}

bool ComponentRegistry::addDynamic(std::shared_ptr<const DynamicComponentLayout> layout)
{
    const std::string_view name = layout->type().name;
    if (findExact(name) != nullptr)
    {
        return false;
    }
    // Types described at runtime get their index from their name, so that a scene loaded before the
    // type came back finds the same pool.
    const std::size_t index = detail::componentTypeIndex(std::string("dynamic:") + std::string(name));
    m_types.push_back({
        .type = &layout->type(),
        .index = index,
        .emplace = [index, layout](Scene& scene, Entity entity) -> void* {
            return scene.dynamicPool(index, layout).emplace(entity);
        },
        .find = [index](const Scene& scene, Entity entity) -> const void* {
            const DynamicComponentPool* const pool = scene.dynamicPool(index);
            return pool != nullptr ? pool->find(entity) : nullptr;
        },
        .findMutable = [index](Scene& scene, Entity entity) -> void* {
            DynamicComponentPool* const pool = scene.dynamicPool(index);
            return pool != nullptr ? pool->find(entity) : nullptr;
        },
        .remove = [index](Scene& scene, Entity entity) {
            if (DynamicComponentPool* const pool = scene.dynamicPool(index))
            {
                pool->remove(entity);
            }
        },
        .layout = std::move(layout),
    });
    ++m_generation;
    return true;
}

ComponentRegistry& componentRegistry()
{
    static ComponentRegistry registry = [] {
        ComponentRegistry builtins;
        builtins.add<Transform>();
        builtins.add<MeshRenderer>();
        builtins.add<SkinnedMeshRenderer>();
        builtins.add<Animator>();
        builtins.add<AnimationPlayer>();
        builtins.add<TwoBoneIk>();
        builtins.add<ChainIk>();
        builtins.add<LookAtIk>();
        builtins.add<Tweener>();
        builtins.add<ParticleEmitter>();
        builtins.add<TrailRenderer>();
        builtins.add<SpriteRenderer>();
        builtins.add<SpriteAnimator>();
        builtins.add<Tilemap>();
        builtins.add<Line2D>();
        builtins.add<Polygon2D>();
        builtins.add<YSort>();
        builtins.add<Parallax2D>();
        builtins.add<PointLight2D>();
        builtins.add<DirectionalLight2D>();
        builtins.add<LightOccluder2D>();
        builtins.add<CanvasModulate>();
        builtins.add<Camera>();
        builtins.add<Camera2D>();
        builtins.add<DirectionalLight>();
        builtins.add<PointLight>();
        builtins.add<SpotLight>();
        builtins.add<Environment>();
        builtins.add<Atmosphere>();
        builtins.add<Fog>();
        builtins.add<Decal>();
        builtins.add<VolumetricFog>();
        builtins.add<GlobalIllumination>();
        builtins.add<FogVolume>();
        builtins.add<PostProcessVolume>();
        builtins.add<Terrain>();
        builtins.add<ReflectionProbe>();
        builtins.add<LightProbeVolume>();
        builtins.add<RigidBody>();
        builtins.add<BoxCollider>();
        builtins.add<SphereCollider>();
        builtins.add<CapsuleCollider>();
        builtins.add<CylinderCollider>();
        builtins.add<MeshCollider>();
        builtins.add<CharacterController>();
        builtins.add<RigidBody2D>();
        builtins.add<BoxCollider2D>();
        builtins.add<CircleCollider2D>();
        builtins.add<CapsuleCollider2D>();
        builtins.add<PolygonCollider2D>();
        builtins.add<TilemapCollider2D>();
        builtins.add<CharacterController2D>();
        builtins.add<HingeJoint>();
        builtins.add<SliderJoint>();
        builtins.add<DistanceJoint>();
        builtins.add<FixedJoint>();
        builtins.add<HingeJoint2D>();
        builtins.add<SliderJoint2D>();
        builtins.add<DistanceJoint2D>();
        builtins.add<FixedJoint2D>();
        builtins.add<NavMeshSurface>();
        builtins.add<NetworkSpawner>();
        builtins.add<NetworkSync>();
        builtins.add<Path3D>();
        builtins.add<PathFollower>();
        builtins.add<CsgBox>();
        builtins.add<CsgSphere>();
        builtins.add<CsgCylinder>();
        builtins.add<CsgPath>();
        builtins.add<CsgCombiner>();
        builtins.add<GridMap>();
        builtins.add<NavMeshAgent>();
        builtins.add<NavMeshObstacle>();
        builtins.add<AudioSource>();
        builtins.add<AudioListener>();
        builtins.add<Canvas>();
        builtins.add<UiRect>();
        builtins.add<UiImage>();
        builtins.add<UiText>();
        builtins.add<UiButton>();
        builtins.add<UiInput>();
        builtins.add<UiBinding>();
        builtins.add<UiSlider>();
        builtins.add<UiToggle>();
        builtins.add<UiLayout>();
        builtins.add<UiScroll>();
        builtins.add<UiPopup>();
        builtins.add<UiContextMenu>();
        builtins.add<UiTooltip>();
        builtins.add<UiDropdown>();
        builtins.add<UiSplitter>();
        builtins.add<UiFoldout>();
        builtins.add<UiVirtualList>();
        builtins.add<UiTable>();
        builtins.add<UiTableRow>();
        builtins.add<UiDragSource>();
        builtins.add<UiDropTarget>();
        builtins.add<UiNumberField>();
        builtins.add<UiColorPicker>();
        builtins.add<UiPlot>();
        builtins.add<UiLine>();
        builtins.add<UiTextArea>();
        builtins.add<UiTouchButton>();
        builtins.add<UiTouchStick>();
        return builtins;
    }();
    return registry;
}

} // namespace devex::scene
