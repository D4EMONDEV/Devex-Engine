#include "../asset/AsepriteWriter.hpp"
#include "tools/TilePainting.hpp"
#include "tools/ToolsState.hpp"

#include <devex/asset/Artifact.hpp>
#include <devex/asset/Project.hpp>
#include <devex/asset/import/AssetDatabase.hpp>
#include <devex/asset/import/TextureProcessing.hpp>
#include <devex/asset/import/TilesetFile.hpp>
#include <devex/core/File.hpp>
#include <devex/core/JobSystem.hpp>
#include <devex/platform/Platform.hpp>
#include <devex/render/Renderer.hpp>
#include <devex/scene/SpriteComponents.hpp>
#include <devex/tools/SceneCommands.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

using namespace devex;
using namespace devex::tools::detail;
using asset::PixelRect;

namespace {

// A project whose assets are imported at once, and an editor without panels over it.
struct SheetEditor
{
    struct Directory
    {
        std::filesystem::path path = std::filesystem::temp_directory_path() / ("devex-sheets-" + core::Uuid::generate().toString());
        Directory() = default;
        Directory(const Directory&) = delete;
        Directory& operator=(const Directory&) = delete;
        ~Directory()
        {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } directory;
    asset::Project project = asset::createProject(directory.path, "Sheets").value();
    core::JobSystem jobs{1};
    std::unique_ptr<asset::AssetDatabase> database = std::move(asset::AssetDatabase::open(project, jobs, {.watchFiles = false}).value());
    platform::Platform platform = platform::Platform::create().value();
    platform::Window window = platform.createWindow({.width = 640, .height = 480, .vulkan = true, .hidden = true}).value();
    render::Renderer renderer = render::Renderer::create(platform, window, {.validation = true}).value();
    ToolsState state{platform, window, renderer, tools::ToolsMode::Editor};

    SheetEditor()
    {
        state.database = database.get();
        state.sprites = [this](asset::AssetId id) -> std::shared_ptr<const asset::SpriteData> {
            const auto bytes = database->loadArtifact(id);
            const auto sprite = bytes ? asset::decodeSprite(*bytes) : core::Result<asset::SpriteData>(std::unexpected(bytes.error()));
            return sprite ? std::make_shared<const asset::SpriteData>(*sprite) : nullptr;
        };
    }

    asset::AssetId add(const std::string& name, std::span<const std::byte> bytes)
    {
        REQUIRE(core::writeFileAtomically(project.assetsDirectory() / name, bytes));
        database->refresh();
        import();
        const auto id = database->findByPath("res://assets/" + name);
        REQUIRE(id);
        return *id;
    }

    void import()
    {
        database->waitForImports();
        static_cast<void>(database->update());
    }

    // The sheet, with the size of its image, which the renderer gives in the editor.
    SpriteSheet& sheet(asset::AssetId texture)
    {
        SpriteSheet* const opened = spriteSheet(state, texture);
        REQUIRE(opened != nullptr);
        opened->size = {32, 16};
        return *opened;
    }

    // The sprites of a texture, by name.
    [[nodiscard]] std::vector<std::string> names(asset::AssetId texture) const
    {
        std::vector<std::string> found;
        for (const asset::AssetId id : spritesOfTexture(state, texture))
        {
            found.push_back(database->find(id)->name);
        }
        return found;
    }
};

// 32 by 16: a block of 6 by 10 pixels at the left, another of 4 by 4 at the right, and clear pixels around them.
[[nodiscard]] std::vector<std::byte> twoBlocks()
{
    asset::Image image{.width = 32, .height = 16, .rgba = std::vector<std::uint8_t>(32 * 16 * 4)};
    const auto fill = [&](const PixelRect& rect) {
        for (std::uint32_t y = rect.y; y < rect.y + rect.height; ++y)
        {
            for (std::uint32_t x = rect.x; x < rect.x + rect.width; ++x)
            {
                std::fill_n(image.rgba.begin() + static_cast<std::ptrdiff_t>((y * image.width + x) * 4), 4, std::uint8_t{255});
            }
        }
    };
    fill({.x = 2, .y = 3, .width = 6, .height = 10});
    fill({.x = 20, .y = 8, .width = 4, .height = 4});
    return asset::encodePng(image);
}

} // namespace

TEST_CASE("Sprites are drawn, changed and undone on a sheet, then applied to its import", "[tools][sprites][gpu]")
{
    SheetEditor editor;
    const asset::AssetId texture = editor.add("hero.png", twoBlocks());
    SpriteSheet& sheet = editor.sheet(texture);
    CHECK(sheet.cut.slices.empty());
    CHECK_FALSE(sheet.changed());

    // Found in its pixels.
    CHECK(cutSheetByDrawings(editor.state, sheet, 1) == 2);
    REQUIRE(sheet.cut.slices.size() == 2);
    CHECK(sheet.cut.free);
    CHECK(sheet.cut.slices[0].rect == PixelRect{.x = 2, .y = 3, .width = 6, .height = 10});
    CHECK(sheet.cut.slices[0].name == "hero_0");
    CHECK(sheet.cut.slices[1].name == "hero_1");
    CHECK(sheet.changed());

    // Drawn, partly outside, then trimmed to what shows.
    REQUIRE(addSlice(editor.state, sheet, {.x = 16, .y = 4, .width = 30, .height = 12}));
    const std::string drawn = sheet.selected;
    REQUIRE(sheet.find(drawn) != nullptr);
    CHECK(sheet.find(drawn)->rect == PixelRect{.x = 2, .y = 4, .width = 30, .height = 12});
    CHECK_FALSE(addSlice(editor.state, sheet, {.x = 40, .y = 0, .width = 4, .height = 4}));
    renameSlice(sheet, drawn, "hero_0");
    CHECK(sheet.find(drawn)->name == "hero_0 2");
    renameSlice(sheet, drawn, "Sword");
    removeSlice(sheet, sheet.cut.slices[0].key);
    REQUIRE(sheet.cut.slices.size() == 2);
    CHECK(trimSlice(editor.state, sheet, drawn));
    CHECK(sheet.find(drawn)->rect == PixelRect{.x = 2, .y = 4, .width = 22, .height = 9});

    // Each of those is a step.
    undoSheet(sheet);
    CHECK(sheet.find(drawn)->rect.width == 30);
    undoSheet(sheet);
    CHECK(sheet.cut.slices.size() == 3);
    redoSheet(sheet);
    CHECK(sheet.cut.slices.size() == 2);
    // A change that changes nothing is none.
    const std::size_t steps = sheet.undo.size();
    beginSheetEdit(sheet);
    endSheetEdit(sheet);
    CHECK(sheet.undo.size() == steps);

    REQUIRE(applySheet(editor.state, sheet));
    CHECK_FALSE(sheet.changed());
    editor.import();
    CHECK(editor.names(texture) == std::vector<std::string>{"hero_1", "Sword"});
    CHECK(&editor.sheet(texture) == &sheet);
    CHECK(sheet.cut.slices.size() == 2);

    // Cut again by cells: the sprite found again keeps its name and its identifier, and the key of the one that is gone is not
    // taken by another.
    const asset::AssetId sword = spritesOfTexture(editor.state, texture).back();
    removeSlice(sheet, sheet.cut.slices[0].key);
    REQUIRE(applySheet(editor.state, sheet));
    editor.import();
    CHECK(editor.names(texture) == std::vector<std::string>{"Sword"});
    static_cast<void>(editor.sheet(texture));
    CHECK(cutSheetByCells(editor.state, sheet, {.width = 32, .height = 8}) == 2);
    REQUIRE(sheet.cut.slices.size() == 2);
    CHECK(sheet.cut.slices[0].name != sheet.cut.slices[1].name);
    for (const asset::SpriteSlice& slice : sheet.cut.slices)
    {
        CHECK((slice.name == "Sword" || std::ranges::none_of(editor.database->subAssets(texture), [&](const asset::MetaSubAsset& entry) {
                   return entry.key == slice.key;
               })));
    }
    CHECK(cutSheetByCells(editor.state, sheet, {.width = 64, .height = 64}) == 0);
    CHECK_FALSE(sheet.message.empty());
    revertSheet(sheet);
    CHECK_FALSE(sheet.changed());
    CHECK(spritesOfTexture(editor.state, texture).front() == sword);
}

TEST_CASE("A grid cut by hand keeps its sprites, and what is not applied outlives another selection", "[tools][sprites][gpu]")
{
    SheetEditor editor;
    const asset::AssetId texture = editor.add("tiles.png", twoBlocks());
    REQUIRE(editor.database->setImportOptions(texture, std::vector<serialization::TextProperty>{
                                                           {"sprite_mode", serialization::TextValue(std::string("grid"))},
                                                           {"columns", serialization::TextValue(std::int64_t{2})}}));
    editor.import();
    const std::vector<asset::AssetId> cells = spritesOfTexture(editor.state, texture);
    REQUIRE(cells.size() == 2);
    SpriteSheet& sheet = editor.sheet(texture);
    REQUIRE(sheet.cut.slices.size() == 2);
    CHECK_FALSE(sheet.cut.free);

    cutByHand(sheet);
    CHECK(sheet.changed());
    beginSheetEdit(sheet);
    sheet.cut.slices[1].rect = moveInside(sheet.cut.slices[1].rect, 12, 40, sheet.size);
    endSheetEdit(sheet);
    CHECK(sheet.cut.slices[1].rect == PixelRect{.x = 12, .y = 0, .width = 16, .height = 16});
    // Something else is imported meanwhile.
    static_cast<void>(editor.add("other.png", twoBlocks()));
    CHECK(editor.sheet(texture).cut.slices[1].rect.x == 12);
    REQUIRE(applySheet(editor.state, sheet));
    editor.import();
    CHECK(spritesOfTexture(editor.state, texture) == cells);
    CHECK(editor.state.sprites(cells[1])->x == 12);

    CHECK(rectBetween({9.4f, 3.0f}, {2.6f, 7.2f}, sheet.size) == PixelRect{.x = 2, .y = 3, .width = 8, .height = 5});
    CHECK(rectBetween({40.0f, -3.0f}, {40.0f, -3.0f}, sheet.size) == PixelRect{.x = 31, .y = 0, .width = 1, .height = 1});
}

TEST_CASE("An Aseprite file shows its frames, and makes an entity that plays them", "[tools][sprites][aseprite][gpu]")
{
    SheetEditor editor;
    test::AsepriteWriter writer(32, 16);
    writer.frame();
    writer.layer("Body");
    writer.layer("Sword");
    writer.fill(0, 0, 0, 8, 16, {255, 0, 0, 255});
    writer.fill(1, 10, 0, 4, 4, {0, 0, 255, 255});
    writer.frame();
    writer.fill(0, 2, 0, 8, 16, {255, 0, 0, 255});
    writer.linkedCel(1, 0);
    const asset::AssetId texture = editor.add("knight.aseprite", writer.file());
    CHECK(editor.names(texture) == std::vector<std::string>{"knight_0", "knight_1"});
    // Its frames are cut in Aseprite.
    SpriteSheet& sheet = editor.sheet(texture);
    CHECK(sheet.locked);
    CHECK(sheet.cut.slices.size() == 2);
    CHECK_FALSE(addSlice(editor.state, sheet, {.width = 4, .height = 4}));
    cutByHand(sheet);
    CHECK_FALSE(sheet.changed());

    const auto created = [&] {
        requestCreateFromTexture(editor.state, texture, {1.0f, 2.0f, 0.0f});
        REQUIRE(editor.state.pendingCommand != nullptr);
        scene::Scene scene;
        REQUIRE(editor.state.pendingCommand->apply(scene));
        editor.state.pendingCommand.reset();
        return scene;
    };
    scene::Scene merged = created();
    const scene::Entity knight = merged.firstRoot();
    REQUIRE(merged.has<scene::SpriteAnimator>(knight));
    CHECK(merged.name(knight) == "knight");
    CHECK(editor.database->find(merged.get<scene::SpriteRenderer>(knight).sprite)->name == "knight_0");

    // One entity for each layer, over one another.
    REQUIRE(editor.database->setImportOption(texture, "layers", serialization::TextValue(std::string("separate"))));
    editor.import();
    scene::Scene separate = created();
    const scene::Entity root = separate.firstRoot();
    CHECK_FALSE(separate.has<scene::SpriteAnimator>(root));
    const scene::Entity body = separate.firstChild(root);
    const scene::Entity sword = separate.nextSibling(body);
    REQUIRE(sword.isValid());
    CHECK(separate.name(body) == "Body");
    CHECK(separate.name(sword) == "Sword");
    CHECK(separate.get<scene::SpriteRenderer>(sword).order > separate.get<scene::SpriteRenderer>(body).order);
    CHECK(separate.get<scene::SpriteAnimator>(sword).frames.isValid());
}

TEST_CASE("The tiles drawn in an Aseprite file make a tileset of the project, under their numbers", "[tools][sprites][aseprite][tileset][gpu]")
{
    SheetEditor editor;
    test::AsepriteWriter writer(4, 2);
    writer.frame();
    // The empty one, then a red, a clear and a green one, of 2 by 2 pixels.
    test::AsepriteBytes pixels;
    for (const std::array<std::uint8_t, 4> color : {std::array<std::uint8_t, 4>{}, {255, 0, 0, 255}, {}, {0, 255, 0, 255}})
    {
        for (int pixel = 0; pixel < 4; ++pixel)
        {
            pixels.u8(color[0]).u8(color[1]).u8(color[2]).u8(color[3]);
        }
    }
    writer.tileset(0, 2, 2, 4, pixels.data);
    writer.layer("Map", {.type = 2, .tileset = 0});
    writer.tiles(0, 2, 1, std::vector<std::uint32_t>{1, 3});
    const asset::AssetId texture = editor.add("map.aseprite", writer.file());
    // The sprites of the drawing are its frames, not its tiles, which are on another texture.
    CHECK(editor.names(texture) == std::vector<std::string>{"map"});

    const auto made = createTilesetFile(editor.state, "res://assets", texture);
    REQUIRE(made);
    const auto text = core::readTextFile(*made);
    REQUIRE(text);
    const auto tileset = asset::parseTilesetFile(*text);
    REQUIRE(tileset);
    REQUIRE(tileset->tiles.size() == 2);
    CHECK(tileset->tiles[0].id == 1);
    CHECK(tileset->tiles[1].id == 3);
    CHECK(editor.database->find(tileset->tiles[1].sprite)->name == "map Tiles_3");

    // What the panel changes in the file comes back through its import; the tileset of the drawing has no file to change.
    editor.import();
    const auto id = editor.database->findByPath(editor.project.resourcePath(*made));
    REQUIRE(id);
    CHECK(editTileset(editor.state, *id, [](asset::TilesetData& data) { data.stamps.push_back({.name = "Pair", .cells = {{{0, 0}, 1}, {{1, 0}, 3}}}); }));
    editor.import();
    const auto changed = asset::decodeTileset(*editor.database->loadArtifact(*id));
    REQUIRE(changed);
    CHECK(changed->findStamp("Pair") != nullptr);
    const auto drawn = editor.database->assets(asset::AssetType::Tileset);
    const auto inFile = std::ranges::find(drawn, std::string("map Tiles"), &asset::AssetInfo::name);
    REQUIRE(inFile != drawn.end());
    if (inFile->id != *id)
    {
        CHECK_FALSE(editTileset(editor.state, inFile->id, [](asset::TilesetData&) {}));
    }
}
