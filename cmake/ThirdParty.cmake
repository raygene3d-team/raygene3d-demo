include_guard(GLOBAL)

# The demo uses the local, versioned subset from 3rdparty.zip.
set(THIRDPARTY_DIR "${CMAKE_CURRENT_LIST_DIR}/../3rdparty")
if(NOT EXISTS "${THIRDPARTY_DIR}/meshoptimizer/src/meshletutils.cpp" OR
   NOT EXISTS "${THIRDPARTY_DIR}/spdlog/src/spdlog.cpp")
  message(FATAL_ERROR "Extract the current 3rdparty.zip in the project root before configuring.")
endif()

# Public headers use directory-qualified includes such as <glm/glm.hpp>.
foreach(dep IN ITEMS glm nlohmann_json digestpp stb tinyexr tinygltf tinyobjloader)
  add_library(${dep} INTERFACE)
  target_include_directories(${dep} INTERFACE "${THIRDPARTY_DIR}")
endforeach()
add_library(glm::glm ALIAS glm)
add_library(nlohmann_json::nlohmann_json ALIAS nlohmann_json)

# TinyGLTF also includes json.hpp and stb_image.h by basename.
target_include_directories(tinygltf INTERFACE
  "${THIRDPARTY_DIR}/nlohmann"
  "${THIRDPARTY_DIR}/stb"
)
target_link_libraries(tinygltf INTERFACE nlohmann_json::nlohmann_json stb)

add_library(miniz STATIC "${THIRDPARTY_DIR}/tinyexr/miniz.c")
target_include_directories(miniz PUBLIC "${THIRDPARTY_DIR}/tinyexr")
target_link_libraries(tinyexr INTERFACE miniz)

add_library(imgui STATIC
  "${THIRDPARTY_DIR}/imgui/imgui.cpp"
  "${THIRDPARTY_DIR}/imgui/imgui_demo.cpp"
  "${THIRDPARTY_DIR}/imgui/imgui_draw.cpp"
  "${THIRDPARTY_DIR}/imgui/imgui_widgets.cpp"
)
add_library(xatlas STATIC "${THIRDPARTY_DIR}/xatlas/xatlas.cpp")
add_library(mikktspace STATIC "${THIRDPARTY_DIR}/mikktspace/mikktspace.c")
foreach(dep IN ITEMS imgui xatlas mikktspace)
  target_include_directories(${dep} INTERFACE "${THIRDPARTY_DIR}")
endforeach()

# Only the v1.3 implementation units used by the geometry converter.
set(MESHOPT_DIR "${THIRDPARTY_DIR}/meshoptimizer/src")
add_library(meshoptimizer STATIC
  "${MESHOPT_DIR}/meshoptimizer.h"
  "${MESHOPT_DIR}/allocator.cpp"
  "${MESHOPT_DIR}/clusterizer.cpp"
  "${MESHOPT_DIR}/meshletutils.cpp"
  "${MESHOPT_DIR}/overdrawoptimizer.cpp"
  "${MESHOPT_DIR}/vcacheoptimizer.cpp"
  "${MESHOPT_DIR}/vfetchoptimizer.cpp"
)
target_include_directories(meshoptimizer PUBLIC "${MESHOPT_DIR}")

# spdlog v1.15.3, compiled with its bundled fmt.
find_package(Threads REQUIRED)
set(SPDLOG_DIR "${THIRDPARTY_DIR}/spdlog")
add_library(spdlog STATIC
  "${SPDLOG_DIR}/src/spdlog.cpp"
  "${SPDLOG_DIR}/src/stdout_sinks.cpp"
  "${SPDLOG_DIR}/src/color_sinks.cpp"
  "${SPDLOG_DIR}/src/file_sinks.cpp"
  "${SPDLOG_DIR}/src/async.cpp"
  "${SPDLOG_DIR}/src/cfg.cpp"
  "${SPDLOG_DIR}/src/bundled_fmtlib_format.cpp"
)
target_compile_definitions(spdlog PUBLIC SPDLOG_COMPILED_LIB)
if(MSVC)
  # Bundled fmt requires UTF-8 in both spdlog and consumers of its headers.
  target_compile_options(spdlog PUBLIC /utf-8)
endif()
target_include_directories(spdlog PUBLIC "${SPDLOG_DIR}/include")
target_link_libraries(spdlog PUBLIC Threads::Threads)

set_target_properties(spdlog imgui xatlas mikktspace meshoptimizer miniz PROPERTIES FOLDER "Third Party")

add_library(glfw STATIC IMPORTED)
target_include_directories(glfw INTERFACE "${THIRDPARTY_DIR}")
set(GLFW_LIB_DIR "${THIRDPARTY_DIR}/glfw/lib")
if(WIN32)
  set_target_properties(glfw PROPERTIES
    IMPORTED_LOCATION "${GLFW_LIB_DIR}/win64/glfw3.lib"
    IMPORTED_LOCATION_DEBUG "${GLFW_LIB_DIR}/win64/glfw3d.lib"
  )
elseif(APPLE)
  set_target_properties(glfw PROPERTIES IMPORTED_LOCATION "${GLFW_LIB_DIR}/macos/libglfw3.a")
  target_link_libraries(glfw INTERFACE
    "$<LINK_LIBRARY:FRAMEWORK,AppKit>"
    "$<LINK_LIBRARY:FRAMEWORK,IOKit>"
  )
else()
  set_target_properties(glfw PROPERTIES IMPORTED_LOCATION "${GLFW_LIB_DIR}/linux/libglfw3.a")
  target_link_libraries(glfw INTERFACE Threads::Threads ${CMAKE_DL_LIBS})
endif()
