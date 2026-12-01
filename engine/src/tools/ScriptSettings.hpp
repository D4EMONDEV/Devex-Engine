#pragma once

#include <devex/core/Error.hpp>
#include <devex/core/Export.hpp>
#include <devex/serialization/Text.hpp>

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <span>
#include <vector>

namespace devex::tools::detail {

enum class ScriptEditor : std::uint8_t
{
    Devex,
    System,
    Custom,
};

struct ScriptEditorChoice
{
    ScriptEditor editor = ScriptEditor::Devex;
    std::string executable;
    std::string arguments = "\"{file}\"";

    bool operator==(const ScriptEditorChoice&) const = default;
};

struct LanguageServerSettings
{
    bool enabled = true;
    std::string executable;
    std::string arguments;
    bool operator==(const LanguageServerSettings&) const = default;
};

inline constexpr std::uint32_t maxPlayInstances = 4;

// User preferences, independent of the project. The three entries are C#, C++ and Devex text.
// Where the window of a game Play starts in its own process goes, as Godot's Run > Window Placement.
enum class PlayWindowPlacement : std::uint8_t
{
    // Where the system and the settings of the project put it.
    Default,
    TopLeft,
    Centered,
    CustomPosition,
    // The whole screen the editor is on, framed.
    Maximized,
};

struct ScriptSettings
{
    std::array<ScriptEditorChoice, 3> editors;
    std::array<LanguageServerSettings, 2> languageServers;
    bool automaticCompilation = true;
    bool separateProcess = true;
    // Windows: a terminal beside the editor, which shows the log that the Output panel shows anyway.
    bool showTerminal = false;
    // How many games Play starts, each with its own process and window, and whether they connect to one
    // another by themselves: the first hosts and the others join.
    std::uint32_t playInstances = 1;
    bool connectPlayInstances = true;
    // Devex Script cuts the lines too long for it at its right edge instead of scrolling across.
    bool wrapLines = false;
    // The text editor of Devex, as Godot's Text Editor settings: the spaces a tab is, the number of each line, the
    // blocks that fold, a new line under the first letter of the one above, and the line of the cursor shown.
    std::uint32_t tabSize = 4;
    bool lineNumbers = true;
    bool codeFolding = true;
    bool autoIndent = true;
    bool highlightCurrentLine = true;
    // The window of the game Play starts in its own process, on the screen of the editor; the custom position is from
    // its top left corner, in its coordinates.
    PlayWindowPlacement playPlacement = PlayWindowPlacement::Default;
    std::int32_t playWindowX = 0;
    std::int32_t playWindowY = 0;
    // Play saves the scenes that have a file first, as Godot's Save Before Running.
    bool saveBeforePlay = false;

    // Several games cannot all play inside the editor.
    [[nodiscard]] bool playsSeparately() const noexcept
    {
        return separateProcess || playInstances > 1;
    }

    bool operator==(const ScriptSettings&) const = default;
};

enum class ExternalEditor : std::uint8_t { Unknown, Rider, CLion, VisualStudio, VSCode };

struct InstalledScriptEditor
{
    std::string name;
    std::filesystem::path executable;
};

[[nodiscard]] DEVEX_API ExternalEditor externalEditorKind(const std::filesystem::path& executable);
[[nodiscard]] DEVEX_API bool sameEditorPath(const std::filesystem::path& left, const std::filesystem::path& right);
// Only known installation locations and PATH are inspected; discovery never launches an IDE.
[[nodiscard]] DEVEX_API std::vector<InstalledScriptEditor> detectScriptEditors();
[[nodiscard]] DEVEX_API std::vector<InstalledScriptEditor> findScriptEditors(std::span<const std::filesystem::path> candidates);
[[nodiscard]] DEVEX_API std::filesystem::path scriptProjectFile(const std::filesystem::path& file,
                                                              const std::filesystem::path& project);

[[nodiscard]] DEVEX_API std::optional<std::size_t> scriptEditorCategory(const std::filesystem::path& file);
[[nodiscard]] DEVEX_API const ScriptEditorChoice& scriptEditorFor(const ScriptSettings& settings,
                                                                const std::filesystem::path& file);
[[nodiscard]] DEVEX_API ScriptSettings readScriptSettings(const serialization::TextSection& section);
[[nodiscard]] DEVEX_API serialization::TextSection writeScriptSettings(const ScriptSettings& settings);
// Split the template before substituting paths, so spaces and quotes in a path stay in one argument.
// No shell is involved. Backslashes in Windows paths are preserved.
[[nodiscard]] DEVEX_API core::Result<std::vector<std::string>> scriptEditorCommand(
    const ScriptEditorChoice& editor, const std::filesystem::path& file, const std::filesystem::path& project);

} // namespace devex::tools::detail
