#include "tools/EditorLanguage.hpp"
#include "tools/Theme.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <string_view>
#include <vector>

using devex::tools::detail::ThemePreset;
using devex::tools::detail::ThemeSettings;

namespace {

[[nodiscard]] float brightness(devex::math::Vec4 color)
{
    return (color.x + color.y + color.z) / 3.0f;
}

} // namespace

TEST_CASE("Theme settings are written and read back", "[tools][theme]")
{
    ThemeSettings settings;
    settings.applyPreset(ThemePreset::BlueGray);
    settings.accentColor = {1.0f, 0.5f, 0.0f};
    settings.interfaceScale = 1.25f;
    settings.fontSize = 16.0f;
    // The editor rests unless asked to draw every frame.
    CHECK_FALSE(settings.updateContinuously);
    settings.updateContinuously = true;

    const devex::serialization::TextSection section = devex::tools::detail::writeThemeSettings(settings);
    CHECK(section.type == "theme");
    const ThemeSettings read = devex::tools::detail::readThemeSettings(section);
    CHECK(read.preset == ThemePreset::BlueGray);
    CHECK(read.baseColor.r == Catch::Approx(settings.baseColor.r).margin(1.0 / 255.0));
    CHECK(read.accentColor.g == Catch::Approx(0.5f).margin(1.0 / 255.0));
    CHECK(read.interfaceScale == 1.25f);
    CHECK(read.fontSize == 16.0f);
    CHECK(read.updateContinuously);
}

TEST_CASE("Invalid theme settings fall back to usable values", "[tools][theme]")
{
    const auto document = devex::serialization::parseText(
        R"([theme preset="neon" base_color="#12" accent_color="#zzzzzz" contrast=9 interface_scale=40 font_size=2])");
    REQUIRE(document.has_value());
    const ThemeSettings settings = devex::tools::detail::readThemeSettings(document->sections.front());
    const ThemeSettings defaults;
    CHECK(settings.preset == ThemePreset::Godot4);
    CHECK(settings.baseColor == defaults.baseColor);
    CHECK(settings.accentColor == defaults.accentColor);
    CHECK(settings.contrast == 1.0f);
    CHECK(settings.interfaceScale == 3.0f);
    CHECK(settings.fontSize == 8.0f);
    CHECK_FALSE(settings.updateContinuously);
}

TEST_CASE("The interface follows the display unless its scale is set", "[tools][theme]")
{
    ThemeSettings settings;
    CHECK(devex::tools::detail::effectiveInterfaceScale(settings, 1.5f) == 1.5f);
    settings.interfaceScale = 1.25f;
    CHECK(devex::tools::detail::effectiveInterfaceScale(settings, 1.5f) == 1.25f);
    settings.interfaceScale = 0.0f;
    CHECK(devex::tools::detail::effectiveInterfaceScale(settings, 0.0f) == 0.5f);
}

TEST_CASE("Theme colors derive from the base, accent and contrast", "[tools][theme]")
{
    for (const ThemePreset preset : devex::tools::detail::themePresets)
    {
        ThemeSettings settings;
        settings.applyPreset(preset);
        const devex::tools::detail::ThemeColors colors = devex::tools::detail::deriveThemeColors(settings);
        CAPTURE(devex::tools::detail::toString(preset));
        CHECK(colors.dark == (preset != ThemePreset::Light));
        // Text stands out from the panels in every preset.
        CHECK(std::abs(brightness(colors.text) - brightness(colors.panel)) > 0.5f);
        // Fields differ from the panels they sit on.
        CHECK(brightness(colors.field) != brightness(colors.panel));
        CHECK(devex::tools::detail::parseThemePreset(devex::tools::detail::toString(preset)) == preset);
    }

    ThemeSettings gray;
    const devex::tools::detail::ThemeColors grayColors = devex::tools::detail::deriveThemeColors(gray);
    CHECK(brightness(grayColors.outer) < brightness(grayColors.panel));
    gray.contrast = 0.0f;
    const devex::tools::detail::ThemeColors flat = devex::tools::detail::deriveThemeColors(gray);
    CHECK(brightness(flat.outer) == Catch::Approx(brightness(flat.panel)));
}

TEST_CASE("Font sizes in points become line heights", "[tools][theme]")
{
    CHECK(devex::tools::detail::regularFontPixels(14.0f) == 17.0f);
    CHECK(devex::tools::detail::monoFontPixels(13.0f) == 17.0f);
}

TEST_CASE("Modern is the default palette and existing palette choices survive loading",
          "[tools][theme]")
{
    const ThemeSettings defaults;
    CHECK(defaults.preset == ThemePreset::Godot4);
    CHECK(defaults.baseColor.r == Catch::Approx(0.161f));
    CHECK(defaults.accentColor.b == 1.0f);
    CHECK(defaults.contrast == Catch::Approx(0.3f));
    for (const ThemePreset preset : devex::tools::detail::themePresets)
    {
        ThemeSettings original;
        original.applyPreset(preset);
        original.fontSize = 18.0f;
        const auto restored = devex::tools::detail::readThemeSettings(
            devex::tools::detail::writeThemeSettings(original));
        CAPTURE(devex::tools::detail::toString(preset));
        CHECK(restored.preset == preset);
        CHECK(restored.baseColor.r == Catch::Approx(original.baseColor.r).margin(1.0 / 255.0));
        CHECK(restored.contrast == original.contrast);
        CHECK(restored.fontSize == original.fontSize);
    }
}

TEST_CASE("The editor speaks the language chosen, or that of the system", "[tools][theme][language]")
{
    ThemeSettings settings;
    CHECK(settings.editorLanguage == "auto");
    settings.editorLanguage = "fr";
    CHECK(devex::tools::detail::readThemeSettings(devex::tools::detail::writeThemeSettings(settings)).editorLanguage == "fr");

    // Every English text has one French text.
    std::set<std::string_view> english;
    for (const auto& [key, translated] : devex::tools::detail::frenchEditorTexts())
    {
        CAPTURE(key);
        CHECK(english.insert(key).second);
        CHECK_FALSE(translated.empty());
    }

    const std::vector<std::string> frenchSystem{"fr_FR", "en_US"};
    devex::tools::detail::setEditorLanguage("auto", frenchSystem);
    CHECK(devex::tools::detail::editorLanguage() == "fr");
    CHECK(devex::tools::detail::editorText("Save Scene") == "Enregistrer la scène");
    // What has no translation shows as it is written: the name of an entity, a path.
    CHECK(devex::tools::detail::editorText("res://assets/player.png") == "res://assets/player.png");
    CHECK(devex::tools::detail::editorLocalization().translate("Inspector") == "Inspecteur");

    devex::tools::detail::setEditorLanguage("en", frenchSystem);
    CHECK(devex::tools::detail::editorText("Save Scene") == "Save Scene");
    const std::vector<std::string> germanSystem{"de_DE"};
    devex::tools::detail::setEditorLanguage("auto", germanSystem);
    CHECK(devex::tools::detail::editorLanguage() == "en");
}
