function(brc_add_fidelityfx)
    set(ffx_root "${CMAKE_CURRENT_SOURCE_DIR}/deps/fidelityfx-1.1.4")
    set(ffx_build "${CMAKE_BINARY_DIR}/ffx")

    # Use the SDK's component and shader build scripts for just Brixelizer and DX12.
    set(FFX_PLATFORM_NAME x64)
    set(FFX_API_BACKEND DX12_X64)
    set(FFX_API_DX12 ON)
    set(FFX_ALL OFF)
    set(FFX_BRIXELIZER ON)
    set(FFX_BRIXELIZER_GI ON)
    set(FFX_BUILD_AS_DLL OFF)
    set(FFX_AUTO_COMPILE_SHADERS ON)
    set(FFX_SC_EXECUTABLE "${ffx_root}/tools/binary_store/FidelityFX_SC.exe")
    set(FFX_INCLUDE_PATH "${ffx_root}/include")
    set(FFX_GPU_PATH "${FFX_INCLUDE_PATH}/FidelityFX/gpu")
    set(FFX_HOST_PATH "${FFX_INCLUDE_PATH}/FidelityFX/host")
    set(FFX_HOST_BACKENDS_PATH "${FFX_HOST_PATH}/backends")
    set(FFX_SHARED_PATH "${ffx_root}/src/shared")
    set(FFX_COMPONENTS_PATH "${ffx_root}/src/components")
    set(FFX_SRC_BACKENDS_PATH "${ffx_root}/src/backends")
    file(GLOB FFX_SHARED_SOURCES "${FFX_SHARED_PATH}/*.cpp" "${FFX_SHARED_PATH}/*.h")

    # The SDK includes the same PIX headers as Breach under pix/ instead of WinPixEventRuntime/.
    set(FFX_LIB_PATH "${ffx_build}/libs")
    set(pix_root "${CMAKE_CURRENT_SOURCE_DIR}/deps/pix")
    set(pix_include "${pix_root}/Include/WinPixEventRuntime")
    file(GLOB pix_headers RELATIVE "${pix_include}" "${pix_include}/*.h")
    foreach(header IN LISTS pix_headers)
        configure_file("${pix_include}/${header}" "${FFX_LIB_PATH}/pix/${header}" COPYONLY)
    endforeach()
    add_library(pixlib SHARED IMPORTED)
    set_target_properties(pixlib PROPERTIES
        IMPORTED_IMPLIB "${pix_root}/lib/WinPixEventRuntime.lib"
        IMPORTED_LOCATION "${pix_root}/bin/WinPixEventRuntime.dll")

    add_subdirectory("${FFX_COMPONENTS_PATH}/brixelizer" "${ffx_build}/brixelizer" EXCLUDE_FROM_ALL)
    add_subdirectory("${FFX_COMPONENTS_PATH}/brixelizergi" "${ffx_build}/brixelizergi" EXCLUDE_FROM_ALL)
    add_subdirectory("${FFX_SRC_BACKENDS_PATH}/dx12" "${ffx_build}/dx12" EXCLUDE_FROM_ALL)

    foreach(ffx_target ffx_brixelizer_x64 ffx_brixelizergi_x64 ffx_backend_dx12_x64)
        target_compile_definitions(${ffx_target} PRIVATE _UNICODE UNICODE _DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR)
        target_compile_options(${ffx_target} PRIVATE /WX-)
        set_target_properties(${ffx_target} PROPERTIES FOLDER "breach/dependencies/FidelityFX")
    endforeach()

    add_library(brc_fidelityfx_noise STATIC "${ffx_root}/samples/thirdparty/samplercpp/samplerBlueNoiseErrorDistribution_128x128_OptimizedFor_2d2d2d2d_1spp.cpp")
    set_target_properties(brc_fidelityfx_noise PROPERTIES FOLDER "breach/dependencies/FidelityFX")
    target_link_libraries(${BRC_CORE_TARGET} PRIVATE ffx_brixelizergi_x64 ffx_backend_dx12_x64 brc_fidelityfx_noise)
endfunction()

if(WIN32)
    brc_add_fidelityfx()
endif()
