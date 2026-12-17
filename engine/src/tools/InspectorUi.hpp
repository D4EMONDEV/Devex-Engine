#pragma once

// The Inspector, made with the interface of the engine as Godot's is made with its controls. It
// shows the entities selected, in InspectorUi.cpp, or a page for what else is chosen: an asset of
// the FileSystem, a code file, or an element of the Animator panel, each page in the file of its
// kind. Pages are made of the same pieces as the entities, those of the forms of the editor: cards
// folded from their header, and rows of a label and its controls.
#include "FormUi.hpp"
#include "ToolsState.hpp"

#include <devex/scene/ComponentRegistry.hpp>
#include <devex/scene/UiComponents.hpp>
#include <devex/ui/Theme.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace devex::tools::detail {

// What a value shows when the selected entities do not share it.
inline constexpr std::string_view mixedDash = "—";

enum class ControlKind : std::uint8_t
{
    Toggle,
    Numbers,
    Color,
    Text,
    Choice,
    ReadOnly,
    ListHeader,
    // The layers of a mask, as numbered toggles.
    Bits,
};

// How many layers of a mask the inspector shows; the others are kept as they are.
inline constexpr std::size_t shownBits = 8;

// A property of a component: its row, and what shows and changes its value.
struct PropertyRow
{
    const scene::ComponentType* type = nullptr;
    const reflection::FieldInfo* field = nullptr;
    // The element of a list the row edits; the whole field otherwise.
    std::optional<std::size_t> element;
    ControlKind kind = ControlKind::ReadOnly;
    scene::Entity row;
    scene::Entity labelBox;
    scene::Entity label;
    scene::Entity mark;
    scene::Entity editor;
    // The numbers of a value: one, the axes of a vector, or the angles of a rotation.
    std::array<scene::Entity, 4> numbers{};
    std::size_t count = 0;
    // The toggle, the field, the list of choices, the colour, or the text that is only read.
    scene::Entity control;
    // The layers of a mask.
    std::array<PanelButton, shownBits> bits{};
    // The word beside a toggle, or the hexadecimal of a colour, and the opacity under a colour.
    scene::Entity detail;
    scene::Entity opacity;
    // Adds an element to a list, or removes this one.
    PanelButton button;
    // Puts the value in a key of the animation the Animation panel edits.
    PanelButton key;
    // What the choices stand for, in the order of the options.
    std::vector<asset::AssetId> assets;
    std::vector<scene::EntityRef> references;
    std::vector<std::uint32_t> indices;
    std::vector<std::string> names;
    // An edit under way: the value of the field of each entity when it began.
    bool editing = false;
    std::vector<std::pair<core::Uuid, serialization::TextValue>> starts;
    // Whether the field was typed into at the last update.
    bool typing = false;
    // Whether the style of the element writes the field, which then cannot be changed here.
    bool themed = false;
    // The angles a rotation shows, kept while it is edited so that they do not jump.
    math::Vec3 degrees{0.0f};
    // The value of the prefab, when the entity's differs from it.
    std::optional<serialization::TextValue> prefabValue;
};

struct InspectorUi;

// The import options of the asset a page shows, changed and kept aside until Reimport applies them
// all at once, as Godot's Import dock does, or Revert forgets them.
class ImportSettings
{
public:
    // Forgets what waits when the page shows another asset.
    void show(asset::AssetId asset);
    // The value waiting, else the one of the .dvxmeta.
    [[nodiscard]] std::optional<serialization::TextValue> value(const ToolsState& state, std::string_view key) const;
    [[nodiscard]] bool boolean(const ToolsState& state, std::string_view key, bool fallback) const;
    [[nodiscard]] double number(const ToolsState& state, std::string_view key, double fallback) const;
    [[nodiscard]] std::string text(const ToolsState& state, std::string_view key, std::string_view fallback) const;
    [[nodiscard]] math::Vec4 vector(const ToolsState& state, std::string_view key, math::Vec4 fallback) const;
    // Waits for Reimport, unless it is the value of the file already.
    void set(const ToolsState& state, std::string_view key, serialization::TextValue value);
    // Back to the value of the file.
    void forget(std::string_view key);
    [[nodiscard]] bool waits(std::string_view key) const;
    [[nodiscard]] std::size_t waiting() const noexcept;
    // Writes what waits and imports the file again, once; imports it again when nothing waits.
    void apply(ToolsState& state);
    void revert() noexcept;

private:
    asset::AssetId m_asset;
    std::vector<serialization::TextProperty> m_waiting;
};

// A vector of an import option: vec2(...) to vec4(...).
[[nodiscard]] serialization::TextValue vectorValue(const float* values, int count);

// A page of the inspector: what it shows of an asset, a code file or an element, made of entities
// under the content of the panel.
class InspectorPage
{
public:
    virtual ~InspectorPage() = default;

    // What the page shows: the panel makes its entities again when this changes.
    [[nodiscard]] virtual std::string signature(ToolsState& state) = 0;
    virtual void build(InspectorUi& ui, ToolsState& state, EditorUiKit& kit) = 0;
    // Before the interface answers: the entities take the values they show.
    virtual void sync(InspectorUi& ui, ToolsState& state, EditorUiKit& kit) = 0;
    // After: what was clicked, typed, dragged and dropped.
    virtual void answer(InspectorUi& ui, ToolsState& state, EditorUiKit& kit) = 0;
};

[[nodiscard]] std::unique_ptr<InspectorPage> makeEmptyPage();
[[nodiscard]] std::unique_ptr<InspectorPage> makeRemoteEntityPage();
// Any asset without a page of its own: its name, its file, and a way to import it again.
[[nodiscard]] std::unique_ptr<InspectorPage> makeAssetPage();
[[nodiscard]] std::unique_ptr<InspectorPage> makeCodePage();
[[nodiscard]] std::unique_ptr<InspectorPage> makeTexturePage();
[[nodiscard]] std::unique_ptr<InspectorPage> makeModelPage();
[[nodiscard]] std::unique_ptr<InspectorPage> makeAudioPage();
[[nodiscard]] std::unique_ptr<InspectorPage> makeCurvePage();
[[nodiscard]] std::unique_ptr<InspectorPage> makeSpriteFramesPage();
[[nodiscard]] std::unique_ptr<InspectorPage> makeTilesetPage();
[[nodiscard]] std::unique_ptr<InspectorPage> makeAnimatorPage();
[[nodiscard]] std::unique_ptr<InspectorPage> makeAnimatorElementPage();
// A table of translations: its languages and what each misses, and the panel that edits it.
[[nodiscard]] std::unique_ptr<InspectorPage> makeTranslationPage();
// A shader: what it draws, its uniforms and its errors. A material: its shader and its values.
[[nodiscard]] std::unique_ptr<InspectorPage> makeShaderPage();
[[nodiscard]] std::unique_ptr<InspectorPage> makeMaterialPage();
// A node of the graph of the Shader Graph panel: its settings and the values of its inputs.
[[nodiscard]] std::unique_ptr<InspectorPage> makeShaderNodePage();

// The painting of the tilemap of the inspected entity, under its card: in TilePainter.cpp.
void addTilePainter(InspectorUi& ui, EditorUiKit& kit, Section& section);
void syncTilePainter(InspectorUi& ui, ToolsState& state, EditorUiKit& kit, scene::Scene& edited, scene::Entity entity,
                     Section& section);
void answerTilePainter(InspectorUi& ui, ToolsState& state, Section& section);
// The brushes that sculpt and paint a terrain, under its card.
void addTerrainPainter(InspectorUi& ui, EditorUiKit& kit, Section& section);
void syncTerrainPainter(InspectorUi& ui, ToolsState& state, scene::Scene& edited, scene::Entity entity, Section& section);
void answerTerrainPainter(InspectorUi& ui, ToolsState& state, Section& section);

// A separate card for pending import changes and the buttons that apply or forget them.
struct ImportFooter
{
    scene::Entity note;
    PanelButton reimport;
    PanelButton revert;
};
[[nodiscard]] ImportFooter importFooter(InspectorUi& ui, EditorUiKit& kit);
// `more` counts the changes a page keeps aside by itself.
void syncImportFooter(InspectorUi& ui, EditorUiKit& kit, const ImportFooter& footer, const ImportSettings& settings, std::size_t more = 0);
void answerImportFooter(InspectorUi& ui, ToolsState& state, const ImportFooter& footer, ImportSettings& settings);

// Where a sprite dropped from FileSystem goes: a sprite, or all the sprites of a texture.
[[nodiscard]] std::vector<std::string> spriteDrops();
[[nodiscard]] std::vector<asset::AssetId> droppedSprites(const ToolsState& state, const ui::Drop& dropped);

// A row of the instance uniforms of the shader a renderer draws with: the value the entity gives
// it, else the default of the shader, and a button that takes the default again.
struct InstanceRow
{
    const scene::ComponentType* type = nullptr;
    asset::ShaderParameter uniform;
    FormRow form;
    std::vector<scene::Entity> numbers;
    // The toggle, or the swatch of a colour.
    scene::Entity control;
    PanelButton revert;
    PanelButton key;
};

// A field of an entity that its NetworkSync can keep the same on every player's game.
void addGridMapEditor(InspectorUi& ui, EditorUiKit& kit, Section& section);
void syncGridMapEditor(InspectorUi& ui, const ToolsState& state, const scene::Scene& edited, scene::Entity entity, Section& section);
void answerGridMapEditor(InspectorUi& ui, ToolsState& state, Section& section);
void addPathEditor(InspectorUi& ui, EditorUiKit& kit, Section& section);
void syncPathEditor(InspectorUi& ui, const ToolsState& state, const scene::Scene& edited, scene::Entity entity, Section& section);
void answerPathEditor(InspectorUi& ui, ToolsState& state, Section& section);
void addPointsEditor(InspectorUi& ui, EditorUiKit& kit, Section& section, std::string_view component);
void syncPointsEditor(InspectorUi& ui, const ToolsState& state, const scene::Scene& edited, scene::Entity entity, Section& section);
void answerPointsEditor(InspectorUi& ui, ToolsState& state, scene::Scene& scene, Section& section);

struct NetworkFieldRow
{
    // As the NetworkSync lists it: "Transform.position".
    std::string name;
    FormRow form;
    scene::Entity control;
};

// An edit of the instance values of a renderer under way: its two fields when it began, which one
// step of the history goes back to.
struct InstanceEdit
{
    const scene::ComponentType* type = nullptr;
    core::Uuid entity;
    // Of the uniforms of its shader, or of its blend shapes.
    bool shapes = false;
    serialization::TextValue names;
    serialization::TextValue values;
};

// A row of the blend shapes of the mesh a renderer shows: the weight the entity gives it, else the one of its file.
struct ShapeRow
{
    const scene::ComponentType* type = nullptr;
    std::string name;
    float weight = 0.0f;
    FormRow form;
    scene::Entity number;
    PanelButton revert;
    PanelButton key;
};

// The panel and the entities the code reads and changes.
struct InspectorUi : FormUi
{
    InspectorUi();

    bool built = false;
    float builtFont = 0.0f;
    std::string signature;
    // The registry the rows were made from: once game code reloads, their types are gone.
    std::uint64_t generation = 0;
    std::vector<core::Uuid> shownEntities;

    scene::Entity propertyFilter;
    scene::Entity clearFilter;
    PanelButton collapseAll;
    PanelButton expandAll;
    scene::Entity noMatches;
    std::string filter;
    bool filterDirty = true;
    bool filterHadFocus = false;
    std::string appliedFilter;

    // Above the components: the name and the UUID of an entity, or how many are selected.
    scene::Entity nameIcon;
    scene::Entity nameField;
    scene::Entity nameMark;
    bool naming = false;
    scene::Entity uuidText;
    scene::Entity countText;
    // The name the entity has in its prefab, when it differs.
    std::optional<std::string> prefabName;
    // The prefab the entity comes from, when it does.
    scene::Entity prefabIcon;
    scene::Entity prefabLead;
    scene::Entity prefabTitle;
    scene::Entity prefabTail;
    PanelButton openPrefab;
    PanelButton revertPrefab;
    PanelButton makeLocal;

    std::vector<PropertyRow> rows;
    PanelButton addComponent;

    // The menu of a component, the menu that reverts a value to its prefab's, and the row the
    // colour picker edits.
    scene::Entity componentMenu;
    PanelButton removeComponent;
    std::optional<std::size_t> menuSection;
    scene::Entity revertMenu;
    PanelButton revert;
    std::optional<std::size_t> revertRow;
    bool revertName = false;
    std::optional<std::size_t> colorRow;

    // The instance uniforms of the renderers of the entity, under their fields, as Godot shows its
    // Instance Shader Parameters; those of the shader of each material, read once from its artifact
    // until an import changes materials or shaders.
    std::vector<InstanceRow> instanceRows;
    std::vector<ShapeRow> shapeRows;
    std::vector<NetworkFieldRow> networkRows;
    std::optional<std::size_t> instanceColorRow;
    std::optional<InstanceEdit> instanceEdit;
    std::unordered_map<asset::AssetId, std::vector<asset::ShaderParameter>> instanceUniforms;
    std::uint64_t instanceUniformsRevision = 0;

    // The page shown in place of the entities, and what it is for.
    std::unique_ptr<InspectorPage> page;
    std::string pageKind;
    std::string pageTarget;

    void build(EditorUiKit& kit);
    void filterProperties();
    void answerToolbar();
    [[nodiscard]] std::string signatureOf(const scene::Scene& edited, std::span<const scene::Entity> inspected) const;
    // Forgets what the panel shows, the edits under way ending as they stand.
    void clear(ToolsState& state, scene::Scene& edited);
    void rebuild(ToolsState& state, EditorUiKit& kit, scene::Scene& edited, std::span<const scene::Entity> inspected);
    void buildTop(EditorUiKit& kit, const scene::Scene& edited, std::span<const scene::Entity> inspected);
    // The card of a component, with its menu.
    Section& addComponentSection(EditorUiKit& kit, std::string name, const EntityIcon& look, const scene::ComponentType* type);
    void addProperty(EditorUiKit& kit, Section& section, const scene::ComponentType& type, const reflection::FieldInfo& field,
                     std::optional<std::size_t> element, int group, bool shared);
    void addExtras(EditorUiKit& kit, Section& section, int group);
    // In InstanceParametersUi.cpp.
    [[nodiscard]] const std::vector<asset::ShaderParameter>& instanceUniformsOf(const ToolsState& state, asset::AssetId material);
    [[nodiscard]] std::string instanceSignature(const ToolsState& state, const scene::Scene& edited, std::span<const scene::Entity> inspected);
    void addInstanceParameters(EditorUiKit& kit, ToolsState& state, Section& section, const scene::ComponentType& type, const scene::Scene& edited,
                               scene::Entity active);
    void addNetworkFields(Section& section, const scene::Scene& edited, scene::Entity active);
    void syncNetworkFields(const scene::Scene& edited, scene::Entity active);
    void answerNetworkFields(ToolsState& state, scene::Scene& edited, scene::Entity active);
    void syncInstanceRows(const ToolsState& state, EditorUiKit& kit, const scene::Scene& edited, scene::Entity active);
    // The diamond that puts a key, at the end of the labels, and how it shows whether the field has one at the playhead.
    PanelButton addKeyButton(EditorUiKit& kit, scene::Entity row);
    void syncKeyButton(const ToolsState& state, EditorUiKit& kit, const PanelButton& key, scene::Entity labelBox, core::Uuid entity, std::string_view path,
                       bool shown);
    void answerInstanceRows(ToolsState& state, scene::Scene& edited, scene::Entity active);
    void addBlendShapes(EditorUiKit& kit, const ToolsState& state, Section& section, const scene::ComponentType& type, const scene::Scene& edited,
                        scene::Entity active);
    void syncBlendShapes(const ToolsState& state, EditorUiKit& kit, const scene::Scene& edited, scene::Entity active);
    void answerBlendShapes(ToolsState& state, scene::Scene& edited, scene::Entity active);
    // Keeps the two lists a step of the history goes back to, before the first change of an edit.
    void beginInstanceEdit(ToolsState& state, scene::Scene& edited, const scene::ComponentType& type, scene::Entity active, bool shapes);
    void commitInstanceEdit(ToolsState& state, scene::Scene& edited);

    void sync(ToolsState& state, EditorUiKit& kit, scene::Scene& edited, std::span<const scene::Entity> inspected);
    void syncRow(const ToolsState& state, EditorUiKit& kit, const scene::Scene& edited, std::span<const scene::Entity> inspected, PropertyRow& row,
                 const ui::ElementStyle& style, const scene::Scene* base, scene::Entity prefabEntity, bool editing);
    void fillChoices(const ToolsState& state, const scene::Scene& edited, PropertyRow& row, const void* address, bool mixed);
    void syncExtras(ToolsState& state, EditorUiKit& kit, scene::Scene& edited, scene::Entity active, Section& section,
                    const ui::ElementStyle& style);
    void syncEntityColor(const scene::Scene& edited, std::span<const scene::Entity> inspected);

    void answer(ToolsState& state, EditorUiKit& kit, scene::Scene& edited, std::span<const scene::Entity> inspected);
    void answerRow(ToolsState& state, scene::Scene& edited, std::span<const scene::Entity> inspected, std::size_t index);
    void answerEntityColor(scene::Scene& edited, std::span<const scene::Entity> inspected);
    void answerMenus(ToolsState& state, EditorUiKit& kit, scene::Scene& edited, std::span<const scene::Entity> inspected);
    void beginEdit(const scene::Scene& edited, std::span<const scene::Entity> inspected, PropertyRow& row);
    void commit(ToolsState& state, scene::Scene& edited, PropertyRow& row);
    [[nodiscard]] bool isActive(std::size_t index);

    void update(ToolsState& state, EditorUiKit& kit, scene::Scene& edited, core::Duration delta);
    void updatePage(ToolsState& state, EditorUiKit& kit, scene::Scene& edited, std::string_view kind, core::Duration delta);

    // Writes into the value every inspected entity has, knowing which one is the active entity.
    template <typename Write>
    void each(const scene::Scene& edited, std::span<const scene::Entity> inspected, const PropertyRow& row, const Write& write);
};

} // namespace devex::tools::detail
