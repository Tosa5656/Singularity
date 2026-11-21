cmake_minimum_required(VERSION 3.25)

project(SingularityLib VERSION 0.0.1 LANGUAGES CXX)

set(LIBRARY_SOURCES src/singularity.cpp)

include(GenerateExportHeader)

add_library(SingularityLib ${LIBRARY_SOURCES})

generate_export_header(SingularityLib
    EXPORT_MACRO_NAME SINGULARITY_EXPORT
)

target_include_directories(SingularityLib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_BINARY_DIR}
)

set_target_properties(SingularityLib PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)