# SPDX-License-Identifier: AGPL-3.0-or-later
# manito_anim: pure-logic animation core (layer 1). Depends on the C++ stdlib
# only. Standalone: `cmake -S engines/anim -B build && cmake --build build && ctest`.
cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED PROJECT_NAME)
  project(manito_anim LANGUAGES CXX)
endif()

add_library(manito_anim STATIC
  src/rate.cc
  src/timeline.cc
  src/tween.cc)
add_library(manito::anim ALIAS manito_anim)
target_include_directories(manito_anim PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(manito_anim PUBLIC cxx_std_17)
set_target_properties(manito_anim PROPERTIES CXX_EXTENSIONS OFF)
# Pay for what you use: let the linker drop unused code.
target_compile_options(manito_anim PRIVATE -ffunction-sections -fdata-sections
  -Wall -Wextra)

