// Where the window of the game Play starts in its own process goes, as Editor Settings > Compilation > Play asks.
#include "ToolsState.hpp"

#include <devex/tools/ToolsOverlay.hpp>

#include <algorithm>

namespace devex::tools {

std::optional<platform::ScreenArea> ToolsOverlay::playWindowArea(const platform::ScreenArea& usable, math::Extent2D window) const
{
    using detail::PlayWindowPlacement;
    const detail::ScriptSettings& scripts = m_state->scripts;
    if (scripts.playPlacement == PlayWindowPlacement::Default || usable.width == 0 || usable.height == 0)
    {
        return std::nullopt;
    }
    if (scripts.playPlacement == PlayWindowPlacement::Maximized)
    {
        return usable;
    }
    // The size the project gives the window, as much of it as the screen holds.
    const std::uint32_t width = std::clamp(window.width, 1u, usable.width);
    const std::uint32_t height = std::clamp(window.height, 1u, usable.height);
    platform::ScreenArea area{.x = usable.x, .y = usable.y, .width = width, .height = height};
    if (scripts.playPlacement == PlayWindowPlacement::Centered)
    {
        area.x += static_cast<int>((usable.width - width) / 2);
        area.y += static_cast<int>((usable.height - height) / 2);
    }
    else if (scripts.playPlacement == PlayWindowPlacement::CustomPosition)
    {
        area.x += scripts.playWindowX;
        area.y += scripts.playWindowY;
    }
    return area;
}

} // namespace devex::tools
