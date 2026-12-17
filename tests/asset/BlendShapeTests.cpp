#include <devex/asset/AnimationData.hpp>
#include <devex/asset/Artifact.hpp>
#include <devex/asset/MeshData.hpp>
#include <devex/asset/Primitives.hpp>
#include <devex/asset/import/Importer.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <filesystem>
#include <string>
#include <vector>

using Catch::Approx;
using devex::asset::AnimationClipData;
using devex::asset::AnimationPath;
using devex::asset::AssetId;
using devex::asset::AssetType;
using devex::asset::BlendShape;
using devex::asset::ImportContext;
using devex::asset::ImportResult;
using devex::asset::MeshData;
using devex::asset::Vertex;
using devex::math::Vec2;
using devex::math::Vec3;

namespace {

const std::filesystem::path shapes = std::filesystem::path{DEVEX_TEST_DATA_DIRECTORY} / "shapes";

// A square of two triangles on the ground, whose third vertex rises.
[[nodiscard]] MeshData square()
{
    MeshData mesh;
    for (const Vec2 at : {Vec2{0.0f, 0.0f}, Vec2{1.0f, 0.0f}, Vec2{1.0f, 1.0f}, Vec2{0.0f, 1.0f}})
    {
        mesh.vertices.push_back({.position = {at.x, 0.0f, -at.y}, .normal = {0.0f, 1.0f, 0.0f}, .uv = at});
    }
    mesh.indices = {0, 1, 2, 0, 2, 3};
    mesh.blendShapes = {{.name = "up", .weight = 0.5f, .deltas = {{.vertex = 2, .position = {0.0f, 2.0f, 0.0f}}}},
                        {.name = "aside", .deltas = {{.vertex = 0, .position = {-1.0f, 0.0f, 0.0f}}, {.vertex = 2, .position = {1.0f, 0.0f, 0.0f}}}}};
    return mesh;
}

[[nodiscard]] std::size_t shapeNamed(const MeshData& mesh, std::string_view name)
{
    const auto found = std::ranges::find(mesh.blendShapes, name, &BlendShape::name);
    REQUIRE(found != mesh.blendShapes.end());
    return static_cast<std::size_t>(std::distance(mesh.blendShapes.begin(), found));
}

struct Imported
{
    MeshData mesh;
    AnimationClipData clip;
    std::string node;
    // From the space of the mesh to that of the model.
    devex::math::Mat4 world{1.0f};
};

[[nodiscard]] Imported importFace(const char* file)
{
    ImportContext context{.source = shapes / file, .mainId = AssetId::generate(), .name = "face"};
    const bool gltf = std::string_view(file).ends_with(".glb");
    const devex::core::Result<ImportResult> result = gltf ? devex::asset::importGltfFile(context) : devex::asset::importFbxFile(context);
    REQUIRE(result);
    Imported imported;
    for (const devex::asset::ImportedArtifact& artifact : result->artifacts)
    {
        if (artifact.type == AssetType::Mesh)
        {
            auto mesh = devex::asset::decodeMesh(artifact.bytes);
            REQUIRE(mesh);
            imported.mesh = std::move(*mesh);
        }
        else if (artifact.type == AssetType::AnimationClip)
        {
            auto clip = devex::asset::decodeAnimation(artifact.bytes);
            REQUIRE(clip);
            imported.clip = std::move(*clip);
        }
        else if (artifact.type == AssetType::Model)
        {
            const auto model = devex::asset::decodeModel(artifact.bytes);
            REQUIRE(model);
            const auto shown = std::ranges::find_if(model->nodes, [](const devex::asset::ModelNode& node) { return node.mesh.isValid(); });
            REQUIRE(shown != model->nodes.end());
            imported.node = shown->name;
            for (const devex::asset::ModelNode* node = &*shown; node != nullptr; node = node->parent >= 0 ? &model->nodes[static_cast<std::size_t>(node->parent)] : nullptr)
            {
                imported.world = devex::math::composeTrs({node->translation, node->rotation, node->scale}) * imported.world;
            }
        }
    }
    return imported;
}

} // namespace

TEST_CASE("Blend shapes move the vertices they name by their weights", "[asset][blendshapes]")
{
    MeshData mesh = square();
    REQUIRE(devex::asset::validate(mesh));
    std::vector<Vertex> vertices;
    const std::array<float, 2> weights{0.5f, -1.0f};
    devex::asset::blendVertices(mesh, weights, vertices);
    REQUIRE(vertices.size() == 4);
    CHECK(vertices[0].position == Vec3{1.0f, 0.0f, 0.0f});
    CHECK(vertices[1].position == mesh.vertices[1].position);
    CHECK(vertices[2].position == Vec3{0.0f, 1.0f, -1.0f});
    CHECK(devex::asset::blendReach(mesh, weights) == Approx(2.0f));
    CHECK(devex::asset::blendReach(mesh, {}) == 0.0f);
    devex::asset::blendVertices(mesh, {}, vertices);
    CHECK(vertices[2].position == mesh.vertices[2].position);

    // Their normals turn as the triangles do, and the tangents follow.
    const std::array<std::size_t, 1> up{0};
    devex::asset::computeBlendNormals(mesh, up);
    CHECK(mesh.blendShapes[0].deltas.size() == 4);
    devex::asset::blendVertices(mesh, std::array{1.0f}, vertices);
    for (const Vertex& vertex : vertices)
    {
        CHECK(devex::math::length(vertex.normal) == Approx(1.0f));
        CHECK(std::abs(devex::math::dot(vertex.normal, Vec3(vertex.tangent))) < 1.0e-4f);
    }
    CHECK(vertices[2].normal.y < 0.9f);

    mesh.blendShapes[1].name = "up";
    CHECK_FALSE(devex::asset::validate(mesh));
    mesh.blendShapes[1] = {.name = "aside", .deltas = {{.vertex = 9}}};
    CHECK_FALSE(devex::asset::validate(mesh));
}

TEST_CASE("The vertices that tangents split keep their blend shapes", "[asset][blendshapes]")
{
    // Two faces that meet along an edge, whose textures run opposite ways: its vertices come apart.
    MeshData mesh = square();
    mesh.vertices.push_back({.position = {0.0f, 0.0f, 1.0f}, .normal = {0.0f, 1.0f, 0.0f}, .uv = {0.0f, 1.0f}});
    mesh.vertices.push_back({.position = {1.0f, 0.0f, 1.0f}, .normal = {0.0f, 1.0f, 0.0f}, .uv = {1.0f, 1.0f}});
    mesh.indices.insert(mesh.indices.end(), {0, 4, 1, 1, 4, 5});
    mesh.blendShapes = {{.name = "edge", .deltas = {{.vertex = 0, .position = {0.0f, 1.0f, 0.0f}}, {.vertex = 1, .position = {0.0f, 2.0f, 0.0f}}}}};
    const std::vector<Vertex> before = mesh.vertices;
    devex::asset::computeTangents(mesh);
    REQUIRE(devex::asset::validate(mesh));
    std::vector<Vertex> vertices;
    devex::asset::blendVertices(mesh, std::array{1.0f}, vertices);
    for (std::size_t index = 0; index < vertices.size(); ++index)
    {
        const Vec3 made = mesh.vertices[index].position;
        const float expected = made == before[0].position ? 1.0f : made == before[1].position ? 2.0f : 0.0f;
        CHECK(vertices[index].position.y == expected);
    }
    CHECK(mesh.blendShapes[0].deltas.size() >= 2);

    const auto read = devex::asset::decodeMesh(devex::asset::encodeMesh(mesh));
    REQUIRE(read);
    REQUIRE(read->blendShapes.size() == 1);
    CHECK(read->blendShapes[0].name == "edge");
    CHECK(read->blendShapes[0].deltas.size() == mesh.blendShapes[0].deltas.size());
}

TEST_CASE("The morph targets of a model import with their names, their normals and their animation", "[asset][blendshapes][gltf][fbx]")
{
    for (const char* const file : {"face.glb", "face.fbx"})
    {
        INFO(file);
        const Imported face = importFace(file);
        const auto placed = [&face](Vec3 point) { return Vec3(face.world * devex::math::Vec4(point, 1.0f)); };
        REQUIRE(face.mesh.blendShapes.size() == 2);
        const std::size_t nose = shapeNamed(face.mesh, "nose");
        const std::size_t smile = shapeNamed(face.mesh, "smile");
        // As the file has it.
        CHECK(face.mesh.blendShapes[nose].weight == Approx(0.25f));
        CHECK(face.mesh.blendShapes[smile].weight == 0.0f);

        // In meters, Y up: the middle comes forward, along Z, and the upper corners rise.
        std::vector<Vertex> vertices;
        std::vector<float> weights(2, 0.0f);
        weights[nose] = 1.0f;
        devex::asset::blendVertices(face.mesh, weights, vertices);
        std::size_t moved = 0;
        for (std::size_t index = 0; index < vertices.size(); ++index)
        {
            const Vec3 by = placed(vertices[index].position) - placed(face.mesh.vertices[index].position);
            if (devex::math::length(face.mesh.vertices[index].position) < 1.0e-3f)
            {
                CHECK(by.z == Approx(0.5f).margin(1.0e-3));
                ++moved;
            }
            else
            {
                CHECK(devex::math::length(by) < 1.0e-3f);
            }
        }
        CHECK(moved >= 1);
        // The vertices beside it lean away from it.
        const auto right = std::ranges::find_if(face.mesh.vertices, [](const Vertex& vertex) { return devex::math::length(vertex.position - Vec3{1.0f, 0.0f, 0.0f}) < 1.0e-3f; });
        REQUIRE(right != face.mesh.vertices.end());
        CHECK(vertices[static_cast<std::size_t>(std::distance(face.mesh.vertices.begin(), right))].normal.x > 0.1f);

        weights = {0.0f, 0.0f};
        weights[smile] = 1.0f;
        devex::asset::blendVertices(face.mesh, weights, vertices);
        float highest = 0.0f;
        for (const Vertex& vertex : vertices)
        {
            highest = std::max(highest, placed(vertex.position).y);
        }
        CHECK(highest == Approx(1.25f).margin(1.0e-3));

        // The smile comes and goes; the nose, which stays, has no channel.
        REQUIRE(face.clip.channels.size() == 1);
        const devex::asset::AnimationChannel& channel = face.clip.channels.front();
        CHECK(channel.path == AnimationPath::Weight);
        const devex::asset::BlendShapeName named = devex::asset::splitBlendShapeJoint(face.clip.joints[channel.joint]);
        CHECK(named.node == face.node);
        CHECK(named.shape == "smile");
        CHECK(*std::ranges::max_element(channel.values) == Approx(1.0f).margin(0.01));
        CHECK(channel.values.front() == Approx(0.0f).margin(0.01));
        CHECK(channel.values.back() == Approx(0.0f).margin(0.01));
        CHECK(face.clip.duration == Approx(1.0f).margin(0.05));
    }
}
