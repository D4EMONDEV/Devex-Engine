#pragma once

// What the importers of images share: the sprites they are cut into, and the texture that holds them.

#include <devex/asset/SpriteData.hpp>
#include <devex/asset/import/Importer.hpp>
#include <devex/asset/import/TextureProcessing.hpp>
#include <devex/core/Error.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace devex::asset::detail {

// The "filter" option: "linear", "nearest", or "project" for what the project says.
[[nodiscard]] core::Result<TextureFilter> textureFilter(const ImportContext& context);

// What the options of the texture give all its sprites: their scale, their pivot and their normal map. Without a border.
[[nodiscard]] SpriteData commonSprite(const ImportContext& context);

// A sprite of the texture, of which the key keeps the identifier.
[[nodiscard]] core::Result<ImportedArtifact> makeSprite(ImportContext& context, std::string_view key, std::string name, const SpriteData& sprite);

// The sprites the mode cuts the image into: "none" for none, "single" for the whole image, "grid" for "columns" by "rows" cells,
// row by row from the top-left one, without those that have no visible pixel, and "free" for the "slices" drawn in the editor.
[[nodiscard]] core::Result<std::vector<ImportedArtifact>> cutSprites(ImportContext& context, const Image& image, std::string_view mode);

// The texture of an image, as the options of the context build it. Under the clear pixels of `cut` images go the colours around them.
[[nodiscard]] core::Result<ImportedArtifact> makeTexture(ImportContext& context, AssetId id, std::string name, Image image, bool cut);

// The main texture of a file, then its sprites.
[[nodiscard]] core::Result<ImportResult> importImage(ImportContext& context, Image image, std::vector<ImportedArtifact> sprites);

} // namespace devex::asset::detail
