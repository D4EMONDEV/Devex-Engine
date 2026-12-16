#include "tools/CreationCatalog.hpp"
#include "tools/EditorLanguage.hpp"
#include "tools/Theme.hpp"
#include "tools/ToolsState.hpp"

#include <devex/asset/ProjectSettings.hpp>
#include <devex/asset/SurfaceDetails.hpp>
#include <devex/scene/ComponentRegistry.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace detail = devex::tools::detail;

// The texts without a French one, each once, in the order they come.
class MissingTexts
{
public:
    MissingTexts()
    {
        for (const auto& [english, translated] : detail::frenchEditorTexts())
        {
            m_known.insert(std::string(english));
        }
    }

    void check(std::string_view text)
    {
        // A number or a unit says the same in every language.
        const bool words = std::ranges::any_of(text, [](char each) { return (each >= 'a' && each <= 'z') || (each >= 'A' && each <= 'Z'); });
        if (words && m_known.insert(std::string(text)).second)
        {
            m_list += std::string(text) + "\n";
        }
    }

    [[nodiscard]] const std::string& list() const noexcept
    {
        return m_list;
    }

private:
    std::set<std::string> m_known;
    std::string m_list;
};

// The places of a format: "{} of {:.1f}" has "{}" then "{:.1f}".
[[nodiscard]] std::vector<std::string> placesOf(std::string_view text)
{
    std::vector<std::string> places;
    for (std::size_t open = text.find('{'); open != std::string_view::npos; open = text.find('{', open + 1))
    {
        const std::size_t close = text.find('}', open);
        places.emplace_back(text.substr(open, close == std::string_view::npos ? close : close - open + 1));
    }
    return places;
}

} // namespace

TEST_CASE("A translated text keeps the places of its format", "[tools][language]")
{
    for (const auto& [english, translated] : detail::frenchEditorTexts())
    {
        CAPTURE(english);
        CHECK(placesOf(english) == placesOf(translated));
        // The pieces put together keep the spaces and the lines between them.
        CHECK(english.starts_with(' ') == translated.starts_with(' '));
        CHECK(english.ends_with(' ') == translated.ends_with(' '));
        CHECK(std::ranges::count(english, '\n') == std::ranges::count(translated, '\n'));
    }

    const std::vector<std::string> system;
    detail::setEditorLanguage("fr", system);
    const std::string name = "Speed";
    CHECK(detail::editorFormat("Edit {}.{}", name, std::string("play")) == "Modifier Speed.play");
    // An argument written in the code is a text of the editor; a name stays as it is.
    CHECK(detail::editorFormat("{} of {}", true ? "Binding" : "New binding", std::string("Pause")) == "Touche sur Pause");
    // The keys as a French keyboard names them, where Delete is also the name of a button.
    CHECK(detail::editorText("Delete") == "Supprimer");
    CHECK(detail::editorKeys("Delete") == "Suppr");
    CHECK(detail::editorKeys("Ctrl+Shift+Delete, Alt+F4") == "Ctrl+Maj+Suppr, Alt+F4");
    CHECK(detail::editorKeys("Ctrl++") == "Ctrl++");
    detail::setEditorLanguage("en", system);
    CHECK(detail::editorKeys("Ctrl+Shift+Delete") == "Ctrl+Shift+Delete");
    CHECK(detail::editorFormat("{} of {}", true ? "Binding" : "New binding", name) == "Binding of Speed");
}

TEST_CASE("A filter finds the texts in both languages, without capitals or accents", "[tools][language]")
{
    CHECK(detail::foldedText("\xC3\x89" "CHELLE, \xC5\x93uvre, \xC3\xA7\xC3\xA0 \xC3\x97 2") == "echelle, oeuvre, ca \xC3\x97 2");

    const std::vector<std::string> system;
    detail::setEditorLanguage("fr", system);
    CHECK(detail::searchTerms("Scale").contains("scale"));
    CHECK(detail::searchTerms("Scale").contains("echelle"));
    const std::vector<detail::CreationEntry> catalog = detail::creationCatalog(devex::scene::componentRegistry());
    const auto light = std::ranges::find(catalog, "component:PointLight", &detail::CreationEntry::key);
    REQUIRE(light != catalog.end());
    CHECK(detail::matchScore(*light, "lumiere ponctuelle") > 0);
    CHECK(detail::matchScore(*light, "point light") > 0);
    CHECK(detail::matchScore(*light, "brouillard") == 0);
    detail::setEditorLanguage("en", system);
    CHECK(detail::matchScore(*light, "lumiere") == 0);
}

TEST_CASE("Every setting of a project has its French", "[tools][language]")
{
    MissingTexts missing;
    for (const devex::asset::SettingInfo& setting : devex::asset::projectSettings())
    {
        for (std::string_view rest = setting.path; !rest.empty();)
        {
            const std::size_t slash = rest.find('/');
            missing.check(devex::asset::settingLabel(rest.substr(0, slash)));
            rest = slash == std::string_view::npos ? std::string_view{} : rest.substr(slash + 1);
        }
        missing.check(setting.tooltip);
        for (const std::string_view label : setting.choiceLabels.empty() ? setting.choices : setting.choiceLabels)
        {
            missing.check(label);
        }
        missing.check(setting.zeroText);
    }
    for (const std::string_view feature : devex::asset::settingFeatures())
    {
        missing.check(devex::asset::featureLabel(feature));
    }
    CAPTURE(missing.list());
    CHECK(missing.list().empty());
}

TEST_CASE("Every field of the components of the engine has its French", "[tools][language]")
{
    MissingTexts missing;
    for (const devex::scene::ComponentType& component : devex::scene::componentRegistry().types())
    {
        if (detail::isGameComponent(component.name()))
        {
            continue;
        }
        for (const devex::reflection::FieldInfo& field : component.type->fields)
        {
            if (field.hidden || field.runtime)
            {
                continue;
            }
            missing.check(field.group);
            missing.check(detail::displayName(field.name));
            for (const std::string_view name : field.enumNames)
            {
                missing.check(detail::displayName(name));
            }
        }
    }
    CAPTURE(missing.list());
    CHECK(missing.list().empty());
}

TEST_CASE("Every detail of a surface has its French", "[tools][language]")
{
    MissingTexts missing;
    for (const devex::asset::SurfaceProperty& property : devex::asset::surfaceProperties())
    {
        missing.check(property.group);
        missing.check(property.label);
        missing.check(property.tooltip);
        for (const std::string_view label : property.choiceLabels)
        {
            missing.check(label);
        }
    }
    CAPTURE(missing.list());
    CHECK(missing.list().empty());
}

TEST_CASE("Every entry of the creation window has its French", "[tools][language]")
{
    MissingTexts missing;
    for (int category = 0; category < static_cast<int>(detail::CreationCategory::Count); ++category)
    {
        missing.check(detail::categoryName(static_cast<detail::CreationCategory>(category)));
    }
    for (const detail::CreationEntry& entry : detail::creationCatalog(devex::scene::componentRegistry()))
    {
        if (entry.category != detail::CreationCategory::GameCode)
        {
            missing.check(entry.name);
        }
        missing.check(entry.description);
    }
    CAPTURE(missing.list());
    CHECK(missing.list().empty());
}
