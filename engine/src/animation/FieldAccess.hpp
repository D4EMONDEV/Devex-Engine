#pragma once

// How animations reach the fields of components by their names, "Component.field", for the tweens and for the tracks of the
// AnimationPlayer: any field that holds a number, a vector, a color or a rotation, the uniforms a renderer gives its shader,
// "Component.instance_shader_parameters/uniform", the blend shapes it shows, "Component.blend_shapes/smile", and for tracks
// those that change at once, such as a switch or a sprite.

#include <devex/asset/AnimationLibraryData.hpp>
#include <devex/core/Error.hpp>
#include <devex/math/Math.hpp>
#include <devex/reflection/Reflection.hpp>
#include <devex/scene/ComponentRegistry.hpp>
#include <devex/scene/InstanceShaderParameters.hpp>
#include <devex/scene/Scene.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace devex::animation::detail {

// A field found by its name. Types register again when game code reloads: it holds until the registry changes.
struct FieldTarget
{
    const scene::ComponentType* component = nullptr;
    // Null for an instance uniform, which `uniform` names, and for a blend shape, which `shape` does.
    const reflection::FieldInfo* field = nullptr;
    std::string uniform;
    std::string shape;
};

// What the keys of a track hold for a field, and how many numbers.
struct FieldShape
{
    asset::AnimationValueKind kind = asset::AnimationValueKind::Number;
    std::uint32_t components = 1;
};

// Nothing for a field no track animates: a list, a reference to an entity.
[[nodiscard]] std::optional<FieldShape> shapeOf(const FieldTarget& target) noexcept;

// "Component.field" split in two.
[[nodiscard]] std::pair<std::string_view, std::string_view> splitField(std::string_view path) noexcept;

// The field of an entity, or why it cannot be animated. `numbersOnly` refuses what changes at once, as tweens do.
[[nodiscard]] core::Result<FieldTarget> resolveField(scene::Scene& scene, scene::Entity entity, std::string_view path, bool numbersOnly);

// The value of a number, a vector, a color or a rotation in four numbers; a rotation as its quaternion, x, y, z, w.
[[nodiscard]] math::Vec4 readNumbers(reflection::ValueKind kind, const void* address) noexcept;
void writeNumbers(reflection::ValueKind kind, void* address, math::Vec4 value) noexcept;

// The value of the field as a key holds it. A uniform the renderer gives no value has none.
[[nodiscard]] std::optional<asset::AnimationKey> readKey(const FieldTarget& target, const void* component);
// Writes what a key holds into the field; false when the field holds another kind of value.
bool writeKey(const FieldTarget& target, void* component, asset::AnimationValueKind kind, const asset::AnimationKey& key);

} // namespace devex::animation::detail
