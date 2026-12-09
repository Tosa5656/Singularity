cmake_minimum_required(VERSION 3.25)

project(ExampleGame VERSION 0.3.4 LANGUAGES C CXX)

set(GAME_SOURCES src/main.cpp)

add_executable(ExampleGame ${GAME_SOURCES})
singularity_enable_warnings(ExampleGame)

if(WIN32)
    target_compile_definitions(ExampleGame PRIVATE "IMGUI_API=__declspec(dllimport)")
endif()

include_directories(include/)
target_link_libraries(ExampleGame PUBLIC SingularityLib)

find_program(SLANGC_EXECUTABLE slangc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{SLANG_DIR}/bin")
if(NOT SLANGC_EXECUTABLE)
    message(FATAL_ERROR "Compiler slangc not found! Check PATH.")
endif()

find_program(SPIRV_CROSS_EXECUTABLE spirv-cross HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{SLANG_DIR}/bin")
if(NOT SPIRV_CROSS_EXECUTABLE)
    message(FATAL_ERROR "spirv-cross not found! Check PATH or VULKAN_SDK.")
endif()

function(compile_shaders)
    set(options "")
    set(oneValueArgs TARGET_NAME OUTPUT_DIR GLSL_OUTPUT_DIR GLSL_VERSION)
    set(multiValueArgs SHADERS INCLUDE_DIRS EXTRA_ARGS SPIRV_CROSS_ARGS STAGES)
    cmake_parse_arguments(SLANG "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    if(NOT SLANG_GLSL_VERSION)
        set(SLANG_GLSL_VERSION "330")
    endif()

    file(MAKE_DIRECTORY ${SLANG_OUTPUT_DIR})
    if(SLANG_GLSL_OUTPUT_DIR)
        file(MAKE_DIRECTORY ${SLANG_GLSL_OUTPUT_DIR})
    endif()

    set(INCLUDE_FLAGS "")
    foreach(DIR ${SLANG_INCLUDE_DIRS})
        list(APPEND INCLUDE_FLAGS "-I${DIR}")
    endforeach()

    set(COMPILED_FILES "")

    foreach(SHADER_SOURCE ${SLANG_SHADERS})
        get_filename_component(SHADER_NAME ${SHADER_SOURCE} NAME_WE)
        get_filename_component(SHADER_ABS_PATH ${SHADER_SOURCE} ABSOLUTE)

        set(OUTPUT_SPV "${SLANG_OUTPUT_DIR}/${SHADER_NAME}.spv")
        set(DEP_FILE "${SLANG_OUTPUT_DIR}/${SHADER_NAME}.d")

        add_custom_command(
                OUTPUT ${OUTPUT_SPV}
                COMMAND ${SLANGC_EXECUTABLE}
                ${SHADER_ABS_PATH}
                -target spirv
                -emit-spirv-directly
                ${INCLUDE_FLAGS}
                ${SLANG_EXTRA_ARGS}
                -depfile ${DEP_FILE}
                -o ${OUTPUT_SPV}
                DEPENDS ${SHADER_ABS_PATH}
                DEPFILE ${DEP_FILE}
                COMMENT "Compiling Slang to SPIR-V: ${SHADER_NAME}.slang -> ${SHADER_NAME}.spv"
                VERBATIM
        )
        list(APPEND COMPILED_FILES ${OUTPUT_SPV})

        if(SLANG_GLSL_OUTPUT_DIR)
            foreach(STAGE_PAIR ${SLANG_STAGES})
                string(REPLACE ":" ";" PAIR_LIST ${STAGE_PAIR})
                list(GET PAIR_LIST 0 STAGE_TYPE)
                list(GET PAIR_LIST 1 ENTRY_NAME)

                if(STAGE_TYPE STREQUAL "vertex")
                    set(EXT "vert")
                    set(SC_STAGE "vert")
                elseif(STAGE_TYPE STREQUAL "fragment")
                    set(EXT "frag")
                    set(SC_STAGE "frag")
                elseif(STAGE_TYPE STREQUAL "compute")
                    set(EXT "comp")
                    set(SC_STAGE "comp")
                else()
                    set(EXT "${STAGE_TYPE}")
                    set(SC_STAGE "${STAGE_TYPE}")
                endif()

                set(OUTPUT_GLSL "${SLANG_GLSL_OUTPUT_DIR}/${SHADER_NAME}.${EXT}")

                add_custom_command(
                        OUTPUT ${OUTPUT_GLSL}
                        COMMAND ${SPIRV_CROSS_EXECUTABLE}
                        ${OUTPUT_SPV}
                        --entry ${ENTRY_NAME}
                        --stage ${SC_STAGE}
                        --version ${SLANG_GLSL_VERSION}
                        --no-es
                        ${SLANG_SPIRV_CROSS_ARGS}
                        --output ${OUTPUT_GLSL}
                        DEPENDS ${OUTPUT_SPV}
                        COMMENT "Transpiling ${STAGE_TYPE} (${ENTRY_NAME}) -> ${SHADER_NAME}.${EXT}"
                        VERBATIM
                )
                list(APPEND COMPILED_FILES ${OUTPUT_GLSL})
            endforeach()
        endif()
    endforeach()

    set(SHADER_TARGET_NAME "${SLANG_TARGET_NAME}_slang_shaders")
    add_custom_target(${SHADER_TARGET_NAME} DEPENDS ${COMPILED_FILES})
    add_dependencies(${SLANG_TARGET_NAME} ${SHADER_TARGET_NAME})
endfunction()

set(SHADER_PACK_BUILDER_TARGET ShaderPackBuilder)

add_executable(${SHADER_PACK_BUILDER_TARGET} tools/shader_pack_builder.cpp)
singularity_enable_warnings(${SHADER_PACK_BUILDER_TARGET})
target_link_libraries(${SHADER_PACK_BUILDER_TARGET} PRIVATE SingularityLib)

function(create_shader_pack)
    set(options "")
    set(oneValueArgs TARGET_NAME OUTPUT)
    set(multiValueArgs SOURCES)
    cmake_parse_arguments(SHADER_PACK "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    if(NOT SHADER_PACK_TARGET_NAME)
        message(FATAL_ERROR "create_shader_pack: TARGET_NAME is required")
    endif()
    if(NOT SHADER_PACK_OUTPUT)
        message(FATAL_ERROR "create_shader_pack: OUTPUT is required")
    endif()
    if(NOT SHADER_PACK_SOURCES)
        message(FATAL_ERROR "create_shader_pack: SOURCES is required")
    endif()

    set(PACK_ARGS "")
    set(PACK_DEPENDS "")

    foreach(SOURCE_DESCRIPTION ${SHADER_PACK_SOURCES})
        string(REPLACE "," ";" SOURCE_PARTS "${SOURCE_DESCRIPTION}")
        list(LENGTH SOURCE_PARTS SOURCE_PART_COUNT)
        if(NOT SOURCE_PART_COUNT EQUAL 4 AND NOT SOURCE_PART_COUNT EQUAL 5)
            message(FATAL_ERROR
                "create_shader_pack: SOURCES entries must be \"api,stage,format,file[,variant]\": ${SOURCE_DESCRIPTION}")
        endif()

        list(GET SOURCE_PARTS 0 SOURCE_API)
        list(GET SOURCE_PARTS 1 SOURCE_STAGE)
        list(GET SOURCE_PARTS 2 SOURCE_FORMAT)
        list(GET SOURCE_PARTS 3 SOURCE_FILE)

        list(APPEND PACK_ARGS "${SOURCE_API}" "${SOURCE_STAGE}" "${SOURCE_FORMAT}" "${SOURCE_FILE}")
        list(APPEND PACK_DEPENDS "${SOURCE_FILE}")

        if(SOURCE_PART_COUNT EQUAL 5)
            list(GET SOURCE_PARTS 4 SOURCE_VARIANT)
            list(APPEND PACK_ARGS "${SOURCE_VARIANT}")
        endif()
    endforeach()

    get_filename_component(PACK_OUTPUT_DIRECTORY "${SHADER_PACK_OUTPUT}" DIRECTORY)
    file(MAKE_DIRECTORY "${PACK_OUTPUT_DIRECTORY}")

    set(PACK_TARGET "${SHADER_PACK_TARGET_NAME}_shader_pack")

    add_custom_command(
            OUTPUT "${SHADER_PACK_OUTPUT}"
            COMMAND $<TARGET_FILE:${SHADER_PACK_BUILDER_TARGET}> "${SHADER_PACK_OUTPUT}" ${PACK_ARGS}
            DEPENDS ${PACK_DEPENDS} ${SHADER_PACK_BUILDER_TARGET}
            COMMENT "Creating shader pack: ${SHADER_PACK_OUTPUT}"
            VERBATIM
    )

    add_custom_target(${PACK_TARGET} DEPENDS "${SHADER_PACK_OUTPUT}")

    if(TARGET "${SHADER_PACK_TARGET_NAME}_slang_shaders")
        add_dependencies(${PACK_TARGET} "${SHADER_PACK_TARGET_NAME}_slang_shaders")
    endif()

    add_dependencies(${SHADER_PACK_TARGET_NAME} ${PACK_TARGET})
endfunction()


compile_shaders(
        TARGET_NAME ExampleGame
        OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders/vulkan"
        GLSL_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders/opengl"
        GLSL_VERSION 450
        EXTRA_ARGS
            -O3
            -matrix-layout-column-major
            -DSINGULARITY_MAX_LIGHTS=${SINGULARITY_MAX_LIGHTS}
        SHADERS
            shaders/shader.slang
        STAGES
            vertex:vertMain
            fragment:fragMain
)

create_shader_pack(
        TARGET_NAME ExampleGame
        OUTPUT "${CMAKE_SOURCE_DIR}/bin/shaders/shaders.spk"
        SOURCES
            "OpenGL,Vertex,Text,${CMAKE_CURRENT_BINARY_DIR}/shaders/opengl/shader.vert"
            "OpenGL,Fragment,Text,${CMAKE_CURRENT_BINARY_DIR}/shaders/opengl/shader.frag"
            "Vulkan,Vertex,Binary,${CMAKE_CURRENT_BINARY_DIR}/shaders/vulkan/shader.spv"
            "Vulkan,Fragment,Binary,${CMAKE_CURRENT_BINARY_DIR}/shaders/vulkan/shader.spv"
)

set(EXAMPLE_ASSETS_TARGET ExampleGame_copy_assets)

add_custom_target(${EXAMPLE_ASSETS_TARGET} ALL
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets"
            "${CMAKE_SOURCE_DIR}/bin/assets"
        COMMENT "Copying example assets to bin/assets"
        VERBATIM
)

add_dependencies(ExampleGame ${EXAMPLE_ASSETS_TARGET})