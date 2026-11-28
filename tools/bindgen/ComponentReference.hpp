#pragma once

#include <string>

namespace devex::bindgen {

// The reference of the components of the engine in Markdown, which docs/reference/components.md keeps.
[[nodiscard]] std::string generateComponentReference();

} // namespace devex::bindgen
