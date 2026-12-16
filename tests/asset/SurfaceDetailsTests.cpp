#include <devex/asset/Artifact.hpp>
#include <devex/asset/MaterialData.hpp>
#include <devex/asset/MeshData.hpp>
#include <devex/asset/Primitives.hpp>
#include <devex/asset/SurfaceDetails.hpp>
#include <devex/asset/import/MaterialFile.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <vector>

using namespace devex;

namespace {

// Every detail away from its default.
[[nodiscard]] asset::MaterialData changedMaterial()
{
    asset::MaterialData material;
    std::uint64_t number = 1;
    for (const asset::SurfaceProperty& property : asset::surfaceProperties())
    {
        void* const address = property.address(material.details);
        switch (property.kind)
        {
        case asset::SurfaceKind::Bool:
            *static_cast<bool*>(address) = !*static_cast<bool*>(address);
            break;
        case asset::SurfaceKind::Choice:
            *static_cast<std::uint8_t*>(address) = static_cast<std::uint8_t>(property.choices.size() - 1);
            break;
        case asset::SurfaceKind::Integer:
            *static_cast<std::int32_t*>(address) += 1;
            break;
        case asset::SurfaceKind::Number:
        case asset::SurfaceKind::Angle:
            *static_cast<float*>(address) += 0.125f;
            break;
        case asset::SurfaceKind::Vector2:
            *static_cast<math::Vec2*>(address) += math::Vec2{0.5f, 0.25f};
            break;
        case asset::SurfaceKind::Color:
            *static_cast<math::Vec3*>(address) = {0.25f, 0.5f, 0.75f};
            break;
        case asset::SurfaceKind::Data:
        case asset::SurfaceKind::Image:
        case asset::SurfaceKind::Normals:
            *static_cast<asset::AssetId*>(address) = asset::AssetId{core::Uuid::fromParts(7, number)};
            break;
        }
        ++number;
    }
    return material;
}

} // namespace

TEST_CASE("The details of a surface are written and read back, each by its name", "[asset][surface]")
{
    const asset::MaterialData material = changedMaterial();
    const std::string text = asset::writeMaterialFile(material);
    CHECK(text.contains("format=3"));
    std::set<std::string_view> keys;
    for (const asset::SurfaceProperty& property : asset::surfaceProperties())
    {
        CAPTURE(property.key);
        CHECK(keys.insert(property.key).second);
        CHECK(text.contains("\n" + std::string(property.key) + " = "));
        CHECK_FALSE(property.label.empty());
        CHECK_FALSE(property.tooltip.empty());
        CHECK(property.choices.size() == property.choiceLabels.size());
    }
    const auto read = asset::parseMaterialFile(text);
    REQUIRE(read.has_value());
    CHECK(*read == material);
    CHECK(asset::decodeMaterial(asset::encodeMaterial(material)) == material);

    // What is left at its default is not written, and a material without details stays readable by the versions before.
    const std::string plain = asset::writeMaterialFile(asset::MaterialData{});
    CHECK(plain.contains("format=2"));
    CHECK_FALSE(plain.contains("clearcoat"));
    asset::MaterialData varnished;
    varnished.details.clearcoat = 1.0f;
    const std::string one = asset::writeMaterialFile(varnished);
    CHECK(one.contains("\nclearcoat = 1"));
    CHECK_FALSE(one.contains("anisotropy"));

    CHECK_FALSE(asset::parseMaterialFile("[material format=3]\ntriplanar = \"sideways\"\n").has_value());
    CHECK(asset::parseMaterialFile("[material format=3]\ntriplanar = \"world\"\n")->details.triplanar == asset::TriplanarMode::World);
}

TEST_CASE("A surface names only the features it uses", "[asset][surface]")
{
    asset::MaterialData material;
    CHECK(asset::packSurface(material).features == 0);
    // Values nothing turns on leave the simple pipeline.
    material.details.clearcoatRoughness = 0.5f;
    material.details.heightScale = 0.2f;
    material.details.detailScale = {8.0f, 8.0f};
    material.details.refraction = 0.5f;
    material.details.proximityFade = 1.0f;
    CHECK(asset::packSurface(material).features == 0);

    material.alphaMode = asset::AlphaMode::Blend;
    CHECK(asset::packSurface(material).features == (asset::surface::refraction | asset::surface::proximityFade));
    material = {};
    material.details.uvScale = {2.0f, 2.0f};
    material.details.clearcoat = 0.5f;
    CHECK(asset::packSurface(material).features == (asset::surface::uvTransform | asset::surface::clearcoat));

    // The textures a material brings with it, its details among them.
    material.details.heightTexture = asset::AssetId{core::Uuid::fromParts(1, 2)};
    material.baseColorTexture = asset::AssetId{core::Uuid::fromParts(1, 3)};
    CHECK(asset::texturesOf(material) == std::vector<asset::AssetId>{material.baseColorTexture, material.details.heightTexture});
}

TEST_CASE("The colours and the second coordinates of a mesh follow its vertices", "[asset][mesh]")
{
    asset::MeshData mesh = asset::makeUvSphere(1.0f, 64, 48);
    for (const asset::Vertex& vertex : mesh.vertices)
    {
        mesh.extras.push_back({.uv2 = vertex.uv * 3.0f, .color = vertex.position.y > 0.0f ? 0xFF0000FFu : 0xFF00FF00u});
    }
    const auto follow = [](const std::vector<asset::Vertex>& vertices, const std::vector<asset::VertexExtra>& extras) {
        REQUIRE(extras.size() == vertices.size());
        return std::ranges::all_of(std::views::iota(std::size_t{0}, vertices.size()), [&](std::size_t index) {
            return extras[index].uv2 == vertices[index].uv * 3.0f &&
                   extras[index].color == (vertices[index].position.y > 0.0f ? 0xFF0000FFu : 0xFF00FF00u);
        });
    };
    asset::computeTangents(mesh);
    CHECK(follow(mesh.vertices, mesh.extras));
    asset::generateMeshLods(mesh);
    REQUIRE_FALSE(mesh.lods.empty());
    for (const asset::MeshLod& lod : mesh.lods)
    {
        CHECK(follow(lod.vertices, lod.extras));
    }
    const auto read = asset::decodeMesh(asset::encodeMesh(mesh));
    REQUIRE(read.has_value());
    CHECK(read->extras == mesh.extras);
    CHECK(read->lods.front().extras == mesh.lods.front().extras);

    mesh.extras.pop_back();
    CHECK_FALSE(asset::validate(mesh).has_value());
}
