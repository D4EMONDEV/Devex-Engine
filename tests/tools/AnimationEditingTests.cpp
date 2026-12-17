#include "tools/ToolsState.hpp"

#include <devex/asset/import/AnimationLibraryFile.hpp>
#include <devex/asset/import/AssetDatabase.hpp>
#include <devex/core/File.hpp>
#include <devex/core/JobSystem.hpp>
#include <devex/core/Uuid.hpp>
#include <devex/platform/Platform.hpp>
#include <devex/platform/Window.hpp>
#include <devex/render/Renderer.hpp>
#include <devex/scene/AnimationComponents.hpp>
#include <devex/scene/BlendShapes.hpp>
#include <devex/scene/ComponentRegistry.hpp>
#include <devex/scene/Components.hpp>
#include <devex/scene/FieldValue.hpp>
#include <devex/scene/InstanceShaderParameters.hpp>
#include <devex/scene/SceneSerializer.hpp>
#include <devex/tools/SceneCommands.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

using namespace devex;
using namespace devex::tools::detail;
using Catch::Approx;
using asset::AnimationKey;
using asset::AnimationTrack;
using asset::AnimationTrackKind;
using asset::AnimationValueKind;
using asset::LibraryAnimation;
namespace fs = std::filesystem;

namespace {

constexpr std::string_view library = R"([animations format=1]

[animation name="open" length=2 step=0.1]

[track target="Door" field="Transform.position"]
keys = list(key(0, vec3(0, 0, 0)), key(2, vec3(4, 0, 0)))

[animation name="close"]
)";

struct Directory
{
    fs::path path = fs::temp_directory_path() / ("devex-animations-" + core::Uuid::generate().toString());
    ~Directory()
    {
        std::error_code error;
        fs::remove_all(path, error);
    }
};

// The editor over a project with a door and its animations, the Animation panel open on them.
struct Session
{
    Session()
        : project(asset::createProject(directory.path, "Animations"))
    {
        REQUIRE(project);
        file = directory.path / "assets" / "door.dvxanims";
        REQUIRE(core::writeTextFile(file, library));
        auto created = platform::Platform::create();
        REQUIRE(created);
        platform.emplace(std::move(*created));
        auto opened = platform->createWindow({.width = 800, .height = 600, .vulkan = true, .hidden = true});
        REQUIRE(opened);
        window.emplace(std::move(*opened));
        auto made = render::Renderer::create(*platform, *window, {.validation = false});
        REQUIRE(made);
        renderer.emplace(std::move(*made));
        database = asset::AssetDatabase::open(*project, jobs);
        REQUIRE(database);
        for (int attempt = 0; attempt < 500 && ((*database)->pendingImports() > 0 || attempt < 2); ++attempt)
        {
            static_cast<void>((*database)->update());
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        const std::optional<asset::AssetId> id = (*database)->findByPath("res://assets/door.dvxanims");
        REQUIRE(id);

        state = std::make_unique<ToolsState>(*platform, *window, *renderer, tools::ToolsMode::Editor);
        state->database = database->get();
        state->showAnimation = true;
        scene.add<scene::Transform>(root);
        scene.add<scene::AnimationPlayer>(root).library = *id;
        scene.add<scene::Transform>(door).position = {10.0f, 1.0f, 0.0f};
        REQUIRE(scene.setParent(door, root));
        state->selection.set(scene.uuid(root));
        frame();
        frame();
    }

    // What a frame of the editor does around its panels.
    void frame(float delta = 0.0f)
    {
        state->animationEditor.panelShown = true;
        updateAnimationEditor(*state, scene, delta);
    }

    void seek(float time)
    {
        state->animationEditor.previewing = true;
        state->animationEditor.time = time;
        frame();
    }

    [[nodiscard]] AnimationEditor& editor()
    {
        return state->animationEditor;
    }

    [[nodiscard]] math::Vec3& position()
    {
        return scene.get<scene::Transform>(door).position;
    }

    // Drags an entity as the gizmo does: the scene changes first, then the command is recorded.
    void drag(scene::Entity entity, math::Vec3 to)
    {
        math::Vec3& at = scene.get<scene::Transform>(entity).position;
        const serialization::TextValue before = scene::writeFieldValue(reflection::ValueKind::Vec3, &at);
        at = to;
        recordEdit(*state, scene, tools::makeSetFieldCommand(scene.uuid(entity), "Transform", "position", before, scene::writeFieldValue(reflection::ValueKind::Vec3, &to)));
    }

    [[nodiscard]] asset::AnimationLibraryData written() const
    {
        const core::Result<std::string> text = core::readTextFile(file);
        REQUIRE(text);
        const auto data = asset::parseAnimationLibraryFile(*text);
        REQUIRE(data);
        return *data;
    }

    Directory directory;
    core::Result<asset::Project> project;
    fs::path file;
    std::optional<platform::Platform> platform;
    std::optional<platform::Window> window;
    std::optional<render::Renderer> renderer;
    core::JobSystem jobs{1};
    core::Result<std::unique_ptr<asset::AssetDatabase>> database = core::makeError(core::ErrorCode::NotFound, "not open");
    std::unique_ptr<ToolsState> state;
    scene::Scene scene;
    scene::Entity root = scene.createEntity("Root");
    scene::Entity door = scene.createEntity("Door");
};

} // namespace

TEST_CASE("The pose of the Animation panel shows over the scene without belonging to it", "[tools][animation][gpu]")
{
    Session session;
    scene::Scene& scene = session.scene;
    REQUIRE(session.editor().error.empty());
    CHECK(session.editor().animation == "open");
    CHECK(canKey(*session.state));
    CHECK(session.position().x == 10.0f);

    session.seek(1.0f);
    CHECK(session.position().x == Approx(2.0f));
    hideAnimationPose(*session.state, scene);
    CHECK(session.position() == math::Vec3{10.0f, 1.0f, 0.0f});
    // The pose comes back with the next frame, with what a drag under way left in it.
    session.frame();
    session.position().x = 3.0f;
    session.frame();
    CHECK(session.position().x == 3.0f);
    {
        const PosePause pause(*session.state, scene);
        CHECK(session.position().x == 10.0f);
        CHECK(scene::saveScene(scene).contains("vec3(10, 1, 0)"));
    }
    CHECK(session.position().x == 3.0f);

    // Playing moves it, around its loop when it has one.
    session.editor().playing = true;
    session.frame(0.5f);
    CHECK(session.position().x == Approx(3.0f));
    session.frame(5.0f);
    CHECK(session.position().x == Approx(4.0f));
    CHECK_FALSE(session.editor().playing);

    // What is deleted under a pose comes back as the scene had it.
    const core::Uuid uuid = scene.uuid(session.door);
    REQUIRE(executeEdit(*session.state, scene, tools::makeDestroyEntityCommand(uuid)));
    session.frame();
    REQUIRE(undoEdit(*session.state, scene));
    session.door = scene.findEntity(uuid);
    stopAnimationPreview(*session.state, scene);
    CHECK(session.position() == math::Vec3{10.0f, 1.0f, 0.0f});

    // A hidden panel poses nothing.
    session.seek(1.0f);
    updateAnimationEditor(*session.state, scene, 0.0f);
    updateAnimationEditor(*session.state, scene, 0.0f);
    CHECK(session.position().x == 10.0f);
    CHECK_FALSE(session.editor().previewing);
}

TEST_CASE("What moves under the playhead becomes a key of its track", "[tools][animation][gpu]")
{
    Session session;
    scene::Scene& scene = session.scene;
    // Without a pose, the scene changes as ever.
    session.drag(session.door, {20.0f, 0.0f, 0.0f});
    CHECK(session.state->history.undoCount() == 1);
    CHECK(session.written().animations.front().tracks.front().keys.size() == 2);

    session.seek(1.0f);
    session.drag(session.door, {7.0f, 5.0f, 0.0f});
    const auto keys = [&] { return session.written().animations.front().tracks.front().keys; };
    REQUIRE(keys().size() == 3);
    CHECK(keys()[1].time == 1.0f);
    CHECK(keys()[1].value == math::Vec4{7.0f, 5.0f, 0.0f, 0.0f});
    CHECK(session.state->history.undoCount() == 2);
    CHECK(keyMarkOf(*session.state, scene.uuid(session.door), "Transform.position") == KeyMark::Keyed);
    session.frame();
    CHECK(session.position().x == 7.0f);
    // Again at the same time: the same key.
    session.drag(session.door, {8.0f, 5.0f, 0.0f});
    CHECK(keys().size() == 3);

    REQUIRE(undoEdit(*session.state, scene));
    REQUIRE(undoEdit(*session.state, scene));
    session.frame();
    CHECK(keys().size() == 2);
    CHECK(session.position().x == Approx(2.0f));
    CHECK(keyMarkOf(*session.state, scene.uuid(session.door), "Transform.position") == KeyMark::Tracked);
    REQUIRE(redoEdit(*session.state, scene));
    CHECK(keys().size() == 3);

    // The scene kept its own value, and goes back through its own history.
    stopAnimationPreview(*session.state, scene);
    CHECK(session.position().x == 20.0f);
    REQUIRE(undoEdit(*session.state, scene));
    REQUIRE(undoEdit(*session.state, scene));
    CHECK(session.position().x == 10.0f);
}

TEST_CASE("Recording gives a track to what changes", "[tools][animation][gpu]")
{
    Session session;
    scene::Scene& scene = session.scene;
    session.seek(1.0f);
    // Without recording, what has no track belongs to the scene.
    session.drag(session.root, {1.0f, 0.0f, 0.0f});
    CHECK(session.written().animations.front().tracks.size() == 1);
    session.editor().record = true;
    session.drag(session.root, {5.0f, 0.0f, 0.0f});
    const auto shown = [&] { return session.written().animations.front(); };
    REQUIRE(shown().tracks.size() == 2);
    const AnimationTrack track = shown().tracks[1];
    CHECK(track.target.empty());
    CHECK(track.field == "Transform.position");
    // The value it had is kept at the start, so that it moves.
    REQUIRE(track.keys.size() == 2);
    CHECK(track.keys[0].time == 0.0f);
    CHECK(track.keys[0].value.x == 1.0f);
    CHECK(track.keys[1].value.x == 5.0f);
    session.frame();
    CHECK(scene.get<scene::Transform>(session.root).position.x == 5.0f);
    hideAnimationPose(*session.state, scene);
    CHECK(scene.get<scene::Transform>(session.root).position.x == 1.0f);
    session.frame();

    // The uniforms a renderer gives its shader, whose two lists change together.
    scene.add<scene::MeshRenderer>(session.door);
    const scene::ComponentType& type = *scene::componentRegistry().find("MeshRenderer");
    auto& renderer = scene.get<scene::MeshRenderer>(session.door);
    std::vector<std::unique_ptr<tools::Command>> commands;
    const serialization::TextValue names = scene::writeFieldValue(*type.type->findField("instance_shader_parameters"), &renderer.instanceShaderParameters);
    const serialization::TextValue values = scene::writeFieldValue(*type.type->findField("instance_shader_values"), &renderer.instanceShaderValues);
    REQUIRE(scene::setInstanceShaderParameter(scene, session.door, "glow", math::Vec4{2.0f}));
    commands.push_back(tools::makeSetFieldCommand(scene.uuid(session.door), "MeshRenderer", "instance_shader_parameters", names,
                                                  scene::writeFieldValue(*type.type->findField("instance_shader_parameters"), &renderer.instanceShaderParameters)));
    commands.push_back(tools::makeSetFieldCommand(scene.uuid(session.door), "MeshRenderer", "instance_shader_values", values,
                                                  scene::writeFieldValue(*type.type->findField("instance_shader_values"), &renderer.instanceShaderValues)));
    recordEdit(*session.state, scene, tools::makeCompositeCommand(std::move(commands), "Edit Instance Shader Parameters"));
    REQUIRE(shown().tracks.size() == 3);
    CHECK(shown().tracks[2].field == "MeshRenderer.instance_shader_parameters/glow");
    session.frame();
    // Its blend shapes, whose two lists change the same way.
    const auto given = [&](const char* field) {
        const reflection::FieldInfo& info = *type.type->findField(field);
        return scene::writeFieldValue(info, info.address(type.find(scene, session.door)));
    };
    const serialization::TextValue shapeNames = given("blend_shape_names");
    const serialization::TextValue shapeWeights = given("blend_shape_weights");
    REQUIRE(scene::setBlendShape(scene, session.door, "smile", 0.8f));
    commands.clear();
    commands.push_back(tools::makeSetFieldCommand(scene.uuid(session.door), "MeshRenderer", "blend_shape_names", shapeNames, given("blend_shape_names")));
    commands.push_back(tools::makeSetFieldCommand(scene.uuid(session.door), "MeshRenderer", "blend_shape_weights", shapeWeights, given("blend_shape_weights")));
    recordEdit(*session.state, scene, tools::makeCompositeCommand(std::move(commands), "Edit Blend Shapes"));
    REQUIRE(shown().tracks.size() == 4);
    CHECK(shown().tracks[3].field == "MeshRenderer.blend_shapes/smile");
    CHECK(shown().tracks[3].components == 1);
    CHECK(shown().tracks[3].keys.back().value.x == 0.8f);
    stopAnimationPreview(*session.state, scene);
    CHECK(scene.get<scene::MeshRenderer>(session.door).instanceShaderParameters.empty());
    CHECK(scene.get<scene::MeshRenderer>(session.door).blendShapeNames.empty());
}

TEST_CASE("The inspector puts and removes keys at the playhead", "[tools][animation][gpu]")
{
    Session session;
    scene::Scene& scene = session.scene;
    session.editor().time = 0.5f;
    REQUIRE(toggleFieldKey(*session.state, scene, session.door, "Transform.scale"));
    CHECK(session.editor().previewing);
    const auto shown = [&] { return session.written().animations.front(); };
    REQUIRE(shown().tracks.size() == 2);
    CHECK(shown().tracks[1].target == "Door");
    REQUIRE(shown().tracks[1].keys.size() == 1);
    CHECK(shown().tracks[1].keys[0].time == 0.5f);
    session.frame();
    CHECK(keyMarkOf(*session.state, scene.uuid(session.door), "Transform.scale") == KeyMark::Keyed);
    // Asked again with the same value, the key goes.
    REQUIRE(toggleFieldKey(*session.state, scene, session.door, "Transform.scale"));
    CHECK(shown().tracks[1].keys.empty());
    CHECK_FALSE(toggleFieldKey(*session.state, scene, session.door, "Sprite.color"));
}

TEST_CASE("Tracks follow the entities that are renamed and moved", "[tools][animation][gpu]")
{
    Session session;
    scene::Scene& scene = session.scene;
    const core::Uuid door = scene.uuid(session.door);
    REQUIRE(executeEdit(*session.state, scene, tools::makeRenameCommand(door, "Door", "Gate")));
    CHECK(session.written().animations.front().tracks.front().target == "Gate");
    CHECK(session.state->history.undoCount() == 1);
    const scene::Entity frame = scene.createEntity("Frame");
    REQUIRE(scene.setParent(frame, session.root));
    REQUIRE(executeEdit(*session.state, scene, tools::makeReparentCommand(door, scene.uuid(frame))));
    CHECK(session.written().animations.front().tracks.front().target == "Frame/Gate");
    REQUIRE(undoEdit(*session.state, scene));
    REQUIRE(undoEdit(*session.state, scene));
    CHECK(session.written().animations.front().tracks.front().target == "Door");
    CHECK(scene.name(session.door) == "Door");
}

TEST_CASE("Animations are added, named, copied and removed in the history of the scene", "[tools][animation][gpu]")
{
    Session session;
    ToolsState& state = *session.state;
    addAnimation(state, "open");
    CHECK(session.editor().animation == "open 2");
    CHECK(session.written().animations.size() == 3);
    REQUIRE(renameAnimation(state, "ajar"));
    CHECK(session.editor().animation == "ajar");
    CHECK_FALSE(renameAnimation(state, "close"));
    const LibraryAnimation copied = *session.editor().data.find("open");
    addAnimation(state, "wide", &copied);
    CHECK(session.written().find("wide")->tracks.size() == 1);
    removeAnimation(state);
    CHECK(session.written().find("wide") == nullptr);
    changeAnimation(state, "Change Length", [](LibraryAnimation& animation) { animation.length = 3.0f; });
    // A change that is none leaves no step.
    const std::size_t steps = state.history.undoCount();
    changeAnimation(state, "Change Length", [](LibraryAnimation&) {});
    CHECK(state.history.undoCount() == steps);
    while (state.history.undoCount() > 0)
    {
        REQUIRE(undoEdit(state, session.scene));
    }
    CHECK(asset::writeAnimationLibraryFile(session.written()) == asset::writeAnimationLibraryFile(*asset::parseAnimationLibraryFile(library)));
}

TEST_CASE("Keys move together, stop at the start, and are copied to their tracks", "[tools][animation]")
{
    const auto key = [](float time, float value) { return AnimationKey{.time = time, .value = math::Vec4{value, 0.0f, 0.0f, 0.0f}}; };
    LibraryAnimation animation{.name = "a", .length = 2.0f, .step = 0.1f};
    animation.tracks = {{.target = "A", .field = "Transform.position", .keys = {key(0.2f, 1.0f), key(0.5f, 2.0f), key(1.0f, 3.0f)}},
                        {.kind = AnimationTrackKind::Event, .keys = {{.time = 0.5f, .text = "step"}}}};

    std::vector<KeyRef> chosen{{0, 0}, {1, 0}};
    chosen = moveKeys(animation, chosen, 0.3f);
    // The key it lands on gives way.
    REQUIRE(animation.tracks[0].keys.size() == 2);
    CHECK(animation.tracks[0].keys[0].value.x == 1.0f);
    CHECK(animation.tracks[1].keys[0].time == 0.8f);
    CHECK(chosen == std::vector<KeyRef>{{0, 0}, {1, 0}});
    // Past one another, they stay in order.
    chosen = moveKeys(animation, std::vector<KeyRef>{{0, 0}}, 1.0f);
    CHECK(chosen == std::vector<KeyRef>{{0, 1}});
    CHECK(animation.tracks[0].keys[1].time == 1.5f);
    chosen = moveKeys(animation, std::vector<KeyRef>{{0, 0}, {0, 1}}, -9.0f);
    CHECK(animation.tracks[0].keys[0].time == 0.0f);
    CHECK(animation.tracks[0].keys[1].time == 0.5f);

    const std::vector<CopiedKey> copied = copyKeys(animation, std::vector<KeyRef>{{0, 1}, {1, 0}});
    animation.tracks.pop_back();
    chosen = pasteKeys(animation, copied, 1.0f);
    REQUIRE(animation.tracks.size() == 2);
    CHECK(animation.tracks[1].kind == AnimationTrackKind::Event);
    CHECK(animation.tracks[0].keys.back().time == 1.0f);
    CHECK(animation.tracks[1].keys.front().time == 1.3f);
    CHECK(chosen.size() == 2);

    removeKeys(animation, chosen);
    CHECK(animation.tracks[0].keys.size() == 2);
    CHECK(animation.tracks[1].keys.empty());
    CHECK(snapTime(animation, 0.26f) == 0.3f);
    CHECK(snapTime(animation, -1.0f) == 0.0f);
}
