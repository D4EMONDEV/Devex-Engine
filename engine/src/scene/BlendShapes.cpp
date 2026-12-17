#include <devex/scene/BlendShapes.hpp>

#include <devex/scene/AnimationComponents.hpp>
#include <devex/scene/ComponentRegistry.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/Scene.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>

namespace devex::scene {

namespace {

template <typename Renderer>
[[nodiscard]] BlendShapeWeights weightsOf(Renderer* renderer) noexcept
{
    return renderer != nullptr ? BlendShapeWeights{&renderer->blendShapeNames, &renderer->blendShapeWeights} : BlendShapeWeights{};
}

[[nodiscard]] std::array<BlendShapeWeights, 2> renderersOf(Scene& scene, Entity entity)
{
    return scene.isAlive(entity) ? std::array{weightsOf(scene.tryGet<SkinnedMeshRenderer>(entity)), weightsOf(scene.tryGet<MeshRenderer>(entity))}
                                 : std::array<BlendShapeWeights, 2>{};
}

} // namespace

std::optional<float> BlendShapeWeights::find(std::string_view name) const
{
    if (!isValid())
    {
        return std::nullopt;
    }
    const auto index = static_cast<std::size_t>(std::distance(names->begin(), std::ranges::find(*names, name)));
    return index < names->size() && index < weights->size() ? std::optional((*weights)[index]) : std::nullopt;
}

void BlendShapeWeights::set(std::string_view name, float weight) const
{
    if (!isValid())
    {
        return;
    }
    // The two lists stay as long as each other, whatever a file or code left in them.
    weights->resize(names->size(), 0.0f);
    const auto found = std::ranges::find(*names, name);
    if (found != names->end())
    {
        (*weights)[static_cast<std::size_t>(std::distance(names->begin(), found))] = weight;
        return;
    }
    names->emplace_back(name);
    weights->push_back(weight);
}

bool BlendShapeWeights::erase(std::string_view name) const
{
    if (!isValid())
    {
        return false;
    }
    const auto found = std::ranges::find(*names, name);
    if (found == names->end())
    {
        return false;
    }
    const auto index = std::distance(names->begin(), found);
    names->erase(found);
    if (static_cast<std::size_t>(index) < weights->size())
    {
        weights->erase(weights->begin() + index);
    }
    return true;
}

BlendShapeWeights blendShapeWeights(const ComponentType& type, void* component)
{
    if (component == nullptr || type.type == nullptr)
    {
        return {};
    }
    const reflection::FieldInfo* const names = type.type->findField(blendShapeNamesField);
    const reflection::FieldInfo* const weights = type.type->findField(blendShapeWeightsField);
    if (names == nullptr || weights == nullptr || names->list == nullptr || weights->list == nullptr ||
        names->kind != reflection::ValueKind::String || weights->kind != reflection::ValueKind::Float)
    {
        return {};
    }
    return {static_cast<std::vector<std::string>*>(names->address(component)), static_cast<std::vector<float>*>(weights->address(component))};
}

bool setBlendShape(Scene& scene, Entity entity, std::string_view name, float weight)
{
    bool any = false;
    for (const BlendShapeWeights& weights : renderersOf(scene, entity))
    {
        weights.set(name, weight);
        any |= weights.isValid();
    }
    return any;
}

std::optional<float> blendShape(Scene& scene, Entity entity, std::string_view name)
{
    for (const BlendShapeWeights& weights : renderersOf(scene, entity))
    {
        if (const std::optional<float> weight = weights.find(name))
        {
            return weight;
        }
    }
    return std::nullopt;
}

} // namespace devex::scene
