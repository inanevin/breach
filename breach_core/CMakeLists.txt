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


# ------------- COMPILE DEFINITIONS -------------

include(cmake/compile_definitions.cmake)

# ------------- DEPS -------------

add_subdirectory(deps/JoltPhysics-5.4.0/Build)
set_target_properties(Jolt PROPERTIES FOLDER "breach/dependencies")

add_subdirectory(deps/lz4-1.9.4)
set_target_properties(lz4 PROPERTIES FOLDER "breach/dependencies")

set(FT_DISABLE_ZLIB TRUE CACHE BOOL "" FORCE)
set(FT_DISABLE_BZIP2 TRUE CACHE BOOL "" FORCE)
set(FT_DISABLE_PNG TRUE CACHE BOOL "" FORCE)
set(FT_DISABLE_HARFBUZZ TRUE CACHE BOOL "" FORCE)
set(FT_DISABLE_BROTLI TRUE CACHE BOOL "" FORCE)
add_subdirectory(deps/freetype-2.14.3)
set_target_properties(freetype PROPERTIES FOLDER "breach/dependencies")

set(TRACY_ENABLE OFF CACHE BOOL "" FORCE)
set(TRACY_STATIC ON CACHE BOOL "" FORCE)
add_subdirectory(deps/tracy-0.13.1)
target_compile_definitions(TracyClient PUBLIC $<$<CONFIG:Debug,Profile>:TRACY_ENABLE> PRIVATE TRACY_EXPORTS)
set_target_properties(TracyClient PROPERTIES FOLDER "breach/dependencies")

add_subdirectory(deps/compressonator)

function(brc_add_meshoptimizer)
    set(MESHOPT_BUILD_DEMO OFF)
    set(MESHOPT_BUILD_GLTFPACK OFF)
    set(MESHOPT_BUILD_SHARED_LIBS OFF)
    set(MESHOPT_INSTALL OFF)

    if(MSVC)
        string(REGEX REPLACE "/RTC[^ ]*|/Od" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    endif()

    add_subdirectory(src/brc/core/vendor/meshoptimizer)
    target_compile_definitions(meshoptimizer PRIVATE NDEBUG)

    if(MSVC)
        target_compile_options(meshoptimizer PRIVATE /O2 /Ob2)
    else()
        target_compile_options(meshoptimizer PRIVATE -O3)
    endif()

    set_target_properties(meshoptimizer PROPERTIES MSVC_RUNTIME_CHECKS "" FOLDER "breach/dependencies")
endfunction()

brc_add_meshoptimizer()

if(MSVC)
    # Jolt uses signed zero for quaternion conjugation, which /fp:fast can discard.
    target_compile_options(Jolt PRIVATE /wd4865 /wd5045 /fp:precise)
endif()

# ------------- SOURCES -------------

file(GLOB SOURCES
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/audio/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/common/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/platform/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/math/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/io/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/data/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/memory/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/reflection/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/serialization/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/input/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/project/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/util/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/backend/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/common/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/world/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/world/render_pass/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/event_stream/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/proxy/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/resources/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/animation/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/engine/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/render/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/resources/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/plugin/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/world/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/world_renderer/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/stock_world_renderer/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/physics/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/project/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gui/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gui/widgets/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/ui/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/ui/vg/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/ui/layout/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/ui/input/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/ui/paint/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/app/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/brc_api.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/vendor/util/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/vendor/miniaudio/*.c
)

file(GLOB HEADERS
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/audio/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/common/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/platform/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/math/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/io/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/data/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/memory/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/input/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/util/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/backend/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/common/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/world/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/world/render_pass/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/event_stream/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/proxy/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gui/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gui/widgets/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/ui/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/ui/vg/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/ui/layout/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/ui/input/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/ui/paint/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/app/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/project/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/resources/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/animation/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/engine/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/render/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/resources/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/plugin/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/world/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/world_renderer/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/stock_world_renderer/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/reflection/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/serialization/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/physics/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/runtime/project/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/vendor/stb/*.h
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/vendor/moodycamel/*.h
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/vendor/nhlohmann/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/vendor/util/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/vendor/syoyo/*.h
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/vendor/miniaudio/*.h
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/vendor/delfrrr/*.hpp
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/vendor/um/*.h
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/vendor/um/*.inl
${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/brc_api.hpp
)

if(WIN32)
    file(GLOB PLATFORM_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/platform/win32/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/backend/dx12/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/backend/dx12/sdk/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/backend/dx12/sdk/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/backend/dx12/sdk/Residency/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/backend/dx12/sdk/Residency/*.c
    )

    list(FILTER PLATFORM_SOURCES EXCLUDE REGEX ".*/win32_window\\.cpp$")

    file(GLOB PLATFORM_HEADERS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/backend/dx12/*.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/backend/dx12/sdk/*.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/backend/dx12/sdk/*.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/backend/dx12/sdk/Residency/*.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/backend/dx12/sdk/Residency/*.h
    )
elseif(APPLE)
    file(GLOB PLATFORM_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/platform/osx/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/platform/osx/*.mm
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/backend/metal/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/backend/metal/*.mm
    )

    file(GLOB PLATFORM_HEADERS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/gfx/backend/metal/*.hpp
    )
endif()

set(BRC_CORE_TARGET breach_core)

add_library(${BRC_CORE_TARGET} SHARED)

target_compile_definitions(${BRC_CORE_TARGET}
    PUBLIC BRC_CORE_SHARED
    PRIVATE BRC_CORE_BUILDING TRACY_EXPORTS
    INTERFACE TRACY_IMPORTS
)

target_sources(${BRC_CORE_TARGET} PRIVATE
    ${SOURCES}
    ${HEADERS}
    ${PLATFORM_HEADERS}
    ${PLATFORM_SOURCES}
)

target_include_directories(${BRC_CORE_TARGET} PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/brc
)
target_include_directories(${BRC_CORE_TARGET} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/deps/phmap/include)
target_include_directories(${BRC_CORE_TARGET} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/deps/fidelityfx-1.1.4/include)

if(WIN32)
    include(${CMAKE_CURRENT_SOURCE_DIR}/deps/dxc/link.cmake)
    include(${CMAKE_CURRENT_SOURCE_DIR}/deps/pix/link.cmake)
    link_dxc(${BRC_CORE_TARGET})
    link_pix(${BRC_CORE_TARGET})

    target_link_libraries(${BRC_CORE_TARGET}
        PUBLIC d3d12.lib
        PUBLIC dxgi.lib
        PUBLIC dxguid.lib
        PUBLIC Dwmapi.lib
        PUBLIC Shcore.lib
        PUBLIC Winmm.lib
    )
elseif(APPLE)
    include(${CMAKE_CURRENT_SOURCE_DIR}/deps/dxc/link.cmake)
    include(${CMAKE_CURRENT_SOURCE_DIR}/deps/metal_shader_converter/link.cmake)
    link_dxc(${BRC_CORE_TARGET})
    link_metal_shader_converter(${BRC_CORE_TARGET})

    target_compile_definitions(${BRC_CORE_TARGET} PRIVATE MA_NO_RUNTIME_LINKING)
    target_link_libraries(${BRC_CORE_TARGET}
        PRIVATE
        "-framework Cocoa"
        "-framework Metal"
        "-framework QuartzCore"
        "-framework CoreFoundation"
        "-framework CoreGraphics"
        "-framework CoreServices"
        "-framework Carbon"
        "-framework CoreAudio"
        "-framework AudioToolbox"
        "-framework UniformTypeIdentifiers"
    )
    set_target_properties(${BRC_CORE_TARGET} PROPERTIES
        INSTALL_NAME_DIR "@rpath"
        BUILD_WITH_INSTALL_RPATH ON
        INSTALL_RPATH "@loader_path;@executable_path;@executable_path/../Frameworks"
    )
    add_custom_command(TARGET ${BRC_CORE_TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/deps/dxc/MacOS/lib/libdxcompiler.dylib"
            "${CMAKE_CURRENT_SOURCE_DIR}/deps/dxc/MacOS/lib/libdxil.dylib"
            "${CMAKE_CURRENT_SOURCE_DIR}/deps/metal_shader_converter/libmetalirconverter.dylib"
            "$<TARGET_FILE_DIR:${BRC_CORE_TARGET}>"
    )
endif()

target_link_libraries(${BRC_CORE_TARGET} PUBLIC Jolt lz4 freetype)
target_link_libraries(${BRC_CORE_TARGET} PUBLIC Tracy::TracyClient)
target_link_libraries(${BRC_CORE_TARGET} PRIVATE brc_compressonator)
target_link_libraries(${BRC_CORE_TARGET} PRIVATE meshoptimizer)

include(cmake/fidelityfx.cmake)

target_precompile_headers(${BRC_CORE_TARGET} PRIVATE
    "$<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/src/brc/core/common/pch.hpp>"
)

set_target_properties(${BRC_CORE_TARGET} PROPERTIES FOLDER "breach")
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/common_functions.cmake)
brc_group_sources(HEADERS SOURCES PLATFORM_HEADERS PLATFORM_SOURCES)
brc_group_generated(${BRC_CORE_TARGET})
