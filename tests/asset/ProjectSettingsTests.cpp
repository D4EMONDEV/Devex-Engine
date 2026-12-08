#include <devex/asset/Project.hpp>
#include <devex/asset/ProjectSettings.hpp>
#include <devex/serialization/Text.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

using devex::asset::Project;
using devex::asset::SettingInfo;
using devex::serialization::TextValue;

TEST_CASE("The settings of the engine read and write the project by their paths", "[asset][project][settings]")
{
    Project project;
    // Each setting reads the value of a new project, which fits its kind, and its page shows its last part in words.
    for (const SettingInfo& setting : devex::asset::projectSettings())
    {
        CAPTURE(setting.path);
        CHECK(devex::asset::validSettingPath(setting.path));
        CHECK(devex::asset::settingValueFits(setting, devex::asset::defaultSettingValue(setting)));
        CHECK(devex::asset::isDefaultSetting(project, setting));
        CHECK(devex::asset::findProjectSetting(setting.path) == &setting);
    }
    CHECK(devex::asset::settingLabel("display/window/size/viewport_width") == "Viewport Width");
    CHECK(devex::asset::settingLabel("application/run/max_fps") == "Max FPS");
    CHECK(devex::asset::settingLabel("display/window/vsync/vsync_mode") == "V-Sync Mode");
    CHECK_FALSE(devex::asset::validSettingPath("difficulty"));
    CHECK_FALSE(devex::asset::validSettingPath("game//difficulty"));
    CHECK_FALSE(devex::asset::validSettingPath("game/diff iculty"));

    // A value of its kind changes the field behind it, and the page can bring it back.
    REQUIRE(devex::asset::setProjectSetting(project, "display/window/size/mode", TextValue(std::string("exclusive_fullscreen"))));
    CHECK(project.window.fullscreen);
    CHECK(project.window.exclusiveFullscreen);
    REQUIRE(devex::asset::setProjectSetting(project, "physics/3d/default_gravity",
                                            devex::serialization::makeCall("vec3", {TextValue(0.0), TextValue(-20.0), TextValue(0.0)})));
    CHECK(project.physics.gravity.y == -20.0f);
    REQUIRE(devex::asset::setProjectSetting(project, "application/run/max_fps", TextValue(std::int64_t{144})));
    CHECK(project.window.maxFrameRate == 144);
    const SettingInfo* const mode = devex::asset::findProjectSetting("display/window/size/mode");
    REQUIRE(mode != nullptr);
    CHECK_FALSE(devex::asset::isDefaultSetting(project, *mode));
    devex::asset::resetProjectSetting(project, *mode);
    CHECK_FALSE(project.window.fullscreen);
    CHECK(devex::asset::isDefaultSetting(project, *mode));

    // A value of another kind, or a word that is not a choice, changes nothing.
    CHECK_FALSE(devex::asset::setProjectSetting(project, "display/window/size/mode", TextValue(std::string("floating"))));
    CHECK_FALSE(devex::asset::setProjectSetting(project, "application/run/max_fps", TextValue(std::string("fast"))));
    CHECK(project.window.maxFrameRate == 144);
    CHECK_FALSE(devex::asset::setProjectSetting(project, "nothing", TextValue(true)));
}

TEST_CASE("A project keeps the settings it adds and the values settings take on platforms", "[asset][project][settings]")
{
    Project project;
    project.name = "Settings";
    project.file = "settings.dvxproj";
    // A path the engine does not know is a setting of the project, which its code reads by it.
    REQUIRE(devex::asset::setProjectSetting(project, "game/difficulty", TextValue(std::int64_t{2})));
    REQUIRE(devex::asset::setProjectSetting(project, "game/title_color",
                                            devex::serialization::makeCall("vec4", {TextValue(1.0), TextValue(0.5), TextValue(0.25), TextValue(1.0)})));
    // A real number stays one, whole as it is.
    REQUIRE(devex::asset::setProjectSetting(project, "game/speed", TextValue(2.0)));
    REQUIRE(project.customSettings.size() == 3);
    CHECK(devex::asset::settingInteger(project, "game/difficulty") == 2);
    CHECK(devex::asset::settingNumber(project, "game/difficulty") == 2.0);
    CHECK(devex::asset::settingVector(project, "game/title_color").y == 0.5f);
    CHECK(devex::asset::settingText(project, "game/missing", "none") == "none");
    CHECK(devex::asset::settingBool(project, "display/window/size/resizable"));
    CHECK(devex::asset::kindOfValue(project.customSettings.front().value) == devex::asset::SettingKind::Integer);

    // Values on platforms: the window of phones fills their screen, and the game is harder on the web.
    project.settingOverrides.push_back({.path = "display/window/size/mode", .feature = "mobile", .value = TextValue(std::string("fullscreen"))});
    project.settingOverrides.push_back({.path = "game/difficulty", .feature = "web", .value = TextValue(std::int64_t{3})});
    // The name of the game is the same everywhere.
    project.settingOverrides.push_back({.path = "application/config/name", .feature = "mobile", .value = TextValue(std::string("Other"))});

    // The file keeps them all, those of the engine that differ in their own sections.
    const std::string text = devex::asset::writeProjectText(project);
    CHECK(text.find("[setting path=\"game/difficulty\" value=2]") != std::string::npos);
    CHECK(text.find("[setting_override path=\"display/window/size/mode\" feature=\"mobile\" value=\"fullscreen\"]") != std::string::npos);
    const devex::core::Result<Project> read = devex::asset::parseProject(text, "settings.dvxproj");
    REQUIRE(read.has_value());
    CHECK(read->customSettings == project.customSettings);
    CHECK(read->settingOverrides == project.settingOverrides);
    CHECK(devex::asset::kindOfValue(*devex::asset::projectSettingValue(*read, "game/speed")) == devex::asset::SettingKind::Number);

    // A phone sees its values; a computer, those of every platform.
    Project phone = *read;
    const std::array<std::string_view, 2> mobile{"mobile", "android"};
    devex::asset::applySettingOverrides(phone, mobile);
    CHECK(phone.window.fullscreen);
    CHECK(phone.name == "Settings");
    CHECK(devex::asset::settingInteger(phone, "game/difficulty") == 2);
    Project browser = *read;
    const std::array<std::string_view, 1> web{"web"};
    devex::asset::applySettingOverrides(browser, web);
    CHECK_FALSE(browser.window.fullscreen);
    CHECK(devex::asset::settingInteger(browser, "game/difficulty") == 3);

    // An override for a feature nobody has is dropped as the file is read.
    const devex::core::Result<Project> odd = devex::asset::parseProject(
        "[project format=1 name=\"Odd\"]\n[setting_override path=\"game/difficulty\" feature=\"toaster\" value=1]\n", "odd.dvxproj");
    REQUIRE(odd.has_value());
    CHECK(odd->settingOverrides.empty());
}

TEST_CASE("The stretch of the game is kept by its paths, as Godot names them", "[asset][project][settings]")
{
    Project project;
    project.name = "Pixels";
    project.file = "pixels.dvxproj";
    REQUIRE(devex::asset::setProjectSetting(project, "display/window/stretch/mode", TextValue(std::string("viewport"))));
    REQUIRE(devex::asset::setProjectSetting(project, "display/window/stretch/aspect", TextValue(std::string("keep_height"))));
    REQUIRE(devex::asset::setProjectSetting(project, "display/window/stretch/scale", TextValue(2.0)));
    REQUIRE(devex::asset::setProjectSetting(project, "display/window/stretch/scale_mode", TextValue(std::string("integer"))));
    CHECK(project.window.stretchMode == devex::asset::StretchMode::Viewport);
    CHECK(project.window.stretchAspect == devex::asset::StretchAspect::KeepHeight);
    CHECK(project.window.stretchScale == 2.0f);
    CHECK(project.window.stretchScaleMode == devex::asset::StretchScaleMode::Integer);
    CHECK_FALSE(devex::asset::setProjectSetting(project, "display/window/stretch/aspect", TextValue(std::string("squash"))));

    // Only what differs from a new project is written, and read back the same.
    const std::string text = devex::asset::writeProjectText(project);
    CHECK(text.find("[setting path=\"display/window/stretch/mode\" value=\"viewport\"]") != std::string::npos);
    CHECK(text.find("display/window/stretch/aspect") != std::string::npos);
    const devex::core::Result<Project> read = devex::asset::parseProject(text, "pixels.dvxproj");
    REQUIRE(read.has_value());
    CHECK(read->window == project.window);
    Project plain;
    plain.name = "Plain";
    CHECK(devex::asset::writeProjectText(plain).find("stretch") == std::string::npos);
}

TEST_CASE("The boot splash is kept by its paths, as Godot names them", "[asset][project][settings]")
{
    Project project;
    project.name = "Splash";
    project.file = "splash.dvxproj";
    CHECK(project.bootSplash.showImage);
    CHECK(project.bootSplash.minimumMilliseconds == 0);
    REQUIRE(devex::asset::setProjectSetting(project, "application/boot_splash/bg_color",
                                            devex::serialization::makeCall("vec4", {TextValue(0.5), TextValue(0.25), TextValue(0.0), TextValue(1.0)})));
    REQUIRE(devex::asset::setProjectSetting(project, "application/boot_splash/image",
                                            devex::serialization::makeCall("asset", {TextValue(std::string("123e4567-e89b-12d3-a456-426614174000"))})));
    REQUIRE(devex::asset::setProjectSetting(project, "application/boot_splash/fullsize", TextValue(false)));
    REQUIRE(devex::asset::setProjectSetting(project, "application/boot_splash/minimum_display_time", TextValue(std::int64_t{1500})));
    CHECK(project.bootSplash.color.y == 0.25f);
    CHECK(project.bootSplash.image.isValid());
    CHECK_FALSE(project.bootSplash.fullsize);
    CHECK(project.bootSplash.minimumMilliseconds == 1500);

    const devex::core::Result<Project> read = devex::asset::parseProject(devex::asset::writeProjectText(project), "splash.dvxproj");
    REQUIRE(read.has_value());
    CHECK(read->bootSplash == project.bootSplash);
}

TEST_CASE("The clear colour and the antialiasing of a project are kept by their paths, as Godot names them", "[asset][project][settings]")
{
    Project project;
    project.name = "Smooth";
    project.file = "smooth.dvxproj";
    CHECK(project.rendering.defaultClearColor.x == 0.3f);
    CHECK(project.rendering.useTaa);
    REQUIRE(devex::asset::setProjectSetting(project, "rendering/environment/defaults/default_clear_color",
                                            devex::serialization::makeCall("vec4", {TextValue(0.25), TextValue(0.5), TextValue(0.75), TextValue(1.0)})));
    REQUIRE(devex::asset::setProjectSetting(project, "rendering/anti_aliasing/quality/screen_space_aa", TextValue(std::string("fxaa"))));
    REQUIRE(devex::asset::setProjectSetting(project, "rendering/anti_aliasing/quality/use_taa", TextValue(false)));
    CHECK(project.rendering.screenSpaceAntialiasing == devex::asset::ScreenAntialiasing::Fxaa);
    CHECK_FALSE(project.rendering.useTaa);
    const devex::core::Result<Project> read = devex::asset::parseProject(devex::asset::writeProjectText(project), "smooth.dvxproj");
    REQUIRE(read.has_value());
    CHECK(read->rendering == project.rendering);
}
