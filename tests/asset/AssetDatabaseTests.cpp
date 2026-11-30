#include <devex/asset/Artifact.hpp>
#include <devex/asset/import/AssetDatabase.hpp>
#include <devex/asset/import/MetaFile.hpp>
#include <devex/core/File.hpp>
#include <devex/core/JobSystem.hpp>
#include <devex/core/Uuid.hpp>
#include <devex/platform/InputSource.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

using devex::asset::AssetChange;
using devex::asset::AssetDatabase;
using devex::asset::AssetEvent;
using devex::asset::AssetId;
using devex::asset::AssetType;
using devex::asset::ImportStatus;

namespace {

const std::filesystem::path dataDirectory{DEVEX_TEST_DATA_DIRECTORY};

// A project in a temporary directory, removed at the end of the test.
class TemporaryProject
{
public:
    TemporaryProject()
        : m_root(std::filesystem::temp_directory_path() /
                 ("devex-project-" + devex::core::Uuid::generate().toString()))
    {
        project = *devex::asset::createProject(m_root, "Test");
    }

    ~TemporaryProject()
    {
        std::error_code ignored;
        std::filesystem::remove_all(m_root, ignored);
    }

    TemporaryProject(const TemporaryProject&) = delete;
    TemporaryProject& operator=(const TemporaryProject&) = delete;

    [[nodiscard]] std::filesystem::path assets() const
    {
        return project.assetsDirectory();
    }

    void write(const std::string& relative, std::string_view text) const
    {
        REQUIRE(devex::core::writeTextFile(assets() / relative, text));
    }

    void copy(const std::filesystem::path& source, const std::string& relative) const
    {
        std::filesystem::create_directories((assets() / relative).parent_path());
        std::filesystem::copy_file(source, assets() / relative,
                                   std::filesystem::copy_options::overwrite_existing);
    }

    devex::asset::Project project;

private:
    std::filesystem::path m_root;
};

[[nodiscard]] std::vector<AssetEvent> settle(AssetDatabase& database)
{
    database.waitForImports();
    return database.update();
}

[[nodiscard]] bool contains(const std::vector<AssetEvent>& events, AssetId id, AssetChange change)
{
    return std::ranges::any_of(events, [&](const AssetEvent& event) {
        return event.id == id && event.change == change;
    });
}

constexpr std::string_view redMaterial = "[material format=1]\nbase_color = vec4(1, 0, 0, 1)\n";
constexpr std::string_view blueMaterial = "[material format=1]\nbase_color = vec4(0, 0, 1, 1)\n";

TEST_CASE("Database revisions invalidate UI snapshots for imports folders and project settings",
          "[asset][database][filesystem]")
{
    TemporaryProject project;
    project.write("surface.dvxmat", redMaterial);
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database);
    const auto importing = (*database)->revision();
    (void)settle(**database);
    CHECK((*database)->revision() > importing);
    const auto steady = (*database)->revision();
    CHECK((*database)->sources().front().status == ImportStatus::Ready);
    CHECK((*database)->update().empty());
    CHECK((*database)->revision() == steady);

    std::filesystem::create_directories(project.assets() / "Empty");
    (*database)->refresh();
    CHECK((*database)->revision() > steady);
    CHECK(std::ranges::contains((*database)->folders(), "res://assets/Empty"));
    const auto folders = (*database)->revision();
    REQUIRE((*database)->reimport((*database)->sources().front().id));
    CHECK((*database)->revision() > folders);
    const auto queued = (*database)->revision();
    (void)settle(**database);
    CHECK((*database)->revision() > queued);

    auto settings = (*database)->project();
    settings.name = "Renamed";
    const auto beforeSettings = (*database)->revision();
    REQUIRE((*database)->updateProject(settings));
    CHECK((*database)->revision() > beforeSettings);
}

} // namespace

TEST_CASE("New project files stay in their content root and preserve occupied names", "[asset][filesystem]")
{
    using devex::asset::ContentRoot;
    TemporaryProject fixture;
    const auto& project = fixture.project;
    std::filesystem::create_directories(project.codeDirectory() / "Gameplay" / "Actors");
    std::filesystem::create_directories(fixture.assets() / "Tiles");
    const auto script = project.newFilePath("res://code/Gameplay/Actors", "Player.cs", ContentRoot::Code);
    REQUIRE(script);
    CHECK(*script == project.codeDirectory() / "Gameplay/Actors/Player.cs");
    CHECK(project.newFilePath("res://assets/Tiles", "World tiles.dvxtileset", ContentRoot::Assets));
    for (const auto* folder : {"res://", "res://assets", "res://code/../../outside", "res://code/../assets", "res://codeMissing", "res://code/Missing"})
    {
        CAPTURE(folder);
        CHECK_FALSE(project.newFilePath(folder, "Player.cs", ContentRoot::Code));
    }
    for (const auto* folder : {"obj", "bin", ".hidden", "Gameplay/obj"})
    {
        std::filesystem::create_directories(project.codeDirectory() / folder);
        CAPTURE(folder);
        CHECK_FALSE(project.newFilePath(std::string("res://code/") + folder, "Player.cs", ContentRoot::Code));
    }
    for (const auto* name : {"", "../Escape.cs", "Nested/Player.cs", "Nested\\Player.cs", "C:Player.cs", ".Hidden.cs", "CON.cs", "lpt1.cs", "Player.cs.", "Player.cs ", "Bad?.cs"})
    {
        CAPTURE(name);
        CHECK_FALSE(project.newFilePath("res://code", name, ContentRoot::Code));
    }
    REQUIRE(devex::core::writeTextFile(*script, "// keep this source\n"));
    const auto duplicate = project.newFilePath("res://code/Gameplay/Actors", "Player.cs", ContentRoot::Code);
    REQUIRE_FALSE(duplicate);
    CHECK(duplicate.error().code == devex::core::ErrorCode::AlreadyExists);
    CHECK(*devex::core::readTextFile(*script) == "// keep this source\n");
    fixture.write("Tiles/World.dvxtileset.dvxmeta", "existing metadata");
    CHECK_FALSE(project.newFilePath("res://assets/Tiles", "World.dvxtileset", ContentRoot::Assets));
    CHECK_FALSE(project.newFilePath("res://code", "World.dvxtileset", ContentRoot::Assets));
}

TEST_CASE("New project files reject a directory link leaving code", "[asset][filesystem]")
{
    TemporaryProject fixture;
    const auto link = fixture.project.codeDirectory() / "Outside";
    std::error_code error;
    std::filesystem::create_directory_symlink(fixture.assets(), link, error);
    if (error)
    {
        SKIP("Creating directory links is not permitted on this machine.");
    }
    CHECK_FALSE(fixture.project.newFilePath("res://code/Outside", "Escaped.cs", devex::asset::ContentRoot::Code));
    CHECK_FALSE(std::filesystem::exists(fixture.assets() / "Escaped.cs"));
}

TEST_CASE("Asset folders include empty directories and track external changes", "[asset][database][filesystem]")
{
    TemporaryProject project;
    std::filesystem::create_directories(project.assets() / "Empty" / "Nested");
    std::filesystem::create_directories(project.assets() / ".hidden" / "Nested");
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database);
    CHECK(std::ranges::contains((*database)->folders(), "res://assets"));
    CHECK(std::ranges::contains((*database)->folders(), "res://assets/Empty"));
    CHECK(std::ranges::contains((*database)->folders(), "res://assets/Empty/Nested"));
    CHECK_FALSE(std::ranges::contains((*database)->folders(), "res://assets/.hidden"));
    std::filesystem::remove(project.assets() / "Empty" / "Nested");
    std::filesystem::create_directories(project.assets() / "New");
    (*database)->refresh();
    CHECK_FALSE(std::ranges::contains((*database)->folders(), "res://assets/Empty/Nested"));
    CHECK(std::ranges::contains((*database)->folders(), "res://assets/Empty"));
    CHECK(std::ranges::contains((*database)->folders(), "res://assets/New"));
}

TEST_CASE("Watched empty folders appear and disappear without an explicit refresh", "[asset][database][filesystem][noweb]")
{
    TemporaryProject project;
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = true, .settleTime = std::chrono::milliseconds(20)});
    REQUIRE(database);
    const auto waitForFolder = [&](bool exists) {
        for (int attempt = 0; attempt < 200; ++attempt)
        {
            static_cast<void>((*database)->update());
            if (std::ranges::contains((*database)->folders(), "res://assets/Empty") == exists)
            {
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        return false;
    };
    std::filesystem::create_directory(project.assets() / "Empty");
    REQUIRE(waitForFolder(true));
    std::filesystem::remove(project.assets() / "Empty");
    CHECK(waitForFolder(false));
}

TEST_CASE("Deleting project content removes metadata and imports and keeps sibling files", "[asset][database][filesystem]")
{
    TemporaryProject project;
    project.write("Group/red.dvxmat", redMaterial);
    project.write("Group/notes.txt", "Also removed with the folder");
    project.write("GroupSibling/keep.dvxmat", blueMaterial);
    std::filesystem::create_directories(project.assets() / "Group" / "Empty");
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database);
    static_cast<void>(settle(**database));
    const auto id = (*database)->findByPath("res://assets/Group/red.dvxmat");
    REQUIRE(id);
    const auto artifact = (*database)->artifactPath(*id);
    SECTION("One source file")
    {
        REQUIRE((*database)->removePath("res://assets/Group/red.dvxmat"));
        CHECK(std::filesystem::exists(project.assets() / "Group/notes.txt"));
        CHECK(std::ranges::contains((*database)->folders(), "res://assets/Group"));
    }
    SECTION("The whole folder")
    {
        REQUIRE((*database)->removePath("res://assets/Group"));
        CHECK_FALSE(std::filesystem::exists(project.assets() / "Group"));
        CHECK_FALSE(std::ranges::contains((*database)->folders(), "res://assets/Group"));
        CHECK_FALSE(std::ranges::contains((*database)->folders(), "res://assets/Group/Empty"));
    }
    CHECK_FALSE(std::filesystem::exists(project.assets() / "Group/red.dvxmat"));
    CHECK_FALSE(std::filesystem::exists(project.assets() / "Group/red.dvxmat.dvxmeta"));
    CHECK_FALSE(std::filesystem::exists(artifact));
    CHECK_FALSE((*database)->findByPath("res://assets/Group/red.dvxmat"));
    CHECK(contains((*database)->update(), *id, AssetChange::Removed));
    CHECK(std::filesystem::exists(project.assets() / "GroupSibling/keep.dvxmat"));
    CHECK((*database)->findByPath("res://assets/GroupSibling/keep.dvxmat"));
}

TEST_CASE("Deleting code and empty folders preserves project roots", "[asset][database][filesystem]")
{
    TemporaryProject project;
    REQUIRE(devex::core::writeTextFile(project.project.codeDirectory() / "Scripts/Test.cs", "// code"));
    std::filesystem::create_directories(project.assets() / "Empty");
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database);
    REQUIRE((*database)->removePath("res://code/Scripts/Test.cs"));
    CHECK_FALSE(std::filesystem::exists(project.project.codeDirectory() / "Scripts/Test.cs"));
    REQUIRE((*database)->removePath("res://code/Scripts"));
    REQUIRE((*database)->removePath("res://assets/Empty"));
    CHECK(std::filesystem::is_directory(project.assets()));
    CHECK(std::filesystem::is_directory(project.project.codeDirectory()));
    CHECK(std::filesystem::exists(project.project.file));
}

TEST_CASE("Deleting content rejects roots and paths outside content folders", "[asset][database][filesystem]")
{
    TemporaryProject project;
    project.write("keep.dvxmat", redMaterial);
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database);
    for (const auto path : {"res://", "res://assets", "res://assets/", "res://code", "res://assets/..",
                            "res://assets/../../outside", "res://assets2", "res://.devex", "assets/keep.dvxmat"})
    {
        CAPTURE(path);
        CHECK_FALSE((*database)->removePath(path));
    }
    CHECK(std::filesystem::exists(project.assets() / "keep.dvxmat"));
    CHECK(std::filesystem::exists(project.project.file));
}

TEST_CASE("Deleting a source during its import does not bring it back", "[asset][database][filesystem]")
{
    TemporaryProject project;
    project.copy(dataDirectory / "checker.png", "checker.png");
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database);
    const auto removed = (*database)->removePath("res://assets/checker.png");
    INFO((removed ? "Deleted" : removed.error().message));
    REQUIRE(removed);
    static_cast<void>(settle(**database));
    CHECK((*database)->assets().empty());
    CHECK((*database)->sources().empty());
    CHECK_FALSE(std::filesystem::exists(project.assets() / "checker.png.dvxmeta"));
}

TEST_CASE("Deleting linked content cannot remove files outside the content folder", "[asset][database][filesystem]")
{
    TemporaryProject project;
    REQUIRE(devex::core::writeTextFile(project.project.root / "Protected/keep.txt", "keep"));
    std::error_code error;
    std::filesystem::create_directory_symlink(project.project.root / "Protected", project.assets() / "Link", error);
    if (error)
    {
        SKIP("Creating symbolic links is unavailable on this system");
    }
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database);
    CHECK_FALSE((*database)->removePath("res://assets/Link"));
    CHECK_FALSE((*database)->removePath("res://assets/Link/keep.txt"));
    CHECK(std::filesystem::exists(project.project.root / "Protected/keep.txt"));
}

TEST_CASE("Moving project content keeps identifiers, imports and the paths of the project", "[asset][database][filesystem]")
{
    TemporaryProject project;
    project.write("Group/red.dvxmat", redMaterial);
    project.write("Group/notes.txt", "Moves with the folder");
    project.write("Sibling/keep.dvxmat", blueMaterial);
    std::filesystem::create_directories(project.assets() / "Other");
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database);
    static_cast<void>(settle(**database));
    const auto id = (*database)->findByPath("res://assets/Group/red.dvxmat");
    REQUIRE(id);
    devex::asset::Project settings = (*database)->project();
    settings.startupScene = "res://assets/Group/red.dvxmat";
    settings.exportSettings.scenes = {"res://assets/Group/red.dvxmat", "res://assets/Sibling/keep.dvxmat"};
    settings.exportSettings.includeFolders = {"res://assets/Group", "res://assets/GroupSibling"};
    REQUIRE((*database)->updateProject(settings));

    SECTION("A file renamed in its folder")
    {
        const auto moved = (*database)->movePath("res://assets/Group/red.dvxmat", "res://assets/Group", "crimson.dvxmat");
        REQUIRE(moved);
        CHECK(*moved == "res://assets/Group/crimson.dvxmat");
        CHECK(std::filesystem::exists(project.assets() / "Group/crimson.dvxmat.dvxmeta"));
        CHECK_FALSE(std::filesystem::exists(project.assets() / "Group/red.dvxmat"));
        CHECK_FALSE(std::filesystem::exists(project.assets() / "Group/red.dvxmat.dvxmeta"));
        CHECK((*database)->project().startupScene == "res://assets/Group/crimson.dvxmat");
        CHECK((*database)->project().exportSettings.scenes.front() == "res://assets/Group/crimson.dvxmat");
        CHECK((*database)->project().exportSettings.includeFolders.front() == "res://assets/Group");
    }
    SECTION("A folder moved into another")
    {
        const auto moved = (*database)->movePath("res://assets/Group", "res://assets/Other", "Group");
        REQUIRE(moved);
        CHECK(*moved == "res://assets/Other/Group");
        CHECK(std::filesystem::exists(project.assets() / "Other/Group/notes.txt"));
        CHECK(std::ranges::contains((*database)->folders(), "res://assets/Other/Group"));
        CHECK_FALSE(std::ranges::contains((*database)->folders(), "res://assets/Group"));
        CHECK((*database)->project().startupScene == "res://assets/Other/Group/red.dvxmat");
        CHECK((*database)->project().exportSettings.includeFolders ==
              std::vector<std::string>{"res://assets/Other/Group", "res://assets/GroupSibling"});
        CHECK((*database)->project().exportSettings.scenes.back() == "res://assets/Sibling/keep.dvxmat");
    }
    // The source keeps its identifier and its import, and the project file says where it went.
    CHECK((*database)->pendingImports() == 0);
    const auto moved = (*database)->sourceOf(*id);
    REQUIRE(moved);
    CHECK((*database)->findByPath(moved->path) == id);
    CHECK((*database)->loadArtifact(*id).has_value());
    CHECK_FALSE(contains((*database)->update(), *id, AssetChange::Removed));
    const auto reloaded = devex::asset::loadProject(project.project.file);
    REQUIRE(reloaded);
    CHECK(reloaded->startupScene == moved->path);
}

TEST_CASE("Autoload scenes follow FileSystem file and folder moves",
          "[asset][database][filesystem][globals]")
{
    TemporaryProject project;
    project.write("Globals/State.dvxscene",
                  "[scene format=1]\n[entity uuid=\"2ac185db-df99-46c4-8fbe-3610b9a2e3b7\" "
                  "name=\"State\"]\n");
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database);
    static_cast<void>(settle(**database));
    auto settings = (*database)->project();
    settings.globals = {{"State", "res://assets/Globals/State.dvxscene"},
                        {"Disabled", "res://assets/Globals/Music.dvxscene", false}};
    REQUIRE((*database)->updateProject(settings));
    REQUIRE((*database)->movePath("res://assets/Globals/State.dvxscene", "res://assets/Globals",
                                  "GameState.dvxscene"));
    CHECK((*database)->project().globals[0].path == "res://assets/Globals/GameState.dvxscene");
    REQUIRE((*database)->movePath("res://assets/Globals", "res://assets", "Shared"));
    const auto& globals = (*database)->project().globals;
    CHECK(globals[0].path == "res://assets/Shared/GameState.dvxscene");
    CHECK(globals[1].path == "res://assets/Shared/Music.dvxscene");
    const auto reloaded = devex::asset::loadProject(project.project.file);
    REQUIRE(reloaded);
    CHECK(reloaded->globals == globals);
}

TEST_CASE("Moving content refuses used names, its own folders and the other content root", "[asset][database][filesystem]")
{
    TemporaryProject project;
    project.write("a.dvxmat", redMaterial);
    project.write("b.dvxmat", blueMaterial);
    std::filesystem::create_directories(project.assets() / "Folder" / "Sub");
    REQUIRE(devex::core::writeTextFile(project.project.codeDirectory() / "Player.cs", "// code"));
    std::filesystem::create_directories(project.project.codeDirectory() / "Actors");
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database);
    static_cast<void>(settle(**database));
    const auto id = (*database)->findByPath("res://assets/a.dvxmat");
    REQUIRE(id);

    const auto used = (*database)->movePath("res://assets/a.dvxmat", "res://assets", "b.dvxmat");
    REQUIRE_FALSE(used);
    CHECK(used.error().code == devex::core::ErrorCode::AlreadyExists);
    CHECK_FALSE((*database)->movePath("res://assets/Folder", "res://assets/Folder/Sub", "Folder"));
    CHECK_FALSE((*database)->movePath("res://assets/Folder", "res://assets/Folder", "Copy"));
    CHECK_FALSE((*database)->movePath("res://assets/a.dvxmat", "res://code", "a.dvxmat"));
    CHECK_FALSE((*database)->movePath("res://code/Player.cs", "res://assets", "Player.cs"));
    for (const auto path : {"res://", "res://assets", "res://code", "res://.devex", "res://assets/missing.dvxmat"})
    {
        CAPTURE(path);
        CHECK_FALSE((*database)->movePath(path, "res://assets/Folder", "Moved"));
    }
    for (const auto name : {"", "../a.dvxmat", "Sub/a.dvxmat", "a?.dvxmat"})
    {
        CAPTURE(name);
        CHECK_FALSE((*database)->movePath("res://assets/a.dvxmat", "res://assets/Folder", name));
    }
    CHECK(std::filesystem::exists(project.assets() / "a.dvxmat"));
    CHECK(std::filesystem::exists(project.assets() / "b.dvxmat"));

    // The code moves inside the code, and a name changes its case.
    REQUIRE((*database)->movePath("res://code/Player.cs", "res://code/Actors", "Hero.cs"));
    CHECK(std::filesystem::exists(project.project.codeDirectory() / "Actors/Hero.cs"));
    const auto renamed = (*database)->movePath("res://assets/a.dvxmat", "res://assets", "A.dvxmat");
    INFO((renamed ? *renamed : renamed.error().message));
    REQUIRE(renamed);
    CHECK(*renamed == "res://assets/A.dvxmat");
    std::vector<std::string> names;
    for (const auto& entry : std::filesystem::directory_iterator(project.assets()))
    {
        names.push_back(entry.path().filename().string());
    }
    CHECK(std::ranges::contains(names, "A.dvxmat"));
    CHECK(std::ranges::contains(names, "A.dvxmat.dvxmeta"));
    CHECK((*database)->findByPath("res://assets/A.dvxmat") == id);
}

TEST_CASE("New files get a .dvxmeta and are imported in the background", "[asset][database][noweb]")
{
    TemporaryProject project;
    project.write("materials/red.dvxmat", redMaterial);
    project.copy(dataDirectory / "checker.png", "textures/checker.png");
    project.write("notes.txt", "not an asset");
    devex::core::JobSystem jobs(2);

    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database.has_value());
    const std::vector<AssetEvent> events = settle(**database);

    REQUIRE((*database)->sources().size() == 2);
    const auto material = (*database)->findByPath("res://assets/materials/red.dvxmat");
    const auto texture = (*database)->findByPath("res://assets/textures/checker.png");
    REQUIRE(material.has_value());
    REQUIRE(texture.has_value());
    CHECK(contains(events, *material, AssetChange::Imported));
    CHECK(contains(events, *texture, AssetChange::Imported));
    CHECK(std::filesystem::exists(project.assets() / "textures/checker.png.dvxmeta"));
    CHECK_FALSE(std::filesystem::exists(project.assets() / "notes.txt.dvxmeta"));

    CHECK((*database)->find(*texture)->type == AssetType::Texture);
    CHECK((*database)->sourceOf(*texture)->status == ImportStatus::Ready);
    const auto bytes = (*database)->loadArtifact(*material);
    REQUIRE(bytes.has_value());
    CHECK(devex::asset::decodeMaterial(*bytes)->baseColorFactor == devex::math::Vec4{1, 0, 0, 1});
}

TEST_CASE("A new texture follows the filter of the project, and imports again when it changes", "[asset][database][noweb]")
{
    TemporaryProject project;
    project.copy(dataDirectory / "checker.png", "follows.png");
    project.copy(dataDirectory / "checker.png", "smooth.png");
    devex::core::JobSystem jobs(2);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database.has_value());
    static_cast<void>(settle(**database));
    // One texture keeps its own filter, as those imported before the project had one.
    const std::filesystem::path smoothMeta = project.assets() / "smooth.png.dvxmeta";
    devex::core::Result<devex::asset::MetaFile> meta = devex::asset::parseMetaFile(*devex::core::readTextFile(smoothMeta));
    REQUIRE(meta.has_value());
    for (devex::serialization::TextProperty& option : meta->options)
    {
        if (option.key == "filter")
        {
            option.value = devex::serialization::TextValue(std::string("linear"));
        }
    }
    REQUIRE(devex::core::writeTextFile(smoothMeta, devex::asset::writeMetaFile(*meta)));
    (*database)->refresh();
    static_cast<void>(settle(**database));
    CHECK(devex::core::readTextFile(project.assets() / "follows.png.dvxmeta")->find("filter = \"project\"") != std::string::npos);

    const auto filterOf = [&](const char* path) {
        const auto id = (*database)->findByPath(path);
        REQUIRE(id.has_value());
        const auto bytes = (*database)->loadArtifact(*id);
        REQUIRE(bytes.has_value());
        const auto texture = devex::asset::decodeTexture(*bytes);
        REQUIRE(texture.has_value());
        return texture->filter;
    };
    CHECK(filterOf("res://assets/follows.png") == devex::asset::TextureFilter::Linear);

    // Pixel art: the textures that follow the project take the nearest pixel; the other keeps blending.
    devex::asset::Project nearest = (*database)->project();
    nearest.rendering.nearestTextures = true;
    REQUIRE((*database)->updateProject(nearest));
    static_cast<void>(settle(**database));
    CHECK(filterOf("res://assets/follows.png") == devex::asset::TextureFilter::Nearest);
    CHECK(filterOf("res://assets/smooth.png") == devex::asset::TextureFilter::Linear);
}

TEST_CASE("The cache avoids importing unchanged files again", "[asset][database]")
{
    TemporaryProject project;
    project.write("red.dvxmat", redMaterial);
    devex::core::JobSystem jobs(1);
    AssetId id;
    {
        auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
        REQUIRE(database.has_value());
        static_cast<void>(settle(**database));
        id = *(*database)->findByPath("res://assets/red.dvxmat");
    }

    auto reopened = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(reopened.has_value());
    CHECK((*reopened)->pendingImports() == 0);
    // Cached assets are available immediately, with the identifier kept in the .dvxmeta.
    REQUIRE((*reopened)->find(id) != nullptr);
    CHECK((*reopened)->loadArtifact(id).has_value());
}

TEST_CASE("Changed files are imported again under the same identifiers", "[asset][database]")
{
    TemporaryProject project;
    project.write("color.dvxmat", redMaterial);
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database.has_value());
    static_cast<void>(settle(**database));
    const AssetId id = *(*database)->findByPath("res://assets/color.dvxmat");

    // The size differs, so the change is seen even within the file time resolution.
    project.write("color.dvxmat", std::string(blueMaterial) + "# changed\n");
    (*database)->refresh();
    const std::vector<AssetEvent> events = settle(**database);

    CHECK(contains(events, id, AssetChange::Imported));
    CHECK(devex::asset::decodeMaterial(*(*database)->loadArtifact(id))->baseColorFactor ==
          devex::math::Vec4{0, 0, 1, 1});

    // A forced import reports the asset again even without a change.
    REQUIRE((*database)->reimport(id));
    CHECK(contains(settle(**database), id, AssetChange::Imported));
}

TEST_CASE("Deleted files remove their assets but keep their .dvxmeta", "[asset][database]")
{
    TemporaryProject project;
    project.copy(dataDirectory / "triangle.gltf", "models/triangle.gltf");
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database.has_value());
    static_cast<void>(settle(**database));

    const AssetId model = *(*database)->findByPath("res://assets/models/triangle.gltf");
    const std::vector<AssetId> assets = (*database)->sourceOf(model)->assets;
    REQUIRE(assets.size() == 2);
    const std::filesystem::path artifact = (*database)->artifactPath(assets[1]);
    CHECK(std::filesystem::exists(artifact));

    std::filesystem::remove(project.assets() / "models/triangle.gltf");
    (*database)->refresh();
    const std::vector<AssetEvent> events = settle(**database);

    CHECK(contains(events, model, AssetChange::Removed));
    CHECK(contains(events, assets[1], AssetChange::Removed));
    CHECK((*database)->find(assets[1]) == nullptr);
    CHECK_FALSE(std::filesystem::exists(artifact));
    // Restoring the file finds its identifiers again.
    CHECK(std::filesystem::exists(project.assets() / "models/triangle.gltf.dvxmeta"));
    project.copy(dataDirectory / "triangle.gltf", "models/triangle.gltf");
    (*database)->refresh();
    static_cast<void>(settle(**database));
    CHECK((*database)->sourceOf(model)->assets == assets);
}

TEST_CASE("A file copied with its .dvxmeta receives new identifiers", "[asset][database]")
{
    TemporaryProject project;
    project.write("a.dvxmat", redMaterial);
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database.has_value());
    static_cast<void>(settle(**database));
    const AssetId original = *(*database)->findByPath("res://assets/a.dvxmat");

    std::filesystem::copy_file(project.assets() / "a.dvxmat", project.assets() / "b.dvxmat");
    std::filesystem::copy_file(project.assets() / "a.dvxmat.dvxmeta",
                               project.assets() / "b.dvxmat.dvxmeta");
    (*database)->refresh();
    static_cast<void>(settle(**database));

    const auto copy = (*database)->findByPath("res://assets/b.dvxmat");
    REQUIRE(copy.has_value());
    CHECK(*copy != original);
    CHECK((*database)->findByPath("res://assets/a.dvxmat") == original);
}

TEST_CASE("Project settings are saved and read back", "[asset][project]")
{
    TemporaryProject project;
    CHECK(project.project.startupScene.empty());
    CHECK(project.project.file.filename() == "Test.dvxproj");
    CHECK(project.project.codeDirectory() == project.project.root / "code");

    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database.has_value());
    devex::asset::Project changed = (*database)->project();
    changed.startupScene = "res://assets/scenes/Main.dvxscene";
    REQUIRE((*database)->updateProject(changed));
    CHECK((*database)->project().startupScene == "res://assets/scenes/Main.dvxscene");

    // Every setting is saved, but the project stays where the database found it.
    devex::asset::Project edited = (*database)->project();
    edited.physics.gravity = {0.0f, -1.0f, 0.0f};
    edited.window.maxFrameRate = 30;
    edited.exportSettings.configuration = "Debug";
    edited.exportSettings.showTerminal = true;
    edited.exportSettings.otherOutput = "far/away";
    edited.root = project.project.root / "elsewhere";
    REQUIRE((*database)->updateProject(edited));
    CHECK((*database)->project().root == project.project.root);
    const auto saved = devex::asset::loadProject(project.project.file);
    REQUIRE(saved.has_value());
    CHECK(saved->physics.gravity.y == -1.0f);
    CHECK(saved->window.maxFrameRate == 30);
    CHECK(saved->exportSettings.configuration == "Debug");
    CHECK(saved->exportSettings.showTerminal);
    CHECK(saved->exportSettings.otherOutput == "far/away");
    edited.physics = {};
    edited.window = {};
    edited.exportSettings = {};
    REQUIRE((*database)->updateProject(edited));

    const auto reloaded = devex::asset::loadProject(project.project.file);
    REQUIRE(reloaded.has_value());
    CHECK(reloaded->name == "Test");
    CHECK(reloaded->startupScene == "res://assets/scenes/Main.dvxscene");
    // Default physics settings leave the file as it was.
    CHECK(reloaded->physics == devex::asset::PhysicsSettings{});
    CHECK(devex::core::readTextFile(project.project.file)->find("physics") == std::string::npos);
}

TEST_CASE("Window and export settings of projects are saved and read back", "[asset][project]")
{
    TemporaryProject temporary;
    devex::asset::Project project = temporary.project;
    CHECK(devex::asset::writeProjectText(project).find("[window") == std::string::npos);
    CHECK(devex::asset::writeProjectText(project).find("[export") == std::string::npos);

    // The desktop entry and quitting on Android's Back button are written only when turned off.
    project.window.width = 1920;
    CHECK(devex::asset::writeProjectText(project).find("desktop_entry") == std::string::npos);
    CHECK(devex::asset::writeProjectText(project).find("quit_on_back") == std::string::npos);
    CHECK(devex::asset::writeProjectText(project).find("emulate_") == std::string::npos);
    CHECK(devex::asset::writeProjectText(project).find("android_rendering") == std::string::npos);
    project.androidRendering = devex::asset::PlatformRendering::mobile();
    project.androidRendering.compatibility = true;
    project.androidRendering.volumetricFog = true;
    project.androidRendering.renderScale = 0.65f;
    CHECK(devex::asset::writeProjectText(project).find("render_scale=0.65") != std::string::npos);
    project.window = {.width = 1920, .height = 1080, .fullscreen = true, .vsyncMode = devex::asset::VSyncMode::Disabled, .maxFrameRate = 144,
                      .icon = AssetId::generate(), .desktopEntry = false, .quitOnBack = false, .emulateMouseFromTouch = false,
                      .emulateTouchFromMouse = true};
    project.exportSettings = {.scenes = {"res://assets/scenes/a.dvxscene", "res://assets/scenes/b.dvxscene"},
                              .includeFolders = {"res://assets/data"},
                              .output = "builds/game",
                              .configuration = "Debug"};
    REQUIRE(devex::asset::saveProject(project));
    const auto loaded = devex::asset::loadProject(project.file);
    REQUIRE(loaded.has_value());
    CHECK(loaded->window == project.window);
    CHECK(loaded->androidRendering == project.androidRendering);
    CHECK(loaded->exportSettings == project.exportSettings);

    const auto parsed = devex::asset::parseProject(devex::asset::writeProjectText(project), project.file);
    REQUIRE(parsed.has_value());
    CHECK(parsed->window == project.window);
    CHECK(parsed->root == project.root);

    // Phones cut every heavy effect until the project says otherwise, as a project from before does; a card turned off
    // keeps everything there, and says so.
    CHECK(temporary.project.androidRendering == devex::asset::PlatformRendering::mobile());
    project.androidRendering = devex::asset::PlatformRendering{};
    REQUIRE(devex::asset::saveProject(project));
    CHECK(devex::core::readTextFile(project.file)->find("[android_rendering enabled=false]") != std::string::npos);
    const auto everything = devex::asset::loadProject(project.file);
    REQUIRE(everything.has_value());
    CHECK(everything->androidRendering == devex::asset::PlatformRendering{});
    project.androidRendering = devex::asset::PlatformRendering::mobile();
    CHECK(devex::asset::writeProjectText(project).find("android_rendering") == std::string::npos);
}

TEST_CASE("What describes a game and how its window opens are saved and read back", "[asset][project]")
{
    TemporaryProject temporary;
    devex::asset::Project project = temporary.project;
    using devex::asset::VSyncMode;

    // What keeps its default is not written, and a project from before reads as it did.
    const std::string plain = devex::asset::writeProjectText(project);
    for (const char* const attribute : {"vsync_mode", "resizable", "borderless", "exclusive_fullscreen", "description"})
    {
        CHECK(plain.find(attribute) == std::string::npos);
    }
    const auto before = devex::asset::parseProject(plain, project.file);
    REQUIRE(before.has_value());
    CHECK(before->window.vsyncMode == VSyncMode::Enabled);
    CHECK(before->window.resizable);
    CHECK_FALSE(before->window.borderless);
    CHECK_FALSE(before->window.exclusiveFullscreen);

    project.description = "A small game, with a \"quote\"";
    project.version = "1.2.3";
    project.window.fullscreen = true;
    project.window.exclusiveFullscreen = true;
    project.window.resizable = false;
    project.window.borderless = true;
    for (const VSyncMode mode : {VSyncMode::Disabled, VSyncMode::Enabled, VSyncMode::Adaptive, VSyncMode::Mailbox})
    {
        project.window.vsyncMode = mode;
        const auto parsed = devex::asset::parseProject(devex::asset::writeProjectText(project), project.file);
        REQUIRE(parsed.has_value());
        CHECK(parsed->window == project.window);
        CHECK(parsed->description == project.description);
        CHECK(parsed->version == project.version);
    }

    // Off and on stay what they were for the versions before the modes.
    project.window.vsyncMode = VSyncMode::Disabled;
    CHECK(devex::asset::writeProjectText(project).find("vsync_mode") == std::string::npos);

    // Forward+ is not written, as projects from before have it; Compatibility is kept.
    CHECK(plain.find("rendering_method") == std::string::npos);
    CHECK(before->renderingMethod == devex::asset::RenderingMethod::ForwardPlus);
    project.renderingMethod = devex::asset::RenderingMethod::Compatibility;
    const auto compatible = devex::asset::parseProject(devex::asset::writeProjectText(project), project.file);
    REQUIRE(compatible.has_value());
    CHECK(compatible->renderingMethod == devex::asset::RenderingMethod::Compatibility);
}

TEST_CASE("A new project can come with the files of Git", "[asset][project]")
{
    TemporaryProject temporary;
    REQUIRE(devex::asset::writeGitFiles(temporary.project));
    const auto ignored = devex::core::readTextFile(temporary.project.root / ".gitignore");
    REQUIRE(ignored.has_value());
    // What Devex makes again by itself, and what it exports, stay out of the repository.
    CHECK(ignored->find(".devex/") != std::string::npos);
    CHECK(ignored->find("export/") != std::string::npos);
    const auto attributes = devex::core::readTextFile(temporary.project.root / ".gitattributes");
    REQUIRE(attributes.has_value());
    CHECK(attributes->find("* text=auto eol=lf") != std::string::npos);
}

TEST_CASE("Input actions and contexts of projects are saved and read back", "[asset][project][input]")
{
    TemporaryProject temporary;
    devex::asset::Project project = temporary.project;
    // A project starts with one context for the game, active, which is not written.
    REQUIRE(project.input.contexts.size() == 1);
    CHECK(project.input.contexts[0].name == "Gameplay");
    CHECK(project.input.contexts[0].activeAtStart);
    CHECK(devex::asset::writeProjectText(project).find("[input") == std::string::npos);

    using devex::asset::InputActionKind;
    using devex::asset::InputDirection;
    project.input.contexts.push_back({.name = "Menu", .activeAtStart = false});
    project.input.actions = {
        {.name = "Jump", .context = "Gameplay", .bindings = {{"key:Space"}, {"pad:South"}}},
        {.name = "Move",
         .kind = InputActionKind::Vector,
         .context = "Gameplay",
         .deadZone = 0.25f,
         .bindings = {{"key:W", InputDirection::Up}, {"key:A", InputDirection::Left}, {"stick:Left"}}},
        {.name = "Back", .kind = InputActionKind::Axis, .bindings = {{"key:Escape", InputDirection::Negative}}},
    };
    REQUIRE(devex::asset::saveProject(project));
    const std::string text = *devex::core::readTextFile(project.file);
    CHECK(text.find("\"key:W up\"") != std::string::npos);
    CHECK(text.find("\"key:Space\"") != std::string::npos);

    const auto loaded = devex::asset::loadProject(project.file);
    REQUIRE(loaded.has_value());
    CHECK(loaded->input == project.input);
}

TEST_CASE("Physics settings of projects keep gravity, layer names and collisions", "[asset][project]")
{
    TemporaryProject project;
    devex::asset::Project changed = project.project;
    changed.physics.gravity = {0.0f, -3.5f, 1.0f};
    changed.physics.layerNames[1] = "Player";
    changed.physics.layerNames[2] = "Debris";
    changed.physics.setCollides(1, 2, false);
    changed.physics.setCollides(2, 2, false);
    REQUIRE(devex::asset::saveProject(changed));

    const auto reloaded = devex::asset::loadProject(project.project.file);
    REQUIRE(reloaded.has_value());
    CHECK(reloaded->physics == changed.physics);
    CHECK_FALSE(reloaded->physics.collides(2, 1));
    CHECK_FALSE(reloaded->physics.collides(2, 2));
    CHECK(reloaded->physics.collides(1, 1));
    CHECK(reloaded->physics.collides(0, 2));
    CHECK(reloaded->physics.layerNames[0] == "Default");
}

TEST_CASE("Scene files import as scene assets holding their text", "[asset][database]")
{
    TemporaryProject project;
    const std::string sceneText = "[scene format=1]\n\n[entity uuid=\"6f1c2a9e-3b7d-4e21-9a55-0c8d7e4f1b23\" "
                                  "name=\"Player\"]\n";
    project.write("scenes/level.dvxscene", sceneText);
    project.write("scenes/broken.dvxscene", "[scene format=1]\n[entity name=\"No UUID\"]\n");
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database.has_value());
    static_cast<void>(settle(**database));

    const auto level = (*database)->findByPath("res://assets/scenes/level.dvxscene");
    REQUIRE(level.has_value());
    const devex::asset::AssetInfo* const info = (*database)->find(*level);
    REQUIRE(info != nullptr);
    CHECK(info->type == AssetType::Scene);
    CHECK(info->name == "level");
    CHECK(devex::asset::decodeScene(*(*database)->loadArtifact(*level)) == sceneText);

    // A scene that does not load fails its import instead of failing when it is opened.
    const auto broken = (*database)->findByPath("res://assets/scenes/broken.dvxscene");
    REQUIRE(broken.has_value());
    CHECK((*database)->sourceOf(*broken)->status == ImportStatus::Failed);
    CHECK_FALSE(devex::asset::decodeScene(devex::asset::encodeMaterial({})).has_value());
}

TEST_CASE("Failed imports keep the previous assets and report the error", "[asset][database]")
{
    TemporaryProject project;
    project.write("m.dvxmat", redMaterial);
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database.has_value());
    static_cast<void>(settle(**database));
    const AssetId id = *(*database)->findByPath("res://assets/m.dvxmat");

    project.write("m.dvxmat", "[material format=1]\nbase_color = 12\n");
    (*database)->refresh();
    static_cast<void>(settle(**database));

    const auto source = (*database)->sourceOf(id);
    REQUIRE(source.has_value());
    CHECK(source->status == ImportStatus::Failed);
    CHECK_FALSE(source->error.empty());
    REQUIRE((*database)->find(id) != nullptr);
    CHECK(devex::asset::decodeMaterial(*(*database)->loadArtifact(id))->baseColorFactor ==
          devex::math::Vec4{1, 0, 0, 1});
}

TEST_CASE("A source written again at its size and its time is imported again", "[asset][database]")
{
    // The clock of files moves by ticks of a few milliseconds on Linux: a file written again within the tick of its import
    // keeps its time, and a contents of the same size can only be told by reading it.
    TemporaryProject project;
    project.write("m.dvxmat", redMaterial);
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database.has_value());
    static_cast<void>(settle(**database));
    const AssetId id = *(*database)->findByPath("res://assets/m.dvxmat");
    const std::filesystem::path file = project.assets() / "m.dvxmat";
    const std::filesystem::file_time_type imported = std::filesystem::last_write_time(file);

    project.write("m.dvxmat", blueMaterial);
    std::filesystem::last_write_time(file, imported);
    (*database)->refresh();
    static_cast<void>(settle(**database));
    CHECK(devex::asset::decodeMaterial(*(*database)->loadArtifact(id))->baseColorFactor == devex::math::Vec4{0, 0, 1, 1});
}

TEST_CASE("An import that failed for a moment is retried when the database opens again", "[asset][database]")
{
    TemporaryProject project;
    project.write("m.dvxmat", redMaterial);
    devex::core::JobSystem jobs(1);
    AssetId id;
    {
        auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
        REQUIRE(database.has_value());
        static_cast<void>(settle(**database));
        id = *(*database)->findByPath("res://assets/m.dvxmat");

        // The artifact cannot be replaced while the source changes, as a file Windows keeps for
        // another program: the import fails and records why.
        const std::filesystem::path artifact = (*database)->artifactPath(id);
        std::filesystem::remove(artifact);
        std::filesystem::create_directories(artifact / "held");
        project.write("m.dvxmat", blueMaterial);
        (*database)->refresh();
        static_cast<void>(settle(**database));
        CHECK((*database)->sourceOf(id)->status == ImportStatus::Failed);
        std::filesystem::remove_all(artifact);
    }

    // The source has not changed since: the failure is retried once all the same.
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database.has_value());
    static_cast<void>(settle(**database));
    const auto source = (*database)->sourceOf(id);
    REQUIRE(source.has_value());
    CHECK(source->status == ImportStatus::Ready);
    CHECK(source->error.empty());
    CHECK(devex::asset::decodeMaterial(*(*database)->loadArtifact(id))->baseColorFactor ==
          devex::math::Vec4{0, 0, 1, 1});
}

TEST_CASE("External glTF files are copied into the project with their dependencies",
          "[asset][database][noweb]")
{
    TemporaryProject project;
    devex::core::JobSystem jobs(2);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database.has_value());

    const auto added = (*database)->addFile(dataDirectory / "textured" / "quad.gltf",
                                            "res://assets/imported");
    REQUIRE(added.has_value());
    CHECK(std::filesystem::exists(project.assets() / "imported/quad.gltf"));
    CHECK(std::filesystem::exists(project.assets() / "imported/quad_color.png"));
    static_cast<void>(settle(**database));

    const auto source = (*database)->sourceOf(*added);
    REQUIRE(source.has_value());
    CHECK(source->status == ImportStatus::Ready);
    CHECK((*database)->find(*added)->type == AssetType::Model);
    // Model, mesh, material and texture.
    CHECK(source->assets.size() == 4);

    CHECK_FALSE((*database)->addFile(dataDirectory / "checker.png", "res://elsewhere").has_value());
}

TEST_CASE("External OBJ files are copied into the project with their .mtl and images", "[asset][database][noweb]")
{
    TemporaryProject project;
    devex::core::JobSystem jobs(2);
    auto database = AssetDatabase::open(project.project, jobs, {.watchFiles = false});
    REQUIRE(database.has_value());

    const auto added = (*database)->addFile(dataDirectory / "fbx" / "crate.obj", "res://assets/imported");
    REQUIRE(added.has_value());
    CHECK(std::filesystem::exists(project.assets() / "imported/crate.obj"));
    CHECK(std::filesystem::exists(project.assets() / "imported/crate.mtl"));
    CHECK(std::filesystem::exists(project.assets() / "imported/crate_color.png"));
    static_cast<void>(settle(**database));

    const auto source = (*database)->sourceOf(*added);
    REQUIRE(source.has_value());
    CHECK(source->importer == "obj");
    CHECK(source->status == ImportStatus::Ready);
    CHECK((*database)->find(*added)->type == AssetType::Model);
    // Model, mesh, two materials and a texture.
    CHECK(source->assets.size() == 5);
    // The scale of the model is an option of its .dvxmeta.
    const auto scale = (*database)->importOption(*added, "scale");
    REQUIRE(scale.has_value());
    CHECK(devex::serialization::asNumber(*scale) == 1.0);

    // Several options change at once, in one import; the same values again import nothing.
    const std::array<devex::serialization::TextProperty, 2> options{devex::serialization::TextProperty{"scale", 2.0},
                                                                    devex::serialization::TextProperty{"compress_textures", false}};
    REQUIRE((*database)->setImportOptions(*added, options).has_value());
    static_cast<void>(settle(**database));
    CHECK(devex::serialization::asNumber(*(*database)->importOption(*added, "scale")) == 2.0);
    CHECK(devex::serialization::asBool(*(*database)->importOption(*added, "compress_textures")) == false);
    CHECK((*database)->sourceOf(*added)->status == ImportStatus::Ready);
    REQUIRE((*database)->setImportOptions(*added, options).has_value());
    CHECK((*database)->pendingImports() == 0);
}

TEST_CASE("Watched folders import changes without an explicit refresh", "[asset][database][noweb]")
{
    TemporaryProject project;
    project.write("watched.dvxmat", redMaterial);
    devex::core::JobSystem jobs(1);
    auto database = AssetDatabase::open(project.project, jobs,
                                        {.watchFiles = true, .settleTime = std::chrono::milliseconds(50)});
    REQUIRE(database.has_value());
    static_cast<void>(settle(**database));
    const AssetId id = *(*database)->findByPath("res://assets/watched.dvxmat");

    project.write("watched.dvxmat", std::string(blueMaterial) + "# edited outside\n");
    bool reimported = false;
    for (int attempt = 0; attempt < 200 && !reimported; ++attempt)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        (*database)->waitForImports();
        reimported = contains((*database)->update(), id, AssetChange::Imported);
    }
    CHECK(reimported);
}

TEST_CASE("Every binding of the sandbox names a control that exists", "[asset][project]")
{
    const auto project = devex::asset::loadProject(std::filesystem::path{DEVEX_SANDBOX_DIRECTORY} / "Sandbox.dvxproj");
    REQUIRE(project.has_value());
    REQUIRE_FALSE(project->input.actions.empty());
    for (const devex::asset::InputAction& action : project->input.actions)
    {
        for (const devex::asset::InputBinding& binding : action.bindings)
        {
            INFO(action.name + ": " + binding.input);
            CHECK(devex::platform::parseInputSource(binding.input).has_value());
        }
    }
}
