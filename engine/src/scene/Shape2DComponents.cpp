#include <devex/scene/Shape2DComponents.hpp>

namespace devex::scene {

DEVEX_REFLECT(Line2D)
{
    // Drawn in the view: the list of points is there to type exact ones.
    type.field("points", &Line2D::points, {.group = "Line"})
        .field("closed", &Line2D::closed)
        .field("width", &Line2D::width)
        .field("width_curve", &Line2D::widthCurve, {.assetType = "curve"})
        .field("color", &Line2D::color, {.color = true, .group = "Fill"})
        .field("gradient", &Line2D::gradient, {.color = true})
        .field("intensity", &Line2D::intensity)
        .field("texture", &Line2D::texture, {.assetType = "texture"})
        .field("texture_mode", &Line2D::textureMode)
        .field("joint_mode", &Line2D::jointMode, {.group = "Joints and Caps"})
        .field("begin_cap", &Line2D::beginCap)
        .field("end_cap", &Line2D::endCap)
        .field("sharp_limit", &Line2D::sharpLimit)
        .field("round_precision", &Line2D::roundPrecision)
        .field("antialiased", &Line2D::antialiased)
        .field("sorting_layer", &Line2D::sortingLayer, {.sortingLayer = true, .group = "Ordering"})
        .field("order", &Line2D::order)
        .field("blend", &Line2D::blend)
        .field("lit", &Line2D::lit, {.group = "Lighting"})
        .field("unshaded", &Line2D::unshaded)
        .field("light_mask", &Line2D::lightMask, {.bits = true})
        .field("material", &Line2D::material, {.assetType = "material", .group = "Material"})
        .field("instance_shader_parameters", &Line2D::instanceShaderParameters, {.hidden = true})
        .field("instance_shader_values", &Line2D::instanceShaderValues, {.hidden = true});
}

DEVEX_REFLECT(Polygon2D)
{
    type.field("points", &Polygon2D::points, {.group = "Polygon"})
        .field("color", &Polygon2D::color, {.color = true, .group = "Fill"})
        .field("vertex_colors", &Polygon2D::vertexColors, {.color = true})
        .field("intensity", &Polygon2D::intensity)
        .field("antialiased", &Polygon2D::antialiased)
        .field("texture", &Polygon2D::texture, {.assetType = "texture", .group = "Texture"})
        .field("texture_size", &Polygon2D::textureSize)
        .field("texture_offset", &Polygon2D::textureOffset)
        .field("texture_rotation", &Polygon2D::textureRotation, {.angle = true})
        .field("uvs", &Polygon2D::uvs)
        .field("sorting_layer", &Polygon2D::sortingLayer, {.sortingLayer = true, .group = "Ordering"})
        .field("order", &Polygon2D::order)
        .field("blend", &Polygon2D::blend)
        .field("lit", &Polygon2D::lit, {.group = "Lighting"})
        .field("unshaded", &Polygon2D::unshaded)
        .field("light_mask", &Polygon2D::lightMask, {.bits = true})
        .field("material", &Polygon2D::material, {.assetType = "material", .group = "Material"})
        .field("instance_shader_parameters", &Polygon2D::instanceShaderParameters, {.hidden = true})
        .field("instance_shader_values", &Polygon2D::instanceShaderValues, {.hidden = true});
}

} // namespace devex::scene
