#pragma once

// What the Animation panel edits of an AnimationPlayer, apart from how it draws it: the file of its animations, the pose
// shown in the viewport, and the keys that the gizmos, the 2D screen and the inspector put at the playhead.
//
// The pose is shown over the scene and never belongs to it: each frame puts it in the scene before the panels draw and
// takes it out once the frame is extracted, and what reads the whole scene meanwhile, to save or to copy it, takes it out
// for as long as it reads.
#include <devex/core/Export.hpp>

#include <devex/asset/AnimationLibraryData.hpp>
#include <devex/asset/AssetId.hpp>
#include <devex/core/Error.hpp>
#include <devex/core/Uuid.hpp>
#include <devex/math/Math.hpp>
#include <devex/scene/Scene.hpp>
#include <devex/serialization/Text.hpp>
#include <devex/tools/CommandHistory.hpp>

#include <compare>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace devex::tools::detail {

struct ToolsState;

// A key of the animation the panel shows, by its track and its place in it.
struct KeyRef
{
    std::size_t track = 0;
    std::size_t key = 0;

    auto operator<=>(const KeyRef&) const = default;
};

// A key copied, with what its track was about.
struct CopiedKey
{
    asset::AnimationTrack track;
    // From the first key copied with it.
    float offset = 0.0f;
};

// What a track gives a value: a field, an instance uniform of a shader, or a blend shape of a mesh.
enum class PosedKind : std::uint8_t
{
    Field,
    Uniform,
    Shape,
};

// The value of a field, or of a uniform or a blend shape, which has none while the shader or the file gives its default.
struct FieldContent
{
    serialization::TextValue text;
    std::optional<math::Vec4> named;
};

// A field the pose takes over: what the scene has there, and what the pose shows.
struct PosedField
{
    core::Uuid entity;
    std::string component;
    // The field, or the name of the uniform or of the shape.
    std::string field;
    PosedKind kind = PosedKind::Field;
    FieldContent original;
    FieldContent shown;
};

// The entity and the field each track of the animation is about, found again when the scene or the file changes.
struct TrackTarget
{
    core::Uuid entity;
    bool found = false;
};

struct DEVEX_API AnimationEditor
{
    // The player the panel shows. It stays while entities without one are selected, and, once pinned, whatever is.
    core::Uuid player;
    bool pinned = false;
    // The tab of the scene it is in.
    std::uint64_t document = 0;
    // The closest of the selected entities and its parents with something to animate has an Animator: the panel shows its
    // clips instead. An entity with both is asked by `preferAnimator`.
    bool showsAnimator = false;
    bool preferAnimator = false;
    // Whether the panel was drawn since the last frame: hidden, it shows no pose and records nothing.
    bool panelShown = false;
    // It shows the animations of the player rather than the clips of an Animator.
    bool panelShowsPlayer = false;
    // The panel edits an animation this frame: the inspector can put keys in it.
    bool active = false;

    // The file, as it was last read or written.
    asset::AssetId library;
    std::filesystem::path file;
    std::filesystem::file_time_type fileTime{};
    asset::AnimationLibraryData data;
    std::string error;
    // A file just created, which the player takes once it is imported.
    std::string awaitedFile;

    // The animation shown, and the playhead.
    std::string animation;
    float time = 0.0f;
    bool playing = false;
    // Of an animation that goes back and forth.
    bool forward = true;
    // The viewport shows the pose at the playhead; Stop gives the scene back.
    bool previewing = false;
    // What changes becomes a key even without a track yet.
    bool record = false;

    std::vector<PosedField> posed;
    // The pose is in the scene now.
    bool shown = false;
    // The tracks or the scene changed since the pose was found.
    bool stale = true;
    float posedTime = -1.0f;
    std::uint64_t posedState = 0;
    std::vector<TrackTarget> targets;

    std::vector<KeyRef> keys;
    std::vector<CopiedKey> copied;

    [[nodiscard]] const asset::LibraryAnimation* current() const noexcept;
    [[nodiscard]] asset::LibraryAnimation* current() noexcept;
};

// Once per frame, before the panels: chooses the player, reads its file, moves the playhead and puts the pose in the scene.
DEVEX_API void updateAnimationEditor(ToolsState& state, scene::Scene& scene, float delta);
// Takes the pose out of the scene, which is as it is saved again; keeps what it shows for showAnimationPose.
DEVEX_API void hideAnimationPose(ToolsState& state, scene::Scene& scene);
DEVEX_API void showAnimationPose(ToolsState& state, scene::Scene& scene);
// Ends the preview: the playhead no longer poses the scene, and nothing is recorded.
DEVEX_API void stopAnimationPreview(ToolsState& state, scene::Scene& scene);

// Takes the pose out of the scene for as long as it lives, for what reads or changes the scene itself.
class DEVEX_API PosePause
{
public:
    PosePause(ToolsState& state, scene::Scene& scene);
    ~PosePause();

    PosePause(const PosePause&) = delete;
    PosePause& operator=(const PosePause&) = delete;

private:
    ToolsState& m_state;
    scene::Scene& m_scene;
    bool m_shown;
};

// Records a change already made to the scene, as CommandHistory::recordApplied. While the panel shows a pose, the fields it
// animates take a key at the playhead instead, and, while it records, every field that can be animated.
DEVEX_API void recordEdit(ToolsState& state, scene::Scene& scene, std::unique_ptr<Command> command);
// Applies a command and records it the same way. Tracks follow the entities the command renames or moves.
[[nodiscard]] DEVEX_API core::Result<void> executeEdit(ToolsState& state, scene::Scene& scene, std::unique_ptr<Command> command);
// Undo and redo, on the scene itself.
[[nodiscard]] DEVEX_API core::Result<void> undoEdit(ToolsState& state, scene::Scene& scene);
[[nodiscard]] DEVEX_API core::Result<void> redoEdit(ToolsState& state, scene::Scene& scene);

// Whether the panel edits an animation now, and the inspector can put keys in it.
[[nodiscard]] DEVEX_API bool canKey(const ToolsState& state) noexcept;
enum class KeyMark : std::uint8_t
{
    // The animation has no track for the field.
    None,
    // It has one, without a key at the playhead.
    Tracked,
    Keyed,
};
[[nodiscard]] DEVEX_API KeyMark keyMarkOf(const ToolsState& state, core::Uuid entity, std::string_view field) noexcept;
// Puts the value a field has now in a key at the playhead, with a track when it has none; a key already there with that
// value goes away. `field` is "Component.field".
[[nodiscard]] DEVEX_API core::Result<void> toggleFieldKey(ToolsState& state, scene::Scene& scene, scene::Entity entity, std::string_view field);

// Changes the animation shown as one undoable step, whose file is written at once. Nothing happens when the change leaves
// it as it was.
DEVEX_API void changeAnimation(ToolsState& state, std::string description, const std::function<void(asset::LibraryAnimation&)>& change);
// Records a change the panel already made to the animation, from what it was before: the drag of a key.
DEVEX_API void finishAnimationChange(ToolsState& state, std::string description, asset::LibraryAnimation before);
// Adds an animation, empty or a copy, shows it, and gives it a name no other has.
DEVEX_API void addAnimation(ToolsState& state, std::string_view name, const asset::LibraryAnimation* copied = nullptr);
DEVEX_API void removeAnimation(ToolsState& state);
// Fails when another animation has the name.
[[nodiscard]] DEVEX_API core::Result<void> renameAnimation(ToolsState& state, std::string_view name);
// The names of the animations of a file, for the keys that play them.
[[nodiscard]] DEVEX_API std::vector<std::string> animationNames(const ToolsState& state, asset::AssetId library);
// Writes a new file of animations next to the scene and gives it to the player.
DEVEX_API void createAnimationLibrary(ToolsState& state, const scene::Scene& scene);

// Inserts a key in the order of its track, in place of one already there; returns its place.
DEVEX_API std::size_t insertKey(asset::AnimationTrack& track, asset::AnimationKey key);
// To the closest step of the animation.
[[nodiscard]] DEVEX_API float snapTime(const asset::LibraryAnimation& animation, float seconds) noexcept;
DEVEX_API void removeKeys(asset::LibraryAnimation& animation, std::vector<KeyRef> keys);
// Moves keys by some seconds, not before the start, and returns where they went. Keys of their tracks already where one of
// them lands give way.
[[nodiscard]] DEVEX_API std::vector<KeyRef> moveKeys(asset::LibraryAnimation& animation, std::span<const KeyRef> keys, float seconds);
[[nodiscard]] DEVEX_API std::vector<CopiedKey> copyKeys(const asset::LibraryAnimation& animation, std::span<const KeyRef> keys);
// Puts copied keys at a time, in the tracks they came from, made again when the animation has none.
[[nodiscard]] DEVEX_API std::vector<KeyRef> pasteKeys(asset::LibraryAnimation& animation, std::span<const CopiedKey> keys, float seconds);

} // namespace devex::tools::detail
