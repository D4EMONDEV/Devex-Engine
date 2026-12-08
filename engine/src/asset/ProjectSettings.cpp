#include <devex/asset/ProjectSettings.hpp>

#include <devex/asset/Project.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <format>
#include <utility>

namespace devex::asset {

using serialization::TextValue;

namespace {

[[nodiscard]] TextValue number(float value)
{
    return serialization::shortestNumber(value);
}

[[nodiscard]] TextValue integer(std::int64_t value)
{
    return TextValue(value);
}

[[nodiscard]] TextValue word(std::string_view value)
{
    return TextValue(std::string(value));
}

template <typename Vector>
[[nodiscard]] TextValue vector(const Vector& value, std::string_view name)
{
    std::vector<TextValue> arguments;
    for (typename Vector::length_type index = 0; index < Vector::length(); ++index)
    {
        arguments.push_back(number(value[index]));
    }
    return serialization::makeCall(std::string(name), std::move(arguments));
}

// The numbers of a call of that name and of that many arguments.
template <typename Vector>
[[nodiscard]] std::optional<Vector> vectorOf(const TextValue& value, std::string_view name)
{
    const serialization::TextCall* const call = serialization::asCall(value, name);
    if (call == nullptr || call->arguments.size() != static_cast<std::size_t>(Vector::length()))
    {
        return std::nullopt;
    }
    Vector made{};
    for (typename Vector::length_type index = 0; index < Vector::length(); ++index)
    {
        const std::optional<double> component = serialization::asNumber(call->arguments[static_cast<std::size_t>(index)]);
        if (!component || !std::isfinite(*component))
        {
            return std::nullopt;
        }
        made[index] = static_cast<float>(*component);
    }
    return made;
}

[[nodiscard]] TextValue assetValue(AssetId id)
{
    return id.isValid() ? serialization::makeCall("asset", {TextValue(id.uuid.toString())}) : TextValue(std::string{});
}

// An asset("uuid"), or an empty text for none.
[[nodiscard]] std::optional<AssetId> assetOf(const TextValue& value)
{
    if (const std::string* const text = serialization::asString(value); text != nullptr && text->empty())
    {
        return AssetId{};
    }
    const serialization::TextCall* const call = serialization::asCall(value, "asset");
    const std::string* const uuid = call != nullptr && call->arguments.size() == 1 ? serialization::asString(call->arguments.front()) : nullptr;
    if (const std::optional<core::Uuid> parsed = uuid != nullptr ? core::Uuid::parse(*uuid) : std::nullopt)
    {
        return AssetId{*parsed};
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<std::int64_t> integerOf(const TextValue& value)
{
    if (const std::optional<std::int64_t> whole = serialization::asInteger(value))
    {
        return whole;
    }
    const std::optional<double> real = std::holds_alternative<double>(value) ? std::optional(std::get<double>(value)) : std::nullopt;
    if (real && std::isfinite(*real) && std::floor(*real) == *real && std::abs(*real) < 9.0e15)
    {
        return static_cast<std::int64_t>(*real);
    }
    return std::nullopt;
}

// The index of a word among the choices of a setting.
[[nodiscard]] std::optional<std::size_t> choiceOf(const SettingInfo& setting, const TextValue& value)
{
    const std::string* const text = serialization::asString(value);
    if (text == nullptr)
    {
        return std::nullopt;
    }
    const auto found = std::ranges::find(setting.choices, std::string_view(*text));
    return found != setting.choices.end() ? std::optional(static_cast<std::size_t>(found - setting.choices.begin())) : std::nullopt;
}

// The settings of the engine, made once. The functions that read and write them name the fields of the project.
[[nodiscard]] std::vector<SettingInfo> makeSettings()
{
    std::vector<SettingInfo> settings;
    const auto add = [&](SettingInfo setting) { settings.push_back(std::move(setting)); };

    // Application.
    add({.path = "application/config/name",
         .kind = SettingKind::Text,
         .tooltip = "The name of the game: the title of its window and the name of its files",
         .overridable = false,
         .revertable = false,
         .generic = false,
         .read = [](const Project& project) { return word(project.name); },
         .write = [](Project& project, const TextValue& value) {
             project.name = *serialization::asString(value);
             return true;
         }});
    add({.path = "application/config/description",
         .kind = SettingKind::Text,
         .tooltip = "What the game is: what a Linux desktop says of it in its list of applications",
         .overridable = false,
         .generic = false,
         .read = [](const Project& project) { return word(project.description); },
         .write = [](Project& project, const TextValue& value) {
             project.description = *serialization::asString(value);
             return true;
         }});
    add({.path = "application/config/version",
         .kind = SettingKind::Text,
         .tooltip = "The version of the game, for the system and the player",
         .overridable = false,
         .generic = false,
         .read = [](const Project& project) { return word(project.version); },
         .write = [](Project& project, const TextValue& value) {
             project.version = *serialization::asString(value);
             return true;
         }});
    add({.path = "application/config/icon",
         .kind = SettingKind::Texture,
         .tooltip = "An image of the project, square and 256 pixels or more: the icon of the window and of the exported game",
         .overridable = false,
         .generic = false,
         .read = [](const Project& project) { return assetValue(project.window.icon); },
         .write = [](Project& project, const TextValue& value) {
             project.window.icon = *assetOf(value);
             return true;
         }});
    add({.path = "application/config/quit_on_go_back",
         .kind = SettingKind::Bool,
         .tooltip = "On Android, the Back button quits the game, unless an input action uses the Back key",
         .overridable = false,
         .generic = false,
         .read = [](const Project& project) { return TextValue(project.window.quitOnBack); },
         .write = [](Project& project, const TextValue& value) {
             project.window.quitOnBack = *serialization::asBool(value);
             return true;
         }});
    add({.path = "application/config/linux_desktop_entry",
         .kind = SettingKind::Bool,
         .tooltip = "On Linux, the exported game lists itself among the applications when it starts: the dock shows its name and "
                    "icon. The export also gives the entry to install by hand.",
         .overridable = false,
         .generic = false,
         .read = [](const Project& project) { return TextValue(project.window.desktopEntry); },
         .write = [](Project& project, const TextValue& value) {
             project.window.desktopEntry = *serialization::asBool(value);
             return true;
         }});
    add({.path = "application/run/startup_scene",
         .kind = SettingKind::Scene,
         .tooltip = "The scene the game opens with: without one, the first scene of the project",
         .overridable = false,
         .generic = false,
         .read = [](const Project& project) { return word(project.startupScene); },
         .write = [](Project& project, const TextValue& value) {
             project.startupScene = *serialization::asString(value);
             return true;
         }});
    add({.path = "application/run/max_fps",
         .kind = SettingKind::Integer,
         .tooltip = "The most frames a second the game draws; 0 leaves it unlimited",
         .minimum = 0.0,
         .maximum = 1000.0,
         .step = 1.0,
         .decimals = 0,
         .format = "{} fps",
         .zeroText = "Unlimited",
         .restart = true,
         .generic = false,
         .read = [](const Project& project) { return integer(project.window.maxFrameRate); },
         .write = [](Project& project, const TextValue& value) {
             project.window.maxFrameRate = static_cast<std::uint32_t>(std::clamp<std::int64_t>(*integerOf(value), 0, 100000));
             return true;
         }});
    add({.path = "application/run/pause_when_unfocused",
         .kind = SettingKind::Bool,
         .tooltip = "The game stops while its window has not the focus: nothing moves and no sound plays until the player comes back",
         .read = [](const Project& project) { return TextValue(project.run.pauseWhenUnfocused); },
         .write = [](Project& project, const TextValue& value) {
             project.run.pauseWhenUnfocused = *serialization::asBool(value);
             return true;
         }});
    add({.path = "application/boot_splash/show_image",
         .kind = SettingKind::Bool,
         .tooltip = "While the game starts, its image shows over the background colour; unticked, the colour alone",
         .read = [](const Project& project) { return TextValue(project.bootSplash.showImage); },
         .write = [](Project& project, const TextValue& value) {
             project.bootSplash.showImage = *serialization::asBool(value);
             return true;
         }});
    add({.path = "application/boot_splash/image",
         .kind = SettingKind::Texture,
         .tooltip = "The image that shows while the game starts, in the middle of the window; the filter of its import says "
                    "how it is scaled. Without one, the colour shows alone.",
         .read = [](const Project& project) { return assetValue(project.bootSplash.image); },
         .write = [](Project& project, const TextValue& value) {
             project.bootSplash.image = *assetOf(value);
             return true;
         }});
    add({.path = "application/boot_splash/bg_color",
         .kind = SettingKind::Color,
         .tooltip = "The colour over the whole window while the game starts",
         .read = [](const Project& project) { return vector(project.bootSplash.color, "vec4"); },
         .write = [](Project& project, const TextValue& value) {
             project.bootSplash.color = *vectorOf<math::Vec4>(value, "vec4");
             return true;
         }});
    add({.path = "application/boot_splash/fullsize",
         .kind = SettingKind::Bool,
         .tooltip = "The image as large as the window holds, keeping its shape; unticked, at its own size",
         .read = [](const Project& project) { return TextValue(project.bootSplash.fullsize); },
         .write = [](Project& project, const TextValue& value) {
             project.bootSplash.fullsize = *serialization::asBool(value);
             return true;
         }});
    add({.path = "application/boot_splash/minimum_display_time",
         .kind = SettingKind::Integer,
         .tooltip = "The image shows for this long at least, even when the game is ready sooner",
         .minimum = 0.0,
         .maximum = 10000.0,
         .step = 100.0,
         .decimals = 0,
         .format = "{} ms",
         .zeroText = "None",
         .read = [](const Project& project) { return integer(project.bootSplash.minimumMilliseconds); },
         .write = [](Project& project, const TextValue& value) {
             project.bootSplash.minimumMilliseconds = static_cast<std::uint32_t>(std::clamp<std::int64_t>(*integerOf(value), 0, 60000));
             return true;
         }});

    // Display.
    add({.path = "display/window/size/viewport_width",
         .kind = SettingKind::Integer,
         .tooltip = "The width of the window, in points: the system scales it on high-density displays",
         .minimum = 64.0,
         .maximum = 16384.0,
         .step = 1.0,
         .decimals = 0,
         .restart = true,
         .generic = false,
         .read = [](const Project& project) { return integer(project.window.width); },
         .write = [](Project& project, const TextValue& value) {
             project.window.width = static_cast<std::uint32_t>(std::clamp<std::int64_t>(*integerOf(value), 64, 16384));
             return true;
         }});
    add({.path = "display/window/size/viewport_height",
         .kind = SettingKind::Integer,
         .tooltip = "The height of the window, in points: the system scales it on high-density displays",
         .minimum = 64.0,
         .maximum = 16384.0,
         .step = 1.0,
         .decimals = 0,
         .restart = true,
         .generic = false,
         .read = [](const Project& project) { return integer(project.window.height); },
         .write = [](Project& project, const TextValue& value) {
             project.window.height = static_cast<std::uint32_t>(std::clamp<std::int64_t>(*integerOf(value), 64, 16384));
             return true;
         }});
    add({.path = "display/window/size/window_width_override",
         .kind = SettingKind::Integer,
         .tooltip = "The width the window opens at, when it is not the width of the viewport: a pixel art game of 320 by 180 in a "
                    "window of 1280 by 720. 0 takes the viewport's.",
         .minimum = 0.0,
         .maximum = 16384.0,
         .step = 1.0,
         .decimals = 0,
         .zeroText = "Viewport Width",
         .restart = true,
         .read = [](const Project& project) { return integer(project.window.widthOverride); },
         .write = [](Project& project, const TextValue& value) {
             project.window.widthOverride = static_cast<std::uint32_t>(std::clamp<std::int64_t>(*integerOf(value), 0, 16384));
             return true;
         }});
    add({.path = "display/window/size/window_height_override",
         .kind = SettingKind::Integer,
         .tooltip = "The height the window opens at, when it is not the height of the viewport. 0 takes the viewport's.",
         .minimum = 0.0,
         .maximum = 16384.0,
         .step = 1.0,
         .decimals = 0,
         .zeroText = "Viewport Height",
         .restart = true,
         .read = [](const Project& project) { return integer(project.window.heightOverride); },
         .write = [](Project& project, const TextValue& value) {
             project.window.heightOverride = static_cast<std::uint32_t>(std::clamp<std::int64_t>(*integerOf(value), 0, 16384));
             return true;
         }});
    add({.path = "display/window/size/mode",
         .kind = SettingKind::Choice,
         .tooltip = "Borderless Fullscreen covers the display and shares it with other windows. Exclusive Fullscreen has it to "
                    "itself, and going back to the desktop takes a moment.",
         .choices = {"windowed", "fullscreen", "exclusive_fullscreen"},
         .choiceLabels = {"Windowed", "Borderless Fullscreen", "Exclusive Fullscreen"},
         .restart = true,
         .generic = false,
         .read = [](const Project& project) {
             return word(!project.window.fullscreen ? "windowed" : project.window.exclusiveFullscreen ? "exclusive_fullscreen" : "fullscreen");
         },
         .write = [](Project& project, const TextValue& value) {
             const std::string& mode = *serialization::asString(value);
             project.window.fullscreen = mode != "windowed";
             project.window.exclusiveFullscreen = mode == "exclusive_fullscreen";
             return true;
         }});
    add({.path = "display/window/size/resizable",
         .kind = SettingKind::Bool,
         .tooltip = "Whether the player can change the size of the window with its edges",
         .restart = true,
         .generic = false,
         .read = [](const Project& project) { return TextValue(project.window.resizable); },
         .write = [](Project& project, const TextValue& value) {
             project.window.resizable = *serialization::asBool(value);
             return true;
         }});
    add({.path = "display/window/size/borderless",
         .kind = SettingKind::Bool,
         .tooltip = "A window without a frame or a title bar, at its size",
         .restart = true,
         .generic = false,
         .read = [](const Project& project) { return TextValue(project.window.borderless); },
         .write = [](Project& project, const TextValue& value) {
             project.window.borderless = *serialization::asBool(value);
             return true;
         }});
    add({.path = "display/window/size/always_on_top",
         .kind = SettingKind::Bool,
         .tooltip = "The window stays over the other windows, even when another has the focus",
         .restart = true,
         .read = [](const Project& project) { return TextValue(project.window.alwaysOnTop); },
         .write = [](Project& project, const TextValue& value) {
             project.window.alwaysOnTop = *serialization::asBool(value);
             return true;
         }});
    add({.path = "display/window/stretch/mode",
         .kind = SettingKind::Choice,
         .tooltip = "How the game fits a window of another size than its viewport width and height. Disabled draws it at the "
                    "size of the window. Canvas Items scales the interface, and the 2D with the shape, as the window grows. "
                    "Viewport draws the whole image at the viewport size and stretches it, for pixel art.",
         .choices = {"disabled", "canvas_items", "viewport"},
         .choiceLabels = {"Disabled", "Canvas Items", "Viewport"},
         .read = [](const Project& project) {
             constexpr std::array<std::string_view, 3> modes{"disabled", "canvas_items", "viewport"};
             return word(modes[static_cast<std::size_t>(project.window.stretchMode)]);
         },
         .write = [](Project& project, const TextValue& value) {
             const std::string& mode = *serialization::asString(value);
             project.window.stretchMode = mode == "canvas_items" ? StretchMode::CanvasItems
                                          : mode == "viewport"   ? StretchMode::Viewport
                                                                 : StretchMode::Disabled;
             return true;
         }});
    add({.path = "display/window/stretch/aspect",
         .kind = SettingKind::Choice,
         .tooltip = "What a window of another shape does: Ignore stretches the game out of shape, Keep adds black bars, Keep "
                    "Width shows more of it down when the window is taller, Keep Height more across when it is wider, and "
                    "Expand more either way",
         .choices = {"ignore", "keep", "keep_width", "keep_height", "expand"},
         .choiceLabels = {"Ignore", "Keep", "Keep Width", "Keep Height", "Expand"},
         .read = [](const Project& project) {
             constexpr std::array<std::string_view, 5> aspects{"ignore", "keep", "keep_width", "keep_height", "expand"};
             return word(aspects[static_cast<std::size_t>(project.window.stretchAspect)]);
         },
         .write = [](Project& project, const TextValue& value) {
             const std::string& aspect = *serialization::asString(value);
             project.window.stretchAspect = aspect == "ignore"        ? StretchAspect::Ignore
                                            : aspect == "keep_width"  ? StretchAspect::KeepWidth
                                            : aspect == "keep_height" ? StretchAspect::KeepHeight
                                            : aspect == "expand"      ? StretchAspect::Expand
                                                                      : StretchAspect::Keep;
             return true;
         }});
    add({.path = "display/window/stretch/scale",
         .kind = SettingKind::Number,
         .tooltip = "Multiplies the size of the interface and of the 2D the stretch gives them; with the stretch disabled, "
                    "the size of the interface",
         .minimum = 0.25,
         .maximum = 8.0,
         .step = 0.05,
         .decimals = 2,
         .read = [](const Project& project) { return number(project.window.stretchScale); },
         .write = [](Project& project, const TextValue& value) {
             const double scale = *serialization::asNumber(value);
             project.window.stretchScale = std::isfinite(scale) ? std::clamp(static_cast<float>(scale), 0.25f, 8.0f) : 1.0f;
             return true;
         }});
    add({.path = "display/window/stretch/scale_mode",
         .kind = SettingKind::Choice,
         .tooltip = "Fractional stretches the game by any factor; Integer by whole ones only, black around, for pixel art "
                    "whose pixels all stay the same size",
         .choices = {"fractional", "integer"},
         .choiceLabels = {"Fractional", "Integer"},
         .read = [](const Project& project) {
             return word(project.window.stretchScaleMode == StretchScaleMode::Integer ? "integer" : "fractional");
         },
         .write = [](Project& project, const TextValue& value) {
             project.window.stretchScaleMode =
                 *serialization::asString(value) == "integer" ? StretchScaleMode::Integer : StretchScaleMode::Fractional;
             return true;
         }});
    add({.path = "display/window/vsync/vsync_mode",
         .kind = SettingKind::Choice,
         .tooltip = "Enabled waits for the display: no tearing, lower power. Adaptive does too, unless the game is late, then it "
                    "tears rather than waits. Mailbox does not wait and never tears, showing the latest frame. Disabled waits for nothing.",
         .choices = {"disabled", "enabled", "adaptive", "mailbox"},
         .choiceLabels = {"Disabled", "Enabled", "Adaptive", "Mailbox"},
         .restart = true,
         .generic = false,
         .read = [](const Project& project) {
             constexpr std::array<std::string_view, 4> modes{"disabled", "enabled", "adaptive", "mailbox"};
             return word(modes[static_cast<std::size_t>(project.window.vsyncMode)]);
         },
         .write = [](Project& project, const TextValue& value) {
             const std::string& mode = *serialization::asString(value);
             project.window.vsyncMode = mode == "disabled" ? VSyncMode::Disabled
                                        : mode == "adaptive" ? VSyncMode::Adaptive
                                        : mode == "mailbox"  ? VSyncMode::Mailbox
                                                             : VSyncMode::Enabled;
             return true;
         }});
    add({.path = "display/window/energy_saving/keep_screen_on",
         .kind = SettingKind::Bool,
         .tooltip = "The screen stays on while the game plays: no screen saver, and a phone does not sleep",
         .read = [](const Project& project) { return TextValue(project.window.keepScreenOn); },
         .write = [](Project& project, const TextValue& value) {
             project.window.keepScreenOn = *serialization::asBool(value);
             return true;
         }});

    // Input devices.
    add({.path = "input_devices/pointing/emulate_mouse_from_touch",
         .kind = SettingKind::Bool,
         .tooltip = "The first finger on a touch screen is also the left button of the mouse, for games and interfaces made for the mouse",
         .restart = true,
         .generic = false,
         .read = [](const Project& project) { return TextValue(project.window.emulateMouseFromTouch); },
         .write = [](Project& project, const TextValue& value) {
             project.window.emulateMouseFromTouch = *serialization::asBool(value);
             return true;
         }});
    add({.path = "input_devices/pointing/emulate_touch_from_mouse",
         .kind = SettingKind::Bool,
         .tooltip = "The mouse is also a finger, to try a game made for touch, and its on-screen controls, on the desktop",
         .restart = true,
         .generic = false,
         .read = [](const Project& project) { return TextValue(project.window.emulateTouchFromMouse); },
         .write = [](Project& project, const TextValue& value) {
             project.window.emulateTouchFromMouse = *serialization::asBool(value);
             return true;
         }});

    // Physics.
    add({.path = "physics/common/physics_ticks_per_second",
         .kind = SettingKind::Integer,
         .tooltip = "How many fixed updates and steps of the simulation a second: more is steadier and costs more",
         .minimum = 1.0,
         .maximum = 1000.0,
         .step = 1.0,
         .decimals = 0,
         .format = "{} Hz",
         .restart = true,
         .read = [](const Project& project) { return integer(project.physics.ticksPerSecond); },
         .write = [](Project& project, const TextValue& value) {
             project.physics.ticksPerSecond = static_cast<std::uint32_t>(std::clamp<std::int64_t>(*integerOf(value), 1, 1000));
             return true;
         }});
    add({.path = "physics/common/max_physics_steps_per_frame",
         .kind = SettingKind::Integer,
         .tooltip = "The most steps a slow frame catches up on: past it, the game slows down rather than falling further behind",
         .minimum = 1.0,
         .maximum = 100.0,
         .step = 1.0,
         .decimals = 0,
         .restart = true,
         .read = [](const Project& project) { return integer(project.physics.maxStepsPerFrame); },
         .write = [](Project& project, const TextValue& value) {
             project.physics.maxStepsPerFrame = static_cast<std::uint32_t>(std::clamp<std::int64_t>(*integerOf(value), 1, 100));
             return true;
         }});
    add({.path = "physics/2d/default_gravity",
         .kind = SettingKind::Vector2,
         .tooltip = "Where the 2D bodies fall, and how fast, in meters a second each second",
         .step = 0.05,
         .decimals = 2,
         .restart = true,
         .generic = false,
         .read = [](const Project& project) { return vector(project.physics.gravity2d, "vec2"); },
         .write = [](Project& project, const TextValue& value) {
             project.physics.gravity2d = *vectorOf<math::Vec2>(value, "vec2");
             return true;
         }});
    add({.path = "physics/2d/default_linear_damp",
         .kind = SettingKind::Number,
         .tooltip = "What every 2D body loses of its speed a second, on top of its own damping",
         .minimum = 0.0,
         .maximum = 100.0,
         .step = 0.01,
         .decimals = 3,
         .restart = true,
         .read = [](const Project& project) { return number(project.physics.linearDamp2d); },
         .write = [](Project& project, const TextValue& value) {
             project.physics.linearDamp2d = std::max(static_cast<float>(*serialization::asNumber(value)), 0.0f);
             return true;
         }});
    add({.path = "physics/2d/default_angular_damp",
         .kind = SettingKind::Number,
         .tooltip = "What every 2D body loses of its spin a second, on top of its own damping",
         .minimum = 0.0,
         .maximum = 100.0,
         .step = 0.01,
         .decimals = 3,
         .restart = true,
         .read = [](const Project& project) { return number(project.physics.angularDamp2d); },
         .write = [](Project& project, const TextValue& value) {
             project.physics.angularDamp2d = std::max(static_cast<float>(*serialization::asNumber(value)), 0.0f);
             return true;
         }});
    add({.path = "physics/2d/sleep_threshold",
         .kind = SettingKind::Number,
         .tooltip = "A 2D body sleeps once it moves slower than this, in meters a second, for half a second: it costs nothing "
                    "until something wakes it",
         .minimum = 0.0,
         .maximum = 10.0,
         .step = 0.005,
         .decimals = 3,
         .restart = true,
         .read = [](const Project& project) { return number(project.physics.sleepThreshold2d); },
         .write = [](Project& project, const TextValue& value) {
             project.physics.sleepThreshold2d = std::max(static_cast<float>(*serialization::asNumber(value)), 0.0f);
             return true;
         }});
    add({.path = "physics/3d/default_gravity",
         .kind = SettingKind::Vector3,
         .tooltip = "Where the bodies fall, and how fast, in meters a second each second",
         .step = 0.05,
         .decimals = 2,
         .restart = true,
         .generic = false,
         .read = [](const Project& project) { return vector(project.physics.gravity, "vec3"); },
         .write = [](Project& project, const TextValue& value) {
             project.physics.gravity = *vectorOf<math::Vec3>(value, "vec3");
             return true;
         }});
    add({.path = "physics/3d/default_linear_damp",
         .kind = SettingKind::Number,
         .tooltip = "What every 3D body loses of its speed a second, on top of its own damping",
         .minimum = 0.0,
         .maximum = 100.0,
         .step = 0.01,
         .decimals = 3,
         .restart = true,
         .read = [](const Project& project) { return number(project.physics.linearDamp3d); },
         .write = [](Project& project, const TextValue& value) {
             project.physics.linearDamp3d = std::max(static_cast<float>(*serialization::asNumber(value)), 0.0f);
             return true;
         }});
    add({.path = "physics/3d/default_angular_damp",
         .kind = SettingKind::Number,
         .tooltip = "What every 3D body loses of its spin a second, on top of its own damping",
         .minimum = 0.0,
         .maximum = 100.0,
         .step = 0.01,
         .decimals = 3,
         .restart = true,
         .read = [](const Project& project) { return number(project.physics.angularDamp3d); },
         .write = [](Project& project, const TextValue& value) {
             project.physics.angularDamp3d = std::max(static_cast<float>(*serialization::asNumber(value)), 0.0f);
             return true;
         }});
    add({.path = "physics/3d/sleep_threshold",
         .kind = SettingKind::Number,
         .tooltip = "A 3D body sleeps once its points move slower than this, in meters a second, for the time below: it costs "
                    "nothing until something wakes it",
         .minimum = 0.0,
         .maximum = 10.0,
         .step = 0.005,
         .decimals = 3,
         .restart = true,
         .read = [](const Project& project) { return number(project.physics.sleepThreshold3d); },
         .write = [](Project& project, const TextValue& value) {
             project.physics.sleepThreshold3d = std::max(static_cast<float>(*serialization::asNumber(value)), 0.0f);
             return true;
         }});
    add({.path = "physics/3d/time_before_sleep",
         .kind = SettingKind::Number,
         .tooltip = "How long a 3D body moves slower than the threshold before it sleeps, in seconds",
         .minimum = 0.0,
         .maximum = 60.0,
         .step = 0.05,
         .decimals = 2,
         .format = "{} s",
         .restart = true,
         .read = [](const Project& project) { return number(project.physics.timeBeforeSleep); },
         .write = [](Project& project, const TextValue& value) {
             project.physics.timeBeforeSleep = std::max(static_cast<float>(*serialization::asNumber(value)), 0.0f);
             return true;
         }});

    // Audio.
    add({.path = "audio/general/master_volume",
         .kind = SettingKind::Number,
         .tooltip = "The volume of every sound of the game, from 0 to 1, which code can change",
         .minimum = 0.0,
         .maximum = 1.0,
         .step = 0.01,
         .decimals = 2,
         .generic = false,
         .read = [](const Project& project) { return number(project.audio.masterVolume); },
         .write = [](Project& project, const TextValue& value) {
             project.audio.masterVolume = std::clamp(static_cast<float>(*serialization::asNumber(value)), 0.0f, 1.0f);
             return true;
         }});

    // Rendering.
    add({.path = "rendering/renderer/rendering_method",
         .kind = SettingKind::Choice,
         .tooltip = "Forward+ has every effect. Compatibility leaves out what does not run everywhere, for the same picture on every "
                    "system: the web draws with it whatever the project says.",
         .choices = {"forward_plus", "compatibility"},
         .choiceLabels = {"Forward+", "Compatibility"},
         .overridable = false,
         .generic = false,
         .read = [](const Project& project) {
             return word(project.renderingMethod == RenderingMethod::Compatibility ? "compatibility" : "forward_plus");
         },
         .write = [](Project& project, const TextValue& value) {
             project.renderingMethod = *serialization::asString(value) == "compatibility" ? RenderingMethod::Compatibility
                                                                                          : RenderingMethod::ForwardPlus;
             return true;
         }});
    add({.path = "rendering/textures/default_texture_filter",
         .kind = SettingKind::Choice,
         .tooltip = "How the textures whose import says Project are filtered: Nearest keeps the pixels of pixel art sharp, "
                    "Linear blends them. Changing it imports those textures again.",
         .choices = {"linear", "nearest"},
         .choiceLabels = {"Linear", "Nearest"},
         .overridable = false,
         .read = [](const Project& project) { return word(project.rendering.nearestTextures ? "nearest" : "linear"); },
         .write = [](Project& project, const TextValue& value) {
             project.rendering.nearestTextures = *serialization::asString(value) == "nearest";
             return true;
         }});
    add({.path = "rendering/environment/defaults/default_clear_color",
         .kind = SettingKind::Color,
         .tooltip = "Where nothing is drawn, in a scene without an Environment or an Atmosphere, this colour shows as it "
                    "is, past the exposure, and lights nothing",
         .read = [](const Project& project) { return vector(project.rendering.defaultClearColor, "vec4"); },
         .write = [](Project& project, const TextValue& value) {
             project.rendering.defaultClearColor = *vectorOf<math::Vec4>(value, "vec4");
             return true;
         }});
    add({.path = "rendering/anti_aliasing/quality/screen_space_aa",
         .kind = SettingKind::Choice,
         .tooltip = "FXAA smooths the edges of the image as it is shown, cheaply, a little softer; with the temporal "
                    "antialiasing or without it",
         .choices = {"disabled", "fxaa"},
         .choiceLabels = {"Disabled", "FXAA"},
         .read = [](const Project& project) {
             return word(project.rendering.screenSpaceAntialiasing == ScreenAntialiasing::Fxaa ? "fxaa" : "disabled");
         },
         .write = [](Project& project, const TextValue& value) {
             project.rendering.screenSpaceAntialiasing =
                 *serialization::asString(value) == "fxaa" ? ScreenAntialiasing::Fxaa : ScreenAntialiasing::Disabled;
             return true;
         }});
    add({.path = "rendering/anti_aliasing/quality/use_taa",
         .kind = SettingKind::Bool,
         .tooltip = "Every frame is drawn a fraction of a pixel aside and mixed with the previous ones: smooth edges, a "
                    "little blur in motion. For the cameras whose Antialiasing is Project.",
         .read = [](const Project& project) { return TextValue(project.rendering.useTaa); },
         .write = [](Project& project, const TextValue& value) {
             project.rendering.useTaa = *serialization::asBool(value);
             return true;
         }});
    add({.path = "rendering/2d/snap_2d_transforms_to_pixel",
         .kind = SettingKind::Bool,
         .tooltip = "The places of sprites, tilemaps and of the 2D camera are rounded to whole pixels of the screen: pixel art "
                    "that does not shimmer as it moves",
         .read = [](const Project& project) { return TextValue(project.rendering.snap2dToPixels); },
         .write = [](Project& project, const TextValue& value) {
             project.rendering.snap2dToPixels = *serialization::asBool(value);
             return true;
         }});
    return settings;
}

} // namespace

std::span<const SettingInfo> projectSettings()
{
    static const std::vector<SettingInfo> settings = makeSettings();
    return settings;
}

const SettingInfo* findProjectSetting(std::string_view path) noexcept
{
    const std::span<const SettingInfo> settings = projectSettings();
    const auto found = std::ranges::find(settings, path, &SettingInfo::path);
    return found != settings.end() ? &*found : nullptr;
}

std::span<const std::string_view> settingFeatures() noexcept
{
    static constexpr std::array<std::string_view, 6> features{"pc", "mobile", "web", "windows", "linux", "android"};
    return features;
}

std::string_view featureLabel(std::string_view feature) noexcept
{
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 6> labels{
        {{"pc", "Desktop"}, {"mobile", "Mobile"}, {"web", "Web"}, {"windows", "Windows"}, {"linux", "Linux"}, {"android", "Android"}}};
    const auto found = std::ranges::find(labels, feature, &std::pair<std::string_view, std::string_view>::first);
    return found != labels.end() ? found->second : feature;
}

std::vector<std::string_view> runningFeatures(bool mobileBrowser)
{
#if defined(__ANDROID__)
    static_cast<void>(mobileBrowser);
    return {"mobile", "android"};
#elif defined(__EMSCRIPTEN__)
    return mobileBrowser ? std::vector<std::string_view>{"web", "mobile"} : std::vector<std::string_view>{"web"};
#elif defined(_WIN32)
    static_cast<void>(mobileBrowser);
    return {"pc", "windows"};
#else
    static_cast<void>(mobileBrowser);
    return {"pc", "linux"};
#endif
}

std::string settingLabel(std::string_view path)
{
    const std::size_t slash = path.rfind('/');
    const std::string_view last = slash == std::string_view::npos ? path : path.substr(slash + 1);
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 9> spelled{{{"fps", "FPS"},
                                                                                       {"vsync", "V-Sync"},
                                                                                       {"2d", "2D"},
                                                                                       {"3d", "3D"},
                                                                                       {"ui", "UI"},
                                                                                       {"msaa", "MSAA"},
                                                                                       {"fxaa", "FXAA"},
                                                                                       {"aa", "AA"},
                                                                                       {"taa", "TAA"}}};
    std::string label;
    std::size_t start = 0;
    while (start <= last.size())
    {
        std::size_t end = last.find('_', start);
        end = end == std::string_view::npos ? last.size() : end;
        const std::string_view part = last.substr(start, end - start);
        if (!part.empty())
        {
            if (!label.empty())
            {
                label += ' ';
            }
            const auto special = std::ranges::find(spelled, part, &std::pair<std::string_view, std::string_view>::first);
            if (special != spelled.end())
            {
                label += special->second;
            }
            else
            {
                label += static_cast<char>(std::toupper(static_cast<unsigned char>(part.front())));
                label += part.substr(1);
            }
        }
        start = end + 1;
    }
    return label;
}

bool validSettingPath(std::string_view path) noexcept
{
    std::size_t parts = 0;
    std::size_t start = 0;
    while (start <= path.size())
    {
        std::size_t end = path.find('/', start);
        end = end == std::string_view::npos ? path.size() : end;
        const std::string_view part = path.substr(start, end - start);
        if (part.empty() || !std::ranges::all_of(part, [](char character) {
                return std::isalnum(static_cast<unsigned char>(character)) != 0 || character == '_';
            }))
        {
            return false;
        }
        ++parts;
        start = end + 1;
    }
    return parts >= 2;
}

bool settingValueFits(const SettingInfo& setting, const TextValue& value)
{
    switch (setting.kind)
    {
    case SettingKind::Bool:
        return serialization::asBool(value).has_value();
    case SettingKind::Integer:
        return integerOf(value).has_value();
    case SettingKind::Number:
        return serialization::asNumber(value).has_value() && std::isfinite(*serialization::asNumber(value));
    case SettingKind::Text:
    case SettingKind::Scene:
        return serialization::asString(value) != nullptr;
    case SettingKind::Choice:
        return choiceOf(setting, value).has_value();
    case SettingKind::Vector2:
        return vectorOf<math::Vec2>(value, "vec2").has_value();
    case SettingKind::Vector3:
        return vectorOf<math::Vec3>(value, "vec3").has_value();
    case SettingKind::Color:
        return vectorOf<math::Vec4>(value, "vec4").has_value();
    case SettingKind::Texture:
        return assetOf(value).has_value();
    }
    return false;
}

SettingKind kindOfValue(const TextValue& value) noexcept
{
    if (std::holds_alternative<bool>(value))
    {
        return SettingKind::Bool;
    }
    if (std::holds_alternative<std::int64_t>(value))
    {
        return SettingKind::Integer;
    }
    if (std::holds_alternative<double>(value))
    {
        return SettingKind::Number;
    }
    if (serialization::asCall(value, "vec2") != nullptr)
    {
        return SettingKind::Vector2;
    }
    if (serialization::asCall(value, "vec3") != nullptr)
    {
        return SettingKind::Vector3;
    }
    if (serialization::asCall(value, "vec4") != nullptr)
    {
        return SettingKind::Color;
    }
    if (serialization::asCall(value, "asset") != nullptr)
    {
        return SettingKind::Texture;
    }
    return SettingKind::Text;
}

std::optional<TextValue> projectSettingValue(const Project& project, std::string_view path)
{
    if (const SettingInfo* const setting = findProjectSetting(path))
    {
        return setting->read(project);
    }
    const auto custom = std::ranges::find(project.customSettings, path, &CustomSetting::path);
    return custom != project.customSettings.end() ? std::optional(custom->value) : std::nullopt;
}

TextValue defaultSettingValue(const SettingInfo& setting)
{
    static const Project fresh;
    return setting.read(fresh);
}

bool isDefaultSetting(const Project& project, const SettingInfo& setting)
{
    return setting.read(project) == defaultSettingValue(setting);
}

core::Result<void> setProjectSetting(Project& project, std::string_view path, const TextValue& value)
{
    if (const SettingInfo* const setting = findProjectSetting(path))
    {
        if (!settingValueFits(*setting, value) || !setting->write(project, value))
        {
            return core::makeError(core::ErrorCode::InvalidArgument, "{} does not take {}", path, serialization::formatValue(value));
        }
        return {};
    }
    if (const auto custom = std::ranges::find(project.customSettings, path, &CustomSetting::path); custom != project.customSettings.end())
    {
        custom->value = value;
        return {};
    }
    if (!validSettingPath(path))
    {
        return core::makeError(core::ErrorCode::InvalidArgument,
                               "{} is not the path of a setting: two parts or more, such as game/difficulty, of letters, digits and underscores",
                               path);
    }
    project.customSettings.push_back({.path = std::string(path), .value = value});
    return {};
}

void resetProjectSetting(Project& project, const SettingInfo& setting)
{
    static_cast<void>(setting.write(project, defaultSettingValue(setting)));
}

bool settingBool(const Project& project, std::string_view path, bool fallback)
{
    const std::optional<TextValue> value = projectSettingValue(project, path);
    return value ? serialization::asBool(*value).value_or(fallback) : fallback;
}

std::int64_t settingInteger(const Project& project, std::string_view path, std::int64_t fallback)
{
    const std::optional<TextValue> value = projectSettingValue(project, path);
    if (!value)
    {
        return fallback;
    }
    if (const std::optional<bool> flag = serialization::asBool(*value))
    {
        return *flag ? 1 : 0;
    }
    const std::optional<double> real = serialization::asNumber(*value);
    return real && std::isfinite(*real) && std::abs(*real) < 9.0e18 ? static_cast<std::int64_t>(std::llround(*real)) : fallback;
}

double settingNumber(const Project& project, std::string_view path, double fallback)
{
    const std::optional<TextValue> value = projectSettingValue(project, path);
    if (!value)
    {
        return fallback;
    }
    if (const std::optional<bool> flag = serialization::asBool(*value))
    {
        return *flag ? 1.0 : 0.0;
    }
    return serialization::asNumber(*value).value_or(fallback);
}

std::string settingText(const Project& project, std::string_view path, std::string_view fallback)
{
    const std::optional<TextValue> value = projectSettingValue(project, path);
    if (!value)
    {
        return std::string(fallback);
    }
    if (const std::string* const text = serialization::asString(*value))
    {
        return *text;
    }
    if (const std::optional<AssetId> asset = assetOf(*value))
    {
        return asset->isValid() ? asset->uuid.toString() : std::string{};
    }
    return std::string(fallback);
}

math::Vec4 settingVector(const Project& project, std::string_view path, math::Vec4 fallback)
{
    const std::optional<TextValue> value = projectSettingValue(project, path);
    if (!value)
    {
        return fallback;
    }
    if (const std::optional<math::Vec4> four = vectorOf<math::Vec4>(*value, "vec4"))
    {
        return *four;
    }
    if (const std::optional<math::Vec3> three = vectorOf<math::Vec3>(*value, "vec3"))
    {
        return {three->x, three->y, three->z, fallback.w};
    }
    if (const std::optional<math::Vec2> two = vectorOf<math::Vec2>(*value, "vec2"))
    {
        return {two->x, two->y, fallback.z, fallback.w};
    }
    return fallback;
}

void applySettingOverrides(Project& project, std::span<const std::string_view> features)
{
    // Copied first: a setting the overrides change could be one they are kept in.
    const std::vector<SettingOverride> overrides = project.settingOverrides;
    for (const std::string_view feature : features)
    {
        for (const SettingOverride& entry : overrides)
        {
            if (entry.feature != feature)
            {
                continue;
            }
            const SettingInfo* const setting = findProjectSetting(entry.path);
            if (setting != nullptr && !setting->overridable)
            {
                continue;
            }
            static_cast<void>(setProjectSetting(project, entry.path, entry.value));
        }
    }
}

} // namespace devex::asset
