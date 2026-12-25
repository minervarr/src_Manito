# SPDX-License-Identifier: AGPL-3.0-or-later
# manito_path: Bezier path type, builders, partial paths, flattening and an
# SVG path parser (layer 2). Depends on the C++ stdlib only.
cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED PROJECT_NAME)
  project(manito_path LANGUAGES CXX)
endif()

add_library(manito_path STATIC src/path.cc src/svg_path.cc src/sample.cc)
add_library(manito::path ALIAS manito_path)
target_include_directories(manito_path PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(manito_path PUBLIC cxx_std_17)
set_target_properties(manito_path PROPERTIES CXX_EXTENSIONS OFF)
target_compile_options(manito_path PRIVATE -ffunction-sections -fdata-sections
  -Wall -Wextra)

