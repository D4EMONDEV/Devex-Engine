// The OpenGL renderer: its shaders translated for OpenGL ES 3.0 and OpenGL 3.3, and the 2D scene with its interface, the
// sprites under the 2D lights and the lit meshes drawn as Vulkan draws them, with OpenGL 3.3 and with OpenGL ES 3.0 where the driver of the computer
// offers it.
#include "BlendShapeScene.hpp"
#include "LightScenes.hpp"
#include "RenderComparison.hpp"
#include "ShapeScene.hpp"
#include "SurfaceScene.hpp"
#include "render/opengl/GlShaders.hpp"

#include <devex/asset/import/ShaderFile.hpp>
#include <devex/platform/Platform.hpp>
#include <devex/render/Renderer.hpp>


#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <optional>
#include <string>
#include <string_view>

namespace {

using namespace devex::test;

// Whether a window blends its interface in the colours of the display: one that does not keep sRGB, as lavapipe's
// without a screen or OpenGL's on NVIDIA, takes the colours of the interface encoded and blends them as a browser does.
// Over the red quarter, 70% of the panel's blue leaves a red of 139 so, of 163 as light.
[[nodiscard]] bool blendsInDisplaySpace(const devex::render::CapturedImage& window)
{
    return window.rgba[(std::size_t{75} * window.width + 115) * 4] < 151;
}

// The image without the rounded panel of the interface, the one part blended over others.
[[nodiscard]] devex::render::CapturedImage withoutPanel(devex::render::CapturedImage image)
{
    for (std::uint32_t y = 29; y < 92; ++y)
    {
        std::fill_n(image.rgba.begin() + static_cast<std::ptrdiff_t>((std::size_t{y} * image.width + 29) * 4), 103 * 4,
                    std::uint8_t{0});
    }
    return image;
}

// Whether the image of OpenGL is that of Vulkan, but for a few pixels along the edges, where the two may round a
// coverage differently.
void checkLikeVulkan(const devex::render::CapturedImage& vulkan, const devex::render::CapturedImage& openGl)
{
    REQUIRE(openGl.width == vulkan.width);
    REQUIRE(openGl.height == vulkan.height);
    REQUIRE(openGl.rgba.size() == vulkan.rgba.size());
    // Two windows that keep their colours differently blend the panel differently, as they should.
    const bool blendApart = blendsInDisplaySpace(vulkan) != blendsInDisplaySpace(openGl);
    const Difference difference = blendApart ? compare(withoutPanel(vulkan), withoutPanel(openGl), 6) : compare(vulkan, openGl, 6);
    INFO(std::format("{} channels differ, {:.2f} on average{}", difference.channels, difference.mean,
                     blendApart ? ", out of the panel one window blends in the colours of the display" : ""));
    CHECK(difference.channels < vulkan.rgba.size() / 200);
    CHECK(difference.mean < 1.0);
    // The environment shows through in a corner, exposed and encoded as the display shows it.
    const std::size_t corner = (std::size_t{230} * vulkan.width + 310) * 4;
    CHECK(openGl.rgba[corner + 2] > openGl.rgba[corner]);
}

// Why OpenGL ES cannot be had on this computer, or nothing when it can.
[[nodiscard]] std::optional<std::string> withoutOpenGlEs()
{
    auto platform = devex::platform::Platform::create();
    REQUIRE(platform.has_value());
    auto window = platform->createWindow({.width = 64, .height = 64, .openGl = true, .hidden = true});
    REQUIRE(window.has_value());
    auto renderer =
        devex::render::Renderer::create(*platform, *window, {.validation = false, .api = devex::render::RenderApi::OpenGl, .openGlEs = true});
    return renderer ? std::nullopt : std::optional(std::format("{}", renderer.error()));
}

// Whether the lit meshes of OpenGL are those of Vulkan, but for a few pixels along the edges and in the filtered shadows.
void checkMeshesLikeVulkan(const devex::render::CapturedImage& vulkan, const devex::render::CapturedImage& openGl)
{
    REQUIRE(openGl.rgba.size() == vulkan.rgba.size());
    const Difference difference = compare(vulkan, openGl, 8);
    INFO(std::format("{} channels differ, {:.2f} on average", difference.channels, difference.mean));
    CHECK(difference.channels < vulkan.rgba.size() / 100);
    CHECK(difference.mean < 1.5);
}

// Whether the sprites under the 2D lights are lit as Vulkan lights them, but for a few pixels along the edges of the
// shadows, where the two may round differently.
void checkLights2DLikeVulkan(const devex::render::CapturedImage& vulkan, const devex::render::CapturedImage& openGl)
{
    REQUIRE(openGl.rgba.size() == vulkan.rgba.size());
    const Difference difference = compare(vulkan, openGl, 6);
    INFO(std::format("{} channels differ, {:.2f} on average", difference.channels, difference.mean));
    CHECK(difference.channels < vulkan.rgba.size() / 200);
    CHECK(difference.mean < 1.0);
}

} // namespace

TEST_CASE("Every shader of OpenGL is translated for OpenGL ES 3.0 and OpenGL 3.3", "[render][opengl]")
{
    for (const std::string_view entry : {"skyVertex", "skyFragment", "spriteVertex", "spriteFragment", "uiVertex", "uiFragment", "meshVertex",
                                         "skinnedVertex", "meshFragment", "shadowVertex", "skinnedShadowVertex", "shadowFragment", "bakeVertex",
                                         "equirectangularToCube", "prefilterSpecular", "irradiance", "brdfTable", "luminanceFragment", "particleVertex",
                                         "particleFragment", "ribbonVertex", "ribbonFragment",
                                         "groundVertex", "groundFragment", "groundShadowVertex", "groundShadowFragment", "grassVertex",
                                         "grassFragment", "blitVertex", "blitFragment",
                                         "tonemapVertex", "tonemapFragment", "layeredMeshVertex", "layeredSkinnedVertex",
                                         "layeredFragment", "fewLayeredFragment"})
    {
        INFO(entry);
        CHECK(devex::render::opengl::shaderSource(entry, true).starts_with("#version 300 es"));
        CHECK(devex::render::opengl::shaderSource(entry, false).starts_with("#version 330"));
    }
    // GLSL ES links what the vertex stage gives the fragment stage by name, which the build makes the same.
    CHECK(devex::render::opengl::shaderSource("spriteVertex", true).find(" devex_varying0;") != std::string_view::npos);
    CHECK(devex::render::opengl::shaderSource("spriteFragment", true).find(" devex_varying0;") != std::string_view::npos);
    CHECK(devex::render::opengl::shaderSource("nothing", true).empty());
    // As many textures as OpenGL ES 3.0 promises a fragment shader, where it has no more: the smaller of the two.
    const auto samplers = [](std::string_view entry) {
        const std::string_view source = devex::render::opengl::shaderSource(entry, true);
        std::size_t count = 0;
        for (std::size_t at = source.find("uniform highp sampler"); at != std::string_view::npos; at = source.find("uniform highp sampler", at + 1))
        {
            ++count;
        }
        return count;
    };
    CHECK(samplers("fewLayeredFragment") <= 16);
    CHECK(samplers("layeredFragment") <= 22);
    CHECK(samplers("meshFragment") <= 16);
}

TEST_CASE("OpenGL shows the details of surfaces as Vulkan does", "[render][gpu][opengl][surface]")
{
    const std::vector<devex::asset::MaterialData> materials = devex::test::surfaceMaterials();
    const devex::test::SurfaceWall vulkan = devex::test::drawSurfaces(devex::render::RenderApi::Vulkan, materials);
    const devex::test::SurfaceWall openGl = devex::test::drawSurfaces(devex::render::RenderApi::OpenGl, materials);
    devex::test::checkSurfaces(openGl);
    devex::test::checkSameSurfaces(vulkan, openGl);
    if (!withoutOpenGlEs())
    {
        const devex::test::SurfaceWall es = devex::test::drawSurfaces(devex::render::RenderApi::OpenGl, materials, true);
        devex::test::checkSurfaces(es);
        devex::test::checkSameSurfaces(vulkan, es);
        // Where a fragment shader reads sixteen textures alone, what is behind a surface is bent without knowing how far it lies,
        // and nothing fades where surfaces meet.
        const devex::test::SurfaceWall few = devex::test::drawSurfaces(devex::render::RenderApi::OpenGl, materials, true, 16);
        devex::test::checkSameSurfaces(vulkan, few,
                                       {devex::test::Shown::Bent, devex::test::Shown::BentAway, devex::test::Shown::Frosted, devex::test::Shown::Near});
        CHECK(few.difference(devex::test::Shown::Bent, devex::test::Shown::Glass) > 10.0f);
    }
}

TEST_CASE("The shaders of a project do with OpenGL what the details of surfaces do, and read the screen", "[render][gpu][opengl][shader][surface]")
{
    if (!devex::asset::translatesGlsl())
    {
        SKIP("this build does not translate shaders into GLSL");
    }
    const std::array shaders{compiledForEveryApi(coatedShader, "coated.dvxshader"),   compiledForEveryApi(brushedShader, "brushed.dvxshader"),
                             compiledForEveryApi(leafShader, "leaf.dvxshader"),       compiledForEveryApi(paintedShader, "painted.dvxshader"),
                             compiledForEveryApi(secondShader, "second.dvxshader"), compiledForEveryApi(behindShader, "behind.dvxshader")};
    checkSurfaceShaders(devex::render::RenderApi::OpenGl, shaders);
    if (!withoutOpenGlEs())
    {
        checkSurfaceShaders(devex::render::RenderApi::OpenGl, shaders, true, 16);
    }
}

TEST_CASE("OpenGL draws a 2D scene and its interface as Vulkan does", "[render][gpu][opengl]")
{
    const ErrorCapture capture;
    const devex::render::CapturedImage vulkan = drawScene(devex::render::RenderApi::Vulkan);
    const devex::render::CapturedImage openGl = drawScene(devex::render::RenderApi::OpenGl);
    checkLikeVulkan(vulkan, openGl);

    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("OpenGL ES 3.0 draws the same 2D scene, where the computer offers it", "[render][gpu][opengl]")
{
    // A driver without OpenGL ES on a computer has nothing to compare.
    if (const std::optional<std::string> missing = withoutOpenGlEs())
    {
        SKIP(*missing);
    }
    const ErrorCapture capture;
    const devex::render::CapturedImage vulkan = drawScene(devex::render::RenderApi::Vulkan);
    const devex::render::CapturedImage openGlEs = drawScene(devex::render::RenderApi::OpenGl, true);
    checkLikeVulkan(vulkan, openGlEs);

    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("OpenGL shows a mesh given other vertices as one made with them", "[render][gpu][opengl][blendshapes]")
{
    devex::test::checkBlendShapes(devex::render::RenderApi::OpenGl);
}

TEST_CASE("OpenGL ES 3.0 shows a mesh given other vertices as one made with them, where the computer offers it", "[render][gpu][opengl][blendshapes]")
{
    if (const std::optional<std::string> missing = withoutOpenGlEs())
    {
        SKIP(*missing);
    }
    devex::test::checkBlendShapes(devex::render::RenderApi::OpenGl, true);
}

TEST_CASE("OpenGL starts the shadows of local lights at the foot of what casts them", "[render][gpu][opengl][shadow]")
{
    devex::test::checkContact(devex::render::RenderApi::OpenGl);
}

TEST_CASE("OpenGL shades what stands behind glass as much as the glass stops", "[render][gpu][opengl][shadow]")
{
    devex::test::checkGlass(devex::render::RenderApi::OpenGl, false);
}

TEST_CASE("OpenGL draws lit meshes, their decals, their shadows, the fog and particles as Vulkan does", "[render][gpu][opengl]")
{
    const ErrorCapture capture;
    const devex::render::CapturedImage vulkan = drawMeshes(devex::render::RenderApi::Vulkan);
    const devex::render::CapturedImage openGl = drawMeshes(devex::render::RenderApi::OpenGl);
    checkMeshesLikeVulkan(vulkan, openGl);

    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("OpenGL ES 3.0 draws the same lit meshes, decals and particles, where the computer offers it", "[render][gpu][opengl]")
{
    if (const std::optional<std::string> missing = withoutOpenGlEs())
    {
        SKIP(*missing);
    }
    const ErrorCapture capture;
    const devex::render::CapturedImage vulkan = drawMeshes(devex::render::RenderApi::Vulkan);
    const devex::render::CapturedImage openGlEs = drawMeshes(devex::render::RenderApi::OpenGl, false, false, 1.0f, true, true, true);
    checkMeshesLikeVulkan(vulkan, openGlEs);

    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("A scene stretched in a rectangle of the window, its pixels squares, is shown by OpenGL as by Vulkan", "[render][gpu][opengl]")
{
    const ErrorCapture capture;
    // Pixel art at a quarter of the size of its rectangle, black bars around.
    const devex::render::RenderStretch stretch{.output = devex::math::Vec4{40.0f, 20.0f, 240.0f, 180.0f}, .sceneSize = {60, 45}, .nearest = true};
    const devex::render::CapturedImage vulkan = drawMeshes(devex::render::RenderApi::Vulkan, false, false, 1.0f, true, true, false, stretch);
    const devex::render::CapturedImage other = drawMeshes(devex::render::RenderApi::OpenGl, false, false, 1.0f, true, true, false, stretch);
    REQUIRE(other.rgba.size() == vulkan.rgba.size());
    // Each pixel of the scene covers sixteen of the window: what rounds apart in the scene shows sixteen times.
    const Difference apart = compare(vulkan, other, 8);
    INFO(std::format("{} channels differ, {:.2f} on average", apart.channels, apart.mean));
    CHECK(apart.channels < vulkan.rgba.size() / 15);
    CHECK(apart.mean < 4.0);
    // Black around the rectangle, the scene inside it.
    for (const devex::render::CapturedImage* image : {&vulkan, &other})
    {
        const std::size_t bar = (std::size_t{120} * image->width + 20) * 4;
        CHECK(image->rgba[bar] == 0);
        CHECK(image->rgba[bar + 1] == 0);
        CHECK(image->rgba[bar + 2] == 0);
        const std::size_t top = (std::size_t{10} * image->width + 160) * 4;
        CHECK(image->rgba[top + 2] == 0);
        const std::size_t inside = (std::size_t{120} * image->width + 160) * 4;
        CHECK(int{image->rgba[inside]} + image->rgba[inside + 1] + image->rgba[inside + 2] > 0);
    }

    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("The clear colour shows as it is where nothing is drawn, and FXAA smooths the edges, by OpenGL as by Vulkan", "[render][gpu][opengl]")
{
    const ErrorCapture capture;
    // A colour of the display, in its light: 124, 170, 203 once encoded.
    const devex::math::Vec3 clear{0.2f, 0.4f, 0.6f};
    const devex::render::CapturedImage vulkan = drawMeshes(devex::render::RenderApi::Vulkan, false, false, 1.0f, true, true, false, {}, clear, true);
    const devex::render::CapturedImage other = drawMeshes(devex::render::RenderApi::OpenGl, false, false, 1.0f, true, true, false, {}, clear, true);
    REQUIRE(other.rgba.size() == vulkan.rgba.size());
    const Difference apart = compare(vulkan, other, 8);
    INFO(std::format("{} channels differ, {:.2f} on average", apart.channels, apart.mean));
    CHECK(apart.channels < vulkan.rgba.size() / 50);
    CHECK(apart.mean < 2.0);
    for (const devex::render::CapturedImage* image : {&vulkan, &other})
    {
        // The top corner, where only the sky was above the horizon, shows the colour exactly.
        const std::size_t corner = (std::size_t{10} * image->width + 310) * 4;
        CHECK(std::abs(int{image->rgba[corner]} - 124) <= 2);
        CHECK(std::abs(int{image->rgba[corner + 1]} - 170) <= 2);
        CHECK(std::abs(int{image->rgba[corner + 2]} - 203) <= 2);
    }

    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("The clear colour stays as it is through the temporal antialiasing, and FXAA touches only the edges", "[render][gpu]")
{
    const ErrorCapture capture;
    const devex::math::Vec3 clear{0.2f, 0.4f, 0.6f};
    const devex::render::CapturedImage temporal =
        drawMeshes(devex::render::RenderApi::Vulkan, true, false, 1.0f, true, true, false, {}, clear, false);
    // The top corner, where only the sky was above the horizon.
    const std::size_t corner = (std::size_t{10} * temporal.width + 310) * 4;
    CHECK(std::abs(int{temporal.rgba[corner]} - 124) <= 2);
    CHECK(std::abs(int{temporal.rgba[corner + 1]} - 170) <= 2);
    CHECK(std::abs(int{temporal.rgba[corner + 2]} - 203) <= 2);

    // FXAA blends the pixels of the edges, and leaves the rest of the image.
    const devex::render::CapturedImage sharp = drawMeshes(devex::render::RenderApi::Vulkan, false, false, 1.0f, false, false, false, {}, clear, false);
    const devex::render::CapturedImage smooth = drawMeshes(devex::render::RenderApi::Vulkan, false, false, 1.0f, false, false, false, {}, clear, true);
    const Difference changed = compare(sharp, smooth, 2);
    INFO(std::format("{} channels changed, {:.2f} on average", changed.channels, changed.mean));
    CHECK(changed.channels > 0);
    CHECK(changed.channels < sharp.rgba.size() / 10);

    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("OpenGL resolves the temporal antialiasing and the bloom as Vulkan does", "[render][gpu][opengl]")
{
    const ErrorCapture capture;
    const devex::render::CapturedImage vulkan = drawMeshes(devex::render::RenderApi::Vulkan, true);
    const devex::render::CapturedImage openGl = drawMeshes(devex::render::RenderApi::OpenGl, true);
    checkMeshesLikeVulkan(vulkan, openGl);

    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("OpenGL draws the depth of field, the motion blur and the table of colours as Vulkan does", "[render][gpu][opengl]")
{
    const ErrorCapture capture;
    const devex::render::CapturedImage vulkan = drawMeshes(devex::render::RenderApi::Vulkan, false, true);
    const devex::render::CapturedImage openGl = drawMeshes(devex::render::RenderApi::OpenGl, false, true);
    checkMeshesLikeVulkan(vulkan, openGl);

    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("OpenGL ES 3.0 draws the same effects after the light, where the computer offers it", "[render][gpu][opengl]")
{
    if (const std::optional<std::string> missing = withoutOpenGlEs())
    {
        SKIP(*missing);
    }
    const ErrorCapture capture;
    const devex::render::CapturedImage temporalVulkan = drawMeshes(devex::render::RenderApi::Vulkan, true);
    const devex::render::CapturedImage temporalEs = drawMeshes(devex::render::RenderApi::OpenGl, true, false, 1.0f, true, true, true);
    checkMeshesLikeVulkan(temporalVulkan, temporalEs);
    const devex::render::CapturedImage lensVulkan = drawMeshes(devex::render::RenderApi::Vulkan, false, true);
    const devex::render::CapturedImage lensEs = drawMeshes(devex::render::RenderApi::OpenGl, false, true, 1.0f, true, true, true);
    checkMeshesLikeVulkan(lensVulkan, lensEs);

    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("OpenGL lights sprites with the 2D lights, their shadows and the local lights as Vulkan does", "[render][gpu][opengl]")
{
    const ErrorCapture capture;
    const devex::render::CapturedImage vulkan = drawLights2D(devex::render::RenderApi::Vulkan);
    const devex::render::CapturedImage openGl = drawLights2D(devex::render::RenderApi::OpenGl);
    checkLights2DLikeVulkan(vulkan, openGl);

    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("OpenGL ES 3.0 lights the same sprites, where the computer offers it", "[render][gpu][opengl]")
{
    if (const std::optional<std::string> missing = withoutOpenGlEs())
    {
        SKIP(*missing);
    }
    const ErrorCapture capture;
    const devex::render::CapturedImage vulkan = drawLights2D(devex::render::RenderApi::Vulkan);
    const devex::render::CapturedImage openGlEs = drawLights2D(devex::render::RenderApi::OpenGl, true);
    checkLights2DLikeVulkan(vulkan, openGlEs);

    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("OpenGL draws terrains, their layers, their shadows and their grass as Vulkan does", "[render][gpu][opengl]")
{
    const ErrorCapture capture;
    const devex::render::CapturedImage vulkan = drawTerrain(devex::render::RenderApi::Vulkan);
    const devex::render::CapturedImage openGl = drawTerrain(devex::render::RenderApi::OpenGl);
    checkMeshesLikeVulkan(vulkan, openGl);

    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("OpenGL ES 3.0 draws the same terrains, where the computer offers it", "[render][gpu][opengl]")
{
    if (const std::optional<std::string> missing = withoutOpenGlEs())
    {
        SKIP(*missing);
    }
    const ErrorCapture capture;
    const devex::render::CapturedImage vulkan = drawTerrain(devex::render::RenderApi::Vulkan);
    const devex::render::CapturedImage openGlEs = drawTerrain(devex::render::RenderApi::OpenGl, true);
    checkMeshesLikeVulkan(vulkan, openGlEs);

    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("OpenGL draws meshes with the spatial shaders of a project as Vulkan does", "[render][gpu][opengl][shader]")
{
    if (!devex::asset::translatesGlsl())
    {
        SKIP("this build does not translate shaders into GLSL");
    }
    const std::array shaders{compiledForEveryApi(R"(shader_type spatial;
uniform float3 tint : source_color = float3(1.0, 0.6, 0.3);
uniform sampler2D pattern;
void fragment() { ALBEDO = tint * texture(pattern, UV).rgb; ROUGHNESS = 0.4; METALLIC = 0.2; }
void light() { DIFFUSE_LIGHT += saturate(dot(NORMAL, LIGHT)) * ATTENUATION * LIGHT_COLOR / PI; }
)",
                                                   "lit.dvxshader"),
                             compiledForEveryApi(R"(shader_type spatial;
render_mode unshaded;
uniform float3 color : source_color = float3(0.2, 0.8, 0.4);
void vertex() { VERTEX += NORMAL * 0.1 * sin(VERTEX.y * 8.0); }
void fragment() { ALBEDO = color * (0.5 + 0.5 * NORMAL.y); }
)",
                                               "bent.dvxshader"),
                             compiledForEveryApi(R"(shader_type spatial;
uniform sampler2D mask : hint_default_white;
void fragment() { ALBEDO = float3(0.8, 0.8, 0.85); ALPHA = texture(mask, UV).r; ALPHA_SCISSOR_THRESHOLD = 0.5; }
)",
                                               "cutout.dvxshader")};
    const ErrorCapture capture;
    const devex::render::CapturedImage vulkan = drawShaded(devex::render::RenderApi::Vulkan, shaders);
    const devex::render::CapturedImage openGl = drawShaded(devex::render::RenderApi::OpenGl, shaders);
    checkMeshesLikeVulkan(vulkan, openGl);
    if (const std::optional<std::string> missing = withoutOpenGlEs(); !missing)
    {
        checkMeshesLikeVulkan(vulkan, drawShaded(devex::render::RenderApi::OpenGl, shaders, true));
    }
    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("OpenGL draws sprites with the canvas_item shaders of a project, and lit sprites, as Vulkan does",
          "[render][gpu][opengl][shader]")
{
    if (!devex::asset::translatesGlsl())
    {
        SKIP("this build does not translate shaders into GLSL");
    }
    const devex::asset::ShaderData shader = compiledForEveryApi(R"(shader_type canvas_item;
uniform float3 tint : source_color = float3(1.0, 0.5, 0.2);
instance uniform float amount = 0.5;
void vertex() { VERTEX.x += VERTEX.y * 0.2; }
void fragment()
{
    const float4 base = texture(TEXTURE, UV);
    COLOR.rgb = lerp(COLOR.rgb, tint * base.rgb, amount) * (TEXTURE_PIXEL_SIZE.x > 0.25 ? 1.0 : 0.5);
    if (UV.x > 0.5)
    {
        COLOR.rgb *= texture(TEXTURE, UV.yx).rgb;
    }
    NORMAL_MAP = float3(0.7, 0.5, 1.0);
}
)",
                                                                "tinted.dvxshader");
    const ErrorCapture capture;
    const devex::render::CapturedImage vulkan = drawShadedSprites(devex::render::RenderApi::Vulkan, shader);
    const devex::render::CapturedImage openGl = drawShadedSprites(devex::render::RenderApi::OpenGl, shader);
    checkMeshesLikeVulkan(vulkan, openGl);
    if (const std::optional<std::string> missing = withoutOpenGlEs(); !missing)
    {
        checkMeshesLikeVulkan(vulkan, drawShadedSprites(devex::render::RenderApi::OpenGl, shader, true));
    }
    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("OpenGL draws lines, polygons and the blends of sprites as Vulkan does", "[render][gpu][opengl][shapes]")
{
    if (!devex::asset::translatesGlsl())
    {
        SKIP("this build does not translate shaders into GLSL");
    }
    const devex::asset::ShaderData shader = compiledForEveryApi(shapeShader, "multiplied.dvxshader");
    const ErrorCapture capture;
    const devex::render::CapturedImage vulkan = drawShapes(devex::render::RenderApi::Vulkan, shader);
    // What each way to blend leaves of the grey behind it, 0.5, for a colour of 0.4, 0.2, 0.1 that covers half of it, which
    // the tint of the canvas takes to 0.36, 0.18, 0.09 except where it multiplies.
    const auto shown = [&vulkan](int index, int channel) {
        const std::size_t x = static_cast<std::size_t>(160 - 120 + 60 * index);
        const float value = static_cast<float>(vulkan.rgba[(std::size_t{32} * vulkan.width + x) * 4 + static_cast<std::size_t>(channel)]) / 255.0f;
        return value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
    };
    const auto near = [](float value, float expected) { return std::abs(value - expected) < 0.012f; };
    CHECK(near(shown(0, 0), 0.25f + 0.18f));
    CHECK(near(shown(1, 0), 0.5f + 0.18f));
    CHECK(near(shown(2, 0), 0.5f - 0.18f));
    CHECK(near(shown(3, 0), 0.5f * (0.5f + 0.2f)));
    CHECK(near(shown(3, 2), 0.5f * (0.5f + 0.05f)));
    CHECK(near(shown(4, 1), 0.25f + 0.09f));

    const auto check = [&vulkan](const devex::render::CapturedImage& openGl) {
        REQUIRE(openGl.rgba.size() == vulkan.rgba.size());
        const Difference difference = compare(vulkan, openGl, 6);
        INFO(std::format("{} channels differ, {:.2f} on average", difference.channels, difference.mean));
        CHECK(difference.channels < vulkan.rgba.size() / 100);
        CHECK(difference.mean < 1.0);
    };
    check(drawShapes(devex::render::RenderApi::OpenGl, shader));
    if (const std::optional<std::string> missing = withoutOpenGlEs(); !missing)
    {
        check(drawShapes(devex::render::RenderApi::OpenGl, shader, true));
    }
    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("OpenGL draws the sky and particles with the shaders of a project, and lights the scene with that sky, as Vulkan does",
          "[render][gpu][opengl][shader]")
{
    if (!devex::asset::translatesGlsl())
    {
        SKIP("this build does not translate shaders into GLSL");
    }
    const devex::asset::ShaderData sky = compiledForEveryApi(R"(shader_type sky;
uniform float3 top : source_color = float3(0.2, 0.4, 0.9);
uniform float3 bottom : source_color = float3(0.8, 0.6, 0.4);
void sky()
{
    COLOR = lerp(bottom, top, saturate(EYEDIR.y * 0.5 + 0.5)) + float3(0.3, 0.0, 0.0) * step(0.5, SKY_COORDS.x);
    if (!AT_CUBEMAP_PASS && LIGHT0_ENABLED)
    {
        COLOR += LIGHT0_COLOR * 4.0 * step(0.995, dot(EYEDIR, LIGHT0_DIRECTION));
    }
}
)",
                                                             "gradient.dvxshader");
    const devex::asset::ShaderData particles = compiledForEveryApi(R"(shader_type particles;
render_mode blend_add;
uniform float3 glow : source_color = float3(1.0, 0.6, 0.2);
void vertex() { VERTEX.y += 0.1 * float(INSTANCE_ID % 2u); }
void fragment() { COLOR.rgb *= glow * (0.5 + 0.5 * PARTICLE_SIZE); }
)",
                                                                   "embers.dvxshader");
    const ErrorCapture capture;
    const devex::render::CapturedImage vulkan = drawShadedSky(devex::render::RenderApi::Vulkan, sky, particles);
    const devex::render::CapturedImage openGl = drawShadedSky(devex::render::RenderApi::OpenGl, sky, particles);
    checkMeshesLikeVulkan(vulkan, openGl);
    if (const std::optional<std::string> missing = withoutOpenGlEs(); !missing)
    {
        checkMeshesLikeVulkan(vulkan, drawShadedSky(devex::render::RenderApi::OpenGl, sky, particles, true));
    }
    for (const std::string& error : capture.errors())
    {
        UNSCOPED_INFO(error);
    }
    CHECK(capture.errors().empty());
}

TEST_CASE("A machine with Vulkan 1.3 draws its games with Vulkan, chosen before any window", "[render][gpu]")
{
    auto platform = devex::platform::Platform::create();
    REQUIRE(platform.has_value());
    CHECK(devex::render::Renderer::chooseApi(*platform, true) == devex::render::RenderApi::Vulkan);
    CHECK(devex::render::Renderer::chooseApi(*platform, false) == devex::render::RenderApi::Vulkan);
}
