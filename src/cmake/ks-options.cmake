# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

set(KS_CONFIGS Dev Debug Release Asan Tsan)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Dev CACHE STRING "" FORCE)
endif()
set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS ${KS_CONFIGS})

if(CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "" FORCE)
elseif(CMAKE_BUILD_TYPE MATCHES "^(MinSizeRel|None)$")
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

if(NOT CMAKE_BUILD_TYPE IN_LIST KS_CONFIGS)
    message(FATAL_ERROR "Unknown CMAKE_BUILD_TYPE '${CMAKE_BUILD_TYPE}' (${KS_CONFIGS})")
endif()

set(KS_COMPILE_Dev      -O1 -g -gsplit-dwarf)
set(KS_COMPILE_Debug    -O1 -g -gsplit-dwarf -fno-omit-frame-pointer)
set(KS_COMPILE_Release  -O3)
set(KS_COMPILE_Asan     -O1 -g -gsplit-dwarf -fno-omit-frame-pointer -fsanitize=address -pthread)
set(KS_COMPILE_Tsan     -O1 -g -gsplit-dwarf -fno-omit-frame-pointer -fsanitize=thread -pthread)

set(KS_LINK_Dev         -gsplit-dwarf LINKER:--gdb-index)
set(KS_LINK_Debug       -gsplit-dwarf LINKER:--gdb-index)
set(KS_LINK_Asan        -gsplit-dwarf LINKER:--gdb-index -fsanitize=address -pthread)
set(KS_LINK_Tsan        -gsplit-dwarf LINKER:--gdb-index -fsanitize=thread -pthread)

set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

set(KS_CPU x86-64-v3)
set(KS_CODEGEN -march=${KS_CPU} -masm=intel -fwrapv -fno-wrapv-pointer)

set(KS_RUST_Dev)
set(KS_RUST_Debug)
set(KS_RUST_Release     -Clinker-plugin-lto)
set(KS_RUST_Asan)
set(KS_RUST_Tsan)

set(KS_CONTRACT_Dev     ignore)
set(KS_CONTRACT_Debug   observe)
set(KS_CONTRACT_Release ignore)
set(KS_CONTRACT_Asan    observe)
set(KS_CONTRACT_Tsan    observe)

function(ks_apply_build_type target)
    target_compile_options(${target} INTERFACE "$<$<COMPILE_LANGUAGE:C,CXX>:${KS_COMPILE_${CMAKE_BUILD_TYPE}}>")
    target_link_options(${target} INTERFACE ${KS_LINK_${CMAKE_BUILD_TYPE}})
    target_compile_options(${target} INTERFACE
        $<$<COMPILE_LANGUAGE:CXX>:-fcontract-evaluation-semantic=${KS_CONTRACT_${CMAKE_BUILD_TYPE}}>)
    if(NOT CMAKE_BUILD_TYPE MATCHES "^(Asan|Tsan)$")
        target_link_options(${target} INTERFACE LINKER:-z,defs)
    endif()
endfunction()
