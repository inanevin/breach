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

set(BRC_EDITOR_TARGET breach_editor)
set(BRC_CORE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../breach_core)
include(${BRC_CORE_DIR}/cmake/compile_definitions.cmake)

file(GLOB SOURCES
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/assets/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/assets/*/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/blockout/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/commands/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/mcp/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/plugin/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/world/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/ui/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/ui/notification/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/ui/panels/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/ui/panels/*/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/ui/widgets/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/ui/widgets/*/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/ui/docking/*.cpp
)

file(GLOB HEADERS
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/assets/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/assets/*/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/blockout/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/commands/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/mcp/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/plugin/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/world/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/ui/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/ui/notification/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/ui/panels/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/ui/panels/*/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/ui/widgets/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/ui/widgets/*/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/ui/docking/*.hpp
)

add_library(${BRC_EDITOR_TARGET} SHARED)

target_compile_definitions(${BRC_EDITOR_TARGET}
    PUBLIC BRC_EDITOR_SHARED
    PRIVATE BRC_EDITOR_BUILDING
)

target_sources(${BRC_EDITOR_TARGET} PRIVATE
    ${SOURCES}
    ${HEADERS}
    ${BRC_CORE_DIR}/src/brc/core/memory/memory_operators.cpp
)
target_include_directories(${BRC_EDITOR_TARGET} PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc
)
target_link_libraries(${BRC_EDITOR_TARGET} PUBLIC breach_core)

target_precompile_headers(${BRC_EDITOR_TARGET} PRIVATE
    "$<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/src/brc/editor/editor_pch.hpp>"
)

if(APPLE)
    target_link_libraries(${BRC_EDITOR_TARGET} PRIVATE "-framework CoreServices")
    set_target_properties(${BRC_EDITOR_TARGET} PROPERTIES
        INSTALL_NAME_DIR "@rpath"
        BUILD_WITH_INSTALL_RPATH ON
        INSTALL_RPATH "@loader_path;@executable_path;@executable_path/../Frameworks"
    )
endif()

set_target_properties(${BRC_EDITOR_TARGET} PROPERTIES FOLDER "breach")
include(${BRC_CORE_DIR}/cmake/common_functions.cmake)
brc_group_sources(HEADERS SOURCES)
brc_group_generated(${BRC_EDITOR_TARGET})
