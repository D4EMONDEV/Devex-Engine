# Generates the C# views of the engine's components for Devex.Managed, and the reference of the components.
add_executable(devex_bindgen
    main.cpp
    ComponentReference.cpp
    ComponentReference.hpp
)
target_link_libraries(devex_bindgen PRIVATE Devex::Engine)
# The catalog of the Add Component window, which sorts and describes the components of the reference.
target_include_directories(devex_bindgen PRIVATE "${PROJECT_SOURCE_DIR}/engine/src")
set_target_properties(devex_bindgen PROPERTIES
    OUTPUT_NAME "devex-bindgen"
    FOLDER "Tools"
)
devex_set_warnings(devex_bindgen)
