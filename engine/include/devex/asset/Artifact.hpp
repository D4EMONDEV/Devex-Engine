#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/AnimationData.hpp>
#include <devex/asset/AnimationLibraryData.hpp>
#include <devex/asset/AssetType.hpp>
#include <devex/asset/AudioClipData.hpp>
#include <devex/asset/CurveData.hpp>
#include <devex/asset/FontData.hpp>
#include <devex/asset/ThemeData.hpp>
#include <devex/asset/MaterialData.hpp>
#include <devex/asset/MeshData.hpp>
#include <devex/asset/ModelData.hpp>
#include <devex/asset/SpriteData.hpp>
#include <devex/asset/TextureData.hpp>
#include <devex/asset/AnimatorData.hpp>
#include <devex/asset/IrradianceVolumeData.hpp>
#include <devex/asset/TerrainMaps.hpp>
#include <devex/asset/NavMeshData.hpp>
#include <devex/asset/ReflectionProbeData.hpp>
#include <devex/asset/ShaderData.hpp>
#include <devex/asset/TilesetData.hpp>
#include <devex/asset/TranslationData.hpp>
#include <devex/core/Error.hpp>

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Cooked asset files: what an import produces, and what a game loads without parsing. Each file
// starts with a header naming the asset type and the version of its layout, followed by the data
// in the little-endian layout of serialization::BinaryWriter.
namespace devex::asset {

inline constexpr std::string_view artifactExtension = ".dvxasset";

// Bumped whenever the layout of a type changes: older files are then imported again.
[[nodiscard]] DEVEX_API std::uint32_t artifactVersion(AssetType type) noexcept;

// The versions of every layout together. The import cache stores it, so that assets cooked by an
// engine with older layouts are imported again instead of failing to load.
[[nodiscard]] DEVEX_API std::uint32_t artifactLayouts() noexcept;

// Reads the header only.
[[nodiscard]] DEVEX_API core::Result<AssetType> artifactType(std::span<const std::byte> bytes);

[[nodiscard]] DEVEX_API std::vector<std::byte> encodeMesh(const MeshData& mesh);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeTexture(const TextureData& texture);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeMaterial(const MaterialData& material);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeModel(const ModelData& model);
// Scenes keep the text of their .dvxscene file, validated by the import.
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeScene(std::string_view text);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeAudioClip(const AudioClipData& clip);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeAnimation(const AnimationClipData& clip);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeFont(const FontData& font);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeTheme(const ThemeData& theme);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeCurve(const CurveData& curve);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeSprite(const SpriteData& sprite);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeSpriteFrames(const SpriteFramesData& frames);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeTileset(const TilesetData& tileset);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeAnimator(const AnimatorData& animator);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeAnimationLibrary(const AnimationLibraryData& library);
// Also the contents of a .dvxnavmesh file.
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeNavMesh(const NavMeshData& navMesh);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeReflectionProbe(const ReflectionProbeData& probe);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeIrradianceVolume(const IrradianceVolumeData& volume);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeTerrain(const TerrainMaps& terrain);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeTranslation(const TranslationData& translation);
[[nodiscard]] DEVEX_API std::vector<std::byte> encodeShader(const ShaderData& shader);

// Decoding validates the header, the version and the data itself.
[[nodiscard]] DEVEX_API core::Result<MeshData> decodeMesh(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<TextureData> decodeTexture(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<MaterialData> decodeMaterial(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<ModelData> decodeModel(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<std::string> decodeScene(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<AudioClipData> decodeAudioClip(std::span<const std::byte> bytes);
// The description of a clip, without the bytes of its file, as the editor shows it.
[[nodiscard]] DEVEX_API core::Result<AudioClipData> decodeAudioClipInfo(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<AnimationClipData> decodeAnimation(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<FontData> decodeFont(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<ThemeData> decodeTheme(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<CurveData> decodeCurve(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<SpriteData> decodeSprite(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<SpriteFramesData> decodeSpriteFrames(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<TilesetData> decodeTileset(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<AnimatorData> decodeAnimator(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<AnimationLibraryData> decodeAnimationLibrary(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<NavMeshData> decodeNavMesh(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<ReflectionProbeData> decodeReflectionProbe(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<IrradianceVolumeData> decodeIrradianceVolume(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<TerrainMaps> decodeTerrain(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<TranslationData> decodeTranslation(std::span<const std::byte> bytes);
[[nodiscard]] DEVEX_API core::Result<ShaderData> decodeShader(std::span<const std::byte> bytes);

} // namespace devex::asset
