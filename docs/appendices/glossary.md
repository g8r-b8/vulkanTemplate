# Glossary

Reference-style lookup for terms you'll meet across the book. Entries link out to the chapter where the term is first introduced (or where it gets the most attention). Project-specific terms — `// TODO(template):` markers, the substep tracker, the daily-log file naming — sit at the end under "Project-specific".

Entries are alphabetized within each section.

## ELI5

A glossary is a decoder ring. Walk into a chapter, hit a word you half-remember (`VkSemaphore`? `attachment`? `tick rate`?), flip here, get the one-paragraph version with a link back to wherever the book explains it properly. It is not a tutorial — it is what you reach for when the tutorial used a word you forgot, and you do not want to scroll back through three chapters to find the original definition.

The entries are grouped, not pooled. **Vulkan** terms (the bulk) come first, then **C++** idioms (since the user is a Python native), then generic **Game-development** vocabulary (hitscan, tick rate, snapshots), then **Project-specific** names (`CLAUDE.md`, the substep tracker, the `// TODO(template):` marker). Within each group, entries are alphabetized — scan with your eyeballs, no `Ctrl-F` required.

## How Vulkan terms connect

Most Vulkan terms below describe one node in a tree of handles. A `VkInstance` owns physical devices; a `VkDevice` owns queues, swapchains, pipelines, and memory; a `VkCommandBuffer` records draws that bind pipelines and descriptor sets. The alphabetized list cannot show that structure — this diagram can.

```mermaid
flowchart TD
  Instance[VkInstance]
  PhysDev[VkPhysicalDevice]
  Device[VkDevice]
  Queue[VkQueue]
  Surface[VkSurfaceKHR]
  Swapchain[VkSwapchainKHR]
  Image[VkImage]
  ImageView[VkImageView]
  Framebuffer[VkFramebuffer]
  RenderPass[VkRenderPass]
  Pipeline[VkPipeline]
  PipelineLayout[VkPipelineLayout]
  DescSetLayout[VkDescriptorSetLayout]
  DescPool[VkDescriptorPool]
  DescSet[VkDescriptorSet]
  ShaderModule[VkShaderModule]
  CmdPool[VkCommandPool]
  CmdBuffer[VkCommandBuffer]
  Fence[VkFence]
  Semaphore[VkSemaphore]
  Buffer[VkBuffer]
  Memory[VkDeviceMemory]

  Instance --> PhysDev
  Instance --> Surface
  PhysDev --> Device
  Device --> Queue
  Device --> Swapchain
  Device --> Memory
  Device --> Buffer
  Device --> ShaderModule
  Device --> RenderPass
  Device --> PipelineLayout
  Device --> Pipeline
  Device --> CmdPool
  Device --> Fence
  Device --> Semaphore
  Device --> DescSetLayout
  Device --> DescPool
  Surface --> Swapchain
  Swapchain --> Image
  Image --> ImageView
  ImageView --> Framebuffer
  RenderPass --> Framebuffer
  RenderPass --> Pipeline
  ShaderModule --> Pipeline
  PipelineLayout --> Pipeline
  DescSetLayout --> PipelineLayout
  DescPool --> DescSet
  DescSetLayout --> DescSet
  Memory --> Buffer
  Memory --> Image
  CmdPool --> CmdBuffer
  CmdBuffer -. binds .-> Pipeline
  CmdBuffer -. binds .-> DescSet
  CmdBuffer -. begins .-> RenderPass
  CmdBuffer -. submitted to .-> Queue
  Queue -. signals .-> Fence
  Queue -. signals/waits .-> Semaphore
```

Solid arrows are *ownership / creation* edges ("X is created from Y"). Dotted arrows are *use* edges that happen during command-buffer recording or submission. If a definition below refers to a term you have not met, find it on this diagram first — knowing where it sits in the tree usually disambiguates which entry you need.

---

## Vulkan

### Attachment
A description of a single image used by a [render pass](../phase-2-vulkan-bringup/2.8a-render-pass.md): its format, sample count, load/store behavior, and initial/final image layouts. Attachments are referenced by index from subpasses; the actual `VkImageView`s are bound when a framebuffer is created. The project's render pass has one color attachment matching the swapchain format.

### Barrier
A pipeline barrier (`vkCmdPipelineBarrier`) is the explicit synchronization primitive that orders memory accesses and image-layout transitions inside a [command buffer](../phase-2-vulkan-bringup/2.8d-command-pool-and-buffer.md). The project's render-pass subpass dependency is a lighter-weight equivalent that the driver fills in for you.

### Command buffer
A recordable list of GPU work (`VkCommandBuffer`) — `vkCmdBeginRenderPass`, `vkCmdBindPipeline`, `vkCmdDraw`, etc. — that is later submitted to a queue as a unit. The project allocates `kMaxFramesInFlight` primary command buffers and re-records them every frame. See [substep 2.8d](../phase-2-vulkan-bringup/2.8d-command-pool-and-buffer.md).

### Command pool
A `VkCommandPool` owns the memory that backs command buffers allocated from it; command buffers from one pool may only be recorded from one thread at a time. The project's pool is created with `VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT` so we can `vkResetCommandBuffer` each frame. See [substep 2.8d](../phase-2-vulkan-bringup/2.8d-command-pool-and-buffer.md).

### Debug messenger
A `VkDebugUtilsMessengerEXT` callback registered against the [instance](../phase-2-vulkan-bringup/2.1-instance-and-validation.md) so [validation-layer](../vulkan-primer/validation-layers.md) and driver messages are routed to a function you control. The project's callback prints warnings and errors to stderr; info/verbose are dropped. See [substep 2.2](../phase-2-vulkan-bringup/2.2-debug-messenger.md).

### Descriptor binding
A single resource slot within a [descriptor set layout](#descriptor-set-layout) — e.g. "binding 0 is a uniform buffer visible to the vertex stage". Not used yet; arrives in [Phase 3 substep 3.4](../phase-3-3d-primitives-and-camera/index.md) with the MVP uniform buffer.

### Descriptor pool
A `VkDescriptorPool` pre-allocates the per-descriptor-type slots that descriptor sets are carved out of. Not used yet; introduced in Phase 3 alongside uniform buffers.

### Descriptor set
A `VkDescriptorSet` is a bundle of resource bindings (buffers, image views, samplers) that a shader can access during a draw, bound with `vkCmdBindDescriptorSets`. Not used yet; introduced in Phase 3.

### Descriptor set layout
A `VkDescriptorSetLayout` declares the *shape* of a descriptor set — which bindings exist, of what type, visible to which shader stages — independently of any actual resources. Not used yet; introduced in Phase 3.

### Device-local memory
GPU memory carrying `VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT` — i.e. [VRAM](#vram) on a discrete GPU. Cannot be `vkMapMemory`'d in general; populated via a [staging buffer](#staging-buffer) copy. The project's vertex and index buffers live here as of substep 3.2.

### Event
A `VkEvent` is a fine-grained synchronization object that the GPU can both signal and wait on within a single submission. Not used in this project; barriers and the render-pass subpass dependency cover our needs.

### Fence
A `VkFence` is a GPU-to-host synchronization primitive: the GPU signals it when submitted work completes, and the host blocks on `vkWaitForFences`. The project uses one fence per frame-in-flight to throttle the CPU. See [substep 2.8e](../phase-2-vulkan-bringup/2.8e-sync-primitives.md).

### Framebuffer
A `VkFramebuffer` binds concrete image views to the attachment slots declared by a [render pass](#render-pass), for a specific resolution. The project creates one framebuffer per swapchain image view; all are recreated on resize. See [substep 2.8c](../phase-2-vulkan-bringup/2.8c-framebuffers.md).

### Host-coherent memory
Memory carrying `VK_MEMORY_PROPERTY_HOST_COHERENT_BIT` — host writes are visible to the GPU without explicit `vkFlushMappedMemoryRanges` calls. The project's staging buffers and the original (substep 3.1) host-visible vertex buffer used this.

### Host-visible memory
Memory carrying `VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT` — can be `vkMapMemory`'d and written from the CPU. Usually paired with `HOST_COHERENT` for simplicity. See [substep 3.1](../phase-3-3d-primitives-and-camera/index.md) and the staging-buffer pattern in [substep 3.2](../phase-3-3d-primitives-and-camera/index.md).

### Image
A `VkImage` is a multi-dimensional array of texels with a format, mip levels, and array layers. Swapchain images are owned by the swapchain; everything else (depth buffers, textures) you create and back with memory yourself. See [substep 2.6](../phase-2-vulkan-bringup/2.6-swapchain.md).

### Image layout
A `VkImageLayout` describes the current GPU-internal arrangement of an image's bytes (e.g. `COLOR_ATTACHMENT_OPTIMAL`, `PRESENT_SRC_KHR`, `UNDEFINED`). Layouts are transitioned by render passes or by explicit barriers. The project's render pass transitions the color attachment from `UNDEFINED` to `PRESENT_SRC_KHR`. See [substep 2.8a](../phase-2-vulkan-bringup/2.8a-render-pass.md).

### Image view
A `VkImageView` is the actual handle a shader, framebuffer, or descriptor uses to refer to (some subresource of) a `VkImage`. The project creates one 2D color view per swapchain image. See [substep 2.7](../phase-2-vulkan-bringup/2.7-image-views.md).

### Instance
A `VkInstance` is the per-application Vulkan handle — the root of every handle tree. It owns the loader's view of layers and instance extensions and is the first object you create. See [substep 2.1](../phase-2-vulkan-bringup/2.1-instance-and-validation.md).

### Logical device
A `VkDevice` is your application's interface to a particular [physical device](#physical-device): enabled features, enabled device extensions, and the queues you've requested. Everything except instance-level enumeration goes through the logical device. See [substep 2.5](../phase-2-vulkan-bringup/2.5-logical-device-and-queues.md).

### Mipmap
A precomputed lower-resolution version of a texture image. Sampling a mipmapped image with a small footprint reads from a smaller level, cutting bandwidth and reducing aliasing. Not used yet; arrives with textures in Phase 3.8 / Phase 4.

### MSAA (Multisample Anti-Aliasing)
Rendering each pixel with multiple sub-pixel samples, then resolving to a single output color, to soften polygon edges. Not used yet; flagged as a `// TODO(template):` item for the template extraction (see [ROADMAP](../../ROADMAP.md)).

### Physical device
A `VkPhysicalDevice` is a GPU (or software renderer) the loader has enumerated. You query its properties, features, memory types, and queue families before deciding whether to use it. See [substep 2.4](../phase-2-vulkan-bringup/2.4-physical-device.md).

### Pipeline
A `VkPipeline` (in our case a graphics pipeline) is a fully-baked, mostly-immutable description of *how* draws happen: which shader stages, what vertex input layout, depth/blend/raster state, etc. The project creates one graphics pipeline at init time. See [substep 2.8b](../phase-2-vulkan-bringup/2.8b-shaders-and-pipeline.md).

### Pipeline cache
A `VkPipelineCache` lets the driver re-use pipeline-compilation work across runs of your application; you can persist it to disk. Not used yet; flagged as a template-extraction `// TODO(template):` item.

### Pipeline layout
A `VkPipelineLayout` declares the descriptor-set layouts and push-constant ranges a pipeline will consume — the "function signature" of the pipeline. The project's current layout is empty (the triangle has no uniforms or push constants). See [substep 2.8b](../phase-2-vulkan-bringup/2.8b-shaders-and-pipeline.md).

### Present mode
A `VkPresentModeKHR` selects the swapchain's presentation strategy. The project prefers `MAILBOX` and falls back to `FIFO`. See [substep 2.6](../phase-2-vulkan-bringup/2.6-swapchain.md).

* **`VK_PRESENT_MODE_FIFO_KHR`** — guaranteed-available vsync. Frames queue in order and are presented at vblank; if the queue fills, the CPU blocks.
* **`VK_PRESENT_MODE_MAILBOX_KHR`** — triple-buffered: newest finished frame replaces the queued one, so the screen always shows the latest, with no tearing and low latency. Not guaranteed available.
* **`VK_PRESENT_MODE_IMMEDIATE_KHR`** — present as soon as ready; can tear. Useful for benchmarking uncapped FPS.

### Push constant
A small, fast block of shader-visible data (~128 bytes typical limit) passed via the [pipeline layout](#pipeline-layout) and `vkCmdPushConstants`, with no descriptor set involved. Not used yet; convenient for per-draw model matrices in Phase 3+.

### Queue
A `VkQueue` is a GPU work-submission endpoint owned by the [logical device](#logical-device). The project retrieves a graphics queue and a present queue (which may alias). See [substep 2.5](../phase-2-vulkan-bringup/2.5-logical-device-and-queues.md).

### Queue family
A `VkQueueFamilyProperties` entry describing a group of queues with identical capability flags (graphics, compute, transfer, sparse) on a physical device. The project picks one family that supports graphics, plus any family that supports present to the surface. See [substep 2.4](../phase-2-vulkan-bringup/2.4-physical-device.md).

### Render pass
A `VkRenderPass` is the description of a rendering operation: which [attachments](#attachment), how many subpasses, how they depend on each other, and how attachments transition layouts. Vulkan 1.0/1.1 style — Vulkan 1.3 also offers `vkCmdBeginRendering` (dynamic rendering), but the project uses the classic render-pass path. See [substep 2.8a](../phase-2-vulkan-bringup/2.8a-render-pass.md).

### Sampler
A `VkSampler` describes how a shader samples a texture image (filtering, mipmap mode, address mode, anisotropy). Not used yet; arrives with texture loading in Phase 3.8.

### Semaphore
A `VkSemaphore` is a GPU-to-GPU synchronization primitive: one submission signals it; another waits on it without involving the host. The project uses one `image_available` semaphore per frame-in-flight and one `render_finished` semaphore *per swapchain image* (the substep 2.11 fix). See [substep 2.8e](../phase-2-vulkan-bringup/2.8e-sync-primitives.md).

### Shader module
A `VkShaderModule` wraps a SPIR-V binary so it can be referenced from pipeline create-info. The project creates vertex and fragment modules from `triangle.vert.spv` and `triangle.frag.spv`, then destroys them after the pipeline is built. See [substep 2.8b](../phase-2-vulkan-bringup/2.8b-shaders-and-pipeline.md).

### SPIR-V
The portable binary intermediate representation Vulkan consumes for shaders. The project compiles GLSL to SPIR-V offline with `glslc` as part of the CMake build. See [substep 2.8b](../phase-2-vulkan-bringup/2.8b-shaders-and-pipeline.md).

### Staging buffer
A host-visible buffer used as a CPU-to-GPU stepping stone: write data on the host, `vkCmdCopyBuffer` it into a [device-local](#device-local-memory) target buffer, then destroy the staging buffer. The project uses this pattern for both the vertex and index buffer (substep 3.2 / 3.3).

### Subpass
A single rendering step within a [render pass](#render-pass). The project's render pass has exactly one subpass, but multi-subpass passes enable on-chip attachment forwarding on tiled GPUs.

### Surface
A `VkSurfaceKHR` is the platform-window handle Vulkan presents to. Created via the [WSI](#wsi) extensions — in this project, via `SDL_Vulkan_CreateSurface`. See [substep 2.3](../phase-2-vulkan-bringup/2.3-sdl-surface.md).

### Swapchain
A `VkSwapchainKHR` is the OS-coordinated queue of images that get presented to a [surface](#surface). You acquire an image, render to it, present it; the compositor displays it. See [substep 2.6](../phase-2-vulkan-bringup/2.6-swapchain.md).

### Validation layer
A loader-injected interception of Vulkan calls that does runtime correctness checking — wrong handle types, missed synchronization, layout-transition mistakes, etc. The project enables `VK_LAYER_KHRONOS_validation` whenever `NDEBUG` is not defined. See [the validation-layers primer](../vulkan-primer/validation-layers.md).

### Vertex input attribute
A `VkVertexInputAttributeDescription` declaring "this shader input location pulls a value of *this format* at *this byte offset* within a vertex". The project's `Vertex::attribute_descriptions()` returns two: a `vec2` position and a `vec3` color. See [substep 2.8b](../phase-2-vulkan-bringup/2.8b-shaders-and-pipeline.md).

### Vertex input binding
A `VkVertexInputBindingDescription` declaring "binding N is a stream of vertices of *this stride*, advancing per-vertex (or per-instance)". The project has one binding of `sizeof(Vertex)`, per-vertex.

### VRAM
Video memory — the discrete GPU's onboard memory, exposed as one or more `DEVICE_LOCAL` memory types. Distinct from system RAM that may also be mappable from the GPU on integrated parts (UMA).

### WSI (Window System Integration)
The collection of Vulkan extensions that glue Vulkan to a real window system: `VK_KHR_surface` plus a per-platform pair like `VK_KHR_xlib_surface`, `VK_KHR_win32_surface`, `VK_KHR_wayland_surface`, etc. SDL2 selects the right platform extension for us. See [substep 2.3](../phase-2-vulkan-bringup/2.3-sdl-surface.md).

---

## C++

### Designated initializer
C++20 syntax for naming aggregate-struct members at construction: `Foo{.a = 1, .b = 2}`. The project uses these for every `VkSomethingCreateInfo`. See the [primer chapter](../cpp-primer/designated-initializers.md).

### Header guard
A construct (`#ifndef X / #define X / #endif`, or `#pragma once`) that prevents a header's contents from being parsed twice in the same translation unit. The project uses `#pragma once`. See [headers and translation units](../cpp-primer/headers-and-translation-units.md).

### lvalue reference
A `T&` — bind it to a named object and you've got an alias. The standard way to pass a non-trivial argument without copying. See [references and ownership](../cpp-primer/references-and-ownership.md).

### Move semantics
A C++11 mechanism that lets a temporary's resources be transferred (rather than copied) into a destination, via `std::move` and rvalue-reference (`T&&`) overloads. Not heavily exercised yet — the renderer disables copy and move outright.

### Namespace
A named scope for declarations, used to avoid identifier collisions. The project's code lives in `namespace vkt` (with anonymous nested namespaces for translation-unit-private helpers).

### ODR (One-Definition Rule)
A C++ rule: every entity (function, variable, type) must have exactly one definition across the whole program, with narrow exceptions for templates and `inline`. Violations are commonly caused by defining non-`inline` free functions in a header. See [headers and translation units](../cpp-primer/headers-and-translation-units.md).

### RAII (Resource Acquisition Is Initialization)
The C++ idiom of binding a resource's lifetime to an object's: acquire in the constructor, release in the destructor. The project's `Renderer` is RAII-shaped (its destructor calls `shutdown()`). See [the RAII primer](../cpp-primer/raii.md).

### rvalue reference
A `T&&` — binds to temporaries / movable expressions. The receiving end of move semantics. See [references and ownership](../cpp-primer/references-and-ownership.md).

### std::array
A fixed-size, stack-allocated array wrapper: `std::array<T, N>`. The project uses it for `kTriangleVertices`, `kTriangleIndices`, and the pair of vertex attribute descriptions. See [containers](../cpp-primer/containers-stdarray-stdvector.md).

### std::filesystem
The C++17 path / filesystem library — portable replacement for POSIX `dirent.h` and Win32 path APIs. Required by the project's cross-platform stance for any path manipulation.

### std::span
A non-owning view over a contiguous range — `T*` + length, but type-safe. **Not used in the project yet.** Worth knowing about as a cleaner alternative to `(T*, size_t)` pairs in API boundaries.

### std::vector
A heap-allocated dynamic array, the C++ default container. The project uses it for every "we'll know the size at runtime" Vulkan list (extensions, queue infos, swapchain images, command buffers, etc.). See [containers](../cpp-primer/containers-stdarray-stdvector.md).

### Template
A compile-time-parameterized function or type. C++ generics. Not directly authored in the project, but every `std::vector`, `std::array`, etc. instantiates one.

### Translation unit
One `.cpp` file plus everything its `#include`s recursively pull in, as seen by the compiler. The unit of compilation. See [headers and translation units](../cpp-primer/headers-and-translation-units.md).

---

## Game development

### Ballistic
A projectile with simulated travel time (and usually gravity), as opposed to [hitscan](#hitscan). Slower-to-reach targets, leadable, dodgeable. Relevant in [Phase 6](../phase-6-combat-and-match-flow/index.md) — most of the project's heavier weapons are intended to be ballistic.

### Billboarded particle
A textured quad that is always re-oriented to face the camera, used for sprites such as muzzle flashes, smoke, sparks. Cheap to render in large counts. Arrives in [Phase 9](../phase-9-audio-and-polish/index.md).

### Client prediction
The client simulates the local player's input *immediately* against its own copy of the world state, rather than waiting for a server round trip, to keep controls responsive. Pairs with [server reconciliation](#server-reconciliation). See [Phase 8](../phase-8-networking/index.md).

### Delta
A snapshot encoded as a diff against a previous snapshot (or a baseline), so only changed fields cross the network. Critical for bandwidth at higher [tick rates](#tick-rate). See [Phase 8](../phase-8-networking/index.md).

### Draw call
A single GPU rendering command (`vkCmdDraw`, `vkCmdDrawIndexed`, ...). Modern GPUs are fast per call but the *CPU* cost of recording many calls dominates — minimizing draw calls (batching, instancing) is a frequent perf concern.

### Frustum culling
Skipping draw calls for objects entirely outside the camera's view frustum. **Not implemented yet** — future work, likely Phase 5 or 6 once we have many objects in the scene.

### Gimbal lock
The loss of one degree of rotational freedom when two axes of an Euler-angle representation align, causing rotations to feel "stuck". Avoidable by using quaternions for orientation, or by carefully constraining the camera's pitch range (the lazy fix the project will likely use in Phase 3.7).

### Hitscan
A projectile modeled as an instantaneous raycast from muzzle to target — no travel time. Common for bullets, lasers. Cheap, deterministic, easy to lag-compensate. Contrast with [ballistic](#ballistic). See [Phase 6](../phase-6-combat-and-match-flow/index.md).

### Lag compensation
The server-side technique of *rewinding* world state to the client's view at the moment they fired a [hitscan](#hitscan) shot, to compute hits as the shooter saw them. Essential for fair shooting under non-zero latency. See [Phase 8](../phase-8-networking/index.md).

### Server reconciliation
The companion to [client prediction](#client-prediction): when the authoritative server's view of the player's state diverges from the predicted state, the client smoothly corrects toward the server's truth. See [Phase 8](../phase-8-networking/index.md).

### Snapshot
A serialized capture of (the relevant subset of) the game world's state at a particular tick, sent from the server to clients. See [delta](#delta). See [Phase 8](../phase-8-networking/index.md).

### Tick rate
The fixed-step simulation frequency, distinct from render frame rate. Typical competitive shooters: 60–128 Hz. Higher tick rate = lower input-to-effect latency at the cost of CPU + bandwidth. See [Phase 8](../phase-8-networking/index.md).

---

## Project-specific

### CLAUDE.md
The repo's `./CLAUDE.md` — context loaded into any Claude session in this directory. Pins the collaboration rules (user types code, Claude doesn't), the comment convention, the tech stack, and a quick Phase-2 substep tracker for jump-in handoff. Stable: it's a guide, not a status doc.

### Daily log
A file under `./daily/YYYYMMDD.daily.md`, written at the end of each work session. Captures what changed, decisions made, bugs caught, and handoff items going into the next session. Start every session by reading the most recent one. See [conventions](../conventions.md#daily-log-convention).

### `prompts/` folder
The one writable-by-Claude exception to the "user types everything" rule. Original prompts that started the project, plus any saved long-form prompts worth keeping around, live here.

### ROADMAP.md
The repo's `./ROADMAP.md` — the Phase 0–10 plan. Phases 0–3 reflect what's actually been done; later phases are best-guess outlines, edited freely as plans firm up. Also lists the cross-cutting Linux+Windows constraint and the Phase 3 "extract Vulkan template" milestone.

### Substep tracker
The checkbox list under "Vulkan bringup progress" in `CLAUDE.md` (mirrored in `ROADMAP.md`). Marks individual substeps (e.g. 2.8a, 2.8b, ...) complete as you ship them — keeps mid-session handoff cheap.

### `// TODO(template):` marker
A real-comment convention introduced at the Phase 3 milestone: anything we accept for the game but want to revisit when extracting the generic Vulkan plumbing into a separate template repo (VMA, dedicated transfer queue, pipeline cache, etc.). The markers stay in the game source too — harmless, and they're the extraction TODO list. See [ROADMAP.md](../../ROADMAP.md).

## Current context

_As of 2026-05-24._

Coverage:
- Phase 0–3 terminology is covered comprehensively (build/toolchain, SDL2, Vulkan bringup vocabulary, vertex/index/uniform/staging buffers, descriptors, collaboration conventions).
- Will need new entries as later phases land: asset-pipeline terms (Phase 4), vehicle physics + input (Phase 5), combat/match-flow vocabulary (Phase 6), lobby/UI (Phase 7), netcode terms — snapshots, deltas, prediction, reconciliation, lag compensation (Phase 8), and audio/particles/FX (Phase 9).

Notes:
- Keep entries cross-linked to the chapter where the concept is first introduced so the glossary stays a navigation aid, not just a definition list.
