#include <devex/scene/AnimationComponents.hpp>

namespace devex::scene {

DEVEX_REFLECT(SkinnedMeshRenderer)
{
    type.field("mesh", &SkinnedMeshRenderer::mesh, {.assetType = "mesh", .group = "Geometry"})
        .field("material", &SkinnedMeshRenderer::material, {.assetType = "material"})
        .field("bones", &SkinnedMeshRenderer::bones, {.group = "Skeleton"})
        .field("instance_shader_parameters", &SkinnedMeshRenderer::instanceShaderParameters,
               {.hidden = true})
        .field("instance_shader_values", &SkinnedMeshRenderer::instanceShaderValues,
               {.hidden = true})
        .field("blend_shape_names", &SkinnedMeshRenderer::blendShapeNames, {.hidden = true})
        .field("blend_shape_weights", &SkinnedMeshRenderer::blendShapeWeights, {.hidden = true})
        .field("cast_shadows", &SkinnedMeshRenderer::castShadows, {.group = "Lighting"})
        .field("lod_bias", &SkinnedMeshRenderer::lodBias, {.group = "Level of Detail"});
}

DEVEX_REFLECT(Animator)
{
    type.field("controller", &Animator::controller, {.assetType = "animator", .group = "Animation"})
        .field("clip", &Animator::clip, {.assetType = "animation"})
        .field("speed", &Animator::speed, {.group = "Playback"})
        .field("loop", &Animator::loop)
        .field("play_on_start", &Animator::playOnStart)
        .field("blend_time", &Animator::blendTime)
        .field("apply_root_motion", &Animator::applyRootMotion, {.group = "Root Motion"})
        .field("lod_distance", &Animator::lodDistance, {.group = "Level of Detail"})
        .field("lod_frame_rate", &Animator::lodFrameRate)
        .field("lod_far_distance", &Animator::lodFarDistance)
        .field("lod_far_frame_rate", &Animator::lodFarFrameRate);
}

DEVEX_REFLECT(AnimationPlayer)
{
    type.field("library", &AnimationPlayer::library, {.assetType = "animations", .group = "Animation"})
        .field("autoplay", &AnimationPlayer::autoplay)
        .field("speed", &AnimationPlayer::speed, {.group = "Playback"})
        .field("blend_time", &AnimationPlayer::blendTime)
        .field("root", &AnimationPlayer::root)
        .field("current", &AnimationPlayer::current, {.runtime = true})
        .field("playing", &AnimationPlayer::playing, {.runtime = true})
        .field("time", &AnimationPlayer::time, {.runtime = true})
        .field("play_speed", &AnimationPlayer::playSpeed, {.runtime = true})
        .field("fade", &AnimationPlayer::fade, {.runtime = true})
        .field("queue", &AnimationPlayer::queue, {.runtime = true})
        .field("ended", &AnimationPlayer::ended, {.runtime = true})
        .field("moved", &AnimationPlayer::moved, {.runtime = true})
        .field("plays", &AnimationPlayer::plays, {.runtime = true});
}

DEVEX_REFLECT(Tweener)
{
    type.field("field", &Tweener::field, {.group = "Target"})
        .field("from", &Tweener::from, {.group = "Values"})
        .field("to", &Tweener::to)
        .field("from_current", &Tweener::fromCurrent)
        .field("relative", &Tweener::relative)
        .field("duration", &Tweener::duration, {.group = "Timing"})
        .field("delay", &Tweener::delay)
        .field("ease", &Tweener::ease, {.group = "Easing"})
        .field("curve", &Tweener::curve, {.assetType = "curve"})
        .field("loop", &Tweener::loop, {.group = "Playback"})
        .field("repeats", &Tweener::repeats)
        .field("play_on_start", &Tweener::playOnStart);
}

} // namespace devex::scene
