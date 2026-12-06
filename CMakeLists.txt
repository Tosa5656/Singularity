cmake_minimum_required(VERSION 3.25)

project(Singularity VERSION 0.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SINGULARITY_ENABLE_WARNINGS "Enable compiler warnings for project targets" ON)

function(singularity_enable_warnings target)
    if(NOT SINGULARITY_ENABLE_WARNINGS)
        return()
    endif()
    if(MSVC OR CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/W4>")
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE
            "$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic>")
    endif()
endfunction()

set(SINGULARITY_MAX_LIGHTS 8 CACHE STRING "Maximum number of dynamic lights")
add_compile_definitions(SINGULARITY_MAX_LIGHTS=${SINGULARITY_MAX_LIGHTS})

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/lib)

option(SINGULARITY_BUILD_EDITOR "Build the Singularity Editor" OFF)
option(SINGULARITY_BUILD_EXAMPLE "Build the Singularity Example Game" ON)

add_subdirectory(engine)

if(SINGULARITY_BUILD_EDITOR)
    add_subdirectory(editor)
endif()

if(SINGULARITY_BUILD_EXAMPLE)
    add_subdirectory(example)
endif()
