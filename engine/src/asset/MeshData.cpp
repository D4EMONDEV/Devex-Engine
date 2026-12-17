#include <devex/asset/MeshData.hpp>

#include <mikktspace.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <string_view>
#include <unordered_map>

namespace devex::asset {
namespace {

template <typename Vector>
[[nodiscard]] bool finiteVector(const Vector& vector) noexcept
{
    for (int index = 0; index < vector.length(); ++index)
    {
        if (!std::isfinite(vector[index]))
        {
            return false;
        }
    }
    return true;
}

} // namespace

math::Aabb computeBounds(const MeshData& mesh) noexcept
{
    math::Aabb bounds;
    for (const Vertex& vertex : mesh.vertices)
    {
        bounds.add(vertex.position);
    }
    return bounds;
}

bool isSkinned(const MeshData& mesh) noexcept
{
    return !mesh.skin.empty();
}

std::uint32_t packVertexColor(math::Vec4 linear) noexcept
{
    std::uint32_t packed = 0;
    for (int channel = 0; channel < 4; ++channel)
    {
        const float value = std::isfinite(linear[channel]) ? std::clamp(linear[channel], 0.0f, 1.0f) : 1.0f;
        packed |= static_cast<std::uint32_t>(value * 255.0f + 0.5f) << (8 * channel);
    }
    return packed;
}

core::Result<void> validate(const MeshData& mesh)
{
    if (mesh.vertices.empty() || mesh.indices.empty())
    {
        return core::makeError(core::ErrorCode::InvalidArgument, "the mesh has no triangles");
    }
    if (mesh.indices.size() % 3 != 0)
    {
        return core::makeError(core::ErrorCode::InvalidArgument,
                               "{} indices do not form whole triangles", mesh.indices.size());
    }
    for (const Vertex& vertex : mesh.vertices)
    {
        if (!finiteVector(vertex.position) || !finiteVector(vertex.normal) ||
            !finiteVector(vertex.uv) || !finiteVector(vertex.tangent))
        {
            return core::makeError(core::ErrorCode::InvalidArgument,
                                   "the mesh has a non-finite vertex attribute");
        }
    }
    if (!finiteVector(mesh.bounds.min) || !finiteVector(mesh.bounds.max))
    {
        return core::makeError(core::ErrorCode::InvalidArgument,
                               "the mesh has non-finite bounds");
    }
    const auto outOfRange = std::ranges::find_if(mesh.indices, [&mesh](std::uint32_t index) {
        return index >= mesh.vertices.size();
    });
    if (outOfRange != mesh.indices.end())
    {
        return core::makeError(core::ErrorCode::InvalidArgument,
                               "index {} refers past the {} vertices", *outOfRange,
                               mesh.vertices.size());
    }
    for (const Submesh& submesh : mesh.submeshes)
    {
        const std::uint64_t end =
            static_cast<std::uint64_t>(submesh.firstIndex) + submesh.indexCount;
        if (submesh.indexCount == 0 || submesh.indexCount % 3 != 0 ||
            submesh.firstIndex % 3 != 0 || end > mesh.indices.size())
        {
            return core::makeError(core::ErrorCode::InvalidArgument,
                                   "submesh [{}, {}) does not select whole triangles of the {} indices",
                                   submesh.firstIndex, end, mesh.indices.size());
        }
    }
    if (!mesh.skin.empty() && mesh.skin.size() != mesh.vertices.size())
    {
        return core::makeError(core::ErrorCode::InvalidArgument,
                               "{} skinned vertices for {} vertices", mesh.skin.size(),
                               mesh.vertices.size());
    }
    if (!mesh.extras.empty() && mesh.extras.size() != mesh.vertices.size())
    {
        return core::makeError(core::ErrorCode::InvalidArgument, "{} coloured vertices for {} vertices", mesh.extras.size(),
                               mesh.vertices.size());
    }
    if (std::ranges::any_of(mesh.extras, [](const VertexExtra& extra) { return !finiteVector(extra.uv2); }))
    {
        return core::makeError(core::ErrorCode::InvalidArgument, "the mesh has non-finite second coordinates");
    }
    if (!mesh.skin.empty() && mesh.inverseBind.empty())
    {
        return core::makeError(core::ErrorCode::InvalidArgument,
                               "the skinned mesh has no bind pose");
    }
    for (const VertexSkin& skin : mesh.skin)
    {
        if (!finiteVector(skin.weights))
        {
            return core::makeError(core::ErrorCode::InvalidArgument,
                                   "the mesh has non-finite skinning weights");
        }
        const auto missing = std::ranges::find_if(skin.joints, [&mesh](std::uint16_t joint) {
            return joint >= mesh.inverseBind.size();
        });
        if (missing != skin.joints.end())
        {
            return core::makeError(core::ErrorCode::InvalidArgument,
                                   "joint {} refers past the {} joints of the bind pose", *missing,
                                   mesh.inverseBind.size());
        }
    }
    for (const math::Mat4& matrix : mesh.inverseBind)
    {
        for (int column = 0; column < matrix.length(); ++column)
        {
            if (!finiteVector(matrix[column]))
            {
                return core::makeError(core::ErrorCode::InvalidArgument,
                                       "the mesh has a non-finite bind pose");
            }
        }
    }
    for (auto shape = mesh.blendShapes.begin(); shape != mesh.blendShapes.end(); ++shape)
    {
        if (shape->name.empty() || std::any_of(mesh.blendShapes.begin(), shape, [&](const BlendShape& other) { return other.name == shape->name; }))
        {
            return core::makeError(core::ErrorCode::InvalidArgument, "the blend shapes need names that differ: '{}'", shape->name);
        }
        if (!std::isfinite(shape->weight) || std::ranges::any_of(shape->deltas, [&mesh](const BlendShapeDelta& delta) {
                return delta.vertex >= mesh.vertices.size() || !finiteVector(delta.position) || !finiteVector(delta.normal);
            }))
        {
            return core::makeError(core::ErrorCode::InvalidArgument, "the blend shape '{}' moves a vertex the mesh does not have, or nowhere", shape->name);
        }
    }
    if (mesh.lods.size() > 4)
        return core::makeError(core::ErrorCode::InvalidArgument, "a mesh has at most four LODs");
    float previousError = 0.0f;
    std::size_t previousIndices = mesh.indices.size();
    const auto materials = submeshesOf(mesh);
    for (const MeshLod& lod : mesh.lods)
    {
        if (!std::isfinite(lod.error) || lod.error < previousError ||
            lod.indices.size() >= previousIndices || lod.vertices.size() > mesh.vertices.size() ||
            lod.skin.empty() != mesh.skin.empty() || lod.extras.empty() != mesh.extras.empty())
            return core::makeError(core::ErrorCode::InvalidArgument,
                                   "invalid mesh LOD size or error");
        MeshData level{.vertices = lod.vertices,
                       .indices = lod.indices,
                       .submeshes = lod.submeshes,
                       .skin = lod.skin,
                       .extras = lod.extras,
                       .inverseBind = mesh.inverseBind};
        if (auto valid = validate(level); !valid)
            return valid;
        const auto parts = submeshesOf(level);
        if (parts.size() != materials.size())
            return core::makeError(core::ErrorCode::InvalidArgument, "LOD material count differs");
        for (std::size_t index = 0; index < parts.size(); ++index)
            if (parts[index].material != materials[index].material ||
                parts[index].indexCount > materials[index].indexCount)
                return core::makeError(core::ErrorCode::InvalidArgument, "LOD material differs");
        previousError = lod.error;
        previousIndices = lod.indices.size();
    }
    return {};
}

std::vector<Submesh> submeshesOf(const MeshData& mesh)
{
    if (!mesh.submeshes.empty())
    {
        return mesh.submeshes;
    }
    return {Submesh{.firstIndex = 0, .indexCount = static_cast<std::uint32_t>(mesh.indices.size())}};
}

void blendVertices(const MeshData& mesh, std::span<const float> weights, std::vector<Vertex>& vertices)
{
    vertices.assign(mesh.vertices.begin(), mesh.vertices.end());
    for (std::size_t index = 0; index < std::min(mesh.blendShapes.size(), weights.size()); ++index)
    {
        const float weight = weights[index];
        if (weight == 0.0f)
        {
            continue;
        }
        for (const BlendShapeDelta& delta : mesh.blendShapes[index].deltas)
        {
            vertices[delta.vertex].position += delta.position * weight;
            vertices[delta.vertex].normal += delta.normal * weight;
        }
    }
    for (std::size_t index = 0; index < std::min(mesh.blendShapes.size(), weights.size()); ++index)
    {
        for (const BlendShapeDelta& delta : weights[index] != 0.0f ? std::span<const BlendShapeDelta>(mesh.blendShapes[index].deltas) : std::span<const BlendShapeDelta>{})
        {
            Vertex& vertex = vertices[delta.vertex];
            const float length = math::length(vertex.normal);
            vertex.normal = length > 1.0e-6f ? vertex.normal / length : mesh.vertices[delta.vertex].normal;
            const math::Vec3 along(vertex.tangent);
            const math::Vec3 straight = along - vertex.normal * math::dot(vertex.normal, along);
            if (const float size = math::length(straight); size > 1.0e-6f)
            {
                vertex.tangent = math::Vec4(straight / size, vertex.tangent.w);
            }
        }
    }
}

float blendReach(const MeshData& mesh, std::span<const float> weights) noexcept
{
    float reach = 0.0f;
    for (std::size_t index = 0; index < std::min(mesh.blendShapes.size(), weights.size()); ++index)
    {
        if (weights[index] == 0.0f)
        {
            continue;
        }
        float farthest = 0.0f;
        for (const BlendShapeDelta& delta : mesh.blendShapes[index].deltas)
        {
            farthest = std::max(farthest, math::dot(delta.position, delta.position));
        }
        reach += std::sqrt(farthest) * std::abs(weights[index]);
    }
    return reach;
}

void computeBlendNormals(MeshData& mesh, std::span<const std::size_t> shapes)
{
    if (shapes.empty())
    {
        return;
    }
    // The normals of the triangles before and after: what changes between them, whatever the file made of the normals.
    MeshData flat{.vertices = mesh.vertices, .indices = mesh.indices};
    computeNormals(flat);
    for (const std::size_t index : shapes)
    {
        BlendShape& shape = mesh.blendShapes[index];
        MeshData moved{.vertices = mesh.vertices, .indices = mesh.indices};
        for (const BlendShapeDelta& delta : shape.deltas)
        {
            moved.vertices[delta.vertex].position += delta.position;
        }
        computeNormals(moved);
        // The neighbours of what moves turn too.
        std::vector<math::Vec3> positions(mesh.vertices.size(), math::Vec3{0.0f});
        for (const BlendShapeDelta& delta : shape.deltas)
        {
            positions[delta.vertex] = delta.position;
        }
        shape.deltas.clear();
        for (std::size_t vertex = 0; vertex < mesh.vertices.size(); ++vertex)
        {
            const math::Vec3 turn = moved.vertices[vertex].normal - flat.vertices[vertex].normal;
            if (positions[vertex] != math::Vec3{0.0f} || math::dot(turn, turn) > 1.0e-8f)
            {
                shape.deltas.push_back({.vertex = static_cast<std::uint32_t>(vertex), .position = positions[vertex], .normal = turn});
            }
        }
    }
}

void computeNormals(MeshData& mesh)
{
    for (Vertex& vertex : mesh.vertices)
    {
        vertex.normal = math::Vec3{0.0f};
    }

    for (std::size_t first = 0; first + 2 < mesh.indices.size(); first += 3)
    {
        Vertex& a = mesh.vertices[mesh.indices[first]];
        Vertex& b = mesh.vertices[mesh.indices[first + 1]];
        Vertex& c = mesh.vertices[mesh.indices[first + 2]];
        // The cross product length is twice the triangle area, which weights the average.
        const math::Vec3 faceNormal = math::cross(b.position - a.position, c.position - a.position);
        a.normal += faceNormal;
        b.normal += faceNormal;
        c.normal += faceNormal;
    }

    for (Vertex& vertex : mesh.vertices)
    {
        const float length = math::length(vertex.normal);
        vertex.normal = length > 0.0f ? vertex.normal / length : math::Vec3{0.0f, 1.0f, 0.0f};
    }
}

} // namespace devex::asset

namespace devex::asset {
namespace {

// One vertex per triangle corner while MikkTSpace runs.
struct TangentJob
{
    std::vector<Vertex> corners;
};

[[nodiscard]] Vertex& corner(const SMikkTSpaceContext* context, int face, int vertex) noexcept
{
    auto* const job = static_cast<TangentJob*>(context->m_pUserData);
    return job->corners[static_cast<std::size_t>(face) * 3 + static_cast<std::size_t>(vertex)];
}

} // namespace

void computeTangents(MeshData& mesh)
{
    if (mesh.indices.size() < 3)
    {
        return;
    }

    TangentJob job;
    job.corners.reserve(mesh.indices.size());
    for (const std::uint32_t index : mesh.indices)
    {
        job.corners.push_back(mesh.vertices[index]);
    }

    SMikkTSpaceInterface callbacks{};
    callbacks.m_getNumFaces = [](const SMikkTSpaceContext* context) {
        return static_cast<int>(static_cast<TangentJob*>(context->m_pUserData)->corners.size() / 3);
    };
    callbacks.m_getNumVerticesOfFace = [](const SMikkTSpaceContext*, int) { return 3; };
    callbacks.m_getPosition = [](const SMikkTSpaceContext* context, float position[], int face, int vertex) {
        std::memcpy(position, &corner(context, face, vertex).position, 3 * sizeof(float));
    };
    callbacks.m_getNormal = [](const SMikkTSpaceContext* context, float normal[], int face, int vertex) {
        std::memcpy(normal, &corner(context, face, vertex).normal, 3 * sizeof(float));
    };
    callbacks.m_getTexCoord = [](const SMikkTSpaceContext* context, float uv[], int face, int vertex) {
        std::memcpy(uv, &corner(context, face, vertex).uv, 2 * sizeof(float));
    };
    callbacks.m_setTSpaceBasic = [](const SMikkTSpaceContext* context, const float tangent[],
                                    float sign, int face, int vertex) {
        // The texture origin is at the top-left, so the bitangent sign is the opposite of
        // MikkTSpace's, as glTF expects.
        corner(context, face, vertex).tangent = {tangent[0], tangent[1], tangent[2], -sign};
    };
    SMikkTSpaceContext context{&callbacks, &job};
    genTangSpaceDefault(&context);

    // Corners with identical attributes become one vertex again. A skinned mesh also keeps
    // corners apart when they follow different joints.
    const bool skinned = isSkinned(mesh);
    std::unordered_map<std::string, std::uint32_t> welded;
    welded.reserve(job.corners.size());
    std::vector<Vertex> vertices;
    std::vector<VertexSkin> skin;
    std::vector<VertexExtra> extras;
    // For a mesh with blend shapes: the vertex each one comes from.
    std::vector<std::uint32_t> sources;
    vertices.reserve(mesh.vertices.size());
    for (std::size_t index = 0; index < job.corners.size(); ++index)
    {
        // The index still refers to the vertex this corner came from: it is replaced below.
        const VertexSkin corner = skinned ? mesh.skin[mesh.indices[index]] : VertexSkin{};
        std::string key(reinterpret_cast<const char*>(&job.corners[index]), sizeof(Vertex));
        if (skinned)
        {
            key.append(reinterpret_cast<const char*>(&corner), sizeof(VertexSkin));
        }
        const VertexExtra extra = mesh.extras.empty() ? VertexExtra{} : mesh.extras[mesh.indices[index]];
        if (!mesh.extras.empty())
        {
            key.append(reinterpret_cast<const char*>(&extra), sizeof(VertexExtra));
        }
        // And those its blend shapes may move apart: only the corners of one vertex come together again.
        const std::uint32_t source = mesh.indices[index];
        if (!mesh.blendShapes.empty())
        {
            key.append(reinterpret_cast<const char*>(&source), sizeof(source));
        }
        const auto [found, inserted] =
            welded.try_emplace(std::move(key), static_cast<std::uint32_t>(vertices.size()));
        if (inserted)
        {
            vertices.push_back(job.corners[index]);
            if (skinned)
            {
                skin.push_back(corner);
            }
            if (!mesh.extras.empty())
            {
                extras.push_back(extra);
            }
            if (!mesh.blendShapes.empty())
            {
                sources.push_back(source);
            }
        }
        mesh.indices[index] = found->second;
    }
    if (!mesh.blendShapes.empty())
    {
        // Each vertex moves as the one it comes from.
        const std::size_t former = mesh.vertices.size();
        for (BlendShape& shape : mesh.blendShapes)
        {
            std::vector<std::int32_t> deltaOf(former, -1);
            for (std::size_t delta = 0; delta < shape.deltas.size(); ++delta)
            {
                deltaOf[shape.deltas[delta].vertex] = static_cast<std::int32_t>(delta);
            }
            std::vector<BlendShapeDelta> deltas;
            deltas.reserve(shape.deltas.size());
            for (std::size_t vertex = 0; vertex < sources.size(); ++vertex)
            {
                if (const std::int32_t delta = deltaOf[sources[vertex]]; delta >= 0)
                {
                    deltas.push_back(shape.deltas[static_cast<std::size_t>(delta)]);
                    deltas.back().vertex = static_cast<std::uint32_t>(vertex);
                }
            }
            shape.deltas = std::move(deltas);
        }
    }
    mesh.vertices = std::move(vertices);
    mesh.skin = std::move(skin);
    mesh.extras = std::move(extras);
}

} // namespace devex::asset

namespace devex::asset {
namespace {

// The layout of a .dvxmesh, little-endian: "DVXMESH" and a zero, the format, the counts of vertices, indices and
// submeshes; then each vertex as its position, normal and texture coordinates, 8 floats; the indices; each submesh as
// its first index, its count of indices and the 16 bytes of the UUID of its material.
constexpr std::string_view meshFileMagic{"DVXMESH\0", 8};
constexpr std::uint32_t meshFileFormat = 1;
constexpr std::size_t meshFileHeader = 8 + 4 * 4;
constexpr std::size_t meshFileVertex = 8 * 4;
constexpr std::size_t meshFileSubmesh = 2 * 4 + 16;

void putNumber(std::vector<std::byte>& bytes, std::uint32_t value)
{
    for (int shift = 0; shift < 32; shift += 8)
    {
        bytes.push_back(static_cast<std::byte>(value >> shift));
    }
}

void putFloat(std::vector<std::byte>& bytes, float value)
{
    putNumber(bytes, std::bit_cast<std::uint32_t>(value));
}

struct MeshFileReader
{
    std::span<const std::byte> bytes;
    std::size_t at = 0;

    [[nodiscard]] std::uint32_t number() noexcept
    {
        std::uint32_t value = 0;
        for (int shift = 0; shift < 32; shift += 8)
        {
            value |= std::to_integer<std::uint32_t>(bytes[at++]) << shift;
        }
        return value;
    }

    [[nodiscard]] float real() noexcept
    {
        return std::bit_cast<float>(number());
    }
};

} // namespace

std::vector<std::byte> encodeMeshFile(const MeshData& mesh)
{
    std::vector<std::byte> bytes;
    bytes.reserve(meshFileHeader + mesh.vertices.size() * meshFileVertex + mesh.indices.size() * 4 + mesh.submeshes.size() * meshFileSubmesh);
    for (const char character : meshFileMagic)
    {
        bytes.push_back(static_cast<std::byte>(character));
    }
    putNumber(bytes, meshFileFormat);
    putNumber(bytes, static_cast<std::uint32_t>(mesh.vertices.size()));
    putNumber(bytes, static_cast<std::uint32_t>(mesh.indices.size()));
    putNumber(bytes, static_cast<std::uint32_t>(mesh.submeshes.size()));
    for (const Vertex& vertex : mesh.vertices)
    {
        for (const float value : {vertex.position.x, vertex.position.y, vertex.position.z, vertex.normal.x, vertex.normal.y, vertex.normal.z,
                                  vertex.uv.x, vertex.uv.y})
        {
            putFloat(bytes, value);
        }
    }
    for (const std::uint32_t index : mesh.indices)
    {
        putNumber(bytes, index);
    }
    for (const Submesh& submesh : mesh.submeshes)
    {
        putNumber(bytes, submesh.firstIndex);
        putNumber(bytes, submesh.indexCount);
        for (const std::uint8_t byte : submesh.material.uuid.bytes())
        {
            bytes.push_back(static_cast<std::byte>(byte));
        }
    }
    return bytes;
}

core::Result<MeshData> decodeMeshFile(std::span<const std::byte> bytes)
{
    const auto damaged = [] { return core::makeError(core::ErrorCode::Parse, "this is not a mesh of Devex, or a damaged one"); };
    if (bytes.size() < meshFileHeader ||
        !std::ranges::equal(bytes.first(meshFileMagic.size()), meshFileMagic, [](std::byte byte, char character) { return byte == static_cast<std::byte>(character); }))
    {
        return damaged();
    }
    MeshFileReader reader{.bytes = bytes, .at = meshFileMagic.size()};
    if (const std::uint32_t format = reader.number(); format != meshFileFormat)
    {
        return core::makeError(core::ErrorCode::Unsupported, "this mesh is of format {}, which a later version of Devex wrote", format);
    }
    const std::size_t vertices = reader.number();
    const std::size_t indices = reader.number();
    const std::size_t submeshes = reader.number();
    // The size that the counts say, checked before anything is made of them.
    if (bytes.size() != meshFileHeader + vertices * meshFileVertex + indices * 4 + submeshes * meshFileSubmesh)
    {
        return damaged();
    }
    MeshData mesh;
    mesh.vertices.resize(vertices);
    for (Vertex& vertex : mesh.vertices)
    {
        vertex.position = {reader.real(), reader.real(), reader.real()};
        vertex.normal = {reader.real(), reader.real(), reader.real()};
        vertex.uv = {reader.real(), reader.real()};
    }
    mesh.indices.resize(indices);
    for (std::uint32_t& index : mesh.indices)
    {
        index = reader.number();
    }
    mesh.submeshes.resize(submeshes);
    for (Submesh& submesh : mesh.submeshes)
    {
        submesh.firstIndex = reader.number();
        submesh.indexCount = reader.number();
        std::uint64_t high = 0;
        std::uint64_t low = 0;
        for (std::size_t byte = 0; byte < 16; ++byte)
        {
            std::uint64_t& half = byte < 8 ? high : low;
            half = (half << 8) | std::to_integer<std::uint64_t>(bytes[reader.at++]);
        }
        submesh.material = AssetId{core::Uuid::fromParts(high, low)};
    }
    if (core::Result<void> valid = validate(mesh); !valid)
    {
        return std::unexpected(valid.error());
    }
    computeTangents(mesh);
    mesh.bounds = computeBounds(mesh);
    return mesh;
}

} // namespace devex::asset
