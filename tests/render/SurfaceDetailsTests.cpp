#include "SurfaceScene.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace devex;
using test::Shown;

TEST_CASE("The shaders of a project do what the details of surfaces do, and read the screen", "[render][gpu][shader][surface]")
{
    const std::array shaders{test::compiledForEveryApi(test::coatedShader, "coated.dvxshader"),
                             test::compiledForEveryApi(test::brushedShader, "brushed.dvxshader"),
                             test::compiledForEveryApi(test::leafShader, "leaf.dvxshader"),
                             test::compiledForEveryApi(test::paintedShader, "painted.dvxshader"),
                             test::compiledForEveryApi(test::secondShader, "second.dvxshader"),
                             test::compiledForEveryApi(test::behindShader, "behind.dvxshader")};
    CHECK(shaders.back().transparent);
    test::checkSurfaceShaders(render::RenderApi::Vulkan, shaders);
}

TEST_CASE("The details of a surface show beside the plain one", "[render][gpu][surface]")
{
    const std::vector<asset::MaterialData> materials = test::surfaceMaterials();
    const test::SurfaceWall wall = test::drawSurfaces(render::RenderApi::Vulkan, materials);
    for (const std::string& error : wall.errors)
    {
        UNSCOPED_INFO(error);
    }
    CHECK(wall.errors.empty());
    test::checkSurfaces(wall);
}
