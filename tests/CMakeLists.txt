find_package(Catch2 3 CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
include(Catch)

# In a browser, the tests of what a game does, run by Node: not those of the editor, nor of processes, game modules, C#
# and sockets, which the web does not have yet. Node reads and writes the files of the machine for them (NODERAWFS).
if(EMSCRIPTEN)
    set(DEVEX_WEB_SKIPPED_MODULES file_readers tools net platform audio)
    set(DEVEX_WEB_SKIPPED_SOURCES
        runtime/EditorPlayTests.cpp
        runtime/GameCodeBuilderTests.cpp
        runtime/GameModuleTests.cpp
        runtime/ManagedCodeBuilderTests.cpp
        runtime/ManagedGameTests.cpp
        runtime/NetworkReplicationTests.cpp
        runtime/RemoteCallTests.cpp
        runtime/SystemReportTests.cpp
    )
endif()

# devex_add_tests(<module> SOURCES <files...> LIBRARIES <targets...> [ENVIRONMENT <VAR=value...>])
# Builds devex_<module>_tests and registers each Catch2 test case with CTest.
function(devex_add_tests module)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "SOURCES;LIBRARIES;ENVIRONMENT")
    set(target devex_${module}_tests)
    if(EMSCRIPTEN)
        if(module IN_LIST DEVEX_WEB_SKIPPED_MODULES)
            return()
        endif()
        list(REMOVE_ITEM ARG_SOURCES ${DEVEX_WEB_SKIPPED_SOURCES})
    endif()

    add_executable(${target} ${ARG_SOURCES})
    if(EMSCRIPTEN)
        target_link_options(${target} PRIVATE -sNODERAWFS=1 -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=8MB -sEXIT_RUNTIME=1)
    endif()
    target_link_libraries(${target} PRIVATE ${ARG_LIBRARIES} Catch2::Catch2WithMain)
    set_target_properties(${target} PROPERTIES FOLDER "Tests")
    devex_set_warnings(${target})

    set(discovery_properties)
    if(ARG_ENVIRONMENT)
        set(discovery_properties PROPERTIES ENVIRONMENT "${ARG_ENVIRONMENT}")
    endif()
    # The tags of a test become its labels: the continuous integration skips those marked [gpu],
    # since its machines have none (ctest -LE gpu).
    catch_discover_tests(${target}
        TEST_PREFIX "devex.${module}."
        DISCOVERY_MODE PRE_TEST
        ADD_TAGS_AS_LABELS
        ${discovery_properties}
    )
endfunction()

# The examples of the documentation are game modules, which a browser does not load.
if(NOT EMSCRIPTEN)
    add_subdirectory(documentation)
endif()

devex_add_tests(file_readers
    SOURCES fuzz/ReaderTests.cpp
    LIBRARIES Devex::Engine
)

devex_add_tests(core
    SOURCES
        core/AssertTests.cpp
        core/Base64Tests.cpp
        core/BuildInfoTests.cpp
        core/ErrorTests.cpp
        core/FileTests.cpp
        core/HashTests.cpp
        core/JobSystemTests.cpp
        core/LogFileTests.cpp
        core/LogTests.cpp
        core/MappedFileTests.cpp
        core/ProfilerTests.cpp
        core/SlotMapTests.cpp
        core/StringTests.cpp
        core/UuidTests.cpp
    LIBRARIES
        Devex::Engine
)
target_compile_definitions(devex_core_tests PRIVATE DEVEX_TEST_EXPECTED_VERSION="${PROJECT_VERSION}")

devex_add_tests(math
    SOURCES
        math/EasingTests.cpp
        math/ProjectionTests.cpp
        math/TransformTests.cpp
    LIBRARIES
        Devex::Engine
)

devex_add_tests(reflection
    SOURCES
        reflection/ReflectionTests.cpp
    LIBRARIES
        Devex::Engine
)

devex_add_tests(serialization
    SOURCES
        serialization/BinaryTests.cpp
        serialization/TextTests.cpp
    LIBRARIES
        Devex::Engine
)

devex_add_tests(scene
    SOURCES
        scene/AssetReferencesTests.cpp
        scene/DynamicComponentTests.cpp
        scene/EntityCopyTests.cpp
        scene/EntityRefAndListTests.cpp
        scene/InstanceShaderParameterTests.cpp
        scene/PrefabTests.cpp
        scene/SceneSerializerTests.cpp
        scene/SceneTests.cpp
        scene/TilemapTests.cpp
        scene/TileTerrainTests.cpp
    LIBRARIES
        Devex::Engine
)

devex_add_tests(animation
    SOURCES
        animation/AnimationTests.cpp
        animation/AnimationBenchmark.cpp
        animation/AnimationPlayerTests.cpp
        animation/InverseKinematicsTests.cpp
        animation/SpriteAnimationTests.cpp
        animation/StateMachineTests.cpp
        animation/TweenTests.cpp
    LIBRARIES
        Devex::Engine
)
target_compile_definitions(devex_animation_tests
    PRIVATE DEVEX_TEST_DATA_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/data"
)

devex_add_tests(particles
    SOURCES
        particles/ParticleTests.cpp
    LIBRARIES
        Devex::Engine
)

devex_add_tests(ui
    SOURCES
        ui/ColorTests.cpp
        ui/ControlsTests.cpp
        ui/GlyphAtlasTests.cpp
        ui/LayoutTests.cpp
        ui/TextAreaTests.cpp
        ui/TextLayoutTests.cpp
        ui/UiWorldTests.cpp
    LIBRARIES
        Devex::Engine
)
target_compile_definitions(devex_ui_tests
    PRIVATE DEVEX_TEST_DATA_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/data"
)

devex_add_tests(asset
    SOURCES
        asset/AnimatorTests.cpp
        asset/ReflectionProbeTests.cpp
        asset/TerrainMapsTests.cpp
        asset/ArtifactTests.cpp
        asset/AssetDatabaseTests.cpp
        asset/AddonTests.cpp
        asset/CurveTests.cpp
        asset/FbxImporterTests.cpp
        asset/FormatCompatibilityTests.cpp
        asset/FontImporterTests.cpp
        asset/GltfImporterTests.cpp
        asset/MeshDataTests.cpp
        asset/MetaFileTests.cpp
        asset/PackageTests.cpp
        asset/AudioBusTests.cpp
        asset/BlendShapeTests.cpp
        asset/ProjectSettingsTests.cpp
        asset/ShaderGraphTests.cpp
        asset/AnimationEventTests.cpp
        asset/AnimationLibraryTests.cpp
        asset/ShaderTests.cpp
        asset/SurfaceDetailsTests.cpp
        asset/AsepriteTests.cpp
        asset/AsepriteWriter.hpp
        asset/SpriteTests.cpp
        asset/TilesetTests.cpp
        asset/TextureProcessingTests.cpp
        asset/TranslationTests.cpp
    LIBRARIES
        Devex::Engine
)
target_compile_definitions(devex_asset_tests
    PRIVATE DEVEX_TEST_DATA_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/data"
            DEVEX_SANDBOX_DIRECTORY="${PROJECT_SOURCE_DIR}/samples/sandbox"
)

devex_add_tests(audio
    SOURCES
        audio/AudioTests.cpp
    LIBRARIES
        Devex::Engine
)
if(TARGET devex_audio_tests)
    target_compile_definitions(devex_audio_tests
        PRIVATE DEVEX_TEST_DATA_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/data"
    )
endif()

if(NOT EMSCRIPTEN)
# Crashes on purpose, for the platform tests to read the report and the minidump it leaves.
add_executable(devex_crash_probe platform/CrashProbe.cpp)
target_link_libraries(devex_crash_probe PRIVATE Devex::Engine)
set_target_properties(devex_crash_probe PROPERTIES FOLDER "Tests")
devex_set_warnings(devex_crash_probe)

devex_add_tests(platform
    SOURCES
        platform/CrashHandlerTests.cpp
        platform/DesktopEntryTests.cpp
        platform/EventWaitTests.cpp
        platform/InputTests.cpp
        platform/ProcessTests.cpp
    LIBRARIES
        Devex::Engine
)
add_dependencies(devex_platform_tests devex_crash_probe)
target_compile_definitions(devex_platform_tests
    PRIVATE DEVEX_TEST_CRASH_PROBE="$<TARGET_FILE:devex_crash_probe>"
)
endif()

devex_add_tests(net
    SOURCES
        net/MultiplayerTests.cpp
    LIBRARIES
        Devex::Engine
)

devex_add_tests(navigation
    SOURCES
        navigation/NavigationTests.cpp
        navigation/TerrainNavigationTests.cpp
    LIBRARIES
        Devex::Engine
)

devex_add_tests(physics
    SOURCES
        physics/Physics2DWorldTests.cpp
        physics/PhysicsSceneTests.cpp
        physics/PhysicsWorldTests.cpp
    LIBRARIES
        Devex::Engine
)

target_include_directories(devex_physics_tests PRIVATE "${PROJECT_SOURCE_DIR}/engine/src")

# Tests tagged [gpu] open a hidden window and need a Vulkan 1.4 GPU.
# The loading of assets in the background ends on the GPU: its tests are here.
devex_add_tests(render
    SOURCES
        render/AssetLoadingTests.cpp
        render/AtmosphereTests.cpp
        render/BlendShapeTests.cpp
        render/CubeMapTests.cpp
        render/CullingTests.cpp
        render/SkinBoundsTests.cpp
        render/Light2DTests.cpp
        render/Shapes2DTests.cpp
        render/LightingTests.cpp
        render/PhotometryTests.cpp
        render/PostProcessTests.cpp
        render/FramePreparationTests.cpp
        render/ShadowAtlasTests.cpp
        render/ShadowTests.cpp
        render/GlobalIlluminationTests.cpp
        render/LightScenes.hpp
        render/GpuCullingTests.cpp
        render/GpuSkinningTests.cpp
        render/MeshLodTests.cpp
        render/OverlayTests.cpp
        render/RendererBenchmark.cpp
        render/RendererTests.cpp
        render/SphericalHarmonicsTests.cpp
        render/SurfaceDetailsTests.cpp
        render/SelectionTests.cpp
        render/ShaderRenderTests.cpp
        render/TemporalAlignmentTests.cpp
    LIBRARIES
        Devex::Engine
)
# Selection logic is internal to the module but free of Vulkan types.
target_include_directories(devex_render_tests PRIVATE "${PROJECT_SOURCE_DIR}/engine/src")
# The WebGPU renderer, compared with Vulkan, where the build has it.
if(DEVEX_WEBGPU AND TARGET devex_render_tests)
    target_sources(devex_render_tests PRIVATE render/WebGpuTests.cpp)
endif()
# The OpenGL renderer, compared with Vulkan, where the build has it.
if(DEVEX_OPENGL AND NOT ANDROID AND NOT EMSCRIPTEN AND TARGET devex_render_tests)
    target_sources(devex_render_tests PRIVATE render/OpenGlTests.cpp)
endif()

# Command and log tests run anywhere; the overlay test is tagged [gpu].
devex_add_tests(tools
    SOURCES
        tools/CodeEditingTests.cpp
        tools/CreationCatalogTests.cpp
        tools/EditorDockTests.cpp
        tools/EditorLanguageTests.cpp
        tools/EditorMathTests.cpp
        tools/FileSearchTests.cpp
        tools/ReleaseCheckTests.cpp
        tools/IconsTests.cpp
        tools/GraphEditorTests.cpp
        tools/LanguageServerTests.cpp
        tools/LogBufferTests.cpp
        tools/ProjectListTests.cpp
        tools/SceneCommandsTests.cpp
        tools/SceneTabsTests.cpp
        tools/SelectionTests.cpp
        tools/TextDocumentTests.cpp
        tools/PointsEditorTests.cpp
        tools/TerrainPainterTests.cpp
        tools/TextEditorTests.cpp
        tools/ThemeTests.cpp
        tools/InspectorTests.cpp
        tools/SettingsUiTests.cpp
        tools/TileCollisionEditorTests.cpp
        tools/TileAtlasPaletteTests.cpp
        tools/TilePainterTests.cpp
        tools/ViewportSettingsTests.cpp
        tools/ScriptSettingsTests.cpp
        tools/ShortcutsTests.cpp
        tools/ToolsOverlayTests.cpp
        tools/AnimationEditingTests.cpp
        tools/SpriteSheetTests.cpp
        tools/AutosaveTests.cpp
        tools/ExportWindowTests.cpp
        tools/EditorBenchmark.cpp
        tools/TwoDScreenTests.cpp
        tools/WebServerTests.cpp
    LIBRARIES
        Devex::Engine
)
if(WIN32 AND TARGET devex_tools_tests)
    # The server of Run in Browser is reached through sockets.
    target_link_libraries(devex_tools_tests PRIVATE ws2_32)
endif()
if(NOT EMSCRIPTEN)
# The editor's internals are tested directly.
target_include_directories(devex_tools_tests PRIVATE
    "${PROJECT_SOURCE_DIR}/engine/src"
)
target_compile_definitions(devex_tools_tests PRIVATE
    DEVEX_TEST_LSP_PROBE="$<TARGET_FILE:devex_lsp_probe>"
    DEVEX_TEST_RESOURCES_DIRECTORY="${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/resources"
    DEVEX_TEST_DATA_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/data"
)

# A deliberately fragmented stdio server for the editor's LSP integration tests.
add_executable(devex_lsp_probe tools/LspProbe.cpp)
target_link_libraries(devex_lsp_probe PRIVATE nlohmann_json::nlohmann_json)
devex_set_warnings(devex_lsp_probe)
add_dependencies(devex_tools_tests devex_lsp_probe)


# A game module loaded by the runtime tests.
add_library(devex_test_game_module SHARED runtime/TestGameModule.cpp)
target_link_libraries(devex_test_game_module PRIVATE Devex::Engine)
set_target_properties(devex_test_game_module PROPERTIES FOLDER "Tests")
devex_set_warnings(devex_test_game_module)

# An old game ABI must be rejected before registering any of its components.
add_library(devex_test_incompatible_game_module SHARED runtime/TestIncompatibleGameModule.cpp)
target_link_libraries(devex_test_incompatible_game_module PRIVATE Devex::Engine)
set_target_properties(devex_test_incompatible_game_module PROPERTIES FOLDER "Tests")
devex_set_warnings(devex_test_incompatible_game_module)
# A library without the entry point of a game module, which the engine must refuse.
add_library(devex_test_plain_library SHARED runtime/TestPlainLibrary.cpp)
set_target_properties(devex_test_plain_library PROPERTIES FOLDER "Tests")
devex_set_warnings(devex_test_plain_library)
endif()

# The dummy SDL video driver lets the main loop run without a display.
devex_add_tests(runtime
    SOURCES
        runtime/EditorPlayTests.cpp
        runtime/ApplicationTests.cpp
        runtime/GlobalScenesTests.cpp
        runtime/AssetMemoryTests.cpp
        runtime/CoroutineTests.cpp
        runtime/CsgTests.cpp
        runtime/DisplayStretchTests.cpp
        runtime/FixedTimestepTests.cpp
        runtime/GameCodeBuilderTests.cpp
        runtime/GameArchiveTests.cpp
        runtime/GridMapTests.cpp
        runtime/TilePrefabTests.cpp
        runtime/SystemReportTests.cpp
        runtime/GameExportTests.cpp
        runtime/InputActionsTests.cpp
        runtime/ManagedCodeBuilderTests.cpp
        runtime/ManagedGameTests.cpp
        runtime/NetworkReplicationTests.cpp
        runtime/PathTests.cpp
        runtime/RemoteCallTests.cpp
        runtime/SaveGamesTests.cpp
        runtime/GameModuleTests.cpp
        runtime/SceneExtractionTests.cpp
        runtime/Cameras2DTests.cpp
        runtime/TerrainQueriesTests.cpp
    LIBRARIES
        Devex::Engine
    ENVIRONMENT
        SDL_VIDEO_DRIVER=dummy
)
if(NOT EMSCRIPTEN)
    add_dependencies(devex_runtime_tests devex_test_game_module devex_test_incompatible_game_module devex_test_plain_library)
endif()

# A C# game assembly for the tests of the managed runtime, built when the .NET SDK is installed.
if(DEVEX_DOTNET)
    set(DEVEX_TEST_GAME_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/managed-tests")
    file(GLOB DEVEX_TEST_GAME_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/managed/TestGame/*.cs")
    add_custom_command(
        OUTPUT "${DEVEX_TEST_GAME_DIRECTORY}/TestGame.dll"
        COMMAND "${DEVEX_DOTNET}" build "${CMAKE_CURRENT_SOURCE_DIR}/managed/TestGame/TestGame.csproj"
                -c Release -o "${DEVEX_TEST_GAME_DIRECTORY}" --nologo -v quiet
                "-p:DevexManagedDirectory=${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/managed"
                "-p:BaseIntermediateOutputPath=${CMAKE_CURRENT_BINARY_DIR}/managed-tests/obj/"
        DEPENDS ${DEVEX_TEST_GAME_SOURCES} "${CMAKE_CURRENT_SOURCE_DIR}/managed/TestGame/TestGame.csproj" devex_managed
        COMMENT "Building the C# game of the tests"
        VERBATIM
    )
    add_custom_target(devex_test_managed_game DEPENDS "${DEVEX_TEST_GAME_DIRECTORY}/TestGame.dll")
    set_target_properties(devex_test_managed_game PROPERTIES FOLDER "Tests")
    add_dependencies(devex_runtime_tests devex_test_managed_game)
    target_compile_definitions(devex_runtime_tests PRIVATE DEVEX_TEST_MANAGED_GAME="${DEVEX_TEST_GAME_DIRECTORY}/TestGame.dll")
endif()
target_include_directories(devex_runtime_tests PRIVATE "${PROJECT_SOURCE_DIR}/engine/src")

# What games can call of the C# API only grows.
if(DEVEX_DOTNET)
    set(DEVEX_API_PROBE_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/managed-api")
    set(DEVEX_API_PROBE_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/managed/ApiProbe/Program.cs" "${CMAKE_CURRENT_SOURCE_DIR}/managed/ApiProbe/Reference.cs"
        "${CMAKE_CURRENT_SOURCE_DIR}/managed/ApiProbe/ApiProbe.csproj")
    add_custom_command(
        OUTPUT "${DEVEX_API_PROBE_DIRECTORY}/ApiProbe.dll"
        COMMAND "${DEVEX_DOTNET}" build "${CMAKE_CURRENT_SOURCE_DIR}/managed/ApiProbe/ApiProbe.csproj"
                -c Release -o "${DEVEX_API_PROBE_DIRECTORY}" --nologo -v quiet
                "-p:BaseIntermediateOutputPath=${CMAKE_CURRENT_BINARY_DIR}/managed-api/obj/"
        DEPENDS ${DEVEX_API_PROBE_SOURCES}
        COMMENT "Building the probe of the C# API"
        VERBATIM
    )
    add_custom_target(devex_api_probe DEPENDS "${DEVEX_API_PROBE_DIRECTORY}/ApiProbe.dll")
    set_target_properties(devex_api_probe PROPERTIES FOLDER "Tests")
    add_dependencies(devex_api_probe devex_managed)
    add_dependencies(devex_asset_tests devex_api_probe)
    add_test(NAME devex.formats.csharp_api
        COMMAND "${DEVEX_DOTNET}" "${DEVEX_API_PROBE_DIRECTORY}/ApiProbe.dll"
                "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/managed/Devex.Managed.dll"
                "${CMAKE_CURRENT_SOURCE_DIR}/data/formats/csharp-api.txt"
    )
    set_tests_properties(devex.formats.csharp_api PROPERTIES LABELS format TIMEOUT 60)
    # The reference of the C# API follows the code: DEVEX_UPDATE_DOCS=1 writes it again.
    add_test(NAME devex.documentation.csharp_reference
        COMMAND "${DEVEX_DOTNET}" "${DEVEX_API_PROBE_DIRECTORY}/ApiProbe.dll" --reference
                "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/managed/Devex.Managed.dll"
                "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/managed/Devex.Managed.xml"
                "${PROJECT_SOURCE_DIR}/docs/reference/csharp.md"
    )
    set_tests_properties(devex.documentation.csharp_reference PROPERTIES LABELS documentation TIMEOUT 60)
endif()

# The reference of the components follows their reflection: DEVEX_UPDATE_DOCS=1 writes it again.
if(TARGET devex_bindgen)
    add_test(NAME devex.documentation.components_reference
        COMMAND devex_bindgen --components-reference "${PROJECT_SOURCE_DIR}/docs/reference/components.md"
    )
    set_tests_properties(devex.documentation.components_reference PROPERTIES LABELS documentation TIMEOUT 60)
endif()

if(NOT EMSCRIPTEN)
    add_executable(devex_test_play_process runtime/PlayProcessFixture.cpp)
    target_link_libraries(devex_test_play_process PRIVATE Devex::Engine)
    devex_set_warnings(devex_test_play_process)
    set_target_properties(devex_test_play_process PROPERTIES FOLDER "Tests")
    add_dependencies(devex_runtime_tests devex_test_play_process)
    target_compile_definitions(devex_runtime_tests PRIVATE DEVEX_TEST_PLAY_PROCESS="$<TARGET_FILE:devex_test_play_process>")
    target_compile_definitions(devex_runtime_tests
        PRIVATE DEVEX_TEST_GAME_MODULE="$<TARGET_FILE:devex_test_game_module>"
                DEVEX_TEST_PLAIN_LIBRARY="$<TARGET_FILE:devex_test_plain_library>"
                DEVEX_TEST_INCOMPATIBLE_GAME_MODULE="$<TARGET_FILE:devex_test_incompatible_game_module>"
    )
endif()
target_compile_definitions(devex_runtime_tests PRIVATE DEVEX_TEST_DATA_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/data")
