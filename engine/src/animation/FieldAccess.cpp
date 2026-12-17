#include "FieldAccess.hpp"

#include <devex/scene/BlendShapes.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace devex::animation::detail {
namespace {

using asset::AnimationValueKind;
using reflection::ValueKind;

// "instance_shader_parameters/flash" names the instance uniform flash.
[[nodiscard]] std::string_view uniformOf(std::string_view fieldName) noexcept
{
    const std::string_view field = scene::instanceShaderParametersField;
    return fieldName.size() > field.size() + 1 && fieldName.starts_with(field) && fieldName[field.size()] == '/'
               ? fieldName.substr(field.size() + 1)
               : std::string_view{};
}

[[nodiscard]] std::optional<FieldShape> shapeOfKind(ValueKind kind) noexcept
{
    switch (kind)
    {
    case ValueKind::Float:
        return FieldShape{AnimationValueKind::Number, 1};
    case ValueKind::Vec2:
        return FieldShape{AnimationValueKind::Number, 2};
    case ValueKind::Vec3:
        return FieldShape{AnimationValueKind::Number, 3};
    case ValueKind::Vec4:
        return FieldShape{AnimationValueKind::Number, 4};
    case ValueKind::Quat:
        return FieldShape{AnimationValueKind::Rotation, 4};
    case ValueKind::Bool:
        return FieldShape{AnimationValueKind::Flag, 1};
    case ValueKind::Int32:
    case ValueKind::UInt32:
        return FieldShape{AnimationValueKind::Integer, 1};
    case ValueKind::String:
    case ValueKind::Enum:
        return FieldShape{AnimationValueKind::Text, 1};
    case ValueKind::AssetId:
        return FieldShape{AnimationValueKind::Asset, 1};
    case ValueKind::Uuid:
    case ValueKind::Entity:
        break;
    }
    return std::nullopt;
}

[[nodiscard]] std::uint32_t readEnum(const reflection::FieldInfo& field, const void* address) noexcept
{
    return field.enumSize == 1 ? *static_cast<const std::uint8_t*>(address) : *static_cast<const std::uint32_t*>(address);
}

} // namespace

std::optional<FieldShape> shapeOf(const FieldTarget& target) noexcept
{
    return target.field == nullptr ? std::optional(FieldShape{AnimationValueKind::Number, target.shape.empty() ? 4u : 1u}) : shapeOfKind(target.field->kind);
}

std::pair<std::string_view, std::string_view> splitField(std::string_view path) noexcept
{
    const std::size_t dot = path.find('.');
    return dot == std::string_view::npos ? std::pair{path, std::string_view{}} : std::pair{path.substr(0, dot), path.substr(dot + 1)};
}

core::Result<FieldTarget> resolveField(scene::Scene& scene, scene::Entity entity, std::string_view path, bool numbersOnly)
{
    const auto [componentName, fieldName] = splitField(path);
    const scene::ComponentType* const component = scene::componentRegistry().find(componentName);
    if (component == nullptr)
    {
        return core::makeError(core::ErrorCode::NotFound, "no component {} for '{}'", componentName, path);
    }
    if (const std::string_view uniform = uniformOf(fieldName); !uniform.empty())
    {
        void* const found = scene.isAlive(entity) ? component->findMutable(scene, entity) : nullptr;
        if (found == nullptr)
        {
            return core::makeError(core::ErrorCode::NotFound, "the entity has no {}", componentName);
        }
        if (!scene::instanceShaderValues(*component, found).isValid())
        {
            return core::makeError(core::ErrorCode::InvalidArgument, "{} gives no instance uniforms to a shader", componentName);
        }
        return FieldTarget{.component = component, .uniform = std::string(uniform)};
    }
    if (fieldName.starts_with(scene::blendShapePrefix) && fieldName.size() > scene::blendShapePrefix.size())
    {
        void* const found = scene.isAlive(entity) ? component->findMutable(scene, entity) : nullptr;
        if (found == nullptr)
        {
            return core::makeError(core::ErrorCode::NotFound, "the entity has no {}", componentName);
        }
        if (!scene::blendShapeWeights(*component, found).isValid())
        {
            return core::makeError(core::ErrorCode::InvalidArgument, "{} shows no blend shapes", componentName);
        }
        return FieldTarget{.component = component, .shape = std::string(fieldName.substr(scene::blendShapePrefix.size()))};
    }
    const reflection::FieldInfo* const field = component->type->findField(fieldName);
    const std::optional<FieldShape> shape = field != nullptr && field->list == nullptr ? shapeOfKind(field->kind) : std::nullopt;
    if (!shape || (numbersOnly && !asset::mixes(shape->kind)))
    {
        return core::makeError(core::ErrorCode::InvalidArgument, "{} has no field {} {}", componentName, fieldName,
                               numbersOnly ? "holding a number, a vector, a color or a rotation" : "that can be animated");
    }
    if (!scene.isAlive(entity) || component->find(scene, entity) == nullptr)
    {
        return core::makeError(core::ErrorCode::NotFound, "the entity has no {}", componentName);
    }
    return FieldTarget{.component = component, .field = field};
}

math::Vec4 readNumbers(ValueKind kind, const void* address) noexcept
{
    switch (kind)
    {
    case ValueKind::Float:
        return {*static_cast<const float*>(address), 0.0f, 0.0f, 0.0f};
    case ValueKind::Vec2:
        return {*static_cast<const math::Vec2*>(address), 0.0f, 0.0f};
    case ValueKind::Vec3:
        return {*static_cast<const math::Vec3*>(address), 0.0f};
    case ValueKind::Vec4:
        return *static_cast<const math::Vec4*>(address);
    case ValueKind::Quat: {
        const math::Quat rotation = *static_cast<const math::Quat*>(address);
        return {rotation.x, rotation.y, rotation.z, rotation.w};
    }
    default:
        return math::Vec4{0.0f};
    }
}

void writeNumbers(ValueKind kind, void* address, math::Vec4 value) noexcept
{
    switch (kind)
    {
    case ValueKind::Float:
        *static_cast<float*>(address) = value.x;
        break;
    case ValueKind::Vec2:
        *static_cast<math::Vec2*>(address) = math::Vec2{value};
        break;
    case ValueKind::Vec3:
        *static_cast<math::Vec3*>(address) = math::Vec3{value};
        break;
    case ValueKind::Vec4:
        *static_cast<math::Vec4*>(address) = value;
        break;
    case ValueKind::Quat:
        *static_cast<math::Quat*>(address) = math::normalize(math::Quat{value.w, value.x, value.y, value.z});
        break;
    default:
        break;
    }
}

std::optional<asset::AnimationKey> readKey(const FieldTarget& target, const void* component)
{
    asset::AnimationKey key;
    if (!target.shape.empty())
    {
        // Only read here. A shape without a weight of its own shows as its file has it, most often not at all.
        key.value.x = scene::blendShapeWeights(*target.component, const_cast<void*>(component)).find(target.shape).value_or(0.0f);
        return key;
    }
    if (target.field == nullptr)
    {
        // Only read here.
        const std::optional<math::Vec4> value =
            scene::instanceShaderValues(*target.component, const_cast<void*>(component)).find(target.uniform);
        if (!value)
        {
            return std::nullopt;
        }
        key.value = *value;
        return key;
    }
    const reflection::FieldInfo& field = *target.field;
    const void* const address = field.address(component);
    switch (field.kind)
    {
    case ValueKind::Bool:
        key.value.x = *static_cast<const bool*>(address) ? 1.0f : 0.0f;
        break;
    case ValueKind::Int32:
        key.value.x = static_cast<float>(*static_cast<const std::int32_t*>(address));
        break;
    case ValueKind::UInt32:
        key.value.x = static_cast<float>(*static_cast<const std::uint32_t*>(address));
        break;
    case ValueKind::String:
        key.text = *static_cast<const std::string*>(address);
        break;
    case ValueKind::Enum:
        if (const std::uint32_t value = readEnum(field, address); value < field.enumNames.size())
        {
            key.text = field.enumNames[value];
        }
        break;
    case ValueKind::AssetId:
        key.asset = *static_cast<const asset::AssetId*>(address);
        break;
    default:
        key.value = readNumbers(field.kind, address);
        break;
    }
    return key;
}

bool writeKey(const FieldTarget& target, void* component, AnimationValueKind kind, const asset::AnimationKey& key)
{
    const std::optional<FieldShape> shape = shapeOf(target);
    if (!shape || shape->kind != kind)
    {
        return false;
    }
    if (!target.shape.empty())
    {
        scene::blendShapeWeights(*target.component, component).set(target.shape, key.value.x);
        return true;
    }
    if (target.field == nullptr)
    {
        scene::instanceShaderValues(*target.component, component).set(target.uniform, key.value);
        return true;
    }
    const reflection::FieldInfo& field = *target.field;
    void* const address = field.address(component);
    switch (field.kind)
    {
    case ValueKind::Bool:
        *static_cast<bool*>(address) = key.value.x != 0.0f;
        break;
    case ValueKind::Int32:
        *static_cast<std::int32_t*>(address) = static_cast<std::int32_t>(std::lround(key.value.x));
        break;
    case ValueKind::UInt32:
        *static_cast<std::uint32_t*>(address) = static_cast<std::uint32_t>(std::max(std::lround(key.value.x), 0L));
        break;
    case ValueKind::String:
        if (std::string& text = *static_cast<std::string*>(address); text != key.text)
        {
            text = key.text;
        }
        break;
    case ValueKind::Enum:
    {
        const auto found = std::ranges::find(field.enumNames, std::string_view(key.text));
        if (found == field.enumNames.end())
        {
            return false;
        }
        const auto value = static_cast<std::uint32_t>(std::distance(field.enumNames.begin(), found));
        if (field.enumSize == 1)
        {
            *static_cast<std::uint8_t*>(address) = static_cast<std::uint8_t>(value);
        }
        else
        {
            *static_cast<std::uint32_t*>(address) = value;
        }
        break;
    }
    case ValueKind::AssetId:
        *static_cast<asset::AssetId*>(address) = key.asset;
        break;
    default:
        writeNumbers(field.kind, address, key.value);
        break;
    }
    return true;
}

} // namespace devex::animation::detail
