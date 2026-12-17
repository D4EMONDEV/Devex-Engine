#include <devex/asset/Artifact.hpp>
#include <devex/asset/AssetSource.hpp>
#include <devex/asset/TilesetData.hpp>
#include <devex/runtime/SceneExtraction.hpp>
#include <devex/runtime/TilePrefabs.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/Light2DComponents.hpp>
#include <devex/scene/Prefab.hpp>
#include <devex/scene/SceneSerializer.hpp>
#include <devex/scene/TilemapComponents.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using Catch::Approx;
using devex::asset::AssetId;
using devex::math::Vec2;
using devex::math::Vec3;
using devex::scene::Entity;
using devex::scene::Scene;
using devex::scene::Tilemap;
using devex::scene::Transform;

namespace {

// A tileset alone, without a project on disk.
class OneTileset final : public devex::asset::AssetSource
{
public:
    explicit OneTileset(const devex::asset::TilesetData& tileset)
        : m_bytes(devex::asset::encodeTileset(tileset))
    {
        m_info = {.id = id, .type = devex::asset::AssetType::Tileset, .name = "tiles", .source = id};
    }

    [[nodiscard]] const devex::asset::Project& project() const noexcept override
    {
        return m_project;
    }

    [[nodiscard]] const devex::asset::AssetInfo* find(AssetId asset) const override
    {
        return asset == id ? &m_info : nullptr;
    }

    [[nodiscard]] std::vector<devex::asset::AssetInfo> assets(std::optional<devex::asset::AssetType> /*type*/) const override
    {
        return {m_info};
    }

    [[nodiscard]] std::optional<AssetId> findByPath(std::string_view /*resourcePath*/) const override
    {
        return std::nullopt;
    }

    [[nodiscard]] devex::core::Result<std::vector<std::byte>> loadArtifact(AssetId asset) const override
    {
        if (asset != id)
        {
            return devex::core::makeError(devex::core::ErrorCode::NotFound, "no such asset");
        }
        return m_bytes;
    }

    [[nodiscard]] devex::core::Result<std::string> sceneText(AssetId /*asset*/) const override
    {
        return devex::core::makeError(devex::core::ErrorCode::NotFound, "no scenes here");
    }

    const AssetId id = AssetId::generate();

private:
    devex::asset::Project m_project;
    devex::asset::AssetInfo m_info;
    std::vector<std::byte> m_bytes;
};

// The prefab of a chest whose lid is under it.
struct Chest
{
    Chest()
    {
        Scene source;
        const Entity chest = source.createEntity("Chest");
        source.add<Transform>(chest).position = {7.0f, 7.0f, 0.5f};
        const Entity lid = source.createEntity("Lid");
        source.add<Transform>(lid).position = {0.0f, 1.0f, 0.0f};
        REQUIRE(source.setParent(lid, chest));
        text = devex::scene::saveScene(source);
        devex::scene::setPrefabSourceLoader([this](AssetId) -> devex::core::Result<std::string> { return text; });
    }
    ~Chest()
    {
        devex::scene::setPrefabSourceLoader({});
    }
    Chest(const Chest&) = delete;
    Chest& operator=(const Chest&) = delete;

    std::string text;
    const AssetId id = AssetId::generate();
};

} // namespace

TEST_CASE("The tiles that name a prefab put it in their cells, turned as they are, and take it away", "[runtime][tilemap]")
{
    const Chest chest;
    devex::asset::TilesetData tileset;
    tileset.tiles = {{.id = 1}, {.id = 2, .prefab = chest.id, .offset = {0.0f, -0.5f}}};
    OneTileset source(tileset);
    devex::runtime::AssetManager assets(nullptr, &source);
    Scene scene;
    const Entity level = scene.createEntity("Level");
    scene.add<Transform>(level);
    Tilemap painted{.tileset = source.id, .cellSize = {2.0f, 2.0f}};
    devex::scene::setTile(painted, {0, 0}, 1);
    devex::scene::setTile(painted, {3, 1}, 2);
    devex::scene::setTile(painted, {4, 1}, devex::scene::turnedTile(2, 1));
    devex::scene::setTile(painted, {5, 1}, 2 | devex::scene::tileFlipX);
    scene.add<Tilemap>(level, painted);

    devex::runtime::TilePrefabs prefabs;
    prefabs.update(scene, assets);
    const auto at = [&](int x, int y) { return scene.findEntity(devex::runtime::tilePrefabId(scene.uuid(level), {x, y})); };
    CHECK_FALSE(at(0, 0).isValid());
    const Entity first = at(3, 1);
    REQUIRE(first.isValid());
    CHECK(scene.parent(first) == level);
    CHECK(scene.firstChild(first).isValid());
    CHECK(scene.get<Transform>(first).position == Vec3{7.0f, 2.0f, 0.5f});
    // A quarter turn, then a mirror.
    const devex::math::Vec3 right = scene.get<Transform>(at(4, 1)).rotation * Vec3{1.0f, 0.0f, 0.0f};
    CHECK(right.y == Approx(1.0f));
    CHECK(scene.get<Transform>(at(5, 1)).scale.x == -1.0f);

    // What the game destroyed does not come back, however often the cells are looked at and whatever is painted elsewhere.
    scene.destroyEntity(first);
    prefabs.update(scene, assets);
    devex::scene::setTile(scene.get<Tilemap>(level), {9, 9}, 2);
    const Entity kept = at(4, 1);
    prefabs.update(scene, assets);
    CHECK_FALSE(at(3, 1).isValid());
    CHECK(at(4, 1) == kept);
    CHECK(at(9, 9).isValid());
    // An emptied cell loses its prefab.
    devex::scene::setTile(scene.get<Tilemap>(level), {9, 9}, 0);
    prefabs.update(scene, assets);
    CHECK_FALSE(at(9, 9).isValid());
    scene.remove<Tilemap>(level);
    prefabs.update(scene, assets);
    CHECK_FALSE(at(4, 1).isValid());
}

TEST_CASE("The tiles that occlude hide the lights along the sides of their cells, whatever their shape", "[runtime][extraction][light2d][tilemap]")
{
    devex::asset::TilesetData tileset;
    tileset.tiles = {{.id = 1, .occluder = true}, {.id = 2}};
    devex::scene::TileGrid grid;
    grid.set({0, 0}, 1);
    grid.set({1, 0}, 1);
    grid.set({0, 1}, 2);
    // Two squares side by side: their outline in four sides.
    CHECK(devex::runtime::tileOccluders(grid, tileset).size() == 4);
    // Two diamonds that touch by a side hide by the six others, and two hexagons by ten.
    tileset.grid.shape = devex::asset::TileShape::Isometric;
    const auto diamonds = devex::runtime::tileOccluders(grid, tileset);
    CHECK(diamonds.size() == 6);
    for (const auto& [from, to] : diamonds)
    {
        CHECK(devex::math::length(to - from) == Approx(std::sqrt(0.5f)));
    }
    tileset.grid.shape = devex::asset::TileShape::Hexagon;
    CHECK(devex::runtime::tileOccluders(grid, tileset).size() == 10);

    // Found again only when a cell changes.
    OneTileset source(tileset);
    devex::runtime::AssetManager assets(nullptr, &source);
    Scene scene;
    const Entity level = scene.createEntity("Level");
    scene.add<Transform>(level);
    Tilemap painted{.tileset = source.id, .cellSize = {2.0f, 2.0f}};
    grid.write(painted);
    scene.add<Tilemap>(level, painted);
    const Entity lamp = scene.createEntity("Lamp");
    scene.add<Transform>(lamp);
    scene.add<devex::scene::PointLight2D>(lamp, devex::scene::PointLight2D{.shadows = true});
    scene.updateTransforms();
    devex::runtime::TilemapCache cache;
    const auto hidden = [&] {
        devex::render::RenderWorld world;
        devex::runtime::extractLights2D(scene, assets, world, cache);
        return world.occluders2D.size();
    };
    CHECK(hidden() == 10);
    devex::scene::setTile(scene.get<Tilemap>(level), {5, 5}, 2);
    CHECK(hidden() == 10);
    devex::scene::setTile(scene.get<Tilemap>(level), {1, 0}, 0);
    CHECK(hidden() == 6);
}

TEST_CASE("Tiles fill their cell, or stand on the bottom of it at the size of their sprite", "[runtime][extraction][tilemap]")
{
    devex::asset::TilesetData tileset;
    const devex::asset::TileData tile{.id = 1};
    const devex::scene::TileCell cell{.cell = {2, 1}, .value = 1};
    const devex::runtime::TileBox filled = devex::runtime::tileBox(tileset, tile, {2.0f, 1.0f}, cell, {3.0f, 5.0f});
    CHECK(filled.center == Vec2{5.0f, 1.5f});
    CHECK(filled.size == Vec2{2.0f, 1.0f});
    tileset.fit = devex::asset::TileFit::Sprite;
    const devex::runtime::TileBox standing = devex::runtime::tileBox(tileset, tile, {2.0f, 1.0f}, cell, {3.0f, 5.0f});
    CHECK(standing.center == Vec2{5.0f, 3.5f});
    CHECK(standing.size == Vec2{3.0f, 5.0f});
    // Laid on its side, it is as wide as it was high.
    const devex::runtime::TileBox lying =
        devex::runtime::tileBox(tileset, tile, {2.0f, 1.0f}, {.cell = {2, 1}, .value = devex::scene::turnedTile(1, 1)}, {3.0f, 5.0f});
    CHECK(lying.size == Vec2{5.0f, 3.0f});
    CHECK(lying.center == Vec2{5.0f, 2.5f});
    // A quarter counterclockwise takes the right of the image to the top: what shows at the left of the cell is its top.
    const devex::math::Vec4 uv{0.0f, 0.0f, 1.0f, 1.0f};
    CHECK(devex::runtime::tileCoordinates(uv, devex::scene::turnedTile(1, 1)) == devex::math::Vec4{0.0f, 1.0f, 1.0f, 0.0f});
    CHECK(devex::runtime::tileCoordinates(uv, 1 | devex::scene::tileFlipX) == devex::math::Vec4{1.0f, 0.0f, 0.0f, 1.0f});
}
