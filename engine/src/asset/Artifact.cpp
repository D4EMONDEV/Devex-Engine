#include <devex/asset/Artifact.hpp>
#include <devex/serialization/Binary.hpp>

#include <format>
#include <utility>

namespace devex::asset {
namespace {

using serialization::BinaryReader;
using serialization::BinaryWriter;

// "DVXA" in file order.
constexpr std::uint32_t artifactMagic = 0x41585644;

struct Header
{
    std::uint32_t magic = artifactMagic;
    AssetType type = AssetType::Mesh;
    std::uint8_t reserved[3]{};
    std::uint32_t version = 0;
};
static_assert(sizeof(Header) == 12);

[[nodiscard]] BinaryWriter beginArtifact(AssetType type)
{
    BinaryWriter writer;
    writer.write(Header{.type = type, .version = artifactVersion(type)});
    return writer;
}

[[nodiscard]] core::Result<void> readHeader(BinaryReader& reader, AssetType expected)
{
    const auto header = reader.read<Header>();
    if (reader.failed() || header.magic != artifactMagic)
    {
        return core::makeError(core::ErrorCode::Parse, "not a Devex asset file");
    }
    if (header.type != expected)
    {
        return core::makeError(core::ErrorCode::Parse, "the file holds a {} instead of a {}",
                               toString(header.type), toString(expected));
    }
    if (header.version != artifactVersion(expected))
    {
        return core::makeError(core::ErrorCode::Unsupported,
                               "{} layout version {} instead of {}", toString(expected),
                               header.version, artifactVersion(expected));
    }
    return {};
}

[[nodiscard]] core::Error truncated(AssetType type)
{
    return core::Error{core::ErrorCode::Parse,
                       std::format("the {} data is truncated or corrupt", toString(type))};
}

void writeQuat(BinaryWriter& writer, const math::Quat& rotation)
{
    for (const float component : {rotation.x, rotation.y, rotation.z, rotation.w})
    {
        writer.write(component);
    }
}

[[nodiscard]] math::Quat readQuat(BinaryReader& reader) noexcept
{
    const auto x = reader.read<float>();
    const auto y = reader.read<float>();
    const auto z = reader.read<float>();
    const auto w = reader.read<float>();
    return {w, x, y, z};
}

// Calls `visit` with a detail of a surface, as the type it has. A boolean goes as a byte.
template <typename Visit>
void forDetail(const SurfaceProperty& property, SurfaceDetails& details, Visit visit)
{
    void* const address = property.address(details);
    switch (property.kind)
    {
    case SurfaceKind::Bool: {
        auto& flag = *static_cast<bool*>(address);
        std::uint8_t byte = flag ? 1 : 0;
        visit(byte);
        flag = byte != 0;
        break;
    }
    case SurfaceKind::Choice:
        visit(*static_cast<std::uint8_t*>(address));
        break;
    case SurfaceKind::Integer:
        visit(*static_cast<std::int32_t*>(address));
        break;
    case SurfaceKind::Number:
    case SurfaceKind::Angle:
        visit(*static_cast<float*>(address));
        break;
    case SurfaceKind::Vector2:
        visit(*static_cast<math::Vec2*>(address));
        break;
    case SurfaceKind::Color:
        visit(*static_cast<math::Vec3*>(address));
        break;
    case SurfaceKind::Data:
    case SurfaceKind::Image:
    case SurfaceKind::Normals:
        visit(*static_cast<AssetId*>(address));
        break;
    }
}

} // namespace

std::uint32_t artifactVersion(AssetType type) noexcept
{
    switch (type)
    {
    // 2: vertex tangents. 3: skinning weights and bind pose.
    // 4: the box that holds the mesh. 5: compact levels of detail. 6: second coordinates and colours. 7: the blend shapes.
    case AssetType::Mesh:
        return 7;
    // 2: skins and animations.
    case AssetType::Model:
        return 2;
    // 3: the filter.
    case AssetType::Texture:
        return 3;
    // 3: the shader and the values of its uniforms. 4: the details of the surface.
    case AssetType::Material:
        return 4;
    // 2: the kerning pairs. 3: the file of the font.
    case AssetType::Font:
        return 3;
    case AssetType::Scene:
    case AssetType::AudioClip:
        return 2;
    // 3: the events.
    case AssetType::AnimationClip:
        return 3;
    // 2: the events. 3: how long each frame stays.
    case AssetType::SpriteFrames:
        return 3;
    // 2: terrains. 3: the tiles that occlude. 4: custom collision outlines.
    // 5: the shape of the cells, the size of the tiles, stamps, prefabs.
    case AssetType::Tileset:
        return 5;
    // 2: the normal map.
    case AssetType::Sprite:
        return 2;
    // 2: layers.
    case AssetType::Animator:
        return 2;
    case AssetType::Theme:
    case AssetType::Curve:
    case AssetType::NavMesh:
    case AssetType::ReflectionProbe:
    case AssetType::IrradianceVolume:
    case AssetType::Terrain:
    case AssetType::Translation:
    case AssetType::AnimationLibrary:
        return 1;
    // 2: the nodes of shader graphs that diagnostics name. 3: instance uniforms.
    case AssetType::Shader:
        return 3;
    }
    return 0;
}

std::uint32_t artifactLayouts() noexcept
{
    std::uint32_t combined = 0;
    for (std::uint8_t value = static_cast<std::uint8_t>(AssetType::Mesh);
         value <= static_cast<std::uint8_t>(AssetType::AnimationLibrary); ++value)
    {
        combined = combined * 31 + artifactVersion(static_cast<AssetType>(value));
    }
    return combined;
}

core::Result<AssetType> artifactType(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    const auto header = reader.read<Header>();
    if (reader.failed() || header.magic != artifactMagic)
    {
        return core::makeError(core::ErrorCode::Parse, "not a Devex asset file");
    }
    return header.type;
}

std::vector<std::byte> encodeMesh(const MeshData& mesh)
{
    BinaryWriter writer = beginArtifact(AssetType::Mesh);
    writer.writeArray(std::span<const Vertex>(mesh.vertices));
    writer.writeArray(std::span<const std::uint32_t>(mesh.indices));
    writer.write(static_cast<std::uint32_t>(mesh.submeshes.size()));
    for (const Submesh& submesh : mesh.submeshes)
    {
        writer.write(submesh.firstIndex);
        writer.write(submesh.indexCount);
        writer.write(submesh.material);
    }
    writer.writeArray(std::span<const VertexSkin>(mesh.skin));
    writer.writeArray(std::span<const VertexExtra>(mesh.extras));
    writer.writeArray(std::span<const math::Mat4>(mesh.inverseBind));
    // An empty box is written as it is: the renderer measures the mesh when it loads it.
    writer.write(mesh.bounds.min);
    writer.write(mesh.bounds.max);
    writer.write(static_cast<std::uint32_t>(mesh.lods.size()));
    for (const MeshLod& lod : mesh.lods)
    {
        writer.write(lod.error);
        writer.writeArray(std::span<const Vertex>(lod.vertices));
        writer.writeArray(std::span<const std::uint32_t>(lod.indices));
        writer.writeArray(std::span<const VertexSkin>(lod.skin));
        writer.writeArray(std::span<const VertexExtra>(lod.extras));
        writer.writeArray(std::span<const Submesh>(lod.submeshes));
    }
    writer.write(static_cast<std::uint32_t>(mesh.blendShapes.size()));
    for (const BlendShape& shape : mesh.blendShapes)
    {
        writer.writeString(shape.name);
        writer.write(shape.weight);
        writer.writeArray(std::span<const BlendShapeDelta>(shape.deltas));
    }
    return writer.take();
}

core::Result<MeshData> decodeMesh(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::Mesh); !header)
    {
        return std::unexpected(header.error());
    }

    MeshData mesh;
    mesh.vertices = reader.readArray<Vertex>();
    mesh.indices = reader.readArray<std::uint32_t>();
    const auto submeshCount = reader.read<std::uint32_t>();
    if (submeshCount > reader.remaining() / sizeof(Submesh))
    {
        reader.fail();
    }
    for (std::uint32_t index = 0; index < submeshCount && !reader.failed(); ++index)
    {
        Submesh& submesh = mesh.submeshes.emplace_back();
        submesh.firstIndex = reader.read<std::uint32_t>();
        submesh.indexCount = reader.read<std::uint32_t>();
        submesh.material = reader.read<AssetId>();
    }
    mesh.skin = reader.readArray<VertexSkin>();
    mesh.extras = reader.readArray<VertexExtra>();
    mesh.inverseBind = reader.readArray<math::Mat4>();
    mesh.bounds.min = reader.read<math::Vec3>();
    mesh.bounds.max = reader.read<math::Vec3>();
    const auto lodCount = reader.read<std::uint32_t>();
    if (lodCount > 4)
        reader.fail();
    for (std::uint32_t index = 0; index < lodCount && !reader.failed(); ++index)
    {
        MeshLod& lod = mesh.lods.emplace_back();
        lod.error = reader.read<float>();
        lod.vertices = reader.readArray<Vertex>();
        lod.indices = reader.readArray<std::uint32_t>();
        lod.skin = reader.readArray<VertexSkin>();
        lod.extras = reader.readArray<VertexExtra>();
        lod.submeshes = reader.readArray<Submesh>();
    }
    const auto shapeCount = reader.read<std::uint32_t>();
    for (std::uint32_t index = 0; index < shapeCount && !reader.failed(); ++index)
    {
        BlendShape& shape = mesh.blendShapes.emplace_back();
        shape.name = reader.readString();
        shape.weight = reader.read<float>();
        shape.deltas = reader.readArray<BlendShapeDelta>();
    }
    if (reader.failed())
    {
        return std::unexpected(truncated(AssetType::Mesh));
    }
    if (core::Result<void> valid = validate(mesh); !valid)
    {
        return std::unexpected(valid.error());
    }
    return mesh;
}

std::vector<std::byte> encodeTexture(const TextureData& texture)
{
    BinaryWriter writer = beginArtifact(AssetType::Texture);
    writer.write(texture.format);
    writer.write(texture.filter);
    writer.write(static_cast<std::uint32_t>(texture.mips.size()));
    for (const TextureMip& mip : texture.mips)
    {
        writer.write(mip.width);
        writer.write(mip.height);
        writer.writeArray(std::span<const std::byte>(mip.bytes));
    }
    return writer.take();
}

core::Result<TextureData> decodeTexture(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::Texture); !header)
    {
        return std::unexpected(header.error());
    }

    TextureData texture;
    texture.format = reader.read<TextureFormat>();
    texture.filter = reader.read<TextureFilter>();
    const auto mipCount = reader.read<std::uint32_t>();
    // A 64-bit texture cannot have more levels.
    if (mipCount > 64)
    {
        reader.fail();
    }
    for (std::uint32_t level = 0; level < mipCount && !reader.failed(); ++level)
    {
        TextureMip& mip = texture.mips.emplace_back();
        mip.width = reader.read<std::uint32_t>();
        mip.height = reader.read<std::uint32_t>();
        mip.bytes = reader.readArray<std::byte>();
    }
    if (reader.failed() || toString(texture.format) == "unknown" || texture.filter > TextureFilter::Nearest)
    {
        return std::unexpected(truncated(AssetType::Texture));
    }
    if (core::Result<void> valid = validate(texture); !valid)
    {
        return std::unexpected(valid.error());
    }
    return texture;
}

std::vector<std::byte> encodeMaterial(const MaterialData& material)
{
    BinaryWriter writer = beginArtifact(AssetType::Material);
    writer.write(material.baseColorFactor);
    writer.write(material.baseColorTexture);
    writer.write(material.metallicFactor);
    writer.write(material.roughnessFactor);
    writer.write(material.metallicRoughnessTexture);
    writer.write(material.normalTexture);
    writer.write(material.normalScale);
    writer.write(material.occlusionTexture);
    writer.write(material.occlusionStrength);
    writer.write(material.emissiveFactor);
    writer.write(material.emissiveTexture);
    writer.write(material.alphaMode);
    writer.write(material.alphaCutoff);
    writer.write(static_cast<std::uint8_t>(material.doubleSided ? 1 : 0));
    writer.write(material.shader);
    SurfaceDetails details = material.details;
    for (const SurfaceProperty& property : surfaceProperties())
    {
        forDetail(property, details, [&writer](const auto& value) { writer.write(value); });
    }
    writer.write(static_cast<std::uint32_t>(material.parameters.size()));
    for (const MaterialParameter& parameter : material.parameters)
    {
        writer.writeString(parameter.name);
        writer.write(parameter.value);
        writer.write(parameter.components);
        writer.write(parameter.texture);
    }
    return writer.take();
}

core::Result<MaterialData> decodeMaterial(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::Material); !header)
    {
        return std::unexpected(header.error());
    }

    MaterialData material;
    material.baseColorFactor = reader.read<math::Vec4>();
    material.baseColorTexture = reader.read<AssetId>();
    material.metallicFactor = reader.read<float>();
    material.roughnessFactor = reader.read<float>();
    material.metallicRoughnessTexture = reader.read<AssetId>();
    material.normalTexture = reader.read<AssetId>();
    material.normalScale = reader.read<float>();
    material.occlusionTexture = reader.read<AssetId>();
    material.occlusionStrength = reader.read<float>();
    material.emissiveFactor = reader.read<math::Vec3>();
    material.emissiveTexture = reader.read<AssetId>();
    material.alphaMode = reader.read<AlphaMode>();
    material.alphaCutoff = reader.read<float>();
    const auto doubleSided = reader.read<std::uint8_t>();
    material.doubleSided = doubleSided != 0;
    material.shader = reader.read<AssetId>();
    bool known = true;
    for (const SurfaceProperty& property : surfaceProperties())
    {
        forDetail(property, material.details, [&](auto& value) { value = reader.read<std::remove_cvref_t<decltype(value)>>(); });
        if (property.kind == SurfaceKind::Choice)
        {
            known = known && *static_cast<const std::uint8_t*>(property.address(material.details)) < property.choices.size();
        }
    }
    const auto parameterCount = reader.read<std::uint32_t>();
    for (std::uint32_t index = 0; index < parameterCount && !reader.failed(); ++index)
    {
        MaterialParameter& parameter = material.parameters.emplace_back();
        parameter.name = reader.readString();
        parameter.value = reader.read<math::Vec4>();
        parameter.components = reader.read<std::uint8_t>();
        parameter.texture = reader.read<AssetId>();
    }

    if (reader.failed() || doubleSided > 1 || !known || toString(material.alphaMode) == "unknown")
    {
        return std::unexpected(truncated(AssetType::Material));
    }
    return material;
}

std::vector<std::byte> encodeModel(const ModelData& model)
{
    BinaryWriter writer = beginArtifact(AssetType::Model);
    writer.write(static_cast<std::uint32_t>(model.nodes.size()));
    for (const ModelNode& node : model.nodes)
    {
        writer.writeString(node.name);
        writer.write(node.parent);
        writer.write(node.translation);
        writeQuat(writer, node.rotation);
        writer.write(node.scale);
        writer.write(node.mesh);
        writer.write(node.skin);
    }
    writer.write(static_cast<std::uint32_t>(model.skins.size()));
    for (const ModelSkin& skin : model.skins)
    {
        writer.writeArray(std::span<const std::int32_t>(skin.joints));
    }
    writer.writeArray(std::span<const AssetId>(model.animations));
    return writer.take();
}

core::Result<ModelData> decodeModel(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::Model); !header)
    {
        return std::unexpected(header.error());
    }

    ModelData model;
    const auto nodeCount = reader.read<std::uint32_t>();
    // Each node takes at least its fixed-size fields.
    if (nodeCount > reader.remaining() / 64)
    {
        reader.fail();
    }
    for (std::uint32_t index = 0; index < nodeCount && !reader.failed(); ++index)
    {
        ModelNode& node = model.nodes.emplace_back();
        node.name = reader.readString();
        node.parent = reader.read<std::int32_t>();
        node.translation = reader.read<math::Vec3>();
        node.rotation = readQuat(reader);
        node.scale = reader.read<math::Vec3>();
        node.mesh = reader.read<AssetId>();
        node.skin = reader.read<std::int32_t>();
    }
    const auto skinCount = reader.read<std::uint32_t>();
    if (skinCount > reader.remaining() / sizeof(std::uint32_t))
    {
        reader.fail();
    }
    for (std::uint32_t index = 0; index < skinCount && !reader.failed(); ++index)
    {
        model.skins.emplace_back().joints = reader.readArray<std::int32_t>();
    }
    model.animations = reader.readArray<AssetId>();
    if (reader.failed())
    {
        return std::unexpected(truncated(AssetType::Model));
    }
    if (core::Result<void> valid = validate(model); !valid)
    {
        return std::unexpected(valid.error());
    }
    return model;
}

std::vector<std::byte> encodeScene(std::string_view text)
{
    BinaryWriter writer = beginArtifact(AssetType::Scene);
    writer.writeString(text);
    return writer.take();
}

std::vector<std::byte> encodeAudioClip(const AudioClipData& clip)
{
    BinaryWriter writer = beginArtifact(AssetType::AudioClip);
    writer.write(clip.encoding);
    writer.write(clip.loading);
    writer.write(clip.channels);
    writer.write(clip.sampleRate);
    writer.write(clip.frames);
    writer.writeArray(std::span<const std::uint8_t>(clip.waveform));
    // The file last, so that the description reads without it.
    writer.writeArray(std::span<const std::byte>(clip.encoded));
    return writer.take();
}

namespace {

[[nodiscard]] core::Result<AudioClipData> decodeAudioClip(std::span<const std::byte> bytes, bool withFile)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::AudioClip); !header)
    {
        return std::unexpected(header.error());
    }
    AudioClipData clip;
    clip.encoding = reader.read<AudioEncoding>();
    clip.loading = reader.read<AudioLoading>();
    clip.channels = reader.read<std::uint32_t>();
    clip.sampleRate = reader.read<std::uint32_t>();
    clip.frames = reader.read<std::uint64_t>();
    clip.waveform = reader.readArray<std::uint8_t>();
    if (withFile)
    {
        clip.encoded = reader.readArray<std::byte>();
    }
    const bool known = clip.encoding >= AudioEncoding::Wav && clip.encoding <= AudioEncoding::Vorbis &&
                       (clip.loading == AudioLoading::Decoded || clip.loading == AudioLoading::Streamed);
    if (reader.failed() || !known || clip.channels == 0 || clip.sampleRate == 0 || (withFile && clip.encoded.empty()))
    {
        return std::unexpected(truncated(AssetType::AudioClip));
    }
    return clip;
}

} // namespace

core::Result<AudioClipData> decodeAudioClip(std::span<const std::byte> bytes)
{
    return decodeAudioClip(bytes, true);
}

core::Result<AudioClipData> decodeAudioClipInfo(std::span<const std::byte> bytes)
{
    return decodeAudioClip(bytes, false);
}

std::string_view toString(AudioEncoding encoding) noexcept
{
    switch (encoding)
    {
    case AudioEncoding::Wav:
        return "WAV";
    case AudioEncoding::Flac:
        return "FLAC";
    case AudioEncoding::Mp3:
        return "MP3";
    case AudioEncoding::Vorbis:
        return "Ogg Vorbis";
    }
    return "unknown";
}

std::string_view toString(AudioLoading loading) noexcept
{
    return loading == AudioLoading::Streamed ? "streamed" : "decoded";
}

core::Result<std::string> decodeScene(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::Scene); !header)
    {
        return std::unexpected(header.error());
    }
    std::string text = reader.readString();
    if (reader.failed())
    {
        return std::unexpected(truncated(AssetType::Scene));
    }
    return text;
}

std::vector<std::byte> encodeAnimation(const AnimationClipData& clip)
{
    BinaryWriter writer = beginArtifact(AssetType::AnimationClip);
    writer.writeString(clip.name);
    writer.write(clip.duration);
    writer.write(static_cast<std::uint32_t>(clip.joints.size()));
    for (const std::string& joint : clip.joints)
    {
        writer.writeString(joint);
    }
    writer.write(static_cast<std::uint32_t>(clip.channels.size()));
    for (const AnimationChannel& channel : clip.channels)
    {
        writer.write(channel.joint);
        writer.write(static_cast<std::uint8_t>(channel.path));
        writer.write(static_cast<std::uint8_t>(channel.interpolation));
        writer.writeArray(std::span<const float>(channel.times));
        writer.writeArray(std::span<const float>(channel.values));
    }
    writer.write(static_cast<std::uint32_t>(clip.events.size()));
    for (const AnimationEvent& event : clip.events)
    {
        writer.write(event.time);
        writer.writeString(event.name);
    }
    return writer.take();
}

core::Result<AnimationClipData> decodeAnimation(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::AnimationClip); !header)
    {
        return std::unexpected(header.error());
    }

    AnimationClipData clip;
    clip.name = reader.readString();
    clip.duration = reader.read<float>();
    const auto jointCount = reader.read<std::uint32_t>();
    if (jointCount > reader.remaining() / sizeof(std::uint32_t))
    {
        reader.fail();
    }
    for (std::uint32_t index = 0; index < jointCount && !reader.failed(); ++index)
    {
        clip.joints.push_back(reader.readString());
    }
    const auto channelCount = reader.read<std::uint32_t>();
    // Each channel takes at least its fixed-size fields and two empty arrays.
    if (channelCount > reader.remaining() / 14)
    {
        reader.fail();
    }
    for (std::uint32_t index = 0; index < channelCount && !reader.failed(); ++index)
    {
        AnimationChannel& channel = clip.channels.emplace_back();
        channel.joint = reader.read<std::uint32_t>();
        channel.path = static_cast<AnimationPath>(reader.read<std::uint8_t>());
        channel.interpolation = static_cast<AnimationInterpolation>(reader.read<std::uint8_t>());
        channel.times = reader.readArray<float>();
        channel.values = reader.readArray<float>();
    }
    const auto eventCount = reader.read<std::uint32_t>();
    // Each event takes at least its time and an empty name.
    if (eventCount > reader.remaining() / 8)
    {
        reader.fail();
    }
    for (std::uint32_t index = 0; index < eventCount && !reader.failed(); ++index)
    {
        AnimationEvent& event = clip.events.emplace_back();
        event.time = reader.read<float>();
        event.name = reader.readString();
    }
    if (reader.failed())
    {
        return std::unexpected(truncated(AssetType::AnimationClip));
    }
    if (core::Result<void> valid = validate(clip); !valid)
    {
        return std::unexpected(valid.error());
    }
    return clip;
}

std::vector<std::byte> encodeFont(const FontData& font)
{
    BinaryWriter writer = beginArtifact(AssetType::Font);
    writer.writeString(font.family);
    writer.write(font.bakedSize);
    writer.write(font.spread);
    writer.write(font.ascent);
    writer.write(font.descent);
    writer.write(font.lineGap);
    writer.write(font.atlasWidth);
    writer.write(font.atlasHeight);
    writer.writeArray(std::span<const std::uint8_t>(font.atlas));
    writer.writeArray(std::span<const FontGlyph>(font.glyphs));
    writer.writeArray(std::span<const FontKerning>(font.kerning));
    writer.writeArray(std::span<const std::uint8_t>(font.source));
    return writer.take();
}

core::Result<FontData> decodeFont(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::Font); !header)
    {
        return std::unexpected(header.error());
    }

    FontData font;
    font.family = reader.readString();
    font.bakedSize = reader.read<float>();
    font.spread = reader.read<float>();
    font.ascent = reader.read<float>();
    font.descent = reader.read<float>();
    font.lineGap = reader.read<float>();
    font.atlasWidth = reader.read<std::uint32_t>();
    font.atlasHeight = reader.read<std::uint32_t>();
    font.atlas = reader.readArray<std::uint8_t>();
    font.glyphs = reader.readArray<FontGlyph>();
    font.kerning = reader.readArray<FontKerning>();
    font.source = reader.readArray<std::uint8_t>();
    if (reader.failed())
    {
        return std::unexpected(truncated(AssetType::Font));
    }
    if (core::Result<void> valid = validate(font); !valid)
    {
        return std::unexpected(valid.error());
    }
    return font;
}

std::vector<std::byte> encodeTheme(const ThemeData& theme)
{
    BinaryWriter writer = beginArtifact(AssetType::Theme);
    writer.write(static_cast<std::uint32_t>(theme.styles.size()));
    for (const ThemeStyle& style : theme.styles)
    {
        writer.writeString(style.name);
        writer.write(static_cast<std::uint32_t>(style.values.size()));
        for (const ThemeOverride& value : style.values)
        {
            writer.writeString(value.component);
            writer.writeString(value.field);
            writer.writeString(value.value);
        }
    }
    return writer.take();
}

std::vector<std::byte> encodeCurve(const CurveData& curve)
{
    BinaryWriter writer = beginArtifact(AssetType::Curve);
    writer.writeArray(std::span<const CurveKey>(curve.keys));
    return writer.take();
}

core::Result<CurveData> decodeCurve(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::Curve); !header)
    {
        return std::unexpected(header.error());
    }
    CurveData curve;
    curve.keys = reader.readArray<CurveKey>();
    if (reader.failed())
    {
        return std::unexpected(truncated(AssetType::Curve));
    }
    if (core::Result<void> valid = validate(curve); !valid)
    {
        return std::unexpected(valid.error());
    }
    return curve;
}

std::vector<std::byte> encodeSprite(const SpriteData& sprite)
{
    BinaryWriter writer = beginArtifact(AssetType::Sprite);
    writer.write(sprite.texture);
    for (const std::uint32_t value : {sprite.x, sprite.y, sprite.width, sprite.height, sprite.textureWidth, sprite.textureHeight})
    {
        writer.write(value);
    }
    writer.write(sprite.pixelsPerUnit);
    writer.write(sprite.pivot);
    writer.write(sprite.border);
    writer.write(sprite.normalTexture);
    return writer.take();
}

core::Result<SpriteData> decodeSprite(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::Sprite); !header)
    {
        return std::unexpected(header.error());
    }
    SpriteData sprite;
    sprite.texture = reader.read<AssetId>();
    for (std::uint32_t* const value : {&sprite.x, &sprite.y, &sprite.width, &sprite.height, &sprite.textureWidth, &sprite.textureHeight})
    {
        *value = reader.read<std::uint32_t>();
    }
    sprite.pixelsPerUnit = reader.read<float>();
    sprite.pivot = reader.read<math::Vec2>();
    sprite.border = reader.read<math::Vec4>();
    sprite.normalTexture = reader.read<AssetId>();
    if (reader.failed())
    {
        return std::unexpected(truncated(AssetType::Sprite));
    }
    if (core::Result<void> valid = validate(sprite); !valid)
    {
        return std::unexpected(valid.error());
    }
    return sprite;
}

std::vector<std::byte> encodeSpriteFrames(const SpriteFramesData& frames)
{
    BinaryWriter writer = beginArtifact(AssetType::SpriteFrames);
    writer.write(static_cast<std::uint32_t>(frames.animations.size()));
    for (const SpriteAnimationData& animation : frames.animations)
    {
        writer.writeString(animation.name);
        writer.write(animation.fps);
        writer.write(static_cast<std::uint8_t>(animation.loop ? 1 : 0));
        writer.writeArray(std::span<const AssetId>(animation.frames));
        writer.writeArray(std::span<const float>(animation.durations));
        writer.write(static_cast<std::uint32_t>(animation.events.size()));
        for (const SpriteAnimationEvent& event : animation.events)
        {
            writer.write(event.frame);
            writer.writeString(event.name);
        }
    }
    return writer.take();
}

core::Result<SpriteFramesData> decodeSpriteFrames(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::SpriteFrames); !header)
    {
        return std::unexpected(header.error());
    }
    SpriteFramesData frames;
    const auto count = reader.read<std::uint32_t>();
    for (std::uint32_t index = 0; index < count && !reader.failed(); ++index)
    {
        SpriteAnimationData animation;
        animation.name = reader.readString();
        animation.fps = reader.read<float>();
        animation.loop = reader.read<std::uint8_t>() != 0;
        animation.frames = reader.readArray<AssetId>();
        animation.durations = reader.readArray<float>();
        const auto eventCount = reader.read<std::uint32_t>();
        if (eventCount > reader.remaining() / 8)
        {
            reader.fail();
        }
        for (std::uint32_t event = 0; event < eventCount && !reader.failed(); ++event)
        {
            SpriteAnimationEvent& passed = animation.events.emplace_back();
            passed.frame = reader.read<std::uint32_t>();
            passed.name = reader.readString();
        }
        frames.animations.push_back(std::move(animation));
    }
    if (reader.failed())
    {
        return std::unexpected(truncated(AssetType::SpriteFrames));
    }
    if (core::Result<void> valid = validate(frames); !valid)
    {
        return std::unexpected(valid.error());
    }
    return frames;
}

std::vector<std::byte> encodeAnimationLibrary(const AnimationLibraryData& library)
{
    BinaryWriter writer = beginArtifact(AssetType::AnimationLibrary);
    writer.write(static_cast<std::uint32_t>(library.animations.size()));
    for (const LibraryAnimation& animation : library.animations)
    {
        writer.writeString(animation.name);
        writer.write(animation.length);
        writer.write(animation.loop);
        writer.write(animation.step);
        writer.write(static_cast<std::uint32_t>(animation.tracks.size()));
        for (const AnimationTrack& track : animation.tracks)
        {
            writer.write(track.kind);
            writer.writeString(track.target);
            writer.writeString(track.field);
            writer.write(track.value);
            writer.write(track.components);
            writer.write(static_cast<std::uint8_t>(track.enabled ? 1 : 0));
            writer.write(static_cast<std::uint32_t>(track.keys.size()));
            for (const AnimationKey& key : track.keys)
            {
                writer.write(key.time);
                writer.write(key.value);
                writer.writeString(key.text);
                writer.write(key.asset);
                writer.write(key.curve);
                writer.write(key.ease);
            }
        }
    }
    return writer.take();
}

core::Result<AnimationLibraryData> decodeAnimationLibrary(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::AnimationLibrary); !header)
    {
        return std::unexpected(header.error());
    }
    AnimationLibraryData library;
    const auto animationCount = reader.read<std::uint32_t>();
    for (std::uint32_t index = 0; index < animationCount && !reader.failed(); ++index)
    {
        LibraryAnimation& animation = library.animations.emplace_back();
        animation.name = reader.readString();
        animation.length = reader.read<float>();
        animation.loop = reader.read<AnimationLoop>();
        animation.step = reader.read<float>();
        const auto trackCount = reader.read<std::uint32_t>();
        for (std::uint32_t at = 0; at < trackCount && !reader.failed(); ++at)
        {
            AnimationTrack& track = animation.tracks.emplace_back();
            track.kind = reader.read<AnimationTrackKind>();
            track.target = reader.readString();
            track.field = reader.readString();
            track.value = reader.read<AnimationValueKind>();
            track.components = reader.read<std::uint32_t>();
            track.enabled = reader.read<std::uint8_t>() != 0;
            const auto keyCount = reader.read<std::uint32_t>();
            for (std::uint32_t passed = 0; passed < keyCount && !reader.failed(); ++passed)
            {
                AnimationKey& key = track.keys.emplace_back();
                key.time = reader.read<float>();
                key.value = reader.read<math::Vec4>();
                key.text = reader.readString();
                key.asset = reader.read<AssetId>();
                key.curve = reader.read<KeyCurve>();
                key.ease = reader.read<math::Ease>();
            }
        }
    }
    if (reader.failed())
    {
        return std::unexpected(truncated(AssetType::AnimationLibrary));
    }
    if (core::Result<void> valid = validate(library); !valid)
    {
        return std::unexpected(valid.error());
    }
    return library;
}

std::vector<std::byte> encodeTileset(const TilesetData& tileset)
{
    BinaryWriter writer = beginArtifact(AssetType::Tileset);
    writer.write(tileset.grid.shape);
    writer.write(tileset.grid.layout);
    writer.write(tileset.grid.axis);
    writer.write(tileset.fit);
    writer.write(static_cast<std::uint32_t>(tileset.terrainSets.size()));
    for (const TerrainSetData& set : tileset.terrainSets)
    {
        writer.write(set.mode);
        writer.write(static_cast<std::uint8_t>((set.mirrorX ? 1 : 0) | (set.mirrorY ? 2 : 0) | (set.rotate ? 4 : 0)));
        writer.write(static_cast<std::uint32_t>(set.terrains.size()));
        for (const TerrainData& terrain : set.terrains)
        {
            writer.writeString(terrain.name);
            writer.write(terrain.color);
        }
    }
    writer.write(static_cast<std::uint32_t>(tileset.tiles.size()));
    for (const TileData& tile : tileset.tiles)
    {
        writer.write(tile.id);
        writer.write(tile.sprite);
        writer.write(tile.collision);
        writer.writeArray(std::span<const AssetId>(tile.frames));
        writer.write(tile.fps);
        writer.writeString(tile.data);
        writer.write(tile.terrainSet);
        writer.write(tile.terrain);
        writer.write(tile.terrainBits);
        writer.write(tile.probability);
        writer.write(static_cast<std::uint8_t>(tile.occluder ? 1 : 0));
        writer.writeArray(std::span<const math::Vec2>(tile.collisionPoints));
        writer.write(static_cast<std::uint8_t>(tile.collisionOneWay ? 1 : 0));
        writer.write(tile.prefab);
        writer.write(tile.offset);
        writer.write(tile.ySortOrigin);
    }
    writer.write(static_cast<std::uint32_t>(tileset.stamps.size()));
    for (const TileStamp& stamp : tileset.stamps)
    {
        writer.writeString(stamp.name);
        writer.write(static_cast<std::uint32_t>(stamp.cells.size()));
        for (const auto& [cell, value] : stamp.cells)
        {
            writer.write(cell);
            writer.write(value);
        }
    }
    return writer.take();
}

core::Result<TilesetData> decodeTileset(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::Tileset); !header)
    {
        return std::unexpected(header.error());
    }
    TilesetData tileset;
    tileset.grid.shape = reader.read<TileShape>();
    tileset.grid.layout = reader.read<TileLayout>();
    tileset.grid.axis = reader.read<TileAxis>();
    tileset.fit = reader.read<TileFit>();
    const auto sets = reader.read<std::uint32_t>();
    for (std::uint32_t index = 0; index < sets && index <= maxTerrainSets && !reader.failed(); ++index)
    {
        TerrainSetData& set = tileset.terrainSets.emplace_back();
        set.mode = reader.read<TerrainMode>();
        const auto mirror = reader.read<std::uint8_t>();
        set.mirrorX = (mirror & 1) != 0;
        set.mirrorY = (mirror & 2) != 0;
        set.rotate = (mirror & 4) != 0;
        const auto terrains = reader.read<std::uint32_t>();
        for (std::uint32_t terrain = 0; terrain < terrains && terrain <= maxTerrains && !reader.failed(); ++terrain)
        {
            TerrainData& added = set.terrains.emplace_back();
            added.name = reader.readString();
            added.color = reader.read<math::Vec4>();
        }
    }
    const auto count = reader.read<std::uint32_t>();
    for (std::uint32_t index = 0; index < count && !reader.failed(); ++index)
    {
        TileData tile;
        tile.id = reader.read<std::uint32_t>();
        tile.sprite = reader.read<AssetId>();
        tile.collision = reader.read<TileCollision>();
        tile.frames = reader.readArray<AssetId>();
        tile.fps = reader.read<float>();
        tile.data = reader.readString();
        tile.terrainSet = reader.read<std::int32_t>();
        tile.terrain = reader.read<std::int32_t>();
        tile.terrainBits = reader.read<TerrainBits>();
        tile.probability = reader.read<float>();
        tile.occluder = reader.read<std::uint8_t>() != 0;
        tile.collisionPoints = reader.readArray<math::Vec2>();
        tile.collisionOneWay = reader.read<std::uint8_t>() != 0;
        tile.prefab = reader.read<AssetId>();
        tile.offset = reader.read<math::Vec2>();
        tile.ySortOrigin = reader.read<float>();
        tileset.tiles.push_back(std::move(tile));
    }
    const auto stamps = reader.read<std::uint32_t>();
    for (std::uint32_t index = 0; index < stamps && index <= maxStamps && !reader.failed(); ++index)
    {
        TileStamp& stamp = tileset.stamps.emplace_back();
        stamp.name = reader.readString();
        const auto cells = reader.read<std::uint32_t>();
        for (std::uint32_t at = 0; at < cells && at <= maxStampCells && !reader.failed(); ++at)
        {
            const auto cell = reader.read<math::IVec2>();
            stamp.cells.emplace_back(cell, reader.read<std::uint32_t>());
        }
    }
    if (reader.failed())
    {
        return std::unexpected(truncated(AssetType::Tileset));
    }
    for (const TileData& tile : tileset.tiles)
    {
        if (tile.collision > TileCollision::Polygon)
        {
            return std::unexpected(truncated(AssetType::Tileset));
        }
    }
    if (core::Result<void> valid = validate(tileset); !valid)
    {
        return std::unexpected(valid.error());
    }
    return tileset;
}

std::vector<std::byte> encodeAnimator(const AnimatorData& animator)
{
    BinaryWriter writer = beginArtifact(AssetType::Animator);
    writer.write(static_cast<std::uint32_t>(animator.parameters.size()));
    for (const AnimatorParameter& parameter : animator.parameters)
    {
        writer.writeString(parameter.name);
        writer.write(parameter.type);
        writer.write(parameter.defaultValue);
    }
    writer.write(static_cast<std::uint32_t>(animator.layers.size()));
    for (const AnimatorLayer& layer : animator.layers)
    {
        writer.writeString(layer.name);
        writer.writeString(layer.entry);
        writer.write(layer.blending);
        writer.write(layer.weight);
        writer.writeString(layer.weightParameter);
        writer.write(static_cast<std::uint32_t>(layer.mask.size()));
        for (const std::string& bone : layer.mask)
        {
            writer.writeString(bone);
        }
        writer.write(static_cast<std::uint32_t>(layer.maskExcluded.size()));
        for (const std::string& bone : layer.maskExcluded)
        {
            writer.writeString(bone);
        }
        writer.write(layer.entryPosition);
        writer.write(layer.anyStatePosition);
        writer.write(static_cast<std::uint32_t>(layer.states.size()));
        for (const AnimatorState& state : layer.states)
        {
            writer.writeString(state.name);
            writer.write(state.blend);
            writer.write(static_cast<std::uint32_t>(state.motions.size()));
            for (const AnimatorMotion& motion : state.motions)
            {
                writer.write(motion.clip);
                writer.write(motion.threshold);
                writer.write(motion.position);
            }
            writer.writeString(state.parameter);
            writer.writeString(state.parameterY);
            writer.writeString(state.spriteAnimation);
            writer.write(state.speed);
            writer.writeString(state.speedParameter);
            writer.write(state.loop);
            writer.write(state.graphPosition);
        }
        writer.write(static_cast<std::uint32_t>(layer.transitions.size()));
        for (const AnimatorTransition& transition : layer.transitions)
        {
            writer.writeString(transition.from);
            writer.writeString(transition.to);
            writer.write(transition.duration);
            writer.write(transition.exitTime);
            writer.write(static_cast<std::uint32_t>(transition.conditions.size()));
            for (const AnimatorCondition& condition : transition.conditions)
            {
                writer.writeString(condition.parameter);
                writer.write(condition.test);
                writer.write(condition.value);
            }
        }
    }
    return writer.take();
}

core::Result<AnimatorData> decodeAnimator(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::Animator); !header)
    {
        return std::unexpected(header.error());
    }
    AnimatorData animator;
    animator.layers.clear();
    const auto parameters = reader.read<std::uint32_t>();
    for (std::uint32_t index = 0; index < parameters && !reader.failed(); ++index)
    {
        AnimatorParameter& parameter = animator.parameters.emplace_back();
        parameter.name = reader.readString();
        parameter.type = reader.read<AnimatorParameterType>();
        parameter.defaultValue = reader.read<float>();
    }
    const auto layers = reader.read<std::uint32_t>();
    for (std::uint32_t layerIndex = 0; layerIndex < layers && !reader.failed(); ++layerIndex)
    {
        AnimatorLayer& layer = animator.layers.emplace_back();
        layer.name = reader.readString();
        layer.entry = reader.readString();
        layer.blending = reader.read<AnimatorLayerBlend>();
        layer.weight = reader.read<float>();
        layer.weightParameter = reader.readString();
        const auto masked = reader.read<std::uint32_t>();
        for (std::uint32_t bone = 0; bone < masked && !reader.failed(); ++bone)
        {
            layer.mask.push_back(reader.readString());
        }
        const auto excluded = reader.read<std::uint32_t>();
        for (std::uint32_t bone = 0; bone < excluded && !reader.failed(); ++bone)
        {
            layer.maskExcluded.push_back(reader.readString());
        }
        layer.entryPosition = reader.read<math::Vec2>();
        layer.anyStatePosition = reader.read<math::Vec2>();
        const auto states = reader.read<std::uint32_t>();
        for (std::uint32_t index = 0; index < states && !reader.failed(); ++index)
        {
            AnimatorState& state = layer.states.emplace_back();
            state.name = reader.readString();
            state.blend = reader.read<AnimatorBlend>();
            const auto motions = reader.read<std::uint32_t>();
            for (std::uint32_t motion = 0; motion < motions && !reader.failed(); ++motion)
            {
                AnimatorMotion& read = state.motions.emplace_back();
                read.clip = reader.read<AssetId>();
                read.threshold = reader.read<float>();
                read.position = reader.read<math::Vec2>();
            }
            state.parameter = reader.readString();
            state.parameterY = reader.readString();
            state.spriteAnimation = reader.readString();
            state.speed = reader.read<float>();
            state.speedParameter = reader.readString();
            state.loop = reader.read<bool>();
            state.graphPosition = reader.read<math::Vec2>();
        }
        const auto transitions = reader.read<std::uint32_t>();
        for (std::uint32_t index = 0; index < transitions && !reader.failed(); ++index)
        {
            AnimatorTransition& transition = layer.transitions.emplace_back();
            transition.from = reader.readString();
            transition.to = reader.readString();
            transition.duration = reader.read<float>();
            transition.exitTime = reader.read<float>();
            const auto conditions = reader.read<std::uint32_t>();
            for (std::uint32_t condition = 0; condition < conditions && !reader.failed(); ++condition)
            {
                AnimatorCondition& read = transition.conditions.emplace_back();
                read.parameter = reader.readString();
                read.test = reader.read<AnimatorTest>();
                read.value = reader.read<float>();
            }
        }
    }
    if (reader.failed())
    {
        return std::unexpected(truncated(AssetType::Animator));
    }
    for (const AnimatorLayer& layer : animator.layers)
    {
        for (const AnimatorTransition& transition : layer.transitions)
        {
            for (const AnimatorCondition& condition : transition.conditions)
            {
                if (condition.test > AnimatorTest::Triggered)
                {
                    return std::unexpected(truncated(AssetType::Animator));
                }
            }
        }
    }
    if (core::Result<void> valid = validate(animator); !valid)
    {
        return std::unexpected(valid.error());
    }
    return animator;
}

std::vector<std::byte> encodeNavMesh(const NavMeshData& navMesh)
{
    BinaryWriter writer = beginArtifact(AssetType::NavMesh);
    writer.write(navMesh.settings);
    writer.write(navMesh.origin);
    writer.write(navMesh.boundsMax);
    writer.write(navMesh.tilesX);
    writer.write(navMesh.tilesZ);
    writer.write(navMesh.triangles);
    writer.write(static_cast<std::uint32_t>(navMesh.layers.size()));
    for (const std::vector<std::byte>& layer : navMesh.layers)
    {
        writer.writeArray(std::span<const std::byte>(layer));
    }
    return writer.take();
}

core::Result<NavMeshData> decodeNavMesh(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::NavMesh); !header)
    {
        return std::unexpected(header.error());
    }
    NavMeshData navMesh;
    navMesh.settings = reader.read<NavMeshBuildSettings>();
    navMesh.origin = reader.read<math::Vec3>();
    navMesh.boundsMax = reader.read<math::Vec3>();
    navMesh.tilesX = reader.read<std::int32_t>();
    navMesh.tilesZ = reader.read<std::int32_t>();
    navMesh.triangles = reader.read<std::uint32_t>();
    const auto layers = reader.read<std::uint32_t>();
    for (std::uint32_t index = 0; index < layers && !reader.failed(); ++index)
    {
        navMesh.layers.push_back(reader.readArray<std::byte>());
    }
    if (reader.failed())
    {
        return std::unexpected(truncated(AssetType::NavMesh));
    }
    if (core::Result<void> valid = validate(navMesh); !valid)
    {
        return std::unexpected(valid.error());
    }
    return navMesh;
}

std::vector<std::byte> encodeReflectionProbe(const ReflectionProbeData& probe)
{
    BinaryWriter writer = beginArtifact(AssetType::ReflectionProbe);
    writer.write(probe.size);
    writer.write(probe.scale);
    writer.writeArray(std::span<const std::uint16_t>(probe.pixels));
    return writer.take();
}

core::Result<ReflectionProbeData> decodeReflectionProbe(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::ReflectionProbe); !header)
    {
        return std::unexpected(header.error());
    }
    ReflectionProbeData probe;
    probe.size = reader.read<std::uint32_t>();
    probe.scale = reader.read<float>();
    probe.pixels = reader.readArray<std::uint16_t>();
    if (reader.failed())
    {
        return std::unexpected(truncated(AssetType::ReflectionProbe));
    }
    if (core::Result<void> valid = validate(probe); !valid)
    {
        return std::unexpected(valid.error());
    }
    return probe;
}

std::vector<std::byte> encodeIrradianceVolume(const IrradianceVolumeData& volume)
{
    BinaryWriter writer = beginArtifact(AssetType::IrradianceVolume);
    writer.write(volume.countX);
    writer.write(volume.countY);
    writer.write(volume.countZ);
    writer.writeArray(std::span<const float>(volume.coefficients));
    return writer.take();
}

core::Result<IrradianceVolumeData> decodeIrradianceVolume(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::IrradianceVolume); !header)
    {
        return std::unexpected(header.error());
    }
    IrradianceVolumeData volume;
    volume.countX = reader.read<std::uint32_t>();
    volume.countY = reader.read<std::uint32_t>();
    volume.countZ = reader.read<std::uint32_t>();
    volume.coefficients = reader.readArray<float>();
    if (reader.failed())
    {
        return std::unexpected(truncated(AssetType::IrradianceVolume));
    }
    if (core::Result<void> valid = validate(volume); !valid)
    {
        return std::unexpected(valid.error());
    }
    return volume;
}

std::vector<std::byte> encodeTerrain(const TerrainMaps& terrain)
{
    BinaryWriter writer = beginArtifact(AssetType::Terrain);
    writer.write(terrain.resolution);
    writer.writeArray(std::span<const float>(terrain.heights));
    writer.writeArray(std::span<const std::uint8_t>(terrain.paint));
    writer.writeArray(std::span<const std::uint8_t>(terrain.holes));
    writer.writeArray(std::span<const std::uint8_t>(terrain.grass));
    return writer.take();
}

core::Result<TerrainMaps> decodeTerrain(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::Terrain); !header)
    {
        return std::unexpected(header.error());
    }
    TerrainMaps terrain;
    terrain.resolution = reader.read<std::uint32_t>();
    terrain.heights = reader.readArray<float>();
    terrain.paint = reader.readArray<std::uint8_t>();
    terrain.holes = reader.readArray<std::uint8_t>();
    terrain.grass = reader.readArray<std::uint8_t>();
    if (reader.failed())
    {
        return std::unexpected(truncated(AssetType::Terrain));
    }
    if (core::Result<void> valid = validate(terrain); !valid)
    {
        return std::unexpected(valid.error());
    }
    return terrain;
}

std::vector<std::byte> encodeTranslation(const TranslationData& translation)
{
    BinaryWriter writer = beginArtifact(AssetType::Translation);
    for (const std::vector<std::string>* const texts : {&translation.languages, &translation.keys, &translation.messages})
    {
        writer.write(static_cast<std::uint32_t>(texts->size()));
        for (const std::string& text : *texts)
        {
            writer.writeString(text);
        }
    }
    return writer.take();
}

core::Result<TranslationData> decodeTranslation(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::Translation); !header)
    {
        return std::unexpected(header.error());
    }
    TranslationData translation;
    for (std::vector<std::string>* const texts : {&translation.languages, &translation.keys, &translation.messages})
    {
        const auto count = reader.read<std::uint32_t>();
        for (std::uint32_t index = 0; index < count && !reader.failed(); ++index)
        {
            texts->push_back(reader.readString());
        }
    }
    if (reader.failed())
    {
        return std::unexpected(truncated(AssetType::Translation));
    }
    if (translation.messages.size() != translation.keys.size() * translation.languages.size())
    {
        return core::makeError(core::ErrorCode::Parse, "a table of translations has {} messages for {} keys in {} languages",
                               translation.messages.size(), translation.keys.size(), translation.languages.size());
    }
    return translation;
}

core::Result<ThemeData> decodeTheme(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::Theme); !header)
    {
        return std::unexpected(header.error());
    }

    ThemeData theme;
    const auto styles = reader.read<std::uint32_t>();
    for (std::uint32_t index = 0; index < styles && !reader.failed(); ++index)
    {
        ThemeStyle style;
        style.name = reader.readString();
        const auto values = reader.read<std::uint32_t>();
        for (std::uint32_t value = 0; value < values && !reader.failed(); ++value)
        {
            ThemeOverride written;
            written.component = reader.readString();
            written.field = reader.readString();
            written.value = reader.readString();
            style.values.push_back(std::move(written));
        }
        theme.styles.push_back(std::move(style));
    }
    if (reader.failed())
    {
        return std::unexpected(truncated(AssetType::Theme));
    }
    if (core::Result<void> valid = validate(theme); !valid)
    {
        return std::unexpected(valid.error());
    }
    return theme;
}

std::vector<std::byte> encodeShader(const ShaderData& shader)
{
    BinaryWriter writer = beginArtifact(AssetType::Shader);
    writer.write(shader.kind);
    writer.write(shader.cull);
    writer.write(shader.blend);
    writer.write(static_cast<std::uint8_t>((shader.transparent ? 1 : 0) | (shader.castsShadows ? 2 : 0) |
                                           (shader.discards ? 4 : 0)));
    writer.write(static_cast<std::uint32_t>(shader.parameters.size()));
    for (const ShaderParameter& parameter : shader.parameters)
    {
        writer.writeString(parameter.name);
        writer.write(parameter.type);
        writer.write(parameter.hint);
        writer.write(parameter.defaultValue);
        writer.write(parameter.range);
        writer.write(static_cast<std::uint8_t>(parameter.instance ? 1 : 0));
    }
    writer.writeArray(std::span<const std::uint32_t>(shader.code));
    writer.write(static_cast<std::uint32_t>(shader.diagnostics.size()));
    for (const ShaderDiagnostic& diagnostic : shader.diagnostics)
    {
        writer.write(diagnostic.line);
        writer.write(diagnostic.column);
        writer.writeString(diagnostic.message);
        writer.write(static_cast<std::uint8_t>(diagnostic.error ? 1 : 0));
        writer.write(diagnostic.node);
    }
    writer.writeString(shader.wgsl);
    writer.write(static_cast<std::uint32_t>(shader.glsl.size()));
    for (const GlslStage& stage : shader.glsl)
    {
        writer.writeString(stage.entry);
        writer.writeString(stage.es);
        writer.writeString(stage.core);
    }
    return writer.take();
}

core::Result<ShaderData> decodeShader(std::span<const std::byte> bytes)
{
    BinaryReader reader(bytes);
    if (core::Result<void> header = readHeader(reader, AssetType::Shader); !header)
    {
        return std::unexpected(header.error());
    }
    ShaderData shader;
    shader.kind = reader.read<ShaderKind>();
    shader.cull = reader.read<ShaderCull>();
    shader.blend = reader.read<ShaderBlend>();
    const auto flags = reader.read<std::uint8_t>();
    shader.transparent = (flags & 1) != 0;
    shader.castsShadows = (flags & 2) != 0;
    shader.discards = (flags & 4) != 0;
    bool valid = toString(shader.kind) != "unknown" && static_cast<std::uint8_t>(shader.cull) <= 2 &&
                 shader.blend <= ShaderBlend::Premultiplied && flags < 8;
    const auto parameterCount = reader.read<std::uint32_t>();
    for (std::uint32_t index = 0; index < parameterCount && !reader.failed(); ++index)
    {
        ShaderParameter& parameter = shader.parameters.emplace_back();
        parameter.name = reader.readString();
        parameter.type = reader.read<ShaderParameterType>();
        parameter.hint = reader.read<ShaderHint>();
        parameter.defaultValue = reader.read<math::Vec4>();
        parameter.range = reader.read<math::Vec3>();
        parameter.instance = reader.read<std::uint8_t>() != 0;
        valid = valid && toString(parameter.type) != "unknown" && parameter.hint <= ShaderHint::Depth;
    }
    shader.code = reader.readArray<std::uint32_t>();
    const auto diagnosticCount = reader.read<std::uint32_t>();
    for (std::uint32_t index = 0; index < diagnosticCount && !reader.failed(); ++index)
    {
        ShaderDiagnostic& diagnostic = shader.diagnostics.emplace_back();
        diagnostic.line = reader.read<std::uint32_t>();
        diagnostic.column = reader.read<std::uint32_t>();
        diagnostic.message = reader.readString();
        diagnostic.error = reader.read<std::uint8_t>() != 0;
        diagnostic.node = reader.read<std::uint32_t>();
    }
    // Shaders imported before the web had none, and those imported before OpenGL no GLSL.
    if (!reader.failed() && reader.remaining() > 0)
    {
        shader.wgsl = reader.readString();
    }
    if (!reader.failed() && reader.remaining() > 0)
    {
        const auto stageCount = reader.read<std::uint32_t>();
        for (std::uint32_t index = 0; index < stageCount && !reader.failed(); ++index)
        {
            GlslStage& stage = shader.glsl.emplace_back();
            stage.entry = reader.readString();
            stage.es = reader.readString();
            stage.core = reader.readString();
        }
    }
    if (reader.failed() || !valid)
    {
        return std::unexpected(truncated(AssetType::Shader));
    }
    return shader;
}

} // namespace devex::asset
