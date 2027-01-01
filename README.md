<img src="https://github.com/raygene3d-team/raygene3d-demo/blob/main/preview.jpg" width="120" height="120">

# RayGene3D Demo

Demo is powered by RayGene3D and utilizes its most common rendering features. It presents Crytek Sponza scene including one point light with omni-shadowing and ImGUI wrapper.

Demo shows how to use:
- direct/indirect drawing
- compute/raster pipelines
- static/dynamic GPU resource management
- depth-only and forward passes

## About RayGene3D

RayGene3D provides a common interface for multiple graphics APIs. This demo builds with C++23.

Each build includes every graphics backend supported on the target platform. Select the active backend in [setup.json](setup.json).

## Requirements

- [CMake 3.25 or newer](https://cmake.org/download/) and a C++23 compiler
- The build uses the [Vulkan SDK](https://vulkan.lunarg.com/) with DXC. Set `VULKAN_SDK` before configuring.

On Windows, CMake copies `dxcompiler.dll` next to the executable after linking.

On macOS the Metal backend needs the SPIRV-Cross headers and the MSL, GLSL and core libraries.
If these are installed separately, pass their installation prefix with `-DCMAKE_PREFIX_PATH=/path/to/prefix`.
Metal uses DXC for HLSL by default. For GLSL input, configure with `-DRAYGENE_MSL_LEGACY_SHADERC=ON` and install the SDK's `shaderc_combined` library.

## Graphics backends

Build once with a [platform preset](#available-presets). Set the top-level `device_api` field in `setup.json`, save it and restart the demo. Switching APIs requires no rebuild. The demo ignores the old `RAYGENE_BACKENDS` cache setting.

| Platform | Supported values | Default (`auto`) |
| --- | --- | --- |
| macOS | `metal`, `vulkan` | Metal |
| Windows | `vulkan`, `dx11`, `dx12` | Vulkan |
| Linux | `vulkan` | Vulkan |

For example, set `"device_api": "vulkan"` to use Vulkan on macOS. Use `"device_api": "auto"` or omit the field for a portable configuration. Automatic selection uses the platform default without probing GPU capabilities. An unavailable or unknown selection stops startup and lists the compiled backends.

In VS Code, select the demo for your platform in Run and Debug. Use F5 to debug or Ctrl+F5 to run without debugging. Both use the same Debug executable and read `setup.json` from the repository root.

### Runtime GPU diagnostics

Run the built demo from the repository root to initialize the configured device and exit before loading a scene.

```powershell
./build/windows/bin/Release/raygene3d-demo.exe --gpu-info
```

The probe creates a hidden GLFW window and requires a working display. Each launch prints the path to a new `logs/blast3d_YYYY-MM-DD_HH-MM-SS.log` file under the working directory. The timestamp uses local time. Launches in the same second get numeric suffixes such as `_1`. Console entries include the local date, time with milliseconds and severity. The file also includes the source filename and line number.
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
| `windows-ninja` | Ninja Multi-Config | Vulkan, DX11, DX12 | `windows-ninja-debug` | `windows-ninja-release` |
| `linux` | Ninja Multi-Config | Vulkan | `linux-debug` | `linux-release` |
| `macos` | Xcode | Metal, Vulkan | `macos-debug` | `macos-release` |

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
Vulkan and DXC are build dependencies on all platforms. Runtime GPU and driver capabilities are checked separately.

### Configure and build in one command

A workflow runs configuration followed by the selected build. Choose the command for your platform.

```sh
cmake --workflow --preset windows-release
cmake --workflow --preset linux-release
cmake --workflow --preset macos-debug
```

Use `cmake --list-presets=all` to see configure, build and workflow names.
Each configure preset has its own cache in `build/<preset>/`. Executables go in `bin/<configuration>/` and static libraries in `lib/<configuration>/` under that directory.
For example, run `./build/linux/bin/Release/raygene3d-demo` or `./build/macos/bin/Debug/raygene3d-demo` from the repository root.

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

## Logging and assertions

Include `raygene3d-wrap/log.h` directly or use the existing `base.h` include. The demo, wrap, core and util targets share one `RayGene3D::Logger`. Configure it before the first log message. Later calls to `Initialize()` keep the same session.

```cpp
using RayGene3D::Logger;
Logger::Settings settings;
settings.console_level = Logger::Level::Info;
settings.file_level = Logger::Level::Debug;
Logger::Initialize(settings);
BLAST_INFO("Initialized device: %s", device->GetName().c_str());
```

The defaults show Debug and higher in both outputs. Use `Logger::SetConsoleLevel` and `Logger::SetFileLevel` to adjust them independently. Set `settings.timestamped = false` to truncate a fixed log file at startup. `Logger::GetFilePath()` returns the active path or an empty string when file logging is unavailable.

The logger writes synchronously and flushes each enabled output after every message. A single mutex keeps console and file records in the same order across threads. File failures disable file output while console logging remains available. Set `settings.colored = false` to disable automatic terminal colors.

After initialization the logger formats each message in a 1,024-byte local buffer and writes the prefix separately. The logger makes no explicit heap allocations on this path. Standard library formatting, time conversion and I/O may allocate internally.

- `BLAST_LOG` is an alias for `BLAST_INFO`. The severity macros accept printf-style arguments. Logger setup, output and flushing are non-throwing. Failed writes can be dropped. The message body is limited to 1,023 bytes including the ` [truncated]` marker when needed. Timestamps, severity and source locations are added separately.
- `BLAST_ASSERT(condition)` evaluates its expression exactly once in every build, even with `NDEBUG` defined. A failed assertion throws `std::runtime_error` with the expression, file, line and function. The demo’s top-level exception handler logs the failure and exits with code 1.

## Controls

| Key | |
| :--: | :-- |
| **WASD+RF** | Camera movement |
| **F1** | Enable/Disable ImGUI |
| **F2** | Cycle through no shadows, cubemap, software tracing and hardware tracing when available |
| **F3** | Toggle between input assembly (IA) and mesh shaders when available |

The renderer starts with IA and no shadows. F2 wraps from software tracing to no shadows when hardware tracing is unavailable. F3 keeps IA active on devices without mesh shader support. The title shows the active modes. Direct requests for unavailable mesh shaders or hardware shadows fall back to IA or software-traced shadows respectively.

Support depends on the active backend. Vulkan and Direct3D 12 query the selected adapter. Direct3D 11 uses IA and skips hardware tracing. Metal exposes mesh shaders on the Metal 3 family and skips hardware shadows because its tracing pass is unimplemented.

## Raw and Property access

- Use `GetItems<T>()` or `GetRawItems<T>()` for a read-only view and `AccessItems<T>()` or `AccessRawItems<T>()` for a writable view. The default element type is `uint8_t`. Spans borrow storage and become invalid when the storage is freed or replaced.
- Typed operations require a whole number of compatible elements. Use byte access for mixed layouts. A range may start at the end of a buffer. For checked individual elements use `GetItem<T>()` and `SetItem()`, or `GetRawItem<T>()` and `SetRawItem()` on a property.
- `GetObjectItem`, `GetArrayItem`, and `FindObjectItem` return owning handles by value. `FindObjectItem` returns an empty handle for missing or null entries. Use `HasObjectItem` on an object to distinguish them.
- Vector and matrix writes detach shared components. A previously acquired handle keeps its original value.

## Property serialization

New property documents wrap the original payload in `{"version": 2, "root": ...}`. Unversioned files still load. The top-level combination of `version` and `root` identifies a versioned document. Unknown versions are rejected. `ParseJSON` continues to read plain configuration data.

The payload uses ordinary JSON numbers. After a file round trip, nonnegative integers load as unsigned and negative integers as signed. Binary references remain digest strings. JSON null loads as undefined, and null object pointers are omitted.

## CPU property tests

Run the raw buffer and property persistence tests without opening a window. The tests use a temporary working directory.

```sh
cmake -S . -B build/property -DRAYGENE_CPU_TESTS=ON
cmake --build build/property --config Release --target property_tests
ctest --test-dir build/property -C Release -L cpu --output-on-failure
```

Property conversion allows 128 levels of nesting. The cumulative binary limit is 4 GiB per document. Each reference counts separately because loading creates a separate buffer.

Saves publish content-addressed binaries before replacing the JSON file. A failed save can leave unreferenced binaries in the cache. Loading checks each binary against its filename digest to detect accidental corruption. A missing local cache manifest leaves the output unchanged. Invalid files and failed writes raise exceptions.

## GPU rendering tests

The optional CTest suite runs Sponza in a real GLFW window. It requires an interactive desktop, a GPU supporting the chosen backend and the Sponza assets. Run from the repository root.

```sh
cmake --preset windows -DRAYGENE_GPU_TESTS=ON -DRAYGENE_STRICT_VALIDATION=OFF
cmake --build --preset windows-release
ctest --test-dir build/windows -C Release -L gpu --output-on-failure
```

On macOS, run the native Metal tests with Metal API validation enabled by CTest.

```sh
cmake --preset macos -DRAYGENE_GPU_TESTS=ON
cmake --build --preset macos-release
ctest --test-dir build/macos -C Release -L metal --output-on-failure
```

Each rendering test renders three frames per state and exits automatically. Tests run serially because they share the asset cache. CTest keeps the combined output in `build/<preset>/Testing/Temporary/LastTest.log`. The tests select their graphics API and Sponza without editing `setup.json`. They use the configured GPU ordinal and window dimensions.

| Test | Coverage |
| --- | --- |
| `dx11.shadows`, `dx12.shadows`, `vulkan.shadows`, `metal.shadows` | IA with no shadows, cubemap and software tracing |
| `dx12.mesh`, `vulkan.mesh`, `metal.mesh` | Mesh shaders with no shadows, cubemap and software tracing |
| `dx12.rt`, `vulkan.rt`, `metal.rt` | IA with hardware-traced shadows |
| `dx12.mesh-rt`, `vulkan.mesh-rt`, `metal.mesh-rt` | Mesh shaders with hardware-traced shadows |
| `vulkan.fallback` | Disable both optional features and verify IA with software-traced shadows |
| `vulkan.fallback-no-rt` | Disable tracing and retain mesh shaders when supported |
| `vulkan.fallback-no-mesh` | Disable mesh shaders and retain hardware tracing when supported |
| `dx11.resize`, `dx12.resize`, `vulkan.resize`, `metal.resize` | Shrink to a non-aligned size and restore. At both sizes verify presentation and matching framebuffer, swapchain and backbuffer dimensions |

Tests requiring unavailable features report **Skipped**. The fallback tests always run. They restrict optional features before Vulkan device creation, exercise the F2 and F3 handlers, request both modes directly and check presentation. Run them with `ctest --test-dir build/windows -C Release -R vulkan.fallback --output-on-failure`. These smoke tests exercise the renderer directly. Keyboard input and pixel accuracy still need separate checks.

All backends use framebuffer pixels for the presentation surface, camera, screen targets and UI. The demo pauses rendering while minimized or with a zero-sized framebuffer. On resize it waits for outstanding GPU work, updates the swapchain or Metal drawable size and rebuilds screen-dependent passes while retaining scene assets.

On Windows, the `pixels` tests sample the central half of the demo window in each dimension after presentation. They check that at least 10% of 2,304 samples have mean RGB brightness above 8 and that the brightness range spans at least 16 levels. The test allows three attempts for compositor startup. It detects blank or flat frames without saving screenshots. A passing result does not guarantee correct shading.

```sh
ctest --test-dir build/windows -C Release -R "[.]pixels$" --output-on-failure
```

The default Windows build registers nine Vulkan rendering tests, seventeen Vulkan failure tests, three D3D11 tests and six D3D12 tests. Use CTest labels to select a backend for testing.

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

For a compilation error, check stderr or the session log in `logs/` for the configuration, shader path, stage, profile, entry point and DXC diagnostic. A syntax error includes the source line and column. The application exits after cleanup.

A test passes only when the demo reports the expected diagnostic in both stderr and the log, exits with code 1 and produces no validation errors or loader failures. A crash fails the test. Inspect `failure-<target>.log` in the build directory. The CTest script sets `RAYGENE_VULKAN_FAIL_AT` only for the test process. Builds configured with `RAYGENE_GPU_TESTS=OFF` omit the injection code.

Passes and batches retain the resources behind their views. During normal shutdown the backend waits for device work, releases passes and their pipelines, then releases resources and device infrastructure before destroying the device. The debug messenger stays active through device destruction. If initialization throws, the partially constructed object releases acquired handles before the exception propagates.

### Vulkan device loss

If a queue, fence, swapchain or upload operation reports `VK_ERROR_DEVICE_LOST`, the demo stops rendering and reports the failing operation in stderr and the session log in `logs/`. It skips the shutdown wait on the lost device, releases Vulkan objects in dependency order and exits with code 1. Restart the demo to create a new device.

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
