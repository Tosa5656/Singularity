cmake_minimum_required(VERSION 3.25)

project(ExampleGame VERSION 0.0.1 LANGUAGES C CXX)

set(GAME_SOURCES src/main.cpp)

add_executable(ExampleGame ${GAME_SOURCES})

target_link_libraries(ExampleGame PUBLIC SingularityLib)

find_program(SLANGC_EXECUTABLE slangc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{SLANG_DIR}/bin")

if(NOT SLANGC_EXECUTABLE)
    message(FATAL_ERROR "Compiler for slangc not founded! Check PATH.")
endif()

function(compile_shaders)
    set(options "")
    set(oneValueArgs TARGET_NAME OUTPUT_DIR)
    set(multiValueArgs SHADERS INCLUDE_DIRS EXTRA_ARGS)
    cmake_parse_arguments(SLANG "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    file(MAKE_DIRECTORY ${SLANG_OUTPUT_DIR})

    set(INCLUDE_FLAGS "")
    foreach(DIR ${SLANG_INCLUDE_DIRS})
        list(APPEND INCLUDE_FLAGS "-I${DIR}")
    endforeach()

    set(COMPILED_SPV_FILES "")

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
                COMMENT "Compiling Slang module to SPIR-V: ${SHADER_NAME}.slang -> ${SHADER_NAME}.spv"
                VERBATIM
        )

        list(APPEND COMPILED_SPV_FILES ${OUTPUT_SPV})
    endforeach()

    set(SHADER_TARGET_NAME "${SLANG_TARGET_NAME}_slang_shaders")
    add_custom_target(${SHADER_TARGET_NAME} DEPENDS ${COMPILED_SPV_FILES})
    add_dependencies(${SLANG_TARGET_NAME} ${SHADER_TARGET_NAME})
endfunction()

compile_shaders(
        TARGET_NAME ExampleGame
        OUTPUT_DIR "${CMAKE_SOURCE_DIR}/bin/shaders"
        EXTRA_ARGS -O3 -matrix-layout-column-major
        SHADERS
        shaders/shader.slang
)