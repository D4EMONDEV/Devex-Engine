#pragma once

// A timeline of the Animation panel: a ruler over tracks that scroll under it, zoomed and slid as the one of Godot, and the
// head that says where the animation is. The clips of an Animator and the animations of an AnimationPlayer are shown on it.
#include "FormUi.hpp"
#include "ToolsState.hpp"

#include <string>
#include <vector>

namespace devex::tools::detail {

[[nodiscard]] std::string formatSeconds(float seconds);

struct TimelineUi : FormUi
{
    explicit TimelineUi(std::uint32_t surface);

    // A mark of the ruler: its line down the tracks, and its time.
    struct MarkView
    {
        scene::Entity rule;
        scene::Entity label;
    };

    scene::Entity timeline;
    scene::Entity marksLayer;
    scene::Entity tracks;
    scene::Entity trackRows;
    scene::Entity playhead;
    std::vector<MarkView> marks;
    // The room of the names of the tracks at their left, in letters.
    float nameLetters = 9.0f;
    // What is in view, in seconds; both zero for all of it.
    float visibleBegin = 0.0f;
    float visibleEnd = 0.0f;
    // The same as the last layout took it, and how wide the tracks are.
    float begin = 0.0f;
    float end = 1.0f;
    float areaWidth = 1.0f;

    [[nodiscard]] float margin() const noexcept;
    [[nodiscard]] float barHeight() const noexcept;
    [[nodiscard]] float rulerHeight() const noexcept;
    [[nodiscard]] float rowHeight() const noexcept;
    [[nodiscard]] float namesWidth() const noexcept;
    [[nodiscard]] float rightPad() const noexcept;

    // Empties the panel, to build it again.
    void clearPanel();
    // The timeline from `top` to the bottom of the panel.
    void buildTimeline(float top);
    // The rows of the tracks, gone to be made again.
    void clearRows();
    // Where the keys of a row stand, between the names and the edge.
    [[nodiscard]] scene::UiRect keysArea() const;

    // Before the update of the panel: what is in view of `duration`, the ruler, and the head at a time.
    void layoutTimeline(const ToolsState& state, float duration, float time);
    void layoutRuler();

    // Where the pointer is over the tracks, once the panel is updated.
    struct Pointed
    {
        bool inside = false;
        // Over the ruler rather than the tracks.
        bool ruler = false;
        // Over the names at the left of the tracks.
        bool names = false;
        float across = 0.0f;
        float seconds = 0.0f;
    };
    // Answers the wheel, which zooms with Ctrl and slides with Shift, the middle button, which slides, and, where
    // `fitOnDoubleClick` says so, a double click, which shows everything again.
    [[nodiscard]] Pointed answerTimeline(const ToolsState& state, float duration, bool fitOnDoubleClick);
    // Where a time stands across the panel, in its units.
    [[nodiscard]] float xOf(float seconds) const noexcept;
};

} // namespace devex::tools::detail
