# SPDX-License-Identifier: AGPL-3.0-or-later
# Manito top-level build. Engines stay self-contained in their own directory so
# they can be split into separate repositories later (roadmap D11).
cmake_minimum_required(VERSION 3.22)
project(manito LANGUAGES C CXX)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ---- Shared first-party libraries (T30): ONE checkout of each, next to the apps, never a per-app copy.
get_filename_component(MANITO_ROOT "${CMAKE_CURRENT_LIST_DIR}" ABSOLUTE)
set(VK_CANVAS_DIR   "${MANITO_ROOT}/src_VulkanCanvas"   CACHE PATH "src_VulkanCanvas (bundled submodule)")
set(FONT_ENGINE_DIR "${VK_CANVAS_DIR}/src_VulkanFontEngine" CACHE PATH "src_VulkanFontEngine (nested in src_VulkanCanvas)")
set(VKC_DIR         "${MANITO_ROOT}/src_VulkanCompute"         CACHE PATH "src_VulkanCompute checkout (bundled submodule, optional)")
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
add_subdirectory(${VK_CANVAS_DIR} core)

# src_ArchiveEngine (submodule): only its util module, for arc::Sha256 used by engines/parte (SHA-NI / ARMv8 crypto).
set(ARC_BUILD_ARCHIVE OFF)
set(ARC_BUILD_FS OFF)
set(ARC_BUILD_NET OFF)
set(ARC_BUILD_TAG OFF)
add_subdirectory(src_ArchiveEngine)

# ---- Exact text on the GPU (T35): font_exact runs on vk_compute, sharing the Renderer's device.
# Needs the shared vk_compute checkout and slangc; without either, --exact-text stays on the CPU model.
if(EXISTS ${VKC_DIR}/CMakeLists.txt AND EXISTS ${FONT_ENGINE_DIR}/cmake/VfeShaders.cmake)
  set(VFE_WITH_VKC ON CACHE BOOL "font_exact uses vk_compute" FORCE)
  set(VFE_VKC_DIR ${VKC_DIR} CACHE PATH "vk_compute checkout (shared)" FORCE)
  include(${FONT_ENGINE_DIR}/cmake/VfeShaders.cmake)
  set(VFE_SLANG_EXTRA_FLAGS -fp-mode precise)  # same source-order float ops as the CPU model (T11)
  vfe_compile_slang(manito_exact_kernels ${MANITO_SHADER_DIR} ${FONT_ENGINE_DIR}/shaders_src
    exact_flatten_vkc exact_area_vkc exact_resolve_vkc)
  unset(VFE_SLANG_EXTRA_FLAGS)
endif()

# ---- Manito engines (engines/<name>, each also builds alone) -----------------
# Sibling engines and the framework are located through these two variables.
set(MANITO_ENGINES_DIR ${CMAKE_CURRENT_SOURCE_DIR}/engines CACHE PATH "Manito engines")
set(MANITO_SCENES_DIR ${CMAKE_CURRENT_SOURCE_DIR}/scenes CACHE PATH "Scenes library")
foreach(e anim path tex scene render video)
  add_subdirectory(${MANITO_ENGINES_DIR}/${e} engines/${e})
endforeach()
add_subdirectory(scenes)
add_subdirectory(${MANITO_ENGINES_DIR}/parte engines/parte)
