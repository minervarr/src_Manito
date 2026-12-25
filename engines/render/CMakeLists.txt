# SPDX-License-Identifier: AGPL-3.0-or-later
# manito_render: offline (headless) frame renderer on top of vk_canvas_gpu.
# Standalone: `cmake -S engines/render -B build && cmake --build build && ctest` (finds
# ../../framework/vk_canvas; override with -DMANITO_FRAMEWORK_DIR=...). Needs slangc to
# compile the shaders into <build>/assets/shaders.
cmake_minimum_required(VERSION 3.22)
if(NOT DEFINED PROJECT_NAME)
  project(manito_render LANGUAGES C CXX)  # C: the framework builds FreeType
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
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  enable_testing()
endif()

add_library(manito_render STATIC src/frame_renderer.cc src/x11_surface.cc)
find_package(X11 QUIET)  # optional: surface for drivers without VK_EXT_headless_surface
if(X11_FOUND)
  set_source_files_properties(src/x11_surface.cc PROPERTIES COMPILE_DEFINITIONS "MANITO_HAVE_X11;VK_USE_PLATFORM_XLIB_KHR")
  target_compile_definitions(manito_render PRIVATE MANITO_HAVE_X11)
  target_include_directories(manito_render SYSTEM PRIVATE ${X11_INCLUDE_DIR})
  target_link_libraries(manito_render PRIVATE ${X11_X11_LIB})
endif()
add_library(manito::render ALIAS manito_render)
target_include_directories(manito_render PUBLIC include)
target_compile_features(manito_render PUBLIC cxx_std_17)
target_link_libraries(manito_render PUBLIC vk_canvas_engine)
# Exact text on the GPU: font_exact (from the shared font engine) runs on vk_compute, which adopts the
# Renderer's own device. Only when the top level (or this file) built vk_compute.
if(TARGET font_exact AND TARGET vkc AND VFE_WITH_VKC)
  target_link_libraries(manito_render PUBLIC font_exact vkc)
  target_compile_definitions(manito_render PRIVATE MANITO_HAVE_VKC)
  if(TARGET manito_exact_kernels)
    add_dependencies(manito_render manito_exact_kernels)
  endif()
endif()
target_include_directories(manito_render PRIVATE ${FONT_ENGINE_DIR}/core)
target_compile_options(manito_render PRIVATE -ffunction-sections -fdata-sections -Wall -Wextra)
add_dependencies(manito_render manito_shaders)
target_include_directories(manito_render SYSTEM PRIVATE ${VK_CANVAS_DIR}/core/capture)  # stb_image_write.h only
target_compile_definitions(manito_render PUBLIC
  MANITO_ASSET_ROOT="${CMAKE_BINARY_DIR}/assets/")
