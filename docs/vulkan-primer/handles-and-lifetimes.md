# Handles and lifetimes

## ELI5

Picture the coat check at a fancy theater. You walk up, hand the attendant your coat, and they hand you back a small numbered ticket. The ticket isn't your coat — you can't wear it, it doesn't keep you warm, you can't tell anything about the coat from looking at the ticket. But when you present the ticket at the end of the night, the attendant goes into the back room and brings your specific coat back. The ticket is *a reference the attendant can resolve*. That's a Vulkan **handle**.

Every Vulkan object you "create" is really the driver storing a coat in the back room and handing you a numbered ticket. [`VkInstance`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkInstance.html), [`VkBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkBuffer.html), [`VkPipeline`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkPipeline.html) — they all look like little integers in your code, but they're tickets the driver uses to find the real thing internally. You never poke at the coat directly; you just give the ticket back when you call `vkCreate*` / `vkDestroy*` functions.

The lifetime rules follow naturally from the coat check analogy. **Every ticket you take out, you have to return.** If you walk out of the theater with a ticket still in your pocket, the attendant ends their shift with an unclaimed coat — that's a *leak*. And **you can't close down the coat check while customers still hold tickets** — that's destroying a parent (the coat check) while a child (a coat someone's still claiming) is alive. The validation layer is the manager who walks the room before closing time and shouts at you for both mistakes.

There's one more wrinkle worth seeing up front: building things and tearing them down happen in **opposite orders**. To open the theater you first build the building, then install the coat check, then hang racks, then start taking coats. To close it you do the reverse — empty the racks, dismantle the coat check, lock the building. Get the teardown order wrong and you'll be carrying coats out into the parking lot in the rain.

## What `VkXxx` actually is

A `VkInstance` is not a struct you can poke at. It's a `typedef`'d **opaque handle** — usually a `uint64_t`-like integer that the Vulkan implementation interprets internally. From your code's perspective, a `VkInstance` is "the cookie I pass to Vulkan functions that need to know which instance I'm talking about." You never dereference it.

This is why:

* You pass handles by value (`VkInstance instance`, not `VkInstance &instance`) — they're pointer-sized scalars.
* You can compare them to [`VK_NULL_HANDLE`](https://registry.khronos.org/vulkan/specs/latest/man/html/VK_NULL_HANDLE.html) to check if you've successfully created one.
* You can store them in `std::vector<`[`VkCommandBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkCommandBuffer.html)`>` cheaply — copying is just copying an integer.

The handle has no destructor. There's no C++ object backing it. Lifetime is **entirely** governed by the matching `vkCreate*` / `vkDestroy*` pair.

## The `vkCreateXxx` / `vkDestroyXxx` rule

For every Vulkan object that you create, there's exactly one matching destroy call. Most follow this shape:

| Create | Destroy |
|---|---|
| [`vkCreateInstance`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateInstance.html) | [`vkDestroyInstance`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyInstance.html) |
| [`vkCreateDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateDevice.html) | [`vkDestroyDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyDevice.html) |
| [`vkCreateSwapchainKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateSwapchainKHR.html) | [`vkDestroySwapchainKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroySwapchainKHR.html) |
| [`vkCreateImageView`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateImageView.html) | [`vkDestroyImageView`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyImageView.html) |
| [`vkCreateRenderPass`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateRenderPass.html) | [`vkDestroyRenderPass`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyRenderPass.html) |
| [`vkCreatePipelineLayout`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreatePipelineLayout.html) | [`vkDestroyPipelineLayout`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyPipelineLayout.html) |
| [`vkCreateGraphicsPipelines`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateGraphicsPipelines.html) | [`vkDestroyPipeline`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyPipeline.html) *(note: singular)* |
| [`vkCreateFramebuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateFramebuffer.html) | [`vkDestroyFramebuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyFramebuffer.html) |
| [`vkCreateCommandPool`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateCommandPool.html) | [`vkDestroyCommandPool`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyCommandPool.html) |
| [`vkCreateBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateBuffer.html) | [`vkDestroyBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyBuffer.html) |
| [`vkAllocateMemory`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkAllocateMemory.html) | [`vkFreeMemory`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkFreeMemory.html) |
| [`vkCreateSemaphore`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateSemaphore.html) | [`vkDestroySemaphore`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroySemaphore.html) |
| [`vkCreateFence`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateFence.html) | [`vkDestroyFence`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyFence.html) |
| [`vkCreateShaderModule`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateShaderModule.html) | [`vkDestroyShaderModule`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyShaderModule.html) |

A few are weird and don't follow the pattern:

* **Allocations from a pool** are *allocated* not *created*: [`vkAllocateCommandBuffers`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkAllocateCommandBuffers.html) (from a command pool), [`vkAllocateDescriptorSets`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkAllocateDescriptorSets.html) (from a descriptor pool). Their lifetime ends with either an explicit free ([`vkFreeCommandBuffers`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkFreeCommandBuffers.html)) or with the pool's destruction. The renderer doesn't `vkFreeCommandBuffers` for the per-frame buffers — they die with the command pool in `shutdown()`. (We *do* `vkFreeCommandBuffers` for the transient copy-buffer one-shot — see Substep 3.2.)
* **Queues** are *retrieved*, not created: [`vkGetDeviceQueue`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkGetDeviceQueue.html). They die with the device.
* **Swapchain images** are *retrieved* from the swapchain: [`vkGetSwapchainImagesKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkGetSwapchainImagesKHR.html). They die with the swapchain. We do *not* [`vkDestroyImage`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyImage.html) on them.
* **Memory** comes from `vkAllocateMemory` and is bound to a `VkBuffer` or [`VkImage`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkImage.html). The memory and the resource are *separate* objects with separate destructions; the binding doesn't transfer ownership. You must `vkFreeMemory` whatever you `vkAllocateMemory`, and you must `vkDestroyBuffer` / `vkDestroyImage` whatever you `vkCreate*`'d.

The lifecycle of a buffer + its memory is its own little state machine. The two objects are born independently, briefly meet through [`vkBindBufferMemory`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkBindBufferMemory.html), and have to die in a specific order:

```mermaid
stateDiagram-v2
    [*] --> NoBuffer
    NoBuffer --> BufferCreated: vkCreateBuffer
    BufferCreated --> ReqsKnown: vkGetBufferMemoryRequirements
    ReqsKnown --> MemAllocated: vkAllocateMemory<br/>(picked compatible memory type)
    MemAllocated --> Bound: vkBindBufferMemory
    Bound --> Bound: vkCmd* uses it<br/>(record/submit)
    Bound --> BufferDestroyed: vkDestroyBuffer<br/>(memory still alive)
    BufferDestroyed --> [*]: vkFreeMemory
    note right of Bound
        Validation watches:
        - destroy buffer BEFORE free memory
        - never free memory still
          referenced by an in-flight cmd
    end note
```

The state machine looks small, but every arrow has a sharp edge: skip [`vkGetBufferMemoryRequirements`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkGetBufferMemoryRequirements.html) and you'll allocate the wrong size; pick a memory type without `HOST_VISIBLE` when you need to `memcpy` into it and the map will fail; free the memory before destroying the buffer and validation flags an "object still bound to freed memory" error.

## Destruction order

A parent object must outlive every child that references it. If you destroy the instance while a swapchain is still alive, the validation layer will report it and the program will likely crash. The destruction order in `Renderer::shutdown()` is the reverse of the creation order in `Renderer::init()` — this is not a coincidence.

The general rule: when destroying, walk the [architecture tree](architecture-overview.md#the-dependency-tree-top-down) from leaves to root. The renderer does this with one big sequence of `if (handle != VK_NULL_HANDLE) vkDestroyXxx(...)` calls.

The mirror-image symmetry between creation and destruction looks like this:

```mermaid
sequenceDiagram
    participant App as Renderer::init()
    participant Vk as Vulkan driver
    Note over App,Vk: Creation: walk the tree top-down
    App->>Vk: vkCreateInstance
    Vk-->>App: VkInstance handle
    App->>Vk: vkCreateDevice
    Vk-->>App: VkDevice handle
    App->>Vk: vkCreateSwapchainKHR
    Vk-->>App: VkSwapchainKHR handle
    App->>Vk: vkCreateImageView (xN)
    Vk-->>App: VkImageView handles
    App->>Vk: vkCreateFramebuffer (xN)
    Vk-->>App: VkFramebuffer handles
```

```mermaid
sequenceDiagram
    participant App as Renderer::shutdown()
    participant Vk as Vulkan driver
    Note over App,Vk: Destruction: walk the tree leaves-up (reverse)
    App->>Vk: vkDestroyFramebuffer (xN)
    App->>Vk: vkDestroyImageView (xN)
    App->>Vk: vkDestroySwapchainKHR
    App->>Vk: vkDestroyDevice
    App->>Vk: vkDestroyInstance
```

Read the two diagrams as a stack: whatever you pushed last gets popped first.

## `VK_NULL_HANDLE` as a sentinel

Every handle field is initialized to `VK_NULL_HANDLE` (a macro for "the zero handle, definitely not valid"). The pattern in `shutdown()`:

```cpp
if (pipeline_ != VK_NULL_HANDLE) {
  vkDestroyPipeline(device_, pipeline_, nullptr);
  pipeline_ = VK_NULL_HANDLE;
  /// ^^^ null it out, so a second shutdown() call won't double-destroy.
}
```

This makes `shutdown()` **idempotent** — call it twice, no problem; call it after partial init failure, no problem. The destructor leans on this idempotency: `~Renderer()` calls `shutdown()`, and explicit `shutdown()` calls earlier in error-handling paths don't conflict.

## Where ownership lives in this project

```
Renderer
 ├── owns: instance_, debug_messenger_, surface_, device_, swapchain_,
 │         render_pass_, pipeline_layout_, pipeline_, command_pool_,
 │         vertex_buffer_ (+ memory), index_buffer_ (+ memory),
 │         image_available_semaphores_, render_finished_semaphores_,
 │         in_flight_fences_
 ├── owns (via vector): swapchain_image_views_, swapchain_framebuffers_,
 │                      command_buffers_
 └── borrows: window_ (owned by main.cpp), physical_device_ (owned by instance),
              graphics_queue_, present_queue_ (owned by device),
              swapchain_images_ (owned by swapchain)
```

"Owns" means: `Renderer::shutdown()` is the place where the corresponding `vkDestroyXxx` gets called.

"Borrows" means: somebody else (Vulkan, SDL, the instance, the device) is responsible for cleanup. We hold the handle for our convenience but we never destroy it.

## Allocator callbacks

Every `vkCreate*` / `vkDestroy*` takes a `const `[`VkAllocationCallbacks`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkAllocationCallbacks.html)`*` parameter. You'll see it as the third or fourth argument:

```cpp
vkCreateInstance(&info, nullptr, &instance_);
                       ^^^^^^^
                       allocator callbacks pointer - we pass nullptr
```

Pass `nullptr` — you almost never customize this. If you do, you can hook into all CPU allocations Vulkan does (for instrumentation, tracking, etc.). The pattern is identical at the call sites whether you customize or not, so once you're used to seeing `nullptr` there, it disappears visually.

## `pNext` chains

Most create-info structs have a `pNext` field. It's a `const void*` that points to a follow-on struct, which itself has an `sType` and a `pNext` — forming a linked list. This is how Vulkan extensions add fields to existing structs without breaking ABI.

In Phase 2 we don't use any `pNext` chains. They start showing up in Phase 3 (for example, [`VkPhysicalDeviceFeatures2`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkPhysicalDeviceFeatures2.html) with extension feature chains) and definitely in Phase 4+ (for newer features that came in extensions before being promoted).

The default value when you skip `.pNext = ...` is `nullptr`, which means "no extensions in the chain."

## Common pitfalls

* **Destroying out of order.** Symptom: `[vk] vkDestroyXxx: Object X is still in use by Y.` Fix: walk the dependency tree from leaves to root.
* **Forgetting to null after destroy.** Symptom: second `shutdown()` call (e.g., explicit + destructor) calls `vkDestroyXxx` on a stale handle, validation layer complains or program crashes. Fix: every destroy is followed by `handle = VK_NULL_HANDLE`.
* **Destroying images from the swapchain.** Symptom: validation layer reports invalid handle. Fix: don't. The swapchain owns them. You destroy the image *views* you created, plus the swapchain itself.
* **Forgetting to free memory after destroying a buffer.** Symptom: leak. The validation layer doesn't always catch this (memory is "free-able after the buffer is destroyed"), but tools like Vulkan Memory Allocator and `vkValidationLayerSettings` [`VK_VALIDATION_FEATURE_ENABLE_GPU_ASSISTED_EXT`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkValidationFeatureEnableEXT.html) will.
* **Destroying memory before the buffer / image it's bound to.** Symptom: validation error. Fix: destroy buffer first, then memory.
* **Reusing a handle slot across shutdowns without resetting.** If `Renderer::init` is called twice on the same instance without `shutdown` between, you'd leak. The class isn't designed for that — `Renderer::init` is called once per process. Don't get clever.

## A cautionary tale: the 2026-05-11 framebuffer leak

This bug is worth its own subsection because it is *exactly* the failure mode this chapter warns against, and it survived two passes of substep review before validation caught it.

While refactoring for Substep 2.10 (swapchain recreation), framebuffer destruction moved out of `shutdown()` and into a new `cleanup_swapchain()` helper — the idea being that recreation needs the same teardown that shutdown does, so factor it. The refactor moved the destroy *loop* but left behind a stale `swapchain_framebuffers_.clear()` in `shutdown()`. That `clear()` ran *before* `cleanup_swapchain()` could iterate the vector.

Sequence on shutdown:

1. `shutdown()` runs.
2. The leftover `swapchain_framebuffers_.clear()` empties the vector — handle values lost, but the framebuffers themselves are still alive in the driver.
3. `cleanup_swapchain()` runs, iterates an empty vector, destroys nothing.
4. `vkDestroyDevice` runs.
5. Validation layer: "device destroyed while 4 framebuffer handles are still live." Leak.

The fix was one line: remove the stale `clear()`. But the lesson is structural:

* **Destruction is *iteration over still-live handles, then container clear*.** Reverse the order and you leak.
* **Refactors that move resource teardown into helpers must move the container clear with the loop.** They are one operation.
* **Validation caught it instantly.** Without validation, the leak would have been a slow VRAM bleed over many runs — invisible unless you ran a single very long session, by which time the cause would be far behind you in commit history.

A second variant of the same bug appeared the same day after typing 2.11: `swapchain_framebuffers_.clear()` got dropped *inside* `cleanup_swapchain()` between the 2.10 and 2.11 edits. Symptom this time was harsher — `~Renderer()` calls `shutdown()` which calls `cleanup_swapchain()`, but by then `device_ == VK_NULL_HANDLE` and the second pass tried to destroy stale-handle entries the vector still held. Validation flagged it as `vkDestroyFramebuffer: Invalid device` and the process aborted with `SIGABRT`.

Both variants come back to the same discipline: **iterate, then clear, then destroy parent — every time, no shortcuts.**

## Cross-references

* [Architecture overview](architecture-overview.md) — the parent-child tree this chapter operationalizes.
* [Validation layers](validation-layers.md) — your detection net for lifetime errors.
* [RAII](../cpp-primer/raii.md) — how the C++ side governs *when* `shutdown()` runs.

## Spec references

- [`vkAllocateCommandBuffers`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkAllocateCommandBuffers.html)
- [`vkAllocateDescriptorSets`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkAllocateDescriptorSets.html)
- [`vkAllocateMemory`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkAllocateMemory.html)
- [`vkBindBufferMemory`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkBindBufferMemory.html)
- [`vkCreateBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateBuffer.html)
- [`vkCreateCommandPool`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateCommandPool.html)
- [`vkCreateDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateDevice.html)
- [`vkCreateFence`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateFence.html)
- [`vkCreateFramebuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateFramebuffer.html)
- [`vkCreateGraphicsPipelines`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateGraphicsPipelines.html)
- [`vkCreateImageView`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateImageView.html)
- [`vkCreateInstance`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateInstance.html)
- [`vkCreatePipelineLayout`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreatePipelineLayout.html)
- [`vkCreateRenderPass`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateRenderPass.html)
- [`vkCreateSemaphore`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateSemaphore.html)
- [`vkCreateShaderModule`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateShaderModule.html)
- [`vkCreateSwapchainKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateSwapchainKHR.html)
- [`vkDestroyBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyBuffer.html)
- [`vkDestroyCommandPool`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyCommandPool.html)
- [`vkDestroyDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyDevice.html)
- [`vkDestroyFence`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyFence.html)
- [`vkDestroyFramebuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyFramebuffer.html)
- [`vkDestroyImage`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyImage.html)
- [`vkDestroyImageView`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyImageView.html)
- [`vkDestroyInstance`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyInstance.html)
- [`vkDestroyPipeline`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyPipeline.html)
- [`vkDestroyPipelineLayout`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyPipelineLayout.html)
- [`vkDestroyRenderPass`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyRenderPass.html)
- [`vkDestroySemaphore`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroySemaphore.html)
- [`vkDestroyShaderModule`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyShaderModule.html)
- [`vkDestroySwapchainKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroySwapchainKHR.html)
- [`vkFreeCommandBuffers`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkFreeCommandBuffers.html)
- [`vkFreeMemory`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkFreeMemory.html)
- [`vkGetBufferMemoryRequirements`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkGetBufferMemoryRequirements.html)
- [`vkGetDeviceQueue`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkGetDeviceQueue.html)
- [`vkGetSwapchainImagesKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkGetSwapchainImagesKHR.html)
- [`VkAllocationCallbacks`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkAllocationCallbacks.html)
- [`VkBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkBuffer.html)
- [`VkCommandBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkCommandBuffer.html)
- [`VkImage`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkImage.html)
- [`VkInstance`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkInstance.html)
- [`VkPhysicalDeviceFeatures2`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkPhysicalDeviceFeatures2.html)
- [`VkPipeline`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkPipeline.html)
- [`VkValidationFeatureEnableEXT`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkValidationFeatureEnableEXT.html)
- [`VK_NULL_HANDLE`](https://registry.khronos.org/vulkan/specs/latest/man/html/VK_NULL_HANDLE.html)

## What the official docs say

### On object handles

> [Vulkan introduces the concept of objects. Objects are represented as Vulkan handles. The application generally creates/allocates objects by calling Vulkan commands, and the lifetime of each object is controlled by the application; objects can be destroyed/freed at any time, subject to certain constraints.](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#fundamentals-objectmodel-overview)

The "subject to certain constraints" is doing all the work in that sentence. The constraints are: parent-before-child for creation, child-before-parent for destruction, no destroying while in use by submitted GPU work. Every shutdown-time validation error in this project has been one of those three rules.

### On dispatchable vs non-dispatchable handles

> [Handles are either dispatchable or non-dispatchable. Dispatchable handle types are a pointer to an opaque type. ... Non-dispatchable handle types are a 64-bit integer type whose meaning is implementation-dependent.](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#fundamentals-objectmodel-overview)

In practice: you don't care about the distinction at the source level — every handle is `VkXxx`, passed by value, opaque. The distinction matters only when you start writing wrapper layers or debugging at the loader/ICD boundary. Worth knowing the term exists; not worth memorizing which is which.

### On parent-child lifetimes

> [Objects of a non-dispatchable type may not have unique handle values within a type or across types. ... A valid object must not be used after it has been destroyed.](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#fundamentals-objectmodel-lifetime)

> [Any command that takes such a handle as a parameter must not be called after the parent object has been destroyed.](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#fundamentals-objectmodel-lifetime)

This is the spec language for the entire `Renderer::shutdown()` discipline — destroy children before parents, walk the tree leaves-to-root. The 2026-05-11 framebuffer leak is exactly the failure mode this paragraph describes.

### On `VK_NULL_HANDLE`

> [`VK_NULL_HANDLE` is a reserved value representing a non-valid object handle. It may be passed to and returned from Vulkan commands only when specifically allowed.](https://registry.khronos.org/vulkan/specs/latest/man/html/VK_NULL_HANDLE.html)

We lean on this for the idempotent `if (handle != VK_NULL_HANDLE) vkDestroy...; handle = VK_NULL_HANDLE;` pattern in `shutdown()`. The "only when specifically allowed" caveat matters mostly for create-info structs that accept an optional handle (e.g., `basePipelineHandle`) — most function arguments do *not* permit `VK_NULL_HANDLE`, and passing it triggers a `-parameter` VUID.

### On allocator callbacks

> [Vulkan provides applications the opportunity to perform host memory allocations on behalf of the implementation. ... If `pAllocator` is `NULL`, then the implementation will use its own internal allocator.](https://registry.khronos.org/vulkan/specs/latest/man/html/VkAllocationCallbacks.html)

Why we pass `nullptr` everywhere: the spec explicitly says "if NULL, the implementation handles it." Custom allocators are an instrumentation/profiling feature, not a correctness requirement. The slot exists in every signature; we ignore it.

## Current context

_As of 2026-05-24._

`Renderer::shutdown()` lives at `src/render/renderer.cpp:283-364`. Read it top-to-bottom to see the reverse-of-init ordering in action:

1. `vkDeviceWaitIdle` — drain any in-flight work first (`renderer.cpp:285`).
2. Sync objects (semaphores + fences, per-frame-in-flight) — `renderer.cpp:287-294`.
3. Command pool (which implicitly frees the per-frame command buffers) — `renderer.cpp:295-299`.
4. Pipeline → pipeline layout → descriptor set layout → render pass — `renderer.cpp:300-315`.
5. Descriptor pool (sets die with it) — `renderer.cpp:316-320`.
6. Uniform buffers + memory (per-frame-in-flight pair) — `renderer.cpp:321-327`.
7. Vertex / index buffers + memory — `renderer.cpp:328-343`.
8. `cleanup_swapchain()` — framebuffers, image views, per-image `render_finished` semaphores, swapchain — `renderer.cpp:344`, body at `renderer.cpp:814-832`.
9. Device → surface → debug messenger → instance — `renderer.cpp:345-363`.

Recent additions to the teardown list: `descriptor_pool_` and the `uniform_buffers_` vector (added in 3.4b on 2026-05-24).

Notes:
- The 2026-05-11 framebuffer leak documented above is the real cautionary tale for this codebase — the stale `swapchain_framebuffers_.clear()` in `shutdown()` after refactoring framebuffer destroy into `cleanup_swapchain()`.
- A second variant of the same lifetime-discipline bug was caught on 2026-05-24: the initial 3.4b typing of `shutdown()` was missing `descriptor_pool_ = VK_NULL_HANDLE` after `vkDestroyDescriptorPool`, so the destructor's second `shutdown()` call hit it again and validation flagged `vkDestroyDescriptorPool: Invalid device`. Fix was one line — same pattern as every other destroy block in this function.
- TODO(template): the per-image vs per-frame-in-flight semaphore decision (the 2.11 fix) is worth a marker — non-obvious enough that a future project might re-stumble it.
