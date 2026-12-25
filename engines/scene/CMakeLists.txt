# SPDX-License-Identifier: AGPL-3.0-or-later
# manito_scene: mobjects, camera, Manim-style animations and the Canvas
# renderer (layer 3). Depends on manito_anim, manito_path and vk_canvas_draw
# (CPU-only: it emits records, never touches Vulkan).
# Standalone: `cmake -S engines/scene -B build && cmake --build build && ctest`
# (finds ../anim, ../path and ../../framework/vk_canvas; override with
# MANITO_ENGINES_DIR and MANITO_FRAMEWORK_DIR).
cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED PROJECT_NAME)
  project(manito_scene LANGUAGES C CXX)  # C: the framework builds FreeType
endif()
# Sibling engines and the framework are found through two cache variables
# (defaults assume the monorepo layout; override when this engine is a submodule).
get_filename_component(_manito_engines_default "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
get_filename_component(_manito_fw_default "${CMAKE_CURRENT_LIST_DIR}/../../framework" ABSOLUTE)
set(MANITO_ENGINES_DIR "${_manito_engines_default}" CACHE PATH "Directory holding the Manito engines (anim, path, ...)")
set(MANITO_FRAMEWORK_DIR "${_manito_fw_default}" CACHE PATH "Directory holding the framework (vk_canvas, ...)")
# ---- Shared first-party libraries (T30): ONE checkout of each, next to the apps, never a per-app copy.
get_filename_component(MINERVARR_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(VK_CANVAS_DIR   "${MINERVARR_ROOT}/src-vulkan-canvas-engine"   CACHE PATH "src-vulkan-canvas-engine checkout (sibling)")
set(FONT_ENGINE_DIR "${MINERVARR_ROOT}/src-vulkan-font-engine" CACHE PATH "src-vulkan-font-engine checkout (sibling)")
set(VKC_DIR         "${MINERVARR_ROOT}/src-vulkan-compute-engine"         CACHE PATH "src-vulkan-compute-engine checkout (sibling, optional)")
if(NOT TARGET manito_anim)
  add_subdirectory(${MANITO_ENGINES_DIR}/anim manito_anim_dep)
endif()
if(NOT TARGET manito_path)
  add_subdirectory(${MANITO_ENGINES_DIR}/path manito_path_dep)
endif()
if(NOT TARGET vk_canvas_draw)  # standalone: mirror of the top-level framework setup
  set(VCE_BUILD_UI OFF CACHE BOOL "" FORCE)
  set(VCE_WITH_TEXT OFF CACHE BOOL "" FORCE)  # shapes only
  add_subdirectory(${VK_CANVAS_DIR}/core core)
endif()
add_library(manito_scene STATIC
  src/mobject.cc src/camera.cc src/animations.cc src/scene.cc src/render.cc)
add_library(manito::scene ALIAS manito_scene)
target_include_directories(manito_scene PUBLIC include)
target_compile_features(manito_scene PUBLIC cxx_std_17)
target_link_libraries(manito_scene PUBLIC manito_anim manito_path vk_canvas_draw)
target_compile_options(manito_scene PRIVATE -ffunction-sections -fdata-sections
  -Wall -Wextra)

