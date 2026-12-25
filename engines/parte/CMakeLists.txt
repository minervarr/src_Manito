# SPDX-License-Identifier: AGPL-3.0-or-later
# manito_parte: resumable, mergeable intermediate part files (.manitoparte).
# Lossless RGBA8 frames (zlib), SHA-256 per frame, manifest with scene hash,
# settings, versions and GPU fingerprint. See docs/parte.tex.
# Standalone: `cmake -S engines/parte -B build && cmake --build build && ctest`
# (finds ../render, ../scene, ../tex, ../../scenes and ../../framework; override
# with MANITO_ENGINES_DIR, MANITO_SCENES_DIR and MANITO_FRAMEWORK_DIR).
cmake_minimum_required(VERSION 3.22)
if(NOT DEFINED PROJECT_NAME)
  project(manito_parte LANGUAGES C CXX)  # C: the framework builds FreeType
endif()
# Sibling engines and the framework are found through two cache variables
# (defaults assume the monorepo layout; override when this engine is a submodule).
get_filename_component(_manito_engines_default "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
get_filename_component(_manito_fw_default "${CMAKE_CURRENT_LIST_DIR}/../../framework" ABSOLUTE)
get_filename_component(_manito_scenes_default "${CMAKE_CURRENT_LIST_DIR}/../../scenes" ABSOLUTE)
set(MANITO_ENGINES_DIR "${_manito_engines_default}" CACHE PATH "Directory holding the Manito engines (anim, path, ...)")
set(MANITO_FRAMEWORK_DIR "${_manito_fw_default}" CACHE PATH "Directory holding the framework (vk_canvas, ...)")
# ---- Shared first-party libraries (T30): ONE checkout of each, next to the apps, never a per-app copy.
get_filename_component(MINERVARR_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(VK_CANVAS_DIR   "${MINERVARR_ROOT}/src-vulkan-canvas-engine"   CACHE PATH "src-vulkan-canvas-engine checkout (sibling)")
set(FONT_ENGINE_DIR "${MINERVARR_ROOT}/src-vulkan-font-engine" CACHE PATH "src-vulkan-font-engine checkout (sibling)")
set(VKC_DIR         "${MINERVARR_ROOT}/src-vulkan-compute-engine"         CACHE PATH "src-vulkan-compute-engine checkout (sibling, optional)")
set(MANITO_SCENES_DIR "${_manito_scenes_default}" CACHE PATH "The scenes library (manito_scenes), not an engine")
if(NOT DEFINED CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  enable_testing()
endif()
if(NOT TARGET manito_shaders)  # standalone: mirror of the top-level framework setup
  set(VCE_BUILD_UI OFF CACHE BOOL "" FORCE)
  set(VCE_WITH_TEXT OFF CACHE BOOL "" FORCE)  # text is paths: no vk_canvas_text
  include(${VK_CANVAS_DIR}/cmake/VceShaders.cmake)
  set(MANITO_SHADER_DIR ${CMAKE_BINARY_DIR}/assets/shaders)
  # All shaders Manito uses live in vk_canvas/shaders_src (text shaders stay in the
  # font engine and are not needed: Manito draws text as paths).
  vce_compile_slang(compile_canvas_shaders ${MANITO_SHADER_DIR}
    ${VK_CANVAS_DIR}/shaders_src
    composite_vert composite_frag overlay_vert overlay_frag image_vert image_frag
    shape_vert shape_frag)
  vce_compile_slang_stage(compile_canvas_compute_shaders ${MANITO_SHADER_DIR}
    ${VK_CANVAS_DIR}/shaders_src
    compute tiling coverage)
  add_custom_target(manito_shaders DEPENDS compile_canvas_shaders
    compile_canvas_compute_shaders)
  add_subdirectory(${VK_CANVAS_DIR}/core core)
endif()
if(NOT TARGET manito_render)
  add_subdirectory(${MANITO_ENGINES_DIR}/render manito_render_dep)
endif()
if(NOT TARGET manito_scenes)
  add_subdirectory(${MANITO_SCENES_DIR} manito_scenes_dep)
endif()

find_package(ZLIB REQUIRED)

# Versions (git describe at configure time; "unknown" outside a checkout).
find_program(MANITO_GIT_EXE git)
function(manito_describe dir out)
  set(v "unknown")
  if(MANITO_GIT_EXE AND EXISTS ${dir})
    execute_process(COMMAND ${MANITO_GIT_EXE} -C ${dir} describe --always --tags
      OUTPUT_VARIABLE v OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0 OR v STREQUAL "")
      set(v "unknown")
    endif()
  endif()
  set(${out} "${v}" PARENT_SCOPE)
endfunction()
get_filename_component(_manito_root "${MANITO_SCENES_DIR}/.." ABSOLUTE)
manito_describe(${_manito_root} MANITO_VERSION_STR)
manito_describe(${VK_CANVAS_DIR} MANITO_FRAMEWORK_VERSION_STR)

# Hash of the scene definitions (scenes/ sources): part of every scene hash.
file(GLOB MANITO_SCENE_SRCS CONFIGURE_DEPENDS ${MANITO_SCENES_DIR}/src/*.cc ${MANITO_SCENES_DIR}/src/*.hh)
list(SORT MANITO_SCENE_SRCS)
set(_acc "")
foreach(f ${MANITO_SCENE_SRCS})
  file(SHA256 ${f} _h)
  get_filename_component(_n ${f} NAME)
  string(APPEND _acc "${_n}:${_h}\n")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${f})
endforeach()
string(SHA256 MANITO_SCENES_HASH_STR "${_acc}")

add_library(manito_parte STATIC src/sha256.cc src/parte.cc src/render_part.cc)
add_library(manito::parte ALIAS manito_parte)
target_include_directories(manito_parte PUBLIC include)
target_compile_features(manito_parte PUBLIC cxx_std_17)
target_link_libraries(manito_parte PUBLIC manito_scenes manito_render ZLIB::ZLIB)
target_compile_options(manito_parte PRIVATE -Wall -Wextra)
target_compile_definitions(manito_parte PRIVATE
  MANITO_VERSION="${MANITO_VERSION_STR}"
  MANITO_FRAMEWORK_VERSION="${MANITO_FRAMEWORK_VERSION_STR}"
  MANITO_SCENES_HASH="${MANITO_SCENES_HASH_STR}")
