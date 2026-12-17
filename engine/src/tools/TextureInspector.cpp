// The page of a texture in the inspector: the image over a checkerboard, with the cells it is cut into
// and the pivot of each sprite, how it imports and how it is cut, applied by Reimport, the sprite
// chosen in the Sprites panel, and the ways to animate its sprites or to paint with them.
#include "InspectorUi.hpp"
#include "EditorLanguage.hpp"
#include "SpriteSheetEditing.hpp"

#include <devex/asset/import/Importer.hpp>
#include <devex/core/Log.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <utility>

namespace devex::tools::detail {
namespace {

using scene::Entity;
using scene::UiRect;
using Button = PanelButton;

struct Choice
{
    const char* option;
    const char* label;
    const char* tooltip;
};

constexpr std::array qualityChoices{
    Choice{"fast", "Fast", "Quick to import, for a first look"},
    Choice{"normal", "Normal", "The balance of import time and image quality"},
    Choice{"high", "High", "Slow to import, for the final images"},
};

constexpr std::array filterChoices{
    Choice{"project", "Project", "As Project Settings > Rendering > Textures says"},
    Choice{"linear", "Linear", "Blends the nearest pixels: smooth images"},
    Choice{"nearest", "Nearest", "Takes the nearest pixel: sharp pixel art"},
};

constexpr std::array spriteModeChoices{
    Choice{"none", "None", "A texture for materials and interfaces only"},
    Choice{"single", "Single", "The whole image is one sprite"},
    Choice{"grid", "Grid", "Cut into cells of the same size, row by row from the top left; empty cells are left out"},
    Choice{"free", "Free", "Rectangles of any size, drawn in the Sprites panel"},
};

// Those of an Aseprite file, of which the first frame is the image of the other modes.
constexpr std::array asepriteModeChoices{
    Choice{"frames", "Frames", "A sprite for each frame and each slice, and an animation for each tag"},
    Choice{"none", "None", "The first frame, as a texture for materials and interfaces only"},
    Choice{"single", "Single", "The first frame is one sprite"},
    Choice{"grid", "Grid", "The first frame, cut into cells of the same size: a sheet of tiles"},
    Choice{"free", "Free", "The first frame, cut into rectangles drawn in the Sprites panel"},
};

constexpr std::array layerChoices{
    Choice{"merged", "Merged", "The visible layers are one image, as Aseprite shows them"},
    Choice{"separate", "Separate", "Each layer has its own sprites and animations: a weapon or clothes that change in the game. "
                                   "The layers of a group stay together."},
};

struct PivotChoice
{
    const char* label;
    math::Vec2 pivot;
};

constexpr std::array pivotChoices{
    PivotChoice{"Center", {0.5f, 0.5f}},     PivotChoice{"Bottom", {0.5f, 0.0f}},
    PivotChoice{"Bottom Left", {0.0f, 0.0f}}, PivotChoice{"Bottom Right", {1.0f, 0.0f}},
    PivotChoice{"Top", {0.5f, 1.0f}},        PivotChoice{"Top Left", {0.0f, 1.0f}},
    PivotChoice{"Left", {0.0f, 0.5f}},       PivotChoice{"Right", {1.0f, 0.5f}},
};

// Lines and pivots drawn over the preview, at most.
constexpr std::uint32_t maxLines = 64;
constexpr std::uint32_t maxPivots = 256;
constexpr std::size_t maxOutlines = 256;

template <std::size_t Count>
[[nodiscard]] std::vector<std::string> labelsOf(const std::array<Choice, Count>& choices)
{
    std::vector<std::string> labels;
    for (const Choice& choice : choices)
    {
        labels.emplace_back(choice.label);
    }
    return labels;
}

// A row of a choice of an option: its list, the choice it shows, and its mark while it waits.
struct ChoiceRow
{
    FormRow row;
    Entity list;
};

// A row of a toggle of an option.
struct ToggleRow
{
    FormRow row;
    Entity toggle;
};

class TexturePage final : public InspectorPage
{
public:
    std::string signature(ToolsState& state) override
    {
        const std::optional<asset::SourceFile> source = state.database->sourceOf(state.selectedAsset);
        if (!source)
        {
            return {};
        }
        m_settings.show(state.selectedAsset);
        m_aseprite = isAseprite(*source);
        const bool highDynamicRange = source->path.ends_with(".hdr");
        const SpriteSheet* const sheet = spriteSheet(state, state.selectedAsset);
        const asset::SpriteSlice* const slice = chosenSlice(sheet);
        return std::format("{}|{}|{}|{}|{}|{}|{}|{}|{}|{}", static_cast<int>(source->status), highDynamicRange, mode(state, highDynamicRange),
                           columns(state), rows(state), source->error, sheet != nullptr ? std::min(sheet->cut.slices.size(), maxOutlines) : 0,
                           slice != nullptr ? slice->key : std::string{}, slice != nullptr && slice->pivot, slice != nullptr && slice->border);
    }

    void build(InspectorUi& ui, ToolsState& state, EditorUiKit& kit) override
    {
        const ThemeColors& colors = themeColors();
        m_toggles.clear();
        m_choices.clear();
        m_lines.clear();
        m_pivots.clear();
        m_ppu = {};
        m_grid = {};
        m_pivotNumbers.clear();
        m_border.clear();
        m_normal = {};
        m_count = {};
        m_outlines.clear();
        m_sliceName = {};
        m_sliceRect.clear();
        m_ownPivot = m_ownBorder = {};
        m_slicePivot.clear();
        m_sliceBorder.clear();
        m_editSprites = m_newFrames = m_newTileset = Button{};
        const asset::AssetInfo* const info = state.database->find(state.selectedAsset);
        const std::optional<asset::SourceFile> source = state.database->sourceOf(state.selectedAsset);
        if (info == nullptr || !source)
        {
            return;
        }
        m_highDynamicRange = source->path.ends_with(".hdr");
        m_mode = mode(state, m_highDynamicRange);
        ui.heading(kit, m_highDynamicRange ? icons::Mountain : icons::Image, m_highDynamicRange ? colors.environment : colors.texture,
                   info->name, source->path);
        if (source->status == asset::ImportStatus::Importing)
        {
            ui.note(nullptr, "Importing...");
        }
        else if (source->status == asset::ImportStatus::Failed)
        {
            ui.note(nullptr, "The file could not be imported.", "error");
            ui.note(nullptr, source->error, "dim", 3.0f);
        }

        // The image over a checkerboard, which shows what is transparent, with the cells and the
        // pivots of its sprites.
        m_preview = ui.add(ui.content, "Preview", rects::wide(1.0f));
        const UiRect corner{.anchorMin = {0.0f, 0.0f}, .anchorMax = {0.0f, 0.0f}, .offsetMin = {0.0f, 0.0f}, .offsetMax = {1.0f, 1.0f}};
        m_checker = ui.add(m_preview, "Checker", corner);
        ui.scene().add<scene::UiImage>(m_checker, scene::UiImage{.texture = kit.checker(), .raycastTarget = false});
        m_image = ui.add(m_preview, "Image", corner);
        ui.scene().add<scene::UiImage>(m_image, scene::UiImage{.texture = state.selectedAsset, .raycastTarget = false});
        const math::Vec4 line = linearColor(math::Vec4(colors.accent.x, colors.accent.y, colors.accent.z, 0.8f));
        const std::uint32_t across = m_mode == "grid" ? std::min(columns(state), maxLines) : 1;
        const std::uint32_t down = m_mode == "grid" ? std::min(rows(state), maxLines) : 1;
        const SpriteSheet* const sheet = openedSheet(state, state.selectedAsset);
        if ((m_mode == "frames" || m_mode == "free") && sheet != nullptr)
        {
            for (std::size_t index = 0; index < std::min(sheet->cut.slices.size(), maxOutlines); ++index)
            {
                const Entity made = ui.add(m_preview, "Outline", corner);
                ui.scene().add<scene::UiLine>(made, scene::UiLine{.width = 1.0f, .color = line, .closed = true});
                m_outlines.push_back(made);
            }
        }
        else if (m_mode != "none")
        {
            // The edges of the cells, the outer ones included.
            for (std::uint32_t index = 0; index < across + 1 + down + 1; ++index)
            {
                const Entity made = ui.add(m_preview, "Line", corner);
                ui.scene().add<scene::UiImage>(made, scene::UiImage{.color = line, .raycastTarget = false});
                m_lines.push_back(made);
            }
            if (across * down <= maxPivots)
            {
                for (std::uint32_t index = 0; index < across * down; ++index)
                {
                    const Entity made = ui.add(m_preview, "Pivot", corner);
                    ui.scene().add<scene::UiImage>(made, scene::UiImage{.color = line, .cornerRadius = 4.0f, .raycastTarget = false});
                    m_pivots.push_back(made);
                }
            }
        }
        m_size = ui.note(nullptr, "");
        if (const asset::SpriteSlice* const slice = chosenSlice(sheet))
        {
            buildSlice(ui, kit, *slice);
        }

        Section& import = ui.card(kit, "Import");
        if (!m_highDynamicRange)
        {
            ui.addGroup(import, "Source");
            addToggle(ui, import, "Color", "srgb", true, "Colors encoded in sRGB, as images are; off for data such as masks and color tables");
            addToggle(ui, import, "Normal map", "normal_map", false,
                      "Tangent-space normals: only X and Y are kept, and mip levels are normalized again");
        }
        ui.addGroup(import, "Mipmaps");
        addToggle(ui, import, "Mipmaps", "mipmaps", true,
                  "Smaller copies of the image for far away surfaces: no shimmering, a third more memory");
        if (!m_highDynamicRange)
        {
            ui.addGroup(import, "Compression");
            addToggle(ui, import, "Compress", "compress", true,
                      "BC7 on the GPU: a quarter of the memory, slower to import. Pixel art keeps its pixels exactly without it.");
            addChoice(ui, import, "Quality", "quality", qualityChoices, "normal");
        }
        ui.addGroup(import, "Filtering");
        addChoice(ui, import, "Filter", "filter", filterChoices, "linear");

        if (!m_highDynamicRange)
        {
            Section& sprites = ui.card(kit, "Sprites");
            ui.addGroup(sprites, "Slicing");
            if (m_aseprite)
            {
                addChoice(ui, sprites, "Mode", "sprite_mode", asepriteModeChoices, "frames");
                if (m_mode == "frames")
                {
                    addChoice(ui, sprites, "Image layers", "layers", layerChoices, "merged");
                    addToggle(ui, sprites, "Trim", "trim", false,
                              "Leaves out the clear pixels around each frame, for a smaller texture. The pivots follow, so that nothing moves.");
                }
                addToggle(ui, sprites, "Hidden layers", "hidden_layers", false, "Shows the layers that are hidden in Aseprite too");
            }
            else
            {
                addChoice(ui, sprites, "Mode", "sprite_mode", spriteModeChoices, "none");
            }
            if (m_mode != "frames")
            {
                m_editSprites = ui.action(kit, ui.actions(&sprites), Icon::Scissors, "Edit the Sprites");
                ui.tooltip(m_editSprites.entity, "Opens the Sprites panel, where they are drawn, moved and found in the image");
            }
            if (m_mode != "none")
            {
                m_ppuRow = ui.formRow(sprites, "Pixels per unit");
                const std::array<std::string_view, 1> one{""};
                m_ppu = ui.numbers(m_ppuRow.editor, one, {.minValue = 0.01f, .maxValue = 100000.0f, .dragSpeed = 0.5f, .decimals = 2}).front();
                ui.tooltip(m_ppuRow.editor, "How many pixels make a meter of the world");
                if (m_mode == "grid")
                {
                    m_gridRow = ui.formRow(sprites, "Columns and rows");
                    const std::array<std::string_view, 2> letters{"c", "r"};
                    const std::vector<Entity> made =
                        ui.numbers(m_gridRow.editor, letters, {.minValue = 1.0f, .maxValue = 1024.0f, .step = 1.0f, .dragSpeed = 0.1f, .decimals = 0});
                    m_grid = {made[0], made[1]};
                    ui.tooltip(m_gridRow.editor, "How many cells across and down the image is cut into");
                }
                ui.addGroup(sprites, "Pivot");
                m_pivotRow = ui.formRow(sprites, "Pivot");
                std::vector<std::string> presets;
                for (const PivotChoice& choice : pivotChoices)
                {
                    presets.emplace_back(choice.label);
                }
                m_pivotPreset = ui.choice(m_pivotRow.editor, std::move(presets));
                ui.tooltip(m_pivotRow.editor, "Where the entity stands on each sprite: the point it turns around and is placed by");
                const FormRow custom = ui.formRow(sprites, "");
                const std::array<std::string_view, 2> axes{"x", "y"};
                m_pivotNumbers = ui.numbers(custom.editor, axes, {.dragSpeed = 0.01f, .decimals = 2});
                if (m_mode != "frames")
                {
                    ui.addGroup(sprites, "Border");
                    m_borderRow = ui.formRow(sprites, "Border");
                    m_border = ui.numbers(m_borderRow.editor, borderSides, borderNumbers());
                    ui.tooltip(m_borderRow.editor, "Pixels kept at their size by sliced and tiled sprites: left, bottom, right, top");
                }
                ui.addGroup(sprites, "Lighting");
                m_normalRow = ui.formRow(sprites, "Normal Map");
                m_normal = ui.choice(m_normalRow.editor);
                const math::Vec4 accent = linearColor(colors.accent);
                ui.scene().add<scene::UiDropTarget>(m_normal, scene::UiDropTarget{.accepts = {"asset:texture"},
                                                                                  .highlightColor = math::Vec4{accent.x, accent.y, accent.z, 0.35f}});
                ui.tooltip(m_normalRow.editor, "The normal map the 2D lights read on the sprites of this texture, laid out as it; "
                                               "import it with Normal map on");
            }
        }
        m_footer = importFooter(ui, kit);

        if (!m_highDynamicRange && m_mode != "none")
        {
            m_count = ui.note(nullptr, "", "dim", 2.0f);
            const Entity row = ui.actions(nullptr);
            // An Aseprite file has its own animations.
            if (m_mode != "frames")
            {
                m_newFrames = ui.action(kit, row, Icon::Clapperboard, "New Sprite Frames");
                ui.tooltip(m_newFrames.entity, "Sprite frames beside the texture, with one animation of all its sprites");
            }
            m_newTileset = ui.action(kit, row, Icon::Grid, "New Tileset");
            ui.tooltip(m_newTileset.entity, "A tileset beside the texture, with a tile for each of its sprites");
        }
    }

    void sync(InspectorUi& ui, ToolsState& state, EditorUiKit& kit) override
    {
        const std::optional<asset::SourceFile> source = state.database->sourceOf(state.selectedAsset);
        if (!source || !m_preview.isValid())
        {
            return;
        }
        syncPreview(ui, state);
        for (const auto& [key, entry] : m_toggles)
        {
            ui.setToggle(entry.toggle, m_settings.boolean(state, key, entry.fallback));
            ui.scene().get<UiRect>(entry.row.mark).visible = m_settings.waits(key);
        }
        for (const auto& [key, entry] : m_choices)
        {
            const std::string current = key == "sprite_mode" ? m_mode : m_settings.text(state, key, entry.fallback);
            const auto chosen = std::ranges::find_if(entry.choices, [&](const Choice& choice) { return current == choice.option; });
            scene::UiDropdown& dropdown = ui.scene().get<scene::UiDropdown>(entry.list);
            dropdown.selected = chosen != entry.choices.end() ? static_cast<std::int32_t>(chosen - entry.choices.begin()) : -1;
            dropdown.placeholder = current;
            ui.tooltip(entry.list, chosen != entry.choices.end() ? chosen->tooltip : "");
            ui.scene().get<UiRect>(entry.row.mark).visible = m_settings.waits(key) || (key == "sprite_mode" && sheetWaits(state));
        }
        const ui::UiWorld& world = ui.panel.world();
        const auto number = [&](Entity box, float value) {
            if (box.isValid() && world.editedField() != box && world.held() != box)
            {
                ui.scene().get<scene::UiNumberField>(box).value = value;
            }
        };
        if (m_ppu.isValid())
        {
            number(m_ppu, static_cast<float>(m_settings.number(state, "pixels_per_unit", 100.0)));
            ui.scene().get<UiRect>(m_ppuRow.mark).visible = m_settings.waits("pixels_per_unit");
            const math::Vec4 pivot = m_settings.vector(state, "pivot", math::Vec4{0.5f, 0.5f, 0.0f, 0.0f});
            number(m_pivotNumbers[0], pivot.x);
            number(m_pivotNumbers[1], pivot.y);
            const auto preset = std::ranges::find_if(pivotChoices, [&](const PivotChoice& choice) {
                return choice.pivot == math::Vec2{pivot.x, pivot.y};
            });
            scene::UiDropdown& presets = ui.scene().get<scene::UiDropdown>(m_pivotPreset);
            presets.selected = preset != pivotChoices.end() ? static_cast<std::int32_t>(preset - pivotChoices.begin()) : -1;
            presets.placeholder = "Custom";
            ui.scene().get<UiRect>(m_pivotRow.mark).visible = m_settings.waits("pivot");
            if (!m_border.empty())
            {
                const math::Vec4 border = m_settings.vector(state, "border", math::Vec4{0.0f});
                for (std::size_t index = 0; index < m_border.size(); ++index)
                {
                    number(m_border[index], border[static_cast<math::Vec4::length_type>(index)]);
                }
                ui.scene().get<UiRect>(m_borderRow.mark).visible = m_settings.waits("border");
            }
            fillNormalChoice(ui, state);
            ui.scene().get<UiRect>(m_normalRow.mark).visible = m_settings.waits("normal_texture");
        }
        if (m_grid[0].isValid())
        {
            number(m_grid[0], static_cast<float>(columns(state)));
            number(m_grid[1], static_cast<float>(rows(state)));
            ui.scene().get<UiRect>(m_gridRow.mark).visible = m_settings.waits("columns") || m_settings.waits("rows");
        }
        if (m_count.isValid())
        {
            std::size_t sprites = 0;
            for (const asset::AssetId id : source->assets)
            {
                const asset::AssetInfo* const sprite = state.database->find(id);
                sprites += sprite != nullptr && sprite->type == asset::AssetType::Sprite ? 1 : 0;
            }
            ui.scene().get<scene::UiText>(m_count).text =
                editorFormat("{} {}, under the texture in the FileSystem: drag one into the view or onto a SpriteRenderer.", sprites,
                            sprites == 1 ? "sprite" : "sprites");
            if (m_newFrames.entity.isValid())
            {
                ui.enable(m_newFrames, sprites > 0);
            }
            ui.enable(m_newTileset, sprites > 0);
        }
        syncSlice(ui, openedSheet(state, state.selectedAsset));
        syncImportFooter(ui, kit, m_footer, m_settings, sheetWaits(state) ? 1 : 0);
    }

    void answer(InspectorUi& ui, ToolsState& state, EditorUiKit&) override
    {
        const std::optional<asset::SourceFile> source = state.database->sourceOf(state.selectedAsset);
        if (!source || !m_preview.isValid())
        {
            return;
        }
        const ui::UiWorld& world = ui.panel.world();
        for (const auto& [key, entry] : m_toggles)
        {
            if (world.wasChanged(entry.toggle))
            {
                m_settings.set(state, key, ui.scene().get<scene::UiToggle>(entry.toggle).value);
            }
        }
        for (const auto& [key, entry] : m_choices)
        {
            const std::int32_t selected = ui.scene().get<scene::UiDropdown>(entry.list).selected;
            if (!world.wasChanged(entry.list) || selected < 0 || static_cast<std::size_t>(selected) >= entry.choices.size())
            {
                continue;
            }
            const std::string chosen = entry.choices[static_cast<std::size_t>(selected)].option;
            SpriteSheet* const sheet = key == "sprite_mode" ? spriteSheet(state, state.selectedAsset) : nullptr;
            if (sheet != nullptr)
            {
                // What was drawn is for the Free mode alone, which starts from the sprites there.
                revertSheet(*sheet);
                if (chosen == "free")
                {
                    openSpriteSheet(state, state.selectedAsset);
                }
                if (chosen == "free" && !sheet->locked)
                {
                    cutByHand(*sheet);
                    m_settings.forget(key);
                    continue;
                }
            }
            m_settings.set(state, key, chosen);
        }
        if (m_editSprites.entity.isValid() && world.wasClicked(m_editSprites.entity))
        {
            openSpriteSheet(state, state.selectedAsset);
        }
        if (SpriteSheet* const sheet = spriteSheet(state, state.selectedAsset))
        {
            answerSlice(ui, *sheet);
        }
        const auto value = [&](Entity box) { return ui.scene().get<scene::UiNumberField>(box).value; };
        if (m_ppu.isValid() && world.wasChanged(m_ppu) && value(m_ppu) > 0.0f)
        {
            m_settings.set(state, "pixels_per_unit", static_cast<double>(value(m_ppu)));
        }
        if (m_grid[0].isValid())
        {
            if (world.wasChanged(m_grid[0]))
            {
                m_settings.set(state, "columns", static_cast<std::int64_t>(std::max(value(m_grid[0]), 1.0f)));
            }
            if (world.wasChanged(m_grid[1]))
            {
                m_settings.set(state, "rows", static_cast<std::int64_t>(std::max(value(m_grid[1]), 1.0f)));
            }
        }
        if (m_ppu.isValid())
        {
            if (world.wasChanged(m_pivotPreset))
            {
                const std::int32_t selected = ui.scene().get<scene::UiDropdown>(m_pivotPreset).selected;
                if (selected >= 0 && static_cast<std::size_t>(selected) < pivotChoices.size())
                {
                    m_settings.set(state, "pivot", vectorValue(&pivotChoices[static_cast<std::size_t>(selected)].pivot.x, 2));
                }
            }
            if (world.wasChanged(m_pivotNumbers[0]) || world.wasChanged(m_pivotNumbers[1]))
            {
                const std::array<float, 2> pivot{value(m_pivotNumbers[0]), value(m_pivotNumbers[1])};
                m_settings.set(state, "pivot", vectorValue(pivot.data(), 2));
            }
            if (std::ranges::any_of(m_border, [&](Entity box) { return world.wasChanged(box); }))
            {
                std::array<float, 4> border{};
                for (std::size_t index = 0; index < border.size(); ++index)
                {
                    border[index] = std::max(value(m_border[index]), 0.0f);
                }
                m_settings.set(state, "border", vectorValue(border.data(), 4));
            }
            if (world.wasChanged(m_normal))
            {
                const std::int32_t selected = ui.scene().get<scene::UiDropdown>(m_normal).selected;
                if (selected >= 0 && static_cast<std::size_t>(selected) < m_normals.size())
                {
                    setNormal(state, m_normals[static_cast<std::size_t>(selected)]);
                }
            }
            if (world.wasDropped(m_normal) && world.dropped() != nullptr)
            {
                if (const std::optional<core::Uuid> uuid = core::Uuid::parse(world.dropped()->data))
                {
                    setNormal(state, asset::AssetId{*uuid});
                }
            }
        }
        // What the Sprites panel draws goes with the rest.
        SpriteSheet* const sheet = spriteSheet(state, state.selectedAsset);
        const bool drawn = sheet != nullptr && sheetWaits(state) && world.wasClicked(m_footer.reimport.entity);
        if (drawn)
        {
            m_settings.set(state, "sprite_mode", std::string("free"));
            m_settings.set(state, "slices", asset::writeSpriteSlices(sheet->cut.slices));
        }
        else if (sheet != nullptr && world.wasClicked(m_footer.revert.entity))
        {
            revertSheet(*sheet);
        }
        answerImportFooter(ui, state, m_footer, m_settings);
        if (drawn && m_settings.waiting() == 0)
        {
            sheet->saved = sheet->cut;
        }

        const std::string folder = source->path.substr(0, source->path.find_last_of('/'));
        if (m_newFrames.entity.isValid() && world.wasClicked(m_newFrames.entity))
        {
            if (core::Result<std::filesystem::path> created = createSpriteFramesFile(state, folder, state.selectedAsset); !created)
            {
                DEVEX_LOG_ERROR("Cannot create the sprite frames: {}", created.error());
            }
        }
        else if (m_newTileset.entity.isValid() && world.wasClicked(m_newTileset.entity))
        {
            if (core::Result<std::filesystem::path> created = createTilesetFile(state, folder, state.selectedAsset); !created)
            {
                DEVEX_LOG_ERROR("Cannot create the tileset: {}", created.error());
            }
        }
    }

private:
    struct ToggleEntry
    {
        FormRow row;
        Entity toggle;
        bool fallback = false;
    };
    struct ChoiceEntry
    {
        FormRow row;
        Entity list;
        std::span<const Choice> choices;
        std::string fallback;
    };

    // The normal map of the sprites, as the import option names it.
    [[nodiscard]] asset::AssetId normal(const ToolsState& state) const
    {
        const std::optional<serialization::TextValue> value = m_settings.value(state, "normal_texture");
        const serialization::TextCall* const call = value ? serialization::asCall(*value, "asset") : nullptr;
        const std::string* const text =
            call != nullptr && call->arguments.size() == 1 ? serialization::asString(call->arguments.front()) : nullptr;
        const std::optional<core::Uuid> uuid = text != nullptr ? core::Uuid::parse(*text) : std::nullopt;
        return uuid ? asset::AssetId{*uuid} : asset::AssetId{};
    }

    void setNormal(const ToolsState& state, asset::AssetId texture)
    {
        m_settings.set(state, "normal_texture",
                       serialization::makeCall("asset", {serialization::TextValue(texture.isValid() ? texture.uuid.toString() : std::string())}));
    }

    // None, then every other texture while the list may open; the one chosen otherwise.
    void fillNormalChoice(InspectorUi& ui, const ToolsState& state)
    {
        const ui::UiWorld& world = ui.panel.world();
        const asset::AssetId current = normal(state);
        const bool full = world.hovered() == m_normal || world.focused() == m_normal || world.listedDropdown() == m_normal;
        m_normals.assign(1, asset::AssetId{});
        if (full)
        {
            for (const asset::AssetInfo& info : state.database->assets(asset::AssetType::Texture))
            {
                if (info.id != state.selectedAsset)
                {
                    m_normals.push_back(info.id);
                }
            }
        }
        else if (current.isValid())
        {
            m_normals.push_back(current);
        }
        std::vector<std::string> options;
        std::int32_t selected = -1;
        for (const asset::AssetId texture : m_normals)
        {
            selected = texture == current ? static_cast<std::int32_t>(options.size()) : selected;
            options.push_back(assetLabel(state, texture));
        }
        scene::UiDropdown& dropdown = ui.scene().get<scene::UiDropdown>(m_normal);
        if (dropdown.options != options)
        {
            dropdown.options = std::move(options);
        }
        dropdown.selected = selected;
        dropdown.placeholder = assetLabel(state, current);
    }

    [[nodiscard]] static bool isAseprite(const asset::SourceFile& source)
    {
        return source.path.ends_with(".aseprite") || source.path.ends_with(".ase");
    }

    [[nodiscard]] std::string mode(const ToolsState& state, bool highDynamicRange) const
    {
        if (highDynamicRange)
        {
            return "none";
        }
        // What is drawn and not applied makes it free.
        return sheetWaits(state) ? std::string("free") : m_settings.text(state, "sprite_mode", m_aseprite ? "frames" : "none");
    }

    // Whether sprites drawn by hand wait to be applied.
    [[nodiscard]] static bool sheetWaits(const ToolsState& state)
    {
        const SpriteSheet* const sheet = openedSheet(state, state.selectedAsset);
        return sheet != nullptr && sheet->changed() && sheet->cut.free;
    }

    // The sprite chosen in the Sprites panel, when it may be edited.
    [[nodiscard]] static const asset::SpriteSlice* chosenSlice(const SpriteSheet* sheet)
    {
        return sheet != nullptr && !sheet->locked ? sheet->find(sheet->selected) : nullptr;
    }

    void buildSlice(InspectorUi& ui, EditorUiKit& kit, const asset::SpriteSlice& slice)
    {
        Section& card = ui.card(kit, "Sprite", EntityIcon{icons::Scissors, themeColors().texture});
        const FormRow nameRow = ui.formRow(card, "Name");
        m_sliceName = ui.textField(nameRow.editor);
        ui.tooltip(nameRow.editor, "What the sprite is called in the FileSystem; moved or renamed, it stays the one the scenes show");
        const scene::UiNumberField pixels{.minValue = 0.0f, .maxValue = 16384.0f, .step = 1.0f, .dragSpeed = 0.1f, .decimals = 0};
        scene::UiNumberField size = pixels;
        size.minValue = 1.0f;
        const std::array<std::string_view, 2> axes{"x", "y"};
        const std::array<std::string_view, 2> sides{"w", "h"};
        m_sliceRect = ui.numbers(ui.formRow(card, "Position").editor, axes, pixels);
        std::ranges::copy(ui.numbers(ui.formRow(card, "Size").editor, sides, size), std::back_inserter(m_sliceRect));
        const FormRow pivotRow = ui.formRow(card, "Own pivot");
        m_ownPivot = ui.toggle(pivotRow.editor);
        ui.tooltip(pivotRow.editor, "A pivot for this sprite, rather than the one of the texture");
        if (slice.pivot)
        {
            m_slicePivot = ui.numbers(ui.formRow(card, "Pivot").editor, axes, {.dragSpeed = 0.01f, .decimals = 2});
        }
        const FormRow borderRow = ui.formRow(card, "Own border");
        m_ownBorder = ui.toggle(borderRow.editor);
        ui.tooltip(borderRow.editor, "A border for this sprite, rather than the one of the texture");
        if (slice.border)
        {
            m_sliceBorder = ui.numbers(ui.formRow(card, "Border").editor, borderSides, borderNumbers());
        }
    }

    void syncSlice(InspectorUi& ui, const SpriteSheet* sheet)
    {
        const asset::SpriteSlice* const slice = m_sliceName.isValid() ? chosenSlice(sheet) : nullptr;
        if (slice == nullptr)
        {
            return;
        }
        ui.setText(m_sliceName, slice->name);
        const std::array<std::uint32_t, 4> rect{slice->rect.x, slice->rect.y, slice->rect.width, slice->rect.height};
        for (std::size_t index = 0; index < rect.size(); ++index)
        {
            ui.setNumber(m_sliceRect[index], static_cast<float>(rect[index]));
        }
        ui.setToggle(m_ownPivot, slice->pivot.has_value());
        ui.setToggle(m_ownBorder, slice->border.has_value());
        for (std::size_t index = 0; slice->pivot && index < m_slicePivot.size(); ++index)
        {
            ui.setNumber(m_slicePivot[index], (*slice->pivot)[static_cast<math::Vec2::length_type>(index)]);
        }
        for (std::size_t index = 0; slice->border && index < m_sliceBorder.size(); ++index)
        {
            ui.setNumber(m_sliceBorder[index], (*slice->border)[static_cast<math::Vec4::length_type>(index)]);
        }
    }

    void answerSlice(InspectorUi& ui, SpriteSheet& sheet)
    {
        const ui::UiWorld& world = ui.panel.world();
        const std::string key = sheet.selected;
        // The name, once the field is left, even for another sprite.
        if (m_sliceName.isValid() && world.editedField() == m_sliceName)
        {
            m_naming = std::pair(key, ui.scene().get<scene::UiText>(m_sliceName).text);
        }
        else if (const std::optional<std::pair<std::string, std::string>> named = std::exchange(m_naming, std::nullopt);
                 named && !ui.panel.input().cancelPressed)
        {
            renameSlice(sheet, named->first, named->second);
            return;
        }
        const auto found = std::ranges::find(sheet.cut.slices, key, &asset::SpriteSlice::key);
        if (!m_sliceName.isValid() || sheet.locked || found == sheet.cut.slices.end())
        {
            m_numbering = false;
            return;
        }
        if (world.wasChanged(m_ownPivot) || world.wasChanged(m_ownBorder))
        {
            beginSheetEdit(sheet);
            asset::SpriteSlice& slice = *std::ranges::find(sheet.cut.slices, key, &asset::SpriteSlice::key);
            if (world.wasChanged(m_ownPivot))
            {
                slice.pivot = slice.pivot ? std::nullopt : std::optional(math::Vec2{value(ui, m_pivotNumbers, 0, 0.5f), value(ui, m_pivotNumbers, 1, 0.5f)});
            }
            else
            {
                slice.border = slice.border ? std::nullopt : std::optional(math::Vec4{0.0f});
            }
            return;
        }
        // A number that is dragged is one step.
        const auto changed = [&](const std::vector<Entity>& boxes) { return std::ranges::any_of(boxes, [&](Entity box) { return world.wasChanged(box); }); };
        const bool moved = changed(m_sliceRect);
        const bool turned = changed(m_slicePivot);
        const bool bordered = changed(m_sliceBorder);
        if (moved || turned || bordered)
        {
            if (!std::exchange(m_numbering, true))
            {
                beginSheetEdit(sheet);
            }
            asset::SpriteSlice& slice = *std::ranges::find(sheet.cut.slices, key, &asset::SpriteSlice::key);
            if (moved)
            {
                const auto pixels = [&](std::size_t index) { return static_cast<std::uint32_t>(std::lround(std::max(value(ui, m_sliceRect, index, 0.0f), 0.0f))); };
                slice.rect = moveInside({.x = 0, .y = 0, .width = pixels(2), .height = pixels(3)}, pixels(0), pixels(1), sheet.size);
            }
            if (turned)
            {
                slice.pivot = math::Vec2{value(ui, m_slicePivot, 0, 0.5f), value(ui, m_slicePivot, 1, 0.5f)};
            }
            if (bordered)
            {
                // No wider than the sprite: its sides would cross.
                const math::Vec2 size{static_cast<float>(slice.rect.width), static_cast<float>(slice.rect.height)};
                const auto side = [&](std::size_t index, float room) { return std::clamp(std::round(value(ui, m_sliceBorder, index, 0.0f)), 0.0f, std::max(room, 0.0f)); };
                const float left = side(0, size.x);
                const float bottom = side(1, size.y);
                slice.border = math::Vec4{left, bottom, side(2, size.x - left), side(3, size.y - bottom)};
            }
        }
        if (m_numbering && !world.held().isValid() && !world.isEditing())
        {
            m_numbering = false;
            endSheetEdit(sheet);
        }
    }

    [[nodiscard]] static float value(InspectorUi& ui, const std::vector<Entity>& boxes, std::size_t index, float fallback)
    {
        return index < boxes.size() ? ui.scene().get<scene::UiNumberField>(boxes[index]).value : fallback;
    }
    [[nodiscard]] std::uint32_t columns(const ToolsState& state) const
    {
        return static_cast<std::uint32_t>(std::max(m_settings.number(state, "columns", 1.0), 1.0));
    }
    [[nodiscard]] std::uint32_t rows(const ToolsState& state) const
    {
        return static_cast<std::uint32_t>(std::max(m_settings.number(state, "rows", 1.0), 1.0));
    }

    void addToggle(InspectorUi& ui, Section& section, const char* label, std::string key, bool fallback, const char* tooltip)
    {
        const FormRow row = ui.formRow(section, label);
        ui.tooltip(row.editor, tooltip);
        m_toggles.emplace_back(std::move(key), ToggleEntry{.row = row, .toggle = ui.toggle(row.editor), .fallback = fallback});
    }

    template <std::size_t Count>
    void addChoice(InspectorUi& ui, Section& section, const char* label, std::string key, const std::array<Choice, Count>& choices,
                   std::string fallback)
    {
        const FormRow row = ui.formRow(section, label);
        m_choices.emplace_back(std::move(key), ChoiceEntry{.row = row,
                                                           .list = ui.choice(row.editor, labelsOf(choices)),
                                                           .choices = std::span<const Choice>(choices),
                                                           .fallback = std::move(fallback)});
    }

    // The image as large as the panel allows, whole pixels when it can, no taller than a few lines.
    void syncPreview(InspectorUi& ui, const ToolsState& state)
    {
        // Asking for the texture loads it; its size is known once it has.
        const bool requested = state.textures && state.textures(state.selectedAsset).isValid();
        const math::Extent2D size = state.textureSizes ? state.textureSizes(state.selectedAsset) : math::Extent2D{};
        const bool loaded = requested && size.width > 0 && size.height > 0;
        UiRect& preview = ui.scene().get<UiRect>(m_preview);
        preview.visible = loaded;
        std::string caption = loaded ? editorFormat("{} x {} pixels", size.width, size.height) : std::string("Loading the preview...");
        if (ui.scene().get<scene::UiText>(m_size).text != caption)
        {
            ui.scene().get<scene::UiText>(m_size).text = std::move(caption);
        }
        if (!loaded)
        {
            return;
        }
        const auto width = static_cast<float>(size.width);
        const auto height = static_cast<float>(size.height);
        const float available = std::max(ui.panel.size().x - ui.font * 0.6f - 8.0f, 1.0f);
        const float scale = std::min({available / width, ui.font * 16.0f / height, std::max(1.0f, std::floor(available / width))});
        const math::Vec2 extent{width * scale, height * scale};
        const math::Vec2 origin{std::floor((available - extent.x) * 0.5f), 0.0f};
        preview.offsetMax.y = preview.offsetMin.y + extent.y;
        const auto place = [&](Entity entity, math::Vec2 min, math::Vec2 max) {
            UiRect& rect = ui.scene().get<UiRect>(entity);
            rect.offsetMin = origin + min;
            rect.offsetMax = origin + max;
        };
        place(m_checker, math::Vec2{0.0f}, extent);
        place(m_image, math::Vec2{0.0f}, extent);
        if (const SpriteSheet* const sheet = openedSheet(state, state.selectedAsset); sheet != nullptr)
        {
            for (std::size_t index = 0; index < std::min(m_outlines.size(), sheet->cut.slices.size()); ++index)
            {
                const asset::PixelRect& rect = sheet->cut.slices[index].rect;
                const math::Vec2 low = math::Vec2{static_cast<float>(rect.x), static_cast<float>(rect.y)} * scale;
                const math::Vec2 area = math::Vec2{static_cast<float>(rect.width), static_cast<float>(rect.height)} * scale;
                place(m_outlines[index], low, low + area);
                ui.scene().get<scene::UiLine>(m_outlines[index]).points = {{0.0f, 0.0f}, {area.x, 0.0f}, area, {0.0f, area.y}};
            }
        }
        if (m_lines.empty())
        {
            return;
        }
        const std::uint32_t across = m_mode == "grid" ? std::min(columns(state), maxLines) : 1;
        const std::uint32_t down = m_mode == "grid" ? std::min(rows(state), maxLines) : 1;
        const float cellWidth = m_mode == "grid" ? static_cast<float>(size.width / std::max(columns(state), 1u)) * scale : extent.x;
        const float cellHeight = m_mode == "grid" ? static_cast<float>(size.height / std::max(rows(state), 1u)) * scale : extent.y;
        std::size_t next = 0;
        for (std::uint32_t column = 0; column <= across && next < m_lines.size(); ++column, ++next)
        {
            const float x = std::min(static_cast<float>(column) * cellWidth, extent.x - 1.0f);
            place(m_lines[next], math::Vec2{x, 0.0f}, math::Vec2{x + 1.0f, std::min(static_cast<float>(down) * cellHeight, extent.y)});
        }
        for (std::uint32_t row = 0; row <= down && next < m_lines.size(); ++row, ++next)
        {
            const float y = std::min(static_cast<float>(row) * cellHeight, extent.y - 1.0f);
            place(m_lines[next], math::Vec2{0.0f, y}, math::Vec2{std::min(static_cast<float>(across) * cellWidth, extent.x), y + 1.0f});
        }
        // The pivot of each sprite, from the bottom left of its cell.
        const math::Vec4 pivot = m_settings.vector(state, "pivot", math::Vec4{0.5f, 0.5f, 0.0f, 0.0f});
        for (std::size_t index = 0; index < m_pivots.size(); ++index)
        {
            const auto column = static_cast<float>(index % across);
            const auto row = static_cast<float>(index / across);
            const math::Vec2 at{(column + pivot.x) * cellWidth, (row + 1.0f - pivot.y) * cellHeight};
            place(m_pivots[index], at - math::Vec2{3.0f}, at + math::Vec2{3.0f});
        }
    }

    static constexpr std::array<std::string_view, 4> borderSides{"l", "b", "r", "t"};
    [[nodiscard]] static scene::UiNumberField borderNumbers()
    {
        return {.minValue = 0.0f, .maxValue = 100000.0f, .step = 1.0f, .dragSpeed = 0.2f, .decimals = 0};
    }

    ImportSettings m_settings;
    bool m_highDynamicRange = false;
    bool m_aseprite = false;
    std::string m_mode;
    Entity m_preview;
    Entity m_checker;
    Entity m_image;
    std::vector<Entity> m_lines;
    std::vector<Entity> m_pivots;
    std::vector<Entity> m_outlines;
    Entity m_size;
    std::vector<std::pair<std::string, ToggleEntry>> m_toggles;
    std::vector<std::pair<std::string, ChoiceEntry>> m_choices;
    FormRow m_ppuRow;
    Entity m_ppu;
    FormRow m_gridRow;
    std::array<Entity, 2> m_grid{};
    FormRow m_pivotRow;
    Entity m_pivotPreset;
    std::vector<Entity> m_pivotNumbers;
    FormRow m_borderRow;
    FormRow m_normalRow;
    Entity m_normal;
    std::vector<asset::AssetId> m_normals;
    std::vector<Entity> m_border;
    ImportFooter m_footer;
    Entity m_count;
    Button m_editSprites;
    Button m_newFrames;
    Button m_newTileset;
    // The sprite chosen in the Sprites panel: its position then its size, and its own pivot and border when it has them.
    Entity m_sliceName;
    // The sprite whose name is typed, and what is typed.
    std::optional<std::pair<std::string, std::string>> m_naming;
    std::vector<Entity> m_sliceRect;
    bool m_numbering = false;
    Entity m_ownPivot;
    std::vector<Entity> m_slicePivot;
    Entity m_ownBorder;
    std::vector<Entity> m_sliceBorder;
};

} // namespace

std::unique_ptr<InspectorPage> makeTexturePage()
{
    return std::make_unique<TexturePage>();
}

} // namespace devex::tools::detail
