cmake_minimum_required(VERSION 3.28)

project(
    avernal-scene
    VERSION 0.1.0
    DESCRIPTION "Scene library for the Avernal game engine"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

include(FetchContent)

set(AVERNAL_CORE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../avernal-core")
set(AVERNAL_ECS_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../avernal-ecs")

if(NOT EXISTS "${AVERNAL_CORE_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "avernal-core not found at:\n"
        "  ${AVERNAL_CORE_SOURCE_DIR}\n"
        "Place avernal-core as a sibling of this project, or set "
        "FETCHCONTENT_SOURCE_DIR_AVERNAL_CORE.")
endif()

if(NOT EXISTS "${AVERNAL_ECS_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "avernal-ecs not found at:\n"
        "  ${AVERNAL_ECS_SOURCE_DIR}\n"
        "Place avernal-ecs as a sibling of this project, or set "
        "FETCHCONTENT_SOURCE_DIR_AVERNAL_ECS.")
endif()

FetchContent_Declare(
    avernal_core
    SOURCE_DIR "${AVERNAL_CORE_SOURCE_DIR}"
    EXCLUDE_FROM_ALL
)

FetchContent_Declare(
    avernal_ecs
    SOURCE_DIR "${AVERNAL_ECS_SOURCE_DIR}"
    EXCLUDE_FROM_ALL
)

set(AVERNAL_CORE_BUILD_DEMO OFF)
set(AVERNAL_ECS_BUILD_DEMO OFF)

FetchContent_MakeAvailable(avernal_core avernal_ecs)

add_library(avernal-scene)
add_library(avernal::scene ALIAS avernal-scene)

target_sources(
    avernal-scene
    PRIVATE
        src/scene.cpp
        src/avscene.cpp
        src/avprefab.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/avernal/scene/scene.hpp
            include/avernal/scene/name.hpp
            include/avernal/scene/transform.hpp
            include/avernal/scene/camera.hpp
            include/avernal/scene/mesh_renderer.hpp
            include/avernal/scene/spin.hpp
            include/avernal/scene/bob.hpp
            include/avernal/scene/prefab_instance.hpp
            include/avernal/scene/avscene.hpp
            include/avernal/scene/avprefab.hpp
)

target_link_libraries(avernal-scene PUBLIC avernal::ecs)
target_compile_features(avernal-scene PUBLIC cxx_std_23)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(avernal-scene PRIVATE -Wall -Wextra -Wpedantic)
elseif(MSVC)
    target_compile_options(avernal-scene PRIVATE /W4)
endif()

option(AVERNAL_SCENE_BUILD_DEMO "Build the Avernal Scene demo executable" ON)

if(AVERNAL_SCENE_BUILD_DEMO)
    add_executable(avernal-scene-demo apps/demo/main.cpp)
    target_link_libraries(avernal-scene-demo PRIVATE avernal::scene)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(avernal-scene-demo PRIVATE -Wall -Wextra -Wpedantic)
    elseif(MSVC)
        target_compile_options(avernal-scene-demo PRIVATE /W4)
    endif()
endif()

if(PROJECT_IS_TOP_LEVEL)
    option(AVERNAL_SCENE_BUILD_TESTS "Build Avernal Scene unit tests" ON)
else()
    option(AVERNAL_SCENE_BUILD_TESTS "Build Avernal Scene unit tests" OFF)
endif()

if(AVERNAL_SCENE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
