# The texture encoders run where projects are imported; vcpkg does not build them for Android.
if(NOT ANDROID AND NOT EMSCRIPTEN)
    find_package(basisu CONFIG REQUIRED)
endif()
find_package(box2d CONFIG REQUIRED)
find_package(recastnavigation CONFIG REQUIRED)
find_package(efsw CONFIG REQUIRED)
find_package(unofficial-enet CONFIG REQUIRED)
find_package(manifold CONFIG REQUIRED)
find_package(fastgltf CONFIG REQUIRED)
# Under fastgltf, for what it leaves to its users: the extras.
find_package(simdjson CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(Freetype REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(Jolt CONFIG REQUIRED)
find_package(mikktspace CONFIG REQUIRED)
find_package(meshoptimizer CONFIG REQUIRED)
find_package(plutosvg CONFIG REQUIRED)
find_package(SDL3 CONFIG REQUIRED)
if(NOT EMSCRIPTEN)
    find_package(volk CONFIG REQUIRED)
endif()
find_package(Stb REQUIRED)
find_path(DEVEX_MINIAUDIO_INCLUDE_DIR miniaudio.h REQUIRED)
if(NOT EMSCRIPTEN)
    find_package(VulkanMemoryAllocator CONFIG REQUIRED)
endif()
find_package(zstd CONFIG REQUIRED)

# Every module is an object library, compiled into the single devex-engine shared library at the
# end of this file. Programs, tests and game modules link Devex::Engine, never a module directly,
# so that they all share one engine state: registries, logging, the renderer.
# The objects of a shared library are compiled as position-independent code, which CMake only does
# by itself for the shared library's own sources.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Core: vocabulary types, errors, logging and assertions. Depends only on the standard library.
add_library(devex_core OBJECT)
add_library(Devex::Core ALIAS devex_core)

target_sources(devex_core
    PRIVATE
        src/core/Assert.cpp
        src/core/Base64.cpp
        src/core/BuildInfo.cpp
        src/core/Error.cpp
        src/core/File.cpp
        src/core/Hash.cpp
        src/core/JobSystem.cpp
        src/core/Log.cpp
        src/core/LogFile.cpp
        src/core/MappedFile.cpp
        src/core/Profiler.cpp
        src/core/Uuid.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/core/Assert.hpp
            include/devex/core/Base64.hpp
            include/devex/core/BuildInfo.hpp
            include/devex/core/Error.hpp
            include/devex/core/File.hpp
            include/devex/core/Hash.hpp
            include/devex/core/JobSystem.hpp
            include/devex/core/Log.hpp
            include/devex/core/LogFile.hpp
            include/devex/core/MappedFile.hpp
            include/devex/core/Path.hpp
            include/devex/core/Profiler.hpp
            include/devex/core/SlotMap.hpp
            include/devex/core/String.hpp
            include/devex/core/Time.hpp
            include/devex/core/Uuid.hpp
)

target_compile_features(devex_core PUBLIC cxx_std_23)
# Assertions are part of the public headers, so every consumer must agree on this definition.
target_compile_definitions(devex_core
    PUBLIC
        $<$<NOT:$<CONFIG:Release,MinSizeRel>>:DEVEX_ENABLE_ASSERTS>
)
set_source_files_properties(src/core/BuildInfo.cpp
    PROPERTIES COMPILE_DEFINITIONS "DEVEX_VERSION_STRING=\"${PROJECT_VERSION}\";DEVEX_BUILD_TYPE=\"$<CONFIG>\""
)
set_target_properties(devex_core PROPERTIES
    EXPORT_NAME Core
    FOLDER "Engine"
)
devex_set_warnings(devex_core)

# Math: GLM behind devex::math aliases, configured for Vulkan conventions.
add_library(devex_math INTERFACE)
add_library(Devex::Math ALIAS devex_math)

target_sources(devex_math
    INTERFACE
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/math/Easing.hpp
            include/devex/math/Math.hpp
)

target_link_libraries(devex_math INTERFACE Devex::Core glm::glm-header-only)
target_compile_definitions(devex_math INTERFACE GLM_FORCE_DEPTH_ZERO_TO_ONE)
set_target_properties(devex_math PROPERTIES
    EXPORT_NAME Math
    FOLDER "Engine"
)

# Platform: windows, events and input on top of SDL3, which never appears in public headers.
add_library(devex_platform OBJECT)
add_library(Devex::Platform ALIAS devex_platform)

target_sources(devex_platform
    PRIVATE
        src/platform/CrashHandler.cpp
        src/platform/DesktopEntry.cpp
        src/platform/Executable.cpp
        src/platform/ExportTools.cpp
        src/platform/Input.cpp
        src/platform/InputSource.cpp
        src/platform/Platform.cpp
        src/platform/Process.cpp
        src/platform/SdlWindow.hpp
        src/platform/SharedLibrary.cpp
        src/platform/Window.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/platform/CrashHandler.hpp
            include/devex/platform/DesktopEntry.hpp
            include/devex/platform/Event.hpp
            include/devex/platform/Executable.hpp
            include/devex/platform/ExportTools.hpp
            include/devex/platform/Input.hpp
            include/devex/platform/InputSource.hpp
            include/devex/platform/Key.hpp
            include/devex/platform/Platform.hpp
            include/devex/platform/Process.hpp
            include/devex/platform/SharedLibrary.hpp
            include/devex/platform/Window.hpp
)

target_link_libraries(devex_platform
    PUBLIC
        Devex::Core
        Devex::Math
        Devex::Serialization
    PRIVATE
        SDL3::SDL3
        $<$<PLATFORM_ID:Windows>:dwmapi>
        $<$<PLATFORM_ID:Windows>:dbghelp>
        $<$<PLATFORM_ID:Android>:android>
)
set_target_properties(devex_platform PROPERTIES
    EXPORT_NAME Platform
    FOLDER "Engine"
)
devex_set_warnings(devex_platform)

# Reflection: field descriptions of engine and game types, registered explicitly.
add_library(devex_reflection OBJECT)
add_library(Devex::Reflection ALIAS devex_reflection)

target_sources(devex_reflection
    PRIVATE
        src/reflection/Reflection.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/reflection/Reflection.hpp
)

target_link_libraries(devex_reflection
    PUBLIC
        Devex::Core
        Devex::Math
)
set_target_properties(devex_reflection PROPERTIES
    EXPORT_NAME Reflection
    FOLDER "Engine"
)
devex_set_warnings(devex_reflection)

# Serialization: the readable text format shared by .dvx* files.
add_library(devex_serialization OBJECT)
add_library(Devex::Serialization ALIAS devex_serialization)

target_sources(devex_serialization
    PRIVATE
        src/serialization/Text.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/serialization/Binary.hpp
            include/devex/serialization/Text.hpp
)

target_link_libraries(devex_serialization PUBLIC Devex::Core)
set_target_properties(devex_serialization PROPERTIES
    EXPORT_NAME Serialization
    FOLDER "Engine"
)
devex_set_warnings(devex_serialization)

# Asset: CPU-side asset data and cooked asset files, shared by the runtime and the tools.
add_library(devex_asset OBJECT)
add_library(Devex::Asset ALIAS devex_asset)

target_sources(devex_asset
    PRIVATE
        src/asset/AnimationData.cpp
        src/asset/AnimationEvents.cpp
        src/asset/Artifact.cpp
        src/asset/AssetType.cpp
        src/asset/CurveData.cpp
        src/asset/FontData.cpp
        src/asset/Localization.cpp
        src/asset/MaterialData.cpp
        src/asset/SurfaceDetails.cpp
        src/asset/MeshData.cpp
        src/asset/MeshLods.cpp
        src/asset/ModelData.cpp
        src/asset/Package.cpp
        src/asset/Primitives.cpp
        src/asset/AudioBus.cpp
        src/asset/Project.cpp
        src/asset/ProjectSettings.cpp
        src/asset/Addon.cpp
        src/asset/ShaderData.cpp
        src/asset/ShaderGraphData.cpp
        src/asset/SpriteData.cpp
        src/asset/AnimationLibraryData.cpp
        src/asset/TextureData.cpp
        src/asset/TileGeometry.cpp
        src/asset/TilesetData.cpp
        src/asset/TileCollision.cpp
        src/asset/TranslationData.cpp
        src/asset/AnimatorData.cpp
        src/asset/NavMeshData.cpp
        src/asset/ReflectionProbeData.cpp
        src/asset/TerrainMaps.cpp
        src/asset/IrradianceVolumeData.cpp
        src/asset/ThemeData.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/asset/AnimationData.hpp
            include/devex/asset/AnimationEvents.hpp
            include/devex/asset/Artifact.hpp
            include/devex/asset/AssetId.hpp
            include/devex/asset/AssetMemory.hpp
            include/devex/asset/AssetSource.hpp
            include/devex/asset/AssetType.hpp
            include/devex/asset/AudioClipData.hpp
            include/devex/asset/CurveData.hpp
            include/devex/asset/FontData.hpp
            include/devex/asset/Localization.hpp
            include/devex/asset/ThemeData.hpp
            include/devex/asset/MaterialData.hpp
            include/devex/asset/SurfaceDetails.hpp
            include/devex/asset/MeshData.hpp
            include/devex/asset/ModelData.hpp
            include/devex/asset/Package.hpp
            include/devex/asset/Primitives.hpp
            include/devex/asset/AudioBus.hpp
            include/devex/asset/Project.hpp
            include/devex/asset/ShaderData.hpp
            include/devex/asset/ShaderGraphData.hpp
            include/devex/asset/SpriteData.hpp
            include/devex/asset/AnimationLibraryData.hpp
            include/devex/asset/TextureData.hpp
            include/devex/asset/TileGeometry.hpp
            include/devex/asset/TilesetData.hpp
            include/devex/asset/TranslationData.hpp
            include/devex/asset/AnimatorData.hpp
            include/devex/asset/NavMeshData.hpp
            include/devex/asset/ReflectionProbeData.hpp
            include/devex/asset/IrradianceVolumeData.hpp
)

target_link_libraries(devex_asset
    PUBLIC
        Devex::Core
        Devex::Math
        Devex::Reflection
    PRIVATE
        Devex::Serialization
        mikktspace::mikktspace
        meshoptimizer::meshoptimizer
        zstd::libzstd
)
set_target_properties(devex_asset PROPERTIES
    EXPORT_NAME Asset
    FOLDER "Engine"
)
devex_set_warnings(devex_asset)

# ufbx, vendored in third_party: reads FBX and OBJ files. A single C file, compiled with the
# warnings of its authors rather than the engine's.
add_library(devex_ufbx STATIC "${PROJECT_SOURCE_DIR}/third_party/ufbx/ufbx.c")
target_include_directories(devex_ufbx SYSTEM PUBLIC "${PROJECT_SOURCE_DIR}/third_party/ufbx")
set_target_properties(devex_ufbx PROPERTIES
    C_STANDARD 11
    POSITION_INDEPENDENT_CODE ON
    FOLDER "ThirdParty"
)

# AssetImport: the asset database and the importers of source formats. Meant for tools, not
# shipped games.
add_library(devex_asset_import OBJECT)
add_library(Devex::AssetImport ALIAS devex_asset_import)

target_sources(devex_asset_import
    PRIVATE
        src/asset/import/AsepriteFile.cpp
        src/asset/import/AsepriteImporter.cpp
        src/asset/import/AssetDatabase.cpp
        src/asset/import/AudioImporter.cpp
        src/asset/import/CurveFile.cpp
        src/asset/import/FbxImporter.cpp
        src/asset/import/FontImporter.cpp
        src/asset/import/GltfImporter.cpp
        src/asset/import/Importer.cpp
        src/asset/import/MaterialFile.cpp
        src/asset/import/AssetText.hpp
        src/asset/import/MetaFile.cpp
        src/asset/import/ModelImport.cpp
        src/asset/import/ModelImport.hpp
        src/asset/import/ShaderFile.cpp
        src/asset/import/ShaderGraphFile.cpp
        src/asset/import/SpriteFramesFile.cpp
        src/asset/import/SpriteImport.cpp
        src/asset/import/SpriteImport.hpp
        src/asset/import/SpriteSlicing.cpp
        src/asset/import/AnimationLibraryFile.cpp
        src/asset/import/StbImage.cpp
        src/asset/import/Zip.cpp
        src/asset/import/TextureProcessing.cpp
        src/asset/import/ThemeFile.cpp
        src/asset/import/TilesetFile.cpp
        src/asset/import/AnimatorFile.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/asset/import/AsepriteFile.hpp
            include/devex/asset/import/AssetDatabase.hpp
            include/devex/asset/import/CurveFile.hpp
            include/devex/asset/import/Importer.hpp
            include/devex/asset/import/MaterialFile.hpp
            include/devex/asset/import/ThemeFile.hpp
            include/devex/asset/import/MetaFile.hpp
            include/devex/asset/import/ShaderFile.hpp
            include/devex/asset/import/ShaderGraphFile.hpp
            include/devex/asset/import/SpriteFramesFile.hpp
            include/devex/asset/import/SpriteSlicing.hpp
            include/devex/asset/import/AnimationLibraryFile.hpp
            include/devex/asset/import/Zip.hpp
            include/devex/asset/import/TextureProcessing.hpp
            include/devex/asset/import/TilesetFile.hpp
            include/devex/asset/import/AnimatorFile.hpp
)

target_include_directories(devex_asset_import SYSTEM PRIVATE ${Stb_INCLUDE_DIR})
target_link_libraries(devex_asset_import
    PUBLIC
        Devex::Asset
        Devex::Core
        Devex::Serialization
    PRIVATE
        Devex::Audio
        Devex::Platform
        Devex::Scene
        devex_ufbx
        efsw::efsw
        fastgltf::fastgltf
        simdjson::simdjson
)
if(TARGET basisu::basisu_encoder)
    target_link_libraries(devex_asset_import PRIVATE basisu::basisu_encoder)
    target_compile_definitions(devex_asset_import PRIVATE DEVEX_TEXTURE_ENCODERS=1)
else()
    target_compile_definitions(devex_asset_import PRIVATE DEVEX_TEXTURE_ENCODERS=0)
endif()
# The shaders of projects are translated into GLSL at their import, for OpenGL, by SPIRV-Cross from vcpkg, on the computers
# the editor runs on.
if(DEVEX_OPENGL AND NOT ANDROID AND NOT EMSCRIPTEN)
    find_package(spirv_cross_core CONFIG REQUIRED)
    find_package(spirv_cross_glsl CONFIG REQUIRED)
    target_link_libraries(devex_asset_import PRIVATE spirv-cross-glsl spirv-cross-core)
    target_compile_definitions(devex_asset_import PRIVATE DEVEX_GLSL_TRANSLATION=1)
else()
    target_compile_definitions(devex_asset_import PRIVATE DEVEX_GLSL_TRANSLATION=0)
endif()
set_target_properties(devex_asset_import PROPERTIES
    EXPORT_NAME AssetImport
    FOLDER "Engine"
)
devex_set_warnings(devex_asset_import)

# Render: Renderer facade over Vulkan, whose types stay inside src/render/vulkan.
add_library(devex_render OBJECT)
add_library(Devex::Render ALIAS devex_render)

target_sources(devex_render
    PRIVATE
        src/render/Atmosphere.cpp
        src/render/BlockDecoding.cpp
        src/render/BlockDecoding.hpp
        src/render/Culling.cpp
        src/render/CubeMaps.cpp
        src/render/SphericalHarmonics.cpp
        src/render/Light2D.cpp
        src/render/Shapes2D.cpp
        src/render/Lighting.cpp
        src/render/Lighting.hpp
        src/render/Photometry.cpp
        src/render/PostProcess.cpp
        src/render/Renderer.cpp
        src/render/RenderBackend.hpp
        src/render/FramePreparation.cpp
        src/render/Selection.cpp
        src/render/ShadowAtlas.cpp
        src/render/Selection.hpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/render/Culling.hpp
            include/devex/render/CubeMaps.hpp
            include/devex/render/Atmosphere.hpp
            include/devex/render/SphericalHarmonics.hpp
            include/devex/render/Light2D.hpp
            include/devex/render/Shapes2D.hpp
            include/devex/render/Gpu.hpp
            include/devex/render/Photometry.hpp
            include/devex/render/PostProcess.hpp
            include/devex/render/Renderer.hpp
            include/devex/render/RenderWorld.hpp
            include/devex/render/ShadowAtlas.hpp
)

target_link_libraries(devex_render
    PUBLIC
        Devex::Asset
        Devex::Core
        Devex::Math
        Devex::Platform
)
# The Vulkan backend, wherever there is Vulkan: not in a browser, which will have WebGPU.
if(NOT EMSCRIPTEN)
    target_sources(devex_render
        PRIVATE
            src/render/vulkan/Atmosphere.cpp
            src/render/vulkan/Atmosphere.hpp
            src/render/vulkan/ScreenReflections.cpp
            src/render/vulkan/VolumetricFog.cpp
            src/render/vulkan/VolumetricFog.hpp
            src/render/vulkan/Commands.cpp
            src/render/vulkan/Commands.hpp
            src/render/vulkan/DescriptorSets.cpp
            src/render/vulkan/DescriptorSets.hpp
            src/render/vulkan/Device.cpp
            src/render/vulkan/Device.hpp
            src/render/vulkan/EnvironmentBaker.cpp
            src/render/vulkan/EnvironmentBaker.hpp
            src/render/vulkan/GlobalIllumination.cpp
            src/render/vulkan/GlobalIllumination.hpp
            src/render/vulkan/GpuData.hpp
            src/render/vulkan/Instance.cpp
            src/render/vulkan/Instance.hpp
            src/render/vulkan/Memory.cpp
            src/render/vulkan/Memory.hpp
            src/render/vulkan/Pipeline.cpp
            src/render/vulkan/Pipeline.hpp
            src/render/vulkan/RenderGraph.cpp
            src/render/vulkan/RenderGraph.hpp
            src/render/vulkan/Swapchain.cpp
            src/render/vulkan/Swapchain.hpp
            src/render/vulkan/Upload.cpp
            src/render/vulkan/Upload.hpp
            src/render/vulkan/Vulkan.cpp
            src/render/vulkan/Vulkan.hpp
            src/render/vulkan/FrameGraph.cpp
            src/render/vulkan/VulkanRenderer.cpp
            src/render/vulkan/Occlusion.cpp
            src/render/vulkan/Skinning.cpp
            src/render/vulkan/MeshLods.cpp
            src/render/vulkan/VulkanRenderer.hpp
    )
    target_link_libraries(devex_render
        PRIVATE
            volk::volk
            volk::volk_headers
            GPUOpen::VulkanMemoryAllocator
    )
    # VMA receives every Vulkan function from volk instead of linking or loading them itself.
    target_compile_definitions(devex_render
        PRIVATE
            DEVEX_RENDERER_VULKAN=1
            VMA_STATIC_VULKAN_FUNCTIONS=0
            VMA_DYNAMIC_VULKAN_FUNCTIONS=0
    )
endif()
# The WebGPU backend, with Dawn: the renderer of a browser, and on a computer the one its tests compare with Vulkan. Its
# shaders are compiled to WGSL and kept in the program.
if(DEVEX_WEBGPU)
    find_package(Dawn CONFIG REQUIRED)
    set(devex_wgsl_source "${CMAKE_CURRENT_BINARY_DIR}/generated/WebGpuShaders.cpp")
    devex_embed_wgsl(OUTPUT "${devex_wgsl_source}"
        SOURCES
            ibl.slang
            webgpu_luminance.slang
            webgpu_blit.slang
            webgpu_bloom.slang
            webgpu_lens.slang
            webgpu_mesh.slang
            webgpu_particle.slang
            webgpu_shadow.slang
            webgpu_sky.slang
            webgpu_sprite.slang
            webgpu_taa.slang
            webgpu_terrain.slang
            webgpu_tonemap.slang
            webgpu_ui.slang
    )
    target_sources(devex_render
        PRIVATE
            src/render/webgpu/WebGpuHelpers.hpp
            src/render/webgpu/WebGpuRenderer.cpp
            src/render/webgpu/WebGpuRenderer.hpp
            src/render/webgpu/WebGpuScene.cpp
            src/render/webgpu/WebGpuShaders.hpp
            "${devex_wgsl_source}"
    )
    target_include_directories(devex_render PRIVATE src/render/webgpu)
    target_link_libraries(devex_render PRIVATE dawn::webgpu_dawn)
    target_compile_definitions(devex_render PRIVATE DEVEX_RENDERER_WEBGPU=1)
endif()
# The OpenGL backend, for OpenGL 3.3 on a computer, OpenGL ES 3.0 on Android and WebGL2 in a browser, which takes the
# system's from SDL. Its shaders are translated into GLSL at the build and kept in the program.
if(DEVEX_OPENGL)
    set(devex_glsl_source "${CMAKE_CURRENT_BINARY_DIR}/generated/GlShaders.cpp")
    devex_embed_glsl(OUTPUT "${devex_glsl_source}"
        SOURCES
            gl_blit.slang
            gl_bloom.slang
            gl_ibl.slang
            gl_lens.slang
            gl_mesh.slang
            gl_particle.slang
            gl_shadow.slang
            gl_sky.slang
            gl_sprite.slang
            gl_taa.slang
            gl_terrain.slang
            gl_tonemap.slang
            gl_ui.slang
        MODULES
            bloom_filter.slang
            decal_layer.slang
            gl_canvas.slang
            gl_particles.slang
            gl_scene.slang
            lens_filter.slang
            particle_shape.slang
            sprite_shape.slang
            surface_details.slang
            surface_shading.slang
            terrain_shading.slang
            tonemapping.slang
            temporal.slang
            ui_shape.slang
    )
    target_sources(devex_render
        PRIVATE
            src/render/opengl/GlApi.cpp
            src/render/opengl/GlApi.hpp
            src/render/opengl/GlCustom.cpp
            src/render/opengl/GlPost.cpp
            src/render/opengl/GlRenderer.cpp
            src/render/opengl/GlRenderer.hpp
            src/render/opengl/GlScene.cpp
            src/render/opengl/GlShaders.hpp
            "${devex_glsl_source}"
    )
    target_include_directories(devex_render PRIVATE src/render/opengl)
    target_compile_definitions(devex_render PRIVATE DEVEX_RENDERER_OPENGL=1)
endif()
set_target_properties(devex_render PROPERTIES
    EXPORT_NAME Render
    FOLDER "Engine"
)
devex_set_warnings(devex_render)
# The renderer loads the compiled shaders at runtime.
add_dependencies(devex_render devex_shaders)
# Imports compile the shaders of projects with the slangc and the modules shipped beside the editor.
add_dependencies(devex_asset_import devex_shader_modules devex_slangc)

# Scene: entities, components in sparse sets, hierarchy, .dvxscene files and prefabs.
add_library(devex_scene OBJECT)
add_library(Devex::Scene ALIAS devex_scene)

target_sources(devex_scene
    PRIVATE
        src/scene/ComponentRegistry.cpp
        src/scene/Components.cpp
        src/scene/DynamicComponent.cpp
        src/scene/EntityCopy.cpp
        src/scene/FieldValue.cpp
        src/scene/BlendShapes.cpp
        src/scene/InstanceShaderParameters.cpp
        src/scene/ModelInstantiation.cpp
        src/scene/PhysicsComponents.cpp
        src/scene/Physics2DComponents.cpp
        src/scene/CsgComponents.cpp
        src/scene/GridMapComponents.cpp
        src/scene/NavigationComponents.cpp
        src/scene/NetworkComponents.cpp
        src/scene/PathComponents.cpp
        src/scene/UiComponents.cpp
        src/scene/AnimationComponents.cpp
        src/scene/ParticleComponents.cpp
        src/scene/SpriteComponents.cpp
        src/scene/Light2DComponents.cpp
        src/scene/Camera2DComponents.cpp
        src/scene/IkComponents.cpp
        src/scene/Shape2DComponents.cpp
        src/scene/JointComponents.cpp
        src/scene/TilemapComponents.cpp
        src/scene/TileTerrain.cpp
        src/scene/AssetReferences.cpp
        src/scene/AudioComponents.cpp
        src/scene/Prefab.cpp
        src/scene/Scene.cpp
        src/scene/SceneSerializer.cpp
        src/scene/SceneText.hpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/scene/ComponentPool.hpp
            include/devex/scene/ComponentRegistry.hpp
            include/devex/scene/Components.hpp
            include/devex/scene/DynamicComponent.hpp
            include/devex/scene/Entity.hpp
            include/devex/scene/EntityCopy.hpp
            include/devex/scene/FieldValue.hpp
            include/devex/scene/BlendShapes.hpp
            include/devex/scene/InstanceShaderParameters.hpp
            include/devex/scene/ModelInstantiation.hpp
            include/devex/scene/PhysicsComponents.hpp
            include/devex/scene/Physics2DComponents.hpp
            include/devex/scene/CsgComponents.hpp
            include/devex/scene/GridMapComponents.hpp
            include/devex/scene/NavigationComponents.hpp
            include/devex/scene/NetworkComponents.hpp
            include/devex/scene/PathComponents.hpp
            include/devex/scene/UiComponents.hpp
            include/devex/scene/AnimationComponents.hpp
            include/devex/scene/ParticleComponents.hpp
            include/devex/scene/SpriteComponents.hpp
            include/devex/scene/Light2DComponents.hpp
            include/devex/scene/Camera2DComponents.hpp
            include/devex/scene/IkComponents.hpp
            include/devex/scene/Shape2DComponents.hpp
            include/devex/scene/JointComponents.hpp
            include/devex/scene/TilemapComponents.hpp
            include/devex/scene/TileTerrain.hpp
            include/devex/scene/AssetReferences.hpp
            include/devex/scene/AudioComponents.hpp
            include/devex/scene/Prefab.hpp
            include/devex/scene/Scene.hpp
            include/devex/scene/SceneSerializer.hpp
            include/devex/scene/View.hpp
)

target_link_libraries(devex_scene
    PUBLIC
        Devex::Asset
        Devex::Core
        Devex::Math
        Devex::Reflection
        Devex::Serialization
)
set_target_properties(devex_scene PROPERTIES
    EXPORT_NAME Scene
    FOLDER "Engine"
)
devex_set_warnings(devex_scene)
# The registry of the components of the engine makes more sections than an object file of MSVC
# holds by default.
if(MSVC)
    set_source_files_properties(src/scene/ComponentRegistry.cpp PROPERTIES COMPILE_OPTIONS /bigobj)
endif()

# Physics: rigid bodies, colliders and characters simulated with Jolt Physics from scene components.
add_library(devex_physics OBJECT)
add_library(Devex::Physics ALIAS devex_physics)

target_sources(devex_physics
    PRIVATE
        src/physics/PhysicsWorld.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/physics/PhysicsWorld.hpp
)

target_link_libraries(devex_physics
    PUBLIC
        Devex::Asset
        Devex::Core
        Devex::Math
        Devex::Scene
    PRIVATE
        Jolt::Jolt
)
set_target_properties(devex_physics PROPERTIES
    EXPORT_NAME Physics
    FOLDER "Engine"
)
devex_set_warnings(devex_physics)

# 2D physics: rigid bodies, colliders, tilemap colliders and characters in the XY plane, simulated
# with Box2D from scene components.
add_library(devex_physics2d OBJECT)
add_library(Devex::Physics2D ALIAS devex_physics2d)

target_sources(devex_physics2d
    PRIVATE
        src/physics2d/Physics2DWorld.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/physics2d/Physics2DWorld.hpp
)

target_link_libraries(devex_physics2d
    PUBLIC
        Devex::Asset
        Devex::Core
        Devex::Math
        Devex::Scene
    PRIVATE
        box2d::box2d
)
set_target_properties(devex_physics2d PROPERTIES
    EXPORT_NAME Physics2D
    FOLDER "Engine"
)
devex_set_warnings(devex_physics2d)

# Navigation: navigation meshes baked with Recast from the colliders of a scene, and the agents and
# obstacles of the scene on them with Detour.
add_library(devex_csg OBJECT)
add_library(Devex::Csg ALIAS devex_csg)

target_sources(devex_csg
    PRIVATE
        src/csg/CsgBuilder.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/csg/CsgBuilder.hpp
)

target_link_libraries(devex_csg
    PUBLIC
        Devex::Core
        Devex::Math
        Devex::Asset
    PRIVATE
        manifold::manifold
)
set_target_properties(devex_csg PROPERTIES
    EXPORT_NAME Csg
    FOLDER "Engine"
)
devex_set_warnings(devex_csg)

add_library(devex_net OBJECT)
add_library(Devex::Net ALIAS devex_net)

target_sources(devex_net
    PRIVATE
        src/net/Multiplayer.cpp
        src/net/Rpc.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/net/Bytes.hpp
            include/devex/net/Multiplayer.hpp
            include/devex/net/Rpc.hpp
)

target_link_libraries(devex_net
    PUBLIC
        Devex::Core
        Devex::Math
    PRIVATE
        unofficial::enet::enet
)
if(WIN32)
    # What ENet and the WebSockets of the host use of the system, which the package of ENet does not say.
    target_link_libraries(devex_net PRIVATE ws2_32 winmm)
endif()
if(EMSCRIPTEN)
    # The WebSocket of the browser, through which a game in a browser joins.
    target_link_options(devex_net PUBLIC -lwebsocket.js)
else()
    # The WebSockets of the host, for the players in a browser.
    target_sources(devex_net PRIVATE src/net/WebSocketServer.cpp src/net/WebSocketServer.hpp)
endif()
set_target_properties(devex_net PROPERTIES
    EXPORT_NAME Net
    FOLDER "Engine"
)
devex_set_warnings(devex_net)

add_library(devex_navigation OBJECT)
add_library(Devex::Navigation ALIAS devex_navigation)

target_sources(devex_navigation
    PRIVATE
        src/navigation/NavMeshBuilder.cpp
        src/navigation/NavigationWorld.cpp
        src/navigation/TileCache.cpp
        src/navigation/TileCache.hpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/navigation/NavMeshBuilder.hpp
            include/devex/navigation/NavigationWorld.hpp
)

target_link_libraries(devex_navigation
    PUBLIC
        Devex::Asset
        Devex::Core
        Devex::Math
        Devex::Scene
    PRIVATE
        RecastNavigation::Recast
        RecastNavigation::Detour
        RecastNavigation::DetourCrowd
        RecastNavigation::DetourTileCache
        zstd::libzstd
)
set_target_properties(devex_navigation PROPERTIES
    EXPORT_NAME Navigation
    FOLDER "Engine"
)
devex_set_warnings(devex_navigation)

# Animation: animation clips, their sampling and blending, and the skeletons of the Animator
# components of a game.
add_library(devex_animation OBJECT)
add_library(Devex::Animation ALIAS devex_animation)

target_sources(devex_animation
    PRIVATE
        src/animation/AnimationWorld.cpp
        src/animation/Clip.cpp
        src/animation/SpriteAnimation.cpp
        src/animation/TweenWorld.cpp
        src/animation/AnimationPlayers.cpp
        src/animation/InverseKinematics.cpp
        src/animation/FieldAccess.cpp
        src/animation/FieldAccess.hpp
        src/animation/PlayerSystem.hpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/animation/AnimationWorld.hpp
            include/devex/animation/Clip.hpp
            include/devex/animation/SpriteAnimation.hpp
            include/devex/animation/TweenWorld.hpp
            include/devex/animation/AnimationPlayers.hpp
            include/devex/animation/InverseKinematics.hpp
)

target_link_libraries(devex_animation
    PUBLIC
        Devex::Asset
        Devex::Core
        Devex::Math
        Devex::Scene
)
set_target_properties(devex_animation PROPERTIES
    EXPORT_NAME Animation
    FOLDER "Engine"
)
devex_set_warnings(devex_animation)

# Particles: the emitters of a scene, simulated on the job system, and the ribbons of its trails.
add_library(devex_particles OBJECT)
add_library(Devex::Particles ALIAS devex_particles)

target_sources(devex_particles
    PRIVATE
        src/particles/ParticleWorld.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/particles/ParticleWorld.hpp
)

target_link_libraries(devex_particles
    PUBLIC
        Devex::Asset
        Devex::Core
        Devex::Math
        Devex::Scene
)
set_target_properties(devex_particles PROPERTIES
    EXPORT_NAME Particles
    FOLDER "Engine"
)
devex_set_warnings(devex_particles)

# Audio: clips, the mixer and its groups, and the sounds of the AudioSource components of a game,
# played with miniaudio (Ogg Vorbis decoded by stb_vorbis).
add_library(devex_audio OBJECT)
add_library(Devex::Audio ALIAS devex_audio)

target_sources(devex_audio
    PRIVATE
        src/audio/AudioEngine.cpp
        src/audio/Effects.cpp
        src/audio/Effects.hpp
        src/audio/AudioWorld.cpp
        src/audio/Clip.cpp
        src/audio/Miniaudio.cpp
        src/audio/Voice.hpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/audio/AudioEngine.hpp
            include/devex/audio/AudioWorld.hpp
            include/devex/audio/Clip.hpp
)

target_include_directories(devex_audio SYSTEM PRIVATE ${DEVEX_MINIAUDIO_INCLUDE_DIR} ${Stb_INCLUDE_DIR})
target_link_libraries(devex_audio
    PUBLIC
        Devex::Asset
        Devex::Core
        Devex::Math
        Devex::Scene
)
set_target_properties(devex_audio PROPERTIES
    EXPORT_NAME Audio
    FOLDER "Engine"
)
devex_set_warnings(devex_audio)

# Interface: the placement of the Canvas and UiRect components on the screen, the buttons they
# answer with, and the quads and letters they are drawn from.
add_library(devex_ui OBJECT)
add_library(Devex::Ui ALIAS devex_ui)

target_sources(devex_ui
    PRIVATE
        src/ui/Color.cpp
        src/ui/Controls.cpp
        src/ui/DrawList.cpp
        src/ui/GlyphAtlas.cpp
        src/ui/Layout.cpp
        src/ui/TextArea.cpp
        src/ui/TextAreas.cpp
        src/ui/TextCache.cpp
        src/ui/TextLayout.cpp
        src/ui/Theme.cpp
        src/ui/UiWorld.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/ui/Color.hpp
            include/devex/ui/DrawList.hpp
            include/devex/ui/GlyphAtlas.hpp
            include/devex/ui/Layout.hpp
            include/devex/ui/TextArea.hpp
            include/devex/ui/TextCache.hpp
            include/devex/ui/TextLayout.hpp
            include/devex/ui/Theme.hpp
            include/devex/ui/UiWorld.hpp
)

target_link_libraries(devex_ui
    PUBLIC
        Devex::Asset
        Devex::Core
        Devex::Math
        Devex::Render
        Devex::Scene
    PRIVATE
        Freetype::Freetype
)
set_target_properties(devex_ui PROPERTIES
    EXPORT_NAME Ui
    FOLDER "Engine"
)
devex_set_warnings(devex_ui)

# The C# side of the engine is built with the .NET SDK when it is installed (see managed/). Without
# it, the engine runs games written in C++ only.
# On Android, the .NET runtime is not hosted yet (see Android in docs/decisions.md).
if(NOT ANDROID AND NOT EMSCRIPTEN)
    find_program(DEVEX_DOTNET NAMES dotnet)
endif()
if(ANDROID)
    message(STATUS "Android: games of this build can only be written in C++ for now")
elseif(NOT DEVEX_DOTNET)
    message(STATUS "The .NET SDK was not found: games of this build can only be written in C++")
endif()

# Resources of the tools: Inter, Noto Sans and JetBrains Mono (SIL Open Font License), Lucide icons (ISC)
# and the Devex logo, with their licenses.
file(GLOB DEVEX_FONT_FILES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/third_party/fonts/*.ttf")
file(GLOB DEVEX_ICON_FILES CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/third_party/lucide/icons/*.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/*.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/*.png"
)
set(DEVEX_RESOURCES_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/resources")
set(DEVEX_RESOURCES_STAMP "${CMAKE_CURRENT_BINARY_DIR}/resources.stamp")
add_custom_command(
    OUTPUT "${DEVEX_RESOURCES_STAMP}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${DEVEX_RESOURCES_DIRECTORY}/fonts" "${DEVEX_RESOURCES_DIRECTORY}/icons"
            "${DEVEX_RESOURCES_DIRECTORY}/licenses"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${DEVEX_FONT_FILES} "${DEVEX_RESOURCES_DIRECTORY}/fonts"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${DEVEX_ICON_FILES} "${DEVEX_RESOURCES_DIRECTORY}/icons"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${DEVEX_RESOURCES_DIRECTORY}/icons/devex.svg"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${PROJECT_SOURCE_DIR}/third_party/fonts/NotoSans-OFL.txt"
            "${PROJECT_SOURCE_DIR}/third_party/fonts/Inter-OFL.txt"
            "${PROJECT_SOURCE_DIR}/third_party/fonts/JetBrainsMono-OFL.txt"
            "${DEVEX_RESOURCES_DIRECTORY}/licenses"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${PROJECT_SOURCE_DIR}/third_party/lucide/LICENSE"
            "${DEVEX_RESOURCES_DIRECTORY}/licenses/Lucide-LICENSE.txt"
    COMMAND "${CMAKE_COMMAND}" -E touch "${DEVEX_RESOURCES_STAMP}"
    DEPENDS ${DEVEX_FONT_FILES} ${DEVEX_ICON_FILES}
    COMMENT "Copying the fonts and icons of the tools"
    VERBATIM
)
add_custom_target(devex_resources DEPENDS "${DEVEX_RESOURCES_STAMP}")
set_target_properties(devex_resources PROPERTIES FOLDER "Engine")

# Tools: docked panels made with the interface of the engine, over the game or around the editor's
# view, with undoable scene editing.
add_library(devex_tools OBJECT)
add_library(Devex::Tools ALIAS devex_tools)

target_sources(devex_tools
    PRIVATE
        src/tools/AnimationEditing.cpp
        src/tools/AnimationEditing.hpp
        src/tools/AnimationPanel.cpp
        src/tools/AnimationPlayerPanel.cpp
        src/tools/TimelineUi.cpp
        src/tools/TimelineUi.hpp
        src/tools/AnimatorPanel.cpp
        src/tools/AssetsPanel.cpp
        src/tools/FileCreation.cpp
        src/tools/AudioInspector.cpp
        src/tools/CommandHistory.cpp
        src/tools/CodeArea.cpp
        src/tools/LspProtocol.cpp
        src/tools/LanguageServer.cpp
        src/tools/CodeArea.hpp
        src/tools/CodeCompletion.cpp
        src/tools/CodeCompletion.hpp
        src/tools/CodeHighlight.cpp
        src/tools/CodeHighlight.hpp
        src/tools/CodeOutline.cpp
        src/tools/CodeOutline.hpp
        src/tools/CodePanel.cpp
        src/tools/ReleaseCheck.cpp
        src/tools/ScriptSettings.cpp
        src/tools/ScriptEditors.cpp
        src/tools/CreationCatalog.cpp
        src/tools/CreationCatalog.hpp
        src/tools/CreationDialog.cpp
        src/tools/Autosave.cpp
        src/tools/TextDocument.cpp
        src/tools/TextDocument.hpp
        src/tools/TextEditorPanel.cpp
        src/tools/ConsolePanel.cpp
        src/tools/CurveInspector.cpp
        src/tools/SpriteFramesInspector.cpp
        src/tools/SpriteSheetEditing.cpp
        src/tools/SpriteSheetEditing.hpp
        src/tools/SpritesPanel.cpp
        src/tools/TextureInspector.cpp
        src/tools/TerrainPainter.cpp
        src/tools/TileBrushes.cpp
        src/tools/TileBrushes.hpp
        src/tools/TilePainting.hpp
        src/tools/TilesPanel.cpp
        src/tools/TilePainter.cpp
        src/tools/TileAtlasPalette.cpp
        src/tools/TileAtlasPalette.hpp
        src/tools/TilesetInspector.cpp
        src/tools/TileCollisionEditor.cpp
        src/tools/TileCollisionEditor.hpp
        src/tools/TranslationsPanel.cpp
        src/tools/EditorCamera.cpp
        src/tools/EditorCamera.hpp
        src/tools/EditorDock.cpp
        src/tools/EditorDock.hpp
        src/tools/EditorFrame.hpp
        src/tools/EditorHosts.cpp
        src/tools/EditorHosts.hpp
        src/tools/EditorInput.cpp
        src/tools/EditorInput.hpp
        src/tools/EditorLayer.cpp
        src/tools/EditorMenus.cpp
        src/tools/EditorModal.cpp
        src/tools/EditorModal.hpp
        src/tools/EditorOverlay.cpp
        src/tools/EditorSession.cpp
        src/tools/EditorUi.cpp
        src/tools/EditorUi.hpp
        src/tools/FileSearch.hpp
        src/tools/EditorView.cpp
        src/tools/EditorView.hpp
        src/tools/EntityEditing.cpp
        src/tools/EditorDialogs.cpp
        src/tools/ExportWindow.cpp
        src/tools/FormUi.cpp
        src/tools/NativeWindow.cpp
        src/tools/FormUi.hpp
        src/tools/Gizmo.cpp
        src/tools/Gizmo.hpp
        src/tools/HierarchyPanel.cpp
        src/tools/RemoteScenePanel.cpp
        src/tools/Icons.cpp
        src/tools/Icons.hpp
        src/tools/InputSettings.cpp
        src/tools/GlobalSettings.cpp
        src/tools/EditorLanguage.cpp
        src/tools/EditorLanguage.hpp
        src/tools/EditorTranslations.cpp
        src/tools/EditorTranslations.hpp
        src/tools/EditorTranslationsComponents.cpp
        src/tools/EditorTranslationsPanels.cpp
        src/tools/MixerSettings.cpp
        src/tools/PlayPlacement.cpp
        src/tools/Shortcuts.cpp
        src/tools/Shortcuts.hpp
        src/tools/AddonSettings.cpp
        src/tools/InspectorPages.cpp
        src/tools/InspectorPanel.cpp
        src/tools/InspectorUi.cpp
        src/tools/LogBuffer.cpp
        src/tools/InstanceParametersUi.cpp
        src/tools/NetworkFieldsUi.cpp
        src/tools/GridMapEditor.cpp
        src/tools/PathEditor.cpp
        src/tools/PointsEditor.cpp
        src/tools/MaterialInspector.cpp
        src/tools/GraphEditor.cpp
        src/tools/ShaderGraphPanel.cpp
        src/tools/ModelInspector.cpp
        src/tools/NavigationTools.cpp
        src/tools/CsgTools.cpp
        src/tools/LightingTools.cpp
        src/tools/ProjectList.cpp
        src/tools/ProjectList.hpp
        src/tools/ProfilerPanel.cpp
        src/tools/CreateProjectWindow.cpp
        src/tools/ProjectManager.cpp
        src/tools/SceneCommands.cpp
        src/tools/SceneTabs.cpp
        src/tools/Selection.cpp
        src/tools/Selection.hpp
        src/tools/SceneTabs.hpp
        src/tools/SettingsUi.hpp
        src/tools/SettingsWindows.cpp
        src/tools/StatisticsPanel.cpp
        src/tools/Theme.cpp
        src/tools/Theme.hpp
        src/tools/ViewportSettings.cpp
        src/tools/ViewportSettings.hpp
        src/tools/WebServer.cpp
        src/tools/ToolsOverlay.cpp
        src/tools/ToolsState.hpp
        src/tools/TwoDScreen.cpp
        src/tools/TwoDScreen.hpp
        src/tools/ViewportHeader.cpp
        src/tools/ViewportOverlay.cpp
        src/tools/ViewportPanel.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/tools/CommandHistory.hpp
            include/devex/tools/LogBuffer.hpp
            include/devex/tools/SceneCommands.hpp
            include/devex/tools/ReleaseCheck.hpp
            include/devex/tools/WebServer.hpp
            include/devex/tools/ToolsOverlay.hpp
)

target_link_libraries(devex_tools
    PRIVATE nlohmann_json::nlohmann_json
    PUBLIC
        Devex::Ui
        Devex::Animation
        Devex::AssetImport
        Devex::Audio
        Devex::Core
        Devex::Particles
        Devex::Navigation
        Devex::Physics2D
        Devex::Platform
        Devex::Render
        Devex::Scene
        Devex::Serialization
    PRIVATE
        plutosvg::plutosvg
)
if(WIN32)
    # The server of Run in Browser.
    target_link_libraries(devex_tools PRIVATE ws2_32)
endif()
# The fonts and icons of the tools, loaded at runtime from resources/ next to the executables.
add_dependencies(devex_tools devex_resources)
set_target_properties(devex_tools PROPERTIES
    EXPORT_NAME Tools
    FOLDER "Engine"
)
devex_set_warnings(devex_tools)

# Runtime: application lifecycle, the main loop and the scene to renderer bridge.
add_library(devex_runtime OBJECT)
add_library(Devex::Runtime ALIAS devex_runtime)

target_sources(devex_runtime
    PRIVATE
        src/runtime/Application.cpp
        src/runtime/EditorPlay.cpp
        src/runtime/RemoteInspection.cpp
        src/runtime/GameArchive.cpp
        src/runtime/EditorPlay.hpp
        src/runtime/GlobalScenes.cpp
        src/runtime/GlobalScenes.hpp
        src/runtime/AssetManager.cpp
        src/runtime/DisplayStretch.cpp
        src/runtime/FixedTimestep.cpp
        src/runtime/Game.cpp
        src/runtime/GameCodeBuilder.cpp
        src/runtime/GameCodeBuilder.hpp
        src/runtime/AndroidExport.cpp
        src/runtime/GameExport.cpp
        src/runtime/GameModule.cpp
        src/runtime/TilePrefabs.cpp
        src/runtime/CsgWorld.cpp
        src/runtime/GridWorld.cpp
        src/runtime/NetworkReplication.cpp
        src/runtime/PathFollowers.cpp
        src/runtime/Cameras2D.cpp
        src/runtime/ComponentViews.cpp
        src/runtime/Coroutine.cpp
        src/runtime/InputActions.cpp
        src/runtime/PlayerSettings.cpp
        src/runtime/SaveGames.cpp
        src/runtime/ManagedCodeBuilder.cpp
        src/runtime/ManagedCodeBuilder.hpp
        src/runtime/ManagedGame.cpp
        src/runtime/ManagedGame.hpp
        src/runtime/SceneExtraction.cpp
        src/runtime/CrashMessage.cpp
        src/runtime/SystemReport.cpp
        src/runtime/TerrainQueries.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/devex/runtime/Application.hpp
            include/devex/runtime/AssetManager.hpp
            include/devex/runtime/Coroutine.hpp
            include/devex/runtime/DisplayStretch.hpp
            include/devex/runtime/FixedTimestep.hpp
            include/devex/runtime/Game.hpp
            include/devex/runtime/TilePrefabs.hpp
            include/devex/runtime/CsgWorld.hpp
            include/devex/runtime/GridWorld.hpp
            include/devex/runtime/NetworkReplication.hpp
            include/devex/runtime/PathFollowers.hpp
            include/devex/runtime/Cameras2D.hpp
            include/devex/runtime/GameExport.hpp
            include/devex/runtime/GameModule.hpp
            include/devex/runtime/InputActions.hpp
            include/devex/runtime/PlayerSettings.hpp
            include/devex/runtime/SaveGames.hpp
            include/devex/runtime/SceneExtraction.hpp
)

target_link_libraries(devex_runtime
    PUBLIC
        Devex::Animation
        Devex::AssetImport
        Devex::Audio
        Devex::Core
        Devex::Particles
        Devex::Physics
        Devex::Navigation
        Devex::Net
        Devex::Csg
        Devex::Physics2D
        Devex::Platform
        Devex::Render
        Devex::Scene
    PRIVATE
        Devex::Tools
)
set_target_properties(devex_runtime PROPERTIES
    EXPORT_NAME Runtime
    FOLDER "Engine"
)
devex_set_warnings(devex_runtime)

# Engine: every module in one shared library. Its symbols are all exported, so that game modules
# use the same C++ API as the editor. They must be built with the same compiler and options.
# WebAssembly has no shared libraries to speak of: a game for the web links the engine whole.
if(EMSCRIPTEN)
    add_library(devex_engine STATIC src/EngineLibrary.cpp)
else()
    add_library(devex_engine SHARED src/EngineLibrary.cpp)
endif()
add_library(Devex::Engine ALIAS devex_engine)
target_link_libraries(devex_engine
    PUBLIC
        devex_animation
        devex_asset
        devex_asset_import
        devex_audio
        devex_core
        devex_math
        devex_particles
        devex_physics
        devex_navigation
        devex_net
        devex_csg
        devex_physics2d
        devex_platform
        devex_reflection
        devex_render
        devex_runtime
        devex_scene
        devex_serialization
        devex_tools
        devex_ui
)
if(ANDROID)
    # The log goes to logcat.
    target_link_libraries(devex_engine PRIVATE log)
endif()
set_target_properties(devex_engine PROPERTIES
    OUTPUT_NAME "devex-engine"
    EXPORT_NAME Engine
    FOLDER "Engine"
)
# The library shares what its headers mark DEVEX_API (devex/core/Export.hpp), which its parts
# export while they are built; everything else imports it.
foreach(part IN ITEMS devex_animation devex_asset devex_asset_import devex_audio devex_core
                      devex_particles devex_physics devex_navigation devex_net devex_csg devex_physics2d devex_platform
                      devex_reflection devex_render devex_runtime devex_scene devex_serialization
                      devex_tools devex_ui)
    target_compile_definitions(${part} PRIVATE DEVEX_BUILDING_ENGINE)
endforeach()
target_compile_definitions(devex_engine PRIVATE DEVEX_BUILDING_ENGINE)
devex_set_warnings(devex_engine)

# The package that game modules find: cmake/DevexConfig.cmake in the build folder, next to bin/.
get_filename_component(DEVEX_CXX_COMPILER_NAME "${CMAKE_CXX_COMPILER}" NAME)
configure_file("${PROJECT_SOURCE_DIR}/cmake/DevexGameConfig.cmake.in"
    "${CMAKE_BINARY_DIR}/cmake/DevexConfig.cmake.in" @ONLY)
file(GENERATE
    OUTPUT "${CMAKE_BINARY_DIR}/cmake/DevexConfig.cmake"
    INPUT "${CMAKE_BINARY_DIR}/cmake/DevexConfig.cmake.in"
)
# The same package in an installed engine, whose paths follow the place of the file (DevexInstall).
if(WIN32)
    set(DEVEX_PACKAGE_LIBRARY "bin/$<TARGET_FILE_NAME:devex_engine>")
else()
    set(DEVEX_PACKAGE_LIBRARY "lib/$<TARGET_FILE_NAME:devex_engine>")
endif()
set(DEVEX_PACKAGE_IMPORT_LIBRARY "lib/$<TARGET_LINKER_FILE_NAME:devex_engine>")
configure_file("${PROJECT_SOURCE_DIR}/cmake/DevexPackageConfig.cmake.in"
    "${CMAKE_BINARY_DIR}/package/DevexConfig.cmake.in" @ONLY)
file(GENERATE
    OUTPUT "${CMAKE_BINARY_DIR}/package/DevexConfig.cmake"
    INPUT "${CMAKE_BINARY_DIR}/package/DevexConfig.cmake.in"
)
