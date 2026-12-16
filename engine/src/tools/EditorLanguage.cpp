#include "EditorLanguage.hpp"
#include "EditorTranslations.hpp"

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

// The letters of Latin-1 past U+00C0 without their accents, in lower case; a space where there is no such letter.
constexpr std::string_view unaccented = "aaaaaa ceeeeiiii nooooo ouuuuy  aaaaaa ceeeeiiii nooooo ouuuuy y";

} // namespace

std::span<const std::pair<std::string_view, std::string_view>> frenchEditorTexts()
{
    static const std::vector<EditorText> all = [] {
        std::vector<EditorText> made;
        for (const std::span<const EditorText> table : {frenchWindowTexts(), frenchComponentTexts(), frenchPanelTexts()})
        {
            made.insert(made.end(), table.begin(), table.end());
        }
        return made;
    }();
    return all;
}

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

std::string editorKeys(std::string_view keys)
{
    static constexpr auto french = std::to_array<std::pair<std::string_view, std::string_view>>({
        {"Shift", "Maj"},
        {"Delete", "Suppr"},
        {"Del", "Suppr"},
        {"Enter", "Entrée"},
        {"Escape", "Échap"},
        {"Esc", "Échap"},
        {"Space", "Espace"},
        {"Backspace", "Retour arrière"},
        {"Insert", "Inser"},
        {"Home", "Origine"},
        {"End", "Fin"},
        {"Page Up", "Page précédente"},
        {"Page Down", "Page suivante"},
        {"Up", "Haut"},
        {"Down", "Bas"},
        {"Left", "Gauche"},
        {"Right", "Droite"},
        {"Left Shift", "Maj gauche"},
        {"Right Shift", "Maj droite"},
        {"Left Control", "Ctrl gauche"},
        {"Right Control", "Ctrl droite"},
        {"Left Alt", "Alt gauche"},
        {"Right Alt", "Alt Gr"},
        {"Caps Lock", "Verr. Maj"},
        {"Num Lock", "Verr. Num"},
        {"Print Screen", "Impr. écran"},
        {"Keypad Enter", "Entrée du pavé"},
        // As the system names them.
        {"Return", "Entrée"},
        {"Left Ctrl", "Ctrl gauche"},
        {"Right Ctrl", "Ctrl droite"},
        {"AltGr", "Alt Gr"},
        {"CapsLock", "Verr. Maj"},
        {"Numlock", "Verr. Num"},
        {"PrintScreen", "Impr. écran"},
        {"PageUp", "Page précédente"},
        {"PageDown", "Page suivante"},
    });
    if (translations().language != "fr")
    {
        return std::string(keys);
    }
    // One name after the other, between the + of a chord and the commas of two.
    std::string named;
    while (!keys.empty())
    {
        const std::size_t end = keys.find_first_of("+,", 1);
        const std::string_view name = keys.substr(0, end);
        const auto known = std::ranges::find(french, name, &std::pair<std::string_view, std::string_view>::first);
        named += known != french.end() ? known->second : name;
        keys.remove_prefix(name.size());
        const std::size_t next = keys.find_first_not_of("+, ");
        named += keys.substr(0, next);
        keys.remove_prefix(next == std::string_view::npos ? keys.size() : next);
    }
    return named;
}

std::string foldedText(std::string_view text)
{
    std::string folded;
    folded.reserve(text.size());
    for (std::size_t index = 0; index < text.size(); ++index)
    {
        const auto byte = static_cast<unsigned char>(text[index]);
        const unsigned char next = index + 1 < text.size() ? static_cast<unsigned char>(text[index + 1]) : 0;
        if (byte == 0xC3 && next >= 0x80 && unaccented[next - 0x80] != ' ')
        {
            folded += unaccented[next - 0x80];
            ++index;
        }
        else if (byte == 0xC5 && (next == 0x92 || next == 0x93))
        {
            folded += "oe";
            ++index;
        }
        else
        {
            folded += byte >= 'A' && byte <= 'Z' ? static_cast<char>(byte + ('a' - 'A')) : text[index];
        }
    }
    return folded;
}

std::string searchTerms(std::string_view english)
{
    std::string terms = foldedText(english);
    if (const std::string_view shown = editorText(english); shown != english)
    {
        terms += " " + foldedText(shown);
    }
    return terms;
}

} // namespace devex::tools::detail
