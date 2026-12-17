#include "BlendShapeScene.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace devex;

TEST_CASE("A mesh given other vertices shows as one made with them, its shadow and its skin included", "[render][gpu][blendshapes]")
{
    test::checkBlendShapes(render::RenderApi::Vulkan);
}
