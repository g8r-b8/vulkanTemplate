# Phase 2 — Vulkan bringup

The first phase that actually puts pixels on the screen. By the end of Phase 2 we have a red→green→blue gradient triangle drawn into a properly-synchronized swapchain, with ESC cleanly tearing everything down and no validation errors. Total cost: roughly 1,100 lines of C++ across `renderer.hpp` + `renderer.cpp`.

This is the largest, densest phase in the project. It's split into 14 substeps because each adds one Vulkan concept on top of the previous.

## ELI5

Think of getting one triangle on screen as commissioning a custom factory to make a single picture, then hand-cranking the conveyor belt that delivers it to the viewing window. Modern GPU programming with Vulkan isn't "ask the driver to draw a triangle, please." It's "build the building, hire the workers, write the assembly-line instructions, set up the loading dock, and only then start production."

Most of Phase 2 is building infrastructure that produces zero visible output. Substeps 2.1–2.5 are paperwork: register your company with the city (the instance), set up a customer-complaints hotline (the debug messenger), lease a store window facing the street (the surface), choose which warehouse to operate out of (the physical device), and open the books (the logical device). Substeps 2.6–2.8 are the assembly line itself: stock the warehouse with paintings-in-progress (the swapchain), put windows on each one (image views), write the recipe for "paint" (the render pass), set up the assembly machine (the pipeline), mount the canvases (the framebuffers), and give workers a clipboard to record what to do (command buffers + sync). Only at substep 2.9 do we finally start the conveyor belt and a triangle appears.

Substeps 2.10 and 2.11 are the bug-fix tax: turns out if a customer resizes the store window, the whole warehouse needs to be rebuilt mid-production, and there's a subtle scheduling bug where the conveyor belt can outpace the painting workers. Both fixes came from real symptoms during interactive testing — they're permanent additions to the playbook.

If this feels like a lot for one triangle: it is. The payoff is Phase 3+, where adding new visual features (vertex buffers, textures, depth, multiple objects) is cheap because the infrastructure already exists.

## Substep dependency graph

```mermaid
flowchart TD
    A[2.1 Instance + validation] --> B[2.2 Debug messenger]
    A --> C[2.3 SDL surface]
    B --> C
    C --> D[2.4 Physical device]
    D --> E[2.5 Logical device + queues]
    E --> F[2.6 Swapchain]
    F --> G[2.7 Image views]
    F --> H[2.11 Per-image render-finished sems]
    G --> I[2.8a Render pass]
    I --> J[2.8b Shaders + pipeline]
    G --> K[2.8c Framebuffers]
    I --> K
    E --> L[2.8d Command pool + buffer]
    J --> L
    K --> L
    E --> M[2.8e Sync primitives]
    H --> N[2.9 draw_frame]
    L --> N
    M --> N
    N --> O[2.10 Swapchain recreation]
    H --> O
```

The graph shows why the chapter order is what it is. Every substep waits on its predecessors before it can compile, let alone run. Substep 2.11 is drawn as a sibling of 2.7 because it's tied to the swapchain (lifetime-wise) even though it was added much later in the project's timeline.

## The substeps

| # | Substep | Adds |
|---|---|---|
| 2.1 | [Instance and validation](2.1-instance-and-validation.md) | [`VkInstance`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkInstance.html), validation layer |
| 2.2 | [Debug messenger](2.2-debug-messenger.md) | Validation messages to stderr |
| 2.3 | [SDL surface](2.3-sdl-surface.md) | [`VkSurfaceKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkSurfaceKHR.html) for our window |
| 2.4 | [Physical device](2.4-physical-device.md) | [`VkPhysicalDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkPhysicalDevice.html) selection, queue family discovery |
| 2.5 | [Logical device and queues](2.5-logical-device-and-queues.md) | [`VkDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkDevice.html), [`VkQueue`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkQueue.html) handles |
| 2.6 | [Swapchain](2.6-swapchain.md) | [`VkSwapchainKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkSwapchainKHR.html), image array, format/extent/present-mode choices |
| 2.7 | [Image views](2.7-image-views.md) | [`VkImageView`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkImageView.html) per swapchain image |
| 2.8a | [Render pass](2.8a-render-pass.md) | [`VkRenderPass`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkRenderPass.html), one color attachment, one subpass |
| 2.8b | [Shaders and pipeline](2.8b-shaders-and-pipeline.md) | GLSL → SPIR-V, [`VkPipeline`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkPipeline.html) |
| 2.8c | [Framebuffers](2.8c-framebuffers.md) | [`VkFramebuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkFramebuffer.html) per swapchain image |
| 2.8d | [Command pool and buffer](2.8d-command-pool-and-buffer.md) | [`VkCommandPool`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkCommandPool.html), [`VkCommandBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkCommandBuffer.html), recording |
| 2.8e | [Sync primitives](2.8e-sync-primitives.md) | Semaphores + fences for frame pacing |
| 2.9 | [`draw_frame`](2.9-draw-frame.md) | Acquire / record / submit / present loop |
| 2.10 | [Swapchain recreation](2.10-swapchain-recreation.md) | Resize handling |
| 2.11 | [Per-image render-finished semaphores](2.11-per-image-render-finished-semaphores.md) | Validation-driven sync fix |

## How to read this phase

Read in order. Each substep adds to the one before; skipping ahead means trying to understand a fence reset without context for why fences exist.

The first three substeps (2.1, 2.2, 2.3) are setup that produces no visible output yet. Substeps 2.4–2.8 build the entire rendering machinery without yet calling it. Only 2.9 brings everything together and produces a triangle.

If you've read [the Vulkan primer](../vulkan-primer/index.md) first, the structure of each substep ("here's why this object exists in Vulkan's worldview, here's the code that creates it") will feel natural. If not, the primer is your map; consult it when a substep introduces a term you don't recognize.

## Code references

Every substep cross-references the actual code in `src/render/renderer.cpp`. The code there is the source of truth; chapters here teach you how to read it. If the chapter and the code disagree, fix the chapter.

## Cross-references

* [Vulkan primer](../vulkan-primer/index.md) — read first.
* [Phase 1 — Event loop](../phase-1-window-and-event-loop/event-loop.md) — where `renderer.draw_frame()` is called from.
* [Phase 3 overview](../phase-3-3d-primitives-and-camera/index.md) — what we build on Phase 2's foundation.

## Spec references

- [`VkCommandBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkCommandBuffer.html)
- [`VkCommandPool`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkCommandPool.html)
- [`VkDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkDevice.html)
- [`VkFramebuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkFramebuffer.html)
- [`VkImageView`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkImageView.html)
- [`VkInstance`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkInstance.html)
- [`VkPhysicalDevice`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkPhysicalDevice.html)
- [`VkPipeline`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkPipeline.html)
- [`VkQueue`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkQueue.html)
- [`VkRenderPass`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkRenderPass.html)
- [`VkSurfaceKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkSurfaceKHR.html)
- [`VkSwapchainKHR`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkSwapchainKHR.html)

## What the official docs say

### On `VkInstance`

> [There is no global state in Vulkan and all per-application state is stored in a `VkInstance` object.](https://registry.khronos.org/vulkan/specs/latest/man/html/VkInstance.html)

This single sentence sets the tone for the entire phase. Unlike OpenGL — which has a giant thread-local context the driver maintains for you — Vulkan keeps nothing for itself. The instance is the root of the handle tree, and every other object enumerated, created, or queried in Phase 2 hangs off it transitively.

### On `VkDevice`

> [Logical devices represent logical connections to physical devices.](https://registry.khronos.org/vulkan/specs/latest/man/html/VkDevice.html)

Once an instance exists, the physical device is just a `VkPhysicalDevice` handle representing one GPU. The logical device is where state lives — enabled features, enabled extensions, the queues you actually submit work to. Substeps 2.4–2.5 walk this transition from "the GPU exists" to "we have a session with the GPU."

### On the swapchain family

> [A swapchain is an abstraction for an array of presentable images that are associated with a surface.](https://registry.khronos.org/vulkan/specs/latest/man/html/VkSwapchainKHR.html)

Substeps 2.3, 2.6, 2.7 and 2.8c collectively build this abstraction up from nothing: surface (Vulkan's handle for a window), swapchain (the pool of presentable images), image views (typed windows into each image), and framebuffers (concrete binding to a render pass). The swapchain is what makes Vulkan capable of presenting to a screen at all — without it, you'd have a headless renderer.

## Current context

_As of 2026-05-24._

Phase 2 closed 2026-05-11. All 14 substeps (2.1–2.11, with 2.8 split a–e) are live in `src/render/renderer.cpp`. A red→green→blue gradient triangle renders to the swapchain; window resize survived 747+ rebuilds in interactive testing with zero validation errors.

Subsequent work has continued on top of this foundation:
- Phase 3.1 (host-visible vertex buffer) — 2026-05-11.
- Phase 3.2 (staging buffer + device-local vertex buffer, new `copy_buffer()` helper) — 2026-05-24.
- Phase 3.4a–b (descriptor set layout, UBOs, descriptor pool/sets, `vkCmdBindDescriptorSets` with identity matrices) — 2026-05-24.

Notes:
- The pipeline layout now wires in `descriptor_set_layout_`, so chapter 2.8b's "empty pipeline layout" description is slightly out of date.
- `init()` ordering (`src/render/renderer.cpp:257-281`) has gained several Phase 3 calls between the Phase 2 ones; the Phase 2 calls themselves remain in the same relative order.
