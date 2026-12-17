#include <devex/animation/AnimationPlayers.hpp>

#include "FieldAccess.hpp"
#include "PlayerSystem.hpp"

#include <devex/core/Log.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <limits>
#include <unordered_set>
#include <utility>

namespace devex::animation {

using asset::AnimationKey;
using asset::AnimationLoop;
using asset::AnimationTrack;
using asset::AnimationTrackKind;
using asset::LibraryAnimation;
using scene::AnimationPlayer;
using scene::Entity;
using scene::Scene;

void play(AnimationPlayer& player, std::string_view animation, float fade, float speed)
{
    player.queue.clear();
    player.playSpeed = speed;
    if (player.current == animation && !player.ended)
    {
        // The same one goes on, from where it was paused.
        player.playing = true;
        return;
    }
    player.current = animation;
    player.fade = fade;
    player.time = speed * player.speed < 0.0f ? std::numeric_limits<float>::max() : 0.0f;
    player.playing = !animation.empty();
    player.ended = !player.playing;
    ++player.plays;
}

void queue(AnimationPlayer& player, std::string_view animation)
{
    if (!player.playing)
    {
        play(player, animation);
        return;
    }
    player.queue.emplace_back(animation);
}

void pause(AnimationPlayer& player) noexcept
{
    player.playing = false;
}

void stop(AnimationPlayer& player) noexcept
{
    player.playing = false;
    player.ended = true;
    player.time = 0.0f;
    player.queue.clear();
}

void seek(AnimationPlayer& player, float seconds) noexcept
{
    player.time = std::max(seconds, 0.0f);
    player.moved = true;
}

Entity rootOf(const Scene& scene, Entity player) noexcept
{
    const AnimationPlayer* const component = scene.isAlive(player) ? scene.tryGet<AnimationPlayer>(player) : nullptr;
    if (component == nullptr || component->root.isNil())
    {
        return player;
    }
    return scene.resolve(component->root);
}

Entity findTarget(const Scene& scene, Entity root, std::string_view path)
{
    if (!scene.isAlive(root))
    {
        return {};
    }
    Entity at = root;
    // Past the entities without a parent, the scene itself, whose children they are.
    bool outside = false;
    while (!path.empty())
    {
        const std::size_t slash = path.find('/');
        std::string_view name = path.substr(0, slash);
        path = slash == std::string_view::npos ? std::string_view{} : path.substr(slash + 1);
        if (name == "..")
        {
            if (outside)
            {
                return {};
            }
            at = scene.parent(at);
            outside = !at.isValid();
            continue;
        }
        // "Coin#2": the second of that name.
        std::uint32_t wanted = 1;
        if (const std::size_t mark = name.rfind('#'); mark != std::string_view::npos)
        {
            std::uint32_t number = 0;
            const char* const end = name.data() + name.size();
            if (const auto [read, error] = std::from_chars(name.data() + mark + 1, end, number); error == std::errc{} && read == end && number > 1)
            {
                wanted = number;
                name = name.substr(0, mark);
            }
        }
        Entity found;
        for (Entity child = outside ? scene.firstRoot() : scene.firstChild(at); child.isValid(); child = scene.nextSibling(child))
        {
            if (scene.name(child) == name && --wanted == 0)
            {
                found = child;
                break;
            }
        }
        if (!found.isValid())
        {
            return {};
        }
        at = found;
        outside = false;
    }
    return outside ? Entity{} : at;
}

std::string targetPath(const Scene& scene, Entity root, Entity entity)
{
    // From each, up to what they share.
    const auto chainOf = [&scene](Entity from) {
        std::vector<Entity> chain;
        for (Entity at = from; at.isValid(); at = scene.parent(at))
        {
            chain.push_back(at);
        }
        return chain;
    };
    std::vector<Entity> down = chainOf(entity);
    std::vector<Entity> up = chainOf(root);
    while (!down.empty() && !up.empty() && down.back() == up.back())
    {
        down.pop_back();
        up.pop_back();
    }
    std::string path;
    const auto add = [&path](std::string_view name) { path += path.empty() ? std::string(name) : "/" + std::string(name); };
    for (std::size_t index = 0; index < up.size(); ++index)
    {
        add("..");
    }
    for (auto at = down.rbegin(); at != down.rend(); ++at)
    {
        const Entity parent = scene.parent(*at);
        std::uint32_t place = 1;
        for (Entity child = parent.isValid() ? scene.firstChild(parent) : scene.firstRoot(); child.isValid() && child != *at;
             child = scene.nextSibling(child))
        {
            place += scene.name(child) == scene.name(*at) ? 1 : 0;
        }
        add(place > 1 ? std::format("{}#{}", scene.name(*at), place) : scene.name(*at));
    }
    return path;
}

core::Result<FieldState> fieldState(Scene& scene, Entity entity, std::string_view field)
{
    const core::Result<detail::FieldTarget> target = detail::resolveField(scene, entity, field, false);
    if (!target)
    {
        return std::unexpected(target.error());
    }
    const std::optional<detail::FieldShape> shape = detail::shapeOf(*target);
    return FieldState{.kind = shape->kind, .components = shape->components, .value = detail::readKey(*target, target->component->find(scene, entity))};
}

void applyAnimation(Scene& scene, Entity root, const LibraryAnimation& animation, float time)
{
    for (const AnimationTrack& track : animation.tracks)
    {
        const AnimationKey* const key = track.enabled && track.kind == AnimationTrackKind::Value ? asset::keyAt(track, time) : nullptr;
        const Entity entity = key != nullptr ? findTarget(scene, root, track.target) : Entity{};
        const core::Result<detail::FieldTarget> target =
            entity.isValid() ? detail::resolveField(scene, entity, track.field, false) : core::Result<detail::FieldTarget>(detail::FieldTarget{});
        if (!target || target->component == nullptr)
        {
            continue;
        }
        AnimationKey shown = *key;
        if (asset::mixes(track.value))
        {
            shown.value = asset::sampleTrack(track, time, animation.length, animation.loop);
        }
        static_cast<void>(detail::writeKey(*target, target->component->findMutable(scene, entity), track.value, shown));
    }
}

namespace detail {

void PlayerSystem::clear()
{
    m_runs.clear();
}

void PlayerSystem::bind(Scene& scene, Entity entity, Run& run, const LibraryAnimation& animation)
{
    const Entity root = rootOf(scene, entity);
    const std::uint64_t generation = scene::componentRegistry().generation();
    if (run.bound.size() != animation.tracks.size() || run.root != root || run.generation != generation)
    {
        std::vector<std::optional<math::Vec4>> from;
        for (const Bound& bound : run.bound)
        {
            from.push_back(bound.from);
        }
        run.bound.assign(animation.tracks.size(), Bound{});
        for (std::size_t index = 0; index < std::min(from.size(), run.bound.size()); ++index)
        {
            run.bound[index].from = from[index];
        }
        run.root = root;
        run.generation = generation;
    }
    for (std::size_t index = 0; index < animation.tracks.size(); ++index)
    {
        const AnimationTrack& track = animation.tracks[index];
        Bound& bound = run.bound[index];
        if (bound.found && scene.isAlive(bound.entity) &&
            (track.kind != AnimationTrackKind::Value || bound.target.component->find(scene, bound.entity) != nullptr))
        {
            continue;
        }
        bound.found = false;
        bound.entity = findTarget(scene, root, track.target);
        if (!bound.entity.isValid())
        {
            continue;
        }
        if (track.kind != AnimationTrackKind::Value)
        {
            bound.found = true;
            continue;
        }
        if (core::Result<FieldTarget> target = resolveField(scene, bound.entity, track.field, false))
        {
            bound.target = std::move(*target);
            bound.found = true;
        }
    }
}

void PlayerSystem::apply(Scene& scene, Run& run, const LibraryAnimation& animation, float time)
{
    const float weight = run.fade > 0.0f ? std::clamp(run.faded / run.fade, 0.0f, 1.0f) : 1.0f;
    for (std::size_t index = 0; index < animation.tracks.size(); ++index)
    {
        const AnimationTrack& track = animation.tracks[index];
        const Bound& bound = run.bound[index];
        const AnimationKey* const key = track.enabled && track.kind == AnimationTrackKind::Value && bound.found ? asset::keyAt(track, time) : nullptr;
        if (key == nullptr)
        {
            continue;
        }
        AnimationKey shown = *key;
        if (asset::mixes(track.value))
        {
            shown.value = asset::sampleTrack(track, time, animation.length, animation.loop);
            if (weight < 1.0f && bound.from)
            {
                if (track.value == asset::AnimationValueKind::Rotation)
                {
                    const math::Quat from{bound.from->w, bound.from->x, bound.from->y, bound.from->z};
                    const math::Quat to{shown.value.w, shown.value.x, shown.value.y, shown.value.z};
                    const math::Quat mixed = math::slerp(from, to, weight);
                    shown.value = {mixed.x, mixed.y, mixed.z, mixed.w};
                }
                else
                {
                    shown.value = math::mix(*bound.from, shown.value, weight);
                }
            }
        }
        static_cast<void>(writeKey(bound.target, bound.target.component->findMutable(scene, bound.entity), track.value, shown));
    }
}

bool PlayerSystem::advance(Scene& scene, Entity entity, AnimationPlayer& player, Run& run, const LibraryAnimation& animation, float seconds,
                           const Passed& passed)
{
    const float length = animation.length;
    // What lies on the way from a time to another, without the time it starts from unless it is still to pass.
    const auto pass = [&](float from, float to, bool included) {
        const bool back = to < from;
        for (std::size_t index = 0; index < animation.tracks.size(); ++index)
        {
            const AnimationTrack& track = animation.tracks[index];
            const Bound& bound = run.bound[index];
            if (!track.enabled || track.kind == AnimationTrackKind::Value || !bound.found)
            {
                continue;
            }
            const auto one = [&](const AnimationKey& key) {
                const bool reached = back ? key.time >= to && (included ? key.time <= from : key.time < from)
                                          : key.time <= to && (included ? key.time >= from : key.time > from);
                if (!reached)
                {
                    return;
                }
                switch (track.kind)
                {
                case AnimationTrackKind::Event:
                    // The code of the player hears them, as that of an Animator hears those of its clips.
                    passed.events.push_back({.entity = entity, .name = key.text});
                    break;
                case AnimationTrackKind::Audio:
                    passed.sounds.push_back({.entity = bound.entity, .sound = key.asset, .volume = key.value.x});
                    break;
                case AnimationTrackKind::Clip:
                    if (key.text.empty())
                    {
                        passed.clips.push_back({.entity = bound.entity, .clip = key.asset, .fade = key.value.x});
                    }
                    else if (AnimationPlayer* const other = scene.tryGet<AnimationPlayer>(bound.entity); other != nullptr && other != &player)
                    {
                        // From its start, though it may be playing.
                        stop(*other);
                        play(*other, key.text, key.value.x);
                    }
                    break;
                case AnimationTrackKind::Value:
                    break;
                }
            };
            if (back)
            {
                std::for_each(track.keys.rbegin(), track.keys.rend(), one);
            }
            else
            {
                std::ranges::for_each(track.keys, one);
            }
        }
    };

    float time = std::clamp(player.time, 0.0f, length);
    float left = run.forward ? seconds : -seconds;
    bool included = std::exchange(run.fresh, false);
    bool ended = false;
    // A long frame passes a few rounds of a short animation, not all of them.
    for (int round = 0; round < 8; ++round)
    {
        const float to = time + left;
        const bool over = left > 0.0f ? to >= length : left < 0.0f && to <= 0.0f;
        if (!over)
        {
            pass(time, to, included);
            time = to;
            left = 0.0f;
            break;
        }
        const float edge = left > 0.0f ? length : 0.0f;
        pass(time, edge, included);
        const float rest = to - edge;
        time = edge;
        left = 0.0f;
        if (animation.loop == AnimationLoop::None)
        {
            ended = true;
            break;
        }
        if (animation.loop == AnimationLoop::Loop)
        {
            time = edge > 0.0f ? 0.0f : length;
            left = rest;
            included = true;
        }
        else
        {
            run.forward = !run.forward;
            left = -rest;
            included = false;
        }
    }
    player.time = std::clamp(time, 0.0f, length);
    return ended;
}

void PlayerSystem::update(Scene& scene, float seconds, const Passed& passed)
{
    std::unordered_set<std::uint64_t> seen;
    for (auto [entity, player] : scene.view<AnimationPlayer>())
    {
        const std::uint64_t key = scene::entityKey(entity);
        seen.insert(key);
        Run& run = m_runs[key];
        if (!std::exchange(run.seen, true))
        {
            // The one it starts with, unless code asked for another before its first frame.
            if (player.plays == 0 && !player.autoplay.empty())
            {
                play(player, player.autoplay);
            }
            run.plays = player.plays - 1;
        }
        if ((!player.playing && !player.moved) || player.current.empty())
        {
            continue;
        }
        const std::shared_ptr<const asset::AnimationLibraryData> library =
            player.library.isValid() && libraries ? libraries(player.library) : nullptr;
        const LibraryAnimation* const animation = library != nullptr ? library->find(player.current) : nullptr;
        if (animation == nullptr)
        {
            if (!std::exchange(run.warned, true))
            {
                DEVEX_LOG_WARNING("The AnimationPlayer of {} has no animation '{}'", scene.name(entity), player.current);
            }
            player.playing = false;
            player.moved = false;
            player.ended = true;
            continue;
        }
        const bool starts = run.plays != player.plays;
        if (starts || run.library != library || run.animation != animation->name)
        {
            // A file saved while it plays goes on where it was, with its new tracks.
            run.library = library;
            run.animation = animation->name;
            run.bound.clear();
        }
        bind(scene, entity, run, *animation);
        player.time = std::clamp(player.time, 0.0f, animation->length);
        if (starts)
        {
            run.plays = player.plays;
            run.forward = true;
            run.fresh = true;
            run.warned = false;
            run.fade = std::max(player.fade < 0.0f ? player.blendTime : player.fade, 0.0f);
            run.faded = 0.0f;
            if (run.fade > 0.0f)
            {
                for (Bound& bound : run.bound)
                {
                    if (bound.found && bound.target.component != nullptr && asset::mixes(shapeOf(bound.target)->kind))
                    {
                        const std::optional<AnimationKey> value = readKey(bound.target, bound.target.component->find(scene, bound.entity));
                        bound.from = value ? std::optional(value->value) : std::nullopt;
                    }
                }
            }
        }
        player.moved = false;
        if (!player.playing)
        {
            // Only moved there.
            run.fade = 0.0f;
            apply(scene, run, *animation, player.time);
            continue;
        }
        run.faded += seconds;
        const bool ended = advance(scene, entity, player, run, *animation, seconds * player.speed * player.playSpeed, passed);
        apply(scene, run, *animation, player.time);
        if (!ended)
        {
            continue;
        }
        passed.finished.push_back({.entity = entity, .name = player.current});
        player.playing = false;
        player.ended = true;
        if (!player.queue.empty())
        {
            std::vector<std::string> waiting = std::move(player.queue);
            play(player, waiting.front());
            waiting.erase(waiting.begin());
            player.queue = std::move(waiting);
        }
    }
    std::erase_if(m_runs, [&seen](const auto& run) { return !seen.contains(run.first); });
}

} // namespace detail

} // namespace devex::animation
