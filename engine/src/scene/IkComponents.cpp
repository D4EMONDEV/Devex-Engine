#include <devex/scene/IkComponents.hpp>

namespace devex::scene {

DEVEX_REFLECT(TwoBoneIk)
{
    type.field("tip", &TwoBoneIk::tip, {.group = "Bones"})
        .field("middle", &TwoBoneIk::middle)
        .field("root", &TwoBoneIk::root)
        .field("target", &TwoBoneIk::target, {.group = "Target"})
        .field("pole", &TwoBoneIk::pole)
        .field("weight", &TwoBoneIk::weight, {.group = "Solving"})
        .field("tip_rotation", &TwoBoneIk::tipRotation)
        .field("order", &TwoBoneIk::order);
}

DEVEX_REFLECT(ChainIk)
{
    type.field("tip", &ChainIk::tip, {.group = "Bones"})
        .field("bones", &ChainIk::bones)
        .field("target", &ChainIk::target, {.group = "Target"})
        .field("weight", &ChainIk::weight, {.group = "Solving"})
        .field("tip_rotation", &ChainIk::tipRotation)
        .field("iterations", &ChainIk::iterations)
        .field("tolerance", &ChainIk::tolerance)
        .field("order", &ChainIk::order);
}

DEVEX_REFLECT(LookAtIk)
{
    type.field("bone", &LookAtIk::bone, {.group = "Bones"})
        .field("axis", &LookAtIk::axis)
        .field("target", &LookAtIk::target, {.group = "Target"})
        .field("limit", &LookAtIk::limit, {.angle = true, .group = "Solving"})
        .field("upright", &LookAtIk::upright)
        .field("weight", &LookAtIk::weight)
        .field("smoothing", &LookAtIk::smoothing)
        .field("order", &LookAtIk::order)
        .field("turned", &LookAtIk::turned, {.runtime = true});
}

} // namespace devex::scene
