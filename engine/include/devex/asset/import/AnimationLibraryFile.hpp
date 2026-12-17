#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/AnimationLibraryData.hpp>
#include <devex/core/Error.hpp>

#include <string>
#include <string_view>

namespace devex::asset {

// The animations written by the editor, a section each followed by those of its tracks. A key is its time, its value, then
// how the value goes to the next key when it is not linear:
//
//     [animations format=1]
//
//     [animation name="open" length=1.2 loop="none" step=0.05]
//
//     [track target="Hinge" field="Transform.rotation"]
//     keys = list(key(0, quat(0, 0, 0, 1), "out_cubic"), key(1.2, quat(0, 0.7071, 0, 0.7071)))
//
//     [track kind="event"]
//     keys = list(key(0.9, "opened"))
//
//     [track kind="audio" target="Hinge"]
//     keys = list(key(0, asset("6f1c2a9e-3b7d-4e21-9a55-0c8d7e4f1b23"), 0.8))
//
//     [track kind="clip" target="Guard"]
//     keys = list(key(0.4, asset("b41e7c02-9d3a-4f6e-8c11-5a2e9b7d0f44"), 0.2))
//
// The third value of a sound is its volume, and that of a clip its fade in seconds. A clip may also be the name of an
// animation, for another AnimationPlayer.
[[nodiscard]] DEVEX_API core::Result<AnimationLibraryData> parseAnimationLibraryFile(std::string_view text);
[[nodiscard]] DEVEX_API std::string writeAnimationLibraryFile(const AnimationLibraryData& library);

} // namespace devex::asset
