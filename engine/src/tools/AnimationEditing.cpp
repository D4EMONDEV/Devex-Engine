#include "AnimationEditing.hpp"

#include "EditorLanguage.hpp"
#include "ToolsState.hpp"

#include <devex/animation/AnimationPlayers.hpp>
#include <devex/asset/import/AnimationLibraryFile.hpp>
#include <devex/core/File.hpp>
#include <devex/core/Log.hpp>
#include <devex/scene/AnimationComponents.hpp>
#include <devex/scene/BlendShapes.hpp>
#include <devex/scene/ComponentRegistry.hpp>
#include <devex/scene/FieldValue.hpp>
#include <devex/scene/InstanceShaderParameters.hpp>
#include <devex/tools/SceneCommands.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <limits>
#include <map>
#include <tuple>
#include <utility>

namespace devex::tools::detail {

using asset::AnimationKey;
using asset::AnimationLibraryData;
using asset::AnimationLoop;
using asset::AnimationTrack;
using asset::AnimationTrackKind;
using asset::LibraryAnimation;
using scene::AnimationPlayer;
using scene::Entity;
using scene::Scene;

namespace {

// Two keys closer than this are one: half a millisecond.
constexpr float sameTime = 0.0005f;

using Snapshot = std::shared_ptr<const AnimationLibraryData>;

[[nodiscard]] std::string uniformPath(std::string_view component, std::string_view uniform)
{
    return std::format("{}.{}/{}", component, scene::instanceShaderParametersField, uniform);
}

// "Component.field" of a track, split into the component and the field or the uniform.
[[nodiscard]] PosedField posedFieldOf(core::Uuid entity, std::string_view path)
{
    const std::size_t dot = path.find('.');
    PosedField posed{.entity = entity, .component = std::string(path.substr(0, dot))};
    std::string_view field = dot == std::string_view::npos ? std::string_view{} : path.substr(dot + 1);
    const std::string prefix = std::string(scene::instanceShaderParametersField) + "/";
    if (field.starts_with(prefix))
    {
        posed.kind = PosedKind::Uniform;
        field.remove_prefix(prefix.size());
    }
    else if (field.starts_with(scene::blendShapePrefix))
    {
        posed.kind = PosedKind::Shape;
        field.remove_prefix(scene::blendShapePrefix.size());
    }
    posed.field = field;
    return posed;
}

// The component of a posed field, in the scene as it is; null when the entity, the component or its type is gone.
[[nodiscard]] void* componentOf(Scene& scene, const PosedField& posed, const scene::ComponentType*& type)
{
    type = scene::componentRegistry().find(posed.component);
    const Entity entity = scene.findEntity(posed.entity);
    return type != nullptr && entity.isValid() ? type->findMutable(scene, entity) : nullptr;
}

[[nodiscard]] bool readContent(Scene& scene, const PosedField& posed, FieldContent& content)
{
    const scene::ComponentType* type = nullptr;
    void* const component = componentOf(scene, posed, type);
    if (component == nullptr)
    {
        return false;
    }
    if (posed.kind == PosedKind::Uniform)
    {
        const scene::InstanceShaderValues values = scene::instanceShaderValues(*type, component);
        content.named = values.isValid() ? values.find(posed.field) : std::nullopt;
        return values.isValid();
    }
    if (posed.kind == PosedKind::Shape)
    {
        const scene::BlendShapeWeights weights = scene::blendShapeWeights(*type, component);
        const std::optional<float> weight = weights.isValid() ? weights.find(posed.field) : std::nullopt;
        content.named = weight ? std::optional(math::Vec4{*weight, 0.0f, 0.0f, 0.0f}) : std::nullopt;
        return weights.isValid();
    }
    const reflection::FieldInfo* const field = type->type->findField(posed.field);
    if (field == nullptr)
    {
        return false;
    }
    content.text = scene::writeFieldValue(*field, field->address(component));
    return true;
}

void writeContent(Scene& scene, const PosedField& posed, const FieldContent& content)
{
    const scene::ComponentType* type = nullptr;
    void* const component = componentOf(scene, posed, type);
    if (component == nullptr)
    {
        return;
    }
    const auto give = [&](const auto& values, const auto& value) {
        if (values.isValid() && content.named)
        {
            values.set(posed.field, value);
        }
        else if (values.isValid())
        {
            static_cast<void>(values.erase(posed.field));
        }
    };
    if (posed.kind == PosedKind::Uniform)
    {
        give(scene::instanceShaderValues(*type, component), content.named.value_or(math::Vec4{0.0f}));
        return;
    }
    if (posed.kind == PosedKind::Shape)
    {
        give(scene::blendShapeWeights(*type, component), content.named.value_or(math::Vec4{0.0f}).x);
        return;
    }
    if (const reflection::FieldInfo* const field = type->type->findField(posed.field))
    {
        static_cast<void>(scene::readFieldValue(*field, content.text, field->address(component)));
    }
}

[[nodiscard]] std::optional<std::filesystem::path> fileOf(const ToolsState& state, asset::AssetId library)
{
    const std::optional<asset::SourceFile> source = state.database != nullptr && library.isValid() ? state.database->sourceOf(library) : std::nullopt;
    return source ? state.database->project().absolutePath(source->path) : std::nullopt;
}

[[nodiscard]] core::Result<AnimationLibraryData> readLibrary(const std::filesystem::path& file)
{
    const core::Result<std::string> text = core::readTextFile(file);
    if (!text)
    {
        return std::unexpected(text.error());
    }
    return asset::parseAnimationLibraryFile(*text);
}

// Keeps what is chosen within what the file holds.
void checkSelection(AnimationEditor& editor)
{
    const LibraryAnimation* const shown = editor.current();
    std::erase_if(editor.keys, [&](const KeyRef& key) {
        return shown == nullptr || key.track >= shown->tracks.size() || key.key >= shown->tracks[key.track].keys.size();
    });
}

[[nodiscard]] core::Result<void> writeLibrary(ToolsState& state, asset::AssetId library, const AnimationLibraryData& data)
{
    if (core::Result<void> valid = asset::validate(data); !valid)
    {
        return valid;
    }
    const std::optional<std::filesystem::path> file = fileOf(state, library);
    if (!file)
    {
        return core::makeError(core::ErrorCode::NotFound, "the file of the animations is gone");
    }
    if (core::Result<void> written = core::writeTextFile(*file, asset::writeAnimationLibraryFile(data)); !written)
    {
        return written;
    }
    AnimationEditor& editor = state.animationEditor;
    if (editor.library == library)
    {
        // The animation shown keeps its place when its name changed.
        const auto at = std::ranges::find(editor.data.animations, editor.animation, &LibraryAnimation::name);
        const auto index = static_cast<std::size_t>(std::distance(editor.data.animations.begin(), at));
        const bool sameCount = editor.data.animations.size() == data.animations.size();
        if (&data != &editor.data)
        {
            editor.data = data;
        }
        if (editor.data.find(editor.animation) == nullptr)
        {
            editor.animation = editor.data.animations.empty()
                                   ? std::string{}
                                   : editor.data.animations[sameCount && index < data.animations.size() ? index : data.animations.size() - 1].name;
        }
        editor.fileTime = core::lastWriteTime(*file);
        editor.error.clear();
        editor.stale = true;
        checkSelection(editor);
    }
    if (core::Result<void> queued = state.database->reimport(library); !queued)
    {
        DEVEX_LOG_WARNING("{}", queued.error());
    }
    return {};
}

// Changes of the file of animations, in the history of the scene, so that Ctrl+Z goes back through both in order.
class AnimationsCommand final : public Command
{
public:
    AnimationsCommand(ToolsState& state, asset::AssetId library, Snapshot before, Snapshot after, std::string description)
        : m_state(state)
        , m_library(library)
        , m_before(std::move(before))
        , m_after(std::move(after))
        , m_description(std::move(description))
    {
    }

    [[nodiscard]] std::string description() const override
    {
        return m_description;
    }

    [[nodiscard]] core::Result<void> apply(Scene&) override
    {
        return writeLibrary(m_state, m_library, *m_after);
    }

    [[nodiscard]] core::Result<void> revert(Scene&) override
    {
        return writeLibrary(m_state, m_library, *m_before);
    }

private:
    ToolsState& m_state;
    asset::AssetId m_library;
    Snapshot m_before;
    Snapshot m_after;
    std::string m_description;
};

// Writes what the editor holds, and gives the command that goes back to `before`; null when nothing changed or it cannot
// be written, the editor then holding what it had.
[[nodiscard]] std::unique_ptr<Command> keepAnimations(ToolsState& state, AnimationLibraryData before, std::string description)
{
    AnimationEditor& editor = state.animationEditor;
    if (editor.data == before)
    {
        return nullptr;
    }
    if (core::Result<void> written = writeLibrary(state, editor.library, editor.data); !written)
    {
        DEVEX_LOG_ERROR("Cannot save the animations: {}", written.error());
        editor.data = std::move(before);
        editor.stale = true;
        checkSelection(editor);
        return nullptr;
    }
    return std::make_unique<AnimationsCommand>(state, editor.library, std::make_shared<const AnimationLibraryData>(std::move(before)),
                                               std::make_shared<const AnimationLibraryData>(editor.data), std::move(description));
}

[[nodiscard]] Entity playerOf(const ToolsState& state, const Scene& scene)
{
    const Entity entity = scene.findEntity(state.animationEditor.player);
    return entity.isValid() && scene.has<AnimationPlayer>(entity) ? entity : Entity{};
}

[[nodiscard]] AnimationTrack* trackOf(LibraryAnimation& animation, const std::vector<TrackTarget>& targets, core::Uuid entity, std::string_view field)
{
    for (std::size_t index = 0; index < std::min(animation.tracks.size(), targets.size()); ++index)
    {
        AnimationTrack& track = animation.tracks[index];
        if (track.kind == AnimationTrackKind::Value && targets[index].found && targets[index].entity == entity && track.field == field)
        {
            return &track;
        }
    }
    return nullptr;
}

// A key that goes on as the ones of its track before it.
void keepCurve(const AnimationTrack& track, AnimationKey& key)
{
    if (const AnimationKey* const before = asset::keyAt(track, key.time))
    {
        key.curve = before->curve;
        key.ease = before->ease;
    }
}

// The track of a field, added at the end when the animation has none; null when the field cannot be animated or the track
// holds another kind of value.
[[nodiscard]] AnimationTrack* trackFor(AnimationEditor& editor, LibraryAnimation& animation, const Scene& scene, Entity root, Entity entity,
                                       std::string_view field, const animation::FieldState& value, bool& added)
{
    const core::Uuid uuid = scene.uuid(entity);
    if (AnimationTrack* const track = trackOf(animation, editor.targets, uuid, field))
    {
        added = false;
        return track->keys.empty() || (track->value == value.kind && track->components == value.components) ? track : nullptr;
    }
    added = true;
    animation.tracks.push_back({.target = animation::targetPath(scene, root, entity),
                                .field = std::string(field),
                                .value = value.kind,
                                .components = value.components});
    editor.targets.resize(animation.tracks.size());
    editor.targets.back() = {.entity = uuid, .found = true};
    return &animation.tracks.back();
}

void findTargets(AnimationEditor& editor, const Scene& scene, Entity root)
{
    editor.targets.clear();
    const LibraryAnimation* const shown = editor.current();
    if (shown == nullptr)
    {
        return;
    }
    for (const AnimationTrack& track : shown->tracks)
    {
        const Entity entity = animation::findTarget(scene, root, track.target);
        editor.targets.push_back({.entity = entity.isValid() ? scene.uuid(entity) : core::Uuid{}, .found = entity.isValid()});
    }
}

void resetEditor(AnimationEditor& editor)
{
    const bool panelShown = editor.panelShown;
    const bool showsPlayer = editor.panelShowsPlayer;
    std::vector<CopiedKey> copied = std::move(editor.copied);
    editor = AnimationEditor{};
    editor.panelShown = panelShown;
    editor.panelShowsPlayer = showsPlayer;
    editor.copied = std::move(copied);
}

// Follows the selection: the closest of the active entity and its parents with something to animate.
void choosePlayer(ToolsState& state, const Scene& scene)
{
    AnimationEditor& editor = state.animationEditor;
    const std::uint64_t document = state.tabs.active() ? state.tabs.id(*state.tabs.active()) : 0;
    if (document != editor.document)
    {
        resetEditor(editor);
        editor.document = document;
    }
    const bool alive = playerOf(state, scene).isValid();
    if (!alive)
    {
        editor.pinned = false;
    }
    if (editor.pinned)
    {
        editor.showsAnimator = false;
        return;
    }
    for (Entity at = scene.findEntity(state.selection.active()); at.isValid(); at = scene.parent(at))
    {
        const bool animator = scene.has<scene::Animator>(at);
        const bool player = scene.has<AnimationPlayer>(at);
        if (animator && (!player || editor.preferAnimator))
        {
            editor.showsAnimator = true;
            return;
        }
        if (player)
        {
            editor.showsAnimator = false;
            if (const core::Uuid uuid = scene.uuid(at); uuid != editor.player)
            {
                const bool prefers = editor.preferAnimator;
                resetEditor(editor);
                editor.document = document;
                editor.preferAnimator = prefers;
                editor.player = uuid;
            }
            return;
        }
    }
    if (!alive)
    {
        editor.player = {};
    }
}

void readPlayer(ToolsState& state, const Scene& scene, Entity entity)
{
    AnimationEditor& editor = state.animationEditor;
    const AnimationPlayer& player = scene.get<AnimationPlayer>(entity);
    const std::optional<std::filesystem::path> file = fileOf(state, player.library);
    const std::filesystem::file_time_type time = file ? core::lastWriteTime(*file) : std::filesystem::file_time_type{};
    if (editor.library != player.library || editor.file != file.value_or(std::filesystem::path{}) || editor.fileTime != time)
    {
        const bool other = editor.library != player.library;
        editor.library = player.library;
        editor.file = file.value_or(std::filesystem::path{});
        editor.fileTime = time;
        editor.error.clear();
        editor.stale = true;
        if (!file)
        {
            editor.data = {};
            editor.error = player.library.isValid() ? "The file of the animations is not in the project." : "";
        }
        else if (core::Result<AnimationLibraryData> data = readLibrary(*file))
        {
            editor.data = std::move(*data);
        }
        else
        {
            editor.data = {};
            editor.error = data.error().message;
        }
        if (other)
        {
            editor.time = 0.0f;
            editor.keys.clear();
            editor.previewing = false;
            editor.animation = player.autoplay;
        }
    }
    if (editor.data.find(editor.animation) == nullptr)
    {
        editor.animation = editor.data.animations.empty() ? std::string{} : editor.data.animations.front().name;
        editor.stale = true;
        editor.keys.clear();
    }
    checkSelection(editor);
}

void movePlayhead(AnimationEditor& editor, const LibraryAnimation& animation, float seconds)
{
    editor.time += editor.forward ? seconds : -seconds;
    const float length = animation.length;
    if (editor.time >= 0.0f && editor.time < length)
    {
        return;
    }
    switch (animation.loop)
    {
    case AnimationLoop::None:
        editor.playing = editor.time < 0.0f && seconds > 0.0f;
        editor.time = std::clamp(editor.time, 0.0f, length);
        break;
    case AnimationLoop::Loop:
        editor.time -= std::floor(editor.time / length) * length;
        break;
    case AnimationLoop::PingPong:
        editor.forward = editor.time < 0.0f ? seconds > 0.0f : seconds < 0.0f;
        editor.time = std::clamp(editor.time < 0.0f ? -editor.time : 2.0f * length - editor.time, 0.0f, length);
        break;
    }
}

// The fields the enabled tracks give values to, each once.
void findPosedFields(AnimationEditor& editor, Scene& scene)
{
    editor.posed.clear();
    const LibraryAnimation* const shown = editor.current();
    for (std::size_t index = 0; shown != nullptr && index < shown->tracks.size(); ++index)
    {
        const AnimationTrack& track = shown->tracks[index];
        if (track.kind != AnimationTrackKind::Value || !track.enabled || track.keys.empty() || !editor.targets[index].found)
        {
            continue;
        }
        PosedField posed = posedFieldOf(editor.targets[index].entity, track.field);
        const bool known = std::ranges::any_of(editor.posed, [&](const PosedField& other) {
            return other.entity == posed.entity && other.component == posed.component && other.field == posed.field && other.kind == posed.kind;
        });
        FieldContent content;
        if (!known && readContent(scene, posed, content))
        {
            editor.posed.push_back(std::move(posed));
        }
    }
}

// One key at the playhead for a change already in the scene.
struct Keyed
{
    Entity entity;
    std::string path;
    // What the scene had before the change.
    FieldContent before;
};

// Puts the values the fields have now at the playhead. The fields that had no track get one, whose first key keeps the
// value the field had at the start, so that something moves.
void keyChanges(ToolsState& state, Scene& scene, std::span<const Keyed> changes)
{
    AnimationEditor& editor = state.animationEditor;
    LibraryAnimation& animation = *editor.current();
    const Entity root = animation::rootOf(scene, playerOf(state, scene));
    for (const Keyed& change : changes)
    {
        const core::Result<animation::FieldState> now = animation::fieldState(scene, change.entity, change.path);
        if (!now || !now->value)
        {
            continue;
        }
        bool added = false;
        AnimationTrack* const track = trackFor(editor, animation, scene, root, change.entity, change.path, *now, added);
        if (track == nullptr)
        {
            continue;
        }
        if (added)
        {
            PosedField posed = posedFieldOf(scene.uuid(change.entity), change.path);
            posed.original = change.before;
            if (editor.time > sameTime)
            {
                FieldContent kept;
                static_cast<void>(readContent(scene, posed, kept));
                writeContent(scene, posed, change.before);
                if (const core::Result<animation::FieldState> first = animation::fieldState(scene, change.entity, change.path); first && first->value)
                {
                    AnimationKey key = *first->value;
                    key.time = 0.0f;
                    insertKey(*track, std::move(key));
                }
                writeContent(scene, posed, kept);
            }
            editor.posed.push_back(std::move(posed));
        }
        AnimationKey key = *now->value;
        key.time = editor.time;
        keepCurve(*track, key);
        insertKey(*track, std::move(key));
    }
}

// The changes of a command that become keys, taken from it. The two lists of the instance uniforms of a renderer change
// together: they go away once every uniform they changed has its key.
void takeKeys(ToolsState& state, Scene& scene, std::vector<std::unique_ptr<Command>>& commands, std::vector<Keyed>& keys)
{
    const AnimationEditor& editor = state.animationEditor;
    const auto wanted = [&](Entity entity, const std::string& path) {
        const LibraryAnimation* const shown = editor.current();
        LibraryAnimation& animation = const_cast<LibraryAnimation&>(*shown);
        if (trackOf(animation, editor.targets, scene.uuid(entity), path) == nullptr && !editor.record)
        {
            return false;
        }
        const core::Result<animation::FieldState> value = animation::fieldState(scene, entity, path);
        return value && value->value.has_value();
    };
    // By entity, component and kind: the former values of the lists of uniforms, and of those of blend shapes.
    std::map<std::tuple<core::Uuid, std::string, PosedKind>, std::vector<std::size_t>> lists;
    std::vector<bool> taken(commands.size(), false);
    for (std::size_t index = 0; index < commands.size(); ++index)
    {
        const std::optional<Command::FieldChange> change = commands[index]->fieldChange();
        const Entity entity = change ? scene.findEntity(change->entity) : Entity{};
        if (!entity.isValid())
        {
            continue;
        }
        const bool uniforms = change->field == scene::instanceShaderParametersField || change->field == scene::instanceShaderValuesField;
        if (uniforms || change->field == scene::blendShapeNamesField || change->field == scene::blendShapeWeightsField)
        {
            lists[{change->entity, std::string(change->component), uniforms ? PosedKind::Uniform : PosedKind::Shape}].push_back(index);
            continue;
        }
        if (std::string path = std::format("{}.{}", change->component, change->field); wanted(entity, path))
        {
            keys.push_back({.entity = entity, .path = std::move(path), .before = {.text = *change->before}});
            taken[index] = true;
        }
    }
    for (const auto& [where, indices] : lists)
    {
        const auto& [uuid, componentName, kind] = where;
        const Entity entity = scene.findEntity(uuid);
        const scene::ComponentType* const type = scene::componentRegistry().find(componentName);
        void* const component = type != nullptr ? type->findMutable(scene, entity) : nullptr;
        if (component == nullptr)
        {
            continue;
        }
        using Named = std::vector<std::pair<std::string, math::Vec4>>;
        const auto read = [&] {
            Named named;
            const scene::InstanceShaderValues values = kind == PosedKind::Uniform ? scene::instanceShaderValues(*type, component) : scene::InstanceShaderValues{};
            const scene::BlendShapeWeights weights = kind == PosedKind::Shape ? scene::blendShapeWeights(*type, component) : scene::BlendShapeWeights{};
            for (std::size_t index = 0; values.isValid() && index < std::min(values.names->size(), values.values->size()); ++index)
            {
                named.emplace_back((*values.names)[index], (*values.values)[index]);
            }
            for (std::size_t index = 0; weights.isValid() && index < std::min(weights.names->size(), weights.weights->size()); ++index)
            {
                named.emplace_back((*weights.names)[index], math::Vec4{(*weights.weights)[index], 0.0f, 0.0f, 0.0f});
            }
            return named;
        };
        const Named now = read();
        // The lists as they were, read through the component itself, which then takes its own again.
        std::vector<std::pair<const reflection::FieldInfo*, serialization::TextValue>> given;
        for (const std::size_t index : indices)
        {
            const Command::FieldChange change = *commands[index]->fieldChange();
            if (const reflection::FieldInfo* const field = type->type->findField(change.field))
            {
                given.emplace_back(field, scene::writeFieldValue(*field, field->address(component)));
                static_cast<void>(scene::readFieldValue(*field, *change.before, field->address(component)));
            }
        }
        const Named former = read();
        for (const auto& [field, value] : given)
        {
            static_cast<void>(scene::readFieldValue(*field, value, field->address(component)));
        }
        const auto find = [](const Named& named, const std::string& name) -> std::optional<math::Vec4> {
            const auto found = std::ranges::find(named, name, &std::pair<std::string, math::Vec4>::first);
            return found != named.end() ? std::optional(found->second) : std::nullopt;
        };
        // One that took the default of its shader or of its file again has no value to key.
        bool every = std::ranges::all_of(former, [&](const auto& one) { return find(now, one.first).has_value(); });
        for (const auto& [name, value] : now)
        {
            const std::optional<math::Vec4> before = find(former, name);
            if (before && *before == value)
            {
                continue;
            }
            std::string path = kind == PosedKind::Uniform ? uniformPath(componentName, name)
                                                          : std::format("{}.{}{}", componentName, scene::blendShapePrefix, name);
            if (wanted(entity, path))
            {
                keys.push_back({.entity = entity, .path = std::move(path), .before = {.named = before}});
            }
            else
            {
                every = false;
            }
        }
        for (const std::size_t index : indices)
        {
            taken[index] = every;
        }
    }
    std::size_t index = 0;
    std::erase_if(commands, [&](const std::unique_ptr<Command>&) { return taken[index++]; });
}

// Every player of the scene with the file of its animations, and what their tracks are about: to have them follow the
// entities that are renamed or moved.
struct PlayerTracks
{
    asset::AssetId library;
    Entity root;
    AnimationLibraryData data;
    // For each animation, the entity of each track.
    std::vector<std::vector<core::Uuid>> targets;
};

[[nodiscard]] std::vector<PlayerTracks> tracksOfPlayers(const ToolsState& state, const Scene& scene)
{
    std::vector<PlayerTracks> players;
    for (auto [entity, player] : scene.view<AnimationPlayer>())
    {
        const std::optional<std::filesystem::path> file = fileOf(state, player.library);
        if (!file || std::ranges::any_of(players, [&](const PlayerTracks& other) { return other.library == player.library; }))
        {
            continue;
        }
        core::Result<AnimationLibraryData> data = readLibrary(*file);
        if (!data)
        {
            continue;
        }
        PlayerTracks tracks{.library = player.library, .root = animation::rootOf(scene, entity), .data = std::move(*data)};
        for (const LibraryAnimation& animation : tracks.data.animations)
        {
            std::vector<core::Uuid>& targets = tracks.targets.emplace_back();
            for (const AnimationTrack& track : animation.tracks)
            {
                const Entity target = animation::findTarget(scene, tracks.root, track.target);
                targets.push_back(target.isValid() ? scene.uuid(target) : core::Uuid{});
            }
        }
        players.push_back(std::move(tracks));
    }
    return players;
}

// The commands that give the tracks the new paths of their entities.
[[nodiscard]] std::vector<std::unique_ptr<Command>> followEntities(ToolsState& state, Scene& scene, std::vector<PlayerTracks> players)
{
    std::vector<std::unique_ptr<Command>> commands;
    for (PlayerTracks& player : players)
    {
        if (!scene.isAlive(player.root))
        {
            continue;
        }
        AnimationLibraryData after = player.data;
        for (std::size_t index = 0; index < after.animations.size(); ++index)
        {
            for (std::size_t track = 0; track < after.animations[index].tracks.size(); ++track)
            {
                const Entity entity = scene.findEntity(player.targets[index][track]);
                std::string& path = after.animations[index].tracks[track].target;
                if (entity.isValid() && animation::findTarget(scene, player.root, path) != entity)
                {
                    path = animation::targetPath(scene, player.root, entity);
                }
            }
        }
        if (after == player.data)
        {
            continue;
        }
        auto command = std::make_unique<AnimationsCommand>(state, player.library, std::make_shared<const AnimationLibraryData>(std::move(player.data)),
                                                           std::make_shared<const AnimationLibraryData>(std::move(after)), "Edit Animations");
        if (core::Result<void> applied = command->apply(scene); !applied)
        {
            DEVEX_LOG_WARNING("The animations do not follow the entity: {}", applied.error());
            continue;
        }
        commands.push_back(std::move(command));
    }
    return commands;
}

[[nodiscard]] bool onlyFields(Command& command)
{
    const std::span<std::unique_ptr<Command>> parts = command.parts();
    return parts.empty() ? command.fieldChange().has_value()
                         : std::ranges::all_of(parts, [](const std::unique_ptr<Command>& part) { return part->fieldChange().has_value(); });
}

} // namespace

const LibraryAnimation* AnimationEditor::current() const noexcept
{
    return data.find(animation);
}

LibraryAnimation* AnimationEditor::current() noexcept
{
    return const_cast<LibraryAnimation*>(std::as_const(*this).current());
}

void updateAnimationEditor(ToolsState& state, Scene& scene, float delta)
{
    AnimationEditor& editor = state.animationEditor;
    hideAnimationPose(state, scene);
    const bool panelShown = std::exchange(editor.panelShown, false) && state.showAnimation;
    editor.active = false;
    if (state.database == nullptr)
    {
        resetEditor(editor);
        return;
    }
    choosePlayer(state, scene);
    const Entity entity = playerOf(state, scene);
    if (!entity.isValid())
    {
        return;
    }
    readPlayer(state, scene, entity);
    if (!editor.awaitedFile.empty())
    {
        if (const std::optional<asset::AssetId> created = state.database->findByPath(editor.awaitedFile))
        {
            editor.awaitedFile.clear();
            const AnimationPlayer& player = scene.get<AnimationPlayer>(entity);
            const reflection::FieldInfo* const field = scene::componentRegistry().find("AnimationPlayer")->type->findField("library");
            if (core::Result<void> given = state.history.execute(
                    scene, makeSetFieldCommand(scene.uuid(entity), "AnimationPlayer", "library", scene::writeFieldValue(*field, &player.library),
                                               scene::writeFieldValue(*field, &*created)));
                !given)
            {
                DEVEX_LOG_WARNING("{}", given.error());
            }
            readPlayer(state, scene, entity);
        }
    }
    if (editor.posedState != state.history.stateId())
    {
        editor.posedState = state.history.stateId();
        editor.stale = true;
    }
    const LibraryAnimation* const shown = editor.current();
    editor.active = panelShown && !editor.showsAnimator && state.playState == PlayState::Editing && shown != nullptr && !editor.file.empty();
    if (!editor.active)
    {
        editor.previewing = false;
        editor.playing = false;
        editor.record = false;
        editor.posed.clear();
    }
    if (std::exchange(editor.stale, false))
    {
        findTargets(editor, scene, animation::rootOf(scene, entity));
        editor.posedTime = -1.0f;
    }
    if (!editor.previewing || shown == nullptr)
    {
        editor.posed.clear();
        editor.posedTime = -1.0f;
        return;
    }
    if (editor.playing)
    {
        movePlayhead(editor, *shown, delta * scene.get<AnimationPlayer>(entity).speed);
    }
    if (editor.posedTime == editor.time)
    {
        showAnimationPose(state, scene);
        return;
    }
    // The pose at the playhead, over what the scene has.
    findPosedFields(editor, scene);
    for (PosedField& posed : editor.posed)
    {
        static_cast<void>(readContent(scene, posed, posed.original));
    }
    animation::applyAnimation(scene, animation::rootOf(scene, entity), *shown, editor.time);
    editor.posedTime = editor.time;
    editor.shown = true;
}

void hideAnimationPose(ToolsState& state, Scene& scene)
{
    AnimationEditor& editor = state.animationEditor;
    if (!std::exchange(editor.shown, false))
    {
        return;
    }
    for (PosedField& posed : editor.posed)
    {
        if (readContent(scene, posed, posed.shown))
        {
            writeContent(scene, posed, posed.original);
        }
    }
}

void showAnimationPose(ToolsState& state, Scene& scene)
{
    AnimationEditor& editor = state.animationEditor;
    if (editor.shown || !editor.previewing)
    {
        return;
    }
    for (PosedField& posed : editor.posed)
    {
        if (readContent(scene, posed, posed.original))
        {
            writeContent(scene, posed, posed.shown);
        }
    }
    editor.shown = true;
}

void stopAnimationPreview(ToolsState& state, Scene& scene)
{
    hideAnimationPose(state, scene);
    AnimationEditor& editor = state.animationEditor;
    editor.previewing = false;
    editor.playing = false;
    editor.record = false;
    editor.posed.clear();
    editor.posedTime = -1.0f;
}

PosePause::PosePause(ToolsState& state, Scene& scene)
    : m_state(state)
    , m_scene(scene)
    , m_shown(state.animationEditor.shown)
{
    hideAnimationPose(state, scene);
}

PosePause::~PosePause()
{
    if (m_shown)
    {
        showAnimationPose(m_state, m_scene);
    }
}

void recordEdit(ToolsState& state, Scene& scene, std::unique_ptr<Command> command)
{
    if (command == nullptr)
    {
        return;
    }
    AnimationEditor& editor = state.animationEditor;
    if (!editor.shown || editor.current() == nullptr)
    {
        state.history.recordApplied(std::move(command));
        return;
    }
    std::string description = command->description();
    std::vector<std::unique_ptr<Command>> kept;
    if (const std::span<std::unique_ptr<Command>> parts = command->parts(); !parts.empty())
    {
        std::ranges::move(parts, std::back_inserter(kept));
    }
    else
    {
        kept.push_back(std::move(command));
    }
    std::vector<Keyed> keys;
    takeKeys(state, scene, kept, keys);
    if (!keys.empty())
    {
        AnimationLibraryData before = editor.data;
        keyChanges(state, scene, keys);
        std::string what = keys.size() == 1 ? editorFormat("Key {}", keys.front().path) : editorFormat("Key {} values", keys.size());
        if (std::unique_ptr<Command> keyed = keepAnimations(state, std::move(before), what))
        {
            if (kept.empty())
            {
                description = std::move(what);
            }
            kept.push_back(std::move(keyed));
        }
    }
    if (kept.size() == 1)
    {
        state.history.recordApplied(std::move(kept.front()));
    }
    else if (!kept.empty())
    {
        state.history.recordApplied(makeCompositeCommand(std::move(kept), std::move(description)));
    }
}

core::Result<void> executeEdit(ToolsState& state, Scene& scene, std::unique_ptr<Command> command)
{
    if (state.animationEditor.shown && onlyFields(*command))
    {
        if (core::Result<void> applied = command->apply(scene); !applied)
        {
            return applied;
        }
        recordEdit(state, scene, std::move(command));
        return {};
    }
    const PosePause pause(state, scene);
    if (!command->movesEntities() || state.playState != PlayState::Editing)
    {
        return state.history.execute(scene, std::move(command));
    }
    std::vector<PlayerTracks> players = tracksOfPlayers(state, scene);
    if (core::Result<void> applied = command->apply(scene); !applied)
    {
        return applied;
    }
    std::vector<std::unique_ptr<Command>> followed = followEntities(state, scene, std::move(players));
    if (followed.empty())
    {
        state.history.recordApplied(std::move(command));
        return {};
    }
    std::string description = command->description();
    followed.insert(followed.begin(), std::move(command));
    state.history.recordApplied(makeCompositeCommand(std::move(followed), std::move(description)));
    return {};
}

core::Result<void> undoEdit(ToolsState& state, Scene& scene)
{
    const PosePause pause(state, scene);
    return state.history.undo(scene);
}

core::Result<void> redoEdit(ToolsState& state, Scene& scene)
{
    const PosePause pause(state, scene);
    return state.history.redo(scene);
}

bool canKey(const ToolsState& state) noexcept
{
    return state.animationEditor.active;
}

KeyMark keyMarkOf(const ToolsState& state, core::Uuid entity, std::string_view field) noexcept
{
    const AnimationEditor& editor = state.animationEditor;
    const LibraryAnimation* const shown = editor.current();
    if (shown == nullptr)
    {
        return KeyMark::None;
    }
    const AnimationTrack* const track = trackOf(const_cast<LibraryAnimation&>(*shown), editor.targets, entity, field);
    if (track == nullptr)
    {
        return KeyMark::None;
    }
    return std::ranges::any_of(track->keys, [&](const AnimationKey& key) { return std::abs(key.time - editor.time) < sameTime; }) ? KeyMark::Keyed
                                                                                                                               : KeyMark::Tracked;
}

core::Result<void> toggleFieldKey(ToolsState& state, Scene& scene, Entity entity, std::string_view field)
{
    AnimationEditor& editor = state.animationEditor;
    const Entity player = playerOf(state, scene);
    if (!player.isValid() || editor.current() == nullptr || editor.file.empty())
    {
        return core::makeError(core::ErrorCode::InvalidState, "no animation is being edited");
    }
    const core::Result<animation::FieldState> value = animation::fieldState(scene, entity, field);
    if (!value)
    {
        return std::unexpected(value.error());
    }
    if (!value->value)
    {
        return core::makeError(core::ErrorCode::InvalidState, "give {} a value first", field);
    }
    AnimationLibraryData before = editor.data;
    LibraryAnimation& animation = *editor.current();
    bool added = false;
    AnimationTrack* const track = trackFor(editor, animation, scene, animation::rootOf(scene, player), entity, field, *value, added);
    if (track == nullptr)
    {
        return core::makeError(core::ErrorCode::InvalidState, "the track of {} holds another kind of value", field);
    }
    AnimationKey key = *value->value;
    key.time = editor.time;
    const auto there = std::ranges::find_if(track->keys, [&](const AnimationKey& other) { return std::abs(other.time - key.time) < sameTime; });
    std::string description = editorFormat("Key {}", field);
    if (there != track->keys.end() && there->value == key.value && there->text == key.text && there->asset == key.asset)
    {
        track->keys.erase(there);
        description = editorFormat("Remove Key of {}", field);
    }
    else
    {
        if (added)
        {
            track->value = value->kind;
            track->components = value->components;
        }
        keepCurve(*track, key);
        insertKey(*track, std::move(key));
    }
    if (std::unique_ptr<Command> command = keepAnimations(state, std::move(before), std::move(description)))
    {
        state.history.recordApplied(std::move(command));
    }
    editor.previewing = true;
    return {};
}

void changeAnimation(ToolsState& state, std::string description, const std::function<void(LibraryAnimation&)>& change)
{
    AnimationEditor& editor = state.animationEditor;
    LibraryAnimation* const shown = editor.current();
    if (shown == nullptr || editor.file.empty())
    {
        return;
    }
    AnimationLibraryData before = editor.data;
    change(*shown);
    editor.stale = true;
    if (std::unique_ptr<Command> command = keepAnimations(state, std::move(before), std::move(description)))
    {
        state.history.recordApplied(std::move(command));
    }
}

void finishAnimationChange(ToolsState& state, std::string description, LibraryAnimation before)
{
    AnimationEditor& editor = state.animationEditor;
    AnimationLibraryData former = editor.data;
    const auto shown = std::ranges::find(former.animations, editor.animation, &LibraryAnimation::name);
    if (shown == former.animations.end())
    {
        return;
    }
    *shown = std::move(before);
    editor.stale = true;
    if (std::unique_ptr<Command> command = keepAnimations(state, std::move(former), std::move(description)))
    {
        state.history.recordApplied(std::move(command));
    }
}

void addAnimation(ToolsState& state, std::string_view name, const LibraryAnimation* copied)
{
    AnimationEditor& editor = state.animationEditor;
    if (editor.file.empty())
    {
        return;
    }
    AnimationLibraryData before = editor.data;
    LibraryAnimation added = copied != nullptr ? *copied : LibraryAnimation{};
    added.name = name;
    for (int number = 2; editor.data.find(added.name) != nullptr; ++number)
    {
        added.name = std::format("{} {}", name, number);
    }
    const std::string shown = added.name;
    editor.data.animations.push_back(std::move(added));
    if (std::unique_ptr<Command> command = keepAnimations(state, std::move(before), copied != nullptr ? "Duplicate Animation" : "New Animation"))
    {
        state.history.recordApplied(std::move(command));
        editor.animation = shown;
        editor.time = 0.0f;
        editor.keys.clear();
        editor.stale = true;
    }
}

void removeAnimation(ToolsState& state)
{
    AnimationEditor& editor = state.animationEditor;
    AnimationLibraryData before = editor.data;
    std::erase_if(editor.data.animations, [&](const LibraryAnimation& animation) { return animation.name == editor.animation; });
    if (std::unique_ptr<Command> command = keepAnimations(state, std::move(before), "Delete Animation"))
    {
        state.history.recordApplied(std::move(command));
        editor.keys.clear();
        editor.stale = true;
    }
}

core::Result<void> renameAnimation(ToolsState& state, std::string_view name)
{
    AnimationEditor& editor = state.animationEditor;
    LibraryAnimation* const shown = editor.current();
    if (shown == nullptr || name == editor.animation)
    {
        return {};
    }
    if (name.empty() || editor.data.find(name) != nullptr)
    {
        return core::makeError(core::ErrorCode::AlreadyExists, "another animation is named '{}'", name);
    }
    AnimationLibraryData before = editor.data;
    shown->name = name;
    editor.animation = name;
    if (std::unique_ptr<Command> command = keepAnimations(state, std::move(before), "Rename Animation"))
    {
        state.history.recordApplied(std::move(command));
    }
    return {};
}

std::vector<std::string> animationNames(const ToolsState& state, asset::AssetId library)
{
    std::vector<std::string> names;
    const std::optional<std::filesystem::path> file = fileOf(state, library);
    const core::Result<AnimationLibraryData> data = file ? readLibrary(*file) : core::Result<AnimationLibraryData>(AnimationLibraryData{});
    for (std::size_t index = 0; data && index < data->animations.size(); ++index)
    {
        names.push_back(data->animations[index].name);
    }
    return names;
}

void createAnimationLibrary(ToolsState& state, const Scene& scene)
{
    const Entity entity = playerOf(state, scene);
    if (!entity.isValid() || state.database == nullptr)
    {
        return;
    }
    const asset::Project& project = state.database->project();
    const std::string folder = state.scenePath.empty() ? std::string("res://") : project.resourcePath(state.scenePath.parent_path());
    const AnimationLibraryData data{.animations = {{.name = "animation"}}};
    const std::string selected = state.assetToSelect;
    const core::Result<std::filesystem::path> created =
        writeNewAssetFile(state, folder, {}, scene.name(entity).empty() ? std::string_view("Animations") : std::string_view(scene.name(entity)),
                          asset::animationLibraryExtension, asset::writeAnimationLibraryFile(data));
    // The player stays what the inspector shows.
    state.assetToSelect = selected;
    if (!created)
    {
        DEVEX_LOG_ERROR("Cannot create the animations: {}", created.error());
        return;
    }
    state.animationEditor.awaitedFile = project.resourcePath(*created);
}

std::size_t insertKey(AnimationTrack& track, AnimationKey key)
{
    const auto there = std::ranges::find_if(track.keys, [&](const AnimationKey& other) { return std::abs(other.time - key.time) < sameTime; });
    if (there != track.keys.end())
    {
        key.time = there->time;
        *there = std::move(key);
        return static_cast<std::size_t>(std::distance(track.keys.begin(), there));
    }
    const auto after = std::ranges::upper_bound(track.keys, key.time, {}, &AnimationKey::time);
    return static_cast<std::size_t>(std::distance(track.keys.begin(), track.keys.insert(after, std::move(key))));
}

float snapTime(const LibraryAnimation& animation, float seconds) noexcept
{
    // To the millisecond without a step, which keeps the times of the file short.
    const float step = animation.step > 0.0f ? animation.step : 0.001f;
    return std::max(std::round(std::round(seconds / step) * step * 10000.0f) / 10000.0f, 0.0f);
}

void removeKeys(LibraryAnimation& animation, std::vector<KeyRef> keys)
{
    std::ranges::sort(keys, std::greater{});
    for (const KeyRef& key : keys)
    {
        if (key.track < animation.tracks.size() && key.key < animation.tracks[key.track].keys.size())
        {
            animation.tracks[key.track].keys.erase(animation.tracks[key.track].keys.begin() + static_cast<std::ptrdiff_t>(key.key));
        }
    }
}

std::vector<KeyRef> moveKeys(LibraryAnimation& animation, std::span<const KeyRef> keys, float seconds)
{
    std::vector<std::pair<std::size_t, AnimationKey>> moved;
    float first = std::numeric_limits<float>::max();
    for (const KeyRef& key : keys)
    {
        moved.emplace_back(key.track, animation.tracks[key.track].keys[key.key]);
        first = std::min(first, moved.back().second.time);
    }
    // Together: the first one stops at the start and holds the others.
    const float by = std::max(seconds, -first);
    removeKeys(animation, {keys.begin(), keys.end()});
    for (auto& [track, key] : moved)
    {
        // Back to the millisecond, so that a move and its opposite leave the file as it was.
        key.time = std::round((key.time + by) * 10000.0f) / 10000.0f;
        insertKey(animation.tracks[track], key);
    }
    std::vector<KeyRef> places;
    for (const auto& [track, key] : moved)
    {
        const auto found = std::ranges::find_if(animation.tracks[track].keys, [&](const AnimationKey& other) { return std::abs(other.time - key.time) < sameTime; });
        places.push_back({track, static_cast<std::size_t>(std::distance(animation.tracks[track].keys.begin(), found))});
    }
    std::ranges::sort(places);
    const auto twice = std::ranges::unique(places);
    places.erase(twice.begin(), twice.end());
    return places;
}

std::vector<CopiedKey> copyKeys(const LibraryAnimation& animation, std::span<const KeyRef> keys)
{
    std::vector<CopiedKey> copied;
    float first = std::numeric_limits<float>::max();
    for (const KeyRef& key : keys)
    {
        const AnimationTrack& track = animation.tracks[key.track];
        AnimationTrack about = track;
        about.keys = {track.keys[key.key]};
        first = std::min(first, track.keys[key.key].time);
        copied.push_back({.track = std::move(about)});
    }
    for (CopiedKey& key : copied)
    {
        key.offset = key.track.keys.front().time - first;
    }
    return copied;
}

std::vector<KeyRef> pasteKeys(LibraryAnimation& animation, std::span<const CopiedKey> keys, float seconds)
{
    std::vector<std::pair<std::size_t, float>> pasted;
    for (const CopiedKey& copied : keys)
    {
        const auto found = std::ranges::find_if(animation.tracks, [&](const AnimationTrack& track) {
            return track.kind == copied.track.kind && track.target == copied.track.target && track.field == copied.track.field &&
                   (track.keys.empty() || (track.value == copied.track.value && track.components == copied.track.components));
        });
        const auto index = static_cast<std::size_t>(std::distance(animation.tracks.begin(), found));
        if (found == animation.tracks.end())
        {
            AnimationTrack made = copied.track;
            made.keys.clear();
            animation.tracks.push_back(std::move(made));
        }
        AnimationTrack& track = animation.tracks[index];
        track.value = copied.track.value;
        track.components = copied.track.components;
        AnimationKey key = copied.track.keys.front();
        key.time = std::round((seconds + copied.offset) * 10000.0f) / 10000.0f;
        pasted.emplace_back(index, key.time);
        insertKey(track, std::move(key));
    }
    std::vector<KeyRef> places;
    for (const auto& [track, time] : pasted)
    {
        const auto found = std::ranges::find_if(animation.tracks[track].keys, [&](const AnimationKey& other) { return std::abs(other.time - time) < sameTime; });
        places.push_back({track, static_cast<std::size_t>(std::distance(animation.tracks[track].keys.begin(), found))});
    }
    std::ranges::sort(places);
    const auto twice = std::ranges::unique(places);
    places.erase(twice.begin(), twice.end());
    return places;
}

} // namespace devex::tools::detail
