if(NOT WIN32 AND NOT APPLE)
    return()
endif()

get_directory_property(BRC_SDK_DEFINITIONS DIRECTORY "${CMAKE_SOURCE_DIR}/breach_core" COMPILE_DEFINITIONS)
get_directory_property(BRC_SDK_OPTIONS DIRECTORY "${CMAKE_SOURCE_DIR}/breach_core" COMPILE_OPTIONS)
set(BRC_SDK_GENERATED "${CMAKE_BINARY_DIR}/packaging/$<CONFIG>")

set(BRC_SDK_FILTERED_OPTIONS "")
foreach(_opt IN LISTS BRC_SDK_OPTIONS)
    if(NOT _opt MATCHES "COMPILE_LANGUAGE")
        list(APPEND BRC_SDK_FILTERED_OPTIONS "${_opt}")
    endif()
endforeach()
unset(_opt)
if(APPLE)
    list(APPEND BRC_SDK_FILTERED_OPTIONS "-fno-rtti")
endif()

file(GENERATE OUTPUT "${BRC_SDK_GENERATED}/definitions.txt"
    CONTENT "$<JOIN:$<REMOVE_DUPLICATES:${BRC_SDK_DEFINITIONS};$<TARGET_PROPERTY:breach_core,INTERFACE_COMPILE_DEFINITIONS>>,\n>\n"
    TARGET breach_core)
file(GENERATE OUTPUT "${BRC_SDK_GENERATED}/options.txt"
    CONTENT "$<JOIN:$<REMOVE_DUPLICATES:${BRC_SDK_FILTERED_OPTIONS};$<TARGET_PROPERTY:breach_core,INTERFACE_COMPILE_OPTIONS>>,\n>\n"
    TARGET breach_core)
file(GENERATE OUTPUT "${BRC_SDK_GENERATED}/flags.txt" CONTENT
"${CMAKE_CXX_FLAGS}
$<$<CONFIG:Debug>:${CMAKE_CXX_FLAGS_DEBUG}>$<$<CONFIG:Release>:${CMAKE_CXX_FLAGS_RELEASE}>$<$<CONFIG:Profile>:${CMAKE_CXX_FLAGS_PROFILE}>
${CMAKE_SHARED_LINKER_FLAGS}
$<$<CONFIG:Debug>:${CMAKE_SHARED_LINKER_FLAGS_DEBUG}>$<$<CONFIG:Release>:${CMAKE_SHARED_LINKER_FLAGS_RELEASE}>$<$<CONFIG:Profile>:${CMAKE_SHARED_LINKER_FLAGS_PROFILE}>
${CMAKE_EXE_LINKER_FLAGS}
$<$<CONFIG:Debug>:${CMAKE_EXE_LINKER_FLAGS_DEBUG}>$<$<CONFIG:Release>:${CMAKE_EXE_LINKER_FLAGS_RELEASE}>$<$<CONFIG:Profile>:${CMAKE_EXE_LINKER_FLAGS_PROFILE}>
")

if(WIN32)
    set(BRC_SDK_OS "windows")
    set(BRC_SDK_OUTPUT_ROOT "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>")
    set(BRC_SDK_FRAMEWORKS_ROOT "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>")
    set(BRC_SDK_GAME_BUNDLE "")
    set(BRC_SDK_PLATFORM "${CMAKE_VS_PLATFORM_NAME}")
    if(NOT BRC_SDK_PLATFORM)
        set(BRC_SDK_PLATFORM "${CMAKE_SYSTEM_PROCESSOR}")
    endif()
    set(BRC_SDK_OSX_DEPLOYMENT_TARGET "")
    set(BRC_SDK_CORE_IMPORT_LIB "$<TARGET_LINKER_FILE:breach_core>")
    set(BRC_SDK_EDITOR_IMPORT_LIB "$<TARGET_LINKER_FILE:breach_editor>")
    set(BRC_SDK_HEADERS_JSON
"        [\"${CMAKE_SOURCE_DIR}/breach_core/src/brc\", \"include/brc\"],
        [\"${CMAKE_SOURCE_DIR}/breach_editor/src/brc\", \"include/brc\"],
        [\"${CMAKE_SOURCE_DIR}/breach_core/deps/phmap/include\", \"include/third_party/phmap\"],
        [\"${CMAKE_SOURCE_DIR}/breach_core/deps/JoltPhysics-5.4.0/Jolt\", \"include/third_party/jolt/Jolt\"],
        [\"${CMAKE_SOURCE_DIR}/breach_core/deps/tracy-0.13.1/public\", \"include/third_party/tracy\"],
        [\"${CMAKE_SOURCE_DIR}/breach_core/deps/lz4-1.9.4/include\", \"include/third_party/lz4\"],
        [\"${CMAKE_SOURCE_DIR}/breach_core/deps/freetype-2.14.3/include\", \"include/third_party/freetype\"],
        [\"${CMAKE_BINARY_DIR}/breach_core/deps/freetype-2.14.3/include\", \"include/third_party/freetype\"],
        [\"${CMAKE_SOURCE_DIR}/breach_core/deps/dxc/include\", \"include/third_party/dxc\"],
        [\"${CMAKE_SOURCE_DIR}/breach_core/deps/pix/Include\", \"include/third_party/pix\"]")
    set(BRC_SDK_INCLUDE_DIRS_JSON
"        \"include\", \"include/brc\", \"include/third_party/phmap\", \"include/third_party/jolt\",
        \"include/third_party/tracy\", \"include/third_party/lz4\", \"include/third_party/freetype\",
        \"include/third_party/dxc\", \"include/third_party/pix\"")
    set(BRC_SDK_DEP_LIBS_JSON
"        \"$<TARGET_FILE:Jolt>\", \"$<TARGET_FILE:lz4>\", \"$<TARGET_FILE:freetype>\",
        \"${CMAKE_SOURCE_DIR}/breach_core/deps/dxc/Win64/$<IF:$<CONFIG:Debug>,Debug,Release>/dxcompiler.lib\",
        \"${CMAKE_SOURCE_DIR}/breach_core/deps/pix/lib/WinPixEventRuntime.lib\"")
    set(BRC_SDK_SYSTEM_LIBS_JSON "\"d3d12\", \"dxgi\", \"dxguid\", \"Dwmapi\", \"Shcore\", \"Winmm\"")
    set(BRC_SDK_RUNTIME_FILES_JSON
"        \"$<TARGET_FILE:breach_core>\", \"$<TARGET_FILE:breach_editor>\",
        \"$<TARGET_FILE:breach_game>\",
        \"${CMAKE_SOURCE_DIR}/breach_core/deps/dx12_bin/dxcompiler.dll\",
        \"${CMAKE_SOURCE_DIR}/breach_core/deps/dx12_bin/dxil.dll\",
        \"${CMAKE_SOURCE_DIR}/breach_core/deps/pix/bin/WinPixEventRuntime.dll\",
        \"$<$<CONFIG:Debug>:$<TARGET_PDB_FILE:breach_core>>\",
        \"$<$<CONFIG:Debug>:$<TARGET_PDB_FILE:breach_editor>>\"")
elseif(APPLE)
    set(BRC_SDK_OS "macos")
    set(BRC_SDK_OUTPUT_ROOT "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>/breach_editor_launcher.app/Contents/Resources")
    set(BRC_SDK_FRAMEWORKS_ROOT "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>/breach_editor_launcher.app/Contents/Frameworks")
    set(BRC_SDK_GAME_BUNDLE "$<TARGET_BUNDLE_DIR:breach_game>")
    set(BRC_SDK_PLATFORM "${CMAKE_OSX_ARCHITECTURES}")
    if(NOT BRC_SDK_PLATFORM)
        set(BRC_SDK_PLATFORM "${CMAKE_SYSTEM_PROCESSOR}")
    endif()
    set(BRC_SDK_OSX_DEPLOYMENT_TARGET "${CMAKE_OSX_DEPLOYMENT_TARGET}")
    set(BRC_SDK_CORE_IMPORT_LIB "$<TARGET_FILE:breach_core>")
    set(BRC_SDK_EDITOR_IMPORT_LIB "$<TARGET_FILE:breach_editor>")
    set(BRC_SDK_HEADERS_JSON
"        [\"${CMAKE_SOURCE_DIR}/breach_core/src/brc\", \"include/brc\"],
        [\"${CMAKE_SOURCE_DIR}/breach_editor/src/brc\", \"include/brc\"],
        [\"${CMAKE_SOURCE_DIR}/breach_core/deps/phmap/include\", \"include/third_party/phmap\"],
        [\"${CMAKE_SOURCE_DIR}/breach_core/deps/JoltPhysics-5.4.0/Jolt\", \"include/third_party/jolt/Jolt\"],
        [\"${CMAKE_SOURCE_DIR}/breach_core/deps/tracy-0.13.1/public\", \"include/third_party/tracy\"],
        [\"${CMAKE_SOURCE_DIR}/breach_core/deps/lz4-1.9.4/include\", \"include/third_party/lz4\"],
        [\"${CMAKE_SOURCE_DIR}/breach_core/deps/freetype-2.14.3/include\", \"include/third_party/freetype\"],
        [\"${CMAKE_BINARY_DIR}/breach_core/deps/freetype-2.14.3/include\", \"include/third_party/freetype\"]")
    set(BRC_SDK_INCLUDE_DIRS_JSON
"        \"include\", \"include/brc\", \"include/third_party/phmap\", \"include/third_party/jolt\",
        \"include/third_party/tracy\", \"include/third_party/lz4\", \"include/third_party/freetype\"")
    set(BRC_SDK_DEP_LIBS_JSON
"        \"$<TARGET_FILE:Jolt>\", \"$<TARGET_FILE:lz4>\", \"$<TARGET_FILE:freetype>\"")
    set(BRC_SDK_SYSTEM_LIBS_JSON "")
    set(BRC_SDK_RUNTIME_FILES_JSON
"        \"$<TARGET_FILE:breach_core>\", \"$<TARGET_FILE:breach_editor>\",
        \"${CMAKE_SOURCE_DIR}/breach_core/deps/dxc/MacOS/lib/libdxcompiler.dylib\",
        \"${CMAKE_SOURCE_DIR}/breach_core/deps/dxc/MacOS/lib/libdxil.dylib\",
        \"${CMAKE_SOURCE_DIR}/breach_core/deps/metal_shader_converter/libmetalirconverter.dylib\"")
endif()

configure_file("${CMAKE_CURRENT_LIST_DIR}/sdk_build.json.in" "${CMAKE_BINARY_DIR}/packaging/sdk_build.json.in" @ONLY)
file(GENERATE OUTPUT "${BRC_SDK_GENERATED}/sdk_build.json"
    INPUT "${CMAKE_BINARY_DIR}/packaging/sdk_build.json.in")

add_custom_target(breach_editor_packer
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/assets/packaging/pack_editor.py"
        --manifest "${BRC_SDK_GENERATED}/sdk_build.json"
    DEPENDS breach_core breach_editor breach_game breach_mcp
    COMMENT "Packaging editor assets, SDK and runtime binaries"
    VERBATIM)
set_target_properties(breach_editor_packer PROPERTIES FOLDER "breach")
add_dependencies(breach_editor_launcher breach_editor_packer)
