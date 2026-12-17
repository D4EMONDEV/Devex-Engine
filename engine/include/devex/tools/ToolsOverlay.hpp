#pragma once
#include <devex/asset/Addon.hpp>

#include <devex/core/Export.hpp>

#include <devex/asset/MeshData.hpp>
#include <devex/asset/NavMeshData.hpp>
#include <devex/asset/SpriteData.hpp>
#include <devex/asset/TerrainMaps.hpp>
#include <devex/asset/TilesetData.hpp>
#include <devex/asset/import/AssetDatabase.hpp>
#include <devex/core/Error.hpp>
#include <devex/core/Time.hpp>
#include <devex/core/Uuid.hpp>
#include <devex/platform/Platform.hpp>
#include <devex/platform/Window.hpp>
#include <devex/render/Renderer.hpp>
#include <devex/render/RenderWorld.hpp>
#include <devex/scene/Scene.hpp>
#include <devex/tools/CommandHistory.hpp>
#include <devex/tools/ReleaseCheck.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace devex::particles {
class ParticleWorld;
} // namespace devex::particles

namespace devex::animation {
class AnimationWorld;
class Clip;
} // namespace devex::animation

namespace devex::navigation {
class NavigationWorld;
} // namespace devex::navigation

namespace devex::audio {
class AudioEngine;
class Clip;
} // namespace devex::audio

namespace devex::asset {
struct MemoryReport;
struct ThemeData;
} // namespace devex::asset

namespace devex::tools {

namespace detail {
struct ToolsState;
struct RemoteInspectionTarget;
struct RemoteInspectionView;
} // namespace detail

enum class ToolsMode : std::uint8_t
{
    // Panels drawn over the running game, shown and hidden with F1.
    Overlay,
    // The editor: scenes open in tabs and are shown in a viewport panel, where they are edited with
    // the mouse and gizmos, saved as project scenes, and played on request. Without a project, a
    // project manager lists, creates and opens projects.
    Editor,
};

enum class PlayState : std::uint8_t
{
    // Gameplay does not run; the editor camera shows the scene being edited.
    Editing,
    // Gameplay runs on a copy of the edited scene, seen through its primary camera.
    Playing,
    // Like Playing, with the simulation stopped.
    Paused,
};

// A supervised player owns its simulation and window; the editor keeps editing its own scene.
struct DEVEX_API ExternalPlayStatus
{
    bool running = false;
    bool starting = false;
    bool paused = false;
    bool stopping = false;
    bool debuggerAvailable = false;
    bool debuggerAttached = false;
    bool waitingForDebugger = false;
    std::uint32_t processId = 0;
};

// The windows and dialogs of the editor its menus open.
enum class EditorWindow : std::uint8_t
{
    EditorSettings,
    ProjectSettings,
    Export,
    Debugging,
    NewScript,
    About,
    // The Profiler panel, which records frames while it is open.
    Profiler,
    // The panels of the clips and of the state machines, in front of the others of their dock.
    Animation,
    Animator,
    // The panel of the tables of translations.
    Translations,
    // The panel that cuts images into sprites.
    Sprites,
    // The tiles, the terrains and the stamps that paint the selected tilemap.
    Tiles,
};

// The menus of the menu bar of the editor, in the order of their titles. The tools over a game have
// two, Edit and View, in the first two places.
enum class EditorMenu : std::uint8_t
{
    Scene,
    Edit,
    Project,
    Editor,
    Help,
};

// The state of the project's game code, shown by the editor.
struct DEVEX_API GameCodeStatus
{
    enum class State : std::uint8_t
    {
        // The project has no code/ folder.
        None,
        Building,
        // The module is loaded, from the latest successful build.
        Ready,
        Failed,
    };

    State state = State::None;
    // Details, such as the first compilation error.
    std::string message;
    // Source edits since the last build, waiting for automatic compilation or Ctrl+B.
    bool changesPending = false;
    // While it builds: the code being compiled ("C++", "C#"), the share of the build done when the
    // build counts its steps, and the last line the compiler printed.
    std::string step;
    std::optional<float> progress;
    std::string lastLine;
};

// What the editor reads and changes of the terrains of the project: their maps, loaded once and
// changed in place, then told which samples changed; whether they changed since they were saved, and
// that they were.
struct DEVEX_API TerrainAccess
{
    std::function<asset::TerrainMaps*(asset::AssetId terrain)> maps;
    std::function<void(asset::AssetId terrain, const asset::TerrainRegion& region)> changed;
    std::function<bool(asset::AssetId terrain)> edited;
    std::function<void(asset::AssetId terrain)> saved;
};

// Whether an unopened project's game code needs to be rebuilt for this engine.
struct DEVEX_API ProjectCodeStatus
{
    bool needsUpdate = false;
    std::string message;
};

// The C# debugger, as the editor shows it.
struct DEVEX_API DebuggerStatus
{
    // The project has C# code, loaded in .NET.
    bool available = false;
    bool attached = false;
    // Play waits for a debugger to attach before it starts.
    bool waiting = false;
    std::uint32_t processId = 0;
};

// A build of the engine that games can be exported with, found next to the editor.
struct DEVEX_API EngineBuildChoice
{
    // The name of its folder, such as "x64-release".
    std::string name;
    // "Debug" or "Release".
    std::string configuration;
};

// The progress or the outcome of the last export of the game.
struct DEVEX_API ExportStatus
{
    enum class State : std::uint8_t
    {
        Idle,
        Running,
        Succeeded,
        Failed,
    };

    State state = State::Idle;
    // The current step, a summary of the result, or the error.
    std::string message;
    // From 0 to 1 while running.
    float fraction = 0.0f;
    std::filesystem::path output;
    std::filesystem::path executable;
};

// A component the editor is asked to create, in C# or in C++.
struct DEVEX_API NewScript
{
    std::string name;
    bool csharp = true;
    std::string folder = "res://code";
};

// One error or warning of the last build of the game code, shown in the margin of its file.
struct DEVEX_API CodeDiagnostic
{
    std::filesystem::path path;
    int line = 1;
    int column = 1;
    std::string message;
    bool error = true;
};

// What the editor asks of the application, collected while its panels are drawn.
struct DEVEX_API EditorRequests
{
    bool play = false;
    // With play: start once a C# debugger is attached. Stop gives up waiting.
    bool waitForDebugger = false;
    bool stop = false;
    bool togglePause = false;
    // Advances one fixed update while paused.
    bool step = false;
    // A .dvxproj file to open in place of the current project.
    std::optional<std::filesystem::path> openProject;
    // Closes the project and goes back to the project manager.
    bool closeProject = false;
    bool quit = false;
    // Builds the game code now.
    bool buildCode = false;
    // Creates the code/ folder of a project that has none.
    bool createCode = false;
    // Exports the game as the export settings of the project say.
    bool exportGame = false;
    // With exportGame: for every platform that has what it needs, rather than the chosen one.
    bool exportAll = false;
    // Help > Copy System Report.
    bool systemReport = false;
    // Creates a component in a new file of the code folder and opens it in the code editor.
    std::optional<NewScript> newScript;
};

// Where the editor's 2D screen shows the interfaces of the scene it edits: laid out as the game lays
// them out on an image of `layoutSize` pixels, then scaled by `scale` and moved by `offset`, in
// pixels of the viewport image, into the frame of what the game shows.
struct DEVEX_API InterfaceFrame
{
    math::Vec2 layoutSize{0.0f};
    math::Vec2 offset{0.0f};
    float scale = 1.0f;
};

// Docked panels made with the interface of the engine, in a Godot-like theme: scene tree, inspector,
// file system, output and statistics, over the game or around the editor's viewport. Only one
// instance may exist at a time, since its panels share one theme.
// Whether the settings of the editor in this file ask for a terminal, read before the editor exists: the terminal
// then shows the log from its first line.
[[nodiscard]] DEVEX_API bool settingsShowTerminal(const std::filesystem::path& settingsFile);

class DEVEX_API ToolsOverlay
{
public:
    // Creates the tools over the platform and the renderer, which must outlive the overlay. Fonts and
    // icons come from resources/ next to the executable. The editor keeps the theme and the
    // projects of the user in userSettingsFile, by default in the user's data directory, and the
    // layout of its panels in each project.
    [[nodiscard]] static core::Result<std::unique_ptr<ToolsOverlay>> create(
        platform::Platform& platform, platform::Window& window, render::Renderer& renderer,
        ToolsMode mode = ToolsMode::Overlay, const std::filesystem::path& userSettingsFile = {});

    ~ToolsOverlay();

    ToolsOverlay(const ToolsOverlay&) = delete;
    ToolsOverlay& operator=(const ToolsOverlay&) = delete;

    [[nodiscard]] ToolsMode mode() const noexcept;

    // The editor is always visible.
    [[nodiscard]] bool isVisible() const noexcept;
    void setVisible(bool visible) noexcept;

    // True when the panels use the keyboard or the mouse, which gameplay should then ignore.
    [[nodiscard]] bool capturesKeyboard() const noexcept;
    [[nodiscard]] bool capturesMouse() const noexcept;
    // True while a field of the panels takes what is typed: typing stays on for it.
    [[nodiscard]] bool wantsTextInput() const noexcept;

    // Editor only: the language the 2D screen shows the interfaces of the scene in, while editing;
    // empty shows their texts as they are written, which are the keys of the translations.
    [[nodiscard]] const std::string& previewLanguage() const noexcept;

    // Editor only: whether what the last update showed moves on its own, or follows a button held:
    // a camera flying, a preview playing, a click awaiting the renderer. The editor then draws the
    // next frame without waiting for an event.
    [[nodiscard]] bool isAnimating() const noexcept;
    // Whether the editor draws every frame even when nothing changes, as Editor Settings > Display >
    // Update Continuously asks. The tools over a game always do.
    [[nodiscard]] bool updatesContinuously() const noexcept;
    // Editor only: whether the next update follows a wait for events. Its frame time, which the wait
    // lengthens, is left out of the statistics: the frame rate shown stays that of the frames drawn
    // one after the other.
    void setResting(bool resting) noexcept;
    // Keeps the profiler measuring with its panel closed, for a report the application writes.
    void setProfiling(bool profiling) noexcept;

    // Editor only: the size of the image the game is drawn into, in pixels, and where the mouse
    // sits inside it: the viewport while editing, the view of the game beside the scene while it
    // plays. The position is nothing while the pointer is outside it, which the interface of the
    // game reads so that its buttons answer where the game is shown.
    [[nodiscard]] math::Extent2D gamePixels() const noexcept;
    [[nodiscard]] std::optional<math::Vec2> gamePointer() const noexcept;
    // Editor only: false while the game plays and the center shows the scene alone.
    [[nodiscard]] bool gameShown() const noexcept;
    // Editor only: the render::RenderView the game is drawn into while it plays beside the scene,
    // whose pictures are those of the game (the thumbnails of its saves); nothing otherwise.
    [[nodiscard]] std::optional<std::uint32_t> gameView() const noexcept;
    // Editor only: while the 2D screen edits a scene, where its interfaces are drawn. Nothing
    // otherwise: the 3D screen does not show them, and a game that plays draws its own.
    [[nodiscard]] std::optional<InterfaceFrame> interfaceFrame() const noexcept;

    // Builds this frame's panels for the scene and queues them for the renderer's next endFrame.
    // In the editor, the scene is the one being edited, or the copy being played. While hidden,
    // only the frame time statistics are recorded.
    void update(scene::Scene& scene, core::Duration frameDelta, PlayState playState = PlayState::Editing);

    // Editor only: gives the frame the viewport size and, while editing, the editor camera, then
    // adds the grid, light and camera icons, the gizmo, selection outlines and picking. The world
    // transforms of the scene must be up to date.
    void prepareRender(scene::Scene& scene, render::RenderWorld& world, PlayState playState);

    // Editor only: takes the pictures the tools asked the renderer for out of those it answered,
    // such as the faces of the reflection probes they bake; the others stay.
    void receiveCaptures(std::vector<render::CapturedImage>& captures);
    // Editor only: bakes every reflection probe of the edited scene over the next frames, as Bake All
    // of their inspector does; the probes then point at their captures, as one undoable step.
    void bakeReflectionProbes(scene::Scene& scene);
    [[nodiscard]] bool isBakingProbes() const noexcept;
    // How the last bake went, or "Baking..." while one runs.
    [[nodiscard]] const std::string& probeBakeStatus() const noexcept;
    // Editor only: bakes every light probe volume of the edited scene over the next frames, bounce
    // after bounce, as Bake in their inspector does; the volumes then point at their light, as one
    // undoable step.
    void bakeIrradianceVolumes(scene::Scene& scene);
    [[nodiscard]] bool isBakingVolumes() const noexcept;
    [[nodiscard]] const std::string& volumeBakeStatus() const noexcept;

    // Editor only: the requests made since the last call.
    [[nodiscard]] EditorRequests takeRequests() noexcept;

    // Editor only: the state of the game code, shown in the menu bar.
    // How the editor reaches the maps of terrains, to sculpt and paint them.
    void setTerrains(TerrainAccess access);
    void setGameCodeStatus(GameCodeStatus status);
    // Editor only: the game crashed and stopped. A dialog tells what went wrong, warns that the crash
    // may have damaged the editor and offers to save the scenes.
    void reportGameCrash(std::string report);
    [[nodiscard]] bool automaticCodeCompilation() const;
    [[nodiscard]] bool playInSeparateProcess() const;
    // How many games Play starts, and whether they connect to one another by themselves.
    [[nodiscard]] std::uint32_t playInstances() const;
    [[nodiscard]] bool connectPlayInstances() const;
    // Where the window of a single game Play starts goes, in the usable area of the screen of the editor, for a window
    // of that size; nothing leaves it to the system.
    [[nodiscard]] std::optional<platform::ScreenArea> playWindowArea(const platform::ScreenArea& usable, math::Extent2D window) const;
    void setExternalPlayStatus(ExternalPlayStatus status);
    [[nodiscard]] detail::RemoteInspectionTarget remoteInspectionTarget() const;
    void setRemoteInspection(detail::RemoteInspectionView view);
    void setAddonCommands(std::vector<asset::AddonCommand> commands);
    using AddonCommandExecutor = std::function<core::Result<void>(scene::Scene&, std::string_view,
                                                                  std::span<const scene::Entity>)>;
    void setAddonCommandExecutor(AddonCommandExecutor executor);
    void openInPreferredEditor(const std::filesystem::path& file);
    // Editor only: checks projects when the project manager refreshes its list. The application
    // supplies the check so that the tools do not load game code or depend on the runtime.
    void setProjectCodeStatusProvider(std::function<ProjectCodeStatus(const asset::Project&)> provider);
    // Editor only: whether a C# debugger is attached, or awaited.
    void setDebuggerStatus(DebuggerStatus status);

    // Editor only: the engine builds that games can be exported with, and the state of the export.
    void setEngineBuilds(std::vector<EngineBuildChoice> builds);
    // The architectures that games can be exported for on Android, and what is missing to do it, asked again as the
    // tools chosen in Editor Settings > Export change.
    void setAndroidExport(std::vector<std::string> abis, std::function<std::string()> problem);
    // What stands in the way of exporting for the other desktop system; empty when nothing does.
    void setOtherDesktopExport(std::string problem);
    // What stands in the way of exporting for the web: the player missing next to the editor, and what a project asks
    // that the web does not do; empty when nothing does.
    void setWebExport(std::string problem, std::function<std::string(const asset::Project&)> projectProblem);
    void setExportStatus(ExportStatus status);
    // Opens the window of the export, as Project > Export Game does.
    void showExportWindow() noexcept;
    // How to read the internet, for the project list to look for a newer Devex; without it, it does not look.
    void setTextFetcher(TextFetcher fetcher);
    // The newer version the project list announces; empty when there is none.
    [[nodiscard]] std::string announcedRelease() const;

    // Editor only: whether the application may close now. When scenes have unsaved changes, the
    // editor asks what to do with them first, and requests to quit once they are saved or dropped.
    // The scene is the edited one, not a copy being played.
    [[nodiscard]] bool confirmClose(scene::Scene& editedScene);
    // The file of the scene being edited, empty for a scene never saved.
    [[nodiscard]] std::filesystem::path scenePath() const;

    // Editor only: calls the function with the scenes of the tabs in the background, which live in
    // the editor rather than in the application.
    void forEachBackgroundScene(const std::function<void(scene::Scene&)>& function);
    // Editor only: the scene of the tab in the background that shows this file, null without one.
    [[nodiscard]] const scene::Scene* backgroundScene(const std::filesystem::path& path) const;

    // Lists the project assets in the panels; null when there is no project. The database must
    // outlive the overlay or be replaced first. In the editor, a new project opens its last scene
    // on the next update, unless the application already filled the scene.
    void setAssetDatabase(asset::AssetDatabase* database) noexcept;
    // Opens an existing UTF-8 file in the dockable text editor.
    void openTextFile(const std::filesystem::path& file);
    // Selects the entities of the scene, the last one active, as clicks in the scene tree do; the
    // inspector then shows them.
    void select(std::span<const core::Uuid> entities);
    // Shows an asset of the project in the inspector, as a click in FileSystem does.
    void selectAsset(asset::AssetId asset);
    // Opens a window or a dialog of the editor, as its menu does.
    void openWindow(EditorWindow window);
    // Opens a menu of the menu bar under its title, as a click on the title does, and closes the menu
    // that is open.
    void openMenu(EditorMenu menu);
    void closeMenu();

    // Lets the panels preview audio clips on the mixer, which must outlive the overlay, with the
    // clips the function loads. Without it, clips show but cannot be heard.
    void setAudio(audio::AudioEngine* engine, std::function<std::shared_ptr<const audio::Clip>(asset::AssetId)> clips);

    // Lets the Animation panel load clips, and follow the animations of the game while it plays
    // (null outside Play).
    void setAnimationClips(std::function<std::shared_ptr<const animation::Clip>(asset::AssetId)> clips);
    // Lets the inspector show which fields of an element its style sets, and open its theme.
    void setThemes(std::function<std::shared_ptr<const asset::ThemeData>(asset::AssetId)> themes);
    // Where the previews of textures and sprites come from: the textures of the renderer, their size
    // in pixels, and the rectangles of the sprites.
    void setSpriteSources(std::function<render::TextureHandle(asset::AssetId)> textures,
                          std::function<math::Extent2D(asset::AssetId)> textureSizes,
                          std::function<std::shared_ptr<const asset::SpriteData>(asset::AssetId)> sprites,
                          std::function<std::shared_ptr<const asset::TilesetData>(asset::AssetId)> tilesets);
    // What the navigation tools read: the meshes of mesh colliders, to bake navigation meshes, and
    // the baked navigation meshes, to draw them.
    void setNavigationSources(std::function<const asset::MeshData*(asset::AssetId)> meshes,
                              std::function<std::shared_ptr<const asset::NavMeshData>(asset::AssetId)> navMeshes);
    // Lets the inspector list the blend shapes of a mesh, with the weights its file gives them.
    void setBlendShapes(std::function<std::vector<std::pair<std::string, float>>(asset::AssetId)> shapes);
    // Lets the profiler show what the loaded assets take.
    void setMemoryReport(std::function<asset::MemoryReport()> report);
    // Lets the status bar tell how many assets are loading in the background.
    void setPendingLoads(std::function<std::size_t()> pending);
    // A key went down, even while the tools had the keyboard: the input settings bind keys by
    // their place.
    void notifyKeyPressed(platform::Key key) noexcept;
    void setAnimationWorld(animation::AnimationWorld* world) noexcept;
    // The navigation of the game while it plays, whose agents show their paths; null otherwise.
    void setNavigationWorld(navigation::NavigationWorld* world) noexcept;
    // Lets the inspector restart the emitter it shows, and tell how many particles it has.
    void setParticleWorld(particles::ParticleWorld* world) noexcept;

    // Editor only: what the last build of the game code reported, shown in the margin of the text
    // editor on the lines the compiler named.
    void setCodeDiagnostics(std::vector<CodeDiagnostic> diagnostics);
    // Editor only: what the last update of the asset database imported. The errors of shaders go to
    // the console and to the margin of the text editor.
    void assetsChanged(std::span<const asset::AssetEvent> events);

    [[nodiscard]] CommandHistory& history() noexcept;

private:
    explicit ToolsOverlay(std::unique_ptr<detail::ToolsState> state) noexcept;

    std::unique_ptr<detail::ToolsState> m_state;
};

} // namespace devex::tools
