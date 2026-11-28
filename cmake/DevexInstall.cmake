# What `cmake --install <build> --prefix <folder>` writes: an engine that works on its own, laid out as
# a build is, so that the editor builds game code and exports games from it as it does from a build.
#
#   bin/      the editor, the player, devex-bindgen and the libraries, with resources/, shaders/,
#             slang/ (the compiler of the projects' shaders), managed/ (the C# runtime) and, with
#             Visual C++ in Release, the C++ runtime beside the programs and in redist/ for exported
#             games
#   lib/      the engine library on Linux, its import library on Windows
#   include/  the headers of the engine and of GLM, which they use
#   cmake/    the package that game modules are built against, with paths taken from its own place
#
# The CI packs it for every push; nothing in it refers to the sources or to the build it came from.

# The libraries a program uses are compared with the excluded folders once their paths are normalized.
if(POLICY CMP0207)
    cmake_policy(SET CMP0207 NEW)
endif()

if(ANDROID)
    # An engine for exporting games to Android (platforms/android/<ABI> of an installed editor), laid out as an Android
    # build is: the Android project of the player, with the player and the C++ runtime of the NDK in its jniLibs; the
    # engine library in lib/, which the export puts beside them and the C++ of games links with; the licenses; and,
    # below, the headers and the package of game modules. --strip leaves out the debug symbols.
    install(TARGETS devex_engine LIBRARY DESTINATION lib)
    install(TARGETS devex_player LIBRARY DESTINATION "android/app/src/main/jniLibs/${ANDROID_ABI}")
    install(DIRECTORY "${CMAKE_BINARY_DIR}/android/" DESTINATION android
        PATTERN ".gradle" EXCLUDE
        PATTERN "build" EXCLUDE
        PATTERN "local.properties" EXCLUDE
        PATTERN "devex.properties" EXCLUDE
        PATTERN "libdevex-engine.so" EXCLUDE
        PATTERN "libmain.so" EXCLUDE)
    # The C++ runtime of the NDK comes with its symbols, which --strip takes off as it does for the targets.
    install(CODE "
        if(CMAKE_INSTALL_DO_STRIP)
            execute_process(COMMAND \"${CMAKE_STRIP}\" --strip-unneeded
                            \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/android/app/src/main/jniLibs/${ANDROID_ABI}/libc++_shared.so\")
        endif()")
    install(DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/licenses" DESTINATION bin)
else()
    # An editor for this computer: its programs, with the libraries they need, and what they read.
    set(_devex_programs devex_engine)
    foreach(program IN ITEMS devex_bindgen devex_editor devex_editor_console devex_player)
        if(TARGET ${program})
            list(APPEND _devex_programs ${program})
        endif()
    endforeach()

    if(WIN32)
        # The libraries vcpkg built, found beside the programs of the build; those of the system stay.
        install(TARGETS ${_devex_programs}
            RUNTIME_DEPENDENCY_SET devex_runtime_dependencies
            RUNTIME DESTINATION bin
            LIBRARY DESTINATION lib
            ARCHIVE DESTINATION lib
        )
        install(RUNTIME_DEPENDENCY_SET devex_runtime_dependencies
            DESTINATION bin
            DIRECTORIES "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}"
            PRE_EXCLUDE_REGEXES "^api-ms-" "^ext-ms-"
            POST_EXCLUDE_REGEXES "[/\\\\][Ss][Yy][Ss][Tt][Ee][Mm]32[/\\\\]" "[/\\\\][Ww][Ii][Nn][Dd][Oo][Ww][Ss][/\\\\]"
        )
    else()
        # vcpkg links its libraries into the engine on Linux: only the system's are left to find.
        install(TARGETS ${_devex_programs}
            RUNTIME DESTINATION bin
            LIBRARY DESTINATION lib
            ARCHIVE DESTINATION lib
        )
    endif()

    # The C++ runtime of Visual C++ (see the root CMakeLists.txt), beside the programs so that they start
    # on a machine without it, and in redist/ for the games exported from the installed engine.
    if(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS)
        install(FILES ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} DESTINATION bin)
        install(FILES ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} DESTINATION bin/redist)
    endif()

    install(DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/resources" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/shaders" DESTINATION bin)
    install(DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/licenses" DESTINATION bin)
    # slangc and its libraries, which the editor runs to compile the shaders of projects.
    install(DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/slang" DESTINATION bin USE_SOURCE_PERMISSIONS)
    if(TARGET devex_managed)
        install(DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/managed" DESTINATION bin)
    endif()
endif()

install(DIRECTORY "${PROJECT_SOURCE_DIR}/engine/include/devex" DESTINATION include)
# The engine found GLM in its own folder, where imported targets stay.
find_package(glm CONFIG REQUIRED)
get_target_property(_devex_glm_include glm::glm-header-only INTERFACE_INCLUDE_DIRECTORIES)
install(DIRECTORY "${_devex_glm_include}/glm" DESTINATION include)

install(FILES
    "${CMAKE_BINARY_DIR}/package/DevexConfig.cmake"
    "${PROJECT_SOURCE_DIR}/cmake/DevexGameModule.cmake"
    "${PROJECT_SOURCE_DIR}/cmake/DevexShowIncludes.cmake"
    DESTINATION cmake
)
install(FILES "${PROJECT_SOURCE_DIR}/cmake/tools/ShowIncludesLauncher.cpp" DESTINATION cmake/tools)
install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" "${PROJECT_SOURCE_DIR}/README.md" DESTINATION .)
