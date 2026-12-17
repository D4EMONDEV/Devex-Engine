#include <devex/asset/AnimationLibraryData.hpp>

#include <algorithm>
#include <cmath>
#include <iterator>

namespace devex::asset {
namespace {

[[nodiscard]] math::Quat toQuat(math::Vec4 value) noexcept
{
    return {value.w, value.x, value.y, value.z};
}

// A rotation and its opposite turn the same way: the one closest to another, so that a mix takes the short way.
[[nodiscard]] math::Vec4 aligned(math::Vec4 value, math::Vec4 to) noexcept
{
    return math::dot(value, to) < 0.0f ? -value : value;
}

} // namespace

const LibraryAnimation* AnimationLibraryData::find(std::string_view name) const noexcept
{
    const auto found = std::ranges::find(animations, name, &LibraryAnimation::name);
    return found != animations.end() ? &*found : nullptr;
}

core::Result<void> validate(const AnimationLibraryData& library)
{
    const auto invalid = [](const LibraryAnimation& animation, std::string_view problem) {
        return core::makeError(core::ErrorCode::InvalidArgument, "the animation '{}' {}", animation.name, problem);
    };
    for (auto animation = library.animations.begin(); animation != library.animations.end(); ++animation)
    {
        if (animation->name.empty())
        {
            return core::makeError(core::ErrorCode::InvalidArgument, "an animation has no name");
        }
        if (std::any_of(library.animations.begin(), animation, [&](const LibraryAnimation& other) { return other.name == animation->name; }))
        {
            return invalid(*animation, "is there twice");
        }
        if (!std::isfinite(animation->length) || animation->length <= 0.0f)
        {
            return invalid(*animation, "needs a length above zero");
        }
        if (!std::isfinite(animation->step) || animation->step < 0.0f || animation->loop > AnimationLoop::PingPong)
        {
            return invalid(*animation, "has a step or a loop that is not one");
        }
        for (const AnimationTrack& track : animation->tracks)
        {
            if (track.kind < AnimationTrackKind::Value || track.kind > AnimationTrackKind::Clip || track.value < AnimationValueKind::Number ||
                track.value > AnimationValueKind::Asset || track.components < 1 || track.components > 4)
            {
                return invalid(*animation, "has a track of no known kind");
            }
            if (track.kind == AnimationTrackKind::Value && track.field.find('.') == std::string::npos)
            {
                return invalid(*animation, "has a track whose field is not \"Component.field\"");
            }
            float last = 0.0f;
            for (const AnimationKey& key : track.keys)
            {
                if (!std::isfinite(key.time) || key.time < last)
                {
                    return invalid(*animation, "has a key before its start, or keys out of order");
                }
                last = key.time;
                if (!std::isfinite(key.value.x) || !std::isfinite(key.value.y) || !std::isfinite(key.value.z) || !std::isfinite(key.value.w) ||
                    key.curve > KeyCurve::Smooth || static_cast<std::uint8_t>(key.ease) >= math::easeCount)
                {
                    return invalid(*animation, "has a key whose value is not one");
                }
                if (track.kind == AnimationTrackKind::Value && track.value == AnimationValueKind::Rotation && math::length(key.value) < 1.0e-4f)
                {
                    return invalid(*animation, "has a rotation that is not one");
                }
            }
        }
    }
    return {};
}

const AnimationKey* keyAt(const AnimationTrack& track, float time) noexcept
{
    if (track.keys.empty())
    {
        return nullptr;
    }
    const auto after = std::ranges::upper_bound(track.keys, time, {}, &AnimationKey::time);
    return after == track.keys.begin() ? &track.keys.front() : &*std::prev(after);
}

math::Vec4 sampleTrack(const AnimationTrack& track, float time, float length, AnimationLoop loop) noexcept
{
    const std::vector<AnimationKey>& keys = track.keys;
    if (keys.empty())
    {
        return math::Vec4{0.0f};
    }
    const bool rotates = track.value == AnimationValueKind::Rotation;
    // The keys a loop reaches: it goes on from the last of them to the first.
    const auto countUntil = [&keys](float until) {
        return static_cast<std::size_t>(std::distance(keys.begin(), std::ranges::upper_bound(keys, until, {}, &AnimationKey::time)));
    };
    const std::size_t count = loop == AnimationLoop::Loop ? countUntil(length) : keys.size();
    const bool wraps = loop == AnimationLoop::Loop && count > 1;
    const std::size_t passed = std::min(countUntil(time), count);
    if (!wraps && (passed == 0 || passed == count))
    {
        return (passed == 0 ? keys.front() : keys[passed - 1]).value;
    }

    // The key before the time and the one after it, with the times they have on a line that never ends.
    const std::size_t from = passed == 0 ? count - 1 : passed - 1;
    const std::size_t to = passed == count ? 0 : passed;
    const float fromTime = passed == 0 ? keys[from].time - length : keys[from].time;
    const float toTime = passed == count ? keys[to].time + length : keys[to].time;
    const AnimationKey& key = keys[from];
    const float span = toTime - fromTime;
    if (key.curve == KeyCurve::Step || span <= 0.0f)
    {
        return key.value;
    }
    const float progress = std::clamp((time - fromTime) / span, 0.0f, 1.0f);
    const math::Vec4 start = key.value;
    const math::Vec4 end = rotates ? aligned(keys[to].value, start) : keys[to].value;
    if (key.curve == KeyCurve::Eased)
    {
        const float eased = math::ease(key.ease, progress);
        if (rotates)
        {
            const math::Quat mixed = math::normalize(math::slerp(toQuat(start), toQuat(end), eased));
            return {mixed.x, mixed.y, mixed.z, mixed.w};
        }
        return start + (end - start) * eased;
    }

    // Through the keys: at each end, the slope between the keys around it; at the ends of the track, that of the segment.
    math::Vec4 before = start;
    float beforeTime = fromTime;
    if (from > 0 || wraps)
    {
        const std::size_t previous = from > 0 ? from - 1 : count - 1;
        before = rotates ? aligned(keys[previous].value, start) : keys[previous].value;
        beforeTime = fromTime - (from > 0 ? keys[from].time - keys[previous].time : keys[from].time + length - keys[previous].time);
    }
    math::Vec4 after = end;
    float afterTime = toTime;
    if (to + 1 < count || wraps)
    {
        const std::size_t next = to + 1 < count ? to + 1 : 0;
        after = rotates ? aligned(keys[next].value, end) : keys[next].value;
        afterTime = toTime + (to + 1 < count ? keys[next].time - keys[to].time : keys[next].time + length - keys[to].time);
    }
    const auto slope = [span](math::Vec4 low, math::Vec4 high, float lowTime, float highTime) {
        return highTime - lowTime > 1.0e-6f ? (high - low) / (highTime - lowTime) * span : math::Vec4{0.0f};
    };
    const math::Vec4 leaving = slope(before, end, beforeTime, toTime);
    const math::Vec4 arriving = slope(start, after, fromTime, afterTime);
    const float t2 = progress * progress;
    const float t3 = t2 * progress;
    const math::Vec4 value = start * (2.0f * t3 - 3.0f * t2 + 1.0f) + leaving * (t3 - 2.0f * t2 + progress) +
                             end * (-2.0f * t3 + 3.0f * t2) + arriving * (t3 - t2);
    if (rotates)
    {
        const float size = math::length(value);
        return size > 1.0e-6f ? value / size : start;
    }
    return value;
}

std::string_view curveName(const AnimationKey& key) noexcept
{
    switch (key.curve)
    {
    case KeyCurve::Step:
        return "step";
    case KeyCurve::Smooth:
        return "smooth";
    case KeyCurve::Eased:
        break;
    }
    const auto index = static_cast<std::size_t>(key.ease);
    return index < math::easeNames.size() ? math::easeNames[index] : math::easeNames.front();
}

bool setCurve(AnimationKey& key, std::string_view name) noexcept
{
    if (name == "step" || name == "smooth")
    {
        key.curve = name == "step" ? KeyCurve::Step : KeyCurve::Smooth;
        key.ease = math::Ease::Linear;
        return true;
    }
    const auto found = std::ranges::find(math::easeNames, name);
    if (found == math::easeNames.end())
    {
        return false;
    }
    key.curve = KeyCurve::Eased;
    key.ease = static_cast<math::Ease>(std::distance(math::easeNames.begin(), found));
    return true;
}

} // namespace devex::asset
