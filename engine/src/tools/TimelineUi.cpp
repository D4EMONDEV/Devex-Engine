#include "TimelineUi.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <utility>

namespace devex::tools::detail {

using scene::Entity;
using scene::UiRect;
using namespace rects;

namespace {

// The seconds between two marks of the ruler, so that they stay readable at any zoom.
[[nodiscard]] float rulerStep(float span, float width)
{
    const float target = std::max(span * 80.0f / std::max(width, 1.0f), 0.001f);
    for (const float step : {0.01f, 0.02f, 0.05f, 0.1f, 0.25f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f})
    {
        if (step >= target)
        {
            return step;
        }
    }
    return 30.0f;
}

} // namespace

std::string formatSeconds(float seconds)
{
    return std::format("{:.2f} s", seconds);
}

TimelineUi::TimelineUi(std::uint32_t surface)
    : FormUi(surface)
{
}

float TimelineUi::margin() const noexcept
{
    return std::round(font * 0.5f);
}

float TimelineUi::barHeight() const noexcept
{
    return std::round(font * 2.5f);
}

float TimelineUi::rulerHeight() const noexcept
{
    return std::round(font * 1.6f);
}

float TimelineUi::rowHeight() const noexcept
{
    return std::round(font * 1.55f);
}

float TimelineUi::namesWidth() const noexcept
{
    return std::round(font * nameLetters);
}

float TimelineUi::rightPad() const noexcept
{
    return 12.0f;
}

float TimelineUi::xOf(float seconds) const noexcept
{
    return namesWidth() + (seconds - begin) / std::max(end - begin, 1e-4f) * areaWidth;
}

void TimelineUi::clearPanel()
{
    std::vector<Entity> children;
    for (Entity child = scene().firstChild(panel.canvas()); child.isValid(); child = scene().nextSibling(child))
    {
        children.push_back(child);
    }
    for (const Entity child : children)
    {
        scene().destroyEntity(child);
    }
    marks.clear();
}

void TimelineUi::buildTimeline(float top)
{
    // The ruler over the tracks, which scroll under it; the lines of its marks run down behind them,
    // and the head that says where the animation is stands over all of it.
    const float side = margin();
    timeline = add({}, "Timeline",
                   UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 1.0f}, .offsetMin = {side, top}, .offsetMax = {-side, -side}, .clipChildren = true},
                   "list");
    scene().add<scene::UiImage>(timeline);
    marksLayer = add(timeline, "Marks", whole());
    tracks = add(timeline, "Tracks",
                 UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 1.0f}, .offsetMin = {0.0f, rulerHeight()}, .offsetMax = {0.0f, 0.0f}, .clipChildren = true},
                 "scroll");
    scene().add<scene::UiScroll>(tracks, scene::UiScroll{.speed = rowHeight() * 3.0f});
    trackRows = add(tracks, "Rows", wide(1.0f));
    scene().add<scene::UiLayout>(trackRows, scene::UiLayout{.kind = scene::UiLayoutKind::Column, .spacing = 0.0f, .align = scene::TextAlign::Left});
    playhead = add(timeline, "Playhead", UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {0.0f, 1.0f}, .offsetMin = {0.0f, 0.0f}, .offsetMax = {2.0f, 0.0f}},
                   "mark");
    scene().add<scene::UiImage>(playhead, scene::UiImage{.raycastTarget = false});
}

void TimelineUi::clearRows()
{
    std::vector<Entity> children;
    for (Entity child = scene().firstChild(trackRows); child.isValid(); child = scene().nextSibling(child))
    {
        children.push_back(child);
    }
    for (const Entity child : children)
    {
        scene().destroyEntity(child);
    }
}

UiRect TimelineUi::keysArea() const
{
    return UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 1.0f}, .offsetMin = {namesWidth(), 0.0f}, .offsetMax = {-rightPad(), 0.0f}};
}

void TimelineUi::layoutTimeline(const ToolsState& state, float duration, float time)
{
    begin = 0.0f;
    end = duration;
    if (visibleEnd > visibleBegin)
    {
        const float span = std::min(visibleEnd - visibleBegin, duration);
        begin = std::clamp(visibleBegin, 0.0f, duration - span);
        end = begin + span;
    }
    areaWidth = std::max(panel.size().x - margin() * 2.0f - namesWidth() - rightPad(), 1.0f);
    layoutRuler();
    UiRect& head = scene().get<UiRect>(playhead);
    head.visible = time >= begin && time <= end;
    const float x = xOf(time);
    head.offsetMin.x = x - 1.0f;
    head.offsetMax.x = x + 1.0f;
    // The wheel scrolls the tracks; with Ctrl it zooms, and with Shift it slides along the animation.
    scene().get<scene::UiScroll>(tracks).speed = state.input.ctrl() || state.input.shift() ? 0.0f : rowHeight() * 3.0f;
}

void TimelineUi::layoutRuler()
{
    const float step = rulerStep(end - begin, areaWidth);
    std::size_t used = 0;
    // A few marks past what is in view cost nothing, and none is ever missing at an edge.
    for (float mark = std::floor(begin / step) * step; mark <= end + step * 0.5f && used < 256; mark += step)
    {
        if (mark < begin - 1.0e-4f)
        {
            continue;
        }
        if (used == marks.size())
        {
            MarkView made;
            made.rule = add(marksLayer, "Line", UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {0.0f, 1.0f}}, "separator");
            scene().add<scene::UiImage>(made.rule, scene::UiImage{.raycastTarget = false});
            made.label = text(marksLayer, UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {0.0f, 0.0f}}, "", "dim", false, scene::TextAlign::Left,
                              std::round(font * 0.85f));
            marks.push_back(made);
        }
        const MarkView& shown = marks[used++];
        const float x = xOf(mark);
        UiRect& rule = scene().get<UiRect>(shown.rule);
        rule.visible = true;
        rule.offsetMin = {x, 0.0f};
        rule.offsetMax = {x + 1.0f, 0.0f};
        UiRect& label = scene().get<UiRect>(shown.label);
        // A time that would be cut by the edge is left out.
        label.visible = x + font * 3.2f <= namesWidth() + areaWidth + rightPad();
        label.offsetMin = {x + 3.0f, 0.0f};
        label.offsetMax = {x + font * 5.0f, rulerHeight()};
        scene::UiText& written = scene().get<scene::UiText>(shown.label);
        if (std::string value = step < 0.1f ? std::format("{:.2f} s", mark) : std::format("{:.1f} s", mark); written.text != value)
        {
            written.text = std::move(value);
        }
    }
    for (std::size_t index = used; index < marks.size(); ++index)
    {
        scene().get<UiRect>(marks[index].rule).visible = false;
        scene().get<UiRect>(marks[index].label).visible = false;
    }
}

TimelineUi::Pointed TimelineUi::answerTimeline(const ToolsState& state, float duration, bool fitOnDoubleClick)
{
    Pointed pointed;
    const ui::UiWorld& world = panel.world();
    const ui::LaidOutRect* const area = world.canvases().empty() ? nullptr : world.canvases().front().layout.find(timeline);
    if (area == nullptr || areaWidth <= 16.0f)
    {
        return pointed;
    }
    const ui::UiInput& input = panel.input();
    const float left = area->min.x + namesWidth();
    const bool down = panel.hovered() && input.pointer.y >= area->min.y && input.pointer.y <= area->max.y;
    pointed.inside = down && input.pointer.x >= left && input.pointer.x <= left + areaWidth;
    pointed.names = down && input.pointer.x >= area->min.x && input.pointer.x < left && input.pointer.y > area->min.y + rulerHeight();
    pointed.ruler = pointed.inside && input.pointer.y <= area->min.y + rulerHeight();
    pointed.across = std::clamp((input.pointer.x - left) / areaWidth, 0.0f, 1.0f);
    float span = end - begin;
    if (pointed.inside && input.wheel != 0.0f && state.input.ctrl())
    {
        // Around the pointer, no closer than a few hundredths of a second across the width.
        const float at = begin + pointed.across * span;
        span = std::clamp(span * std::pow(0.8f, input.wheel), std::min(0.05f, duration), duration);
        begin = std::clamp(at - pointed.across * span, 0.0f, duration - span);
    }
    else if (pointed.inside && input.wheel != 0.0f && state.input.shift())
    {
        begin = std::clamp(begin - input.wheel * span * 0.1f, 0.0f, duration - span);
    }
    if (pointed.inside && state.input.down(Mouse::Middle))
    {
        const float units = panel.unitsOf(math::Vec2(1.0f, 0.0f)).x - panel.unitsOf(math::Vec2(0.0f, 0.0f)).x;
        begin = std::clamp(begin - state.input.mouseDelta().x * units / areaWidth * span, 0.0f, duration - span);
    }
    if (fitOnDoubleClick && pointed.inside && state.input.doubleClicked(Mouse::Left))
    {
        begin = 0.0f;
        span = duration;
    }
    end = begin + span;
    const bool entire = begin <= 0.0f && end >= duration;
    visibleBegin = entire ? 0.0f : begin;
    visibleEnd = entire ? 0.0f : end;
    pointed.seconds = begin + pointed.across * span;
    return pointed;
}

} // namespace devex::tools::detail
