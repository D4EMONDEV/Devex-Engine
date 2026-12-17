#include "ToolsState.hpp"
#include "EditorLanguage.hpp"
#include "TwoDScreen.hpp"

#include <devex/asset/Artifact.hpp>
#include <devex/asset/Primitives.hpp>
#include <devex/asset/Project.hpp>
#include <devex/core/File.hpp>
#include <devex/core/Log.hpp>
#include <devex/core/Path.hpp>
#include <devex/platform/ExportTools.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/NavigationComponents.hpp>
#include <devex/scene/Physics2DComponents.hpp>
#include <devex/scene/PhysicsComponents.hpp>
#include <devex/scene/SpriteComponents.hpp>
#include <devex/scene/TilemapComponents.hpp>
#include <devex/scene/Prefab.hpp>
#include <devex/scene/SceneSerializer.hpp>
#include <devex/serialization/Text.hpp>
#include <devex/tools/SceneCommands.hpp>

#include <algorithm>
#include <array>
#include <limits>
#include <chrono>
#include <cctype>
#include <format>
#include <functional>
#include <utility>

namespace devex::tools::detail {
namespace {

using serialization::TextValue;

// Folders the project scan does not enter: build output and caches can hold thousands of files.
constexpr std::array<std::string_view, 6> skippedFolders{".git", ".devex", ".vs", "out", "build", "node_modules"};
constexpr int scanDepth = 6;

[[nodiscard]] std::int64_t secondsSinceEpoch() noexcept
{
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

// The editor's settings for a project, kept in its cache folder: the open scenes and their cameras.
[[nodiscard]] std::filesystem::path projectSettingsFile(const asset::AssetDatabase& database)
{
    return database.project().cacheDirectory() / "editor.dvx";
}

[[nodiscard]] float numberOr(const serialization::TextSection& section, std::string_view key, float fallback)
{
    const TextValue* const value = section.findAttribute(key);
    const std::optional<double> number = value != nullptr ? serialization::asNumber(*value) : std::nullopt;
    return number ? static_cast<float>(*number) : fallback;
}

// The 3D view and the 2D view; the screen follows the kind of the scene.
void writeCamera(serialization::TextSection& section, const EditorCamera& camera)
{
    const math::Vec3 pivot = camera.pivot3D();
    for (const auto& [key, value] : {std::pair<const char*, float>{"x", pivot.x},
                                     {"y", pivot.y},
                                     {"z", pivot.z},
                                     {"yaw", camera.yaw()},
                                     {"pitch", camera.pitch()},
                                     {"distance", camera.distance()},
                                     {"speed", camera.speed()},
                                     {"x2d", camera.center().x},
                                     {"y2d", camera.center().y},
                                     {"size", camera.orthographicSize()}})
    {
        section.attributes.push_back({key, TextValue(static_cast<double>(value))});
    }
}

// The entities of a scene hidden in the viewport, as writeProjectSettings lists them.
[[nodiscard]] std::unordered_set<core::Uuid> readHidden(const serialization::TextSection& section)
{
    std::unordered_set<core::Uuid> hidden;
    const TextValue* const value = section.findProperty("hidden");
    if (const serialization::TextCall* const list = value != nullptr ? serialization::asCall(*value, "list") : nullptr)
    {
        for (const TextValue& entity : list->arguments)
        {
            const std::string* const text = serialization::asString(entity);
            if (const std::optional<core::Uuid> uuid = text != nullptr ? core::Uuid::parse(*text) : std::nullopt)
            {
                hidden.insert(*uuid);
            }
        }
    }
    return hidden;
}

[[nodiscard]] EditorCamera readCamera(const serialization::TextSection& section)
{
    EditorCamera camera;
    camera.set({numberOr(section, "x", 0.0f), numberOr(section, "y", 0.0f), numberOr(section, "z", 0.0f)},
               numberOr(section, "yaw", -30.0f), numberOr(section, "pitch", -25.0f), numberOr(section, "distance", 10.0f),
               numberOr(section, "speed", 6.0f));
    // Editors whose two views were one kept the middle of the 2D view in the pivot.
    camera.setView2D({numberOr(section, "x2d", numberOr(section, "x", 0.0f)), numberOr(section, "y2d", numberOr(section, "y", 0.0f))},
                     numberOr(section, "size", 5.0f));
    return camera;
}

void writeProjectSettings(ToolsState& state)
{
    if (state.database == nullptr || state.mode != ToolsMode::Editor)
    {
        return;
    }
    const asset::Project& project = state.database->project();
    serialization::TextDocument document;
    serialization::TextSection& editor = document.sections.emplace_back();
    editor.type = "editor";
    editor.attributes.push_back({"format", TextValue(std::int64_t{2})});
    if (const std::string active = project.resourcePath(state.scenePath); !active.empty())
    {
        editor.attributes.push_back({"active_scene", TextValue(active)});
    }
    for (std::size_t index = 0; index < state.tabs.size(); ++index)
    {
        const bool isActive = index == state.tabs.active();
        const std::filesystem::path& path = isActive ? state.scenePath : state.tabs.background(index).path;
        const std::string resource = project.resourcePath(path);
        if (resource.empty())
        {
            continue;
        }
        serialization::TextSection& tab = document.sections.emplace_back();
        tab.type = "scene";
        tab.attributes.push_back({"path", TextValue(resource)});
        writeCamera(tab, isActive ? state.camera : state.tabs.background(index).camera);
        const std::unordered_set<core::Uuid>& hidden = isActive ? state.hiddenEntities : state.tabs.background(index).hidden;
        if (!hidden.empty())
        {
            std::vector<std::string> sorted;
            for (const core::Uuid entity : hidden)
            {
                sorted.push_back(entity.toString());
            }
            std::ranges::sort(sorted);
            std::vector<TextValue> entities(sorted.begin(), sorted.end());
            tab.properties.push_back({"hidden", serialization::makeCall("list", std::move(entities))});
        }
    }
    document.sections.push_back(state.dock.write());
    std::error_code error;
    std::filesystem::create_directories(project.cacheDirectory(), error);
    if (core::Result<void> written =
            core::writeTextFile(projectSettingsFile(*state.database), serialization::writeText(document));
        !written)
    {
        DEVEX_LOG_WARNING("Cannot save the editor settings: {}", written.error());
    }
}

[[nodiscard]] EditorCamera defaultCamera()
{
    EditorCamera camera;
    camera.lookAt(math::Vec3{6.0f, 4.0f, 8.0f}, math::Vec3{0.0f, 0.5f, 0.0f});
    return camera;
}

[[nodiscard]] SceneDocument makeDocument(std::filesystem::path path, scene::Scene scene, EditorCamera camera)
{
    SceneDocument document;
    document.path = std::move(path);
    document.scene = std::move(scene);
    document.savedState = document.history.stateId();
    document.camera = camera;
    return document;
}

// A scene read from its file, with the views it was left with, or else the views it is made for.
[[nodiscard]] std::optional<SceneDocument> loadDocument(const std::filesystem::path& path, std::optional<EditorCamera> camera)
{
    core::Result<scene::Scene> loaded = scene::loadSceneFile(path);
    if (!loaded)
    {
        DEVEX_LOG_ERROR("Cannot open the scene: {}", loaded.error());
        return std::nullopt;
    }
    if (!camera)
    {
        loaded->updateTransforms();
        camera = defaultCamera();
        fitToScene(*camera, *loaded);
    }
    return makeDocument(path, std::move(*loaded), *camera);
}

// Edits in progress refer to the entities of the scene that leaves the screen.
void resetTransientEdits(ToolsState& state)
{
    state.gizmo.end();
    state.hoveredHandle = GizmoHandle::None;
    state.clickStart.reset();
    state.drawingRectangle = false;
    state.pickQuery.reset();
    state.awaitedPick = 0;
    state.gizmoFollowers.clear();
    state.materialTarget = {};
    state.renamedEntity = {};
    state.pendingRowClick = {};
    state.pendingCommand.reset();
}

void addAndActivate(ToolsState& state, scene::Scene& scene, SceneDocument document)
{
    const std::size_t index = state.tabs.add(std::move(document));
    activateSceneTab(state, scene, index);
}

[[nodiscard]] bool isUntouchedNewScene(ToolsState& state, scene::Scene& scene, std::size_t index)
{
    const ActiveDocument live = activeDocument(state, scene);
    return state.tabs.path(index, live).empty() && !state.tabs.isModified(index, live);
}

// Where the panels stood when the project was left, as Godot keeps it with the project.
void restoreProjectDock(ToolsState& state)
{
    const asset::AssetDatabase& database = *state.database;
    state.dock = DockLayout::defaults(true);
    if (const core::Result<std::string> text = core::readTextFile(projectSettingsFile(database)))
    {
        if (const core::Result<serialization::TextDocument> settings = serialization::parseText(*text))
        {
            for (const serialization::TextSection& section : settings->sections)
            {
                if (std::optional<DockLayout> dock = DockLayout::read(section))
                {
                    state.dock = std::move(*dock);
                }
            }
        }
    }
}

// Opens the scenes the project was left with, or its first scene, or a new one.
void openProjectScenes(ToolsState& state, scene::Scene& scene)
{
    const asset::AssetDatabase& database = *state.database;
    state.tabs.clear(activeDocument(state, scene));
    restoreProjectDock(state);

    // The application may have built its scene itself, which the editor keeps in an untitled tab.
    if (scene.entityCount() > 0)
    {
        scene::Scene built = std::move(scene);
        scene = scene::Scene{};
        addAndActivate(state, scene, makeDocument({}, std::move(built), defaultCamera()));
        return;
    }

    std::vector<SceneDocument> documents;
    std::optional<std::filesystem::path> activePath;
    if (const core::Result<std::string> text = core::readTextFile(projectSettingsFile(database)))
    {
        if (const core::Result<serialization::TextDocument> settings = serialization::parseText(*text))
        {
            std::optional<EditorCamera> legacyCamera;
            std::optional<std::filesystem::path> legacyScene;
            for (const serialization::TextSection& section : settings->sections)
            {
                const std::string* const path = serialization::stringAttribute(section, section.type == "scene" ? "path" : "active_scene");
                if (section.type == "editor")
                {
                    activePath = path != nullptr ? database.project().absolutePath(*path) : std::nullopt;
                    // Editors before scene tabs remembered one scene.
                    const std::string* const last = serialization::stringAttribute(section, "last_scene");
                    legacyScene = last != nullptr ? database.project().absolutePath(*last) : std::nullopt;
                }
                else if (section.type == "camera")
                {
                    legacyCamera = readCamera(section);
                }
                else if (const std::optional<std::filesystem::path> file =
                             section.type == "scene" && path != nullptr ? database.project().absolutePath(*path)
                                                                        : std::nullopt;
                         file && std::filesystem::exists(*file))
                {
                    if (std::optional<SceneDocument> document = loadDocument(*file, readCamera(section)))
                    {
                        document->hidden = readHidden(section);
                        documents.push_back(std::move(*document));
                    }
                }
            }
            if (documents.empty() && legacyScene && std::filesystem::exists(*legacyScene))
            {
                if (std::optional<SceneDocument> document = loadDocument(*legacyScene, legacyCamera))
                {
                    documents.push_back(std::move(*document));
                }
                activePath = legacyScene;
            }
        }
    }

    if (documents.empty())
    {
        // The scene the game starts on, as it is what the project is about.
        const std::optional<std::filesystem::path> startup =
            database.project().startupScene.empty() ? std::nullopt : database.project().absolutePath(database.project().startupScene);
        if (startup && std::filesystem::exists(*startup))
        {
            if (std::optional<SceneDocument> document = loadDocument(*startup, std::nullopt))
            {
                documents.push_back(std::move(*document));
            }
        }
    }

    if (documents.empty())
    {
        // Scenes still importing count: a project just opened imports in the background.
        for (const asset::SourceFile& source : database.sources())
        {
            const std::optional<std::filesystem::path> path =
                source.importer == "scene" ? database.project().absolutePath(source.path) : std::nullopt;
            if (path)
            {
                if (std::optional<SceneDocument> document = loadDocument(*path, std::nullopt))
                {
                    documents.push_back(std::move(*document));
                    break;
                }
            }
        }
    }
    if (documents.empty())
    {
        documents.push_back(makeDocument({}, makeDefaultScene(), defaultCamera()));
    }

    std::size_t active = 0;
    for (std::size_t index = 0; index < documents.size(); ++index)
    {
        if (activePath && documents[index].path == *activePath)
        {
            active = index;
        }
        static_cast<void>(state.tabs.add(std::move(documents[index])));
    }
    activateSceneTab(state, scene, active);
}

// The tabs whose unsaved changes the action would drop.
[[nodiscard]] std::vector<std::size_t> affectedTabs(ToolsState& state, scene::Scene& scene, const PendingAction& action)
{
    std::vector<std::size_t> tabs;
    if (state.database == nullptr || action.kind == PendingAction::Kind::CloseText || action.kind == PendingAction::Kind::ReloadText)
    {
        return tabs;
    }
    const ActiveDocument live = activeDocument(state, scene);
    for (std::size_t index = 0; index < state.tabs.size(); ++index)
    {
        const bool concerned = action.kind != PendingAction::Kind::CloseTab || std::ranges::contains(action.tabs, state.tabs.id(index));
        if (concerned && state.tabs.isModified(index, live))
        {
            tabs.push_back(index);
        }
    }
    return tabs;
}

void applyAction(ToolsState& state, scene::Scene& scene, const PendingAction& action)
{
    switch (action.kind)
    {
    case PendingAction::Kind::CloseText:
        std::erase_if(state.textDocuments, [&](const TextDocument& document) { return sameTextPath(document.path, action.path); });
        if (sameTextPath(state.activeText, action.path))
        {
            state.activeText = state.textDocuments.empty() ? std::filesystem::path{} : state.textDocuments.back().path;
            state.selectTextTab = true;
        }
        break;
    case PendingAction::Kind::ReloadText:
        if (TextDocument* document = findTextDocument(state, action.path))
        {
            if (auto reloaded = document->reload(); !reloaded)
            {
                document->error = reloaded.error().message;
            }
        }
        break;
    case PendingAction::Kind::CloseTab:
        for (const std::uint64_t tab : action.tabs)
        {
            if (const std::optional<std::size_t> index = state.tabs.findById(tab))
            {
                resetTransientEdits(state);
                state.tabs.close(*index, activeDocument(state, scene));
            }
        }
        if (state.tabs.empty())
        {
            newSceneTab(state, scene);
        }
        writeProjectSettings(state);
        break;
    case PendingAction::Kind::OpenProject:
        state.requests.openProject = action.path;
        break;
    case PendingAction::Kind::CloseProject:
        state.requests.closeProject = true;
        break;
    case PendingAction::Kind::Quit:
        state.requests.quit = true;
        break;
    }
}

[[nodiscard]] bool saveBackgroundTab(ToolsState& state, std::size_t index)
{
    SceneDocument& document = state.tabs.background(index);
    if (core::Result<void> saved = scene::saveSceneFile(document.scene, document.path); !saved)
    {
        DEVEX_LOG_ERROR("Cannot save the scene: {}", saved.error());
        return false;
    }
    saveTerrains(state, document.scene);
    document.savedState = document.history.stateId();
    DEVEX_LOG_INFO("Saved {} ({} entities)", core::toUtf8(document.path.filename()), document.scene.entityCount());
    return true;
}

void scanForProjects(ToolsState& state, const std::filesystem::path& folder)
{
    std::size_t found = 0;
    std::error_code error;
    std::filesystem::recursive_directory_iterator iterator(folder, std::filesystem::directory_options::skip_permission_denied,
                                                           error);
    for (; !error && iterator != std::filesystem::recursive_directory_iterator(); iterator.increment(error))
    {
        const std::filesystem::directory_entry& entry = *iterator;
        const std::string name = core::toUtf8(entry.path().filename());
        if (entry.is_directory(error))
        {
            if (iterator.depth() >= scanDepth || std::ranges::find(skippedFolders, name) != skippedFolders.end())
            {
                iterator.disable_recursion_pending();
            }
            continue;
        }
        if (entry.path().extension() == asset::projectExtension)
        {
            state.projects.add(entry.path());
            ++found;
        }
    }
    DEVEX_LOG_INFO("Found {} project{} in {}", found, found == 1 ? "" : "s", core::toUtf8(folder));
    state.projectManager.refresh = true;
    saveUserSettings(state);
}


// Writes the entity chosen for Save as Prefab and its descendants to a new scene file, then replaces
// them with an instance of it, as one undoable step.
void saveAsPrefab(ToolsState& state, scene::Scene& scene, std::filesystem::path path)
{
    const scene::Entity entity = scene.findEntity(state.prefabEntity);
    if (state.database == nullptr || !entity.isValid() || state.playState != PlayState::Editing ||
        scene::isInsidePrefabInstance(scene, entity))
    {
        return;
    }
    if (path.extension() != scene::sceneExtension)
    {
        path += scene::sceneExtension;
    }
    const std::string resource = state.database->project().resourcePath(path);
    std::error_code error;
    if (resource.empty())
    {
        DEVEX_LOG_ERROR("Prefabs are saved inside the project folder, not in '{}'", core::toUtf8(path));
        return;
    }
    // Instances of an existing file would still show its previous version.
    if (std::filesystem::exists(path, error))
    {
        DEVEX_LOG_ERROR("{} already exists: save the prefab to a new file", resource);
        return;
    }

    // The prefab: the entity and its descendants, with the root at the origin.
    const PosePause pause(state, scene);
    scene::Scene prefab;
    const core::Result<scene::Entity> root = scene::loadEntityTree(prefab, scene::saveEntityTree(scene, entity), {});
    if (!root)
    {
        DEVEX_LOG_ERROR("Cannot save {} as a prefab: {}", scene.name(entity), root.error());
        return;
    }
    math::Vec3 position{0.0f};
    if (scene::Transform* const transform = prefab.tryGet<scene::Transform>(*root))
    {
        position = std::exchange(transform->position, math::Vec3{0.0f});
    }
    if (core::Result<void> saved = scene::saveSceneFile(prefab, path); !saved)
    {
        DEVEX_LOG_ERROR("Cannot save {}: {}", resource, saved.error());
        return;
    }
    state.database->refresh();
    const std::optional<asset::AssetId> id = state.database->findByPath(resource);
    if (!id)
    {
        DEVEX_LOG_ERROR("{} was saved but is not an asset of the project", resource);
        return;
    }

    // The instance keeps the UUID, the name and the position of the entity.
    serialization::TextSection header{.type = "entity"};
    header.attributes.push_back({"uuid", TextValue(state.prefabEntity.toString())});
    header.attributes.push_back({"name", TextValue(scene.name(entity))});
    header.properties.push_back({"prefab", serialization::makeCall("asset", {TextValue(id->uuid.toString())})});
    serialization::TextDocument document;
    document.sections.push_back(std::move(header));
    scene::Scene scratch;
    const core::Result<scene::Entity> instance = scene::loadEntityTree(scratch, serialization::writeText(document), {});
    if (!instance)
    {
        DEVEX_LOG_ERROR("Cannot place the prefab {}: {}", resource, instance.error());
        return;
    }
    if (scene::Transform* const transform = scratch.tryGet<scene::Transform>(*instance))
    {
        transform->position = position;
    }
    state.pendingCommand = makeReplaceEntityTreeCommand(state.prefabEntity, scene::saveEntityTree(scratch, *instance),
                                                        editorFormat("Save {} as prefab", scene.name(entity)));
    state.selection.set(state.prefabEntity);
    DEVEX_LOG_INFO("Saved {} as {}", scene.name(entity), resource);
}

} // namespace

void requestCreatePreset(ToolsState& state, core::Uuid parent, const char* name,
                         const std::function<void(scene::Scene&, scene::Entity)>& build)
{
    scene::Scene scratch;
    const scene::Entity entity = scratch.createEntity(name);
    scratch.add<scene::Transform>(entity, scene::Transform{.position = parent.isNil() ? state.camera.pivot() : math::Vec3{0.0f}});
    build(scratch, entity);
    const core::Uuid uuid = scratch.uuid(entity);
    state.pendingCommand = makeCreateEntityTreeCommand(scene::saveEntityTree(scratch, entity), uuid, parent,
                                                       editorFormat("Create {}", name));
    state.selection.set(uuid);
}

scene::Scene makeDefaultScene()
{
    scene::Scene result;
    result.setKind(scene::SceneKind::ThreeD);
    return result;
}

scene::Scene makeDefault2DScene()
{
    scene::Scene result;
    result.setKind(scene::SceneKind::TwoD);
    return result;
}

ActiveDocument activeDocument(ToolsState& state, scene::Scene& scene) noexcept
{
    return {state.scenePath, scene, state.history, state.savedState, state.selection, state.camera, state.hiddenEntities};
}

std::string tabName(const std::filesystem::path& path)
{
    return path.empty() ? std::string("[unsaved]") : core::toUtf8(path.stem());
}

core::Result<void> deleteFileSystemPath(ToolsState& state, scene::Scene& scene, std::string_view resourcePath)
{
    if (state.database == nullptr || state.mode != ToolsMode::Editor || state.playState != PlayState::Editing)
    {
        return core::makeError(core::ErrorCode::InvalidState, "Files can only be deleted while editing a project");
    }
    const auto target = state.database->project().absolutePath(resourcePath);
    if (!target)
    {
        return core::makeError(core::ErrorCode::InvalidArgument, "Invalid project path");
    }
    const std::string removed = state.database->project().resourcePath(*target);
    const auto affected = [&](const std::filesystem::path& path) {
        if (path.empty())
        {
            return false;
        }
        // sameTextPath accounts for Windows case and alternate spellings of the same path.
        for (auto parent = path; !parent.empty(); parent = parent.parent_path())
        {
            if (sameTextPath(parent, *target))
            {
                return true;
            }
            if (parent == parent.parent_path())
            {
                break;
            }
        }
        auto meta = *target;
        meta += ".dvxmeta";
        return sameTextPath(path, meta);
    };
    // Match while the files still exist, so equivalent paths (including case on Windows) work.
    PendingAction close{.kind = PendingAction::Kind::CloseTab};
    const ActiveDocument live = activeDocument(state, scene);
    for (std::size_t index = 0; index < state.tabs.size(); ++index)
    {
        if (affected(state.tabs.path(index, live)))
        {
            close.tabs.push_back(state.tabs.id(index));
        }
    }
    std::vector<std::filesystem::path> texts;
    for (const TextDocument& document : state.textDocuments)
    {
        if (affected(document.path))
        {
            texts.push_back(document.path);
        }
    }
    const bool selectedCodeRemoved = affected(state.selectedCode);
    const auto result = state.database->removePath(removed);
    const auto missing = [](const std::filesystem::path& path) {
        std::error_code error;
        return !std::filesystem::exists(path, error) && !error;
    };
    if (!result)
    {
        // A read-only file may stop a recursive deletion after some siblings were removed.
        std::erase_if(close.tabs, [&](std::uint64_t id) { return !missing(state.tabs.path(*state.tabs.findById(id), live)); });
        std::erase_if(texts, [&](const auto& path) { return !missing(path); });
    }
    if (!close.tabs.empty())
    {
        applyAction(state, scene, close);
    }
    std::erase_if(state.textDocuments, [&](const TextDocument& document) { return std::ranges::contains(texts, document.path); });
    if (std::ranges::contains(texts, state.activeText))
    {
        state.activeText = state.textDocuments.empty() ? std::filesystem::path{} : state.textDocuments.back().path;
        state.selectTextTab = true;
    }
    if (selectedCodeRemoved && (result || missing(state.selectedCode)))
    {
        state.selectedCode.clear();
    }
    if (state.database->find(state.selectedAsset) == nullptr)
    {
        state.selectedAsset = {};
        state.selectedClipStale = true;
    }
    refreshFileSystem(state);
    if (result)
    {
        DEVEX_LOG_INFO("Deleted {}", removed);
    }
    return result;
}

core::Result<std::string> moveFileSystemPath(ToolsState& state, scene::Scene& scene, std::string_view resourcePath,
                                             std::string_view folder, std::string_view name)
{
    if (state.database == nullptr || state.mode != ToolsMode::Editor || state.playState != PlayState::Editing)
    {
        return core::makeError(core::ErrorCode::InvalidState, "Files can only be moved while editing a project");
    }
    const asset::Project& project = state.database->project();
    const auto from = project.absolutePath(resourcePath);
    if (!from)
    {
        return core::makeError(core::ErrorCode::InvalidArgument, "Invalid project path");
    }
    const std::string fromResource = project.resourcePath(*from);
    // Where a document lies inside what moves: matched while the files are still there, so that
    // equivalent spellings of a path (case on Windows) are found.
    const auto within = [&](const std::filesystem::path& path) -> std::optional<std::filesystem::path> {
        if (path.empty())
        {
            return std::nullopt;
        }
        for (auto parent = path; !parent.empty(); parent = parent.parent_path())
        {
            if (sameTextPath(parent, *from))
            {
                return path.lexically_relative(parent);
            }
            if (parent == parent.parent_path())
            {
                break;
            }
        }
        return std::nullopt;
    };
    const ActiveDocument live = activeDocument(state, scene);
    std::vector<std::pair<std::size_t, std::filesystem::path>> tabs;
    for (std::size_t index = 0; index < state.tabs.size(); ++index)
    {
        if (std::optional<std::filesystem::path> inside = within(state.tabs.path(index, live)))
        {
            tabs.emplace_back(index, std::move(*inside));
        }
    }
    std::vector<std::pair<TextDocument*, std::filesystem::path>> texts;
    for (TextDocument& document : state.textDocuments)
    {
        if (std::optional<std::filesystem::path> inside = within(document.path))
        {
            texts.emplace_back(&document, std::move(*inside));
        }
    }
    const std::optional<std::filesystem::path> activeText = within(state.activeText);
    const std::optional<std::filesystem::path> selectedCode = within(state.selectedCode);

    core::Result<std::string> moved = state.database->movePath(fromResource, folder, name);
    if (!moved)
    {
        return moved;
    }
    const std::filesystem::path to = *project.absolutePath(*moved);
    const auto follow = [&to](const std::filesystem::path& inside) { return inside == "." ? to : (to / inside).lexically_normal(); };
    for (const auto& [index, inside] : tabs)
    {
        (state.tabs.active() == index ? state.scenePath : state.tabs.background(index).path) = follow(inside);
    }
    for (const auto& [document, inside] : texts)
    {
        const std::filesystem::path before = document->path;
        document->path = follow(inside);
        openTextMoved(state, before, document->path);
    }
    if (activeText)
    {
        state.activeText = follow(*activeText);
    }
    if (selectedCode)
    {
        state.selectedCode = follow(*selectedCode);
    }
    fileSystemMoved(state, fromResource, *moved, *from, to);
    const bool renamed = from->parent_path() == to.parent_path();
    DEVEX_LOG_INFO("{} {} to {}", renamed ? "Renamed" : "Moved", fromResource, renamed ? core::toUtf8(to.filename()) : *moved);
    return moved;
}

void activateSceneTab(ToolsState& state, scene::Scene& scene, std::size_t index)
{
    if (state.playState == PlayState::Editing && index < state.tabs.size() && index != state.tabs.active())
    {
        resetTransientEdits(state);
        state.tabs.activate(index, activeDocument(state, scene));
    }
    // A scene shows in the screen of its kind, as Godot shows a 2D scene in its 2D screen.
    showSceneScreen(state, scene);
    state.shownSceneKind = scene.kind();
}

void newSceneTab(ToolsState& state, scene::Scene& scene, std::optional<scene::SceneKind> kind)
{
    if (state.playState != PlayState::Editing)
    {
        return;
    }
    const bool twoD = kind ? *kind == scene::SceneKind::TwoD : state.mainScreen == MainScreen::TwoD;
    scene::Scene created = twoD ? makeDefault2DScene() : makeDefaultScene();
    EditorCamera camera = defaultCamera();
    created.updateTransforms();
    fitToScene(camera, created);
    addAndActivate(state, scene, makeDocument({}, std::move(created), camera));
}

void openSceneTab(ToolsState& state, scene::Scene& scene, const std::filesystem::path& path)
{
    // A scene belongs to the viewport, as a file belongs to the text editor.
    if (state.playState != PlayState::Editing)
    {
        showSceneScreen(state, scene);
        return;
    }
    if (const std::optional<std::size_t> open = state.tabs.findByPath(path, activeDocument(state, scene)))
    {
        activateSceneTab(state, scene, *open);
        return;
    }
    std::optional<SceneDocument> document = loadDocument(path, std::nullopt);
    if (!document)
    {
        return;
    }
    // An untouched new scene gives its place, like the empty document of a text editor.
    const std::optional<std::uint64_t> replaced =
        state.tabs.size() == 1 && isUntouchedNewScene(state, scene, 0) ? std::optional(state.tabs.id(0)) : std::nullopt;
    addAndActivate(state, scene, std::move(*document));
    if (replaced)
    {
        state.tabs.close(*state.tabs.findById(*replaced), activeDocument(state, scene));
    }
    writeProjectSettings(state);
    DEVEX_LOG_INFO("Opened {}", core::toUtf8(path.filename()));
}

void openRecoveredScene(ToolsState& state, scene::Scene& scene, std::filesystem::path path, scene::Scene recovered)
{
    recovered.updateTransforms();
    EditorCamera camera = defaultCamera();
    fitToScene(camera, recovered);
    std::optional<std::uint64_t> replaced;
    if (const std::optional<std::size_t> open = path.empty() ? std::nullopt : state.tabs.findByPath(path, activeDocument(state, scene)))
    {
        replaced = state.tabs.id(*open);
    }
    else if (state.tabs.size() == 1 && isUntouchedNewScene(state, scene, 0))
    {
        replaced = state.tabs.id(0);
    }
    SceneDocument document = makeDocument(std::move(path), std::move(recovered), camera);
    document.savedState = std::numeric_limits<std::uint64_t>::max();
    addAndActivate(state, scene, std::move(document));
    if (replaced)
    {
        state.tabs.close(*state.tabs.findById(*replaced), activeDocument(state, scene));
    }
}

std::vector<std::size_t> tabsWithUnsavedChanges(ToolsState& state, scene::Scene& scene)
{
    return state.pendingAction ? affectedTabs(state, scene, *state.pendingAction) : std::vector<std::size_t>{};
}

void cancelPendingAction(ToolsState& state)
{
    state.pendingAction.reset();
    state.resumeActionAfterPlay = false;
}

bool hasUnsavedChanges(ToolsState& state, scene::Scene& scene)
{
    const PendingAction quit{.kind = PendingAction::Kind::Quit};
    return !affectedTabs(state, scene, quit).empty() || !affectedTextDocuments(state, quit).empty();
}

void requestAction(ToolsState& state, scene::Scene& scene, PendingAction action)
{
    if (state.playState != PlayState::Editing && action.kind != PendingAction::Kind::CloseText &&
        action.kind != PendingAction::Kind::ReloadText)
    {
        if (action.kind != PendingAction::Kind::CloseTab)
        {
            // Play ends first; the action is asked again once editing.
            state.pendingAction = std::move(action);
            state.resumeActionAfterPlay = true;
            state.requests.stop = true;
        }
        return;
    }
    if (!affectedTabs(state, scene, action).empty() || !affectedTextDocuments(state, action).empty())
    {
        state.pendingAction = std::move(action);
        state.openUnsavedChangesPopup = true;
        return;
    }
    state.pendingAction.reset();
    applyAction(state, scene, action);
}

void discardPendingAction(ToolsState& state, scene::Scene& scene)
{
    if (auto action = std::exchange(state.pendingAction, std::nullopt))
    {
        applyAction(state, scene, *action);
    }
}

bool saveTextFile(ToolsState& state, scene::Scene& scene, TextDocument& document)
{
    const auto fail = [&](std::string message) {
        document.error = std::move(message);
        state.showTextEditor = true;
        state.focusTextEditor = true;
        state.activeText = document.path;
        state.selectTextTab = true;
        DEVEX_LOG_WARNING("Cannot save {}: {}", core::toUtf8(document.path), document.error);
        return false;
    };
    if (!document.modified())
    {
        return true;
    }

    std::string extension = core::toUtf8(document.path.extension());
    std::ranges::transform(extension, extension.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    const bool sceneFile = extension == scene::sceneExtension;
    const bool projectFile = state.database != nullptr && sameTextPath(document.path, state.database->project().file);
    std::optional<std::size_t> sceneTab;
    std::optional<scene::Scene> loadedScene;
    if (sceneFile)
    {
        if (state.playState != PlayState::Editing)
        {
            return fail("Stop Play before saving a scene as text.");
        }
        const ActiveDocument live = activeDocument(state, scene);
        for (std::size_t i = 0; i < state.tabs.size(); ++i)
        {
            if (sameTextPath(state.tabs.path(i, live), document.path))
            {
                sceneTab = i;
            }
        }
        if (sceneTab && state.tabs.isModified(*sceneTab, live))
        {
            return fail("This scene has unsaved viewport changes. Save or close its scene tab, then Reload the text file.");
        }
        auto parsed = scene::loadScene(document.text);
        if (!parsed)
        {
            return fail(parsed.error().message);
        }
        loadedScene = std::move(*parsed);
    }
    if (extension == asset::projectExtension)
    {
        if (auto parsed = asset::parseProject(document.text, document.path); !parsed)
        {
            return fail(parsed.error().message);
        }
    }
    // Saved lines keep no trailing spaces. The text field owns the characters while it is being
    // edited, so the change is queued for it as well.
    if (std::string trimmed = document.text; trimTrailingSpaces(trimmed) > 0)
    {
        if (state.textEdit.path == core::toUtf8(document.path))
        {
            state.textEdit.edits.push_back({0, static_cast<int>(document.text.size()), trimmed});
        }
        document.text = std::move(trimmed);
    }
    if (auto saved = document.save(); !saved)
    {
        return fail(saved.error().message);
    }
    document.error.clear();
    if (sceneTab)
    {
        if (*sceneTab == state.tabs.active())
        {
            resetTransientEdits(state);
            scene = std::move(*loadedScene);
            state.history.clear();
            state.savedState = state.history.stateId();
            state.selection.clear();
        }
        else
        {
            SceneDocument& background = state.tabs.background(*sceneTab);
            background.scene = std::move(*loadedScene);
            background.history.clear();
            background.savedState = background.history.stateId();
            background.selection.clear();
        }
    }
    if (projectFile)
    {
        if (auto reloaded = state.database->reloadProject(); !reloaded)
        {
            return fail(reloaded.error().message);
        }
    }
    if (state.database != nullptr)
    {
        state.database->refresh();
    }
    DEVEX_LOG_INFO("Saved {}", core::toUtf8(document.path.filename()));
    return true;
}

bool saveForPendingAction(ToolsState& state, scene::Scene& scene)
{
    if (!state.pendingAction)
    {
        return false;
    }
    // Resolve text/viewport conflicts before saving other documents.
    for (TextDocument* document : affectedTextDocuments(state, *state.pendingAction))
    {
        if (!saveTextFile(state, scene, *document))
        {
            state.pendingAction.reset();
            return false;
        }
    }
    for (const std::size_t index : affectedTabs(state, scene, *state.pendingAction))
    {
        if (index == state.tabs.active())
        {
            if (!saveScene(state, scene))
            {
                return false;
            }
        }
        else if (state.tabs.background(index).path.empty())
        {
            activateSceneTab(state, scene, index);
            showSaveSceneDialog(state);
            return false;
        }
        else if (!saveBackgroundTab(state, index))
        {
            state.pendingAction.reset();
            return false;
        }
    }
    state.database->refresh();
    return true;
}

void continuePendingAction(ToolsState& state, scene::Scene& scene)
{
    if (state.pendingAction)
    {
        requestAction(state, scene, *std::exchange(state.pendingAction, std::nullopt));
    }
}

bool saveScene(ToolsState& state, scene::Scene& scene)
{
    if (state.playState != PlayState::Editing || state.database == nullptr)
    {
        return false;
    }
    if (state.scenePath.empty())
    {
        showSaveSceneDialog(state);
        return false;
    }
    const PosePause pause(state, scene);
    if (core::Result<void> saved = scene::saveSceneFile(scene, state.scenePath); !saved)
    {
        DEVEX_LOG_ERROR("Cannot save the scene: {}", saved.error());
        return false;
    }
    saveTerrains(state, scene);
    state.savedState = state.history.stateId();
    writeProjectSettings(state);
    // Imports the scene now rather than when the file watcher notices it.
    state.database->refresh();
    DEVEX_LOG_INFO("Saved {} ({} entities)", core::toUtf8(state.scenePath.filename()), scene.entityCount());
    return true;
}

void saveAllScenes(ToolsState& state, scene::Scene& scene)
{
    if (state.playState != PlayState::Editing || state.database == nullptr)
    {
        return;
    }
    const ActiveDocument live = activeDocument(state, scene);
    bool savedBackground = false;
    for (std::size_t index = 0; index < state.tabs.size(); ++index)
    {
        if (index == state.tabs.active() || !state.tabs.isModified(index, live))
        {
            continue;
        }
        if (state.tabs.background(index).path.empty())
        {
            DEVEX_LOG_WARNING("[unsaved] scenes are saved from their own tab");
            continue;
        }
        savedBackground |= saveBackgroundTab(state, index);
    }
    if (state.tabs.active() && state.tabs.isModified(*state.tabs.active(), live))
    {
        static_cast<void>(saveScene(state, scene));
    }
    else if (savedBackground)
    {
        state.database->refresh();
    }
}

void showSaveSceneDialog(ToolsState& state)
{
    if (state.database == nullptr)
    {
        return;
    }
    const std::filesystem::path folder = state.scenePath.empty() ? state.database->project().assetsDirectory() / "scenes"
                                                                 : state.scenePath.parent_path();
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    const std::string name = state.scenePath.empty() ? std::string("New scene") : core::toUtf8(state.scenePath.stem());
    std::weak_ptr<DialogAnswers> answers = state.dialogAnswers;
    state.platform.showFileDialog(state.window,
                                  {
                                      .type = platform::FileDialogType::SaveFile,
                                      .filters = {{"Scenes", "dvxscene"}},
                                      .defaultLocation = folder / core::pathFromUtf8(name + ".dvxscene"),
                                  },
                                  [answers](std::optional<std::filesystem::path> chosen) {
                                      if (const std::shared_ptr<DialogAnswers> inbox = answers.lock())
                                      {
                                          inbox->saveSceneAs = chosen.value_or(std::filesystem::path());
                                      }
                                  });
}

void showSaveAsPrefabDialog(ToolsState& state, const scene::Scene& scene, core::Uuid entity)
{
    const scene::Entity found = scene.findEntity(entity);
    if (state.database == nullptr || !found.isValid())
    {
        return;
    }
    state.prefabEntity = entity;
    const std::filesystem::path folder = state.database->project().assetsDirectory() / "prefabs";
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    std::string name = scene.name(found).empty() ? std::string("prefab") : scene.name(found);
    std::ranges::replace_if(name, [](char character) { return std::string_view("<>:\"/\\|?*").contains(character); }, '_');
    std::weak_ptr<DialogAnswers> answers = state.dialogAnswers;
    state.platform.showFileDialog(state.window,
                                  {
                                      .type = platform::FileDialogType::SaveFile,
                                      .filters = {{"Scenes", "dvxscene"}},
                                      .defaultLocation = folder / core::pathFromUtf8(name + ".dvxscene"),
                                  },
                                  [answers](std::optional<std::filesystem::path> chosen) {
                                      if (const std::shared_ptr<DialogAnswers> inbox = answers.lock())
                                      {
                                          inbox->saveAsPrefab = chosen.value_or(std::filesystem::path());
                                      }
                                  });
}

void showOpenSceneDialog(ToolsState& state)
{
    if (state.database == nullptr)
    {
        return;
    }
    std::weak_ptr<DialogAnswers> answers = state.dialogAnswers;
    state.platform.showFileDialog(state.window,
                                  {
                                      .type = platform::FileDialogType::OpenFile,
                                      .filters = {{"Scenes", "dvxscene"}},
                                      .defaultLocation = state.database->project().assetsDirectory(),
                                  },
                                  [answers](std::optional<std::filesystem::path> chosen) {
                                      if (const std::shared_ptr<DialogAnswers> inbox = answers.lock(); inbox && chosen)
                                      {
                                          inbox->openScene = std::move(chosen);
                                      }
                                  });
}

void loadUserSettings(ToolsState& state, const std::filesystem::path& file)
{
    if (file.empty())
    {
        const core::Result<std::filesystem::path> directory = state.platform.userDataDirectory("Editor");
        if (!directory)
        {
            DEVEX_LOG_WARNING("The editor settings are not remembered: {}", directory.error());
            return;
        }
        state.userSettingsFile = *directory / "editor.dvx";
    }
    else
    {
        state.userSettingsFile = file;
    }
    const core::Result<std::string> text = core::readTextFile(state.userSettingsFile);
    if (!text)
    {
        return;
    }
    const core::Result<serialization::TextDocument> document = serialization::parseText(*text);
    if (!document)
    {
        DEVEX_LOG_WARNING("Ignoring {}: {}", core::toUtf8(state.userSettingsFile), document.error());
        return;
    }
    state.projects = ProjectList::read(*document);
    readShortcutSettings(*document, state.shortcuts);
    state.savedLayouts.clear();
    for (const serialization::TextSection& section : document->sections)
    {
        // A layout of the panels the user saved, by its name.
        if (const serialization::TextValue* const name = section.type == "dock" ? section.findAttribute("layout_name") : nullptr)
        {
            const std::string* const named = serialization::asString(*name);
            if (std::optional<DockLayout> layout = DockLayout::read(section);
                named != nullptr && !named->empty() && layout && state.savedLayouts.size() < savedLayoutLimit)
            {
                state.savedLayouts.emplace_back(*named, std::move(*layout));
            }
            continue;
        }
        if (section.type == "theme")
        {
            state.theme = readThemeSettings(section);
        }
        else if (section.type == "scripts")
        {
            state.scripts = readScriptSettings(section);
        }
        else if (section.type == "viewport")
        {
            state.viewportSettings = readViewportSettings(section);
        }
        else if (section.type == "updates")
        {
            state.updates = readUpdateSettings(section);
        }
        else if (section.type == "export_tools")
        {
            platform::setExportToolPaths(platform::readExportToolPaths(section));
        }
    }
}

void saveUserSettings(const ToolsState& state)
{
    if (state.userSettingsFile.empty())
    {
        return;
    }
    serialization::TextDocument document;
    document.sections.push_back(writeThemeSettings(state.theme));
    document.sections.push_back(writeViewportSettings(state.viewportSettings));
    document.sections.push_back(writeScriptSettings(state.scripts));
    document.sections.push_back(writeUpdateSettings(state.updates));
    for (serialization::TextSection& shortcut : writeShortcutSettings(state.shortcuts))
    {
        document.sections.push_back(std::move(shortcut));
    }
    for (const auto& [name, layout] : state.savedLayouts)
    {
        serialization::TextSection& written = document.sections.emplace_back(layout.write());
        written.attributes.insert(written.attributes.begin(), {"layout_name", serialization::TextValue(name)});
    }
    document.sections.push_back(platform::writeExportToolPaths(platform::exportToolPaths()));
    state.projects.write(document);
    std::error_code error;
    std::filesystem::create_directories(state.userSettingsFile.parent_path(), error);
    if (core::Result<void> written = core::writeTextFile(state.userSettingsFile, serialization::writeText(document));
        !written)
    {
        DEVEX_LOG_WARNING("Cannot save the editor settings: {}", written.error());
    }
}

void selectEntities(ToolsState& state, std::span<const core::Uuid> entities, SelectMode mode)
{
    switch (mode)
    {
    case SelectMode::Replace:
        state.selection.set(entities);
        break;
    case SelectMode::Add:
        for (const core::Uuid entity : entities)
        {
            state.selection.add(entity);
        }
        break;
    case SelectMode::Toggle:
        for (const core::Uuid entity : entities)
        {
            state.selection.toggle(entity);
        }
        break;
    }
    state.rangeAnchor = state.selection.active();
}

namespace {

// Applies what the GPU found under a click, a rectangle or a dragged material.
void applyPick(ToolsState& state, const scene::Scene& scene, const render::PickResult& result)
{
    const PickQuery& query = state.awaitedQuery;
    const auto entityOf = [&scene](std::uint32_t objectId) {
        return objectId > 0 ? scene.entityAtIndex(objectId - 1) : scene::Entity{};
    };
    switch (query.purpose)
    {
    case PickQuery::Purpose::MaterialTarget: {
        const scene::Entity entity = entityOf(result.objectId);
        state.materialTarget = entity.isValid() ? scene.uuid(entity) : core::Uuid{};
        return;
    }
    case PickQuery::Purpose::Click: {
        const scene::Entity hit = entityOf(result.objectId);
        std::vector<core::Uuid> picked;
        if (hit.isValid())
        {
            picked.push_back(scene.uuid(clickTarget(scene, hit, state.selection.active())));
        }
        selectEntities(state, picked, query.mode);
        return;
    }
    case PickQuery::Purpose::Rectangle: {
        // The icons inside the rectangle were found without the GPU.
        std::vector<core::Uuid> picked = query.icons;
        for (const std::uint32_t objectId : result.objectIds)
        {
            if (const scene::Entity hit = entityOf(objectId); hit.isValid())
            {
                const core::Uuid target = scene.uuid(outermostTarget(scene, hit));
                if (std::ranges::find(picked, target) == picked.end())
                {
                    picked.push_back(target);
                }
            }
        }
        selectEntities(state, picked, query.mode);
        return;
    }
    }
}

} // namespace

void updateEditorSession(ToolsState& state, scene::Scene& scene)
{
    using Clock = std::chrono::steady_clock;
    // The scenes open, and the log says how long the project took to open, and why.
    const auto openScenes = [&state, &scene](bool waited) {
        const Clock::time_point start = Clock::now();
        openProjectScenes(state, scene);
        const Clock::time_point end = Clock::now();
        const std::size_t scenes = state.tabs.size();
        const std::string opened = std::format("{} scene{} opened in {:.2f} s", scenes, scenes == 1 ? "" : "s",
                                               std::chrono::duration<double>(end - start).count());
        const std::string& name = state.database->project().name;
        if (waited)
        {
            DEVEX_LOG_INFO("{} is open after {:.1f} s: {:.1f} s for its game code, {}", name,
                           std::chrono::duration<double>(end - state.projectOpenedAt).count(),
                           std::chrono::duration<double>(start - state.projectOpenedAt).count(), opened);
        }
        else
        {
            DEVEX_LOG_INFO("{} is open: {}", name, opened);
        }
        // Copies still there say that the last session did not end normally.
        state.autosave.recoverable = findAutosaveCopies(state.database->project());
        state.openRecoverPopup = !state.autosave.recoverable.empty();
    };
    if (state.projectChanged && state.database != nullptr)
    {
        state.projectChanged = false;
        state.projects.add(state.database->project().file, secondsSinceEpoch());
        state.projectManager.refresh = true;
        saveUserSettings(state);
        state.projectOpenedAt = Clock::now();
        if (state.gameCode.state == GameCodeStatus::State::Building)
        {
            restoreProjectDock(state);
            state.scenesWaitForCode = true;
            state.openScenesNow = false;
            state.openOpeningProjectPopup = true;
            DEVEX_LOG_INFO("The scenes of {} open once its game code is compiled", state.database->project().name);
        }
        else
        {
            state.scenesWaitForCode = false;
            openScenes(false);
        }
    }
    if (state.scenesWaitForCode && state.database != nullptr &&
        (state.gameCode.state != GameCodeStatus::State::Building || std::exchange(state.openScenesNow, false)))
    {
        state.scenesWaitForCode = false;
        openScenes(true);
    }

    DialogAnswers& answers = *state.dialogAnswers;
    if (auto editor = std::exchange(answers.scriptEditor, std::nullopt))
    {
        state.scripts.editors[editor->first].executable = core::toUtf8(editor->second);
        saveUserSettings(state);
    }
    if (auto tool = std::exchange(answers.exportTool, std::nullopt))
    {
        platform::ExportToolPaths paths = platform::exportToolPaths();
        constexpr std::array<decltype(&platform::ExportToolPaths::androidSdk), 4> members{
            &platform::ExportToolPaths::androidSdk, &platform::ExportToolPaths::androidNdk, &platform::ExportToolPaths::java,
            &platform::ExportToolPaths::emsdk};
        if (tool->first < members.size())
        {
            paths.*members[tool->first] = std::move(tool->second);
            platform::setExportToolPaths(std::move(paths));
            saveUserSettings(state);
        }
    }
    if (std::optional<std::filesystem::path> project = std::exchange(answers.importProject, std::nullopt))
    {
        state.projects.add(*project);
        state.projectManager.selected = normalProjectPath(*project);
        state.projectManager.refresh = true;
        saveUserSettings(state);
        if (const core::Result<asset::Project> imported = asset::loadProject(*project); imported && asset::projectAge(*imported) != asset::ProjectAge::Current)
        {
            state.projectManager.askOpen = state.projectManager.selected;
        }
        else
        {
            requestAction(state, scene, {.kind = PendingAction::Kind::OpenProject, .path = std::move(*project)});
        }
    }
    if (std::optional<std::filesystem::path> folder = std::exchange(answers.scanFolder, std::nullopt))
    {
        scanForProjects(state, *folder);
    }
    if (std::optional<std::filesystem::path> location = std::exchange(answers.newProjectLocation, std::nullopt))
    {
        state.projectManager.createParent = core::toUtf8(*location);
    }
    if (std::optional<std::filesystem::path> path = std::exchange(answers.openScene, std::nullopt))
    {
        openSceneTab(state, scene, *path);
    }
    if (std::optional<std::filesystem::path> path = std::exchange(answers.saveSceneAs, std::nullopt))
    {
        // An empty path means the dialog was cancelled, which also cancels an action waiting for it.
        if (path->empty())
        {
            state.pendingAction.reset();
        }
        else if (state.database != nullptr && state.database->project().resourcePath(*path).empty())
        {
            DEVEX_LOG_ERROR("Scenes are saved inside the project folder, not in '{}'", core::toUtf8(*path));
            state.pendingAction.reset();
        }
        else
        {
            if (path->extension() != scene::sceneExtension)
            {
                *path += scene::sceneExtension;
            }
            state.scenePath = std::move(*path);
            if (saveScene(state, scene))
            {
                continuePendingAction(state, scene);
            }
        }
    }

    if (std::optional<std::filesystem::path> path = std::exchange(answers.saveAsPrefab, std::nullopt); path && !path->empty())
    {
        saveAsPrefab(state, scene, std::move(*path));
    }
    if (const std::optional<asset::AssetId> prefab = std::exchange(state.prefabToOpen, std::nullopt);
        prefab && state.database != nullptr)
    {
        const std::optional<asset::SourceFile> source = state.database->sourceOf(*prefab);
        if (const std::optional<std::filesystem::path> path =
                source ? state.database->project().absolutePath(source->path) : std::nullopt)
        {
            openSceneTab(state, scene, *path);
        }
        else
        {
            DEVEX_LOG_WARNING("Prefab {} is not in the project", prefab->uuid);
        }
    }

    // An action that waited for play to stop.
    if (state.resumeActionAfterPlay && state.playState == PlayState::Editing)
    {
        state.resumeActionAfterPlay = false;
        continuePendingAction(state, scene);
    }

    for (const render::PickResult& result : state.renderer.takePickResults())
    {
        if (result.request != state.awaitedPick)
        {
            continue;
        }
        state.awaitedPick = 0;
        applyPick(state, scene, result);
    }
    // What undo and redo removed is no longer selected.
    state.selection.prune(scene);
}

void updateWindowTitle(ToolsState& state, const scene::Scene& /*scene*/)
{
    std::string title(editorText("Devex - Project Manager"));
    if (state.database != nullptr)
    {
        const char* const play = state.externalPlay.running
                                     ? (state.externalPlay.stopping   ? " [Stopping Game]"
                                        : state.externalPlay.starting ? " [Starting Game]"
                                        : state.externalPlay.paused   ? " [Game Paused]"
                                                                      : " [Game Running]")
                                 : state.playState == PlayState::Playing ? " [Playing]"
                                 : state.playState == PlayState::Paused  ? " [Paused]"
                                                                         : "";
        const bool modified = state.history.stateId() != state.savedState && state.playState == PlayState::Editing;
        title = std::format("{}{} - {} - Devex Editor{}", tabName(state.scenePath), modified ? "*" : "",
                            state.database->project().name, editorText(play));
    }
    if (title != state.windowTitle)
    {
        state.windowTitle = title;
        state.window.setTitle(title);
    }
}

void saveEditorSettings(ToolsState& state)
{
    writeProjectSettings(state);
}

void requestCreateSprite(ToolsState& state, asset::AssetId sprite, math::Vec3 position)
{
    const asset::AssetInfo* const info = state.database != nullptr ? state.database->find(sprite) : nullptr;
    const std::string name = info != nullptr ? info->name : "Sprite";
    scene::Scene scratch;
    const scene::Entity entity = scratch.createEntity(name);
    scratch.add<scene::Transform>(entity, scene::Transform{.position = position});
    scratch.add<scene::SpriteRenderer>(entity, scene::SpriteRenderer{.sprite = sprite});
    const core::Uuid uuid = scratch.uuid(entity);
    state.pendingCommand = makeCreateEntityTreeCommand(scene::saveEntityTree(scratch, entity), uuid, core::Uuid{},
                                                       editorFormat("Create {}", name));
    state.selection.set(uuid);
}

void requestCreateAnimatedSprite(ToolsState& state, std::span<const asset::AssetId> frames, std::string_view name, math::Vec3 position)
{
    if (state.database == nullptr || frames.empty())
    {
        return;
    }
    scene::Scene scratch;
    const auto play = [&](scene::Entity entity, asset::AssetId id, std::int32_t order) {
        // The first frame, which shows before the animator does anything.
        asset::AssetId first;
        if (const core::Result<std::vector<std::byte>> bytes = state.database->loadArtifact(id))
        {
            const core::Result<asset::SpriteFramesData> data = asset::decodeSpriteFrames(*bytes);
            if (data && !data->animations.empty() && !data->animations.front().frames.empty())
            {
                first = data->animations.front().frames.front();
            }
        }
        scratch.add<scene::SpriteRenderer>(entity, scene::SpriteRenderer{.sprite = first, .order = order});
        scratch.add<scene::SpriteAnimator>(entity, scene::SpriteAnimator{.frames = id});
    };
    const scene::Entity root = scratch.createEntity(std::string(name));
    scratch.add<scene::Transform>(root, scene::Transform{.position = position});
    if (frames.size() == 1)
    {
        play(root, frames.front(), 0);
    }
    for (std::size_t index = 0; frames.size() > 1 && index < frames.size(); ++index)
    {
        const asset::AssetInfo* const info = state.database->find(frames[index]);
        // "knight Sword" is the layer "Sword" of "knight".
        std::string layer = info != nullptr ? info->name : std::string("Layer");
        if (layer.starts_with(std::string(name) + " "))
        {
            layer.erase(0, name.size() + 1);
        }
        const scene::Entity child = scratch.createEntity(std::move(layer));
        scratch.add<scene::Transform>(child);
        static_cast<void>(scratch.setParent(child, root));
        play(child, frames[index], static_cast<std::int32_t>(index));
    }
    const core::Uuid uuid = scratch.uuid(root);
    state.pendingCommand = makeCreateEntityTreeCommand(scene::saveEntityTree(scratch, root), uuid, core::Uuid{}, editorFormat("Create {}", name));
    state.selection.set(uuid);
}

void requestCreateFromTexture(ToolsState& state, asset::AssetId texture, math::Vec3 position)
{
    const asset::AssetInfo* const info = state.database != nullptr ? state.database->find(texture) : nullptr;
    const std::optional<asset::SourceFile> source = info != nullptr ? state.database->sourceOf(texture) : std::nullopt;
    if (!source)
    {
        return;
    }
    std::vector<asset::AssetId> animated;
    asset::AssetId sprite;
    for (const asset::AssetId id : source->assets)
    {
        const asset::AssetInfo* const part = state.database->find(id);
        if (part != nullptr && part->type == asset::AssetType::SpriteFrames)
        {
            animated.push_back(id);
        }
        else if (part != nullptr && part->type == asset::AssetType::Sprite && !sprite.isValid())
        {
            sprite = id;
        }
    }
    if (!animated.empty())
    {
        requestCreateAnimatedSprite(state, animated, info->name, position);
    }
    else if (sprite.isValid())
    {
        requestCreateSprite(state, sprite, position);
    }
    else
    {
        DEVEX_LOG_WARNING("{} has no sprite: choose Single, Grid or Free under Sprites in the inspector, then Reimport", info->name);
    }
}

} // namespace devex::tools::detail

namespace devex::tools {

bool settingsShowTerminal(const std::filesystem::path& settingsFile)
{
    const core::Result<std::string> text = core::readTextFile(settingsFile);
    if (!text)
    {
        return false;
    }
    const core::Result<serialization::TextDocument> document = serialization::parseText(*text);
    if (!document)
    {
        return false;
    }
    for (const serialization::TextSection& section : document->sections)
    {
        if (section.type == "scripts")
        {
            return detail::readScriptSettings(section).showTerminal;
        }
    }
    return false;
}

} // namespace devex::tools
