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

set(BRC_EDITOR_LAUNCHER_TARGET breach_editor_launcher)
set(BRC_CORE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../breach_core)
include(${BRC_CORE_DIR}/cmake/compile_definitions.cmake)

if(WIN32)
    file(GLOB PLATFORM_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/win32/*.cpp
    )

    file(GLOB PLATFORM_HEADERS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/win32/*.hpp
    )

    add_executable(${BRC_EDITOR_LAUNCHER_TARGET} WIN32 src/platform/win32/breach_editor.rc)
elseif(APPLE)
    file(GLOB PLATFORM_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/osx/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/osx/*.mm
    )

    file(GLOB PLATFORM_HEADERS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/osx/*.hpp
    )

    set(MACOS_ICON "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/osx/AppIcon.icns")
    set_source_files_properties(${MACOS_ICON} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")

    add_executable(${BRC_EDITOR_LAUNCHER_TARGET} MACOSX_BUNDLE ${MACOS_ICON})
else()
    add_executable(${BRC_EDITOR_LAUNCHER_TARGET})
endif()

target_sources(${BRC_EDITOR_LAUNCHER_TARGET} PRIVATE
    ${PLATFORM_HEADERS}
    ${PLATFORM_SOURCES}
    ${BRC_CORE_DIR}/src/brc/core/memory/memory_operators.cpp
)



if(APPLE)
    target_link_libraries(${BRC_EDITOR_LAUNCHER_TARGET} PRIVATE "-framework Foundation")
    set_target_properties(${BRC_EDITOR_LAUNCHER_TARGET} PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/osx/Info.plist.in"
        BUILD_WITH_INSTALL_RPATH ON
        INSTALL_RPATH "@executable_path;@executable_path/../Frameworks"
    )
endif()

if(MSVC)
        set_property(TARGET ${BRC_EDITOR_LAUNCHER_TARGET} PROPERTY VS_DEBUGGER_WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIGURATION>/)
endif()
    
target_include_directories(${BRC_EDITOR_LAUNCHER_TARGET} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(${BRC_EDITOR_LAUNCHER_TARGET} PRIVATE breach_editor)

include(${BRC_CORE_DIR}/cmake/common_functions.cmake)
set_target_properties(${BRC_EDITOR_LAUNCHER_TARGET} PROPERTIES FOLDER "breach")
brc_group_sources(PLATFORM_HEADERS PLATFORM_SOURCES)
brc_group_generated(${BRC_EDITOR_LAUNCHER_TARGET})
