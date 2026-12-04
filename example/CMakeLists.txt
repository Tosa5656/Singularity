cmake_minimum_required(VERSION 3.25)

project(ExampleGame VERSION 0.0.1 LANGUAGES C CXX)

set(GAME_SOURCES src/main.cpp)

add_executable(ExampleGame ${GAME_SOURCES})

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


compile_shaders(
        TARGET_NAME ExampleGame
        OUTPUT_DIR "${CMAKE_SOURCE_DIR}/bin/shaders/vulkan"
        GLSL_OUTPUT_DIR "${CMAKE_SOURCE_DIR}/bin/shaders/opengl"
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

file(MAKE_DIRECTORY "${CMAKE_SOURCE_DIR}/bin/assets")
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/assets/" DESTINATION "${CMAKE_SOURCE_DIR}/bin/assets")