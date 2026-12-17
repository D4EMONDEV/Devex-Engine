#pragma once

#include "GraphEditor.hpp"
#include "LanguageServer.hpp"

#include <devex/core/Export.hpp>

#include "../runtime/RemoteInspection.hpp"
#include "AnimationEditing.hpp"
#include "CodeArea.hpp"
#include "EditorCamera.hpp"
#include "EditorDock.hpp"
#include "EditorHosts.hpp"
#include "EditorInput.hpp"
#include "EditorView.hpp"
#include "Gizmo.hpp"
#include "Icons.hpp"
#include "ProjectList.hpp"
#include "SceneTabs.hpp"
#include "ScriptSettings.hpp"
#include "Shortcuts.hpp"
#include "SpriteSheetEditing.hpp"
#include "Selection.hpp"
#include "TextDocument.hpp"
#include "Theme.hpp"
#include "ViewportSettings.hpp"

#include <devex/asset/AnimatorData.hpp>
#include <devex/asset/AssetId.hpp>
#include <devex/asset/MeshData.hpp>
#include <devex/asset/NavMeshData.hpp>
#include <devex/tools/WebServer.hpp>
#include <devex/asset/AssetMemory.hpp>
#include <devex/asset/AssetType.hpp>
#include <devex/asset/AudioClipData.hpp>
#include <devex/asset/CurveData.hpp>
#include <devex/asset/ShaderData.hpp>
#include <devex/asset/ShaderGraphData.hpp>
#include <devex/asset/SpriteData.hpp>
#include <devex/asset/TilesetData.hpp>
#include <devex/asset/Project.hpp>
#include <devex/asset/import/AssetDatabase.hpp>
#include <devex/core/Time.hpp>
#include <devex/core/Uuid.hpp>
#include <devex/math/Math.hpp>
#include <devex/navigation/NavMeshBuilder.hpp>
#include <devex/platform/Platform.hpp>
#include <devex/render/Renderer.hpp>
#include <devex/scene/Scene.hpp>
#include <devex/scene/UiComponents.hpp>
#include <devex/serialization/Text.hpp>
#include <devex/tools/CommandHistory.hpp>
#include <devex/tools/LogBuffer.hpp>
#include <devex/tools/ToolsOverlay.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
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

namespace devex::scene {
struct NavMeshSurface;
} // namespace devex::scene

namespace devex::audio {
class AudioEngine;
class Clip;
} // namespace devex::audio

namespace devex::tools::detail {

class NativeFormWindow;

// What the center shows while the game plays.
enum class PlayLayout : std::uint8_t
{
    // The scene through the editor camera beside the game.
    Split,
    Scene,
    Game,
};

// The shape of the image of the game: the room of its view, the window of the project, or a ratio.
enum class GameAspect : std::uint8_t
{
    Free,
    Project,
    Wide,
    Wider,
    Standard,
};

// The view the game is drawn into while it plays, beside the scene (render::RenderView::id).
inline constexpr std::uint32_t gameViewId = 1;
// The six views a reflection probe is captured through, one per face of its cube.
inline constexpr std::uint32_t probeViewBase = 16;
// The views the probes of irradiance volumes are captured through, six for each probe of a frame.
inline constexpr std::uint32_t volumeViewBase = 32;
inline constexpr std::uint32_t volumeProbesPerFrame = 3;
// The width of the faces of the probes of a volume: their light is kept as smooth harmonics.
inline constexpr std::uint32_t volumeFaceSize = 16;

// The irradiance volumes of a scene being baked: every probe of every volume captured through six
// radiance views, a few a frame, then turned into harmonics; once all are, the light bounces again
// with the volumes of that pass in the scene, as many times as the volumes ask.
struct DEVEX_API VolumeBake
{
    struct Volume
    {
        core::Uuid entity;
        std::string name;
        asset::AssetId previous;
        math::Mat4 transform{1.0f};
        math::Vec3 size{1.0f};
        float blendDistance = 0.5f;
        std::array<std::uint32_t, 3> counts{2, 2, 2};
        std::vector<float> coefficients;
    };
    // A probe whose six faces were asked for.
    struct Cube
    {
        std::size_t volume = 0;
        std::size_t probe = 0;
        std::array<std::uint64_t, 6> requests{};
        std::array<std::vector<float>, 6> faces;
    };
    std::vector<Volume> volumes;
    // Every probe of every volume, by volume and index.
    std::vector<std::pair<std::size_t, std::size_t>> probes;
    std::size_t next = 0;
    std::size_t received = 0;
    std::vector<Cube> cubes;
    std::int32_t bounce = 1;
    std::int32_t bounces = 1;
    // The light of the previous bounce, which the faces of this one see.
    std::vector<render::IrradianceVolumeHandle> previous;
    float ev100 = 12.0f;
    std::chrono::steady_clock::time_point started;
    std::uint32_t waited = 0;
};

// The reflection probes being baked one after the other, each through six radiance views drawn until
// the renderer answers with their light; the files are written at once, and the probes pointed at them
// together once they are imported, as one undoable step.
struct DEVEX_API ProbeBake
{
    struct Probe
    {
        core::Uuid entity;
        std::string name;
        asset::AssetId previous;
        std::uint32_t size = 256;
    };
    std::vector<Probe> probes;
    // The probe being captured, its position in the world, and the requests of its faces.
    std::size_t current = 0;
    math::Vec3 position{0.0f};
    std::array<std::uint64_t, 6> requests{};
    std::array<std::vector<float>, 6> faces;
    bool sent = false;
    // The exposure the faces are drawn at, which keeps their light within half floats.
    float ev100 = 12.0f;
    // The files written so far, by probe.
    std::vector<std::filesystem::path> files;
    std::chrono::steady_clock::time_point started;
    // Frames since the faces were asked for, to give up on a renderer that does not answer.
    std::uint32_t waited = 0;
};

class EditorUiKit;
struct ProjectManagerUi;
struct CreateProjectUi;
struct ReleaseCheck;
struct FileSystemUi;
struct OutputUi;
struct CreationDialogUi;
struct SceneTreeUi;
struct RemoteSceneUi;
struct InspectorUi;
struct EditorSettingsUi;
struct ProjectSettingsUi;
struct ExportUi;
struct DebuggingUi;
struct EditorDialogsUi;
struct StatisticsUi;
struct ProfilerUi;
struct AnimationUi;
struct AnimationPlayerUi;
struct ScriptUi;
struct ViewportOverlayUi;
struct EditorDockUi;
struct ModalLayerUi;

// What the editor draws over the image of the viewport this frame, in points of the window; the
// overlay of the viewport draws it.
struct DEVEX_API ViewportMarks
{
    // The rectangle a drag selects in.
    std::optional<std::pair<math::Vec2, math::Vec2>> selecting;
    // What the game shows, when no camera draws its own box.
    std::optional<std::pair<math::Vec2, math::Vec2>> gameFrame;
    // The element of an interface that is selected, its handles and its anchors.
    std::optional<std::pair<math::Vec2, math::Vec2>> element;
    std::vector<math::Vec2> handles;
    std::vector<math::Vec2> anchors;
    float handleRadius = 5.0f;
    // A word on what the screen shows, at its bottom.
    std::string hint;
    // The game runs: it is framed in the accent colour.
    bool playing = false;
};
struct AnimatorUi;
struct ShaderGraphUi;
struct SpritesUi;
struct TilesUi;
struct TranslationsUi;
struct MenuBarUi;
struct StatusBarUi;
struct ViewportHeaderUi;
struct EditorLayerUi;

// Window names are also their identifiers in the saved layout.
inline constexpr const char* hierarchyWindow = "Scene";
inline constexpr const char* inspectorWindow = "Inspector";
inline constexpr const char* statisticsWindow = "Statistics";
inline constexpr const char* consoleWindow = "Output";
inline constexpr const char* assetsWindow = "FileSystem";
inline constexpr const char* viewportWindow = "Viewport";
inline constexpr const char* settingsWindow = "Editor Settings";
inline constexpr const char* debuggingWindow = "C# Debugging";
inline constexpr const char* animationWindow = "Animation";
inline constexpr const char* translationsWindow = "Translations";
inline constexpr const char* animatorWindow = "Animator";
inline constexpr const char* shaderGraphWindow = "Shader Graph";
inline constexpr const char* spritesWindow = "Sprites";
inline constexpr const char* tilesWindow = "Tiles";
inline constexpr const char* textEditorWindow = "Text Editor";
inline constexpr const char* profilerWindow = "Profiler";

// Payload type of an entity dragged in the hierarchy: the 16 bytes of its UUID.
inline constexpr const char* entityPayload = "DEVEX_ENTITY";
// Payload type of an asset dragged from the assets panel.
inline constexpr const char* assetPayload = "DEVEX_ASSET";

struct DEVEX_API AssetPayload
{
    std::array<std::uint8_t, 16> uuid{};
    asset::AssetType type = asset::AssetType::Mesh;
};

// Recent frame times, for the statistics graph.
class DEVEX_API FrameTimes
{
public:
    void record(float milliseconds) noexcept;
    [[nodiscard]] float average() const noexcept;
    [[nodiscard]] float maximum() const noexcept;
    // Values in recording order starting at offset.
    [[nodiscard]] const float* values() const noexcept;
    [[nodiscard]] int count() const noexcept;
    [[nodiscard]] int offset() const noexcept;

private:
    std::array<float, 240> m_milliseconds{};
    std::size_t m_next = 0;
    std::size_t m_count = 0;
};

// The last values of a measure, one a frame, which the monitors of the Statistics panel draw.
class DEVEX_API MonitorHistory
{
public:
    void record(float value) noexcept;
    // Oldest first.
    void values(std::vector<float>& out) const;
    [[nodiscard]] float last() const noexcept;
    [[nodiscard]] float maximum() const noexcept;
    [[nodiscard]] std::size_t count() const noexcept;

private:
    std::array<float, 240> m_values{};
    std::size_t m_next = 0;
    std::size_t m_count = 0;
};

// The measures of the Statistics panel, recorded every frame whether it shows or not.
struct DEVEX_API Monitors
{
    // In milliseconds.
    MonitorHistory frameTime;
    MonitorHistory drawCalls;
    MonitorHistory culled;
    MonitorHistory gpuTested;
    MonitorHistory gpuFrustumCulled;
    MonitorHistory gpuOccluded;
    MonitorHistory gpuSkinnedPoses;
    MonitorHistory gpuSkinnedVertices;
    MonitorHistory gpuSkinningCulled;
    MonitorHistory gpuSkinningReused;
    MonitorHistory gpuSkinningMemory;
    MonitorHistory meshLods;
    MonitorHistory lodTrianglesSaved;
    MonitorHistory animationSampled;
    MonitorHistory animationHeld;
    // In megabytes: the memory of the GPU the engine takes, and what it sent to the GPU last frame.
    MonitorHistory gpuMemory;
    MonitorHistory uploads;
    MonitorHistory entities;
};

// What the Profiler panel keeps from one frame to the next.
struct DEVEX_API ProfilerView
{
    // The frame shown, by index: while recording, the newest one, taken again twice a second.
    std::uint64_t frame = 0;
    double frameTaken = -1.0;
    // The part of the frame the timeline shows, in nanoseconds from its start: all of it when the
    // end is not after the beginning.
    double visibleBegin = 0.0;
    double visibleEnd = 0.0;
    asset::MemoryReport memory;
    double memoryRead = -1.0;
};

// How a click or a rectangle changes the selection: Shift adds, Ctrl adds or removes.
enum class SelectMode : std::uint8_t
{
    Replace,
    Add,
    Toggle,
};

// What the GPU is asked about the pixels of the viewport: the entity under a click, those under a
// rectangle, or the one under a material being dragged.
struct DEVEX_API PickQuery
{
    enum class Purpose : std::uint8_t
    {
        Click,
        Rectangle,
        MaterialTarget,
    };

    Purpose purpose = Purpose::Click;
    // Viewport pixels; a click covers one.
    math::Vec2 min{0.0f};
    math::Vec2 max{0.0f};
    SelectMode mode = SelectMode::Replace;
    // Entities a rectangle found without the GPU: the icons of lights and cameras inside it.
    std::vector<core::Uuid> icons;
};

// An entity moved with the one under the gizmo, as it was when the drag started.
struct DEVEX_API GizmoFollower
{
    core::Uuid entity;
    scene::Transform local;
    math::Mat4 world{1.0f};
    math::Mat4 parentWorld{1.0f};
};

// What a click in the viewport does: select only, or also show a gizmo.
enum class EditorTool : std::uint8_t
{
    Select,
    Move,
    Rotate,
    Scale,
};

// An action that drops scenes or text files, waiting for a decision about their unsaved changes.
struct DEVEX_API PendingAction
{
    enum class Kind : std::uint8_t
    {
        // Closes scene tabs.
        CloseTab,
        CloseText,
        ReloadText,
        OpenProject,
        // Goes back to the project manager.
        CloseProject,
        Quit,
    };

    Kind kind = Kind::CloseTab;
    // The tabs to close.
    std::vector<std::uint64_t> tabs;
    // The project to open, or the text file to close/reload.
    std::filesystem::path path;
};

// Answers of native file dialogs, which arrive between frames. Dialogs hold it weakly, so that an
// answer arriving after the tools are gone is dropped.
// What the Create Entity and Add Component window was opened for.
struct DEVEX_API CreationRequest
{
    bool addComponent = false;
    // The entity the new one goes under, nil for a root.
    core::Uuid parent;
    // The entities a component is added to.
    std::vector<core::Uuid> targets;
};

struct DEVEX_API DialogAnswers
{
    std::optional<std::filesystem::path> importProject;
    std::optional<std::filesystem::path> scanFolder;
    std::optional<std::filesystem::path> newProjectLocation;
    std::optional<std::filesystem::path> openScene;
    std::optional<std::filesystem::path> openText;
    std::optional<std::filesystem::path> saveSceneAs;
    std::optional<std::filesystem::path> saveAsPrefab;
    std::optional<std::filesystem::path> exportFolder;
    std::optional<std::pair<std::size_t, std::filesystem::path>> scriptEditor;
    // A tool of Editor Settings > Export, by its row, and the folder chosen for it.
    std::optional<std::pair<std::size_t, std::filesystem::path>> exportTool;
    // The PO file to fill the open table of translations from, and the folder to write it for translators into.
    std::optional<std::filesystem::path> translationPo;
    std::optional<std::filesystem::path> translationPoFolder;
    std::optional<std::filesystem::path> installAddon;
    std::optional<std::filesystem::path> exportAddon;
};

// What the project manager shows of a project, read from its file.
struct DEVEX_API ProjectInfo
{
    std::string name;
    bool exists = false;
    ProjectCodeStatus code;
    // When the project file last changed, in seconds since 1970.
    std::int64_t modified = 0;
    // Which version of the engine last saved it, and how that stands against this one.
    std::string engineVersion;
    asset::ProjectAge age = asset::ProjectAge::Current;
};

// What a copy of unsaved work stands for.
enum class AutosaveKind : std::uint8_t
{
    Scene,
    Text,
    Terrain,
};

// A copy this session keeps. A scene belongs to its tab, as an unsaved scene has no file yet.
struct AutosaveEntry
{
    AutosaveKind kind = AutosaveKind::Scene;
    std::uint64_t tab = 0;
    std::filesystem::path original;
    std::filesystem::path file;
    // What it held when it was copied, to copy it only after it changes.
    std::uint64_t stamp = 0;
};

// A copy found on opening a project, which the last session did not get to remove.
struct AutosaveCopy
{
    AutosaveKind kind = AutosaveKind::Scene;
    std::filesystem::path copy;
    // Empty for a scene that never was saved.
    std::filesystem::path original;
};

struct AutosaveState
{
    std::chrono::steady_clock::time_point copied;
    std::chrono::steady_clock::time_point swept;
    std::uint64_t pass = 0;
    std::vector<AutosaveEntry> entries;
    // What to offer back, while the dialog waits for an answer.
    std::vector<AutosaveCopy> recoverable;
};

struct DEVEX_API ProjectManagerState
{
    std::string filter;
    ProjectSort sort = ProjectSort::LastOpened;
    std::filesystem::path selected;
    // Keyed by the UTF-8 path of the project file, refreshed when the list changes.
    std::unordered_map<std::string, ProjectInfo> projects;
    bool refresh = true;
    // The project a dialog asks about before it opens.
    std::filesystem::path pendingOpen;
    // To open as if it had been chosen in the list, once the list knows it.
    std::optional<std::filesystem::path> askOpen;

    bool openCreate = false;
    std::string createName = "New Game Project";
    std::string createParent;
    bool createFolder = true;
    asset::RenderingMethod createRenderer = asset::RenderingMethod::ForwardPlus;
    bool createGit = true;
    // Opens the project once it is made.
    bool editNow = true;
    bool openRename = false;
    std::string renameBuffer;
    bool openRemove = false;
};

// What the middle of the window shows. The panels around it stay where they are.
enum class MainScreen : std::uint8_t
{
    // The viewport facing the XY plane: 2D games and the interfaces of the scene.
    TwoD,
    // The viewport in perspective.
    ThreeD,
    Script,
};

[[nodiscard]] DEVEX_API std::string_view toString(MainScreen screen) noexcept;

// Whether the window is sized for the project manager or for the editor.
enum class WindowLayout : std::uint8_t
{
    Unset,
    ProjectManager,
    Editor,
};

// The curve the inspector edits: a copy of its file, saved when a change is over.
// The tileset the inspector edits: a copy of its file, saved when a change is over.
struct DEVEX_API TilesetEditor
{
    asset::AssetId asset;
    std::filesystem::path file;
    // When the file was read or written, to read it again once changed elsewhere.
    std::filesystem::file_time_type fileTime{};
    asset::TilesetData tileset;
    std::string error;
    // The tile the inspector shows, 0 for none.
    std::uint32_t selectedTile = 0;
    // The terrain painted on the tiles of the palette; noTerrain while clicks select tiles.
    std::int32_t paintSet = asset::noTerrain;
    std::int32_t paintTerrain = asset::noTerrain;
};

// What the graph of the Animator panel has selected, or the layer chosen in its list.
enum class AnimatorElement : std::uint8_t
{
    None,
    State,
    Transition,
    Entry,
    AnyState,
    Layer,
};

// A bone under the entity the Animator panel follows, for the masks of the layers.
struct DEVEX_API AnimatorBone
{
    std::string name;
    // How many bones above it, under the entity.
    std::int32_t depth = 0;
};

// The animator controller the Animator panel edits: a copy of its file, saved when a change is over,
// with its own undo history.
struct DEVEX_API AnimatorEditor
{
    asset::AssetId asset;
    std::filesystem::path file;
    // When the file was read or written, to read it again once changed elsewhere.
    std::filesystem::file_time_type fileTime{};
    asset::AnimatorData animator;
    // As the file holds it: what an undo step goes back to.
    asset::AnimatorData saved;
    GraphHistory<asset::AnimatorData> history;
    // Why the file could not be read, or why the last change is not saved.
    std::string error;
    AnimatorElement selected = AnimatorElement::None;
    // The state or the transition selected in the layer that shows, or the layer selected.
    std::int32_t index = -1;
    // The layer whose graph shows.
    std::size_t layer = 0;
    // The list at the left shows the layers rather than the parameters.
    bool showLayers = false;
    // The inspector shows the element selected, until another entity or asset is selected.
    bool inspecting = false;
    core::Uuid inspectedEntity;
    asset::AssetId inspectedAsset;
    // The graph: where its origin sits in the panel, in pixels, and how large it is drawn.
    math::Vec2 pan{280.0f, 120.0f};
    float zoom = 1.0f;
    // Fits the view to the graph at the next frame: when another controller opens, or asked.
    bool frame = true;
    // A transition being drawn from a state (-1: from Any State), to the state clicked next.
    std::optional<std::int32_t> connectingFrom;
    // A node being dragged, and whether it moved.
    AnimatorElement dragged = AnimatorElement::None;
    std::int32_t draggedIndex = -1;
    bool panning = false;
    // The entity whose Animator the panel follows, for its state while the game plays, and its bones,
    // which the masks of the layers are chosen on.
    core::Uuid entity;
    std::vector<AnimatorBone> skeleton;
    // The panel had the keyboard focus last frame: its undo takes Ctrl+Z.
    bool focused = false;
};

// The shader graph the Shader Graph panel edits: a copy of its file, saved when a change is over, with
// its own undo history, as the Animator panel keeps its controller.
struct DEVEX_API ShaderGraphEditor
{
    asset::AssetId asset;
    std::filesystem::path file;
    std::filesystem::file_time_type fileTime{};
    asset::ShaderGraphData graph;
    // As the file holds it: what an undo step goes back to.
    asset::ShaderGraphData saved;
    GraphHistory<asset::ShaderGraphData> history;
    // Why the file could not be read or saved.
    std::string error;
    // The errors and warnings of the last import, which name their nodes, and the import they come from.
    std::vector<asset::ShaderDiagnostic> diagnostics;
    std::int32_t importStatus = -2;
    // The function whose nodes show.
    asset::ShaderFunction function = asset::ShaderFunction::Fragment;
    // The node selected, 0 for none; the inspector shows it until another entity or asset is chosen.
    std::uint32_t selected = 0;
    bool inspecting = false;
    core::Uuid inspectedEntity;
    asset::AssetId inspectedAsset;
    // Where the origin of the graph sits in the panel, and how large it is drawn.
    math::Vec2 pan{120.0f, 120.0f};
    float zoom = 1.0f;
    bool frame = true;
    // A link being drawn from a port, an output or an input, to the port released on.
    std::uint32_t linkingNode = 0;
    std::uint32_t linkingPort = 0;
    bool linkingFromOutput = true;
    // A link taken off an input while it is drawn elsewhere: saved even when released on nothing.
    bool detached = false;
    // A node being dragged, and whether it moved.
    std::uint32_t dragged = 0;
    bool moved = false;
    bool panning = false;
    // The panel had the keyboard focus last frame: its undo takes Ctrl+Z.
    bool focused = false;
};

// How the viewport paints the cells of the selected tilemap.
enum class TileTool : std::uint8_t
{
    // The viewport selects and moves entities, as usual.
    None,
    Paint,
    // Paints the line dragged.
    Line,
    // Fills the rectangle dragged.
    Rectangle,
    // Fills the cells like the one clicked that touch it.
    Fill,
    Erase,
    // Takes the tile of the cell clicked, or the tiles of the rectangle dragged, then paints with them.
    Pick,
    // Selects the painted cells of the rectangle dragged, then moves, copies or deletes them.
    Select,
};

// What the Tiles panel shows, and what its tools paint with.
enum class TilePalette : std::uint8_t
{
    Tiles,
    Terrains,
    Stamps,
};

struct DEVEX_API TilePainter
{
    TileTool tool = TileTool::None;
    TilePalette palette = TilePalette::Tiles;
    // The tileset the brush and the terrain are of, and the cells of the tilemap painted last with it.
    asset::AssetId tileset;
    math::Vec2 cellSize{1.0f};
    // The tiles painted with, around the one under the mouse: one, or those of a stamp.
    asset::TileStamp brush;
    // Each cell takes one of them by chance, drawn again for each stroke.
    bool scatter = false;
    std::uint32_t seed = 1;
    // The terrain set and the terrain of the brush, and whether a stroke joins only the cells that follow each other, as a path.
    std::int32_t terrainSet = 0;
    std::int32_t terrain = 0;
    bool path = false;
    // While the mouse is held: the tilemap painted, its cells before, the cell the stroke started at and the one it reached.
    bool stroking = false;
    core::Uuid target;
    serialization::TextValue before;
    math::IVec2 startCell{0};
    math::IVec2 lastCell{0};
    // The cell under the mouse, shown in the viewport.
    std::optional<math::IVec2> hovered;
    // The cells selected in a tilemap, and those lifted from it while they are dragged elsewhere.
    core::Uuid selectedIn;
    std::vector<math::IVec2> selection;
    std::optional<asset::TileStamp> lifted;
    // What Copy took last.
    asset::TileStamp copied;
    // Whether the other layers of the map are shown faint while one is painted.
    bool dimOthers = true;
    // The view or the panel took the keys this frame: Copy and Delete are for the cells rather than for the entities.
    bool takesKeys = false;
    // The panel came by itself as a tilemap was selected, and goes the same way: the entity it answered, and the tab it stands over.
    bool cameByItself = false;
    core::Uuid shownFor;
    std::string frontBefore;
};

// How the viewport sculpts and paints the selected terrain.
enum class TerrainBrushTool : std::uint8_t
{
    // The viewport selects and moves entities, as usual.
    None,
    Raise,
    Lower,
    Smooth,
    Flatten,
    Noise,
    Paint,
    Hole,
    Grass,
};

enum class GridTool : std::uint8_t
{
    None,
    Paint,
    Erase,
};

// Painting a GridMap in the view: what the Inspector chose, the cell under the mouse, and what the cells were
// before the stroke, which is what one step of the history goes back to.
struct DEVEX_API GridEditor
{
    GridTool tool = GridTool::None;
    std::int32_t piece = 0;
    std::int32_t rotation = 0;
    std::int32_t floor = 0;
    std::optional<math::IVec3> hovered;
    bool stroking = false;
    // Where the stroke was at the last frame.
    std::optional<math::IVec3> lastCell;
    core::Uuid target;
    serialization::TextValue before;
};

enum class PathTool : std::uint8_t
{
    None,
    Move,
    Add,
    Remove,
};

enum class PathPart : std::uint8_t
{
    Point,
    HandleIn,
    HandleOut,
};

// Drawing a Path3D in the view: the tool the Inspector chose, the point in hand, and what the path was
// before the drag, which is what one step of the history goes back to.
struct DEVEX_API PathEditor
{
    PathTool tool = PathTool::None;
    std::optional<std::size_t> selected;
    PathPart part = PathPart::Point;
    bool dragging = false;
    core::Uuid target;
    serialization::TextValue points;
    serialization::TextValue handlesIn;
    serialization::TextValue handlesOut;
    serialization::TextValue closed;
};

enum class PointsTool : std::uint8_t
{
    None,
    Move,
    Add,
    Remove,
    // Takes them all away, then adds.
    Redraw,
};

// Drawing the points of a component of the 2D plane in the view: the tool the Inspector chose and for which component, the
// point in hand, and what the lists of the component were before the change.
struct DEVEX_API PointsEditor
{
    PointsTool tool = PointsTool::None;
    std::string component;
    std::optional<std::size_t> selected;
    bool dragging = false;
    core::Uuid target;
    std::vector<serialization::TextValue> before;
};

struct DEVEX_API TerrainPainter
{
    TerrainBrushTool tool = TerrainBrushTool::None;
    // The radius of the brush in meters, how much it does from 0 to 1, and how softly it fades to its
    // edge.
    float size = 6.0f;
    float strength = 0.5f;
    float softness = 0.6f;
    // The layer painted, and the height Flatten brings the ground to (Ctrl picks it).
    std::uint32_t layer = 0;
    float flattenHeight = 0.0f;
    // While the mouse is held: the terrain changed, its maps before the stroke, and what it changed.
    bool stroking = false;
    core::Uuid target;
    asset::AssetId data;
    std::optional<asset::TerrainMaps> before;
    asset::TerrainRegion changed;
    // Where the brush is on the ground, in the world.
    std::optional<math::Vec3> hovered;
    // Why the terrain cannot be sculpted, when it cannot.
    std::string message;
};

// The sprite frames the inspector edits: a copy of their file, saved when a change is over.
struct DEVEX_API SpriteFramesEditor
{
    asset::AssetId asset;
    std::filesystem::path file;
    // When the file was read or written, to read it again once changed elsewhere.
    std::filesystem::file_time_type fileTime{};
    asset::SpriteFramesData frames;
    // Those another file makes, as the tags of an Aseprite file do: they show, and are edited there.
    bool readOnly = false;
    std::uint64_t revision = 0;
    std::string error;
    int selectedAnimation = 0;
    // The frame shown while the preview is paused; -1 for none.
    int selectedFrame = -1;
    // The name of the selected animation while it is typed.
    std::string renaming;
    bool previewPlaying = true;
    float previewTime = 0.0f;
};

struct DEVEX_API CurveEditor
{
    asset::AssetId asset;
    std::filesystem::path file;
    // When the file was read or written, to read it again once changed elsewhere.
    std::filesystem::file_time_type fileTime{};
    asset::CurveData curve;
    std::string error;
    int selectedKey = -1;
    // The key being dragged, -1 for none; its point (0) or the handle of a slope (-1 in, 1 out).
    int draggedKey = -1;
    int draggedPart = 0;
    bool moved = false;
    // The values the graph shows, held while a key moves so that the graph does not follow it.
    float low = 0.0f;
    float high = 1.0f;
};

struct DEVEX_API ToolsState
{
    ToolsState(platform::Platform& platformLayer, platform::Window& mainWindow, render::Renderer& gpu,
               ToolsMode toolsMode) noexcept
        : platform(platformLayer)
        , window(mainWindow)
        , renderer(gpu)
        , mode(toolsMode)
    {
    }

    platform::Platform& platform;
    platform::Window& window;
    render::Renderer& renderer;
    ToolsMode mode;
    // Appearance.
    IconSet icons;
    // The fonts, icons and theme the panels made with the interface of the engine share, and the
    // project manager, the first of them.
    std::shared_ptr<EditorUiKit> uiKit;
    std::shared_ptr<ProjectManagerUi> projectManagerUi;
    std::shared_ptr<CreateProjectUi> createProjectUi;
    bool showCreateProject = false;
    std::shared_ptr<FileSystemUi> fileSystemUi;
    std::shared_ptr<OutputUi> outputUi;
    std::shared_ptr<CreationDialogUi> creationDialog;
    std::shared_ptr<SceneTreeUi> sceneTreeUi;
    std::shared_ptr<InspectorUi> inspectorUi;
    // The windows that float over the others, and the dialogs.
    std::shared_ptr<EditorSettingsUi> editorSettingsUi;
    std::shared_ptr<ProjectSettingsUi> projectSettingsUi;
    std::shared_ptr<ExportUi> exportUi;
    // The forms open in windows of the system, by their titles.
    std::map<std::string, std::shared_ptr<NativeFormWindow>> nativeWindows;
    // A window of the system could not open: the forms stay inside the editor.
    bool nativeFormsUnavailable = false;
    std::shared_ptr<DebuggingUi> debuggingUi;
    std::shared_ptr<EditorDialogsUi> dialogsUi;
    // The panels of measures.
    std::shared_ptr<StatisticsUi> statisticsUi;
    std::shared_ptr<ProfilerUi> profilerUi;
    std::shared_ptr<AnimationUi> animationUi;
    std::shared_ptr<AnimationPlayerUi> animationPlayerUi;
    std::shared_ptr<ScriptUi> scriptUi;
    std::shared_ptr<ViewportOverlayUi> viewportOverlayUi;
    ViewportMarks viewportMarks;
    std::shared_ptr<AnimatorUi> animatorUi;
    std::shared_ptr<ShaderGraphUi> shaderGraphUi;
    std::shared_ptr<TilesUi> tilesUi;
    std::shared_ptr<SpritesUi> spritesUi;
    std::shared_ptr<TranslationsUi> translationsUi;
    // The frame of the editor: its bars, the header of the view, and the layer of their menus.
    std::shared_ptr<MenuBarUi> menuBarUi;
    // A menu of the menu bar to open at its next update, by the place of its title.
    std::optional<std::size_t> menuRequest;
    std::shared_ptr<StatusBarUi> statusBarUi;
    std::shared_ptr<ViewportHeaderUi> viewportHeaderUi;
    std::shared_ptr<EditorLayerUi> editorLayerUi;
    // Opens the window at the next frame.
    std::optional<CreationRequest> creationRequest;
    ThemeSettings theme;
    ViewportSettings viewportSettings;
    bool viewportSettingsUnsaved = false;
    ScriptSettings scripts;
    bool scriptSettingsUnsaved = false;
    // The keys the user gave the actions of the editor, saved with the settings.
    ShortcutSettings shortcuts;
    // The layouts of the panels the user saved by name, for every project, as Godot's Editor > Editor Layout.
    std::vector<std::pair<std::string, DockLayout>> savedLayouts;
    // Whether a newer Devex is out: saved with the settings, asked once a day at most, at most once a start.
    UpdateSettings updates;
    TextFetcher fetchText;
    std::shared_ptr<ReleaseCheck> releaseCheck;
    bool releaseAnswered = false;
    // The theme changed and applies before the next frame.
    bool themeChanged = true;
    // The theme changed since the user's settings were last written.
    bool themeUnsaved = false;
    float appliedDisplayScale = 0.0f;

    bool visible = false;
    bool capturesKeyboard = false;
    bool capturesMouse = false;
    bool resetLayout = false;
    // The keyboard and the mouse this frame, as the platform saw them, and the seconds the tools
    // have run for.
    EditorInput input;
    double clock = 0.0;
    // The places of the screen the editor shows its images in, and where the strips of the frame and
    // the room between them stand this frame, in points.
    EditorHosts hosts;
    math::Vec2 menuBarMin{0.0f, 0.0f};
    math::Vec2 menuBarMax{0.0f, 0.0f};
    math::Vec2 statusBarMin{0.0f, 0.0f};
    math::Vec2 statusBarMax{0.0f, 0.0f};
    math::Vec2 workMin{0.0f, 0.0f};
    math::Vec2 workMax{0.0f, 0.0f};
    // Whether a field took what is typed at the last frame: the shortcuts without Ctrl leave it the
    // letters.
    bool typing = false;
    // Where the panels stand, where the dock put them this frame, and the panel the keyboard goes to
    // next; a change of the layout is saved once the mouse lets go.
    DockLayout dock;
    DockPlaces dockPlaces;
    std::shared_ptr<EditorDockUi> dockUi;
    std::string panelToFocus;
    bool dockChanged = false;
    // The modals open, the last one on top; those asked for since the last frame began; the one its
    // cross or Escape closed.
    std::vector<std::string> modals;
    std::vector<std::string> modalsAsked;
    std::string modalToClose;
    std::shared_ptr<ModalLayerUi> modalLayerUi;

    bool showHierarchy = true;
    bool showInspector = true;
    bool showStatistics = true;
    bool showConsole = true;
    bool showAssets = true;
    bool showViewport = true;
    bool showSettings = false;
    // The screen the middle of the window shows, chosen in the menu bar or by what the editor
    // opens: a scene shows the viewport in the screen it was left in, 2D or 3D, a file shows the
    // text editor.
    MainScreen mainScreen = MainScreen::ThreeD;
    // The screen was chosen this frame: its window takes the focus of the middle.
    bool mainScreenChanged = false;
    bool showTextEditor = false;
    bool focusTextEditor = false;
    bool selectTextTab = false;
    // Opening a document moves the others in memory: hold the path of a document across a frame,
    // never a pointer or a reference to it.
    std::vector<TextDocument> textDocuments;
    // The copies of what is not saved yet.
    AutosaveState autosave;
    bool openRecoverPopup = false;
    // What the editor keeps for the document it shows: cursor, search, completions.
    TextEditState textEdit;
    std::shared_ptr<ScriptLanguageServices> languageServices;
    // The errors and warnings of the last build of the game code, shown in the margin.
    std::vector<CodeDiagnostic> codeDiagnostics;
    // Those of the last import of each shader the text editor showed, by its file; forgotten when
    // a shader imports again.
    std::unordered_map<std::string, std::vector<CodeDiagnostic>> shaderDiagnostics;
    // The file the Script screen shows, among those that are open.
    std::filesystem::path activeText;
    std::string textOpenError;

    // Null when the application runs without a project.
    asset::AssetDatabase* database = nullptr;
    // The mixer clips are previewed on, and where clips come from; null without audio.
    audio::AudioEngine* audio = nullptr;
    std::function<std::shared_ptr<const audio::Clip>(asset::AssetId)> audioClips;
    // The asset of the FileSystem shown in the inspector (an audio clip or a model), invalid when an
    // entity or a code file is selected.
    asset::AssetId selectedAsset;
    // What the inspector shows of the selected clip, read again once the file is imported again.
    std::optional<asset::AudioClipData> selectedClipInfo;
    std::size_t selectedClipSize = 0;
    bool selectedClipStale = true;
    // The clip playing in the editor, whose playhead the inspector shows.
    asset::AssetId previewedClip;
    // The curve the inspector edits, as its file holds it.
    CurveEditor curveEditor;
    SpriteFramesEditor spriteFramesEditor;
    SpriteSheetEditor spriteSheetEditor;
    TilesetEditor tilesetEditor;
    AnimatorEditor animatorEditor;
    ShaderGraphEditor shaderGraphEditor;
    // Counts the imports of materials and shaders, for what the panels read from their artifacts.
    std::uint64_t materialRevision = 0;
    TilePainter tilePainter;
    TerrainPainter terrainPainter;
    PathEditor pathEditor;
    PointsEditor pointsEditor;
    GridEditor gridEditor;
    std::shared_ptr<TerrainAccess> terrains;
    // A file just created, selected once it is imported, as a res:// path.
    std::string assetToSelect;
    // A file the FileSystem shows at its next update, as a res:// path: revealInFileSystem.
    std::string assetToReveal;
    // Animations: where clips come from, and the animations of the game while it plays.
    std::function<std::shared_ptr<const animation::Clip>(asset::AssetId)> animationClips;
    // The themes of interfaces, for the inspector to show what a style sets.
    std::function<std::shared_ptr<const asset::ThemeData>(asset::AssetId)> themes;
    // Previews of textures and sprites: textures as the renderer holds them, their sizes, and where
    // sprites lie on them. Loading starts when they are asked for.
    std::function<render::TextureHandle(asset::AssetId)> textures;
    std::function<math::Extent2D(asset::AssetId)> textureSizes;
    std::function<std::shared_ptr<const asset::SpriteData>(asset::AssetId)> sprites;
    std::function<std::shared_ptr<const asset::TilesetData>(asset::AssetId)> tilesets;
    // Navigation: the meshes of mesh colliders, to bake, and baked navigation meshes, with the lines
    // of the one last drawn and what the last bake said.
    std::function<const asset::MeshData*(asset::AssetId)> meshes;
    // The blend shapes of a mesh that is loaded, with the weights its file gives them.
    std::function<std::vector<std::pair<std::string, float>>(asset::AssetId)> blendShapes;
    std::function<std::shared_ptr<const asset::NavMeshData>(asset::AssetId)> navMeshes;
    std::shared_ptr<const asset::NavMeshData> navMeshDrawn;
    navigation::NavMeshLines navMeshLines;
    std::string navMeshBakeStatus;
    bool navMeshBakeFailed = false;
    // The bake of the reflection probes under way, and what the last one said.
    std::optional<ProbeBake> probeBake;
    std::string probeBakeStatus;
    bool probeBakeFailed = false;
    // The same for the irradiance volumes.
    std::optional<VolumeBake> volumeBake;
    std::string volumeBakeStatus;
    bool volumeBakeFailed = false;
    // What the loaded assets take, for the Profiler panel.
    std::function<asset::MemoryReport()> memoryReport;
    // The meshes and textures loading in the background, for the status bar.
    std::function<std::size_t()> pendingLoads;
    animation::AnimationWorld* animationWorld = nullptr;
    navigation::NavigationWorld* navigationWorld = nullptr;
    // The particles of the scene shown, previewed in the editor; null without them.
    particles::ParticleWorld* particleWorld = nullptr;
    bool showAnimation = false;
    bool showAnimator = false;
    bool showShaderGraph = false;
    bool showSprites = false;
    bool showTiles = false;
    bool showTranslations = false;
    // The table of translations the Translations panel shows.
    asset::AssetId translationTable;
    // The languages of the tables of the project, read again at most once a second.
    std::vector<std::string> projectLanguages;
    double projectLanguagesTime = -1.0;
    // The profiler records while its panel is open.
    bool showProfiler = false;
    // The application measures frames for a report of its own, panel or not.
    bool profiling = false;
    // The Profiler panel comes to the front of its dock at its next frame, as when it is opened.
    bool focusProfiler = false;
    // The same for the panels of the clips and of the state machines.
    bool focusAnimation = false;
    bool focusAnimator = false;
    bool focusShaderGraph = false;
    bool focusTiles = false;
    bool focusSprites = false;
    bool focusTranslations = false;
    ProfilerView profiler;
    // What the Animation panel shows: the clip it last posed, and where its playhead stands.
    asset::AssetId previewedAnimation;
    float animationPreviewTime = 0.0f;
    bool animationPreviewPlaying = false;
    // What it edits of an AnimationPlayer.
    AnimationEditor animationEditor;
    std::string assetFilter;
    std::string hierarchyFilter;

    // The commands of the scene on screen: while playing, those of the played copy, with the
    // commands of the edited scene set aside until play stops.
    CommandHistory history;
    CommandHistory suspendedHistory;
    LogBuffer log;
    FrameTimes frameTimes;
    Monitors monitors;
    Selection selection;
    // Entities hidden in the viewport, with their descendants; the game still shows them. Kept per
    // scene tab and in the project's editor settings.
    std::unordered_set<core::Uuid> hiddenEntities;
    // The entity renamed in the scene tree, and the name being typed.
    core::Uuid renamedEntity;
    std::string renameBuffer;
    bool focusRename = false;
    // The entities in the order the scene tree last listed them, which Shift+click ranges follow,
    // and the entity a range starts from.
    std::vector<core::Uuid> hierarchyOrder;
    core::Uuid rangeAnchor;
    // A click on a row of a selection of several, applied on release unless the rows are dragged.
    core::Uuid pendingRowClick;
    bool hierarchyFocused = false;

    // The 2D screen: where it draws the interfaces this frame, and the drag of an element under way.
    std::optional<InterfaceFrame> interfaceFrame;
    core::Uuid interfaceDragEntity;
    scene::UiRect interfaceDragStart;
    std::uint8_t interfaceHandle = 0;

    // A structural change requested while walking the scene, applied once the panels are drawn.
    std::unique_ptr<Command> pendingCommand;
    // A prefab to open in a tab, which replaces the edited scene: done before the next frame's panels.
    std::optional<asset::AssetId> prefabToOpen;
    // The entity that Save as Prefab turns into a prefab once its file is chosen.
    core::Uuid prefabEntity;

    std::string consoleFilter;
    bool consoleShowDebug = true;
    bool consoleShowInfo = true;
    bool consoleShowWarnings = true;
    bool consoleShowErrors = true;
    bool consoleAutoScroll = true;

    // Editor.
    PlayState playState = PlayState::Editing;
    ExternalPlayStatus externalPlay;
    struct
    {
        RemoteInspectionView view;
        std::shared_ptr<RemoteSceneUi> ui;
        core::Uuid entity;
        std::uint32_t player = 0;
        bool open = false;
        bool switchRequested = false;

        [[nodiscard]] const RemoteSceneSnapshot* snapshot() const noexcept
        {
            return view.player == player ? view.snapshot.get() : nullptr;
        }

        [[nodiscard]] const RemoteSceneSnapshot* inspected() const noexcept
        {
            const auto* current = snapshot();
            return current && current->selection == entity && current->selectedName ? current
                                                                                    : nullptr;
        }
    } remoteScene;
    [[nodiscard]] bool inspectingRemoteScene() const noexcept
    {
        return visible && showHierarchy && externalPlay.running && remoteScene.open &&
               std::ranges::find(dockPlaces.front, hierarchyWindow) != dockPlaces.front.end();
    }
    std::vector<asset::AddonCommand> addonCommands;
    ToolsOverlay::AddonCommandExecutor addonCommandExecutor;
    [[nodiscard]] bool gameRunning() const noexcept
    {
        return playState != PlayState::Editing || externalPlay.running;
    }
    [[nodiscard]] bool gamePaused() const noexcept
    {
        return externalPlay.running ? externalPlay.paused : playState == PlayState::Paused;
    }
    EditorRequests requests;
    GameCodeStatus gameCode;
    std::function<ProjectCodeStatus(const asset::Project&)> projectCodeStatus;
    DebuggerStatus debugger;
    // The C# Debugging window, and whether Play waits for a debugger.
    bool showDebugging = false;
    bool waitForDebugger = false;
    std::shared_ptr<DialogAnswers> dialogAnswers = std::make_shared<DialogAnswers>();
    std::string windowTitle;
    WindowLayout windowLayout = WindowLayout::Unset;
    // The editor's settings of the user (theme, projects), empty when there is no user data directory.
    std::filesystem::path userSettingsFile;
    ProjectList projects;
    ProjectManagerState projectManager;
    bool openAboutPopup = false;
    // The report of the crash that stopped the game, which a dialog tells about.
    bool openGameCrashPopup = false;
    std::string gameCrash;

    // Code.
    // The file of the code folder shown in the inspector, empty when an entity is selected.
    std::filesystem::path selectedCode;
    // A component the editor asked for, added to this entity once its code is compiled and loaded.
    std::string pendingScript;
    core::Uuid pendingScriptEntity;
    bool openNewScriptPopup = false;
    std::string newScriptName = "NewComponent";
    bool newScriptCSharp = true;
    core::Uuid newScriptTarget;
    bool openCreateFilePopup = false;
    std::string newFileFolder = "res://assets";
    std::string newFileName;

    // The project changed since the last update: its scenes open.
    bool projectChanged = false;
    // The scenes of the project just opened wait for its code to be built, as Unity compiles the
    // scripts before it opens a scene: they open with the components of the game rather than keep
    // them as text until the code loads. A dialog tells how the build goes, and opens them at once
    // on request (openScenesNow).
    bool scenesWaitForCode = false;
    bool openScenesNow = false;
    bool openOpeningProjectPopup = false;
    // When the project opened, for the log of how long it took.
    std::chrono::steady_clock::time_point projectOpenedAt;
    // Scene tabs. The active tab's document is made of scenePath, the edited scene, history,
    // savedState, selection and camera.
    SceneTabs tabs;
    // The .dvxscene file of the edited scene, empty until it is saved.
    std::filesystem::path scenePath;
    std::uint64_t savedState = 0;
    std::optional<PendingAction> pendingAction;
    bool openUnsavedChangesPopup = false;
    // A res:// path captured when Delete was requested; acted on only after confirmation.
    std::string fileToDelete;
    bool openDeleteFilePopup = false;
    // A res:// path the Move To window asks a destination for.
    std::string fileToMove;
    bool openMoveFilePopup = false;
    // The pending action waits for play to stop.
    bool resumeActionAfterPlay = false;

    EditorCamera camera;
    Gizmo gizmo;
    EditorTool tool = EditorTool::Move;
    // Snapping without holding Ctrl, which then disables it.
    bool snap = false;
    // The interfaces of a 3D scene over its 3D screen, as the game will draw them.
    bool showInterfaces = true;
    // The kind of the edited scene on the previous frame: the screen follows it when it changes.
    std::optional<scene::SceneKind> shownSceneKind;
    // The document last drawn in the main viewport; a cut discards the previous scene's history.
    std::optional<std::uint64_t> renderedSceneTab;
    bool showProjectSettings = false;
    // Project Settings opens on its addons.
    bool openAddonSettings = false;
    // The key pressed since the previous frame, whatever window had the keyboard, and the one of
    // this frame: the input settings bind it by its place, which the letters typed do not tell.
    std::optional<platform::Key> notifiedKey;
    std::optional<platform::Key> pressedKey;
    // Export.
    bool showExport = false;
    std::vector<EngineBuildChoice> engineBuilds;
    std::vector<std::string> androidAbis;
    std::function<std::string()> androidProblem;
    std::string otherDesktopProblem;
    std::string webProblem;
    std::function<std::string(const asset::Project&)> webProjectProblem;
    // The server Run in Browser plays the last game exported for the web from.
    std::unique_ptr<WebServer> webServer;
    ExportStatus exportStatus;
    GizmoHandle hoveredHandle = GizmoHandle::None;
    // The view of the last rendered frame, which mouse interactions refer to.
    ViewportView view;
    math::Extent2D viewportPixels;
    // Position of the viewport image in points of the window, and pixels per point.
    math::Vec2 viewportOrigin{0.0f};
    float pixelsPerPoint = 1.0f;
    bool viewportHovered = false;
    bool viewportFocused = false;
    // Gives the viewport the keyboard on its next frame, as when play starts.
    bool focusViewport = false;
    // While the game plays, the center shows the scene through the editor camera beside the game,
    // or one of them alone. The scene keeps the viewport fields above; the game has these.
    PlayLayout playLayout = PlayLayout::Split;
    GameAspect gameAspect = GameAspect::Free;
    // The share of the width the scene takes beside the game, and whether the bar between them is
    // being dragged.
    float playSplit = 0.5f;
    bool draggingPlaySplit = false;
    // Which of the two was clicked last: it has the keyboard when the viewport has it.
    bool gameHasKeyboard = true;
    // The image of the game: its size in pixels, its top left corner in points of the window.
    math::Extent2D gamePixels;
    math::Vec2 gameOrigin{0.0f};
    bool gameHovered = false;
    bool gameFocused = false;
    bool flying = false;
    bool orbiting = false;
    bool panning = false;
    // The language the 2D screen previews the interfaces in; empty for their texts as written.
    std::string previewLanguage;
    // Something the editor shows moved on its own this frame, a preview playing for one: the next
    // frame follows at once rather than at the next event. Set by what moves, during an update.
    bool animating = false;
    // The frame follows a wait for events, which its time includes: the statistics leave it out.
    bool resting = false;
    std::optional<math::Vec2> clickStart;
    // A click that moved became a rectangle, drawn until the button is released.
    bool drawingRectangle = false;
    // Sent with the next frame, then awaited until the renderer answers.
    std::optional<PickQuery> pickQuery;
    PickQuery awaitedQuery;
    std::uint64_t nextPickId = 1;
    std::uint64_t awaitedPick = 0;
    // The other selected entities that the gizmo moves, rotates or scales.
    std::vector<GizmoFollower> gizmoFollowers;
    // The entity a material dragged over the viewport would go to, as the last pick found it.
    core::Uuid materialTarget;
};

DEVEX_API void drawHierarchyPanel(ToolsState& state, scene::Scene& scene);
DEVEX_API void drawInspectorPanel(ToolsState& state, scene::Scene& scene);
// Whether a text holds a part, ignoring the case; an empty part matches everything.
[[nodiscard]] DEVEX_API bool containsIgnoringCase(std::string_view text, std::string_view part);
// The icon of a code file, by its extension.
[[nodiscard]] DEVEX_API EntityIcon codeIcon(const std::filesystem::path& path);
DEVEX_API void openTextFile(ToolsState& state, const std::filesystem::path& path);
DEVEX_API void showOpenTextDialog(ToolsState& state);
DEVEX_API void drawTextEditorPanel(ToolsState& state, scene::Scene& scene);
[[nodiscard]] DEVEX_API bool textEditorFocused(const ToolsState& state);
DEVEX_API void renderTextEditor(ToolsState& state, render::RenderWorld& world);
[[nodiscard]] DEVEX_API TextDocument* findTextDocument(ToolsState& state, const std::filesystem::path& path);
[[nodiscard]] DEVEX_API std::vector<TextDocument*> affectedTextDocuments(ToolsState& state, const PendingAction& action);
[[nodiscard]] DEVEX_API bool saveTextFile(ToolsState& state, scene::Scene& scene, TextDocument& document);
DEVEX_API void discardPendingAction(ToolsState& state, scene::Scene& scene);
// The text of the open document: line numbers, colors, margin markers and the completion popup.
DEVEX_API void drawCodeArea(ToolsState& state, TextDocument& document);
DEVEX_API void drawFindBar(ToolsState& state, TextDocument& document);
DEVEX_API void drawGoToLinePopup(ToolsState& state, TextDocument& document);
// Adds the component asked for in New Script to its entity, once its code is compiled and loaded.
DEVEX_API void updatePendingScript(ToolsState& state, scene::Scene& scene);
// How to attach a debugger to the C# code, and whether Play waits for one.
DEVEX_API void drawDebuggingWindow(ToolsState& state);
DEVEX_API void renderDebuggingWindow(ToolsState& state, render::RenderWorld& world);
// Opens a file in the code editor of the system.
DEVEX_API void openInCodeEditor(ToolsState& state, const std::filesystem::path& file);
DEVEX_API void openInPreferredEditor(ToolsState& state, const std::filesystem::path& file);
// The device and the monitors of the measures of the frames, a curve each, as Godot's Monitors.
DEVEX_API void drawStatisticsPanel(ToolsState& state, const scene::Scene& scene);
// Records the measures of the monitors, once a frame.
DEVEX_API void recordMonitors(ToolsState& state, const scene::Scene& scene, core::Duration frameDelta);
DEVEX_API void renderStatistics(ToolsState& state, render::RenderWorld& world);
// Where the time of the recorded frames went, on the CPU and on the GPU, and what the loaded assets
// take.
DEVEX_API void drawProfilerPanel(ToolsState& state);
DEVEX_API void renderProfiler(ToolsState& state, render::RenderWorld& world);
DEVEX_API void drawConsolePanel(ToolsState& state);
DEVEX_API void drawAssetsPanel(ToolsState& state, scene::Scene& scene);
DEVEX_API void refreshFileSystem(ToolsState& state);
DEVEX_API void requestNewScript(ToolsState& state, bool addToSelection = false);
DEVEX_API std::vector<std::string> creationFolders(const asset::Project& project, asset::ContentRoot content);
DEVEX_API core::Result<std::filesystem::path> createContentFolder(ToolsState& state, std::string_view parent, std::string_view name);
DEVEX_API core::Result<std::filesystem::path> writeNewAssetFile(ToolsState& state, std::string_view folder,
    std::string_view requestedName, std::string_view defaultName, std::string_view extension, std::string_view text);
DEVEX_API core::Result<void> deleteFileSystemPath(ToolsState& state, scene::Scene& scene, std::string_view resourcePath);
// Moves or renames a file or folder of FileSystem to `name` in the res:// `folder`. The scenes and
// texts open from it, the selected code file and the folders open in FileSystem follow it, and its
// new line is chosen. Returns the new res:// path.
DEVEX_API core::Result<std::string> moveFileSystemPath(ToolsState& state, scene::Scene& scene, std::string_view resourcePath,
                                                       std::string_view folder, std::string_view name);
// What FileSystem keeps of a moved file or folder follows it: the folders open under it, and the
// line chosen.
DEVEX_API void fileSystemMoved(ToolsState& state, const std::string& from, const std::string& to,
                               const std::filesystem::path& fromFile, const std::filesystem::path& toFile);
// The text of a moved file stays open in the Script screen, with its cursor and its history.
DEVEX_API void openTextMoved(ToolsState& state, const std::filesystem::path& from, const std::filesystem::path& to);
// The animations of the AnimationPlayer the selection is under, whose keys the panel edits, or the clips of its Animator: a
// timeline of their keys, played or scrubbed. Outside Play the panel poses the scene itself; during Play it follows the game.
DEVEX_API void drawAnimationPanel(ToolsState& state, scene::Scene& scene);
DEVEX_API void renderAnimationPanel(ToolsState& state, render::RenderWorld& world);
// Shows an asset of the FileSystem in the inspector, in place of the selected entity or code file.
DEVEX_API void selectAsset(ToolsState& state, asset::AssetId id);
// Brings the FileSystem to the front, opens the folders around a res:// file and shows its line,
// chosen, as Godot's Show in FileSystem. The inspector keeps what it shows.
DEVEX_API void revealInFileSystem(ToolsState& state, std::string resource);
// The sprites a texture was cut into, in the order of its cells.
[[nodiscard]] DEVEX_API std::vector<asset::AssetId> spritesOfTexture(const ToolsState& state, asset::AssetId texture);
// Writes a new tileset into a res:// folder of the assets, and selects it once imported. From a
// texture, it holds a tile for each of its sprites.
DEVEX_API core::Result<std::filesystem::path> createTilesetFile(ToolsState& state, std::string_view folder,
                                                                asset::AssetId fromTexture = {}, std::string_view name = {});
// The Animator panel: the graph of the states and transitions of an animator controller, with its
// parameters, followed live while the game plays. It edits the controller of the Animator of the
// selected entity, or the animator selected in the FileSystem.
DEVEX_API void drawAnimatorPanel(ToolsState& state, scene::Scene& scene);
DEVEX_API void renderAnimatorPanel(ToolsState& state, render::RenderWorld& world);
// The Shader Graph panel: the nodes of a shader graph, function by function, linked from their
// outputs to the inputs of others. It edits the graph selected in the FileSystem.
DEVEX_API void drawShaderGraphPanel(ToolsState& state);
DEVEX_API void renderShaderGraphPanel(ToolsState& state, render::RenderWorld& world);
// Reads a graph into the editor of the panel, when another one is asked for or its file changed.
DEVEX_API void loadShaderGraph(ToolsState& state, asset::AssetId id);
// Saves the graph of the panel as one step of its undo history, once a change is over.
DEVEX_API void commitShaderGraph(ToolsState& state);
// Opens the code the graph of the panel turns into, read only, in the text editor.
DEVEX_API void showShaderGraphCode(ToolsState& state);
// A new graph of a kind, with the output node of each of its functions.
DEVEX_API core::Result<std::filesystem::path> createShaderGraphFile(ToolsState& state, std::string_view folder, std::string_view name,
                                                                    asset::ShaderKind kind);
// Whether an asset is a shader graph rather than a shader written as code.
[[nodiscard]] DEVEX_API bool isShaderGraph(const ToolsState& state, asset::AssetId id);
// The Tiles panel: the tools that paint the selected tilemap, the tiles, the terrains and the stamps of its tileset, and the layers of
// its map.
DEVEX_API void drawTilesPanel(ToolsState& state, scene::Scene& scene);
DEVEX_API void renderTilesPanel(ToolsState& state, render::RenderWorld& world);
// The Sprites panel: the texture selected in the FileSystem, cut into sprites by hand.
DEVEX_API void drawSpritesPanel(ToolsState& state);
DEVEX_API void renderSpritesPanel(ToolsState& state, render::RenderWorld& world);
// The Translations panel: a table of translations, its keys down and its languages across, edited in
// place as in a spreadsheet and written back to its .csv file.
DEVEX_API void drawTranslationsPanel(ToolsState& state);
DEVEX_API void renderTranslationsPanel(ToolsState& state, render::RenderWorld& world);
// Shows a table of translations in the Translations panel, which comes to the front.
DEVEX_API void openTranslationTable(ToolsState& state, asset::AssetId table);
// Writes a new table of translations into a res:// folder of the assets, with a column for the
// fallback language of the project, and shows it once imported.
DEVEX_API core::Result<std::filesystem::path> createTranslationFile(ToolsState& state, std::string_view folder, std::string_view name = {});
// The languages the tables of translations of the project have, sorted.
[[nodiscard]] DEVEX_API std::vector<std::string> projectLanguages(ToolsState& state);
// Writes a new animator controller into a res:// folder of the assets, and selects it once imported.
DEVEX_API core::Result<std::filesystem::path> createAnimatorFile(ToolsState& state, std::string_view folder, std::string_view name = {});
// Under the NavMeshSurface of the inspected entity: what its navigation mesh holds, and whether its
// settings changed since it was baked.
struct DEVEX_API NavMeshSummary
{
    std::string text;
    bool stale = false;
};
[[nodiscard]] DEVEX_API NavMeshSummary navMeshSummary(ToolsState& state, const scene::NavMeshSurface& surface);
// Bakes the navigation mesh again from static colliders and current terrain maps, next to the scene
// file, or forgets it, each as one undoable step; state.navMeshBakeStatus says how it went.
DEVEX_API void bakeNavMesh(ToolsState& state, scene::Scene& scene, scene::Entity entity);
// Writes the solid of CSG that the entity is part of as a mesh next to the scene, and creates an entity that draws it
// beside the solid, with its collision, as one undoable step.
DEVEX_API void bakeCsgMesh(ToolsState& state, scene::Scene& scene, scene::Entity entity);
DEVEX_API void clearNavMesh(ToolsState& state, scene::Scene& scene, scene::Entity entity);
// Bakes the reflection probes of the scene, or that of one entity, over the next frames: each is
// captured from where it stands, written next to the scene file, and pointed at its capture, all
// as one undoable step; state.probeBakeStatus says how it went. Only while editing.
DEVEX_API void bakeReflectionProbes(ToolsState& state, scene::Scene& scene, std::optional<scene::Entity> only = std::nullopt);
// Draws the faces of the probe being baked: six radiance views of the frame.
DEVEX_API void prepareProbeBake(ToolsState& state, scene::Scene& scene, render::RenderWorld& world);
// Takes the faces of the probes out of the pictures the renderer answered with, and moves the bake on.
DEVEX_API void receiveProbeFaces(ToolsState& state, std::vector<render::CapturedImage>& captures);
// The capture of a probe in a few words, for its inspector.
[[nodiscard]] DEVEX_API std::string reflectionProbeSummary(ToolsState& state, const scene::ReflectionProbe& probe);
// The boxes of the reflection probes shown, and where each captures from, as lines of the overlay.
DEVEX_API void addReflectionProbeLines(scene::Scene& scene, const std::unordered_set<std::uint32_t>& shown, bool showAll,
                                       std::vector<render::OverlayVertex>& lines);
// Bakes every irradiance volume of the scene over the next frames, bounce after bounce, writes their
// light next to the scene file and points them at it, as one undoable step; state.volumeBakeStatus
// says how it went. Only while editing.
DEVEX_API void bakeIrradianceVolumes(ToolsState& state, scene::Scene& scene);
// Draws the faces of the probes being baked, and the volumes of the previous bounce.
DEVEX_API void prepareVolumeBake(ToolsState& state, render::RenderWorld& world);
// Takes the faces of the probes out of the pictures the renderer answered with, and moves the bake on.
DEVEX_API void receiveVolumeFaces(ToolsState& state, std::vector<render::CapturedImage>& captures);
// The probes of a volume and its bake in a few words, for its inspector.
[[nodiscard]] DEVEX_API std::string irradianceVolumeSummary(ToolsState& state, const scene::LightProbeVolume& volume);
// The boxes of the irradiance volumes shown, and their probes, as lines of the overlay.
DEVEX_API void addIrradianceVolumeLines(scene::Scene& scene, const std::unordered_set<std::uint32_t>& shown,
                                        std::vector<render::OverlayVertex>& lines);
// The boxes of the decals shown, with an arrow along the -Y they project along, as lines of the overlay.
DEVEX_API void addDecalLines(scene::Scene& scene, const std::unordered_set<std::uint32_t>& shown,
                             std::vector<render::OverlayVertex>& lines);
// The boxes and ellipsoids of the fog volumes shown, as lines of the overlay; one everywhere has none.
DEVEX_API void addFogVolumeLines(scene::Scene& scene, const std::unordered_set<std::uint32_t>& shown,
                                 std::vector<render::OverlayVertex>& lines);
// The boxes of the post-process volumes shown, and how far around them they blend, as lines of the
// overlay; a global volume has none.
DEVEX_API void addPostVolumeLines(scene::Scene& scene, const std::unordered_set<std::uint32_t>& shown,
                                  std::vector<render::OverlayVertex>& lines);
// The navigation meshes of the surfaces shown, the agents and obstacles, and the paths agents walk
// while the game plays, as lines of the overlay.
DEVEX_API void addNavigationLines(ToolsState& state, scene::Scene& scene, const std::unordered_set<std::uint32_t>& shown, bool showAll,
                                  std::vector<render::OverlayVertex>& lines);
// Paints the selected tilemap with the mouse when a tool is chosen. Returns whether it took the
// mouse, which the selection and the gizmo then leave alone.
DEVEX_API bool handleTilePainting(ToolsState& state, scene::Scene& scene, const ViewportView& view, math::Vec2 mouse, bool hovered);
// Sculpts and paints the selected terrain with the brush of the terrain painter, while a tool is
// chosen; true when the viewport input went to it.
DEVEX_API bool handleTerrainPainting(ToolsState& state, scene::Scene& scene, const ViewportView& view, math::Vec2 mouse, bool hovered);
// The left button in the view while a tool of a GridMap is chosen; true when it takes it from the selection.
DEVEX_API bool handleGridPainting(ToolsState& state, scene::Scene& scene, const ViewportView& view, math::Vec2 mouse, bool hovered);
// The cell under the mouse, and the floor around it.
DEVEX_API void addGridMapOverlay(ToolsState& state, scene::Scene& scene, std::vector<render::OverlayVertex>& lines);
// The left button in the view while a tool of a Path3D is chosen; true when it takes it from the selection.
DEVEX_API bool handlePathEditing(ToolsState& state, scene::Scene& scene, const ViewportView& view, math::Vec2 mouse, bool hovered);
// The curves of a scene, faint unless selected, with the points and handles of those selected.
DEVEX_API void addPathOverlay(const ToolsState& state, scene::Scene& scene, const std::unordered_set<std::uint32_t>& shown, std::vector<render::OverlayVertex>& lines);
// Whether a component has points to draw in the view: Line2D, Polygon2D, LightOccluder2D and PolygonCollider2D.
[[nodiscard]] DEVEX_API bool hasEditablePoints(std::string_view component) noexcept;
// The left button in the view while a tool for the points of a component is chosen; true when it takes it from the
// selection.
DEVEX_API bool handlePointsEditing(ToolsState& state, scene::Scene& scene, const ViewportView& view, math::Vec2 mouse, bool hovered);
// The outline and the points being drawn.
DEVEX_API void addPointsOverlay(const ToolsState& state, scene::Scene& scene, const ViewportView& view, std::vector<render::OverlayVertex>& lines);
// The circle of the brush on the ground.
DEVEX_API void addTerrainPainterOverlay(ToolsState& state, scene::Scene& scene, render::RenderWorld& world);
// Copies what is unsaved when it is time, and drops the copies of what no longer is. Called at the end of each frame.
DEVEX_API void updateAutosave(ToolsState& state, scene::Scene& scene);
DEVEX_API void writeAutosaveCopies(ToolsState& state, scene::Scene& scene);
// Leaving the project normally: the copies have served.
DEVEX_API void removeAutosave(const asset::Project& project);
// Moves the copies out of the way, where they stay until the next time.
DEVEX_API void setAsideAutosave(const asset::Project& project);
// What the last session left behind, without what its files already say.
[[nodiscard]] DEVEX_API std::vector<AutosaveCopy> findAutosaveCopies(const asset::Project& project);
// Opens what was found as unsaved work: scenes and texts in their tabs, marked modified. Terrains go back to their files.
DEVEX_API void recoverAutosave(ToolsState& state, scene::Scene& scene);
DEVEX_API void discardAutosave(ToolsState& state);
// In place of the tab of the same scene, or of an untouched new scene. Modified, whatever undoing does.
DEVEX_API void openRecoveredScene(ToolsState& state, scene::Scene& scene, std::filesystem::path path, scene::Scene recovered);
// Writes the maps of the terrains of a scene that changed since they were saved to their files.
DEVEX_API void saveTerrains(ToolsState& state, const scene::Scene& scene);
// The cells around the mouse and the tile about to be painted.
DEVEX_API void addTilePainterOverlay(ToolsState& state, scene::Scene& scene, render::RenderWorld& world);
// Writes new sprite frames into a res:// folder of the assets, and selects them once imported. From a
// texture, they hold one animation of all its sprites.
DEVEX_API core::Result<std::filesystem::path> createSpriteFramesFile(ToolsState& state, std::string_view folder,
                                                                     asset::AssetId fromTexture = {}, std::string_view name = {});
// Writes a new curve into a res:// folder of the assets, and selects it once imported.
DEVEX_API core::Result<std::filesystem::path> createCurveFile(ToolsState& state, std::string_view folder, std::string_view name = {});
// A new shader of the kind, from its template, and a new material, of the standard surface or drawn
// by a shader: in MaterialInspector.cpp.
DEVEX_API core::Result<std::filesystem::path> createShaderFile(ToolsState& state, std::string_view folder, std::string_view name,
                                                               asset::ShaderKind kind);
DEVEX_API core::Result<std::filesystem::path> createMaterialFile(ToolsState& state, std::string_view folder,
                                                                 std::string_view name = {}, asset::AssetId shader = {});
// The errors and warnings of the last import of the shader in a file, read once.
[[nodiscard]] DEVEX_API const std::vector<CodeDiagnostic>& shaderDiagnosticsOf(ToolsState& state, const std::filesystem::path& file);
DEVEX_API void previewAudioClip(ToolsState& state, asset::AssetId clip);
DEVEX_API void stopAudioPreview(ToolsState& state);

// Editor.
DEVEX_API void drawViewportPanel(ToolsState& state, scene::Scene& scene);
// The 2D screen: picks, moves and resizes the elements of the interfaces under the mouse, before
// the entities of the world. Answers whether it took the mouse.
DEVEX_API bool handleInterfaceEditing(ToolsState& state, scene::Scene& scene, bool hovered);
// The 2D screen: the frame of the game when no camera draws it, and the handles of the selected
// element, left in the marks of the viewport for its overlay.
DEVEX_API void drawInterfaceOverlay(ToolsState& state, const scene::Scene& scene);
// The rectangle of the XY plane the selected elements of the interfaces cover in the 2D screen.
[[nodiscard]] DEVEX_API std::optional<std::pair<math::Vec2, math::Vec2>> selectedInterfaceBounds(const ToolsState& state,
                                                                                               const scene::Scene& scene);
// Shows the viewport in the screen of the kind of the active scene, 2D or 3D.
DEVEX_API void showSceneScreen(ToolsState& state, const scene::Scene& scene);
DEVEX_API void drawProjectManager(ToolsState& state);
// Create New Project, in a window of its own over the project list.
DEVEX_API void drawCreateProjectWindow(ToolsState& state);
DEVEX_API void renderCreateProjectWindow(ToolsState& state, render::RenderWorld& world);
// Adds the image of the project manager to the frame, when it was drawn this frame.
DEVEX_API void renderProjectManager(ToolsState& state, render::RenderWorld& world);
DEVEX_API void renderFileSystem(ToolsState& state, render::RenderWorld& world);
DEVEX_API void renderOutput(ToolsState& state, render::RenderWorld& world);
DEVEX_API void renderSceneTree(ToolsState& state, render::RenderWorld& world);
DEVEX_API void renderInspector(ToolsState& state, render::RenderWorld& world);
// The inspector of entities, made with the interface of the engine: made once, then updated in the
// room left in the Inspector window.
[[nodiscard]] DEVEX_API std::shared_ptr<InspectorUi> makeInspectorUi();
DEVEX_API void updateInspectorUi(ToolsState& state, scene::Scene& scene, core::Duration delta);
DEVEX_API void drawEditorMenus(ToolsState& state, scene::Scene& scene);
// Shows a screen in the middle of the window: the panel it needs opens and takes the focus.
DEVEX_API void setMainScreen(ToolsState& state, MainScreen screen);
// The window of a screen, as the dock builder and the focus use it.
[[nodiscard]] DEVEX_API const char* windowOf(MainScreen screen) noexcept;
DEVEX_API void drawStatusBar(ToolsState& state, const scene::Scene& scene);
// The windows of settings and the Export window, made with the interface of the engine, each floating
// over the others while it is open.
DEVEX_API void drawSettingsWindow(ToolsState& state);
DEVEX_API void drawProjectSettingsWindow(ToolsState& state, scene::Scene& scene);
// Asks for a folder, starting from `start` when given, and leaves it in an answer for later frames.
// The window a dialog of the system opens over: the form of its own that is open, or the editor.
[[nodiscard]] const platform::Window& dialogParent(const ToolsState& state);
void showFolderDialog(ToolsState& state, std::optional<std::filesystem::path> DialogAnswers::*answer, std::filesystem::path start = {});
DEVEX_API void drawExportWindow(ToolsState& state);
DEVEX_API void renderExportWindow(ToolsState& state, render::RenderWorld& world);
// The dialogs of the editor: New Script, the unsaved changes an action would drop, and About.
DEVEX_API void drawEditorPopups(ToolsState& state, scene::Scene& scene);
DEVEX_API void renderEditorDialogs(ToolsState& state, render::RenderWorld& world);
// Adds the images of the windows of settings, of the Export and Debugging windows and of the dialogs
// to the frame, those drawn this frame.
DEVEX_API void renderFormWindows(ToolsState& state, render::RenderWorld& world);
DEVEX_API void handleEditorShortcuts(ToolsState& state, scene::Scene& scene);
// Asks for Play, the scenes saved first when the settings of the editor say so.
DEVEX_API void requestPlay(ToolsState& state, scene::Scene& scene);
// Opens the project's scenes when the project changed, handles dialog answers and pick results.
DEVEX_API void updateEditorSession(ToolsState& state, scene::Scene& scene);
DEVEX_API void updateWindowTitle(ToolsState& state, const scene::Scene& scene);
DEVEX_API void addEditorOverlay(ToolsState& state, scene::Scene& scene, render::RenderWorld& world);
// Loads the theme and the project list from the file, or from the user's data directory when the
// file is empty.
DEVEX_API void loadUserSettings(ToolsState& state, const std::filesystem::path& file);
DEVEX_API void saveUserSettings(const ToolsState& state);
// Asks when it is time, and takes the answer when it comes, while the project list shows.
void updateReleaseCheck(ToolsState& state);
// Remembers the open scenes of the project and the editor camera.
DEVEX_API void saveEditorSettings(ToolsState& state);

// Scene tabs.
// Empty scenes of each kind; entities are added explicitly through the creation catalog.
[[nodiscard]] DEVEX_API scene::Scene makeDefaultScene();
[[nodiscard]] DEVEX_API scene::Scene makeDefault2DScene();
[[nodiscard]] DEVEX_API ActiveDocument activeDocument(ToolsState& state, scene::Scene& scene) noexcept;
// The name shown for a tab: its file name, or "[unsaved]".
[[nodiscard]] DEVEX_API std::string tabName(const std::filesystem::path& path);
// A new scene of that kind, or of the kind of the screen shown.
DEVEX_API void newSceneTab(ToolsState& state, scene::Scene& scene, std::optional<scene::SceneKind> kind = std::nullopt);
// Opens a scene in a new tab, or shows its tab when it is already open.
DEVEX_API void openSceneTab(ToolsState& state, scene::Scene& scene, const std::filesystem::path& path);
DEVEX_API void activateSceneTab(ToolsState& state, scene::Scene& scene, std::size_t index);
// Asks about unsaved changes first; the actions of the project and of quitting also stop play.
DEVEX_API void requestAction(ToolsState& state, scene::Scene& scene, PendingAction action);
[[nodiscard]] DEVEX_API bool hasUnsavedChanges(ToolsState& state, scene::Scene& scene);
// The tabs whose unsaved changes the pending action would drop.
[[nodiscard]] DEVEX_API std::vector<std::size_t> tabsWithUnsavedChanges(ToolsState& state, scene::Scene& scene);
// Saves the scenes the pending action would drop. An untitled scene comes to the screen with its
// save dialog, and the action continues once it is saved. Returns whether every scene was saved.
[[nodiscard]] DEVEX_API bool saveForPendingAction(ToolsState& state, scene::Scene& scene);
// Runs the pending action if nothing unsaved stands in its way anymore, or asks again.
DEVEX_API void continuePendingAction(ToolsState& state, scene::Scene& scene);
DEVEX_API void cancelPendingAction(ToolsState& state);
[[nodiscard]] DEVEX_API bool saveScene(ToolsState& state, scene::Scene& scene);
DEVEX_API void saveAllScenes(ToolsState& state, scene::Scene& scene);
DEVEX_API void showSaveSceneDialog(ToolsState& state);
DEVEX_API void showOpenSceneDialog(ToolsState& state);
DEVEX_API void frameSelection(ToolsState& state, const scene::Scene& scene);
[[nodiscard]] DEVEX_API core::Uuid uuidFromBytes(const std::array<std::uint8_t, 16>& bytes) noexcept;

// The window that creates an entity under parent (nil for a root, at the editor camera's pivot), as
// Godot's Create New Node does, and that adds components to entities.
DEVEX_API void openCreateEntity(ToolsState& state, core::Uuid parent);
DEVEX_API void openAddComponent(ToolsState& state, std::vector<core::Uuid> targets);
DEVEX_API void drawCreationDialog(ToolsState& state, scene::Scene& scene);
DEVEX_API void renderCreationDialog(ToolsState& state, render::RenderWorld& world);
// Creates an entity showing a sprite, at a position of the world, as one undoable step.
DEVEX_API void requestCreateSprite(ToolsState& state, asset::AssetId sprite, math::Vec3 position);
// Creates what plays sprite frames: an entity with a SpriteRenderer and a SpriteAnimator, or one for each of several, over one
// another in their order, under an entity of that name.
DEVEX_API void requestCreateAnimatedSprite(ToolsState& state, std::span<const asset::AssetId> frames, std::string_view name, math::Vec3 position);
// Creates what a texture has to show: the animations its file holds, else its first sprite. A texture without sprites is
// refused with a message.
DEVEX_API void requestCreateFromTexture(ToolsState& state, asset::AssetId texture, math::Vec3 position);
// Adds an entity built in a scratch scene as one undoable step, under parent or at the root at the
// editor camera's pivot, and selects it.
DEVEX_API void requestCreatePreset(ToolsState& state, core::Uuid parent, const char* name,
                                   const std::function<void(scene::Scene&, scene::Entity)>& build);

// The meshes every project has, which a mesh field offers before those of the project.
struct DEVEX_API BuiltinAsset
{
    const char* name;
    asset::AssetId id;
};
[[nodiscard]] DEVEX_API std::span<const BuiltinAsset> builtinMeshAssets() noexcept;
// The name an asset field shows: "(none)", a built-in mesh, the name of the asset, or its UUID when
// the project does not know it.
[[nodiscard]] DEVEX_API std::string assetLabel(const ToolsState& state, asset::AssetId id);


// Accepts an asset dropped on the last item, of the given type when one is given.
[[nodiscard]] DEVEX_API std::optional<asset::AssetId> acceptDroppedAsset(ToolsState& state, std::optional<asset::AssetType> type = std::nullopt);

// Queues the creation of the model's entities under parent (nil for a root), at a position relative
// to it when one is given, and selects them.
DEVEX_API void requestInstantiateModel(ToolsState& state, asset::AssetId model, core::Uuid parent,
                                       std::optional<math::Vec3> position = std::nullopt);

// Queues the creation of an instance of the prefab under parent (nil for a root), at a position
// relative to it when one is given, and selects it. A scene cannot contain itself.
DEVEX_API void requestInstantiatePrefab(ToolsState& state, asset::AssetId prefab, core::Uuid parent,
                                        std::optional<math::Vec3> position = std::nullopt);

// Asks where to save the entity and its descendants as a prefab, which then replaces them with an
// instance of it.
DEVEX_API void showSaveAsPrefabDialog(ToolsState& state, const scene::Scene& scene, core::Uuid entity);

// The name of a scene asset: its file name without its extension.
[[nodiscard]] DEVEX_API std::string sceneAssetName(const ToolsState& state, asset::AssetId sceneAsset);

// Queues the creation of an entity under parent (nil for a root) and selects it.
DEVEX_API void requestCreateEntity(ToolsState& state, core::Uuid parent);

// The selection copied to the clipboard of the system, cut, pasted beside the active entity,
// duplicated beside itself or deleted, each as one undo step. Pasted and duplicated entities are
// selected, and renamed when a sibling has their name.
DEVEX_API void copySelection(ToolsState& state, scene::Scene& scene);
DEVEX_API void cutSelection(ToolsState& state, scene::Scene& scene);
DEVEX_API void pasteEntities(ToolsState& state, scene::Scene& scene);
DEVEX_API void duplicateSelection(ToolsState& state, scene::Scene& scene);
DEVEX_API void deleteSelection(ToolsState& state, scene::Scene& scene);
DEVEX_API void selectAll(ToolsState& state, const scene::Scene& scene);
// Whether the selection holds something that deleting or cutting may remove: the entities of a
// prefab instance stay with it.
[[nodiscard]] DEVEX_API bool canDeleteSelection(const ToolsState& state, const scene::Scene& scene);
// A name for an entity under parent that none of its children has, nor any of the names taken:
// "Crate 3" becomes "Crate 4", "Crate" becomes "Crate 2".
[[nodiscard]] DEVEX_API std::string uniqueChildName(const scene::Scene& scene, scene::Entity parent, std::string_view name,
                                                    const std::vector<std::string>& taken = {});
// Changes the selection as a click or a rectangle does.
DEVEX_API void selectEntities(ToolsState& state, std::span<const core::Uuid> entities, SelectMode mode);
// Starts renaming the entity in the scene tree.
DEVEX_API void startRename(ToolsState& state, core::Uuid entity);

// Whether the entity or one of its ancestors is hidden in the viewport.
[[nodiscard]] DEVEX_API bool isHidden(const ToolsState& state, const scene::Scene& scene, scene::Entity entity);
// Hides the selected entities, or shows them again when all of them are hidden.
DEVEX_API void toggleSelectionHidden(ToolsState& state, const scene::Scene& scene);
// The shortcuts that act on the selected entities, while the scene tree or the viewport has the
// keyboard: cut, copy, paste, duplicate, rename, hide, select all and delete.
DEVEX_API void handleEntityShortcuts(ToolsState& state, scene::Scene& scene);

// "vertical_fov" becomes "Vertical fov".
[[nodiscard]] DEVEX_API std::string displayName(std::string_view identifier);
// The angles of a rotation around X, Y and Z, in degrees, as the panels show them. Each rotation is written two ways: this is
// the one that turns the least around X and Z, so that a half turn and more around Y shows as one.
[[nodiscard]] DEVEX_API math::Vec3 shownAngles(math::Quat rotation) noexcept;

} // namespace devex::tools::detail
