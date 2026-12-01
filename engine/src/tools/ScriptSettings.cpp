#include "ScriptSettings.hpp"

#include <devex/core/Path.hpp>

#include <algorithm>
#include <cctype>
#include <string_view>

namespace devex::tools::detail {
namespace {

constexpr std::array<std::string_view, 3> categoryKeys{"csharp", "cpp", "devex"};
constexpr std::array<std::string_view, 3> editorKeys{"devex", "system", "custom"};

std::string stringOr(const serialization::TextSection& section, std::string_view key, std::string fallback)
{
    const auto* value = section.findAttribute(key);
    const auto* text = value != nullptr ? serialization::asString(*value) : nullptr;
    return text != nullptr ? *text : std::move(fallback);
}

} // namespace

std::optional<std::size_t> scriptEditorCategory(const std::filesystem::path& file)
{
    std::string extension = core::toUtf8(file.extension());
    std::ranges::transform(extension, extension.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (extension == ".cs" || extension == ".csproj" || extension == ".sln" || extension == ".slnx")
    {
        return 0;
    }
    if (extension == ".cpp" || extension == ".c" || extension == ".cc" || extension == ".cxx" ||
        extension == ".h" || extension == ".hpp" || extension == ".hh" || extension == ".hxx" ||
        extension == ".inl" || extension == ".cmake" || file.filename() == "CMakeLists.txt")
    {
        return 1;
    }
    return extension.starts_with(".dvx") ? std::optional<std::size_t>(2) : std::nullopt;
}

const ScriptEditorChoice& scriptEditorFor(const ScriptSettings& settings, const std::filesystem::path& file)
{
    static const ScriptEditorChoice fallback;
    const auto category = scriptEditorCategory(file);
    return category ? settings.editors[*category] : fallback;
}

ScriptSettings readScriptSettings(const serialization::TextSection& section)
{
    ScriptSettings settings;
    for (std::size_t i = 0; i < settings.editors.size(); ++i)
    {
        const std::string prefix(categoryKeys[i]);
        auto& choice = settings.editors[i];
        const std::string editor = stringOr(section, prefix + "_editor", "devex");
        const auto found = std::ranges::find(editorKeys, editor);
        if (found != editorKeys.end())
        {
            choice.editor = static_cast<ScriptEditor>(found - editorKeys.begin());
        }
        choice.executable = stringOr(section, prefix + "_executable", {});
        choice.arguments = stringOr(section, prefix + "_arguments", choice.arguments);
        if (i < settings.languageServers.size())
        {
            auto& server = settings.languageServers[i];
            server.executable = stringOr(section, prefix + "_lsp_executable", {});
            server.arguments = stringOr(section, prefix + "_lsp_arguments", {});
            if (const auto* enabled = section.findAttribute(prefix + "_lsp_enabled"))
                server.enabled = serialization::asBool(*enabled).value_or(true);
        }
    }
    if (const auto* value = section.findAttribute("automatic_compilation"))
    {
        settings.automaticCompilation = serialization::asBool(*value).value_or(true);
    }
    if (const auto* value = section.findAttribute("separate_process"))
        settings.separateProcess = serialization::asBool(*value).value_or(true);
    if (const auto* value = section.findAttribute("show_terminal"))
        settings.showTerminal = serialization::asBool(*value).value_or(false);
    if (const auto* value = section.findAttribute("play_instances"))
        settings.playInstances = static_cast<std::uint32_t>(std::clamp<std::int64_t>(serialization::asInteger(*value).value_or(1), 1, maxPlayInstances));
    if (const auto* value = section.findAttribute("connect_play_instances"))
        settings.connectPlayInstances = serialization::asBool(*value).value_or(true);
    if (const auto* value = section.findAttribute("wrap_lines"))
        settings.wrapLines = serialization::asBool(*value).value_or(false);
    const auto flag = [&](std::string_view key, bool& value) {
        if (const auto* found = section.findAttribute(key))
            value = serialization::asBool(*found).value_or(value);
    };
    if (const auto* value = section.findAttribute("tab_size"))
        settings.tabSize = static_cast<std::uint32_t>(std::clamp<std::int64_t>(serialization::asInteger(*value).value_or(4), 1, 16));
    flag("line_numbers", settings.lineNumbers);
    flag("code_folding", settings.codeFolding);
    flag("auto_indent", settings.autoIndent);
    flag("highlight_current_line", settings.highlightCurrentLine);
    if (const auto* value = section.findAttribute("play_placement"))
        settings.playPlacement = static_cast<PlayWindowPlacement>(
            std::clamp<std::int64_t>(serialization::asInteger(*value).value_or(0), 0, static_cast<std::int64_t>(PlayWindowPlacement::Maximized)));
    if (const auto* value = section.findAttribute("play_window_x"))
        settings.playWindowX = static_cast<std::int32_t>(std::clamp<std::int64_t>(serialization::asInteger(*value).value_or(0), -100000, 100000));
    if (const auto* value = section.findAttribute("play_window_y"))
        settings.playWindowY = static_cast<std::int32_t>(std::clamp<std::int64_t>(serialization::asInteger(*value).value_or(0), -100000, 100000));
    flag("save_before_play", settings.saveBeforePlay);
    return settings;
}

serialization::TextSection writeScriptSettings(const ScriptSettings& settings)
{
    serialization::TextSection section;
    section.type = "scripts";
    for (std::size_t i = 0; i < settings.editors.size(); ++i)
    {
        const std::string prefix(categoryKeys[i]);
        const auto& choice = settings.editors[i];
        section.attributes.push_back({prefix + "_editor", std::string(editorKeys[static_cast<std::size_t>(choice.editor)])});
        section.attributes.push_back({prefix + "_executable", choice.executable});
        section.attributes.push_back({prefix + "_arguments", choice.arguments});
        if (i < settings.languageServers.size())
        {
            const auto& server = settings.languageServers[i];
            section.attributes.push_back({prefix + "_lsp_executable", server.executable});
            section.attributes.push_back({prefix + "_lsp_arguments", server.arguments});
            section.attributes.push_back({prefix + "_lsp_enabled", server.enabled});
        }
    }
    section.attributes.push_back({"automatic_compilation", settings.automaticCompilation});
    section.attributes.push_back({"separate_process", settings.separateProcess});
    section.attributes.push_back({"show_terminal", settings.showTerminal});
    section.attributes.push_back({"play_instances", std::int64_t{settings.playInstances}});
    section.attributes.push_back({"connect_play_instances", settings.connectPlayInstances});
    section.attributes.push_back({"wrap_lines", settings.wrapLines});
    section.attributes.push_back({"tab_size", std::int64_t{settings.tabSize}});
    section.attributes.push_back({"line_numbers", settings.lineNumbers});
    section.attributes.push_back({"code_folding", settings.codeFolding});
    section.attributes.push_back({"auto_indent", settings.autoIndent});
    section.attributes.push_back({"highlight_current_line", settings.highlightCurrentLine});
    section.attributes.push_back({"play_placement", static_cast<std::int64_t>(settings.playPlacement)});
    section.attributes.push_back({"play_window_x", std::int64_t{settings.playWindowX}});
    section.attributes.push_back({"play_window_y", std::int64_t{settings.playWindowY}});
    section.attributes.push_back({"save_before_play", settings.saveBeforePlay});
    return section;
}

core::Result<std::vector<std::string>> scriptEditorCommand(const ScriptEditorChoice& editor,
    const std::filesystem::path& file, const std::filesystem::path& project)
{
    if (editor.executable.empty())
    {
        return core::makeError(core::ErrorCode::InvalidArgument, "Choose an executable in Editor Settings > Script Editors");
    }
    const auto projectFile = scriptProjectFile(file, project);
    const auto projectDirectory = projectFile.empty() ? project : projectFile.parent_path();
    const ExternalEditor kind = externalEditorKind(core::pathFromUtf8(editor.executable));
    // Existing settings used "{file}" for Rider and CLion too. Upgrade that default automatically;
    // explicitly customized templates still have full control over their arguments.
    if (editor.arguments.empty() || editor.arguments == "\"{file}\"" || editor.arguments == "{file}")
    {
        std::vector<std::string> command{editor.executable};
        if (kind == ExternalEditor::Rider || kind == ExternalEditor::CLion)
        {
            if (!projectFile.empty())
            {
                command.push_back(core::toUtf8(kind == ExternalEditor::Rider ? projectFile : projectDirectory));
                if (sameEditorPath(file, projectFile)) { return command; }
            }
            command.insert(command.end(), {"--line", "1", core::toUtf8(file)});
            return command;
        }
        if (kind == ExternalEditor::VSCode)
        {
            command.insert(command.end(), {core::toUtf8(projectDirectory), "--goto", core::toUtf8(file) + ":1"});
            return command;
        }
        if (kind == ExternalEditor::VisualStudio && !projectFile.empty())
        {
            command.push_back(core::toUtf8(scriptEditorCategory(file) == 0 ? projectFile : projectDirectory));
            if (!sameEditorPath(file, projectFile))
            {
                command.insert(command.end(), {"/Command", "File.OpenFile \"" + core::toUtf8(file) + "\""});
            }
            return command;
        }
    }
    std::vector<std::string> command{editor.executable};
    std::string token;
    bool quoted = false;
    bool started = false;
    for (const char c : editor.arguments)
    {
        if (c == '"')
        {
            quoted = !quoted;
            started = true;
        }
        else if (!quoted && std::isspace(static_cast<unsigned char>(c)))
        {
            if (started)
            {
                command.push_back(std::move(token));
                token.clear();
                started = false;
            }
        }
        else
        {
            token += c;
            started = true;
        }
    }
    if (quoted)
    {
        return core::makeError(core::ErrorCode::InvalidArgument, "Unclosed quote in the external editor arguments");
    }
    if (started)
    {
        command.push_back(std::move(token));
    }
    bool hasFile = false;
    for (std::size_t i = 1; i < command.size(); ++i)
    {
        const std::string pattern = std::move(command[i]);
        std::string expanded;
        for (std::size_t at = 0; at < pattern.size();)
        {
            const std::string_view tail = std::string_view(pattern).substr(at);
            if (tail.starts_with("{file}"))
            {
                expanded += core::toUtf8(file);
                hasFile = true;
                at += 6;
            }
            else if (tail.starts_with("{project}"))
            {
                expanded += core::toUtf8(project);
                at += 9;
            }
            else if (tail.starts_with("{project_file}"))
            {
                expanded += core::toUtf8(projectFile.empty() ? project : projectFile);
                at += 14;
            }
            else if (tail.starts_with("{project_dir}"))
            {
                expanded += core::toUtf8(projectDirectory);
                at += 13;
            }
            else
            {
                expanded += pattern[at++];
            }
        }
        command[i] = std::move(expanded);
    }
    if (!hasFile)
    {
        command.push_back(core::toUtf8(file));
    }
    return command;
}

} // namespace devex::tools::detail
