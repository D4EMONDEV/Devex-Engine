#pragma once

// The tables of the texts of the editor in French, each by its English. A text missing from them shows in English, as Godot
// shows what its translators have not done yet.
#include <span>
#include <string_view>
#include <utility>

namespace devex::tools::detail {

using EditorText = std::pair<std::string_view, std::string_view>;

// The menus, the windows of settings and the dialogs.
[[nodiscard]] std::span<const EditorText> frenchWindowTexts() noexcept;
// The settings of a project, the fields of the components and what the editor creates.
[[nodiscard]] std::span<const EditorText> frenchComponentTexts() noexcept;
// The panels and the inspectors.
[[nodiscard]] std::span<const EditorText> frenchPanelTexts() noexcept;

} // namespace devex::tools::detail
