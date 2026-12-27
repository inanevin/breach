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

set(BRC_MCP_TARGET breach_mcp)
set(BRC_CORE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../breach_core)

file(GLOB_RECURSE MCP_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
)

file(GLOB_RECURSE MCP_HEADERS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.hpp
)

add_executable(${BRC_MCP_TARGET}
    ${MCP_HEADERS}
    ${MCP_SOURCES}
)

target_compile_features(${BRC_MCP_TARGET} PRIVATE cxx_std_23)

target_include_directories(${BRC_MCP_TARGET} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${BRC_CORE_DIR}/src/brc/core/vendor/nhlohmann
)

if(MSVC)
    target_compile_options(${BRC_MCP_TARGET} PRIVATE /W3 /utf-8)
endif()

include(${BRC_CORE_DIR}/cmake/common_functions.cmake)
set_target_properties(${BRC_MCP_TARGET} PROPERTIES FOLDER "breach")
brc_group_sources(MCP_HEADERS MCP_SOURCES)
brc_group_generated(${BRC_MCP_TARGET})
