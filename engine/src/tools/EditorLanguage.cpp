#include "EditorLanguage.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <vector>

namespace devex::tools::detail {

namespace {

constexpr std::array<EditorLanguageInfo, 2> languages{{{"en", "English"}, {"fr", "Français"}}};

// The translations of the editor, made once: a table of one column per language beside English, its keys the English.
struct Translations
{
    asset::Localization localization;
    std::string language = "en";

    Translations()
    {
        auto table = std::make_shared<asset::TranslationData>();
        table->languages = {"fr"};
        for (const auto& [english, translated] : frenchEditorTexts())
        {
            table->keys.emplace_back(english);
            table->messages.emplace_back(translated);
        }
        const std::array<std::shared_ptr<const asset::TranslationData>, 1> tables{table};
        localization.setTables(tables);
        // English is no column: a text without a message shows as it is written.
        localization.setFallbackLanguage("");
        localization.setLanguage("");
    }
};

[[nodiscard]] Translations& translations()
{
    static Translations made;
    return made;
}

// The base of a language: fr for fr_CA or fr-FR.
[[nodiscard]] std::string_view baseOf(std::string_view code)
{
    return code.substr(0, code.find_first_of("_-"));
}

} // namespace

std::span<const EditorLanguageInfo> editorLanguages() noexcept
{
    return languages;
}

void setEditorLanguage(std::string_view chosen, std::span<const std::string> system)
{
    std::string_view wanted = chosen;
    if (chosen == "auto" || chosen.empty())
    {
        wanted = "en";
        for (const std::string& each : system)
        {
            const auto spoken = std::ranges::find(languages, baseOf(each), &EditorLanguageInfo::code);
            if (spoken != languages.end())
            {
                wanted = spoken->code;
                break;
            }
        }
    }
    if (std::ranges::find(languages, wanted, &EditorLanguageInfo::code) == languages.end())
    {
        wanted = "en";
    }
    Translations& state = translations();
    if (state.language != wanted)
    {
        state.language = std::string(wanted);
        state.localization.setLanguage(wanted == "en" ? std::string_view{} : wanted);
    }
}

std::string_view editorLanguage()
{
    return translations().language;
}

const asset::Localization& editorLocalization()
{
    return translations().localization;
}

std::string_view editorText(std::string_view english)
{
    return translations().language == "en" ? english : translations().localization.translate(english);
}

} // namespace devex::tools::detail
