#include <devex/runtime/DisplayStretch.hpp>

#include <algorithm>
#include <cmath>

namespace devex::runtime {

math::Vec2 DisplayStretch::toGame(math::Vec2 windowPixel) const noexcept
{
    return math::Vec2{(windowPixel.x - offset.x) / std::max(scale.x, 1e-6f), (windowPixel.y - offset.y) / std::max(scale.y, 1e-6f)};
}

render::RenderStretch DisplayStretch::renderStretch() const noexcept
{
    if (!enabled)
    {
        return {};
    }
    return render::RenderStretch{.output = math::Vec4{offset.x, offset.y, size.x, size.y}, .sceneSize = sceneSize, .nearest = nearest};
}

bool DisplayStretch::movesInterface() const noexcept
{
    return offset != math::Vec2{0.0f} || scale != math::Vec2{1.0f};
}

GameView2D gameViewOf(const DisplayStretch& stretch) noexcept
{
    const bool drawn = stretch.sceneSize.width > 0 && stretch.sceneSize.height > 0;
    const math::Vec2 size = drawn ? math::Vec2{static_cast<float>(stretch.sceneSize.width), static_cast<float>(stretch.sceneSize.height)}
                                  : stretch.size;
    GameView2D view;
    view.aspect = size.x > 0.0f && size.y > 0.0f ? size.x / size.y : view.aspect;
    view.heightFactor = stretch.enabled ? stretch.orthographicFactor : 1.0f;
    return view;
}

DisplayStretch computeStretch(math::Extent2D window, const asset::WindowSettings& settings, bool nearestTextures) noexcept
{
    DisplayStretch stretch;
    const auto width = static_cast<float>(window.width);
    const auto height = static_cast<float>(window.height);
    stretch.size = math::Vec2{width, height};
    // The scale of the project makes the interface larger: the game has fewer of its units across the same window.
    const float factor =
        std::isfinite(settings.stretchScale) && settings.stretchScale > 0.0f ? std::clamp(settings.stretchScale, 0.25f, 8.0f) : 1.0f;
    if (window.width == 0 || window.height == 0 || settings.stretchMode == asset::StretchMode::Disabled)
    {
        stretch.logicalSize = stretch.size / factor;
        stretch.scale = math::Vec2{factor};
        return stretch;
    }
    stretch.enabled = true;
    const bool viewport = settings.stretchMode == asset::StretchMode::Viewport;
    const bool integer = settings.stretchScaleMode == asset::StretchScaleMode::Integer;
    // The base: the size the project gives its window, in the units of the game.
    const math::Vec2 base{static_cast<float>(settings.width > 0 ? settings.width : window.width) / factor,
                          static_cast<float>(settings.height > 0 ? settings.height : window.height) / factor};
    // Whole factors only, when asked and when the window holds the base at least once: a smaller window shrinks the game
    // rather than cutting it.
    const auto kept = [integer](float scale) { return integer && scale >= 1.0f ? std::floor(scale + 1e-4f) : scale; };

    math::Vec2 logical = base;
    if (settings.stretchAspect == asset::StretchAspect::Ignore)
    {
        stretch.scale = math::Vec2{kept(width / base.x), kept(height / base.y)};
    }
    else
    {
        const float fit = kept(std::min(width / base.x, height / base.y));
        stretch.scale = math::Vec2{fit};
        // More of the game across, or down, as far as the window goes: one of them is the base when the scale is not whole.
        const asset::StretchAspect aspect = settings.stretchAspect;
        if (aspect == asset::StretchAspect::KeepHeight || aspect == asset::StretchAspect::Expand)
        {
            logical.x = std::max(base.x, width / fit);
        }
        if (aspect == asset::StretchAspect::KeepWidth || aspect == asset::StretchAspect::Expand)
        {
            logical.y = std::max(base.y, height / fit);
        }
        stretch.orthographicFactor = logical.y / base.y;
    }
    if (viewport)
    {
        // The image is drawn in whole pixels, which the window must hold.
        logical = math::Vec2{std::max(1.0f, std::floor(logical.x + 1e-3f)), std::max(1.0f, std::floor(logical.y + 1e-3f))};
        stretch.sceneSize = {static_cast<std::uint32_t>(logical.x), static_cast<std::uint32_t>(logical.y)};
        stretch.nearest = nearestTextures || integer;
    }
    else if (settings.stretchAspect == asset::StretchAspect::Ignore)
    {
        // The scene keeps the shape of the base, which the rectangle stretches out of shape.
        const float finest = std::max(stretch.scale.x, stretch.scale.y);
        stretch.sceneSize = {std::max(1U, static_cast<std::uint32_t>(std::lround(base.x * finest))),
                             std::max(1U, static_cast<std::uint32_t>(std::lround(base.y * finest)))};
    }
    stretch.logicalSize = logical;
    stretch.size = math::Vec2{std::min(width, std::round(logical.x * stretch.scale.x)), std::min(height, std::round(logical.y * stretch.scale.y))};
    stretch.offset = math::Vec2{std::floor((width - stretch.size.x) * 0.5f), std::floor((height - stretch.size.y) * 0.5f)};
    return stretch;
}

} // namespace devex::runtime
