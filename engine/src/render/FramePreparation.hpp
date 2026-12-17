#pragma once

// What a renderer prepares on the CPU before it draws a frame, whatever its API: the data the shaders read, packed as
// GpuTypes.hpp lays it out. Each backend then writes it to its buffers and records its own passes.
#include "GpuTypes.hpp"

#include <devex/asset/ShaderData.hpp>
#include <devex/core/Export.hpp>
#include <devex/math/Math.hpp>
#include <devex/render/Culling.hpp>
#include <devex/render/RenderWorld.hpp>
#include <devex/render/Renderer.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace devex::render {

// The 2D lights of the world that light what the camera sees of the plane of the sprites, at most maxLights2D, and the
// distances of the shadows of the first maxShadowedLights2D that cast some, which a light finds at its shadowOffset.
DEVEX_API void gatherLights2D(const RenderWorld& world, math::Vec2 cameraPosition, const math::Mat4& viewProjection,
                              std::vector<GpuLight2D>& lights, std::vector<float>& shadows);

// The projection of a camera, depth reversed, turned to the clip space of the API by `clipCorrection`.
[[nodiscard]] DEVEX_API math::Mat4 projectionMatrix(const RenderCamera& camera, float aspectRatio, const math::Mat4& clipCorrection) noexcept;

// The matrices of the camera of a frame: jittered by the temporal antialiasing (`jitter`, in clip units), and without; the
// sky's, which an orthographic view sees as a perspective would, a backdrop that turns with the camera but does not move
// with it; and where the camera stands.
struct ViewMatrices
{
    math::Mat4 viewProjection{1.0f};
    math::Mat4 unjitteredViewProjection{1.0f};
    math::Mat4 inverseViewProjection{1.0f};
    math::Mat4 skyViewProjection{1.0f};
    math::Vec3 cameraPosition{0.0f};
};
// How far the projection of a frame moves, in clip units with Vulkan's Y down, for the temporal antialiasing: a point of
// the Halton sequence, which covers a pixel evenly over the 8 frames it comes back after.
[[nodiscard]] DEVEX_API math::Vec2 temporalJitter(std::uint64_t frame, math::Extent2D extent) noexcept;
[[nodiscard]] DEVEX_API ViewMatrices prepareView(const RenderCamera& camera, math::Extent2D extent, math::Vec2 jitter,
                                                 const math::Mat4& clipCorrection);

// Where the values of an instance start, when the frame has them; noInstanceParameters otherwise.
[[nodiscard]] DEVEX_API std::uint32_t instanceParametersOf(const RenderWorld& world, std::uint32_t first) noexcept;

// The box of a decal as the shaders read it: from the world into the box, X and Z from -1 to 1 across it and Y from -1
// to 1 up it, and its axes in the world, normalized. Nothing for a box without volume.
struct DecalBox
{
    math::Mat4 worldToDecal{1.0f};
    math::Vec4 axisX{0.0f};
    math::Vec4 axisY{0.0f};
    math::Vec4 axisZ{0.0f};
};
[[nodiscard]] DEVEX_API std::optional<DecalBox> decalBox(const RenderDecal& decal) noexcept;

// What a terrain draws this frame, as both renderers draw it: its blocks after Strugar's continuous distance-dependent
// level of detail, those drawn whole then the quarters drawn by their block, and the tiles where its grass grows, the
// nearest band first, with the blades of a tile in each band and how much wider they are to cover for the ones left
// out far away.
struct TerrainSelection
{
    std::array<std::vector<GpuTerrainNode>, 5> nodes;
    std::array<std::vector<GpuTerrainNode>, 3> tiles;
    std::array<std::uint32_t, 3> blades{};
    std::array<float, 3> bladeWidth{};
    // The distance within which the finest blocks are drawn; each coarser level reaches twice as far.
    float leafRange = 0.0f;
};
// Nothing for a terrain whose maps cannot be cut into blocks.
[[nodiscard]] DEVEX_API std::optional<TerrainSelection> selectTerrain(const RenderTerrain& terrain, math::Vec3 eye, const Frustum& frustum);

// The air and the fog as the shaders read them, for a camera standing `cameraHeight` meters up, and how high that is in
// the air, in kilometers, which the light of the sun through the air needs.
struct PackedAtmosphere
{
    GpuAtmosphere gpu;
    float altitude = 0.0f;
};
[[nodiscard]] DEVEX_API PackedAtmosphere packAtmosphere(const RenderWorld& world, float cameraHeight);

// What the shaders read of the size of the sun: the tangent of half the angle it takes in the sky; 0 for sharp shadows.
[[nodiscard]] DEVEX_API float shadowSoftness(const RenderSun& sun) noexcept;

// Blended surfaces without shading are lights and signs, which shade nothing.
[[nodiscard]] DEVEX_API bool isUnshadedBlend(const MaterialDesc& material) noexcept;

// The local lights of the world as the shaders read them, in its order, without their shadows: the backend gives them
// their views.
DEVEX_API void packLights(const RenderWorld& world, std::vector<GpuLight>& lights);

// The particles and the points of the trails of the world as the shaders read them: the particles of a blended draw
// sorted from the farthest from `camera`, those of an additive one as they come.
DEVEX_API void packParticles(const RenderWorld& world, math::Vec3 camera, std::vector<GpuParticle>& packed,
                             std::vector<GpuTrailPoint>& points);

// The interface of the frame in one list of vertices and one of indices: that of the scene, then each surface, then the
// layer of the tools, which only the tools draw. A surface counts its indices from its own first vertex, placed after what
// came before; where each surface and the tools start among the indices.
struct PackedUi
{
    std::vector<GpuUiVertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<std::uint32_t> surfaceStarts;
    std::uint32_t toolsStart = 0;
};
DEVEX_API void packUi(const RenderWorld& world, bool tools, PackedUi& packed);

// What a batch of sprites comes from: a sprite of RenderWorld::sprites, a tilemap of RenderWorld::tilemaps, one row of it
// under a Y sort, or a shape of RenderWorld::shapes.
enum class SpriteSource : std::uint8_t
{
    Sprite,
    Tilemap,
    TileRow,
    Shape,
};

// A sprite, a whole tilemap, a row of one or a shape, in the order the sprites are drawn: by layer, then by order, then
// the farthest first. What is under a Y sort has the order and the distance of its group, then goes from the highest
// block to the lowest, and within a block by its own order and distance.
struct SpriteBatch
{
    std::int32_t layer = 0;
    std::int32_t order = 0;
    float distance = 0.0f;
    std::uint32_t group = 0;
    float y = 0.0f;
    std::uint32_t block = 0;
    std::int32_t blockOrder = 0;
    float blockDistance = 0.0f;
    SpriteSource kind = SpriteSource::Sprite;
    std::uint32_t source = 0;
    // The tiles of a tilemap or of a row of it, among SpriteFrame::tiles.
    std::uint32_t firstTile = 0;
    std::uint32_t tileCount = 0;
    // Where it is among the sprites of the frame.
    std::uint32_t first = 0;
    std::uint32_t count = 0;
};

// How the premultiplied colours of sprites meet what is behind them, which the fixed blending of a pipeline does.
enum class SpriteEquation : std::uint8_t
{
    // They cover it by their alpha, or add to it with an alpha of zero.
    Cover,
    // They are taken away from it.
    Subtract,
    // They multiply it, by as much as their alpha covers it.
    Multiply,
};
inline constexpr std::size_t spriteEquationCount = 3;

// The sprites, the tiles and the pieces of shapes the camera sees, in drawing order, as the shaders read them, which of
// them are outlined, and the canvas_item shader and the equation each is drawn with.
struct SpriteFrame
{
    std::vector<SpriteBatch> batches;
    std::vector<GpuSprite> sprites;
    std::vector<std::uint8_t> outlined;
    std::vector<ShaderHandle> shaders;
    std::vector<SpriteEquation> equations;
    // The tiles the camera sees, map after map, in their own drawing order. They belong to the world.
    std::vector<const RenderTile*> tiles;
};

// What the backend knows of its own resources: where a texture sits for the shaders (noParticleTexture until it is ready),
// the index of a material, the canvas_item shader of a material and how it blends, for the sprites that blend by their alpha,
// and how far a point is from the camera for sorting.
struct SpriteResources
{
    std::function<std::uint32_t(TextureHandle)> textureSlot;
    std::function<std::uint32_t(MaterialHandle)> materialIndex;
    std::function<ShaderHandle(MaterialHandle)> canvasShader;
    std::function<asset::ShaderBlend(ShaderHandle)> shaderBlend;
    std::function<float(math::Vec3)> sortDistance;
};
DEVEX_API void gatherSprites(const RenderWorld& world, const Frustum& camera, const SpriteResources& resources, SpriteFrame& frame);

} // namespace devex::render
