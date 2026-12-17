#include "LightScenes.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("The shadows of a light that has a size soften as they leave what casts them", "[render][gpu][shadow]")
{
    devex::test::checkSoftness(devex::render::RenderApi::Vulkan);
}

TEST_CASE("The shadow of a local light starts at the foot of what casts it", "[render][gpu][shadow]")
{
    devex::test::checkContact(devex::render::RenderApi::Vulkan);
}

TEST_CASE("Stained glass colours the light that crosses it", "[render][gpu][shadow]")
{
    devex::test::checkGlass(devex::render::RenderApi::Vulkan, true);
}
