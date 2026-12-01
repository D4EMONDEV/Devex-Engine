#pragma once

// The shortcuts of the editor, which Editor Settings > Shortcuts changes as Godot's does: every action has its keys, those
// the user gave it or else its own, kept in the settings of the editor.
#include "EditorInput.hpp"

#include <devex/core/Export.hpp>

#include <devex/platform/Input.hpp>
#include <devex/serialization/Text.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace devex::tools::detail {

enum class Shortcut : std::uint16_t
{
    PlayOrStop,
    Play,
    Pause,
    Stop,
    NextFrame,
    BuildCode,
    QuitToProjectList,
    Quit,
    Screen2D,
    Screen3D,
    ScreenScript,
    NewScene,
    OpenScene,
    SaveScene,
    SaveSceneAs,
    SaveAllScenes,
    CloseScene,
    NextSceneTab,
    Copy,
    Cut,
    Paste,
    Duplicate,
    SelectAll,
    Rename,
    ToggleVisibility,
    Delete,
    FrameSelection,
    SelectTool,
    MoveTool,
    RotateTool,
    ScaleTool,
    ToggleLocalSpace,
    SaveScript,
    OpenScript,
    CloseScript,
    Find,
    Replace,
    GoToLine,
    ToggleComment,
    FindNext,
};
inline constexpr std::size_t shortcutCount = static_cast<std::size_t>(Shortcut::FindNext) + 1;

// A key and the modifiers held with it, all of them and none other: a letter as the layout prints it, so that Ctrl+Z
// undoes on a French keyboard too, or a place on the keyboard (F5, Delete, Tab).
struct ShortcutChord
{
    KeyModifiers modifiers;
    // Lowercase; 0 for a key.
    char letter = 0;
    platform::Key key = platform::Key::Unknown;

    [[nodiscard]] bool empty() const noexcept
    {
        return letter == 0 && key == platform::Key::Unknown;
    }
    bool operator==(const ShortcutChord&) const = default;
};

// At most two chords an action: Godot gives some actions two as well, as Ctrl+Y and Ctrl+Shift+Z.
using ShortcutChords = std::array<ShortcutChord, 2>;

struct ShortcutInfo
{
    // What the settings keep it by, as "editor/play".
    std::string_view id;
    std::string_view category;
    std::string_view label;
    ShortcutChords defaults;
};

[[nodiscard]] DEVEX_API std::span<const ShortcutInfo> shortcutInfos() noexcept;
[[nodiscard]] DEVEX_API const ShortcutInfo& shortcutInfo(Shortcut shortcut) noexcept;

// The keys the user gave the actions, by their ids; the others keep their own.
struct DEVEX_API ShortcutSettings
{
    std::vector<std::pair<std::string, ShortcutChords>> changed;

    [[nodiscard]] ShortcutChords chords(Shortcut shortcut) const;
    // Forgets what was given when it is the action's own.
    void set(Shortcut shortcut, const ShortcutChords& chords);
    [[nodiscard]] bool isDefault(Shortcut shortcut) const;

    bool operator==(const ShortcutSettings&) const = default;
};

// "Ctrl+Shift+S", "F5", "Delete"; empty for none.
[[nodiscard]] DEVEX_API std::string chordText(const ShortcutChord& chord);
[[nodiscard]] DEVEX_API std::optional<ShortcutChord> parseChord(std::string_view text);
// The chords of an action as the menus and the settings show them: "Ctrl+Shift+P, F7", "None" without any.
[[nodiscard]] DEVEX_API std::string chordsText(const ShortcutChords& chords);
// The first chord of an action, for the menus; empty without one.
[[nodiscard]] DEVEX_API std::string shortcutText(const ShortcutSettings& settings, Shortcut shortcut);

// One [shortcut id=… keys=…] section an action the user changed.
[[nodiscard]] DEVEX_API std::vector<serialization::TextSection> writeShortcutSettings(const ShortcutSettings& settings);
DEVEX_API void readShortcutSettings(const serialization::TextDocument& document, ShortcutSettings& settings);

// Whether a chord was pressed this frame, the repeats of a key held down too when asked.
[[nodiscard]] DEVEX_API bool chordPressed(const EditorInput& input, const ShortcutChord& chord, bool repeat = false);
[[nodiscard]] DEVEX_API bool shortcutPressed(const EditorInput& input, const ShortcutSettings& settings, Shortcut shortcut, bool repeat = false);
// The chord pressed this frame, for Editor Settings while it waits for one: the modifiers alone are not one.
[[nodiscard]] DEVEX_API std::optional<ShortcutChord> pressedChord(const EditorInput& input);

} // namespace devex::tools::detail
