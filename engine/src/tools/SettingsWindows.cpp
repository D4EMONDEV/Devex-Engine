// Editor Settings and Project Settings, made with the interface of the engine as Godot's are made with
// its controls: the sections at the left, a filter above that finds a setting by its name in all of
// them, and the cards of the section chosen, whose rows edit the settings as the inspector edits
// components. The theme applies as it is changed; the project is written once an edit ends.
#include "SettingsUi.hpp"
#include "EditorLanguage.hpp"

#include "EditorModal.hpp"
#include "NativeWindow.hpp"
#include "FileSearch.hpp"

#include <devex/asset/TranslationData.hpp>
#include <devex/core/Profiler.hpp>
#include <devex/core/Log.hpp>
#include <devex/core/Path.hpp>
#include <devex/platform/ExportTools.hpp>
#include <devex/ui/Color.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <format>
#include <numbers>
#include <string>
#include <unordered_map>
#include <utility>

namespace devex::tools::detail {

using scene::Entity;
using scene::UiRect;
using namespace rects;
using Button = PanelButton;

namespace {

constexpr std::array<std::string_view, 1> single = singleNumber;
constexpr std::array interfaceScales{0.75f, 1.0f, 1.25f, 1.5f, 1.75f, 2.0f, 2.5f};
constexpr std::array<std::string_view, 8> editorPages{"Theme",   "Display", "Viewport", "Script Editors",
                                                      "Compilation", "Network", "Export",   "Shortcuts"};
constexpr std::size_t viewportPage = 2;
constexpr std::size_t scriptsPage = 3;
constexpr std::size_t compilationPage = 4;
constexpr std::size_t networkPage = 5;
constexpr std::size_t exportPage = 6;
constexpr std::size_t shortcutsPage = 7;

// The tools of the exports for Android and the web, as Editor Settings > Export lists them.
struct ExportToolField
{
    const char* label;
    std::filesystem::path platform::ExportToolPaths::*member;
    const char* tooltip;
    // What is said when it is found nowhere, and when the folder chosen is not it.
    const char* missing;
    const char* wrong;
};
constexpr std::array<ExportToolField, 4> exportToolFields{{
    {"Android SDK", &platform::ExportToolPaths::androidSdk, "The SDK that Android Studio installs, which builds and signs games for Android",
     "Not found: install Android Studio, which installs the SDK", "This folder is not an Android SDK"},
    {"Android NDK", &platform::ExportToolPaths::androidNdk, "Builds the C++ of games for Android; empty, the newest of the SDK",
     "Not found: install it from the SDK Manager of Android Studio. Only games with C++ need it.", "This folder is not an Android NDK"},
    {"Java (JDK)", &platform::ExportToolPaths::java, "The JDK that runs Gradle, which packs games for Android: Android Studio comes with one",
     "", "This folder is not a JDK, which holds bin/java"},
    {"Emscripten (emsdk)", &platform::ExportToolPaths::emsdk, "The emsdk folder, which builds the C++ of games for the web",
     "Not found: install emsdk, then run emsdk install 7.0.0 and emsdk activate 7.0.0. Only games with C++ need it.",
     "This folder is not an Emscripten SDK"},
}};
// The pages of the project at fixed places, by the numbers their cards use: those of the General tab the window builds by
// hand, and those of the other tabs, from 6 to 9. The pages the settings by path add come after them.
constexpr std::array<std::string_view, 12> fixedProjectPages{
    "Config", "Window",    "3D",           "Collision", "Sorting",
    "Audio",  "Input Map", "Localization", "Globals",   "Addons", "Run", "Renderer"};
constexpr std::size_t physics3dPage = 2;
constexpr std::size_t audioPage = 5;
constexpr std::size_t runPage = 10;
constexpr std::size_t rendererPage = 11;
constexpr std::size_t noPage = static_cast<std::size_t>(-1);

// Where the pages of the General tab stand, as Godot orders its categories: their path, category and name, and their
// number when it is fixed. A page without one is made when a setting is on it.
struct KnownPage
{
    std::string_view key;
    std::string_view group;
    std::string_view name;
    std::size_t index = noPage;
};
constexpr std::array<KnownPage, 16> knownPages{{
    {"application/config", "Application", "Config", 0},
    {"application/run", "Application", "Run", runPage},
    {"application/boot_splash", "Application", "Boot Splash"},
    {"display/window", "Display", "Window", 1},
    {"input_devices/pointing", "Input Devices", "Pointing"},
    {"physics/common", "Physics", "Common"},
    {"physics/2d", "Physics", "2D"},
    {"physics/3d", "Physics", "3D", physics3dPage},
    {"audio/general", "", "Audio", audioPage},
    {"rendering/renderer", "Rendering", "Renderer", rendererPage},
    {"rendering/textures", "Rendering", "Textures"},
    {"rendering/anti_aliasing", "Rendering", "Anti Aliasing"},
    {"rendering/2d", "Rendering", "2D"},
    {"rendering/environment", "Rendering", "Environment"},
    {"layer_names/collision", "Layer Names", "Collision", 3},
    {"layer_names/sorting", "Layer Names", "Sorting", 4},
}};

// The toggles of Project Settings > Rendering > Android, in the order they show.
struct AndroidRenderingField
{
    std::string_view label;
    bool asset::PlatformRendering::* member;
    std::string_view tip;
};
constexpr std::array androidRenderingFields{
    AndroidRenderingField{"Replace on Phones", &asset::PlatformRendering::enabled,
                          "On Android and in the browsers of phones and tablets, the game draws as below, in place of what its cameras, "
                          "volumes and lights ask for"},
    AndroidRenderingField{"Compatibility", &asset::PlatformRendering::compatibility, "Draws with Compatibility on Android"},
    AndroidRenderingField{"Temporal Antialiasing", &asset::PlatformRendering::temporalAntialiasing, "Unticked, the edges are left as they are"},
    AndroidRenderingField{"Ambient Occlusion", &asset::PlatformRendering::ambientOcclusion, "Unticked, the corners are not darkened"},
    AndroidRenderingField{"Screen Reflections", &asset::PlatformRendering::screenReflections, "Unticked, smooth surfaces reflect the sky alone"},
    AndroidRenderingField{"Bloom", &asset::PlatformRendering::bloom, "Unticked, bright things do not glow"},
    AndroidRenderingField{"Lens Effects", &asset::PlatformRendering::lensEffects, "Depth of field, motion blur, grain and chromatic aberration"},
    AndroidRenderingField{"Volumetric Fog", &asset::PlatformRendering::volumetricFog, "Unticked, the light does not show in the air"},
    AndroidRenderingField{"Global Illumination", &asset::PlatformRendering::globalIllumination,
                          "Unticked, the surfaces do not send each other light as the game runs"},
    AndroidRenderingField{"Light Shadows", &asset::PlatformRendering::lightShadows, "The shadows of the spot and point lights; the sun keeps its own"},
};

// The pages of the editor settings and their categories.
[[nodiscard]] const std::vector<std::string>& editorPageNames()
{
    static const std::vector<std::string> names(editorPages.begin(), editorPages.end());
    return names;
}

[[nodiscard]] const std::vector<PageTree>& editorPageTree()
{
    static const std::vector<PageTree> tree{{"Interface", {0, 1}}, {"", {2}}, {"", {3}}, {"", {4}}, {"", {5}}, {"", {6}}, {"", {7}}};
    return tree;
}

// The pages of the first tab of the project settings, the others being tabs of their own.
[[nodiscard]] constexpr bool isGeneralPage(std::size_t page) noexcept
{
    return page < 6 || page >= runPage;
}

// The parts of the path of a setting.
[[nodiscard]] std::vector<std::string_view> pathParts(std::string_view path)
{
    std::vector<std::string_view> parts;
    std::size_t start = 0;
    while (start <= path.size())
    {
        std::size_t end = path.find('/', start);
        end = end == std::string_view::npos ? path.size() : end;
        parts.push_back(path.substr(start, end - start));
        start = end + 1;
    }
    return parts;
}

// The page of a setting: its first two parts, or its first alone when it has two, as "game" for "game/difficulty".
[[nodiscard]] std::string pageKeyOf(std::string_view path)
{
    const std::vector<std::string_view> parts = pathParts(path);
    return parts.size() <= 2 ? std::string(parts.front()) : std::format("{}/{}", parts[0], parts[1]);
}

// The card of a setting on its page: the third part of a path of four, nothing for the others.
[[nodiscard]] std::string cardOf(std::string_view path)
{
    const std::vector<std::string_view> parts = pathParts(path);
    return parts.size() >= 4 ? asset::settingLabel(parts[2]) : std::string{};
}

[[nodiscard]] math::Vec4 linearOf(math::Vec3 srgb)
{
    return ui::linearFromSrgb(math::Vec4{srgb.x, srgb.y, srgb.z, 1.0f});
}

[[nodiscard]] math::Vec3 srgbOf(math::Vec4 linear)
{
    const math::Vec4 color = ui::srgbFromLinear(math::Vec4{std::clamp(linear.x, 0.0f, 1.0f), std::clamp(linear.y, 0.0f, 1.0f),
                                                           std::clamp(linear.z, 0.0f, 1.0f), 1.0f});
    return math::Vec3{color.x, color.y, color.z};
}

// Whether the settings the window edits differ between two states of the project.
// What the window edits of a project, which it writes and compares. The export settings stay those of the Export window.
void copyEdited(const asset::Project& from, asset::Project& to)
{
    to.name = from.name;
    to.description = from.description;
    to.version = from.version;
    to.startupScene = from.startupScene;
    to.renderingMethod = from.renderingMethod;
    to.androidRendering = from.androidRendering;
    to.physics = from.physics;
    to.window = from.window;
    to.run = from.run;
    to.rendering = from.rendering;
    to.audio = from.audio;
    to.input = from.input;
    to.sorting = from.sorting;
    to.localization = from.localization;
    to.globals = from.globals;
    to.addons = from.addons;
    to.customSettings = from.customSettings;
    to.settingOverrides = from.settingOverrides;
}

[[nodiscard]] bool differs(const asset::Project& first, const asset::Project& second)
{
    asset::Project edited = second;
    copyEdited(first, edited);
    return edited != second;
}

} // namespace

void placeRight(scene::Scene& scene, Entity entity, float right, float width)
{
    UiRect& rect = scene.get<UiRect>(entity);
    rect.anchorMin = {1.0f, 0.0f};
    rect.anchorMax = {1.0f, 1.0f};
    rect.offsetMin = {-right - width, 0.0f};
    rect.offsetMax = {-right, 0.0f};
}

UiRect rightButton(float size, float right)
{
    return UiRect{.anchorMin = {1.0f, 0.5f}, .anchorMax = {1.0f, 0.5f}, .offsetMin = {-right - size, -size * 0.5f}, .offsetMax = {-right, size * 0.5f}};
}

void numberCursor(ToolsState& state, UiPanel& panel)
{
    const ui::UiWorld& world = panel.world();
    const Entity pointed = world.held().isValid() ? world.held() : world.hovered();
    if (pointed.isValid() && panel.scene().isAlive(pointed) && panel.scene().has<scene::UiNumberField>(pointed) &&
        world.editedField() != pointed)
    {
        state.input.cursor = platform::Cursor::ResizeHorizontal;
    }
}

EditorUiKit& editorUiKit(ToolsState& state)
{
    if (!state.uiKit)
    {
        state.uiKit = std::make_shared<EditorUiKit>(state.renderer, state.icons, state.platform.baseDirectory() / "resources" / "fonts");
        // Every panel can preview project images, even when the inspector has never been opened.
        state.uiKit->setAssetImages(
            [&state](asset::AssetId id) { return state.textures ? state.textures(id) : render::TextureHandle{}; },
            [&state](asset::AssetId id) {
                const math::Extent2D size = state.textureSizes ? state.textureSizes(id) : math::Extent2D{};
                return math::Vec2{static_cast<float>(size.width), static_cast<float>(size.height)};
            },
            [&state](asset::AssetId id) -> std::optional<ui::SpriteImage> {
                const asset::AssetInfo* const info = state.database != nullptr ? state.database->find(id) : nullptr;
                if (info == nullptr || info->type != asset::AssetType::Sprite || !state.sprites)
                {
                    return std::nullopt;
                }
                const std::shared_ptr<const asset::SpriteData> sprite = state.sprites(id);
                if (sprite == nullptr || !state.textures)
                {
                    return ui::SpriteImage{};
                }
                return ui::SpriteImage{.texture = state.textures(sprite->texture),
                                       .uv = sprite->uvRect(),
                                       .size = math::Vec2{static_cast<float>(sprite->width), static_cast<float>(sprite->height)}};
            });
    }
    return *state.uiKit;
}

bool beginFormWindow(ToolsState& state, const char* title, bool* open, float width, float height)
{
    // In a window of the system, as Godot opens its own, where there can be one.
    if (*open && !state.nativeFormsUnavailable)
    {
        std::shared_ptr<NativeFormWindow>& native = state.nativeWindows[title];
        if (!native)
        {
            const float size = themeMetrics().lineHeight;
            native = NativeFormWindow::open(state, title, math::Vec2(size * width, size * height));
            if (native)
            {
                native->input.begin(state.platform.windowInput(native->window.id()), state.clock, state.input.delta());
            }
        }
        if (native)
        {
            native->used = true;
            if (state.platform.takeWindowCloseRequest(native->window.id()))
            {
                *open = false;
                return false;
            }
            // What the form reads of the devices is what happens over its window.
            std::swap(state.input, native->input);
            editorUiKit(state).setNativeHost(native.get());
            return true;
        }
        state.nativeWindows.erase(title);
        state.nativeFormsUnavailable = true;
    }
    if (takeModalClose(state, title))
    {
        *open = false;
    }
    if (!*open)
    {
        closeModal(state, title);
        return false;
    }
    // As the windows of settings of Godot: over the editor, which waits until they close.
    if (std::ranges::find(state.modals, title) == state.modals.end())
    {
        openModal(state, title);
    }
    const float line = themeMetrics().lineHeight;
    return beginModal(state, title, math::Vec2(line * width, line * height), title);
}

void endFormWindow(ToolsState& state)
{
    EditorUiKit& kit = editorUiKit(state);
    if (NativeFormWindow* const native = kit.nativeHost())
    {
        kit.setNativeHost(nullptr);
        std::swap(state.input, native->input);
        // One pointer for the whole system, in the shape of what it is over.
        if (native->window.hasMouseFocus())
        {
            state.input.cursor = native->input.cursor;
        }
        return;
    }
    endModal(state);
}

// ---- The frame of the windows of settings ----

SettingsUi::SettingsUi(std::uint32_t surface)
    : FormUi(surface)
{
}

void SettingsUi::clearAll()
{
    ui::UiWorld& world = panel.world();
    if (built)
    {
        clearForm();
    }
    std::vector<Entity> children;
    for (Entity child = scene().firstChild(panel.canvas()); child.isValid(); child = scene().nextSibling(child))
    {
        children.push_back(child);
    }
    for (const Entity child : children)
    {
        if (scene().has<scene::UiPopup>(child))
        {
            world.closePopup(scene(), child);
        }
        scene().destroyEntity(child);
    }
    pages.clear();
    sections.clear();
    formRows.clear();
    grids.clear();
    pageEntities.clear();
    top = filter = list = scroll = content = sidebar = heading = noMatches = Entity{};
    tabs.clear();
    closeRequested = false;
    filterDirty = true;
    colorPopup = picker = hexField = channelRow = Entity{};
    channels = {};
    editingField = endedField = Entity{};
    built = false;
    signature.clear();
}

void SettingsUi::setFont(float size) noexcept
{
    FormUi::setFont(size);
    line = std::round(font * 2.0f);
    headerHeight = std::round(font * 2.25f);
}

void SettingsUi::buildFrame(EditorUiKit& kit, std::span<const std::string> names, std::span<const PageTree> tree, bool projectWindow)
{
    built = true;
    builtFont = font;
    projectTabs = projectWindow;
    filterDirty = true;
    const float margin = std::round(font * 0.8f);
    const float listWidth = std::round(font * 14.0f);
    const float tabsHeight = projectTabs ? line + margin : 0;
    const float below = margin * 2 + line + tabsHeight;
    const float footerHeight = line + margin * 2;
    const Entity root = add({}, "Settings", whole());
    if (projectTabs)
    {
        const auto strip = add(root, "Project Sections",
                               UiRect{.anchorMin = {0, 0},
                                      .anchorMax = {1, 0},
                                      .offsetMin = {margin, margin},
                                      .offsetMax = {-margin, margin + line}});
        scene().add<scene::UiLayout>(strip, scene::UiLayout{.kind = scene::UiLayoutKind::Row,
                                                            .spacing = gap,
                                                            .align = scene::TextAlign::Left});
        static constexpr std::array titles{"General", "Input Map", "Localization", "Globals",
                                           "Addons"};
        static constexpr std::array icons{Icon::Settings, Icon::Keyboard, Icon::Languages,
                                          Icon::Globe, Icon::Package};
        tabs.clear();
        for (std::size_t i = 0; i < titles.size(); ++i)
            tabs.push_back(button(kit, strip, icons[i], titles[i], "flat", 0, line));
    }
    top = add(root, "Top",
              UiRect{.anchorMin = {0, 0},
                     .anchorMax = {1, 0},
                     .offsetMin = {margin, margin + tabsHeight},
                     .offsetMax = {-margin, margin + tabsHeight + line}});
    filter = searchField(kit, top,
                         UiRect{.anchorMin = {0, 0},
                                .anchorMax = {1, 1},
                                .offsetMin = {0, 0},
                                .offsetMax = {projectTabs ? 0 : -font * 16, 0}},
                         "", "Filter Settings");
    tooltip(filter, "Search every category by words in a setting or section name");
    clearSearch = toolButton(kit, filter, Icon::Close, rightButton(closeButtonSize(), 0));
    tooltip(clearSearch.entity, "Clear the settings filter");
    scene().get<scene::UiInput>(filter).padding.x = font * 1.9f;
    sidebar = add(root, "Sections Scroll",
                  UiRect{.anchorMin = {0, 0},
                         .anchorMax = {0, 1},
                         .offsetMin = {margin, below},
                         .offsetMax = {margin + listWidth, -footerHeight}},
                  "list");
    scene().add<scene::UiImage>(sidebar);
    scene().add<scene::UiScroll>(sidebar);
    list = add(sidebar, "Sections",
               UiRect{.anchorMin = {0, 0},
                      .anchorMax = {1, 0},
                      .offsetMin = {pad, pad},
                      .offsetMax = {-pad, pad + static_cast<float>(names.size()) * (line + gap)}});
    scene().add<scene::UiLayout>(list, scene::UiLayout{.kind = scene::UiLayoutKind::Column,
                                                       .spacing = gap,
                                                       .align = scene::TextAlign::Left});
    // A row of the tree: its text after the room of an arrow, further in under a category.
    const float gutter = std::min(line, 28.0f);
    const auto pageRow = [&](std::size_t page, int group) {
        Page& made = pages[page];
        made.name = names[page];
        made.group = group;
        made.button = button(kit, list, {}, names[page], "row", -1, line, scene::TextAlign::Left);
        scene().get<scene::UiLayout>(made.button.entity).padding.x = gutter + (group >= 0 ? font * 0.9f : 0.0f);
    };
    pages.resize(names.size());
    pageGroups.clear();
    for (const PageTree& entry : tree)
    {
        const int group = entry.group.empty() ? -1 : static_cast<int>(pageGroups.size());
        if (group >= 0)
        {
            const Entity row = add(list, "Category", wide(line), "row");
            scene().add<scene::UiImage>(row);
            scene().add<scene::UiButton>(row);
            scene().add<scene::UiFoldout>(row, scene::UiFoldout{.expanded = true, .arrowColor = linearColor(themeColors().textDim)});
            text(row, UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 1.0f}, .offsetMin = {gutter, 0.0f}, .offsetMax = {0.0f, 0.0f}}, entry.group, "text");
            pageGroups.push_back({.row = row, .name = entry.group});
        }
        for (const std::size_t page : entry.pages)
        {
            if (page < names.size())
            {
                pageRow(page, group);
            }
        }
    }
    if (projectTabs)
    {
        // The pages of the other tabs show in the list while a search goes through them.
        for (std::size_t page = 0; page < names.size(); ++page)
        {
            if (!isGeneralPage(page))
            {
                pageRow(page, -1);
            }
        }
    }
    scene().get<UiRect>(list).offsetMax.y = pad + static_cast<float>(names.size() + pageGroups.size()) * (line + gap);
    heading = text(root,
                   UiRect{.anchorMin = {0, 0},
                          .anchorMax = {1, 0},
                          .offsetMin = {margin + listWidth + margin, below},
                          .offsetMax = {-margin, below + line}},
                   "", "text", true);
    // The page says what it is by the list beside it, as in Godot.
    scene().get<UiRect>(heading).visible = false;
    buildForm(root, UiRect{.anchorMin = {0, 0},
                           .anchorMax = {1, 1},
                           .offsetMin = {margin + listWidth + margin, below},
                           .offsetMax = {-margin, -footerHeight}});
    noMatches = text(root,
                     UiRect{.anchorMin = {0, 0},
                            .anchorMax = {1, 1},
                            .offsetMin = {margin + listWidth + margin, below + line * 2},
                            .offsetMax = {-margin, -footerHeight}},
                     "No matching settings.", "dim", false, scene::TextAlign::Center);
    scene().get<UiRect>(noMatches).visible = false;
    const auto footer = add(root, "Footer",
                            UiRect{.anchorMin = {0, 1},
                                   .anchorMax = {1, 1},
                                   .offsetMin = {margin, -footerHeight + margin},
                                   .offsetMax = {-margin, -margin}});
    saveStatus = text(footer,
                      UiRect{.anchorMin = {0, 0},
                             .anchorMax = {1, 1},
                             .offsetMin = {0, 0},
                             .offsetMax = {-font * 9, 0}},
                      "Changes are saved automatically.", "dim");
    close = button(kit, footer, {}, "Close", "button", font * 8, line);
    UiRect& closeRect = scene().get<UiRect>(close.entity);
    closeRect.anchorMin = {0.5f, 0.0f};
    closeRect.anchorMax = {0.5f, 1.0f};
    closeRect.offsetMin = {-font * 4.0f, 0.0f};
    closeRect.offsetMax = {font * 4.0f, 0.0f};
    buildColorPopup();
    panel.setKeyboardNavigation(false);
}

Section& SettingsUi::pageCard(EditorUiKit& kit, std::size_t page, std::string name)
{
    Section& section = card(kit, std::move(name));
    section.page = static_cast<int>(page);
    // The settings of the tree are rows under a title. The other tabs keep their cards, which are lists of their own.
    if (!projectTabs || isGeneralPage(page))
    {
        makePlain(section);
    }
    filterDirty = true;
    return section;
}

void SettingsUi::applyFilter()
{
    const std::string& wanted = scene().get<scene::UiText>(filter).text;
    const bool searching = wanted.find_first_not_of(" \t\r\n") != std::string::npos;
    revealFiltered = searching;
    scene().get<UiRect>(clearSearch.entity).visible = !wanted.empty();
    if (filterDirty || wanted != appliedFilter || selected != appliedPage)
    {
        if (wanted != appliedFilter || selected != appliedPage)
            scene().get<scene::UiScroll>(scroll).offset = math::Vec2{0};
        appliedFilter = wanted;
        appliedPage = selected;
        filterDirty = false;
        std::unordered_map<std::uint32_t, std::string> labels;
        for (const auto& row : formRows)
            labels[row.row.index] = scene().get<scene::UiText>(row.label).text;
        // In English or in the language of the editor, with or without the accents.
        const std::string sought = foldedText(wanted);
        std::vector<bool> found(pages.size(), false);
        bool anyFound = false;
        for (auto& section : sections)
        {
            if (section.page < 0 || static_cast<std::size_t>(section.page) >= pages.size())
                continue;
            const auto page = static_cast<std::size_t>(section.page);
            // The category of the page is part of what it is found by, as the path of a setting in Godot.
            const std::string category = pages[page].group >= 0 && static_cast<std::size_t>(pages[page].group) < pageGroups.size()
                                             ? pageGroups[static_cast<std::size_t>(pages[page].group)].name
                                             : std::string{};
            const bool whole =
                !searching || matchesFileSearch(searchTerms(category) + " " + searchTerms(pages[page].name) + " " + searchTerms(section.name), sought);
            bool any = whole;
            std::vector<bool> groups(section.groups.size(), false);
            for (auto& entry : section.lines)
            {
                if (entry.heading)
                    continue;
                std::string terms = searchTerms(category) + " " + searchTerms(pages[page].name) + " " + searchTerms(section.name);
                if (entry.group >= 0)
                    terms += " " + searchTerms(section.groups[static_cast<std::size_t>(entry.group)]);
                if (auto row = labels.find(entry.entity.index); row != labels.end())
                    terms += " " + searchTerms(row->second);
                else if (auto* label = scene().tryGet<scene::UiText>(entry.entity))
                    terms += " " + searchTerms(label->text);
                entry.filtered = !whole && !matchesFileSearch(terms, sought);
                if (!entry.filtered && entry.shown)
                {
                    any = true;
                    if (entry.group >= 0)
                        groups[static_cast<std::size_t>(entry.group)] = true;
                }
            }
            for (auto& entry : section.lines)
                if (entry.heading)
                    entry.filtered = !whole && !groups[static_cast<std::size_t>(entry.group)];
            section.hidden = searching ? !any : page != selected;
            found[page] = found[page] || any;
            anyFound = anyFound || !section.hidden;
        }
        scene().get<UiRect>(noMatches).visible = searching && !anyFound;
        for (std::size_t i = 0; i < pages.size(); ++i)
        {
            scene().get<UiRect>(pages[i].button.entity).style =
                !searching && i == selected ? "row_selected" : "row";
            scene().get<UiRect>(pages[i].button.label).opacity = !searching || found[i] ? 1 : 0.45f;
        }
    }
    const bool showSidebar = !projectTabs || searching || isGeneralPage(selected);
    scene().get<UiRect>(sidebar).visible = showSidebar;
    for (std::size_t i = 0; i < pages.size(); ++i)
    {
        const bool open = pages[i].group < 0 || pageGroups[static_cast<std::size_t>(pages[i].group)].open;
        scene().get<UiRect>(pages[i].button.entity).visible = searching || ((!projectTabs || isGeneralPage(i)) && open);
    }
    for (const PageGroup& group : pageGroups)
    {
        scene().get<scene::UiFoldout>(group.row).expanded = searching || group.open;
    }
    const float left = font * (showSidebar ? 15.6f : 0.8f);
    // The labels on one half and what they set on the other, as wide as the window lets them.
    labelWidth = std::max(font * 8.0f, (panel.size().x - left - font * 1.6f) * 0.5f);
    scene().get<UiRect>(scroll).offsetMin.x = left;
    scene().get<UiRect>(heading).offsetMin.x = left + font * 0.3f;
    scene().get<UiRect>(noMatches).offsetMin.x = left;
    scene().get<scene::UiText>(heading).text =
        searching ? "Search Results"
                  : std::string(editorText(projectTabs && isGeneralPage(selected) ? "General / " : "")).append(editorText(pages[selected].name));
    const std::size_t activeTab = isGeneralPage(selected) ? 0 : selected - 5;
    for (std::size_t i = 0; i < tabs.size(); ++i)
        scene().get<UiRect>(tabs[i].entity).style =
            !searching && i == activeTab ? "row_selected" : "flat";
}

void SettingsUi::answerFrame()
{
    const ui::UiWorld& world = panel.world();
    const auto select = [&](std::size_t page)
    {
        selected = page;
        scene().get<scene::UiText>(filter).text.clear();
        filterDirty = true;
    };
    for (std::size_t i = 0; i < pages.size(); ++i)
        if (world.wasClicked(pages[i].button.entity))
            select(i);
    for (std::size_t i = 0; i < tabs.size(); ++i)
        if (world.wasClicked(tabs[i].entity))
            select(i == 0 ? 0 : i + 5);
    for (PageGroup& group : pageGroups)
        if (world.wasChanged(group.row))
            group.open = !group.open;
    if (world.wasClicked(clearSearch.entity))
        scene().get<scene::UiText>(filter).text.clear();
    closeRequested = world.wasClicked(close.entity);
}

// ---- Editor Settings ----

// The theme of the editor and the sizes of its text, which apply as they change and are saved with
// the settings of the user once an edit ends.
struct EditorSettingsUi : SettingsUi
{
    EditorSettingsUi()
        : SettingsUi(editorSettingsSurface)
    {
    }

    Entity preset;
    Entity baseColor;
    Entity accentColor;
    Entity contrast;
    Entity scale;
    Entity fontSize;
    Entity codeFontSize;
    Entity updateContinuously;
    Entity autosaveMinutes;
    Entity checkForUpdates;
    Entity editorLanguage;
    Button reset;
    // Editor Settings > Export: a folder per tool, and what is found.
    struct ToolFields
    {
        Entity path;
        Button browse;
        Entity status;
    };
    std::array<ToolFields, exportToolFields.size()> toolFields;
    // The paths that the lines under the fields tell of: the tools are looked for again once one changes.
    std::optional<platform::ExportToolPaths> describedTools;
    struct EditorFields
    {
        std::size_t section = 0;
        Entity mode;
        Entity executableLabel;
        Entity executableRow;
        Entity executable;
        Entity argumentsLabel;
        Entity argumentsRow;
        Entity arguments;
        Entity pathRow;
        Entity path;
        Entity explanation;
        Button browse;
        bool custom = false;
    };
    std::array<EditorFields, 3> editors;
    std::vector<InstalledScriptEditor> installedEditors;
    bool detectedEditors = false;
    Button detectEditors;
    Entity detectionStatus;
    Entity automaticCompilation;
    struct ServerFields
    {
        Entity enabled;
        Entity executable;
        Entity arguments;
        Entity detected;
    };
    std::array<ServerFields, 2> servers;
    std::array<std::filesystem::path, 2> detectedServers;
    bool serversDetected = false;
    Button restartServers;
    Entity wrapLines;
    Entity playMode;
    Entity playPlacement;
    std::vector<Entity> playPosition;
    Entity saveBeforePlay;
    Entity terminalMode;
    std::array<Entity, viewportNumbers.size()> viewportNumberFields{};
    std::array<Entity, viewportColors.size()> viewportColorFields{};
    std::array<Entity, viewportToggles.size()> viewportToggleFields{};
    std::array<Entity, navigationNumbers.size()> navigationNumberFields{};
    std::array<Entity, navigationToggles.size()> navigationToggleFields{};
    // The text editor: the width of a tab and what it shows.
    Entity tabSize;
    Entity lineNumbers;
    Entity codeFolding;
    Entity autoIndent;
    Entity highlightCurrentLine;
    // Editor Settings > Shortcuts: the keys of each action, which a click waits for, its own keys again, or none.
    struct ShortcutRow
    {
        Button bind;
        Button reset;
        Button clear;
    };
    std::array<ShortcutRow, shortcutCount> shortcutRows{};
    // Editor Settings > Display > Layouts: the name to save the panels under, and a line for each layout saved.
    struct LayoutRow
    {
        Entity row;
        Entity name;
        Button apply;
        Button remove;
    };
    Entity layoutName;
    Button saveLayout;
    std::array<LayoutRow, savedLayoutLimit> layoutRows{};
    std::size_t layoutSection = 0;
    std::optional<Shortcut> capturing;
    // The colour the picker edits: 0 the base, 1 the accent, then the viewport colours.
    std::optional<int> editedColor;

    void build(EditorUiKit& kit);
    void update(ToolsState& state, EditorUiKit& kit, core::Duration delta);
};

void EditorSettingsUi::build(EditorUiKit& kit)
{
    buildFrame(kit, editorPageNames(), editorPageTree(), false);
    const float width = kit.textWidth(EditorUiKit::regularFont(), "Reset to Defaults", font) + font * 3.6f;
    reset = button(kit, top, Icon::Refresh, "Reset to Defaults", "button", width, line);
    placeRight(scene(), reset.entity, 0.0f, width);
    tooltip(reset.entity, "Resets the settings of the selected page");

    Section& theme = pageCard(kit, 0, "");
    const FormRow presetRow = formRow(theme, "Preset");
    preset = choice(presetRow.editor);
    tooltip(presetRow.row, "Colours to start from: choosing one sets the base, the accent and the contrast");
    baseColor = swatch(kit, formRow(theme, "Base Color").editor, false);
    accentColor = swatch(kit, formRow(theme, "Accent Color").editor, false);
    const FormRow contrastRow = formRow(theme, "Contrast");
    contrast = numbers(contrastRow.editor, single, {.minValue = -0.5f, .maxValue = 1.0f, .dragSpeed = 0.005f, .decimals = 2}).front();
    tooltip(contrastRow.row, "How much darker the backgrounds around panels and fields are; below zero, lighter");

    Section& display = pageCard(kit, 1, "Display");
    const FormRow scaleRow = formRow(display, "Interface Scale");
    scale = choice(scaleRow.editor);
    tooltip(scaleRow.row, "The size of the whole interface; Auto follows the scale of the display");
    const scene::UiNumberField points{.minValue = 10.0f, .maxValue = 22.0f, .step = 1.0f, .dragSpeed = 0.05f, .decimals = 0, .format = "{} pt"};
    fontSize = numbers(formRow(display, "Font Size").editor, single, points).front();
    codeFontSize = numbers(formRow(display, "Code Font Size").editor, single, points).front();
    note(&display, "Code Font Size is that of the text editor and the output.", "dim");
    const FormRow languageRow = formRow(display, "Editor Language");
    editorLanguage = choice(languageRow.editor);
    tooltip(languageRow.row, "The language of the editor; Auto follows that of the system");
    note(&display, "The language shows the next time the editor starts.", "dim");
    {
        layoutSection = sections.size();
        Section& layouts = pageCard(kit, 1, "Layouts");
        const FormRow nameRow = formRow(layouts, "Save Panels As");
        const float saveWidth = std::round(font * 7.0f);
        layoutName = field(nameRow.editor, UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 1.0f}, .offsetMin = {0.0f, 0.0f},
                                                   .offsetMax = {-saveWidth - gap, 0.0f}},
                           "", "Layout name");
        saveLayout = button(kit, nameRow.editor, Icon::Save, "Save", "button", saveWidth, line - 4.0f);
        placeRight(scene(), saveLayout.entity, 0.0f, saveWidth);
        tooltip(saveLayout.entity, "Keeps where the panels are, under this name: a layout of the same name is replaced");
        const float tool = closeButtonSize();
        for (LayoutRow& made : layoutRows)
        {
            const FormRow row = formRow(layouts, "");
            made.row = row.row;
            made.name = text(row.editor, UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 1.0f}, .offsetMin = {0.0f, 0.0f},
                                                .offsetMax = {-tool * 2.0f - gap * 2.0f, 0.0f}},
                             "", "dim");
            asWritten(made.name);
            made.apply = toolButton(kit, row.editor, Icon::LayoutDashboard, rightButton(tool, tool + gap));
            made.remove = toolButton(kit, row.editor, Icon::Trash, rightButton(tool, 0.0f));
            tooltip(made.apply.entity, "Puts the panels where this layout keeps them");
            tooltip(made.remove.entity, "Forgets this layout");
        }
        note(&layouts, "Editor > Editor Layout puts the panels back as a layout keeps them, in every project.", "dim", 2.0f);
    }
    Section& performance = pageCard(kit, 1, "Performance");
    const FormRow updateRow = formRow(performance, "Update Continuously");
    updateContinuously = toggle(updateRow.editor);
    tooltip(updateRow.row, "Draws the editor at every frame, even when nothing changes: for measuring performance");
    note(&performance, "Off, the editor draws only while something moves or the user acts, and rests in between.", "dim", 2.0f);
    Section& autosave = pageCard(kit, 1, "Autosave");
    const FormRow autosaveRow = formRow(autosave, "Minutes Between Copies");
    autosaveMinutes = numbers(autosaveRow.editor, single, scene::UiNumberField{.minValue = 0.0f, .maxValue = 120.0f, .step = 1.0f, .dragSpeed = 0.1f, .decimals = 0}).front();
    tooltip(autosaveRow.row, "0 keeps no copies");
    note(&autosave, "Copies go to .devex/autosave and are offered back after a crash. Your files only change when you save.", "dim");

    Section& network = pageCard(kit, networkPage, "");
    const FormRow updatesRow = formRow(network, "Check for Updates");
    checkForUpdates = toggle(updatesRow.editor);
    tooltip(updatesRow.row, "Tells the project list to say when a newer Devex is out");
    note(&network, "At most once a day, the project list asks GitHub for the versions of Devex. Nothing of your projects is sent, and without a connection it says nothing.", "dim", 2.0f);

    Section& tools = pageCard(kit, exportPage, "");
    for (std::size_t i = 0; i < exportToolFields.size(); ++i)
    {
        ToolFields& fields = toolFields[i];
        tooltip(note(&tools, exportToolFields[i].label, "dim"), exportToolFields[i].tooltip);
        const Entity row = actions(&tools);
        scene().remove<scene::UiLayout>(row);
        auto pathRect = whole();
        pathRect.offsetMax.x -= line + gap;
        const Entity clip = add(row, exportToolFields[i].label, pathRect);
        scene().get<UiRect>(clip).clipChildren = true;
        fields.path = textField(clip);
        fields.browse = toolButton(kit, row, Icon::FolderOpen, rightButton(line, 0.0f));
        tooltip(fields.browse.entity, "Choose the folder");
        fields.status = note(&tools, "", "dim", 2.0f);
    }
    note(&tools,
         "Empty, a tool is looked for through the environment (ANDROID_HOME, ANDROID_NDK_HOME, JAVA_HOME, EMSDK) and where it is "
         "usually installed, and what is found shows dimmed. A folder chosen here passes before all.",
         "dim", 3.0f);
    describedTools.reset();

    // The keys of the actions, by the categories of Godot's list.
    {
        const float tool = closeButtonSize();
        const float bindWidth = std::round(font * 13.0f);
        std::string_view category;
        for (std::size_t i = 0; i < shortcutCount; ++i)
        {
            const ShortcutInfo& info = shortcutInfos()[i];
            if (i == 0 || info.category != category)
            {
                category = info.category;
                static_cast<void>(pageCard(kit, shortcutsPage, std::string(category)));
            }
            const FormRow row = formRow(sections.back(), std::string(info.label));
            ShortcutRow& made = shortcutRows[i];
            made.bind = button(kit, row.editor, std::nullopt, "None", "button", bindWidth, line - 4.0f);
            placeRight(scene(), made.bind.entity, tool * 2.0f + gap * 2.0f, bindWidth);
            made.reset = toolButton(kit, row.editor, Icon::Undo, rightButton(tool, tool + gap));
            made.clear = toolButton(kit, row.editor, Icon::Trash, rightButton(tool, 0.0f));
            tooltip(made.bind.entity, "Click, then press the keys; Escape leaves them as they are");
            tooltip(made.reset.entity, "Back to its own keys");
            tooltip(made.clear.entity, "No keys");
        }
        note(&sections.back(), "A letter follows the layout of the keyboard, as the other shortcuts of the editor do: Ctrl+Z "
                               "undoes on a French keyboard too.",
             "dim", 2.0f);
    }

    Section& handles = pageCard(kit, viewportPage, "Handles and Lines");
    for (std::size_t i = 0; i < 4; ++i)
    {
        const auto& field = viewportNumbers[i];
        viewportNumberFields[i] = numbers(formRow(handles, std::string(field.label)).editor, single,
                                          {.minValue = field.minimum,
                                           .maxValue = field.maximum,
                                           .dragSpeed = i == 0 || i == 3 ? 0.5f : 0.02f,
                                           .decimals = i == 0 || i == 3 ? 0 : 1,
                                           .format = "{} px"})
                                      .front();
    }
    note(&handles,
         "Sizes are viewport pixels. Handle Size also changes the area used to pick the handles.",
         "dim", 3.0f);
    Section& grid = pageCard(kit, viewportPage, "Grid");
    for (std::size_t i = 4; i < viewportNumbers.size(); ++i)
    {
        const auto& field = viewportNumbers[i];
        viewportNumberFields[i] = numbers(formRow(grid, std::string(field.label)).editor, single,
                                          {.minValue = field.minimum,
                                           .maxValue = field.maximum,
                                           .dragSpeed = 0.01f,
                                           .decimals = 2})
                                      .front();
    }
    note(&grid,
         "Grid Unit is in world units. The grid adapts its subdivisions to the zoom in 2D and 3D.",
         "dim", 3.0f);
    for (std::size_t i = 4; i < viewportColors.size(); ++i)
        viewportColorFields[i] =
            swatch(kit, formRow(grid, std::string(viewportColors[i].label)).editor, false);
    Section& axes = pageCard(kit, viewportPage, "Axes and Hover");
    for (std::size_t i = 0; i < 4; ++i)
        viewportColorFields[i] =
            swatch(kit, formRow(axes, std::string(viewportColors[i].label)).editor, false);
    Section& visibility = pageCard(kit, viewportPage, "Visibility");
    for (std::size_t i = 0; i < viewportToggles.size(); ++i)
        viewportToggleFields[i] =
            toggle(formRow(visibility, std::string(viewportToggles[i].label)).editor);
    note(&visibility,
         "Scene Icons is the master switch for cameras, lights and audio. Physics shapes otherwise "
         "show for the selection; All Collision Shapes shows every shape.",
         "dim", 5.0f);
    note(&visibility,
         "These preferences are saved for the editor and do not change the game's rendering or "
         "physics.",
         "dim", 3.0f);
    Section& navigation = pageCard(kit, viewportPage, "Navigation");
    for (std::size_t i = 0; i < navigationNumbers.size(); ++i)
    {
        const auto& field = navigationNumbers[i];
        const bool speed = field.member == &ViewportSettings::freelookBaseSpeed;
        navigationNumberFields[i] = numbers(formRow(navigation, std::string(field.label)).editor, single,
                                            {.minValue = field.minimum,
                                             .maxValue = field.maximum,
                                             .dragSpeed = speed ? 0.1f : 0.01f,
                                             .decimals = speed ? 1 : 2,
                                             .format = speed ? "{} m/s" : "{}"})
                                        .front();
    }
    for (std::size_t i = 0; i < navigationToggles.size(); ++i)
        navigationToggleFields[i] = toggle(formRow(navigation, std::string(navigationToggles[i].label)).editor);
    note(&navigation,
         "The right button flies with W A S D, from the base speed, which the wheel changes while flying. The middle "
         "button pans, the left one with Alt orbits, and the wheel zooms.",
         "dim", 3.0f);

    constexpr std::array<std::string_view, 3> categories{"C#", "C++", "Devex Files"};
    Section& detection = pageCard(kit, scriptsPage, "Installed Editors");
    detectEditors = action(kit, actions(&detection), Icon::Refresh, "Detect Editors");
    detectionStatus = note(&detection, "", "dim", 2.0f);
    for (std::size_t i = 0; i < editors.size(); ++i)
    {
        EditorFields& fields = editors[i];
        fields.section = sections.size();
        Section& section = pageCard(kit, scriptsPage, std::string(categories[i]));
        fields.mode = choice(formRow(section, "Open With").editor);
        fields.pathRow = actions(&section);
        scene().remove<scene::UiLayout>(fields.pathRow);
        scene().get<UiRect>(fields.pathRow).clipChildren = true;
        fields.path = text(fields.pathRow, whole(), "", "dim");
        fields.explanation = note(&section, "", "dim", 2.0f);
        fields.executableLabel = note(&section, "Executable", "dim");
        fields.executableRow = actions(&section);
        scene().remove<scene::UiLayout>(fields.executableRow);
        auto executableRect = whole();
        executableRect.offsetMax.x -= line + gap;
        const Entity executableClip = add(fields.executableRow, "Executable", executableRect);
        scene().get<UiRect>(executableClip).clipChildren = true;
        fields.executable = textField(executableClip, "Path to the editor executable");
        fields.browse = toolButton(kit, fields.executableRow, Icon::FolderOpen, rightButton(line, 0.0f));
        tooltip(fields.browse.entity, "Choose the external editor executable");
        fields.argumentsLabel = note(&section, "Arguments (optional)", "dim");
        fields.argumentsRow = actions(&section);
        scene().remove<scene::UiLayout>(fields.argumentsRow);
        scene().get<UiRect>(fields.argumentsRow).clipChildren = true;
        fields.arguments = textField(fields.argumentsRow);
        tooltip(fields.arguments, "{file}: full file path; {project}: Devex project folder; {project_file}: Game.csproj or CMakeLists.txt; {project_dir}: code folder. Default arguments load the project in recognized IDEs.");
    }
    Section& help = pageCard(kit, scriptsPage, "Opening Files");
    note(&help, "Double-click a script to open it with the chosen editor. Edit in Devex Script always uses the built-in editor.", "dim", 3.0f);
    note(&help, "Devex Files selects the text editor for .dvx files. Scenes and assets keep their visual editors.", "dim", 3.0f);
    Section& writing = pageCard(kit, scriptsPage, "Devex Script");
    wrapLines = toggle(formRow(writing, "Wrap Lines").editor);
    note(&writing, "Cuts the lines too long for the text editor at its right edge, between words when it can, instead of scrolling across.", "dim",
         3.0f);
    tabSize = numbers(formRow(writing, "Tab Size").editor, single,
                      scene::UiNumberField{.minValue = 1.0f, .maxValue = 16.0f, .step = 1.0f, .dragSpeed = 0.05f, .decimals = 0, .format = "{} spaces"})
                  .front();
    lineNumbers = toggle(formRow(writing, "Line Numbers").editor);
    codeFolding = toggle(formRow(writing, "Code Folding").editor);
    autoIndent = toggle(formRow(writing, "Auto Indent").editor);
    highlightCurrentLine = toggle(formRow(writing, "Highlight Current Line").editor);
    note(&writing, "Tab writes as many spaces as Tab Size, which is also how wide a tab of a file is drawn.", "dim", 2.0f);
    for (std::size_t i = 0; i < servers.size(); ++i)
    {
        Section& language =
            pageCard(kit, scriptsPage, i == 0 ? "C# Language Server" : "C++ Language Server");
        auto& fields = servers[i];
        serversDetected = false;
        fields.enabled = toggle(formRow(language, "Enabled").editor);
        fields.executable =
            textField(formRow(language, "Executable").editor, "Automatic detection when empty");
        fields.arguments = textField(formRow(language, "Arguments").editor);
        fields.detected = note(&language, "", "dim", 3.0f);
        tooltip(fields.executable, "Leave empty to detect csharp-ls or clangd. A custom executable "
                                   "must speak LSP over standard input/output.");
    }
    Section& languageHelp = pageCard(kit, scriptsPage, "Code Intelligence");
    restartServers = action(kit, actions(&languageHelp), Icon::Refresh, "Restart Language Servers");
    note(&languageHelp,
         "Unsaved buffers are analyzed without building the game. Ctrl+Space: completion; F12 or "
         "Ctrl+click: definition; Shift+F12: references; Ctrl+I: information; Alt+Shift+F: format; "
         "Ctrl+Shift+M: problems.",
         "dim", 5.0f);

    Section& compilation = pageCard(kit, compilationPage, "Game Code");
    automaticCompilation = choice(formRow(compilation, "Compilation").editor);
    note(&compilation, "Automatic compiles saved C# and C++ changes, including saves made by external editors.", "dim", 3.0f);
    note(&compilation, "Manual keeps source changes pending until Project > Build Game Code (Ctrl+B). Saving in Devex Script also waits for Ctrl+B.", "dim", 4.0f);
    note(&compilation, "Missing or outdated code is still built when opening a project. Successful builds reload the code; failed builds keep the previous version.", "dim", 4.0f);
    Section& play = pageCard(kit, compilationPage, "Play");
    playMode = choice(formRow(play, "Run Game").editor);
    note(&play,
         "Separate Process opens the current scene in its own game window. A game crash leaves the "
         "editor running. Pause, Stop and Step control that process.",
         "dim", 4.0f);
    note(&play,
         "Inside Editor keeps the embedded game view and live inspection. Play uses a temporary "
         "scene copy in either mode, including unsaved changes.",
         "dim", 4.0f);
    const FormRow placementRow = formRow(play, "Window Placement");
    playPlacement = choice(placementRow.editor);
    tooltip(placementRow.row, "Where the window of the game goes, on the screen of the editor, when it plays in its own process");
    constexpr std::array<std::string_view, 2> corner{"X", "Y"};
    playPosition = numbers(formRow(play, "Window Position").editor, corner,
                           scene::UiNumberField{.minValue = -10000.0f, .maxValue = 10000.0f, .step = 1.0f, .dragSpeed = 1.0f, .decimals = 0});
    const FormRow saveRow = formRow(play, "Save Before Play");
    saveBeforePlay = toggle(saveRow.editor);
    tooltip(saveRow.row, "Play saves the scenes that have a file first, as Godot's Save Before Running");
#ifdef _WIN32
    Section& terminal = pageCard(kit, compilationPage, "Terminal");
    terminalMode = choice(formRow(terminal, "Terminal").editor);
    note(&terminal,
         "The log is always in the Output panel. Shown, a terminal shows it beside the editor too. "
         "Closing that terminal closes the editor, and what is not saved waits in its copies.",
         "dim", 4.0f);
#endif
}

void EditorSettingsUi::update(ToolsState& state, EditorUiKit& kit, core::Duration delta)
{
    const ThemeColors& colors = themeColors();
    kit.refreshTheme(colors);
    ui::UiWorld& world = panel.world();
    // The window keeps the size of its text while one of its controls is held, the sizes of the text
    // among them: it grows with the rest of the editor, and is made again once let go.
    if (!world.held().isValid() && !world.isEditing())
    {
        setFont(state.theme.fontSize);
    }
    if (!built || builtFont != font)
    {
        clearAll();
        build(kit);
    }
    if (!detectedEditors)
    {
        installedEditors = detectScriptEditors();
        detectedEditors = true;
    }
    styleTooltips(colors);
    labelWidth = std::clamp(std::round((panel.size().x - font * 12.0f) * 0.42f), font * 7.0f, font * 12.0f);

    ThemeSettings theme = state.theme;
    ViewportSettings viewport = state.viewportSettings;
    std::vector<std::string> presets;
    for (const ThemePreset each : themePresets)
    {
        presets.emplace_back(displayName(each));
    }
    const auto chosenPreset = std::ranges::find(themePresets, theme.preset);
    setChoice(preset, std::move(presets), static_cast<std::int32_t>(chosenPreset - themePresets.begin()));
    setSwatch(baseColor, linearOf(theme.baseColor), false);
    setSwatch(accentColor, linearOf(theme.accentColor), false);
    setNumber(contrast, theme.contrast);
    std::vector<std::string> scales{std::format("Auto ({:.0f} %)", state.window.displayScale() * 100.0f)};
    for (const float each : interfaceScales)
    {
        scales.push_back(std::format("{:.0f} %", each * 100.0f));
    }
    const auto chosenScale = std::ranges::find(interfaceScales, theme.interfaceScale);
    setChoice(scale, std::move(scales),
              theme.interfaceScale <= 0.0f                 ? 0
              : chosenScale != interfaceScales.end() ? static_cast<std::int32_t>(chosenScale - interfaceScales.begin()) + 1
                                                           : -1);
    scene().get<scene::UiDropdown>(scale).placeholder = std::format("{:.0f} %", theme.interfaceScale * 100.0f);
    setNumber(fontSize, theme.fontSize);
    setNumber(codeFontSize, theme.codeFontSize);
    setToggle(updateContinuously, theme.updateContinuously);
    setNumber(autosaveMinutes, static_cast<float>(theme.autosaveMinutes));
    {
        // Auto, then the languages the editor speaks, each named in itself.
        std::vector<std::string> spoken{"Auto"};
        std::int32_t chosenLanguage = 0;
        for (const EditorLanguageInfo& language : editorLanguages())
        {
            if (theme.editorLanguage == language.code)
            {
                chosenLanguage = static_cast<std::int32_t>(spoken.size());
            }
            spoken.emplace_back(language.name);
        }
        setChoice(editorLanguage, std::move(spoken), chosenLanguage);
    }
    setToggle(checkForUpdates, state.updates.check);
    const platform::ExportToolPaths chosenTools = platform::exportToolPaths();
    for (std::size_t i = 0; i < exportToolFields.size(); ++i)
    {
        setText(toolFields[i].path, core::toUtf8(chosenTools.*exportToolFields[i].member));
    }
    if (describedTools != chosenTools)
    {
        // Where each tool is, as the exports will find it.
        describedTools = chosenTools;
        const std::filesystem::path sdk = platform::findAndroidSdk();
        std::filesystem::path emsdk;
        std::string emscripten;
        for (const std::filesystem::path& candidate : platform::emsdkCandidates())
        {
            if (const std::optional<std::string> version = platform::emscriptenVersion(candidate))
            {
                emsdk = candidate;
                emscripten = version->empty() ? std::string("Emscripten") : std::format("Emscripten {}", *version);
                break;
            }
        }
        const std::array<std::filesystem::path, exportToolFields.size()> found{sdk, platform::findAndroidNdk(sdk), platform::findJava(), emsdk};
        for (std::size_t i = 0; i < exportToolFields.size(); ++i)
        {
            const bool chosen = !(chosenTools.*exportToolFields[i].member).empty();
            const std::filesystem::path& tool = found[i];
            // The java of the system, from PATH, cannot be told apart from none.
            const bool fromPath = !tool.empty() && !tool.has_parent_path();
            // The field shows where the tool is: the line says whether it was chosen or found, and which Emscripten.
            const std::string_view how = chosen ? "ready" : "found automatically";
            std::string status = tool.empty() ? std::string(chosen ? exportToolFields[i].wrong : exportToolFields[i].missing)
                                 : fromPath   ? std::string("Uses the java of the system, which must be on PATH")
                                 : i == 3     ? std::format("{}, {}", emscripten, how)
                                              : std::format("{}{}", static_cast<char>(std::toupper(static_cast<unsigned char>(how.front()))), how.substr(1));
            scene().get<scene::UiInput>(toolFields[i].path).placeholder = tool.empty() || fromPath ? std::string("Not found") : core::toUtf8(tool);
            scene().get<scene::UiText>(toolFields[i].status).text = std::move(status);
            scene().get<UiRect>(toolFields[i].status).style = tool.empty() && chosen ? "error" : "dim";
        }
    }
    for (std::size_t i = 0; i < viewportNumbers.size(); ++i)
        setNumber(viewportNumberFields[i], viewport.*viewportNumbers[i].member);
    for (std::size_t i = 0; i < viewportColors.size(); ++i)
        setSwatch(viewportColorFields[i], linearOf(viewport.*viewportColors[i].member), false);
    for (std::size_t i = 0; i < viewportToggles.size(); ++i)
        setToggle(viewportToggleFields[i], viewport.*viewportToggles[i].member);
    for (std::size_t i = 0; i < navigationNumbers.size(); ++i)
        setNumber(navigationNumberFields[i], viewport.*navigationNumbers[i].member);
    for (std::size_t i = 0; i < navigationToggles.size(); ++i)
        setToggle(navigationToggleFields[i], viewport.*navigationToggles[i].member);
    setNumber(tabSize, static_cast<float>(state.scripts.tabSize));
    setToggle(lineNumbers, state.scripts.lineNumbers);
    setToggle(codeFolding, state.scripts.codeFolding);
    setToggle(autoIndent, state.scripts.autoIndent);
    setToggle(highlightCurrentLine, state.scripts.highlightCurrentLine);
    for (std::size_t i = 0; i < editors.size(); ++i)
    {
        const EditorFields& fields = editors[i];
        const ScriptEditorChoice& editor = state.scripts.editors[i];
        std::vector<std::string> options{"Devex Script", "System Default"};
        std::int32_t selectedEditor = editor.editor == ScriptEditor::Custom ? static_cast<std::int32_t>(installedEditors.size() + 2) : static_cast<std::int32_t>(editor.editor);
        for (std::size_t index = 0; index < installedEditors.size(); ++index)
        {
            const auto& installed = installedEditors[index];
            options.push_back(installed.name);
            if (editor.editor == ScriptEditor::Custom && !fields.custom &&
                (editor.arguments.empty() || editor.arguments == "\"{file}\"" || editor.arguments == "{file}") &&
                sameEditorPath(core::pathFromUtf8(editor.executable), installed.executable))
            {
                selectedEditor = static_cast<std::int32_t>(index + 2);
            }
        }
        const bool custom = selectedEditor == static_cast<std::int32_t>(options.size());
        options.emplace_back("Custom External Editor...");
        setChoice(fields.mode, std::move(options), selectedEditor);
        setText(fields.executable, editor.executable);
        setText(fields.arguments, editor.arguments);
        for (const Entity row : {fields.executableLabel, fields.executableRow, fields.argumentsLabel, fields.argumentsRow})
        {
            showLine(sections[fields.section], row, custom);
        }
        showLine(sections[fields.section], fields.pathRow, editor.editor == ScriptEditor::Custom && !custom);
        // Keep the readable end of long paths; the tooltip retains the complete executable path.
        std::string path = core::toUtf8(core::pathFromUtf8(editor.executable));
        const float room = std::max(panel.size().x - font * 16.0f, font * 8.0f);
        while (path.size() > 4 && kit.textWidth(EditorUiKit::regularFont(), path, font) > room)
        {
            const auto slash = path.find('/', path.starts_with(".../") ? 4 : 0);
            if (slash == std::string::npos) { break; }
            path = ".../" + path.substr(slash + 1);
        }
        scene().get<scene::UiText>(fields.path).text = path;
        tooltip(fields.pathRow, editor.executable);
        scene().get<scene::UiText>(fields.explanation).text = editor.editor == ScriptEditor::Devex ? "Opens in the built-in Devex Script editor." :
            i == 0 ? "Opens scripts with Game.csproj so the IDE can resolve the Devex C# API." :
            i == 1 ? "Opens the code folder as a CMake project, together with the selected script." :
                     "Opens Devex text files with the selected editor.";
    }
    scene().get<scene::UiText>(detectionStatus).text = installedEditors.empty() ? "No supported IDE found. You can choose a custom executable below." :
        editorFormat("{} installed editors found. Choose one for each file type below.", installedEditors.size());
    setChoice(automaticCompilation, {"Automatic", "Manual (Ctrl+B)"}, state.scripts.automaticCompilation ? 0 : 1);
    setToggle(wrapLines, state.scripts.wrapLines);
    for (std::size_t i = 0; i < servers.size(); ++i)
    {
        const auto& server = state.scripts.languageServers[i];
        setToggle(servers[i].enabled, server.enabled);
        setText(servers[i].executable, server.executable);
        setText(servers[i].arguments, server.arguments);
        if (!serversDetected)
            detectedServers[i] = detectLanguageServer(i, state.platform.baseDirectory());
        const auto& detected = detectedServers[i];
        scene().get<scene::UiText>(servers[i].detected).text =
            !server.executable.empty() ? "Using the configured server."
            : !detected.empty()        ? editorFormat("Detected: {}", core::toUtf8(detected))
            : i == 0 ? "Install csharp-ls with .NET, or enter its executable path."
                     : "Install LLVM/clangd, or enter its executable path.";
    }
    setChoice(playMode, {"Separate Process", "Inside Editor"},
              state.scripts.separateProcess ? 0 : 1);
    setChoice(playPlacement, {"Default", "Top Left", "Centered", "Custom Position", "Maximized"},
              static_cast<std::int32_t>(state.scripts.playPlacement));
    setNumber(playPosition[0], static_cast<float>(state.scripts.playWindowX));
    setNumber(playPosition[1], static_cast<float>(state.scripts.playWindowY));
    setToggle(saveBeforePlay, state.scripts.saveBeforePlay);
    if (terminalMode.isValid())
    {
        setChoice(terminalMode, {"Hidden", "Shown"}, state.scripts.showTerminal ? 1 : 0);
    }
    serversDetected = true;
    if (editedColor && colorPopupOpen())
    {
        const math::Vec3 color =
            *editedColor == 0 ? theme.baseColor
            : *editedColor == 1
                ? theme.accentColor
                : viewport.*viewportColors[static_cast<std::size_t>(*editedColor - 2)].member;
        syncColorPopup(linearOf(color), false);
    }

    applyFilter();
    layoutCards(kit);
    panel.update(kit, delta, UiPanel::zoomFor(font));
    answerForm();
    answerFrame();

    for (std::size_t i = 0; i < viewportNumbers.size(); ++i)
    {
        if (world.wasChanged(viewportNumberFields[i]))
            viewport.*viewportNumbers[i].member =
                scene().get<scene::UiNumberField>(viewportNumberFields[i]).value;
    }
    for (std::size_t i = 0; i < viewportToggles.size(); ++i)
    {
        if (world.wasChanged(viewportToggleFields[i]))
            viewport.*viewportToggles[i].member =
                scene().get<scene::UiToggle>(viewportToggleFields[i]).value;
    }
    for (std::size_t i = 0; i < navigationNumbers.size(); ++i)
    {
        if (world.wasChanged(navigationNumberFields[i]))
            viewport.*navigationNumbers[i].member = scene().get<scene::UiNumberField>(navigationNumberFields[i]).value;
    }
    for (std::size_t i = 0; i < navigationToggles.size(); ++i)
    {
        if (world.wasChanged(navigationToggleFields[i]))
            viewport.*navigationToggles[i].member = scene().get<scene::UiToggle>(navigationToggleFields[i]).value;
    }

    ScriptSettings scripts = state.scripts;
    if (world.wasChanged(wrapLines))
        scripts.wrapLines = scene().get<scene::UiToggle>(wrapLines).value;
    if (world.wasChanged(tabSize))
        scripts.tabSize = static_cast<std::uint32_t>(std::clamp(std::lround(scene().get<scene::UiNumberField>(tabSize).value), 1L, 16L));
    if (world.wasChanged(lineNumbers))
        scripts.lineNumbers = scene().get<scene::UiToggle>(lineNumbers).value;
    if (world.wasChanged(codeFolding))
        scripts.codeFolding = scene().get<scene::UiToggle>(codeFolding).value;
    if (world.wasChanged(autoIndent))
        scripts.autoIndent = scene().get<scene::UiToggle>(autoIndent).value;
    if (world.wasChanged(highlightCurrentLine))
        scripts.highlightCurrentLine = scene().get<scene::UiToggle>(highlightCurrentLine).value;
    for (std::size_t i = 0; i < servers.size(); ++i)
    {
        auto& server = scripts.languageServers[i];
        if (world.wasChanged(servers[i].enabled))
            server.enabled = scene().get<scene::UiToggle>(servers[i].enabled).value;
        if (world.wasChanged(servers[i].executable))
            server.executable = scene().get<scene::UiText>(servers[i].executable).text;
        if (world.wasChanged(servers[i].arguments))
            server.arguments = scene().get<scene::UiText>(servers[i].arguments).text;
    }
    if (world.wasClicked(restartServers.entity))
    {
        for (std::size_t i = 0; i < servers.size(); ++i)
            detectedServers[i] = detectLanguageServer(i, state.platform.baseDirectory());
        if (state.languageServices)
            state.languageServices->restart();
    }
    for (std::size_t i = 0; i < editors.size(); ++i)
    {
        EditorFields& fields = editors[i];
        ScriptEditorChoice& editor = scripts.editors[i];
        if (world.wasChanged(fields.mode))
        {
            const auto index = scene().get<scene::UiDropdown>(fields.mode).selected;
            fields.custom = index == static_cast<std::int32_t>(installedEditors.size() + 2);
            if (index >= 0 && index < 2)
            {
                editor.editor = static_cast<ScriptEditor>(index);
            }
            else if (index >= 2 && static_cast<std::size_t>(index - 2) < installedEditors.size())
            {
                editor = {ScriptEditor::Custom, core::toUtf8(installedEditors[static_cast<std::size_t>(index - 2)].executable)};
            }
            else if (fields.custom)
            {
                editor.editor = ScriptEditor::Custom;
            }
        }
        if (endedField == fields.executable)
        {
            editor.executable = scene().get<scene::UiText>(fields.executable).text;
        }
        if (endedField == fields.arguments)
        {
            editor.arguments = scene().get<scene::UiText>(fields.arguments).text;
        }
        if (world.wasClicked(fields.browse.entity))
        {
            const std::weak_ptr<DialogAnswers> answers = state.dialogAnswers;
            state.platform.showFileDialog(dialogParent(state),
                {.type = platform::FileDialogType::OpenFile,
                 .filters = {{"Executable", "exe"}, {"All files", "*"}},
                 .defaultLocation = core::pathFromUtf8(editor.executable)},
                [answers, i](std::optional<std::filesystem::path> chosen) {
                    if (const auto inbox = answers.lock(); inbox && chosen)
                    {
                        inbox->scriptEditor = std::pair{i, std::move(*chosen)};
                    }
                });
        }
    }
    if (world.wasClicked(detectEditors.entity))
    {
        installedEditors = detectScriptEditors();
    }
    if (world.wasChanged(automaticCompilation))
    {
        scripts.automaticCompilation = scene().get<scene::UiDropdown>(automaticCompilation).selected == 0;
    }
    if (world.wasChanged(playMode))
        scripts.separateProcess = scene().get<scene::UiDropdown>(playMode).selected == 0;
    if (world.wasChanged(playPlacement))
        scripts.playPlacement = static_cast<PlayWindowPlacement>(
            std::clamp(scene().get<scene::UiDropdown>(playPlacement).selected, 0, static_cast<std::int32_t>(PlayWindowPlacement::Maximized)));
    if (world.wasChanged(playPosition[0]))
        scripts.playWindowX = static_cast<std::int32_t>(std::lround(scene().get<scene::UiNumberField>(playPosition[0]).value));
    if (world.wasChanged(playPosition[1]))
        scripts.playWindowY = static_cast<std::int32_t>(std::lround(scene().get<scene::UiNumberField>(playPosition[1]).value));
    if (world.wasChanged(saveBeforePlay))
        scripts.saveBeforePlay = scene().get<scene::UiToggle>(saveBeforePlay).value;
    if (terminalMode.isValid() && world.wasChanged(terminalMode))
    {
        scripts.showTerminal = scene().get<scene::UiDropdown>(terminalMode).selected == 1;
    }

    if (world.wasChanged(preset))
    {
        const std::int32_t index = scene().get<scene::UiDropdown>(preset).selected;
        if (index >= 0 && static_cast<std::size_t>(index) < themePresets.size())
        {
            theme.applyPreset(themePresets[static_cast<std::size_t>(index)]);
        }
    }
    if (world.wasClicked(baseColor) || world.wasClicked(accentColor))
    {
        editedColor = world.wasClicked(baseColor) ? 0 : 1;
        openColorPopup(*editedColor == 0 ? baseColor : accentColor);
    }
    for (std::size_t i = 0; i < viewportColors.size(); ++i)
    {
        if (world.wasClicked(viewportColorFields[i]))
        {
            editedColor = static_cast<int>(i + 2);
            openColorPopup(viewportColorFields[i]);
        }
    }
    if (editedColor)
    {
        math::Vec3& edited =
            *editedColor == 0 ? theme.baseColor
            : *editedColor == 1
                ? theme.accentColor
                : viewport.*viewportColors[static_cast<std::size_t>(*editedColor - 2)].member;
        if (const std::optional<math::Vec4> chosen = answerColorPopup(linearOf(edited)))
        {
            edited = srgbOf(*chosen);
        }
        if (!colorPopupOpen())
        {
            editedColor.reset();
        }
    }
    if (world.wasChanged(contrast))
    {
        theme.contrast = scene().get<scene::UiNumberField>(contrast).value;
    }
    if (world.wasChanged(scale))
    {
        const std::int32_t index = scene().get<scene::UiDropdown>(scale).selected;
        theme.interfaceScale = index <= 0 ? 0.0f : interfaceScales[std::min(static_cast<std::size_t>(index - 1), interfaceScales.size() - 1)];
    }
    if (world.wasChanged(fontSize))
    {
        theme.fontSize = std::round(scene().get<scene::UiNumberField>(fontSize).value);
    }
    if (world.wasChanged(codeFontSize))
    {
        theme.codeFontSize = std::round(scene().get<scene::UiNumberField>(codeFontSize).value);
    }
    if (world.wasChanged(updateContinuously))
    {
        theme.updateContinuously = scene().get<scene::UiToggle>(updateContinuously).value;
    }
    if (world.wasChanged(checkForUpdates))
    {
        state.updates.check = scene().get<scene::UiToggle>(checkForUpdates).value;
        state.scriptSettingsUnsaved = true;
    }
    if (world.wasChanged(editorLanguage))
    {
        const std::int32_t index = scene().get<scene::UiDropdown>(editorLanguage).selected;
        const std::span<const EditorLanguageInfo> spoken = editorLanguages();
        theme.editorLanguage = index > 0 && static_cast<std::size_t>(index) <= spoken.size()
                                   ? std::string(spoken[static_cast<std::size_t>(index) - 1].code)
                                   : std::string("auto");
    }
    if (world.wasChanged(autosaveMinutes))
    {
        theme.autosaveMinutes = static_cast<int>(std::round(scene().get<scene::UiNumberField>(autosaveMinutes).value));
    }
    for (std::size_t i = 0; i < exportToolFields.size(); ++i)
    {
        if (endedField == toolFields[i].path)
        {
            platform::ExportToolPaths paths = platform::exportToolPaths();
            paths.*exportToolFields[i].member = core::pathFromUtf8(scene().get<scene::UiText>(toolFields[i].path).text);
            platform::setExportToolPaths(std::move(paths));
            state.scriptSettingsUnsaved = true;
        }
        if (world.wasClicked(toolFields[i].browse.entity))
        {
            const std::weak_ptr<DialogAnswers> answers = state.dialogAnswers;
            state.platform.showFileDialog(dialogParent(state),
                                          {.type = platform::FileDialogType::OpenFolder,
                                           .defaultLocation = platform::exportToolPaths().*exportToolFields[i].member},
                                          [answers, i](std::optional<std::filesystem::path> chosen) {
                                              if (const auto inbox = answers.lock(); inbox && chosen)
                                              {
                                                  inbox->exportTool = std::pair{i, std::move(*chosen)};
                                              }
                                          });
        }
    }
    // The layouts of the panels: those saved, each on its line, the others hidden.
    for (std::size_t i = 0; i < layoutRows.size(); ++i)
    {
        const LayoutRow& row = layoutRows[i];
        const bool shown = i < state.savedLayouts.size();
        showLine(sections[layoutSection], row.row, shown);
        if (!shown)
        {
            continue;
        }
        scene().get<scene::UiText>(row.name).text = state.savedLayouts[i].first;
        if (world.wasClicked(row.apply.entity))
        {
            state.dock = state.savedLayouts[i].second;
            state.dockChanged = true;
        }
    }
    for (std::size_t i = 0; i < layoutRows.size() && i < state.savedLayouts.size(); ++i)
    {
        if (world.wasClicked(layoutRows[i].remove.entity))
        {
            state.savedLayouts.erase(state.savedLayouts.begin() + static_cast<std::ptrdiff_t>(i));
            state.scriptSettingsUnsaved = true;
            break;
        }
    }
    enable(saveLayout, !scene().get<scene::UiText>(layoutName).text.empty());
    if (world.wasClicked(saveLayout.entity))
    {
        const std::string name = scene().get<scene::UiText>(layoutName).text;
        const auto same = std::ranges::find(state.savedLayouts, name, &std::pair<std::string, DockLayout>::first);
        if (same != state.savedLayouts.end())
        {
            same->second = state.dock;
        }
        else if (!name.empty() && state.savedLayouts.size() < savedLayoutLimit)
        {
            state.savedLayouts.emplace_back(name, state.dock);
        }
        state.scriptSettingsUnsaved = true;
    }

    // Shortcuts: a click waits for keys, the next ones pressed; Escape gives up.
    ShortcutSettings shortcuts = state.shortcuts;
    if (capturing)
    {
        if (state.input.pressed(platform::Key::Escape, false))
        {
            capturing.reset();
        }
        else if (const std::optional<ShortcutChord> chord = pressedChord(state.input))
        {
            shortcuts.set(*capturing, ShortcutChords{*chord, ShortcutChord{}});
            capturing.reset();
        }
    }
    for (std::size_t i = 0; i < shortcutCount; ++i)
    {
        const auto shortcut = static_cast<Shortcut>(i);
        const ShortcutRow& row = shortcutRows[i];
        if (world.wasClicked(row.bind.entity))
        {
            capturing = capturing == shortcut ? std::nullopt : std::optional(shortcut);
        }
        if (world.wasClicked(row.reset.entity))
        {
            shortcuts.set(shortcut, shortcutInfo(shortcut).defaults);
        }
        if (world.wasClicked(row.clear.entity))
        {
            shortcuts.set(shortcut, ShortcutChords{});
        }
        const std::string keys = capturing == shortcut ? std::string("Press the keys...") : editorKeys(chordsText(shortcuts.chords(shortcut)));
        if (row.bind.label.isValid() && scene().get<scene::UiText>(row.bind.label).text != keys)
        {
            relabel(kit, row.bind, keys);
        }
        enable(row.reset, !shortcuts.isDefault(shortcut));
    }

    if (world.wasClicked(reset.entity))
    {
        if (selected == shortcutsPage)
        {
            shortcuts = ShortcutSettings{};
            capturing.reset();
        }
        else if (selected == exportPage)
        {
            platform::setExportToolPaths({});
            state.scriptSettingsUnsaved = true;
        }
        else if (selected == viewportPage)
        {
            viewport = ViewportSettings{};
        }
        else if (selected == scriptsPage)
        {
            const ScriptSettings defaults;
            scripts.editors = defaults.editors;
            scripts.languageServers = defaults.languageServers;
            scripts.wrapLines = defaults.wrapLines;
            scripts.tabSize = defaults.tabSize;
            scripts.lineNumbers = defaults.lineNumbers;
            scripts.codeFolding = defaults.codeFolding;
            scripts.autoIndent = defaults.autoIndent;
            scripts.highlightCurrentLine = defaults.highlightCurrentLine;
        }
        else if (selected == compilationPage)
        {
            scripts.automaticCompilation = true;
            scripts.separateProcess = true;
            scripts.showTerminal = false;
            scripts.playPlacement = PlayWindowPlacement::Default;
            scripts.playWindowX = 0;
            scripts.playWindowY = 0;
            scripts.saveBeforePlay = false;
        }
        else if (selected == networkPage)
        {
            state.updates.check = true;
            state.scriptSettingsUnsaved = true;
        }
        else if (selected == 0)
        {
            const ThemeSettings defaults;
            theme.preset = defaults.preset;
            theme.baseColor = defaults.baseColor;
            theme.accentColor = defaults.accentColor;
            theme.contrast = defaults.contrast;
        }
        else if (selected == 1)
        {
            const ThemeSettings defaults;
            theme.interfaceScale = defaults.interfaceScale;
            theme.fontSize = defaults.fontSize;
            theme.codeFontSize = defaults.codeFontSize;
            theme.updateContinuously = defaults.updateContinuously;
            theme.autosaveMinutes = defaults.autosaveMinutes;
            theme.editorLanguage = defaults.editorLanguage;
        }
    }

    if (scripts.showTerminal != state.scripts.showTerminal)
    {
        platform::showTerminal(scripts.showTerminal);
    }
    if (scripts != state.scripts)
    {
        state.scripts = std::move(scripts);
        state.scriptSettingsUnsaved = true;
    }
    if (shortcuts != state.shortcuts)
    {
        state.shortcuts = std::move(shortcuts);
        state.scriptSettingsUnsaved = true;
    }

    if (theme != state.theme)
    {
        state.theme = theme;
        state.themeChanged = true;
        state.themeUnsaved = true;
    }
    if (viewport != state.viewportSettings)
    {
        state.viewportSettings = viewport;
        state.viewportSettingsUnsaved = true;
    }
    // Saved once a drag ends rather than at every step.
    if ((state.themeUnsaved || state.scriptSettingsUnsaved || state.viewportSettingsUnsaved) &&
        !world.held().isValid() && !world.isEditing())
    {
        state.themeUnsaved = false;
        state.scriptSettingsUnsaved = false;
        state.viewportSettingsUnsaved = false;
        saveUserSettings(state);
    }
    numberCursor(state, panel);
}

void drawSettingsWindow(ToolsState& state)
{
    DEVEX_PROFILE_SCOPE("Editor Settings");
    if (!state.showSettings)
    {
        return;
    }
    EditorUiKit& kit = editorUiKit(state);
    if (!state.editorSettingsUi)
    {
        state.editorSettingsUi = std::make_shared<EditorSettingsUi>();
    }
    if (beginFormWindow(state, settingsWindow, &state.showSettings, 64.0f, 39.0f))
    {
        state.editorSettingsUi->update(state, kit, core::Duration(state.input.delta()));
        if (state.editorSettingsUi->closeRequested)
            state.showSettings = false;
        endFormWindow(state);
    }
    if (!state.showSettings && (state.themeUnsaved || state.scriptSettingsUnsaved))
    {
        state.themeUnsaved = false;
        state.scriptSettingsUnsaved = false;
        saveUserSettings(state);
    }
}

// ---- Project Settings ----

ProjectSettingsUi::ProjectSettingsUi()
    : SettingsUi(projectSettingsSurface)
{
}

std::string ProjectSettingsUi::signatureOf() const
{
    std::string text = std::format("{}|{}|", font, project.sorting.layers.size());
    for (std::size_t index = 0; index < asset::physicsLayerCount; ++index)
    {
        text += index == 0 || !project.physics.layerNames[index].empty() ? '1' : '0';
    }
    text += inputMapSignature(project.input);
    text += std::format("globals:{}|", project.globals.size());
    // The buses and the kinds of their effects, each a card and rows of its own.
    text += std::format("audio:{}", project.audio.buses.size());
    for (const asset::AudioEffect& effect : project.audio.masterEffects)
        text += std::format(",{}", asset::audioEffectName(effect.kind));
    for (const asset::AudioBus& bus : project.audio.buses)
    {
        text += '/';
        for (const asset::AudioEffect& effect : bus.effects)
            text += std::format(",{}", asset::audioEffectName(effect.kind));
    }
    text += '|';
    text += addonResult;
    for (const auto& addon : addonPackages)
        text += addon.id + "|" + addon.name + "|" + addon.version + "|" + addon.author + "|" +
                addon.license + "|" + addon.description + "|" + addon.error + "|";
    for (const auto& command : addonCommands)
        text += command.addon + "|" + command.name + "|";
    // The settings the project adds, and the values settings take on platforms, each a row of its own.
    for (const asset::CustomSetting& custom : project.customSettings)
        text += std::format("setting:{}:{}|", custom.path, static_cast<int>(asset::kindOfValue(custom.value)));
    for (const asset::SettingOverride& entry : project.settingOverrides)
        text += std::format("override:{}:{}|", entry.path, entry.feature);
    return text;
}

// ---- The settings by path ----

namespace {

// The numbers of a value: those of a vector, or the number itself, the rest 0 and alpha 1.
[[nodiscard]] math::Vec4 componentsOf(const serialization::TextValue& value)
{
    math::Vec4 made{0.0f, 0.0f, 0.0f, 1.0f};
    if (const std::optional<double> alone = serialization::asNumber(value))
    {
        made.x = static_cast<float>(*alone);
        return made;
    }
    for (const char* name : {"vec2", "vec3", "vec4"})
    {
        if (const serialization::TextCall* const call = serialization::asCall(value, name))
        {
            for (std::size_t index = 0; index < call->arguments.size() && index < 4; ++index)
            {
                made[static_cast<math::Vec4::length_type>(index)] =
                    static_cast<float>(serialization::asNumber(call->arguments[index]).value_or(0.0));
            }
        }
    }
    return made;
}

[[nodiscard]] serialization::TextValue vectorValue(std::string_view name, std::span<const float> values)
{
    std::vector<serialization::TextValue> arguments;
    for (const float value : values)
    {
        arguments.push_back(serialization::shortestNumber(value));
    }
    return serialization::makeCall(std::string(name), std::move(arguments));
}

// The texture of a value, as asset("uuid"); none for an empty text.
[[nodiscard]] asset::AssetId textureOf(const serialization::TextValue& value)
{
    const serialization::TextCall* const call = serialization::asCall(value, "asset");
    const std::string* const uuid = call != nullptr && call->arguments.size() == 1 ? serialization::asString(call->arguments.front()) : nullptr;
    const std::optional<core::Uuid> parsed = uuid != nullptr ? core::Uuid::parse(*uuid) : std::nullopt;
    return parsed ? asset::AssetId{*parsed} : asset::AssetId{};
}

[[nodiscard]] serialization::TextValue textureValue(asset::AssetId id)
{
    return id.isValid() ? serialization::makeCall("asset", {serialization::TextValue(id.uuid.toString())})
                        : serialization::TextValue(std::string{});
}

// What a setting of the project of a kind holds when it is added.
[[nodiscard]] serialization::TextValue newSettingValue(asset::SettingKind kind)
{
    switch (kind)
    {
    case asset::SettingKind::Bool:
        return serialization::TextValue(false);
    case asset::SettingKind::Integer:
        return serialization::TextValue(std::int64_t{0});
    case asset::SettingKind::Number:
        return serialization::TextValue(0.0);
    case asset::SettingKind::Vector2:
        return vectorValue("vec2", std::array{0.0f, 0.0f});
    case asset::SettingKind::Vector3:
        return vectorValue("vec3", std::array{0.0f, 0.0f, 0.0f});
    case asset::SettingKind::Color:
        return vectorValue("vec4", std::array{1.0f, 1.0f, 1.0f, 1.0f});
    default:
        return serialization::TextValue(std::string{});
    }
}

// The kinds a setting of the project can be added with, and what the dropdown calls them.
constexpr std::array<std::pair<asset::SettingKind, std::string_view>, 7> addableKinds{{{asset::SettingKind::Bool, "Bool"},
                                                                                     {asset::SettingKind::Integer, "Integer"},
                                                                                     {asset::SettingKind::Number, "Number"},
                                                                                     {asset::SettingKind::Text, "Text"},
                                                                                     {asset::SettingKind::Vector2, "Vector2"},
                                                                                     {asset::SettingKind::Vector3, "Vector3"},
                                                                                     {asset::SettingKind::Color, "Color"}}};

} // namespace

std::string ProjectSettingsUi::layoutPages()
{
    pageNames.assign(fixedProjectPages.begin(), fixedProjectPages.end());
    pageKeys.clear();
    pageTree.clear();
    std::vector<std::string> keys;
    for (const asset::SettingInfo& setting : asset::projectSettings())
    {
        keys.push_back(pageKeyOf(setting.path));
    }
    for (const asset::CustomSetting& custom : project.customSettings)
    {
        keys.push_back(pageKeyOf(custom.path));
    }
    const auto groupOf = [&](const std::string& group) -> PageTree& {
        if (!group.empty())
        {
            for (PageTree& entry : pageTree)
            {
                if (entry.group == group)
                {
                    return entry;
                }
            }
        }
        pageTree.push_back({.group = group});
        return pageTree.back();
    };
    // The pages the engine knows, at their place: those at fixed places always, the others when a setting is on them.
    for (const KnownPage& known : knownPages)
    {
        std::size_t index = known.index;
        if (index == noPage)
        {
            if (std::ranges::find(keys, known.key) == keys.end())
            {
                continue;
            }
            index = pageNames.size();
            pageNames.emplace_back(known.name);
        }
        pageKeys.emplace_back(std::string(known.key), index);
        groupOf(std::string(known.group)).pages.push_back(index);
    }
    // Then those of the settings the project adds, under their categories.
    for (const std::string& key : keys)
    {
        if (pageOf(key) != noPage)
        {
            continue;
        }
        const std::vector<std::string_view> parts = pathParts(key);
        const std::size_t index = pageNames.size();
        pageNames.push_back(asset::settingLabel(parts.back()));
        pageKeys.emplace_back(key, index);
        groupOf(parts.size() >= 2 ? asset::settingLabel(parts.front()) : std::string{}).pages.push_back(index);
    }
    std::string described;
    for (const std::string& name : pageNames)
    {
        described += name + "|";
    }
    for (const PageTree& entry : pageTree)
    {
        described += entry.group + ":";
        for (const std::size_t page : entry.pages)
        {
            described += std::format("{},", page);
        }
    }
    return described;
}

std::size_t ProjectSettingsUi::pageOf(std::string_view key) const
{
    const auto found = std::ranges::find(pageKeys, key, &std::pair<std::string, std::size_t>::first);
    return found != pageKeys.end() ? found->second : noPage;
}

ProjectSettingsUi::SettingEditor ProjectSettingsUi::settingEditor(EditorUiKit& kit, Entity parent, const asset::SettingInfo* info,
                                                                  asset::SettingKind kind)
{
    SettingEditor made{.kind = kind};
    switch (kind)
    {
    case asset::SettingKind::Bool:
        made.parts.push_back(toggle(parent));
        break;
    case asset::SettingKind::Integer:
    case asset::SettingKind::Number: {
        const bool whole = kind == asset::SettingKind::Integer;
        scene::UiNumberField settings{.dragSpeed = whole ? 0.5f : 0.01f, .decimals = whole ? 0 : 3};
        if (info != nullptr)
        {
            if (info->minimum < info->maximum)
            {
                settings.minValue = static_cast<float>(info->minimum);
                settings.maxValue = static_cast<float>(info->maximum);
            }
            if (info->step > 0.0)
            {
                settings.step = static_cast<float>(info->step);
                settings.dragSpeed = std::max(static_cast<float>(info->step) * 0.5f, settings.dragSpeed * 0.1f);
            }
            settings.decimals = whole ? 0 : info->decimals;
            if (!info->format.empty())
            {
                settings.format = std::string(info->format);
            }
        }
        made.parts = numbers(parent, single, settings);
        break;
    }
    case asset::SettingKind::Text:
        made.parts.push_back(textField(parent));
        break;
    case asset::SettingKind::Choice:
        made.parts.push_back(choice(parent));
        break;
    case asset::SettingKind::Scene:
        made.parts.push_back(asWritten(choice(parent)));
        break;
    case asset::SettingKind::Texture: {
        made.parts.push_back(asWritten(choice(parent)));
        const math::Vec4 accent = linearColor(themeColors().accent);
        // Textures come from FileSystem too.
        scene().add<scene::UiDropTarget>(made.parts.front(), scene::UiDropTarget{.accepts = {"asset:texture"},
                                                                                 .highlightColor = math::Vec4{accent.x, accent.y, accent.z, 0.35f}});
        break;
    }
    case asset::SettingKind::Vector2: {
        static constexpr std::array<std::string_view, 2> letters{"x", "y"};
        made.parts = numbers(parent, letters, {.dragSpeed = info != nullptr && info->step > 0.0 ? static_cast<float>(info->step) : 0.05f,
                                               .decimals = info != nullptr ? info->decimals : 3});
        break;
    }
    case asset::SettingKind::Vector3: {
        static constexpr std::array<std::string_view, 3> letters{"x", "y", "z"};
        made.parts = numbers(parent, letters, {.dragSpeed = info != nullptr && info->step > 0.0 ? static_cast<float>(info->step) : 0.05f,
                                               .decimals = info != nullptr ? info->decimals : 3});
        break;
    }
    case asset::SettingKind::Color:
        made.parts.push_back(swatch(kit, parent, true));
        break;
    }
    return made;
}

void ProjectSettingsUi::buildSettingRows(EditorUiKit& kit)
{
    settingRows.clear();
    const float tool = closeButtonSize();
    // The cards by page and name, by their places among the sections, which grow as cards are added.
    std::vector<std::pair<std::string, std::size_t>> cards;
    const auto cardOn = [&](std::size_t page, const std::string& name) {
        const std::string key = std::format("{}|{}", page, name);
        for (const auto& [known, index] : cards)
        {
            if (known == key)
            {
                return index;
            }
        }
        static_cast<void>(pageCard(kit, page, name));
        cards.emplace_back(key, sections.size() - 1);
        return sections.size() - 1;
    };
    // Three buttons at the end of a row, from its right: removing it, giving it a value on a platform, bringing it back.
    const auto rowButton = [&](Entity row, Icon glyph, int slot) {
        return toolButton(kit, row, glyph, rightButton(tool, static_cast<float>(slot) * (tool + gap)));
    };
    const auto shorten = [&](Entity editor) { scene().get<UiRect>(editor).offsetMax.x = -3.0f * (tool + gap); };
    const auto addRow = [&](const std::string& path, const asset::SettingInfo* info, asset::SettingKind kind) {
        const std::size_t page = pageOf(pageKeyOf(path));
        if (page == noPage)
        {
            return;
        }
        const std::size_t card = cardOn(page, cardOf(path));
        const std::string label = asset::settingLabel(path);
        SettingRow made{.path = path, .info = info};
        const FormRow row = formRow(sections[card], label);
        if (info == nullptr)
        {
            asWritten(row.label);
        }
        shorten(row.editor);
        made.editor = settingEditor(kit, row.editor, info, kind);
        made.remove = rowButton(row.row, Icon::Trash, 0);
        made.addOverride = rowButton(row.row, Icon::Plus, 1);
        made.revert = rowButton(row.row, Icon::Undo, 2);
        tooltip(made.remove.entity, "Remove this setting of the project");
        tooltip(made.addOverride.entity, "Give it another value on some platforms");
        tooltip(made.revert.entity, "Bring it back to its value in a new project");
        if (info != nullptr)
        {
            tooltip(row.row, editorFormat("{}\n{}{}", path, editorText(info->tooltip), info->restart ? " Changes apply the next time the game starts." : ""));
        }
        else
        {
            tooltip(row.row, editorFormat("{}\nA setting of the project, which its code reads by this path.", path));
        }
        // Its values on platforms, under it.
        for (const asset::SettingOverride& entry : project.settingOverrides)
        {
            if (entry.path != path)
            {
                continue;
            }
            const FormRow sub = formRow(sections[card], editorFormat("On {}", editorText(asset::featureLabel(entry.feature))));
            if (const Entity box = scene().parent(sub.label); box.isValid())
            {
                scene().get<UiRect>(box).offsetMin.x += font * 1.2f;
            }
            scene().get<UiRect>(sub.label).style = "dim";
            shorten(sub.editor);
            OverrideRow made_{.feature = entry.feature};
            made_.editor = settingEditor(kit, sub.editor, info, kind);
            made_.remove = rowButton(sub.row, Icon::Close, 0);
            tooltip(made_.remove.entity, editorFormat("The same value on {} as elsewhere", editorText(asset::featureLabel(entry.feature))));
            tooltip(sub.row, editorFormat("{}, on {}", path, editorText(asset::featureLabel(entry.feature))));
            made.overrides.push_back(std::move(made_));
        }
        settingRows.push_back(std::move(made));
    };
    for (const asset::SettingInfo& setting : asset::projectSettings())
    {
        addRow(std::string(setting.path), &setting, setting.kind);
    }
    for (const asset::CustomSetting& custom : project.customSettings)
    {
        addRow(custom.path, nullptr, asset::kindOfValue(custom.value));
    }
    overrideMenu = pageMenu("Platform menu", font * 12.0f);
    overrideItems.clear();
    for (const std::string_view feature : asset::settingFeatures())
    {
        overrideItems.emplace_back(feature, menuItem(kit, overrideMenu, Icon::Monitor, editorFormat("On {}", editorText(asset::featureLabel(feature)))));
    }
    fitMenu(overrideMenu, font * 12.0f);
}

void ProjectSettingsUi::buildNewSetting(EditorUiKit& kit)
{
    // Beside the filter, on the General tab: a path, a kind, and the button that adds the setting, as Godot's Add.
    const float kindWidth = std::round(font * 7.0f);
    const float addWidth = std::round(font * 6.0f);
    const float pathWidth = std::round(font * 16.0f);
    const float barWidth = pathWidth + kindWidth + addWidth + gap * 2.0f;
    scene().get<UiRect>(filter).offsetMax.x = -barWidth - gap * 2.0f;
    newSettingBar = add(top, "New Setting", UiRect{.anchorMin = {1.0f, 0.0f}, .anchorMax = {1.0f, 1.0f}, .offsetMin = {-barWidth, 0.0f}, .offsetMax = {0.0f, 0.0f}});
    scene().add<scene::UiLayout>(newSettingBar, scene::UiLayout{.kind = scene::UiLayoutKind::Row, .spacing = gap, .align = scene::TextAlign::Left});
    newSettingPath = field(newSettingBar, fixed({pathWidth, line}), "", "game/my_setting");
    tooltip(newSettingPath, "The path of a setting the project adds, of two parts or more, which its code reads by it: game/difficulty");
    newSettingKind = choice(add(newSettingBar, "Kind", fixed({kindWidth, line})));
    std::vector<std::string> kinds;
    for (const auto& [kind, name] : addableKinds)
    {
        kinds.emplace_back(name);
    }
    setChoice(newSettingKind, std::move(kinds), 0);
    addSetting = button(kit, newSettingBar, Icon::Plus, "Add", "button", addWidth, line);
    newSettingStatus = text(top, UiRect{.anchorMin = {1.0f, 1.0f}, .anchorMax = {1.0f, 1.0f}, .offsetMin = {-barWidth, 0.0f},
                                        .offsetMax = {0.0f, font * 1.4f}},
                            "", "warning", false, scene::TextAlign::Left, std::round(font * 0.85f));
}

void ProjectSettingsUi::syncSettingRows(ToolsState& state)
{
    // What the dropdowns of textures and scenes list.
    std::vector<std::string> textureNames{std::string(editorText("(none)"))};
    textureChoices = {asset::AssetId{}};
    for (const asset::AssetInfo& info : state.database->assets(asset::AssetType::Texture))
    {
        textureNames.push_back(info.name);
        textureChoices.push_back(info.id);
    }
    std::vector<std::string> sceneNames{std::string(editorText("(the first scene)"))};
    sceneChoices = {std::string{}};
    for (const asset::AssetInfo& info : state.database->assets(asset::AssetType::Scene))
    {
        if (const std::optional<asset::SourceFile> source = state.database->sourceOf(info.id))
        {
            sceneNames.push_back(source->path);
            sceneChoices.push_back(source->path);
        }
    }
    const auto show = [&](const SettingEditor& editor, const asset::SettingInfo* info, const serialization::TextValue& value) {
        if (editor.parts.empty())
        {
            return;
        }
        const Entity first = editor.parts.front();
        switch (editor.kind)
        {
        case asset::SettingKind::Bool:
            setToggle(first, serialization::asBool(value).value_or(false));
            break;
        case asset::SettingKind::Integer:
        case asset::SettingKind::Number: {
            const float number = static_cast<float>(serialization::asNumber(value).value_or(0.0));
            setNumber(first, number);
            if (info != nullptr && !info->zeroText.empty())
            {
                scene().get<scene::UiNumberField>(first).format = number == 0.0f ? std::string(info->zeroText) : std::string(info->format);
            }
            break;
        }
        case asset::SettingKind::Text: {
            const std::string* const text = serialization::asString(value);
            setText(first, text != nullptr ? *text : std::string{});
            break;
        }
        case asset::SettingKind::Choice: {
            std::vector<std::string> labels;
            std::int32_t index = -1;
            if (info != nullptr)
            {
                const std::string* const word = serialization::asString(value);
                for (std::size_t choice = 0; choice < info->choices.size(); ++choice)
                {
                    labels.emplace_back(choice < info->choiceLabels.size() ? info->choiceLabels[choice] : info->choices[choice]);
                    if (word != nullptr && *word == info->choices[choice])
                    {
                        index = static_cast<std::int32_t>(choice);
                    }
                }
            }
            setChoice(first, std::move(labels), index);
            break;
        }
        case asset::SettingKind::Texture: {
            const asset::AssetId id = textureOf(value);
            const auto found = std::ranges::find(textureChoices, id);
            setChoice(first, textureNames, found != textureChoices.end() ? static_cast<std::int32_t>(found - textureChoices.begin()) : -1);
            scene().get<scene::UiDropdown>(first).placeholder = assetLabel(state, id);
            break;
        }
        case asset::SettingKind::Scene: {
            const std::string* const path = serialization::asString(value);
            const auto found = std::ranges::find(sceneChoices, path != nullptr ? *path : std::string{});
            setChoice(first, sceneNames, found != sceneChoices.end() ? static_cast<std::int32_t>(found - sceneChoices.begin()) : -1);
            scene().get<scene::UiDropdown>(first).placeholder = editorFormat("{} (missing)", path != nullptr ? *path : std::string{});
            break;
        }
        case asset::SettingKind::Vector2:
        case asset::SettingKind::Vector3: {
            const math::Vec4 numbers = componentsOf(value);
            for (std::size_t index = 0; index < editor.parts.size(); ++index)
            {
                setNumber(editor.parts[index], numbers[static_cast<math::Vec4::length_type>(index)]);
            }
            break;
        }
        case asset::SettingKind::Color: {
            const math::Vec4 color = componentsOf(value);
            math::Vec4 linear = linearOf(math::Vec3{color.x, color.y, color.z});
            linear.w = color.w;
            setSwatch(first, linear, true);
            break;
        }
        }
    };
    for (const SettingRow& row : settingRows)
    {
        if (const std::optional<serialization::TextValue> value = asset::projectSettingValue(project, row.path))
        {
            show(row.editor, row.info, *value);
        }
        scene().get<UiRect>(row.revert.entity).visible = row.info != nullptr && row.info->revertable && !asset::isDefaultSetting(project, *row.info);
        scene().get<UiRect>(row.remove.entity).visible = row.info == nullptr;
        scene().get<UiRect>(row.addOverride.entity).visible = row.info == nullptr || row.info->overridable;
        for (const OverrideRow& entry : row.overrides)
        {
            const auto found = std::ranges::find_if(project.settingOverrides, [&](const asset::SettingOverride& kept) {
                return kept.path == row.path && kept.feature == entry.feature;
            });
            if (found != project.settingOverrides.end())
            {
                show(entry.editor, row.info, found->value);
            }
        }
    }
    // The colour the picker edits, as it is now.
    if (editedColor && colorPopupOpen())
    {
        if (const std::optional<serialization::TextValue> value = editedColorValue())
        {
            const math::Vec4 color = componentsOf(*value);
            math::Vec4 linear = linearOf(math::Vec3{color.x, color.y, color.z});
            linear.w = color.w;
            syncColorPopup(linear, true);
        }
    }
    // Adding a setting is for the General tab.
    const bool searching = scene().get<scene::UiText>(filter).text.find_first_not_of(" \t") != std::string::npos;
    scene().get<UiRect>(newSettingBar).visible = isGeneralPage(selected) || searching;
}

std::optional<serialization::TextValue> ProjectSettingsUi::editedColorValue() const
{
    if (!editedColor || editedColor->first >= settingRows.size())
    {
        return std::nullopt;
    }
    const SettingRow& row = settingRows[editedColor->first];
    if (editedColor->second < 0)
    {
        return asset::projectSettingValue(project, row.path);
    }
    const std::size_t index = static_cast<std::size_t>(editedColor->second);
    if (index >= row.overrides.size())
    {
        return std::nullopt;
    }
    const auto found = std::ranges::find_if(project.settingOverrides, [&](const asset::SettingOverride& kept) {
        return kept.path == row.path && kept.feature == row.overrides[index].feature;
    });
    return found != project.settingOverrides.end() ? std::optional(found->value) : std::nullopt;
}

void ProjectSettingsUi::answerSettingRows(ToolsState& state)
{
    static_cast<void>(state);
    ui::UiWorld& world = panel.world();
    // What an editor was changed to, as a value of its kind.
    const auto read = [&](const SettingEditor& editor, const asset::SettingInfo* info, std::size_t row,
                          int overrideIndex) -> std::optional<serialization::TextValue> {
        if (editor.parts.empty())
        {
            return std::nullopt;
        }
        const Entity first = editor.parts.front();
        const auto chosenIndex = [&]() -> std::optional<std::size_t> {
            if (!world.wasChanged(first))
            {
                return std::nullopt;
            }
            const std::int32_t index = scene().get<scene::UiDropdown>(first).selected;
            return index >= 0 ? std::optional(static_cast<std::size_t>(index)) : std::nullopt;
        };
        switch (editor.kind)
        {
        case asset::SettingKind::Bool:
            return world.wasChanged(first) ? std::optional(serialization::TextValue(scene().get<scene::UiToggle>(first).value)) : std::nullopt;
        case asset::SettingKind::Integer:
            return world.wasChanged(first)
                       ? std::optional(serialization::TextValue(static_cast<std::int64_t>(std::lround(scene().get<scene::UiNumberField>(first).value))))
                       : std::nullopt;
        case asset::SettingKind::Number:
            return world.wasChanged(first) ? std::optional(serialization::shortestNumber(scene().get<scene::UiNumberField>(first).value))
                                           : std::nullopt;
        case asset::SettingKind::Text:
            return endedField.isValid() && endedField == first ? std::optional(serialization::TextValue(scene().get<scene::UiText>(first).text))
                                                               : std::nullopt;
        case asset::SettingKind::Choice:
            if (const std::optional<std::size_t> index = chosenIndex(); index && info != nullptr && *index < info->choices.size())
            {
                return serialization::TextValue(std::string(info->choices[*index]));
            }
            return std::nullopt;
        case asset::SettingKind::Texture:
            if (const std::optional<std::size_t> index = chosenIndex(); index && *index < textureChoices.size())
            {
                return textureValue(textureChoices[*index]);
            }
            if (world.wasDropped(first) && world.dropped() != nullptr)
            {
                if (const std::optional<core::Uuid> uuid = core::Uuid::parse(world.dropped()->data))
                {
                    return textureValue(asset::AssetId{*uuid});
                }
            }
            return std::nullopt;
        case asset::SettingKind::Scene:
            if (const std::optional<std::size_t> index = chosenIndex(); index && *index < sceneChoices.size())
            {
                return serialization::TextValue(sceneChoices[*index]);
            }
            return std::nullopt;
        case asset::SettingKind::Vector2:
        case asset::SettingKind::Vector3: {
            bool changed = false;
            std::vector<float> values;
            for (const Entity part : editor.parts)
            {
                changed = changed || world.wasChanged(part);
                values.push_back(scene().get<scene::UiNumberField>(part).value);
            }
            return changed ? std::optional(vectorValue(editor.kind == asset::SettingKind::Vector2 ? "vec2" : "vec3", values)) : std::nullopt;
        }
        case asset::SettingKind::Color:
            if (world.wasClicked(first))
            {
                editedColor = std::pair(row, overrideIndex);
                openColorPopup(first);
            }
            return std::nullopt;
        }
        return std::nullopt;
    };

    std::optional<std::size_t> removed;
    for (std::size_t index = 0; index < settingRows.size(); ++index)
    {
        SettingRow& row = settingRows[index];
        if (const std::optional<serialization::TextValue> value = read(row.editor, row.info, index, -1))
        {
            static_cast<void>(asset::setProjectSetting(project, row.path, *value));
        }
        if (world.wasClicked(row.revert.entity) && row.info != nullptr)
        {
            asset::resetProjectSetting(project, *row.info);
        }
        if (world.wasClicked(row.remove.entity) && row.info == nullptr)
        {
            removed = index;
        }
        if (world.wasClicked(row.addOverride.entity))
        {
            overrideFor = index;
            const ui::LaidOutRect* const placed =
                world.canvases().empty() ? nullptr : world.canvases().front().layout.find(row.addOverride.entity);
            world.openPopup(scene(), overrideMenu, placed != nullptr ? std::optional(math::Vec2{placed->min.x, placed->max.y}) : std::nullopt);
        }
        for (std::size_t sub = 0; sub < row.overrides.size(); ++sub)
        {
            const OverrideRow& entry = row.overrides[sub];
            const auto found = std::ranges::find_if(project.settingOverrides, [&](const asset::SettingOverride& kept) {
                return kept.path == row.path && kept.feature == entry.feature;
            });
            if (found == project.settingOverrides.end())
            {
                continue;
            }
            if (const std::optional<serialization::TextValue> value = read(entry.editor, row.info, index, static_cast<int>(sub)))
            {
                found->value = *value;
            }
            if (world.wasClicked(entry.remove.entity))
            {
                project.settingOverrides.erase(found);
            }
        }
    }
    // The colour the picker changed.
    if (editedColor)
    {
        if (const std::optional<serialization::TextValue> current = editedColorValue())
        {
            const math::Vec4 color = componentsOf(*current);
            math::Vec4 linear = linearOf(math::Vec3{color.x, color.y, color.z});
            linear.w = color.w;
            if (const std::optional<math::Vec4> chosen = answerColorPopup(linear))
            {
                const math::Vec3 srgb = srgbOf(*chosen);
                const serialization::TextValue value = vectorValue("vec4", std::array{srgb.x, srgb.y, srgb.z, chosen->w});
                const SettingRow& row = settingRows[editedColor->first];
                if (editedColor->second < 0)
                {
                    static_cast<void>(asset::setProjectSetting(project, row.path, value));
                }
                else if (static_cast<std::size_t>(editedColor->second) < row.overrides.size())
                {
                    const std::string& feature = row.overrides[static_cast<std::size_t>(editedColor->second)].feature;
                    for (asset::SettingOverride& kept : project.settingOverrides)
                    {
                        if (kept.path == row.path && kept.feature == feature)
                        {
                            kept.value = value;
                        }
                    }
                }
            }
        }
        if (!colorPopupOpen())
        {
            editedColor.reset();
        }
    }
    // A value on a platform, from the value it has elsewhere.
    for (const auto& [feature, item] : overrideItems)
    {
        if (world.wasClicked(item.entity) && overrideFor < settingRows.size())
        {
            const SettingRow& row = settingRows[overrideFor];
            const bool known = std::ranges::any_of(project.settingOverrides, [&](const asset::SettingOverride& kept) {
                return kept.path == row.path && kept.feature == feature;
            });
            if (!known)
            {
                if (const std::optional<serialization::TextValue> value = asset::projectSettingValue(project, row.path))
                {
                    project.settingOverrides.push_back({.path = row.path, .feature = std::string(feature), .value = *value});
                }
            }
            world.closePopup(scene(), overrideMenu);
        }
    }
    if (removed)
    {
        const std::string path = settingRows[*removed].path;
        std::erase_if(project.customSettings, [&](const asset::CustomSetting& custom) { return custom.path == path; });
        std::erase_if(project.settingOverrides, [&](const asset::SettingOverride& entry) { return entry.path == path; });
    }

    // A setting the project adds.
    const bool entered = endedField.isValid() && endedField == newSettingPath && world.wasSubmitted(newSettingPath);
    if (world.wasClicked(addSetting.entity) || entered)
    {
        const std::string path = scene().get<scene::UiText>(newSettingPath).text;
        const std::int32_t kindIndex = scene().get<scene::UiDropdown>(newSettingKind).selected;
        std::string problem;
        if (!asset::validSettingPath(path))
        {
            problem = "Two parts or more, of letters, digits and underscores: game/difficulty";
        }
        else if (asset::projectSettingValue(project, path))
        {
            problem = "A setting has this path already";
        }
        else
        {
            const asset::SettingKind kind = addableKinds[static_cast<std::size_t>(std::clamp(kindIndex, 0, static_cast<std::int32_t>(addableKinds.size()) - 1))].first;
            project.customSettings.push_back({.path = path, .value = newSettingValue(kind)});
            scene().get<scene::UiText>(newSettingPath).text.clear();
            // Its page, once the frame shows it.
            pendingPage = pageKeyOf(path);
        }
        scene().get<scene::UiText>(newSettingStatus).text = problem;
    }
}

void ProjectSettingsUi::buildCards(ToolsState& state, EditorUiKit& kit)
{
    static_cast<void>(state);
    const float tool = closeButtonSize();

    // The settings by path, of the engine and of the project, on their pages, before the cards made by hand.
    buildSettingRows(kit);
    Section& android = pageCard(kit, rendererPage, "Mobile");
    static_assert(androidRenderingFields.size() == std::tuple_size_v<decltype(androidRendering)>);
    for (std::size_t i = 0; i < androidRenderingFields.size(); ++i)
    {
        const FormRow row = formRow(android, std::string(androidRenderingFields[i].label));
        androidRendering[i] = toggle(row.editor);
        tooltip(row.row, std::string(androidRenderingFields[i].tip));
    }
    const FormRow scaleRow = formRow(android, "Render Scale");
    renderScale = numbers(scaleRow.editor, single,
                          {.minValue = 25.0f, .maxValue = 100.0f, .step = 5.0f, .dragSpeed = 0.5f, .decimals = 0, .format = "{}%"})
                      .front();
    tooltip(scaleRow.row, "The share of the pixels of the screen, across and down, Android draws the scene with before it stretches it "
                          "over the screen. The interface keeps every pixel.");
    mobilePreset = action(kit, actions(&android), Icon::Gauge, "Mobile Preset");
    tooltip(mobilePreset.entity, "Replaces on phones and turns every heavy effect off, as a new project does");
    note(&android,
         "What a phone draws too slowly, turned off on Android and in the browsers of phones and tablets. Android draws the scene at the "
         "Render Scale of its screen; a browser draws the pixels of the page rather than all those of the screen. The editor and "
         "computers keep everything.",
         "dim", 2.0f);

    // Collision layers: their names, then which of the named ones touch, as a triangle.
    Section& names = pageCard(kit, 3, "Layer Names");
    note(&names, "Name the layers bodies use, then choose which ones touch.");
    for (std::size_t index = 0; index < asset::physicsLayerCount; ++index)
    {
        layerNames[index] = textField(formRow(names, editorFormat("Layer {}", index)).editor, index == 0 ? "Default" : "unused");
    }
    Section& collisions = pageCard(kit, 3, "Collisions");
    std::vector<std::uint32_t> named;
    for (std::uint32_t index = 0; index < asset::physicsLayerCount; ++index)
    {
        if (index == 0 || !project.physics.layerNames[index].empty())
        {
            named.push_back(index);
        }
    }
    const auto nameOf = [&](std::uint32_t layer) {
        return project.physics.layerNames[layer].empty() ? std::string("Default") : project.physics.layerNames[layer];
    };
    const float cellSize = std::round(font * 1.7f);
    const float box = std::round(font * 1.2f);
    const float labels = std::round(font * 8.0f);
    float longest = 0.0f;
    for (const std::uint32_t layer : named)
    {
        longest = std::max(longest, kit.textWidth(EditorUiKit::regularFont(), nameOf(layer), font, false));
    }
    const float header = std::round(longest * 0.71f + font * 1.4f);
    const std::size_t count = named.size();
    const Entity matrix = add(collisions.card, "Matrix",
                              UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {0.0f, 0.0f}, .offsetMin = {font * 0.35f, 0.0f},
                                     .offsetMax = {font * 0.35f + labels + static_cast<float>(count) * cellSize, header + static_cast<float>(count) * cellSize}});
    collisions.lines.push_back(Line{.entity = matrix});
    cells.clear();
    for (std::size_t column = 0; column < count; ++column)
    {
        // The names of the columns lean over them, as angled headers do.
        const std::string title = nameOf(named[count - 1 - column]);
        const float x = labels + static_cast<float>(column) * cellSize + cellSize * 0.5f;
        const float y = header - font * 0.5f;
        const float width = kit.textWidth(EditorUiKit::regularFont(), title, font, false) + 4.0f;
        asWritten(text(matrix,
                       UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {0.0f, 0.0f}, .offsetMin = {x, y - font * 0.7f}, .offsetMax = {x + width, y + font * 0.7f},
                              .pivot = {0.0f, 0.5f}, .rotation = -std::numbers::pi_v<float> * 0.25f},
                       title, "label"));
    }
    for (std::size_t row = 0; row < count; ++row)
    {
        const std::uint32_t layer = named[row];
        const float y = header + static_cast<float>(row) * cellSize;
        asWritten(text(matrix, UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {0.0f, 0.0f}, .offsetMin = {0.0f, y}, .offsetMax = {labels - font * 0.5f, y + cellSize}},
                       nameOf(layer), "label", false, scene::TextAlign::Right));
        for (std::size_t column = 0; column + row < count; ++column)
        {
            const std::uint32_t other = named[count - 1 - column];
            const float x = labels + static_cast<float>(column) * cellSize + (cellSize - box) * 0.5f;
            const Entity toggle = add(matrix, "Collides", UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {0.0f, 0.0f}, .offsetMin = {x, y + (cellSize - box) * 0.5f},
                                                                 .offsetMax = {x + box, y + (cellSize + box) * 0.5f}},
                                      "toggle");
            scene().add<scene::UiImage>(toggle);
            scene().add<scene::UiToggle>(toggle);
            scene().add<scene::UiButton>(toggle);
            tooltip(toggle, editorFormat("{} and {}", nameOf(layer), nameOf(other)));
            cells.push_back(Cell{.toggle = toggle, .layer = layer, .other = other});
        }
    }
    note(&collisions, "Changes apply the next time the game starts.");

    // Sorting layers, in the order they draw.
    Section& sorting = pageCard(kit, 4, "");
    note(&sorting, "Sprites draw over the sprites of the layers above theirs. Blended surfaces and particles draw in Default.", "dim", 2.0f);
    sortingRows.clear();
    const float buttons = tool * 3.0f + gap * 4.0f;
    for (std::size_t index = 0; index < project.sorting.layers.size(); ++index)
    {
        const FormRow row = formRow(sorting, std::format("{}", index));
        SortingRow made;
        const bool fixed = project.sorting.layers[index] == "Default";
        const UiRect fill{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 1.0f}, .offsetMin = {0.0f, 0.0f}, .offsetMax = {-buttons, 0.0f}};
        made.name = fixed ? text(row.editor, UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 1.0f}, .offsetMin = {font * 0.6f, 0.0f}, .offsetMax = {-buttons, 0.0f}},
                                 "Default", "text")
                          : field(row.editor, fill, "", "name");
        made.up = toolButton(kit, row.editor, Icon::ChevronUp, rightButton(tool, tool * 2.0f + gap * 2.0f));
        tooltip(made.up.entity, "Draw behind the layer above");
        made.down = toolButton(kit, row.editor, Icon::ChevronDown, rightButton(tool, tool + gap));
        tooltip(made.down.entity, "Draw in front of the layer below");
        made.remove = toolButton(kit, row.editor, Icon::Trash, rightButton(tool, 0.0f));
        tooltip(made.remove.entity, fixed ? "Default is always there" : "Remove the layer");
        enable(made.remove, !fixed);
        sortingRows.push_back(made);
    }
    addSortingLayer = action(kit, actions(&sorting), Icon::Plus, "Add Layer");
    note(&sorting, "Sprites name their layer: a sprite whose layer is renamed or removed draws in Default until it names a layer again.", "dim", 2.0f);

    // Audio: the mixer, as Godot's.
    buildAudio(kit);

    buildInputMap(*this, kit, 6);

    buildGlobals(kit);
    buildAddons(kit);

    Section& localization = pageCard(kit, 7, "Localization");
    const FormRow fallbackRow = formRow(localization, "Fallback Language");
    fallbackLanguage = choice(fallbackRow.editor);
    tooltip(fallbackRow.row, "What shows where the language of the player has no translation");
    const FormRow testRow = formRow(localization, "Test Language");
    testLanguage = choice(testRow.editor);
    tooltip(testRow.row, "The language the game plays in from the editor. Auto plays as the exported game does: the player's choice, "
                         "then the language of the system, then the fallback one");
    note(&localization, "The tables of translations are the .csv files of the project: Editor > Panels > Translations edits them. "
                        "The texts of the interfaces whose text is a key show its translation.",
         "dim", 3.0f);
}

void ProjectSettingsUi::sync(ToolsState& state, EditorUiKit& kit)
{
    static_cast<void>(kit);
    syncSettingRows(state);
    for (std::size_t i = 0; i < androidRenderingFields.size(); ++i)
    {
        setToggle(androidRendering[i], project.androidRendering.*androidRenderingFields[i].member);
    }
    setNumber(renderScale, std::round(project.androidRendering.renderScale * 100.0f));
    for (std::size_t index = 0; index < layerNames.size(); ++index)
    {
        setText(layerNames[index], project.physics.layerNames[index]);
    }
    for (const Cell& cell : cells)
    {
        scene().get<scene::UiToggle>(cell.toggle).value = project.physics.collides(cell.layer, cell.other);
    }

    // Sorting and audio.
    const std::vector<std::string>& layers = project.sorting.layers;
    for (std::size_t index = 0; index < sortingRows.size() && index < layers.size(); ++index)
    {
        const SortingRow& row = sortingRows[index];
        if (scene().has<scene::UiInput>(row.name))
        {
            setText(row.name, layers[index]);
        }
        enable(row.up, index > 0);
        enable(row.down, index + 1 < layers.size());
    }
    // Localization: the languages of the tables, with those chosen even when no table has them.
    const std::vector<std::string> languages = projectLanguages(state);
    const auto listed = [&](std::vector<std::string>& codes, const std::string& chosen) {
        codes = languages;
        if (!chosen.empty() && std::ranges::find(codes, chosen) == codes.end())
        {
            codes.push_back(chosen);
            std::ranges::sort(codes);
        }
    };
    const auto named = [](const std::vector<std::string>& codes) {
        std::vector<std::string> names;
        for (const std::string& code : codes)
        {
            names.push_back(code.empty() ? std::string("Auto (the player's, or the system's)") : std::format("{} ({})", asset::languageName(code), code));
        }
        return names;
    };
    listed(fallbackCodes, project.localization.fallbackLanguage);
    const auto fallback = std::ranges::find(fallbackCodes, project.localization.fallbackLanguage);
    setChoice(fallbackLanguage, named(fallbackCodes), fallback != fallbackCodes.end() ? static_cast<std::int32_t>(fallback - fallbackCodes.begin()) : -1);
    listed(testCodes, project.localization.testLanguage);
    testCodes.insert(testCodes.begin(), std::string{});
    const auto test = std::ranges::find(testCodes, project.localization.testLanguage);
    setChoice(testLanguage, named(testCodes), test != testCodes.end() ? static_cast<std::int32_t>(test - testCodes.begin()) : 0);
    syncAudio();
    syncInputMap(*this, state, kit);
}

void ProjectSettingsUi::answer(ToolsState& state, EditorUiKit& kit)
{
    const ui::UiWorld& world = panel.world();
    const auto typedText = [&](Entity entity) -> const std::string* {
        return endedField.isValid() && endedField == entity ? &scene().get<scene::UiText>(entity).text : nullptr;
    };
    const auto chosen = [&](Entity entity) -> std::optional<std::size_t> {
        if (!world.wasChanged(entity))
        {
            return std::nullopt;
        }
        const std::int32_t index = scene().get<scene::UiDropdown>(entity).selected;
        return index >= 0 ? std::optional(static_cast<std::size_t>(index)) : std::nullopt;
    };

    answerSettingRows(state);
    for (std::size_t i = 0; i < androidRenderingFields.size(); ++i)
    {
        if (world.wasChanged(androidRendering[i]))
        {
            project.androidRendering.*androidRenderingFields[i].member = scene().get<scene::UiToggle>(androidRendering[i]).value;
        }
    }
    if (world.wasChanged(renderScale))
    {
        project.androidRendering.renderScale = std::clamp(scene().get<scene::UiNumberField>(renderScale).value / 100.0f, 0.25f, 1.0f);
    }
    if (world.wasClicked(mobilePreset.entity))
    {
        project.androidRendering = asset::PlatformRendering::mobile();
    }
    for (std::size_t index = 0; index < layerNames.size(); ++index)
    {
        if (const std::string* const written = typedText(layerNames[index]))
        {
            project.physics.layerNames[index] = *written;
        }
    }
    for (const Cell& cell : cells)
    {
        if (world.wasChanged(cell.toggle))
        {
            project.physics.setCollides(cell.layer, cell.other, scene().get<scene::UiToggle>(cell.toggle).value);
        }
    }

    // Sorting.
    std::vector<std::string>& layers = project.sorting.layers;
    std::optional<std::size_t> raised;
    std::optional<std::size_t> removed;
    for (std::size_t index = 0; index < sortingRows.size() && index < layers.size(); ++index)
    {
        const SortingRow& row = sortingRows[index];
        if (const std::string* const written = typedText(row.name))
        {
            layers[index] = *written;
        }
        if (world.wasClicked(row.up.entity) && index > 0)
        {
            raised = index;
        }
        else if (world.wasClicked(row.down.entity) && index + 1 < layers.size())
        {
            raised = index + 1;
        }
        else if (world.wasClicked(row.remove.entity) && layers[index] != "Default")
        {
            removed = index;
        }
    }
    if (raised)
    {
        std::swap(layers[*raised], layers[*raised - 1]);
    }
    if (removed)
    {
        layers.erase(layers.begin() + static_cast<std::ptrdiff_t>(*removed));
    }
    if (world.wasClicked(addSortingLayer.entity))
    {
        std::string layer = "Layer";
        for (int suffix = 2; std::ranges::find(layers, layer) != layers.end(); ++suffix)
        {
            layer = editorFormat("Layer {}", suffix);
        }
        layers.push_back(std::move(layer));
    }

    // Localization.
    if (const std::optional<std::size_t> index = chosen(fallbackLanguage); index && *index < fallbackCodes.size())
    {
        project.localization.fallbackLanguage = fallbackCodes[*index];
    }
    if (const std::optional<std::size_t> index = chosen(testLanguage); index && *index < testCodes.size())
    {
        project.localization.testLanguage = testCodes[*index];
    }

    // Audio.
    answerAudio();
    answerInputMap(*this, state, kit);
    dirty = differs(project, state.database->project());
}

void ProjectSettingsUi::save(ToolsState& state)
{
    const ui::UiWorld& world = panel.world();
    if (!dirty || world.held().isValid() || world.isEditing())
    {
        return;
    }
    if (!asset::validateGlobals(project.globals))
        return;
    dirty = false;
    const asset::Project& saved = state.database->project();
    if (project.name.empty())
    {
        project.name = saved.name;
    }
    // Sorting layers have names, each its own, and Default among them.
    std::vector<std::string> kept;
    for (std::string& layer : project.sorting.layers)
    {
        if (!layer.empty() && std::ranges::find(kept, layer) == kept.end())
        {
            kept.push_back(std::move(layer));
        }
    }
    if (std::ranges::find(kept, "Default") == kept.end())
    {
        kept.insert(kept.begin(), "Default");
    }
    project.sorting.layers = std::move(kept);
    // What the window does not edit stays as it is.
    asset::Project written = saved;
    copyEdited(project, written);
    if (core::Result<void> updated = state.database->updateProject(written); !updated)
    {
        DEVEX_LOG_ERROR("Cannot save the project: {}", updated.error());
    }
}

void ProjectSettingsUi::update(ToolsState& state, EditorUiKit& kit, core::Duration delta, scene::Scene& edited)
{
    if (std::exchange(state.openAddonSettings, false))
        selected = addonsPage;
    const ThemeColors& colors = themeColors();
    kit.refreshTheme(colors);
    setFont(state.theme.fontSize);
    // The copy follows the project while nothing waits to be written, and starts again with another one.
    if (!dirty || project.file != state.database->project().file)
    {
        project = state.database->project();
        dirty = false;
    }
    // The frame is made again for another size of text, and when a setting of the project brings a page or takes one away.
    if (std::string laidOut = layoutPages(); !built || builtFont != font || laidOut != pagesBuiltFor)
    {
        clearAll();
        buildFrame(kit, pageNames, pageTree, true);
        pagesBuiltFor = std::move(laidOut);
        selected = std::min(selected, pageNames.size() - 1);
        buildNewSetting(kit);
        buildEventDialog(*this, kit);
        editedColor.reset();
        // Textures come from FileSystem, to be the icon of the game.
        panel.setDragIn([](const EditorDrag& payload) -> std::optional<std::pair<std::string, std::string>> {
            if (payload.is(assetPayload, sizeof(AssetPayload)))
            {
                AssetPayload asset;
                std::memcpy(&asset, payload.payload.data(), sizeof(asset));
                return std::pair{std::format("asset:{}", asset::toString(asset.type)), uuidFromBytes(asset.uuid).toString()};
            }
            return std::nullopt;
        });
    }
    styleTooltips(colors);
    // The page of a setting just added, now that the frame lists it.
    if (!pendingPage.empty())
    {
        if (const std::size_t page = pageOf(pendingPage); page != noPage)
        {
            selected = page;
            scene().get<scene::UiText>(filter).text.clear();
            filterDirty = true;
        }
        pendingPage.clear();
    }

    const asset::Project& saved = state.database->project();
    if (std::chrono::steady_clock::now() >= nextAddonScan)
    {
        addonPackages = asset::installedAddons(saved);
        addonMissing.clear();
        for (const asset::AddonInfo& addon : addonPackages)
            addonMissing.push_back(asset::missingAddonDependencies(saved, addon));
        addonCommands = state.addonCommands;
        nextAddonScan = std::chrono::steady_clock::now() + std::chrono::seconds(1);
    }
    // A window asking about an addon is not swept away by what comes in behind it.
    if (std::string wanted = signatureOf(); wanted != signature && !addonDialogOpen())
    {
        clearForm();
        buildCards(state, kit);
        signature = std::move(wanted);
    }
    labelWidth = std::clamp(std::round((panel.size().x - font * 12.0f) * 0.34f), font * 7.0f, font * 12.0f);
    sync(state, kit);
    syncGlobals();
    syncAddons();
    applyFilter();
    filterInputMap(*this);
    measureTitles(kit);
    layoutCards(kit);
    panel.update(kit, delta, UiPanel::zoomFor(font));
    answerForm();
    answerFrame();
    answer(state, kit);
    answerGlobals();
    answerAddons(state, kit, edited);
    dirty = dirty || project.globals != state.database->project().globals ||
            project.addons != state.database->project().addons;
    save(state);
    scene().get<scene::UiText>(saveStatus).text =
        asset::validateGlobals(project.globals) ? "Changes are saved automatically."
                                                : "Fix the Globals warning to save your changes.";
    numberCursor(state, panel);
}

void drawProjectSettingsWindow(ToolsState& state, scene::Scene& scene)
{
    DEVEX_PROFILE_SCOPE("Project Settings");
    if (!state.showProjectSettings || state.database == nullptr)
    {
        return;
    }
    EditorUiKit& kit = editorUiKit(state);
    if (!state.projectSettingsUi)
    {
        state.projectSettingsUi = std::make_shared<ProjectSettingsUi>();
    }
    if (beginFormWindow(state, "Project Settings", &state.showProjectSettings, 72.0f, 43.0f))
    {
        state.projectSettingsUi->update(state, kit, core::Duration(state.input.delta()), scene);
        if (state.projectSettingsUi->closeRequested)
            state.showProjectSettings = false;
        endFormWindow(state);
    }
}

void renderFormWindows(ToolsState& state, render::RenderWorld& world)
{
    DEVEX_PROFILE_SCOPE("Window images");
    if (!state.uiKit)
    {
        return;
    }
    const math::Vec4 background = linearColor(themeColors().panel);
    for (const auto& [title, native] : state.nativeWindows)
    {
        if (native->used && native->surface != 0)
        {
            world.uiWindowImages.push_back({.target = native->target, .surface = native->surface});
        }
    }
    if (state.editorSettingsUi)
    {
        state.editorSettingsUi->panel.render(*state.uiKit, world, background);
    }
    if (state.projectSettingsUi)
    {
        state.projectSettingsUi->panel.render(*state.uiKit, world, background);
    }
    renderExportWindow(state, world);
    renderDebuggingWindow(state, world);
    renderEditorDialogs(state, world);
}

} // namespace devex::tools::detail
