#include "GameArchive.hpp"
#include "GameCodeBuilder.hpp"
#include "ManagedCodeBuilder.hpp"

#include <devex/asset/Artifact.hpp>
#include <devex/asset/Package.hpp>
#include <devex/asset/import/Importer.hpp>
#include <devex/asset/import/TextureProcessing.hpp>
#include <devex/asset/import/Zip.hpp>
#include <devex/core/BuildInfo.hpp>
#include <devex/core/File.hpp>
#include <devex/core/Hash.hpp>
#include <devex/core/JobSystem.hpp>
#include <devex/core/Log.hpp>
#include <devex/core/Path.hpp>
#include <devex/platform/DesktopEntry.hpp>
#include <devex/platform/Executable.hpp>
#include <devex/platform/Process.hpp>
#include <devex/runtime/GameExport.hpp>
#include <devex/serialization/Text.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <deque>
#include <format>
#include <system_error>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace devex::runtime {
namespace {

constexpr std::string_view exportMarker = "devex-export.txt";
constexpr std::uint32_t packageIconSize = 256;

#ifdef _WIN32
constexpr std::string_view executableSuffix = ".exe";
constexpr std::string_view libraryExtension = ".dll";
#else
constexpr std::string_view executableSuffix = "";
constexpr std::string_view libraryExtension = ".so";
#endif
// In lib/ next to bin/ on Linux, where the libraries of vcpkg are linked into it.
constexpr std::string_view engineLibrary = "libdevex-engine.so";

// The .NET runtime published with a game in C#: the one of the system and the processor the game
// is exported for, which are those the editor runs on.
#if defined(_WIN32) && defined(_M_ARM64)
constexpr std::string_view dotnetRuntime = "win-arm64";
#elif defined(_WIN32)
constexpr std::string_view dotnetRuntime = "win-x64";
#elif defined(__APPLE__) && defined(__aarch64__)
constexpr std::string_view dotnetRuntime = "osx-arm64";
#elif defined(__APPLE__)
constexpr std::string_view dotnetRuntime = "osx-x64";
#elif defined(__aarch64__)
constexpr std::string_view dotnetRuntime = "linux-arm64";
#else
constexpr std::string_view dotnetRuntime = "linux-x64";
#endif

// What differs between the systems a game can be exported for.
struct TargetSystem
{
    bool windows = false;
    // A Linux desktop lists a game through these files.
    bool desktopFiles = false;
    std::string_view executableSuffix;
    std::string_view libraryExtension;
    std::string_view dotnetRuntime;
};

[[nodiscard]] constexpr TargetSystem otherTarget() noexcept
{
#ifdef _WIN32
    return {.desktopFiles = true, .libraryExtension = ".so", .dotnetRuntime = "linux-x64"};
#else
    return {.windows = true, .executableSuffix = ".exe", .libraryExtension = ".dll", .dotnetRuntime = "win-x64"};
#endif
}

// The names the command line knows: desktop, android, and the desktop systems this one can export for, its own included.
[[nodiscard]] bool isExportPlatformName(std::string_view name) noexcept
{
#if defined(_WIN32)
    constexpr std::string_view own = "windows";
#elif defined(__linux__)
    constexpr std::string_view own = "linux";
#else
    constexpr std::string_view own = "desktop";
#endif
    return name == "desktop" || name == "android" || name == "web" || name == own || (!asset::otherDesktopSystem().empty() && name == asset::otherDesktopSystem());
}

[[nodiscard]] TargetSystem targetOf(const ExportPlan& plan) noexcept
{
    if (plan.platform == ExportPlatform::OtherDesktop)
    {
        return otherTarget();
    }
    TargetSystem host{.executableSuffix = executableSuffix, .libraryExtension = libraryExtension, .dotnetRuntime = dotnetRuntime};
#if defined(_WIN32)
    host.windows = true;
#elif defined(__linux__)
    host.desktopFiles = true;
#endif
    return host;
}

[[nodiscard]] bool equalsIgnoringCase(std::string_view left, std::string_view right)
{
    return std::ranges::equal(left, right, [](char a, char b) {
        return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
    });
}

// The configuration an engine build was made in, as its CMake package records it.
[[nodiscard]] std::optional<std::string> readConfiguration(const std::filesystem::path& cmakeDirectory)
{
    const core::Result<std::string> text = core::readTextFile(cmakeDirectory / "DevexConfig.cmake");
    constexpr std::string_view marker = "set(DEVEX_BUILD_TYPE \"";
    const std::size_t start = text ? text->find(marker) : std::string::npos;
    if (start == std::string::npos)
    {
        return std::nullopt;
    }
    const std::size_t end = text->find('"', start + marker.size());
    if (end == std::string::npos || end == start + marker.size())
    {
        return std::nullopt;
    }
    return text->substr(start + marker.size(), end - start - marker.size());
}

[[nodiscard]] std::optional<EngineBuild> engineBuildAt(const std::filesystem::path& directory,
                                                       std::string_view playerSuffix = executableSuffix)
{
    std::error_code error;
    std::filesystem::path player = directory / "bin" / "devex-player";
    player += playerSuffix;
    if (!std::filesystem::is_regular_file(player, error))
    {
        return std::nullopt;
    }
    std::optional<std::string> configuration = readConfiguration(directory / "cmake");
    if (!configuration)
    {
        return std::nullopt;
    }
    return EngineBuild{.name = core::toUtf8(directory.filename()), .configuration = std::move(*configuration),
                       .directory = directory};
}

void collectAssetIds(const serialization::TextValue& value, std::vector<asset::AssetId>& ids)
{
    const serialization::TextCall* const call = std::get_if<serialization::TextCall>(&value);
    if (call == nullptr)
    {
        return;
    }
    if (call->name == "asset" && call->arguments.size() == 1)
    {
        const std::string* const text = serialization::asString(call->arguments.front());
        if (const std::optional<core::Uuid> uuid = text != nullptr ? core::Uuid::parse(*text) : std::nullopt)
        {
            ids.push_back(asset::AssetId{*uuid});
        }
        return;
    }
    for (const serialization::TextValue& argument : call->arguments)
    {
        collectAssetIds(argument, ids);
    }
}

// Built-in assets, such as the primitive meshes, come with the engine.
[[nodiscard]] bool isBuiltin(asset::AssetId id) noexcept
{
    return std::ranges::all_of(std::span(id.uuid.bytes()).first(8), [](std::uint8_t byte) { return byte == 0; });
}

[[nodiscard]] core::Result<void> checkCancelled(const std::atomic<bool>* cancel)
{
    if (cancel != nullptr && cancel->load())
    {
        return core::makeError(core::ErrorCode::InvalidState, "the export was cancelled");
    }
    return {};
}

// Empties the output folder, when it is missing, empty or a previous export.
// The page, the program and the WebAssembly of the web player, and the licenses of what it carries, beside the
// package; the page takes the name of the game.
// The program and the WebAssembly come from program: the web player itself, or the one built for the C++ of the game.
// With Thread Support, those of the player with threads come from threadsProgram, and the page plays them where it can.
[[nodiscard]] core::Result<void> copyWebPlayer(const std::filesystem::path& player, const std::filesystem::path& program,
                                               const std::filesystem::path& threadsProgram, const std::filesystem::path& output,
                                               const std::string& gameName)
{
    std::error_code error;
    std::vector<std::pair<std::filesystem::path, const char*>> files{{program, "devex-player.js"}, {program, "devex-player.wasm"}};
    if (!threadsProgram.empty())
    {
        files.emplace_back(threadsProgram, "devex-player-threads.js");
        files.emplace_back(threadsProgram, "devex-player-threads.wasm");
    }
    for (const auto& [folder, file] : files)
    {
        std::filesystem::copy_file(folder / file, output / file, std::filesystem::copy_options::overwrite_existing, error);
        if (error)
        {
            return core::makeError(core::ErrorCode::Io, "cannot copy {}: {}", file, error.message());
        }
    }
    core::Result<std::string> page = core::readTextFile(player / "index.html");
    if (!page)
    {
        return std::unexpected(page.error());
    }
    constexpr std::string_view oneThread = "const devexThreads = false;";
    if (const std::size_t threads = page->find(oneThread); threads != std::string::npos && !threadsProgram.empty())
    {
        page->replace(threads, oneThread.size(), "const devexThreads = true;");
    }
    std::string escaped;
    for (const char c : gameName)
    {
        escaped += c == '<' ? std::string("&lt;") : c == '>' ? std::string("&gt;") : c == '&' ? std::string("&amp;") : std::string(1, c);
    }
    if (const std::size_t title = page->find("<title>Devex game</title>"); title != std::string::npos)
    {
        page->replace(title, std::string_view("<title>Devex game</title>").size(), std::format("<title>{}</title>", escaped));
    }
    if (core::Result<void> written = core::writeTextFile(output / "index.html", *page); !written)
    {
        return written;
    }
    if (std::filesystem::is_directory(player / "licenses", error))
    {
        std::filesystem::copy(player / "licenses", output / "licenses",
                              std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, error);
        if (error)
        {
            return core::makeError(core::ErrorCode::Io, "cannot copy the licenses of the web player: {}", error.message());
        }
    }
    return {};
}

[[nodiscard]] core::Result<void> prepareOutput(const std::filesystem::path& output)
{
    std::error_code error;
    if (std::filesystem::exists(output, error))
    {
        if (!std::filesystem::is_directory(output, error))
        {
            return core::makeError(core::ErrorCode::InvalidArgument, "'{}' is not a folder", core::toUtf8(output));
        }
        const bool empty = std::filesystem::is_empty(output, error);
        if (!empty && !std::filesystem::exists(output / exportMarker, error))
        {
            return core::makeError(core::ErrorCode::InvalidArgument,
                                   "'{}' is not empty and does not hold a previous export: choose another folder",
                                   core::toUtf8(output));
        }
        std::vector<std::filesystem::path> entries;
        for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(output, error))
        {
            entries.push_back(entry.path());
        }
        for (const std::filesystem::path& entry : entries)
        {
            std::filesystem::remove_all(entry, error);
            if (error)
            {
                return core::makeError(core::ErrorCode::Io, "cannot remove '{}' ({}): is the game still running?",
                                       core::toUtf8(entry), error.message());
            }
        }
    }
    std::filesystem::create_directories(output, error);
    if (error)
    {
        return core::makeError(core::ErrorCode::Io, "cannot create '{}': {}", core::toUtf8(output), error.message());
    }
    return {};
}

[[nodiscard]] core::Result<void> copyFile(const std::filesystem::path& from, const std::filesystem::path& to)
{
    std::error_code error;
    std::filesystem::copy(from, to,
                          std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing,
                          error);
    if (error)
    {
        return core::makeError(core::ErrorCode::Io, "cannot copy '{}': {}", core::toUtf8(from), error.message());
    }
    return {};
}

// Publishes .NET next to the game: the runtime, the engine's C# assembly and nothing to install.
[[nodiscard]] core::Result<void> copyDotnet(const ExportPlan& plan, const std::filesystem::path& scripts)
{
    constexpr std::string_view hostTemplate = R"(<!-- Generated by the Devex editor to publish .NET with an exported game. -->
<Project Sdk="Microsoft.NET.Sdk">

  <PropertyGroup>
    <TargetFramework>net10.0</TargetFramework>
    <AssemblyName>Devex.Host</AssemblyName>
    <OutputType>Exe</OutputType>
    <RuntimeIdentifier>{1}</RuntimeIdentifier>
    <SelfContained>true</SelfContained>
    <InvariantGlobalization>true</InvariantGlobalization>
    <EnableDynamicLoading>true</EnableDynamicLoading>
    <EnableDefaultCompileItems>false</EnableDefaultCompileItems>
  </PropertyGroup>

  <ItemGroup>
    <Compile Include="Program.cs" />
    <Reference Include="Devex.Managed">
      <HintPath>{0}/Devex.Managed.dll</HintPath>
      <Private>true</Private>
    </Reference>
  </ItemGroup>

</Project>
)";
    // The runtime is what matters; this program never runs.
    constexpr std::string_view programTemplate = R"(internal static class Program
{
    private static void Main()
    {
    }
}
)";

    const std::filesystem::path host = plan.project.cacheDirectory() / "export" / "dotnet";
    const std::filesystem::path managedSource = plan.engine.binDirectory() / "managed";
    if (core::Result<void> written =
            core::writeTextFile(host / "Devex.Host.csproj", std::format(hostTemplate, core::toUtf8(managedSource), targetOf(plan).dotnetRuntime));
        !written)
    {
        return written;
    }
    if (core::Result<void> written = core::writeTextFile(host / "Program.cs", programTemplate); !written)
    {
        return written;
    }

    const std::array<std::string, 10> arguments{
        "dotnet",
        "publish",
        core::toUtf8(host / "Devex.Host.csproj"),
        "-c",
        "Release",
        "-o",
        core::toUtf8(plan.output / "managed"),
        std::format("-p:BaseIntermediateOutputPath={}/obj/", core::toUtf8(host)),
        "--nologo",
        "-v:quiet",
    };
    core::Result<platform::Process> process = platform::Process::start(arguments, plan.project.root);
    if (!process)
    {
        return core::makeError(process.error().code, "the .NET SDK is needed to export a game written in C#: {}",
                               process.error().message);
    }
    std::optional<int> exitCode;
    while (!exitCode)
    {
        for (const std::string& line : process->readLines())
        {
            if (!line.empty())
            {
                DEVEX_LOG_DEBUG("{}", line);
            }
        }
        exitCode = process->exitCode();
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    if (*exitCode != 0)
    {
        return core::makeError(core::ErrorCode::InvalidState, "cannot publish .NET with the game (code {})", *exitCode);
    }
    return copyFile(scripts, plan.output / scripts.filename());
}

// Copies the player, the libraries, the shaders and the game module into the output folder.

[[nodiscard]] core::Result<std::filesystem::path> copyEngine(const ExportPlan& plan, const std::string& name,
                                                             const std::optional<std::filesystem::path>& library)
{
    const TargetSystem target = targetOf(plan);
    const std::filesystem::path bin = plan.engine.binDirectory();
    std::filesystem::path player = bin / "devex-player";
    player += target.executableSuffix;
    std::filesystem::path executable = plan.output / core::pathFromUtf8(name);
    executable += target.executableSuffix;
    if (core::Result<void> copied = copyFile(player, executable); !copied)
    {
        return std::unexpected(copied.error());
    }
    // The player prints to a console while a game is made; a player of the game double-clicks it,
    // and a console window would open behind it. The game keeps its log in a file instead, unless
    // the project asks to see it.
    if (target.windows && !plan.project.exportSettings.showTerminal)
    {
        if (core::Result<void> windowed = platform::setWindowedApplication(executable); !windowed)
        {
            return std::unexpected(windowed.error());
        }
    }

    std::error_code error;
    const auto copyLibraries = [&](const std::filesystem::path& folder) -> core::Result<void> {
        for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(folder, error))
        {
            if (entry.is_regular_file(error) && goesWithExportedGame(core::toUtf8(entry.path().filename())) &&
                equalsIgnoringCase(core::toUtf8(entry.path().extension()), target.libraryExtension))
            {
                if (core::Result<void> copied = copyFile(entry.path(), plan.output / entry.path().filename()); !copied)
                {
                    return copied;
                }
            }
        }
        return {};
    };
    if (core::Result<void> copied = copyLibraries(bin); !copied)
    {
        return std::unexpected(copied.error());
    }
    if (core::Result<void> copied = copyGameLicenses(bin, plan.output / "licenses"); !copied)
    {
        return std::unexpected(copied.error());
    }
    if (!target.windows)
    {
        // The game finds it beside itself ($ORIGIN in the search path of the player).
        const std::filesystem::path engine = plan.engine.directory / "lib" / engineLibrary;
        if (core::Result<void> copied = copyFile(engine, plan.output / engineLibrary); !copied)
        {
            return std::unexpected(copied.error());
        }
    }
    // The C++ runtime, which the engine build copies there when it may be redistributed.
    if (std::filesystem::is_directory(bin / "redist", error))
    {
        if (core::Result<void> copied = copyLibraries(bin / "redist"); !copied)
        {
            return std::unexpected(copied.error());
        }
    }
    if (core::Result<void> copied = copyFile(bin / "shaders", plan.output / "shaders"); !copied)
    {
        return std::unexpected(copied.error());
    }
    // Debug builds have the tools overlay (F1), which draws with the fonts and icons of resources/.
    if (equalsIgnoringCase(plan.engine.configuration, "Debug") && std::filesystem::is_directory(bin / "resources", error))
    {
        if (core::Result<void> copied = copyFile(bin / "resources", plan.output / "resources"); !copied)
        {
            return std::unexpected(copied.error());
        }
    }
    if (library)
    {
        if (core::Result<void> copied = copyFile(*library, plan.output / detail::GameCodeBuilder::libraryFileName()); !copied)
        {
            return std::unexpected(copied.error());
        }
    }
    return executable;
}

[[nodiscard]] core::Result<asset::Image> loadIcon(const std::filesystem::path& path)
{
    const core::Result<std::vector<std::byte>> bytes = core::readBinaryFile(path);
    if (!bytes)
    {
        return std::unexpected(bytes.error());
    }
    core::Result<asset::Image> image = asset::decodeImage(*bytes);
    if (!image)
    {
        return image;
    }
    return asset::resizeImage(*image, packageIconSize, packageIconSize);
}

// The icon of the executable, in its resources. Linux desktops take it from the desktop entry.
[[nodiscard]] core::Result<void> setIcon(const std::filesystem::path& executable, const asset::Image& icon)
{
    std::vector<platform::IconImage> images;
    for (const std::uint32_t size : {256u, 48u, 32u, 16u})
    {
        asset::Image resized = size == icon.width ? icon : asset::resizeImage(icon, size, size);
        platform::IconImage image{.size = size, .rgba = std::move(resized.rgba)};
        if (size == 256)
        {
            image.png = asset::encodePng(icon);
        }
        images.push_back(std::move(image));
    }
    return platform::setExecutableIcon(executable, images);
}

// What a Linux desktop needs to list the game, for whoever installs it (Flatpak, a store, or a copy
// into ~/.local/share/applications and the icons of the theme): <game>.desktop, which starts the game
// found in PATH, and its icon, <game>.png. The game also lists itself when it starts, with that icon
// (WindowSettings::desktopEntry).
[[nodiscard]] core::Result<void> writeDesktopFiles(const std::filesystem::path& output, const std::string& name,
                                                   const asset::Project& project, const std::optional<asset::Image>& icon)
{
    platform::DesktopEntry entry{.name = project.name, .comment = project.description, .categories = "Game;"};
    if (icon)
    {
        const std::vector<std::byte> png = asset::encodePng(*icon);
        if (core::Result<void> written = core::writeFileAtomically(output / core::pathFromUtf8(name + ".png"), png); !written)
        {
            return written;
        }
        entry.icon = core::pathFromUtf8(name);
    }
    return core::writeTextFile(output / core::pathFromUtf8(name + ".desktop"),
                               platform::desktopEntryText(entry, core::pathFromUtf8(name)));
}

// A shader of the project compiled again with its WebGPU code, for a project drawn with Forward+ that goes to the web:
// its imports leave that code out, which only Compatibility needs.
[[nodiscard]] core::Result<std::vector<std::byte>> webShader(const asset::Project& project, const ExportPlan::Asset& entry)
{
    const std::optional<std::filesystem::path> file = project.absolutePath(entry.path);
    const asset::Importer* const importer = file ? asset::findImporterForExtension(core::toUtf8(file->extension())) : nullptr;
    if (importer == nullptr || !importer->readsRenderingMethod)
    {
        return core::makeError(core::ErrorCode::NotFound, "the source of the shader is not found for the web");
    }
    asset::ImportContext context{.source = *file, .mainId = entry.info.id, .name = entry.info.name, .compatibility = true};
    core::Result<asset::ImportResult> imported = importer->run(context);
    if (!imported)
    {
        return std::unexpected(imported.error());
    }
    for (asset::ImportedArtifact& artifact : imported->artifacts)
    {
        if (artifact.id == entry.info.id)
        {
            return std::move(artifact.bytes);
        }
    }
    return core::makeError(core::ErrorCode::NotFound, "the shader compiled for the web made no {}", entry.info.name);
}

// A texture artifact as Android packages it: its BC levels in ASTC, kept in the cache of the project
// under the hash of the artifact, so that the next exports only convert what changed.
[[nodiscard]] core::Result<std::vector<std::byte>> androidTexture(const asset::Project& project, std::span<const std::byte> artifact,
                                                                  core::JobSystem& jobs)
{
    const std::filesystem::path cached =
        project.cacheDirectory() / "android" / std::format("{:016x}.texture", core::hash64(artifact));
    if (core::Result<std::vector<std::byte>> kept = core::readBinaryFile(cached))
    {
        return kept;
    }
    const core::Result<asset::TextureData> texture = asset::decodeTexture(artifact);
    if (!texture)
    {
        return std::unexpected(texture.error());
    }
    if (!asset::isBlockCompressed(texture->format))
    {
        return std::vector<std::byte>(artifact.begin(), artifact.end());
    }
    const core::Result<asset::TextureData> converted = asset::convertToAstc(*texture, &jobs);
    if (!converted)
    {
        return std::unexpected(converted.error());
    }
    std::vector<std::byte> bytes = asset::encodeTexture(*converted);
    if (core::Result<void> written = core::writeFileAtomically(cached, bytes); !written)
    {
        DEVEX_LOG_WARNING("The texture converted for Android is not cached: {}", written.error());
    }
    return bytes;
}

} // namespace

core::Result<EngineBuild> findOtherDesktopEngine(const std::filesystem::path& binDirectory)
{
    const std::string_view system = asset::otherDesktopSystem();
    if (system.empty())
    {
        return core::makeError(core::ErrorCode::Unsupported, "this system exports for no other one");
    }
    std::filesystem::path bin = binDirectory.lexically_normal();
    if (!bin.has_filename())
    {
        bin = bin.parent_path();
    }
    const std::string_view label = system == "linux" ? "Linux" : "Windows";
    const std::filesystem::path directory =
        bin.parent_path() / "platforms" / core::pathFromUtf8(std::string(system == "linux" ? "linux-x64" : "windows-x64"));
    std::optional<EngineBuild> build = engineBuildAt(directory, otherTarget().executableSuffix);
    if (!build)
    {
        return core::makeError(core::ErrorCode::NotFound,
                               "the engine for {} is not next to the editor. The installer brings it; with your own build, "
                               "extract the {} archive of this version into {}",
                               label, label, core::toUtf8(directory));
    }
    // The package, the shaders and the code of the engine go together, so the versions must match.
    const core::Result<std::string> config = core::readTextFile(build->cmakeDirectory() / "DevexConfig.cmake");
    constexpr std::string_view marker = "set(DEVEX_ENGINE_VERSION \"";
    const std::size_t start = config ? config->find(marker) : std::string::npos;
    const std::size_t end = start == std::string::npos ? start : config->find('"', start + marker.size());
    const std::string version = end == std::string::npos ? "older" : config->substr(start + marker.size(), end - start - marker.size());
    if (version != core::version())
    {
        return core::makeError(core::ErrorCode::InvalidState, "the engine for {} next to the editor is version {}, and the editor {}",
                               label, version, core::version());
    }
    return *build;
}

core::Result<std::filesystem::path> findWebPlayer(const std::filesystem::path& binDirectory)
{
    // The bin/ of the editor, given with or without its last separator.
    std::filesystem::path bin = binDirectory.lexically_normal();
    if (!bin.has_filename())
    {
        bin = bin.parent_path();
    }
    const std::filesystem::path folder = (bin.parent_path() / "platforms" / "web").lexically_normal();
    for (const char* file : {"index.html", "devex-player.js", "devex-player.wasm"})
    {
        std::error_code error;
        if (!std::filesystem::is_regular_file(folder / file, error))
        {
            return core::makeError(core::ErrorCode::NotFound,
                                   "the web player is not next to the editor: it comes with the installer, in {}",
                                   core::toUtf8(folder));
        }
    }
    return folder;
}

std::string webExportProblem(const asset::Project& project, const std::filesystem::path& binDirectory)
{
    // A project drawn with Forward+ goes to the web all the same: the web draws with Compatibility, and the export compiles
    // the shaders of the project for it, as Godot exports for the web with its compatibility renderer.
    const core::Result<std::filesystem::path> player = findWebPlayer(binDirectory);
    if (!player)
    {
        // The editor says that the player is missing.
        return {};
    }
    const bool code = !detail::GameCodeBuilder::moduleRegistersNothing(project);
    if (project.exportSettings.webThreads)
    {
        std::error_code error;
        const std::filesystem::path threads = *player / "threads";
        if (!std::filesystem::is_regular_file(threads / "devex-player-threads.wasm", error) ||
            (code && !std::filesystem::is_regular_file(threads / "kit" / "cmake" / "DevexConfig.cmake", error)))
        {
            return "The web player with threads is not next to the editor, for Thread Support: it comes with the installer";
        }
    }
    // C++ that does something is built with Emscripten.
    return code ? findWebTools(*player).problem() : std::string{};
}

std::string WebTools::problem() const
{
    if (kit.empty())
    {
        return "The web player next to the editor has no kit to build C++ code with: it comes with the installer";
    }
    if (emsdk.empty())
    {
        return std::format("The C++ of this game builds for the web with Emscripten {0}, which is not found: install emsdk, "
                           "run emsdk install {0} and emsdk activate {0}, then choose its folder in Editor Settings > Export",
                           neededVersion);
    }
    if (foundVersion != neededVersion)
    {
        return std::format("The web player was built with Emscripten {0}, and {1} has {2}: run emsdk install {0} and emsdk activate {0}",
                           neededVersion, core::toUtf8(emsdk), foundVersion.empty() ? std::string("another version") : foundVersion);
    }
    return {};
}

WebTools findWebTools(const std::filesystem::path& webPlayer, const std::vector<std::filesystem::path>& candidates)
{
    WebTools tools;
    // The version that the configuration of the kit asks for: set(DEVEX_EMSCRIPTEN_VERSION "7.0.0").
    const std::filesystem::path kit = webPlayer / "kit";
    const core::Result<std::string> config = core::readTextFile(kit / "cmake" / "DevexConfig.cmake");
    constexpr std::string_view marker = "set(DEVEX_EMSCRIPTEN_VERSION \"";
    const std::size_t start = config ? config->find(marker) : std::string::npos;
    const std::size_t end = start != std::string::npos ? config->find('"', start + marker.size()) : std::string::npos;
    if (end == std::string::npos)
    {
        return tools;
    }
    tools.kit = kit;
    tools.neededVersion = config->substr(start + marker.size(), end - start - marker.size());

    for (const std::filesystem::path& candidate : candidates)
    {
        const std::optional<std::string> version = platform::emscriptenVersion(candidate);
        if (version && (tools.emsdk.empty() || (*version == tools.neededVersion && tools.foundVersion != tools.neededVersion)))
        {
            tools.emsdk = candidate.lexically_normal();
            tools.foundVersion = *version;
        }
    }
    return tools;
}

core::Result<void> prepareWebExport(ExportPlan& plan, const std::filesystem::path& binDirectory,
                                    const std::optional<std::filesystem::path>& output)
{
    const asset::Project& project = plan.project;
    if (const std::string problem = webExportProblem(project, binDirectory); !problem.empty())
    {
        return core::makeError(core::ErrorCode::Unsupported, "{}", problem);
    }
    core::Result<std::filesystem::path> player = findWebPlayer(binDirectory);
    if (!player)
    {
        return std::unexpected(player.error());
    }
    plan.webPlayer = std::move(*player);
    plan.webKit.clear();
    plan.emsdk.clear();
    plan.webThreadsPlayer.clear();
    plan.webThreadsKit.clear();
    if (project.exportSettings.webThreads)
    {
        plan.webThreadsPlayer = plan.webPlayer / "threads";
    }
    if (!detail::GameCodeBuilder::moduleRegistersNothing(project))
    {
        WebTools tools = findWebTools(plan.webPlayer);
        plan.webKit = std::move(tools.kit);
        plan.emsdk = std::move(tools.emsdk);
        if (!plan.webThreadsPlayer.empty())
        {
            plan.webThreadsKit = plan.webThreadsPlayer / "kit";
        }
    }
    plan.platform = ExportPlatform::Web;
    // C# does not run in a browser yet: its components do nothing.
    plan.managed = false;
    const std::filesystem::path configured = core::pathFromUtf8(project.exportSettings.webOutput);
    const std::filesystem::path chosen = output ? *output : configured.is_absolute() ? configured : project.root / configured;
    plan.output = chosen.lexically_normal();
    // The ZIP beside the folder, ready for itch.io.
    const std::filesystem::path folder = plan.output.has_filename() ? plan.output : plan.output.parent_path();
    plan.webArchive = folder.parent_path() / core::pathFromUtf8(executableName(project.name) + "-web.zip");
    return {};
}

core::Result<void> prepareOtherDesktopExport(ExportPlan& plan, const std::filesystem::path& binDirectory,
                                             const std::optional<std::filesystem::path>& output)
{
    const asset::Project& project = plan.project;
    const std::string_view system = asset::otherDesktopSystem();
    if (!detail::GameCodeBuilder::moduleRegistersNothing(project))
    {
        return core::makeError(core::ErrorCode::Unsupported,
                               "this game has C++ code, which only builds on the system it runs on: export it from the editor on {}",
                               system == "linux" ? "Linux" : "Windows");
    }
    core::Result<EngineBuild> engine = findOtherDesktopEngine(binDirectory);
    if (!engine)
    {
        return std::unexpected(engine.error());
    }
    plan.engine = std::move(*engine);
    plan.platform = ExportPlatform::OtherDesktop;
    const std::filesystem::path configured = core::pathFromUtf8(project.exportSettings.otherOutput);
    const std::filesystem::path chosen = output ? *output : configured.is_absolute() ? configured : project.root / configured;
    if (otherTarget().windows)
    {
        plan.output = chosen.lexically_normal();
        return {};
    }
    const std::string name = executableName(project.name);
    plan.archive = (chosen / core::pathFromUtf8(name + "-linux-x64.tar.gz")).lexically_normal();
    plan.output = project.cacheDirectory() / "export" / "other-desktop" / core::pathFromUtf8(name);
    return {};
}

std::vector<EngineBuild> findEngineBuilds(const std::filesystem::path& binDirectory)
{
    std::vector<EngineBuild> builds;
    std::filesystem::path bin = binDirectory.lexically_normal();
    if (!bin.has_filename())
    {
        bin = bin.parent_path();
    }
    const std::filesystem::path running = bin.parent_path();
    if (std::optional<EngineBuild> build = engineBuildAt(running))
    {
        builds.push_back(std::move(*build));
    }
    std::vector<std::filesystem::path> siblings;
    std::error_code error;
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(running.parent_path(), error))
    {
        if (entry.is_directory(error) && entry.path() != running)
        {
            siblings.push_back(entry.path());
        }
    }
    std::ranges::sort(siblings);
    for (const std::filesystem::path& sibling : siblings)
    {
        if (std::optional<EngineBuild> build = engineBuildAt(sibling))
        {
            builds.push_back(std::move(*build));
        }
    }
    return builds;
}

std::optional<EngineBuild> findEngineBuild(std::span<const EngineBuild> builds, std::string_view configuration)
{
    const auto found = std::ranges::find_if(
        builds, [&](const EngineBuild& build) { return equalsIgnoringCase(build.configuration, configuration); });
    return found != builds.end() ? std::optional(*found) : std::nullopt;
}

std::string executableName(std::string_view gameName)
{
    return asset::gameFileName(gameName);
}

core::Result<std::vector<asset::AssetId>> assetReferences(asset::AssetType type, std::span<const std::byte> artifact)
{
    std::vector<asset::AssetId> ids;
    switch (type)
    {
    case asset::AssetType::Scene: {
        const core::Result<std::string> text = asset::decodeScene(artifact);
        const core::Result<serialization::TextDocument> document =
            text ? serialization::parseText(*text)
                 : core::Result<serialization::TextDocument>(std::unexpected(text.error()));
        if (!document)
        {
            return std::unexpected(document.error());
        }
        for (const serialization::TextSection& section : document->sections)
        {
            for (const serialization::TextProperty& property : section.attributes)
            {
                collectAssetIds(property.value, ids);
            }
            for (const serialization::TextProperty& property : section.properties)
            {
                collectAssetIds(property.value, ids);
            }
        }
        break;
    }
    case asset::AssetType::Material: {
        const core::Result<asset::MaterialData> material = asset::decodeMaterial(artifact);
        if (!material)
        {
            return std::unexpected(material.error());
        }
        // Its shader, its textures and those of its uniforms.
        ids.push_back(material->shader);
        const std::vector<asset::AssetId> textures = asset::texturesOf(*material);
        ids.insert(ids.end(), textures.begin(), textures.end());
        break;
    }
    case asset::AssetType::Mesh: {
        const core::Result<asset::MeshData> mesh = asset::decodeMesh(artifact);
        if (!mesh)
        {
            return std::unexpected(mesh.error());
        }
        for (const asset::Submesh& submesh : asset::submeshesOf(*mesh))
        {
            ids.push_back(submesh.material);
        }
        break;
    }
    case asset::AssetType::Model: {
        const core::Result<asset::ModelData> model = asset::decodeModel(artifact);
        if (!model)
        {
            return std::unexpected(model.error());
        }
        for (const asset::ModelNode& node : model->nodes)
        {
            ids.push_back(node.mesh);
        }
        // The animations imported with the model ship with it, even when no scene plays them yet.
        ids.insert(ids.end(), model->animations.begin(), model->animations.end());
        break;
    }
    case asset::AssetType::Sprite: {
        const core::Result<asset::SpriteData> sprite = asset::decodeSprite(artifact);
        if (!sprite)
        {
            return std::unexpected(sprite.error());
        }
        ids.push_back(sprite->texture);
        break;
    }
    case asset::AssetType::SpriteFrames: {
        const core::Result<asset::SpriteFramesData> frames = asset::decodeSpriteFrames(artifact);
        if (!frames)
        {
            return std::unexpected(frames.error());
        }
        for (const asset::SpriteAnimationData& animation : frames->animations)
        {
            ids.insert(ids.end(), animation.frames.begin(), animation.frames.end());
        }
        break;
    }
    case asset::AssetType::AnimationLibrary: {
        const core::Result<asset::AnimationLibraryData> library = asset::decodeAnimationLibrary(artifact);
        if (!library)
        {
            return std::unexpected(library.error());
        }
        // The sounds, the clips, and what its keys put in fields: a sprite, a material.
        for (const asset::LibraryAnimation& animation : library->animations)
        {
            for (const asset::AnimationTrack& track : animation.tracks)
            {
                for (const asset::AnimationKey& key : track.keys)
                {
                    ids.push_back(key.asset);
                }
            }
        }
        break;
    }
    case asset::AssetType::Tileset: {
        const core::Result<asset::TilesetData> tileset = asset::decodeTileset(artifact);
        if (!tileset)
        {
            return std::unexpected(tileset.error());
        }
        for (const asset::TileData& tile : tileset->tiles)
        {
            ids.push_back(tile.sprite);
            ids.insert(ids.end(), tile.frames.begin(), tile.frames.end());
        }
        break;
    }
    case asset::AssetType::Animator: {
        const core::Result<asset::AnimatorData> animator = asset::decodeAnimator(artifact);
        if (!animator)
        {
            return std::unexpected(animator.error());
        }
        for (const asset::AnimatorLayer& layer : animator->layers)
        {
            for (const asset::AnimatorState& state : layer.states)
            {
                for (const asset::AnimatorMotion& motion : state.motions)
                {
                    ids.push_back(motion.clip);
                }
            }
        }
        break;
    }
    // A navigation mesh holds its own tiles.
    case asset::AssetType::NavMesh:
    case asset::AssetType::Texture:
    case asset::AssetType::AudioClip:
    case asset::AssetType::AnimationClip:
    // A font carries its own atlas: the scenes that write with it bring it along.
    case asset::AssetType::Font:
    // A theme is a list of values, a curve a list of keys, a translation a list of texts: they need
    // nothing else.
    case asset::AssetType::Theme:
    case asset::AssetType::Curve:
    case asset::AssetType::Translation:
    // A shader carries its compiled code, a reflection probe its faces.
    case asset::AssetType::Shader:
    case asset::AssetType::ReflectionProbe:
    case asset::AssetType::IrradianceVolume:
    case asset::AssetType::Terrain:
        break;
    }
    std::erase_if(ids, [](asset::AssetId id) { return !id.isValid(); });
    std::ranges::sort(ids);
    const auto [first, last] = std::ranges::unique(ids);
    ids.erase(first, last);
    return ids;
}

bool goesWithExportedGame(std::string_view fileName) noexcept
{
    const bool test = fileName.starts_with("devex_test") || fileName.find("_tests") != std::string_view::npos;
    const bool editorOnly = fileName.starts_with("libcurl") || fileName == "curl.txt" || fileName == "openssl.txt";
    return !test && !editorOnly;
}

core::Result<void> copyGameLicenses(const std::filesystem::path& bin, const std::filesystem::path& folder)
{
    std::error_code error;
    const std::filesystem::path licenses = bin / "licenses";
    if (!std::filesystem::is_directory(licenses, error))
    {
        DEVEX_LOG_WARNING("The engine has no licenses to go with the game in {}", core::toUtf8(licenses));
        return {};
    }
    std::filesystem::create_directories(folder, error);
    if (error)
    {
        return core::makeError(core::ErrorCode::Io, "Cannot create {}: {}", core::toUtf8(folder), error.message());
    }
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(licenses, error))
    {
        if (entry.is_regular_file(error) && goesWithExportedGame(core::toUtf8(entry.path().filename())))
        {
            if (core::Result<void> copied = copyFile(entry.path(), folder / entry.path().filename()); !copied)
            {
                return copied;
            }
        }
    }
    return {};
}

namespace detail {

core::Result<std::filesystem::path> buildManagedForExport(const asset::Project& project, const std::filesystem::path& binDirectory,
                                                          const std::optional<std::filesystem::path>& gameLibrary,
                                                          const std::filesystem::path& buildDirectory)
{
    // The views of the C++ components, made from the module built for this engine build.
    const std::filesystem::path generated = buildDirectory / "generated";
    std::error_code error;
    std::filesystem::remove_all(generated, error);
    std::filesystem::create_directories(generated, error);
    if (gameLibrary)
    {
        std::filesystem::path bindgen = binDirectory / "devex-bindgen";
        bindgen += executableSuffix;
        if (core::Result<void> views = platform::runAndLog({core::toUtf8(bindgen), "--game", core::toUtf8(*gameLibrary),
                                                            core::toUtf8(generated / "GameComponents.g.cs")},
                                                           project.root, "cannot generate the C# views of the C++ components");
            !views)
        {
            return std::unexpected(views.error());
        }
    }
    ManagedCodeBuilder builder(project, binDirectory / "managed", ManagedCodeBuilder::Target{.buildDirectory = buildDirectory, .generatedDirectory = generated});
    if (core::Result<void> built = builder.buildAndWait(); !built)
    {
        return std::unexpected(built.error());
    }
    return builder.builtAssembly();
}

} // namespace detail

core::Result<ExportPlan> planExport(const asset::AssetDatabase& database, const EngineBuild& engine)
{
    if (database.pendingImports() > 0)
    {
        return core::makeError(core::ErrorCode::InvalidState, "assets are still importing");
    }
    ExportPlan plan{.project = database.project(), .engine = engine};
    const asset::Project& project = plan.project;
    const std::filesystem::path output = core::pathFromUtf8(project.exportSettings.output);
    plan.output = (output.is_absolute() ? output : project.root / output).lexically_normal();

    for (const asset::SourceFile& source : database.sources())
    {
        if (source.status == asset::ImportStatus::Failed)
        {
            DEVEX_LOG_WARNING("{} failed to import and cannot be exported: {}", source.path, source.error);
        }
    }
    for (const asset::AssetInfo& info : database.assets())
    {
        std::string path;
        if (info.source == info.id)
        {
            if (const std::optional<asset::SourceFile> source = database.sourceOf(info.id))
            {
                path = source->path;
            }
        }
        plan.assets.push_back({.info = info, .path = std::move(path), .artifact = database.artifactPath(info.id)});
    }

    const auto importedScene = [&](const std::string& path) -> core::Result<asset::AssetId> {
        const std::optional<asset::AssetId> id = database.findByPath(path);
        const asset::AssetInfo* const info = id ? database.find(*id) : nullptr;
        if (info == nullptr || info->type != asset::AssetType::Scene)
        {
            return core::makeError(core::ErrorCode::NotFound, "the scene {} does not exist or is not imported", path);
        }
        return *id;
    };
    if (!project.startupScene.empty())
    {
        core::Result<asset::AssetId> startup = importedScene(project.startupScene);
        if (!startup)
        {
            return std::unexpected(startup.error());
        }
        plan.scenes.push_back(*startup);
    }
    else
    {
        for (const asset::SourceFile& source : database.sources())
        {
            if (const asset::AssetInfo* const info = database.find(source.id); info != nullptr && info->type == asset::AssetType::Scene)
            {
                plan.scenes.push_back(source.id);
                break;
            }
        }
        if (plan.scenes.empty())
        {
            return core::makeError(core::ErrorCode::NotFound, "{} has no scene to export", project.name);
        }
    }
    for (const std::string& path : project.exportSettings.scenes)
    {
        core::Result<asset::AssetId> scene = importedScene(path);
        if (!scene)
        {
            return std::unexpected(scene.error());
        }
        if (std::ranges::find(plan.scenes, *scene) == plan.scenes.end())
        {
            plan.scenes.push_back(*scene);
        }
    }

    for (const auto& global : project.globals)
    {
        if (!global.enabled)
            continue;
        auto scene = importedScene(global.path);
        if (!scene)
            return std::unexpected(scene.error());
        if (std::ranges::find(plan.scenes, *scene) == plan.scenes.end())
            plan.scenes.push_back(*scene);
    }

    for (std::string folder : project.exportSettings.includeFolders)
    {
        while (folder.ends_with('/'))
        {
            folder.pop_back();
        }
        const std::optional<std::filesystem::path> directory = project.absolutePath(folder);
        std::error_code error;
        if (!directory || !std::filesystem::is_directory(*directory, error))
        {
            return core::makeError(core::ErrorCode::NotFound, "the folder {} does not exist", folder);
        }
        for (const asset::SourceFile& source : database.sources())
        {
            if (!source.path.starts_with(folder + "/"))
            {
                continue;
            }
            for (const asset::AssetId id : source.assets)
            {
                if (database.find(id) != nullptr)
                {
                    plan.includedAssets.push_back(id);
                }
            }
        }
    }

    // The image of the boot splash, which no scene shows.
    if (project.bootSplash.image.isValid() && database.find(project.bootSplash.image) != nullptr)
    {
        plan.includedAssets.push_back(project.bootSplash.image);
    }

    // The translations go with the game whatever uses them: any text may be a key.
    for (const asset::AssetInfo& info : database.assets(asset::AssetType::Translation))
    {
        plan.includedAssets.push_back(info.id);
    }

    plan.managed = detail::ManagedCodeBuilder::hasCode(project);
    if (project.window.icon.isValid())
    {
        const std::optional<asset::SourceFile> source = database.sourceOf(project.window.icon);
        plan.icon = source ? project.absolutePath(source->path) : std::nullopt;
        if (!plan.icon)
        {
            DEVEX_LOG_WARNING("The icon of {} does not exist: the game is exported without one", project.name);
        }
    }
    return plan;
}

core::Result<ExportResult> exportGame(const ExportPlan& plan, const std::function<void(const ExportProgress&)>& progress,
                                     const std::atomic<bool>* cancel)
{
    if (plan.platform == ExportPlatform::Android && !plan.packageOnly)
    {
        return exportAndroid(plan, progress, cancel);
    }
    const auto start = std::chrono::steady_clock::now();
    const auto report = [&progress](std::string step, float fraction) {
        if (progress)
        {
            progress({.step = std::move(step), .fraction = fraction});
        }
    };
    const asset::Project& project = plan.project;
    const std::string name = executableName(project.name);

    std::optional<std::filesystem::path> library;
    // On the other system, the C++ of the game cannot build, and it was checked that it does nothing.
    if (!plan.packageOnly && plan.platform != ExportPlatform::OtherDesktop && plan.platform != ExportPlatform::Web &&
        detail::GameCodeBuilder::hasCode(project))
    {
        report(std::format("Building the game code ({})", plan.engine.configuration), 0.02f);
        detail::GameCodeBuilder builder(project, plan.engine.cmakeDirectory(), plan.engine.configuration);
        if (core::Result<void> built = builder.buildAndWait(); !built)
        {
            return std::unexpected(built.error());
        }
        library = detail::GameCodeBuilder::libraryPath(project, plan.engine.configuration);
    }
    // The C++ of a game for the web is linked with the engine into a web player of its own, and into one with threads
    // too for Thread Support.
    std::filesystem::path webProgram = plan.webPlayer;
    std::filesystem::path webThreadsProgram = plan.webThreadsPlayer;
    if (!plan.packageOnly && plan.platform == ExportPlatform::Web && !plan.webKit.empty())
    {
        report("Building the game code for the web", 0.02f);
        core::Result<std::filesystem::path> built =
            detail::GameCodeBuilder::buildForWeb(project, plan.webKit, plan.emsdk, "devex-player", cancel);
        if (!built)
        {
            return std::unexpected(built.error());
        }
        webProgram = std::move(*built);
        if (!plan.webThreadsKit.empty())
        {
            report("Building the game code for the web, with threads", 0.2f);
            built = detail::GameCodeBuilder::buildForWeb(project, plan.webThreadsKit, plan.emsdk, "devex-player-threads", cancel);
            if (!built)
            {
                return std::unexpected(built.error());
            }
            webThreadsProgram = std::move(*built);
        }
    }
    std::optional<std::filesystem::path> scripts;
    if (!plan.packageOnly && plan.managed)
    {
        report("Building the C# code", 0.2f);
        core::Result<std::filesystem::path> built =
            detail::buildManagedForExport(project, plan.engine.binDirectory(), library, project.cacheDirectory() / "export" / "csharp");
        if (!built)
        {
            return std::unexpected(built.error());
        }
        scripts = std::move(*built);
    }
    if (core::Result<void> running = checkCancelled(cancel); !running)
    {
        return std::unexpected(running.error());
    }

    // The scenes and every asset they need, found by following references.
    report("Gathering the assets", 0.4f);
    std::unordered_map<asset::AssetId, const ExportPlan::Asset*> byId;
    for (const ExportPlan::Asset& entry : plan.assets)
    {
        byId.emplace(entry.info.id, &entry);
    }
    struct Pending
    {
        asset::AssetId id;
        const ExportPlan::Asset* referrer = nullptr;
    };
    std::deque<Pending> pending;
    for (const asset::AssetId id : plan.scenes)
    {
        pending.push_back({id});
    }
    for (const asset::AssetId id : plan.includedAssets)
    {
        pending.push_back({id});
    }
    std::vector<const ExportPlan::Asset*> exported;
    std::unordered_set<asset::AssetId> seen;
    while (!pending.empty())
    {
        const Pending next = pending.front();
        pending.pop_front();
        if (!seen.insert(next.id).second)
        {
            continue;
        }
        const auto found = byId.find(next.id);
        if (found == byId.end())
        {
            if (!isBuiltin(next.id))
            {
                DEVEX_LOG_WARNING("{} refers to asset {}, which is not imported: it is not exported",
                                  next.referrer != nullptr ? next.referrer->info.name : std::string("The game"), next.id.uuid);
            }
            continue;
        }
        const ExportPlan::Asset& entry = *found->second;
        exported.push_back(&entry);
        if (entry.info.type == asset::AssetType::Texture)
        {
            continue;
        }
        const core::Result<std::vector<std::byte>> bytes = core::readBinaryFile(entry.artifact);
        core::Result<std::vector<asset::AssetId>> references =
            bytes ? assetReferences(entry.info.type, *bytes)
                  : core::Result<std::vector<asset::AssetId>>(std::unexpected(bytes.error()));
        if (!references)
        {
            return core::makeError(references.error().code, "cannot read {}: {}", entry.info.name, references.error().message);
        }
        for (const asset::AssetId reference : *references)
        {
            pending.push_back({reference, &entry});
        }
    }

    if (core::Result<void> prepared = prepareOutput(plan.output); !prepared)
    {
        return std::unexpected(prepared.error());
    }

    std::filesystem::path packagePath = plan.output / core::pathFromUtf8(plan.platform == ExportPlatform::Web ? std::string("game") : name);
    packagePath += asset::packageExtension;
    core::Result<asset::PackageWriter> writer = asset::PackageWriter::create(packagePath);
    if (!writer)
    {
        return std::unexpected(writer.error());
    }
    // The package names its startup scene, which stays the first scene whatever the project says.
    asset::Project settings = project;
    const auto startup = byId.find(plan.scenes.front());
    settings.startupScene = startup != byId.end() ? startup->second->path : std::string();
    settings.exportSettings = {};
    // The web draws with Compatibility, whatever the method of the project; its shaders are compiled for it below.
    const bool webShaders = plan.platform == ExportPlatform::Web && project.renderingMethod != asset::RenderingMethod::Compatibility;
    if (plan.platform == ExportPlatform::Web)
    {
        settings.renderingMethod = asset::RenderingMethod::Compatibility;
    }
    writer->setProject(settings);

    std::optional<asset::Image> icon;
    if (plan.icon)
    {
        if (core::Result<asset::Image> loaded = loadIcon(*plan.icon))
        {
            icon = std::move(*loaded);
            writer->setIcon({.width = icon->width, .height = icon->height, .rgba = icon->rgba});
        }
        else
        {
            DEVEX_LOG_WARNING("The game is exported without its icon: {}", loaded.error());
        }
    }

    // Converting textures for Android takes every core.
    std::optional<core::JobSystem> jobs;
    if (plan.platform == ExportPlatform::Android)
    {
        jobs.emplace(0);
    }
    for (std::size_t index = 0; index < exported.size(); ++index)
    {
        const ExportPlan::Asset& entry = *exported[index];
        report(std::format("Packing {}", entry.info.name), 0.5f + 0.35f * static_cast<float>(index) / static_cast<float>(exported.size()));
        core::Result<std::vector<std::byte>> bytes = core::readBinaryFile(entry.artifact);
        if (!bytes)
        {
            return std::unexpected(bytes.error());
        }
        if (plan.platform == ExportPlatform::Android && plan.androidConvertsTextures && entry.info.type == asset::AssetType::Texture)
        {
            bytes = androidTexture(plan.project, *bytes, *jobs);
            if (!bytes)
            {
                return std::unexpected(core::Error{bytes.error().code, std::format("{}: {}", entry.info.name, bytes.error().message)});
            }
        }
        if (webShaders && entry.info.type == asset::AssetType::Shader && !entry.path.empty())
        {
            bytes = webShader(project, entry);
            if (!bytes)
            {
                return std::unexpected(core::Error{bytes.error().code, std::format("{}: {}", entry.info.name, bytes.error().message)});
            }
        }
        if (core::Result<void> added = writer->add(entry.info, entry.path, *bytes); !added)
        {
            return std::unexpected(added.error());
        }
        if (core::Result<void> running = checkCancelled(cancel); !running)
        {
            return std::unexpected(running.error());
        }
    }
    const core::Result<asset::PackageStatistics> statistics = writer->finish();
    if (!statistics)
    {
        return std::unexpected(statistics.error());
    }

    ExportResult result{.output = plan.output, .assets = statistics->assets, .packageBytes = statistics->fileBytes};
    if (!plan.packageOnly && plan.platform == ExportPlatform::Web)
    {
        report("Copying the web player", 0.88f);
        if (core::Result<void> copied = copyWebPlayer(plan.webPlayer, webProgram, webThreadsProgram, plan.output, project.name); !copied)
        {
            return std::unexpected(copied.error());
        }
    }
    else if (!plan.packageOnly)
    {
        report("Copying the engine", 0.88f);
        core::Result<std::filesystem::path> executable = copyEngine(plan, name, library);
        if (!executable)
        {
            return std::unexpected(executable.error());
        }
        result.executable = std::move(*executable);
        if (scripts)
        {
            report("Copying .NET", 0.92f);
            if (core::Result<void> copied = copyDotnet(plan, *scripts); !copied)
            {
                return std::unexpected(copied.error());
            }
        }
        const TargetSystem target = targetOf(plan);
        if (target.windows && icon)
        {
            if (core::Result<void> set = setIcon(result.executable, *icon); !set)
            {
                DEVEX_LOG_WARNING("The executable keeps the default icon: {}", set.error());
            }
        }
        if (target.desktopFiles)
        {
            if (core::Result<void> written = writeDesktopFiles(plan.output, name, project, icon); !written)
            {
                return std::unexpected(written.error());
            }
        }
    }
    if (core::Result<void> marked = core::writeTextFile(
            plan.output / exportMarker,
            std::format("{} exported with Devex {} ({}), from {}\n", project.name, core::version(), plan.engine.configuration,
                        core::toUtf8(project.file)));
        !marked)
    {
        return std::unexpected(marked.error());
    }
    if (!plan.webArchive.empty() && !plan.packageOnly)
    {
        report("Packing the game", 0.96f);
        if (core::Result<void> zipped = asset::writeZip(plan.output, plan.webArchive); !zipped)
        {
            return std::unexpected(zipped.error());
        }
        result.archive = plan.webArchive;
    }
    if (!plan.archive.empty() && !plan.packageOnly)
    {
        report("Packing the game", 0.96f);
        core::Result<std::filesystem::path> archive = detail::packGame(plan.output, name, plan.archive);
        if (!archive)
        {
            return std::unexpected(archive.error());
        }
        result.archive = std::move(*archive);
        result.output = result.archive.parent_path();
        result.executable.clear();
    }
    result.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    report("Exported", 1.0f);
    return result;
}

int exportFromCommandLine(std::span<const std::string_view> arguments, const std::filesystem::path& binDirectory)
{
    constexpr std::string_view usage = "usage: devex-editor --export <project.dvxproj> [--output <folder>] "
                                       "[--configuration <Release|Debug>] [--platform <desktop|windows|linux|android|web>] "
                                       "[--abi <arm64-v8a|armeabi-v7a|x86_64>]... [--format <apk|aab>] [--release] [--install] [--package-only]";
    if (arguments.size() < 2 || arguments.front() != "--export")
    {
        DEVEX_LOG_ERROR("{}", usage);
        return 2;
    }
    std::optional<std::filesystem::path> output;
    std::optional<std::string> configuration;
    ExportPlatform platform = ExportPlatform::Desktop;
    std::vector<std::string> abis;
    std::optional<std::string> format;
    bool release = false;
    bool install = false;
    bool packageOnly = false;
    for (std::size_t index = 2; index < arguments.size(); ++index)
    {
        if (index + 1 < arguments.size() && arguments[index] == "--output")
        {
            output = core::pathFromUtf8(arguments[++index]);
        }
        else if (index + 1 < arguments.size() && arguments[index] == "--configuration")
        {
            configuration = std::string(arguments[++index]);
        }
        else if (index + 1 < arguments.size() && arguments[index] == "--abi")
        {
            abis.emplace_back(arguments[++index]);
        }
        else if (index + 1 < arguments.size() && arguments[index] == "--format")
        {
            format = std::string(arguments[++index]);
        }
        else if (arguments[index] == "--release")
        {
            release = true;
        }
        else if (arguments[index] == "--install")
        {
            install = true;
        }
        else if (arguments[index] == "--package-only")
        {
            packageOnly = true;
        }
        else if (index + 1 < arguments.size() && arguments[index] == "--platform" && isExportPlatformName(arguments[index + 1]))
        {
            const std::string_view chosen = arguments[++index];
            if (chosen == "android")
            {
                platform = ExportPlatform::Android;
            }
            else if (chosen == "web")
            {
                platform = ExportPlatform::Web;
            }
            else if (!asset::otherDesktopSystem().empty() && chosen == asset::otherDesktopSystem())
            {
                platform = ExportPlatform::OtherDesktop;
            }
            else
            {
                platform = ExportPlatform::Desktop;
            }
        }
        else
        {
            DEVEX_LOG_ERROR("Unknown argument '{}'\n{}", arguments[index], usage);
            return 2;
        }
    }

    const core::Result<asset::Project> project = asset::loadProject(core::pathFromUtf8(arguments[1]));
    if (!project)
    {
        DEVEX_LOG_ERROR("Cannot open the project: {}", project.error());
        return 1;
    }
    // The tools chosen in the settings of the editor, as the editor uses them.
    platform::loadExportToolPaths();
    core::JobSystem jobs(0);
    core::Result<std::unique_ptr<asset::AssetDatabase>> database =
        asset::AssetDatabase::open(*project, jobs, {.watchFiles = false});
    if (!database)
    {
        DEVEX_LOG_ERROR("Cannot open the assets of {}: {}", project->name, database.error());
        return 1;
    }
    DEVEX_LOG_INFO("Importing the assets of {}...", project->name);
    (*database)->waitForImports();
    static_cast<void>((*database)->update());

    const std::vector<EngineBuild> builds = findEngineBuilds(binDirectory);
    const std::string wanted = configuration.value_or(project->exportSettings.configuration);
    const std::optional<EngineBuild> engine = findEngineBuild(builds, wanted);
    if (!engine)
    {
        std::string available;
        for (const EngineBuild& build : builds)
        {
            available += std::format("{}{} ({})", available.empty() ? "" : ", ", build.configuration, build.name);
        }
        DEVEX_LOG_ERROR("No {} build of the engine next to this one; available: {}", wanted,
                        available.empty() ? "none" : available);
        return 1;
    }
    core::Result<ExportPlan> plan = planExport(**database, *engine);
    if (!plan)
    {
        DEVEX_LOG_ERROR("Cannot export {}: {}", project->name, plan.error());
        return 1;
    }
    if (output)
    {
        std::error_code error;
        const std::filesystem::path absolute = std::filesystem::absolute(*output, error);
        plan->output = (error ? *output : absolute).lexically_normal();
    }
    plan->platform = platform;
    plan->packageOnly = plan->packageOnly || packageOnly;
    if (platform == ExportPlatform::OtherDesktop)
    {
        if (core::Result<void> prepared = prepareOtherDesktopExport(*plan, binDirectory, plan->packageOnly ? plan->output : output); !prepared)
        {
            DEVEX_LOG_ERROR("Cannot export {}: {}", project->name, prepared.error());
            return 1;
        }
    }
    if (platform == ExportPlatform::Web && !plan->packageOnly)
    {
        if (core::Result<void> prepared = prepareWebExport(*plan, binDirectory, output); !prepared)
        {
            DEVEX_LOG_ERROR("Cannot export {}: {}", project->name, prepared.error());
            return 1;
        }
    }
    if (platform == ExportPlatform::Android && !plan->packageOnly)
    {
        asset::AndroidExportSettings& android = plan->project.exportSettings.android;
        if (!abis.empty())
        {
            android.arm64 = std::ranges::contains(abis, "arm64-v8a");
            android.arm32 = std::ranges::contains(abis, "armeabi-v7a");
            android.x86_64 = std::ranges::contains(abis, "x86_64");
        }
        android.format = format.value_or(android.format);
        android.release = android.release || release;
        android.install = android.install || install;
        const std::filesystem::path chosen = plan->output;
        if (core::Result<void> prepared = prepareAndroidExport(*plan, binDirectory); !prepared)
        {
            DEVEX_LOG_ERROR("Cannot export {}: {}", project->name, prepared.error());
            return 1;
        }
        if (output)
        {
            plan->output = chosen;
        }
    }

    std::string lastStep;
    const core::Result<ExportResult> result = exportGame(*plan, [&lastStep](const ExportProgress& step) {
        // Packing reports every asset: those become one line, the other steps print once each.
        const std::string kind = step.step.starts_with("Packing ") ? "Packing" : step.step;
        if (kind != lastStep)
        {
            lastStep = kind;
            DEVEX_LOG_INFO("[{:3.0f}%] {}", step.fraction * 100.0f, step.step);
        }
    });
    if (!result)
    {
        DEVEX_LOG_ERROR("Cannot export {}: {}", project->name, result.error());
        return 1;
    }
    DEVEX_LOG_INFO("Exported {} to {} in {:.1f} s: {} assets, {:.1f} MB", project->name, core::toUtf8(result->output),
                   result->seconds, result->assets, static_cast<double>(result->packageBytes) / (1024.0 * 1024.0));
    return 0;
}

} // namespace devex::runtime
