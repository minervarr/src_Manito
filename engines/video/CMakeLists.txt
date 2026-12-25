# SPDX-License-Identifier: AGPL-3.0-or-later
# manito_video: quality presets and an ffmpeg rawvideo pipe (layer 5). Depends
# on the C++ stdlib and, at run time, the `ffmpeg` program.
# Standalone: `cmake -S engines/video -B build && cmake --build build && ctest`.
cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED PROJECT_NAME)
  project(manito_video LANGUAGES CXX)
endif()
add_library(manito_video STATIC src/video.cc)
add_library(manito::video ALIAS manito_video)
target_include_directories(manito_video PUBLIC include)
target_compile_features(manito_video PUBLIC cxx_std_17)
target_compile_options(manito_video PRIVATE -ffunction-sections -fdata-sections
  -Wall -Wextra)

