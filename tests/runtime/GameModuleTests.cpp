#include <devex/core/Uuid.hpp>
#include <devex/platform/Platform.hpp>
#include <devex/runtime/ComponentViews.hpp>
#include <devex/runtime/Game.hpp>
#include <devex/runtime/GameModule.hpp>
#include <devex/scene/ComponentRegistry.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/FieldValue.hpp>
#include <devex/scene/Prefab.hpp>
#include <devex/scene/SceneSerializer.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <format>
#include <string>
#include <stdexcept>
#include <vector>

using devex::runtime::GameModule;
using devex::runtime::GameRegistry;
using devex::runtime::SystemContext;
using devex::runtime::SystemPhase;
using devex::scene::Entity;
using devex::scene::Scene;

namespace {

const std::filesystem::path testModule{DEVEX_TEST_GAME_MODULE};

// A directory removed at the end of the test.
class TemporaryDirectory
{
public:
    TemporaryDirectory()
        : path(std::filesystem::temp_directory_path() / ("devex-modules-" + devex::core::Uuid::generate().toString()))
    {
    }

    ~TemporaryDirectory()
    {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }

    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

    std::filesystem::path path;
};

[[nodiscard]] std::int32_t counterValue(const Scene& scene, Entity entity)
{
    const devex::scene::ComponentType* const type = devex::scene::componentRegistry().find("Counter");
    REQUIRE(type != nullptr);
    const devex::reflection::FieldInfo* const field = type->type->findField("value");
    return *static_cast<const std::int32_t*>(field->address(type->find(scene, entity)));
}

std::vector<std::string> order;

void first(SystemContext&)
{
    order.emplace_back("first");
}

void throwing(SystemContext&)
{
    order.emplace_back("throwing");
    throw std::runtime_error("broken on purpose");
}

void second(SystemContext&)
{
    order.emplace_back("second");
}

void early(SystemContext&)
{
    order.emplace_back("early");
}

// The entry points of a game linked into the program, as the web player made for a game has them.
std::uint32_t linkedApiVersion()
{
    return devex::runtime::gameApiVersion;
}

std::uint32_t olderApiVersion()
{
    return devex::runtime::gameApiVersion - 1;
}

void registerLinkedGame(GameRegistry* game)
{
    game->system("Linked", devex::runtime::SystemPhase::Update, &first);
}

} // namespace

TEST_CASE("A game linked into the program registers through its entry points", "[runtime][game]")
{
    const auto module = GameModule::linked(&linkedApiVersion, &registerLinkedGame);
    REQUIRE(module.has_value());
    REQUIRE((*module)->registry().systems().size() == 1);
    CHECK((*module)->registry().systems()[0].name == "Linked");
    // Built against other headers, it is refused before it registers anything.
    const auto older = GameModule::linked(&olderApiVersion, &registerLinkedGame);
    REQUIRE_FALSE(older.has_value());
    CHECK(older.error().code == devex::core::ErrorCode::Unsupported);
}

TEST_CASE("Systems run by phase, order and registration", "[runtime][game]")
{
    GameRegistry registry;
    registry.system("First", SystemPhase::Update, &first);
    registry.system("Throwing", SystemPhase::Update, &throwing);
    registry.system("Second", SystemPhase::Update, &second);
    registry.system("Early", SystemPhase::Update, &early, -1);
    registry.system("Fixed", SystemPhase::FixedUpdate, &first);
    registry.system("Ignored", SystemPhase::Update, nullptr);
    REQUIRE(registry.systems().size() == 5);
    CHECK(registry.systems()[0].name == "Fixed");

    auto platform = devex::platform::Platform::create();
    REQUIRE(platform.has_value());
    auto window = platform->createWindow({.hidden = true});
    REQUIRE(window.has_value());
    devex::runtime::AssetManager assets(nullptr, nullptr);
    Scene scene;
    SystemContext context{.scene = scene, .input = platform->input(), .window = *window, .assets = assets};
    order.clear();
    // The exception of a system is reported, and the systems after it run, as in C#.
    registry.run(SystemPhase::Update, context);
    CHECK(order == std::vector<std::string>{"early", "first", "throwing", "second"});
}

TEST_CASE("Unloading a game module forgets the prefabs that held its components", "[runtime][game]")
{
    const TemporaryDirectory copies;
    const devex::asset::AssetId prefab = devex::asset::AssetId::generate();
    devex::scene::setPrefabSourceLoader([prefab](devex::asset::AssetId asked) -> devex::core::Result<std::string> {
        if (asked != prefab)
        {
            return devex::core::makeError(devex::core::ErrorCode::NotFound, "no such prefab");
        }
        return std::string("[scene format=1]\n\n"
                           "[entity uuid=\"7daae435-06f5-54aa-b285-e3278b16f58f\" name=\"Counted\"]\n\n"
                           "[component type=\"Counter\"]\nvalue = 3\n");
    });

    auto module = GameModule::load(testModule, copies.path);
    if (!module)
    {
        FAIL(std::format("{}", module.error()));
    }
    // The inspector and the scene writer ask for the base of an instance, which the cache keeps: a
    // scene whose Counter pool was made by the module.
    const devex::core::Uuid instance = devex::core::Uuid::generate();
    {
        const std::shared_ptr<const Scene> base = devex::scene::prefabBase(prefab, instance);
        REQUIRE(base != nullptr);
        const devex::scene::ComponentType* const counter = devex::scene::componentRegistry().find("Counter");
        REQUIRE(counter != nullptr);
        // A prefab of one root gives it the identifier of the instance.
        CHECK(counter->find(*base, base->findEntity(instance)) != nullptr);
    }

    // Unloading the module drops the cached base before its code goes: clearing the cache now, as
    // closing a project does, no longer calls into a library that is gone.
    module->reset();
    devex::scene::setPrefabSourceLoader({});
    CHECK(devex::scene::componentRegistry().find("Counter") == nullptr);
}

TEST_CASE("Game modules register, run, and reload without losing their components", "[runtime][game]")
{
    const TemporaryDirectory copies;
    auto platform = devex::platform::Platform::create();
    REQUIRE(platform.has_value());
    auto window = platform->createWindow({.hidden = true});
    REQUIRE(window.has_value());
    devex::runtime::AssetManager assets(nullptr, nullptr);

    Scene scene;
    const Entity entity = scene.createEntity("Counted");
    {
        auto module = GameModule::load(testModule, copies.path);
        if (!module)
        {
            FAIL(std::format("{}", module.error()));
        }
        REQUIRE((*module)->registry().components().size() == 1);
        CHECK((*module)->registry().systems().size() == 3);
        const devex::scene::ComponentType* const counter = devex::scene::componentRegistry().find("Counter");
        REQUIRE(counter != nullptr);
        counter->emplace(scene, entity);

        SystemContext context{.scene = scene, .input = platform->input(), .window = *window, .assets = assets};
        (*module)->registry().run(SystemPhase::Start, context);
        for (int step = 0; step < 5; ++step)
        {
            (*module)->registry().run(SystemPhase::FixedUpdate, context);
        }
        CHECK(counterValue(scene, entity) == 5);
        CHECK_FALSE(context.quitRequested);
        CHECK(scene.has<devex::scene::Transform>(entity));

        // Copies keep the module's pools, which also need releasing.
        Scene copy = scene.clone();

        // Releasing keeps the module's registered components as text, drops the component only its
        // code knows, and has the engine recreate the Transform pool the module created.
        CHECK((*module)->release(scene) == 1);
        CHECK((*module)->release(copy) == 1);
        CHECK(scene.has<devex::scene::PreservedComponents>(entity));
        CHECK(scene.has<devex::scene::Transform>(entity));
        CHECK_FALSE((*module)->release(scene));
        module->reset();
        CHECK(devex::scene::componentRegistry().find("Counter") == nullptr);

        // The preserved counter is written with the scene.
        CHECK(devex::scene::saveScene(copy).find("[component type=\"Counter\"]\nvalue = 5\nstep = 1") != std::string::npos);
    }

    // A new build of the module brings the components back where they were.
    auto reloaded = GameModule::load(testModule, copies.path);
    if (!reloaded)
    {
        FAIL(std::format("{}", reloaded.error()));
    }
    CHECK(devex::scene::restorePreservedComponents(scene) == 1);
    CHECK(counterValue(scene, entity) == 5);
    SystemContext context{.scene = scene, .input = platform->input(), .window = *window, .assets = assets};
    for (int step = 0; step < 95; ++step)
    {
        (*reloaded)->registry().run(SystemPhase::FixedUpdate, context);
    }
    CHECK(counterValue(scene, entity) == 100);
    CHECK(context.quitRequested);
    (*reloaded)->release(scene);
}

TEST_CASE("Libraries that are not game modules are refused", "[runtime][game]")
{
    const TemporaryDirectory copies;
    CHECK_FALSE(GameModule::load(copies.path / "missing.dll", copies.path).has_value());
    const auto module = GameModule::load(DEVEX_TEST_PLAIN_LIBRARY, copies.path);
    REQUIRE_FALSE(module.has_value());
    CHECK(module.error().message.find("not a game module") != std::string::npos);
}

TEST_CASE("Incompatible game modules are refused and released before registration", "[runtime][game]")
{
    const TemporaryDirectory temporary;
    std::filesystem::create_directories(temporary.path);
    const std::filesystem::path source = temporary.path / testModule.filename();
    REQUIRE(std::filesystem::copy_file(DEVEX_TEST_INCOMPATIBLE_GAME_MODULE, source));
    std::filesystem::path copies;
    SECTION("A player loads the module in place")
    {
    }
    SECTION("The editor loads a disposable copy")
    {
        copies = temporary.path / "copies";
    }

    CHECK(devex::scene::componentRegistry().find("IncompatibleGameComponent") == nullptr);
    const auto module = GameModule::load(source, copies);
    REQUIRE_FALSE(module.has_value());
    CHECK(module.error().code == devex::core::ErrorCode::Unsupported);
    CHECK(devex::scene::componentRegistry().find("IncompatibleGameComponent") == nullptr);

    // On Windows a DLL still loaded by the failed attempt cannot be replaced or deleted.
    // Both the original and the editor's copy must be released for the automatic rebuild.
    std::error_code error;
    CHECK(std::filesystem::remove(source, error));
    CHECK_FALSE(error);
    if (!copies.empty())
    {
        std::size_t removed = 0;
        for (const auto& entry : std::filesystem::directory_iterator(copies))
        {
            CHECK(std::filesystem::remove(entry.path(), error));
            CHECK_FALSE(error);
            ++removed;
        }
        CHECK(removed == 1);
    }
}

TEST_CASE("C# views of C++ components read where the fields are from the running engine", "[runtime][managed]")
{
    using devex::reflection::TypeInfo;
    using devex::reflection::ValueKind;
    // The same component as two compilers lay it out: a std::string of 32 bytes with MSVC, of 24 with libc++.
    TypeInfo msvc{.name = "Gauge", .size = 40};
    msvc.fields.push_back({.name = "label", .kind = ValueKind::String, .offset = 0});
    msvc.fields.push_back({.name = "level", .kind = ValueKind::Float, .offset = 32});
    TypeInfo libcxx = msvc;
    libcxx.size = 32;
    libcxx.fields[1].offset = 24;
    CHECK(devex::runtime::componentLayoutHash(msvc) == devex::runtime::componentLayoutHash(libcxx));

    // Its fields, by their names and kinds, are what a view relies on.
    TypeInfo renamed = msvc;
    renamed.fields[1].name = "amount";
    CHECK(devex::runtime::componentLayoutHash(renamed) != devex::runtime::componentLayoutHash(msvc));

    const TypeInfo* const built[]{&msvc};
    const TypeInfo* const phone[]{&libcxx};
    const std::string views = devex::runtime::generateComponentViews(built, "Game", "a test");
    CHECK(views == devex::runtime::generateComponentViews(phone, "Game", "a test"));
    CHECK(views.contains("ViewSupport.ReadString(_component + _offsets[0])"));
    CHECK(views.contains("ref *(float*)(_component + _offsets[1])"));
    CHECK(views.contains("new(component, ViewSupport.OffsetsOf<Gauge>())"));
    CHECK_FALSE(views.contains("_component + 32"));
}
