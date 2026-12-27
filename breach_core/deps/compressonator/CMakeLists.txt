add_library(brc_compressonator STATIC
    cmp_core/shaders/bc6_encode_kernel.cpp
    cmp_core/shaders/bc7_encode_kernel.cpp
)
target_include_directories(brc_compressonator PUBLIC cmp_core/source PRIVATE cmp_core/shaders)
target_compile_definitions(brc_compressonator PRIVATE NDEBUG)
if(MSVC)
    string(REGEX REPLACE "/RTC[^ ]*" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    target_compile_options(brc_compressonator PRIVATE /O2 /Ob2)
else()
    target_compile_options(brc_compressonator PRIVATE -O3)
endif()
set_target_properties(brc_compressonator PROPERTIES MSVC_RUNTIME_CHECKS "" FOLDER "breach/dependencies")
