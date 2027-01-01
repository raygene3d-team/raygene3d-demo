cmake_minimum_required(VERSION 3.25)

project(raygene3d LANGUAGES C CXX)
set(NAME ${PROJECT_NAME})

include(cmake/Platform.cmake)

if(APPLE)
  enable_language(OBJCXX)
  set(CMAKE_OBJCXX_STANDARD 23)
  set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
  set(CMAKE_OBJCXX_EXTENSIONS OFF)
endif()

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Choose the type of build" FORCE)
endif()

if(NOT DEFINED CMAKE_RUNTIME_OUTPUT_DIRECTORY)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/bin")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_definitions(NOMINMAX)
if(MSVC)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

include(cmake/ThirdParty.cmake)
raygene_check_glfw()

set(brokers
  broker/environment_broker
  broker/io_broker
  broker/lightmap_broker
  broker/photonmap_broker
  broker/render_3d_broker
  broker/render_ui_broker
  broker/scene_broker
  broker/trace_broker
  broker/xatlas_broker
  broker/render_3d/mode
  broker/render_3d/scope
  broker/render_3d/mode/no_shadow
  broker/render_3d/mode/cubemap_shadow
  broker/render_3d/mode/sw_traced_shadow
  broker/render_3d/mode/hw_traced_shadow
  broker/lightmap/mode
  broker/lightmap/scope
  broker/lightmap/mode/sw_traced_atlas
  broker/lightmap/mode/hw_traced_atlas
  broker/io/mode
  broker/io/scope
  broker/io/mode/gltf_converter
  broker/io/mode/obj_converter
)
set(sources main.cpp)
foreach(file IN LISTS brokers)
  list(APPEND sources ${file}.cpp ${file}.h)
endforeach()
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${sources})
add_executable(${NAME}-demo ${sources})
set_target_properties(${NAME}-demo PROPERTIES
  VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
  XCODE_GENERATE_SCHEME ON
  XCODE_SCHEME_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)

add_subdirectory(${NAME}-wrap)
add_subdirectory(${NAME}-util)
# Use the core's full platform defaults even in older single-backend build trees.
unset(RAYGENE_BACKENDS CACHE)
add_subdirectory(${NAME}-core)
# Keep the resolved list for tests and the build summary, not as a user option.
set(RAYGENE_BACKENDS "${RAYGENE_BACKENDS}")
unset(RAYGENE_BACKENDS CACHE)

# Public property and type headers expose these dependencies to consumers.
target_link_libraries(${NAME}-util
  PUBLIC glm::glm nlohmann_json::nlohmann_json digestpp
  PRIVATE stb tinyexr ${NAME}-log
)
target_link_libraries(${NAME}-core PRIVATE ${NAME}-log)
target_link_libraries(${NAME}-wrap PUBLIC ${NAME}-util ${NAME}-core)

target_link_libraries(${NAME}-demo PRIVATE
  ${NAME}-wrap
  imgui xatlas meshoptimizer mikktspace glfw
  tinygltf tinyobjloader stb
)

include(cmake/CompilerOptions.cmake)

# main.cpp creates a CAMetalLayer for both macOS graphics backends.
if(APPLE)
  target_compile_options(${NAME}-demo PRIVATE
    $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>
    $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc-exceptions>)
  set_source_files_properties(main.cpp PROPERTIES LANGUAGE OBJCXX SKIP_PRECOMPILE_HEADERS ON)
  target_link_libraries(${NAME}-demo PRIVATE
    "$<LINK_LIBRARY:FRAMEWORK,QuartzCore>"
    "$<LINK_LIBRARY:FRAMEWORK,Metal>"
  )
endif()

# Use the runtime from the same SDK as the DXC import library.
if(WIN32 AND RAYGENE_DXC_LIBRARY)
  get_filename_component(dxc_lib_dir "${RAYGENE_DXC_LIBRARY}" DIRECTORY)
  find_file(RAYGENE_DXC_DLL NAMES dxcompiler.dll
    HINTS "${dxc_lib_dir}/../Bin" "${dxc_lib_dir}"
    NO_DEFAULT_PATH NO_CACHE REQUIRED)
  add_custom_command(TARGET ${NAME}-demo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${RAYGENE_DXC_DLL}" "$<TARGET_FILE_DIR:${NAME}-demo>"
    VERBATIM
  )
endif()

option(RAYGENE_GPU_TESTS "Build and register windowed GPU smoke tests" OFF)
option(RAYGENE_CPU_TESTS "Build and register CPU utility tests" OFF)
if(RAYGENE_GPU_TESTS OR RAYGENE_CPU_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

include(cmake/BuildSummary.cmake)
