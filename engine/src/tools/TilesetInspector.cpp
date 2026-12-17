// The page of a tileset in the inspector: its tiles as a palette, which sprites dropped from FileSystem
// join, the tile chosen: its sprite, its collision, its data and the frames that animate it, and the
// terrain sets, whose terrains are painted on the middle, the sides and the corners of the tiles of
// the palette, as Godot paints them. Saved once a change is over.
#include "InspectorUi.hpp"
#include "EditorLanguage.hpp"
#include "TileCollisionEditor.hpp"

#include <devex/asset/Artifact.hpp>
#include <devex/asset/import/TilesetFile.hpp>
#include <devex/core/File.hpp>
#include <devex/core/Log.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/SceneSerializer.hpp>
#include <devex/scene/SpriteComponents.hpp>

#include <algorithm>
#include <array>
#include <cfloat>
#include <format>
#include <span>
#include <string>
#include <system_error>
#include <tuple>
#include <utility>

namespace devex::tools::detail {
namespace {

using scene::Entity;
using Button = PanelButton;

struct CollisionChoice
{
    asset::TileCollision collision;
    const char* label;
    const char* tooltip;
};

constexpr std::array collisionChoices{
    CollisionChoice{asset::TileCollision::None, "None",
                    "Walked through: grass, decorations, backgrounds"},
    CollisionChoice{asset::TileCollision::Full, "Full", "Solid on every side: ground, walls"},
    CollisionChoice{asset::TileCollision::Top, "Top",
                    "Holds up what lands on it, lets through what comes from below: ledges"},
    CollisionChoice{asset::TileCollision::Polygon, "Polygon",
                    "A custom outline drawn over the tile, including concave shapes"},
};

struct ModeChoice
{
    asset::TerrainMode mode;
    const char* label;
};

constexpr std::array modeChoices{
    ModeChoice{asset::TerrainMode::CornersAndSides, "Match Corners and Sides"},
    ModeChoice{asset::TerrainMode::Corners, "Match Corners"},
    ModeChoice{asset::TerrainMode::Sides, "Match Sides"},
};

constexpr std::array<std::pair<asset::TileShape, const char*>, 4> shapeChoices{{
    {asset::TileShape::Square, "Square"},
    {asset::TileShape::Isometric, "Isometric"},
    {asset::TileShape::HalfOffset, "Half-Offset Square"},
    {asset::TileShape::Hexagon, "Hexagon"},
}};
constexpr std::array<std::pair<asset::TileLayout, const char*>, 2> layoutChoices{{
    {asset::TileLayout::Diamond, "Diamond"},
    {asset::TileLayout::Staggered, "Staggered"},
}};
constexpr std::array<std::pair<asset::TileAxis, const char*>, 2> axisChoices{{
    {asset::TileAxis::Horizontal, "Rows"},
    {asset::TileAxis::Vertical, "Columns"},
}};
constexpr std::array<std::pair<asset::TileFit, const char*>, 2> fitChoices{{
    {asset::TileFit::Cell, "Fill the Cell"},
    {asset::TileFit::Sprite, "Size of the Sprite"},
}};

template <typename Value, std::size_t Count>
[[nodiscard]] std::vector<std::string> labelsOf(const std::array<std::pair<Value, const char*>, Count>& choices)
{
    std::vector<std::string> labels;
    for (const auto& [value, label] : choices)
    {
        labels.emplace_back(label);
    }
    return labels;
}

// The colours new terrains take, in turn.
constexpr std::array terrainColors{
    math::Vec4{0.18f, 0.55f, 0.10f, 1.0f}, math::Vec4{0.45f, 0.20f, 0.06f, 1.0f}, math::Vec4{0.05f, 0.25f, 0.80f, 1.0f},
    math::Vec4{0.80f, 0.60f, 0.05f, 1.0f}, math::Vec4{0.55f, 0.08f, 0.45f, 1.0f}, math::Vec4{0.08f, 0.55f, 0.55f, 1.0f},
};

// The nine parts of a tile in the palette, row by row from the top-left one: the side or corner each
// one paints, or its middle.
constexpr std::size_t middlePart = asset::tileNeighborCount;
constexpr std::array<std::size_t, 9> partNeighbors{3, 2, 1, 4, middlePart, 0, 5, 6, 7};

// Reads the tileset of the selected asset from its file, when another asset is selected or the
// file changed outside the editor.
void loadTileset(ToolsState& state, const asset::SourceFile& source)
{
    TilesetEditor& editor = state.tilesetEditor;
    const std::optional<std::filesystem::path> file = state.database->project().absolutePath(source.path);
    if (!file)
    {
        return;
    }
    const std::filesystem::file_time_type time = core::lastWriteTime(*file);
    if (editor.asset == state.selectedAsset && editor.file == *file && editor.fileTime == time)
    {
        return;
    }
    const bool sameAsset = editor.asset == state.selectedAsset;
    editor.asset = state.selectedAsset;
    editor.file = *file;
    editor.fileTime = time;
    editor.error.clear();
    const core::Result<std::string> text = core::readTextFile(*file);
    core::Result<asset::TilesetData> tileset =
        text ? asset::parseTilesetFile(*text) : core::Result<asset::TilesetData>(std::unexpected(text.error()));
    if (!tileset)
    {
        editor.error = tileset.error().message;
        editor.tileset = {};
    }
    else
    {
        editor.tileset = std::move(*tileset);
    }
    if (!sameAsset || editor.tileset.find(editor.selectedTile) == nullptr)
    {
        editor.selectedTile = editor.tileset.tiles.empty() ? 0 : editor.tileset.tiles.front().id;
    }
    if (!sameAsset || editor.tileset.terrain(editor.paintSet, editor.paintTerrain) == nullptr)
    {
        editor.paintSet = asset::noTerrain;
        editor.paintTerrain = asset::noTerrain;
    }
}

void saveTileset(ToolsState& state)
{
    TilesetEditor& editor = state.tilesetEditor;
    if (core::Result<void> valid = asset::validate(editor.tileset); !valid)
    {
        DEVEX_LOG_WARNING("The tileset is not saved: {}", valid.error());
        return;
    }
    if (core::Result<void> written = core::writeTextFile(editor.file, asset::writeTilesetFile(editor.tileset)); !written)
    {
        DEVEX_LOG_ERROR("Cannot save the tileset: {}", written.error());
        return;
    }
    editor.fileTime = core::lastWriteTime(editor.file);
    editor.error.clear();
    if (core::Result<void> queued = state.database->reimport(editor.asset); !queued)
    {
        DEVEX_LOG_WARNING("{}", queued.error());
    }
}

// The tilesets drawn in the file of an asset, as Aseprite holds them.
[[nodiscard]] std::vector<asset::TilesetData> tilesetsOfFile(const ToolsState& state, asset::AssetId asset)
{
    std::vector<asset::TilesetData> tilesets;
    const std::optional<asset::SourceFile> source = state.database->sourceOf(asset);
    for (const asset::AssetId id : source ? source->assets : std::vector<asset::AssetId>{})
    {
        const asset::AssetInfo* const info = state.database->find(id);
        if (info == nullptr || info->type != asset::AssetType::Tileset)
        {
            continue;
        }
        const core::Result<std::vector<std::byte>> bytes = state.database->loadArtifact(id);
        core::Result<asset::TilesetData> tileset = bytes ? asset::decodeTileset(*bytes) : core::Result<asset::TilesetData>(std::unexpected(bytes.error()));
        if (tileset)
        {
            tilesets.push_back(std::move(*tileset));
        }
    }
    return tilesets;
}

// The sprites what is dropped on the tiles adds: the tiles drawn in a file that has some, otherwise its sprites.
[[nodiscard]] std::vector<asset::AssetId> droppedTiles(const ToolsState& state, const ui::Drop& dropped)
{
    const std::optional<core::Uuid> uuid = dropped.type == "asset:texture" ? core::Uuid::parse(dropped.data) : std::nullopt;
    std::vector<asset::AssetId> sprites;
    for (const asset::TilesetData& tileset : uuid ? tilesetsOfFile(state, asset::AssetId{*uuid}) : std::vector<asset::TilesetData>{})
    {
        for (const asset::TileData& tile : tileset.tiles)
        {
            sprites.push_back(tile.sprite);
        }
    }
    return sprites.empty() ? droppedSprites(state, dropped) : sprites;
}

// Adds a tile for each sprite the tileset does not show yet; returns the first one added.
std::uint32_t addTiles(asset::TilesetData& tileset, const std::vector<asset::AssetId>& sprites)
{
    std::uint32_t first = 0;
    for (const asset::AssetId sprite : sprites)
    {
        if (std::ranges::any_of(tileset.tiles, [&](const asset::TileData& tile) { return tile.sprite == sprite; }))
        {
            continue;
        }
        const std::uint32_t id = tileset.nextId();
        if (id > asset::maxTileId)
        {
            break;
        }
        tileset.tiles.push_back({.id = id, .sprite = sprite});
        first = first == 0 ? id : first;
    }
    return first;
}

// The first sprite a prefab draws, which shows where a tile puts it.
[[nodiscard]] asset::AssetId spriteOfPrefab(const ToolsState& state, asset::AssetId prefab)
{
    const core::Result<std::string> text = state.database->sceneText(prefab);
    const core::Result<scene::Scene> scene = text ? scene::loadScene(*text, scene::PrefabLoading::KeepUnresolved) : core::Result<scene::Scene>(std::unexpected(text.error()));
    if (scene)
    {
        for (const auto [entity, renderer] : scene->view<scene::SpriteRenderer>())
        {
            if (renderer.sprite.isValid())
            {
                return renderer.sprite;
            }
        }
    }
    return {};
}

// A list of assets to choose from, with nothing first: all of them while it may open, the chosen one
// otherwise, and the assets it stands for.
void fillAssetChoice(InspectorUi& ui, const ToolsState& state, Entity list, asset::AssetType type, asset::AssetId value, std::vector<asset::AssetId>& sprites)
{
    const ui::UiWorld& world = ui.panel.world();
    const bool full = world.hovered() == list || world.focused() == list || world.listedDropdown() == list;
    sprites.assign(1, asset::AssetId{});
    if (full && state.database != nullptr)
    {
        for (const asset::AssetInfo& info : state.database->assets(type))
        {
            sprites.push_back(info.id);
        }
    }
    else if (value.isValid())
    {
        sprites.push_back(value);
    }
    std::vector<std::string> options;
    std::int32_t selected = -1;
    for (const asset::AssetId sprite : sprites)
    {
        if (sprite == value)
        {
            selected = static_cast<std::int32_t>(options.size());
        }
        options.push_back(assetLabel(state, sprite));
    }
    scene::UiDropdown& dropdown = ui.scene().get<scene::UiDropdown>(list);
    if (dropdown.options != options)
    {
        dropdown.options = std::move(options);
    }
    dropdown.selected = selected;
    dropdown.placeholder = assetLabel(state, value);
}

[[nodiscard]] std::string terrainLabel(const asset::TilesetData& tileset, std::int32_t set, std::int32_t terrain)
{
    const asset::TerrainData* const data = tileset.terrain(set, terrain);
    if (data == nullptr)
    {
        return "None";
    }
    return editorFormat("{} (set {})", data->name.empty() ? std::string("unnamed") : data->name, set);
}

[[nodiscard]] std::string tileTooltip(const ToolsState& state, const asset::TilesetData& tileset, const asset::TileData& tile)
{
    const asset::AssetInfo* const info = state.database != nullptr ? state.database->find(tile.sprite) : nullptr;
    return editorFormat("Tile {}: {}\nCollision: {}{}{}{}{}", tile.id, info != nullptr ? info->name : std::string("(no sprite)"),
                        asset::toString(tile.collision), tile.occluder ? "\nOccludes the 2D lights" : "", tile.frames.empty() ? "" : "\nAnimated",
                        (tile.prefab.isValid() ? std::string(editorText("\nPuts a prefab in its cell")) : std::string{}) +
                            (tile.data.empty() ? std::string{} : editorFormat("\nData: {}", tile.data)),
                        tile.terrainSet == asset::noTerrain ? std::string{}
                                                            : editorFormat("\nTerrain: {}", terrainLabel(tileset, tile.terrainSet, tile.terrain)));
}

// Paints a part of a tile with the terrain of the brush, or clears it: a tile of another set joins
// the set of the brush, as it was without terrains, and a tile left without any leaves its set.
[[nodiscard]] bool paintPart(asset::TileData& tile, std::size_t neighbor, std::int32_t set, std::int32_t terrain, bool clear)
{
    const asset::TileData before = tile;
    if (!clear && tile.terrainSet != set)
    {
        tile.terrainSet = set;
        tile.terrain = asset::noTerrain;
        tile.terrainBits = asset::noTerrainBits;
    }
    if (tile.terrainSet == asset::noTerrain)
    {
        return false;
    }
    std::int32_t& part = neighbor == middlePart ? tile.terrain : tile.terrainBits[neighbor];
    part = clear ? asset::noTerrain : terrain;
    if (tile.terrain == asset::noTerrain && tile.terrainBits == asset::noTerrainBits)
    {
        tile.terrainSet = asset::noTerrain;
    }
    return tile != before;
}

class TilesetPage final : public InspectorPage
{
public:
    std::string signature(ToolsState& state) override
    {
        const std::optional<asset::SourceFile> source = state.database->sourceOf(state.selectedAsset);
        if (!source)
        {
            return {};
        }
        if (!source->path.ends_with(asset::tilesetExtension))
        {
            return "drawn in " + source->path;
        }
        loadTileset(state, *source);
        const TilesetEditor& editor = state.tilesetEditor;
        const asset::TileData* const tile = editor.tileset.find(editor.selectedTile);
        std::string terrains;
        for (const asset::TerrainSetData& set : editor.tileset.terrainSets)
        {
            terrains += std::format("{},", set.terrains.size());
        }
        return std::format("{}|{}|{}|{}|{}|{}|{}|{}", static_cast<int>(editor.tileset.grid.shape), editor.tileset.tiles.size(),
                           tile != nullptr ? tile->id : 0u,
                           tile != nullptr ? tile->frames.size() : 0u, editor.error.empty(),
                           terrains, editor.paintSet != asset::noTerrain,
                           tile != nullptr && tile->collision == asset::TileCollision::Polygon);
    }

    void build(InspectorUi& ui, ToolsState& state, EditorUiKit& kit) override
    {
        const ThemeColors& colors = themeColors();
        TilesetEditor& editor = state.tilesetEditor;
        m_tiles.reset();
        m_frames.reset();
        m_sprite = {};
        m_shownTile = 0;
        m_hasCollisionEditor = false;
        m_zones.clear();
        m_sets.clear();
        const asset::AssetInfo* const info = state.database->find(state.selectedAsset);
        const std::optional<asset::SourceFile> source = state.database->sourceOf(state.selectedAsset);
        if (info == nullptr || !source)
        {
            return;
        }
        ui.heading(kit, icons::Grid, colors.texture, info->name, source->path);
        m_makeFile = {};
        if (!source->path.ends_with(asset::tilesetExtension))
        {
            // Drawn in an Aseprite file, which says nothing else of its tiles.
            ui.note(nullptr, "The tiles are those of the Aseprite file, and follow it. A Tilemap can paint with them as they are; collisions, terrains, "
                             "stamps and the shape of the cells are for a tileset of the project, which shows the same drawings.",
                    "dim", 4.0f);
            const Entity actions = ui.actions(nullptr);
            m_makeFile = ui.action(kit, actions, Icon::Plus, "Make a Tileset of the Project", "primary");
            ui.tooltip(m_makeFile.entity, "Writes a .dvxtileset beside the file, with the same tiles under the same numbers: a Tilemap painted with the one can take the other");
            return;
        }
        if (!editor.error.empty())
        {
            ui.note(nullptr, editorFormat("The file could not be read: {}", editor.error), "error", 2.0f);
            ui.note(nullptr, "Editing the tileset writes a new one over it.");
        }

        buildGrid(ui, kit, editor.tileset);
        ui.card(kit, "Tiles");
        m_tilesCard = ui.sections.size() - 1;
        Section& tiles = ui.sections[m_tilesCard];
        const FormRow paintRow = ui.formRow(tiles, "Paint Terrain");
        m_paint = ui.asWritten(ui.choice(paintRow.editor));
        ui.tooltip(paintRow.editor, "Choose a terrain to paint it on the middle, the sides and the corners of the tiles below");
        m_paintHint = ui.note(&tiles, "", "dim", 2.0f);
        ui.spriteGrid(kit, tiles, m_tiles, editor.tileset.tiles.size(), std::round(ui.font * 3.2f), true);
        ui.tooltip(m_tiles->drop, "Drop sprites from the FileSystem here, a texture to add a tile for each of its sprites, or a prefab to put it in cells");
        for (const Entity target : m_tiles->cells)
        {
            ui.scene().get<scene::UiDropTarget>(target).accepts.emplace_back("asset:scene");
        }
        ui.scene().get<scene::UiDropTarget>(m_tiles->drop).accepts.emplace_back("asset:scene");
        if (editor.paintSet != asset::noTerrain)
        {
            // The parts of each tile take the brush; the clicks reach them rather than the tile.
            for (const Entity cell : m_tiles->cells)
            {
                std::array<Entity, 9>& parts = m_zones.emplace_back();
                const float inset = std::round(m_tiles->size * 0.06f);
                for (std::size_t index = 0; index < parts.size(); ++index)
                {
                    const float column = static_cast<float>(index % 3);
                    const float row = static_cast<float>(index / 3);
                    parts[index] = ui.add(cell, "Part",
                                          scene::UiRect{.anchorMin = {column / 3.0f, row / 3.0f},
                                                        .anchorMax = {(column + 1.0f) / 3.0f, (row + 1.0f) / 3.0f},
                                                        .offsetMin = {index % 3 == 0 ? inset : 1.0f, index / 3 == 0 ? inset : 1.0f},
                                                        .offsetMax = {index % 3 == 2 ? -inset : -1.0f, index / 3 == 2 ? -inset : -1.0f}});
                    ui.scene().add<scene::UiImage>(parts[index], scene::UiImage{.color = math::Vec4{0.0f}, .cornerRadius = 2.0f});
                    ui.scene().add<scene::UiButton>(parts[index]);
                }
            }
        }

        const asset::TileData* const tile = editor.tileset.find(editor.selectedTile);
        if (tile != nullptr)
        {
            m_shownTile = tile->id;
            ui.card(kit, "Tile", EntityIcon{icons::Grid, colors.texture});
            m_tileCard = ui.sections.size() - 1;
            Section& card = ui.sections[m_tileCard];
            ui.addGroup(card, "Sprite");
            const FormRow spriteRow = ui.formRow(card, "Sprite");
            m_sprite = ui.asWritten(ui.choice(spriteRow.editor));
            const math::Vec4 accent = linearColor(colors.accent);
            ui.scene().add<scene::UiDropTarget>(m_sprite, scene::UiDropTarget{.accepts = {"asset:sprite"},
                                                                              .highlightColor = math::Vec4{accent.x, accent.y, accent.z, 0.35f}});
            const std::array<std::string_view, 2> axes{"x", "y"};
            const FormRow offsetRow = ui.formRow(card, "Offset");
            m_offset = ui.numbers(offsetRow.editor, axes, {.minValue = -64.0f, .maxValue = 64.0f, .dragSpeed = 0.01f, .decimals = 3});
            ui.tooltip(offsetRow.editor, "Moves the tile from its place in its cell, in cells: a block whose sides go under its cell takes a y below 0");
            const FormRow sortRow = ui.formRow(card, "Y Sort Origin");
            m_ySortOrigin = ui.numbers(sortRow.editor, std::array<std::string_view, 1>{""}, {.minValue = -64.0f, .maxValue = 64.0f, .dragSpeed = 0.01f, .decimals = 3}).front();
            ui.tooltip(sortRow.editor, "Under a YSort, moves up or down where the tile goes behind the others, in cells");
            ui.addGroup(card, "Prefab");
            const FormRow prefabRow = ui.formRow(card, "Prefab");
            m_prefab = ui.asWritten(ui.choice(prefabRow.editor));
            ui.scene().add<scene::UiDropTarget>(m_prefab, scene::UiDropTarget{.accepts = {"asset:scene"},
                                                                              .highlightColor = math::Vec4{accent.x, accent.y, accent.z, 0.35f}});
            ui.tooltip(prefabRow.editor, "Stands in the cell while the game runs, in place of the tile, which shows where it goes in the editor: chests, torches, enemies");
            ui.addGroup(card, "Collision and Occlusion");
            const FormRow collisionRow = ui.formRow(card, "Collision");
            std::vector<std::string> labels;
            for (const CollisionChoice& choice : collisionChoices)
            {
                labels.emplace_back(choice.label);
            }
            m_collision = ui.choice(collisionRow.editor, std::move(labels));
            const FormRow occluderRow = ui.formRow(card, "Occluder");
            m_occluder = ui.toggle(occluderRow.editor);
            ui.tooltip(occluderRow.editor, "The whole cell hides the 2D lights, its outline joined to those of the cells around: "
                                           "the lights whose shadow mask meets the occluder mask of the Tilemap");
            ui.addGroup(card, "Metadata");
            const FormRow dataRow = ui.formRow(card, "Data");
            m_data = ui.textField(dataRow.editor, "water, damage=5...");
            ui.tooltip(dataRow.editor, "Anything the game reads of the tile with Tilemaps.GetData");
            const FormRow terrainRow = ui.formRow(card, "Terrain");
            m_terrainText = ui.text(terrainRow.editor, rects::whole(), "", "dim");
            ui.tooltip(terrainRow.editor, "The terrain of the middle of the tile, painted with Paint Terrain above");
            const FormRow probabilityRow = ui.formRow(card, "Probability");
            const std::array<std::string_view, 1> one{""};
            m_probability =
                ui.numbers(probabilityRow.editor, one, {.minValue = 0.0f, .maxValue = 1000.0f, .dragSpeed = 0.01f, .decimals = 2}).front();
            ui.tooltip(probabilityRow.editor, "How often terrain brushes choose this tile among those that fit the same place: variants");
            ui.addGroup(card, "Animation");
            const FormRow fpsRow = ui.formRow(card, "Frames per second");
            m_fps = ui.numbers(fpsRow.editor, one, {.minValue = 0.0f, .maxValue = 120.0f, .dragSpeed = 0.1f, .decimals = 2}).front();
            ui.tooltip(fpsRow.editor, "How fast an animated tile goes through its frames");
            // The frames of an animated tile, which replace its sprite while it plays.
            m_animation = ui.note(&card, "");
            ui.spriteGrid(kit, card, m_frames, tile->frames.size(), std::round(ui.font * 2.6f), true);
            ui.tooltip(m_frames->drop, "Drop sprites here to animate the tile: water, lava, torches");
            m_frameMenu = ui.pageMenu("Tile frame menu", ui.font * 10.0f);
            m_removeFrame = ui.menuItem(kit, m_frameMenu, Icon::Trash, "Remove");
            for (const Entity cell : m_frames->cells)
            {
                ui.scene().get<scene::UiContextMenu>(cell).popup = ui.scene().reference(m_frameMenu);
            }
            ui.addGroup(card, "Manage Tile");
            const Entity actions = ui.actions(&card);
            m_removeTile = ui.action(kit, actions, Icon::Trash, "Remove Tile");
            ui.tooltip(m_removeTile.entity, "Cells painted with it show nothing until a tile takes its number again");
        }

        if (tile != nullptr && tile->collision == asset::TileCollision::Polygon)
        {
            Section& collision =
                ui.card(kit, "Collision Shape", EntityIcon{icons::Shapes, colors.physics});
            m_collisionEditor.build(ui, kit, collision, editor.asset, *tile);
            m_hasCollisionEditor = true;
        }
        buildTerrains(ui, state, kit);
        ui.note(nullptr, "A Tilemap that names this tileset paints its cells with these tiles: select it, and the Tiles panel opens under the view.",
                "dim", 2.0f);
    }

    void sync(InspectorUi& ui, ToolsState& state, EditorUiKit&) override
    {
        TilesetEditor& editor = state.tilesetEditor;
        const asset::TilesetData& tileset = editor.tileset;
        if (m_tiles == nullptr || m_tiles->cells.size() != tileset.tiles.size())
        {
            return;
        }
        syncGrid(ui, tileset);
        syncTerrains(ui, editor);
        // Animated tiles play in the palette as in the game.
        const double seconds = state.input.time();
        for (std::size_t index = 0; index < tileset.tiles.size(); ++index)
        {
            const asset::TileData& tile = tileset.tiles[index];
            ui.showSprite(m_tiles->images[index], tile.spriteAt(seconds));
            ui.scene().get<scene::UiRect>(m_tiles->cells[index]).style = tile.id == editor.selectedTile ? "row_selected" : "row";
            ui.tooltip(m_tiles->cells[index], tileTooltip(state, tileset, tile));
            if (index < m_zones.size())
            {
                syncParts(ui, tileset, tile, m_zones[index], editor.paintSet);
            }
        }
        ui.scene().get<scene::UiText>(ui.sections[m_tilesCard].title).text = editorFormat("Tiles ({})", tileset.tiles.size());
        const asset::TileData* const tile = tileset.find(editor.selectedTile);
        if (tile == nullptr || !m_sprite.isValid() || m_frames == nullptr || m_frames->cells.size() != tile->frames.size())
        {
            return;
        }
        const ui::UiWorld& world = ui.panel.world();
        ui.scene().get<scene::UiText>(ui.sections[m_tileCard].title).text = editorFormat("Tile {}", tile->id);
        fillAssetChoice(ui, state, m_sprite, asset::AssetType::Sprite, tile->sprite, m_sprites);
        fillAssetChoice(ui, state, m_prefab, asset::AssetType::Scene, tile->prefab, m_prefabs);
        ui.setNumber(m_offset[0], tile->offset.x);
        ui.setNumber(m_offset[1], tile->offset.y);
        ui.setNumber(m_ySortOrigin, tile->ySortOrigin);
        const auto chosen = std::ranges::find(collisionChoices, tile->collision, &CollisionChoice::collision);
        ui.scene().get<scene::UiDropdown>(m_collision).selected =
            chosen != collisionChoices.end() ? static_cast<std::int32_t>(chosen - collisionChoices.begin()) : -1;
        ui.tooltip(m_collision, chosen != collisionChoices.end() ? std::string(chosen->tooltip) : std::string{});
        ui.setToggle(m_occluder, tile->occluder);
        if (world.editedField() != m_data)
        {
            ui.scene().get<scene::UiText>(m_data).text = tile->data;
        }
        ui.scene().get<scene::UiText>(m_terrainText).text =
            tile->terrainSet == asset::noTerrain ? std::string("None") : terrainLabel(tileset, tile->terrainSet, tile->terrain);
        ui.setNumber(m_probability, tile->probability);
        if (world.editedField() != m_fps && world.held() != m_fps)
        {
            ui.scene().get<scene::UiNumberField>(m_fps).value = tile->fps;
        }
        ui.scene().get<scene::UiText>(m_animation).text =
            editorFormat("Animation: {} {}", tile->frames.size(), tile->frames.size() == 1 ? "frame" : "frames");
        for (std::size_t index = 0; index < tile->frames.size(); ++index)
        {
            ui.showSprite(m_frames->images[index], tile->frames[index]);
            ui.tooltip(m_frames->cells[index], editorFormat("Frame {}: right-click to remove it", index + 1));
        }
        ui.fitMenu(m_frameMenu, ui.font * 10.0f);
        if (tile->collision == asset::TileCollision::Polygon && m_hasCollisionEditor)
            m_collisionEditor.sync(ui, state, *tile);
    }

    void answer(InspectorUi& ui, ToolsState& state, EditorUiKit&) override
    {
        if (m_makeFile.entity.isValid())
        {
            if (ui.panel.world().wasClicked(m_makeFile.entity))
            {
                makeTilesetFile(state);
            }
            return;
        }
        TilesetEditor& editor = state.tilesetEditor;
        asset::TilesetData& tileset = editor.tileset;
        if (m_tiles == nullptr || m_tiles->cells.size() != tileset.tiles.size())
        {
            return;
        }
        const ui::UiWorld& world = ui.panel.world();
        answerGrid(ui, editor);
        answerTerrains(ui, editor);
        std::vector<asset::AssetId> dropped;
        asset::AssetId prefab;
        for (std::size_t index = 0; index < tileset.tiles.size(); ++index)
        {
            if (world.wasClicked(m_tiles->cells[index]))
            {
                editor.selectedTile = tileset.tiles[index].id;
            }
            if (world.wasDropped(m_tiles->cells[index]) && world.dropped() != nullptr)
            {
                dropped = droppedTiles(state, *world.dropped());
                prefab = droppedPrefab(*world.dropped());
            }
        }
        if (world.wasDropped(m_tiles->drop) && world.dropped() != nullptr)
        {
            dropped = droppedTiles(state, *world.dropped());
            prefab = droppedPrefab(*world.dropped());
        }
        if (prefab.isValid() && tileset.nextId() <= asset::maxTileId)
        {
            tileset.tiles.push_back({.id = tileset.nextId(), .sprite = spriteOfPrefab(state, prefab), .prefab = prefab});
            editor.selectedTile = tileset.tiles.back().id;
            m_dirty = true;
        }
        if (!dropped.empty())
        {
            if (const std::uint32_t added = addTiles(tileset, dropped); added != 0)
            {
                editor.selectedTile = added;
                m_dirty = true;
            }
        }
        answerParts(ui, editor);

        asset::TileData* const tile = [&]() -> asset::TileData* {
            const auto found = std::ranges::find(tileset.tiles, editor.selectedTile, &asset::TileData::id);
            return found != tileset.tiles.end() ? &*found : nullptr;
        }();
        if (tile != nullptr && m_sprite.isValid() && m_frames != nullptr && m_frames->cells.size() == tile->frames.size())
        {
            // The controls of a newly selected tile are rebuilt on the next frame.
            if (m_shownTile == tile->id)
            {
                if (tile->collision == asset::TileCollision::Polygon && m_hasCollisionEditor)
                    m_dirty = m_collisionEditor.answer(ui, state, *tile) || m_dirty;
                answerTile(ui, state, *tile);
            }
        }
        const bool busy = world.held().isValid() || world.isEditing() || m_painting;
        if (m_dirty && !busy)
        {
            saveTileset(state);
            m_dirty = false;
        }
    }

private:
    // The tileset of an Aseprite file as a file of the project, beside it.
    static void makeTilesetFile(ToolsState& state)
    {
        const asset::AssetInfo* const info = state.database->find(state.selectedAsset);
        const std::optional<asset::SourceFile> source = state.database->sourceOf(state.selectedAsset);
        const core::Result<std::vector<std::byte>> bytes = state.database->loadArtifact(state.selectedAsset);
        const core::Result<asset::TilesetData> tileset = bytes ? asset::decodeTileset(*bytes) : core::Result<asset::TilesetData>(std::unexpected(bytes.error()));
        if (info == nullptr || !source || !tileset)
        {
            return;
        }
        const std::string folder = source->path.substr(0, source->path.rfind('/'));
        if (const auto made = writeNewAssetFile(state, folder, {}, info->name, asset::tilesetExtension, asset::writeTilesetFile(*tileset)); !made)
        {
            DEVEX_LOG_ERROR("{}", made.error());
        }
    }

    // One terrain of a set: its name, its colour, and the button that removes it.
    struct TerrainRow
    {
        Entity name;
        Entity swatch;
        Button remove;
    };

    struct SetRows
    {
        Entity mode;
        Entity mirrorX;
        Entity mirrorY;
        // On square cells only.
        Entity rotate;
        std::vector<TerrainRow> terrains;
        Button addTerrain;
        Button remove;
    };

    [[nodiscard]] static asset::AssetId droppedPrefab(const ui::Drop& dropped)
    {
        const std::optional<core::Uuid> uuid = dropped.type == "asset:scene" ? core::Uuid::parse(dropped.data) : std::nullopt;
        return uuid ? asset::AssetId{*uuid} : asset::AssetId{};
    }

    // The shape of the cells, which every Tilemap of the tileset takes, and the size its tiles are drawn at.
    void buildGrid(InspectorUi& ui, EditorUiKit& kit, const asset::TilesetData& tileset)
    {
        Section& card = ui.card(kit, "Grid");
        m_layout = {};
        m_axis = {};
        const FormRow shapeRow = ui.formRow(card, "Shape");
        m_shape = ui.choice(shapeRow.editor, labelsOf(shapeChoices));
        ui.tooltip(shapeRow.editor, "The shape of the cells of the Tilemaps that name this tileset");
        if (tileset.grid.shape == asset::TileShape::Isometric)
        {
            const FormRow layoutRow = ui.formRow(card, "Layout");
            m_layout = ui.choice(layoutRow.editor, labelsOf(layoutChoices));
            ui.tooltip(layoutRow.editor, "Diamond: x goes up to the right and y up to the left, as a square map turned. Staggered: rows across the screen, "
                                         "every other one shifted by half a cell");
        }
        else if (tileset.grid.hasSixSides())
        {
            const FormRow axisRow = ui.formRow(card, "Shifted Lines");
            m_axis = ui.choice(axisRow.editor, labelsOf(axisChoices));
            ui.tooltip(axisRow.editor, "Every other row is shifted to the right, and hexagons stand on a point; or every other column upwards, and they lie on a side");
        }
        const FormRow fitRow = ui.formRow(card, "Tile Size");
        m_fit = ui.choice(fitRow.editor, labelsOf(fitChoices));
        ui.tooltip(fitRow.editor, "Tiles are stretched over their cell, or as large as their sprite, standing on the bottom of their cell: trees, walls, isometric blocks");
    }

    void syncGrid(InspectorUi& ui, const asset::TilesetData& tileset)
    {
        ui.scene().get<scene::UiDropdown>(m_shape).selected = static_cast<std::int32_t>(tileset.grid.shape);
        ui.scene().get<scene::UiDropdown>(m_fit).selected = static_cast<std::int32_t>(tileset.fit);
        if (m_layout.isValid())
        {
            ui.scene().get<scene::UiDropdown>(m_layout).selected = static_cast<std::int32_t>(tileset.grid.layout);
        }
        if (m_axis.isValid())
        {
            ui.scene().get<scene::UiDropdown>(m_axis).selected = static_cast<std::int32_t>(tileset.grid.axis);
        }
    }

    void answerGrid(InspectorUi& ui, TilesetEditor& editor)
    {
        const ui::UiWorld& world = ui.panel.world();
        asset::TilesetData& tileset = editor.tileset;
        const auto chosen = [&](Entity list, const auto& choices) {
            const std::int32_t index = list.isValid() && world.wasChanged(list) ? ui.scene().get<scene::UiDropdown>(list).selected : -1;
            return index >= 0 && static_cast<std::size_t>(index) < choices.size() ? std::optional(choices[static_cast<std::size_t>(index)].first) : std::nullopt;
        };
        asset::TileGridShape grid = tileset.grid;
        grid.shape = chosen(m_shape, shapeChoices).value_or(grid.shape);
        grid.layout = chosen(m_layout, layoutChoices).value_or(grid.layout);
        grid.axis = chosen(m_axis, axisChoices).value_or(grid.axis);
        if (grid != tileset.grid)
        {
            // Isometric tiles are seldom drawn as the box of their cell: they have sides, and things stand on them.
            tileset.fit = grid.shape == asset::TileShape::Isometric && tileset.grid.shape != grid.shape ? asset::TileFit::Sprite : tileset.fit;
            tileset.reshape(grid);
            m_dirty = true;
        }
        if (const std::optional<asset::TileFit> fit = chosen(m_fit, fitChoices))
        {
            tileset.fit = *fit;
            m_dirty = true;
        }
    }

    void buildTerrains(InspectorUi& ui, const ToolsState& state, EditorUiKit& kit)
    {
        const asset::TilesetData& tileset = state.tilesetEditor.tileset;
        ui.card(kit, "Terrains");
        Section& card = ui.sections.back();
        if (tileset.terrainSets.empty())
        {
            ui.note(&card, "Terrains choose the tile of each cell by the cells around it: grass with its edges and corners, roads, water. "
                           "Add a terrain set, name its terrains, then paint them on the tiles.",
                    "dim", 3.0f);
        }
        std::vector<std::string> modes;
        for (const ModeChoice& choice : modeChoices)
        {
            modes.emplace_back(choice.label);
        }
        for (std::size_t set = 0; set < tileset.terrainSets.size(); ++set)
        {
            SetRows& rows = m_sets.emplace_back();
            ui.addGroup(card, editorFormat("Terrain Set {}", set));
            const FormRow modeRow = ui.formRow(card, "Mode");
            rows.mode = ui.choice(modeRow.editor, modes);
            ui.tooltip(modeRow.editor, "Which neighbours the tiles of the set match: sides and corners (47 tiles for a whole terrain), "
                                       "corners only or sides only (16 tiles)");
            const FormRow mirrorXRow = ui.formRow(card, "Flip X");
            rows.mirrorX = ui.toggle(mirrorXRow.editor);
            ui.tooltip(mirrorXRow.editor, "Brushes may mirror the tiles from left to right: a left edge also serves as a right edge");
            const FormRow mirrorYRow = ui.formRow(card, "Flip Y");
            rows.mirrorY = ui.toggle(mirrorYRow.editor);
            ui.tooltip(mirrorYRow.editor, "Brushes may mirror the tiles from top to bottom");
            if (tileset.grid.shape == asset::TileShape::Square)
            {
                const FormRow rotateRow = ui.formRow(card, "Rotate");
                rows.rotate = ui.toggle(rotateRow.editor);
                ui.tooltip(rotateRow.editor, "Brushes may turn the tiles by quarters: one corner serves the four, and five pieces make every road");
            }
            for (std::size_t terrain = 0; terrain < tileset.terrainSets[set].terrains.size(); ++terrain)
            {
                TerrainRow& row = rows.terrains.emplace_back();
                const FormRow terrainRow = ui.formRow(card, editorFormat("Terrain {}", terrain));
                const Entity nameBox = ui.add(terrainRow.editor, "Name",
                                              scene::UiRect{.anchorMin = {0.0f, 0.0f},
                                                            .anchorMax = {0.45f, 1.0f},
                                                            .offsetMin = {0.0f, 0.0f},
                                                            .offsetMax = {0.0f, 0.0f}});
                row.name = ui.textField(nameBox, "Grass, water...");
                const Entity colorBox = ui.add(terrainRow.editor, "Color",
                                               scene::UiRect{.anchorMin = {0.47f, 0.0f},
                                                             .anchorMax = {1.0f, 1.0f},
                                                             .offsetMin = {0.0f, 0.0f},
                                                             .offsetMax = {-ui.line - ui.font * 0.2f, 0.0f}});
                row.swatch = ui.swatch(kit, colorBox, false);
                row.remove = ui.toolButton(kit, terrainRow.editor, Icon::Trash,
                                           scene::UiRect{.anchorMin = {1.0f, 0.5f},
                                                         .anchorMax = {1.0f, 0.5f},
                                                         .offsetMin = {-ui.line + 2.0f, -ui.line * 0.5f + 2.0f},
                                                         .offsetMax = {0.0f, ui.line * 0.5f - 2.0f}});
                ui.tooltip(row.remove.entity, "Remove the terrain: the tiles that name it name none there");
            }
            const Entity actions = ui.actions(&card);
            rows.addTerrain = ui.action(kit, actions, Icon::Plus, "Add Terrain");
            rows.remove = ui.action(kit, actions, Icon::Trash, "Remove Set");
            ui.tooltip(rows.remove.entity, "Remove the terrain set: its tiles stay, without terrains");
        }
        ui.addGroup(card, "Manage Sets");
        const Entity actions = ui.actions(&card);
        m_addSet = ui.action(kit, actions, Icon::Plus, "Add Terrain Set");
    }

    void syncTerrains(InspectorUi& ui, TilesetEditor& editor)
    {
        const asset::TilesetData& tileset = editor.tileset;
        if (tileset.terrain(editor.paintSet, editor.paintTerrain) == nullptr)
        {
            editor.paintSet = asset::noTerrain;
            editor.paintTerrain = asset::noTerrain;
        }
        // The brush: nothing, which selects tiles, or a terrain.
        std::vector<std::string> options{std::string(editorText("None: click selects a tile"))};
        m_paintChoices.assign(1, {asset::noTerrain, asset::noTerrain});
        std::int32_t selected = 0;
        for (std::size_t set = 0; set < tileset.terrainSets.size(); ++set)
        {
            for (std::size_t terrain = 0; terrain < tileset.terrainSets[set].terrains.size(); ++terrain)
            {
                const auto ids = std::pair{static_cast<std::int32_t>(set), static_cast<std::int32_t>(terrain)};
                if (ids == std::pair{editor.paintSet, editor.paintTerrain})
                {
                    selected = static_cast<std::int32_t>(options.size());
                }
                options.push_back(terrainLabel(tileset, ids.first, ids.second));
                m_paintChoices.push_back(ids);
            }
        }
        ui.setChoice(m_paint, std::move(options), selected);
        ui.scene().get<scene::UiText>(m_paintHint).text =
            tileset.terrainSets.empty() ? "Add a terrain set below to paint terrains on the tiles."
            : editor.paintSet == asset::noTerrain
                ? "Choose a terrain to paint it on the tiles."
                : "Click or drag on the middle, the sides and the corners of the tiles to paint the terrain there; right-click clears.";
        for (std::size_t set = 0; set < m_sets.size() && set < tileset.terrainSets.size(); ++set)
        {
            const asset::TerrainSetData& data = tileset.terrainSets[set];
            SetRows& rows = m_sets[set];
            const auto mode = std::ranges::find(modeChoices, data.mode, &ModeChoice::mode);
            ui.scene().get<scene::UiDropdown>(rows.mode).selected = static_cast<std::int32_t>(mode - modeChoices.begin());
            ui.setToggle(rows.mirrorX, data.mirrorX);
            ui.setToggle(rows.mirrorY, data.mirrorY);
            if (rows.rotate.isValid())
            {
                ui.setToggle(rows.rotate, data.rotate);
            }
            for (std::size_t terrain = 0; terrain < rows.terrains.size() && terrain < data.terrains.size(); ++terrain)
            {
                ui.setText(rows.terrains[terrain].name, data.terrains[terrain].name);
                ui.setSwatch(rows.terrains[terrain].swatch, data.terrains[terrain].color, false);
            }
        }
        if (m_colorTerrain && ui.colorPopupOpen())
        {
            if (const asset::TerrainData* const terrain = tileset.terrain(m_colorTerrain->first, m_colorTerrain->second))
            {
                ui.syncColorPopup(terrain->color, false);
            }
        }
    }

    // The parts of a tile in the palette: those its set reads, or the set of the brush for a tile
    // without terrains, in the colour of the terrain each names.
    static void syncParts(InspectorUi& ui, const asset::TilesetData& tileset, const asset::TileData& tile, const std::array<Entity, 9>& parts,
                          std::int32_t brushSet)
    {
        const std::int32_t set = tile.terrainSet != asset::noTerrain ? tile.terrainSet : brushSet;
        const asset::TerrainSetData* const data = tileset.terrainSet(set);
        for (std::size_t index = 0; index < parts.size(); ++index)
        {
            const std::size_t neighbor = partNeighbors[index];
            const bool shown = data != nullptr && (neighbor == middlePart ||
                                                   asset::matchesNeighbor(tileset.grid, data->mode, static_cast<asset::TileNeighbor>(neighbor)));
            ui.scene().get<scene::UiRect>(parts[index]).visible = shown;
            const std::int32_t terrain = tile.terrainSet != set ? asset::noTerrain
                                         : neighbor == middlePart ? tile.terrain
                                                                  : tile.terrainBits[neighbor];
            const asset::TerrainData* const named = tileset.terrain(set, terrain);
            ui.scene().get<scene::UiImage>(parts[index]).color = named != nullptr
                                                                     ? math::Vec4{named->color.x, named->color.y, named->color.z, 0.7f}
                                                                     : math::Vec4{1.0f, 1.0f, 1.0f, 0.06f};
        }
    }

    // Painting the parts of the tiles: pressed on one, dragged over others; the right button clears.
    void answerParts(InspectorUi& ui, TilesetEditor& editor)
    {
        const ui::UiWorld& world = ui.panel.world();
        const ui::UiInput& input = ui.panel.input();
        if (!input.pointerDown)
        {
            m_painting = false;
        }
        if (editor.paintSet == asset::noTerrain || m_zones.size() != editor.tileset.tiles.size())
        {
            return;
        }
        const Entity hovered = world.hovered();
        for (std::size_t tile = 0; tile < m_zones.size(); ++tile)
        {
            const auto part = std::ranges::find(m_zones[tile], hovered);
            if (!hovered.isValid() || part == m_zones[tile].end())
            {
                continue;
            }
            const std::size_t neighbor = partNeighbors[static_cast<std::size_t>(part - m_zones[tile].begin())];
            asset::TileData& data = editor.tileset.tiles[tile];
            if (input.pointerPressed)
            {
                m_painting = true;
            }
            if (input.secondaryPressed)
            {
                m_dirty = paintPart(data, neighbor, editor.paintSet, editor.paintTerrain, true) || m_dirty;
            }
            else if (m_painting && input.pointerDown)
            {
                m_dirty = paintPart(data, neighbor, editor.paintSet, editor.paintTerrain, false) || m_dirty;
            }
        }
    }

    void answerTerrains(InspectorUi& ui, TilesetEditor& editor)
    {
        asset::TilesetData& tileset = editor.tileset;
        const ui::UiWorld& world = ui.panel.world();
        if (world.wasChanged(m_paint))
        {
            const std::int32_t index = ui.scene().get<scene::UiDropdown>(m_paint).selected;
            if (index >= 0 && static_cast<std::size_t>(index) < m_paintChoices.size())
            {
                std::tie(editor.paintSet, editor.paintTerrain) = m_paintChoices[static_cast<std::size_t>(index)];
            }
        }
        if (world.wasClicked(m_addSet.entity) && tileset.terrainSets.size() < asset::maxTerrainSets)
        {
            tileset.terrainSets.push_back({.terrains = {{.name = "Terrain 0", .color = terrainColors[0]}}});
            m_dirty = true;
        }
        for (std::size_t set = 0; set < m_sets.size() && set < tileset.terrainSets.size(); ++set)
        {
            SetRows& rows = m_sets[set];
            asset::TerrainSetData& data = tileset.terrainSets[set];
            if (world.wasChanged(rows.mode))
            {
                const std::int32_t index = ui.scene().get<scene::UiDropdown>(rows.mode).selected;
                if (index >= 0 && static_cast<std::size_t>(index) < modeChoices.size())
                {
                    data.mode = modeChoices[static_cast<std::size_t>(index)].mode;
                    for (asset::TileData& tile : tileset.tiles)
                    {
                        if (tile.terrainSet == static_cast<std::int32_t>(set))
                        {
                            asset::normalizeTerrains(tile, tileset);
                        }
                    }
                    m_dirty = true;
                }
            }
            if (world.wasChanged(rows.mirrorX))
            {
                data.mirrorX = ui.scene().get<scene::UiToggle>(rows.mirrorX).value;
                m_dirty = true;
            }
            if (world.wasChanged(rows.mirrorY))
            {
                data.mirrorY = ui.scene().get<scene::UiToggle>(rows.mirrorY).value;
                m_dirty = true;
            }
            if (rows.rotate.isValid() && world.wasChanged(rows.rotate))
            {
                data.rotate = ui.scene().get<scene::UiToggle>(rows.rotate).value;
                m_dirty = true;
            }
            for (std::size_t terrain = 0; terrain < rows.terrains.size() && terrain < data.terrains.size(); ++terrain)
            {
                TerrainRow& row = rows.terrains[terrain];
                const auto ids = std::pair{static_cast<std::int32_t>(set), static_cast<std::int32_t>(terrain)};
                if (world.editedField() == row.name)
                {
                    m_typingName = ids;
                }
                else if (m_typingName == ids)
                {
                    m_typingName.reset();
                    const std::string typed = ui.scene().get<scene::UiText>(row.name).text;
                    if (!ui.panel.input().cancelPressed && typed != data.terrains[terrain].name)
                    {
                        data.terrains[terrain].name = typed;
                        m_dirty = true;
                    }
                }
                if (world.wasClicked(row.swatch))
                {
                    m_colorTerrain = ids;
                    ui.openColorPopup(row.swatch);
                }
                if (world.wasClicked(row.remove.entity))
                {
                    tileset.removeTerrain(ids.first, ids.second);
                    m_dirty = true;
                    return;
                }
            }
            if (world.wasClicked(rows.addTerrain.entity) && data.terrains.size() < asset::maxTerrains)
            {
                const std::size_t count = data.terrains.size();
                data.terrains.push_back({.name = editorFormat("Terrain {}", count), .color = terrainColors[count % terrainColors.size()]});
                m_dirty = true;
            }
            if (world.wasClicked(rows.remove.entity))
            {
                tileset.removeTerrainSet(static_cast<std::int32_t>(set));
                m_dirty = true;
                return;
            }
        }
        if (m_colorTerrain)
        {
            const auto [set, terrain] = *m_colorTerrain;
            if (tileset.terrain(set, terrain) != nullptr)
            {
                asset::TerrainData& data = tileset.terrainSets[static_cast<std::size_t>(set)].terrains[static_cast<std::size_t>(terrain)];
                if (const std::optional<math::Vec4> chosen = ui.answerColorPopup(data.color))
                {
                    data.color = math::Vec4{chosen->x, chosen->y, chosen->z, 1.0f};
                    m_dirty = true;
                }
            }
            if (!ui.colorPopupOpen())
            {
                m_colorTerrain.reset();
            }
        }
    }

    // A tile without a sprite takes the one its prefab draws.
    void setPrefab(const ToolsState& state, asset::TileData& tile, asset::AssetId prefab)
    {
        tile.prefab = prefab;
        if (prefab.isValid() && !tile.sprite.isValid())
        {
            tile.sprite = spriteOfPrefab(state, prefab);
        }
        m_dirty = true;
    }

    void answerTile(InspectorUi& ui, ToolsState& state, asset::TileData& tile)
    {
        TilesetEditor& editor = state.tilesetEditor;
        const ui::UiWorld& world = ui.panel.world();
        if (world.wasChanged(m_sprite))
        {
            const std::int32_t selected = ui.scene().get<scene::UiDropdown>(m_sprite).selected;
            if (selected >= 0 && static_cast<std::size_t>(selected) < m_sprites.size())
            {
                tile.sprite = m_sprites[static_cast<std::size_t>(selected)];
                m_dirty = true;
            }
        }
        if (world.wasDropped(m_sprite) && world.dropped() != nullptr)
        {
            if (const std::optional<core::Uuid> uuid = core::Uuid::parse(world.dropped()->data))
            {
                tile.sprite = asset::AssetId{*uuid};
                m_dirty = true;
            }
        }
        if (world.wasChanged(m_prefab))
        {
            const std::int32_t selected = ui.scene().get<scene::UiDropdown>(m_prefab).selected;
            if (selected >= 0 && static_cast<std::size_t>(selected) < m_prefabs.size())
            {
                setPrefab(state, tile, m_prefabs[static_cast<std::size_t>(selected)]);
            }
        }
        if (world.wasDropped(m_prefab) && world.dropped() != nullptr)
        {
            setPrefab(state, tile, droppedPrefab(*world.dropped()));
        }
        for (int axis = 0; axis < 2; ++axis)
        {
            if (world.wasChanged(m_offset[static_cast<std::size_t>(axis)]))
            {
                tile.offset[axis] = ui.scene().get<scene::UiNumberField>(m_offset[static_cast<std::size_t>(axis)]).value;
                m_dirty = true;
            }
        }
        if (world.wasChanged(m_ySortOrigin))
        {
            tile.ySortOrigin = ui.scene().get<scene::UiNumberField>(m_ySortOrigin).value;
            m_dirty = true;
        }
        if (world.wasChanged(m_collision))
        {
            const std::int32_t selected = ui.scene().get<scene::UiDropdown>(m_collision).selected;
            if (selected >= 0 && static_cast<std::size_t>(selected) < collisionChoices.size())
            {
                tile.collision = collisionChoices[static_cast<std::size_t>(selected)].collision;
                if (tile.collision == asset::TileCollision::Polygon && tile.collisionPoints.empty())
                {
                    // The whole cell, to start from.
                    for (const math::Vec2 corner : editor.tileset.grid.outline())
                    {
                        tile.collisionPoints.push_back(corner + 0.5f);
                    }
                }
                m_dirty = true;
            }
        }
        if (world.wasChanged(m_occluder))
        {
            tile.occluder = ui.scene().get<scene::UiToggle>(m_occluder).value;
            m_dirty = true;
        }
        if (world.editedField() == m_data)
        {
            m_typing = true;
        }
        else if (std::exchange(m_typing, false) && !ui.panel.input().cancelPressed)
        {
            const std::string typed = ui.scene().get<scene::UiText>(m_data).text;
            if (typed != tile.data)
            {
                tile.data = typed;
                m_dirty = true;
            }
        }
        if (world.wasChanged(m_probability))
        {
            tile.probability = std::clamp(ui.scene().get<scene::UiNumberField>(m_probability).value, 0.0f, 1000.0f);
            m_dirty = true;
        }
        if (world.wasChanged(m_fps))
        {
            tile.fps = std::clamp(ui.scene().get<scene::UiNumberField>(m_fps).value, 0.0f, 120.0f);
            m_dirty = true;
        }
        if (world.wasDropped(m_frames->drop) && world.dropped() != nullptr)
        {
            const std::vector<asset::AssetId> frames = droppedSprites(state, *world.dropped());
            if (!frames.empty())
            {
                tile.frames.insert(tile.frames.end(), frames.begin(), frames.end());
                if (tile.fps <= 0.0f)
                {
                    tile.fps = 6.0f;
                }
                m_dirty = true;
            }
        }
        if (ui.panel.input().secondaryPressed && world.isPopupOpen(ui.scene(), m_frameMenu))
        {
            const auto found = std::ranges::find(m_frames->cells, world.contextTarget());
            m_menuFrame = found != m_frames->cells.end() ? std::optional(static_cast<std::size_t>(found - m_frames->cells.begin()))
                                                         : std::nullopt;
        }
        if (world.wasClicked(m_removeFrame.entity) && m_menuFrame && *m_menuFrame < tile.frames.size())
        {
            tile.frames.erase(tile.frames.begin() + static_cast<std::ptrdiff_t>(*m_menuFrame));
            m_dirty = true;
        }
        if (!world.isPopupOpen(ui.scene(), m_frameMenu))
        {
            m_menuFrame.reset();
        }
        if (world.wasClicked(m_removeTile.entity))
        {
            const std::uint32_t id = tile.id;
            std::erase_if(editor.tileset.tiles, [id](const asset::TileData& other) { return other.id == id; });
            editor.selectedTile = editor.tileset.tiles.empty() ? 0 : editor.tileset.tiles.front().id;
            m_dirty = true;
        }
    }

    // Shown alone for a tileset drawn in an Aseprite file.
    Button m_makeFile;
    std::unique_ptr<SpriteGrid> m_tiles;
    std::size_t m_tilesCard = 0;
    std::size_t m_tileCard = 0;
    Entity m_sprite;
    std::vector<asset::AssetId> m_sprites;
    Entity m_shape;
    Entity m_layout;
    Entity m_axis;
    Entity m_fit;
    std::vector<Entity> m_offset;
    Entity m_ySortOrigin;
    Entity m_prefab;
    std::vector<asset::AssetId> m_prefabs;
    Entity m_collision;
    TileCollisionEditor m_collisionEditor;
    std::uint32_t m_shownTile = 0;
    bool m_hasCollisionEditor = false;
    Entity m_occluder;
    Entity m_data;
    bool m_typing = false;
    Entity m_terrainText;
    Entity m_probability;
    Entity m_fps;
    Entity m_animation;
    std::unique_ptr<SpriteGrid> m_frames;
    Entity m_frameMenu;
    Button m_removeFrame;
    std::optional<std::size_t> m_menuFrame;
    Button m_removeTile;
    // The terrain painted on the tiles, the parts of each tile, and whether a stroke goes on.
    Entity m_paint;
    Entity m_paintHint;
    std::vector<std::pair<std::int32_t, std::int32_t>> m_paintChoices;
    std::vector<std::array<Entity, 9>> m_zones;
    bool m_painting = false;
    std::vector<SetRows> m_sets;
    Button m_addSet;
    std::optional<std::pair<std::int32_t, std::int32_t>> m_typingName;
    std::optional<std::pair<std::int32_t, std::int32_t>> m_colorTerrain;
    bool m_dirty = false;
};

} // namespace

std::unique_ptr<InspectorPage> makeTilesetPage()
{
    return std::make_unique<TilesetPage>();
}

core::Result<std::filesystem::path> createTilesetFile(ToolsState& state, std::string_view folder,
                                                    asset::AssetId fromTexture, std::string_view name)
{
    const asset::AssetInfo* const texture = state.database && fromTexture.isValid() ? state.database->find(fromTexture) : nullptr;
    const std::string baseName = texture != nullptr ? editorFormat("{} Tiles", texture->name) : std::string("Tileset");
    asset::TilesetData tileset;
    if (texture != nullptr)
    {
        // The tiles drawn in an Aseprite file, under their numbers, or a tile for each sprite of an image.
        if (std::vector<asset::TilesetData> drawn = tilesetsOfFile(state, fromTexture); !drawn.empty())
        {
            tileset = std::move(drawn.front());
            for (const asset::TilesetData& other : std::span(drawn).subspan(1))
            {
                for (const asset::TileData& tile : other.tiles)
                {
                    static_cast<void>(addTiles(tileset, {tile.sprite}));
                }
            }
        }
        else
        {
            static_cast<void>(addTiles(tileset, spritesOfTexture(state, fromTexture)));
        }
    }
    return writeNewAssetFile(state, folder, name, baseName, asset::tilesetExtension, asset::writeTilesetFile(tileset));
}

} // namespace devex::tools::detail
