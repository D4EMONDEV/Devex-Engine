#include <devex/asset/SpriteData.hpp>

#include <algorithm>
#include <cmath>

namespace devex::asset {

math::Vec2 SpriteData::size() const noexcept
{
    const float scale = pixelsPerUnit > 0.0f ? 1.0f / pixelsPerUnit : 0.0f;
    return math::Vec2{static_cast<float>(width), static_cast<float>(height)} * scale;
}

math::Vec4 SpriteData::uvRect() const noexcept
{
    const float textureX = static_cast<float>(std::max(textureWidth, 1u));
    const float textureY = static_cast<float>(std::max(textureHeight, 1u));
    return math::Vec4{static_cast<float>(x) / textureX, static_cast<float>(y) / textureY,
                      static_cast<float>(x + width) / textureX, static_cast<float>(y + height) / textureY};
}

core::Result<void> validate(const SpriteData& sprite)
{
    if (sprite.width == 0 || sprite.height == 0 || sprite.x + sprite.width > sprite.textureWidth ||
        sprite.y + sprite.height > sprite.textureHeight)
    {
        return core::makeError(core::ErrorCode::InvalidArgument,
                               "the sprite {}x{} at ({}, {}) does not fit its texture of {}x{}", sprite.width,
                               sprite.height, sprite.x, sprite.y, sprite.textureWidth, sprite.textureHeight);
    }
    if (!std::isfinite(sprite.pixelsPerUnit) || sprite.pixelsPerUnit <= 0.0f)
    {
        return core::makeError(core::ErrorCode::InvalidArgument, "a sprite needs a positive number of pixels per unit");
    }
    const math::Vec4 border = sprite.border;
    if (!(border.x >= 0.0f && border.y >= 0.0f && border.z >= 0.0f && border.w >= 0.0f) ||
        border.x + border.z > static_cast<float>(sprite.width) || border.y + border.w > static_cast<float>(sprite.height))
    {
        return core::makeError(core::ErrorCode::InvalidArgument, "the borders of the sprite are larger than the sprite");
    }
    if (!std::isfinite(sprite.pivot.x) || !std::isfinite(sprite.pivot.y))
    {
        return core::makeError(core::ErrorCode::InvalidArgument, "the pivot of the sprite is not a number");
    }
    return {};
}

float SpriteAnimationData::duration(std::size_t frame) const noexcept
{
    return frame < durations.size() ? durations[frame] : 1.0f;
}

float SpriteAnimationData::length() const noexcept
{
    float total = 0.0f;
    for (std::size_t frame = 0; frame < frames.size(); ++frame)
    {
        total += duration(frame);
    }
    return fps > 0.0f ? total / fps : 0.0f;
}

const SpriteAnimationData* SpriteFramesData::find(std::string_view name) const noexcept
{
    const auto found = std::ranges::find(animations, name, &SpriteAnimationData::name);
    return found != animations.end() ? &*found : nullptr;
}

core::Result<void> validate(const SpriteFramesData& frames)
{
    for (std::size_t index = 0; index < frames.animations.size(); ++index)
    {
        const SpriteAnimationData& animation = frames.animations[index];
        if (animation.name.empty())
        {
            return core::makeError(core::ErrorCode::InvalidArgument, "animation {} has no name", index + 1);
        }
        if (!std::isfinite(animation.fps) || animation.fps <= 0.0f)
        {
            return core::makeError(core::ErrorCode::InvalidArgument, "the animation \"{}\" needs a positive frame rate",
                                   animation.name);
        }
        if ((!animation.durations.empty() && animation.durations.size() != animation.frames.size()) ||
            !std::ranges::all_of(animation.durations, [](float duration) { return std::isfinite(duration) && duration > 0.0f; }))
        {
            return core::makeError(core::ErrorCode::InvalidArgument,
                                   "the animation \"{}\" needs a positive duration for each of its frames, or none", animation.name);
        }
        for (std::size_t other = 0; other < index; ++other)
        {
            if (frames.animations[other].name == animation.name)
            {
                return core::makeError(core::ErrorCode::InvalidArgument, "two animations are named \"{}\"",
                                       animation.name);
            }
        }
        for (std::size_t event = 0; event < animation.events.size(); ++event)
        {
            const SpriteAnimationEvent& passed = animation.events[event];
            if (passed.name.empty() || passed.frame >= animation.frames.size() ||
                (event > 0 && passed.frame < animation.events[event - 1].frame))
            {
                return core::makeError(core::ErrorCode::InvalidArgument,
                                       "the events of the animation \"{}\" need names, on its frames, in order", animation.name);
            }
        }
    }
    return {};
}

} // namespace devex::asset
