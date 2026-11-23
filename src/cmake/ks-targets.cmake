# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

function(ks_library name)
    add_library(${name} STATIC ${ARGN})
    set_property(GLOBAL APPEND PROPERTY KS_LIBRARIES ${name})
endfunction()

function(ks_sources target)
    file(GLOB _ks_src CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/*.c")
    foreach(_ks_skip IN LISTS ARGN)
        list(REMOVE_ITEM _ks_src "${CMAKE_CURRENT_SOURCE_DIR}/${_ks_skip}")
    endforeach()
    target_sources(${target} PRIVATE ${_ks_src})
endfunction()

function(ks_glob target)
    set(_ks_src)
    foreach(_ks_pat IN LISTS ARGN)
        file(GLOB _ks_matches CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${_ks_pat}")
        list(APPEND _ks_src ${_ks_matches})
    endforeach()
    target_sources(${target} PRIVATE ${_ks_src})
endfunction()

function(ks_modules target)
    if(ARGN)
        set(_ks_pats ${ARGN})
    else()
        set(_ks_pats *.cppm)
    endif()
    set(_ks_mods)
    foreach(_ks_pat IN LISTS _ks_pats)
        file(GLOB _ks_matches CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${_ks_pat}")
        list(APPEND _ks_mods ${_ks_matches})
    endforeach()
    target_sources(${target} PUBLIC FILE_SET CXX_MODULES FILES ${_ks_mods})
endfunction()

function(ks_image exe)
    get_property(_ks_libs GLOBAL PROPERTY KS_LIBRARIES)
    list(JOIN _ks_libs "," _ks_libs)
    set_property(TARGET ${exe} PROPERTY LINK_LIBRARY_OVERRIDE "WHOLE_ARCHIVE,${_ks_libs}")
endfunction()
