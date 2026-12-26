# Apply build accelerators only to project code, after all targets exist.
option(RAYGENE_ENABLE_PCH "Precompile frequently used RayGene C++ headers" ${MSVC})
option(RAYGENE_ENABLE_UNITY "Batch compatible RayGene sources for clean builds" OFF)

set(raygene_targets ${NAME}-core ${NAME}-util ${NAME}-wrap ${NAME}-demo)

# Ninja already schedules individual translation units. MSBuild can compile
# several projects concurrently, so limit the number of workers per project.
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" AND CMAKE_GENERATOR MATCHES "Visual Studio")
  set(RAYGENE_MSVC_MP_JOBS 4 CACHE STRING "MSVC compiler processes per project (0 disables /MP)")
  if(NOT RAYGENE_MSVC_MP_JOBS MATCHES "^(0|[1-9][0-9]*)$")
    message(FATAL_ERROR "RAYGENE_MSVC_MP_JOBS must be a nonnegative integer")
  endif()
  if(RAYGENE_MSVC_MP_JOBS GREATER 0)
    foreach(target IN LISTS raygene_targets)
      target_compile_options(${target} PRIVATE "/MP${RAYGENE_MSVC_MP_JOBS}")
    endforeach()
  endif()
endif()

if(RAYGENE_ENABLE_PCH)
  target_precompile_headers(${NAME}-core PRIVATE
    "$<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/raygene3d-wrap/base.h>")
  foreach(target IN ITEMS ${NAME}-util ${NAME}-demo)
    target_precompile_headers(${target} PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/raygene3d-util/util/property.h")
  endforeach()
endif()

if(RAYGENE_ENABLE_UNITY)
  set_target_properties(${NAME}-demo ${NAME}-util ${NAME}-wrap PROPERTIES
    UNITY_BUILD ON UNITY_BUILD_BATCH_SIZE 4)
  # Keep implementation macros and GLFW native platform flags file-local.
  set_source_files_properties(main.cpp broker/io/mode/gltf_converter.cpp
    broker/io/mode/obj_converter.cpp PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
  set_source_files_properties(raygene3d-util/util/array.cpp
    TARGET_DIRECTORY ${NAME}-util PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)

  # MSBuild checks object names even for sources compiled inside unity files.
  if(CMAKE_GENERATOR MATCHES "Visual Studio")
    foreach(component IN ITEMS render_3d io lightmap)
      set_source_files_properties(broker/${component}/mode.cpp broker/${component}/scope.cpp
        PROPERTIES VS_SETTINGS "ObjectFileName=$(IntDir)${component}_%(Filename).obj")
    endforeach()
  endif()

  # Core assigns a separate C++ unity group to each backend.
  set_target_properties(${NAME}-core PROPERTIES UNITY_BUILD ON UNITY_BUILD_MODE GROUP)
endif()

mark_as_advanced(RAYGENE_ENABLE_PCH RAYGENE_ENABLE_UNITY RAYGENE_MSVC_MP_JOBS)
