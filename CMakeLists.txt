#-------------------------------------------------------------------------------------------------------------------------------------------------------------------------
# This file is a part of: Breach Engine
# https://github.com/inanevin/breach
# 
# Author: Inan Evin
# http://www.inanevin.com
# 
# Copyright (c) [2025-] [Inan Evin]
# 
# Breach is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, version 3 of the License.
#
# Breach is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with Breach. If not, see <https://www.gnu.org/licenses/>.
#
# As an additional permission under section 7 of GPLv3, the copyright
# holders grant the Breach Game Linking Exception, version 1.0,
# in GAME-LINKING-EXCEPTION.md.
#-------------------------------------------------------------------------------------------------------------------------------------------------------------------------

cmake_minimum_required(VERSION 4.0)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "15.0" CACHE STRING "Minimum macOS deployment version" FORCE)
    set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "macOS target architecture" FORCE)
    set(CMAKE_XCODE_ATTRIBUTE_CLANG_ENABLE_OBJC_ARC "YES")
    set(CMAKE_XCODE_ATTRIBUTE_GCC_ENABLE_CPP_RTTI "NO")
    project(breach LANGUAGES C CXX OBJCXX)
else()
    project(breach)
endif()

set(CMAKE_CONFIGURATION_TYPES "Debug;Release;Profile;" CACHE STRING "" FORCE)

foreach(LANG C CXX)
    set(CMAKE_${LANG}_FLAGS_PROFILE "${CMAKE_${LANG}_FLAGS_RELEASE}" CACHE STRING "" FORCE)
endforeach()

if(APPLE)
    set(CMAKE_OBJCXX_FLAGS_PROFILE "${CMAKE_OBJCXX_FLAGS_RELEASE}" CACHE STRING "" FORCE)
endif()

foreach(LINKER EXE SHARED MODULE STATIC)
    set(CMAKE_${LINKER}_LINKER_FLAGS_PROFILE "${CMAKE_${LINKER}_LINKER_FLAGS_RELEASE}" CACHE STRING "" FORCE)
endforeach()

if(WIN32)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
elseif(APPLE)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
endif()

find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/utils/build_info.py"
        --ensure --cmake-output "${CMAKE_BINARY_DIR}/packaging/build_info.cmake"
    COMMAND_ERROR_IS_FATAL ANY
    OUTPUT_QUIET
)
include("${CMAKE_BINARY_DIR}/packaging/build_info.cmake")

# ------------- TARGETS -------------

add_subdirectory(breach_core)
add_subdirectory(breach_game)
add_subdirectory(breach_editor)
add_subdirectory(breach_mcp)
add_subdirectory(breach_editor_launcher)
include(assets/packaging/packaging.cmake)

set_property(GLOBAL PROPERTY USE_FOLDERS ON)
set_property(GLOBAL PROPERTY PREDEFINED_TARGETS_FOLDER "CustomTargets")
set_property(DIRECTORY ${CMAKE_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT breach_editor_launcher)
