#include "EditorPlay.hpp"
#include "GameCodeBuilder.hpp"
#include "GlobalScenes.hpp"
#include "ManagedCodeBuilder.hpp"
#include "ManagedGame.hpp"
#ifdef __ANDROID__
#include <dlfcn.h>
#endif
#include <devex/animation/AnimationWorld.hpp>
#include <devex/animation/InverseKinematics.hpp>
#include <devex/animation/SpriteAnimation.hpp>
#include <devex/animation/TweenWorld.hpp>
#include <devex/asset/AssetId.hpp>
#include <devex/asset/Package.hpp>
#include <devex/asset/Primitives.hpp>
#include <devex/asset/Project.hpp>
#include <devex/asset/import/TextureProcessing.hpp>
#include <devex/audio/AudioEngine.hpp>
#include <devex/core/Assert.hpp>
#include <devex/core/BuildInfo.hpp>
#include <devex/core/File.hpp>
#include <devex/core/Log.hpp>
#include <devex/core/Path.hpp>
#include <devex/core/Profiler.hpp>
#include <devex/particles/ParticleWorld.hpp>
#include <devex/scene/Components.hpp>

#include <devex/platform/CrashHandler.hpp>
#include <devex/platform/DesktopEntry.hpp>
#include <devex/platform/Process.hpp>
#include <devex/runtime/Application.hpp>
#include <devex/runtime/ComponentViews.hpp>
#include <devex/runtime/CsgWorld.hpp>
#include <devex/runtime/TilePrefabs.hpp>
#include <devex/runtime/Coroutine.hpp>
#include <devex/runtime/DisplayStretch.hpp>
#include <devex/runtime/FixedTimestep.hpp>
#include <devex/runtime/GameExport.hpp>
#include <devex/runtime/GameModule.hpp>
#include <devex/runtime/GridWorld.hpp>
#include <devex/runtime/NetworkReplication.hpp>
#include <devex/runtime/SystemReport.hpp>
#include <devex/runtime/PathFollowers.hpp>
#include <devex/scene/AssetReferences.hpp>
#include <devex/scene/ComponentRegistry.hpp>
#include <devex/scene/Prefab.hpp>
#include <devex/scene/SceneSerializer.hpp>
#include <devex/runtime/Cameras2D.hpp>
#include <devex/runtime/SceneExtraction.hpp>
#include <devex/scene/UiComponents.hpp>
#include <devex/tools/ToolsOverlay.hpp>
#include <devex/ui/Color.hpp>
#include <devex/ui/DrawList.hpp>
#include <devex/ui/GlyphAtlas.hpp>
#include <devex/ui/Layout.hpp>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>

// The entry points of the C++ of a game (DEVEX_GAME_MODULE), defined by the web player made for it, since a browser loads
// no library. They stay null in a web player without game code.
extern "C" __attribute__((weak)) std::uint32_t devexGameApiVersion();
extern "C" __attribute__((weak)) void devexRegisterGameModule(devex::runtime::GameRegistry* registry);

// Tells the page that the game has quit, for it to say so.
EM_JS(void, devexGameEnded, (int code), {
    if (Module.devexEnded) {
        Module.devexEnded(code);
    }
});
#endif

#include <algorithm>
#include <atomic>
#include <optional>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <chrono>
#include <cstdlib>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <variant>

namespace devex::runtime {

namespace detail {

struct EngineServices
{
    platform::Platform& platform;
    platform::Window& window;
    render::Renderer* renderer = nullptr;
    scene::Scene& scene;
    AssetManager& assets;
    core::JobSystem& jobs;
    tools::ToolsOverlay* tools = nullptr;
    // The mixer of the process; null without audio.
    audio::AudioEngine* audio = nullptr;
    // The project opened, replaced when the editor opens another one.
    std::unique_ptr<asset::AssetDatabase>& database;
    // The package of an exported game, played instead of a project.
    std::unique_ptr<asset::PackageReader>& package;
};

// Sets the icon of the window from the game's settings: the pixels kept in its package, or the
// source image of the icon texture in a project.
void applyWindowIcon(platform::Window& window, const asset::AssetDatabase* database, const asset::PackageReader* package)
{
    if (package != nullptr)
    {
        const core::Result<std::optional<asset::PackageIcon>> icon = package->icon();
        if (!icon)
        {
            DEVEX_LOG_WARNING("The game has no icon: {}", icon.error());
        }
        else if (*icon)
        {
            window.setIcon((*icon)->rgba, (*icon)->width, (*icon)->height);
        }
        return;
    }
    if (database == nullptr || !database->project().window.icon.isValid())
    {
        return;
    }
    const std::optional<asset::SourceFile> source = database->sourceOf(database->project().window.icon);
    const std::optional<std::filesystem::path> path =
        source ? database->project().absolutePath(source->path) : std::nullopt;
    const core::Result<std::vector<std::byte>> bytes =
        path ? core::readBinaryFile(*path) : core::makeError(core::ErrorCode::NotFound, "the icon texture is missing");
    const core::Result<asset::Image> image =
        bytes ? asset::decodeImage(*bytes) : core::Result<asset::Image>(std::unexpected(bytes.error()));
    if (!image)
    {
        DEVEX_LOG_WARNING("The game has no icon: {}", image.error());
        return;
    }
    window.setIcon(image->rgba, image->width, image->height);
}

// Before the editor works on a project another version of Devex saved: an older one is copied and becomes current, and
// a newer one stays what it says it is, whoever chose to open it.
void prepareProjectForEditing(const std::filesystem::path& projectFile)
{
    core::Result<asset::Project> project = asset::loadProject(projectFile);
    if (!project)
    {
        return;
    }
    const std::string saved = project->engineVersion.empty() ? std::string("an older Devex") : std::format("Devex {}", project->engineVersion);
    if (asset::projectAge(*project) == asset::ProjectAge::Newer)
    {
        DEVEX_LOG_WARNING("{} was last saved with {}, newer than this one: what this version does not know of its files is lost when they are saved",
                          project->name, saved);
    }
    else if (asset::projectAge(*project) == asset::ProjectAge::Older)
    {
        if (core::Result<std::filesystem::path> backup = asset::upgradeProject(*project))
        {
            DEVEX_LOG_INFO("{} comes from {}: its files are copied to {}", project->name, saved, core::toUtf8(*backup));
        }
        else
        {
            DEVEX_LOG_ERROR("Cannot copy the files of {} before opening it: {}", project->name, backup.error());
        }
    }
}

// `origin` says in the log who asked for the project: "the command line", "the project manager".
[[nodiscard]] core::Result<std::unique_ptr<asset::AssetDatabase>> openProject(const std::filesystem::path& projectFile,
                                                                             core::JobSystem& jobs, bool watchAssets,
                                                                             std::string_view origin)
{
    const auto start = std::chrono::steady_clock::now();
    const core::Result<asset::Project> project = asset::loadProject(projectFile);
    if (!project)
    {
        return std::unexpected(project.error());
    }
    core::Result<std::unique_ptr<asset::AssetDatabase>> opened =
        asset::AssetDatabase::open(*project, jobs, {.watchFiles = watchAssets});
    if (!opened)
    {
        return core::makeError(opened.error().code, "cannot open the assets of {}: {}", project->name,
                               opened.error().message);
    }
    DEVEX_LOG_INFO("Project {} at {}, from {}: {} source files, {} imports queued, read in {:.2f} s", project->name,
                   core::toUtf8(project->root), origin, (*opened)->sources().size(), (*opened)->pendingImports(),
                   std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
    return opened;
}

// An export of the game running on its own thread, for the editor.
class ExportJob
{
public:
    explicit ExportJob(ExportPlan plan)
        : m_thread([this, plan = std::move(plan)] { run(plan); })
    {
    }

    // Asks the export to stop, and waits for it.
    ~ExportJob()
    {
        m_cancel = true;
        if (m_thread.joinable())
        {
            m_thread.join();
        }
    }

    ExportJob(const ExportJob&) = delete;
    ExportJob& operator=(const ExportJob&) = delete;

    [[nodiscard]] tools::ExportStatus status() const
    {
        const std::scoped_lock lock(m_mutex);
        return m_status;
    }

    [[nodiscard]] bool finished() const noexcept
    {
        return m_finished;
    }

private:
    void run(const ExportPlan& plan)
    {
        const core::Result<ExportResult> result = exportGame(
            plan,
            [this](const ExportProgress& progress) {
                const std::scoped_lock lock(m_mutex);
                m_status.message = progress.step;
                m_status.fraction = progress.fraction;
            },
            &m_cancel);
        {
            const std::scoped_lock lock(m_mutex);
            if (result)
            {
                m_status = {
                    .state = tools::ExportStatus::State::Succeeded,
                    .message = std::format("Exported in {:.1f} s: {} assets, {:.1f} MB of package", result->seconds,
                                           result->assets, static_cast<double>(result->packageBytes) / (1024.0 * 1024.0)),
                    .fraction = 1.0f,
                    .output = result->output,
                    .executable = result->executable,
                };
                DEVEX_LOG_INFO("Exported {} to {} in {:.1f} s", plan.project.name, core::toUtf8(result->output),
                               result->seconds);
            }
            else
            {
                m_status = {.state = tools::ExportStatus::State::Failed, .message = result.error().message};
                DEVEX_LOG_ERROR("The export failed: {}", result.error());
            }
        }
        m_finished = true;
    }

    mutable std::mutex m_mutex;
    tools::ExportStatus m_status{.state = tools::ExportStatus::State::Running, .message = "Starting the export"};
    std::atomic<bool> m_cancel{false};
    std::atomic<bool> m_finished{false};
    // Last, so that it starts once the rest exists.
    std::thread m_thread;
};

class ApplicationRunner
{
public:
    ApplicationRunner(Application& application, const ApplicationConfig& config,
                      const EngineServices& services) noexcept;
    ~ApplicationRunner();

    ApplicationRunner(const ApplicationRunner&) = delete;
    ApplicationRunner& operator=(const ApplicationRunner&) = delete;

    // The whole run: start, then frames until the application quits, then finish.
    [[nodiscard]] int execute();
    // What comes before the first frame: the exit code when the application cannot start.
    [[nodiscard]] std::optional<int> start();
    // One turn of the loop; false once the application asked to quit.
    [[nodiscard]] bool frame();
    // What comes after the last frame: the exit code.
    [[nodiscard]] int finish();

    [[nodiscard]] asset::AssetDatabase* database() const noexcept;
    [[nodiscard]] asset::AssetSource* assetSource() const noexcept;
    // Replaces the scene the application sees with a scene asset, restarting the game when it runs.
    [[nodiscard]] core::Result<void> loadScene(asset::AssetId sceneAsset);
    [[nodiscard]] core::Result<scene::Scene> readScene(asset::AssetId sceneAsset);
    // Replaces the scene, restarting the game's worlds and systems when it plays.
    [[nodiscard]] core::Result<void> replaceScene(scene::Scene loaded, asset::AssetId sceneAsset,
                                                  bool restoring = false);
    [[nodiscard]] core::Result<void> startGlobalScenes(scene::Scene& scene);
    void loadSceneInBackground(asset::AssetId sceneAsset);
    // Replaces the scene with the one loading in the background once what it shows is ready.
    void updateBackgroundScene();
    [[nodiscard]] std::optional<float> sceneLoadingProgress() const noexcept;

private:
    using Clock = std::chrono::steady_clock;

    // A minimized window shows nothing: keep simulating in real time without spinning the CPU.
    static constexpr std::chrono::milliseconds minimizedFrameTime{50};
    // The editor rests while nothing moves, as the low processor mode of Godot does: it draws every
    // frame while something moves or the user acts, and for restDelay after; then one frame at each
    // event, and one every restBeat for the caret, the tooltips and the work of other threads.
    static constexpr std::chrono::milliseconds restDelay{500};
    static constexpr std::chrono::milliseconds restBeat{250};

    [[nodiscard]] bool isEditor() const noexcept;
    // Loads the tables of translations again when they changed, follows the language the editor
    // previews while editing, and keeps the language the game chose as the player's.
    void updateLocalization();
    // The language a game starts in: the one the editor tests, the player's, the system's, or the
    // fallback language of the project.
    void chooseLanguage();
    // Editor only: whether what the last frame showed moves on its own, or the editor is asked to
    // draw every frame, so that it does not rest.
    [[nodiscard]] bool isAnimating() const;
    void handleEvent(const platform::Event& event);
    // Asks to quit, which the editor may postpone to ask about unsaved changes.
    void requestClose();
    // Whether the Back button of Android quits the game: as in Godot, unless the project turned that
    // off or one of its input actions reads the Back key.
    [[nodiscard]] bool quitsOnBack() const;
    // Runs the updates and the rendering of one frame. Also called from the operating system's
    // modal loop while the window is being resized, where events cannot be polled.
    void runFrame();
    void runGameplay(std::chrono::nanoseconds frameTime);
    // In the editor, the gameplay of Play runs under a guard: a crash of the game stops it rather
    // than the editor.
    void runGuardedGameplay(std::chrono::nanoseconds frameTime);
    // Animation, interface, transforms, physics interpolation and audio, after the gameplay.
    void updateFrameWorlds(std::chrono::nanoseconds frameTime, bool interpolate,
                           std::optional<std::chrono::nanoseconds> gameplayTime);
    void updateRenderTransforms(bool interpolate);
    // Loads the scene that game systems asked for, if any.
    void loadRequestedScene();
    void render(bool gameplay);
    void handleEditorRequests(tools::EditorRequests requests);
    // What Play starts, as the editor holds it: unsaved changes are part of it.
    struct SceneToPlay
    {
        scene::Scene scene;
        asset::AssetId asset;
    };
    [[nodiscard]] core::Result<SceneToPlay> sceneToPlay();
    void shareSystemReport();
    void startPlaying();
    void startExternalPlay(bool waitForDebugger);
    void updatePlayerControl();
    [[nodiscard]] bool gameplayPaused() const noexcept;
    // Whether the game waits because its window has not the focus, as its project asks.
    [[nodiscard]] bool unfocusedPause() const noexcept;
    // The time of the game in a frame, as fast as the game asked to run.
    [[nodiscard]] std::chrono::nanoseconds gameTime(std::chrono::nanoseconds frameTime) const noexcept;
    // Starts Play once a C# debugger attaches, and tells the editor about the debugger.
    void updateDebugger();
    void stopPlaying();
    // Stops under a guard: stopping runs code of the game too (OnDestroy, the destructors of its
    // components), and a crash there leaves the game as it is.
    void stopPlayingSafely();
    // After a crash of the game in Play: stops it, loads its module again and tells the editor.
    void stopAfterCrash(const std::string& report);
    // The edited scene comes back, and what the game had (its scene, its worlds) is kept rather than
    // destroyed: its code may still point into it, or be what broke.
    void abandonPlay();
    void switchProject(const std::filesystem::path& projectFile);
    // Drops the project and everything loaded from it; the editor shows its project manager.
    void closeProject();
    // Calls the function with every scene the game code may have components in: the edited scene,
    // the played copy and the scenes of the editor's background tabs.
    void forEachScene(const std::function<void(scene::Scene&)>& function);
    // Applies finished imports. In the editor, prefab instances in the edited scenes follow their
    // changed prefabs: they are saved against the previous prefabs, whose texts the asset manager
    // still has, then loaded again with the new ones. A game that plays keeps its instances.
    void handleAssetEvents(asset::AssetDatabase& database);

    // Game code of the project: loaded when a project opens, built by the editor, reloaded when a
    // new build appears.
    void openGameCode();
    // Outside the editor, builds the code of the project when it is out of date, before any of it
    // loads: a module built for another engine shares the layout of engine types and would not
    // survive loading into this one.
    [[nodiscard]] core::Result<void> buildOutdatedGameCode();
    void closeGameCode();
    void loadGameModule();
    // Tells the network which methods the game code can have called: when either of them comes.
    void declareGameRpcs();
    void unloadGameModule();
    void updateGameCode();
    // C#: the runtime of the process, then the assembly a project builds from its C# files. With
    // rebuild, or when it is out of date, the assembly is built before it loads rather than loaded
    // old first.
    void openManagedCode(bool rebuild = false);
    // Gives the C# code of the project views of its C++ components, and builds it again when they change.
    void writeGameComponentViews();
    void loadManagedAssembly();
    void unloadManagedAssembly();
    void updateManagedCode();
    void runSystems(SystemPhase phase, core::Duration delta, bool keepManagedInstances = false);
    // The physics world lives while gameplay runs: from startup outside the editor, during Play in it.
    void createPhysics();
    void destroyPhysics();
    // The sounds of the game live alongside the physics. Game code may change the volumes of the
    // groups: they start from the project's settings when the game starts, and follow them when
    // the project changes.
    void createAudio();
    void destroyAudio();
    // The animations of the game live alongside its sounds; the editor also poses skeletons
    // outside Play, which the Animation panel drives.
    void createAnimation();
    void destroyAnimation();
    void createUi();
    void destroyUi();
    // The input actions live as long as the game, across its scenes: their contexts and the
    // bindings of the player are the game's, which keeps the bindings in the folder of the user.
    void createInput();
    void destroyInput();
    [[nodiscard]] std::optional<std::filesystem::path> bindingsFile() const;
    void saveBindings();
    [[nodiscard]] std::string sceneName(asset::AssetId scene) const;
    // Where what the player keeps goes, found without making it; nothing without a project.
    [[nodiscard]] std::optional<std::filesystem::path> userDirectory() const;
    // The saves and the settings of the player live as long as the game. The settings apply to
    // the mixer, and to the window outside the editor.
    void createGameData();
    void destroyGameData();
    void applyPlayerSettings();
    // After the updates: settings written, pictures asked for, a saved scene put in place.
    void updateGameData();
    // Writes the pictures of the saves the renderer captured.
    void writeThumbnails();
    // The picture of the window the configuration asks for, then the end of the application.
    void requestScreenshot();
    void writeScreenshot(render::CapturedImage& captured);
    void writeProfileReport();
    // The boot splash of the project while the game starts, kept up for the least time it asks.
    void showBootSplash();
    void drawBootSplash();
    void holdBootSplash(Clock::time_point shownAt);
    // How the game fits its window, or the view of the game the editor plays, this frame.
    void updateStretch();
    [[nodiscard]] DisplayStretch stretchFor(math::Extent2D shown) const;
    // The shape of the image the game is shown in, for its 2D cameras.
    [[nodiscard]] GameView2D gameView2D() const;
    void updateUi(std::chrono::nanoseconds frameTime);
    // Appends the canvases of the scene to the frame, over the game.
    void buildUi(render::RenderWorld& world);
    // Before the transforms of the frame: clips advance and pose the bones they drive.
    void updateAnimation(std::chrono::nanoseconds frameTime);
    void updateParticles(std::chrono::nanoseconds frameTime);
    void applyAudioSettings();
    // After the transforms of the frame are final: sounds follow their entities, and pause with
    // the game in the editor.
    void updateAudio(std::chrono::nanoseconds frameTime);
    [[nodiscard]] tools::GameCodeStatus gameCodeStatus() const;
    // The errors and warnings of the last builds of the C++ and C# code, for the text editor.
    [[nodiscard]] std::vector<tools::CodeDiagnostic> codeDiagnostics() const;
    // Writes the file of a new component and opens it in the code editor of the system.
    void createScript(const tools::NewScript& script);
    // Starts a requested export once imports and builds are done, and shows its progress.
    void updateExport();
    void startExport();

    // Starts the fixed updates from a whole step, at the rate of the project when there is one.
    void restartTimestep();

    Application& m_application;
    EngineServices m_services;
    std::uint32_t m_fixedUpdateRate;
    std::uint32_t m_maxFixedSteps;
    bool m_watchAssets;
    platform::WindowId m_mainWindow;
    FixedTimestep m_timestep;
    core::Duration m_fixedDelta;
    std::chrono::nanoseconds m_frameBudget;
    // What the game starts with, while the player has not chosen.
    bool m_configuredVsync = true;
    std::uint32_t m_configuredMaxFrameRate = 0;
    // The size last given to the window, as the player chose it.
    std::optional<math::Extent2D> m_appliedWindowSize;
    Clock::time_point m_previousFrame;
    // The last event or frame that moved something, after which the editor rests.
    Clock::time_point m_lastActivity;
    // The last frame showed animated tiles, which the editor plays.
    bool m_animatedTiles = false;
    bool m_inFrame = false;
    int m_exitCode = EXIT_SUCCESS;
    tools::PlayState m_playState = tools::PlayState::Editing;
    PlayGroup m_externalPlay;
    std::unique_ptr<EditorPlayClient> m_editorClient;
    // The copy of the scene that plays in the editor.
    std::optional<scene::Scene> m_playScene;
    bool m_stepRequested = false;
    bool m_loadGameCode;
    std::unique_ptr<GameModule> m_game;
    std::unique_ptr<ManagedGame> m_managed;
    std::optional<ManagedCodeBuilder> m_managedBuilder;
    std::filesystem::file_time_type m_managedAssemblyTime{};
    // Set when C# code asks the game to end.
    bool m_enablePhysics;
    std::unique_ptr<physics::PhysicsWorld> m_physics;
    std::unique_ptr<physics2d::Physics2DWorld> m_physics2d;
    std::unique_ptr<navigation::NavigationWorld> m_navigation;
    std::unique_ptr<audio::AudioWorld> m_audio;
    std::unique_ptr<net::Multiplayer> m_multiplayer;
    std::unique_ptr<NetworkReplication> m_replication;
    PathFollowers m_pathFollowers;
    CsgWorld m_csg;
    TilemapCache m_tiles;
    TilePrefabs m_tilePrefabs;
    GridWorld m_grids;
    std::unique_ptr<animation::AnimationWorld> m_animation;
    std::vector<math::Vec3> m_animationViews;
    std::unique_ptr<animation::TweenWorld> m_tweens;
    // The particles of the scene shown, the one the editor edits included, which it previews.
    std::unique_ptr<particles::ParticleWorld> m_particles;
    // The clock animated tiles follow, in seconds.
    double m_tileClock = 0.0;
    // The coroutines of the game module, whose frames are destroyed before it unloads.
    CoroutineScheduler m_coroutines;
    std::unique_ptr<ui::UiWorld> m_ui;
    // The letters of the interface of the game, drawn at the size they are shown.
    std::unique_ptr<ui::GlyphAtlas> m_glyphs;
    std::unique_ptr<InputActions> m_actions;
    std::filesystem::path m_userDirectory;
    std::unique_ptr<SaveGames> m_saves;
    std::unique_ptr<PlayerSettings> m_settings;
    // The translations of the project and the language shown.
    asset::Localization m_localization;
    // The tables are read again before the next frame: an import or another project changed them.
    bool m_translationsChanged = true;
    // The language the engine last chose for the game: another one comes from the game, and is kept
    // as the player's choice.
    std::string m_chosenLanguage;
    // The language the editor last previewed; nothing once the game has shown another.
    std::optional<std::string> m_previewedLanguage;
    // The scene asset that plays, and the files the captures in flight go to.
    asset::AssetId m_sceneAsset;
    std::map<std::uint64_t, std::filesystem::path> m_thumbnailCaptures;
    // The picture of the window asked for by the configuration, the frames it has waited for the
    // assets to settle, and its request once made.
    std::filesystem::path m_screenshot;
    std::uint32_t m_screenshotSettled = 0;
    std::optional<std::uint64_t> m_screenshotRequest;
    // The report of the profiler asked for by the configuration, and the frames measured so far.
    std::filesystem::path m_profileReport;
    std::optional<std::uint32_t> m_profiledFrames;
    // The themes of the scene being edited, applied outside Play so that the 2D screen and the
    // inspector show the interface as the game will.
    ui::ThemeApplier m_editedThemes;
    // A canvas of the edited scene, laid out for the 2D screen of the editor.
    ui::LayoutResult m_editedLayout;
    // The stick of the pad on the previous frame, so that pushing it moves the focus once.
    math::Vec2 m_uiStick{0.0f};
    // How the game fits its window this frame, as its project asks.
    DisplayStretch m_stretch;
    // The image of the boot splash, once read.
    render::TextureHandle m_splashTexture;
    // The audio settings the mixer has, to follow changes to the project.
    std::optional<asset::AudioSettings> m_audioSettings;
    // The Start systems ran for the scene that plays.
    bool m_gameStarted = false;
    bool m_waitingForDebugger = false;
    // A scene asked for by game systems, loaded once the updates of the frame are done.
    std::optional<asset::AssetId> m_sceneToLoad;
    // A scene read and built, whose assets load before it replaces the current one.
    struct BackgroundScene
    {
        asset::AssetId asset;
        scene::Scene scene;
        std::vector<asset::AssetId> assets;
        float progress = 0.0f;
    };
    std::optional<BackgroundScene> m_backgroundScene;
    std::optional<GameCodeBuilder> m_gameBuilder;
    bool m_apiRebuildAttempted = false;
    bool m_openManagedAfterBuild = false;
    std::string m_gameLoadError;
    std::unique_ptr<ExportJob> m_export;
    bool m_exportWaiting = false;
    // The platforms an Export All has left, the first being the one under way.
    std::vector<std::string> m_exportQueue;
    std::vector<std::filesystem::path> m_exportedFolders;
    // The build of the library that is loaded, and when to look for a newer one.
    std::filesystem::file_time_type m_gameLibraryTime{};
    Clock::time_point m_nextLibraryCheck{};
};

ApplicationRunner::ApplicationRunner(Application& application, const ApplicationConfig& config,
                                     const EngineServices& services) noexcept
    : m_application(application)
    , m_services(services)
    , m_fixedUpdateRate(config.fixedUpdateRate)
    , m_maxFixedSteps(config.maxFixedStepsPerFrame)
    , m_watchAssets(config.watchAssets)
    , m_mainWindow(services.window.id())
    , m_timestep(config.maxFixedStepsPerFrame > 0 ? FixedTimestep::fromRate(config.fixedUpdateRate, config.maxFixedStepsPerFrame)
                                                  : FixedTimestep::fromRate(config.fixedUpdateRate))
    , m_fixedDelta(m_timestep.step())
    , m_frameBudget(config.maxFrameRate == 0
                        ? std::chrono::nanoseconds::zero()
                        : std::chrono::nanoseconds(std::chrono::seconds(1)) / config.maxFrameRate)
    , m_configuredVsync(config.presentMode == render::PresentMode::Fifo || config.presentMode == render::PresentMode::FifoRelaxed)
    , m_configuredMaxFrameRate(config.maxFrameRate)
    , m_loadGameCode(config.loadGameCode || config.editor)
    , m_enablePhysics(config.enablePhysics)
    , m_userDirectory(config.userDirectory)
    , m_screenshot(config.screenshot)
    , m_profileReport(config.profileReport)
{
    m_application.m_runner = this;
    m_editedThemes.setThemes([this](asset::AssetId id) { return m_services.assets.theme(id); });
    m_particles = std::make_unique<particles::ParticleWorld>(
        [this](asset::AssetId curve) { return m_services.assets.curve(curve); }, &services.jobs);
    m_application.m_particles = m_particles.get();
    if (services.tools != nullptr)
    {
        services.tools->setParticleWorld(m_particles.get());
        services.tools->setTextFetcher(config.fetchText);
    }
    m_application.m_platform = &services.platform;
    m_application.m_window = &services.window;
    m_application.m_renderer = services.renderer;
    m_application.m_scene = &services.scene;
    m_application.m_assets = &services.assets;
    m_application.m_jobs = &services.jobs;
    m_application.m_localization = &m_localization;
    m_application.m_interpolationAlpha = 0.0;
    m_application.m_quitRequested = false;
    m_application.m_editor = isEditor();
    if (!config.editorSession.empty() && !isEditor())
    {
        m_editorClient = std::make_unique<EditorPlayClient>(config.editorSession);
        m_playState = tools::PlayState::Playing;
    }
    m_application.m_playing = !isEditor();
    m_application.m_stopRequested = false;
    AssetManager& assets = services.assets;
    registerGlobalRoot();
    scene::setPrefabSourceLoader([&assets](asset::AssetId prefab) { return assets.sceneText(prefab); });
    if (isEditor())
    {
        services.tools->setAddonCommandExecutor(
            [this](scene::Scene& scene, std::string_view id,
                   std::span<const scene::Entity> selection) -> core::Result<void>
            {
                if (!m_managed || m_playScene || m_services.database == nullptr)
                    return core::makeError(core::ErrorCode::InvalidState,
                                           "Editor addon commands are unavailable");
                const auto commands = m_managed->editorCommands();
                const auto command = std::ranges::find(commands, id, &asset::AddonCommand::id);
                const auto& project = m_services.database->project();
                if (command == commands.end() || !asset::addonEnabled(project, command->addon))
                    return core::makeError(core::ErrorCode::InvalidState, "The addon is disabled");
                const auto manifest =
                    asset::readAddon(project.assetsDirectory() / "addons" / command->addon);
                if (!manifest || manifest->id != command->addon)
                    return core::makeError(core::ErrorCode::InvalidState,
                                           "The addon manifest is invalid");
                ManagedGame::Frame frame{.scene = &scene,
                                         .input = &m_services.platform.input(),
                                         .window = &m_services.window,
                                         .assets = assetSource(),
                                         .assetManager = &m_services.assets};
                return m_managed->runEditorCommand(frame, id, selection);
            });
        std::vector<tools::EngineBuildChoice> choices;
        for (const EngineBuild& build : findEngineBuilds(services.platform.baseDirectory()))
        {
            choices.push_back({.name = build.name, .configuration = build.configuration});
        }
        services.tools->setEngineBuilds(std::move(choices));
        std::vector<std::string> androidAbis;
        for (const AndroidBuild& build : findAndroidBuilds(services.platform.baseDirectory()))
        {
            androidAbis.push_back(build.abi);
        }
        services.tools->setAndroidExport(std::move(androidAbis), [] { return findAndroidTools().problem(false); });
        const core::Result<EngineBuild> otherEngine = findOtherDesktopEngine(services.platform.baseDirectory());
        services.tools->setOtherDesktopExport(otherEngine ? std::string{} : otherEngine.error().message);
        const core::Result<std::filesystem::path> webPlayer = findWebPlayer(services.platform.baseDirectory());
        services.tools->setWebExport(webPlayer ? std::string{} : webPlayer.error().message,
                                     [bin = services.platform.baseDirectory()](const asset::Project& project) {
                                         return webExportProblem(project, bin);
                                     });
    }
}

ApplicationRunner::~ApplicationRunner()
{
    if (isEditor())
        m_services.tools->setAddonCommandExecutor({});
    // The scenes outlive the runner: they must not keep components of an unloaded module.
    closeGameCode();
    scene::setPrefabSourceLoader({});
    m_services.platform.setLiveRedrawCallback({});
    if (m_services.tools != nullptr)
    {
        m_services.tools->setParticleWorld(nullptr);
    }
    m_application.m_particles = nullptr;
    m_application.m_runner = nullptr;
    m_application.m_platform = nullptr;
    m_application.m_window = nullptr;
    m_application.m_renderer = nullptr;
    m_application.m_scene = nullptr;
    m_application.m_assets = nullptr;
    m_application.m_jobs = nullptr;
    m_application.m_localization = nullptr;
}

asset::AssetDatabase* ApplicationRunner::database() const noexcept
{
    return m_services.database.get();
}

asset::AssetSource* ApplicationRunner::assetSource() const noexcept
{
    if (m_services.database != nullptr)
    {
        return m_services.database.get();
    }
    return m_services.package.get();
}

void ApplicationRunner::restartTimestep()
{
    if (const asset::AssetSource* const source = assetSource())
    {
        const asset::PhysicsSettings& physics = source->project().physics;
        m_timestep = FixedTimestep::fromRate(std::max(physics.ticksPerSecond, 1u), std::max(physics.maxStepsPerFrame, 1u));
    }
    else
    {
        m_timestep = m_maxFixedSteps > 0 ? FixedTimestep::fromRate(m_fixedUpdateRate, m_maxFixedSteps) : FixedTimestep::fromRate(m_fixedUpdateRate);
    }
    m_fixedDelta = m_timestep.step();
}

core::Result<scene::Scene> ApplicationRunner::readScene(asset::AssetId sceneAsset)
{
    const core::Result<std::string> text = m_services.assets.sceneText(sceneAsset);
    if (!text)
    {
        return std::unexpected(text.error());
    }
    return scene::loadScene(*text);
}

void ApplicationRunner::loadSceneInBackground(asset::AssetId sceneAsset)
{
    if (m_backgroundScene && m_backgroundScene->asset == sceneAsset)
    {
        return;
    }
    core::Result<scene::Scene> loaded = readScene(sceneAsset);
    if (!loaded)
    {
        DEVEX_LOG_ERROR("Cannot load scene {}: {}", sceneAsset.uuid, loaded.error());
        return;
    }
    BackgroundScene background{.asset = sceneAsset, .scene = std::move(*loaded)};
    background.assets = scene::referencedAssets(background.scene);
    for (const asset::AssetId asset : background.assets)
    {
        m_services.assets.preload(asset);
    }
    m_backgroundScene = std::move(background);
}

void ApplicationRunner::updateBackgroundScene()
{
    if (!m_backgroundScene)
    {
        return;
    }
    const std::size_t ready = static_cast<std::size_t>(
        std::ranges::count_if(m_backgroundScene->assets, [this](asset::AssetId asset) { return m_services.assets.isReady(asset); }));
    m_backgroundScene->progress =
        m_backgroundScene->assets.empty() ? 1.0f : static_cast<float>(ready) / static_cast<float>(m_backgroundScene->assets.size());
    if (ready < m_backgroundScene->assets.size())
    {
        return;
    }
    BackgroundScene background = std::move(*m_backgroundScene);
    m_backgroundScene.reset();
    if (auto replaced = replaceScene(std::move(background.scene), background.asset); !replaced)
        DEVEX_LOG_ERROR("Cannot replace the level: {}", replaced.error());
}

std::optional<float> ApplicationRunner::sceneLoadingProgress() const noexcept
{
    return m_backgroundScene ? std::optional<float>(m_backgroundScene->progress) : std::nullopt;
}

core::Result<void> ApplicationRunner::loadScene(asset::AssetId sceneAsset)
{
    core::Result<scene::Scene> loaded = readScene(sceneAsset);
    if (!loaded)
    {
        return std::unexpected(loaded.error());
    }
    return replaceScene(std::move(*loaded), sceneAsset);
}

core::Result<void> ApplicationRunner::startGlobalScenes(scene::Scene& scene)
{
    const auto* source = assetSource();
    if (source == nullptr)
        return {};
    return startGlobals(
        scene, source->project().globals,
        [source](scene::Scene& target, const std::string& path) -> core::Result<scene::Entity>
        {
            const auto id = source->findByPath(path);
            const auto* info = id ? source->find(*id) : nullptr;
            if (info == nullptr || info->type != asset::AssetType::Scene)
                return core::makeError(core::ErrorCode::NotFound, "The scene {} is not imported",
                                       path);
            return scene::instantiatePrefab(target, *id);
        });
}

core::Result<void> ApplicationRunner::replaceScene(scene::Scene loaded, asset::AssetId sceneAsset,
                                                   bool restoring)
{
    const bool restart = m_gameStarted;
    const bool keepGlobals = restart && !restoring && hasGlobals(*m_application.m_scene);
    if (keepGlobals)
    {
        if (auto replaced = replaceLevelKeepingGlobals(*m_application.m_scene, loaded); !replaced)
        {
            return std::unexpected(replaced.error());
        }
    }
    else if (restart)
    {
        if (auto globals = startGlobalScenes(loaded); !globals)
            return std::unexpected(globals.error());
    }
    // Native coroutine frames may borrow level component memory.
    m_coroutines.clear();
    if (m_replication)
    {
        m_replication->sceneChanged();
    }
    m_pathFollowers.clear();
    if (!keepGlobals)
    {
        m_particles->clear();
        if (restart)
        {
            destroyUi();
            destroyAnimation();
            destroyAudio();
            destroyPhysics();
        }
        *m_application.m_scene = std::move(loaded);
    }
    m_sceneAsset = sceneAsset;
    if (m_saves)
    {
        m_saves->setScene(m_application.m_scene, sceneAsset, sceneName(sceneAsset));
    }
    m_sceneToLoad.reset();
    m_backgroundScene.reset();
    const asset::AssetSource* const source = assetSource();
    const asset::AssetInfo* const info = source != nullptr ? source->find(sceneAsset) : nullptr;
    DEVEX_LOG_INFO("Loaded scene {}", info != nullptr ? info->name : sceneAsset.uuid.toString());
    if (restart)
    {
        // Queries in the new level must not see bodies from the previous level.
        // Global transforms and velocities remain in their scene components.
        if (keepGlobals)
            destroyPhysics();
        createPhysics();
        if (!keepGlobals)
        {
            createAudio();
            createAnimation();
            createUi();
        }
        runSystems(SystemPhase::Start, core::Duration::zero(), keepGlobals);
    }
    return {};
}

bool ApplicationRunner::isEditor() const noexcept
{
    return m_services.tools != nullptr && m_services.tools->mode() == tools::ToolsMode::Editor;
}

void ApplicationRunner::updateLocalization()
{
    const asset::AssetSource* const source = assetSource();
    if (std::exchange(m_translationsChanged, false))
    {
        // In the order of their names, which decides between two tables writing the same key.
        std::vector<std::shared_ptr<const asset::TranslationData>> tables;
        if (source != nullptr)
        {
            for (const asset::AssetInfo& info : source->assets(asset::AssetType::Translation))
            {
                if (std::shared_ptr<const asset::TranslationData> table = m_services.assets.translation(info.id))
                {
                    tables.push_back(std::move(table));
                }
            }
        }
        m_localization.setTables(tables);
    }
    const std::string fallback = source != nullptr ? source->project().localization.fallbackLanguage : std::string("en");
    if (m_localization.fallbackLanguage() != fallback)
    {
        m_localization.setFallbackLanguage(fallback);
    }
    if (isEditor() && !m_playScene)
    {
        // While editing, the 2D screen shows the interfaces in the language the editor previews.
        const std::string& preview = m_services.tools->previewLanguage();
        if (m_previewedLanguage != preview)
        {
            m_previewedLanguage = preview;
            m_localization.setLanguage(preview);
        }
        return;
    }
    if (m_settings && m_localization.language() != m_chosenLanguage)
    {
        m_chosenLanguage = m_localization.language();
        m_settings->setLanguage(m_chosenLanguage);
    }
}

void ApplicationRunner::chooseLanguage()
{
    updateLocalization();
    const asset::AssetSource* const source = assetSource();
    std::vector<std::string> wanted;
    if (m_editorClient && !m_editorClient->language().empty())
        wanted.push_back(m_editorClient->language());
    if (isEditor() && source != nullptr && !source->project().localization.testLanguage.empty())
    {
        wanted.push_back(source->project().localization.testLanguage);
    }
    if (m_settings && m_settings->language())
    {
        wanted.push_back(*m_settings->language());
    }
    for (std::string& language : m_services.platform.preferredLanguages())
    {
        wanted.push_back(std::move(language));
    }
    std::string chosen = m_localization.fallbackLanguage();
    for (const std::string& language : wanted)
    {
        if (std::optional<std::string> closest = m_localization.closestLanguage(language))
        {
            chosen = std::move(*closest);
            break;
        }
    }
    m_localization.setLanguage(chosen);
    m_chosenLanguage = m_localization.language();
    m_previewedLanguage.reset();
    if (!m_localization.languages().empty())
    {
        DEVEX_LOG_INFO("Playing in {}", asset::languageName(m_chosenLanguage));
    }
}

bool ApplicationRunner::isAnimating() const
{
    // The game, the emitters and the animated tiles the editor plays, what is loading, and the light that still bounces.
    return m_services.tools->updatesContinuously() || m_services.tools->isAnimating() || m_playScene.has_value() ||
           (m_particles != nullptr && m_particles->particleCount() > 0) || m_animatedTiles ||
           (m_services.renderer != nullptr && m_services.renderer->stats().globalIlluminationSettles) ||
           m_services.assets.pendingLoads() > 0 || m_backgroundScene.has_value() || !m_thumbnailCaptures.empty() ||
           !m_screenshot.empty() || !m_profileReport.empty();
}

int ApplicationRunner::execute()
{
    if (const std::optional<int> failed = start())
    {
        return *failed;
    }
    while (frame())
    {
    }
    return finish();
}

std::optional<int> ApplicationRunner::start()
{
    // The boot splash first, while the game code and the first scene take their time.
    const Clock::time_point splashShown = Clock::now();
    showBootSplash();
    if (core::Result<void> built = buildOutdatedGameCode(); !built)
    {
        DEVEX_LOG_FATAL("Cannot build the game code: {}", built.error());
        return EXIT_FAILURE;
    }
    // Game components are registered before the application or the editor opens a scene.
    openGameCode();
    if (m_editorClient)
    {
        auto snapshot = m_editorClient->readSnapshot();
        if (!snapshot)
        {
            DEVEX_LOG_FATAL("Cannot load the editor play snapshot: {}", snapshot.error());
            return EXIT_FAILURE;
        }
        *m_application.m_scene = std::move(*snapshot);
        m_sceneAsset = m_editorClient->source();
    }
    if (core::Result<void> started = m_application.onStartup(); !started)
    {
        DEVEX_LOG_FATAL("Application startup failed: {}", started.error());
        return EXIT_FAILURE;
    }
    if (!isEditor())
    {
        if (auto globals = startGlobalScenes(*m_application.m_scene); !globals)
        {
            DEVEX_LOG_FATAL("Cannot load globals: {}", globals.error());
            return EXIT_FAILURE;
        }
        createPhysics();
        createAudio();
        createAnimation();
        createUi();
        createInput();
        createGameData();
        chooseLanguage();
        const bool waiting = m_editorClient && m_editorClient->waitForDebugger() && m_managed &&
                             m_managed->hasAssembly() && !m_managed->isDebuggerAttached();
        m_gameStarted = !waiting;
        if (!waiting)
        {
            runSystems(SystemPhase::Start, core::Duration::zero());
            loadRequestedScene();
        }
        else
            m_playState = tools::PlayState::Paused;
        if (m_editorClient)
            m_editorClient->report(m_managed && m_managed->hasAssembly(),
                                   m_managed && m_managed->isDebuggerAttached(), waiting);
    }
    holdBootSplash(splashShown);

    m_services.platform.setLiveRedrawCallback([this] {
        if (!m_inFrame && !m_application.m_quitRequested)
        {
            runFrame();
        }
    });

    m_previousFrame = Clock::now();
    m_lastActivity = m_previousFrame;
    return std::nullopt;
}

bool ApplicationRunner::frame()
{
    if (m_application.m_quitRequested)
    {
        return false;
    }
    {
        // At rest, the editor waits for an event, or for the next beat.
        if (isEditor())
        {
            const bool resting = Clock::now() - m_lastActivity >= restDelay;
            if (resting)
            {
                m_services.platform.waitEvents(restBeat);
            }
            m_services.tools->setResting(resting);
        }
        core::profiler::beginFrame();
        // Devices used by the tools during the previous frame do not drive gameplay.
        if (m_services.tools != nullptr)
        {
            m_services.platform.setToolsInputCapture(m_services.tools->capturesKeyboard(),
                                                     m_services.tools->capturesMouse());
        }
        {
            DEVEX_PROFILE_SCOPE("Events");
            if (m_services.platform.pollEvents([this](const platform::Event& event) { handleEvent(event); }))
            {
                m_lastActivity = Clock::now();
            }
        }
        if (m_application.m_quitRequested)
        {
            core::profiler::endFrame();
            return false;
        }
        runFrame();
        if (isEditor() && isAnimating())
        {
            m_lastActivity = Clock::now();
        }
        core::profiler::endFrame();
    }
    return !m_application.m_quitRequested;
}

int ApplicationRunner::finish()
{
    m_externalPlay.shutdown();
    if (m_playScene)
    {
        stopPlayingSafely();
    }
    m_services.platform.setLiveRedrawCallback({});
    m_application.onShutdown();
    m_coroutines.clear();
    destroyGameData();
    destroyInput();
    destroyUi();
    destroyAnimation();
    destroyAudio();
    destroyPhysics();
    return m_exitCode;
}

void ApplicationRunner::handleEvent(const platform::Event& event)
{
    // Inside the editor, the application only sees events while it plays.
    if (!isEditor() || m_playScene)
    {
        m_application.onEvent(event);
    }
    else if (const auto* dropped = std::get_if<platform::FileDropped>(&event);
             dropped != nullptr && m_services.database != nullptr)
    {
        // Files dropped on the editor are copied into the project, where they are imported.
        const core::Result<asset::AssetId> added =
            m_services.database->addFile(core::pathFromUtf8(dropped->path), "res://assets/imported");
        if (added)
        {
            DEVEX_LOG_INFO("Copied {} into assets/imported", dropped->path);
        }
        else
        {
            DEVEX_LOG_ERROR("Cannot add {}: {}", dropped->path, added.error());
        }
    }

    if (const auto* key = std::get_if<platform::KeyPressed>(&event); key != nullptr && !key->repeat && m_services.tools != nullptr)
    {
        m_services.tools->notifyKeyPressed(key->key);
    }
    if (const auto* key = std::get_if<platform::KeyPressed>(&event);
        key != nullptr && key->key == platform::Key::F1 && !key->repeat &&
        m_services.tools != nullptr && !isEditor())
    {
        const bool visible = !m_services.tools->isVisible();
        m_services.tools->setVisible(visible);
        // The panels need the cursor.
        if (visible)
        {
            m_services.window.setMouseMode(platform::MouseMode::Visible);
        }
    }

    if (std::holds_alternative<platform::QuitRequested>(event))
    {
        requestClose();
    }
    else if (const auto* closeRequest = std::get_if<platform::WindowCloseRequested>(&event);
             closeRequest != nullptr && closeRequest->window == m_mainWindow)
    {
        requestClose();
    }
    else if (const auto* back = std::get_if<platform::KeyPressed>(&event);
             back != nullptr && back->key == platform::Key::Back && !back->repeat && !isEditor() && quitsOnBack())
    {
        requestClose();
    }
}

bool ApplicationRunner::quitsOnBack() const
{
    const asset::AssetSource* const source = assetSource();
    if (source == nullptr || !source->project().window.quitOnBack)
    {
        return false;
    }
    for (const asset::InputAction& action : source->project().input.actions)
    {
        for (const asset::InputBinding& binding : action.bindings)
        {
            if (binding.input == "key:Back")
            {
                return false;
            }
        }
    }
    return true;
}

void ApplicationRunner::requestClose()
{
    if (!isEditor() || m_services.tools->confirmClose(m_services.scene))
    {
        m_application.m_quitRequested = true;
    }
}

void ApplicationRunner::runFrame()
{
    m_inFrame = true;
    updatePlayerControl();
    if (m_application.m_quitRequested)
    {
        m_inFrame = false;
        return;
    }

    const Clock::time_point frameStart = Clock::now();
    const std::chrono::nanoseconds frameTime = frameStart - m_previousFrame;
    m_previousFrame = frameStart;
    // Over about half a second, whatever the rate: a number one can read.
    if (const float seconds = std::chrono::duration<float>(frameTime).count(); seconds > 0.0f)
    {
        const float blend = std::min(seconds * 2.0f, 1.0f);
        m_application.m_framesPerSecond += (1.0f / seconds - m_application.m_framesPerSecond) * blend;
    }

    // Finished imports replace the assets they changed before anything uses them this frame, and
    // the meshes and textures the workers loaded reach the renderer.
    {
        DEVEX_PROFILE_SCOPE("Assets");
        if (m_services.database != nullptr)
        {
            handleAssetEvents(*m_services.database);
        }
        m_services.assets.finishLoads();
        writeThumbnails();
    }

    {
        DEVEX_PROFILE_SCOPE("Game code");
        updateGameCode();
    }
    if (isEditor())
    {
        const auto commands =
            m_managed ? m_managed->editorCommands() : std::span<const asset::AddonCommand>{};
        m_services.tools->setAddonCommands({commands.begin(), commands.end()});
    }
    updateLocalization();
    updateStretch();

    const bool minimized = m_services.window.isMinimized();
    const bool canRender = m_services.renderer != nullptr && !minimized;
    if (isEditor())
    {
        // The editor goes first, so that Play and Stop take effect this frame.
        m_services.tools->setGameCodeStatus(gameCodeStatus());
        m_services.tools->setCodeDiagnostics(codeDiagnostics());
        updateDebugger();
        updateExport();
        if (canRender)
        {
            DEVEX_PROFILE_SCOPE("Editor");
            m_services.tools->update(*m_application.m_scene, core::Duration(frameTime), m_playState);
        }
        handleEditorRequests(m_services.tools->takeRequests());
        std::optional<std::chrono::nanoseconds> gameplayTime;
        if (m_playState == tools::PlayState::Playing)
        {
            gameplayTime = gameTime(frameTime);
            runGuardedGameplay(*gameplayTime);
        }
        else if (m_playState == tools::PlayState::Paused && std::exchange(m_stepRequested, false))
        {
            gameplayTime = m_timestep.step();
            runGuardedGameplay(m_timestep.step());
        }
        updateFrameWorlds(frameTime, m_playScene.has_value(), m_playScene ? gameplayTime : std::nullopt);
        if (canRender && !m_application.m_quitRequested)
        {
            render(m_playScene.has_value());
        }
    }
    else
    {
        std::optional<std::chrono::nanoseconds> gameplayTime;
        if (!gameplayPaused())
            gameplayTime = gameTime(frameTime);
        else if (m_gameStarted && std::exchange(m_stepRequested, false))
            gameplayTime = m_timestep.step();
        if (gameplayTime)
            runGameplay(*gameplayTime);
        else if (m_multiplayer)
            m_multiplayer->keepAlive();
        updateFrameWorlds(frameTime, true, gameplayTime);
        if (canRender && !m_application.m_quitRequested)
        {
            if (m_services.tools != nullptr)
            {
                DEVEX_PROFILE_SCOPE("Tools");
                m_services.tools->update(*m_application.m_scene, core::Duration(frameTime));
            }
            render(true);
        }
    }

    const std::chrono::nanoseconds frameLimit =
        minimized ? std::max(m_frameBudget, std::chrono::nanoseconds(minimizedFrameTime))
                  : m_frameBudget;
#if !defined(__EMSCRIPTEN__)
    if (frameLimit > std::chrono::nanoseconds::zero())
    {
        DEVEX_PROFILE_SCOPE("Frame limit");
        platform::sleepPrecise(frameLimit - (Clock::now() - frameStart));
    }
#else
    static_cast<void>(frameLimit);
    static_cast<void>(frameStart);
#endif

    m_inFrame = false;
}

void ApplicationRunner::updateFrameWorlds(std::chrono::nanoseconds frameTime, bool interpolate,
                                         std::optional<std::chrono::nanoseconds> gameplayTime)
{
    // Animated tiles play in the editor too, and hold while the game is paused.
    if (!(((m_playScene || m_editorClient) && gameplayPaused()) || unfocusedPause()))
    {
        m_tileClock += std::chrono::duration<double>(gameTime(frameTime)).count();
    }
    {
        DEVEX_PROFILE_SCOPE("Animation");
        updateAnimation(frameTime);
    }
    {
        DEVEX_PROFILE_SCOPE("Interface");
        updateUi(frameTime);
        if (isEditor() && !m_playScene)
        {
            m_editedThemes.apply(*m_application.m_scene);
        }
    }
    updateRenderTransforms(interpolate);
    if (gameplayTime)
    {
        DEVEX_PROFILE_SCOPE("Late update");
        // Cameras follow the same interpolated poses that the renderer displays. Paused frames do
        // not advance them; a single step uses its gameplay delta, not the editor's wall time.
        runSystems(SystemPhase::LateUpdate, core::Duration(*gameplayTime));
        // What this frame's code sent leaves now rather than with the next frame.
        if (m_multiplayer)
        {
            m_replication->send(*m_application.m_scene, core::Duration(*gameplayTime));
            m_multiplayer->flush();
        }
        // Publish the changed local transforms, preserving interpolation of physics parents.
        updateRenderTransforms(interpolate);
    }
    // The hands that reach for something, over the pose the animations and the code left: in the editor too, where moving
    // the target shows what they do.
    {
        DEVEX_PROFILE_SCOPE("Inverse kinematics");
        animation::solveInverseKinematics(*m_application.m_scene, gameplayTime ? std::chrono::duration<float>(*gameplayTime).count() : 0.0f, !interpolate);
    }
    // The cameras of 2D games look at what stands where the frame shows it, and the backgrounds scroll with them. A paused
    // game holds them where they were.
    if (interpolate)
    {
        DEVEX_PROFILE_SCOPE("2D cameras");
        const float seconds = gameplayTime ? std::chrono::duration<float>(*gameplayTime).count() : 0.0f;
        updateCameras2D(*m_application.m_scene, seconds, gameView2D());
        updateParallax2D(*m_application.m_scene, seconds);
    }
    // Once the emitters stand where the frame shows them.
    {
        DEVEX_PROFILE_SCOPE("Particles");
        updateParticles(frameTime);
    }
    {
        DEVEX_PROFILE_SCOPE("Audio");
        updateAudio(frameTime);
    }
}

void ApplicationRunner::updateRenderTransforms(bool interpolate)
{
    {
        DEVEX_PROFILE_SCOPE("Transforms");
        m_application.m_scene->updateTransforms();
    }
    if (m_physics && interpolate)
    {
        DEVEX_PROFILE_SCOPE("Physics interpolation");
        m_physics->interpolate(*m_application.m_scene, static_cast<float>(m_timestep.alpha()));
    }
    if (m_physics2d && interpolate)
    {
        DEVEX_PROFILE_SCOPE("2D physics interpolation");
        m_physics2d->interpolate(*m_application.m_scene, static_cast<float>(m_timestep.alpha()));
    }
}

void ApplicationRunner::runGameplay(std::chrono::nanoseconds frameTime)
{
    DEVEX_PROFILE_SCOPE("Gameplay");
    // World poses left by rendering are interpolated. Gameplay always reads simulation poses,
    // including frames with no fixed step, rather than alternating between the two timelines.
    m_application.m_scene->updateTransforms();
    if (m_actions)
    {
        if (m_ui)
        {
            m_actions->setTouchHeld(m_ui->touchActions());
        }
        m_actions->update(m_services.platform.input(), m_ui && m_ui->isEditing());
    }
    if (m_saves)
    {
        m_saves->addPlayTime(std::chrono::duration<double>(frameTime).count());
    }
    // What arrived, for this frame's code, in its fixed steps as in its updates.
    if (m_multiplayer)
    {
        m_multiplayer->poll();
        m_replication->receive(*m_application.m_scene, core::Duration(std::chrono::duration<double>(frameTime).count()));
    }
    // Before the physics, which collides with the solids and the grids.
    m_tilePrefabs.update(*m_application.m_scene, m_services.assets);
    m_csg.update(*m_application.m_scene, m_services.assets);
    m_grids.update(*m_application.m_scene, m_services.assets);
    // Before the physics, which moves the kinematic bodies among them to where this puts them.
    m_pathFollowers.update(*m_application.m_scene, core::Duration(std::chrono::duration<double>(frameTime).count()), m_multiplayer.get());
    const std::uint32_t steps = m_timestep.advance(frameTime);
    for (std::uint32_t step = 0; step < steps; ++step)
    {
        DEVEX_PROFILE_SCOPE("Fixed step");
        m_application.onFixedUpdate(m_fixedDelta);
        runSystems(SystemPhase::FixedUpdate, m_fixedDelta);
        if (m_physics || m_physics2d)
        {
            m_application.m_scene->updateTransforms();
        }
        if (m_physics)
        {
            DEVEX_PROFILE_SCOPE("Physics");
            m_physics->step(*m_application.m_scene, m_fixedDelta);
        }
        if (m_physics2d)
        {
            DEVEX_PROFILE_SCOPE("2D physics");
            m_physics2d->step(*m_application.m_scene, m_fixedDelta);
        }
    }
    m_application.m_interpolationAlpha = m_timestep.alpha();
    // The application may replace the scene during its updates.
    DEVEX_PROFILE_SCOPE("Update");
    m_application.onUpdate(core::Duration(frameTime));
    runSystems(SystemPhase::Update, core::Duration(frameTime));
    // Agents walk to the destinations the updates gave them.
    if (m_navigation)
    {
        DEVEX_PROFILE_SCOPE("Navigation");
        m_application.m_scene->updateTransforms();
        m_navigation->update(*m_application.m_scene, core::Duration(frameTime));
    }
    if (m_actions && m_actions->takeChanges())
    {
        saveBindings();
    }
    updateGameData();
    // The contacts of this frame's steps have been seen by the updates.
    if (m_physics)
    {
        m_physics->clearContacts();
    }
    if (m_physics2d)
    {
        m_physics2d->clearContacts();
    }

    if (std::exchange(m_application.m_stopRequested, false) && m_playScene)
    {
        stopPlaying();
        return;
    }
    loadRequestedScene();
}

void ApplicationRunner::loadRequestedScene()
{
    if (const std::optional<asset::AssetId> sceneAsset = std::exchange(m_sceneToLoad, std::nullopt))
    {
        if (core::Result<void> loaded = loadScene(*sceneAsset); !loaded)
        {
            DEVEX_LOG_ERROR("Cannot load scene {}: {}", sceneAsset->uuid, loaded.error());
        }
        return;
    }
    updateBackgroundScene();
}

void ApplicationRunner::render(bool gameplay)
{
    DEVEX_PROFILE_SCOPE("Render");
    render::Renderer* const renderer = m_services.renderer;
    scene::Scene& scene = *m_application.m_scene;
    render::RenderWorld& world = renderer->beginFrame();
    {
        DEVEX_PROFILE_SCOPE("Scene extraction");
        // In the editor too, where they change as they are edited.
        m_csg.update(scene, m_services.assets);
        m_grids.update(scene, m_services.assets);
        extractScene(scene, m_services.assets, world);
        m_grids.extract(scene, m_services.assets, world);
        const asset::AssetSource* const source = assetSource();
        const asset::SortingSettings sorting = source != nullptr ? source->project().sorting : asset::SortingSettings{};
        extractSprites(scene, m_services.assets, sorting, world);
        m_animatedTiles = extractTilemaps(scene, m_services.assets, sorting, m_tileClock, world, m_tiles, gameplay);
        extractShapes(scene, m_services.assets, sorting, world);
        sortByHeight(scene, world);
        repeatParallax2D(scene, gameView2D(), world);
        extractLights2D(scene, m_services.assets, world, m_tiles);
        extractParticles(*m_particles, m_services.assets, world);
        // The antialiasing and the clear colour of the project, before the game changes what it draws.
        if (source != nullptr)
        {
            applyProjectRendering(scene, source->project().rendering, world);
        }
        if (gameplay)
        {
            m_application.onRender(world);
        }
        // An orthographic camera sees more of the world down a window the stretch of the game makes taller than its base.
        if (m_stretch.enabled && (!isEditor() || m_playScene) && world.camera.projection == render::Projection::Orthographic)
        {
            world.camera.orthographicSize *= m_stretch.orthographicFactor;
        }
        // Pixel art on whole pixels of the screen, or of the image the stretch draws, in the game: the editor shows the
        // scene through its own camera.
        if (!isEditor() && source != nullptr && source->project().rendering.snap2dToPixels)
        {
            snapToPixels(world, m_stretch.sceneSize.height > 0 ? static_cast<float>(m_stretch.sceneSize.height)
                                                               : m_stretch.size.y * world.renderScale);
        }
    }
    // The panels draw their images over a game as in the editor; the editor adds its view.
    if (m_services.tools != nullptr)
    {
        DEVEX_PROFILE_SCOPE("Editor overlays");
        m_services.tools->prepareRender(scene, world, m_playState);
    }
    // The game fits its window, or the view of the game the editor plays, as its project asks.
    if (!isEditor())
    {
        world.stretch = m_stretch.renderStretch();
    }
    else if (const std::optional<std::uint32_t> gameView = m_services.tools->gameView())
    {
        for (render::RenderView& view : world.views)
        {
            if (view.id == *gameView)
            {
                view.stretch = stretchFor(view.extent).renderStretch();
            }
        }
    }
    // In the editor as in the game, for the same picture.
    if (const asset::AssetSource* const source = assetSource();
        source != nullptr && source->project().renderingMethod == asset::RenderingMethod::Compatibility)
    {
        world.limitToCompatibility();
    }
    // On a phone, Android or its browser, what the project turns off there: every heavy effect unless it says otherwise.
    if (const asset::AssetSource* const source = assetSource();
        platform::isMobile() && source != nullptr && source->project().androidRendering.enabled)
    {
        const asset::PlatformRendering& android = source->project().androidRendering;
        if (android.compatibility)
        {
            world.limitToCompatibility();
        }
        world.limit(render::RenderWorld::Limits{.temporalAntialiasing = android.temporalAntialiasing,
                                                .ambientOcclusion = android.ambientOcclusion,
                                                .screenReflections = android.screenReflections,
                                                .bloom = android.bloom,
                                                .lensEffects = android.lensEffects,
                                                .volumetricFog = android.volumetricFog,
                                                .globalIllumination = android.globalIllumination,
                                                .lightShadows = android.lightShadows});
#if defined(__ANDROID__)
        // The browser of a phone draws the pixels of the page already, two or three times fewer across.
        world.renderScale = android.renderScale;
#endif
    }
    m_animationViews.clear();
    m_animationViews.push_back(math::Vec3(math::inverse(world.camera.view)[3]));
    for (const auto& view : world.views)
        if (view.extent.width > 0 && view.extent.height > 0)
            m_animationViews.push_back(math::Vec3(math::inverse(view.camera.view)[3]));
    // The interface is drawn last, over the game and its overlays.
    {
        DEVEX_PROFILE_SCOPE("Interface drawing");
        buildUi(world);
    }
    requestScreenshot();
    if (core::Result<void> rendered = renderer->endFrame(); !rendered)
    {
        DEVEX_LOG_FATAL("Rendering failed: {}", rendered.error());
        m_application.m_quitRequested = true;
        m_exitCode = EXIT_FAILURE;
    }
}

void ApplicationRunner::handleEditorRequests(tools::EditorRequests requests)
{
    if (requests.quit)
    {
        m_application.m_quitRequested = true;
        return;
    }
    if (requests.openProject)
    {
        switchProject(*requests.openProject);
        return;
    }
    if (requests.closeProject)
    {
        closeProject();
        return;
    }
    if (requests.createCode && m_services.database != nullptr)
    {
        const asset::Project& project = m_services.database->project();
        if (core::Result<void> created = GameCodeBuilder::createCode(project); !created)
        {
            DEVEX_LOG_ERROR("Cannot create the game code: {}", created.error());
        }
        else
        {
            DEVEX_LOG_INFO("Created {}: the editor builds it now", core::toUtf8(project.codeDirectory()));
            closeGameCode();
            openGameCode();
        }
    }
    if (requests.buildCode && m_gameBuilder)
    {
        m_gameBuilder->requestBuild();
    }
    if (requests.buildCode && m_managedBuilder)
    {
        m_managedBuilder->requestBuild();
    }
    if (requests.systemReport)
    {
        shareSystemReport();
    }
    if (requests.exportAll && m_services.database != nullptr && !m_export)
    {
        // Each platform that has what it needs, one after the other.
        const asset::Project& project = m_services.database->project();
        m_exportQueue = {"desktop"};
        if (findOtherDesktopEngine(m_services.platform.baseDirectory()) && GameCodeBuilder::moduleRegistersNothing(project))
        {
            m_exportQueue.emplace_back(asset::otherDesktopSystem());
        }
        if (!findAndroidBuilds(m_services.platform.baseDirectory()).empty() && findAndroidTools().problem(false).empty())
        {
            m_exportQueue.emplace_back("android");
        }
        if (findWebPlayer(m_services.platform.baseDirectory()) && webExportProblem(project, m_services.platform.baseDirectory()).empty())
        {
            m_exportQueue.emplace_back("web");
        }
        m_exportedFolders.clear();
    }
    if (requests.exportGame && m_services.database != nullptr && !m_export)
    {
        m_exportWaiting = true;
    }
    if (requests.newScript && m_services.database != nullptr)
    {
        createScript(*requests.newScript);
    }
    if (requests.play && !m_playScene && !m_externalPlay.status().running &&
        m_services.database != nullptr)
    {
        if (m_services.tools->playInSeparateProcess())
        {
            startExternalPlay(requests.waitForDebugger);
        }
        else if (requests.waitForDebugger && m_managed && m_managed->hasAssembly() &&
                 !m_managed->isDebuggerAttached())
        {
            m_waitingForDebugger = true;
            DEVEX_LOG_INFO("Waiting for a C# debugger to attach to process {} before playing",
                           platform::currentProcessId());
        }
        else
        {
            startPlaying();
        }
    }
    else if (requests.stop && m_externalPlay.status().running)
    {
        m_externalPlay.stop();
    }
    else if (requests.stop && m_waitingForDebugger)
    {
        m_waitingForDebugger = false;
        DEVEX_LOG_INFO("No longer waiting for a debugger");
    }
    else if (requests.stop && m_playScene)
    {
        stopPlayingSafely();
    }
    if (requests.togglePause && m_playScene)
    {
        m_playState = m_playState == tools::PlayState::Paused ? tools::PlayState::Playing : tools::PlayState::Paused;
    }
    if (requests.togglePause && m_externalPlay.status().running)
        m_externalPlay.pause(!m_externalPlay.pauseRequested());
    if (requests.step && m_externalPlay.status().running && m_externalPlay.status().paused)
        m_externalPlay.step();
    if (requests.step && m_playState == tools::PlayState::Paused)
    {
        m_stepRequested = true;
    }
}

void ApplicationRunner::updateDebugger()
{
    if (m_externalPlay.status().running)
    {
        const auto& state = m_externalPlay.status();
        m_services.tools->setDebuggerStatus({.available = state.debuggerAvailable,
                                             .attached = state.debuggerAttached,
                                             .waiting = state.waitingForDebugger,
                                             .processId = state.processId});
        return;
    }
    const bool available = m_managed && m_managed->hasAssembly();
    const bool attached = available && m_managed->isDebuggerAttached();
    if (m_waitingForDebugger && (!available || attached || m_playScene))
    {
        m_waitingForDebugger = false;
        if (attached && !m_playScene && m_services.database != nullptr)
        {
            DEVEX_LOG_INFO("A C# debugger is attached");
            startPlaying();
        }
    }
    m_services.tools->setDebuggerStatus({
        .available = available,
        .attached = attached,
        .waiting = m_waitingForDebugger,
        .processId = platform::currentProcessId(),
    });
}

core::Result<ApplicationRunner::SceneToPlay> ApplicationRunner::sceneToPlay()
{
    const asset::Project& project = m_services.database->project();
    const std::string edited = project.resourcePath(m_services.tools->scenePath());
    const std::string path = detail::scenePlayStarts(project, edited);
    const std::optional<asset::AssetId> sceneAsset = path.empty() ? std::nullopt : m_services.database->findByPath(path);
    DEVEX_LOG_INFO("Play starts {}", path.empty() ? std::string_view("the unsaved scene") : std::string_view(path));
    if (path == edited)
    {
        return SceneToPlay{.scene = m_services.scene.clone(), .asset = sceneAsset.value_or(asset::AssetId{})};
    }
    // A tab in the background may be newer than the file.
    if (const std::optional<std::filesystem::path> file = project.absolutePath(path))
    {
        if (const scene::Scene* const open = m_services.tools->backgroundScene(*file))
        {
            return SceneToPlay{.scene = open->clone(), .asset = sceneAsset.value_or(asset::AssetId{})};
        }
    }
    if (!sceneAsset)
    {
        return core::makeError(core::ErrorCode::NotFound,
                               "the startup scene {} does not exist: choose another one in Project Settings", path);
    }
    core::Result<scene::Scene> read = readScene(*sceneAsset);
    if (!read)
    {
        return std::unexpected(read.error());
    }
    return SceneToPlay{.scene = std::move(*read), .asset = *sceneAsset};
}

void ApplicationRunner::shareSystemReport()
{
    const core::Result<std::filesystem::path> user = platform::userDataDirectory("Devex", "Editor");
    const std::filesystem::path logs = user ? *user / "logs" : std::filesystem::path{};
    const core::Result<std::string> graphics = m_services.renderer != nullptr
                                                   ? m_services.renderer->describeGraphics()
                                                   : core::Result<std::string>(std::string("The editor draws nothing.\n"));
    const std::string report = systemReport(m_services.platform.describeMachine(),
                                            graphics ? *graphics : std::format("Cannot read: {}\n", graphics.error()), logs);
    m_services.platform.setClipboardText(report);
    const std::filesystem::path file = logs / "system-report.txt";
    if (const core::Result<void> written = core::writeTextFile(file, report); !written)
    {
        DEVEX_LOG_WARNING("The system report is only on the clipboard: {}", written.error());
        return;
    }
    DEVEX_LOG_INFO("System report copied to the clipboard and written to {}. Read it before sending it", core::toUtf8(file));
}

void ApplicationRunner::startPlaying()
{
    const tools::GameCodeStatus status = gameCodeStatus();
    if (status.state == tools::GameCodeStatus::State::Building || status.state == tools::GameCodeStatus::State::Failed)
    {
        DEVEX_LOG_WARNING("Cannot play yet: {}", status.message);
        return;
    }
    core::Result<SceneToPlay> played = sceneToPlay();
    if (!played)
    {
        DEVEX_LOG_ERROR("Cannot play: {}", played.error());
        return;
    }
    m_playScene.emplace(std::move(played->scene));
    m_application.m_scene = &*m_playScene;
    if (auto globals = startGlobalScenes(*m_application.m_scene); !globals)
    {
        DEVEX_LOG_ERROR("Cannot play: {}", globals.error());
        m_application.m_scene = &m_services.scene;
        m_playScene.reset();
        return;
    }
    m_particles->clear();
    m_application.m_playing = true;
    m_application.m_stopRequested = false;
    m_playState = tools::PlayState::Playing;
    // The simulation starts from a whole step, without the time spent editing.
    restartTimestep();
    createPhysics();
    createAudio();
    createAnimation();
    createUi();
    createInput();
    m_sceneAsset = played->asset;
    createGameData();
    chooseLanguage();
    DEVEX_LOG_INFO("Playing");
    m_application.onPlayStarted();
    m_gameStarted = true;
    if (std::optional<std::string> crash = platform::runGuarded([this] {
            runSystems(SystemPhase::Start, core::Duration::zero());
            loadRequestedScene();
        }))
    {
        stopAfterCrash(*crash);
    }
}

void ApplicationRunner::startExternalPlay(bool waitForDebugger)
{
    const auto status = gameCodeStatus();
    if (status.state == tools::GameCodeStatus::State::Building ||
        status.state == tools::GameCodeStatus::State::Failed)
    {
        DEVEX_LOG_WARNING("Cannot play yet: {}", status.message);
        return;
    }
    if (m_services.database->pendingImports() != 0)
    {
        DEVEX_LOG_WARNING("Wait for the assets to finish importing before playing");
        return;
    }
    const auto& project = m_services.database->project();
    core::Result<SceneToPlay> played = sceneToPlay();
    if (!played)
    {
        DEVEX_LOG_ERROR("Cannot play: {}", played.error());
        return;
    }
#ifdef _WIN32
    const auto player = m_services.platform.baseDirectory() / "devex-player.exe";
#else
    const auto player = m_services.platform.baseDirectory() / "devex-player";
#endif
    // A single game goes where the settings of the editor put its window, at the size the project gives it.
    const math::Extent2D windowSize{project.window.widthOverride > 0 ? project.window.widthOverride : project.window.width,
                                    project.window.heightOverride > 0 ? project.window.heightOverride : project.window.height};
    if (auto started = m_externalPlay.start(project, played->scene, played->asset, player, waitForDebugger, m_services.tools->playInstances(),
                                            m_services.tools->connectPlayInstances(), m_services.window.usableArea(),
                                            m_services.tools->playWindowArea(m_services.window.usableArea(), windowSize));
        !started)
        DEVEX_LOG_ERROR("Cannot start the game process: {}", started.error());
    m_services.tools->setExternalPlayStatus(m_externalPlay.status());
}

std::chrono::nanoseconds ApplicationRunner::gameTime(std::chrono::nanoseconds frameTime) const noexcept
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::duration<double, std::nano>(frameTime) * m_application.m_timeScale);
}

bool ApplicationRunner::gameplayPaused() const noexcept
{
    return ((isEditor() || m_editorClient != nullptr) && m_playState != tools::PlayState::Playing) || unfocusedPause();
}

bool ApplicationRunner::unfocusedPause() const noexcept
{
    // A game whose project says so waits while its window has not the focus; the editor goes on.
    const asset::AssetSource* const source = assetSource();
    return !isEditor() && source != nullptr && source->project().run.pauseWhenUnfocused && !m_services.window.hasKeyboardFocus();
}

void ApplicationRunner::updatePlayerControl()
{
    if (isEditor())
    {
        m_externalPlay.update();
        m_services.tools->setExternalPlayStatus(m_externalPlay.status());
        m_services.tools->setRemoteInspection(
            m_externalPlay.inspect(m_services.tools->remoteInspectionTarget()));
    }
    if (!m_editorClient)
        return;
    m_editorClient->update();
    if (m_editorClient->stopped())
    {
        m_application.m_quitRequested = true;
        return;
    }
    const bool available = m_managed && m_managed->hasAssembly();
    const bool attached = available && m_managed->isDebuggerAttached();
    if (!m_gameStarted && (!available || attached))
    {
        m_gameStarted = true;
        runSystems(SystemPhase::Start, core::Duration::zero());
        loadRequestedScene();
        restartTimestep();
    }
    m_playState = !m_gameStarted || m_editorClient->paused() ? tools::PlayState::Paused
                                                             : tools::PlayState::Playing;
    m_stepRequested = m_editorClient->takeStep();
    m_editorClient->report(available, attached, !m_gameStarted);
    m_editorClient->reportInspection(*m_application.m_scene);
}

void ApplicationRunner::stopPlaying()
{
    m_application.onPlayStopped();
    // The materials the game changed take the values of their files again.
    m_services.assets.resetShaderParameters();
    m_coroutines.clear();
    m_particles->clear();
    destroyGameData();
    destroyInput();
    destroyUi();
    destroyAnimation();
    destroyAudio();
    destroyPhysics();
    m_gameStarted = false;
    m_application.m_timeScale = 1.0f;
    m_sceneToLoad.reset();
    m_backgroundScene.reset();
    m_application.m_scene = &m_services.scene;
    m_application.m_playing = false;
    m_application.m_stopRequested = false;
    m_playState = tools::PlayState::Editing;
    m_playScene.reset();
    m_stepRequested = false;
    // The editor previews its own language again.
    m_previewedLanguage.reset();
    m_services.window.setMouseMode(platform::MouseMode::Visible);
    DEVEX_LOG_INFO("Stopped playing");
}

void ApplicationRunner::runGuardedGameplay(std::chrono::nanoseconds frameTime)
{
    if (std::optional<std::string> crash = platform::runGuarded([this, frameTime] { runGameplay(frameTime); }))
    {
        stopAfterCrash(*crash);
    }
}

void ApplicationRunner::stopPlayingSafely()
{
    if (std::optional<std::string> crash = platform::runGuarded([this] { stopPlaying(); }))
    {
        DEVEX_LOG_ERROR("The game crashed while it stopped, and is left as it was: {}", *crash);
        abandonPlay();
    }
}

void ApplicationRunner::stopAfterCrash(const std::string& report)
{
    DEVEX_LOG_ERROR("The game crashed, and stopped playing: {}", report);
    // A crash in a system that stopped the game leaves nothing to stop.
    if (m_playScene)
    {
        stopPlayingSafely();
    }
    // The module starts again from its file: its globals may be what broke.
    if (m_game)
    {
        if (std::optional<std::string> again = platform::runGuarded([this] {
                unloadGameModule();
                loadGameModule();
            }))
        {
            DEVEX_LOG_ERROR("Loading the game code again crashed too: {}", *again);
        }
    }
    if (m_services.tools != nullptr)
    {
        m_services.tools->reportGameCrash(report);
    }
}

void ApplicationRunner::abandonPlay()
{
    if (m_services.tools != nullptr)
    {
        m_services.tools->setNavigationWorld(nullptr);
        m_services.tools->setAnimationWorld(nullptr);
    }
    m_application.m_physics = nullptr;
    m_application.m_physics2d = nullptr;
    m_application.m_navigation = nullptr;
    m_application.m_multiplayer = nullptr;
    m_application.m_audio = nullptr;
    m_application.m_animation = nullptr;
    m_application.m_tweens = nullptr;
    m_application.m_ui = nullptr;
    m_application.m_actions = nullptr;
    m_application.m_saves = nullptr;
    m_application.m_settings = nullptr;
    static_cast<void>(m_physics.release());
    static_cast<void>(m_physics2d.release());
    static_cast<void>(m_navigation.release());
    static_cast<void>(m_audio.release());
    static_cast<void>(m_animation.release());
    static_cast<void>(m_tweens.release());
    static_cast<void>(m_ui.release());
    static_cast<void>(m_actions.release());
    static_cast<void>(m_saves.release());
    static_cast<void>(m_settings.release());
    if (m_playScene)
    {
        static_cast<void>(new scene::Scene(std::move(*m_playScene)));
        m_playScene.reset();
    }
    m_gameStarted = false;
    m_sceneToLoad.reset();
    m_backgroundScene.reset();
    m_application.m_scene = &m_services.scene;
    m_application.m_playing = false;
    m_application.m_stopRequested = false;
    m_playState = tools::PlayState::Editing;
    m_stepRequested = false;
    m_previewedLanguage.reset();
    m_services.window.setMouseMode(platform::MouseMode::Visible);
}

void ApplicationRunner::closeProject()
{
    m_externalPlay.shutdown();
    if (m_playScene)
    {
        stopPlayingSafely();
    }
    // Everything loaded from the project goes before its database.
    m_export.reset();
    m_exportWaiting = false;
    m_exportQueue.clear();
    m_services.tools->setExportStatus({});
    m_services.tools->setAssetDatabase(nullptr);
    closeGameCode();
    m_services.assets.setSource(nullptr);
    m_services.database.reset();
    m_services.scene = scene::Scene{};
    m_translationsChanged = true;
}

void ApplicationRunner::forEachScene(const std::function<void(scene::Scene&)>& function)
{
    function(m_services.scene);
    if (m_playScene)
    {
        function(*m_playScene);
    }
    if (isEditor())
    {
        m_services.tools->forEachBackgroundScene(function);
    }
}

void ApplicationRunner::handleAssetEvents(asset::AssetDatabase& database)
{
    const std::vector<asset::AssetEvent> events = database.update();
    std::vector<asset::AssetId> scenes;
    for (const asset::AssetEvent& event : events)
    {
        if (event.type == asset::AssetType::Scene)
        {
            scenes.push_back(event.id);
        }
        m_translationsChanged = m_translationsChanged || event.type == asset::AssetType::Translation;
    }

    struct EditedScene
    {
        scene::Scene* scene;
        std::vector<scene::PrefabInstanceSnapshot> snapshots;
    };
    std::vector<EditedScene> edited;
    if (!scenes.empty() && isEditor())
    {
        const auto snapshot = [&](scene::Scene& scene) {
            if (std::vector<scene::PrefabInstanceSnapshot> snapshots = scene::snapshotPrefabInstances(scene, scenes);
                !snapshots.empty())
            {
                edited.push_back({&scene, std::move(snapshots)});
            }
        };
        snapshot(m_services.scene);
        m_services.tools->forEachBackgroundScene(snapshot);
    }

    m_services.assets.handleEvents(events);
    if (isEditor() && m_services.tools != nullptr)
    {
        m_services.tools->assetsChanged(events);
    }

    std::size_t rebuilt = 0;
    for (EditedScene& scene : edited)
    {
        rebuilt += scene::rebuildPrefabInstances(*scene.scene, scene.snapshots);
    }
    if (rebuilt > 0)
    {
        DEVEX_LOG_INFO("Updated {} prefab instance{}", rebuilt, rebuilt == 1 ? "" : "s");
    }
}

void ApplicationRunner::switchProject(const std::filesystem::path& projectFile)
{
    m_externalPlay.shutdown();
    closeProject();

    prepareProjectForEditing(projectFile);
    core::Result<std::unique_ptr<asset::AssetDatabase>> opened = openProject(projectFile, m_services.jobs, m_watchAssets, "the project manager");
    if (!opened)
    {
        DEVEX_LOG_ERROR("Cannot open the project: {}", opened.error());
        return;
    }
    m_services.database = std::move(*opened);
    m_services.assets.setSource(m_services.database.get());
    m_translationsChanged = true;
    openGameCode();
    m_services.tools->setAssetDatabase(m_services.database.get());
}

void ApplicationRunner::openManagedCode(bool rebuild)
{
    const asset::Project& project = assetSource()->project();
    if (!m_managed)
    {
        core::Result<std::unique_ptr<ManagedGame>> managed =
            ManagedGame::create(m_services.platform.baseDirectory() / "managed");
        if (!managed)
        {
            // Games written in C++ do not need any of this.
            DEVEX_LOG_DEBUG("C# is unavailable: {}", managed.error());
            return;
        }
        m_managed = std::move(*managed);
    }
    if (isEditor() && m_services.database != nullptr && ManagedCodeBuilder::hasCode(project))
    {
        m_managedBuilder.emplace(project, m_services.platform.baseDirectory() / "managed");
        if (rebuild)
        {
            m_managedBuilder->requestBuild();
        }
    }
    if (!m_managedBuilder || !m_managedBuilder->needsBuild())
    {
        loadManagedAssembly();
    }
}

void ApplicationRunner::loadManagedAssembly()
{
    if (!m_managed)
    {
        return;
    }
    const bool packaged = m_services.database == nullptr;
    const std::filesystem::path assembly = packaged
                                               ? m_services.platform.baseDirectory() / "Game.Scripts.dll"
                                               : ManagedCodeBuilder::assemblyPath(assetSource()->project());
    std::error_code error;
    const std::filesystem::file_time_type built = std::filesystem::last_write_time(assembly, error);
    if (error)
    {
        return;
    }
    m_managedAssemblyTime = built;
    if (core::Result<void> loaded = m_managed->loadAssembly(assembly); !loaded)
    {
        DEVEX_LOG_ERROR("Cannot load the C# code: {}", loaded.error());
        return;
    }
    std::size_t restored = 0;
    forEachScene([&restored](scene::Scene& scene) { restored += scene::restorePreservedComponents(scene); });
    DEVEX_LOG_INFO("C# code loaded: {} components{}", m_managed->componentTypes().size(),
                   restored > 0 ? std::format(", {} components restored", restored) : std::string());
}

void ApplicationRunner::unloadManagedAssembly()
{
    if (!m_managed || !m_managed->hasAssembly())
    {
        return;
    }
    // The components stay in the scenes as text until the code comes back.
    forEachScene([this](scene::Scene& scene) { static_cast<void>(m_managed->release(scene)); });
    m_managed->unloadAssembly();
}

void ApplicationRunner::updateManagedCode()
{
    if (!m_managed)
    {
        return;
    }
    const bool automatic = m_services.tools == nullptr || m_services.tools->automaticCodeCompilation();
    bool reload = m_managedBuilder && m_managedBuilder->update(automatic);
    // A build made outside the editor is loaded too, but not the editor's own before it is over.
    const bool building = m_managedBuilder && m_managedBuilder->state() == ManagedCodeBuilder::State::Building;
    if (!reload && !building && m_services.database != nullptr)
    {
        std::error_code error;
        const std::filesystem::file_time_type built =
            std::filesystem::last_write_time(ManagedCodeBuilder::assemblyPath(assetSource()->project()), error);
        reload = !error && built != m_managedAssemblyTime;
    }
    if (reload)
    {
        unloadManagedAssembly();
        loadManagedAssembly();
    }
}

core::Result<void> ApplicationRunner::buildOutdatedGameCode()
{
    if (isEditor() || !m_loadGameCode || m_services.database == nullptr)
    {
        return {};
    }
    const asset::Project& project = m_services.database->project();
    if (GameCodeBuilder::hasCode(project))
    {
        GameCodeBuilder builder(project, (m_services.platform.baseDirectory() / ".." / "cmake").lexically_normal());
        if (builder.pending())
        {
            DEVEX_LOG_INFO("The C++ code of {} is out of date: building it before playing", project.name);
            if (core::Result<void> built = builder.buildAndWait(); !built)
            {
                return built;
            }
        }
    }
    if (ManagedCodeBuilder::hasCode(project))
    {
        ManagedCodeBuilder builder(project, m_services.platform.baseDirectory() / "managed");
        if (builder.needsBuild())
        {
            DEVEX_LOG_INFO("The C# code of {} is out of date: building it before playing", project.name);
            if (core::Result<void> built = builder.buildAndWait(); !built)
            {
                return built;
            }
        }
    }
    return {};
}

void ApplicationRunner::openGameCode()
{
    if (!m_loadGameCode || assetSource() == nullptr)
    {
        return;
    }
    if (m_services.database == nullptr)
    {
        // An exported game ships its module next to the executable.
        openManagedCode();
        loadGameModule();
        return;
    }
    const asset::Project& project = m_services.database->project();
    if (isEditor() && GameCodeBuilder::hasCode(project))
    {
        m_gameBuilder.emplace(project, (m_services.platform.baseDirectory() / ".." / "cmake").lexically_normal());
    }
    if (m_gameBuilder && m_gameBuilder->pending())
    {
        DEVEX_LOG_INFO_IN(buildLogCategory, "The game code of {} builds again: {}", project.name, m_gameBuilder->reason());
        // Components remain preserved as scene data until the new module is ready.
        // Start the rebuild before attempting to load an old ABI or its C# component views.
        std::error_code error;
        m_gameLibraryTime = std::filesystem::last_write_time(GameCodeBuilder::libraryPath(project), error);
        m_openManagedAfterBuild = true;
        static_cast<void>(m_gameBuilder->update());
        return;
    }
    openManagedCode();
    loadGameModule();
}

void ApplicationRunner::closeGameCode()
{
    m_gameBuilder.reset();
    m_apiRebuildAttempted = false;
    m_openManagedAfterBuild = false;
    m_gameLoadError.clear();
    unloadGameModule();
    m_managedBuilder.reset();
    unloadManagedAssembly();
}

void ApplicationRunner::loadGameModule()
{
    const bool packaged = m_services.database == nullptr;
    const asset::Project& project = assetSource()->project();
    // An exported game loads its module in place, since it is never rebuilt while the game runs.
#ifdef __ANDROID__
    // The libraries of a game are installed together, where the engine's is.
    static const char engineAddress = 0;
    Dl_info engineLibrary{};
    const std::filesystem::path gameDirectory =
        dladdr(&engineAddress, &engineLibrary) != 0 ? std::filesystem::path(engineLibrary.dli_fname).parent_path() : std::filesystem::path{};
#else
    const std::filesystem::path gameDirectory = m_services.platform.baseDirectory();
#endif
    const std::filesystem::path library = packaged ? gameDirectory / GameCodeBuilder::libraryFileName()
                                                   : GameCodeBuilder::libraryPath(project);
    core::Result<std::unique_ptr<GameModule>> module = nullptr;
#if defined(__EMSCRIPTEN__)
    if (packaged && devexGameApiVersion != nullptr && devexRegisterGameModule != nullptr)
    {
        module = GameModule::linked(devexGameApiVersion, devexRegisterGameModule);
    }
    else
#endif
    {
        std::error_code error;
        const std::filesystem::file_time_type built = std::filesystem::last_write_time(library, error);
        if (error)
        {
            if (!packaged && GameCodeBuilder::hasCode(project) && !isEditor())
            {
                DEVEX_LOG_WARNING("The game code of {} is not built: open the project in devex-editor to build it",
                                  project.name);
            }
            return;
        }
        m_gameLibraryTime = built;
        module = GameModule::load(library, packaged ? std::filesystem::path() : project.cacheDirectory() / "code" / "modules");
    }
    if (!module)
    {
        m_gameLoadError = module.error().message;
        if (m_gameBuilder && !m_apiRebuildAttempted &&
            (module.error().code == core::ErrorCode::Unsupported || module.error().code == core::ErrorCode::Platform))
        {
            m_apiRebuildAttempted = true;
            m_gameBuilder->requestRebuild();
            DEVEX_LOG_WARNING("The cached game code cannot load into this engine; rebuilding it automatically: {}", module.error());
            return;
        }
        DEVEX_LOG_ERROR("Cannot load the game code: {}", module.error());
        return;
    }
    m_gameLoadError.clear();
    m_game = std::move(*module);
    declareGameRpcs();
    std::size_t restored = 0;
    forEachScene([&restored](scene::Scene& scene) { restored += scene::restorePreservedComponents(scene); });
    DEVEX_LOG_INFO("Game code loaded: {} components, {} systems{}", m_game->registry().components().size(),
                   m_game->registry().systems().size(),
                   restored > 0 ? std::format(", {} components restored", restored) : std::string());
    writeGameComponentViews();
}

void ApplicationRunner::writeGameComponentViews()
{
    if (!isEditor() || m_services.database == nullptr || !m_game)
    {
        return;
    }
    const asset::Project& project = m_services.database->project();
    if (!ManagedCodeBuilder::hasCode(project))
    {
        return;
    }
    std::vector<const reflection::TypeInfo*> types;
    for (const std::string& name : m_game->registry().components())
    {
        if (const scene::ComponentType* const type = scene::componentRegistry().find(name))
        {
            types.push_back(type->type);
        }
    }
    const std::string text = generateComponentViews(types, {}, std::format("the C++ code of {}", project.name));
    const std::filesystem::path file = ManagedCodeBuilder::generatedDirectory(project) / "GameComponents.g.cs";
    if (const core::Result<std::string> existing = core::readTextFile(file); existing && *existing == text)
    {
        return;
    }
    if (core::Result<void> written = core::writeTextFile(file, text); !written)
    {
        DEVEX_LOG_WARNING("Cannot write the C# views of the C++ components: {}", written.error());
        return;
    }
    // The C# code sees the C++ components as they are now.
    DEVEX_LOG_DEBUG("C# views of {} C++ components written", types.size());
    if (m_managedBuilder)
    {
        m_managedBuilder->requestBuild();
    }
}

void ApplicationRunner::unloadGameModule()
{
    if (!m_game)
    {
        return;
    }
    // Coroutines run code of the module, and their frames hold its objects.
    m_coroutines.clear();
    // Components of the module stay in the scenes as text until it comes back.
    forEachScene([this](scene::Scene& scene) { static_cast<void>(m_game->release(scene)); });
    m_game.reset();
}

void ApplicationRunner::updateGameCode()
{
    if (m_services.database == nullptr)
    {
        return;
    }
    const Clock::time_point now = Clock::now();
    if (!m_gameBuilder && m_loadGameCode && isEditor() && now >= m_nextLibraryCheck &&
        GameCodeBuilder::hasCode(m_services.database->project()))
    {
        // Also discover the first C++ file saved or copied by an external editor.
        m_gameBuilder.emplace(
            m_services.database->project(),
            (m_services.platform.baseDirectory() / ".." / "cmake").lexically_normal());
        m_openManagedAfterBuild = true;
    }
    const bool automatic = m_services.tools == nullptr || m_services.tools->automaticCodeCompilation();
    bool reload = m_gameBuilder && m_gameBuilder->update(automatic);
    if (!reload && m_loadGameCode && now >= m_nextLibraryCheck &&
        (!m_gameBuilder || !m_gameBuilder->pending()))
    {
        // A build made outside the editor, such as from an IDE, is loaded too.
        m_nextLibraryCheck = now + std::chrono::milliseconds(500);
        std::error_code error;
        const std::filesystem::file_time_type built =
            std::filesystem::last_write_time(GameCodeBuilder::libraryPath(m_services.database->project()), error);
        reload = !error && built != m_gameLibraryTime;
    }
    if (reload)
    {
        unloadGameModule();
        loadGameModule();
        if (m_game && m_openManagedAfterBuild)
        {
            m_openManagedAfterBuild = false;
            // The engine and the native views may have changed even when no .cs file did: the C#
            // code is built again, then loaded.
            openManagedCode(true);
            writeGameComponentViews();
        }
    }
    if (!m_gameBuilder || (!m_gameBuilder->pending() && m_game))
    {
        updateManagedCode();
    }
}

void ApplicationRunner::declareGameRpcs()
{
    if (!m_game || !m_multiplayer)
    {
        return;
    }
    for (const RpcInfo& rpc : m_game->registry().rpcs())
    {
        m_multiplayer->declareRpc(rpc.name, rpc.policy);
    }
}

void ApplicationRunner::runSystems(SystemPhase phase, core::Duration delta,
                                   bool keepManagedInstances)
{
    if (phase == SystemPhase::Start)
    {
        // The code that starts finds the prefabs of the tiles in their cells.
        m_tilePrefabs.update(*m_application.m_scene, m_services.assets);
    }
    if (!m_game && (!m_managed || !m_managed->hasAssembly()))
    {
        return;
    }
    const GameView2D view = gameView2D();
    SystemContext context{
        .scene = *m_application.m_scene,
        .input = m_services.platform.input(),
        .window = m_services.window,
        .assets = m_services.assets,
        .actions = m_actions.get(),
        .saves = m_saves.get(),
        .settings = m_settings.get(),
        .localization = &m_localization,
        .physics = m_physics.get(),
        .physics2d = m_physics2d.get(),
        .navigation = m_navigation.get(),
        .audio = m_audio.get(),
        .multiplayer = m_multiplayer.get(),
        .game = m_game ? &m_game->registry() : nullptr,
        .animation = m_animation.get(),
        .tweens = m_tweens.get(),
        .coroutines = &m_coroutines,
        .particles = m_particles.get(),
        .ui = m_ui.get(),
        .delta = delta,
        .interpolationAlpha = m_timestep.alpha(),
        .timeScale = &m_application.m_timeScale,
        .framesPerSecond = m_application.m_framesPerSecond,
        .loadingScene = m_backgroundScene ? m_backgroundScene->asset : asset::AssetId{},
        .loadingProgress = m_backgroundScene ? m_backgroundScene->progress : 0.0f,
        .display = isEditor() ? nullptr : &m_stretch,
        .view = &view,
    };
    if (m_game)
    {
        // Before the systems, which so see what the others asked for this frame.
        if (phase == SystemPhase::Update)
        {
            m_game->registry().dispatchRpcs(context);
        }
        m_game->registry().run(phase, context);
    }
    // After the systems, as Unity resumes its coroutines after Update.
    if (phase == SystemPhase::Update && m_coroutines.count() != 0)
    {
        DEVEX_PROFILE_SCOPE("Coroutines");
        m_coroutines.update(context);
    }
    if (m_managed)
    {
        ManagedGame::Frame frame{
            .scene = m_application.m_scene,
            .delta = delta,
            .input = &m_services.platform.input(),
            .window = &m_services.window,
            .physics = m_physics.get(),
            .physics2d = m_physics2d.get(),
            .navigation = m_navigation.get(),
            .audio = m_audio.get(),
            .multiplayer = m_multiplayer.get(),
            .animation = m_animation.get(),
            .tweens = m_tweens.get(),
            .particles = m_particles.get(),
            .ui = m_ui.get(),
            .actions = m_actions.get(),
            .saves = m_saves.get(),
            .settings = m_settings.get(),
            .localization = &m_localization,
            .assets = m_services.assets.source(),
            .assetManager = &m_services.assets,
            .display = context.display,
            .view = view,
            .loadingScene = context.loadingScene,
            .loadingProgress = context.loadingScene.isValid() ? context.loadingProgress : -1.0f,
            .keepInstances = keepManagedInstances,
            .timeScale = &m_application.m_timeScale,
            .framesPerSecond = m_application.m_framesPerSecond,
            .configuredVsync = m_configuredVsync,
            .configuredMaxFrameRate = m_configuredMaxFrameRate,
        };
        m_managed->runPhase(frame, phase);
        context.quitRequested = context.quitRequested || frame.quitRequested;
        if (frame.sceneToLoad.isValid())
        {
            context.sceneToLoad = frame.sceneToLoad;
        }
        if (frame.sceneToLoadInBackground.isValid())
        {
            context.sceneToLoadInBackground = frame.sceneToLoadInBackground;
        }
    }
    if (context.quitRequested)
    {
        m_application.requestQuit();
    }
    if (context.sceneToLoad.isValid())
    {
        m_sceneToLoad = context.sceneToLoad;
    }
    if (context.sceneToLoadInBackground.isValid())
    {
        loadSceneInBackground(context.sceneToLoadInBackground);
    }
}

void ApplicationRunner::createPhysics()
{
    if (!m_enablePhysics || m_physics)
    {
        return;
    }
    core::Result<std::unique_ptr<physics::PhysicsWorld>> world = physics::PhysicsWorld::create({
        .settings = assetSource() != nullptr ? assetSource()->project().physics : asset::PhysicsSettings{},
        .meshes = [this](asset::AssetId mesh) { return m_services.assets.meshData(mesh); },
        .terrains =
            [this](asset::AssetId terrain) {
                AssetManager::LoadedTerrain* const loaded = m_services.assets.terrain(terrain);
                return loaded != nullptr ? &loaded->maps : nullptr;
            },
    });
    if (!world)
    {
        DEVEX_LOG_ERROR("The game runs without physics: {}", world.error());
        return;
    }
    m_physics = std::move(*world);
    m_application.m_physics = m_physics.get();

    core::Result<std::unique_ptr<physics2d::Physics2DWorld>> world2d = physics2d::Physics2DWorld::create({
        .settings = assetSource() != nullptr ? assetSource()->project().physics : asset::PhysicsSettings{},
        .tilesets = [this](asset::AssetId tileset) { return m_services.assets.tileset(tileset); },
    });
    if (!world2d)
    {
        DEVEX_LOG_ERROR("The game runs without 2D physics: {}", world2d.error());
        return;
    }
    m_physics2d = std::move(*world2d);
    m_application.m_physics2d = m_physics2d.get();

    // The navigation lives alongside the physics.
    core::Result<std::unique_ptr<navigation::NavigationWorld>> navigationWorld = navigation::NavigationWorld::create({
        .navMeshes = [this](asset::AssetId navMesh) { return m_services.assets.navMesh(navMesh); },
    });
    if (!navigationWorld)
    {
        DEVEX_LOG_ERROR("The game runs without navigation: {}", navigationWorld.error());
        return;
    }
    m_navigation = std::move(*navigationWorld);
    m_application.m_navigation = m_navigation.get();
    m_multiplayer = std::make_unique<net::Multiplayer>();
    m_replication = std::make_unique<NetworkReplication>(*m_multiplayer);
    m_application.m_multiplayer = m_multiplayer.get();
    if (m_editorClient)
    {
        m_editorClient->startNetwork(*m_multiplayer);
    }
    declareGameRpcs();
    if (m_services.tools != nullptr)
    {
        m_services.tools->setNavigationWorld(m_navigation.get());
    }
}

void ApplicationRunner::destroyPhysics()
{
    if (m_services.tools != nullptr)
    {
        m_services.tools->setNavigationWorld(nullptr);
    }
    m_application.m_physics = nullptr;
    m_application.m_physics2d = nullptr;
    m_application.m_navigation = nullptr;
    m_application.m_multiplayer = nullptr;
    m_physics.reset();
    m_physics2d.reset();
    m_navigation.reset();
    // Leaves the session of the game that ends.
    m_replication.reset();
    m_multiplayer.reset();
}

void ApplicationRunner::createAudio()
{
    if (m_services.audio == nullptr || m_audio)
    {
        return;
    }
    // Volumes changed by the game that played before do not carry over.
    m_audioSettings.reset();
    applyAudioSettings();
    m_audio = std::make_unique<audio::AudioWorld>(
        *m_services.audio, [this](asset::AssetId clip) { return m_services.assets.audioClip(clip); });
    m_application.m_audio = m_audio.get();
}

void ApplicationRunner::destroyAudio()
{
    m_application.m_audio = nullptr;
    m_audio.reset();
}

void ApplicationRunner::createAnimation()
{
    if (m_animation)
    {
        return;
    }
    m_animation = std::make_unique<animation::AnimationWorld>(
        [this](asset::AssetId clip) { return m_services.assets.animationClip(clip); },
        [this](asset::AssetId controller) { return m_services.assets.animator(controller); },
        [this](asset::AssetId frames) { return m_services.assets.spriteFrames(frames); },
        [this](asset::AssetId library) { return m_services.assets.animationLibrary(library); });
    m_application.m_animation = m_animation.get();
    if (m_services.tools != nullptr)
    {
        m_services.tools->setAnimationWorld(m_animation.get());
    }
    m_tweens = std::make_unique<animation::TweenWorld>(
        [this](asset::AssetId curve) { return m_services.assets.curve(curve); },
        [this](asset::AssetId material, std::string_view uniform) -> std::optional<math::Vec4> {
            const std::shared_ptr<const asset::ShaderData> shader = m_services.assets.materialShader(material);
            const asset::ShaderParameter* const found = shader != nullptr ? shader->findParameter(uniform) : nullptr;
            return found != nullptr ? std::optional(found->defaultValue) : std::nullopt;
        });
    m_application.m_tweens = m_tweens.get();
}

void ApplicationRunner::createUi()
{
    if (m_ui)
    {
        return;
    }
    m_ui = std::make_unique<ui::UiWorld>();
    // The fields measure their own text, so that a click lands between the right letters.
    m_ui->setFonts([this](asset::AssetId id) {
        const LoadedFont* const font = m_services.assets.font(id);
        return font != nullptr ? ui::FontRef{.data = font->data.get(), .atlas = font->atlas}
                               : ui::FontRef{};
    });
    // The themes are kept by the asset manager: the world only reads the one a canvas names.
    m_ui->setThemes([this](asset::AssetId id) { return m_services.assets.theme(id); });
    m_application.m_ui = m_ui.get();
}

void ApplicationRunner::destroyUi()
{
    m_application.m_ui = nullptr;
    m_ui.reset();
}

void ApplicationRunner::createInput()
{
    if (m_actions)
    {
        return;
    }
    const asset::AssetSource* const source = assetSource();
    m_actions = std::make_unique<InputActions>(source != nullptr ? source->project().input : asset::InputSettings{});
    const platform::Platform& platform = m_services.platform;
    m_actions->setKeyLabeler([&platform](platform::Key key) { return platform.keyLabel(key); });
    if (const std::optional<std::filesystem::path> file = bindingsFile())
    {
        std::error_code error;
        if (std::filesystem::exists(*file, error))
        {
            if (const core::Result<std::string> text = core::readTextFile(*file))
            {
                m_actions->readOverrides(*text);
            }
            else
            {
                DEVEX_LOG_WARNING("Cannot read the key bindings of the player: {}", text.error());
            }
        }
    }
    m_application.m_actions = m_actions.get();
}

void ApplicationRunner::destroyInput()
{
    m_application.m_actions = nullptr;
    m_actions.reset();
}

std::optional<std::filesystem::path> ApplicationRunner::bindingsFile() const
{
    // A game without actions has no bindings.
    const asset::AssetSource* const source = assetSource();
    if (source == nullptr || source->project().input.actions.empty())
    {
        return std::nullopt;
    }
    const std::optional<std::filesystem::path> directory = userDirectory();
    return directory ? std::optional(*directory / "input.dvx") : std::nullopt;
}

std::optional<std::filesystem::path> ApplicationRunner::userDirectory() const
{
    if (!m_userDirectory.empty())
    {
        return m_userDirectory;
    }
    const asset::AssetSource* const source = assetSource();
    if (source == nullptr)
    {
        return std::nullopt;
    }
    // Found without making it: nothing is written there until the player keeps something.
    const core::Result<std::filesystem::path> directory = platform::userDataLocation("", source->project().name);
    if (!directory)
    {
        DEVEX_LOG_WARNING("What the player keeps cannot be kept: {}", directory.error());
        return std::nullopt;
    }
    return *directory;
}

std::string ApplicationRunner::sceneName(asset::AssetId scene) const
{
    const asset::AssetSource* const source = assetSource();
    const asset::AssetInfo* const info = source != nullptr && scene.isValid() ? source->find(scene) : nullptr;
    return info != nullptr ? info->name : std::string();
}

void ApplicationRunner::createGameData()
{
    if (m_saves)
    {
        return;
    }
    const std::optional<std::filesystem::path> directory = userDirectory();
    m_saves = std::make_unique<SaveGames>(directory ? *directory / "saves" : std::filesystem::path());
    m_saves->setAssets(&m_services.assets);
    m_saves->setScene(m_application.m_scene, m_sceneAsset, sceneName(m_sceneAsset));
    m_settings = std::make_unique<PlayerSettings>();
    if (directory)
    {
        const std::filesystem::path file = *directory / "settings.dvx";
        std::error_code error;
        if (std::filesystem::exists(file, error))
        {
            if (const core::Result<std::string> text = core::readTextFile(file))
            {
                m_settings->read(*text);
            }
            else
            {
                DEVEX_LOG_WARNING("Cannot read the settings of the player: {}", text.error());
            }
        }
    }
    applyPlayerSettings();
    m_application.m_saves = m_saves.get();
    m_application.m_settings = m_settings.get();
}

void ApplicationRunner::destroyGameData()
{
    m_application.m_saves = nullptr;
    m_application.m_settings = nullptr;
    // The editor previews sounds at the volumes of the project, not those of the last game.
    if (m_services.audio != nullptr && isEditor())
    {
        m_services.audio->setPlayerMasterVolume(1.0f);
        for (std::uint32_t group = 0; group < asset::audioBusLimit; ++group)
        {
            m_services.audio->setPlayerGroupVolume(group, 1.0f);
        }
    }
    m_saves.reset();
    m_settings.reset();
}

void ApplicationRunner::applyPlayerSettings()
{
    if (!m_settings)
    {
        return;
    }
    if (m_services.audio != nullptr)
    {
        m_services.audio->setPlayerMasterVolume(m_settings->volume(PlayerSettings::master));
        for (std::uint32_t group = 0; group < asset::audioBusLimit; ++group)
        {
            m_services.audio->setPlayerGroupVolume(group, 1.0f);
        }
        for (const auto& [name, volume] : m_settings->volumes())
        {
            if (const std::optional<std::uint32_t> group = m_services.audio->findGroup(name))
            {
                m_services.audio->setPlayerGroupVolume(*group, volume);
            }
        }
    }
    // What the editor is made of stays as it is: the player chooses for the game alone.
    if (isEditor())
    {
        return;
    }
    const std::optional<platform::WindowMode> mode = m_settings->windowMode();
    const bool wasFullscreen = m_services.window.isFullscreen();
    if (mode && *mode != m_services.window.mode())
    {
        m_services.window.setMode(*mode);
    }
    // Back out of full screen, the window takes the size the player chose, not the one it had.
    if (const std::optional<math::Extent2D> size = m_settings->windowSize(); size && !m_services.window.isFullscreen())
    {
        const bool changed = !m_appliedWindowSize || m_appliedWindowSize->width != size->width || m_appliedWindowSize->height != size->height;
        if (changed || wasFullscreen)
        {
            m_appliedWindowSize = size;
            m_services.window.setSize(*size);
            m_services.window.center();
        }
    }
    const bool vsync = m_settings->vsync().value_or(m_configuredVsync);
    const std::uint32_t rate = m_settings->maxFrameRate().value_or(m_configuredMaxFrameRate);
    // With vertical sync, the display sets the rate, and a limit has nothing left to do. Without anything to wait for,
    // as with no renderer, the limit is all there is.
    const bool waitsForDisplay = vsync && m_services.renderer != nullptr;
    m_frameBudget = waitsForDisplay || rate == 0 ? std::chrono::nanoseconds::zero() : std::chrono::nanoseconds(std::chrono::seconds(1)) / rate;
    if (m_services.renderer != nullptr && m_settings->vsync())
    {
        m_services.renderer->setPresentMode(vsync ? render::PresentMode::Fifo : render::PresentMode::Immediate);
    }
}

void ApplicationRunner::updateGameData()
{
    if (m_settings && m_settings->takeChanges())
    {
        applyPlayerSettings();
        if (const std::optional<std::filesystem::path> directory = userDirectory())
        {
            if (core::Result<void> written = core::writeTextFile(*directory / "settings.dvx", m_settings->write()); !written)
            {
                DEVEX_LOG_WARNING("Cannot save the settings of the player: {}", written.error());
            }
            platform::persistUserFiles();
        }
    }
    if (!m_saves)
    {
        return;
    }
    for (std::filesystem::path& file : m_saves->takeThumbnailRequests())
    {
        if (m_services.renderer != nullptr)
        {
            // In the editor, the game may be drawn beside the scene, into a view of its own.
            const std::optional<std::uint32_t> view =
                isEditor() && m_services.tools != nullptr ? m_services.tools->gameView() : std::nullopt;
            const std::uint64_t request = view ? m_services.renderer->requestViewCapture(*view, 320, 180)
                                               : m_services.renderer->requestCapture(320, 180);
            m_thumbnailCaptures.emplace(request, std::move(file));
        }
    }
    if (std::optional<SaveGames::Restore> restore = m_saves->takeRestore())
    {
        core::Result<scene::Scene> restored = scene::loadScene(restore->sceneText);
        if (!restored)
        {
            DEVEX_LOG_ERROR("Cannot restore the scene of save '{}': {}", restore->slot, restored.error());
            return;
        }
        // Start systems see where the scene comes from, to leave alone what the save brought back.
        m_saves->setRestoredSlot(restore->slot);
        if (auto replaced = replaceScene(std::move(*restored), restore->scene, true); !replaced)
            DEVEX_LOG_ERROR("Cannot restore the scene: {}", replaced.error());
        if (m_saves)
        {
            m_saves->setRestoredSlot({});
        }
    }
}

void ApplicationRunner::writeThumbnails()
{
    if (m_services.renderer == nullptr)
    {
        return;
    }
    std::vector<render::CapturedImage> captures = m_services.renderer->takeCaptures();
    // The tools keep the pictures they asked for, such as the faces of the reflection probes they bake.
    if (m_services.tools != nullptr && !captures.empty())
    {
        m_services.tools->receiveCaptures(captures);
    }
    for (render::CapturedImage& captured : captures)
    {
        if (captured.request == m_screenshotRequest)
        {
            writeScreenshot(captured);
            continue;
        }
        const auto found = m_thumbnailCaptures.find(captured.request);
        if (found == m_thumbnailCaptures.end())
        {
            continue;
        }
        const asset::Image image{.width = captured.width, .height = captured.height, .rgba = std::move(captured.rgba)};
        const std::vector<std::byte> png = asset::encodePng(image);
        if (core::Result<void> written = core::writeFileAtomically(found->second, png); !written)
        {
            DEVEX_LOG_WARNING("Cannot save the picture of a save: {}", written.error());
        }
        platform::persistUserFiles();
        m_thumbnailCaptures.erase(found);
    }
}

void ApplicationRunner::requestScreenshot()
{
    if ((m_screenshot.empty() && m_profileReport.empty()) || m_screenshotRequest || m_services.renderer == nullptr)
    {
        return;
    }
    // Once nothing has been loading or uploading for a second of frames: what the window shows has
    // stopped changing.
    const bool loading = m_services.assets.pendingLoads() > 0 || m_services.renderer->stats().pendingUploads > 0 ||
                         m_backgroundScene.has_value() || !m_thumbnailCaptures.empty() ||
                         (isEditor() && gameCodeStatus().state == tools::GameCodeStatus::State::Building);
    m_screenshotSettled = loading ? 0 : m_screenshotSettled + 1;
    if (m_screenshotSettled < 60)
    {
        return;
    }
    // The profile first, frames of a settled window; the picture after it.
    if (!m_profileReport.empty())
    {
        if (!m_profiledFrames)
        {
            core::profiler::setEnabled(true);
            core::profiler::setPaused(false);
            if (m_services.tools != nullptr)
            {
                m_services.tools->setProfiling(true);
            }
            core::profiler::clear();
            m_profiledFrames = 0;
        }
        else if (++*m_profiledFrames >= 240)
        {
            writeProfileReport();
        }
        return;
    }
    m_screenshotRequest = m_services.renderer->requestWindowCapture();
}

void ApplicationRunner::writeProfileReport()
{
    // The zones of the frames, averaged: those of the main thread down to four levels, and the
    // passes of the GPU.
    std::map<std::string, double> cpu;
    std::map<std::string, double> gpu;
    double frames = 0.0;
    double frameTime = 0.0;
    double gpuFrames = 0.0;
    double gpuTime = 0.0;
    for (const std::shared_ptr<const core::ProfileFrame>& frame : core::profiler::history())
    {
        frames += 1.0;
        frameTime += static_cast<double>(frame->duration());
        for (const core::ProfileZone& zone : frame->cpu)
        {
            if (zone.thread == 0 && zone.depth < 4)
            {
                cpu[std::format("{}{}", std::string(zone.depth * 2, ' '), zone.name)] += static_cast<double>(zone.duration());
            }
        }
        if (frame->gpuMeasured)
        {
            gpuFrames += 1.0;
            gpuTime += static_cast<double>(frame->gpuDuration);
            for (const core::ProfileZone& zone : frame->gpu)
            {
                gpu[zone.name] += static_cast<double>(zone.duration());
            }
        }
    }
    const auto milliseconds = [](double nanoseconds, double count) { return count > 0.0 ? nanoseconds / count / 1.0e6 : 0.0; };
    const auto lines = [&](const std::map<std::string, double>& zones, double count) {
        std::vector<std::pair<std::string, double>> sorted(zones.begin(), zones.end());
        std::ranges::sort(sorted, [](const auto& first, const auto& second) { return first.second > second.second; });
        std::string written;
        for (const auto& [name, total] : sorted)
        {
            if (milliseconds(total, count) >= 0.005)
            {
                written += std::format("{:8.3f} ms  {}\n", milliseconds(total, count), name);
            }
        }
        return written;
    };
    const math::Extent2D window = m_services.window.pixelSize();
    std::string report = std::format("{} frames at {}x{}: {:.2f} ms a frame on the CPU, {:.2f} ms on the GPU\n\nCPU\n",
                                     frames, window.width, window.height, milliseconds(frameTime, frames),
                                     milliseconds(gpuTime, gpuFrames));
    report += lines(cpu, frames);
    report += "\nGPU\n";
    report += lines(gpu, gpuFrames);
    if (core::Result<void> written = core::writeTextFile(m_profileReport, report); !written)
    {
        DEVEX_LOG_ERROR("Cannot write the report of the profiler: {}", written.error());
        m_exitCode = EXIT_FAILURE;
    }
    else
    {
        DEVEX_LOG_INFO("Wrote the report of the profiler to {}", core::toUtf8(m_profileReport));
    }
    m_profileReport.clear();
    if (m_services.tools != nullptr)
    {
        m_services.tools->setProfiling(false);
    }
    m_application.m_quitRequested = m_screenshot.empty();
}

void ApplicationRunner::writeScreenshot(render::CapturedImage& captured)
{
    if (captured.rgba.empty())
    {
        DEVEX_LOG_ERROR("The window cannot be read back: no picture is written to {}", core::toUtf8(m_screenshot));
        m_exitCode = EXIT_FAILURE;
    }
    else
    {
        const asset::Image image{.width = captured.width, .height = captured.height, .rgba = std::move(captured.rgba)};
        if (core::Result<void> written = core::writeFileAtomically(m_screenshot, asset::encodePng(image)); !written)
        {
            DEVEX_LOG_ERROR("Cannot write the picture of the window: {}", written.error());
            m_exitCode = EXIT_FAILURE;
        }
        else
        {
            DEVEX_LOG_INFO("Wrote a picture of the window to {}", core::toUtf8(m_screenshot));
        }
    }
    m_screenshot.clear();
    m_application.m_quitRequested = true;
}

void ApplicationRunner::saveBindings()
{
    const std::optional<std::filesystem::path> file = m_actions ? bindingsFile() : std::nullopt;
    if (!file)
    {
        return;
    }
    std::error_code error;
    std::filesystem::create_directories(file->parent_path(), error);
    if (core::Result<void> written = core::writeTextFile(*file, m_actions->writeOverrides()); !written)
    {
        DEVEX_LOG_WARNING("Cannot save the key bindings of the player: {}", written.error());
    }
    platform::persistUserFiles();
}

void ApplicationRunner::showBootSplash()
{
    // A page in the browser shows its own while the game loads.
#if !defined(__EMSCRIPTEN__)
    const asset::AssetSource* const source = assetSource();
    if (isEditor() || source == nullptr || m_services.renderer == nullptr)
    {
        return;
    }
    const asset::BootSplash& splash = source->project().bootSplash;
    if (splash.showImage && splash.image.isValid())
    {
        // Read before anything else, for the splash to show it at once.
        static_cast<void>(m_services.assets.texture(splash.image));
        m_services.assets.waitForLoads();
        m_services.assets.finishLoads();
        m_splashTexture = m_services.assets.texture(splash.image);
    }
    // The image reaches the GPU with the first frame, and shows for sure with the second.
    drawBootSplash();
    drawBootSplash();
#endif
}

void ApplicationRunner::drawBootSplash()
{
    const asset::AssetSource* const source = assetSource();
    if (source == nullptr || m_services.renderer == nullptr)
    {
        return;
    }
    const asset::BootSplash& splash = source->project().bootSplash;
    render::RenderWorld& world = m_services.renderer->beginFrame();
    const math::Extent2D pixels = m_services.window.pixelSize();
    const math::Vec2 window{static_cast<float>(pixels.width), static_cast<float>(pixels.height)};
    // The colour over the whole window, in front of a scene that holds nothing yet, the image in its middle.
    ui::drawOverlayBox(world, math::Vec2{0.0f}, window, ui::linearFromSrgb(math::Vec4(math::Vec3(splash.color), 1.0f)), 0.0f);
    const math::Extent2D size = m_splashTexture.isValid() ? m_services.assets.textureSize(splash.image) : math::Extent2D{};
    if (size.width > 0 && size.height > 0)
    {
        const math::Vec2 image{static_cast<float>(size.width), static_cast<float>(size.height)};
        const float fit = std::min(window.x / image.x, window.y / image.y);
        const math::Vec2 shown = image * (splash.fullsize ? fit : std::min(fit, 1.0f));
        const math::Vec2 corner{std::floor((window.x - shown.x) * 0.5f), std::floor((window.y - shown.y) * 0.5f)};
        ui::drawOverlayImage(world, corner, corner + shown, m_splashTexture);
    }
    if (core::Result<void> rendered = m_services.renderer->endFrame(); !rendered)
    {
        DEVEX_LOG_WARNING("Cannot draw the boot splash: {}", rendered.error());
    }
}

void ApplicationRunner::holdBootSplash(Clock::time_point shownAt)
{
#if !defined(__EMSCRIPTEN__)
    const asset::AssetSource* const source = assetSource();
    if (isEditor() || source == nullptr || m_services.renderer == nullptr)
    {
        return;
    }
    // As Godot, the game waits until the splash has shown for the time the project asks: the window still answers.
    const Clock::time_point until = shownAt + std::chrono::milliseconds(source->project().bootSplash.minimumMilliseconds);
    while (Clock::now() < until && !m_application.m_quitRequested)
    {
        m_services.platform.pollEvents([this](const platform::Event& event) { handleEvent(event); });
        drawBootSplash();
        const auto left = std::chrono::duration_cast<std::chrono::nanoseconds>(until - Clock::now());
        platform::sleepPrecise(std::min(left, std::chrono::nanoseconds(std::chrono::milliseconds(16))));
    }
#else
    static_cast<void>(shownAt);
#endif
}

DisplayStretch ApplicationRunner::stretchFor(math::Extent2D shown) const
{
    const asset::AssetSource* const source = assetSource();
    return source != nullptr ? computeStretch(shown, source->project().window, source->project().rendering.nearestTextures)
                             : computeStretch(shown, asset::WindowSettings{}, false);
}

GameView2D ApplicationRunner::gameView2D() const
{
    GameView2D view = gameViewOf(m_stretch);
    // A scene being edited is drawn as it is written, without the stretch of the game.
    view.heightFactor = isEditor() && !m_playScene ? 1.0f : view.heightFactor;
    return view;
}

void ApplicationRunner::updateStretch()
{
    // The editor shows the game it plays in a view of its own, which plays its window.
    m_stretch = stretchFor(isEditor() ? m_services.tools->gamePixels() : m_services.window.pixelSize());
}

void ApplicationRunner::updateUi(std::chrono::nanoseconds frameTime)
{
    if (!m_ui)
    {
        return;
    }
    // The interface answers where the game is shown: the whole window in the player, the viewport
    // image in the editor, or the view of the game beside the scene while it plays there.
    math::Vec2 size{static_cast<float>(m_services.window.pixelSize().width),
                    static_cast<float>(m_services.window.pixelSize().height)};
    // Far outside every canvas, so that nothing is hovered while the pointer is elsewhere.
    math::Vec2 pointer{-1.0e6f, -1.0e6f};
    bool pointerAvailable = false;
    if (isEditor())
    {
        const math::Extent2D shown = m_services.tools->gamePixels();
        if (shown.width == 0 || shown.height == 0)
        {
            return;
        }
        size = math::Vec2{static_cast<float>(shown.width), static_cast<float>(shown.height)};
        if (const std::optional<math::Vec2> inside = m_services.tools->gamePointer())
        {
            pointer = *inside;
            pointerAvailable = true;
        }
    }
    else
    {
        const math::Extent2D points = m_services.window.size();
        const float scale = points.width > 0 ? size.x / static_cast<float>(points.width) : 1.0f;
        pointer = m_services.platform.input().mousePosition() * scale;
        pointerAvailable = true;
    }
    // The interface is laid out in the units of the game, which the stretch of the project may make other than pixels, and
    // the pointer is found among them.
    const DisplayStretch stretch = stretchFor(math::Extent2D{static_cast<std::uint32_t>(size.x), static_cast<std::uint32_t>(size.y)});
    const math::Vec2 pixels = size;
    size = stretch.logicalSize;
    if (pointerAvailable)
    {
        pointer = stretch.toGame(pointer);
    }

    const platform::Input& input = m_services.platform.input();
    const bool playing = !gameplayPaused();
    ui::UiInput uiInput{.pointer = pointer};
    if (playing && pointerAvailable)
    {
        uiInput.pointerDown = input.isMouseButtonDown(platform::MouseButton::Left);
        uiInput.pointerPressed = input.wasMouseButtonPressed(platform::MouseButton::Left);
        uiInput.pointerReleased = input.wasMouseButtonReleased(platform::MouseButton::Left);
        uiInput.pointerMoved = input.mouseDelta() != math::Vec2{0.0f};
    }
    // The fingers, for the touch buttons and joysticks, which show on a touch screen, where the mouse plays a finger,
    // and in the editor; there the mouse plays one when the project says so.
    const asset::AssetSource* const touchSource = assetSource();
    const bool touchFromMouse = touchSource != nullptr && touchSource->project().window.emulateTouchFromMouse;
    m_ui->setTouchScreen(isEditor() || touchFromMouse || platform::hasTouchScreen());
    if (playing && !isEditor())
    {
        const math::Extent2D points = m_services.window.size();
        const float scale = points.width > 0 ? pixels.x / static_cast<float>(points.width) : 1.0f;
        for (const platform::Touch& touch : input.touches())
        {
            uiInput.touches.push_back(ui::UiTouch{
                .id = touch.id, .position = stretch.toGame(touch.position * scale), .pressed = touch.pressed, .released = touch.released});
        }
    }
    else if (playing && pointerAvailable && touchFromMouse && (uiInput.pointerDown || uiInput.pointerReleased))
    {
        uiInput.touches.push_back(ui::UiTouch{.position = pointer, .pressed = uiInput.pointerPressed, .released = uiInput.pointerReleased});
    }
    if (playing && pointerAvailable)
    {
        uiInput.wheel = input.mouseWheel().y;
    }
    if (playing)
    {
        // One step per press: the arrows and the pad move the focus, and the stick does too once
        // it is pushed, not every frame it stays there.
        const math::Vec2 stick = input.gamepadLeftStick();
        const auto step = [&](platform::Key negative, platform::Key positive,
                              platform::GamepadButton padNegative, platform::GamepadButton padPositive,
                              float axis, float previous) {
            int amount = 0;
            amount -= input.wasKeyPressed(negative) || input.wasGamepadButtonPressed(padNegative) ? 1 : 0;
            amount += input.wasKeyPressed(positive) || input.wasGamepadButtonPressed(padPositive) ? 1 : 0;
            constexpr float pushed = 0.5f;
            if (axis <= -pushed && previous > -pushed)
            {
                --amount;
            }
            if (axis >= pushed && previous < pushed)
            {
                ++amount;
            }
            return std::clamp(amount, -1, 1);
        };
        uiInput.moveX = step(platform::Key::Left, platform::Key::Right, platform::GamepadButton::DpadLeft,
                             platform::GamepadButton::DpadRight, stick.x, m_uiStick.x);
        uiInput.moveY = step(platform::Key::Up, platform::Key::Down, platform::GamepadButton::DpadUp,
                             platform::GamepadButton::DpadDown, stick.y, m_uiStick.y);
        m_uiStick = stick;
        // While a field is being typed into, the space bar writes a space rather than pressing
        // the button that has the focus.
        const bool editing = m_ui->isEditing();
        uiInput.submitPressed =
            input.wasKeyPressed(platform::Key::Enter) ||
            input.wasKeyPressed(platform::Key::KeypadEnter) ||
            (!editing && (input.wasKeyPressed(platform::Key::Space) ||
                          input.wasGamepadButtonPressed(platform::GamepadButton::South)));
        uiInput.cancelPressed = input.wasKeyPressed(platform::Key::Escape) ||
                                input.wasGamepadButtonPressed(platform::GamepadButton::East);

        // What a field takes: the letters the system made of the keys, and the keys that move the
        // cursor, which answer the repeats of a key held down as well as its first press.
        uiInput.typed = input.typedText();
        const auto stroke = [&input](platform::Key key) {
            return input.wasKeyPressed(key) || input.wasKeyRepeated(key);
        };
        const auto held = [&input](platform::Key left, platform::Key right) {
            return input.isKeyDown(left) || input.isKeyDown(right);
        };
        const bool control = held(platform::Key::LeftControl, platform::Key::RightControl);
        uiInput.backspacePressed = stroke(platform::Key::Backspace);
        uiInput.deletePressed = stroke(platform::Key::Delete);
        uiInput.leftPressed = stroke(platform::Key::Left);
        uiInput.rightPressed = stroke(platform::Key::Right);
        uiInput.upPressed = stroke(platform::Key::Up);
        uiInput.downPressed = stroke(platform::Key::Down);
        uiInput.homePressed = stroke(platform::Key::Home);
        uiInput.endPressed = stroke(platform::Key::End);
        uiInput.selecting = held(platform::Key::LeftShift, platform::Key::RightShift);
        // The shortcuts follow the letters of the layout rather than the places of the keys.
        uiInput.copyPressed = control && input.wasLetterPressed('c');
        uiInput.cutPressed = control && input.wasLetterPressed('x');
        uiInput.pastePressed = control && input.wasLetterPressed('v');
        uiInput.selectAllPressed = control && input.wasLetterPressed('a');
        // What an area of text answers beside these.
        uiInput.pageUpPressed = stroke(platform::Key::PageUp);
        uiInput.pageDownPressed = stroke(platform::Key::PageDown);
        uiInput.tabPressed = stroke(platform::Key::Tab);
        uiInput.wordModifier = control;
        uiInput.caretModifier = held(platform::Key::LeftAlt, platform::Key::RightAlt);
        uiInput.nextOccurrencePressed = control && !uiInput.selecting && input.wasLetterPressed('d');
        uiInput.undoPressed = control && !uiInput.selecting && input.wasLetterPressed('z');
        uiInput.redoPressed = control && (input.wasLetterPressed('y') || (uiInput.selecting && input.wasLetterPressed('z')));
        if (uiInput.pastePressed)
        {
            uiInput.clipboard = m_services.platform.clipboardText();
        }
    }
    // The key or the button that answered a binding the player was choosing does nothing else.
    if (m_actions && m_actions->tookInput())
    {
        uiInput.pointerPressed = false;
        uiInput.submitPressed = false;
        uiInput.cancelPressed = false;
        uiInput.moveX = 0;
        uiInput.moveY = 0;
    }
    m_ui->update(*m_application.m_scene, size, uiInput, core::Duration(frameTime));

    // The system types into the field that is being edited, of the game or of the tools: its keyboard
    // opens on a touch screen, and a dead key composes into one letter.
    const bool typing = m_ui->isEditing() || (m_services.tools != nullptr && m_services.tools->wantsTextInput());
    if (typing != m_services.platform.isTextInputActive())
    {
        m_services.platform.setTextInput(m_services.window, typing);
    }
    if (const std::string& copied = m_ui->clipboardRequest(); !copied.empty())
    {
        m_services.platform.setClipboardText(copied);
    }
}

void ApplicationRunner::buildUi(render::RenderWorld& world)
{
    // While editing, the 2D screen of the editor shows the interfaces of the scene in the frame of
    // what its game shows; the 3D screen does not show them.
    const std::optional<tools::InterfaceFrame> edited =
        !m_ui && isEditor() ? m_services.tools->interfaceFrame() : std::nullopt;
    if (!m_ui && !edited)
    {
        return;
    }
    // The center shows the scene alone: the interface of the game would be drawn over it.
    if (m_ui && isEditor() && !m_services.tools->gameShown())
    {
        return;
    }
    if (!m_glyphs)
    {
        m_glyphs = std::make_unique<ui::GlyphAtlas>(ui::rendererPages(*m_services.renderer));
    }
    ui::DrawContext context{
        .fonts =
            [this](asset::AssetId id) {
                const LoadedFont* const font = m_services.assets.font(id);
                return font != nullptr ? ui::FontRef{.data = font->data.get(), .atlas = font->atlas}
                                       : ui::FontRef{};
            },
        .textures = [this](asset::AssetId id) { return m_services.assets.texture(id); },
        .sprites = [this](asset::AssetId id) -> std::optional<ui::SpriteImage> {
            // Only a sprite is read as one: a texture would be loaded as the wrong kind of asset.
            const asset::AssetSource* const source = m_services.assets.source();
            const asset::AssetInfo* const info = source != nullptr ? source->find(id) : nullptr;
            if (info == nullptr || info->type != asset::AssetType::Sprite)
            {
                return std::nullopt;
            }
            const std::shared_ptr<const asset::SpriteData> sprite = m_services.assets.sprite(id);
            if (sprite == nullptr)
            {
                return ui::SpriteImage{};
            }
            return ui::SpriteImage{.texture = m_services.assets.texture(sprite->texture),
                                   .uv = sprite->uvRect(),
                                   .size = math::Vec2{static_cast<float>(sprite->width), static_cast<float>(sprite->height)}};
        },
        .textureSize =
            [this](asset::AssetId id) {
                const math::Extent2D size = m_services.assets.textureSize(id);
                return math::Vec2{static_cast<float>(size.width), static_cast<float>(size.height)};
            },
        .localization = &m_localization,
        .glyphs = m_glyphs.get(),
    };
    if (m_ui)
    {
        // Laid out in the units of the game, then placed where its stretch shows it: the letters are scaled with the rest,
        // which their distances do sharply.
        const DisplayStretch stretch = isEditor() ? stretchFor(m_services.tools->gamePixels()) : m_stretch;
        const ui::DrawListMark mark = ui::markDrawList(world);
        if (stretch.movesInterface())
        {
            context.glyphs = nullptr;
        }
        m_ui->build(*m_application.m_scene, context, world);
        m_glyphs->flush();
        if (stretch.movesInterface())
        {
            ui::placeDrawList(world, mark, stretch.offset, stretch.scale);
        }
        // Nothing of the game shows over the bars around it.
        if (stretch.enabled)
        {
            ui::clipDrawList(world, mark, math::Vec4{stretch.offset.x, stretch.offset.y, stretch.offset.x + stretch.size.x,
                                                     stretch.offset.y + stretch.size.y});
        }
        return;
    }
    // Laid out as the game lays them out on the viewport, drawn smaller inside the frame: the letters
    // are scaled with the rest, which their distances do sharply.
    context.glyphs = nullptr;
    const scene::Scene& scene = *m_application.m_scene;
    std::vector<std::pair<std::int32_t, scene::Entity>> canvases;
    for (auto [entity, canvas] : scene.view<scene::Canvas>())
    {
        if (canvas.visible)
        {
            canvases.emplace_back(canvas.sortOrder, entity);
        }
    }
    std::ranges::stable_sort(canvases, {}, &std::pair<std::int32_t, scene::Entity>::first);
    const ui::DrawListMark mark = ui::markDrawList(world);
    for (const auto& [order, canvas] : canvases)
    {
        ui::layoutCanvas(scene, canvas, edited->layoutSize, m_editedLayout);
        ui::buildDrawList(scene, m_editedLayout, context, world);
    }
    ui::placeDrawList(world, mark, edited->offset, edited->scale);
}

void ApplicationRunner::destroyAnimation()
{
    if (m_services.tools != nullptr)
    {
        m_services.tools->setAnimationWorld(nullptr);
    }
    m_application.m_animation = nullptr;
    m_animation.reset();
    m_application.m_tweens = nullptr;
    m_tweens.reset();
}

void ApplicationRunner::updateAnimation(std::chrono::nanoseconds frameTime)
{
    if (!m_animation)
    {
        return;
    }
    const bool paused = gameplayPaused();
    m_animation->setPaused(paused);
    // Keep extra views from the preceding render, alongside the primary camera's latest world
    // transform. The nearest viewer controls optional animation sampling.
    auto viewers = m_animationViews;
    for (const auto [entity, transform, camera] :
         m_application.m_scene->view<scene::WorldTransform, scene::Camera>())
    {
        static_cast<void>(entity);
        if (camera.primary)
        {
            viewers.push_back(math::Vec3(transform.matrix[3]));
            break;
        }
    }
    m_animation->setViewPositions(viewers);
    // Sprites move from frame to frame too, while the game plays.
    m_animation->update(*m_application.m_scene, core::Duration(gameTime(frameTime)));
    for (const animation::AnimationSound& sound : m_animation->sounds())
    {
        const scene::WorldTransform* const at =
            m_application.m_scene->isAlive(sound.entity) ? m_application.m_scene->tryGet<scene::WorldTransform>(sound.entity) : nullptr;
        if (m_audio)
        {
            // Heard from the entity its track names; the same everywhere for one without a place, such as a menu.
            m_audio->playOneShot(sound.sound, at != nullptr ? math::Vec3(at->matrix[3]) : math::Vec3{0.0f}, sound.volume, 0, at != nullptr);
        }
    }
    // After the clips, so that a tween moves an animated entity as a whole.
    if (m_tweens)
    {
        m_tweens->setPaused(paused);
        m_tweens->update(*m_application.m_scene, core::Duration(gameTime(frameTime)));
    }
}

void ApplicationRunner::updateParticles(std::chrono::nanoseconds frameTime)
{
    // The editor previews the emitters of the scene it edits; a paused game holds its own.
    m_particles->setPaused(((m_playScene || m_editorClient) && gameplayPaused()) || unfocusedPause());
    if (physics::PhysicsWorld* const physics = m_physics.get())
    {
        m_particles->setGravity(physics->settings().gravity);
        // Particles bounce off solid bodies, from the workers: the world does not step meanwhile.
        m_particles->setCollisionQuery(
            [physics](math::Vec3 from, math::Vec3 to) -> std::optional<particles::ParticleWorld::Hit> {
                const math::Vec3 path = to - from;
                const float length = math::length(path);
                const std::optional<physics::RayHit> hit =
                    length > 1e-6f ? physics->raycastSolid(from, path, length) : std::nullopt;
                if (!hit)
                {
                    return std::nullopt;
                }
                return particles::ParticleWorld::Hit{.point = hit->point, .normal = hit->normal};
            });
    }
    else
    {
        m_particles->setCollisionQuery({});
    }
    m_particles->update(*m_application.m_scene, core::Duration(gameTime(frameTime)));
}

void ApplicationRunner::applyAudioSettings()
{
    if (m_services.audio == nullptr)
    {
        return;
    }
    const asset::AssetSource* const source = assetSource();
    asset::AudioSettings settings = source != nullptr ? source->project().audio : asset::AudioSettings{};
    if (settings != m_audioSettings)
    {
        m_services.audio->configure(settings);
        m_audioSettings = std::move(settings);
    }
}

void ApplicationRunner::updateAudio(std::chrono::nanoseconds frameTime)
{
    applyAudioSettings();
    if (!m_audio)
    {
        return;
    }
    const bool paused = gameplayPaused();
    m_audio->setPaused(paused);
    if (!paused)
    {
        m_audio->update(*m_application.m_scene, core::Duration(frameTime));
    }
}

std::vector<tools::CodeDiagnostic> ApplicationRunner::codeDiagnostics() const
{
    std::vector<tools::CodeDiagnostic> diagnostics;
    const auto collect = [&diagnostics](const auto& builder) {
        for (const GameCodeBuilder::Diagnostic& reported : builder.diagnostics())
        {
            diagnostics.push_back({
                .path = reported.path,
                .line = reported.line,
                .column = reported.column,
                .message = reported.message,
                .error = reported.error,
            });
        }
    };
    if (m_gameBuilder)
    {
        collect(*m_gameBuilder);
    }
    if (m_managedBuilder)
    {
        collect(*m_managedBuilder);
    }
    // MSBuild prints each diagnostic twice: once where it happens, once in its summary.
    std::vector<tools::CodeDiagnostic> unique;
    for (tools::CodeDiagnostic& diagnostic : diagnostics)
    {
        const bool seen = std::ranges::any_of(unique, [&diagnostic](const tools::CodeDiagnostic& other) {
            return other.line == diagnostic.line && other.column == diagnostic.column &&
                   other.path == diagnostic.path && other.message == diagnostic.message;
        });
        if (!seen)
        {
            unique.push_back(std::move(diagnostic));
        }
    }
    return unique;
}

tools::GameCodeStatus ApplicationRunner::gameCodeStatus() const
{
    using State = tools::GameCodeStatus::State;
    const asset::Project* const project = m_services.database != nullptr ? &m_services.database->project() : nullptr;
    const bool cpp = m_gameBuilder.has_value() || m_game != nullptr;
    const bool csharp = project != nullptr && ManagedCodeBuilder::hasCode(*project);
    if (!cpp && !csharp)
    {
        return {.state = State::None};
    }
    // A C# build asked for starts at the next update: the code is building already.
    const bool cppBuilding = m_gameBuilder && m_gameBuilder->pending();
    const bool csharpBuilding =
        m_managedBuilder && (m_managedBuilder->state() == ManagedCodeBuilder::State::Building || m_managedBuilder->needsBuild());
    if (cppBuilding || csharpBuilding)
    {
        tools::GameCodeStatus building{.state = State::Building, .message = "Compiling the game code..."};
        if (cppBuilding)
        {
            building.step = "C++";
            building.progress = m_gameBuilder->progress();
            building.lastLine = m_gameBuilder->lastLine();
        }
        else
        {
            building.step = "C#";
            building.lastLine = m_managedBuilder->lastLine();
        }
        return building;
    }
    if (m_gameBuilder && m_gameBuilder->state() == GameCodeBuilder::State::Failed)
    {
        return {.state = State::Failed, .message = m_gameBuilder->message()};
    }
    if (m_managedBuilder && m_managedBuilder->state() == ManagedCodeBuilder::State::Failed)
    {
        return {.state = State::Failed, .message = m_managedBuilder->message()};
    }
    if (cpp && !m_game)
    {
        return {.state = State::Failed, .message = m_gameLoadError.empty() ? "The game code is not loaded" : m_gameLoadError};
    }
    if (csharp && (!m_managed || !m_managed->hasAssembly()))
    {
        return {.state = State::Failed, .message = "The C# code is not loaded"};
    }
    std::string message;
    if (m_game)
    {
        message = std::format("{} components, {} systems", m_game->registry().components().size(),
                              m_game->registry().systems().size());
    }
    if (m_managed && m_managed->hasAssembly())
    {
        message += std::format("{}{} C# components", message.empty() ? "" : ", ", m_managed->componentTypes().size());
    }
    const bool changed = (m_gameBuilder && m_gameBuilder->hasSourceChanges()) ||
                         (m_managedBuilder && m_managedBuilder->hasSourceChanges());
    if (changed)
    {
        message += "; source changes pending. Project > Build Game Code (Ctrl+B) compiles them.";
    }
    return {.state = State::Ready, .message = std::move(message), .changesPending = changed};
}

void ApplicationRunner::createScript(const tools::NewScript& script)
{
    const asset::Project& project = m_services.database->project();
    const core::Result<std::filesystem::path> file =
        script.csharp ? ManagedCodeBuilder::createScript(project, script.name, script.folder)
                      : GameCodeBuilder::createComponent(project, script.name, script.folder);
    if (!file)
    {
        DEVEX_LOG_ERROR("Cannot create {}: {}", script.name, file.error());
        return;
    }
    DEVEX_LOG_INFO("Created {}", core::toUtf8(*file));
    if (!script.csharp)
    {
        DEVEX_LOG_INFO("Add game.component<{}>(); to the module of the game to use it", script.name);
        if (!m_gameBuilder)
        {
            m_gameBuilder.emplace(
                project, (m_services.platform.baseDirectory() / ".." / "cmake").lexically_normal());
            m_openManagedAfterBuild = true;
        }
    }
    else if (!m_managedBuilder)
    {
        // The first C# file of a project starts its builder.
        openManagedCode();
    }
    m_services.tools->openInPreferredEditor(*file);
}

void ApplicationRunner::updateExport()
{
    if (m_exportWaiting && m_services.database != nullptr)
    {
        const bool building = m_gameBuilder && m_gameBuilder->state() == GameCodeBuilder::State::Building;
        if (m_services.database->pendingImports() > 0 || building)
        {
            m_services.tools->setExportStatus(
                {.state = tools::ExportStatus::State::Running, .message = "Waiting for imports and builds to finish"});
        }
        else
        {
            m_exportWaiting = false;
            startExport();
            // What stopped it said so, and the platforms after it wait for nothing.
            if (!m_export)
            {
                m_exportQueue.clear();
            }
        }
    }
    if (m_export)
    {
        m_services.tools->setExportStatus(m_export->status());
        if (m_export->finished())
        {
            tools::ExportStatus status = m_export->status();
            const bool succeeded = status.state == tools::ExportStatus::State::Succeeded;
            m_export.reset();
            // The next platform of an Export All; a failure stops it there, and says so.
            const bool ofAll = !m_exportQueue.empty();
            if (ofAll)
            {
                m_exportQueue.erase(m_exportQueue.begin());
                m_exportedFolders.push_back(status.output);
            }
            if (!succeeded)
            {
                m_exportQueue.clear();
            }
            m_exportWaiting = !m_exportQueue.empty();
            if (ofAll && succeeded && m_exportQueue.empty() && m_exportedFolders.size() > 1)
            {
                // The folder to open, when they stand side by side, is the one that holds them.
                const std::filesystem::path shared = status.output.parent_path();
                const bool together = std::ranges::all_of(m_exportedFolders, [&](const std::filesystem::path& folder) { return folder.parent_path() == shared; });
                if (together)
                {
                    status.output = shared;
                }
                status.message = std::format("Exported for {} platforms, in {}", m_exportedFolders.size(), core::toUtf8(status.output));
                status.executable.clear();
                m_services.tools->setExportStatus(status);
            }
        }
    }
}

void ApplicationRunner::startExport()
{
    const asset::Project& project = m_services.database->project();
    const std::vector<EngineBuild> builds = findEngineBuilds(m_services.platform.baseDirectory());
    // The one chosen, or the next of an Export All.
    const std::string platform = m_exportQueue.empty() ? project.exportSettings.platform : m_exportQueue.front();
    const bool android = platform == "android";
    const bool web = platform == "web";
    const bool otherDesktop = !asset::otherDesktopSystem().empty() && platform == asset::otherDesktopSystem();
    // A plan for Android, the web or the other system starts from any build, and takes what it needs afterwards.
    const std::optional<EngineBuild> engine =
        android || web || otherDesktop ? EngineBuild{} : findEngineBuild(builds, project.exportSettings.configuration);
    if (!engine)
    {
        const std::string message =
            std::format("there is no {} build of the engine next to the editor", project.exportSettings.configuration);
        DEVEX_LOG_ERROR("Cannot export {}: {}", project.name, message);
        m_services.tools->setExportStatus({.state = tools::ExportStatus::State::Failed, .message = message});
        return;
    }
    core::Result<ExportPlan> plan = planExport(*m_services.database, *engine);
    if (!plan)
    {
        DEVEX_LOG_ERROR("Cannot export {}: {}", project.name, plan.error());
        m_services.tools->setExportStatus({.state = tools::ExportStatus::State::Failed, .message = plan.error().message});
        return;
    }
    if (otherDesktop)
    {
        if (core::Result<void> prepared = prepareOtherDesktopExport(*plan, m_services.platform.baseDirectory()); !prepared)
        {
            DEVEX_LOG_ERROR("Cannot export {}: {}", project.name, prepared.error());
            m_services.tools->setExportStatus({.state = tools::ExportStatus::State::Failed, .message = prepared.error().message});
            return;
        }
    }
    if (web)
    {
        if (core::Result<void> prepared = prepareWebExport(*plan, m_services.platform.baseDirectory()); !prepared)
        {
            DEVEX_LOG_ERROR("Cannot export {}: {}", project.name, prepared.error());
            m_services.tools->setExportStatus({.state = tools::ExportStatus::State::Failed, .message = prepared.error().message});
            return;
        }
    }
    if (android)
    {
        if (core::Result<void> prepared = prepareAndroidExport(*plan, m_services.platform.baseDirectory()); !prepared)
        {
            DEVEX_LOG_ERROR("Cannot export {}: {}", project.name, prepared.error());
            m_services.tools->setExportStatus({.state = tools::ExportStatus::State::Failed, .message = prepared.error().message});
            return;
        }
    }
    DEVEX_LOG_INFO("Exporting {} with the {} engine build to {}", project.name, plan->engine.configuration,
                   core::toUtf8(plan->output));
    m_export = std::make_unique<ExportJob>(std::move(*plan));
    m_services.tools->setExportStatus(m_export->status());
}

// Uploads the built-in meshes and registers them under their reserved asset identifiers.
[[nodiscard]] core::Result<void> registerBuiltinMeshes(render::Renderer& renderer,
                                                       AssetManager& assets)
{
    for (const asset::AssetId id : {asset::builtin::cubeMesh, asset::builtin::sphereMesh, asset::builtin::planeMesh})
    {
        core::Result<render::MeshHandle> handle = renderer.createMesh(*asset::makeBuiltinMesh(id));
        if (!handle)
        {
            return std::unexpected(handle.error());
        }
        assets.registerMesh(id, *handle);
    }
    return {};
}

} // namespace detail

const platform::Platform& Application::platform() const noexcept
{
    DEVEX_ASSERT_MSG(m_platform != nullptr, "engine services are unavailable outside run()");
    return *m_platform;
}

const platform::Input& Application::input() const noexcept
{
    return platform().input();
}

platform::Window& Application::window() noexcept
{
    DEVEX_ASSERT_MSG(m_window != nullptr, "engine services are unavailable outside run()");
    return *m_window;
}

scene::Scene& Application::scene() noexcept
{
    DEVEX_ASSERT_MSG(m_scene != nullptr, "engine services are unavailable outside run()");
    return *m_scene;
}

AssetManager& Application::assets() noexcept
{
    DEVEX_ASSERT_MSG(m_assets != nullptr, "engine services are unavailable outside run()");
    return *m_assets;
}

asset::AssetDatabase* Application::assetDatabase() noexcept
{
    DEVEX_ASSERT_MSG(m_runner != nullptr, "engine services are unavailable outside run()");
    return m_runner->database();
}

asset::AssetSource* Application::assetSource() noexcept
{
    DEVEX_ASSERT_MSG(m_runner != nullptr, "engine services are unavailable outside run()");
    return m_runner->assetSource();
}

const asset::Project* Application::project() noexcept
{
    const asset::AssetSource* const source = assetSource();
    return source != nullptr ? &source->project() : nullptr;
}

core::Result<void> Application::loadScene(asset::AssetId sceneAsset)
{
    DEVEX_ASSERT_MSG(m_runner != nullptr, "engine services are unavailable outside run()");
    return m_runner->loadScene(sceneAsset);
}

void Application::loadSceneInBackground(asset::AssetId sceneAsset)
{
    DEVEX_ASSERT_MSG(m_runner != nullptr, "engine services are unavailable outside run()");
    m_runner->loadSceneInBackground(sceneAsset);
}

std::optional<float> Application::sceneLoadingProgress() const noexcept
{
    return m_runner != nullptr ? m_runner->sceneLoadingProgress() : std::nullopt;
}

core::JobSystem& Application::jobs() noexcept
{
    DEVEX_ASSERT_MSG(m_jobs != nullptr, "engine services are unavailable outside run()");
    return *m_jobs;
}

render::Renderer& Application::renderer() noexcept
{
    DEVEX_ASSERT_MSG(m_renderer != nullptr, "rendering is disabled or unavailable outside run()");
    return *m_renderer;
}

const render::Renderer& Application::renderer() const noexcept
{
    DEVEX_ASSERT_MSG(m_renderer != nullptr, "rendering is disabled or unavailable outside run()");
    return *m_renderer;
}

double Application::interpolationAlpha() const noexcept
{
    return m_interpolationAlpha;
}

physics::PhysicsWorld* Application::physics() noexcept
{
    return m_physics;
}

physics2d::Physics2DWorld* Application::physics2d() noexcept
{
    return m_physics2d;
}

navigation::NavigationWorld* Application::navigation() noexcept
{
    return m_navigation;
}

audio::AudioWorld* Application::audio() noexcept
{
    return m_audio;
}

net::Multiplayer* Application::multiplayer() noexcept
{
    return m_multiplayer;
}

animation::AnimationWorld* Application::animation() noexcept
{
    return m_animation;
}

animation::TweenWorld* Application::tweens() noexcept
{
    return m_tweens;
}

particles::ParticleWorld* Application::particles() noexcept
{
    return m_particles;
}

ui::UiWorld* Application::ui() noexcept
{
    return m_ui;
}

InputActions* Application::inputActions() noexcept
{
    return m_actions;
}

SaveGames* Application::saves() noexcept
{
    return m_saves;
}

PlayerSettings* Application::playerSettings() noexcept
{
    return m_settings;
}

asset::Localization& Application::localization() noexcept
{
    return *m_localization;
}

bool Application::isEditor() const noexcept
{
    return m_editor;
}

bool Application::isPlaying() const noexcept
{
    return m_playing;
}

void Application::setTimeScale(float scale) noexcept
{
    m_timeScale = std::max(scale, 0.0f);
}

float Application::framesPerSecond() const noexcept
{
    return m_framesPerSecond;
}

float Application::timeScale() const noexcept
{
    return m_timeScale;
}

void Application::requestQuit() noexcept
{
    if (m_editor)
    {
        m_stopRequested = true;
        return;
    }
    m_quitRequested = true;
}

void configureLogging(std::string_view commandLine)
{
    for (const auto& [settings, from] : {std::pair{platform::environmentVariable("DEVEX_LOG"), "DEVEX_LOG"},
                                         std::pair{std::string(commandLine), "--log-level"}})
    {
        if (settings.empty())
        {
            continue;
        }
        if (const std::optional<std::string> mistake = core::configureLog(settings))
        {
            DEVEX_LOG_WARNING("{} is not read: {}", from, *mistake);
        }
    }
}

namespace {

// The browser of a phone mixes the sound between frames that may run late: about 85 ms at a time rather than 33, so that
// it does not crackle. Elsewhere the system chooses.
[[nodiscard]] std::uint32_t audioPeriodFrames() noexcept
{
#if defined(__EMSCRIPTEN__)
    return platform::isMobile() ? 4096U : 0U;
#else
    return 0;
#endif
}

// What a run creates and keeps until it ends, in the order it creates it, which is the reverse of the order it goes in:
// on the heap, since in a browser it outlives the call that starts it.
struct Session
{
    std::optional<platform::Platform> platform;
    std::unique_ptr<asset::PackageReader> package;
    ApplicationConfig effective;
    std::optional<platform::Window> window;
    // Destroyed late: running imports finish before the process exits.
    std::optional<core::JobSystem> jobs;
    std::unique_ptr<asset::AssetDatabase> database;
    std::optional<render::Renderer> renderer;
    // Sounds that play stop before the mixer goes: the runner, which owns them, goes first.
    std::unique_ptr<audio::AudioEngine> audioEngine;
    std::optional<AssetManager> assets;
    // Goes before the renderer and the platform it is connected to.
    std::unique_ptr<tools::ToolsOverlay> tools;
    scene::Scene scene;
    std::optional<detail::ApplicationRunner> runner;
};

// Creates what the application runs with, up to its runner: the exit code when something cannot be created.
[[nodiscard]] std::optional<int> prepare(Session& session, Application& application, const ApplicationConfig& config)
{
    DEVEX_LOG_INFO("Devex Engine {}", core::version());
    if (config.editor && !config.enableRendering)
    {
        DEVEX_LOG_FATAL("The editor needs rendering");
        return EXIT_FAILURE;
    }

    core::Result<platform::Platform> createdPlatform = platform::Platform::create();
    if (!createdPlatform)
    {
        DEVEX_LOG_FATAL("Cannot initialize the platform: {}", createdPlatform.error());
        return EXIT_FAILURE;
    }
    session.platform.emplace(std::move(*createdPlatform));
    platform::Platform* const platform = &*session.platform;

    // An exported game comes with its package, whose settings open the window.
    std::unique_ptr<asset::PackageReader>& package = session.package;
    std::optional<asset::Project> launchSettings;
    if (!config.package.empty())
    {
#if defined(__ANDROID__)
        // On Android, the package stays inside the APK, mapped where it is stored.
        const std::filesystem::path& packagePath = config.package;
        core::Result<std::unique_ptr<asset::PackageReader>> opened =
            config.package.is_absolute()
                ? asset::PackageReader::open(config.package)
                : platform::mapAndroidAsset(config.package).and_then([&](core::MappedFile mapped) {
                      return asset::PackageReader::open(std::move(mapped), config.package);
                  });
#else
        const std::filesystem::path packagePath =
            config.package.is_absolute() ? config.package : platform->baseDirectory() / config.package;
        core::Result<std::unique_ptr<asset::PackageReader>> opened = asset::PackageReader::open(packagePath);
#endif
        if (!opened)
        {
            DEVEX_LOG_FATAL("Cannot open the game: {}", opened.error());
            return EXIT_FAILURE;
        }
        package = std::move(*opened);
        // The settings as this platform sees them: those the project gives another value here.
        package->applySettingOverrides(asset::runningFeatures(platform::isMobile()));
        launchSettings = package->project();
        DEVEX_LOG_INFO("Game {}: {} assets", launchSettings->name, package->assetCount());

        // On Linux, the dock takes the name and the icon of the window from the entry of the game
        // among the applications, with the icon the export put beside the package.
        if (launchSettings->window.desktopEntry)
        {
            std::filesystem::path icon = packagePath;
            icon.replace_extension(".png");
            std::error_code error;
            const platform::DesktopEntry entry{
                .name = launchSettings->name,
                .icon = std::filesystem::exists(icon, error) ? icon : std::filesystem::path(),
                .categories = "Game;",
            };
            if (const core::Result<void> registered = platform::registerDesktopEntry(entry); !registered)
            {
                DEVEX_LOG_WARNING("The game is not listed among the applications of the desktop: {}", registered.error());
            }
        }
    }
    else if (!config.project.empty())
    {
        if (core::Result<asset::Project> project = asset::loadProject(config.project))
        {
            launchSettings = std::move(*project);
        }
    }
    ApplicationConfig& effective = session.effective;
    effective = config;
    bool fullscreen = false;
    bool exclusiveFullscreen = false;
    bool borderless = false;
    bool alwaysOnTop = false;
    if (config.useProjectWindowSettings && launchSettings)
    {
        const asset::WindowSettings& settings = launchSettings->window;
        platform::setTouchEmulation(settings.emulateMouseFromTouch, settings.emulateTouchFromMouse);
        effective.title = launchSettings->name;
        // The size the window opens at: that of the viewport, unless the project gives the window one of its own.
        effective.width = settings.widthOverride > 0 ? settings.widthOverride : settings.width;
        effective.height = settings.heightOverride > 0 ? settings.heightOverride : settings.height;
        effective.maxFrameRate = settings.maxFrameRate;
        alwaysOnTop = settings.alwaysOnTop;
        effective.fixedUpdateRate = std::max(launchSettings->physics.ticksPerSecond, 1u);
        effective.maxFixedStepsPerFrame = std::max(launchSettings->physics.maxStepsPerFrame, 1u);
        fullscreen = settings.fullscreen;
        exclusiveFullscreen = settings.exclusiveFullscreen;
        borderless = settings.borderless;
        effective.resizable = settings.resizable;
        const auto presentModeOf = [](asset::VSyncMode mode) {
            switch (mode)
            {
            case asset::VSyncMode::Enabled:
                return render::PresentMode::Fifo;
            case asset::VSyncMode::Adaptive:
                return render::PresentMode::FifoRelaxed;
            case asset::VSyncMode::Mailbox:
                return render::PresentMode::Mailbox;
            case asset::VSyncMode::Disabled:
                break;
            }
            return render::PresentMode::Immediate;
        };
        std::optional<bool> playerVsync;
        // What the player chose last time comes before what the project says.
        const core::Result<std::filesystem::path> user =
            config.userDirectory.empty() ? platform::userDataLocation("", launchSettings->name)
                                         : core::Result<std::filesystem::path>(config.userDirectory);
        std::error_code error;
        if (user && std::filesystem::exists(*user / "settings.dvx", error))
        {
            if (const core::Result<std::string> text = core::readTextFile(*user / "settings.dvx"))
            {
                PlayerSettings chosen;
                chosen.read(*text);
                fullscreen = chosen.fullscreen().value_or(fullscreen);
                exclusiveFullscreen = exclusiveFullscreen && !chosen.windowMode();
                playerVsync = chosen.vsync();
                effective.maxFrameRate = chosen.maxFrameRate().value_or(effective.maxFrameRate);
                if (const std::optional<math::Extent2D> size = chosen.windowSize())
                {
                    effective.width = size->width;
                    effective.height = size->height;
                }
            }
        }
        // What the player chose is on or off; what the project says may be more.
        effective.presentMode = playerVsync ? (*playerVsync ? render::PresentMode::Fifo : render::PresentMode::Immediate) : presentModeOf(settings.vsyncMode);
    }

#if defined(__ANDROID__)
    // A phone has no windows: the game takes the whole screen, the bars of the system hidden until a swipe from an edge
    // shows them a moment, as the immersive mode Godot exports with by default.
    fullscreen = true;
#endif

    // One of the games Play starts together: its part of the screen, in a window that says which it is.
    std::optional<detail::PlayInstance> instance;
    if (!config.editorSession.empty())
    {
        if (const core::Result<detail::PlaySession> play = detail::readPlaySession(config.editorSession); play && play->instance.count > 1)
        {
            instance = play->instance;
            effective.title = std::format("{} (player {})", effective.title, instance->index);
            fullscreen = false;
        }
    }
    // What someone can do about a machine that cannot draw: most often, its driver is older than the engine.
    constexpr std::string_view graphicsAdvice =
        ". Devex needs a graphics driver with Vulkan 1.3, or OpenGL 3.3 for a game: updating it may solve this";
    // The API is chosen before the window, which a phone makes for Vulkan or for OpenGL ES: a game without Vulkan 1.3 draws
    // with OpenGL; the editor, whose tools need Vulkan, does not.
    const render::RenderApi api =
        effective.enableRendering ? render::Renderer::chooseApi(*platform, !config.editor) : render::RenderApi::Automatic;
    core::Result<platform::Window> createdWindow = platform->createWindow({
        .title = effective.title,
        .width = effective.width,
        .height = effective.height,
        .resizable = effective.resizable,
        .vulkan = effective.enableRendering && api == render::RenderApi::Vulkan,
        .openGl = effective.enableRendering && api == render::RenderApi::OpenGl,
        .fullscreen = fullscreen,
        .borderless = borderless,
        .alwaysOnTop = alwaysOnTop,
    });
    if (!createdWindow)
    {
        DEVEX_LOG_FATAL("Cannot create the main window: {}{}", createdWindow.error(),
                        effective.enableRendering ? graphicsAdvice : std::string_view{});
        return EXIT_FAILURE;
    }
    session.window.emplace(std::move(*createdWindow));
    platform::Window* const window = &*session.window;
    // A game may let the screen saver and the sleep of a phone come; the editor keeps the screen on.
    platform::keepScreenOn(!config.useProjectWindowSettings || !launchSettings || launchSettings->window.keepScreenOn);
    if (exclusiveFullscreen)
    {
        window->setMode(platform::WindowMode::Fullscreen);
    }
    if (instance && instance->area)
    {
        window->fitInto(*instance->area);
    }

    const math::Extent2D pixelSize = window->pixelSize();
    DEVEX_LOG_DEBUG("Main window {}x{} ({}x{} pixels), fixed update at {} Hz", effective.width,
                    effective.height, pixelSize.width, pixelSize.height, config.fixedUpdateRate);

    session.jobs.emplace(config.workerThreads);
    core::JobSystem& jobs = *session.jobs;

    std::unique_ptr<asset::AssetDatabase>& database = session.database;
    if (!config.project.empty())
    {
        if (config.editor)
        {
            detail::prepareProjectForEditing(config.project);
        }
        core::Result<std::unique_ptr<asset::AssetDatabase>> opened =
            detail::openProject(config.project, jobs, config.watchAssets, "the command line");
        if (!opened)
        {
            DEVEX_LOG_FATAL("Cannot open the project: {}", opened.error());
            return EXIT_FAILURE;
        }
        database = std::move(*opened);
    }
    if (config.useProjectWindowSettings)
    {
        detail::applyWindowIcon(*window, database.get(), package.get());
    }

    std::optional<render::Renderer>& renderer = session.renderer;
    if (config.enableRendering)
    {
        core::Result<render::Renderer> created = render::Renderer::create(*platform, *window, {
            .applicationName = effective.title,
            .presentMode = effective.presentMode,
            .preferredGpu = config.preferredGpu,
            .api = api,
        });
        if (!created)
        {
            DEVEX_LOG_FATAL("Cannot initialize rendering: {}{}", created.error(), graphicsAdvice);
            return EXIT_FAILURE;
        }
        renderer.emplace(std::move(*created));
    }

    std::unique_ptr<audio::AudioEngine>& audioEngine = session.audioEngine;
    if (config.enableAudio)
    {
        core::Result<std::unique_ptr<audio::AudioEngine>> created =
            audio::AudioEngine::create({.device = config.audioOutput, .periodFrames = audioPeriodFrames()});
        if (created)
        {
            audioEngine = std::move(*created);
        }
        else
        {
            DEVEX_LOG_ERROR("The game runs without sound: {}", created.error());
        }
    }

    // Meshes and textures load on the workers of the job system.
    session.assets.emplace(renderer ? &*renderer : nullptr,
                           database != nullptr ? static_cast<asset::AssetSource*>(database.get()) : package.get(), &jobs);
    AssetManager& assets = *session.assets;
    if (renderer)
    {
        if (core::Result<void> builtins = detail::registerBuiltinMeshes(*renderer, assets);
            !builtins)
        {
            DEVEX_LOG_FATAL("Cannot upload the built-in meshes: {}", builtins.error());
            return EXIT_FAILURE;
        }
    }

    std::unique_ptr<tools::ToolsOverlay>& tools = session.tools;
    if ((config.enableTools || config.editor) && renderer)
    {
        const tools::ToolsMode mode = config.editor ? tools::ToolsMode::Editor : tools::ToolsMode::Overlay;
        core::Result<std::unique_ptr<tools::ToolsOverlay>> overlay =
            tools::ToolsOverlay::create(*platform, *window, *renderer, mode);
        if (overlay)
        {
            tools = std::move(*overlay);
            tools->setAssetDatabase(database.get());
            tools->setAudio(audioEngine.get(),
                            [&assets](asset::AssetId clip) { return assets.audioClip(clip); });
            tools->setAnimationClips([&assets](asset::AssetId clip) { return assets.animationClip(clip); });
            tools->setThemes([&assets](asset::AssetId theme) { return assets.theme(theme); });
            tools->setSpriteSources([&assets](asset::AssetId texture) { return assets.texture(texture); },
                                    [&assets](asset::AssetId texture) { return assets.textureSize(texture); },
                                    [&assets](asset::AssetId sprite) { return assets.sprite(sprite); },
                                    [&assets](asset::AssetId tileset) { return assets.tileset(tileset); });
            tools->setTerrains({
                .maps =
                    [&assets](asset::AssetId terrain) {
                        AssetManager::LoadedTerrain* const loaded = assets.terrain(terrain);
                        return loaded != nullptr ? &loaded->maps : nullptr;
                    },
                .changed = [&assets](asset::AssetId terrain, const asset::TerrainRegion& region) { assets.terrainChanged(terrain, region); },
                .edited =
                    [&assets](asset::AssetId terrain) {
                        const AssetManager::LoadedTerrain* const loaded = assets.terrain(terrain);
                        return loaded != nullptr && loaded->edited;
                    },
                .saved = [&assets](asset::AssetId terrain) { assets.terrainSaved(terrain); },
            });
            tools->setNavigationSources([&assets](asset::AssetId mesh) { return assets.meshData(mesh); },
                                        [&assets](asset::AssetId navMesh) { return assets.navMesh(navMesh); });
            tools->setBlendShapes([&assets](asset::AssetId mesh) {
                std::vector<std::pair<std::string, float>> shapes;
                const LoadedMesh* const loaded = mesh.isValid() ? assets.mesh(mesh) : nullptr;
                for (std::size_t index = 0; loaded != nullptr && index < loaded->blendShapes.size(); ++index)
                {
                    shapes.emplace_back(loaded->blendShapes[index], loaded->blendShapeWeights[index]);
                }
                return shapes;
            });
            tools->setMemoryReport([&assets] { return assets.memoryReport(); });
            tools->setPendingLoads([&assets] { return assets.pendingLoads(); });
            const std::filesystem::path engineConfig = (platform->baseDirectory() / ".." / "cmake").lexically_normal();
            tools->setProjectCodeStatusProvider([engineConfig](const asset::Project& project) {
                const auto status = detail::GameCodeBuilder::buildStatus(project, engineConfig);
                return tools::ProjectCodeStatus{.needsUpdate = status.needsBuild, .message = status.message};
            });
            if (!config.editor)
            {
                DEVEX_LOG_INFO("Press F1 to show the tools");
            }
        }
        else if (config.editor)
        {
            DEVEX_LOG_FATAL("Cannot start the editor: {}", overlay.error());
            return EXIT_FAILURE;
        }
        else
        {
            DEVEX_LOG_WARNING("Tools are unavailable: {}", overlay.error());
        }
    }

    session.runner.emplace(application, effective,
                           detail::EngineServices{
                               .platform = *platform,
                               .window = *window,
                               .renderer = renderer ? &*renderer : nullptr,
                               .scene = session.scene,
                               .assets = assets,
                               .jobs = jobs,
                               .tools = tools.get(),
                               .audio = audioEngine.get(),
                               .database = database,
                               .package = package,
                           });
    return std::nullopt;
}

#if defined(__EMSCRIPTEN__)
// One frame of the game, called by the browser at each refresh of the page; the last ends the session.
void browserFrame(void* argument)
{
    auto* const session = static_cast<Session*>(argument);
    if (!session->runner->frame())
    {
        emscripten_cancel_main_loop();
        const int code = session->runner->finish();
        delete session;
        DEVEX_LOG_INFO("The game ended with code {}", code);
        // What it kept last goes to IndexedDB, and the page says that the game is over.
        platform::persistUserFiles();
        devexGameEnded(code);
    }
}
#endif

} // namespace

int run(Application& application, const ApplicationConfig& config)
{
#if defined(__EMSCRIPTEN__)
    // The game plays one frame at each refresh of the page, once it has what it draws with. The application must live as long as the page. Without rendering, it runs at once.
    if (!config.enableRendering)
    {
        const auto session = std::make_unique<Session>();
        if (const std::optional<int> failed = prepare(*session, application, config))
        {
            return *failed;
        }
        return session->runner->execute();
    }
    const auto start = [&application, config]() {
        auto session = std::make_unique<Session>();
        if (prepare(*session, application, config))
        {
            return;
        }
        // What the player keeps, which the browser holds in IndexedDB, is there before the game reads it.
        std::filesystem::path user = config.userDirectory;
        if (user.empty() && session->package)
        {
            user = platform::userDataLocation("", session->package->project().name).value_or(std::filesystem::path{});
        }
        platform::restoreUserFiles(user, [started = session.release()] {
            if (started->runner->start())
            {
                delete started;
                return;
            }
            emscripten_set_main_loop_arg(&browserFrame, started, 0, false);
        });
    };
    // WebGPU gives its GPU once the page has its hand back; a browser that gives none draws with WebGL2.
    render::requestBrowserDevice([start](core::Result<void> ready) {
        if (!ready)
        {
            DEVEX_LOG_INFO("Drawing with WebGL2: {}", ready.error());
        }
        start();
    });
    return EXIT_SUCCESS;
#else
    const auto session = std::make_unique<Session>();
    if (const std::optional<int> failed = prepare(*session, application, config))
    {
        return *failed;
    }
    return session->runner->execute();
#endif
}

int runShowingFatalError(std::string_view title, const std::filesystem::path& logFile, const std::function<int()>& runApplication)
{
    std::string fatal;
    const core::LogSinkId sink = core::addLogSink([&fatal](const core::LogRecord& record) {
        if (record.level == core::LogLevel::Fatal && fatal.empty())
        {
            fatal = record.message;
        }
    });
    const int result = runApplication();
    core::removeLogSink(sink);
    if (result != 0 && !fatal.empty() && (platform::isWindowedApplication() || platform::terminalClosesWithProgram()))
    {
        if (!logFile.empty())
        {
            // Written the way the file manager writes it, for the user to find it.
            std::filesystem::path shown = logFile;
            const std::u8string native = shown.make_preferred().u8string();
            fatal += "\n\nLog: " + std::string(native.begin(), native.end());
        }
        platform::showErrorMessage(title, fatal);
    }
    return result;
}

} // namespace devex::runtime
