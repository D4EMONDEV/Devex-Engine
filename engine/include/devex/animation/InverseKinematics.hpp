#pragma once

#include <devex/core/Export.hpp>

#include <devex/math/Math.hpp>
#include <devex/scene/Entity.hpp>
#include <devex/scene/Scene.hpp>

#include <span>
#include <vector>

// The bones that reach for something: see scene/IkComponents.hpp.
namespace devex::animation {

// Turns the bones of every TwoBoneIk, ChainIk and LookAtIk of the scene, by their order, in the world transforms: theirs and
// those of what is under them. World transforms must be up to date, and are again as the scene says with
// Scene::updateTransforms. `seconds` is how long the frame lasts, for what takes time to turn; with `settled`, as in the
// editor, it is there already.
DEVEX_API void solveInverseKinematics(scene::Scene& scene, float seconds, bool settled = false);

// The bones a component of the entity turns, from the root to the tip, for what draws them: empty for one that has none or
// is not complete. Two entities for a LookAtIk: the bone, and what it looks at.
[[nodiscard]] DEVEX_API std::vector<scene::Entity> ikBones(const scene::Scene& scene, scene::Entity entity);

// Where the middle and the end of two bones go for their end to reach a target, the middle towards `towards`: the limb is
// straight when the target is too far.
struct DEVEX_API TwoBoneSolution
{
    math::Vec3 middle{0.0f};
    math::Vec3 tip{0.0f};
};
[[nodiscard]] DEVEX_API TwoBoneSolution solveTwoBones(math::Vec3 root, float upper, float lower, math::Vec3 target, math::Vec3 towards) noexcept;

// Moves the points of a chain, its first one held, for its last one to reach a target, the lengths between them kept
// (FABRIK). Stops once it is within the tolerance.
DEVEX_API void solveChain(std::span<math::Vec3> points, math::Vec3 target, int iterations, float tolerance);

} // namespace devex::animation
