# A2 — Lifetime of resource initialization data

**Deferred.** Decide how long Core may borrow CPU upload bytes before introducing deferred allocation or relying on repeated uploads. The RAII migration leaves the Resource API unchanged.

## Start here

1. [EnvironmentBroker::CreateConstantData](broker/environment_broker.cpp#L231) creates a local `glm::u32vec4 constant` and passes its address and size to `Device::CreateResource()`. The bytes are valid during that call. The local variable dies when the helper returns.
2. [Device::CreateResource](raygene3d-core/core/device.h#L115) accepts the same optional `std::pair<const uint8_t*, size_t>` for buffers and 1D, 2D and 3D textures. [All four Resource constructors](raygene3d-core/core/resource.cpp#L146) copy the pair into [Resource::interop](raygene3d-core/core/resource.h#L84). Copying the pair leaves the bytes owned by the caller.
3. Initial creation consumes the bytes immediately. The resource survives the helper and retains a dangling pointer. [VLKResource::Commit](raygene3d-core/core/vlk/vlk_resource.cpp#L490) can later copy from that address into staging memory for [buffers](raygene3d-core/core/vlk/vlk_resource.cpp#L522) or [textures](raygene3d-core/core/vlk/vlk_resource.cpp#L580). A non-null pointer and the expected byte count cannot establish that the storage is still alive.

The audit found no active demo or broker calls to [the public Commit and Retrieve methods](raygene3d-core/core/resource.h#L159). The stale pointer is confirmed. A read after its lifetime ends is a potential failure, with no observed crash in the tested rendering paths. Library consumers may call these methods independently.

## Backend differences

| Backend | Where to resume |
|---|---|
| Vulkan | [Initial upload](raygene3d-core/core/vlk/vlk_resource.cpp#L113) and a separate [repeat upload](raygene3d-core/core/vlk/vlk_resource.cpp#L490) both read `interop`. |
| Direct3D 11 | [Initial subresource data](raygene3d-core/core/d11/d11_resource.cpp#L165) uses the borrowed bytes. [Commit](raygene3d-core/core/d11/d11_resource.cpp#L388) has no active upload implementation. |
| Direct3D 12 | [Initial staging copies](raygene3d-core/core/d12/d12_resource.cpp#L321) use the borrowed bytes. [Commit](raygene3d-core/core/d12/d12_resource.cpp#L474) has no active upload implementation. |
| Metal | [Initial buffer and texture uploads](raygene3d-core/core/mtl/mtl_resource.mm#L119) use the borrowed bytes. [Commit](raygene3d-core/core/mtl/mtl_resource.mm#L206) is empty. |

## Decisions to make

- **Immediate creation.** The proposed contract allows callers to discard the bytes when `CreateResource()` returns. Pass the data directly to backend creation code and remove the retained pointer. A span alone would have the same lifetime problem if stored.
- **Repeat uploads.** Check external callers before changing the virtual API. Decide whether to remove parameterless `Commit()`, require fresh bytes for each upload, or explicitly retain an owned copy for resources that need replay. Clearing `interop` alone would silently disable Vulkan replay. Review `Retrieve()` separately as a readback operation.
- **Deferred creation.** Keep the single creation entry point discussed in [the render graph design](RENDER_GRAPH.md#25-resource-ownership--deferred-until-render-graph-implementation). If the CPU copy happens later, an upload request must own the bytes or retain a source that guarantees their lifetime. Decide who releases that storage on cancellation or failure. GPU staging storage must survive until the submitted copy completes.

Device ownership of a Resource and graph roles such as `in` or `out` do not establish ownership of its source bytes. Avoid keeping a second copy of every large texture solely for possible replay.

## Verification when work resumes

- Add a focused Vulkan regression under AddressSanitizer with stack-use-after-return detection. Create a buffer from a helper’s local array and exercise the repeat upload after the helper returns. After the fix, exercise the chosen replacement contract.
- Cover a texture whose source vector is released immediately after creation, multiple layers and mips, and creation with no initial data. Verify uploaded contents.
- Exercise retry, cancellation and destruction before first use if uploads become deferred. Check all four backends and rebuild consumers if the virtual API changes.
