#include "Shortcuts.hpp"

#include <devex/platform/InputSource.hpp>

#include <algorithm>
#include <cctype>

namespace devex::tools::detail {

namespace {

using platform::Key;

[[nodiscard]] constexpr ShortcutChord letter(char value, KeyModifiers modifiers = {})
{
    return ShortcutChord{.modifiers = modifiers, .letter = value};
}

[[nodiscard]] constexpr ShortcutChord key(Key value, KeyModifiers modifiers = {})
{
    return ShortcutChord{.modifiers = modifiers, .key = value};
}

constexpr KeyModifiers ctrl{.ctrl = true};
constexpr KeyModifiers ctrlShift{.ctrl = true, .shift = true};
constexpr KeyModifiers ctrlAlt{.ctrl = true, .alt = true};

// In the order of Shortcut, by the categories of Godot's list.
constexpr std::array<ShortcutInfo, shortcutCount> infos{{
    {"editor/play_or_stop", "Editor", "Play or Stop", {letter('p', ctrl)}},
    {"editor/play", "Editor", "Play", {key(Key::F5)}},
    {"editor/pause", "Editor", "Pause", {letter('p', ctrlShift), key(Key::F7)}},
    {"editor/stop", "Editor", "Stop", {key(Key::F8)}},
    {"editor/next_frame", "Editor", "Next Frame", {letter('p', ctrlAlt), key(Key::F9)}},
    {"editor/build_code", "Editor", "Build Game Code", {letter('b', ctrl)}},
    {"editor/quit_to_project_list", "Editor", "Quit to Project List", {letter('q', ctrlShift)}},
    {"editor/quit", "Editor", "Quit", {letter('q', ctrl)}},
    {"editor/screen_2d", "Editor", "2D Screen", {key(Key::F1, ctrl)}},
    {"editor/screen_3d", "Editor", "3D Screen", {key(Key::F2, ctrl)}},
    {"editor/screen_script", "Editor", "Script Screen", {key(Key::F3, ctrl)}},
    {"scene/new", "Scene", "New Scene", {letter('n', ctrl)}},
    {"scene/open", "Scene", "Open Scene", {letter('o', ctrl)}},
    {"scene/save", "Scene", "Save Scene", {letter('s', ctrl)}},
    {"scene/save_as", "Scene", "Save Scene As", {letter('s', ctrlShift)}},
    {"scene/save_all", "Scene", "Save All Scenes", {letter('s', ctrlAlt)}},
    {"scene/close", "Scene", "Close Scene", {letter('w', ctrl)}},
    {"scene/next_tab", "Scene", "Next Scene Tab", {key(Key::Tab, ctrl)}},
    {"scene_tree/copy", "Scene Tree", "Copy", {letter('c', ctrl)}},
    {"scene_tree/cut", "Scene Tree", "Cut", {letter('x', ctrl)}},
    {"scene_tree/paste", "Scene Tree", "Paste", {letter('v', ctrl)}},
    {"scene_tree/duplicate", "Scene Tree", "Duplicate", {letter('d', ctrl)}},
    {"scene_tree/select_all", "Scene Tree", "Select All", {letter('a', ctrl)}},
    {"scene_tree/rename", "Scene Tree", "Rename", {key(Key::F2)}},
    {"scene_tree/toggle_visibility", "Scene Tree", "Show or Hide", {letter('h')}},
    {"scene_tree/delete", "Scene Tree", "Delete", {key(Key::Delete)}},
    {"viewport/frame_selection", "Viewport", "Frame Selection", {letter('f')}},
    {"viewport/select_tool", "Viewport", "Select Tool", {letter('q')}},
    {"viewport/move_tool", "Viewport", "Move Tool", {letter('w')}},
    {"viewport/rotate_tool", "Viewport", "Rotate Tool", {letter('e')}},
    {"viewport/scale_tool", "Viewport", "Scale Tool", {letter('r')}},
    {"viewport/toggle_local_space", "Viewport", "Local or World Space", {letter('x')}},
    {"script_editor/save", "Script Editor", "Save", {letter('s', ctrl)}},
    {"script_editor/open", "Script Editor", "Open", {letter('o', ctrl)}},
    {"script_editor/close", "Script Editor", "Close", {letter('w', ctrl)}},
    {"script_editor/find", "Script Editor", "Find", {letter('f', ctrl)}},
    {"script_editor/replace", "Script Editor", "Replace", {letter('h', ctrl)}},
    {"script_editor/go_to_line", "Script Editor", "Go to Line", {letter('g', ctrl)}},
    {"script_editor/toggle_comment", "Script Editor", "Toggle Comment", {letter('k', ctrl), key(Key::Slash, ctrl)}},
    {"script_editor/find_next", "Script Editor", "Find Next", {key(Key::F3)}},
}};

[[nodiscard]] bool isLetterKey(Key value) noexcept
{
    return value >= Key::A && value <= Key::Z;
}

[[nodiscard]] bool isModifierKey(Key value) noexcept
{
    return value == Key::LeftControl || value == Key::RightControl || value == Key::LeftShift || value == Key::RightShift ||
           value == Key::LeftAlt || value == Key::RightAlt || value == Key::LeftSuper || value == Key::RightSuper;
}

[[nodiscard]] std::string_view trimmed(std::string_view text)
{
    while (!text.empty() && text.front() == ' ')
    {
        text.remove_prefix(1);
    }
    while (!text.empty() && text.back() == ' ')
    {
        text.remove_suffix(1);
    }
    return text;
}

} // namespace

std::span<const ShortcutInfo> shortcutInfos() noexcept
{
    return infos;
}

const ShortcutInfo& shortcutInfo(Shortcut shortcut) noexcept
{
    const auto index = static_cast<std::size_t>(shortcut);
    return infos[index < infos.size() ? index : 0];
}

ShortcutChords ShortcutSettings::chords(Shortcut shortcut) const
{
    const ShortcutInfo& info = shortcutInfo(shortcut);
    const auto found = std::ranges::find(changed, info.id, [](const auto& entry) { return std::string_view(entry.first); });
    return found != changed.end() ? found->second : info.defaults;
}

void ShortcutSettings::set(Shortcut shortcut, const ShortcutChords& chords)
{
    const ShortcutInfo& info = shortcutInfo(shortcut);
    std::erase_if(changed, [&](const auto& entry) { return entry.first == info.id; });
    if (chords != info.defaults)
    {
        changed.emplace_back(std::string(info.id), chords);
    }
}

bool ShortcutSettings::isDefault(Shortcut shortcut) const
{
    return chords(shortcut) == shortcutInfo(shortcut).defaults;
}

std::string chordText(const ShortcutChord& chord)
{
    if (chord.empty())
    {
        return {};
    }
    std::string text;
    text += chord.modifiers.ctrl ? "Ctrl+" : "";
    text += chord.modifiers.shift ? "Shift+" : "";
    text += chord.modifiers.alt ? "Alt+" : "";
    if (chord.letter != 0)
    {
        text += static_cast<char>(std::toupper(static_cast<unsigned char>(chord.letter)));
    }
    else
    {
        // The name of the key without its device: "key:F5" is F5.
        const std::string named = platform::toString(platform::keySource(chord.key));
        text += named.starts_with("key:") ? named.substr(4) : named;
    }
    return text;
}

std::optional<ShortcutChord> parseChord(std::string_view text)
{
    ShortcutChord chord;
    text = trimmed(text);
    while (true)
    {
        const std::size_t plus = text.find('+');
        // A + alone at the end would be the key itself, which no chord of the editor uses.
        if (plus == std::string_view::npos)
        {
            break;
        }
        const std::string_view modifier = trimmed(text.substr(0, plus));
        if (modifier == "Ctrl")
        {
            chord.modifiers.ctrl = true;
        }
        else if (modifier == "Shift")
        {
            chord.modifiers.shift = true;
        }
        else if (modifier == "Alt")
        {
            chord.modifiers.alt = true;
        }
        else
        {
            return std::nullopt;
        }
        text = trimmed(text.substr(plus + 1));
    }
    if (text.size() == 1 && std::isalpha(static_cast<unsigned char>(text.front())))
    {
        chord.letter = static_cast<char>(std::tolower(static_cast<unsigned char>(text.front())));
        return chord;
    }
    const std::optional<platform::InputSource> source = platform::parseInputSource(std::string("key:") + std::string(text));
    if (!source || source->device != platform::InputDevice::Key)
    {
        return std::nullopt;
    }
    chord.key = static_cast<Key>(source->code);
    return chord;
}

std::string chordsText(const ShortcutChords& chords)
{
    std::string text;
    for (const ShortcutChord& chord : chords)
    {
        if (!chord.empty())
        {
            text += text.empty() ? "" : ", ";
            text += chordText(chord);
        }
    }
    return text.empty() ? std::string("None") : text;
}

std::string shortcutText(const ShortcutSettings& settings, Shortcut shortcut)
{
    for (const ShortcutChord& chord : settings.chords(shortcut))
    {
        if (!chord.empty())
        {
            return chordText(chord);
        }
    }
    return {};
}

std::vector<serialization::TextSection> writeShortcutSettings(const ShortcutSettings& settings)
{
    std::vector<serialization::TextSection> sections;
    for (const ShortcutInfo& info : infos)
    {
        const auto found = std::ranges::find(settings.changed, info.id, [](const auto& entry) { return std::string_view(entry.first); });
        if (found == settings.changed.end())
        {
            continue;
        }
        std::string keys;
        for (const ShortcutChord& chord : found->second)
        {
            if (!chord.empty())
            {
                keys += keys.empty() ? "" : ", ";
                keys += chordText(chord);
            }
        }
        serialization::TextSection& section = sections.emplace_back();
        section.type = "shortcut";
        section.attributes.push_back({"id", serialization::TextValue(std::string(info.id))});
        section.attributes.push_back({"keys", serialization::TextValue(std::move(keys))});
    }
    return sections;
}

void readShortcutSettings(const serialization::TextDocument& document, ShortcutSettings& settings)
{
    settings.changed.clear();
    for (const serialization::TextSection& section : document.sections)
    {
        if (section.type != "shortcut")
        {
            continue;
        }
        const serialization::TextValue* const idValue = section.findAttribute("id");
        const serialization::TextValue* const keysValue = section.findAttribute("keys");
        const std::string* const id = idValue != nullptr ? serialization::asString(*idValue) : nullptr;
        const std::string* const keys = keysValue != nullptr ? serialization::asString(*keysValue) : nullptr;
        const auto known = id != nullptr ? std::ranges::find(infos, std::string_view(*id), &ShortcutInfo::id) : infos.end();
        if (known == infos.end() || keys == nullptr)
        {
            continue;
        }
        ShortcutChords chords{};
        std::size_t count = 0;
        std::string_view rest = *keys;
        while (!trimmed(rest).empty() && count < chords.size())
        {
            const std::size_t comma = rest.find(',');
            if (const std::optional<ShortcutChord> chord = parseChord(rest.substr(0, comma)))
            {
                chords[count++] = *chord;
            }
            rest = comma == std::string_view::npos ? std::string_view{} : rest.substr(comma + 1);
        }
        settings.set(static_cast<Shortcut>(known - infos.begin()), chords);
    }
}

bool chordPressed(const EditorInput& input, const ShortcutChord& chord, bool repeat)
{
    if (chord.empty())
    {
        return false;
    }
    return chord.letter != 0 ? input.chord(chord.modifiers, chord.letter, repeat) : input.chord(chord.modifiers, chord.key, repeat);
}

bool shortcutPressed(const EditorInput& input, const ShortcutSettings& settings, Shortcut shortcut, bool repeat)
{
    return std::ranges::any_of(settings.chords(shortcut), [&](const ShortcutChord& chord) { return chordPressed(input, chord, repeat); });
}

std::optional<ShortcutChord> pressedChord(const EditorInput& input)
{
    for (char value = 'a'; value <= 'z'; ++value)
    {
        if (input.letterPressed(value))
        {
            return ShortcutChord{.modifiers = input.modifiers(), .letter = value};
        }
    }
    for (const platform::InputSource& source : platform::inputSources(platform::InputDevice::Key))
    {
        const auto pressedKey = static_cast<Key>(source.code);
        if (!isLetterKey(pressedKey) && !isModifierKey(pressedKey) && input.pressed(pressedKey, false))
        {
            return ShortcutChord{.modifiers = input.modifiers(), .key = pressedKey};
        }
    }
    return std::nullopt;
}

} // namespace devex::tools::detail
