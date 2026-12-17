#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/AssetId.hpp>
#include <devex/core/Error.hpp>
#include <devex/math/Math.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace devex::asset {

struct DEVEX_API Vertex
{
    math::Vec3 position{0.0f};
    math::Vec3 normal{0.0f, 1.0f, 0.0f};
    // Texture coordinates with the origin at the top-left corner, as in glTF.
    math::Vec2 uv{0.0f};
    // Direction of increasing u in XYZ; W is the sign of the bitangent, cross(normal, tangent) * w.
    math::Vec4 tangent{1.0f, 0.0f, 0.0f, 1.0f};
};

// How a vertex follows the joints of a skeleton: up to four of them, with weights that sum to one.
// Joints are indices into the inverse bind matrices of the mesh, and into the bones of the
// SkinnedMeshRenderer that draws it.
struct DEVEX_API VertexSkin
{
    std::array<std::uint16_t, 4> joints{};
    math::Vec4 weights{0.0f};
};

// What few meshes carry past their coordinates: a second set of them, for details laid apart from the first, and a colour
// painted on each vertex, red first in the lowest byte, in linear light.
struct DEVEX_API VertexExtra
{
    math::Vec2 uv2{0.0f};
    std::uint32_t color = 0xFFFFFFFFu;

    bool operator==(const VertexExtra&) const = default;
};

// The colour of a vertex, as VertexExtra keeps it.
[[nodiscard]] DEVEX_API std::uint32_t packVertexColor(math::Vec4 linear) noexcept;

// A range of the index buffer drawn with one material.
struct DEVEX_API Submesh
{
    std::uint32_t firstIndex = 0;
    std::uint32_t indexCount = 0;
    // Material used unless the mesh renderer overrides it; invalid selects the default material.
    AssetId material;
};

// Indexed triangle list in the engine conventions: Y-up, right-handed, counter-clockwise front
// faces.
struct DEVEX_API MeshLod
{
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<Submesh> submeshes;
    std::vector<VertexSkin> skin;
    std::vector<VertexExtra> extras;
    // Absolute object-space simplification error, used to choose a level in screen pixels.
    float error = 0.0f;
};

// How far a blend shape moves a vertex when it shows whole.
struct DEVEX_API BlendShapeDelta
{
    std::uint32_t vertex = 0;
    math::Vec3 position{0.0f};
    math::Vec3 normal{0.0f};
};

// A shape a mesh takes by a weight, the morph targets of glTF: a smile, a closed eye. Only the vertices it moves are kept.
struct DEVEX_API BlendShape
{
    std::string name;
    // What its file shows of it: 0 for none.
    float weight = 0.0f;
    // In the order of their vertices.
    std::vector<BlendShapeDelta> deltas;
};

struct DEVEX_API MeshData
{
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
    // Empty means a single submesh covering every index with the default material.
    std::vector<Submesh> submeshes;
    // Empty for a static mesh; otherwise one entry per vertex.
    std::vector<VertexSkin> skin;
    // Empty for a mesh without colours or second coordinates; otherwise one entry per vertex.
    std::vector<VertexExtra> extras;
    // One per joint of a skinned mesh: from the space of the mesh to the space of the joint at
    // bind time. A bone matrix is the world transform of the joint times this matrix.
    std::vector<math::Mat4> inverseBind;
    // The box holding every vertex, in the space of the mesh. Computed when the mesh is imported
    // or built; the renderer measures it itself when it arrives empty.
    math::Aabb bounds;
    // Coarser meshes, with compact vertices and the same materials and joint palette.
    std::vector<MeshLod> lods;
    // The shapes of its vertices, which the levels of detail do without: a mesh that shows one is drawn whole.
    std::vector<BlendShape> blendShapes;
};

// The box holding every vertex of the mesh.
[[nodiscard]] DEVEX_API math::Aabb computeBounds(const MeshData& mesh) noexcept;

// Whether the mesh carries skinning attributes, and must be drawn with its bones.
[[nodiscard]] DEVEX_API bool isSkinned(const MeshData& mesh) noexcept;

// Checks that the mesh has triangles, that every index refers to an existing vertex and that
// submeshes cover whole triangles inside the index buffer, and that its attributes, bounds,
// skinning weights and bind pose are finite.
[[nodiscard]] DEVEX_API core::Result<void> validate(const MeshData& mesh);

// The submeshes of the mesh, with the implicit one when the list is empty.
[[nodiscard]] DEVEX_API std::vector<Submesh> submeshesOf(const MeshData& mesh);

// The vertices of a mesh with its blend shapes shown by their weights, one per shape: those past the end of the list weigh
// nothing. The tangents are straightened against the normals.
DEVEX_API void blendVertices(const MeshData& mesh, std::span<const float> weights, std::vector<Vertex>& vertices);
// How far the weights may move a vertex from where the mesh has it, at most.
[[nodiscard]] DEVEX_API float blendReach(const MeshData& mesh, std::span<const float> weights) noexcept;
// Gives the shapes that move vertices without saying how their normals turn the turn the triangles take.
DEVEX_API void computeBlendNormals(MeshData& mesh, std::span<const std::size_t> shapes);

// Replaces the normals with the area-weighted average of the adjacent triangle normals.
DEVEX_API void computeNormals(MeshData& mesh);

// Computes MikkTSpace tangents, the standard that normal map bakers follow. Vertices shared by
// triangles whose tangents differ are split, so the vertex count may grow. Indices keep their
// order, and submeshes stay valid.
DEVEX_API void computeTangents(MeshData& mesh);

// Builds at most four coarser levels, preserving material boundaries, vertex attributes and skin.
// Levels that do not reduce geometry are omitted; the original mesh is left unchanged.
DEVEX_API void generateMeshLods(MeshData& mesh, std::uint32_t levels = 3);

// A mesh of the project, as Bake to Mesh writes a solid of CSG: its vertices, its triangles and the materials of its
// submeshes, in a layout of its own that the versions after this one keep reading (format 1). Its tangents and bounds
// are made again when it is imported. The skin and the levels of detail are left out.
inline constexpr std::string_view meshExtension = ".dvxmesh";
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeMeshFile(const MeshData& mesh);
[[nodiscard]] DEVEX_API core::Result<MeshData> decodeMeshFile(std::span<const std::byte> bytes);

} // namespace devex::asset
