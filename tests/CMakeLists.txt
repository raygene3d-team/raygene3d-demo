if(RAYGENE_CPU_TESTS)
  add_executable(logging_tests logging_tests.cpp)
  target_link_libraries(logging_tests PRIVATE ${NAME}-log)
  set_target_properties(logging_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
  add_test(NAME cpu.logging COMMAND logging_tests)
  set_tests_properties(cpu.logging PROPERTIES LABELS cpu)

  add_executable(property_tests property_tests.cpp)
  target_link_libraries(property_tests PRIVATE ${NAME}-util)
  set_target_properties(property_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
  add_test(NAME cpu.property COMMAND property_tests)
  set_tests_properties(cpu.property PROPERTIES LABELS cpu)
endif()

if(NOT RAYGENE_GPU_TESTS)
  return()
endif()

target_compile_definitions(${NAME}-demo PRIVATE RAYGENE_GPU_TESTS)
option(RAYGENE_STRICT_VALIDATION "Fail GPU tests on graphics API validation errors" OFF)

function(raygene_gpu_tests api)
  if(WIN32)
    list(APPEND ARGN pixels)
  endif()
  foreach(scenario IN LISTS ARGN)
    add_test(NAME ${api}.${scenario} COMMAND ${NAME}-demo --${api}-smoke ${scenario})
    set_tests_properties(${api}.${scenario} PROPERTIES
      WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}" LABELS "gpu;${api}"
      RUN_SERIAL TRUE TIMEOUT 240 SKIP_RETURN_CODE 77)
    if(api STREQUAL "metal")
      set_tests_properties(${api}.${scenario} PROPERTIES
        ENVIRONMENT "MTL_DEBUG_LAYER=1" FAIL_REGULAR_EXPRESSION "MTL command buffer error")
    elseif(RAYGENE_STRICT_VALIDATION)
      if(api STREQUAL "vulkan")
        set_tests_properties(${api}.${scenario} PROPERTIES
          ENVIRONMENT "VK_LAYER_VALIDATE_SYNC=true;VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT"
          FAIL_REGULAR_EXPRESSION "Validation Error;VUID-;SYNC-HAZARD-;validation off;debug utils off;debug messenger unavailable")
      else()
        set_tests_properties(${api}.${scenario} PROPERTIES FAIL_REGULAR_EXPRESSION "D3D error;D3D debug layer unavailable")
      endif()
    endif()
  endforeach()
endfunction()

if(VULKAN IN_LIST RAYGENE_BACKENDS)
  target_link_libraries(${NAME}-demo PRIVATE Vulkan::Headers)
  target_compile_definitions(${NAME}-demo PRIVATE RAYGENE_TEST_VULKAN)
  raygene_gpu_tests(vulkan shadows mesh rt mesh-rt resize fallback fallback-no-rt fallback-no-mesh)
  target_compile_definitions(${NAME}-core PRIVATE RAYGENE_VULKAN_FAULT_TESTS)
  foreach(fault IN ITEMS lightmaps_accum render_3d_geometry_batch render_3d_skybox_batch
                         render_3d_present_batch imgui_layout render_3d_shadowmap_batch
                         shader-syntax shader-include shader-file render_3d_geometry_config.frag
                         loss-vkQueueWaitIdle-upload loss-vkQueueSubmit-render loss-vkWaitForFences-render
                         loss-vkAcquireNextImageKHR loss-vkQueueSubmit-present loss-vkQueuePresentKHR
                         loss-vkDeviceWaitIdle-resize)
    add_test(NAME vulkan.failure.${fault} COMMAND "${CMAKE_COMMAND}"
      "-DDEMO=$<TARGET_FILE:${NAME}-demo>" "-DFAULT=${fault}"
      "-DLOG_DIR=${CMAKE_BINARY_DIR}" -P "${CMAKE_CURRENT_SOURCE_DIR}/vulkan_failure.cmake")
    set_tests_properties(vulkan.failure.${fault} PROPERTIES
      WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}" LABELS "gpu;vulkan;failure"
      RUN_SERIAL TRUE TIMEOUT 240)
  endforeach()
endif()
if(DX11 IN_LIST RAYGENE_BACKENDS)
  raygene_gpu_tests(dx11 shadows resize)
endif()
if(DX12 IN_LIST RAYGENE_BACKENDS)
  raygene_gpu_tests(dx12 shadows mesh rt mesh-rt resize)
endif()
if(METAL IN_LIST RAYGENE_BACKENDS)
  raygene_gpu_tests(metal shadows mesh resize rt mesh-rt)
endif()
