#include "tools/EditorDock.hpp"
#include "tools/EditorLanguage.hpp"
#include "tools/Theme.hpp"

#include <devex/asset/Artifact.hpp>
#include <devex/asset/Primitives.hpp>
#include <devex/asset/Project.hpp>
#include <devex/asset/import/AnimatorFile.hpp>
#include <devex/asset/import/AssetDatabase.hpp>
#include <devex/asset/import/CurveFile.hpp>
#include <devex/asset/import/SpriteFramesFile.hpp>
#include <devex/asset/import/TilesetFile.hpp>
#include <devex/core/File.hpp>
#include <devex/core/JobSystem.hpp>
#include <devex/core/Log.hpp>
#include <devex/core/Uuid.hpp>
#include <devex/platform/Platform.hpp>
#include <devex/platform/Input.hpp>
#include <devex/render/Renderer.hpp>
#include <devex/scene/ComponentRegistry.hpp>
#include <devex/scene/AnimationComponents.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/SceneSerializer.hpp>
#include <devex/tools/ToolsOverlay.hpp>

#include <thread>
#include <stop_token>
#include <atomic>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <set>
#include <format>
#include <string>
#include <vector>

TEST_CASE("The tools overlay renders over the scene without validation errors", "[tools][gpu]")
{
    std::vector<std::string> errors;
    const devex::core::LogSinkId sink =
        devex::core::addLogSink([&errors](const devex::core::LogRecord& record) {
            if (record.level >= devex::core::LogLevel::Error)
            {
                errors.emplace_back(record.message);
            }
        });
    {
        auto platform = devex::platform::Platform::create();
        REQUIRE(platform.has_value());
        auto window = platform->createWindow(
            {.title = "Devex tools tests", .width = 800, .height = 600, .vulkan = true, .hidden = true});
        REQUIRE(window.has_value());
        auto renderer = devex::render::Renderer::create(*platform, *window, {.validation = true});
        if (!renderer)
        {
            FAIL(std::format("{}", renderer.error()));
        }

        auto overlay = devex::tools::ToolsOverlay::create(*platform, *window, *renderer);
        if (!overlay)
        {
            FAIL(std::format("{}", overlay.error()));
        }

        devex::scene::Scene scene;
        const devex::scene::Entity entity = scene.createEntity("Inspected");
        scene.add<devex::scene::Transform>(entity);
        (*overlay)->setVisible(true);

        std::set<std::uint32_t> surfaces;
        for (int frame = 0; frame < 6; ++frame)
        {
            if (frame == 2)
            {
                // The first menu of the tools: Edit.
                (*overlay)->openMenu(devex::tools::EditorMenu::Scene);
            }
            platform->pollEvents([](const devex::platform::Event&) {});
            (*overlay)->update(scene, std::chrono::milliseconds(16));
            devex::render::RenderWorld& world = renderer->beginFrame();
            (*overlay)->prepareRender(scene, world, devex::tools::PlayState::Editing);
            for (const devex::render::UiSurface& surface : world.uiSurfaces)
            {
                if (!surface.draws.empty())
                {
                    surfaces.insert(surface.id);
                }
            }
            const devex::core::Result<void> presented = renderer->endFrame();
            if (!presented)
            {
                FAIL(std::format("frame {}: {}", frame, presented.error()));
            }
        }
        CHECK(renderer->stats().gpuMemoryBudget > 0);
        // The menu bar of the tools is the one of the editor, with the two menus they have, which
        // open in the layer over the window.
        CHECK(surfaces.contains(14));
        CHECK(surfaces.contains(15));
        CHECK_FALSE(surfaces.contains(16));
    }
    devex::core::removeLogSink(sink);

    for (const std::string& error : errors)
    {
        UNSCOPED_INFO(error);
    }
    CHECK(errors.empty());
}

TEST_CASE("The editor lets the application rest while nothing moves, unless asked to update continuously", "[tools][gpu]")
{
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / ("devex-rest-" + devex::core::Uuid::generate().toString());
    std::filesystem::create_directories(root);
    const std::filesystem::path settings = root / "editor.dvx";
    {
        auto platform = devex::platform::Platform::create();
        REQUIRE(platform.has_value());
        auto window = platform->createWindow({.title = "Devex rest tests", .width = 800, .height = 600, .vulkan = true, .hidden = true});
        REQUIRE(window.has_value());
        auto renderer = devex::render::Renderer::create(*platform, *window, {});
        REQUIRE(renderer.has_value());
        devex::scene::Scene scene;
        const auto draw = [&](devex::tools::ToolsOverlay& tools, int frames) {
            for (int frame = 0; frame < frames; ++frame)
            {
                platform->pollEvents([](const devex::platform::Event&) {});
                tools.update(scene, std::chrono::milliseconds(16));
                devex::render::RenderWorld& world = renderer->beginFrame();
                tools.prepareRender(scene, world, devex::tools::PlayState::Editing);
                REQUIRE(renderer->endFrame());
            }
        };
        {
            // The project manager, untouched: nothing moves, and frames after waits leave the
            // statistics alone.
            auto editor = devex::tools::ToolsOverlay::create(*platform, *window, *renderer, devex::tools::ToolsMode::Editor, settings);
            REQUIRE(editor.has_value());
            CHECK_FALSE((*editor)->updatesContinuously());
            draw(**editor, 2);
            (*editor)->setResting(true);
            draw(**editor, 2);
            CHECK_FALSE((*editor)->isAnimating());
        }
        // Asked to draw every frame, as Editor Settings wrote it.
        REQUIRE(devex::core::writeTextFile(settings, "[theme update_continuously=true]\n"));
        {
            auto editor = devex::tools::ToolsOverlay::create(*platform, *window, *renderer, devex::tools::ToolsMode::Editor, settings);
            REQUIRE(editor.has_value());
            CHECK((*editor)->updatesContinuously());
        }
        // The tools over a game draw with it.
        auto overlay = devex::tools::ToolsOverlay::create(*platform, *window, *renderer);
        REQUIRE(overlay.has_value());
        CHECK((*overlay)->updatesContinuously());
    }
    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);
}

TEST_CASE("The project list says when a newer Devex is out, and asks once a day", "[tools][updates][gpu]")
{
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / ("devex-updates-" + devex::core::Uuid::generate().toString());
    std::filesystem::create_directories(root);
    {
        auto platform = devex::platform::Platform::create();
        REQUIRE(platform.has_value());
        auto window = platform->createWindow({.title = "Devex update tests", .width = 800, .height = 600, .vulkan = true, .hidden = true});
        REQUIRE(window.has_value());
        auto renderer = devex::render::Renderer::create(*platform, *window, {});
        REQUIRE(renderer.has_value());
        devex::scene::Scene scene;
        const auto draw = [&](devex::tools::ToolsOverlay& tools) {
            platform->pollEvents([](const devex::platform::Event&) {});
            tools.update(scene, std::chrono::milliseconds(16));
            devex::render::RenderWorld& world = renderer->beginFrame();
            tools.prepareRender(scene, world, devex::tools::PlayState::Editing);
            REQUIRE(renderer->endFrame());
        };
        std::atomic_int asked = 0;
        std::atomic_bool answers = true;
        const devex::tools::TextFetcher fetcher = [&](const std::string&, std::stop_token) -> devex::core::Result<std::string> {
            ++asked;
            if (!answers)
            {
                return devex::core::makeError(devex::core::ErrorCode::Io, "no connection");
            }
            return std::string(R"([{"tag_name": "v99.0.0", "draft": false, "prerelease": false}])");
        };
        // Starts the editor on a file of settings, until the question it asked has had its answer.
        const auto start = [&](const std::filesystem::path& settings, int expected) {
            auto tools = devex::tools::ToolsOverlay::create(*platform, *window, *renderer, devex::tools::ToolsMode::Editor, settings);
            REQUIRE(tools.has_value());
            (*tools)->setTextFetcher(fetcher);
            for (int frame = 0; frame < 400 && asked < expected; ++frame)
            {
                draw(**tools);
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            for (int frame = 0; frame < 8; ++frame)
            {
                draw(**tools);
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            return (*tools)->announcedRelease();
        };

        // The first start asks, the list says so, and it stays known for the rest of the day without asking again.
        CHECK(start(root / "first.dvx", 1) == "99.0.0");
        CHECK(asked == 1);
        CHECK(start(root / "first.dvx", 1) == "99.0.0");
        CHECK(asked == 1);

        // Without a connection, it says nothing, and the next start asks again.
        answers = false;
        CHECK(start(root / "offline.dvx", 2).empty());
        CHECK(asked == 2);
        CHECK(start(root / "offline.dvx", 3).empty());
        CHECK(asked == 3);

        // Turned off, it never asks, and does not announce what it had heard.
        answers = true;
        REQUIRE(devex::core::writeTextFile(root / "off.dvx", "[updates check=false newest=\"99.0.0\"]\n"));
        CHECK(start(root / "off.dvx", 3).empty());
        CHECK(asked == 3);
    }
    std::error_code error;
    std::filesystem::remove_all(root, error);
}

TEST_CASE("The scenes of a project wait for its game code to compile before they open", "[tools][code][gpu]")
{
    using namespace devex;
    struct Directory
    {
        std::filesystem::path path = std::filesystem::temp_directory_path() / ("devex-opening-" + core::Uuid::generate().toString());
        ~Directory() { std::error_code error; std::filesystem::remove_all(path, error); }
    } directory;
    auto project = asset::createProject(directory.path, "Opening test");
    REQUIRE(project);
    scene::Scene authored;
    const core::Uuid thing = authored.uuid(authored.createEntity("Thing"));
    REQUIRE(scene::saveSceneFile(authored, project->assetsDirectory() / "scenes" / "level.dvxscene"));
    core::JobSystem jobs(1);
    auto database = asset::AssetDatabase::open(*project, jobs, {.watchFiles = false});
    REQUIRE(database);
    (*database)->waitForImports();
    auto platform = platform::Platform::create();
    REQUIRE(platform);
    auto window = platform->createWindow({.width = 1000, .height = 800, .vulkan = true, .hidden = true});
    REQUIRE(window);
    auto renderer = render::Renderer::create(*platform, *window, {.validation = true});
    REQUIRE(renderer);
    auto editor = tools::ToolsOverlay::create(*platform, *window, *renderer, tools::ToolsMode::Editor, directory.path / "settings.dvx");
    REQUIRE(editor);
    scene::Scene scene;
    // A frame of the editor, and whether it shows a dialog.
    const auto frame = [&] {
        platform->pollEvents([](const platform::Event&) {});
        (*editor)->update(scene, std::chrono::milliseconds(16), tools::PlayState::Editing);
        auto& world = renderer->beginFrame();
        (*editor)->prepareRender(scene, world, tools::PlayState::Editing);
        const bool dialog = std::ranges::any_of(world.uiSurfaces, [](const auto& surface) { return surface.id == 11 && !surface.draws.empty(); });
        REQUIRE(renderer->endFrame());
        return dialog;
    };

    // The code compiles as the project opens: its scene waits, and a dialog tells how it goes.
    (*editor)->setGameCodeStatus({.state = tools::GameCodeStatus::State::Building, .step = "C++", .progress = 0.5f,
                                  .lastLine = "[1/2] Building CXX object CMakeFiles/Game.dir/Game.cpp.o"});
    (*editor)->setAssetDatabase(database->get());
    bool shown = false;
    for (int index = 0; index < 4; ++index)
    {
        shown = frame() || shown;
    }
    CHECK(shown);
    CHECK_FALSE(scene.findEntity(thing).isValid());

    // Once it is loaded, the scene opens with it, and the dialog goes.
    (*editor)->setGameCodeStatus({.state = tools::GameCodeStatus::State::Ready});
    frame();
    CHECK(scene.findEntity(thing).isValid());
    bool still = false;
    for (int index = 0; index < 3; ++index)
    {
        still = frame();
    }
    CHECK_FALSE(still);

    // Without code to wait for, the scenes of a project open at once.
    (*editor)->setAssetDatabase(nullptr);
    frame();
    (*editor)->setGameCodeStatus({.state = tools::GameCodeStatus::State::None});
    (*editor)->setAssetDatabase(database->get());
    frame();
    CHECK(scene.findEntity(thing).isValid());
}

TEST_CASE("FileSystem shows empty folders and confirms their deletion", "[tools][filesystem][gpu]")
{
    using namespace devex;
    struct Directory
    {
        std::filesystem::path path = std::filesystem::temp_directory_path() / ("devex-filesystem-ui-" + core::Uuid::generate().toString());
        ~Directory() { std::error_code error; std::filesystem::remove_all(path, error); }
    } directory;
    auto project = asset::createProject(directory.path, "FileSystem test");
    REQUIRE(project);
    const auto empty = project->assetsDirectory() / "Empty";
    std::filesystem::create_directory(empty);
    core::JobSystem jobs(1);
    auto database = asset::AssetDatabase::open(*project, jobs, {.watchFiles = false});
    REQUIRE(database);
    auto platform = platform::Platform::create();
    REQUIRE(platform);
    auto window = platform->createWindow({.width = 1000, .height = 800, .vulkan = true, .hidden = true});
    REQUIRE(window);
    auto renderer = render::Renderer::create(*platform, *window, {.validation = true});
    REQUIRE(renderer);
    auto editor = tools::ToolsOverlay::create(*platform, *window, *renderer, tools::ToolsMode::Editor, directory.path / "settings.dvx");
    REQUIRE(editor);
    (*editor)->setAssetDatabase(database->get());
    scene::Scene scene;
    math::Extent2D dialogSize{};
    const auto frame = [&](math::Vec2 mouse = {}, bool click = false, platform::Key key = platform::Key::Unknown) {
        platform->pollEvents([](const platform::Event&) {});
        auto& input = const_cast<platform::Input&>(platform->toolsInput());
        input.moveMouse(mouse, {});
        input.setMouseButtonDown(platform::MouseButton::Left, click);
        for (auto candidate : {platform::Key::Delete, platform::Key::Escape})
        {
            input.setKeyDown(candidate, key == candidate);
        }
        (*editor)->update(scene, std::chrono::milliseconds(16), tools::PlayState::Editing);
        auto& world = renderer->beginFrame();
        (*editor)->prepareRender(scene, world, tools::PlayState::Editing);
        bool dialog = false;
        for (const auto& surface : world.uiSurfaces)
        {
            if (surface.id == 11 && !surface.draws.empty())
            {
                dialog = true;
                dialogSize = surface.size;
            }
        }
        REQUIRE(renderer->endFrame());
        return dialog;
    };
    frame();
    frame();
    const float scale = tools::detail::effectiveInterfaceScale({}, window->displayScale());
    const auto metrics = tools::detail::deriveThemeMetrics({}, window->displayScale());
    const float padding = metrics.panelPadding;
    const auto dock = tools::detail::placeDock(
        tools::detail::DockLayout::defaults(true), [](std::string_view) { return true; },
        devex::math::Vec2(0.0f, metrics.menuBarHeight),
        devex::math::Vec2(1000.0f, 800.0f - metrics.statusBarHeight),
        metrics.dockGap, metrics.tabHeight);
    const auto& files = dock.contents[static_cast<std::size_t>(tools::detail::DockSlot::LeftBottom)];
    // res://, assets, Empty: the third row is present even though no asset was imported.
    const math::Vec2 row{files.min.x + padding + 110.0f * scale,
                         files.min.y + padding + (28.0f + 5.6f + 2.0f + 2.5f * 26.0f) * scale};
    frame(row, true);
    frame(row);
    REQUIRE(frame(row, false, platform::Key::Delete));
    CHECK(std::filesystem::exists(empty));
    frame({}, false, platform::Key::Escape);
    CHECK_FALSE(frame());
    CHECK(std::filesystem::exists(empty));
    frame(row, true);
    frame(row);
    REQUIRE(frame(row, false, platform::Key::Delete));
    frame();
    const float pixelsPerPoint = static_cast<float>(window->pixelSize().width) / static_cast<float>(window->size().width);
    const math::Vec2 confirm{500.0f + static_cast<float>(dialogSize.width) / pixelsPerPoint * 0.5f - 72.8f * scale,
                             400.0f + static_cast<float>(dialogSize.height) / pixelsPerPoint * 0.5f - 32.2f * scale};
    frame(confirm, true);
    frame(confirm);
    CHECK_FALSE(frame());
    CHECK_FALSE(std::filesystem::exists(empty));
    CHECK(std::filesystem::is_directory(project->assetsDirectory()));
    const math::Vec2 assetsRow{row.x, row.y - 26.0f * scale};
    frame(assetsRow, true);
    frame(assetsRow);
    CHECK_FALSE(frame(assetsRow, false, platform::Key::Delete));
    CHECK(std::filesystem::is_directory(project->assetsDirectory()));
}

TEST_CASE("FileSystem Create New asks for a type name and destination", "[tools][filesystem][gpu]")
{
    using namespace devex;
    struct Directory
    {
        std::filesystem::path path = std::filesystem::temp_directory_path() / ("devex-create-ui-" + core::Uuid::generate().toString());
        ~Directory() { std::error_code error; std::filesystem::remove_all(path, error); }
    } directory;
    auto project = asset::createProject(directory.path, "Creation UI test");
    REQUIRE(project);
    std::filesystem::create_directory(project->assetsDirectory() / "Empty");
    std::filesystem::create_directory(project->codeDirectory() / "Gameplay");
    core::JobSystem jobs(1);
    auto database = asset::AssetDatabase::open(*project, jobs, {.watchFiles = false});
    REQUIRE(database);
    auto platform = platform::Platform::create();
    REQUIRE(platform);
    auto window = platform->createWindow({.width = 1000, .height = 800, .vulkan = true, .hidden = true});
    REQUIRE(window);
    auto renderer = render::Renderer::create(*platform, *window, {.validation = true});
    REQUIRE(renderer);
    auto editor = tools::ToolsOverlay::create(*platform, *window, *renderer, tools::ToolsMode::Editor, directory.path / "settings.dvx");
    REQUIRE(editor);
    (*editor)->setAssetDatabase(database->get());
    scene::Scene scene;
    math::Extent2D dialogSize{};
    const auto frame = [&](math::Vec2 mouse = {}, bool left = false, bool right = false,
                           std::string_view typed = {}, platform::Key key = platform::Key::Unknown) {
        platform->pollEvents([](const platform::Event&) {});
        auto& input = const_cast<platform::Input&>(platform->toolsInput());
        input.moveMouse(mouse, {});
        input.setMouseButtonDown(platform::MouseButton::Left, left);
        input.setMouseButtonDown(platform::MouseButton::Right, right);
        input.addTypedText(typed);
        for (auto candidate : {platform::Key::Enter, platform::Key::Down, platform::Key::Escape})
        {
            input.setKeyDown(candidate, key == candidate);
        }
        (*editor)->update(scene, std::chrono::milliseconds(16), tools::PlayState::Editing);
        auto& world = renderer->beginFrame();
        (*editor)->prepareRender(scene, world, tools::PlayState::Editing);
        bool dialog = false;
        for (const auto& surface : world.uiSurfaces)
        {
            if (surface.id == 11 && !surface.draws.empty())
            {
                dialog = true;
                dialogSize = surface.size;
            }
        }
        REQUIRE(renderer->endFrame());
        return dialog;
    };
    frame();
    frame();
    const float scale = tools::detail::effectiveInterfaceScale({}, window->displayScale());
    const auto metrics = tools::detail::deriveThemeMetrics({}, window->displayScale());
    const float padding = metrics.panelPadding;
    const auto dock = tools::detail::placeDock(
        tools::detail::DockLayout::defaults(true), [](std::string_view) { return true; },
        devex::math::Vec2(0.0f, metrics.menuBarHeight),
        devex::math::Vec2(1000.0f, 800.0f - metrics.statusBarHeight),
        metrics.dockGap, metrics.tabHeight);
    const auto& files = dock.contents[static_cast<std::size_t>(tools::detail::DockSlot::LeftBottom)];
    const math::Vec2 row{files.min.x + padding + 110.0f * scale,
                         files.min.y + padding + (28.0f + 5.6f + 2.0f + 2.5f * 26.0f) * scale};
    frame(row, false, true);
    frame(row);
    const math::Vec2 createNew = row + math::Vec2{35.0f, 14.0f} * scale;
    frame(createNew, true);
    frame(createNew);
    REQUIRE(frame());
    const float pixelsPerPoint = static_cast<float>(window->pixelSize().width) / static_cast<float>(window->size().width);
    const auto chooseType = [&](int index) {
        const float unit = static_cast<float>(dialogSize.width) / pixelsPerPoint / 476.0f;
        const float top = 400.0f - static_cast<float>(dialogSize.height) / pixelsPerPoint * 0.5f;
        const math::Vec2 option{500.0f, top + (125.5f + static_cast<float>(index) * 43.0f) * unit};
        frame(option, true);
        frame(option);
        REQUIRE(frame());
    };
    const auto confirm = [&] {
        const float unit = static_cast<float>(dialogSize.width) / pixelsPerPoint / 532.0f;
        const math::Vec2 point{500.0f + static_cast<float>(dialogSize.width) / pixelsPerPoint * 0.5f - 192.0f * unit,
                               400.0f + static_cast<float>(dialogSize.height) / pixelsPerPoint * 0.5f - 32.5f * unit};
        frame(point, true);
        frame(point);
        CHECK_FALSE(frame());
    };
    SECTION("An asset is named inside the folder used to open the menu")
    {
        chooseType(3); // Tileset
        frame({}, false, false, "World tiles");
        confirm();
        const auto file = project->assetsDirectory() / "Empty/World tiles.dvxtileset";
        REQUIRE(std::filesystem::is_regular_file(file));
        CHECK(asset::parseTilesetFile(*core::readTextFile(file)));
        CHECK_FALSE((*editor)->takeRequests().newScript);
    }
    SECTION("A script chooses a destination inside code")
    {
        chooseType(0); // Script
        frame({}, false, false, "PlayerMovement");
        const float unit = static_cast<float>(dialogSize.width) / pixelsPerPoint / 532.0f;
        const float top = 400.0f - static_cast<float>(dialogSize.height) / pixelsPerPoint * 0.5f;
        const math::Vec2 folder{550.0f, top + 191.5f * unit};
        frame(folder, true);
        frame(folder);
        frame(folder, false, false, {}, platform::Key::Down);
        frame(folder);
        frame(folder, false, false, {}, platform::Key::Enter);
        frame(folder);
        confirm();
        const auto request = (*editor)->takeRequests().newScript;
        REQUIRE(request);
        CHECK(request->name == "PlayerMovement");
        CHECK(request->csharp);
        CHECK(request->folder == "res://code/Gameplay");
    }
}

TEST_CASE("Output follows startup messages without toggling Follow", "[tools][log][gpu]")
{
    auto platform = devex::platform::Platform::create();
    REQUIRE(platform);
    auto window = platform->createWindow({.width = 1000, .height = 800, .vulkan = true, .hidden = true});
    REQUIRE(window);
    auto renderer = devex::render::Renderer::create(*platform, *window, {.validation = true});
    REQUIRE(renderer);
    auto overlay = devex::tools::ToolsOverlay::create(*platform, *window, *renderer);
    REQUIRE(overlay);
    (*overlay)->setVisible(true);
    devex::scene::Scene scene;
    const float scale = devex::tools::detail::effectiveInterfaceScale({}, window->displayScale());
    const auto metrics = devex::tools::detail::deriveThemeMetrics({}, window->displayScale());
    const float padding = metrics.panelPadding;
    const auto dock = devex::tools::detail::placeDock(
        devex::tools::detail::DockLayout::defaults(false), [](std::string_view) { return true; },
        devex::math::Vec2(0.0f, metrics.menuBarHeight), devex::math::Vec2(1000.0f, 800.0f),
        metrics.dockGap, metrics.tabHeight);
    const auto& output = dock.contents[static_cast<std::size_t>(devex::tools::detail::DockSlot::Bottom)];
    const devex::math::Vec2 follow{output.max.x - padding - 17.5f * scale,
                                 output.min.y + padding + 14.0f * scale};
    const auto frame = [&](bool pressed = false) {
        platform->pollEvents([](const devex::platform::Event&) {});
        auto& input = const_cast<devex::platform::Input&>(platform->toolsInput());
        input.moveMouse(follow, {});
        input.setMouseButtonDown(devex::platform::MouseButton::Left, pressed);
        (*overlay)->update(scene, std::chrono::milliseconds(16));
        auto& world = renderer->beginFrame();
        (*overlay)->prepareRender(scene, world, devex::tools::PlayState::Editing);
        std::size_t textIndices = 0;
        for (const auto& surface : world.uiSurfaces)
        {
            if (surface.id != 3) continue;
            for (const auto& draw : surface.draws)
            {
                if (draw.kind == devex::render::UiDrawKind::Text || draw.kind == devex::render::UiDrawKind::Glyph) textIndices += draw.indexCount;
            }
        }
        REQUIRE(renderer->endFrame());
        return textIndices;
    };
    const auto forceFollow = [&] {
        frame(true);
        frame(false);
        frame(true);
        frame(false);
        return frame();
    };
    // Fill the log BEFORE the panel has a layout. Its last lines have recognizably more glyphs. Each
    // line differs from the one before, which the panel would otherwise count on one line.
    for (int line = 0; line < 300; ++line)
    {
        DEVEX_LOG_INFO("{} {}", line < 290 ? "x" : "Last startup messages must be visible immediately without clicking Follow", line);
    }
    frame();
    frame();
    const auto initiallyFollowed = frame();
    const auto explicitlyFollowed = forceFollow();
    REQUIRE(explicitlyFollowed > 1000);
    CHECK(initiallyFollowed == explicitlyFollowed);
    // Following also works when eviction keeps the bounded log at the same number of lines.
    for (int line = 0; line < 2200; ++line) DEVEX_LOG_INFO("x {}", line);
    frame();
    frame();
    for (int line = 0; line < 10; ++line) DEVEX_LOG_INFO("The newest messages still follow when the log is full {}", line);
    frame();
    const auto followedWhenFull = frame();
    CHECK(followedWhenFull == forceFollow());
}

TEST_CASE("Clearing a scrolled output keeps its current rows valid and shows new messages", "[tools][log][gpu]")
{
    auto platform = devex::platform::Platform::create();
    REQUIRE(platform.has_value());
    auto window = platform->createWindow({.width = 1000, .height = 800, .vulkan = true, .hidden = true});
    REQUIRE(window.has_value());
    auto renderer = devex::render::Renderer::create(*platform, *window, {.validation = true});
    REQUIRE(renderer.has_value());
    auto overlay = devex::tools::ToolsOverlay::create(*platform, *window, *renderer);
    REQUIRE(overlay.has_value());
    (*overlay)->setVisible(true);
    devex::scene::Scene scene;

    // Locate Clear in the default dock: it is the penultimate icon of the Output toolbar.
    const float scale = devex::tools::detail::effectiveInterfaceScale({}, window->displayScale());
    const auto metrics = devex::tools::detail::deriveThemeMetrics({}, window->displayScale());
    const float padding = metrics.panelPadding;
    const auto dock = devex::tools::detail::placeDock(
        devex::tools::detail::DockLayout::defaults(false), [](std::string_view) { return true; },
        devex::math::Vec2(0.0f, metrics.menuBarHeight), devex::math::Vec2(1000.0f, 800.0f),
        metrics.dockGap, metrics.tabHeight);
    const auto& output = dock.contents[static_cast<std::size_t>(devex::tools::detail::DockSlot::Bottom)];
    const devex::math::Vec2 clear{output.max.x - padding - (35.0f * 1.5f + 3.5f) * scale,
                                output.min.y + padding + 14.0f * scale};

    const auto frame = [&](bool pressed = false) {
        platform->pollEvents([](const devex::platform::Event&) {});
        // Inject input without moving the desktop pointer or showing the test window.
        auto& input = const_cast<devex::platform::Input&>(platform->toolsInput());
        input.moveMouse(clear, {});
        input.setMouseButtonDown(devex::platform::MouseButton::Left, pressed);
        (*overlay)->update(scene, std::chrono::milliseconds(16));
        auto& world = renderer->beginFrame();
        (*overlay)->prepareRender(scene, world, devex::tools::PlayState::Editing);
        std::size_t textIndices = 0;
        bool found = false;
        for (const auto& surface : world.uiSurfaces)
        {
            if (surface.id == 3)
            {
                found = true;
                for (const auto& draw : surface.draws)
                {
                    if (draw.kind == devex::render::UiDrawKind::Text || draw.kind == devex::render::UiDrawKind::Glyph)
                    {
                        textIndices += draw.indexCount;
                    }
                }
            }
        }
        REQUIRE(found);
        REQUIRE(renderer->endFrame());
        return textIndices;
    };
    frame();
    frame();
    // Hundreds of lines, then enough to evict old entries from the bounded log buffer.
    for (int count : {300, 2200})
    {
        CAPTURE(count);
        for (int line = 0; line < count; ++line)
        {
            DEVEX_LOG_INFO("Output regression message {}: a line that can be selected and cleared", line);
        }
        frame();
        const std::size_t filled = frame();
        REQUIRE(filled > 1000);
        frame(true);
        frame(false); // Clear is handled here, after the visible rows were laid out.
        const std::size_t emptied = frame();
        CHECK(emptied < filled / 2);
        DEVEX_LOG_INFO("A new message after clearing must still appear in the output");
        CHECK(frame() > emptied);
        frame(true);
        frame(false);
        frame();
        // Clearing an already empty output must also be harmless.
        frame(true);
        frame(false);
        CHECK(frame() <= emptied);
    }
}

TEST_CASE("The editor opens the project's scenes in tabs and renders its viewport without validation errors",
          "[tools][gpu]")
{
    std::vector<std::string> errors;
    const devex::core::LogSinkId sink =
        devex::core::addLogSink([&errors](const devex::core::LogRecord& record) {
            if (record.level >= devex::core::LogLevel::Error)
            {
                errors.emplace_back(record.message);
            }
        });
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / ("devex-editor-" + devex::core::Uuid::generate().toString());
    {
        // A project with two scenes: a level with a light, a camera and a cube, and a menu.
        const devex::asset::Project project = *devex::asset::createProject(root, "Editor test");
        devex::scene::Scene authored;
        const devex::scene::Entity cube = authored.createEntity("Cube");
        authored.add<devex::scene::Transform>(cube);
        authored.add<devex::scene::MeshRenderer>(cube, devex::scene::MeshRenderer{.mesh = devex::asset::builtin::cubeMesh});
        const devex::scene::Entity light = authored.createEntity("Lamp");
        authored.add<devex::scene::Transform>(light, devex::scene::Transform{.position = {1.0f, 2.0f, 1.0f}});
        authored.add<devex::scene::PointLight>(light);
        const devex::scene::Entity camera = authored.createEntity("Camera");
        authored.add<devex::scene::Transform>(camera, devex::scene::Transform{.position = {0.0f, 1.0f, 5.0f}});
        authored.add<devex::scene::Camera>(camera);
        REQUIRE(devex::scene::saveSceneFile(authored, project.assetsDirectory() / "scenes" / "level.dvxscene"));
        devex::scene::Scene menu;
        static_cast<void>(menu.createEntity("Title"));
        REQUIRE(devex::scene::saveSceneFile(menu, project.assetsDirectory() / "scenes" / "menu.dvxscene"));
        // The editor left the project with both scenes open and the level on screen.
        REQUIRE(devex::core::writeTextFile(project.cacheDirectory() / "editor.dvx",
                                           "[editor format=2 active_scene=\"res://assets/scenes/level.dvxscene\"]\n"
                                           "[scene path=\"res://assets/scenes/menu.dvxscene\"]\n"
                                           "[scene path=\"res://assets/scenes/level.dvxscene\" x=0 y=1 z=0 yaw=-30 "
                                           "pitch=-20 distance=8 speed=6]\n"));

        devex::core::JobSystem jobs(1);
        auto database = devex::asset::AssetDatabase::open(project, jobs, {.watchFiles = false});
        REQUIRE(database.has_value());

        // What the pages of the inspector show: a texture cut into sprites, a sound, a curve, an
        // animator, and sprite frames and a tileset of those sprites.
        const std::filesystem::path art = project.assetsDirectory() / "art";
        std::filesystem::create_directories(art);
        const std::filesystem::path data(DEVEX_TEST_DATA_DIRECTORY);
        std::filesystem::copy_file(data / "checker.png", art / "checker.png");
        std::filesystem::copy_file(data / "audio" / "tone.wav", art / "tone.wav");
        REQUIRE(devex::core::writeTextFile(art / "ease.dvxcurve", devex::asset::writeCurveFile(devex::asset::linearCurve())));
        devex::asset::AnimatorData states;
        states.layers[0].entry = "Idle";
        states.parameters.push_back({.name = "Speed"});
        states.layers[0].states.push_back({.name = "Idle"});
        states.layers[0].states.push_back({.name = "Run", .blend = devex::asset::AnimatorBlend::Linear, .motions = {{}, {.threshold = 1.0f}},
                                           .parameter = "Speed"});
        states.layers[0].transitions.push_back(
            {.from = "Idle", .to = "Run", .conditions = {{.parameter = "Speed", .test = devex::asset::AnimatorTest::Greater, .value = 0.1f}}});
        states.layers.push_back({.name = "Arms", .entry = "Empty", .states = {{.name = "Empty"}}, .mask = {"Arm"}});
        REQUIRE(devex::core::writeTextFile(art / "states.dvxanimator", devex::asset::writeAnimatorFile(states)));
        // A table of translations, which French does not finish.
        const std::string translations = "keys,en,fr\nPLAY,Play,Jouer\nQUIT,Quit,\n";
        REQUIRE(devex::core::writeTextFile(art / "menu.csv", translations));
        const auto settleAssets = [&] {
            (*database)->refresh();
            (*database)->waitForImports();
            static_cast<void>((*database)->update());
        };
        settleAssets();
        const std::optional<devex::asset::AssetId> checker = (*database)->findByPath("res://assets/art/checker.png");
        REQUIRE(checker.has_value());
        const std::array<devex::serialization::TextProperty, 3> grid{devex::serialization::TextProperty{"sprite_mode", std::string("grid")},
                                                                     devex::serialization::TextProperty{"columns", std::int64_t{2}},
                                                                     devex::serialization::TextProperty{"rows", std::int64_t{2}}};
        REQUIRE((*database)->setImportOptions(*checker, grid).has_value());
        settleAssets();
        std::vector<devex::asset::AssetId> sprites;
        // Kept while the loop reads it: a member reached through the arrow of a temporary does not
        // extend its life.
        const std::optional<devex::asset::SourceFile> checkerSource = (*database)->sourceOf(*checker);
        REQUIRE(checkerSource.has_value());
        for (const devex::asset::AssetId id : checkerSource->assets)
        {
            if ((*database)->find(id)->type == devex::asset::AssetType::Sprite)
            {
                sprites.push_back(id);
            }
        }
        REQUIRE_FALSE(sprites.empty());
        devex::asset::SpriteFramesData frames;
        frames.animations.push_back({.name = "spin", .fps = 8.0f, .loop = true, .frames = sprites});
        REQUIRE(devex::core::writeTextFile(art / "spin.dvxframes", devex::asset::writeSpriteFramesFile(frames)));
        devex::asset::TilesetData tiles;
        for (std::size_t index = 0; index < sprites.size(); ++index)
        {
            tiles.tiles.push_back({.id = static_cast<std::uint32_t>(index + 1), .sprite = sprites[index]});
        }
        tiles.tiles.front().frames = sprites;
        tiles.tiles.front().fps = 4.0f;
        REQUIRE(devex::core::writeTextFile(art / "tiles.dvxtileset", devex::asset::writeTilesetFile(tiles)));
        settleAssets();

        auto platform = devex::platform::Platform::create();
        REQUIRE(platform.has_value());
        auto window = platform->createWindow({.width = 800, .height = 600, .vulkan = true, .hidden = true});
        REQUIRE(window.has_value());
        auto renderer = devex::render::Renderer::create(*platform, *window, {.validation = true});
        if (!renderer)
        {
            FAIL(std::format("{}", renderer.error()));
        }
        auto cubeMesh = renderer->createMesh(devex::asset::makeCube());
        REQUIRE(cubeMesh.has_value());

        auto editor = devex::tools::ToolsOverlay::create(*platform, *window, *renderer, devex::tools::ToolsMode::Editor, root / "user.dvx");
        if (!editor)
        {
            FAIL(std::format("{}", editor.error()));
        }
        CHECK((*editor)->isVisible());
        (*editor)->setVisible(false);
        CHECK((*editor)->isVisible());

        int projectCodeChecks = 0;
        (*editor)->setProjectCodeStatusProvider([&](const devex::asset::Project& inspected) {
            CHECK(inspected.file == project.file);
            ++projectCodeChecks;
            return devex::tools::ProjectCodeStatus{.needsUpdate = true,
                                                   .message = "Game code was built for an older engine API."};
        });

        // Without a project, the project manager is shown.
        devex::scene::Scene scene;
        using devex::tools::PlayState;
        for (int frame = 0; frame < 2; ++frame)
        {
            platform->pollEvents([](const devex::platform::Event&) {});
            (*editor)->update(scene, std::chrono::milliseconds(16), PlayState::Editing);
            devex::render::RenderWorld& world = renderer->beginFrame();
            (*editor)->prepareRender(scene, world, PlayState::Editing);
            // The project manager is made with the interface of the engine, drawn into an image
            // of its own that the tools show.
            REQUIRE(world.uiSurfaces.size() == 1);
            CHECK_FALSE(world.uiSurfaces.front().draws.empty());
            CHECK(world.uiSurfaces.front().size.width > 0);
            REQUIRE(renderer->endFrame());
            CHECK_FALSE((*editor)->takeRequests().openProject.has_value());
        }
        CHECK(projectCodeChecks == 0);
        (*editor)->setAssetDatabase(database->get());
        // The text panel participates in docking and renders alongside the scene, including Play.
        (*editor)->openTextFile(project.file);

        std::set<std::uint32_t> surfaces;
        for (int frame = 0; frame < 8; ++frame)
        {
            // Two frames play, one is paused, then editing resumes.
            const PlayState playState = frame >= 3 && frame < 5 ? PlayState::Playing
                                        : frame == 5            ? PlayState::Paused
                                                                : PlayState::Editing;
            platform->pollEvents([](const devex::platform::Event&) {});
            (*editor)->update(scene, std::chrono::milliseconds(16), playState);
            scene.updateTransforms();

            devex::render::RenderWorld& world = renderer->beginFrame();
            for ([[maybe_unused]] auto [entity, transform, mesh] :
                 scene.view<devex::scene::WorldTransform, devex::scene::MeshRenderer>())
            {
                world.meshes.push_back({.mesh = *cubeMesh, .transform = transform.matrix, .objectId = entity.index + 1});
            }
            (*editor)->prepareRender(scene, world, playState);
            CHECK(world.viewport.width > 0);
            for (const devex::render::UiSurface& surface : world.uiSurfaces)
            {
                surfaces.insert(surface.id);
            }
            if (playState == PlayState::Editing)
            {
                // The grid and the icon of the light.
                CHECK_FALSE(world.sceneLines.empty());
                CHECK_FALSE(world.overlayLines.empty());
            }
            else
            {
                // The scene beside the game, through the editor camera with its grid; the game in a view of
                // its own, which takes its interface.
                CHECK_FALSE(world.sceneLines.empty());
                REQUIRE(world.views.size() == 1);
                CHECK(world.views[0].interface);
                CHECK(world.views[0].extent.width > 0);
                CHECK(world.views[0].extent.height > 0);
            }
            const devex::core::Result<void> presented = renderer->endFrame();
            if (!presented)
            {
                FAIL(std::format("frame {}: {}", frame, presented.error()));
            }
            const devex::tools::EditorRequests requests = (*editor)->takeRequests();
            CHECK_FALSE(requests.quit);
        }

        // FileSystem and Output are made with the interface of the engine as well, each in its image; the
        // project manager is gone.
        CHECK(surfaces.contains(2));
        CHECK(surfaces.contains(3));
        // The scene tree too.
        CHECK(surfaces.contains(5));
        CHECK_FALSE(surfaces.contains(1));
        // The inspector, which says to choose something while nothing is selected.
        CHECK(surfaces.contains(6));
        // Statistics waits behind Output, in the same place of the dock: a panel behind a tab is not
        // drawn. The dock itself is, with the tabs of its places.
        CHECK_FALSE(surfaces.contains(12));
        CHECK(surfaces.contains(22));
        // The frame of the editor: its menu bar, its status bar, and the tabs of the scenes over the
        // toolbar of the view. Nothing opened a menu or rested on a button: the layer over them is
        // not drawn.
        CHECK(surfaces.contains(14));
        CHECK(surfaces.contains(16));
        CHECK(surfaces.contains(17));
        CHECK_FALSE(surfaces.contains(15));
        // While the game plays, the view is framed by an overlay of that interface over its image.
        CHECK(surfaces.contains(21));

        // The inspector of entities is made with the interface of the engine as well: an entity that
        // carries every component of the engine shows a row for each of their fields, and several
        // entities the components they share.
        const auto inspectorFrames = [&](int count, std::uint32_t shown = 6) {
            bool drawn = false;
            for (int frame = 0; frame < count; ++frame)
            {
                platform->pollEvents([](const devex::platform::Event&) {});
                (*editor)->update(scene, std::chrono::milliseconds(16), PlayState::Editing);
                scene.updateTransforms();
                devex::render::RenderWorld& world = renderer->beginFrame();
                (*editor)->prepareRender(scene, world, PlayState::Editing);
                for (const devex::render::UiSurface& surface : world.uiSurfaces)
                {
                    drawn |= surface.id == shown && !surface.draws.empty();
                }
                const devex::core::Result<void> presented = renderer->endFrame();
                if (!presented)
                {
                    FAIL(std::format("inspector frame {}: {}", frame, presented.error()));
                }
            }
            return drawn;
        };
        const devex::scene::Entity everything = scene.createEntity("Everything");
        for (const devex::scene::ComponentType& type : devex::scene::componentRegistry().types())
        {
            static_cast<void>(type.emplace(scene, everything));
        }
        const std::array<devex::core::Uuid, 1> alone{scene.uuid(everything)};
        (*editor)->select(alone);
        CHECK(inspectorFrames(3));
        std::vector<devex::core::Uuid> level;
        for (devex::scene::Entity top = scene.firstRoot(); top.isValid(); top = scene.nextSibling(top))
        {
            if (top != everything)
            {
                level.push_back(scene.uuid(top));
            }
        }
        (*editor)->select(level);
        CHECK(inspectorFrames(3));
        (*editor)->select({});
        scene.destroyEntity(everything);
        static_cast<void>(inspectorFrames(1));

        // A page for each kind of asset, and for the others their name and their file.
        for (const char* path : {"res://assets/art/checker.png", "res://assets/art/tone.wav", "res://assets/art/ease.dvxcurve",
                                 "res://assets/art/states.dvxanimator", "res://assets/art/spin.dvxframes", "res://assets/art/tiles.dvxtileset",
                                 "res://assets/art/menu.csv", "res://assets/scenes/menu.dvxscene"})
        {
            const std::optional<devex::asset::AssetId> id = (*database)->findByPath(path);
            REQUIRE(id.has_value());
            INFO(path);
            (*editor)->selectAsset(*id);
            CHECK(inspectorFrames(3));
        }
        (*editor)->selectAsset({});

        // The windows of settings, the export, the debugging window and the dialogs are made with the
        // interface of the engine as well, each in its image; Project Settings makes every section.
        using devex::tools::EditorWindow;
        for (const auto& [opened, surface] : std::array<std::pair<EditorWindow, std::uint32_t>, 10>{{
                 {EditorWindow::EditorSettings, 7},
                 {EditorWindow::ProjectSettings, 8},
                 {EditorWindow::Export, 9},
                 {EditorWindow::Debugging, 10},
                 {EditorWindow::NewScript, 11},
                 {EditorWindow::About, 11},
                 {EditorWindow::Profiler, 13},
                 {EditorWindow::Translations, 24},
                 {EditorWindow::Animation, 18},
                 {EditorWindow::Animator, 19},
             }})
        {
            INFO(static_cast<int>(opened));
            (*editor)->openWindow(opened);
            CHECK(inspectorFrames(3, surface));
        }
        // Over an AnimationPlayer, the Animation panel is another panel: its animations rather than clips.
        const devex::scene::Entity player = scene.createEntity("Player");
        scene.add<devex::scene::AnimationPlayer>(player);
        (*editor)->openWindow(EditorWindow::Animation);
        const std::array<devex::core::Uuid, 1> animated{scene.uuid(player)};
        (*editor)->select(animated);
        CHECK(inspectorFrames(3, 27));
        (*editor)->select({});
        scene.destroyEntity(player);
        CHECK(inspectorFrames(3, 18));
        (*editor)->openWindow(EditorWindow::Animator);
        // The windows of settings and the dialogs are modals: the last one opened stands over the veil
        // of the modal layer, the others wait under it.
        CHECK(inspectorFrames(2, 23));

        // The Animator panel shows the graph of the controller chosen in FileSystem, its states as nodes
        // and its transitions as lines of that interface.
        const std::optional<devex::asset::AssetId> controller = (*database)->findByPath("res://assets/art/states.dvxanimator");
        REQUIRE(controller.has_value());
        (*editor)->selectAsset(*controller);
        CHECK(inspectorFrames(3, 19));
        (*editor)->selectAsset({});

        // The Translations panel shows the table chosen in FileSystem, its keys down and its languages
        // across, and leaves its file as it was written until a cell changes.
        const std::optional<devex::asset::AssetId> table = (*database)->findByPath("res://assets/art/menu.csv");
        REQUIRE(table.has_value());
        CHECK((*database)->find(*table)->type == devex::asset::AssetType::Translation);
        (*editor)->selectAsset(*table);
        (*editor)->openWindow(EditorWindow::Translations);
        CHECK(inspectorFrames(3, 24));
        CHECK(devex::core::readTextFile(art / "menu.csv").value_or("") == translations);
        (*editor)->selectAsset({});

        // The Script screen shows the file it is given in an area of text of that interface.
        (*editor)->openTextFile(project.file);
        CHECK(inspectorFrames(3, 20));

        // The menus of the menu bar are menus of that interface, in a layer over the whole window that
        // is drawn while one is open.
        using devex::tools::EditorMenu;
        for (const EditorMenu title : {EditorMenu::Scene, EditorMenu::Edit, EditorMenu::Project, EditorMenu::Editor, EditorMenu::Help})
        {
            INFO(static_cast<int>(title));
            (*editor)->openMenu(title);
            CHECK(inspectorFrames(3, 15));
        }
        (*editor)->closeMenu();
        CHECK_FALSE(inspectorFrames(2, 15));

        // Both scenes opened, the level on screen and the menu in a background tab, without unsaved changes.
        CHECK(scene.entityCount() == 3);
        std::size_t backgroundEntities = 0;
        std::size_t backgroundScenes = 0;
        (*editor)->forEachBackgroundScene([&](devex::scene::Scene& background) {
            ++backgroundScenes;
            backgroundEntities += background.entityCount();
        });
        CHECK(backgroundScenes == 1);
        CHECK(backgroundEntities == 1);
        CHECK((*editor)->confirmClose(scene));
        (*editor)->setAssetDatabase(nullptr);
        backgroundScenes = 0;
        (*editor)->forEachBackgroundScene([&](devex::scene::Scene&) { ++backgroundScenes; });
        CHECK(backgroundScenes == 0);

        // Returning home checks the project once, and the warning stays cached while drawing.
        for (int frame = 0; frame < 3; ++frame)
        {
            platform->pollEvents([](const devex::platform::Event&) {});
            (*editor)->update(scene, std::chrono::milliseconds(16), PlayState::Editing);
            static_cast<void>(renderer->beginFrame());
            REQUIRE(renderer->endFrame());
        }
        CHECK(projectCodeChecks == 1);
        // Replacing the provider invalidates the cached warning, for example after a rebuild.
        (*editor)->setProjectCodeStatusProvider([&](const devex::asset::Project& inspected) {
            CHECK(inspected.file == project.file);
            ++projectCodeChecks;
            return devex::tools::ProjectCodeStatus{};
        });
        platform->pollEvents([](const devex::platform::Event&) {});
        (*editor)->update(scene, std::chrono::milliseconds(16), PlayState::Editing);
        static_cast<void>(renderer->beginFrame());
        REQUIRE(renderer->endFrame());
        CHECK(projectCodeChecks == 2);

        // The open scenes are remembered for the next session.
        const devex::core::Result<std::string> settings = devex::core::readTextFile(project.cacheDirectory() / "editor.dvx");
        REQUIRE(settings.has_value());
        CHECK(settings->find("menu.dvxscene") != std::string::npos);
        CHECK(settings->find("active_scene=\"res://assets/scenes/level.dvxscene\"") != std::string::npos);
        // The user's settings keep the theme and the project.
        const devex::core::Result<std::string> user = devex::core::readTextFile(root / "user.dvx");
        REQUIRE(user.has_value());
        CHECK(user->find("[theme") != std::string::npos);
        CHECK(user->find("Editor test.dvxproj") != std::string::npos);
        editor->reset();
        renderer->destroyMesh(*cubeMesh);
    }
    devex::core::removeLogSink(sink);
    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);

    for (const std::string& error : errors)
    {
        UNSCOPED_INFO(error);
    }
    CHECK(errors.empty());
}

TEST_CASE("Reflection probes are baked from the edited scene into files next to it", "[tools][gpu][probe]")
{
    std::vector<std::string> errors;
    const devex::core::LogSinkId sink = devex::core::addLogSink([&errors](const devex::core::LogRecord& record) {
        if (record.level >= devex::core::LogLevel::Error)
        {
            errors.emplace_back(record.message);
        }
    });
    const std::filesystem::path root = std::filesystem::temp_directory_path() / ("devex-probes-" + devex::core::Uuid::generate().toString());
    {
        // A room: a cube 3 m in front of a probe, under the sky.
        const devex::asset::Project project = *devex::asset::createProject(root, "Probe test");
        devex::scene::Scene authored;
        const devex::scene::Entity cube = authored.createEntity("Cube");
        authored.add<devex::scene::Transform>(cube, devex::scene::Transform{.position = {0.0f, 0.0f, -3.0f}});
        authored.add<devex::scene::MeshRenderer>(cube, devex::scene::MeshRenderer{.mesh = devex::asset::builtin::cubeMesh});
        const devex::scene::Entity probe = authored.createEntity("Room/Probe");
        authored.add<devex::scene::Transform>(probe);
        authored.add<devex::scene::ReflectionProbe>(probe, devex::scene::ReflectionProbe{.resolution = devex::scene::ProbeResolution::Low});
        const devex::core::Uuid probeId = authored.uuid(probe);
        // And a volume of eight probes around the probe, whose light bounces twice.
        const devex::scene::Entity volume = authored.createEntity("Room volume");
        authored.add<devex::scene::Transform>(volume);
        authored.add<devex::scene::LightProbeVolume>(volume, devex::scene::LightProbeVolume{.size = {2.0f, 2.0f, 2.0f}, .spacing = 2.0f});
        const devex::core::Uuid volumeId = authored.uuid(volume);
        REQUIRE(devex::scene::saveSceneFile(authored, project.assetsDirectory() / "scenes" / "room.dvxscene"));
        REQUIRE(devex::core::writeTextFile(project.cacheDirectory() / "editor.dvx",
                                           "[editor format=2 active_scene=\"res://assets/scenes/room.dvxscene\"]\n"
                                           "[scene path=\"res://assets/scenes/room.dvxscene\"]\n"));
        devex::core::JobSystem jobs(1);
        auto database = devex::asset::AssetDatabase::open(project, jobs, {.watchFiles = false});
        REQUIRE(database.has_value());
        (*database)->refresh();
        (*database)->waitForImports();

        auto platform = devex::platform::Platform::create();
        REQUIRE(platform.has_value());
        auto window = platform->createWindow({.width = 640, .height = 480, .vulkan = true, .hidden = true});
        REQUIRE(window.has_value());
        auto renderer = devex::render::Renderer::create(*platform, *window, {.validation = true});
        if (!renderer)
        {
            FAIL(std::format("{}", renderer.error()));
        }
        auto cubeMesh = renderer->createMesh(devex::asset::makeCube());
        REQUIRE(cubeMesh.has_value());
        auto editor = devex::tools::ToolsOverlay::create(*platform, *window, *renderer, devex::tools::ToolsMode::Editor, root / "user.dvx");
        if (!editor)
        {
            FAIL(std::format("{}", editor.error()));
        }
        // What it says is checked in English, whatever the language of the system.
        devex::tools::detail::setEditorLanguage("en", {});
        (*editor)->setAssetDatabase(database->get());

        devex::scene::Scene scene;
        using devex::tools::PlayState;
        bool asked = false;
        int frames = 0;
        for (; frames < 200 && (!asked || (*editor)->isBakingProbes() || frames < 8); ++frames)
        {
            platform->pollEvents([](const devex::platform::Event&) {});
            (*editor)->update(scene, std::chrono::milliseconds(16), PlayState::Editing);
            scene.updateTransforms();
            // The editor opened the scene: its probes are baked from the next frames.
            if (!asked && scene.findEntity(probeId).isValid())
            {
                (*editor)->bakeReflectionProbes(scene);
                CHECK((*editor)->isBakingProbes());
                asked = true;
            }
            devex::render::RenderWorld& world = renderer->beginFrame();
            for ([[maybe_unused]] auto [entity, transform, mesh] : scene.view<devex::scene::WorldTransform, devex::scene::MeshRenderer>())
            {
                world.meshes.push_back({.mesh = *cubeMesh, .transform = transform.matrix, .objectId = entity.index + 1});
            }
            (*editor)->prepareRender(scene, world, PlayState::Editing);
            REQUIRE(renderer->endFrame());
            std::vector<devex::render::CapturedImage> captures = renderer->takeCaptures();
            (*editor)->receiveCaptures(captures);
        }
        REQUIRE(asked);
        CHECK_FALSE((*editor)->isBakingProbes());
        INFO((*editor)->probeBakeStatus());
        CHECK((*editor)->probeBakeStatus().starts_with("Baked 1 probe"));

        // One file next to the scene, named after it and the probe, which the probe now points at.
        const std::filesystem::path file = project.assetsDirectory() / "scenes" / "room Room Probe.dvxprobe";
        REQUIRE(std::filesystem::exists(file));
        const devex::core::Result<std::vector<std::byte>> bytes = devex::core::readBinaryFile(file);
        REQUIRE(bytes.has_value());
        const devex::core::Result<devex::asset::ReflectionProbeData> baked = devex::asset::decodeReflectionProbe(*bytes);
        REQUIRE(baked.has_value());
        CHECK(baked->size == 128);
        const std::optional<devex::asset::AssetId> id = (*database)->findByPath("res://assets/scenes/room Room Probe.dvxprobe");
        REQUIRE(id.has_value());
        const devex::scene::Entity bakedProbe = scene.findEntity(probeId);
        REQUIRE(bakedProbe.isValid());
        CHECK(scene.get<devex::scene::ReflectionProbe>(bakedProbe).capture == *id);

        // The sky above, the cube in front: the face that looks at the cube is darker there.
        const devex::asset::ProbeTexel up = devex::asset::probeTexel(*baked, 2, 64, 64);
        const devex::asset::ProbeTexel front = devex::asset::probeTexel(*baked, 5, 64, 64);
        CHECK(up.green > 1000.0f);
        CHECK(front.green < up.green * 0.95f);

        // The volume, baked bounce after bounce, a few probes a frame.
        (*editor)->bakeIrradianceVolumes(scene);
        REQUIRE((*editor)->isBakingVolumes());
        for (int frame = 0; frame < 300 && (*editor)->isBakingVolumes(); ++frame)
        {
            platform->pollEvents([](const devex::platform::Event&) {});
            (*editor)->update(scene, std::chrono::milliseconds(16), PlayState::Editing);
            scene.updateTransforms();
            devex::render::RenderWorld& world = renderer->beginFrame();
            for ([[maybe_unused]] auto [entity, transform, mesh] : scene.view<devex::scene::WorldTransform, devex::scene::MeshRenderer>())
            {
                world.meshes.push_back({.mesh = *cubeMesh, .transform = transform.matrix, .objectId = entity.index + 1});
            }
            (*editor)->prepareRender(scene, world, PlayState::Editing);
            REQUIRE(renderer->endFrame());
            std::vector<devex::render::CapturedImage> captures = renderer->takeCaptures();
            (*editor)->receiveCaptures(captures);
        }
        for (int frame = 0; frame < 3; ++frame)
        {
            (*editor)->update(scene, std::chrono::milliseconds(16), PlayState::Editing);
        }
        INFO((*editor)->volumeBakeStatus());
        CHECK((*editor)->volumeBakeStatus().starts_with("Baked 1 volume of 8 probes, 2 bounces"));
        const std::filesystem::path volumeFile = project.assetsDirectory() / "scenes" / "room Room volume.dvxirradiance";
        REQUIRE(std::filesystem::exists(volumeFile));
        const devex::core::Result<std::vector<std::byte>> volumeBytes = devex::core::readBinaryFile(volumeFile);
        REQUIRE(volumeBytes.has_value());
        const devex::core::Result<devex::asset::IrradianceVolumeData> light = devex::asset::decodeIrradianceVolume(*volumeBytes);
        REQUIRE(light.has_value());
        CHECK(light->probeCount() == 8);
        // Under the sky, every probe takes light.
        CHECK(light->coefficients[1] > 100.0f);
        const std::optional<devex::asset::AssetId> volumeAsset = (*database)->findByPath("res://assets/scenes/room Room volume.dvxirradiance");
        REQUIRE(volumeAsset.has_value());
        CHECK(scene.get<devex::scene::LightProbeVolume>(scene.findEntity(volumeId)).irradiance == *volumeAsset);
    }
    devex::core::removeLogSink(sink);
    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);
    for (const std::string& error : errors)
    {
        UNSCOPED_INFO(error);
    }
    CHECK(errors.empty());
}
