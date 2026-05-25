# Vulkan architecture overview

A pass through the object graph from the top down. This is the map; later chapters fill in details.

## ELI5

Think about how a movie production company is structured. There's the company itself (one per project; it owns the contracts and signs the cheques). Inside the company there's a specific film crew assembled for one movie. Inside the crew there are departments — camera, lighting, sound, set design — and each department has a small line of people you hand work to. There are stages where shooting actually happens, and there's a chain of approvals from the director down to the runner so that two people don't try to repaint the set at the same time someone is filming in front of it.

Vulkan has the same shape. The **instance** is the production company — one per app, the top-level "we are doing Vulkan things here" registration. **Physical devices** are the studio lots available to you (your GPUs); you pick one. The **logical device** is the crew you actually hire for the shoot — a specific working relationship with that one GPU. **Queues** are the small lines of staff in each department; you don't call the GPU directly, you stack work in a queue and the GPU pulls from it. **Command buffers** are the storyboards: a pre-recorded list of every shot to take, handed off as a batch.

Then there's the bit that puts pixels on the screen: the **swapchain**. Think of a small stack of identical canvases the GPU paints onto in rotation. While the OS is showing canvas #1 in the window, the GPU is painting canvas #2; when #2 is done, the OS swaps them, the GPU starts on #3, and so on. **Render passes**, **pipelines**, and **framebuffers** are the schemas and stencils that describe *how* to paint a canvas — the materials list and the master template, all decided before the painting starts.

The rest of this chapter is a guided walk down the company org chart. Each section names a role, says who that role answers to, and points at the substep where you actually hire one.

## Top of the tree: `VkInstance`

A [`VkInstance`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkInstance.html) is your application's connection to the Vulkan implementation on this machine. One per process, almost always. Created by [`vkCreateInstance`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateInstance.html); destroyed by [`vkDestroyInstance`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyInstance.html).

When you create an instance, you tell Vulkan:

* What your application is called (mostly for debugging).
* Which **API version** you target (we use 1.3).
* Which **layers** you want loaded — validation is the big one.
* Which **extensions** you need — `VK_KHR_surface` and the platform window-system extensions, plus `VK_EXT_debug_utils` in debug builds.

The instance is the bootstrap. You query the available physical devices through it; you create surfaces through it; everything else hangs off the device that hangs off the instance.

## `VkPhysicalDevice` — a GPU

After creating the instance, you enumerate the GPUs:

```
vkEnumeratePhysicalDevices(instance, &count, ...)
```

Each [`VkPhysicalDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkPhysicalDevice.html) represents one piece of hardware: your discrete GPU, your integrated GPU, a virtual GPU, etc. Physical devices are *not* created or destroyed by you — they exist for as long as the instance does. You pick one for your application.

Selection criteria typically: does it support graphics? Does it support presenting to our surface? Does it have the extensions we need (e.g. `VK_KHR_swapchain`)? For the project, we pick the first one that satisfies our basics — see [Substep 2.4](../phase-2-vulkan-bringup/2.4-physical-device.md).

## `VkDevice` — your handle for actually doing work

A [`VkDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkDevice.html) is a **logical** device. It's your application's open session with one physical device — analogous to a database connection. You create it from a physical device with [`vkCreateDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateDevice.html), you destroy it with [`vkDestroyDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyDevice.html). Almost every interesting Vulkan function takes a `VkDevice` as its first argument.

When you create the device, you tell it:

* Which **queue families** you want and how many queues from each.
* Which **device extensions** to enable ([`VK_KHR_swapchain`](https://registry.khronos.org/vulkan/specs/latest/man/html/VK_KHR_swapchain.html) for sure).
* Which **optional features** to enable (e.g. anisotropic filtering — we don't enable any in Phase 2).

## `VkQueue` — where you submit work

You don't *call* the GPU directly. You record commands into a command buffer, then submit the command buffer to a **queue**. The [`VkQueue`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkQueue.html) is the GPU's inbox for your application's work.

Queues come in **families**. A queue family has capabilities — graphics, compute, transfer, present (the ability to hand images to the display) — and the physical device tells you how many queues exist in each family. Real GPUs typically have:

* A general graphics+compute+transfer queue family with several queues.
* A compute-only family.
* A transfer-only family for fast PCIe copies.

For this project we only use one: a graphics+present queue. We grab one queue from it. (On some GPUs, graphics and present happen to be the same family; on others, they're separate. Code has to handle both.)

You don't create queues — they're already there, intrinsic to the device. You ask the device for a handle: [`vkGetDeviceQueue`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkGetDeviceQueue.html)`(device, family, index, &queue)`.

## Recording work: command pool → command buffer → commands

Vulkan does not have functions like `vkDrawNow(triangle)`. You build up a list of commands ahead of time and submit them as a batch:

1. Create a [`VkCommandPool`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkCommandPool.html) — an allocator for command buffers from a specific queue family.
2. Allocate one or more [`VkCommandBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkCommandBuffer.html)s from the pool.
3. [`vkBeginCommandBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkBeginCommandBuffer.html) → record `vkCmd*` calls → [`vkEndCommandBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkEndCommandBuffer.html).
4. [`vkQueueSubmit`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkQueueSubmit.html)`(queue, &cmd_buf, &fence)` — the GPU starts executing asynchronously.

Each `vkCmd*` call is *recording*, not *executing*. The work happens later, when the queue picks the buffer up.

## Showing the result: swapchain and present

The screen is not a Vulkan-native concept. To put pixels on the user's display, you go through the platform's window system, which Vulkan accesses via the [`VK_KHR_surface`](https://registry.khronos.org/vulkan/specs/latest/man/html/VK_KHR_surface.html) extension.

1. Create a [`VkSurfaceKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkSurfaceKHR.html) for your window. SDL gives us this through `SDL_Vulkan_CreateSurface`.
2. Create a [`VkSwapchainKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkSwapchainKHR.html) for the surface. The swapchain is a small pool of images (typically 2–4) that the GPU renders into, and the OS displays.
3. Each frame:
   * [`vkAcquireNextImageKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkAcquireNextImageKHR.html) — get an index into the swapchain's image array; the OS picks which one is "free" to draw into.
   * Render into that image (record + submit a command buffer that targets the image).
   * [`vkQueuePresentKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkQueuePresentKHR.html) — hand the image back to the OS for display.

The swapchain is where Vulkan meets the windowing system, and it's the source of about 40% of every Vulkan project's bugs (resize handling, recreation on out-of-date errors, image format mismatches). We touch it in Substeps 2.6, 2.10, and 2.11.

## Describing how to draw: render passes and pipelines

A **render pass** describes the *attachments* (color buffer, depth buffer) used during rendering, how they're loaded (cleared? loaded from previous frame? don't care?), how they're stored (kept? discarded?), and what their layout should be on entry and exit. The render pass is *not* the rendering itself — it's a schema for it.

A **graphics pipeline** is the snapshot of *every* setting that affects how primitives are turned into pixels: which shaders, which vertex format, which raster state (cull mode, front face, polygon mode), which blend equation, which depth test. Vulkan compiles all of this into one immutable [`VkPipeline`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkPipeline.html) object up front. Switching pipelines mid-frame is a real cost; modern engines minimize it.

Both render passes and pipelines are immutable after creation. To change anything, you build a new one.

## Bridging schema and reality: framebuffers

A **framebuffer** binds *concrete* image views to the *abstract* attachment slots of a render pass. The render pass says "I have one color attachment of format [`VK_FORMAT_B8G8R8A8_SRGB`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkFormat.html)"; the framebuffer says "...and the actual color attachment for this frame is this particular swapchain image view."

You typically create one framebuffer per swapchain image. When the swapchain is recreated (resize), the framebuffers must be recreated too.

(In Vulkan 1.3 with dynamic rendering, framebuffers and render passes become optional. We don't use dynamic rendering yet — sticking with classical render-pass-based rendering through Phase 3 because the tutorials assume it.)

## Talking to the GPU: synchronization primitives

The GPU runs asynchronously from the CPU. We use three primitives to coordinate:

* **[`VkFence`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkFence.html)** — GPU-signals-CPU. CPU can wait on it. Used to know when a submitted command buffer has finished.
* **[`VkSemaphore`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkSemaphore.html)** — GPU-signals-GPU. Used to chain dependencies between submissions / present operations without waking the CPU.
* **[`VkEvent`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkEvent.html)** — fine-grained barriers within a command buffer. We don't use these in Phase 2.

Plus **pipeline barriers** for ordering memory accesses and image layout transitions within a command buffer — covered in Substep 2.8a and Phase 3 (texture transitions).

## Memory: buffers, images, allocations

Vulkan exposes GPU memory as an explicit resource:

1. Create a [`VkBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkBuffer.html) or [`VkImage`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkImage.html) (this only describes the resource; no memory yet).
2. Query its memory requirements ([`vkGetBufferMemoryRequirements`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkGetBufferMemoryRequirements.html)).
3. Allocate memory from the right *memory type* ([`vkAllocateMemory`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkAllocateMemory.html)).
4. Bind the resource to the memory ([`vkBindBufferMemory`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkBindBufferMemory.html)).

Memory types differ in where the memory lives (system RAM, GPU VRAM, somewhere mappable on the PCIe bar) and what properties they have (host-visible? host-coherent? device-local?). You pick based on access pattern: vertex buffers want device-local; staging buffers want host-visible.

For Phase 3 we hand-roll allocations. In production, **VMA** (Vulkan Memory Allocator) does sub-allocation across fewer big device allocations — see the [template extraction milestone](../template-extraction-milestone.md).

## Sharing data with shaders: descriptors

Shaders can't see Vulkan resources directly. You expose resources to them through **descriptors**:

* A **descriptor set layout** declares "binding 0 is a uniform buffer in the vertex stage, binding 1 is a combined image sampler in the fragment stage."
* A **descriptor pool** allocates descriptor sets.
* A **descriptor set** is the concrete binding: "binding 0 → this VkBuffer at offset 0 size 256; binding 1 → this [`VkImageView`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkImageView.html) + this [`VkSampler`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkSampler.html)."
* The **pipeline layout** describes which descriptor set layouts the pipeline expects.

We don't have any descriptors in Phase 2 (the triangle takes no inputs from the CPU besides vertex attributes). Phase 3 (Substep 3.4) introduces uniform buffers, and Substep 3.8 introduces textures.

## The dependency tree, top down

```
VkInstance
 ├── VkSurfaceKHR (per-window)
 ├── VkDebugUtilsMessengerEXT
 └── VkPhysicalDevice (enumerated, not created)
      └── VkDevice
           ├── VkQueue (handles, not created)
           ├── VkSwapchainKHR
           │    └── VkImage (owned by swapchain; we don't destroy)
           │         └── VkImageView (we create + destroy)
           │              └── VkFramebuffer (binds view to render pass)
           ├── VkRenderPass
           │    └── VkPipeline (references render pass + layout)
           │         └── VkPipelineLayout (references descriptor set layouts)
           ├── VkCommandPool
           │    └── VkCommandBuffer
           ├── VkBuffer / VkImage
           │    └── VkDeviceMemory (separately allocated, bound)
           ├── VkDescriptorPool
           │    └── VkDescriptorSet
           ├── VkDescriptorSetLayout
           ├── VkSampler
           ├── VkSemaphore
           ├── VkFence
           └── VkShaderModule (consumed by pipeline creation; usually short-lived)
```

Same picture as a flowchart — useful when you want to *see* which boxes a given handle hangs from:

```mermaid
flowchart TD
    Instance["VkInstance"]
    Surface["VkSurfaceKHR<br/>(per-window)"]
    Debug["VkDebugUtilsMessengerEXT"]
    PD["VkPhysicalDevice<br/>(enumerated, not created)"]
    Device["VkDevice"]
    Queue["VkQueue<br/>(retrieved, not created)"]
    Swap["VkSwapchainKHR"]
    Img["VkImage<br/>(owned by swapchain)"]
    View["VkImageView<br/>(we create + destroy)"]
    FB["VkFramebuffer"]
    RP["VkRenderPass"]
    Pipe["VkPipeline"]
    PL["VkPipelineLayout"]
    DSL["VkDescriptorSetLayout"]
    Pool["VkCommandPool"]
    Cmd["VkCommandBuffer"]
    Buf["VkBuffer / VkImage<br/>(resources)"]
    Mem["VkDeviceMemory"]
    DPool["VkDescriptorPool"]
    DSet["VkDescriptorSet"]
    Sem["VkSemaphore"]
    Fence["VkFence"]
    Shader["VkShaderModule"]

    Instance --> Surface
    Instance --> Debug
    Instance --> PD
    PD --> Device
    Device --> Queue
    Device --> Swap
    Swap --> Img
    Img --> View
    View --> FB
    RP --> FB
    Device --> RP
    Device --> Pipe
    RP -.referenced by.-> Pipe
    PL --> Pipe
    DSL --> PL
    Device --> Pool
    Pool --> Cmd
    Device --> Buf
    Buf --> Mem
    Device --> DPool
    DPool --> DSet
    Device --> Sem
    Device --> Fence
    Device --> Shader
    Shader -.consumed by.-> Pipe
```

Solid arrows are parent → child ownership (the child must be destroyed before the parent). Dotted arrows are *references* — the target uses the source at creation time but doesn't *own* it.

Destruction order is **reverse** of creation. Everything child must be destroyed before its parent. Validation layers will scream when you violate this.

## Where the project is in this tree, as of 2026-05-24

We have: instance, debug messenger, surface, physical device, logical device + queues, swapchain, image views, render pass, pipeline + layout, framebuffers, command pool + buffers, semaphores + fences, one vertex buffer + memory.

We don't have yet: index buffer (3.3), descriptor sets (3.4), depth buffer (3.5), samplers + textures (3.8). Those come in Phase 3.

## Cross-references

* [Handles and lifetimes](handles-and-lifetimes.md) — every object above has the same `vkCreate`/`vkDestroy` shape.
* [Phase 2 overview](../phase-2-vulkan-bringup/index.md) — where this diagram becomes code.

## Spec references

- [`vkAcquireNextImageKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkAcquireNextImageKHR.html)
- [`vkAllocateMemory`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkAllocateMemory.html)
- [`vkBeginCommandBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkBeginCommandBuffer.html)
- [`vkBindBufferMemory`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkBindBufferMemory.html)
- [`vkCreateDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateDevice.html)
- [`vkCreateInstance`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateInstance.html)
- [`vkDestroyDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyDevice.html)
- [`vkDestroyInstance`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyInstance.html)
- [`vkEndCommandBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkEndCommandBuffer.html)
- [`vkGetBufferMemoryRequirements`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkGetBufferMemoryRequirements.html)
- [`vkGetDeviceQueue`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkGetDeviceQueue.html)
- [`vkQueuePresentKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkQueuePresentKHR.html)
- [`vkQueueSubmit`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkQueueSubmit.html)
- [`VkBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkBuffer.html)
- [`VkCommandBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkCommandBuffer.html)
- [`VkCommandPool`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkCommandPool.html)
- [`VkDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkDevice.html)
- [`VkEvent`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkEvent.html)
- [`VkFence`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkFence.html)
- [`VkFormat`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkFormat.html)
- [`VkImage`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkImage.html)
- [`VkImageView`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkImageView.html)
- [`VkInstance`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkInstance.html)
- [`VkPhysicalDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkPhysicalDevice.html)
- [`VkPipeline`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkPipeline.html)
- [`VkQueue`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkQueue.html)
- [`VkSampler`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkSampler.html)
- [`VkSemaphore`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkSemaphore.html)
- [`VkSurfaceKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkSurfaceKHR.html)
- [`VkSwapchainKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkSwapchainKHR.html)
- [`VK_KHR_surface`](https://registry.khronos.org/vulkan/specs/latest/man/html/VK_KHR_surface.html)
- [`VK_KHR_swapchain`](https://registry.khronos.org/vulkan/specs/latest/man/html/VK_KHR_swapchain.html)

## What the official docs say

### On the instance

> [There is no global state in Vulkan and all per-application state is stored in a `VkInstance` object. Creating a `VkInstance` object initializes the Vulkan library and allows the application to pass information about itself to the implementation.](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#initialization-instances)

In practice: the instance IS Vulkan's per-process root — there's no `vkInit()` and no implicit globals. Every later handle traces back to (or is created from) the instance, which is why destruction order matters so much.

### On physical devices

> [Vulkan separates the concept of physical and logical devices. A physical device usually represents a single complete implementation of Vulkan (excluding instance-level functionality) available to the host, of which there are a finite number.](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#devsandqueues-physical-device-enumeration)

The "physical" / "logical" split is the spec's way of saying *enumerate hardware, then open a session against the one you picked*. [`VkPhysicalDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkPhysicalDevice.html) handles are not created by you and not destroyed — they exist for as long as the instance does.

### On the logical device

> [A logical device represents an instance of that implementation with its own state and resources independent of other logical devices. Logical devices are represented by `VkDevice` handles.](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#devsandqueues-devices)

Once you have a [`VkDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkDevice.html), almost every interesting Vulkan call takes it as the first argument. The logical device is the "open file handle to this GPU" — close it (`vkDestroyDevice`) and every child handle (queues, swapchains, pipelines) becomes invalid.

### On queues

> [Creating a logical device also creates the queues associated with that device. The queues to create are described by a set of `VkDeviceQueueCreateInfo` structures that are passed to `vkCreateDevice` in `pQueueCreateInfos`.](https://registry.khronos.org/vulkan/specs/latest/man/html/VkDeviceQueueCreateInfo.html)

Queues are *born with* the device — you ask for them at `vkCreateDevice` time and retrieve handles afterward via [`vkGetDeviceQueue`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkGetDeviceQueue.html). They die with the device. This is why there's no `vkCreateQueue` / `vkDestroyQueue`.

### On command buffers

> [Command buffers are objects used to record commands which can be subsequently submitted to a device queue for execution. There are two levels of command buffers - primary command buffers, which can execute secondary command buffers, and which are submitted to queues, and secondary command buffers, which can be executed by primary command buffers, and which are not directly submitted to queues.](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#commandbuffers)

In practice for this project: every `vkCmd*` call *records* into a primary command buffer; the GPU only starts executing when [`vkQueueSubmit`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkQueueSubmit.html) hands the buffer to a queue. We never use secondary command buffers — they're a multithreaded-recording optimization out of scope until much later.

### On render passes

> [A render pass represents a collection of attachments, subpasses, and dependencies between the subpasses, and describes how the attachments are used over the course of the subpasses.](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#renderpass)

The render pass is the *schema*: it declares which color/depth attachments exist, how they're loaded and stored, and what layouts they sit in across stages. The actual concrete images come later (via a `VkFramebuffer`), and the actual drawing later still (via `vkCmd*` between [`vkCmdBeginRenderPass`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCmdBeginRenderPass.html) and [`vkCmdEndRenderPass`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCmdEndRenderPass.html)).

### On graphics pipelines

> [Graphics pipelines consist of multiple shader stages, multiple fixed-function pipeline stages, and a pipeline layout.](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#pipelines-graphics)

A [`VkPipeline`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkPipeline.html) is the frozen snapshot of *every* state setting that affects rasterization for a given draw — shaders, vertex format, blend, depth, raster state, the lot. Once baked, it's immutable; "change one thing" means building a new pipeline. This is what makes Vulkan draws fast and what makes pipeline-state-management a real subsystem in larger engines.

## Current context

_As of 2026-05-24._

Every major object in the architecture diagram is now a live `Renderer` member. Member declarations in `src/render/renderer.hpp`:

- `instance_` — `renderer.hpp:62` (created at `renderer.cpp:426` `create_instance()`)
- `debug_messenger_` — `renderer.hpp:63` (created at `renderer.cpp:1154` `setup_debug_messenger()`)
- `surface_` — `renderer.hpp:65` (created at `renderer.cpp:469` `create_surface()`, via `SDL_Vulkan_CreateSurface`)
- `physical_device_` — `renderer.hpp:66` (picked at `renderer.cpp:477` `pick_physical_device()`)
- `graphics_family_` / `present_family_` — `renderer.hpp:68-69`
- `device_` — `renderer.hpp:73` (created at `renderer.cpp:512` `create_logical_device()`)
- `graphics_queue_` / `present_queue_` — `renderer.hpp:74-75` (retrieved via `vkGetDeviceQueue`)
- `swapchain_` / `swapchain_images_` / `swapchain_format_` / `swapchain_extent_` — `renderer.hpp:79-82` (created at `renderer.cpp:553` `create_swapchain()`)
- `swapchain_image_views_` — `renderer.hpp:83` (created at `renderer.cpp:612` `create_image_views()`)
- `render_pass_` — `renderer.hpp:84` (created at `renderer.cpp:643` `create_render_pass()`)
- `descriptor_set_layout_` — `renderer.hpp:86` (created at `renderer.cpp:686` `create_descriptor_set_layout()`)
- `pipeline_layout_` / `pipeline_` — `renderer.hpp:87-88` (created at `renderer.cpp:705` `create_graphics_pipeline()`)
- `swapchain_framebuffers_` — `renderer.hpp:90` (created at `renderer.cpp:850` `create_framebuffers()`)
- `command_pool_` / `command_buffers_` — `renderer.hpp:92-93` (created at `renderer.cpp:870` and `renderer.cpp:1061`)
- `vertex_buffer_` / `index_buffer_` (+ memory) — `renderer.hpp:95-98` (DEVICE_LOCAL, staged via `copy_buffer()` at `renderer.cpp:909`)
- `uniform_buffers_` / `uniform_buffers_memory_` / `uniform_buffers_mapped_` — `renderer.hpp:99-101` (created at `renderer.cpp:990`)
- `descriptor_pool_` / `descriptor_sets_` — `renderer.hpp:102-103` (created at `renderer.cpp:1011` and `renderer.cpp:1028`)
- `image_available_semaphores_` / `render_finished_semaphores_` / `in_flight_fences_` — `renderer.hpp:105-107` (created at `renderer.cpp:1121` and `renderer.cpp:1134`)

Notes:
- `render_finished_semaphores_` is sized to `swapchain_images_.size()` (per-image), not `kMaxFramesInFlight` — see Substep 2.11 for why.
- We still don't have a depth image / view / memory (3.5) or sampler + texture image (3.8). Those slots in the diagram are unfilled.
