#pragma once

#include <devex/core/Export.hpp>

#include <devex/animation/Clip.hpp>
#include <devex/audio/Clip.hpp>
#include <devex/asset/AssetId.hpp>
#include <devex/asset/AssetMemory.hpp>
#include <devex/asset/FontData.hpp>
#include <devex/asset/MaterialData.hpp>
#include <devex/asset/ShaderData.hpp>
#include <devex/asset/ModelData.hpp>
#include <devex/asset/AnimationLibraryData.hpp>
#include <devex/asset/CurveData.hpp>
#include <devex/asset/SpriteData.hpp>
#include <devex/asset/AnimatorData.hpp>
#include <devex/asset/NavMeshData.hpp>
#include <devex/asset/TerrainMaps.hpp>
#include <devex/asset/TilesetData.hpp>
#include <devex/asset/ThemeData.hpp>
#include <devex/asset/TranslationData.hpp>
#include <devex/asset/AssetSource.hpp>
#include <devex/asset/import/AssetDatabase.hpp>
#include <devex/render/Renderer.hpp>
#include <devex/render/RenderWorld.hpp>

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>

namespace devex::core {
class JobSystem;
} // namespace devex::core

namespace devex::runtime {

// A font and the atlas of distances it is drawn from. The atlas is invalid without a renderer,
// which still leaves the metrics usable to lay text out.
struct DEVEX_API LoadedFont
{
    std::shared_ptr<const asset::FontData> data;
    render::TextureHandle atlas;
};

struct DEVEX_API LoadedMesh
{
    render::MeshHandle handle;
    // Material of each submesh; invalid ones use the default material.
    std::vector<asset::AssetId> submeshMaterials;
    // What its vertices and indices take on the GPU.
    std::size_t gpuBytes = 0;
    // The blend shapes of the mesh, and the weights its file gives them.
    std::vector<std::string> blendShapes;
    std::vector<float> blendShapeWeights;
};

// Resolves asset identifiers to loaded resources. Assets are loaded from their source, the asset
// database of a project or the package of an exported game, the first time they are needed, and
// loaded again when an import changes them. Applications can also register resources they create,
// such as the built-in meshes.
//
// With a job system, meshes and textures load in the background: asking for one starts reading and
// decoding it on a worker and answers nothing until finishLoads, once a frame, hands it to the
// renderer, which copies it to the GPU within the next frames. Meanwhile meshes are not drawn and
// materials use the default textures. Everything else loads when it is asked for.
class DEVEX_API AssetManager
{
public:
    // All may be null: without a renderer nothing reaches the GPU, without a source only registered
    // resources are known, and without a job system everything loads when it is asked for. They
    // must outlive the manager.
    AssetManager(render::Renderer* renderer, asset::AssetSource* source, core::JobSystem* jobs = nullptr) noexcept;
    // Waits for the loads running on the workers.
    ~AssetManager();

    AssetManager(const AssetManager&) = delete;
    AssetManager& operator=(const AssetManager&) = delete;

    // Replaces any mesh known under the identifier. The manager does not destroy registered
    // meshes.
    void registerMesh(asset::AssetId id, render::MeshHandle mesh,
                      std::vector<asset::AssetId> submeshMaterials = {});

    // A mesh made while the game runs, with what the physics and the navigation read of it: drawn when there
    // is a renderer and it says so, its materials those of its submeshes, and destroyed with removeGeneratedMesh.
    void addGeneratedMesh(asset::AssetId id, asset::MeshData data, bool draw = true);
    void removeGeneratedMesh(asset::AssetId id);

    // Null when the mesh is neither registered nor loadable, and while it loads.
    [[nodiscard]] const LoadedMesh* mesh(asset::AssetId id);
    // The mesh as an object shows it with the weights it gives its blend shapes by name: a copy of its own, changed when
    // they change and gone a moment after it is last asked for; the mesh itself while no shape shows. `object` tells the
    // objects apart.
    [[nodiscard]] render::MeshHandle blendedMesh(std::uint64_t object, asset::AssetId id, std::span<const std::string> names,
                                                 std::span<const float> weights);
    // Invalid when the material cannot be loaded. Its textures may still be loading: it uses the
    // default ones meanwhile.
    [[nodiscard]] render::MaterialHandle material(asset::AssetId id);
    // Invalid when the texture cannot be loaded, and while it loads.
    [[nodiscard]] render::TextureHandle texture(asset::AssetId id);
    // A shader of the project, read once and shared, with its pipelines when it compiled; null when
    // it cannot be loaded. A new import replaces it, and the materials using it follow.
    [[nodiscard]] std::shared_ptr<const asset::ShaderData> shader(asset::AssetId id);
    // The shader of the project a material draws with; null for the standard surface, and for a
    // material or a shader that cannot be loaded.
    [[nodiscard]] std::shared_ptr<const asset::ShaderData> materialShader(asset::AssetId material);
    // Changes a uniform of a material while the game runs, as Godot's set_shader_parameter: every
    // object drawn with the material changes. Its file keeps its value, which resetShaderParameters
    // puts back. Fails for a material that cannot be loaded, a uniform its shader does not have, a
    // value of the wrong kind, and an instance uniform, which each object gives.
    core::Result<void> setShaderParameter(asset::AssetId material, std::string_view name, math::Vec4 value);
    // The same for a texture uniform.
    core::Result<void> setShaderTexture(asset::AssetId material, std::string_view name, asset::AssetId texture);
    // The value of a uniform of the material: the one it was given, else the default of the shader;
    // nullopt for a uniform its shader does not have and for textures.
    [[nodiscard]] std::optional<math::Vec4> shaderParameter(asset::AssetId material, std::string_view name);
    // Puts back the materials code changed as their files have them, as the editor does when the game
    // stops.
    void resetShaderParameters();
    // Makes a texture of pixels the game produced, such as the thumbnail of a save, known under the
    // identifier, in place of any texture it named. It reaches the GPU as loaded textures do.
    [[nodiscard]] core::Result<void> setTexture(asset::AssetId id, const asset::TextureData& data);

    // Hands the meshes and textures that the workers finished to the renderer. Called once a frame
    // before anything draws; a frame hands over a bounded amount of data, the rest waits for the
    // next frames.
    void finishLoads();
    // Starts loading an asset as asking for it would, without using it: a scene preloads what it
    // shows before it replaces another.
    void preload(asset::AssetId id);
    // Whether the asset is loaded and, for what the renderer draws, on the GPU. A material is ready
    // once its textures are. Assets loaded when asked for are always ready.
    [[nodiscard]] bool isReady(asset::AssetId id);
    // The meshes and textures being read and decoded, or waiting to be handed to the renderer.
    [[nodiscard]] std::size_t pendingLoads() const noexcept;
    // Blocks until every load started is handed to the renderer, for tools and tests. The copies
    // to the GPU still come with the next frames.
    void waitForLoads();
    // CPU data only; null when the model cannot be loaded.
    [[nodiscard]] const asset::ModelData* model(asset::AssetId id);
    // The vertices and triangles of a mesh on the CPU, for physics, including the built-in meshes;
    // null when the mesh cannot be loaded.
    [[nodiscard]] const asset::MeshData* meshData(asset::AssetId id);
    // The text of a scene: its source file, or its imported artifact when the source cannot be read.
    // It is kept until an import changes the scene, so that prefab instances can still be compared
    // with the previous version of their prefab once it changed on disk.
    [[nodiscard]] core::Result<std::string> sceneText(asset::AssetId id);

    // A sound, loaded (and decoded, for a clip that is) once and shared by every sound that plays it;
    // null when it cannot be loaded.
    [[nodiscard]] std::shared_ptr<const audio::Clip> audioClip(asset::AssetId id);

    // An animation, decoded once and shared by every animator that plays it; null when it cannot
    // be loaded.
    [[nodiscard]] std::shared_ptr<const animation::Clip> animationClip(asset::AssetId id);
    // The size of a texture in pixels, or nothing when it is not loaded. A nine-slice keeps its
    // corners at the size they were drawn at, which needs the size of the image.
    [[nodiscard]] math::Extent2D textureSize(asset::AssetId id) const noexcept;

    // The look an interface follows. Themes need no renderer: they are read as they are written.
    [[nodiscard]] std::shared_ptr<const asset::ThemeData> theme(asset::AssetId id);
    // A curve that eases tweens, read once and shared; null when it cannot be loaded.
    [[nodiscard]] std::shared_ptr<const asset::CurveData> curve(asset::AssetId id);
    // Where a sprite lies on its texture, read once and shared; null when it cannot be loaded. Its
    // texture loads as any other, when the sprite is drawn.
    [[nodiscard]] std::shared_ptr<const asset::SpriteData> sprite(asset::AssetId id);
    // The animations of sprites of a character, read once and shared; null when they cannot be
    // loaded.
    [[nodiscard]] std::shared_ptr<const asset::SpriteFramesData> spriteFrames(asset::AssetId id);
    // The animations an AnimationPlayer plays, read once and shared; null when they cannot be loaded.
    [[nodiscard]] std::shared_ptr<const asset::AnimationLibraryData> animationLibrary(asset::AssetId id);
    // The tiles a tilemap paints with, read once and shared; null when they cannot be loaded.
    [[nodiscard]] std::shared_ptr<const asset::TilesetData> tileset(asset::AssetId id);
    // The state machine of animators, read once and shared; null when it cannot be loaded. A new
    // import replaces it, which animators that play it notice.
    [[nodiscard]] std::shared_ptr<const asset::AnimatorData> animator(asset::AssetId id);
    // A baked navigation mesh, read once and shared; null when it cannot be loaded.
    [[nodiscard]] std::shared_ptr<const asset::NavMeshData> navMesh(asset::AssetId id);
    // The reflections a probe captured, prefiltered on the GPU the first time they are asked for;
    // invalid when they cannot be loaded. A new import replaces them.
    [[nodiscard]] render::ReflectionProbeHandle reflectionProbe(asset::AssetId id);
    // The light an irradiance volume baked, copied for the shaders the first time it is asked for;
    // invalid when it cannot be loaded. A new import replaces it.
    [[nodiscard]] render::IrradianceVolumeHandle irradianceVolume(asset::AssetId id);
    // A table of translations, read once and shared; null when it cannot be loaded.
    [[nodiscard]] std::shared_ptr<const asset::TranslationData> translation(asset::AssetId id);

    // A terrain loaded: its maps, their textures and the heights of its blocks. The editor changes
    // the maps in place, then says which samples with terrainChanged.
    struct DEVEX_API LoadedTerrain
    {
        asset::TerrainMaps maps;
        // Invalid without a renderer.
        render::TerrainTextures textures;
        // The lowest and the highest height of each block of render::terrainBlockCells cells, and
        // the most grass painted in it.
        std::vector<math::Vec2> blockHeights;
        std::vector<std::uint8_t> blockGrass;
        // Grows with every change.
        std::uint64_t version = 1;
        // Changed since it was loaded or saved: a new import of its file does not replace it then.
        bool edited = false;
    };
    // A terrain, loaded the first time it is asked for; null when it cannot be loaded. A new import
    // replaces it, unless it was edited since.
    [[nodiscard]] LoadedTerrain* terrain(asset::AssetId id);
    // Copies the samples of the region of its maps that changed to its textures, and marks it edited.
    void terrainChanged(asset::AssetId id, const asset::TerrainRegion& region);
    // Its maps were written to its file.
    void terrainSaved(asset::AssetId id);

    // What the loaded assets take, by type and for the heaviest ones. Read when asked: the
    // profiler of the editor asks a few times a second at most.
    [[nodiscard]] asset::MemoryReport memoryReport(std::size_t largest = 12) const;

    // A font with its atlas, loaded once and shared by every text drawn with it; null when it
    // cannot be loaded.
    [[nodiscard]] const LoadedFont* font(asset::AssetId id);

    // Reloads the loaded assets that an import changed and releases removed ones.
    void handleEvents(std::span<const asset::AssetEvent> events);

    [[nodiscard]] asset::AssetSource* source() const noexcept;
    // Releases every asset loaded from the current source, keeping registered meshes, then loads
    // from the new one, which may be null. Used when the editor opens another project.
    void setSource(asset::AssetSource* source);

private:
    // A mesh or a texture read and decoded on a worker, for the main thread to create.
    struct DEVEX_API FinishedLoad
    {
        asset::AssetId id;
        asset::AssetType type = asset::AssetType::Mesh;
        std::uint64_t request = 0;
        std::variant<asset::MeshData, asset::TextureData> data;
        std::optional<core::Error> error;
        std::size_t bytes = 0;
    };

    // What the workers share with the manager, which they keep alive: a manager that is gone, or
    // that changed its source, only bumps the generation.
    struct DEVEX_API LoadQueue
    {
        std::mutex mutex;
        std::condition_variable changed;
        std::uint64_t generation = 0;
        std::size_t running = 0;
        std::vector<FinishedLoad> finished;
    };

    struct DEVEX_API OwnedMesh
    {
        LoadedMesh mesh;
        // False for meshes registered by the application.
        bool owned = false;
    };

    struct DEVEX_API LoadedMaterial
    {
        render::MaterialHandle handle;
        asset::MaterialData data;
    };

    struct DEVEX_API LoadedShader
    {
        std::shared_ptr<const asset::ShaderData> data;
        // Invalid when it did not compile, or without a renderer.
        render::ShaderHandle handle;
    };

    [[nodiscard]] bool canLoad(asset::AssetId id) const;
    // Reads and decodes the mesh or texture on a worker, or right away without a job system. A new
    // request makes the result of an older one of the same asset stale.
    void startLoad(asset::AssetId id, asset::AssetType type);
    // Creates what a load read for the renderer, replacing the previous version. Returns whether it
    // was a texture, which materials refer to.
    bool apply(FinishedLoad& load);
    void finishLoads(std::size_t byteBudget);
    // Waits for the loads running on the workers and forgets every load started.
    void cancelLoads();
    [[nodiscard]] bool loadMaterial(asset::AssetId id);
    [[nodiscard]] bool loadModel(asset::AssetId id);
    [[nodiscard]] bool loadFont(asset::AssetId id);
    [[nodiscard]] bool loadShader(asset::AssetId id);
    void releaseShader(asset::AssetId id);
    [[nodiscard]] render::MaterialDesc describe(const asset::MaterialData& material);
    void releaseMesh(asset::AssetId id);
    void releaseTexture(asset::AssetId id);
    void releaseMaterial(asset::AssetId id);
    void releaseFont(asset::AssetId id);
    void releaseTerrain(asset::AssetId id);
    // Points every loaded material at the current handles of its textures.
    void refreshMaterials();

    render::Renderer* m_renderer;
    asset::AssetSource* m_source;
    core::JobSystem* m_jobs;
    std::shared_ptr<LoadQueue> m_queue = std::make_shared<LoadQueue>();
    // Loads started and not yet applied, by the request whose result is awaited.
    std::unordered_map<asset::AssetId, std::uint64_t> m_loading;
    std::uint64_t m_nextRequest = 0;
    // Finished loads that a frame did not have the budget to hand over.
    std::deque<FinishedLoad> m_finished;
    std::unordered_map<asset::AssetId, OwnedMesh> m_meshes;
    // The copies of the meshes whose blend shapes show, by the object that shows them.
    struct BlendedMesh
    {
        asset::AssetId mesh;
        render::MeshHandle handle;
        std::vector<float> weights;
        std::uint64_t lastAsked = 0;
    };
    std::unordered_map<std::uint64_t, BlendedMesh> m_blendedMeshes;
    // Counts the calls of finishLoads, one a frame.
    std::uint64_t m_frames = 0;
    std::vector<asset::Vertex> m_blendedVertices;
    std::unordered_map<asset::AssetId, render::TextureHandle> m_textures;
    // What each texture takes on the GPU, all its mip levels.
    std::unordered_map<asset::AssetId, std::size_t> m_textureBytes;
    // What each animation was read from: its curves take about as much once decoded.
    std::unordered_map<asset::AssetId, std::size_t> m_animationBytes;
    std::unordered_map<asset::AssetId, math::Extent2D> m_textureSizes;
    std::unordered_map<asset::AssetId, LoadedMaterial> m_materials;
    std::unordered_map<asset::AssetId, LoadedShader> m_shaders;
    std::unordered_map<asset::AssetId, asset::ModelData> m_models;
    std::unordered_map<asset::AssetId, asset::MeshData> m_meshData;
    std::unordered_map<asset::AssetId, std::string> m_sceneTexts;
    std::unordered_map<asset::AssetId, std::shared_ptr<const audio::Clip>> m_audioClips;
    std::unordered_map<asset::AssetId, std::shared_ptr<const animation::Clip>> m_animationClips;
    std::unordered_map<asset::AssetId, std::shared_ptr<const asset::ThemeData>> m_themes;
    std::unordered_map<asset::AssetId, std::shared_ptr<const asset::CurveData>> m_curves;
    std::unordered_map<asset::AssetId, std::shared_ptr<const asset::TranslationData>> m_translations;
    std::unordered_map<asset::AssetId, std::shared_ptr<const asset::SpriteData>> m_sprites;
    std::unordered_map<asset::AssetId, std::shared_ptr<const asset::SpriteFramesData>> m_spriteFrames;
    std::unordered_map<asset::AssetId, std::shared_ptr<const asset::AnimationLibraryData>> m_animationLibraries;
    std::unordered_map<asset::AssetId, std::shared_ptr<const asset::TilesetData>> m_tilesets;
    std::unordered_map<asset::AssetId, std::shared_ptr<const asset::AnimatorData>> m_animators;
    std::unordered_map<asset::AssetId, std::shared_ptr<const asset::NavMeshData>> m_navMeshes;
    std::unordered_map<asset::AssetId, render::ReflectionProbeHandle> m_reflectionProbes;
    std::unordered_map<asset::AssetId, render::IrradianceVolumeHandle> m_irradianceVolumes;
    std::unordered_map<asset::AssetId, LoadedTerrain> m_terrains;
    std::unordered_map<asset::AssetId, LoadedFont> m_fonts;
    // Assets whose loading failed, retried once an import changes them.
    std::unordered_set<asset::AssetId> m_failed;
    // The materials code changed while the game ran.
    std::unordered_set<asset::AssetId> m_changedMaterials;
};

} // namespace devex::runtime
