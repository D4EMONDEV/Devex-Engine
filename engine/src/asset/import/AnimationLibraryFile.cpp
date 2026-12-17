#include <devex/asset/import/AnimationLibraryFile.hpp>

#include <devex/serialization/Text.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <utility>

#include "AssetText.hpp"

namespace devex::asset {
namespace {

using serialization::TextCall;
using serialization::TextSection;
using serialization::TextValue;

constexpr std::int64_t libraryFormat = 1;
constexpr std::array<std::string_view, 3> loopNames{"none", "loop", "ping_pong"};
// From AnimationTrackKind::Value on.
constexpr std::array<std::string_view, 4> kindNames{"value", "event", "audio", "clip"};
constexpr std::array<std::string_view, 5> vectorNames{"", "", "vec2", "vec3", "vec4"};

// A sound without a volume is at its own, and a clip without a fade takes that of its Animator.
[[nodiscard]] constexpr float amountOf(AnimationTrackKind kind) noexcept
{
    return kind == AnimationTrackKind::Clip ? -1.0f : 1.0f;
}

// What the value of a key is: its kind and how many numbers it holds.
struct ReadValue
{
    AnimationValueKind kind = AnimationValueKind::Number;
    std::uint32_t components = 1;
};

[[nodiscard]] std::optional<math::Vec4> numbersOf(const TextCall& call, std::size_t count)
{
    if (call.arguments.size() != count)
    {
        return std::nullopt;
    }
    math::Vec4 value{0.0f};
    for (std::size_t index = 0; index < count; ++index)
    {
        const std::optional<double> number = serialization::asNumber(call.arguments[index]);
        if (!number)
        {
            return std::nullopt;
        }
        value[static_cast<int>(index)] = static_cast<float>(*number);
    }
    return value;
}

// The value of a key of a track of values, whose type says what the track holds.
[[nodiscard]] std::optional<ReadValue> readValue(const TextValue& text, AnimationKey& key)
{
    if (const std::optional<bool> flag = serialization::asBool(text))
    {
        key.value.x = *flag ? 1.0f : 0.0f;
        return ReadValue{AnimationValueKind::Flag, 1};
    }
    if (const std::optional<double> number = serialization::asNumber(text))
    {
        key.value.x = static_cast<float>(*number);
        return ReadValue{AnimationValueKind::Number, 1};
    }
    if (const std::string* const name = serialization::asString(text))
    {
        key.text = *name;
        return ReadValue{AnimationValueKind::Text, 1};
    }
    if (const std::optional<AssetId> asset = readAsset(text))
    {
        key.asset = *asset;
        return ReadValue{AnimationValueKind::Asset, 1};
    }
    const auto numbers = [&](std::string_view name, std::uint32_t count, AnimationValueKind kind) -> std::optional<ReadValue> {
        const TextCall* const call = serialization::asCall(text, name);
        const std::optional<math::Vec4> value = call != nullptr ? numbersOf(*call, count) : std::nullopt;
        if (!value)
        {
            return std::nullopt;
        }
        key.value = *value;
        return ReadValue{kind, count};
    };
    if (const std::optional<ReadValue> whole = numbers("int", 1, AnimationValueKind::Integer))
    {
        return whole;
    }
    if (const std::optional<ReadValue> rotation = numbers("quat", 4, AnimationValueKind::Rotation))
    {
        return rotation;
    }
    for (std::uint32_t count = 2; count <= 4; ++count)
    {
        if (const std::optional<ReadValue> vector = numbers(vectorNames[count], count, AnimationValueKind::Number))
        {
            return vector;
        }
    }
    return std::nullopt;
}

[[nodiscard]] TextValue writeValue(const AnimationTrack& track, const AnimationKey& key)
{
    const auto numbers = [&key](std::string_view name, std::uint32_t count) {
        std::vector<TextValue> arguments;
        for (std::uint32_t index = 0; index < count; ++index)
        {
            arguments.push_back(serialization::shortestNumber(key.value[static_cast<int>(index)]));
        }
        return serialization::makeCall(std::string(name), std::move(arguments));
    };
    switch (track.value)
    {
    case AnimationValueKind::Number:
        return track.components == 1 ? serialization::shortestNumber(key.value.x) : numbers(vectorNames[track.components], track.components);
    case AnimationValueKind::Rotation:
        return numbers("quat", 4);
    case AnimationValueKind::Flag:
        return TextValue(key.value.x != 0.0f);
    case AnimationValueKind::Integer:
        return serialization::makeCall("int", {TextValue(static_cast<std::int64_t>(std::llround(key.value.x)))});
    case AnimationValueKind::Text:
        return TextValue(key.text);
    case AnimationValueKind::Asset:
        break;
    }
    return serialization::makeCall("asset", {TextValue(key.asset.uuid.toString())});
}

[[nodiscard]] core::Result<AnimationKey> readKey(const TextValue& text, AnimationTrack& track, bool first)
{
    const TextCall* const call = serialization::asCall(text, "key");
    const std::optional<double> time = call != nullptr && (call->arguments.size() == 2 || call->arguments.size() == 3)
                                           ? serialization::asNumber(call->arguments[0])
                                           : std::nullopt;
    if (!time)
    {
        return core::makeError(core::ErrorCode::Parse, "a key reads key(time, value) or key(time, value, how it goes on)");
    }
    AnimationKey key{.time = static_cast<float>(*time)};
    const TextValue& value = call->arguments[1];
    const TextValue* const last = call->arguments.size() == 3 ? &call->arguments[2] : nullptr;
    if (track.kind == AnimationTrackKind::Value)
    {
        const std::optional<ReadValue> read = readValue(value, key);
        if (!read)
        {
            return core::makeError(core::ErrorCode::Parse, "a key holds a number, a vector, a rotation, true, false, int(...), a text or an asset");
        }
        if (first)
        {
            track.value = read->kind;
            track.components = read->components;
        }
        else if (track.value != read->kind || track.components != read->components)
        {
            return core::makeError(core::ErrorCode::Parse, "the keys of a track all hold the same kind of value");
        }
        const std::string* const curve = last != nullptr ? serialization::asString(*last) : nullptr;
        if (last != nullptr && (curve == nullptr || !setCurve(key, *curve)))
        {
            return core::makeError(core::ErrorCode::Parse,
                                   "a key goes on \"linear\", \"step\", \"smooth\" or by an easing curve such as \"in_out_sine\"");
        }
        return key;
    }
    const std::string* const name = serialization::asString(value);
    if (track.kind == AnimationTrackKind::Event)
    {
        if (name == nullptr)
        {
            return core::makeError(core::ErrorCode::Parse, "a key of events holds a name");
        }
        key.text = *name;
        return key;
    }
    const bool clip = track.kind == AnimationTrackKind::Clip;
    const std::optional<AssetId> asset = readAsset(value);
    if (!asset && (!clip || name == nullptr))
    {
        return core::makeError(core::ErrorCode::Parse, "{}",
                               clip ? "a key of clips holds an asset, or the name of an animation" : "a key of sounds holds an asset");
    }
    key.asset = asset.value_or(AssetId{});
    key.text = name != nullptr ? *name : std::string{};
    key.value.x = amountOf(track.kind);
    if (last != nullptr)
    {
        const std::optional<double> amount = serialization::asNumber(*last);
        if (!amount)
        {
            return core::makeError(core::ErrorCode::Parse, "{}", clip ? "the fade of a clip is a number of seconds" : "the volume of a sound is a number");
        }
        key.value.x = static_cast<float>(*amount);
    }
    return key;
}

} // namespace

core::Result<AnimationLibraryData> parseAnimationLibraryFile(std::string_view text)
{
    const core::Result<serialization::TextDocument> document = serialization::parseText(text);
    if (!document)
    {
        return std::unexpected(document.error());
    }
    if (document->sections.empty() || document->sections.front().type != "animations")
    {
        return core::makeError(core::ErrorCode::Parse, "an animations file starts with [animations]");
    }
    const TextValue* const format = document->sections.front().findAttribute("format");
    if (format == nullptr || serialization::asInteger(*format).value_or(libraryFormat + 1) > libraryFormat)
    {
        return core::makeError(core::ErrorCode::Unsupported, "the animations need a newer version of Devex");
    }
    const auto number = [](const TextSection& section, std::string_view key, float otherwise) {
        const TextValue* const value = section.findAttribute(key);
        return value != nullptr ? static_cast<float>(serialization::asNumber(*value).value_or(otherwise)) : otherwise;
    };
    const auto textOf = [](const TextSection& section, std::string_view key) {
        const std::string* const value = serialization::stringAttribute(section, key);
        return value != nullptr ? *value : std::string{};
    };
    AnimationLibraryData library;
    for (const TextSection& section : document->sections)
    {
        if (section.type == "animation")
        {
            LibraryAnimation& animation = library.animations.emplace_back();
            animation.name = textOf(section, "name");
            animation.length = number(section, "length", animation.length);
            animation.step = number(section, "step", animation.step);
            if (const std::string loop = textOf(section, "loop"); !loop.empty())
            {
                const auto found = std::ranges::find(loopNames, loop);
                if (found == loopNames.end())
                {
                    return core::makeError(core::ErrorCode::Parse, "line {}: loop is \"none\", \"loop\" or \"ping_pong\"", section.line);
                }
                animation.loop = static_cast<AnimationLoop>(std::distance(loopNames.begin(), found));
            }
            continue;
        }
        if (section.type != "track")
        {
            continue;
        }
        if (library.animations.empty())
        {
            return core::makeError(core::ErrorCode::Parse, "line {}: a track comes after its animation", section.line);
        }
        AnimationTrack& track = library.animations.back().tracks.emplace_back();
        if (const std::string kind = textOf(section, "kind"); !kind.empty())
        {
            const auto found = std::ranges::find(kindNames, kind);
            if (found == kindNames.end())
            {
                return core::makeError(core::ErrorCode::Parse, "line {}: a track is of kind \"value\", \"event\", \"audio\" or \"clip\"", section.line);
            }
            track.kind = static_cast<AnimationTrackKind>(std::distance(kindNames.begin(), found) + 1);
        }
        track.target = textOf(section, "target");
        track.field = textOf(section, "field");
        if (const TextValue* const enabled = section.findAttribute("enabled"))
        {
            track.enabled = serialization::asBool(*enabled).value_or(true);
        }
        const TextValue* const keys = section.findProperty("keys");
        const TextCall* const list = keys != nullptr ? serialization::asCall(*keys, "list") : nullptr;
        if (keys != nullptr && list == nullptr)
        {
            return core::makeError(core::ErrorCode::Parse, "line {}: the keys are a list(key(...), ...)", section.line);
        }
        for (std::size_t index = 0; list != nullptr && index < list->arguments.size(); ++index)
        {
            core::Result<AnimationKey> key = readKey(list->arguments[index], track, index == 0);
            if (!key)
            {
                return core::makeError(core::ErrorCode::Parse, "line {}: {}", section.line, key.error().message);
            }
            track.keys.push_back(std::move(*key));
        }
        std::ranges::stable_sort(track.keys, {}, &AnimationKey::time);
    }
    if (core::Result<void> valid = validate(library); !valid)
    {
        return std::unexpected(valid.error());
    }
    return library;
}

std::string writeAnimationLibraryFile(const AnimationLibraryData& library)
{
    serialization::TextDocument document;
    TextSection& header = document.sections.emplace_back();
    header.type = "animations";
    header.attributes.push_back({"format", TextValue(libraryFormat)});
    for (const LibraryAnimation& animation : library.animations)
    {
        TextSection& section = document.sections.emplace_back();
        section.type = "animation";
        section.attributes.push_back({"name", TextValue(animation.name)});
        section.attributes.push_back({"length", serialization::shortestNumber(animation.length)});
        section.attributes.push_back({"loop", TextValue(std::string(loopNames[static_cast<std::size_t>(animation.loop)]))});
        section.attributes.push_back({"step", serialization::shortestNumber(animation.step)});
        for (const AnimationTrack& track : animation.tracks)
        {
            TextSection& written = document.sections.emplace_back();
            written.type = "track";
            if (track.kind != AnimationTrackKind::Value)
            {
                written.attributes.push_back({"kind", TextValue(std::string(kindNames[static_cast<std::size_t>(track.kind) - 1]))});
            }
            if (!track.target.empty())
            {
                written.attributes.push_back({"target", TextValue(track.target)});
            }
            if (track.kind == AnimationTrackKind::Value)
            {
                written.attributes.push_back({"field", TextValue(track.field)});
            }
            if (!track.enabled)
            {
                written.attributes.push_back({"enabled", TextValue(false)});
            }
            std::vector<TextValue> keys;
            keys.reserve(track.keys.size());
            for (const AnimationKey& key : track.keys)
            {
                std::vector<TextValue> arguments{serialization::shortestNumber(key.time)};
                if (track.kind == AnimationTrackKind::Value)
                {
                    arguments.push_back(writeValue(track, key));
                    if (mixes(track.value) && (key.curve != KeyCurve::Eased || key.ease != math::Ease::Linear))
                    {
                        arguments.push_back(TextValue(std::string(curveName(key))));
                    }
                }
                else if (track.kind == AnimationTrackKind::Event)
                {
                    arguments.push_back(TextValue(key.text));
                }
                else
                {
                    arguments.push_back(key.text.empty() ? serialization::makeCall("asset", {TextValue(key.asset.uuid.toString())})
                                                         : TextValue(key.text));
                    if (key.value.x != amountOf(track.kind))
                    {
                        arguments.push_back(serialization::shortestNumber(key.value.x));
                    }
                }
                keys.push_back(serialization::makeCall("key", std::move(arguments)));
            }
            written.properties.push_back({"keys", serialization::makeCall("list", std::move(keys))});
        }
    }
    return serialization::writeText(document);
}

} // namespace devex::asset
