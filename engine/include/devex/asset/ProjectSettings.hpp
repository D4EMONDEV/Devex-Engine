#pragma once

#include <devex/core/Error.hpp>
#include <devex/core/Export.hpp>
#include <devex/math/Math.hpp>
#include <devex/serialization/Text.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The settings of a project by their paths, as Godot's ProjectSettings has them: "display/window/size/mode" is the Mode
// of the Size group on the Window page of the Display category. Every setting has a kind, a value in a new project that
// its page brings it back to, and can take another value on some platforms. A project adds settings of its own, which
// its code reads as it reads those of the engine.
namespace devex::asset {

struct Project;

// What a setting holds, which says how its page edits it and how the project writes it.
enum class SettingKind : std::uint8_t
{
    Bool,
    Integer,
    Number,
    Text,
    // One of the words of SettingInfo::choices.
    Choice,
    Vector2,
    Vector3,
    // Red, green, blue and alpha, as vec4(...), in the colours the eye sees.
    Color,
    // A texture of the project, as asset("uuid").
    Texture,
    // The res:// path of a scene of the project.
    Scene,
};

// A setting of the engine.
struct DEVEX_API SettingInfo
{
    // Its first two parts name its page, its third its group on the page when it has four.
    std::string_view path;
    SettingKind kind = SettingKind::Bool;
    // What the page says over it.
    std::string_view tooltip;
    // A Choice: the words the project writes, then what the page shows of each, in the same order.
    std::vector<std::string_view> choices;
    std::vector<std::string_view> choiceLabels;
    // An Integer or a Number: where the page keeps it, when the bounds differ, how far one step moves it and its decimals.
    double minimum = 0.0;
    double maximum = 0.0;
    double step = 0.0;
    int decimals = 2;
    // How the page writes it, as "{} fps", and what it writes for 0 when that means something else ("Unlimited").
    std::string_view format;
    std::string_view zeroText;
    // The game reads it when it starts: changing it shows the next time.
    bool restart = false;
    // It can take another value on some platforms.
    bool overridable = true;
    // Its page offers to bring it back to its value in a new project: not for the name of the game.
    bool revertable = true;
    // Kept in a [setting] section of the project file; without it, in the section it always had.
    bool generic = true;
    // Reads and writes it in a project: a value of another kind is refused.
    serialization::TextValue (*read)(const Project& project) = nullptr;
    bool (*write)(Project& project, const serialization::TextValue& value) = nullptr;
};

// A setting a project adds for its code, such as "game/difficulty": its value says its kind.
struct DEVEX_API CustomSetting
{
    std::string path;
    serialization::TextValue value;

    bool operator==(const CustomSetting&) const = default;
};

// Another value of a setting on the platforms of a feature.
struct DEVEX_API SettingOverride
{
    std::string path;
    // One of settingFeatures().
    std::string feature;
    serialization::TextValue value;

    bool operator==(const SettingOverride&) const = default;
};

// The settings of the engine, in the order their pages show them.
[[nodiscard]] DEVEX_API std::span<const SettingInfo> projectSettings();
[[nodiscard]] DEVEX_API const SettingInfo* findProjectSetting(std::string_view path) noexcept;

// The features an override is for, from the widest: "pc" for the computers, "mobile" for phones and tablets, Android and
// their browsers, "web" for the browsers, then the systems: "windows", "linux", "android".
[[nodiscard]] DEVEX_API std::span<const std::string_view> settingFeatures() noexcept;
// What a page calls a feature: "Mobile", "Web".
[[nodiscard]] DEVEX_API std::string_view featureLabel(std::string_view feature) noexcept;
// The features of the system the program runs on, from the widest; a browser of a phone says so with mobile.
[[nodiscard]] DEVEX_API std::vector<std::string_view> runningFeatures(bool mobileBrowser = false);

// "viewport_width" as a page shows it: "Viewport Width".
[[nodiscard]] DEVEX_API std::string settingLabel(std::string_view path);
// Whether a path can name a setting of the project: two parts or more, of letters, digits and underscores.
[[nodiscard]] DEVEX_API bool validSettingPath(std::string_view path) noexcept;

// The value of a setting of the engine or of the project, as the project has it, overrides aside; nothing for a path
// that names neither.
[[nodiscard]] DEVEX_API std::optional<serialization::TextValue> projectSettingValue(const Project& project, std::string_view path);
// Its value in a new project.
[[nodiscard]] DEVEX_API serialization::TextValue defaultSettingValue(const SettingInfo& setting);
[[nodiscard]] DEVEX_API bool isDefaultSetting(const Project& project, const SettingInfo& setting);
// Sets a setting of the engine, or a setting the project added; a path that names neither adds one to the project.
DEVEX_API core::Result<void> setProjectSetting(Project& project, std::string_view path, const serialization::TextValue& value);
// Brings a setting of the engine back to its value in a new project.
DEVEX_API void resetProjectSetting(Project& project, const SettingInfo& setting);

// Whether a value suits a setting of that kind, as the project file and the page give it.
[[nodiscard]] DEVEX_API bool settingValueFits(const SettingInfo& setting, const serialization::TextValue& value);
// The kind a value of a setting the project added says: a whole number, a text, a vector...
[[nodiscard]] DEVEX_API SettingKind kindOfValue(const serialization::TextValue& value) noexcept;

// The project as the platforms with those features see it: the overrides of each feature applied, in the order given.
DEVEX_API void applySettingOverrides(Project& project, std::span<const std::string_view> features);

// What game code reads of a setting, by its path, with what it gives back when the project has no such setting or one of
// another kind: a number reads from a whole number or a boolean too, a vector fills the parts it lacks from the fallback,
// and the text of a texture is its identifier. In a game, the project is context.assets.source()->project().
[[nodiscard]] DEVEX_API bool settingBool(const Project& project, std::string_view path, bool fallback = false);
[[nodiscard]] DEVEX_API std::int64_t settingInteger(const Project& project, std::string_view path, std::int64_t fallback = 0);
[[nodiscard]] DEVEX_API double settingNumber(const Project& project, std::string_view path, double fallback = 0.0);
[[nodiscard]] DEVEX_API std::string settingText(const Project& project, std::string_view path, std::string_view fallback = {});
[[nodiscard]] DEVEX_API math::Vec4 settingVector(const Project& project, std::string_view path, math::Vec4 fallback = math::Vec4{0.0f});

} // namespace devex::asset
