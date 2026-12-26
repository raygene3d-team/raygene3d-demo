# Match the target, which may differ from the machine running CMake.
if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
  set(RAYGENE_PLATFORM "Windows")
  set(RAYGENE_ARCH "x86_64")
  set(RAYGENE_WINDOW_API "Win32")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set(RAYGENE_PLATFORM "Linux")
  set(RAYGENE_ARCH "x86_64")
  set(RAYGENE_WINDOW_API "X11")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  set(RAYGENE_PLATFORM "macOS")
  set(RAYGENE_ARCH "arm64")
  set(RAYGENE_WINDOW_API "Cocoa")
else()
  message(FATAL_ERROR "Unsupported target '${CMAKE_SYSTEM_NAME}'. Choose Windows, Linux or macOS.")
endif()

set(target_cpu "${CMAKE_SYSTEM_PROCESSOR}")
if(APPLE AND CMAKE_OSX_ARCHITECTURES)
  set(target_cpu "${CMAKE_OSX_ARCHITECTURES}")
elseif(CMAKE_VS_PLATFORM_NAME)
  set(target_cpu "${CMAKE_VS_PLATFORM_NAME}")
elseif(MSVC_CXX_ARCHITECTURE_ID)
  set(target_cpu "${MSVC_CXX_ARCHITECTURE_ID}")
elseif(CMAKE_CXX_COMPILER_TARGET)
  string(REGEX REPLACE "-.*" "" target_cpu "${CMAKE_CXX_COMPILER_TARGET}")
endif()
string(TOLOWER "${target_cpu}" target_cpu)
if(target_cpu MATCHES "^(amd64|x64)$")
  set(target_cpu x86_64)
elseif(target_cpu STREQUAL "aarch64")
  set(target_cpu arm64)
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT target_cpu STREQUAL RAYGENE_ARCH)
  message(FATAL_ERROR
    "Bundled GLFW for ${RAYGENE_PLATFORM} requires ${RAYGENE_ARCH} (64-bit). "
    "Selected target: '${target_cpu}', pointer size: ${CMAKE_SIZEOF_VOID_P} bytes. "
    "Use the matching toolchain and preset in a fresh build directory.")
endif()

function(raygene_check_glfw)
  # Link the imported library and the native API used by main.cpp. Never run
  # the executable, so this check also works on headless build machines.
  include(CheckCXXSourceCompiles)
  include(CMakePushCheckState)
  cmake_push_check_state(RESET)
  set(CMAKE_TRY_COMPILE_TARGET_TYPE EXECUTABLE)
  set(CMAKE_REQUIRED_LIBRARIES glfw)
  foreach(location IN ITEMS IMPORTED_LOCATION IMPORTED_LOCATION_DEBUG)
    get_target_property(library glfw ${location})
    if(library AND NOT EXISTS "${library}")
      message(FATAL_ERROR "Missing bundled GLFW library: ${library}. Extract the current 3rdparty.zip.")
    endif()
  endforeach()
  check_cxx_source_compiles([=[
    #define GLFW_INCLUDE_NONE
    #include <glfw/glfw3.h>
    #if defined(_WIN32)
      #define GLFW_EXPOSE_NATIVE_WIN32
    #elif defined(__linux__)
      #define GLFW_EXPOSE_NATIVE_X11
    #elif defined(__APPLE__)
      #define GLFW_EXPOSE_NATIVE_COCOA
    #endif
    #include <glfw/glfw3native.h>
    int main() {
      if (!glfwInit()) return 1;
      glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
      GLFWwindow* window = glfwCreateWindow(1, 1, "probe", nullptr, nullptr);
      if (!window) return 1;
      #if defined(_WIN32)
        return glfwGetWin32Window(window) == nullptr;
      #elif defined(__linux__)
        return !glfwGetX11Display() || !glfwGetX11Window(window);
      #elif defined(__APPLE__)
        return glfwGetCocoaWindow(window) == nullptr;
      #else
        #error Unsupported native window API
      #endif
    }
  ]=] RAYGENE_GLFW_LINKS)
  cmake_pop_check_state()
  if(NOT RAYGENE_GLFW_LINKS)
    unset(RAYGENE_GLFW_LINKS CACHE)
    message(FATAL_ERROR
      "Cannot compile and link bundled GLFW for ${RAYGENE_PLATFORM} ${RAYGENE_ARCH} "
      "(${RAYGENE_WINDOW_API}). Check the extracted 3rdparty.zip, toolchain and "
      "native development headers (Xlib and Xrandr on Linux).")
  endif()
endfunction()
