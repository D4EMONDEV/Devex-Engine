#pragma once

#include <devex/core/Export.hpp>

#include <devex/scene/Entity.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The blend shapes an object shows of its mesh, the morph targets of glTF: a smile, a closed eye, a dent. Each renderer
// (MeshRenderer, SkinnedMeshRenderer) keeps their weights by name in two hidden fields, 0 for the mesh as it was made and 1
// for the whole shape; those it gives none keep the weight their file gives them. The clips of a model move them, as tweens
// and the tracks of an AnimationPlayer do by the field "SkinnedMeshRenderer.blend_shapes/smile".
namespace devex::scene {

class Scene;
struct ComponentType;

// The fields that keep them: the names, and the weights in the same order.
inline constexpr std::string_view blendShapeNamesField = "blend_shape_names";
inline constexpr std::string_view blendShapeWeightsField = "blend_shape_weights";
// What names one of them, before its name.
inline constexpr std::string_view blendShapePrefix = "blend_shapes/";

// The weights a component keeps, changed in place.
struct DEVEX_API BlendShapeWeights
{
    std::vector<std::string>* names = nullptr;
    std::vector<float>* weights = nullptr;

    [[nodiscard]] bool isValid() const noexcept
    {
        return names != nullptr && weights != nullptr;
    }
    // The weight given to the shape, nullopt when it keeps the one of its file.
    [[nodiscard]] std::optional<float> find(std::string_view name) const;
    void set(std::string_view name, float weight) const;
    // Lets the shape take the weight of its file again; false when it had none of its own.
    bool erase(std::string_view name) const;
};

// The weights of a component, by its reflection; invalid for a type that keeps none.
[[nodiscard]] DEVEX_API BlendShapeWeights blendShapeWeights(const ComponentType& type, void* component);

// Gives the weight to every renderer of the entity; false when it has none.
DEVEX_API bool setBlendShape(Scene& scene, Entity entity, std::string_view name, float weight);
// The weight the first renderer of the entity gives the shape, nullopt when none gives one.
[[nodiscard]] DEVEX_API std::optional<float> blendShape(Scene& scene, Entity entity, std::string_view name);

} // namespace devex::scene
