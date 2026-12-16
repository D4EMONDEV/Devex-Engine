#pragma once

// The language of the editor, as Godot's Editor Language: English, which the code is written in, or a translation of its
// texts that Devex carries. The panels show the translation of every text that has one, through their draw lists, and
// measure it as they place it.
#include <devex/asset/Localization.hpp>
#include <devex/core/Export.hpp>

#include <format>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace devex::tools::detail {

struct EditorLanguageInfo
{
    std::string_view code;
    // As it names itself.
    std::string_view name;
};

// The languages the editor speaks, English first.
[[nodiscard]] DEVEX_API std::span<const EditorLanguageInfo> editorLanguages() noexcept;

// The texts of the editor in French, by their English. Those of the tables beside it, one after the other.
[[nodiscard]] DEVEX_API std::span<const std::pair<std::string_view, std::string_view>> frenchEditorTexts();

// Shows the editor in a language: one of editorLanguages, or for "auto" the first of the languages of the system it
// speaks; English otherwise.
DEVEX_API void setEditorLanguage(std::string_view chosen, std::span<const std::string> system);
// The code of the language the editor shows.
[[nodiscard]] DEVEX_API std::string_view editorLanguage();
// The translations the draw lists of the panels show.
[[nodiscard]] DEVEX_API const asset::Localization& editorLocalization();
// A text of the editor as it shows: its translation, or itself.
[[nodiscard]] DEVEX_API std::string_view editorText(std::string_view english);
// A text written in the code is one of the editor, which shows translated; a name comes in a std::string, and stays.
template <typename T>
[[nodiscard]] decltype(auto) editorArgument(const T& value)
{
    if constexpr (std::is_convertible_v<const T&, const char*>)
    {
        return editorText(value);
    }
    else
    {
        return (value);
    }
}
// std::format in the language of the editor, for its arguments too when they are texts of the code. The translation of the
// format holds the same places, in the same order.
template <typename... Args>
[[nodiscard]] std::string editorFormat(std::format_string<Args...> english, Args&&... args)
{
    const auto format = [&](const auto&... shown) { return std::vformat(editorText(english.get()), std::make_format_args(shown...)); };
    return format(editorArgument(args)...);
}

// The keys of a shortcut as the keyboards of the language name them: "Ctrl+Delete" is "Ctrl+Suppr" in French. They are no texts
// of the editor, where Delete is what a button does.
[[nodiscard]] DEVEX_API std::string editorKeys(std::string_view keys);

// A text without capitals or accents: what a filter compares, so that "echelle" finds "Échelle".
[[nodiscard]] DEVEX_API std::string foldedText(std::string_view text);
// What a filter finds a text of the editor by: its words in English, and in the language the editor shows.
[[nodiscard]] DEVEX_API std::string searchTerms(std::string_view english);

} // namespace devex::tools::detail
