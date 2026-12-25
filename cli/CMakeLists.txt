# SPDX-License-Identifier: AGPL-3.0-or-later
add_executable(manito src/main.cc)
target_link_libraries(manito PRIVATE manito_scenes manito_render manito_video manito_parte manito_tex)
