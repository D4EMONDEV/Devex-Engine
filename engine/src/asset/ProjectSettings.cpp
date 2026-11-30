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
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 7> spelled{
        {{"fps", "FPS"}, {"vsync", "V-Sync"}, {"2d", "2D"}, {"3d", "3D"}, {"ui", "UI"}, {"msaa", "MSAA"}, {"fxaa", "FXAA"}}};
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
