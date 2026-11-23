# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(vscript)
ks_sources(vscript)
ks_glob(vscript vsquirrel/*.cpp)
target_link_libraries(vscript PRIVATE ks_common tier0 memoverride tier1 interfaces vstdlib mathlib squirrel)
target_include_directories(vscript PRIVATE "${CMAKE_SOURCE_DIR}/thirdparty/squirrel-3.2/squirrel")
target_compile_definitions(vscript PRIVATE VSCRIPT_DLL_EXPORT=1)

ks_library(ks_vscript_squirrel)
target_sources(ks_vscript_squirrel PUBLIC
    FILE_SET CXX_MODULES
    BASE_DIRS vsquirrel
    FILES vsquirrel/ks.vscript.squirrel.cppm)
target_link_libraries(ks_vscript_squirrel PRIVATE ks_core ks_platform ks_simd squirrel)
target_compile_definitions(ks_vscript_squirrel PRIVATE VSCRIPT_DLL_EXPORT=1)
