#include <devex/ui/DrawList.hpp>
#include <devex/ui/GlyphAtlas.hpp>

#include <devex/scene/Scene.hpp>
#include <devex/scene/UiComponents.hpp>
#include <devex/ui/Color.hpp>
#include <devex/ui/TextArea.hpp>
#include <devex/ui/TextCache.hpp>
#include <devex/ui/TextLayout.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace devex::ui {
namespace {

// Everything one canvas needs while it is turned into triangles.
struct Builder
{
    render::RenderWorld& world;
    float scale = 1.0f;

    // What the elements being drawn are cut to, in pixels.
    math::Vec4 clip{0.0f};

    // The draw the next triangles join, when they share its texture, its shape and its cut.
    [[nodiscard]] render::UiDraw& batch(render::UiDrawKind kind, render::TextureHandle texture,
                                        math::Vec4 rect, float radius, float sharpness)
    {
        // A shape has its own rectangle: it never joins another.
        const bool mergeable = kind != render::UiDrawKind::RoundedQuad && kind != render::UiDrawKind::Shadow &&
                               kind != render::UiDrawKind::Outline && kind != render::UiDrawKind::Check;
        if (!world.uiDraws.empty())
        {
            render::UiDraw& last = world.uiDraws.back();
            if (mergeable && last.kind == kind && last.texture == texture &&
                last.sharpness == sharpness && last.clip == clip)
            {
                return last;
            }
        }
        world.uiDraws.push_back({.kind = kind,
                                 .texture = texture,
                                 .firstIndex = static_cast<std::uint32_t>(world.uiIndices.size()),
                                 .rect = rect,
                                 .radius = radius,
                                 .sharpness = sharpness,
                                 .clip = clip});
        return world.uiDraws.back();
    }

    // Two triangles, in pixels of the image.
    void quad(render::UiDraw& draw, math::Vec2 min, math::Vec2 max, math::Vec2 uvMin,
              math::Vec2 uvMax, math::Vec4 color)
    {
        const auto first = static_cast<std::uint32_t>(world.uiVertices.size());
        world.uiVertices.push_back({.position = min * scale, .uv = uvMin, .color = color});
        world.uiVertices.push_back(
            {.position = math::Vec2{max.x, min.y} * scale,
             .uv = math::Vec2{uvMax.x, uvMin.y},
             .color = color});
        world.uiVertices.push_back({.position = max * scale, .uv = uvMax, .color = color});
        world.uiVertices.push_back(
            {.position = math::Vec2{min.x, max.y} * scale,
             .uv = math::Vec2{uvMin.x, uvMax.y},
             .color = color});
        for (const std::uint32_t corner : {0u, 1u, 2u, 0u, 2u, 3u})
        {
            world.uiIndices.push_back(first + corner);
        }
        draw.indexCount += 6;
    }

    // Points already in pixels of the image, as the letters drawn at their size are placed: a round
    // trip through units would move them off the pixels they were snapped to.
    void pixelQuad(render::UiDraw& draw, const std::array<math::Vec2, 4>& points, math::Vec2 uvMin, math::Vec2 uvMax,
                   math::Vec4 color)
    {
        const auto first = static_cast<std::uint32_t>(world.uiVertices.size());
        const std::array<math::Vec2, 4> uvs{uvMin, math::Vec2{uvMax.x, uvMin.y}, uvMax, math::Vec2{uvMin.x, uvMax.y}};
        for (std::size_t index = 0; index < points.size(); ++index)
        {
            world.uiVertices.push_back({.position = points[index], .uv = uvs[index], .color = color});
        }
        for (const std::uint32_t corner : {0u, 1u, 2u, 0u, 2u, 3u})
        {
            world.uiIndices.push_back(first + corner);
        }
        draw.indexCount += 6;
    }

    // A rectangle whose corners each have their colour, blended between them: the top left, the top
    // right, the bottom right and the bottom left.
    void gradient(render::UiDraw& draw, math::Vec2 min, math::Vec2 max, const std::array<math::Vec4, 4>& colors)
    {
        const auto first = static_cast<std::uint32_t>(world.uiVertices.size());
        const std::array<math::Vec2, 4> points{min, math::Vec2{max.x, min.y}, max, math::Vec2{min.x, max.y}};
        for (std::size_t index = 0; index < points.size(); ++index)
        {
            world.uiVertices.push_back({.position = points[index] * scale, .uv = math::Vec2{0.0f}, .color = colors[index]});
        }
        for (const std::uint32_t corner : {0u, 1u, 2u, 0u, 2u, 3u})
        {
            world.uiIndices.push_back(first + corner);
        }
        draw.indexCount += 6;
    }

    // The same, with the four corners given: a turned or scaled element keeps its shape.
    void quad(render::UiDraw& draw, const std::array<math::Vec2, 4>& points, math::Vec2 uvMin,
              math::Vec2 uvMax, math::Vec4 color)
    {
        const auto first = static_cast<std::uint32_t>(world.uiVertices.size());
        const std::array<math::Vec2, 4> uvs{uvMin, math::Vec2{uvMax.x, uvMin.y}, uvMax,
                                            math::Vec2{uvMin.x, uvMax.y}};
        for (std::size_t index = 0; index < points.size(); ++index)
        {
            world.uiVertices.push_back(
                {.position = points[index] * scale, .uv = uvs[index], .color = color});
        }
        for (const std::uint32_t corner : {0u, 1u, 2u, 0u, 2u, 3u})
        {
            world.uiIndices.push_back(first + corner);
        }
        draw.indexCount += 6;
    }
};

// The corners of a placed element, or its plain rectangle when it is neither turned nor scaled.
[[nodiscard]] bool isPlain(const LaidOutRect& rect) noexcept
{
    return rect.rotation == 0.0f && rect.scale.x == 1.0f && rect.scale.y == 1.0f;
}

// A point of a placed element as its turn and its scale move it, around its pivot.
[[nodiscard]] math::Vec2 turned(const LaidOutRect& rect, math::Vec2 point) noexcept
{
    const float cosine = std::cos(rect.rotation);
    const float sine = std::sin(rect.rotation);
    const math::Vec2 local{(point.x - rect.pivot.x) * rect.scale.x, (point.y - rect.pivot.y) * rect.scale.y};
    return math::Vec2{rect.pivot.x + local.x * cosine - local.y * sine, rect.pivot.y + local.x * sine + local.y * cosine};
}

[[nodiscard]] math::Vec4 withOpacity(math::Vec4 color, float opacity) noexcept
{
    return math::Vec4{color.x, color.y, color.z, color.w * opacity};
}

[[nodiscard]] math::Vec4 multiply(math::Vec4 color, math::Vec4 tint) noexcept
{
    return math::Vec4{color.x * tint.x, color.y * tint.y, color.z * tint.z, color.w * tint.w};
}

// Draws an image whose borders stay unstretched: the four corners keep their size, the four sides
// stretch one way and the middle stretches both. The borders are fractions of the texture, or of
// the sprite, so a border of 0.25 of an image of 64 pixels draws corners of 16 units, whatever the
// rectangle. `uv` is the part of the texture the image covers.
void nineSlice(Builder& builder, render::UiDraw& draw, const LaidOutRect& rect,
               const scene::UiImage& image, math::Vec4 color, math::Vec2 texture, math::Vec4 uv)
{
    // The size the borders cover of the image, never past the middle of the rectangle. Without
    // the size of the image the borders fall back on the rectangle, which still draws.
    const math::Vec2 source{texture.x > 0.0f ? texture.x : rect.size().x,
                            texture.y > 0.0f ? texture.y : rect.size().y};
    const float left = std::min(image.border.x * source.x, rect.size().x * 0.5f);
    const float top = std::min(image.border.y * source.y, rect.size().y * 0.5f);
    const float right = std::min(image.border.z * source.x, rect.size().x * 0.5f);
    const float bottom = std::min(image.border.w * source.y, rect.size().y * 0.5f);
    const std::array<float, 4> columns{rect.min.x, rect.min.x + left, rect.max.x - right,
                                       rect.max.x};
    const std::array<float, 4> rows{rect.min.y, rect.min.y + top, rect.max.y - bottom, rect.max.y};
    const auto across = [&](float fraction) { return uv.x + (uv.z - uv.x) * fraction; };
    const auto down = [&](float fraction) { return uv.y + (uv.w - uv.y) * fraction; };
    const std::array<float, 4> columnsUv{across(0.0f), across(image.border.x), across(1.0f - image.border.z), across(1.0f)};
    const std::array<float, 4> rowsUv{down(0.0f), down(image.border.y), down(1.0f - image.border.w), down(1.0f)};
    for (std::size_t row = 0; row < 3; ++row)
    {
        for (std::size_t column = 0; column < 3; ++column)
        {
            builder.quad(draw, math::Vec2{columns[column], rows[row]},
                         math::Vec2{columns[column + 1], rows[row + 1]},
                         math::Vec2{columnsUv[column], rowsUv[row]},
                         math::Vec2{columnsUv[column + 1], rowsUv[row + 1]}, color);
        }
    }
}

void drawOutline(Builder& builder, const LaidOutRect& rect, float radius, float width, math::Vec4 color);
void drawFill(Builder& builder, const LaidOutRect& rect, const scene::UiImage& image, render::TextureHandle texture, math::Vec4 uv,
              math::Vec2 pixels, math::Vec4 color);

void drawImage(Builder& builder, const DrawContext& context, const LaidOutRect& placed,
               const scene::UiImage& image)
{
    // A sprite is a part of its texture; any other asset is looked for among the textures.
    render::TextureHandle texture;
    math::Vec4 uv{0.0f, 0.0f, 1.0f, 1.0f};
    math::Vec2 pixels{0.0f};
    if (image.texture.isValid())
    {
        if (const std::optional<SpriteImage> sprite = context.sprites ? context.sprites(image.texture) : std::nullopt)
        {
            texture = sprite->texture;
            uv = sprite->uv;
            pixels = sprite->size;
        }
        else if (context.textures)
        {
            texture = context.textures(image.texture);
            pixels = texture.isValid() && context.textureSize ? context.textureSize(image.texture) : math::Vec2{0.0f};
        }
    }
    // Kept in its shape, the image takes the middle of its rectangle.
    LaidOutRect rect = placed;
    if (image.preserveAspect && pixels.x > 0.0f && pixels.y > 0.0f && rect.size().x > 0.0f && rect.size().y > 0.0f)
    {
        const float scale = std::min(rect.size().x / pixels.x, rect.size().y / pixels.y);
        const math::Vec2 fitted = pixels * scale;
        const math::Vec2 middle = (rect.min + rect.max) * 0.5f;
        rect.min = middle - fitted * 0.5f;
        rect.max = middle + fitted * 0.5f;
    }
    math::Vec4 color = withOpacity(image.color, rect.opacity);
    if (context.tint)
    {
        color = multiply(color, context.tint(rect.entity));
    }
    if (color.w <= 0.0f)
    {
        return;
    }
    // Drawn at its size, the image sits on whole pixels and is read pixel for pixel.
    const bool sliced = image.border.x > 0.0f || image.border.y > 0.0f || image.border.z > 0.0f || image.border.w > 0.0f;
    if (context.sharp && image.texture.isValid() && !sliced && isPlain(rect) && builder.scale > 0.0f)
    {
        const math::Vec2 first{std::round(rect.min.x * builder.scale), std::round(rect.min.y * builder.scale)};
        const math::Vec2 last{std::round(rect.max.x * builder.scale), std::round(rect.max.y * builder.scale)};
        const math::Extent2D size{static_cast<std::uint32_t>(std::max(last.x - first.x, 1.0f)),
                                  static_cast<std::uint32_t>(std::max(last.y - first.y, 1.0f))};
        if (const std::optional<render::TextureHandle> drawn = context.sharp(image.texture, size); drawn && drawn->isValid())
        {
            texture = *drawn;
            uv = math::Vec4{0.0f, 0.0f, 1.0f, 1.0f};
            pixels = math::Vec2{static_cast<float>(size.width), static_cast<float>(size.height)};
            rect.min = first / builder.scale;
            rect.max = (first + pixels) / builder.scale;
        }
    }

    // The shadow first, under the image, as far around it as it fades.
    if (image.shadowColor.w > 0.0f && image.shadowSize > 0.0f && isPlain(rect))
    {
        const math::Vec2 min = rect.min + image.shadowOffset;
        const math::Vec2 max = rect.max + image.shadowOffset;
        const float spread = image.shadowSize;
        render::UiDraw& shadow = builder.batch(render::UiDrawKind::Shadow, render::TextureHandle{},
                                               math::Vec4{min.x, min.y, max.x, max.y} * builder.scale,
                                               image.cornerRadius * builder.scale, spread * builder.scale);
        builder.quad(shadow, min - math::Vec2{spread}, max + math::Vec2{spread}, math::Vec2{0.0f}, math::Vec2{1.0f},
                     withOpacity(image.shadowColor, rect.opacity));
    }
    drawFill(builder, rect, image, texture, uv, pixels, color);
    if (image.outlineColor.w > 0.0f && image.outlineWidth > 0.0f)
    {
        drawOutline(builder, rect, image.cornerRadius, image.outlineWidth, withOpacity(image.outlineColor, rect.opacity));
    }
}

// The inside border of an element of the interface, upright and unscaled ones only.
void drawOutline(Builder& builder, const LaidOutRect& rect, float radius, float width, math::Vec4 color)
{
    if (color.w <= 0.0f || width <= 0.0f || !isPlain(rect))
    {
        return;
    }
    const math::Vec4 shape{rect.min.x * builder.scale, rect.min.y * builder.scale, rect.max.x * builder.scale, rect.max.y * builder.scale};
    render::UiDraw& draw = builder.batch(render::UiDrawKind::Outline, render::TextureHandle{}, shape, radius * builder.scale,
                                         std::max(width * builder.scale, 1.0f));
    builder.quad(draw, rect.min, rect.max, math::Vec2{0.0f}, math::Vec2{1.0f}, color);
}

// The rectangle of an image, filled with its colour and its texture.
void drawFill(Builder& builder, const LaidOutRect& rect, const scene::UiImage& image, render::TextureHandle texture, math::Vec4 uv,
              math::Vec2 pixels, math::Vec4 color)
{
    const bool rounded = image.cornerRadius > 0.0f && isPlain(rect);
    const math::Vec4 shape{rect.min.x * builder.scale, rect.min.y * builder.scale,
                           rect.max.x * builder.scale, rect.max.y * builder.scale};
    render::UiDraw& draw =
        builder.batch(rounded ? render::UiDrawKind::RoundedQuad : render::UiDrawKind::Quad, texture,
                      shape, image.cornerRadius * builder.scale, 1.0f);

    const bool sliced = texture.isValid() && (image.border.x > 0.0f || image.border.y > 0.0f ||
                                              image.border.z > 0.0f || image.border.w > 0.0f);
    if (sliced && isPlain(rect))
    {
        nineSlice(builder, draw, rect, image, color, pixels, uv);
        return;
    }
    if (isPlain(rect))
    {
        builder.quad(draw, rect.min, rect.max, math::Vec2{uv.x, uv.y}, math::Vec2{uv.z, uv.w}, color);
    }
    else
    {
        builder.quad(draw, corners(rect), math::Vec2{uv.x, uv.y}, math::Vec2{uv.z, uv.w}, color);
    }
}

// The letters and the images of a text that was already laid out, which a field draws too.
void drawTextLayout(Builder& builder, const DrawContext& context, const LaidOutRect& rect,
                    const scene::UiText& text, const TextLayoutResult& letters, const FontRef& font,
                    math::Vec4 color, math::Vec2 origin = math::Vec2{0.0f});

// One upright letter of a text already laid out, moved by `step` in units: drawn at its size from the
// file of its font when the context can, its baseline on a whole pixel, or else read from the
// distances. `pass` moves the pen a hair to the right, for a bold face drawn twice.
void drawLetter(Builder& builder, const DrawContext& context, const FontRef& font, const GlyphQuad& glyph, math::Vec2 step,
                math::Vec4 color, float sharpness, int pass = 0)
{
    if (context.glyphs != nullptr && !font.data->source.empty())
    {
        const float pixels = glyph.size * builder.scale;
        const math::Vec2 pen = (glyph.pen + step) * builder.scale;
        const SnappedPen snapped = snapPen(pen.x + static_cast<float>(pass) * std::max(pixels * 0.04f, 0.5f));
        const RasterGlyph* const image = context.glyphs->glyph(*font.data, pixels, glyph.codepoint, snapped.subpixel);
        if (image == nullptr)
        {
            return;
        }
        render::UiDraw& draw = builder.batch(render::UiDrawKind::Glyph, image->page, math::Vec4{0.0f}, 0.0f, 1.0f);
        const math::Vec2 min = math::Vec2{snapped.whole, std::round(pen.y)} + image->offset;
        const math::Vec2 max = min + image->size;
        const float lean = glyph.italic ? image->size.y * 0.21f : 0.0f;
        builder.pixelQuad(draw, {math::Vec2{min.x + lean, min.y}, math::Vec2{max.x + lean, min.y}, max, math::Vec2{min.x, max.y}},
                          image->uvMin, image->uvMax, color);
        return;
    }
    render::UiDraw& draw = builder.batch(render::UiDrawKind::Text, font.atlas, math::Vec4{0.0f}, 0.0f, sharpness);
    const float lean = glyph.italic ? (glyph.max.y - glyph.min.y) * 0.21f : 0.0f;
    const math::Vec2 shift = step + math::Vec2{static_cast<float>(pass) * glyph.size * 0.04f, 0.0f};
    if (lean > 0.0f)
    {
        builder.quad(draw,
                     std::array<math::Vec2, 4>{math::Vec2{glyph.min.x + lean, glyph.min.y} + shift, math::Vec2{glyph.max.x + lean, glyph.min.y} + shift,
                                               glyph.max + shift, math::Vec2{glyph.min.x, glyph.max.y} + shift},
                     glyph.uvMin, glyph.uvMax, color);
        return;
    }
    builder.quad(draw, glyph.min + shift, glyph.max + shift, glyph.uvMin, glyph.uvMax, color);
}

void drawText(Builder& builder, const DrawContext& context, const LaidOutRect& rect,
              const scene::UiText& text)
{
    const std::string_view shown = context.translated(text.text, text.translate);
    if (!context.fonts || shown.empty())
    {
        return;
    }
    const FontRef font =
        context.fonts(text.font.isValid() ? text.font : context.defaultFont);
    if (font.data == nullptr || !font.atlas.isValid())
    {
        return;
    }

    const TextStyle style{.size = text.size,
                          .align = text.align,
                          .verticalAlign = text.verticalAlign,
                          .wrap = text.wrap,
                          .lineSpacing = text.lineSpacing,
                          .rich = text.rich};
    if (context.textCache != nullptr)
    {
        // The letters kept from the last frames, placed from the corner of the element.
        drawTextLayout(builder, context, rect, text, context.textCache->layout(rect.entity, 0, *font.data, shown, style, rect.size()),
                       font, text.color, rect.min);
        return;
    }
    TextLayoutResult letters;
    layoutText(*font.data, shown, style, rect.min, rect.max, letters);
    drawTextLayout(builder, context, rect, text, letters, font, text.color);
}

// The letters and the images of a text that was already laid out, which a field draws too. `origin`
// moves letters that were placed from the origin to where their element stands.
void drawTextLayout(Builder& builder, const DrawContext& context, const LaidOutRect& rect,
                    const scene::UiText& text, const TextLayoutResult& letters, const FontRef& font,
                    math::Vec4 color, math::Vec2 origin)
{
    // The images a rich text asked for, each in its own batch since they carry their own texture.
    for (const InlineImage& image : letters.images)
    {
        if (image.index >= text.icons.size() || !context.textures)
        {
            continue;
        }
        const render::TextureHandle texture = context.textures(text.icons[image.index]);
        if (!texture.isValid())
        {
            continue;
        }
        render::UiDraw& draw =
            builder.batch(render::UiDrawKind::Quad, texture, math::Vec4{0.0f}, 0.0f, 1.0f);
        const math::Vec4 white = withOpacity(math::Vec4{1.0f, 1.0f, 1.0f, 1.0f}, rect.opacity);
        const math::Vec2 imageMin = image.min + origin;
        const math::Vec2 imageMax = image.max + origin;
        if (isPlain(rect))
        {
            builder.quad(draw, imageMin, imageMax, math::Vec2{0.0f, 0.0f}, math::Vec2{1.0f, 1.0f}, white);
        }
        else
        {
            const std::array<math::Vec2, 4> corners{turned(rect, imageMin), turned(rect, math::Vec2{imageMax.x, imageMin.y}),
                                                    turned(rect, imageMax), turned(rect, math::Vec2{imageMin.x, imageMax.y})};
            builder.quad(draw, corners, math::Vec2{0.0f, 0.0f}, math::Vec2{1.0f, 1.0f}, white);
        }
    }
    if (letters.glyphs.empty())
    {
        return;
    }

    // A turned or scaled element turns and scales its letters with it.
    const bool plainRect = isPlain(rect);
    const float sharpness = textSharpness(*font.data, text.size) * builder.scale *
                            (plainRect ? 1.0f : std::sqrt(std::abs(rect.scale.x * rect.scale.y)));
    const auto drawGlyphs = [&](math::Vec4 shade, math::Vec2 shift, bool plain) {
        render::UiDraw& draw =
            builder.batch(render::UiDrawKind::Text, font.atlas, math::Vec4{0.0f}, 0.0f, sharpness);
        for (const GlyphQuad& glyph : letters.glyphs)
        {
            const math::Vec4 tint = plain ? shade : multiply(shade, glyph.color);
            // A bold face the font does not carry is drawn twice, a hair apart.
            const float lean = glyph.italic ? (glyph.max.y - glyph.min.y) * 0.21f : 0.0f;
            const int passes = glyph.bold && plain == false ? 2 : 1;
            for (int pass = 0; pass < passes; ++pass)
            {
                const math::Vec2 step = origin + shift + math::Vec2{static_cast<float>(pass) * text.size * 0.04f, 0.0f};
                if (lean > 0.0f || !plainRect)
                {
                    std::array<math::Vec2, 4> corners{
                        math::Vec2{glyph.min.x + lean, glyph.min.y} + step,
                        math::Vec2{glyph.max.x + lean, glyph.min.y} + step,
                        math::Vec2{glyph.max.x, glyph.max.y} + step,
                        math::Vec2{glyph.min.x, glyph.max.y} + step};
                    if (!plainRect)
                    {
                        for (math::Vec2& corner : corners)
                        {
                            corner = turned(rect, corner);
                        }
                    }
                    builder.quad(draw, corners, glyph.uvMin, glyph.uvMax, tint);
                }
                else
                {
                    builder.quad(draw, glyph.min + step, glyph.max + step, glyph.uvMin, glyph.uvMax,
                                 tint);
                }
            }
        }
    };

    // Upright letters without an outline are drawn at their size from the file of the font, their
    // baseline on a whole pixel and their pen at a quarter of one; the others keep their distances,
    // which turn, scale and outline.
    if (context.glyphs != nullptr && !font.data->source.empty() && plainRect && text.outlineWidth <= 0.0f)
    {
        const math::Vec4 shade = withOpacity(color, rect.opacity);
        for (const GlyphQuad& glyph : letters.glyphs)
        {
            for (int pass = 0; pass < (glyph.bold ? 2 : 1); ++pass)
            {
                drawLetter(builder, context, font, glyph, origin, multiply(shade, glyph.color), sharpness, pass);
            }
        }
        return;
    }

    if (text.outlineWidth > 0.0f)
    {
        // The outline is the same letters, drawn around the text before it.
        const math::Vec4 outline = withOpacity(text.outlineColor, rect.opacity);
        const float width = text.outlineWidth;
        for (const math::Vec2 shift : {math::Vec2{-width, 0.0f}, math::Vec2{width, 0.0f},
                                       math::Vec2{0.0f, -width}, math::Vec2{0.0f, width}})
        {
            drawGlyphs(outline, shift, true);
        }
    }
    drawGlyphs(withOpacity(color, rect.opacity), math::Vec2{0.0f, 0.0f}, false);
}

// A plain rectangle of one colour, for what a field draws around its letters.
void fill(Builder& builder, math::Vec2 min, math::Vec2 max, math::Vec4 color)
{
    if (color.w <= 0.0f || max.x <= min.x || max.y <= min.y)
    {
        return;
    }
    render::UiDraw& draw = builder.batch(render::UiDrawKind::Quad, render::TextureHandle{},
                                         math::Vec4{0.0f}, 0.0f, 1.0f);
    builder.quad(draw, min, max, math::Vec2{0.0f, 0.0f}, math::Vec2{1.0f, 1.0f}, color);
}

// A joystick for a finger: a disc in the square of its rectangle, and its knob where the finger took it.
void drawTouchStick(Builder& builder, const LaidOutRect& rect, const scene::UiTouchStick& stick)
{
    const math::Vec2 centre = (rect.min + rect.max) * 0.5f;
    const float radius = std::min(rect.size().x, rect.size().y) * 0.5f;
    const auto disc = [&](math::Vec2 at, float size, math::Vec4 color) {
        if (color.w <= 0.0f || size <= 0.0f)
        {
            return;
        }
        const math::Vec2 min = at - math::Vec2{size};
        const math::Vec2 max = at + math::Vec2{size};
        render::UiDraw& draw =
            builder.batch(render::UiDrawKind::RoundedQuad, render::TextureHandle{},
                          math::Vec4{min.x * builder.scale, min.y * builder.scale, max.x * builder.scale, max.y * builder.scale},
                          size * builder.scale, 1.0f);
        builder.quad(draw, min, max, math::Vec2{0.0f}, math::Vec2{1.0f}, color);
    };
    disc(centre, radius, withOpacity(stick.baseColor, rect.opacity));
    disc(centre + stick.knob * radius, radius * std::clamp(stick.knobSize, 0.05f, 1.0f), withOpacity(stick.knobColor, rect.opacity));
}

// A thin line that follows no row of pixels, with soft edges, since the interface has no antialiasing.
void softStroke(Builder& builder, math::Vec2 from, math::Vec2 to, float halfWidth, math::Vec4 color)
{
    if (color.w <= 0.0f)
    {
        return;
    }
    constexpr float feather = 0.75f;
    const math::Vec2 direction = math::normalize(to - from);
    const math::Vec2 normal{-direction.y, direction.x};
    math::Vec4 clear = color;
    clear.w = 0.0f;
    render::UiDraw& draw = builder.batch(render::UiDrawKind::Quad, render::TextureHandle{}, math::Vec4{0.0f}, 0.0f, 1.0f);
    const auto first = static_cast<std::uint32_t>(builder.world.uiVertices.size());
    const std::array<std::pair<float, math::Vec4>, 4> across{{{-halfWidth - feather, clear}, {-halfWidth, color}, {halfWidth, color}, {halfWidth + feather, clear}}};
    for (const math::Vec2 end : {from, to})
    {
        for (const auto& [offset, shade] : across)
        {
            builder.world.uiVertices.push_back({.position = (end + normal * offset) * builder.scale, .uv = math::Vec2{0.0f}, .color = shade});
        }
    }
    for (std::uint32_t strip = 0; strip < 3; ++strip)
    {
        for (const std::uint32_t corner : {strip, strip + 1, strip + 5, strip, strip + 5, strip + 4})
        {
            builder.world.uiIndices.push_back(first + corner);
        }
    }
    draw.indexCount += 18;
}

// A chevron in a square of `size` around a point, in thin strokes as Godot draws them: down, or right
// when `right`, or up when `up`. The arrows of foldouts and of sorted columns.
void arrow(Builder& builder, math::Vec2 centre, float size, bool right, bool up, math::Vec4 color)
{
    const float half = size * 0.5f;
    const float width = std::max(size * 0.07f, 0.5f);
    if (right)
    {
        softStroke(builder, centre + math::Vec2{-half * 0.5f, -half}, centre + math::Vec2{half * 0.5f, 0.0f}, width, color);
        softStroke(builder, centre + math::Vec2{half * 0.5f, 0.0f}, centre + math::Vec2{-half * 0.5f, half}, width, color);
    }
    else if (up)
    {
        softStroke(builder, centre + math::Vec2{-half, half * 0.5f}, centre + math::Vec2{0.0f, -half * 0.5f}, width, color);
        softStroke(builder, centre + math::Vec2{0.0f, -half * 0.5f}, centre + math::Vec2{half, half * 0.5f}, width, color);
    }
    else
    {
        softStroke(builder, centre + math::Vec2{-half, -half * 0.5f}, centre + math::Vec2{0.0f, half * 0.5f}, width, color);
        softStroke(builder, centre + math::Vec2{0.0f, half * 0.5f}, centre + math::Vec2{half, -half * 0.5f}, width, color);
    }
}

void roundedBox(Builder& builder, math::Vec2 min, math::Vec2 max, float radius, math::Vec4 color);

// The thumb of a scrollbar, as Godot 4 and the systems draw theirs: a capsule along the edge of its
// bar, thin while the pointer is elsewhere, as wide as the bar and brighter over a faint track
// while it is on it, brighter still while held. The bar is `bar` wide inside `edge`, the track runs
// from `track.x` to `track.y` along it, and the thumb covers `thumb.x` to `thumb.y`; axis 1 is the
// vertical bar, 0 the horizontal one.
void drawThumb(Builder& builder, const DrawContext& context, scene::Entity entity, int axis, float edge, float bar,
               math::Vec2 track, math::Vec2 thumb, math::Vec4 color)
{
    const ScrollbarLook look = context.scrollbars ? context.scrollbars(entity, axis) : ScrollbarLook{};
    const float hover = look.held ? 1.0f : std::clamp(look.hover, 0.0f, 1.0f);
    const float rest = std::max(bar * 0.4f, 2.0f);
    const float full = std::max(bar - 2.0f, rest);
    const float width = rest + (full - rest) * hover;
    // Its outer side a unit inside the edge, growing inwards; its ends a little short of the track's.
    const float outer = edge - std::min(1.0f, bar * 0.15f);
    const float gap = std::min(2.0f, std::max(thumb.y - thumb.x - width, 0.0f) * 0.5f);
    const auto capsule = [&](float from, float to, math::Vec4 shade) {
        const math::Vec2 min = axis == 1 ? math::Vec2{outer - width, from} : math::Vec2{from, outer - width};
        const math::Vec2 max = axis == 1 ? math::Vec2{outer, to} : math::Vec2{to, outer};
        roundedBox(builder, min, max, width * 0.5f, shade);
    };
    if (hover > 0.0f)
    {
        capsule(track.x + gap, track.y - gap, math::Vec4{color.x, color.y, color.z, color.w * 0.3f * hover});
    }
    const float brightness = look.held ? 2.2f : 1.0f + 0.9f * hover;
    capsule(thumb.x + gap, thumb.y - gap, math::Vec4{color.x, color.y, color.z, std::min(color.w * brightness, 1.0f)});
}

// The thumbs of what scrolls, over what it holds, while the content is longer than the element.
void drawScrollbars(Builder& builder, const DrawContext& context, const LaidOutRect& rect, const scene::UiScroll& scroll)
{
    const math::Vec2 size = rect.size();
    const float bar = std::max(scroll.scrollbarSize, 1.0f);
    const math::Vec4 color = withOpacity(scroll.scrollbarColor, rect.opacity);
    if (scroll.vertical && rect.content.y > size.y + 0.5f)
    {
        const float thumb = std::max(size.y * size.y / rect.content.y, bar * 2.0f);
        const float room = std::max(rect.content.y - size.y, 1.0f);
        const float top = rect.min.y + (size.y - thumb) * std::clamp(scroll.offset.y / room, 0.0f, 1.0f);
        drawThumb(builder, context, rect.entity, 1, rect.max.x, bar, math::Vec2{rect.min.y, rect.max.y}, math::Vec2{top, top + thumb},
                  color);
    }
    if (scroll.horizontal && rect.content.x > size.x + 0.5f)
    {
        const float thumb = std::max(size.x * size.x / rect.content.x, bar * 2.0f);
        const float room = std::max(rect.content.x - size.x, 1.0f);
        const float left = rect.min.x + (size.x - thumb) * std::clamp(scroll.offset.x / room, 0.0f, 1.0f);
        drawThumb(builder, context, rect.entity, 0, rect.max.y, bar, math::Vec2{rect.min.x, rect.max.x}, math::Vec2{left, left + thumb},
                  color);
    }
}

// The index of a cell among the cells of its row.
[[nodiscard]] std::size_t cellIndex(const scene::Scene& scene, scene::Entity cell)
{
    std::size_t index = 0;
    for (scene::Entity sibling = scene.firstChild(scene.parent(cell)); sibling.isValid() && sibling != cell;
         sibling = scene.nextSibling(sibling))
    {
        if (scene.has<scene::UiRect>(sibling))
        {
            ++index;
        }
    }
    return index;
}

// What the controls draw over their own image: the arrow of a dropdown and of a foldout, the bar of
// a splitter, and the arrow of the column a table is sorted by, with the edges of its header.
void drawControls(Builder& builder, const scene::Scene& scene, const DrawContext& context, const LaidOutRect& rect)
{
    const float height = rect.size().y;
    if (const scene::UiDropdown* const dropdown = scene.tryGet<scene::UiDropdown>(rect.entity))
    {
        const auto centre = math::Vec2{rect.max.x - height * 0.55f, rect.min.y + height * 0.5f};
        const float half = height * 0.21f;
        const float width = std::max(height * 0.03f, 0.5f);
        const math::Vec4 color = withOpacity(dropdown->arrowColor, rect.opacity);
        softStroke(builder, centre + math::Vec2{-half, -half * 0.4f}, centre + math::Vec2{0, half * 0.6f}, width, color);
        softStroke(builder, centre + math::Vec2{0, half * 0.6f}, centre + math::Vec2{half, -half * 0.4f}, width, color);
    }
    if (const scene::UiFoldout* const foldout = scene.tryGet<scene::UiFoldout>(rect.entity))
    {
        const float size = std::min(height, 28.0f) * 0.36f;
        arrow(builder, math::Vec2{rect.min.x + std::min(height, 28.0f) * 0.5f, rect.min.y + height * 0.5f}, size,
              !foldout->expanded, false, withOpacity(foldout->arrowColor, rect.opacity));
    }
    if (const scene::UiSplitter* const splitter = scene.tryGet<scene::UiSplitter>(rect.entity))
    {
        const auto [barMin, barMax] = splitterBar(rect, *splitter);
        const bool grabbed = context.grabbed && context.grabbed(rect.entity);
        fill(builder, barMin, barMax, withOpacity(grabbed ? splitter->hoverColor : splitter->barColor, rect.opacity));
    }
    const scene::Entity row = scene.parent(rect.entity);
    const scene::UiTableRow* const header = row.isValid() ? scene.tryGet<scene::UiTableRow>(row) : nullptr;
    if (header != nullptr && header->header)
    {
        const scene::UiTable* table = nullptr;
        for (scene::Entity above = scene.parent(row); above.isValid() && table == nullptr; above = scene.parent(above))
        {
            table = scene.tryGet<scene::UiTable>(above);
        }
        if (table != nullptr)
        {
            const math::Vec4 color = withOpacity(table->arrowColor, rect.opacity);
            // The edge the pointer drags, and the way the column is sorted.
            fill(builder, math::Vec2{rect.max.x - 1.0f, rect.min.y + height * 0.2f},
                 math::Vec2{rect.max.x, rect.max.y - height * 0.2f}, withOpacity(color, 0.4f));
            if (table->sortColumn >= 0 && cellIndex(scene, rect.entity) == static_cast<std::size_t>(table->sortColumn))
            {
                arrow(builder, math::Vec2{rect.max.x - height * 0.45f, rect.min.y + height * 0.5f}, height * 0.26f,
                      false, table->sortAscending, color);
            }
        }
    }
}

// What is selected, one rectangle per line it covers. The stops follow the text, so a line is the
// run of stops that share it.
void drawSelection(Builder& builder, const TextLayoutResult& letters, math::Vec4 color,
                   const EditState& edit, math::Vec2 origin)
{
    std::size_t index = 0;
    while (index < letters.stops.size())
    {
        const CaretStop& first = letters.stops[index];
        if (first.offset < edit.selectionMin || first.offset >= edit.selectionMax)
        {
            ++index;
            continue;
        }
        const CaretStop* last = &first;
        std::size_t next = index + 1;
        while (next < letters.stops.size() && letters.stops[next].line == first.line &&
               letters.stops[next].offset <= edit.selectionMax)
        {
            last = &letters.stops[next];
            ++next;
        }
        fill(builder, first.position + origin,
             math::Vec2{last->position.x, last->position.y + last->height} + origin, color);
        index = next;
    }
}

// The filled part of a slider and its handle, over whatever its image drew.
void drawSlider(Builder& builder, const LaidOutRect& rect, const scene::UiSlider& slider)
{
    const float low = std::min(slider.minValue, slider.maxValue);
    const float high = std::max(slider.minValue, slider.maxValue);
    const float amount =
        high > low ? std::clamp((slider.value - low) / (high - low), 0.0f, 1.0f) : 0.0f;
    const float handle = std::max(slider.handleSize, 0.0f) * rect.size().y;
    // The handle stays inside the track, so its middle runs over what is left of it.
    const float middle =
        rect.min.x + handle * 0.5f + amount * std::max(rect.size().x - handle, 0.0f);
    fill(builder, rect.min, math::Vec2{middle, rect.max.y},
         withOpacity(slider.fillColor, rect.opacity));
    if (handle > 0.0f)
    {
        fill(builder, math::Vec2{middle - handle * 0.5f, rect.min.y},
             math::Vec2{middle + handle * 0.5f, rect.max.y},
             withOpacity(slider.handleColor, rect.opacity));
    }
}

// A box of one colour with rounded corners, for the handles of a colour picker.
void roundedBox(Builder& builder, math::Vec2 min, math::Vec2 max, float radius, math::Vec4 color)
{
    if (color.w <= 0.0f || max.x <= min.x || max.y <= min.y)
    {
        return;
    }
    const math::Vec4 shape{min.x * builder.scale, min.y * builder.scale, max.x * builder.scale, max.y * builder.scale};
    render::UiDraw& draw =
        builder.batch(render::UiDrawKind::RoundedQuad, render::TextureHandle{}, shape, radius * builder.scale, 1.0f);
    builder.quad(draw, min, max, math::Vec2{0.0f, 0.0f}, math::Vec2{1.0f, 1.0f}, color);
}

// A colour picker: its square of saturation and value for the hue it shows, its bar of hues, its bar
// of opacity over a checkerboard, and a handle on each. The colours are worked out as the eye sees
// them and drawn linear, the square in cells so that blending between their corners stays close.
void drawColorPicker(Builder& builder, const DrawContext& context, const LaidOutRect& rect, const scene::UiColorPicker& picker)
{
    const ColorPickerParts parts = colorPickerParts(rect, picker);
    const float intensity = std::max({1.0f, picker.color.x, picker.color.y, picker.color.z});
    math::Vec3 hsv{0.0f};
    if (!context.pickerHsv || !context.pickerHsv(rect.entity, hsv))
    {
        hsv = hsvFromRgb(math::Vec3{srgbFromLinear(picker.color.x / intensity), srgbFromLinear(picker.color.y / intensity),
                                    srgbFromLinear(picker.color.z / intensity)});
    }
    const float opacity = rect.opacity;
    const auto shown = [opacity](math::Vec3 color, float alpha) {
        const math::Vec3 rgb = rgbFromHsv(color);
        return math::Vec4{linearFromSrgb(rgb.x), linearFromSrgb(rgb.y), linearFromSrgb(rgb.z), alpha * opacity};
    };
    const auto mix = [](math::Vec2 from, math::Vec2 to, float x, float y) {
        return math::Vec2{from.x + (to.x - from.x) * x, from.y + (to.y - from.y) * y};
    };
    const float handle = std::clamp(picker.barSize * 0.45f, 3.0f, 12.0f);
    const math::Vec4 white{1.0f, 1.0f, 1.0f, opacity};
    const math::Vec4 shade{0.0f, 0.0f, 0.0f, 0.55f * opacity};

    // The square, white to the hue across and down to black.
    constexpr int cells = 8;
    if (parts.squareMax.x > parts.squareMin.x && parts.squareMax.y > parts.squareMin.y)
    {
        render::UiDraw& draw = builder.batch(render::UiDrawKind::Quad, render::TextureHandle{}, math::Vec4{0.0f}, 0.0f, 1.0f);
        for (int row = 0; row < cells; ++row)
        {
            for (int column = 0; column < cells; ++column)
            {
                const float left = static_cast<float>(column) / cells;
                const float right = static_cast<float>(column + 1) / cells;
                const float top = static_cast<float>(row) / cells;
                const float bottom = static_cast<float>(row + 1) / cells;
                builder.gradient(draw, mix(parts.squareMin, parts.squareMax, left, top),
                                 mix(parts.squareMin, parts.squareMax, right, bottom),
                                 {shown({hsv.x, left, 1.0f - top}, 1.0f), shown({hsv.x, right, 1.0f - top}, 1.0f),
                                  shown({hsv.x, right, 1.0f - bottom}, 1.0f), shown({hsv.x, left, 1.0f - bottom}, 1.0f)});
            }
        }
        const math::Vec2 at = mix(parts.squareMin, parts.squareMax, hsv.y, 1.0f - hsv.z);
        roundedBox(builder, at - math::Vec2{handle + 1.0f}, at + math::Vec2{handle + 1.0f}, handle + 1.0f, shade);
        roundedBox(builder, at - math::Vec2{handle}, at + math::Vec2{handle}, handle, white);
        roundedBox(builder, at - math::Vec2{handle - 2.0f}, at + math::Vec2{handle - 2.0f}, handle - 2.0f,
                   shown(hsv, 1.0f));
    }

    // The hues from top to bottom, red at both ends.
    constexpr int hues = 24;
    if (parts.hueMax.x > parts.hueMin.x && parts.hueMax.y > parts.hueMin.y)
    {
        render::UiDraw& draw = builder.batch(render::UiDrawKind::Quad, render::TextureHandle{}, math::Vec4{0.0f}, 0.0f, 1.0f);
        for (int band = 0; band < hues; ++band)
        {
            const float top = static_cast<float>(band) / hues;
            const float bottom = static_cast<float>(band + 1) / hues;
            const math::Vec4 upper = shown({top, 1.0f, 1.0f}, 1.0f);
            const math::Vec4 lower = shown({bottom, 1.0f, 1.0f}, 1.0f);
            builder.gradient(draw, mix(parts.hueMin, parts.hueMax, 0.0f, top), mix(parts.hueMin, parts.hueMax, 1.0f, bottom),
                             {upper, upper, lower, lower});
        }
        const float y = parts.hueMin.y + (parts.hueMax.y - parts.hueMin.y) * std::clamp(hsv.x, 0.0f, 1.0f);
        roundedBox(builder, math::Vec2{parts.hueMin.x - 3.0f, y - 3.0f}, math::Vec2{parts.hueMax.x + 3.0f, y + 3.0f}, 3.0f, shade);
        roundedBox(builder, math::Vec2{parts.hueMin.x - 2.0f, y - 2.0f}, math::Vec2{parts.hueMax.x + 2.0f, y + 2.0f}, 2.0f, white);
    }

    // The opacity, from none to whole, over squares that show through.
    if (picker.alpha && parts.alphaMax.x > parts.alphaMin.x && parts.alphaMax.y > parts.alphaMin.y)
    {
        const float cell = std::max((parts.alphaMax.y - parts.alphaMin.y) * 0.5f, 2.0f);
        const math::Vec4 light{0.8f, 0.8f, 0.8f, opacity};
        const math::Vec4 dark{0.45f, 0.45f, 0.45f, opacity};
        std::size_t index = 0;
        for (float x = parts.alphaMin.x; x < parts.alphaMax.x; x += cell, ++index)
        {
            const float right = std::min(x + cell, parts.alphaMax.x);
            fill(builder, math::Vec2{x, parts.alphaMin.y}, math::Vec2{right, parts.alphaMin.y + cell}, index % 2 == 0 ? light : dark);
            fill(builder, math::Vec2{x, parts.alphaMin.y + cell}, math::Vec2{right, parts.alphaMax.y}, index % 2 == 0 ? dark : light);
        }
        render::UiDraw& draw = builder.batch(render::UiDrawKind::Quad, render::TextureHandle{}, math::Vec4{0.0f}, 0.0f, 1.0f);
        const math::Vec4 clear = shown(hsv, 0.0f);
        const math::Vec4 whole = shown(hsv, 1.0f);
        builder.gradient(draw, parts.alphaMin, parts.alphaMax, {clear, whole, whole, clear});
        const float x = parts.alphaMin.x + (parts.alphaMax.x - parts.alphaMin.x) * std::clamp(picker.color.w, 0.0f, 1.0f);
        roundedBox(builder, math::Vec2{x - 3.0f, parts.alphaMin.y - 3.0f}, math::Vec2{x + 3.0f, parts.alphaMax.y + 3.0f}, 3.0f, shade);
        roundedBox(builder, math::Vec2{x - 2.0f, parts.alphaMin.y - 2.0f}, math::Vec2{x + 2.0f, parts.alphaMax.y + 2.0f}, 2.0f, white);
    }
}

// A series of values across the rectangle: a line through them, or a bar for each.
void drawPlot(Builder& builder, const LaidOutRect& rect, const scene::UiPlot& plot)
{
    const std::size_t count = plot.values.size();
    const math::Vec2 size = rect.size();
    const float low = std::min(plot.minValue, plot.maxValue);
    const float high = std::max(plot.minValue, plot.maxValue);
    const float range = high > low ? high - low : 1.0f;
    // How high a value stands, from 0 at the bottom to 1 at the top.
    const auto height = [&](float value) { return std::clamp((value - low) / range, 0.0f, 1.0f); };
    const auto colorOf = [&](std::size_t index) {
        return withOpacity(index < plot.colors.size() ? plot.colors[index] : plot.color, rect.opacity);
    };
    // The places of the values across: those of the first series, which the one behind follows.
    const auto slots = [&](std::size_t values) { return count > 0 ? count : values; };
    const auto across = [&](std::size_t index, std::size_t places) {
        return rect.min.x + (places > 1 ? static_cast<float>(index) / static_cast<float>(places - 1) : 0.5f) * size.x;
    };
    // A hair between bars, while they are wide enough to spare it.
    const auto gapOf = [](float width) { return width > 3.0f ? 1.0f : 0.0f; };

    // Marks: a diamond where each value falls between the two edges, the one looked at in the colour
    // of the highlight.
    if (plot.kind == scene::UiPlotKind::Marks)
    {
        const float half = std::max(plot.lineWidth, 1.0f);
        const float middle = (rect.min.y + rect.max.y) * 0.5f;
        const auto marks = [&](std::span<const float> values, bool back) {
            if (values.empty() || high <= low)
            {
                return;
            }
            render::UiDraw& draw = builder.batch(render::UiDrawKind::Quad, render::TextureHandle{}, math::Vec4{0.0f}, 0.0f, 1.0f);
            for (std::size_t index = 0; index < values.size(); ++index)
            {
                if (values[index] < low || values[index] > high)
                {
                    continue;
                }
                const float x = rect.min.x + (values[index] - low) / range * size.x;
                const bool lit = !back && plot.highlighted >= 0 && static_cast<std::size_t>(plot.highlighted) == index;
                const math::Vec4 tint = back  ? multiply(colorOf(index), plot.backColor)
                                        : lit ? withOpacity(plot.highlightColor, rect.opacity)
                                              : colorOf(index);
                builder.quad(draw,
                             std::array<math::Vec2, 4>{math::Vec2{x, middle - half}, math::Vec2{x + half, middle}, math::Vec2{x, middle + half},
                                                       math::Vec2{x - half, middle}},
                             math::Vec2{0.0f}, math::Vec2{1.0f}, tint);
            }
        };
        marks(plot.backValues, true);
        marks(plot.values, false);
        if (plot.marker >= 0.0f)
        {
            const float x = rect.min.x + std::clamp(plot.marker, 0.0f, 1.0f) * size.x;
            const float width = std::max(plot.lineWidth, 1.0f) * 0.5f;
            fill(builder, math::Vec2{x - width, rect.min.y}, math::Vec2{x + width, rect.max.y}, withOpacity(plot.markerColor, rect.opacity));
        }
        return;
    }

    // The value looked at, lit from the bottom to the top behind the series.
    if (plot.highlighted >= 0 && static_cast<std::size_t>(plot.highlighted) < count)
    {
        const auto index = static_cast<std::size_t>(plot.highlighted);
        const float width = size.x / static_cast<float>(count);
        float left = rect.min.x + static_cast<float>(index) * width;
        float right = left + width - gapOf(width);
        if (plot.kind == scene::UiPlotKind::Line)
        {
            const float half = std::max(width * 0.5f, plot.lineWidth);
            left = across(index, count) - half;
            right = across(index, count) + half;
        }
        fill(builder, math::Vec2{std::max(left, rect.min.x), rect.min.y}, math::Vec2{std::min(right, rect.max.x), rect.max.y},
             withOpacity(plot.highlightColor, rect.opacity));
    }

    const auto series = [&](std::span<const float> values, bool back) {
        const std::size_t places = slots(values.size());
        if (values.empty() || places == 0 || (plot.colors.empty() && plot.color.w <= 0.0f))
        {
            return;
        }
        const auto tint = [&](std::size_t index) { return back ? multiply(colorOf(index), plot.backColor) : colorOf(index); };
        render::UiDraw& draw = builder.batch(render::UiDrawKind::Quad, render::TextureHandle{}, math::Vec4{0.0f}, 0.0f, 1.0f);
        const std::size_t shown = std::min(values.size(), places);
        if (plot.kind == scene::UiPlotKind::Line)
        {
            const auto point = [&](std::size_t index) {
                return math::Vec2{across(index, places), rect.max.y - height(values[index]) * size.y};
            };
            const float half = std::max(plot.lineWidth, 0.5f) * 0.5f;
            if (shown == 1)
            {
                const math::Vec2 at = point(0);
                builder.quad(draw, math::Vec2{rect.min.x, at.y - half}, math::Vec2{rect.max.x, at.y + half}, math::Vec2{0.0f},
                             math::Vec2{1.0f}, tint(0));
            }
            for (std::size_t index = 1; index < shown; ++index)
            {
                // Each segment is a thin quad along it, in the colour of the value it ends at.
                const math::Vec2 from = point(index - 1);
                const math::Vec2 to = point(index);
                const math::Vec2 along = to - from;
                const float length = std::sqrt(along.x * along.x + along.y * along.y);
                if (length <= 0.0f)
                {
                    continue;
                }
                const math::Vec2 side{-along.y / length * half, along.x / length * half};
                builder.quad(draw, std::array<math::Vec2, 4>{from + side, to + side, to - side, from - side}, math::Vec2{0.0f},
                             math::Vec2{1.0f}, tint(index));
            }
            return;
        }
        const float width = size.x / static_cast<float>(places);
        const float gap = gapOf(width);
        const float middle = (rect.min.y + rect.max.y) * 0.5f;
        for (std::size_t index = 0; index < shown; ++index)
        {
            const float left = rect.min.x + static_cast<float>(index) * width;
            const float extent = height(values[index]);
            if (plot.kind == scene::UiPlotKind::Bars)
            {
                builder.quad(draw, math::Vec2{left, rect.max.y - extent * size.y}, math::Vec2{left + width - gap, rect.max.y},
                             math::Vec2{0.0f}, math::Vec2{1.0f}, tint(index));
            }
            else
            {
                const float half = std::max(extent * size.y * 0.5f, 0.5f);
                builder.quad(draw, math::Vec2{left, middle - half}, math::Vec2{left + width - gap, middle + half}, math::Vec2{0.0f},
                             math::Vec2{1.0f}, tint(index));
            }
        }
    };
    series(plot.backValues, true);
    series(plot.values, false);

    // The lines of the values the series are measured against, over them.
    for (const float guide : plot.guides)
    {
        if (guide < low || guide > high)
        {
            continue;
        }
        const float y = rect.max.y - height(guide) * size.y;
        fill(builder, math::Vec2{rect.min.x, y - 0.5f}, math::Vec2{rect.max.x, y + 0.5f}, withOpacity(plot.guideColor, rect.opacity));
    }
    if (plot.marker >= 0.0f)
    {
        const float x = rect.min.x + std::clamp(plot.marker, 0.0f, 1.0f) * size.x;
        const float half = std::max(plot.lineWidth, 1.0f) * 0.5f;
        fill(builder, math::Vec2{x - half, rect.min.y}, math::Vec2{x + half, rect.max.y}, withOpacity(plot.markerColor, rect.opacity));
    }
}

// A line through its points, from the top left corner of the element, and the head of its arrow.
void drawLine(Builder& builder, const LaidOutRect& rect, const scene::UiLine& line)
{
    const std::size_t count = line.points.size();
    const math::Vec4 color = withOpacity(line.color, rect.opacity);
    if (count < 2 || color.w <= 0.0f)
    {
        return;
    }
    const float half = std::max(line.width, 0.5f) * 0.5f;
    const auto point = [&](std::size_t index) { return rect.min + line.points[index % count]; };
    const auto lengthOf = [](math::Vec2 vector) { return std::sqrt(vector.x * vector.x + vector.y * vector.y); };
    const std::size_t segments = line.closed && count > 2 ? count : count - 1;
    render::UiDraw& draw = builder.batch(render::UiDrawKind::Quad, render::TextureHandle{}, math::Vec4{0.0f}, 0.0f, 1.0f);
    // Where two segments meet, the corner they leave open on the outside of the turn is filled.
    const auto corner = [&](math::Vec2 at, math::Vec2 first, math::Vec2 second) {
        const float outside = first.x * second.y - first.y * second.x > 0.0f ? -1.0f : 1.0f;
        builder.quad(draw, std::array<math::Vec2, 4>{at, at + first * outside, at + second * outside, at}, math::Vec2{0.0f}, math::Vec2{1.0f},
                     color);
    };
    float total = 0.0f;
    math::Vec2 before{0.0f};
    math::Vec2 opening{0.0f};
    bool hasBefore = false;
    for (std::size_t index = 0; index < segments; ++index)
    {
        const math::Vec2 from = point(index);
        const math::Vec2 to = point(index + 1);
        const math::Vec2 along = to - from;
        const float length = lengthOf(along);
        if (length <= 0.0f)
        {
            continue;
        }
        total += length;
        const math::Vec2 side{-along.y / length * half, along.x / length * half};
        builder.quad(draw, std::array<math::Vec2, 4>{from + side, to + side, to - side, from - side}, math::Vec2{0.0f}, math::Vec2{1.0f}, color);
        if (hasBefore)
        {
            corner(from, before, side);
        }
        else
        {
            opening = side;
        }
        before = side;
        hasBefore = true;
    }
    if (line.closed && count > 2 && hasBefore)
    {
        corner(point(0), before, opening);
    }
    if (line.arrow == scene::UiLineArrow::None || line.arrowSize <= 0.0f || total <= 0.0f)
    {
        return;
    }
    // The head: at the end of the line, or around the middle of its length.
    math::Vec2 tip = point(segments);
    math::Vec2 heading{1.0f, 0.0f};
    float reached = 0.0f;
    const float wanted = line.arrow == scene::UiLineArrow::Middle ? total * 0.5f : total;
    for (std::size_t index = 0; index < segments; ++index)
    {
        const math::Vec2 from = point(index);
        const math::Vec2 along = point(index + 1) - from;
        const float length = lengthOf(along);
        if (length <= 0.0f)
        {
            continue;
        }
        heading = along / length;
        if (reached + length >= wanted)
        {
            tip = from + heading * (wanted - reached);
            break;
        }
        reached += length;
    }
    if (line.arrow == scene::UiLineArrow::Middle)
    {
        tip = tip + heading * (line.arrowSize * 0.5f);
    }
    const math::Vec2 across{-heading.y, heading.x};
    const math::Vec2 base = tip - heading * line.arrowSize;
    const float wide = line.arrowSize * 0.625f;
    builder.quad(draw, std::array<math::Vec2, 4>{tip, base + across * wide, base - across * wide, tip}, math::Vec2{0.0f}, math::Vec2{1.0f}, color);
}

// A toggle that is on: its box filled, rounded as the image under it, and a tick over it. Just
// flipped, the box fades in as the tick is drawn, and out as it is taken back.
void drawToggle(Builder& builder, const DrawContext& context, const LaidOutRect& rect, const scene::UiToggle& toggle, float radius)
{
    const std::optional<float> moving = context.toggles ? context.toggles(rect.entity) : std::nullopt;
    const float on = std::clamp(moving.value_or(toggle.value ? 1.0f : 0.0f), 0.0f, 1.0f);
    if (on <= 0.0f)
    {
        return;
    }
    const math::Vec4 box = withOpacity(toggle.checkColor, rect.opacity * std::min(on * 2.5f, 1.0f));
    if (!isPlain(rect))
    {
        // Turned or scaled, the box alone says it is on.
        builder.quad(builder.batch(render::UiDrawKind::Quad, render::TextureHandle{}, math::Vec4{0.0f}, 0.0f, 1.0f), corners(rect),
                     math::Vec2{0.0f}, math::Vec2{1.0f}, box);
        return;
    }
    roundedBox(builder, rect.min, rect.max, std::max(radius, 0.001f), box);
    // The tick in a square of the middle of the box, a little thicker than an eighth of it.
    const float side = std::min(rect.size().x, rect.size().y) * std::clamp(toggle.checkSize, 0.0f, 1.0f);
    const math::Vec2 middle = (rect.min + rect.max) * 0.5f;
    const math::Vec2 min = middle - math::Vec2{side * 0.5f};
    const math::Vec2 max = middle + math::Vec2{side * 0.5f};
    const float progress = std::clamp((on - 0.15f) / 0.85f, 0.0f, 1.0f);
    if (progress <= 0.0f || side <= 0.0f)
    {
        return;
    }
    render::UiDraw& draw = builder.batch(render::UiDrawKind::Check, render::TextureHandle{},
                                         math::Vec4{min.x, min.y, max.x, max.y} * builder.scale, progress,
                                         std::max(side * builder.scale * 0.15f, 1.5f));
    builder.quad(draw, rect.min, rect.max, math::Vec2{0.0f}, math::Vec2{1.0f}, withOpacity(toggle.markColor, rect.opacity));
}

// A field: its text or one dot per letter, its placeholder while it is empty and untouched, and
// the cursor and the selection while it is being edited.
void drawField(Builder& builder, const DrawContext& context, const LaidOutRect& rect,
               const scene::UiText& text, const scene::UiInput& field)
{
    if (!context.fonts)
    {
        return;
    }
    const FontRef font = context.fonts(text.font.isValid() ? text.font : context.defaultFont);
    if (font.data == nullptr || !font.atlas.isValid())
    {
        return;
    }
    const EditState* const edit = context.editing ? context.editing(rect.entity) : nullptr;
    const TextStyle style = fieldStyle(text, field);
    math::Vec2 boxMin{0.0f};
    math::Vec2 boxMax{0.0f};
    fieldBox(field, rect.min, rect.max, boxMin, boxMax);
    if (boxMax.x <= boxMin.x || boxMax.y <= boxMin.y)
    {
        return;
    }
    // Narrow fields keep their placeholder, selection and caret inside the text box. The field's
    // background and children (such as a search icon) keep their own clipping.
    const math::Vec4 outer = builder.clip;
    if (isPlain(rect))
    {
        builder.clip = intersectClip(outer, math::Vec4{boxMin.x, boxMin.y, boxMax.x, boxMax.y} *
                                                builder.scale);
    }
    // The letters kept from the last frames are placed from the origin, and moved to the box; without
    // a cache they are placed in the box.
    TextLayoutResult placed;
    const auto lettersOf = [&](std::uint32_t part, std::string_view shown, math::Vec2& origin) -> const TextLayoutResult& {
        if (context.textCache != nullptr)
        {
            origin = boxMin;
            return context.textCache->layout(rect.entity, part, *font.data, shown, style, boxMax - boxMin);
        }
        origin = math::Vec2{0.0f};
        layoutText(*font.data, shown, style, boxMin, boxMax, placed);
        return placed;
    };
    const auto caret = [&](const CaretStop& stop, math::Vec2 origin) {
        fill(builder, stop.position + origin,
             math::Vec2{stop.position.x + std::max(text.size * 0.06f, 1.0f), stop.position.y + stop.height} + origin,
             withOpacity(field.caretColor, rect.opacity));
    };

    if (text.text.empty())
    {
        // Nothing typed yet: the placeholder says what is expected, and the cursor still stands
        // at the start while the field is being edited.
        if (!field.placeholder.empty())
        {
            math::Vec2 origin{0.0f};
            const TextLayoutResult& letters = lettersOf(2, context.translated(field.placeholder, text.translate), origin);
            drawTextLayout(builder, context, rect, text, letters, font, field.placeholderColor, origin);
        }
        if (edit != nullptr && edit->caretVisible)
        {
            TextLayoutResult empty;
            layoutText(*font.data, std::string_view{}, style, boxMin, boxMax, empty);
            if (const CaretStop* const stop = caretAt(empty, 0))
            {
                caret(*stop, math::Vec2{0.0f});
            }
        }
        builder.clip = outer;
        return;
    }

    // A field that hides what is typed shows a dot per character.
    const std::string dots = field.password ? shownText(text.text, true) : std::string{};
    math::Vec2 origin{0.0f};
    const TextLayoutResult& letters = lettersOf(1, field.password ? std::string_view(dots) : std::string_view(text.text), origin);
    if (edit != nullptr && edit->selectionMax > edit->selectionMin)
    {
        drawSelection(builder, letters, withOpacity(field.selectionColor, rect.opacity), *edit, origin);
    }
    drawTextLayout(builder, context, rect, text, letters, font, text.color, origin);
    if (edit != nullptr && edit->caretVisible)
    {
        if (const CaretStop* const stop = caretAt(letters, edit->caret))
        {
            caret(*stop, origin);
        }
    }
    builder.clip = outer;
}

} // namespace

// An area of text: the lines in view and their numbers, what is selected or marked behind the letters,
// the cursor, and the thumbs of its bars. The letters are cut to the area, and leave its gutter alone.
void drawTextArea(Builder& builder, const DrawContext& context, const LaidOutRect& rect, const scene::UiText& text,
                  const scene::UiTextArea& area)
{
    if (!context.fonts)
    {
        return;
    }
    const FontRef font = context.fonts(text.font.isValid() ? text.font : context.defaultFont);
    if (font.data == nullptr || !font.atlas.isValid())
    {
        return;
    }
    // Without a world that keeps them, the lines are found again here.
    const TextAreaView* const view = context.textAreas ? context.textAreas(rect.entity) : nullptr;
    std::vector<std::uint32_t> found;
    std::span<const std::uint32_t> starts;
    if (view != nullptr)
    {
        starts = view->lineStarts;
    }
    else
    {
        indexLines(text.text, found);
        starts = found;
    }
    if (starts.empty())
    {
        return;
    }
    // Its rows: the parts of its lines when it wraps, its lines otherwise.
    const std::span<const TextAreaRow> rowList = view != nullptr ? view->rows : std::span<const TextAreaRow>{};
    const std::size_t rowCount = areaRowCount(rowList, starts);
    const auto rowAt = [&](std::size_t row) { return areaRow(rowList, starts, text.text.size(), row); };
    const TextAreaMetrics metrics = textAreaMetrics(*font.data, text, area, rect, starts.size(), rowCount);
    const TextAreaBars bars = textAreaBars(metrics, text, area, rect, view != nullptr ? view->contentWidth : 0.0f);
    const math::Vec2 scroll{std::clamp(area.scroll.x, 0.0f, bars.maxScroll.x), std::clamp(area.scroll.y, 0.0f, bars.maxScroll.y)};
    const std::size_t first = std::min(static_cast<std::size_t>((scroll.y + 0.01f) / metrics.lineHeight), rowCount - 1);
    const std::size_t last = std::min(first + static_cast<std::size_t>(std::ceil(metrics.viewSize().y / metrics.lineHeight)) + 1, rowCount);
    const auto topOf = [&](std::size_t row) { return metrics.origin.y - scroll.y + static_cast<float>(row) * metrics.lineHeight; };

    const math::Vec4 outer = builder.clip;
    const auto cut = [&](math::Vec2 min, math::Vec2 max) {
        const math::Vec4 own{min.x * builder.scale, min.y * builder.scale, max.x * builder.scale, max.y * builder.scale};
        builder.clip = isClipped(outer) ? math::Vec4{std::max(outer.x, own.x), std::max(outer.y, own.y), std::min(outer.z, own.z), std::min(outer.w, own.w)}
                                        : own;
    };
    const math::Vec2 lettersMin{rect.min.x + metrics.gutter, rect.min.y};
    const math::Vec2 lettersMax = rect.max;
    cut(lettersMin, lettersMax);

    // The rows in view, placed from the origin once for everything drawn over and under them, and
    // kept from a frame to the next while their text stays the same. `left` moves them across.
    const float left = metrics.origin.x - scroll.x;
    static thread_local std::vector<TextAreaLine> placedHere;
    static thread_local std::vector<const TextAreaLine*> lines;
    static thread_local std::vector<TextAreaRow> shownRows;
    lines.resize(last - first);
    shownRows.resize(last - first);
    for (std::size_t row = first; row < last; ++row)
    {
        const TextAreaRow& part = shownRows[row - first] = rowAt(row);
        // Rows a frame behind a text written since are cut to it.
        const std::size_t begin = std::min<std::size_t>(part.begin, text.text.size());
        const std::string_view content = std::string_view(text.text).substr(begin, std::max<std::size_t>(part.end, begin) - begin);
        if (context.textCache != nullptr)
        {
            lines[row - first] = &context.textCache->areaLine(rect.entity, row, false, *font.data, content, text.size, area.tabSize);
            continue;
        }
        if (placedHere.size() < last - first)
        {
            placedHere.resize(last - first);
        }
        layoutAreaLine(*font.data, content, text.size, area.tabSize, math::Vec2{0.0f}, placedHere[row - first]);
        lines[row - first] = &placedHere[row - first];
    }
    const auto beginOf = [&](std::size_t row) { return static_cast<std::size_t>(shownRows[row - first].begin); };
    const auto endOf = [&](std::size_t row) { return beginOf(row) + lines[row - first]->length; };
    // Whether a row ends its line, which the new line after it then belongs to.
    const auto endsLine = [&](std::size_t row) { return row + 1 >= rowCount || rowAt(row + 1).line != shownRows[row - first].line; };
    // A run of the text behind its letters, on every row in view it crosses.
    const auto behind = [&](std::size_t begin, std::size_t end, math::Vec4 color) {
        if (end <= begin || color.w <= 0.0f)
        {
            return;
        }
        for (std::size_t row = std::max(areaRowOf(rowList, starts, begin), first); row < last && beginOf(row) < end; ++row)
        {
            const TextAreaLine& placed = *lines[row - first];
            const float from = left + placed.xOf(std::max<std::size_t>(begin, beginOf(row)) - beginOf(row));
            float right = left + placed.xOf(std::min(end, endOf(row)) - beginOf(row));
            if (end > endOf(row) && endsLine(row))
            {
                // The new line that ends it is taken too.
                right += text.size * 0.45f;
            }
            fill(builder, math::Vec2{from, topOf(row)}, math::Vec2{right, topOf(row) + metrics.lineHeight}, color);
        }
    };

    const std::size_t caretRow = view != nullptr ? areaRowOf(rowList, starts, view->caret) : 0;
    const std::size_t caretLine = view != nullptr ? lineOfOffset(starts, view->caret) : 0;
    if (view != nullptr && view->focused)
    {
        // Behind every row of the lines of the cursors.
        const auto onCaretLine = [&](std::size_t line) {
            return line == caretLine ||
                   std::ranges::any_of(view->carets, [&](const TextAreaCaret& other) { return lineOfOffset(starts, other.caret) == line; });
        };
        for (std::size_t row = first; row < last; ++row)
        {
            if (onCaretLine(shownRows[row - first].line))
            {
                fill(builder, math::Vec2{lettersMin.x, topOf(row)}, math::Vec2{lettersMax.x, topOf(row) + metrics.lineHeight},
                     withOpacity(area.currentLineColor, rect.opacity));
            }
        }
    }
    if (view != nullptr)
    {
        for (const TextSpan& highlight : view->highlights)
        {
            behind(highlight.begin, highlight.end, withOpacity(highlight.color, rect.opacity));
        }
        behind(view->selectionMin, view->selectionMax, withOpacity(area.selectionColor, rect.opacity));
        for (const TextAreaCaret& other : view->carets)
        {
            behind(std::min(other.caret, other.anchor), std::max(other.caret, other.anchor), withOpacity(area.selectionColor, rect.opacity));
        }
        // A line marked is underlined under its last row.
        for (std::size_t row = first; row < last; ++row)
        {
            if (!endsLine(row))
            {
                continue;
            }
            for (const TextLineMark& mark : view->marks)
            {
                if (mark.line == shownRows[row - first].line)
                {
                    const float bottom = topOf(row) + metrics.lineHeight;
                    fill(builder, math::Vec2{lettersMin.x, bottom - 1.0f}, math::Vec2{lettersMax.x, bottom},
                         withOpacity(math::Vec4{mark.color.x, mark.color.y, mark.color.z, mark.color.w * 0.35f}, rect.opacity));
                }
            }
        }
    }

    // The letters, each in the colour of the run it is in.
    const float sharpness = textSharpness(*font.data, text.size) * builder.scale;
    const math::Vec4 plain = withOpacity(text.color, rect.opacity);
    const std::span<const TextSpan> spans = view != nullptr ? view->spans : std::span<const TextSpan>{};
    std::size_t span = 0;
    {
        for (std::size_t row = first; row < last; ++row)
        {
            const TextAreaLine& placed = *lines[row - first];
            const std::vector<CaretStop>& stops = placed.layout.stops;
            const math::Vec2 step{left, topOf(row)};
            std::size_t stop = 0;
            for (const GlyphQuad& glyph : placed.layout.glyphs)
            {
                // The byte a letter comes from: the stop of the cursor it stands after.
                const float centre = (glyph.min.x + glyph.max.x) * 0.5f;
                while (stop + 1 < stops.size() && stops[stop + 1].position.x <= centre)
                {
                    ++stop;
                }
                const std::size_t offset = beginOf(row) + (stops.empty() ? 0 : placed.sourceOf(stops[stop].offset));
                while (span < spans.size() && spans[span].end <= offset)
                {
                    ++span;
                }
                const bool coloured = span < spans.size() && spans[span].begin <= offset;
                drawLetter(builder, context, font, glyph, step, coloured ? withOpacity(spans[span].color, rect.opacity) : plain,
                           sharpness);
            }
        }
    }
    if (view != nullptr && view->caretVisible && caretRow >= first && caretRow < last)
    {
        const float x = left + lines[caretRow - first]->xOf(view->caret - beginOf(caretRow));
        fill(builder, math::Vec2{x, topOf(caretRow)}, math::Vec2{x + std::max(text.size * 0.09f, 1.0f), topOf(caretRow) + metrics.lineHeight},
             withOpacity(area.caretColor, rect.opacity));
    }

    // The other cursors, which blink with the first.
    if (view != nullptr && view->caretVisible)
    {
        for (const TextAreaCaret& other : view->carets)
        {
            const std::size_t at = std::min(other.caret, text.text.size());
            const std::size_t row = areaRowOf(rowList, starts, at);
            if (row < first || row >= last)
            {
                continue;
            }
            const float x = left + lines[row - first]->xOf(std::min(at - beginOf(row), lines[row - first]->length));
            fill(builder, math::Vec2{x, topOf(row)}, math::Vec2{x + std::max(text.size * 0.09f, 1.0f), topOf(row) + metrics.lineHeight},
                 withOpacity(area.caretColor, rect.opacity));
        }
    }

    // After a line whose block is folded, the dots of what it hides.
    if (view != nullptr && !view->folds.empty())
    {
        const float dot = std::max(std::round(text.size * 0.12f), 1.0f);
        for (std::size_t row = first; row < last; ++row)
        {
            if (!endsLine(row) || !std::ranges::binary_search(view->folds, shownRows[row - first].line))
            {
                continue;
            }
            const float x = left + lines[row - first]->xOf(lines[row - first]->length) + text.size * 0.4f;
            const float middle = topOf(row) + metrics.lineHeight * 0.5f;
            fill(builder, math::Vec2{x, middle - metrics.lineHeight * 0.3f}, math::Vec2{x + text.size * 1.5f, middle + metrics.lineHeight * 0.3f},
                 withOpacity(area.lineNumberColor, rect.opacity * 0.5f));
            for (const float across : {0.35f, 0.75f, 1.15f})
            {
                const float at = x + text.size * across - dot * 0.5f;
                fill(builder, math::Vec2{at, middle - dot * 0.5f}, math::Vec2{at + dot, middle + dot * 0.5f}, plain);
            }
        }
    }

    // The gutter: the number of each line on its first row, the one of the cursor in the colour of the text, a bar
    // beside every row of the lines that are marked, and the arrows of the blocks.
    cut(rect.min, rect.max);
    if (metrics.gutter > 0.0f)
    {
        if (view != nullptr)
        {
            for (std::size_t row = first; row < last; ++row)
            {
                for (const TextLineMark& mark : view->marks)
                {
                    if (mark.line == shownRows[row - first].line)
                    {
                        fill(builder, math::Vec2{rect.min.x, topOf(row)}, math::Vec2{rect.min.x + 3.0f, topOf(row) + metrics.lineHeight},
                             withOpacity(mark.color, rect.opacity));
                    }
                }
            }
        }
        static thread_local TextAreaLine number;
        static thread_local std::string digits;
        const float numbers = metrics.gutter - metrics.foldColumn;
        const float digit = numbers / static_cast<float>(std::to_string(starts.size()).size() + 2);
        for (std::size_t row = first; row < last && area.lineNumbers; ++row)
        {
            const TextAreaRow& part = shownRows[row - first];
            if (part.begin != starts[part.line])
            {
                continue;
            }
            digits = std::to_string(part.line + 1);
            const TextAreaLine* placed = &number;
            if (context.textCache != nullptr)
            {
                placed = &context.textCache->areaLine(rect.entity, part.line, true, *font.data, digits, text.size, 0);
            }
            else
            {
                layoutAreaLine(*font.data, digits, text.size, 0, math::Vec2{0.0f}, number);
            }
            // Against the right of the gutter, a digit away from the text.
            const math::Vec2 step{rect.min.x + numbers - digit - placed->layout.size.x, topOf(row)};
            const math::Vec4 color = view != nullptr && view->focused && part.line == caretLine ? plain : withOpacity(area.lineNumberColor, rect.opacity);
            for (const GlyphQuad& glyph : placed->layout.glyphs)
            {
                drawLetter(builder, context, font, glyph, step, color, sharpness);
            }
        }
        // An arrow down beside a block that can fold, and one to the right, brighter, beside one folded.
        if (view != nullptr && !view->foldEnds.empty())
        {
            const float centre = rect.min.x + metrics.gutter - metrics.foldColumn * 0.5f;
            const float half = std::max(text.size * 0.3f, 3.0f);
            const float thick = std::max(text.size * 0.07f, 0.8f);
            for (std::size_t row = first; row < last; ++row)
            {
                const TextAreaRow& part = shownRows[row - first];
                if (part.begin != starts[part.line] || part.line >= view->foldEnds.size() || view->foldEnds[part.line] <= part.line)
                {
                    continue;
                }
                const math::Vec2 at{centre, topOf(row) + metrics.lineHeight * 0.5f};
                if (std::ranges::binary_search(view->folds, part.line))
                {
                    softStroke(builder, at + math::Vec2{-half * 0.5f, -half}, at + math::Vec2{half * 0.5f, 0.0f}, thick, plain);
                    softStroke(builder, at + math::Vec2{half * 0.5f, 0.0f}, at + math::Vec2{-half * 0.5f, half}, thick, plain);
                }
                else
                {
                    const math::Vec4 dim = withOpacity(area.lineNumberColor, rect.opacity);
                    softStroke(builder, at + math::Vec2{-half, -half * 0.5f}, at + math::Vec2{0.0f, half * 0.5f}, thick, dim);
                    softStroke(builder, at + math::Vec2{0.0f, half * 0.5f}, at + math::Vec2{half, -half * 0.5f}, thick, dim);
                }
            }
        }
    }
    const math::Vec4 barColor = withOpacity(area.scrollbarColor, rect.opacity);
    const float bar = std::max(area.scrollbarSize, 1.0f);
    if (bars.vertical())
    {
        drawThumb(builder, context, rect.entity, 1, rect.max.x, bar, math::Vec2{rect.min.y, rect.max.y},
                  math::Vec2{bars.verticalMin.y, bars.verticalMax.y}, barColor);
    }
    if (bars.horizontal())
    {
        drawThumb(builder, context, rect.entity, 0, rect.max.y, bar, math::Vec2{rect.min.x + metrics.gutter, rect.max.x - bar},
                  math::Vec2{bars.horizontalMin.x, bars.horizontalMax.x}, barColor);
    }
    builder.clip = outer;
}

void buildDrawList(const scene::Scene& scene, const LayoutResult& layout,
                   const DrawContext& context, render::RenderWorld& world)
{
    const std::pair<std::size_t, std::size_t> all{0, layout.rects.size()};
    buildDrawList(scene, layout, context, world, std::span(&all, 1));
}

void buildDrawList(const scene::Scene& scene, const LayoutResult& layout, const DrawContext& context,
                   render::RenderWorld& world, std::span<const std::pair<std::size_t, std::size_t>> ranges)
{
    Builder builder{.world = world, .scale = layout.scale};
    // What scrolls draws its bars once what it holds is drawn, over it: the elements waiting for
    // the end of their subtree, the innermost last.
    std::vector<std::size_t> waiting;
    const auto drawWaiting = [&](std::size_t upTo) {
        while (!waiting.empty() && subtreeEnd(layout.rects, waiting.back()) <= upTo)
        {
            const LaidOutRect& scrolling = layout.rects[waiting.back()];
            builder.clip = isClipped(scrolling.clip) ? scrolling.clip * layout.scale : math::Vec4{0.0f};
            drawScrollbars(builder, context, scrolling, scene.get<scene::UiScroll>(scrolling.entity));
            waiting.pop_back();
        }
    };
    std::size_t range = 0;
    for (std::size_t index = 0; index < layout.rects.size(); ++index)
    {
        drawWaiting(index);
        // Only the elements of the ranges asked for.
        while (range < ranges.size() && index >= ranges[range].second)
        {
            ++range;
        }
        if (range == ranges.size())
        {
            break;
        }
        if (index < ranges[range].first)
        {
            continue;
        }
        const LaidOutRect& rect = layout.rects[index];
        if (!rect.visible || rect.opacity <= 0.0f || rect.size().x <= 0.0f ||
            rect.size().y <= 0.0f)
        {
            continue;
        }
        // A modal darkens the whole canvas under it.
        if (const scene::UiPopup* const popup = scene.tryGet<scene::UiPopup>(rect.entity);
            popup != nullptr && popup->kind == scene::UiPopupKind::Modal)
        {
            builder.clip = math::Vec4{0.0f};
            fill(builder, math::Vec2{0.0f}, layout.canvasSize, withOpacity(popup->veilColor, rect.opacity));
        }
        // Everything the element draws is cut the same way, in pixels of the image.
        builder.clip = isClipped(rect.clip) ? rect.clip * layout.scale : math::Vec4{0.0f};
        // An element entirely outside what cuts it is not drawn at all.
        if (isClipped(rect.clip) &&
            (rect.max.x <= rect.clip.x || rect.min.x >= rect.clip.z || rect.max.y <= rect.clip.y ||
             rect.min.y >= rect.clip.w))
        {
            continue;
        }
        const scene::UiImage* const image = scene.tryGet<scene::UiImage>(rect.entity);
        if (image != nullptr)
        {
            drawImage(builder, context, rect, *image);
        }
        // A field being edited rings itself, along the curve of its corners.
        if (const scene::UiInput* const field = scene.tryGet<scene::UiInput>(rect.entity);
            field != nullptr && field->focusColor.w > 0.0f && context.editing && context.editing(rect.entity) != nullptr)
        {
            drawOutline(builder, rect, image != nullptr ? image->cornerRadius : 0.0f, field->focusWidth,
                        withOpacity(field->focusColor, rect.opacity));
        }
        if (const scene::UiSlider* const slider = scene.tryGet<scene::UiSlider>(rect.entity))
        {
            drawSlider(builder, rect, *slider);
        }
        if (const scene::UiToggle* const toggle = scene.tryGet<scene::UiToggle>(rect.entity))
        {
            drawToggle(builder, context, rect, *toggle, image != nullptr ? image->cornerRadius : 0.0f);
        }
        if (const scene::UiColorPicker* const picker = scene.tryGet<scene::UiColorPicker>(rect.entity))
        {
            drawColorPicker(builder, context, rect, *picker);
        }
        if (const scene::UiPlot* const plot = scene.tryGet<scene::UiPlot>(rect.entity))
        {
            drawPlot(builder, rect, *plot);
        }
        if (const scene::UiLine* const line = scene.tryGet<scene::UiLine>(rect.entity))
        {
            drawLine(builder, rect, *line);
        }
        if (const scene::UiTouchStick* const stick = scene.tryGet<scene::UiTouchStick>(rect.entity))
        {
            drawTouchStick(builder, rect, *stick);
        }
        if (const scene::UiText* const text = scene.tryGet<scene::UiText>(rect.entity))
        {
            if (const scene::UiInput* const field = scene.tryGet<scene::UiInput>(rect.entity))
            {
                drawField(builder, context, rect, *text, *field);
            }
            else if (const scene::UiTextArea* const area = scene.tryGet<scene::UiTextArea>(rect.entity))
            {
                drawTextArea(builder, context, rect, *text, *area);
            }
            else if (scene.tryGet<scene::UiDropdown>(rect.entity) != nullptr)
            {
                // The chosen option stands off the left edge, and leaves the right to the arrow.
                LaidOutRect inner = rect;
                inner.min.x += rect.size().y * 0.3f;
                inner.max.x = std::max(inner.min.x, rect.max.x - rect.size().y * 0.9f);
                drawText(builder, context, inner, *text);
            }
            else
            {
                drawText(builder, context, rect, *text);
            }
        }
        drawControls(builder, scene, context, rect);
        if (const scene::UiScroll* const scroll = scene.tryGet<scene::UiScroll>(rect.entity);
            scroll != nullptr && scroll->scrollbar)
        {
            waiting.push_back(index);
        }
    }
    drawWaiting(layout.rects.size());
    // Batches that ended up empty would draw nothing; they are dropped so the renderer skips them.
    std::erase_if(world.uiDraws, [](const render::UiDraw& draw) { return draw.indexCount == 0; });
}

void drawOverlayShadow(render::RenderWorld& world, math::Vec2 min, math::Vec2 max, float radius, math::Vec4 color, float spread)
{
    if (color.w <= 0.0f || spread <= 0.0f || max.x <= min.x || max.y <= min.y)
    {
        return;
    }
    Builder builder{.world = world};
    render::UiDraw& draw =
        builder.batch(render::UiDrawKind::Shadow, render::TextureHandle{}, math::Vec4{min.x, min.y, max.x, max.y}, radius, spread);
    builder.quad(draw, min - math::Vec2{spread}, max + math::Vec2{spread}, math::Vec2{0.0f}, math::Vec2{1.0f}, color);
}

void drawOverlayBox(render::RenderWorld& world, math::Vec2 min, math::Vec2 max, math::Vec4 color, float radius)
{
    if (color.w <= 0.0f || max.x <= min.x || max.y <= min.y)
    {
        return;
    }
    Builder builder{.world = world};
    render::UiDraw& draw = builder.batch(radius > 0.0f ? render::UiDrawKind::RoundedQuad : render::UiDrawKind::Quad,
                                         render::TextureHandle{}, math::Vec4{min.x, min.y, max.x, max.y}, radius, 1.0f);
    builder.quad(draw, min, max, math::Vec2{0.0f, 0.0f}, math::Vec2{1.0f, 1.0f}, color);
    std::erase_if(world.uiDraws, [](const render::UiDraw& batch) { return batch.indexCount == 0; });
}

void drawOverlayImage(render::RenderWorld& world, math::Vec2 min, math::Vec2 max, render::TextureHandle texture, math::Vec4 tint)
{
    if (!texture.isValid() || tint.w <= 0.0f || max.x <= min.x || max.y <= min.y)
    {
        return;
    }
    Builder builder{.world = world};
    render::UiDraw& draw =
        builder.batch(render::UiDrawKind::Quad, texture, math::Vec4{min.x, min.y, max.x, max.y}, 0.0f, 1.0f);
    builder.quad(draw, min, max, math::Vec2{0.0f, 0.0f}, math::Vec2{1.0f, 1.0f}, tint);
}

void drawOverlayCheck(render::RenderWorld& world, math::Vec2 min, math::Vec2 max, math::Vec4 color)
{
    Builder builder{.world = world, .clip = math::Vec4{min.x, min.y, max.x, max.y}};
    auto& draw = builder.batch(render::UiDrawKind::Check, render::TextureHandle{},
                               math::Vec4{min.x, min.y, max.x, max.y}, 1.0f,
                               std::max((max.x - min.x) * 0.15f, 1.5f));
    builder.quad(draw, min, max, math::Vec2{0.0f}, math::Vec2{1.0f}, color);
}

void drawOverlayText(render::RenderWorld& world, const DrawContext& context, math::Vec2 min, math::Vec2 max,
                     const OverlayText& text)
{
    if (!context.fonts || text.text.empty())
    {
        return;
    }
    const FontRef font = context.fonts(text.font.isValid() ? text.font : context.defaultFont);
    if (font.data == nullptr || !font.atlas.isValid())
    {
        return;
    }
    Builder builder{.world = world, .clip = math::Vec4{min.x, min.y, max.x, max.y}};
    TextLayoutResult letters;
    const bool wrap = text.wrapWidth > 0.0f;
    layoutText(*font.data, text.text,
               TextStyle{.size = text.size, .verticalAlign = scene::TextVerticalAlign::Middle, .wrap = wrap}, min,
               wrap ? math::Vec2{min.x + text.wrapWidth, max.y} : max, letters);
    const scene::UiText style{.text = std::string(text.text), .size = text.size, .color = text.color};
    drawTextLayout(builder, context, LaidOutRect{.min = min, .max = max}, style, letters, font, text.color);
    std::erase_if(world.uiDraws, [](const render::UiDraw& batch) { return batch.indexCount == 0; });
}

std::string_view DrawContext::translated(std::string_view text, bool translate) const
{
    return translate && localization != nullptr ? localization->translate(text) : text;
}

math::Vec2 measureOverlayText(const DrawContext& context, const OverlayText& text)
{
    if (!context.fonts || text.text.empty())
    {
        return math::Vec2{0.0f};
    }
    const FontRef font = context.fonts(text.font.isValid() ? text.font : context.defaultFont);
    const bool wrap = text.wrapWidth > 0.0f;
    return font.data != nullptr ? measureText(*font.data, text.text, TextStyle{.size = text.size, .wrap = wrap},
                                              wrap ? text.wrapWidth : 0.0f)
                                : math::Vec2{0.0f};
}

DrawListMark markDrawList(const render::RenderWorld& world) noexcept
{
    return DrawListMark{.vertices = world.uiVertices.size(), .draws = world.uiDraws.size()};
}

void placeDrawList(render::RenderWorld& world, DrawListMark mark, math::Vec2 offset, float scale) noexcept
{
    placeDrawList(world, mark, offset, math::Vec2{scale});
}

void placeDrawList(render::RenderWorld& world, DrawListMark mark, math::Vec2 offset, math::Vec2 stretch) noexcept
{
    // Corners and the softness of edges follow the smaller of the two.
    const float scale = std::min(stretch.x, stretch.y);
    const auto place = [&](math::Vec2 point) { return math::Vec2{point.x * stretch.x, point.y * stretch.y} + offset; };
    for (std::size_t index = mark.vertices; index < world.uiVertices.size(); ++index)
    {
        world.uiVertices[index].position = place(world.uiVertices[index].position);
    }
    for (std::size_t index = mark.draws; index < world.uiDraws.size(); ++index)
    {
        render::UiDraw& draw = world.uiDraws[index];
        const math::Vec2 rectMin = place(math::Vec2{draw.rect.x, draw.rect.y});
        const math::Vec2 rectMax = place(math::Vec2{draw.rect.z, draw.rect.w});
        draw.rect = math::Vec4{rectMin.x, rectMin.y, rectMax.x, rectMax.y};
        draw.radius *= scale;
        // Fewer pixels for the same letters: their edges soften over fewer of them.
        draw.sharpness *= scale;
        // An empty cut draws the whole image, and stays empty.
        if (isClipped(draw.clip))
        {
            const math::Vec2 clipMin = place(math::Vec2{draw.clip.x, draw.clip.y});
            const math::Vec2 clipMax = place(math::Vec2{draw.clip.z, draw.clip.w});
            draw.clip = math::Vec4{clipMin.x, clipMin.y, clipMax.x, clipMax.y};
        }
    }
}

void clipDrawList(render::RenderWorld& world, DrawListMark mark, math::Vec4 rectangle) noexcept
{
    for (std::size_t index = mark.draws; index < world.uiDraws.size(); ++index)
    {
        world.uiDraws[index].clip = intersectClip(world.uiDraws[index].clip, rectangle);
    }
}

} // namespace devex::ui
