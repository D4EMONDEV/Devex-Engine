#include <devex/scene/Camera2DComponents.hpp>

namespace devex::scene {

DEVEX_REFLECT(Camera2D)
{
    type.field("enabled", &Camera2D::enabled, {.group = "Follow"})
        .field("target", &Camera2D::target)
        .field("offset", &Camera2D::offset)
        .field("ignore_rotation", &Camera2D::ignoreRotation)
        .field("position_smoothing", &Camera2D::positionSmoothing, {.group = "Smoothing"})
        .field("position_speed", &Camera2D::positionSpeed)
        .field("rotation_smoothing", &Camera2D::rotationSmoothing)
        .field("rotation_speed", &Camera2D::rotationSpeed)
        .field("drag_horizontal", &Camera2D::dragHorizontal, {.group = "Drag Margins"})
        .field("drag_vertical", &Camera2D::dragVertical)
        .field("drag_left", &Camera2D::dragLeft)
        .field("drag_right", &Camera2D::dragRight)
        .field("drag_top", &Camera2D::dragTop)
        .field("drag_bottom", &Camera2D::dragBottom)
        .field("limited", &Camera2D::limited, {.group = "Limits"})
        .field("limit_left", &Camera2D::limitLeft)
        .field("limit_right", &Camera2D::limitRight)
        .field("limit_bottom", &Camera2D::limitBottom)
        .field("limit_top", &Camera2D::limitTop)
        .field("limit_smoothed", &Camera2D::limitSmoothed)
        .field("shake_distance", &Camera2D::shakeDistance, {.group = "Shake"})
        .field("shake_angle", &Camera2D::shakeAngle, {.angle = true})
        .field("shake_frequency", &Camera2D::shakeFrequency)
        .field("shake_decay", &Camera2D::shakeDecay)
        .field("shake", &Camera2D::shake, {.runtime = true})
        .field("center", &Camera2D::center, {.runtime = true})
        .field("settled", &Camera2D::settled, {.runtime = true});
}

DEVEX_REFLECT(Parallax2D)
{
    type.field("scroll_scale", &Parallax2D::scrollScale, {.group = "Scroll"})
        .field("scroll_offset", &Parallax2D::scrollOffset)
        .field("autoscroll", &Parallax2D::autoscroll)
        .field("repeat_size", &Parallax2D::repeatSize, {.group = "Repeat"});
}

DEVEX_REFLECT(YSort)
{
    type.field("enabled", &YSort::enabled, {.group = "Ordering"})
        .field("order", &YSort::order);
}

} // namespace devex::scene
