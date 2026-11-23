# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

add_executable(srcds main.cpp)
set_target_properties(srcds PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
