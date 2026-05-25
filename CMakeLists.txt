cmake_minimum_required(VERSION 3.20)
project(vulkan_template LANGUAGES CXX)

# C++20
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# compile_commands.json
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Vulkan REQUIRED)
find_package(SDL2 REQUIRED)
find_package(glm REQUIRED)

add_executable(vk_template
  src/main.cpp
  src/render/renderer.cpp
)

target_include_directories(vk_template PRIVATE
  include
  src
  third_party
)

target_link_libraries(vk_template PRIVATE
  Vulkan::Vulkan
  SDL2::SDL2
  glm::glm
)

target_compile_definitions(vk_template PRIVATE
  GLM_FORCE_DEPTH_ZERO_TO_ONE
  GLM_FORCE_RADIANS
)

target_compile_options(vk_template PRIVATE
  -Wall -Wextra -Wpedantic -Wno-missing-field-initializers
)

find_program(GLSLC glslc REQUIRED)

set(SHADER_SRC_DIR ${CMAKE_SOURCE_DIR}/shaders)
set(SHADER_OUT_DIR ${CMAKE_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${SHADER_OUT_DIR})

set(SHADER_SOURCES
  triangle.vert
  triangle.frag
)

set(SPV_FILES "")
foreach(SHADER ${SHADER_SOURCES})
  set(SRC ${SHADER_SRC_DIR}/${SHADER})
  set(OUT ${SHADER_OUT_DIR}/${SHADER}.spv)
  add_custom_command(
    OUTPUT ${OUT}
    COMMAND ${GLSLC} ${SRC} -o ${OUT}
    DEPENDS ${SRC}
    COMMENT "glslc ${SHADER}"
    VERBATIM
  )
  list(APPEND SPV_FILES ${OUT})
endforeach()

add_custom_target(shaders DEPENDS ${SPV_FILES})
add_dependencies(vk_template shaders)

