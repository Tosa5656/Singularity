cmake_minimum_required(VERSION 3.25)

project(SingularityLib VERSION 0.5.4 LANGUAGES C CXX)

configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/include/singularity_info.h.in"
        "${CMAKE_CURRENT_BINARY_DIR}/include/singularity_info.h"
)

option(SINGULARITY_ENABLE_OPENGL "Enable OpenGL backend" ON)
option(SINGULARITY_ENABLE_VULKAN "Enable Vulkan backend" ON)
option(SINGULARITY_ENABLE_DEBUG "Enable the debug UI and resource hot reload in Debug builds" ON)

set(LIBRARY_SOURCES src/graphics/window.cpp
        src/graphics/texture.cpp
        src/graphics/rendertarget.cpp
        src/graphics/scene_render.cpp
        src/scene/gameobject.cpp
        src/scene/scene.cpp
        src/components/component.cpp
        src/components/transform.cpp
        src/components/camera.cpp
        src/components/light.cpp
        src/components/material.cpp
        src/components/mesh.cpp
        src/components/meshrenderer.cpp
        src/components/audiosource.cpp
        src/components/audiolistener.cpp
        src/utils/input.cpp
        src/utils/resources.cpp
        src/utils/logger.cpp
        src/serialization/value.cpp
        src/serialization/scene_serializer.cpp
        src/core/time.cpp
        src/core/engine_loop.cpp
        src/core/application.cpp
        src/core/id.cpp
        src/reflection/type_registry.cpp
        src/audio/audio.cpp
        src/audio/audio_clip.cpp)
set(LIBRARY_OPENGL_SOURCES src/graphics/opengl/opengl.cpp
        src/graphics/opengl/shaders.cpp
        src/graphics/opengl/buffer.cpp
        src/graphics/opengl/vertices.cpp
        src/graphics/opengl/indices.cpp
        src/graphics/opengl/uniforms.cpp
        src/graphics/opengl/rendertarget.cpp
        src/graphics/opengl/texture.cpp)
set(LIBRARY_VULKAN_SOURCES src/graphics/vulkan/vertices.cpp
        src/graphics/vulkan/vulkan.cpp
        src/graphics/vulkan/instance.cpp
        src/graphics/vulkan/devices.cpp
        src/graphics/vulkan/surface.cpp
        src/graphics/vulkan/swapchain.cpp
        src/graphics/vulkan/depth_buffer.cpp
        src/graphics/vulkan/shader.cpp
        src/graphics/vulkan/graphics_pipeline.cpp
        src/graphics/vulkan/command_buffer.cpp
        src/graphics/vulkan/sync.cpp
        src/graphics/vulkan/buffer.cpp
        src/graphics/vulkan/indices.cpp
        src/graphics/vulkan/uniforms.cpp
        src/graphics/vulkan/rendertarget.cpp
        src/graphics/vulkan/texture.cpp)

include(GenerateExportHeader)

add_library(SingularityLib SHARED ${LIBRARY_SOURCES} src/stb_image.cpp src/stb_vorbis_impl.c src/dr_mp3.cpp src/dr_wav.cpp)
singularity_enable_warnings(SingularityLib)

if(SINGULARITY_ENABLE_DEBUG)
    message("Debug UI enabled for Debug builds")
    target_compile_definitions(SingularityLib PUBLIC $<$<CONFIG:Debug>:SINGULARITY_ENABLE_DEBUG>)
    target_sources(SingularityLib PRIVATE
        $<$<CONFIG:Debug>:src/debug/debug.cpp>
        $<$<CONFIG:Debug>:src/debug/property_editor.cpp>)
else()
    message("Debug UI disabled")
endif()

generate_export_header(SingularityLib
    EXPORT_MACRO_NAME SINGULARITY_EXPORT
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/include/singularitylib_export.h"
)

target_include_directories(SingularityLib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_BINARY_DIR}/include
)

set_target_properties(SingularityLib PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)

include(FetchContent)

FetchContent_Declare(
    SDL
    GIT_REPOSITORY https://github.com/libsdl-org/SDL
    GIT_TAG release-3.4.20
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(SDL)

FetchContent_Declare(
    glad
    GIT_REPOSITORY https://github.com/dav1dde/glad
    GIT_TAG glad2
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR cmake
)
FetchContent_MakeAvailable(glad)

FetchContent_Declare(
        glm
        GIT_REPOSITORY https://github.com/g-truc/glm
        GIT_TAG master
        GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(glm)

FetchContent_Declare(
        json
        GIT_REPOSITORY https://github.com/nlohmann/json
        GIT_TAG develop
        GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(json)

FetchContent_Declare(
        imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG        docking
        GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(imgui)

add_library(imgui STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_demo.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
)

if(WIN32)
    target_compile_definitions(imgui PRIVATE "IMGUI_API=__declspec(dllexport)")
    target_compile_definitions(SingularityLib PRIVATE "IMGUI_API=__declspec(dllexport)")
endif()

target_include_directories(imgui PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
)

target_link_libraries(imgui PUBLIC SDL3::SDL3)

set(ALSOFT_UTILS OFF CACHE BOOL "" FORCE)
set(ALSOFT_EXAMPLES OFF CACHE BOOL "" FORCE)
set(ALSOFT_TESTS OFF CACHE BOOL "" FORCE)
set(ALSOFT_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
        OpenAL
        GIT_REPOSITORY https://github.com/kcat/openal-soft
        GIT_TAG master
        GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(OpenAL)

if(SINGULARITY_ENABLE_OPENGL)
    message("OpenGL enabled to compile")
    target_compile_definitions(SingularityLib PUBLIC SINGULARITY_ENABLE_OPENGL)
    glad_add_library(glad_gl_46 STATIC REPRODUCIBLE LOADER API gl:core=4.6)
    target_sources(SingularityLib PRIVATE ${LIBRARY_OPENGL_SOURCES})
    target_link_libraries(SingularityLib PUBLIC glad_gl_46)

    target_sources(imgui PRIVATE ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
    target_link_libraries(imgui PUBLIC glad_gl_46)
else()
    message("OpenGL disabled to compile")
endif()

if(SINGULARITY_ENABLE_VULKAN)
    message("Vulkan enabled to compile")

    FetchContent_Declare(
            VulkanHeaders
            GIT_REPOSITORY https://github.com/KhronosGroup/vulkan-headers
            GIT_TAG master
            GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(VulkanHeaders)

    FetchContent_Declare(
            volk
            GIT_REPOSITORY https://github.com/zeux/volk
            GIT_TAG master
            GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(volk)

    FetchContent_Declare(
            vma
            SYSTEM
            GIT_REPOSITORY https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator
            GIT_TAG master
            GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(vma)

    target_compile_definitions(SingularityLib PUBLIC SINGULARITY_ENABLE_VULKAN VK_NO_PROTOTYPES VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS)
    target_sources(SingularityLib PRIVATE ${LIBRARY_VULKAN_SOURCES})

    target_link_libraries(SingularityLib PUBLIC volk GPUOpen::VulkanMemoryAllocator Vulkan::Headers)

    target_sources(imgui PRIVATE ${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp)
    target_compile_definitions(imgui PUBLIC IMGUI_IMPL_VULKAN_NO_PROTOTYPES)
    target_link_libraries(imgui PUBLIC volk Vulkan::Headers)
else()
    message("Vulkan disabled to compile")
endif()

target_link_libraries(SingularityLib PUBLIC SDL3::SDL3 glm::glm nlohmann_json::nlohmann_json imgui OpenAL::OpenAL)

set(SINGULARITY_AUDIO_CONFIG_TARGET Singularity_copy_audio_config)

add_custom_target(${SINGULARITY_AUDIO_CONFIG_TARGET} ALL
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/config/alsoft.conf"
            "${CMAKE_SOURCE_DIR}/bin/alsoft.conf"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/config/alsoft.conf"
            "${CMAKE_SOURCE_DIR}/bin/alsoft.ini"
        COMMENT "Copying OpenAL Soft configuration to bin"
        VERBATIM
)

add_dependencies(SingularityLib ${SINGULARITY_AUDIO_CONFIG_TARGET})

if(MINGW)
    get_filename_component(SINGULARITY_MINGW_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)

    set(SINGULARITY_RUNTIME_DLLS)
    foreach(runtime_dll libstdc++-6.dll libgcc_s_seh-1.dll libwinpthread-1.dll)
        if(EXISTS "${SINGULARITY_MINGW_BIN_DIR}/${runtime_dll}")
            list(APPEND SINGULARITY_RUNTIME_DLLS "${SINGULARITY_MINGW_BIN_DIR}/${runtime_dll}")
        endif()
    endforeach()

    if(SINGULARITY_RUNTIME_DLLS)
        add_custom_target(Singularity_copy_runtime ALL
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    ${SINGULARITY_RUNTIME_DLLS}
                    "${CMAKE_SOURCE_DIR}/bin"
                COMMENT "Copying MinGW runtime DLLs to bin"
                VERBATIM
        )
    endif()
endif()