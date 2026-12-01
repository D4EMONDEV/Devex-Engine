#pragma once

// The language of the editor, as Godot's Editor Language: English, which the code is written in, or a translation of its
// texts that Devex carries. The panels show the translation of every text that has one, through their draw lists, and
// measure it as they place it.
#include <devex/asset/Localization.hpp>
#include <devex/core/Export.hpp>

#include <span>
#include <string>
#include <string_view>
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

// The texts of the editor in French, by their English.
[[nodiscard]] DEVEX_API std::span<const std::pair<std::string_view, std::string_view>> frenchEditorTexts() noexcept;

// Shows the editor in a language: one of editorLanguages, or for "auto" the first of the languages of the system it
// speaks; English otherwise.
DEVEX_API void setEditorLanguage(std::string_view chosen, std::span<const std::string> system);
// The code of the language the editor shows.
[[nodiscard]] DEVEX_API std::string_view editorLanguage();
// The translations the draw lists of the panels show.
[[nodiscard]] DEVEX_API const asset::Localization& editorLocalization();
// A text of the editor as it shows: its translation, or itself.
[[nodiscard]] DEVEX_API std::string_view editorText(std::string_view english);

} // namespace devex::tools::detail
