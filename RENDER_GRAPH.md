# RayGene3D render graph · Design review

## 1. Current direction

Device exclusively owns graphs, configs and resources in three `unique_ptr` collections. It provides graphics API services, submission and presentation. Each rendering broker builds its own graph. Brokers borrow objects through references or non-owning pointers. Resource release policy is deferred to render graph implementation (2.5). Core manages Pass, Batch and View internally.

| Public object | Owns internally | What brokers describe |
|---|---|---|
| Config | Ordered batches via `unique_ptr` | Shaders, pipeline state, resource bindings and draw or dispatch data |
| Graph | Ordered passes via `unique_ptr` | Attachments, clear/load behavior and the ordered configs to execute together |

**Proposed API.** `Config::AddBatch(desc)` stores the description. `Graph::Render`, `Dispatch` and `Trace` record work. Neither API returns an internal object. For example, [geometry and skybox](broker/render_3d/mode.cpp#L362) share one attachment scope and clear its targets once.

```cpp
geometry.AddBatch(opaque);
geometry.AddBatch(masked);
skybox.AddBatch(background);
graph.Render("geometry", targets, depth, { &geometry, &skybox });
```

**Compilation.** At each pass, Graph visits its attachments and every referenced config's batches, including per-entity bindings. Count each occurrence when computing first and last use. Prepare compatible native state for that execution context. [Vulkan pipelines](raygene3d-core/core/vlk/vlk_batch.cpp#L780) and [Metal pipelines](raygene3d-core/core/mtl/mtl_config.mm#L383) currently depend on the pass.

**One public resource creation entry point.** Use `Device::CreateResource` for every role. A resource can change roles without changing its owner or logical identity.

**One place controls execution order.** Device orders active graphs. Each graph executes its passes in creation order. Rebuilding the 3D graph preserves its order relative to UI. The following example shows the demo with lightmap baking and UI active.

```text
Lightmap graph   trace → average
       ↓
3D graph         shadow map → geometry and skybox → lighting → final color
       ↓
UI graph         load backbuffer → draw overlay
       ↓
Device           copy and present
```

Brokers provide a resource and optional `ViewDesc` for each binding. Core derives usage from the slot and resolves views during graph compilation. Read-only inputs include `ri`, `rb`, vertex, index, constant and indirect buffers. Treat `wi` and `wb` conservatively as read/write. Account for attachment load and clear operations, [mips and layers](broker/environment_broker.cpp#L339) and [buffer ranges](broker/render_ui_broker.cpp#L358). Explicit overwrite annotations remain deferred.

## 2. Decisions and open questions

### 2.1 Resource lifetime and deferred allocation · Critical, open

Classify contents at the boundary of each graph execution. The same resource may have different roles in different graphs or change roles over time. A graph that never uses a resource has no entry for it. A graph using a resource internally may read and write it many times and still classify it as `nothing`.

| Role | Needs incoming contents | Contents needed afterwards | Example |
|---|---|---|---|
| `in` | Yes | No new result exported | Scene vertices read by 3D |
| `out` | No | Yes | Environment map produced for later rendering |
| `inout` | Yes | Yes | UI loads and updates the backbuffer |
| `nothing` | No | No | Graph-local depth cleared and consumed within one execution |

**Three cases the design must support**

| Case | Roles | Lifetime requirement |
|---|---|---|
| [Environment generation](broker/environment_broker.cpp#L339) | Skybox is `in`. Reflection map is `out` for generation and [`in` for 3D](broker/render_3d/mode.cpp#L261). | Reading a mip generated earlier in the same execution requires no prior reflection data. The result must survive destruction of the producer graph, even if the consumer has yet to be built. |
| [Lightmap baking](broker/lightmap_broker.cpp#L41) | Atlas input is `in`. The [zero-initialized accumulator](broker/lightmap/scope.cpp#L209) is `inout` across samples. The final map is `out` for baking and [`in` for 3D](broker/render_3d/mode.cpp#L267). | Pausing must preserve accumulation. Permanent completion can release scratch data after its last use. Rendering still needs the final map. |
| [G-buffer](broker/render_3d/mode.cpp#L52) | Geometry clears and writes the targets. [Lighting](broker/render_3d/mode/cubemap_shadow.cpp#L144) reads them. Their role is `nothing` while all uses stay inside one 3D execution. | The graph can defer allocation until first use and plan storage reuse after last use, subject to GPU synchronization. |

**Promotion example.** If a UI preview starts sampling a G-buffer target, the 3D role changes from `nothing` to `out` and UI gains an `in`. Revisit the allocation interval before rendering. If the preview is removed, determine when the target can safely become transient again. A request after contents have been discarded may require regeneration.

**Proposed analysis.** During compilation Device visits all graphs. Each graph combines attachments with the ranges accessed by each use of a config. Device compares the active graphs in execution order, including the final presentation read, to determine first and last use and known cross-graph dependencies. A binding in an inactive graph or unused config still references the logical object even though it contributes no work to this frame.

**Inference remains open.** Bindings reveal known consumers and scheduled use intervals. They cannot reveal a future consumer, whether paused baking will resume, or whether an unordered access shader reads old contents. Discuss whether explicit exports and history declarations should supplement automatic analysis.

The goal is automatic classification and graph-controlled deferred allocation of transient targets. [SceneBroker exits](main.cpp#L537) before [environment preprocessing](broker/environment_broker.cpp#L145) and [later scene lookup](broker/lightmap/scope.cpp#L95). These outputs illustrate why external lifetime management matters (2.5). Before deferring uploads, resolve [A2 — lifetime of resource initialization data](RESOURCE_INTEROP_LIFETIME.md).

### 2.2 Resource lookup during replacement · Open

[ObtainResource](raygene3d-core/core/device.h#L113) returns the first matching name. If two logical objects called `depth` remain registered, lookup can return the old one. Today's [backbuffer resize](main.cpp#L627) removes the previous registry entry before creating its replacement. Keeping one logical resource and replacing its native allocation also avoids this ambiguity. Decide whether names are diagnostic labels, unique device-wide keys or local to a graph. Existing [cross-broker lookups](broker/render_3d/scope.cpp#L277) depend on names.

### 2.3 Broker scope · Current decision, revisit later

Use one graph per rendering broker, including a dedicated UI graph. A broker can rebuild its own graph without identifying individual passes in another broker's graph. Revisit shared graphs if work from different brokers must interleave.

### 2.4 GPU completion · Technical solution pending

Retirement covers passes, pipelines, descriptors, views and allocations. The [Vulkan render fence](raygene3d-core/core/vlk/vlk_device.cpp#L588) precedes a [separate copy submission](raygene3d-core/core/vlk/vlk_device.cpp#L720). [Metal commits asynchronously](raygene3d-core/core/mtl/mtl_device.mm#L341). Account for [D3D12 post-copy completion](raygene3d-core/core/d12/d12_device.cpp#L439), D3D11 context bindings, failed submissions and shutdown. Graph ordering alone cannot guarantee GPU completion.

### 2.5 Resource ownership · Deferred until render graph implementation

Keep the current Device ownership and broker cleanup during the RAII migration. When implementing the render graph, distinguish two ways to manage a resource’s lifetime. Device can retain the owning `unique_ptr` in both cases.

| Management | Who decides when to release the logical resource? | Example |
|---|---|---|
| Graph-managed | The graph requests release when it drops the resource and all dependent bindings are gone. Compilation can also determine when transient storage is needed. | A depth target private to the 3D graph |
| Externally managed | A broker or another long-lived owner outside the graph requests release after the last intended consumer finishes. Graphs borrow the resource. Clearing or rebuilding a graph ends only its own use. | Scene geometry, published environment maps and the presentation backbuffer |

Management and the `in`, `out`, `inout`, `nothing` roles answer different questions. Management determines who may end the resource’s lifetime. The role describes which contents must survive a particular execution. For example, a graph can manage its own history buffer across frames even when its role is `inout`.

Keep one creation entry point. Decide during graph implementation how to declare management and transfer responsibility when a private target becomes shared, without recreating the logical resource. A change in access role alone must never transfer responsibility.

**Current demo and open handoff question (4.5).** Scene and environment brokers finish before their consumers start. Device retains their published resources through shutdown. The 3D and lightmap scopes borrow these inputs by reference. The 3D scope no longer unregisters another producer’s inputs. Lightmap releases its own outputs after the 3D consumer is gone. UI and 3D look up the current screen when binding. See [current ownership rules](USABLE_LIFECYCLE.md#ownership-and-release).

Before requiring empty collections at shutdown, decide who takes release responsibility when a producer exits before a future consumer registers. A scan of current bindings misses both future consumers and existing broker references. Keep this question linked to delayed graph assignment in 2.1.

**Recommended validation.** Reject a release that would leave a dangling Core reference and identify the dependent object. Check current declarations, including disabled graphs, standalone configs and the screen binding. A cached schedule may be stale. Brokers remain responsible for their own borrowed pointers. Retire native state separately under 2.4.

**Proposed shutdown check after release responsibilities are defined.** Expect all three live collections to be empty. Log an error with the type and name of each unreleased object before fallback cleanup. Run this check once at the start of device teardown, including the destructor path. Current backends [clear collections during backend destruction](raygene3d-core/core/vlk/vlk_device.cpp#L971), so a base destructor alone would miss leaks. Keep pending GPU retirement separate. Cleanup must be non-throwing and run while the native device is available.

### 2.6 Automatic lifetime management · Deferred

Core now owns resources exclusively. Reference counts play no role in classification. The analysis in 2.1 can automate storage decisions. Keep explicit broker release for logical objects until Core can account for future consumers, broker-held references and history such as [lightmap accumulation](asset/shaders/lightmap_sw_traced.hlsl#L122). Absence from the current execution schedule alone never requests deletion.

**Open question · How can Device know that nobody intends to use a resource again?** Scanning all graphs, including disabled ones, and all standalone configs reveals current Core bindings. Even a complete scan cannot distinguish an abandoned resource from one a broker plans to use later.

Examples include delayed assignment after creation, temporary detachment during graph reconstruction, a broker retaining a resource for CPU access, and an output awaiting a future graph. Tracking whether a resource was ever assigned covers only the first case.

Under the proposal in 2.5, automatic release applies only to graph-managed resources. Externally managed resources can remain unbound until their owner explicitly releases them. This covers delayed assignment without asking Device to predict future consumers. Physical allocation and retirement have separate requirements, including preservation of initial data and history, and completion of outstanding GPU work.

### 2.7 View lifetime · Current decision

The Core object requesting a view holds it and releases its claim on destruction or rebinding. Brokers never handle views. For reusable configs, prefer keeping logical descriptions in batches and holding resolved views in the compiled graph that requested them. Clearing one graph then releases its claims while other consumers retain theirs. Native retirement follows 2.4. Cache keys must distinguish resource generations, usage and normalized descriptions.

### 2.8 Graph invalidation · Deferred discussion

Graphs borrow standalone configs from Device. Adding, clearing or rebinding batches must invalidate every affected graph before execution. Consider a revision counter per config. Compiled state may differ across uses of the same config.

Config revisions alone miss indirect effects. In the UI preview example, only the UI config changes, but the 3D graph must preserve its output longer. Recheck affected resource lifetimes across graphs when bindings, graph activation or graph order change.

Define when changes to order, graph activation, pass structure, resource generation or dimensions require rescheduling, recompilation or rebuilding dependent native state. Cover failed rebuilds and the validity of borrowed pointers.

### 2.9 Ordering · Graph level only

Carry the numeric order convention over to graphs. Use ascending keys, 0 first, 9999 reserved for UI in the demo and `UINT32_MAX` for disabled graphs. Warn on duplicate active keys at compilation. Stable sorting retains registration order for ties, so rebuilding tied graphs can affect results. No pass-level sort. Existing [lightmap](broker/lightmap/mode/sw_traced_atlas.cpp#L190) and [cubemap shadow](broker/render_3d/mode/cubemap_shadow.cpp#L356) constructors already create passes in the intended sequence.

### 2.10 Usable lifecycle · Implemented

See [the Usable lifecycle](USABLE_LIFECYCLE.md). The virtual setup and teardown hooks have been removed. Keep repeatable native preparation and resize separate from logical object construction.
