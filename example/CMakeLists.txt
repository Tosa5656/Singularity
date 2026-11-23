cmake_minimum_required(VERSION 3.25)

project(ExampleGame VERSION 0.0.1 LANGUAGES C CXX)

set(GAME_SOURCES src/main.cpp)

add_executable(ExampleGame ${GAME_SOURCES})

target_link_libraries(ExampleGame PUBLIC SingularityLib)