<img src="https://github.com/raygene3d-team/raygene3d-demo/blob/main/preview.jpg" width="120" height="120">

# RayGene3D Demo

Demo is powered by RayGene3D and utilizes its most common rendering features. It presents Crytek Sponza scene including one point light with omni-shadowing and ImGUI wrapper.

Demo shows how to use:
- direct/indirect drawing
- compute/raster pipelines
- static/dynamic GPU resource management
- depth-only and forward passes

## About RayGene3D

RayGene3D provides a common interface for multiple graphics APIs. This demo builds with C++20.

The demo selects Vulkan on Windows and Linux and Metal on macOS. The Windows build also includes Direct3D 11 and 12, and the macOS build includes Vulkan.

## Requirements

- [CMake 3.25 or newer](https://cmake.org/download/) and a C++20 compiler
- The default build uses the [Vulkan SDK](https://vulkan.lunarg.com/) with DXC. Set `VULKAN_SDK` before configuring.

On Windows builds with Vulkan or Direct3D 12 copy `dxcompiler.dll` next to the executable for both Debug and Release.

On macOS the Metal backend needs the SPIRV-Cross headers and the MSL, GLSL and core libraries.
If these are installed separately, pass their installation prefix with `-DCMAKE_PREFIX_PATH=/path/to/prefix`.
Metal uses DXC for HLSL by default. For GLSL input, configure with `-DRAYGENE_MSL_LEGACY_SHADERC=ON` and install the SDK's `shaderc_combined` library.

## Graphics backends

Use a [preset](#available-presets) for the usual builds. By default Windows builds Vulkan, DX11 and DX12, Linux builds Vulkan, and macOS builds Vulkan and Metal.

For a custom build, set `RAYGENE_BACKENDS` to one or more supported names. Quote lists such as `"VULKAN;DX12"` in the shell. This setting replaces the four `RAYGENE_ENABLE_<backend>` switches. When migrating a custom build, pass your selection explicitly or use a fresh preset for platform defaults.

```sh
cmake -S . -B build/vulkan -DRAYGENE_BACKENDS=VULKAN
cmake --build build/vulkan --config Release
```

With Vulkan disabled, Direct3D 12 and the default Metal shader path still require DXC.
CMake searches the SDK and standard prefixes for `include/dxc/dxcapi.h` and the dxcompiler library.
Direct3D 11 alone requires neither DXC nor the Vulkan SDK.

To select a compiled backend at startup, add a top-level field such as `"device_api": "vulkan"` to `setup.json`.
Accepted values are `auto`, `vulkan`, `dx11`, `dx12` and `metal`.
Omitting the field or using `auto` selects the first compiled backend in this order вЂ” Metal, Vulkan, Direct3D 12, Direct3D 11.
This choice does not probe GPU capabilities. An unavailable or unknown selection stops startup and lists the compiled backends.

### Runtime GPU diagnostics

Run the built demo from the repository root to initialize the configured device and exit before loading a scene.

```powershell
./build/windows/bin/Release/raygene3d-demo.exe --gpu-info
```

The probe creates a hidden GLFW window and requires a working display. It writes to the console and `blast3d.log`, which is reset on each run.
The Vulkan backend also prints its summary during normal startup. It includes the selected GPU and driver, device API version, device-local heap sizes, queue family, enabled optional features and swapchain settings.
Heap sizes are capacities, not current free memory. Other backends report the initialized device name.

Set `"device_api": "vulkan"` to inspect Vulkan specifically. `device_ordinal` is a zero-based index into the Vulkan device list.
The selected GPU must support Vulkan 1.2 and have one queue family capable of graphics, compute and presentation to the window.
When `device_debug` is true, the backend requests the Khronos validation layer and debug utilities if available. Missing optional diagnostics produce a warning.
Initialization failures return a nonzero exit code.

## Compiling and running

Clone with submodules and extract the bundled dependencies from the repository root.

```sh
git clone https://github.com/raygene3d-team/raygene3d-demo.git --recursive
cd raygene3d-demo
cmake -E tar xf 3rdparty.zip
```

### Quick start on Windows

Run these commands from the repository root. The last command is optional. It recreates the CMake cache and configuration files when switching SDKs or troubleshooting a build.

```sh
# List available configurations
cmake --list-presets

# Configure
cmake --preset windows

# Build
cmake --build --preset windows-release

# Reconfigure from a clean CMake cache
cmake --fresh --preset windows
```

Run `./build/windows/bin/Release/raygene3d-demo.exe` from the repository root so the demo can find `setup.json` and `asset/`.

### Available presets

`CMakePresets.json` defines shared configurations. CMake lists only the presets for your host OS.
Each name in the last two columns works with both `cmake --build --preset` and `cmake --workflow --preset`.

| Configure preset | Generator | Compiled backends | Debug | Release |
| --- | --- | --- | --- | --- |
| `windows` | Visual Studio x64 | Vulkan, DX11, DX12 | `windows-debug` | `windows-release` |
| `windows-vulkan` | Visual Studio x64 | Vulkan | `windows-vulkan-debug` | `windows-vulkan-release` |
| `windows-dx11` | Visual Studio x64 | DX11 | `windows-dx11-debug` | `windows-dx11-release` |
| `windows-dx12` | Visual Studio x64 | DX12 | `windows-dx12-debug` | `windows-dx12-release` |
| `windows-ninja` | Ninja Multi-Config | Vulkan, DX11, DX12 | `windows-ninja-debug` | `windows-ninja-release` |
| `linux` | Ninja Multi-Config | Vulkan | `linux-debug` | `linux-release` |
| `macos` | Xcode | Metal, Vulkan | `macos-debug` | `macos-release` |
| `macos-metal` | Xcode | Metal | `macos-metal-debug` | `macos-metal-release` |
| `macos-vulkan` | Xcode | Vulkan | `macos-vulkan-debug` | `macos-vulkan-release` |

The Windows Visual Studio presets use CMake's default generator. If your environment overrides it, select an installed Visual Studio generator with `-G` during configuration.
For `windows-ninja`, use an x64 Developer PowerShell with Ninja on `PATH`.

### Target platforms

| Target OS | Bundled GLFW architecture | Native window API | Build requirements |
| --- | --- | --- | --- |
| Windows | x86-64 | Win32 | x64 toolchain |
| Linux | x86-64 | X11 | Ninja for the preset, Xlib and Xrandr development headers |
| macOS | ARM64 | Cocoa | Xcode for the presets, which select `arm64` explicitly |

[Platform.cmake](cmake/Platform.cmake) checks the selected target and pointer size against the bundled libraries.
The macOS archive has no Intel slice, so a universal build requires a different archive.
Linux needs an X11 display at runtime, including XWayland when using a Wayland desktop.

On the first configure, CMake compiles and links a small native GLFW program without running it.
No display or GPU is needed for this check. Use a fresh build directory when changing toolchains or architectures.
After replacing the bundled files, rerun the probe with e.g. `cmake --preset windows -U RAYGENE_GLFW_LINKS`.

[BuildSummary.cmake](cmake/BuildSummary.cmake) reports the target, compiler, generator, window API, compiled graphics backends and build options.
Vulkan and DXC paths appear only when the selected backends use them. These are build dependencies. Runtime GPU and driver capabilities are checked separately.

### Configure and build in one command

A workflow runs configuration followed by the selected build. Choose the command for your platform.

```sh
cmake --workflow --preset windows-vulkan-release
cmake --workflow --preset linux-release
cmake --workflow --preset macos-metal-debug
```

Use `cmake --list-presets=all` to see configure, build and workflow names.
Each configure preset has its own cache in `build/<preset>/`. Executables go in `bin/<configuration>/` and static libraries in `lib/<configuration>/` under that directory.
For example, run `./build/linux/bin/Release/raygene3d-demo` or `./build/macos-metal/bin/Debug/raygene3d-demo` from the repository root.

### Advanced compiler settings

| CMake cache variable | Default | Scope |
| --- | --- | --- |
| `RAYGENE_MSVC_MP_JOBS` | `4` | MSVC with Visual Studio. Limits `/MP` workers per RayGene project. Set to `0` to omit the flag. |
| `RAYGENE_ENABLE_PCH` | `ON` for MSVC, otherwise `OFF` | Private C++ precompiled headers for core, util and the demo. |
| `RAYGENE_ENABLE_UNITY` | `OFF` | Batches compatible project sources. Graphics backends stay separate. |

Visual Studio can build several projects at once, each with its own compiler workers. If memory is tight, lower both limits.
The three precompiled headers used about 730 MiB of disk space per x64 Release build tree with MSVC 19.51. Set `RAYGENE_ENABLE_PCH=OFF` to avoid that cost.

```sh
cmake --preset windows -DRAYGENE_MSVC_MP_JOBS=2
cmake --build --preset windows-release --parallel 2
```

Ninja schedules individual compilation jobs itself. Use `--parallel` to limit them.
Unity builds can speed up clean builds, but a single edit rebuilds its entire batch. To try unity in a separate build tree, run

```sh
cmake -S . -B build/windows-unity -A x64 -DRAYGENE_ENABLE_UNITY=ON -DCMAKE_RUNTIME_OUTPUT_DIRECTORY=bin
cmake --build build/windows-unity --config Release
```

The options in [CompilerOptions.cmake](cmake/CompilerOptions.cmake) leave bundled libraries alone.
For an ordinary compilation without these accelerators, configure with `-DRAYGENE_ENABLE_PCH=OFF -DRAYGENE_ENABLE_UNITY=OFF -DRAYGENE_MSVC_MP_JOBS=0`.
Options persist in each build directory. Use `cmake --fresh --preset windows` to restore the preset defaults.

### Local settings

Keep machine-specific settings in the Git-ignored `CMakeUserPresets.json` beside the shared file.
For example, a local configure preset can inherit `windows` and override `VULKAN_SDK`.

```json
{
  "version": 6,
  "configurePresets": [
    {
      "name": "windows-local",
      "inherits": "windows",
      "environment": { "VULKAN_SDK": "C:/VulkanSDK/1.4.304.0" }
    }
  ]
}
```

Replace the example path with your SDK location. Run `cmake --preset windows-local` followed by `cmake --build build/windows-local --config Release`.

## Controls

| Key | |
| :--: | :-- |
| **WASD+RF** | Camera movement |
| **F1** | Enable/Disable ImGUI |
| **F2** | Cycle through no shadows, cubemap, software tracing and hardware tracing when available |
| **F3** | Toggle between input assembly (IA) and mesh shaders when available |

The renderer starts with IA and no shadows. F2 wraps from software tracing to no shadows when hardware tracing is unavailable. F3 keeps IA active on devices without mesh shader support. The title shows the active modes. Direct requests for unavailable mesh shaders or hardware shadows fall back to IA or software-traced shadows respectively.

Support depends on the active backend. Vulkan and Direct3D 12 query the selected adapter. Direct3D 11 uses IA and skips hardware tracing. Metal exposes mesh shaders on the Metal 3 family and skips hardware shadows because its tracing pass is unimplemented.

## GPU rendering tests

The optional CTest suite runs Sponza in a real GLFW window. It requires an interactive desktop, a GPU supporting the chosen backend and the Sponza assets. Run from the repository root.

```sh
cmake --preset windows -DRAYGENE_GPU_TESTS=ON -DRAYGENE_STRICT_VALIDATION=OFF
cmake --build --preset windows-release
ctest --test-dir build/windows -C Release -L gpu --output-on-failure
```

Each rendering test renders three frames per state and exits automatically. Tests run serially because they share the asset cache and overwrite `blast3d.log`. CTest keeps the combined output in `build/windows/Testing/Temporary/LastTest.log`. The tests select their graphics API and Sponza without editing `setup.json`. They use the configured GPU ordinal and window dimensions.

| Test | Coverage |
| --- | --- |
| `dx11.shadows`, `dx12.shadows`, `vulkan.shadows` | IA with no shadows, cubemap and software tracing |
| `dx12.mesh`, `vulkan.mesh` | Mesh shaders with no shadows, cubemap and software tracing |
| `dx12.rt`, `vulkan.rt` | IA with hardware-traced shadows |
| `dx12.mesh-rt`, `vulkan.mesh-rt` | Mesh shaders with hardware-traced shadows |
| `vulkan.fallback` | Disable both optional features and verify IA with software-traced shadows |
| `vulkan.fallback-no-rt` | Disable tracing and retain mesh shaders when supported |
| `vulkan.fallback-no-mesh` | Disable mesh shaders and retain hardware tracing when supported |
| `dx11.resize`, `dx12.resize`, `vulkan.resize` | Shrink to a non-aligned size and restore. At both sizes verify presentation and matching framebuffer, swapchain and backbuffer dimensions |

Tests requiring unavailable features report **Skipped**. The fallback tests always run. They restrict optional features before Vulkan device creation, exercise the F2 and F3 handlers, request both modes directly and check presentation. Run them with `ctest --test-dir build/windows -C Release -R vulkan.fallback --output-on-failure`. These smoke tests exercise the renderer directly. Keyboard input and pixel accuracy still need separate checks.

Vulkan, Direct3D 11 and Direct3D 12 use framebuffer pixels for the swapchain, camera, screen targets and UI. The demo pauses rendering while minimized or with a zero-sized framebuffer. On resize it waits for outstanding GPU work, updates the swapchain and rebuilds screen-dependent passes while retaining scene assets. Other backends keep their existing resize behavior.

On Windows, the `pixels` tests sample the central half of the demo window in each dimension after presentation. They check that at least 10% of 2,304 samples have mean RGB brightness above 8 and that the brightness range spans at least 16 levels. The test allows three attempts for compositor startup. It detects blank or flat frames without saving screenshots. A passing result does not guarantee correct shading.

```sh
ctest --test-dir build/windows -C Release -R "[.]pixels$" --output-on-failure
```

The default Windows build registers nine Vulkan rendering tests, seventeen Vulkan failure tests, three D3D11 tests and six D3D12 tests. Each single-backend preset registers only the tests for its API. Use the corresponding build directory with CTest.

```sh
ctest --test-dir build/windows -C Release -L dx11 --output-on-failure
ctest --test-dir build/windows -C Release -L dx12 --output-on-failure
ctest --test-dir build/windows -C Release -L vulkan --output-on-failure
ctest --test-dir build/windows -C Release -R resize --output-on-failure
```

For strict validation, make sure the selected APIs have their debug layers installed (Windows Graphics Tools for Direct3D and the Vulkan SDK validation layer for Vulkan). Run

```sh
cmake --preset windows -DRAYGENE_GPU_TESTS=ON -DRAYGENE_STRICT_VALIDATION=ON
cmake --build --preset windows-release
ctest --test-dir build/windows -C Release -L gpu --output-on-failure
```

Strict mode requests Vulkan synchronization validation and fails on Vulkan validation errors, Direct3D debug queue errors or unavailable API diagnostics. Direct3D warnings are logged for review. Functional mode logs validation messages and checks execution through shutdown. Both options default to off and persist in the CMake cache.

### Vulkan cleanup on failure

With GPU tests enabled, run the failure cases from the repository root.

```sh
ctest --test-dir build/windows -C Release -L failure --output-on-failure
```

Each case runs Sponza in a separate process with Vulkan validation and debug utils, even in functional mode. Seven tests substitute `VK_ERROR_OUT_OF_DEVICE_MEMORY` for one driver call. The targets cover the lightmap accumulation image, geometry and skybox pipelines, presentation compute pipeline, UI pipeline, a shadow pipeline created during a mode switch and fragment module creation after the vertex module has succeeded. The tests do not exhaust GPU memory.

Three cases exercise shader diagnostics. The syntax and missing-include tests give DXC invalid HLSL in memory. The missing-file test requests a nonexistent shader. None of the tests edit shader assets. To run the four shader cases together, use

```sh
ctest --test-dir build/windows -C Release -R "vulkan.failure.(shader|render_3d_geometry_config)" --output-on-failure
```

For a compilation error, check stderr or `blast3d.log` for the configuration, shader path, stage, profile, entry point and DXC diagnostic. A syntax error includes the source line and column. The application exits after cleanup.

A test passes only when the demo reports the expected diagnostic in both stderr and the log, exits with code 1 and produces no validation errors or loader failures. A crash fails the test. Inspect `failure-<target>.log` in the build directory. The CTest script sets `RAYGENE_VULKAN_FAIL_AT` only for the test process. Builds configured with `RAYGENE_GPU_TESTS=OFF` omit the injection code.

Passes and batches retain the resources behind their views. During normal shutdown the backend waits for device work, releases passes and their pipelines, then releases resources and device infrastructure before destroying the device. The debug messenger stays active through device destruction. If initialization throws, the partially constructed object releases acquired handles before the exception propagates.

### Vulkan device loss

If a queue, fence, swapchain or upload operation reports `VK_ERROR_DEVICE_LOST`, the demo stops rendering and reports the failing operation in stderr and `blast3d.log`. It skips the shutdown wait on the lost device, releases Vulkan objects in dependency order and exits with code 1. Restart the demo to create a new device.

Run the seven simulated loss cases with GPU tests enabled.

```sh
ctest --test-dir build/windows -C Release -R "vulkan.failure.loss-" --output-on-failure
```

The tests cover the upload queue wait, render submission, render fence wait, swapchain image acquisition, presentation submission, presentation and the idle wait during resize. The upload case can fail during startup. The remaining cases require at least two successful presentations. The test hook waits for real GPU work to finish before substituting the error for a successful result. This exercises application cleanup without triggering a driver reset. Each case also checks that shutdown skipped the extra idle wait.

## Bundled dependencies

CMake uses the extracted `3rdparty/` tree. The tracked `3rdparty.zip` contains a project-specific subset.
Extract it into a clean directory when updating an existing checkout. Extracting over an older copy can leave obsolete files or overwrite local edits.
When repackaging, use LF for source files and keep fonts and compiled libraries byte-for-byte intact.

[ThirdParty.cmake](cmake/ThirdParty.cmake) defines the local dependency targets. Configuration does not download or update their sources.

| CMake target type | Targets |
| --- | --- |
| Static libraries | `imgui`, `xatlas`, `meshoptimizer`, `mikktspace`, `miniz` |
| Imported static library | `glfw` selects the bundled platform library and uses `glfw3d.lib` for Windows Debug builds |
| Interface libraries | `glm::glm`, `nlohmann_json::nlohmann_json`, `digestpp`, `stb`, `tinyexr`, `tinygltf`, `tinyobjloader` |

To rebuild a single compiled dependency after configuring, run e.g. `cmake --build build/windows --config Release --target imgui`.
Rebuild the demo afterwards to link the updated library. Interface targets provide include paths and dependencies without compiling extra implementation files.

| Library | Source and local integration |
| --- | --- |
| [GLFW](https://github.com/glfw/glfw/tree/15e05adf67203baf5c6c5349240208502c68b27c) | June 2021 headers and platform-specific prebuilt libraries |
| [GLM](https://github.com/g-truc/glm/tree/0.9.9.8) | Header subset for the demo and all backend sources. Restore any additional extensions from 0.9.9.8. |
| [Dear ImGui](https://github.com/ocornut/imgui/tree/v1.76) | v1.76, including the demo window and bundled fonts |
| [meshoptimizer v1.3](https://github.com/zeux/meshoptimizer/tree/v1.3) | Static CMake target with the six implementation files needed by the geometry converter. The rest of the upstream API is not bundled. |
| [MikkTSpace](https://github.com/mmikk/MikkTSpace) and [xatlas](https://github.com/jpcy/xatlas) | Tangent generation and texture atlas generation |
| [stb](https://github.com/nothings/stb) | Image loading, writing and resizing. Implementations live in `raygene3d-util/util/array.cpp`. |
| [TinyEXR v1.0.13](https://github.com/syoyo/tinyexr/tree/v1.0.13) | `array.cpp` provides the implementation. Keep `exr_reader.hh`, `streamreader.hh` and the matching `deps/miniz` sources together under `3rdparty/tinyexr/`. The `tinyexr` target links `miniz` for its consumers. |
| [TinyGLTF v2.9.7](https://github.com/syoyo/tinygltf/tree/v2.9.7) | `gltf_converter.cpp` provides the C++ implementation. CMake supplies the nlohmann and stb include directories so the upstream header needs no edits. |
| [TinyObjLoader](https://github.com/tinyobjloader/tinyobjloader/tree/866c567e646c2e241e886cd78c9753320d153a0f) | Implementation in `obj_converter.cpp` |
| [nlohmann/json v3.12.0](https://github.com/nlohmann/json/tree/v3.12.0) | The upstream single header is shared by TinyGLTF and the RayGene3D property system. |
| [digestpp](https://github.com/kerukuro/digestpp/tree/34ff2eeae397ed744d972d86b5a20f603b029fbd) | Header-only dependency of the property system |

### Updating meshoptimizer

Keep the header, implementation files and license on the same upstream tag. Review the source list in `cmake/ThirdParty.cmake` and the version check in `broker/io/mode.cpp` together.
Version 1.3 packs local triangle indices into contiguous bytes. The converter uses each meshlet's byte offset, then stores one 32-bit word per triangle with the high byte set to 255.
GPU offsets count these words. The limits remain 64 vertices and 128 triangles per meshlet.

Reconvert a scene to exercise the new optimizer. Keep vertex buffers, indices and meshlet data from the same conversion together because vertex ordering can change.
For future upgrades, check decoded triangle membership, winding and local index bounds, including empty inputs and meshlets whose triangle byte counts are not multiples of four.

## License

RayGene3D is licensed under the [MIT license](https://github.com/raygene3d-team/raygene3d-demo/blob/main/LICENSE)
