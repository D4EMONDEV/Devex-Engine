#include <devex/asset/Artifact.hpp>
#include <devex/asset/import/Importer.hpp>
#include <devex/asset/AnimationEvents.hpp>
#include <devex/asset/import/CurveFile.hpp>
#include <devex/asset/import/MaterialFile.hpp>
#include <devex/asset/import/ShaderFile.hpp>
#include <devex/asset/import/ShaderGraphFile.hpp>
#include <devex/asset/import/AnimationLibraryFile.hpp>
#include <devex/asset/import/SpriteFramesFile.hpp>
#include <devex/asset/import/AnimatorFile.hpp>
#include <devex/asset/import/TilesetFile.hpp>
#include <devex/asset/import/ThemeFile.hpp>
#include <devex/asset/import/TextureProcessing.hpp>
#include <devex/core/File.hpp>
#include <devex/core/Log.hpp>
#include <devex/core/Path.hpp>
#include <devex/scene/SceneSerializer.hpp>

#include <algorithm>
#include <cctype>
#include <format>
#include <utility>

#include "SpriteImport.hpp"

namespace devex::asset {

SubAssetIds::SubAssetIds(std::vector<MetaSubAsset> entries) noexcept
    : m_entries(std::move(entries))
{
}

AssetId SubAssetIds::acquire(AssetType type, std::string_view key)
{
    for (const MetaSubAsset& entry : m_entries)
    {
        if (entry.type == type && entry.key == key)
        {
            return entry.id;
        }
    }
    m_entries.push_back({type, std::string(key), AssetId::generate()});
    m_hasNewEntries = true;
    return m_entries.back().id;
}

const MetaSubAsset* SubAssetIds::find(AssetType type, std::string_view key) const noexcept
{
    const auto found = std::ranges::find_if(m_entries, [&](const MetaSubAsset& entry) { return entry.type == type && entry.key == key; });
    return found != m_entries.end() ? &*found : nullptr;
}

std::vector<AnimationEvent> ImportContext::animationEvents(std::string_view key, float duration) const
{
    const MetaSubAsset* const entry = subAssets.find(AssetType::AnimationClip, key);
    const auto option = entry != nullptr ? std::ranges::find(entry->options, std::string_view("events"), &serialization::TextProperty::key)
                                         : std::vector<serialization::TextProperty>::const_iterator{};
    if (entry == nullptr || option == entry->options.end())
    {
        return {};
    }
    core::Result<std::vector<AnimationEvent>> events = readAnimationEvents(option->value);
    if (!events)
    {
        DEVEX_LOG_WARNING("The events of the animation '{}' of {} are left out: {}", key, source.filename().string(), events.error());
        return {};
    }
    const auto outside = std::ranges::remove_if(*events, [&](const AnimationEvent& event) { return event.time > duration; });
    if (!outside.empty())
    {
        DEVEX_LOG_WARNING("{} event(s) of the animation '{}' of {} come after its end, at {} s, and are left out", outside.size(), key,
                          source.filename().string(), duration);
        events->erase(outside.begin(), outside.end());
    }
    return std::move(*events);
}

const std::vector<MetaSubAsset>& SubAssetIds::entries() const noexcept
{
    return m_entries;
}

bool SubAssetIds::hasNewEntries() const noexcept
{
    return m_hasNewEntries;
}

bool ImportContext::isCancelled() const noexcept
{
    return cancelled != nullptr && cancelled->load(std::memory_order_relaxed);
}

bool ImportContext::boolOption(std::string_view key, bool fallback) const noexcept
{
    for (const serialization::TextProperty& property : options)
    {
        if (property.key == key)
        {
            return serialization::asBool(property.value).value_or(fallback);
        }
    }
    return fallback;
}

double ImportContext::numberOption(std::string_view key, double fallback) const noexcept
{
    for (const serialization::TextProperty& property : options)
    {
        if (property.key == key)
        {
            return serialization::asNumber(property.value).value_or(fallback);
        }
    }
    return fallback;
}

math::Vec4 ImportContext::vectorOption(std::string_view key, math::Vec4 fallback) const noexcept
{
    for (const serialization::TextProperty& property : options)
    {
        if (property.key != key)
        {
            continue;
        }
        const auto* const call = std::get_if<serialization::TextCall>(&property.value);
        if (call == nullptr || !call->name.starts_with("vec"))
        {
            return fallback;
        }
        for (std::size_t index = 0; index < std::min<std::size_t>(call->arguments.size(), 4); ++index)
        {
            fallback[static_cast<int>(index)] =
                static_cast<float>(serialization::asNumber(call->arguments[index]).value_or(fallback[static_cast<int>(index)]));
        }
        return fallback;
    }
    return fallback;
}

std::string ImportContext::stringOption(std::string_view key, std::string_view fallback) const
{
    for (const serialization::TextProperty& property : options)
    {
        if (const std::string* const text = serialization::asString(property.value);
            property.key == key && text != nullptr)
        {
            return *text;
        }
    }
    return std::string(fallback);
}

core::Result<ImportResult> importTextureFile(ImportContext& context)
{
    const core::Result<std::vector<std::byte>> encoded = core::readBinaryFile(context.source);
    if (!encoded)
    {
        return std::unexpected(encoded.error());
    }
    if (isHighDynamicRange(*encoded))
    {
        const core::Result<TextureFilter> filter = detail::textureFilter(context);
        if (!filter)
        {
            return std::unexpected(filter.error());
        }
        const core::Result<FloatImage> floatImage = decodeFloatImage(*encoded);
        if (!floatImage)
        {
            return std::unexpected(floatImage.error());
        }
        core::Result<TextureData> texture =
            buildFloatTexture(*floatImage, context.boolOption("mipmaps", true), context.jobs);
        if (!texture)
        {
            return std::unexpected(texture.error());
        }
        texture->filter = *filter;
        ImportResult result;
        result.artifacts.push_back({context.mainId, AssetType::Texture, context.name,
                                    encodeTexture(*texture)});
        return result;
    }

    core::Result<Image> image = decodeImage(*encoded);
    if (!image)
    {
        return std::unexpected(image.error());
    }
    core::Result<std::vector<ImportedArtifact>> sprites =
        detail::cutSprites(context, *image, context.stringOption("sprite_mode", "none"));
    if (!sprites)
    {
        return std::unexpected(sprites.error());
    }
    return detail::importImage(context, std::move(*image), std::move(*sprites));
}

core::Result<ImportResult> importMaterialFile(ImportContext& context)
{
    const core::Result<std::string> text = core::readTextFile(context.source);
    if (!text)
    {
        return std::unexpected(text.error());
    }
    const core::Result<MaterialData> material = parseMaterialFile(*text);
    if (!material)
    {
        return std::unexpected(material.error());
    }

    ImportResult result;
    result.artifacts.push_back({context.mainId, AssetType::Material, context.name,
                                encodeMaterial(*material)});
    return result;
}

core::Result<ImportResult> importShaderFile(ImportContext& context)
{
    const core::Result<std::string> text = core::readTextFile(context.source);
    if (!text)
    {
        return std::unexpected(text.error());
    }
    // A shader that does not compile still imports, with its errors and without code: its
    // materials keep their values and draw as the default material until it is fixed.
    ShaderCompiler compiler = shaderCompiler();
    compiler.web = context.compatibility;
    compiler.openGl = translatesGlsl();
    const ShaderData shader = compileShader(*text, context.source, compiler, context.cancelled);
    if (context.isCancelled())
    {
        return core::makeError(core::ErrorCode::InvalidState, "the import was cancelled");
    }
    ImportResult result;
    result.artifacts.push_back({context.mainId, AssetType::Shader, context.name, encodeShader(shader)});
    return result;
}

core::Result<ImportResult> importShaderGraphFile(ImportContext& context)
{
    const core::Result<std::string> text = core::readTextFile(context.source);
    if (!text)
    {
        return std::unexpected(text.error());
    }
    const core::Result<ShaderGraphData> graph = parseShaderGraphFile(*text);
    if (!graph)
    {
        return std::unexpected(graph.error());
    }
    // As a shader written by hand: a graph that does not compile still imports, with its errors.
    ShaderCompiler compiler = shaderCompiler();
    compiler.web = context.compatibility;
    compiler.openGl = translatesGlsl();
    const ShaderData shader = compileShaderGraph(*graph, context.source, compiler, context.cancelled);
    if (context.isCancelled())
    {
        return core::makeError(core::ErrorCode::InvalidState, "the import was cancelled");
    }
    ImportResult result;
    result.artifacts.push_back({context.mainId, AssetType::Shader, context.name, encodeShader(shader)});
    return result;
}

core::Result<ImportResult> importThemeFile(ImportContext& context)
{
    const core::Result<std::string> text = core::readTextFile(context.source);
    if (!text)
    {
        return std::unexpected(text.error());
    }
    const core::Result<ThemeData> theme = parseThemeFile(*text);
    if (!theme)
    {
        return std::unexpected(theme.error());
    }

    ImportResult result;
    result.artifacts.push_back({context.mainId, AssetType::Theme, context.name,
                                encodeTheme(*theme)});
    return result;
}

core::Result<ImportResult> importCurveFile(ImportContext& context)
{
    const core::Result<std::string> text = core::readTextFile(context.source);
    if (!text)
    {
        return std::unexpected(text.error());
    }
    const core::Result<CurveData> curve = parseCurveFile(*text);
    if (!curve)
    {
        return std::unexpected(curve.error());
    }
    ImportResult result;
    result.artifacts.push_back({context.mainId, AssetType::Curve, context.name, encodeCurve(*curve)});
    return result;
}

core::Result<ImportResult> importTranslationFile(ImportContext& context)
{
    const core::Result<std::string> text = core::readTextFile(context.source);
    if (!text)
    {
        return std::unexpected(text.error());
    }
    const std::string delimiter = context.stringOption("delimiter", "auto");
    const char character = delimiter == "comma" ? ',' : delimiter == "semicolon" ? ';' : delimiter == "tab" ? '\t' : '\0';
    const core::Result<TranslationData> translation = parseTranslationCsv(*text, character);
    if (!translation)
    {
        return std::unexpected(translation.error());
    }
    ImportResult result;
    result.artifacts.push_back({context.mainId, AssetType::Translation, context.name, encodeTranslation(*translation)});
    return result;
}

// A mesh of the project that Bake to Mesh wrote: its tangents and bounds are made again, and its materials kept.
core::Result<ImportResult> importMeshFile(ImportContext& context)
{
    const core::Result<std::vector<std::byte>> bytes = core::readBinaryFile(context.source);
    if (!bytes)
    {
        return std::unexpected(bytes.error());
    }
    core::Result<MeshData> mesh = decodeMeshFile(*bytes);
    if (!mesh)
    {
        return std::unexpected(mesh.error());
    }
    if (context.boolOption("generate_lods", false))
    {
        generateMeshLods(*mesh);
    }
    ImportResult result;
    result.artifacts.push_back({context.mainId, AssetType::Mesh, context.name, encodeMesh(*mesh)});
    return result;
}

// The translations of one language that a PO file of gettext holds, its language said by its header or its name.
core::Result<ImportResult> importTranslationPoFile(ImportContext& context)
{
    const core::Result<std::string> text = core::readTextFile(context.source);
    if (!text)
    {
        return std::unexpected(text.error());
    }
    const core::Result<TranslationData> translation =
        parseTranslationPo(*text, languageOfPoFile(core::toUtf8(context.source.filename())));
    if (!translation)
    {
        return std::unexpected(translation.error());
    }
    ImportResult result;
    result.artifacts.push_back({context.mainId, AssetType::Translation, context.name, encodeTranslation(*translation)});
    return result;
}

core::Result<ImportResult> importSpriteFramesFile(ImportContext& context)
{
    const core::Result<std::string> text = core::readTextFile(context.source);
    if (!text)
    {
        return std::unexpected(text.error());
    }
    const core::Result<SpriteFramesData> frames = parseSpriteFramesFile(*text);
    if (!frames)
    {
        return std::unexpected(frames.error());
    }
    ImportResult result;
    result.artifacts.push_back({context.mainId, AssetType::SpriteFrames, context.name, encodeSpriteFrames(*frames)});
    return result;
}

core::Result<ImportResult> importAnimationLibraryFile(ImportContext& context)
{
    const core::Result<std::string> text = core::readTextFile(context.source);
    if (!text)
    {
        return std::unexpected(text.error());
    }
    const core::Result<AnimationLibraryData> library = parseAnimationLibraryFile(*text);
    if (!library)
    {
        return std::unexpected(library.error());
    }
    ImportResult result;
    result.artifacts.push_back({context.mainId, AssetType::AnimationLibrary, context.name, encodeAnimationLibrary(*library)});
    return result;
}

core::Result<ImportResult> importTilesetFile(ImportContext& context)
{
    const core::Result<std::string> text = core::readTextFile(context.source);
    if (!text)
    {
        return std::unexpected(text.error());
    }
    const core::Result<TilesetData> tileset = parseTilesetFile(*text);
    if (!tileset)
    {
        return std::unexpected(tileset.error());
    }
    ImportResult result;
    result.artifacts.push_back({context.mainId, AssetType::Tileset, context.name, encodeTileset(*tileset)});
    return result;
}

core::Result<ImportResult> importAnimatorFile(ImportContext& context)
{
    const core::Result<std::string> text = core::readTextFile(context.source);
    if (!text)
    {
        return std::unexpected(text.error());
    }
    const core::Result<AnimatorData> animator = parseAnimatorFile(*text);
    if (!animator)
    {
        return std::unexpected(animator.error());
    }
    ImportResult result;
    result.artifacts.push_back({context.mainId, AssetType::Animator, context.name, encodeAnimator(*animator)});
    return result;
}

core::Result<ImportResult> importReflectionProbeFile(ImportContext& context)
{
    core::Result<std::vector<std::byte>> bytes = core::readBinaryFile(context.source);
    if (!bytes)
    {
        return std::unexpected(bytes.error());
    }
    // The file is the cooked asset already: checked, then taken as it is.
    if (const core::Result<ReflectionProbeData> probe = decodeReflectionProbe(*bytes); !probe)
    {
        return std::unexpected(probe.error());
    }
    ImportResult result;
    result.artifacts.push_back({context.mainId, AssetType::ReflectionProbe, context.name, std::move(*bytes)});
    return result;
}

core::Result<ImportResult> importIrradianceVolumeFile(ImportContext& context)
{
    core::Result<std::vector<std::byte>> bytes = core::readBinaryFile(context.source);
    if (!bytes)
    {
        return std::unexpected(bytes.error());
    }
    // The file is the cooked asset already: checked, then taken as it is.
    if (const core::Result<IrradianceVolumeData> volume = decodeIrradianceVolume(*bytes); !volume)
    {
        return std::unexpected(volume.error());
    }
    ImportResult result;
    result.artifacts.push_back({context.mainId, AssetType::IrradianceVolume, context.name, std::move(*bytes)});
    return result;
}

core::Result<ImportResult> importTerrainFile(ImportContext& context)
{
    core::Result<std::vector<std::byte>> bytes = core::readBinaryFile(context.source);
    if (!bytes)
    {
        return std::unexpected(bytes.error());
    }
    // The file is the cooked asset already: checked, then taken as it is.
    if (const core::Result<TerrainMaps> terrain = decodeTerrain(*bytes); !terrain)
    {
        return std::unexpected(terrain.error());
    }
    ImportResult result;
    result.artifacts.push_back({context.mainId, AssetType::Terrain, context.name, std::move(*bytes)});
    return result;
}

core::Result<ImportResult> importNavMeshFile(ImportContext& context)
{
    core::Result<std::vector<std::byte>> bytes = core::readBinaryFile(context.source);
    if (!bytes)
    {
        return std::unexpected(bytes.error());
    }
    // The file is the cooked asset already: checked, then taken as it is.
    if (const core::Result<NavMeshData> navMesh = decodeNavMesh(*bytes); !navMesh)
    {
        return std::unexpected(navMesh.error());
    }
    ImportResult result;
    result.artifacts.push_back({context.mainId, AssetType::NavMesh, context.name, std::move(*bytes)});
    return result;
}

core::Result<ImportResult> importSceneFile(ImportContext& context)
{
    const core::Result<std::string> text = core::readTextFile(context.source);
    if (!text)
    {
        return std::unexpected(text.error());
    }
    // A scene that does not load is reported now rather than when it is opened. Its prefabs are other
    // assets, which are checked when they are imported themselves.
    if (core::Result<scene::Scene> loaded = scene::loadScene(*text, scene::PrefabLoading::KeepUnresolved); !loaded)
    {
        return std::unexpected(loaded.error());
    }

    ImportResult result;
    result.artifacts.push_back({context.mainId, AssetType::Scene, context.name, encodeScene(*text)});
    return result;
}

AssetId ImportContext::assetOption(std::string_view key) const noexcept
{
    for (const serialization::TextProperty& property : options)
    {
        if (property.key != key)
        {
            continue;
        }
        const serialization::TextCall* const call = serialization::asCall(property.value, "asset");
        const std::string* const text =
            call != nullptr && call->arguments.size() == 1 ? serialization::asString(call->arguments.front()) : nullptr;
        const std::optional<core::Uuid> uuid = text != nullptr ? core::Uuid::parse(*text) : std::nullopt;
        return uuid ? AssetId{*uuid} : AssetId{};
    }
    return {};
}

std::span<const Importer> importers()
{
    using serialization::TextValue;
    static const std::vector<Importer> all{
        Importer{
            .name = "texture",
            // 2: high dynamic range images. 3: the filter and the sprites. 4: the normal map of the
            // sprites.
            .version = 4,
            .mainType = AssetType::Texture,
            .extensions = {".png", ".jpg", ".jpeg", ".tga", ".bmp", ".hdr"},
            .defaultOptions =
                {
                    {"srgb", TextValue(true)},
                    {"normal_map", TextValue(false)},
                    {"mipmaps", TextValue(true)},
                    {"compress", TextValue(true)},
                    {"quality", TextValue(std::string("normal"))},
                    // New textures follow Rendering > Textures of the project, as Godot's inherit.
                    {"filter", TextValue(std::string("project"))},
                    {"sprite_mode", TextValue(std::string("none"))},
                },
            .run = &importTextureFile,
            .readsTextureFilter = true,
        },
        Importer{
            .name = "aseprite",
            // 2: tilesets.
            .version = 2,
            .mainType = AssetType::Texture,
            .extensions = {".aseprite", ".ase"},
            // Pixel art: its pixels are kept as they are.
            .defaultOptions =
                {
                    {"srgb", TextValue(true)},
                    {"mipmaps", TextValue(false)},
                    {"compress", TextValue(false)},
                    {"filter", TextValue(std::string("nearest"))},
                    {"sprite_mode", TextValue(std::string("frames"))},
                    {"layers", TextValue(std::string("merged"))},
                },
            .run = &importAsepriteFile,
            .readsTextureFilter = true,
        },
        Importer{
            .name = "material",
            .version = 1,
            .mainType = AssetType::Material,
            .extensions = {materialExtension},
            .run = &importMaterialFile,
        },
        Importer{
            .name = "gltf",
            // 2: tangents. 3: clip events. 4: mesh LODs. 5: vertex colours, second coordinates, details of materials.
            // 6: blend shapes.
            .version = 6,
            .mainType = AssetType::Model,
            .extensions = {".gltf", ".glb"},
            .defaultOptions =
                {
                    {"generate_lods", TextValue(true)},
                    {"compress_textures", TextValue(true)},
                    {"texture_quality", TextValue(std::string("normal"))},
                },
            .run = &importGltfFile,
            .findDependencies = &findGltfDependencies,
        },
        Importer{
            .name = "fbx",
            // 2: clip events. 3: mesh LODs. 4: vertex colours, second coordinates, details of materials. 5: blend shapes.
            .version = 5,
            .mainType = AssetType::Model,
            .extensions = {".fbx"},
            .defaultOptions =
                {
                    {"generate_lods", TextValue(true)},
                    {"scale", TextValue(1.0)},
                    {"compress_textures", TextValue(true)},
                    {"texture_quality", TextValue(std::string("normal"))},
                },
            .run = &importFbxFile,
            .findDependencies = &findFbxDependencies,
        },
        Importer{
            .name = "obj",
            // 3: vertex colours, details of materials.
            .version = 3,
            .mainType = AssetType::Model,
            .extensions = {".obj"},
            .defaultOptions =
                {
                    {"generate_lods", TextValue(true)},
                    {"scale", TextValue(1.0)},
                    {"compress_textures", TextValue(true)},
                    {"texture_quality", TextValue(std::string("normal"))},
                },
            // ufbx reads OBJ files too.
            .run = &importFbxFile,
            .findDependencies = &findFbxDependencies,
        },
        Importer{
            .name = "audio",
            .version = 1,
            .mainType = AssetType::AudioClip,
            .extensions = {".wav", ".ogg", ".mp3", ".flac"},
            // "auto" decodes short clips once and streams the long ones.
            .defaultOptions = {{"loading", TextValue(std::string("auto"))}},
            .run = &importAudioFile,
        },
        Importer{
            .name = "font",
            // 2: central European letters, the punctuation of running text and the euro sign.
            // 3: the characters of the translations.
            .version = 3,
            .mainType = AssetType::Font,
            .extensions = {".ttf", ".otf"},
            .defaultOptions =
                {
                    {"size", TextValue(48.0)},
                    {"spread", TextValue(6.0)},
                },
            .run = &importFontFile,
            .readsTranslations = true,
        },
        Importer{
            .name = "translation",
            .version = 1,
            .mainType = AssetType::Translation,
            .extensions = {translationExtension},
            .defaultOptions = {{"delimiter", TextValue(std::string("auto"))}},
            .run = &importTranslationFile,
        },
        Importer{
            .name = "mesh",
            .version = 1,
            .mainType = AssetType::Mesh,
            .extensions = {meshExtension},
            .defaultOptions = {{"generate_lods", TextValue(false)}},
            .run = &importMeshFile,
        },
        Importer{
            .name = "translation_po",
            .version = 1,
            .mainType = AssetType::Translation,
            .extensions = {translationPoExtension},
            .run = &importTranslationPoFile,
        },
        Importer{
            .name = "theme",
            .version = 1,
            .mainType = AssetType::Theme,
            .extensions = {themeExtension},
            .run = &importThemeFile,
        },
        Importer{
            .name = "curve",
            .version = 1,
            .mainType = AssetType::Curve,
            .extensions = {curveExtension},
            .run = &importCurveFile,
        },
        Importer{
            .name = "frames",
            // 2: the events of the animations.
            .version = 2,
            .mainType = AssetType::SpriteFrames,
            .extensions = {spriteFramesExtension},
            .run = &importSpriteFramesFile,
        },
        Importer{
            .name = "animations",
            .version = 1,
            .mainType = AssetType::AnimationLibrary,
            .extensions = {animationLibraryExtension},
            .run = &importAnimationLibraryFile,
        },
        Importer{
            .name = "tileset",
            // 3: the shape of the cells, the size of the tiles, stamps, prefabs.
            .version = 3,
            .mainType = AssetType::Tileset,
            .extensions = {tilesetExtension},
            .run = &importTilesetFile,
        },
        Importer{
            .name = "animator",
            .version = 1,
            .mainType = AssetType::Animator,
            .extensions = {animatorExtension},
            .run = &importAnimatorFile,
        },
        Importer{
            .name = "navmesh",
            .version = 1,
            .mainType = AssetType::NavMesh,
            .extensions = {navMeshExtension},
            .run = &importNavMeshFile,
        },
        Importer{
            .name = "reflection_probe",
            .version = 1,
            .mainType = AssetType::ReflectionProbe,
            .extensions = {reflectionProbeExtension},
            .run = &importReflectionProbeFile,
        },
        Importer{
            .name = "irradiance_volume",
            .version = 1,
            .mainType = AssetType::IrradianceVolume,
            .extensions = {irradianceVolumeExtension},
            .run = &importIrradianceVolumeFile,
        },
        Importer{
            .name = "terrain",
            .version = 1,
            .mainType = AssetType::Terrain,
            .extensions = {terrainExtension},
            .run = &importTerrainFile,
        },
        Importer{
            .name = "shader",
            // Increased whenever the generated code or the Slang modules it imports change. 2: the
            // reflection probes. 3: the atmosphere and the fog. 4: raster-depth reconstruction. 5: WGSL.
            // 6: WGSL for every kind. 7: GLSL. 8: the details of surfaces, the screen, the colours of vertices.
            // 9: the lines, the polygons and the blends of canvas items. 10: the soft shadows.
            // 11: the global illumination.
            .version = 11,
            .mainType = AssetType::Shader,
            .extensions = {shaderExtension},
            .run = &importShaderFile,
            .readsRenderingMethod = true,
        },
        Importer{
            .name = "shader_graph",
            // Increased whenever the code of the nodes or the Slang modules change. 2: the
            // reflection probes. 3: the atmosphere and the fog. 4: raster-depth reconstruction. 5: WGSL.
            // 6: WGSL for every kind. 7: GLSL. 8: the details of surfaces, the screen, the colours of vertices.
            // 9: the lines, the polygons and the blends of canvas items. 10: the soft shadows.
            // 11: the global illumination.
            .version = 11,
            .mainType = AssetType::Shader,
            .extensions = {shaderGraphExtension},
            .run = &importShaderGraphFile,
            .readsRenderingMethod = true,
        },
        Importer{
            .name = "scene",
            .version = 1,
            .mainType = AssetType::Scene,
            .extensions = {scene::sceneExtension},
            .run = &importSceneFile,
        },
    };
    return all;
}

const Importer* findImporterForExtension(std::string_view extension)
{
    std::string lowercase(extension);
    std::ranges::transform(lowercase, lowercase.begin(), [](unsigned char character) {
        return static_cast<char>(std::tolower(character));
    });
    for (const Importer& importer : importers())
    {
        if (std::ranges::find(importer.extensions, lowercase) != importer.extensions.end())
        {
            return &importer;
        }
    }
    return nullptr;
}

const Importer* findImporter(std::string_view name)
{
    for (const Importer& importer : importers())
    {
        if (importer.name == name)
        {
            return &importer;
        }
    }
    return nullptr;
}

} // namespace devex::asset
