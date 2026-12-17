#pragma once

#include <devex/core/Export.hpp>

#include <devex/asset/Addon.hpp>
#include <devex/asset/AssetId.hpp>
#include <devex/asset/AssetSource.hpp>
#include <devex/core/Error.hpp>
#include <devex/core/Time.hpp>
#include <devex/navigation/NavigationWorld.hpp>
#include <devex/physics/PhysicsWorld.hpp>
#include <devex/physics2d/Physics2DWorld.hpp>
#include <devex/platform/Input.hpp>
#include <devex/platform/Window.hpp>
#include <devex/runtime/DisplayStretch.hpp>
#include <devex/runtime/Game.hpp>
#include <devex/scene/Scene.hpp>
#include <devex/ui/UiWorld.hpp>

#include <cstddef>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace devex::runtime::detail {

// The game code written in C#, running on .NET hosted inside the engine.
//
// The engine starts one runtime for the process (Devex.Managed.dll next to the executable), then
// loads the assembly a project builds from its C# files. The components the assembly defines become
// component types described at runtime: the engine owns their memory, so scenes, the inspector,
// prefabs and undo treat them like the components written in C++. During each phase, the runtime
// copies the values into the C# objects, runs the game's code, and copies them back.
class DEVEX_API ManagedGame
{
public:
    // What C# code reaches during one phase, and what it asks the engine to do afterwards.
    struct DEVEX_API Frame
    {
        scene::Scene* scene = nullptr;
        core::Duration delta{0.0};
        const platform::Input* input = nullptr;
        platform::Window* window = nullptr;
        // Null without physics.
        physics::PhysicsWorld* physics = nullptr;
        physics2d::Physics2DWorld* physics2d = nullptr;
        navigation::NavigationWorld* navigation = nullptr;
        // Null without audio.
        audio::AudioWorld* audio = nullptr;
        net::Multiplayer* multiplayer = nullptr;
        animation::AnimationWorld* animation = nullptr;
        animation::TweenWorld* tweens = nullptr;
        particles::ParticleWorld* particles = nullptr;
        // Null without an interface.
        ui::UiWorld* ui = nullptr;
        // The input actions of the project; null outside a game.
        InputActions* actions = nullptr;
        // The saves and the settings of the player; null outside a game.
        SaveGames* saves = nullptr;
        PlayerSettings* settings = nullptr;
        // The translations and the language of the game; null outside a game.
        asset::Localization* localization = nullptr;
        // Where assets are found by path; null without a project or package.
        const asset::AssetSource* assets = nullptr;
        // What preloads assets and tells whether they are ready; null in tests.
        AssetManager* assetManager = nullptr;
        // How the game fits its window: the pointer, the fingers and the size of the window are given in its units when
        // it stretches. Null in the editor and in tests.
        const DisplayStretch* display = nullptr;
        // The shape of the image the game is shown in.
        GameView2D view;
        // The scene loading in the background, and how far; -1 when none is.
        asset::AssetId loadingScene;
        float loadingProgress = -1.0f;
        // A level change in the same world preserves autoload C# objects and their Start state.
        bool keepInstances = false;
        // Set by the game.
        // How fast the game runs, which its code changes.
        float* timeScale = nullptr;
        float framesPerSecond = 0.0f;
        // What the game starts with, while the player has not chosen.
        bool configuredVsync = true;
        std::uint32_t configuredMaxFrameRate = 0;
        bool quitRequested = false;
        asset::AssetId sceneToLoad;
        asset::AssetId sceneToLoadInBackground;
    };

    // Starts .NET and the runtime assembly. Fails when .NET or the assembly is missing, and the
    // engine then runs without C#.
    [[nodiscard]] static core::Result<std::unique_ptr<ManagedGame>> create(const std::filesystem::path& managedDirectory);

    ~ManagedGame();

    ManagedGame(const ManagedGame&) = delete;
    ManagedGame& operator=(const ManagedGame&) = delete;

    // Loads the assembly of a game and registers its component types. The previous assembly, if
    // any, is unloaded first.
    [[nodiscard]] core::Result<void> loadAssembly(const std::filesystem::path& assembly);
    // Unregisters the component types and unloads the assembly. The runtime keeps the state of the
    // C# objects of the components, which the next assembly gets back.
    void unloadAssembly();
    [[nodiscard]] bool hasAssembly() const noexcept;

    // The names of the component types the assembly defines.
    [[nodiscard]] std::span<const std::string> componentTypes() const noexcept;

    // Runs the C# components and systems of the frame's scene for a phase.
    void runPhase(Frame& frame, SystemPhase phase);
    [[nodiscard]] std::span<const asset::AddonCommand> editorCommands() const noexcept;
    [[nodiscard]] core::Result<void> runEditorCommand(Frame& frame, std::string_view id,
                                                      std::span<const scene::Entity> selection);

    // Keeps the components of the assembly in the scene as text and destroys their pools, before
    // the assembly is unloaded. Returns the number of components preserved.
    std::size_t release(scene::Scene& scene) const;

    // Whether a .NET debugger is attached to the process.
    [[nodiscard]] bool isDebuggerAttached() const;

private:
    class Impl;

    explicit ManagedGame(std::unique_ptr<Impl> impl) noexcept;

    std::unique_ptr<Impl> m_impl;
};

} // namespace devex::runtime::detail
