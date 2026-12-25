# SPDX-License-Identifier: AGPL-3.0-or-later
# manito_tex: Text (outlines from the font engine's font_core) and MathTex
# (external latex + dvisvgm) to path pieces (layer 4). Depends on manito_path,
# font_core (CPU only, builds FreeType itself) and, at run time only for MathTex,
# the `latex` and `dvisvgm` programs. No Vulkan.
# Standalone: `cmake -S engines/tex -B build && cmake --build build && ctest`
# (finds ../path and ../../framework/vulkan_font_engine; override with
# -DMANITO_ENGINES_DIR=... / -DFONT_ENGINE_DIR=...).
cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED PROJECT_NAME)
  project(manito_tex LANGUAGES C CXX)  # C: font_core builds FreeType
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
if(NOT TARGET manito_path)
  add_subdirectory(${MANITO_ENGINES_DIR}/path manito_path_dep)
endif()
# The font engine (https://github.com/minervarr/vulkan_font_engine, now src-vulkan-font-engine) is a
# separate submodule next to vk_canvas. Only its CPU target font_core is built
# (EXCLUDE_FROM_ALL: font_gpu and the Vulkan side stay out unless linked).
if(NOT DEFINED FONT_ENGINE_DIR)
endif()
if(NOT TARGET font_core)
  if(NOT EXISTS ${FONT_ENGINE_DIR}/core/CMakeLists.txt)
    message(FATAL_ERROR "font engine not found at FONT_ENGINE_DIR=${FONT_ENGINE_DIR} "
      "(git submodule update --init --recursive)")
  endif()
  add_subdirectory(${FONT_ENGINE_DIR}/core ${CMAKE_BINARY_DIR}/vk_font_core EXCLUDE_FROM_ALL)
endif()
# HarfBuzz is optional: with it Text gets GPOS kerning and real shaping,
# without it a legacy-kern-table layout (see text.hh).
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
  pkg_check_modules(MANITO_HB IMPORTED_TARGET harfbuzz)
endif()
add_library(manito_tex STATIC src/text.cc src/mathtex.cc src/svg_doc.cc src/exact_coverage.cc)
add_library(manito::tex ALIAS manito_tex)
target_include_directories(manito_tex PUBLIC include)
target_compile_features(manito_tex PUBLIC cxx_std_17)
target_link_libraries(manito_tex PUBLIC manito_path font_core font_exact)
# Last-resort face when the system has no proportional Latin font.
if(EXISTS ${FONT_ENGINE_DIR}/assets/fonts/latinmodern/lmroman10-regular.otf)
  target_compile_definitions(manito_tex PRIVATE
    MANITO_BUNDLED_FONT="${FONT_ENGINE_DIR}/assets/fonts/latinmodern/lmroman10-regular.otf")
endif()
if(MANITO_HB_FOUND)
  target_link_libraries(manito_tex PRIVATE PkgConfig::MANITO_HB)
  target_compile_definitions(manito_tex PRIVATE MANITO_HAVE_HARFBUZZ)
endif()
target_compile_options(manito_tex PRIVATE -ffunction-sections -fdata-sections
  -Wall -Wextra)

