# Usable lifecycle

[Usable](raygene3d-wrap/base.h#L298) retains `Use()` and a virtual destructor. Construction or a factory returns a ready object. Cleanup follows ownership. Rebuild the demo and all library consumers together because removing the virtual hooks changes the ABI.

## Creating a device

Resolve the backend before configuring the window. Once the native handles are available, pass [DeviceDesc](raygene3d-core/core/device.h) to [Wrap](raygene3d-wrap/wrap.h) or directly to `Core(type, desc)`. This replaces the setup setters and the explicit call to `Initialize()`. The window and display must outlive the device.

```cpp
const auto type = Core::ResolveDeviceType(api);
// Create the native window for this backend.
DeviceDesc desc{
  .window = window_handle,
  .display = display_handle,
  .path = "./asset/shaders/",
  .extent_x = width,
  .extent_y = height,
  .ordinal = ordinal,
  .debug = debug
};
Wrap wrap(type, desc, Util::STORAGE_LOCAL);
```

See [the demo](main.cpp#L317) for the full sequence. Each backend factory owns its device in a `unique_ptr` before calling private `Open()`. If setup throws, the destructor can release partial device state. Destroy brokers before Wrap and Wrap before the native window. Logger and GLFW application entry points have independent lifecycles.

## Ownership and release

Core owns its Device. Device owns resources and passes, each Resource owns its views, each Pass owns its configs and each Config owns its batches. These collections use `unique_ptr`. Creation and lookup return borrowed references. Missing named objects throw `std::out_of_range`. A broker keeps a reference for a required dependency that outlives it. Optional and replaceable dependencies can use internal pointers.

Pass attachments and batch inputs borrow views. Creating the same view again with matching name, usage, ranges and binding reuses the cached view. Release batches and passes before their inputs. `DestroyView` refuses bound views. `DestroyResource` refuses the current screen, mapped resources and resources with bound views. Both return `false` without throwing on refusal or a foreign object. Check the result before assuming the name or storage is available for reuse. On success all outstanding borrows of the released object become invalid.

Each rejected release logs one error with the object name and first reason for refusal. For a binding conflict, the message includes the first blocking view and its binding count. The log file records the caller’s filename and line via `std::source_location`. Existing calls need no edits, but the new parameter changes the binary interface. Rebuild Core and its consumers together. Pass only live references. Registration checks cannot make a dangling reference safe.

Core cannot track arbitrary broker references or GPU completion through binding counts. The producer and consumers must agree on release order. During resize the demo rebinds the UI and 3D passes before releasing the previous screen. The last screen stays registered through device shutdown.

## Failure and lifetime rules

- Keep throwing `BLAST_ASSERT` on fallible operations. A failed constructor does not run the incomplete object's destructor. Use scoped owners for individual acquisitions or roll back while the object's members are still alive. Cleanup must leave the original exception intact.
- [Vulkan handle creation](raygene3d-core/core/vlk/vlk_common.h) adopts a temporary native handle only on success. A failed API call can leave an invalid output. Short-lived upload command buffers have scoped ownership. Frame command buffers belong to the command pool.
- [Device::RegistrationGuard](raygene3d-core/core/device.cpp) restores the previous screen and rolls back passes and then resources appended during failed synchronous broker setup. It assumes exclusive, append-only access to both collections. It cannot undo changes to pre-existing objects or restore removed entries.
- [Environment preprocessing](broker/environment_broker.cpp#L145) runs in `Use()`. On success, the skybox and reflection map stay registered for later brokers. Temporary work is released on both paths. Failure also unregisters the incomplete outputs.
- Release native children while the backend device is still alive. Base collections would otherwise outlive derived members. Destroy all borrowers before their owners.
- Current native allocation remains immediate. The [A2 follow-up](RESOURCE_INTEROP_LIFETIME.md) covers the borrowed upload pointer retained after creation. Keep resize and repeatable preparation independent of construction. The [render graph design](RENDER_GRAPH.md) covers future ownership, ordering and allocation changes.

## Verification

Build the demo and the Wrap, Util and Core submodules together. For a single-configuration build with graphics validation installed, run the following from the demo root in a windowing session.

```sh
cmake -S . -B build/lifecycle -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_RUNTIME_OUTPUT_DIRECTORY="$PWD/build/lifecycle/bin" \
  -DRAYGENE_CPU_TESTS=ON -DRAYGENE_GPU_TESTS=ON -DRAYGENE_STRICT_VALIDATION=ON
cmake --build build/lifecycle --parallel
ctest --test-dir build/lifecycle -L cpu --output-on-failure
ctest --test-dir build/lifecycle -L gpu --output-on-failure
```

The shadows scenario intentionally produces six release errors and validates their caller and message in the session log. It also checks mapping transfer, duplicate mapping, screen rollback and successful release after unbinding. Check normal shutdown, resize, mode replacement, unsupported features and the `--gpu-info` early exit. Vulkan tests include injected failures during device creation, environment preprocessing, shader compilation, rendering and device loss. Also build with test hooks disabled. Verify Direct3D 11 and 12 on Windows, Metal on macOS and Vulkan on supported platforms.
