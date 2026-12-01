#include "tools/Shortcuts.hpp"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>

using namespace devex::tools::detail;
using devex::platform::Key;

TEST_CASE("Every action of the editor has its own id, a label and keys", "[tools][shortcuts]")
{
    std::set<std::string_view> ids;
    for (const ShortcutInfo& info : shortcutInfos())
    {
        CAPTURE(info.id);
        CHECK(ids.insert(info.id).second);
        CHECK_FALSE(info.label.empty());
        CHECK_FALSE(info.category.empty());
        CHECK_FALSE(info.defaults[0].empty());
    }
    CHECK(ids.size() == shortcutCount);
    CHECK(shortcutInfo(Shortcut::SaveScene).id == "scene/save");
}

TEST_CASE("Chords are written as the menus show them, and read back", "[tools][shortcuts]")
{
    const ShortcutChord saveAs{.modifiers = {.ctrl = true, .shift = true}, .letter = 's'};
    CHECK(chordText(saveAs) == "Ctrl+Shift+S");
    CHECK(parseChord("Ctrl+Shift+S") == saveAs);
    const ShortcutChord play{.key = Key::F5};
    CHECK(chordText(play) == "F5");
    CHECK(parseChord(" F5 ") == play);
    CHECK(parseChord("Alt+Delete") == ShortcutChord{.modifiers = {.alt = true}, .key = Key::Delete});
    CHECK_FALSE(parseChord("Hyper+F5").has_value());
    CHECK_FALSE(parseChord("Ctrl+Nothing").has_value());
    CHECK(chordsText(shortcutInfo(Shortcut::Pause).defaults) == "Ctrl+Shift+P, F7");
    CHECK(chordsText(ShortcutChords{}) == "None");
}

TEST_CASE("The keys the user gives an action are kept, and its own forgotten", "[tools][shortcuts]")
{
    ShortcutSettings settings;
    CHECK(shortcutText(settings, Shortcut::Play) == "F5");
    settings.set(Shortcut::Play, ShortcutChords{ShortcutChord{.key = Key::F6}});
    settings.set(Shortcut::Delete, ShortcutChords{});
    CHECK(shortcutText(settings, Shortcut::Play) == "F6");
    CHECK(shortcutText(settings, Shortcut::Delete).empty());
    CHECK_FALSE(settings.isDefault(Shortcut::Play));

    // Written as the settings of the editor keep them, and read back the same.
    devex::serialization::TextDocument document;
    for (devex::serialization::TextSection& section : writeShortcutSettings(settings))
    {
        document.sections.push_back(std::move(section));
    }
    REQUIRE(document.sections.size() == 2);
    ShortcutSettings read;
    readShortcutSettings(document, read);
    CHECK(read.chords(Shortcut::Play) == settings.chords(Shortcut::Play));
    CHECK(read.chords(Shortcut::Delete) == ShortcutChords{});
    CHECK(read.isDefault(Shortcut::SaveScene));

    // Its own keys again: nothing is kept for it.
    settings.set(Shortcut::Play, shortcutInfo(Shortcut::Play).defaults);
    CHECK(settings.isDefault(Shortcut::Play));
    CHECK(settings.changed.size() == 1);
}
