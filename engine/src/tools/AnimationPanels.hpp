#pragma once

// The two faces of the Animation panel: the clips of an Animator, in AnimationPanel.cpp, and the animations of an
// AnimationPlayer, in AnimationPlayerPanel.cpp.

namespace devex::render {
struct RenderWorld;
}

namespace devex::scene {
class Scene;
}

namespace devex::tools::detail {

class EditorUiKit;
struct ToolsState;

void updateAnimationPlayerPanel(ToolsState& state, EditorUiKit& kit, scene::Scene& scene);
void renderAnimationPlayerPanel(ToolsState& state, render::RenderWorld& world);

} // namespace devex::tools::detail
