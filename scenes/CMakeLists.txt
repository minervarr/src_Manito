# SPDX-License-Identifier: AGPL-3.0-or-later
# manito_scenes: the scenes shipped with Manito, plus Text and MathTex mobject
# helpers (they join manito_scene and manito_tex, so they live above both).
# Standalone: finds ../engines/scene and ../engines/tex (override with MANITO_ENGINES_DIR).
cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED PROJECT_NAME)
  project(manito_scenes LANGUAGES CXX)
endif()
# Sibling engines and the framework are found through two cache variables
# (defaults assume the monorepo layout; override when this engine is a submodule).
get_filename_component(_manito_engines_default "${CMAKE_CURRENT_LIST_DIR}/../engines" ABSOLUTE)
get_filename_component(_manito_fw_default "${CMAKE_CURRENT_LIST_DIR}/../framework" ABSOLUTE)
set(MANITO_ENGINES_DIR "${_manito_engines_default}" CACHE PATH "Directory holding the Manito engines (anim, path, ...)")
set(MANITO_FRAMEWORK_DIR "${_manito_fw_default}" CACHE PATH "Directory holding the framework (vk_canvas, ...)")
# ---- Shared first-party libraries (T30): ONE checkout of each, next to the apps, never a per-app copy.
get_filename_component(MINERVARR_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(VK_CANVAS_DIR   "${MINERVARR_ROOT}/src-vulkan-canvas-engine"   CACHE PATH "src-vulkan-canvas-engine checkout (sibling)")
set(FONT_ENGINE_DIR "${MINERVARR_ROOT}/src-vulkan-font-engine" CACHE PATH "src-vulkan-font-engine checkout (sibling)")
set(VKC_DIR         "${MINERVARR_ROOT}/src-vulkan-compute-engine"         CACHE PATH "src-vulkan-compute-engine checkout (sibling, optional)")
if(NOT TARGET manito_scene)
  add_subdirectory(${MANITO_ENGINES_DIR}/scene manito_scene_dep)
endif()
if(NOT TARGET manito_tex)
  add_subdirectory(${MANITO_ENGINES_DIR}/tex manito_tex_dep)
endif()
add_library(manito_scenes STATIC src/text_mobjects.cc src/fibonacci.cc src/quadratic.cc src/graphs.cc src/graph_demo.cc src/registry.cc)
add_library(manito::scenes ALIAS manito_scenes)
target_include_directories(manito_scenes PUBLIC include)
target_compile_features(manito_scenes PUBLIC cxx_std_17)
target_link_libraries(manito_scenes PUBLIC manito_scene manito_tex)
target_compile_options(manito_scenes PRIVATE -ffunction-sections -fdata-sections
  -Wall -Wextra)
