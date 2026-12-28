cmake_minimum_required(VERSION 4.0)

# Project name is supplied by the Breach editor when configuring a game project.
set(BRC_GAME_PROJECT_NAME "breach_game" CACHE STRING "Editor project name")
project("${BRC_GAME_PROJECT_NAME}" LANGUAGES CXX)

find_package(Breach CONFIG REQUIRED)

# Automatically discover all C++ sources and headers in the project directory.
file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
)

add_library("${PROJECT_NAME}" SHARED)

# Files placed under editor/ are compiled only for editor builds and stripped from Packaged builds.
foreach(source IN LISTS GAME_SOURCES)
    file(RELATIVE_PATH relative_source "${CMAKE_CURRENT_SOURCE_DIR}" "${source}")

    if(relative_source MATCHES "^editor/")
        target_sources("${PROJECT_NAME}" PRIVATE "$<$<NOT:$<CONFIG:Packaged>>:${source}>")
    else()
        target_sources("${PROJECT_NAME}" PRIVATE "${source}")
    endif()
endforeach()

# Link Breach::editor and define BRC_EDITOR in non-Packaged builds so editor-only code can use #ifdef BRC_EDITOR.
target_link_libraries("${PROJECT_NAME}" PRIVATE Breach::core "$<$<NOT:$<CONFIG:Packaged>>:Breach::editor>")
target_compile_definitions("${PROJECT_NAME}" PRIVATE "$<$<NOT:$<CONFIG:Packaged>>:BRC_EDITOR>")
target_include_directories("${PROJECT_NAME}" PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
set_target_properties("${PROJECT_NAME}" PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${GAME_SOURCES})
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT "${PROJECT_NAME}")

# Route global new/delete inside the game plugin DLL through Breach's allocator.
set(_memory_operators "${Breach_DIR}/../include/brc/core/memory/memory_operators.cpp")
set_source_files_properties("${_memory_operators}" PROPERTIES HEADER_FILE_ONLY FALSE)
target_sources("${PROJECT_NAME}" PRIVATE "${_memory_operators}" "${Breach_DIR}/../src/game_plugin_entry.cpp")
