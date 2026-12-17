#include "AsepriteWriter.hpp"

#include <devex/asset/Artifact.hpp>
#include <devex/asset/SpriteData.hpp>
#include <devex/asset/TilesetData.hpp>
#include <devex/asset/import/AsepriteFile.hpp>
#include <devex/asset/import/Importer.hpp>
#include <devex/asset/import/SpriteSlicing.hpp>
#include <devex/core/File.hpp>
#include <devex/core/Uuid.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <system_error>
#include <vector>

using Catch::Approx;
using devex::asset::AsepriteData;
using devex::asset::AssetId;
using devex::asset::AssetType;
using devex::asset::Image;
using devex::asset::ImportedArtifact;
using devex::asset::ImportResult;
using devex::asset::PixelRect;
using devex::asset::SpriteAnimationData;
using devex::asset::SpriteData;
using devex::asset::SpriteFramesData;
using devex::asset::SpriteSlice;
using devex::serialization::TextProperty;
using devex::serialization::TextValue;
using devex::test::AsepriteBytes;
using devex::test::AsepriteColor;
using devex::test::AsepriteTagSettings;
using devex::test::AsepriteWriter;

namespace {

constexpr AsepriteColor red{255, 0, 0, 255};
constexpr AsepriteColor green{0, 255, 0, 255};
constexpr AsepriteColor blue{0, 0, 255, 255};
constexpr AsepriteColor clear{0, 0, 0, 0};

[[nodiscard]] AsepriteColor at(const Image& image, std::uint32_t x, std::uint32_t y)
{
    const std::uint8_t* const pixel = &image.rgba[(static_cast<std::size_t>(y) * image.width + x) * 4];
    return {pixel[0], pixel[1], pixel[2], pixel[3]};
}

// Within a step of the 255 that a channel has.
[[nodiscard]] bool close(const AsepriteColor& color, const AsepriteColor& expected)
{
    return std::ranges::equal(color, expected, [](int first, int second) { return std::abs(first - second) <= 1; });
}

[[nodiscard]] AsepriteData parsed(const AsepriteWriter& writer)
{
    devex::core::Result<AsepriteData> sprite = devex::asset::parseAseprite(writer.file());
    REQUIRE(sprite.has_value());
    return std::move(*sprite);
}

[[nodiscard]] Image drawn(const AsepriteData& sprite, std::uint32_t frame = 0)
{
    return devex::asset::drawAsepriteFrame(sprite, frame, devex::asset::drawnLayers(sprite));
}

// An Aseprite file in a temporary directory, imported with options, again and again when asked to.
class AsepriteImport
{
public:
    explicit AsepriteImport(const std::vector<std::byte>& file)
        : m_directory(std::filesystem::temp_directory_path() / ("devex-aseprite-" + devex::core::Uuid::generate().toString()))
        , m_mainId(AssetId::generate())
    {
        std::filesystem::create_directories(m_directory);
        write(file);
    }

    ~AsepriteImport()
    {
        std::error_code ignored;
        std::filesystem::remove_all(m_directory, ignored);
    }

    AsepriteImport(const AsepriteImport&) = delete;
    AsepriteImport& operator=(const AsepriteImport&) = delete;

    void write(const std::vector<std::byte>& file)
    {
        REQUIRE(devex::core::writeFileAtomically(path(), file).has_value());
    }

    [[nodiscard]] std::filesystem::path path() const
    {
        return m_directory / "hero.aseprite";
    }

    void run(std::vector<TextProperty> options = {})
    {
        options.push_back({"mipmaps", TextValue(false)});
        options.push_back({"compress", TextValue(false)});
        devex::asset::ImportContext context{.source = path(), .mainId = m_mainId, .name = "hero", .options = std::move(options), .subAssets = m_ids};
        devex::core::Result<ImportResult> imported = devex::asset::importAsepriteFile(context);
        REQUIRE(imported.has_value());
        m_ids = context.subAssets;
        result = std::move(*imported);
        const auto texture = devex::asset::decodeTexture(result.artifacts.front().bytes);
        REQUIRE(texture.has_value());
        sheet = devex::asset::decodeTextureLevel(*texture, 0).value();
    }

    [[nodiscard]] const ImportedArtifact* find(AssetType type, std::string_view name) const
    {
        const auto found = std::ranges::find_if(result.artifacts, [&](const ImportedArtifact& artifact) { return artifact.type == type && artifact.name == name; });
        return found != result.artifacts.end() ? &*found : nullptr;
    }

    [[nodiscard]] SpriteData sprite(std::string_view name) const
    {
        const ImportedArtifact* const artifact = find(AssetType::Sprite, name);
        REQUIRE(artifact != nullptr);
        return devex::asset::decodeSprite(artifact->bytes).value();
    }

    [[nodiscard]] SpriteFramesData frames(std::string_view name = "hero") const
    {
        const ImportedArtifact* const artifact = find(AssetType::SpriteFrames, name);
        REQUIRE(artifact != nullptr);
        return devex::asset::decodeSpriteFrames(artifact->bytes).value();
    }

    // A pixel of a sprite, from its top-left corner.
    [[nodiscard]] AsepriteColor pixel(std::string_view name, std::uint32_t x, std::uint32_t y) const
    {
        const SpriteData data = sprite(name);
        return at(sheet, data.x + x, data.y + y);
    }

    // The names of the sprites an animation shows.
    [[nodiscard]] std::vector<std::string> shown(const SpriteAnimationData& animation) const
    {
        std::vector<std::string> names;
        for (const AssetId id : animation.frames)
        {
            const auto found = std::ranges::find(result.artifacts, id, &ImportedArtifact::id);
            names.push_back(found != result.artifacts.end() ? found->name : std::string("?"));
        }
        return names;
    }

    ImportResult result;
    Image sheet;

private:
    std::filesystem::path m_directory;
    AssetId m_mainId;
    devex::asset::SubAssetIds m_ids;
};

// Four frames of 8 by 8: a body that fills a half, and a sword that comes on the third and fourth frames.
[[nodiscard]] AsepriteWriter knight()
{
    AsepriteWriter writer(8, 8);
    writer.frame(100);
    writer.layer("Body");
    writer.layer("Sword");
    const std::vector<AsepriteTagSettings> tags{{.name = "idle", .from = 0, .to = 1},
                                                {.name = "attack", .from = 1, .to = 3, .direction = 2, .repeat = 1}};
    writer.tags(tags);
    writer.fill(0, 0, 0, 4, 8, red);
    writer.frame(100);
    writer.linkedCel(0, 0);
    writer.frame(250);
    writer.fill(0, 0, 4, 4, 4, red);
    writer.fill(1, 6, 2, 2, 2, blue);
    writer.userText("event:swing\nA note\nevent: hit ");
    writer.frame(100);
    writer.linkedCel(0, 2);
    writer.linkedCel(1, 2);
    return writer;
}

} // namespace

TEST_CASE("Layers of an Aseprite file draw over one another as they do in Aseprite", "[asset][aseprite]")
{
    AsepriteWriter writer(4, 4);
    writer.frame();
    writer.layer("Back");
    writer.layer("Half", {.opacity = 128});
    writer.layer("Hidden", {.flags = 0});
    writer.layer("Photo", {.flags = 1 | 64});
    writer.fill(0, 0, 0, 4, 4, red);
    // It leaves the canvas at the bottom right.
    writer.fill(1, 2, 2, 10, 10, blue);
    writer.fill(2, 0, 0, 4, 4, green);
    writer.fill(3, 0, 0, 4, 4, green);
    const AsepriteData sprite = parsed(writer);
    CHECK(sprite.width == 4);
    CHECK(sprite.layers.size() == 4);
    const Image image = drawn(sprite);
    CHECK(at(image, 0, 0) == red);
    CHECK(close(at(image, 3, 3), {127, 0, 128, 255}));

    // The hidden layers when asked for, but never the references.
    const Image all = devex::asset::drawAsepriteFrame(sprite, 0, devex::asset::drawnLayers(sprite, true));
    CHECK(at(all, 0, 0) == green);
    const std::vector<bool> layers = devex::asset::drawnLayers(sprite, true);
    CHECK(layers == std::vector<bool>{true, true, true, false});
}

TEST_CASE("The blend modes of Aseprite mix colours as it does", "[asset][aseprite]")
{
    const auto blended = [](std::uint32_t mode, const AsepriteColor& back, const AsepriteColor& source) {
        AsepriteWriter writer(1, 1);
        writer.frame();
        writer.layer("Back");
        writer.layer("Front", {.blend = mode});
        writer.fill(0, 0, 0, 1, 1, back);
        writer.fill(1, 0, 0, 1, 1, source);
        return at(drawn(parsed(writer)), 0, 0);
    };
    constexpr AsepriteColor back{200, 100, 50, 255};
    constexpr AsepriteColor front{100, 200, 150, 255};
    // Worked out by hand from the formulas of the modes, on 255.
    const std::map<std::uint32_t, AsepriteColor> expected{
        {0, front},                   // Normal
        {1, {78, 78, 29, 255}},       // Multiply
        {2, {222, 222, 171, 255}},    // Screen
        {3, {188, 157, 59, 255}},     // Overlay
        {4, {100, 100, 50, 255}},     // Darken
        {5, {200, 200, 150, 255}},    // Lighten
        {6, {255, 255, 121, 255}},    // Colour dodge
        {7, {115, 57, 0, 255}},       // Colour burn
        {8, {157, 188, 86, 255}},     // Hard light
        {10, {100, 100, 100, 255}},   // Difference
        {11, {143, 143, 141, 255}},   // Exclusion
        {16, {255, 255, 200, 255}},   // Addition
        {17, {100, 0, 0, 255}},       // Subtract
        {18, {255, 128, 85, 255}},    // Divide
    };
    for (const auto& [mode, color] : expected)
    {
        CAPTURE(mode, blended(mode, back, front));
        CHECK(close(blended(mode, back, front), color));
    }
    // The modes that change the hue, the saturation and the light keep what they say.
    const auto light = [](const AsepriteColor& color) { return 0.3 * color[0] + 0.59 * color[1] + 0.11 * color[2]; };
    CHECK(light(blended(12, back, front)) == Approx(light(back)).margin(1.5));
    CHECK(light(blended(14, back, front)) == Approx(light(back)).margin(1.5));
    CHECK(light(blended(15, back, front)) == Approx(light(front)).margin(1.5));
    const AsepriteColor grey = blended(13, back, {90, 90, 90, 255});
    CHECK(std::abs(grey[0] - grey[1]) <= 1);
    CHECK(std::abs(grey[1] - grey[2]) <= 1);
    // Over nothing, a mode has nothing to mix with.
    CHECK(blended(1, clear, front) == front);
}

TEST_CASE("Groups, depths of cels and linked cels place what an Aseprite file draws", "[asset][aseprite]")
{
    const auto make = [](std::uint32_t flags) {
        AsepriteWriter writer(2, 1, 32, flags);
        writer.frame();
        writer.layer("Back");
        writer.layer("Group", {.type = 1, .opacity = 0});
        writer.layer("Inside", {.level = 1});
        writer.layer("Top");
        writer.fill(0, 0, 0, 2, 1, red);
        writer.fill(2, 0, 0, 1, 1, green);
        return writer;
    };
    // The opacity of a group counts only in the files that give them one.
    CHECK(at(drawn(parsed(make(1))), 0, 0) == green);
    CHECK(at(drawn(parsed(make(1 | 2))), 0, 0) == red);

    // A group that is hidden hides what it holds.
    AsepriteWriter hidden(1, 1);
    hidden.frame();
    hidden.layer("Group", {.flags = 0, .type = 1});
    hidden.layer("Inside", {.level = 1});
    hidden.layer("Out");
    hidden.fill(1, 0, 0, 1, 1, green);
    hidden.fill(2, 0, 0, 1, 1, red);
    const AsepriteData sprite = parsed(hidden);
    CHECK(sprite.layers[1].parent == 0);
    CHECK_FALSE(sprite.layers[2].parent.has_value());
    CHECK(devex::asset::drawnLayers(sprite) == std::vector<bool>{false, false, true});

    // A cel drawn one layer above its own covers the next one.
    AsepriteWriter raised(1, 1);
    raised.frame();
    raised.layer("Low");
    raised.layer("High");
    raised.fill(0, 0, 0, 1, 1, red, 255, 1);
    raised.fill(1, 0, 0, 1, 1, green);
    CHECK(at(drawn(parsed(raised)), 0, 0) == red);

    // A linked cel shows the one of its frame, where that one is.
    AsepriteWriter linked(2, 1);
    linked.frame();
    linked.layer("Only");
    linked.fill(0, 1, 0, 1, 1, blue);
    linked.frame();
    linked.linkedCel(0, 0);
    CHECK(at(drawn(parsed(linked), 1), 0, 0) == clear);
    CHECK(at(drawn(parsed(linked), 1), 1, 0) == blue);
}

TEST_CASE("Aseprite files of indexed colours, of greys and of tiles are read", "[asset][aseprite]")
{
    const std::vector<AsepriteColor> colors{red, green, blue};
    AsepriteWriter indexed(3, 1, 8);
    indexed.frame();
    indexed.palette(colors);
    indexed.layer("Drawing");
    indexed.cel(0, 0, 0, 3, 1, AsepriteBytes().u8(0).u8(1).u8(2).data);
    const Image image = drawn(parsed(indexed));
    // The first colour stands for what is clear.
    CHECK(at(image, 0, 0) == clear);
    CHECK(at(image, 1, 0) == green);
    CHECK(at(image, 2, 0) == blue);

    // The background has no clear pixel.
    AsepriteWriter background(1, 1, 8);
    background.frame();
    background.palette(colors);
    background.layer("Background", {.flags = 1 | 8});
    background.cel(0, 0, 0, 1, 1, AsepriteBytes().u8(0).data);
    CHECK(at(drawn(parsed(background)), 0, 0) == red);

    AsepriteWriter greys(1, 1, 16);
    greys.frame();
    greys.layer("Drawing");
    greys.cel(0, 0, 0, 1, 1, AsepriteBytes().u8(90).u8(128).data);
    CHECK(at(drawn(parsed(greys)), 0, 0) == AsepriteColor{90, 90, 90, 128});

    // Tiles of 2 by 2: the empty one, then one whose top-left pixel is red and whose top-right one is green.
    AsepriteWriter tiles(6, 2);
    tiles.frame();
    AsepriteBytes pixels;
    pixels.zeros(16);
    pixels.u8(255).u8(0).u8(0).u8(255).u8(0).u8(255).u8(0).u8(255).zeros(8);
    tiles.tileset(7, 2, 2, 2, pixels.data);
    tiles.layer("Map", {.type = 2, .tileset = 7});
    const std::vector<std::uint32_t> ids{1, 1 | 0x20000000u, 1 | 0x80000000u};
    tiles.tiles(0, 3, 1, ids);
    const Image map = drawn(parsed(tiles));
    CHECK(at(map, 0, 0) == red);
    CHECK(at(map, 1, 0) == green);
    CHECK(at(map, 0, 1) == clear);
    // Flipped from side to side, then turned around its diagonal.
    CHECK(at(map, 2, 0) == green);
    CHECK(at(map, 3, 0) == red);
    CHECK(at(map, 4, 0) == red);
    CHECK(at(map, 4, 1) == green);
    CHECK(at(map, 5, 0) == clear);
}

TEST_CASE("The tags of Aseprite play their frames in their direction", "[asset][aseprite]")
{
    using devex::asset::AsepriteDirection;
    using devex::asset::AsepriteTag;
    using Frames = std::vector<std::uint32_t>;
    const auto frames = [](AsepriteDirection direction, std::uint32_t repeat, std::uint32_t to = 3) {
        return devex::asset::framesOf({.name = "a", .from = 1, .to = to, .direction = direction, .repeat = repeat});
    };
    CHECK(frames(AsepriteDirection::Forward, 0) == Frames{1, 2, 3});
    CHECK(frames(AsepriteDirection::Forward, 2) == Frames{1, 2, 3, 1, 2, 3});
    CHECK(frames(AsepriteDirection::Reverse, 0) == Frames{3, 2, 1});
    // There and back, its ends shown once as it loops.
    CHECK(frames(AsepriteDirection::PingPong, 0) == Frames{1, 2, 3, 2});
    CHECK(frames(AsepriteDirection::PingPong, 1) == Frames{1, 2, 3});
    CHECK(frames(AsepriteDirection::PingPong, 2) == Frames{1, 2, 3, 2, 1});
    CHECK(frames(AsepriteDirection::PingPongReverse, 0) == Frames{3, 2, 1, 2});
    CHECK(frames(AsepriteDirection::PingPong, 0, 1) == Frames{1});
}

TEST_CASE("An Aseprite file imports its frames on one texture, with its animations", "[asset][aseprite]")
{
    AsepriteImport import(knight().file());
    import.run();
    REQUIRE(import.result.artifacts.size() == 6);
    CHECK(import.result.artifacts.front().type == AssetType::Texture);
    // Two frames are the same drawing, as the two others: each is there once.
    CHECK(import.sprite("hero_0").x == import.sprite("hero_1").x);
    CHECK(import.sprite("hero_2").x == import.sprite("hero_3").x);
    CHECK((import.sprite("hero_0").x != import.sprite("hero_2").x || import.sprite("hero_0").y != import.sprite("hero_2").y));
    CHECK(import.sprite("hero_0").width == 8);
    CHECK(import.pixel("hero_0", 0, 0) == red);
    CHECK(import.pixel("hero_2", 0, 0)[3] == 0);
    CHECK(import.pixel("hero_2", 6, 2) == blue);
    // The edges go on around each frame, where a smooth filter looks.
    const SpriteData first = import.sprite("hero_0");
    REQUIRE(first.x > 0);
    CHECK(at(import.sheet, first.x - 1, first.y) == red);

    const SpriteFramesData frames = import.frames();
    REQUIRE(frames.animations.size() == 2);
    const SpriteAnimationData& idle = frames.animations[0];
    CHECK(idle.name == "idle");
    CHECK(idle.fps == Approx(10.0f));
    CHECK(idle.loop);
    CHECK(idle.durations.empty());
    CHECK(import.shown(idle) == std::vector<std::string>{"hero_0", "hero_1"});
    // Played once, its slow frame two and a half times as long as the others.
    const SpriteAnimationData& attack = frames.animations[1];
    CHECK_FALSE(attack.loop);
    CHECK(import.shown(attack) == std::vector<std::string>{"hero_1", "hero_2", "hero_3"});
    CHECK(attack.durations == std::vector<float>{1.0f, 2.5f, 1.0f});
    CHECK(attack.length() == Approx(0.45f));
    REQUIRE(attack.events.size() == 2);
    CHECK(attack.events[0] == devex::asset::SpriteAnimationEvent{.frame = 1, .name = "swing"});
    CHECK(attack.events[1] == devex::asset::SpriteAnimationEvent{.frame = 1, .name = "hit"});

    // Imported again after a change, everything keeps its identifier.
    const AssetId sprite = import.find(AssetType::Sprite, "hero_2")->id;
    const AssetId animations = import.find(AssetType::SpriteFrames, "hero")->id;
    AsepriteWriter longer = knight();
    longer.frame(100);
    import.write(longer.file());
    import.run();
    CHECK(import.find(AssetType::Sprite, "hero_4") != nullptr);
    CHECK(import.find(AssetType::Sprite, "hero_2")->id == sprite);
    CHECK(import.find(AssetType::SpriteFrames, "hero")->id == animations);
}

TEST_CASE("Trimmed Aseprite frames keep their place, and separate layers their own animations", "[asset][aseprite]")
{
    AsepriteImport import(knight().file());
    import.run({{"trim", TextValue(true)}, {"pivot", devex::serialization::makeCall("vec2", {TextValue(0.5), TextValue(0.0)})}});
    const SpriteData trimmed = import.sprite("hero_2");
    CHECK(trimmed.width == 8);
    CHECK(trimmed.height == 6);
    const SpriteData body = import.sprite("hero_0");
    CHECK(body.width == 4);
    CHECK(body.height == 8);
    // Its feet are in the middle of the canvas: on the right edge of what is left of it.
    CHECK(body.pivot.x == Approx(1.0f));
    CHECK(body.pivot.y == Approx(0.0f));

    import.run({{"layers", TextValue(std::string("separate"))}});
    CHECK(import.find(AssetType::Sprite, "hero_0") == nullptr);
    CHECK(import.pixel("hero Body_2", 0, 4) == red);
    CHECK(import.pixel("hero Body_2", 6, 2)[3] == 0);
    CHECK(import.pixel("hero Sword_2", 6, 2) == blue);
    const SpriteFramesData bodyFrames = import.frames("hero Body");
    const SpriteFramesData sword = import.frames("hero Sword");
    REQUIRE(sword.animations.size() == 2);
    CHECK(import.shown(sword.animations[1]) == std::vector<std::string>{"hero Sword_1", "hero Sword_2", "hero Sword_3"});
    // The events are with the layer that has them.
    CHECK(sword.animations[1].events.size() == 2);
    CHECK(bodyFrames.animations[1].events.empty());
}

TEST_CASE("The tilesets drawn in an Aseprite file become tilesets, whose tiles follow the file", "[asset][aseprite][tileset]")
{
    // Tiles of 2 by 2: the empty one, a red one, one without a pixel, and a green one.
    const auto drawing = [](std::uint32_t count) {
        AsepriteWriter writer(4, 2);
        writer.frame();
        AsepriteBytes pixels;
        const std::array<AsepriteColor, 5> colors{clear, red, clear, green, blue};
        for (std::uint32_t tile = 0; tile < count; ++tile)
        {
            for (int pixel = 0; pixel < 4; ++pixel)
            {
                for (const std::uint8_t channel : colors[tile])
                {
                    pixels.u8(channel);
                }
            }
        }
        writer.tileset(0, 2, 2, count, pixels.data);
        writer.layer("Map", {.type = 2, .tileset = 0});
        writer.tiles(0, 2, 1, std::vector<std::uint32_t>{1, 3});
        return writer;
    };
    const AsepriteData read = parsed(drawing(4));
    REQUIRE(read.tilesets.size() == 1);
    CHECK(read.tilesets.front().name == "Tiles");
    CHECK(read.tilesets.front().count == 4);

    AsepriteImport import(drawing(4).file());
    import.run();
    // The drawing of the layer is still a sprite.
    CHECK(import.pixel("hero", 0, 0) == red);
    CHECK(import.pixel("hero", 2, 0) == green);
    const auto tiles = [&import] {
        const ImportedArtifact* const artifact = import.find(AssetType::Tileset, "hero Tiles");
        REQUIRE(artifact != nullptr);
        return devex::asset::decodeTileset(artifact->bytes).value();
    };
    const devex::asset::TilesetData first = tiles();
    REQUIRE(first.tiles.size() == 2);
    CHECK(first.tiles[0].id == 1);
    CHECK(first.tiles[1].id == 3);
    CHECK(first.tiles[1].sprite == import.find(AssetType::Sprite, "hero Tiles_3")->id);
    const SpriteData green3 = import.sprite("hero Tiles_3");
    const ImportedArtifact* const texture = import.find(AssetType::Texture, "hero Tiles");
    REQUIRE(texture != nullptr);
    CHECK(green3.texture == texture->id);
    CHECK(green3.width == 2);
    const Image sheet = devex::asset::decodeTextureLevel(devex::asset::decodeTexture(texture->bytes).value(), 0).value();
    CHECK(at(sheet, green3.x, green3.y) == green);
    CHECK(sheet.width == green3.textureWidth);

    // A tile drawn later comes with its number, and the others keep theirs, with their identifiers.
    const AssetId tileset = import.find(AssetType::Tileset, "hero Tiles")->id;
    import.write(drawing(5).file());
    import.run();
    const devex::asset::TilesetData second = tiles();
    REQUIRE(second.tiles.size() == 3);
    CHECK(second.tiles[1] == first.tiles[1]);
    CHECK(second.tiles[2].id == 4);
    CHECK(import.find(AssetType::Tileset, "hero Tiles")->id == tileset);

    // Cut as another image, the file gives none.
    import.run({{"sprite_mode", TextValue(std::string("single"))}});
    CHECK(import.find(AssetType::Tileset, "hero Tiles") == nullptr);
}

TEST_CASE("The slices of an Aseprite file are sprites, with their border and their pivot", "[asset][aseprite]")
{
    AsepriteWriter writer(16, 16);
    writer.frame();
    writer.layer("Interface");
    writer.slice("Button", {4, 2, 10, 8}, {3, 1, 4, 5}, {5, 8});
    writer.slice("Button", {12, 12, 40, 40}, {0, 0, 4, 4}, {0, 0});
    writer.fill(0, 0, 0, 16, 16, green);
    AsepriteImport import(writer.file());
    import.run();
    const SpriteData button = import.sprite("Button");
    CHECK(button.x == 4);
    CHECK(button.y == 2);
    CHECK(button.width == 10);
    CHECK(button.height == 8);
    CHECK(button.border == devex::math::Vec4{3.0f, 2.0f, 3.0f, 1.0f});
    CHECK(button.pivot.x == Approx(0.5f));
    CHECK(button.pivot.y == Approx(0.0f));
    // Another one with the same name, which leaves the canvas.
    CHECK(import.sprite("Button 2").width == 4);
    // A still drawing is one sprite, on a texture of its size, with nothing to play.
    CHECK(import.sheet.width == 16);
    CHECK(import.sprite("hero").width == 16);
    CHECK(import.find(AssetType::SpriteFrames, "hero") == nullptr);

    // Cut as a sheet, it is an image like another one.
    import.run({{"sprite_mode", TextValue(std::string("grid"))}, {"columns", TextValue(std::int64_t{2})}, {"rows", TextValue(std::int64_t{2})}});
    CHECK(import.result.artifacts.size() == 5);
    CHECK(import.sprite("hero_3").x == 8);
    const auto image = devex::asset::readSheet(import.path());
    REQUIRE(image.has_value());
    CHECK(image->width == 16);
}

TEST_CASE("Damaged Aseprite files are refused, wherever they are cut", "[asset][aseprite]")
{
    CHECK_FALSE(devex::asset::parseAseprite({}).has_value());
    const std::vector<std::byte> file = knight().file();
    CHECK(devex::asset::parseAseprite(file).has_value());
    for (std::size_t size = 0; size < file.size(); size += 7)
    {
        CHECK_FALSE(devex::asset::parseAseprite(std::span(file).first(size)).has_value());
    }
    // Any byte changed is refused or read, without reading outside the file.
    for (std::size_t index = 0; index < file.size(); index += 3)
    {
        for (const std::byte value : {std::byte{0xFF}, std::byte{0x00}, std::byte{0x7F}})
        {
            std::vector<std::byte> broken = file;
            broken[index] = value;
            if (const auto sprite = devex::asset::parseAseprite(broken); sprite && sprite->width <= 64 && sprite->height <= 64)
            {
                CHECK(drawn(*sprite).rgba.size() == static_cast<std::size_t>(sprite->width) * sprite->height * 4);
            }
        }
    }
}

TEST_CASE("Sheets are cut by cells and by drawings, and slices keep their text", "[asset][sprite][slicing]")
{
    // Two drawings on a row, the second in two parts a pixel apart, and one below.
    Image image{.width = 32, .height = 32, .rgba = std::vector<std::uint8_t>(32 * 32 * 4)};
    const auto paint = [&](const PixelRect& rect) {
        for (std::uint32_t y = rect.y; y < rect.y + rect.height; ++y)
        {
            for (std::uint32_t x = rect.x; x < rect.x + rect.width; ++x)
            {
                image.rgba[(static_cast<std::size_t>(y) * image.width + x) * 4 + 3] = 255;
            }
        }
    };
    paint({.x = 18, .y = 1, .width = 4, .height = 4});
    paint({.x = 18, .y = 6, .width = 4, .height = 4});
    paint({.x = 2, .y = 3, .width = 6, .height = 8});
    paint({.x = 10, .y = 20, .width = 3, .height = 5});
    CHECK(devex::asset::findSprites(image, 0).size() == 4);
    const std::vector<PixelRect> found = devex::asset::findSprites(image, 2);
    REQUIRE(found.size() == 3);
    CHECK(found[0] == PixelRect{.x = 2, .y = 3, .width = 6, .height = 8});
    CHECK(found[1] == PixelRect{.x = 18, .y = 1, .width = 4, .height = 9});
    CHECK(found[2] == PixelRect{.x = 10, .y = 20, .width = 3, .height = 5});
    CHECK(devex::asset::visiblePixels(image, {.x = 8, .y = 16, .width = 16, .height = 16}) == found[2]);
    CHECK_FALSE(devex::asset::visiblePixels(image, {.x = 24, .y = 24, .width = 8, .height = 8}).has_value());

    const std::vector<PixelRect> cells = devex::asset::cutCells(image, {.width = 8, .height = 8, .offsetX = 1, .offsetY = 1, .gapX = 1, .gapY = 1});
    REQUIRE(cells.size() == 4);
    CHECK(cells.front() == PixelRect{.x = 1, .y = 1, .width = 8, .height = 8});
    CHECK(cells.back().y == 19);

    const std::vector<SpriteSlice> slices{
        {.key = "0", .name = "Sword \"long\"", .rect = found[0], .pivot = std::nullopt, .border = std::nullopt},
        {.key = "7", .name = "Shield", .rect = found[1], .pivot = devex::math::Vec2{0.5f, 0.0f}, .border = devex::math::Vec4{1.0f, 2.0f, 1.0f, 0.0f}},
        {.key = "8", .name = "Panel", .rect = found[2], .pivot = std::nullopt, .border = devex::math::Vec4{1.0f}}};
    const auto read = devex::asset::readSpriteSlices(devex::asset::writeSpriteSlices(slices));
    REQUIRE(read.has_value());
    CHECK(*read == slices);
    const auto parse = [](std::string_view text) {
        const auto document = devex::serialization::parseText(std::string("[a]\nslices = ") + std::string(text) + "\n");
        REQUIRE(document.has_value());
        return devex::asset::readSpriteSlices(*document->sections.front().findProperty("slices")).has_value();
    };
    CHECK(parse("list()"));
    CHECK_FALSE(parse("3"));
    CHECK_FALSE(parse("list(slice(\"0\", \"a\"))"));
    CHECK_FALSE(parse("list(slice(\"0\", \"a\", vec4(0, 0, 0, 4)))"));
    CHECK_FALSE(parse("list(slice(\"0\", \"a\", vec4(0, 0, 4, 4)), slice(\"0\", \"b\", vec4(0, 0, 4, 4)))"));
}
