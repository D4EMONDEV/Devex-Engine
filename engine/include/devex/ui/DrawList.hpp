#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/AssetId.hpp>
#include <devex/asset/FontData.hpp>
#include <devex/asset/Localization.hpp>
#include <devex/render/RenderWorld.hpp>
#include <devex/scene/Entity.hpp>
#include <devex/ui/Layout.hpp>

#include <functional>
#include <optional>

namespace devex::scene {
class Scene;
}

// Turns the placed elements of an interface into the triangles the renderer draws.
namespace devex::ui {

class GlyphAtlas;
class TextCache;
struct TextAreaView;

// A font ready to draw with: its letters and the atlas they are read from.
struct DEVEX_API FontRef
{
    const asset::FontData* data = nullptr;
    render::TextureHandle atlas;
};

// A sprite an image shows: the part of its texture it covers.
struct DEVEX_API SpriteImage
{
    render::TextureHandle texture;
    // The texture coordinates of its top-left corner, then of its bottom-right corner.
    math::Vec4 uv{0.0f, 0.0f, 1.0f, 1.0f};
    // Its size in pixels.
    math::Vec2 size{0.0f};
};

// What a field being edited shows over its text. The offsets are bytes of the text as it is
// drawn, which is not the text of the field when it hides what is typed.
struct DEVEX_API EditState
{
    std::size_t caret = 0;
    std::size_t selectionMin = 0;
    std::size_t selectionMax = 0;
    // Off half of the time, so that the cursor blinks.
    bool caretVisible = true;
};

// How a scrollbar shows: how far the pointer is on its bar, from 0 to 1 as it eases in and out,
// and whether its thumb is held.
struct DEVEX_API ScrollbarLook
{
    float hover = 0.0f;
    bool held = false;
};

// What the drawing needs from outside the scene: the assets, the tint a button gives its image
// while the pointer is on it, and the state of the field being edited.
struct DEVEX_API DrawContext
{
    std::function<FontRef(asset::AssetId)> fonts;
    std::function<render::TextureHandle(asset::AssetId)> textures;
    // The sprites an image may show in place of a texture; nothing for an asset that is not one,
    // which is then looked for among the textures.
    std::function<std::optional<SpriteImage>(asset::AssetId)> sprites;
    // The size of a texture in pixels, for the images whose borders stay unstretched.
    std::function<math::Vec2(asset::AssetId)> textureSize;
    // The image drawn at the very size it is shown, in pixels, for one that can be, as the icons of the tools, which are
    // drawings: shrinking a larger one blurs it. Nothing for any other.
    std::function<std::optional<render::TextureHandle>(asset::AssetId, math::Extent2D)> sharp;
    std::function<math::Vec4(scene::Entity)> tint;
    // Nothing for a field that is not being edited: it then shows its placeholder rather than a
    // cursor.
    std::function<const EditState*(scene::Entity)> editing;
    // Whether the pointer holds or rests on the bar of a splitter, which then lights up.
    std::function<bool(scene::Entity)> grabbed;
    // How the vertical (axis 1) or horizontal (axis 0) scrollbar of an element shows; without it,
    // every bar rests thin.
    std::function<ScrollbarLook(scene::Entity, int axis)> scrollbars;
    // How far a toggle that was just flipped is on its way, from 0 off to 1 on; nothing for one
    // at rest, which shows its value.
    std::function<std::optional<float>(scene::Entity)> toggles;
    // The hue, saturation and value a colour picker shows, which its colour gives when this says
    // nothing: a grey loses its hue.
    std::function<bool(scene::Entity, math::Vec3&)> pickerHsv;
    // What an area of text shows beside its letters: its lines, its cursor, its selection and the
    // colours a tool gave it. Without it an area draws its text alone.
    std::function<const TextAreaView*(scene::Entity)> textAreas;
    // The font used by a UiText that names none.
    asset::AssetId defaultFont;
    // Where the texts keep their letters from a frame to the next; without it, the letters of every
    // text are placed again at every drawing.
    TextCache* textCache = nullptr;
    // The translations the texts that ask for one show; without it, texts show as they are written.
    const asset::Localization* localization = nullptr;
    // Draws upright letters at their size from the files of their fonts; without it, every letter
    // is read from the distances of its font.
    GlyphAtlas* glyphs = nullptr;

    // What a text shows: its translation when it asks for one and a table has it, or itself.
    [[nodiscard]] std::string_view translated(std::string_view text, bool translate = true) const;
};

// Appends the elements of one canvas to the interface of the frame, in the order they were laid
// out: parents first, then their children over them.
DEVEX_API void buildDrawList(const scene::Scene& scene, const LayoutResult& layout,
                             const DrawContext& context, render::RenderWorld& world);
// The same for some of its elements only: the ranges of their indices in the layout, in order.
DEVEX_API void buildDrawList(const scene::Scene& scene, const LayoutResult& layout, const DrawContext& context,
                             render::RenderWorld& world, std::span<const std::pair<std::size_t, std::size_t>> ranges);

// A line of text drawn over the canvases, in pixels: the list of a dropdown and the tooltips.
struct DEVEX_API OverlayText
{
    std::string_view text;
    // The default font of the context when invalid.
    asset::AssetId font;
    float size = 16.0f;
    math::Vec4 color{1.0f};
    // Lines longer than this go on to the next one, between words; 0 keeps them whole.
    float wrapWidth = 0.0f;
};

// A rectangle of one color over the canvases, in pixels, its corners rounded by `radius`.
// An image over the canvases, in pixels, tinted by a colour: the boot splash of a game.
DEVEX_API void drawOverlayImage(render::RenderWorld& world, math::Vec2 min, math::Vec2 max, render::TextureHandle texture,
                                math::Vec4 tint = math::Vec4{1.0f});
// The soft shadow of a box drawn over the canvases, in pixels, fading over `spread` around it.
DEVEX_API void drawOverlayShadow(render::RenderWorld& world, math::Vec2 min, math::Vec2 max, float radius, math::Vec4 color, float spread);
DEVEX_API void drawOverlayBox(render::RenderWorld& world, math::Vec2 min, math::Vec2 max, math::Vec4 color,
                              float radius = 0.0f);
DEVEX_API void drawOverlayCheck(render::RenderWorld& world, math::Vec2 min, math::Vec2 max,
                                math::Vec4 color);
// Text in a box, in pixels: from its left edge, centred on its height, and cut to it.
DEVEX_API void drawOverlayText(render::RenderWorld& world, const DrawContext& context, math::Vec2 min, math::Vec2 max,
                               const OverlayText& text);
[[nodiscard]] DEVEX_API math::Vec2 measureOverlayText(const DrawContext& context, const OverlayText& text);

// How much interface the frame held at a moment, to move what is added after it.
struct DEVEX_API DrawListMark
{
    std::size_t vertices = 0;
    std::size_t draws = 0;
};
[[nodiscard]] DEVEX_API DrawListMark markDrawList(const render::RenderWorld& world) noexcept;

// Scales what was added since the mark around the top left corner of the image, then moves it by
// an offset in pixels: the editor draws the interfaces of a scene inside the frame of what its
// game shows, as the game would draw them on the whole image.
DEVEX_API void placeDrawList(render::RenderWorld& world, DrawListMark mark, math::Vec2 offset, float scale) noexcept;
// Scaled differently across and down: the stretch of a game that ignores the shape of its window.
DEVEX_API void placeDrawList(render::RenderWorld& world, DrawListMark mark, math::Vec2 offset, math::Vec2 scale) noexcept;
// Cuts what was added since the mark to a rectangle in pixels (left, top, right, bottom): the part of the window a game
// that stretches shows in, outside which its interface does not show either.
DEVEX_API void clipDrawList(render::RenderWorld& world, DrawListMark mark, math::Vec4 rectangle) noexcept;

} // namespace devex::ui
