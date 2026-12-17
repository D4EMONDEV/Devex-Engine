#pragma once

// The windows of the editor that float over the others, made of the pieces of forms: Editor Settings
// and Project Settings as Godot shows them, with their sections at the left and a filter above, the
// Export window, and the C# Debugging window.
#include "FormUi.hpp"
#include "ToolsState.hpp"

#include <devex/asset/Project.hpp>
#include <devex/platform/InputSource.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace devex::tools::detail {

// The images the windows are drawn into, among the interface surfaces of the editor.
inline constexpr std::uint32_t editorSettingsSurface = 7;
inline constexpr std::uint32_t projectSettingsSurface = 8;
inline constexpr std::uint32_t exportSurface = 9;
inline constexpr std::uint32_t debuggingSurface = 10;
inline constexpr std::uint32_t dialogSurface = 11;
inline constexpr std::uint32_t createProjectSurface = 26;

// Opens a window that floats over the others, in the middle of the editor when it appears, its
// content filling it without a margin: false while it is folded away, and then nothing is to draw.
// Opens a window of settings as a modal, `width` by `height` lines of text, with its title and a
// cross that clears `open`; false while it is closed or under another modal. endFormWindow follows
// a true only.
[[nodiscard]] bool beginFormWindow(ToolsState& state, const char* title, bool* open, float width, float height);
void endFormWindow(ToolsState& state);
// The fonts, icons and theme the panels share, made the first time a panel asks.
EditorUiKit& editorUiKit(ToolsState& state);
// Places an element at a distance from the right of its parent, as wide as given and as tall as it.
void placeRight(scene::Scene& scene, scene::Entity entity, float right, float width);
// A square button in the middle of the height of its parent, at a distance from its right.
[[nodiscard]] scene::UiRect rightButton(float size, float right);
// What the pointer shows over the numbers of a panel: that they are dragged sideways.
void numberCursor(ToolsState& state, UiPanel& panel);
// A number without a letter, as the rows of settings show one.
inline constexpr std::array<std::string_view, 1> singleNumber{""};

// A category of the list on the left of a window of settings and its pages; without a name, a page that stands alone.
struct PageTree
{
    std::string group;
    std::vector<std::size_t> pages;
};

// A window of settings: its sections at the left, a filter above them that finds a setting by its name
// in all of them, and the cards of the section chosen at the right.
struct SettingsUi : FormUi
{
    explicit SettingsUi(std::uint32_t surface);

    struct Page
    {
        std::string name;
        PanelButton button;
            // The category it stands under, -1 for none.
        int group = -1;
    };

    bool built = false;
    float builtFont = 0.0f;
    // What the cards were made for: they are made again when it changes.
    std::string signature;
    std::vector<Page> pages;
    // The categories of the list on the left, which fold the pages under them.
    struct PageGroup
    {
        scene::Entity row;
        bool open = true;
        // What the filter finds its pages by too: "Physics" for Physics > 2D.
        std::string name;
    };
    std::vector<PageGroup> pageGroups;
    std::size_t selected = 0;
    scene::Entity top;
    scene::Entity filter;
    scene::Entity list;
    scene::Entity sidebar;
    scene::Entity heading;
    scene::Entity noMatches;
    scene::Entity saveStatus;
    std::vector<PanelButton> tabs;
    PanelButton close;
    PanelButton clearSearch;
    bool closeRequested = false;
    bool filterDirty = true;
    std::string appliedFilter;
    std::size_t appliedPage = static_cast<std::size_t>(-1);
    bool projectTabs = false;
    void setFont(float size) noexcept;

    // Forgets everything, to make the window again at another size of text.
    void clearAll();
    // The filter, the list of sections and the room of the cards, made once for a size of text and a list of pages. The
    // project window has tabs: the pages of the General tab are those of the tree.
    void buildFrame(EditorUiKit& kit, std::span<const std::string> names, std::span<const PageTree> tree, bool projectWindow);
    // A card of a section.
    Section& pageCard(EditorUiKit& kit, std::size_t page, std::string name);
    // Which cards and lines show: those of the section chosen, or those whose name holds what the
    // filter holds, in every section.
    void applyFilter();
    // A section chosen from the list, which empties the filter.
    void answerFrame();
};

// A binding of an input action as the event window edits it, and where it goes.
struct EventTarget
{
    std::size_t action = 0;
    // The binding changed, or the end of the list for one to add.
    std::size_t binding = 0;
};

// The Input Map section of the project settings: the contexts, and a card per action with its
// bindings, each chosen in the event window.
struct InputMapUi
{
    struct Context
    {
        scene::Entity name;
        scene::Entity active;
        PanelButton remove;
    };
    struct Binding
    {
        // The label of the row, which names the device.
        scene::Entity device;
        PanelButton input;
        scene::Entity direction;
        PanelButton remove;
    };
    struct Action
    {
        std::size_t card = 0;
        scene::Entity name;
        scene::Entity warning;
        scene::Entity kind;
        scene::Entity context;
        scene::Entity deadZone;
        scene::Entity summary;
        std::vector<Binding> bindings;
        PanelButton add;
        PanelButton addExpanded;
        PanelButton remove;
    };

    std::vector<Context> contexts;
    PanelButton addContext;
    std::vector<Action> actions;
    PanelButton addAction;
    scene::Entity newAction;
    scene::Entity search;
    scene::Entity empty;
    std::unordered_set<std::string> knownActions;
    bool contextsInitialized = false;
    std::string actionQuery;

    // The event window: what it listens for and shows, the list it chooses from, and the direction.
    scene::Entity dialog;
    scene::Entity dialogTitle;
    scene::Entity listen;
    scene::Entity listenText;
    scene::Entity eventSearch;
    scene::Entity sourceScroll;
    scene::Entity sourceList;
    std::vector<std::pair<platform::InputSource, PanelButton>> sources;
    std::vector<scene::Entity> groupTitles;
    scene::Entity directionRow;
    scene::Entity direction;
    PanelButton confirm;
    PanelButton cancel;
    std::optional<EventTarget> target;
    std::optional<platform::InputSource> chosen;
    std::vector<asset::InputDirection> directions;
    bool listening = false;
    std::string lastSearch;
};

// The section of the project settings that holds the addons.
inline constexpr std::size_t addonsPage = 9;

// The project settings, edited on a copy of the project written once an edit ends.
struct ProjectSettingsUi : SettingsUi
{
    ProjectSettingsUi();

    asset::Project project;
    // The copy differs from the project and waits to be written.
    bool dirty = false;

    // The pages of the window: those at fixed places, then those the settings of the engine and of the project are on, and
    // the page of each path ("application/config", or "game" for "game/difficulty").
    std::vector<std::string> pageNames;
    std::vector<PageTree> pageTree;
    std::vector<std::pair<std::string, std::size_t>> pageKeys;
    // The pages the frame was made for: it is made again when they change.
    std::string pagesBuiltFor;
    // Lays the pages out for the settings of the copy, and says what they are.
    [[nodiscard]] std::string layoutPages();
    [[nodiscard]] std::size_t pageOf(std::string_view key) const;

    // A setting by its path, of the engine or of the project, with the values it takes on some platforms.
    struct SettingEditor
    {
        asset::SettingKind kind = asset::SettingKind::Bool;
        // Its toggle, field, dropdown or swatch, or its numbers.
        std::vector<scene::Entity> parts;
    };
    struct OverrideRow
    {
        std::string feature;
        SettingEditor editor;
        PanelButton remove;
    };
    struct SettingRow
    {
        std::string path;
        // Null for a setting of the project.
        const asset::SettingInfo* info = nullptr;
        SettingEditor editor;
        PanelButton revert;
        PanelButton addOverride;
        PanelButton remove;
        std::vector<OverrideRow> overrides;
    };
    std::vector<SettingRow> settingRows;
    // What the dropdowns of textures and scenes list, in their order.
    std::vector<asset::AssetId> textureChoices;
    std::vector<std::string> sceneChoices;
    // The menu that gives a setting another value on a platform, its entries, and the row it opened for.
    scene::Entity overrideMenu;
    std::vector<std::pair<std::string_view, PanelButton>> overrideItems;
    std::size_t overrideFor = 0;
    // Adding a setting of the project: its path, its kind, the button, and what is wrong with them.
    scene::Entity newSettingBar;
    scene::Entity newSettingPath;
    scene::Entity newSettingKind;
    PanelButton addSetting;
    scene::Entity newSettingStatus;
    // The page of a setting just added, which the window opens once it shows it.
    std::string pendingPage;
    // The colour the picker edits: its row, and which of its values on platforms, -1 for the setting itself.
    std::optional<std::pair<std::size_t, int>> editedColor;
    [[nodiscard]] std::optional<serialization::TextValue> editedColorValue() const;
    [[nodiscard]] SettingEditor settingEditor(EditorUiKit& kit, scene::Entity parent, const asset::SettingInfo* info,
                                              asset::SettingKind kind);
    void buildSettingRows(EditorUiKit& kit);
    void buildNewSetting(EditorUiKit& kit);
    void syncSettingRows(ToolsState& state);
    void answerSettingRows(ToolsState& state);

    // What Android turns off, one toggle each, and the preset that turns everything heavy off.
    std::array<scene::Entity, 10> androidRendering{};
    scene::Entity renderScale;
    PanelButton mobilePreset;
    // Physics.
    std::array<scene::Entity, asset::physicsLayerCount> layerNames{};
    struct Cell
    {
        scene::Entity toggle;
        std::uint32_t layer = 0;
        std::uint32_t other = 0;
    };
    std::vector<Cell> cells;
    // Sorting.
    struct SortingRow
    {
        scene::Entity name;
        PanelButton up;
        PanelButton down;
        PanelButton remove;
    };
    std::vector<SortingRow> sortingRows;
    PanelButton addSortingLayer;
    // The languages of the translations: the fallback one, and the one played in from the editor.
    scene::Entity fallbackLanguage;
    scene::Entity testLanguage;
    std::vector<std::string> fallbackCodes;
    std::vector<std::string> testCodes;
    // The mixer, as Godot's: a card for Master and one for each bus, their effects one after the other.
    struct EffectRow
    {
        scene::Entity enabled;
        PanelButton up;
        PanelButton down;
        PanelButton remove;
        std::vector<scene::Entity> values;
    };
    struct BusCard
    {
        // None for Master.
        scene::Entity name;
        scene::Entity volume;
        scene::Entity mute;
        scene::Entity solo;
        scene::Entity bypass;
        scene::Entity send;
        PanelButton remove;
        // The buses it may send to: Master, then those before it.
        std::vector<std::string> sendNames;
        std::vector<EffectRow> effects;
        scene::Entity addEffect;
    };
    BusCard masterCard;
    std::vector<BusCard> busCards;
    PanelButton addBus;
    void buildAudio(EditorUiKit& kit);
    void syncAudio();
    void answerAudio();
    InputMapUi input;
    struct GlobalRow
    {
        scene::Entity name;
        scene::Entity path;
        scene::Entity enabled;
        PanelButton up;
        PanelButton down;
        PanelButton remove;
    };
    std::vector<GlobalRow> globalRows;
    std::vector<std::string> globalPaths;
    PanelButton addGlobal;
    scene::Entity globalWarning;
    std::size_t globalCard = 0;
    scene::Entity globalNewName;
    scene::Entity globalNewScene;
    std::string globalCandidate;
    void buildGlobals(EditorUiKit& kit);
    void syncGlobals();
    void answerGlobals();

    std::vector<asset::AddonInfo> addonPackages;
    // What each of them needs that the project has not, one line each.
    std::vector<std::vector<std::string>> addonMissing;
    std::vector<asset::AddonCommand> addonCommands;
    struct AddonRow
    {
        // Only for an addon with commands.
        scene::Entity enabled;
        PanelButton folder;
        PanelButton exported;
        PanelButton update;
        PanelButton remove;
    };
    std::vector<AddonRow> addonRows;
    PanelButton createAddonButton;
    PanelButton installAddon;
    PanelButton addonGuide;
    PanelButton refreshAddons;
    scene::Entity addonMessage;
    std::string addonResult;
    std::chrono::steady_clock::time_point nextAddonScan{};
    // What the window asking about an addon waits to do.
    enum class AddonAction : std::uint8_t
    {
        None,
        Install,
        Update,
        Uninstall,
    };
    AddonAction addonAction = AddonAction::None;
    std::filesystem::path addonSource;
    // The addon being exported or uninstalled.
    std::string addonTarget;
    // The addon whose Update button chose the folder, which must hold it.
    std::string updatingAddon;
    scene::Entity addonDialog;
    scene::Entity addonDialogTitle;
    scene::Entity addonDialogText;
    scene::Entity addonDialogWarning;
    PanelButton addonConfirm;
    PanelButton addonCancel;
    scene::Entity addonCreateDialog;
    scene::Entity draftName;
    scene::Entity draftId;
    scene::Entity draftVersion;
    scene::Entity draftAuthor;
    scene::Entity draftDescription;
    scene::Entity draftLicense;
    scene::Entity draftExample;
    scene::Entity draftStatus;
    PanelButton draftConfirm;
    PanelButton draftCancel;
    void buildAddons(EditorUiKit& kit);
    void syncAddons();
    [[nodiscard]] bool addonDialogOpen();
    void addonFinished(ToolsState& state, std::string message);
    void addonFailed(std::string_view what, const core::Error& error);
    void askAboutAddon(EditorUiKit& kit, AddonAction action, std::string title, std::string text, std::string warning,
                       std::string_view confirm);
    void askAboutPackage(ToolsState& state, EditorUiKit& kit, const std::filesystem::path& source);
    void uninstallAddon(ToolsState& state, scene::Scene& edited);
    void answerAddonDialogs(ToolsState& state, scene::Scene& edited);
    void answerAddons(ToolsState& state, EditorUiKit& kit, scene::Scene& edited);

    void update(ToolsState& state, EditorUiKit& kit, core::Duration delta, scene::Scene& edited);
    [[nodiscard]] std::string signatureOf() const;
    void buildCards(ToolsState& state, EditorUiKit& kit);
    void sync(ToolsState& state, EditorUiKit& kit);
    void answer(ToolsState& state, EditorUiKit& kit);
    // Writes the copy once nothing is being dragged or typed, with names that make sense.
    void save(ToolsState& state);
};

// The Input Map section, in InputSettings.cpp.
void buildInputMap(ProjectSettingsUi& ui, EditorUiKit& kit, std::size_t page);
void buildEventDialog(ProjectSettingsUi& ui, EditorUiKit& kit);
void syncInputMap(ProjectSettingsUi& ui, ToolsState& state, EditorUiKit& kit);
void answerInputMap(ProjectSettingsUi& ui, ToolsState& state, EditorUiKit& kit);
void filterInputMap(ProjectSettingsUi& ui);
// What the Input Map adds to the signature of the cards.
[[nodiscard]] std::string inputMapSignature(const asset::InputSettings& input);

} // namespace devex::tools::detail
