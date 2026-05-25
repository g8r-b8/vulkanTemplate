# Phase 3 — 3D primitives and camera

## ELI5

Imagine you've spent Phase 2 teaching a robot artist how to set up a blank canvas, mix paint, and make a single triangular brushstroke that someone else drew on the canvas with a pencil first. The triangle is hardcoded — same place, same colors, every time. That's a lot of work for one shape.

Phase 3 is where you teach the robot to actually be a sculptor. First you hand it a *list of dot positions* (a vertex buffer) so the shape can change without rewiring its brain. Then you put those dots in a *secure warehouse* (device-local memory) and use a *loading dock* (staging buffer) to get them in, because the warehouse is faster but the front door is locked. Then you teach it *shorthand* (an index buffer) — "draw triangles between dots 1-5-7 and 1-7-2" — so you don't have to re-list shared corners.

Once the robot can draw shapes, you give it a *shared whiteboard* (a uniform buffer) where you write down "here's where the camera is, here's how you should squish 3D into 2D this frame." You add a *Z-coordinate sticky note on every pixel* (the depth buffer) so things in front cover things behind. You swap the triangle for a cube. You give the camera a *movable window* you steer with mouse and WASD. Finally, you teach the robot to *glue printed wallpaper sheets onto the cube's faces* (texturing).

By the end of Phase 3, the robot can render any 3D scene you describe — and none of what it learned was specific to a driving game. That's why Phase 3's exit is the right place to fork off a reusable template.

By the end of Phase 2 we had a single, hardcoded, screen-space triangle whose vertices were baked into the vertex shader. Phase 3's job is to take that triangle and turn it into a textured, spinning 3D cube that you can walk around with a free-look camera.

That goal sounds modest, but to get there you have to introduce essentially every remaining "core graphics" concept Vulkan asks you to learn: buffers and memory, staging copies, indexed drawing, descriptor sets, uniform buffers, depth testing, image resources, samplers, and a coordinate-system convention. Most of the surface area of the API you will use for the rest of the project is unlocked in this single phase.

## What we're building

A textured spinning cube under a free-look camera, rendered with a working depth buffer, MVP matrices per frame, and a sensible texture-sampling pipeline. By the end of Substep 3.8 the renderer is — in the abstract — a real little 3D renderer. Not a particularly fast one, not one you'd ship a game on without polish, but one that does the right things in the right order.

## The substep dependency graph

Each substep builds on the one before it. The dependencies are not arbitrary; the order is the order in which each new concept becomes useful.

| # | Substep | What unlocks it |
|---|---|---|
| 3.1 | [Host-visible vertex buffer](3.1-host-visible-vertex-buffer.md) | Triangle's geometry leaves the shader and lives in CPU-visible memory. First contact with [`VkBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkBuffer.html) / [`VkDeviceMemory`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkDeviceMemory.html). |
| 3.2 | [Staging + device-local](3.2-staging-and-device-local.md) | Same triangle, now in VRAM. Introduces the staging-buffer pattern (host-visible -> copy -> device-local) we will reuse for every other GPU resource. |
| 3.3 | [Index buffer](3.3-index-buffer.md) | Vertex reuse. For a triangle it saves nothing; for a cube it saves two-thirds of the vertex data. |
| 3.4 | [Uniform buffers and descriptors](3.4-uniform-buffers-and-descriptors.md) | The largest substep. Descriptor set layouts, pools, sets, [`vkUpdateDescriptorSets`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkUpdateDescriptorSets.html), and per-frame uniform buffers carrying the MVP matrices. |
| 3.5 | [Depth buffer](3.5-depth-buffer.md) | Per-pixel z-test. Introduces [`VkImage`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkImage.html) (as opposed to `VkBuffer`), image views over depth, and a render-pass attachment update. |
| 3.6 | [Spinning cube](3.6-spinning-cube.md) | Geometry swap — the triangle's vertices and indices are replaced by a cube's. The model matrix is updated every frame. |
| 3.7 | [Free-look camera](3.7-free-look-camera.md) | Interactivity. SDL mouse capture, WASD via keyboard state, `glm::lookAt`. The view matrix becomes a function of input. |
| 3.8 | [Texture loading](3.8-texture-loading.md) | The cube gets painted. stb_image, image layout transitions, samplers, combined-image-sampler descriptors, a UV vertex attribute, and a shader update. |

You can think of it as three concept arcs strung together:

1. **3.1 -> 3.2 -> 3.3** — buffers and how to feed the GPU geometry efficiently.
2. **3.4 -> 3.5 -> 3.6** — what makes the rendering actually three-dimensional (matrices, depth, real geometry).
3. **3.7 -> 3.8** — what makes it feel like a game (control, surface detail).

The same picture, as a dependency graph:

```mermaid
flowchart TD
    P2[Phase 2 baseline: hardcoded triangle]
    S31[3.1 Host-visible vertex buffer]
    S32[3.2 Staging + device-local]
    S33[3.3 Index buffer]
    S34[3.4 Uniform buffers + descriptors]
    S35[3.5 Depth buffer]
    S36[3.6 Spinning cube]
    S37[3.7 Free-look camera]
    S38[3.8 Texture loading]
    TPL([Template extraction milestone])

    P2 --> S31
    S31 --> S32
    S32 --> S33
    S33 --> S36
    S32 --> S34
    S34 --> S36
    S35 --> S36
    S34 --> S35
    S36 --> S37
    S36 --> S38
    S34 --> S38
    S32 --> S38
    S37 --> TPL
    S38 --> TPL

    classDef milestone fill:#ffe9b3,stroke:#b8860b,color:#000;
    class TPL milestone;
```

The diagonal edges (3.2 -> 3.4, 3.2 -> 3.8) reflect that the staging-buffer pattern from 3.2 is reused for uniform-buffer uploads and texture uploads later. 3.4 and 3.5 are both prerequisites for 3.6 — you need both MVP matrices *and* depth testing before a cube looks right. 3.7 and 3.8 are independent of each other (camera vs surface detail), and either can land first; both must land before the template extracts.

## Why this phase is the heaviest

Phase 2 was about getting a single triangle to appear at all — almost every line of code there was Vulkan plumbing for one immediate visible payoff. Phase 3 is about turning that single triangle into something representative of what real 3D rendering does. The conceptual jump per substep is bigger; some substeps (particularly 3.4 and 3.8) are dense enough that they alone justify a chapter twice as long as a typical Phase 2 substep.

Concretely, Phase 3 introduces:

* The CPU-visible / GPU-visible memory split (`HOST_VISIBLE`, `HOST_COHERENT`, `DEVICE_LOCAL`).
* The staging-buffer pattern and the one-shot command-buffer pattern.
* The descriptor system (layouts, pools, sets, bindings).
* `VkImage` and [`VkImageView`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkImageView.html) as a separate concept from `VkBuffer`.
* Image layout transitions and pipeline barriers.
* Samplers as a distinct object from images.
* The Vulkan clip-space convention (Y-down NDC, Z in [0, 1]) and how it intersects with GLM's defaults.
* Per-frame-in-flight resources (UBOs, descriptor sets) as a pattern.

If Phase 2 was "the API has a lot of objects," Phase 3 is "and most of them are about resources, not pipelines."

## Where Phase 3 sits in the broader arc

Phase 3 is the end of generic Vulkan plumbing. Everything you do in 3.1 through 3.8 is reusable across any 3D project — it has nothing specific to Vulkan Template in it. That's why the project plan marks the end of this phase as the natural [template extraction point](../template-extraction-milestone.md): you fork the repo, swap the cube for a default scene, strip the game design notes from `CLAUDE.md`, and you have a generic Vulkan-C++-SDL2 starter to use for every future project.

Phase 4 and later start pulling in code that is meaningfully *game*-shaped: mesh loading from disk, car geometry, vehicle physics, gameplay. By keeping Phase 3 generic on purpose, you get a clean cut between "library code" and "game code" — a discipline most engines have to recover after the fact.

The `// TODO(template):` markers that show up in some of the Phase 3 chapters flag specific decisions that are fine for this game but should be revisited at extraction time (hand-rolled allocator vs VMA, hardcoded depth format, `vkQueueWaitIdle` in init helpers, etc.). They're harmless to leave in the game code and form a ready-made checklist when you extract.

## Implementation status (as of writing)

* **3.1 and 3.2 are implemented** — those chapters describe the actual code in `src/render/renderer.cpp`.
* **3.3 is implemented** — that chapter also describes real code (the index buffer is already in the renderer, alongside `kTriangleIndices`).
* **3.4 through 3.8 are forward-looking.** Those chapters describe the canonical Vulkan approach and the design choices you'll have to make, without pretending to be the official record of code that doesn't exist yet. When a chapter is forward-looking it says so explicitly at the top.

## Cross-references

* [Phase 2 overview](../phase-2-vulkan-bringup/index.md) — the foundation Phase 3 builds on.
* [Substep 2.8b — Shaders and pipeline](../phase-2-vulkan-bringup/2.8b-shaders-and-pipeline.md) — where the vertex input description in 3.1 plugs in.
* [Substep 2.8d — Command pool and command buffer](../phase-2-vulkan-bringup/2.8d-command-pool-and-buffer.md) — the pool 3.2's staging copy borrows.
* [Template extraction milestone](../template-extraction-milestone.md) — the natural cut after 3.8.

## Spec references

- [`VkBuffer`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkBuffer.html)
- [`VkDeviceMemory`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkDeviceMemory.html)
- [`VkImage`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkImage.html)
- [`VkImageView`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkImageView.html)
- [`vkUpdateDescriptorSets`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkUpdateDescriptorSets.html)

## What the official docs say

### On `VkBuffer` vs `VkImage` (the two resource shapes)

> [Buffers represent linear arrays of data which are used for various purposes by binding them to a graphics or compute pipeline via descriptor sets or certain commands, or by directly specifying them as parameters to certain commands.](https://registry.khronos.org/vulkan/specs/latest/man/html/VkBuffer.html)

> [Images represent multidimensional - up to 3 - arrays of data which can be used for various purposes (e.g. attachments, textures), by binding them to a graphics or compute pipeline via descriptor sets, or by directly specifying them as parameters to certain commands.](https://registry.khronos.org/vulkan/specs/latest/man/html/VkImage.html)

This is the bedrock split Phase 3 builds on. Buffers (3.1–3.4) are flat byte arrays — vertex data, indices, UBOs — addressed by offset. Images (3.5, 3.8) are 1D/2D/3D grids of texels with a `VkFormat` baked in and an *image layout* that the driver uses to pick the optimal physical memory arrangement for the current access pattern. Every Phase 3 substep is either creating one of these two things or wiring it into the pipeline/descriptor system.

### On host-visible vs device-local memory

> [Memory in Vulkan can be categorised by the way it is allocated by the host, accessed by the host, and accessed by the device. There are two physical memory pools accessible to Vulkan implementations — device-local memory, accessible only to the device, and host-local memory, which is accessible by both the host and device.](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#memory-device)

> [`VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT` bit specifies that memory allocated with this type is the most efficient for device access. ... `VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT` bit specifies that memory allocated with this type can be mapped for host access using `vkMapMemory`.](https://registry.khronos.org/vulkan/specs/latest/man/html/VkMemoryPropertyFlagBits.html)

The whole point of substep 3.1 (host-visible) vs 3.2 (device-local + staging) is right here. Discrete GPUs have separate physical memory pools; `DEVICE_LOCAL` lives in VRAM and the GPU reads it at full memory-controller bandwidth, but is typically not mappable from the CPU. `HOST_VISIBLE` is mappable but slower for the GPU. The staging pattern bridges them: write CPU-side to a `HOST_VISIBLE` scratch buffer, then `vkCmdCopyBuffer` to a `DEVICE_LOCAL` destination that lives forever.

### On `VkImageView` (the lens, not the image)

> [Image objects are not directly accessed by pipeline shaders for reading or writing image data. Instead, image views representing contiguous ranges of the image subresources and containing additional metadata are used for that purpose.](https://registry.khronos.org/vulkan/specs/latest/man/html/VkImageView.html)

Phase 3 introduces images for two purposes: the depth attachment (3.5) and texture sampling (3.8). In both cases you create the image, then create a *view* over it (with an aspect mask — DEPTH vs COLOR — and a mip/array-layer range) and hand the view to the framebuffer or descriptor set. The image itself is never used directly by a shader or attachment slot; views always intermediate.

## Current context

_As of 2026-05-24._

Phase 3 is mid-flight. The triangle currently renders through the full descriptor-set + UBO path with identity matrices — visually unchanged from end of Phase 2, but underneath it is now flowing through a device-local indexed vertex+index buffer and a per-frame-in-flight UBO bound via a descriptor set.

Substep status:

- 3.1 host-visible vertex buffer — done. (Original code replaced by 3.2's staging path; see that chapter for the current `create_vertex_buffer`.)
- 3.2 staging + device-local — done. `copy_buffer()` helper lives at `src/render/renderer.cpp:909-947`; both vertex and index buffers go through it.
- 3.3 index buffer — done. `kTriangleIndices`, `create_index_buffer()`, `vkCmdBindIndexBuffer` + `vkCmdDrawIndexed` all live.
- 3.4a descriptor set layout + pipeline layout wiring — done (2026-05-24).
- 3.4b UBOs + descriptor pool + sets + `vkCmdBindDescriptorSets` + shader UBO with identity matrices — done (2026-05-24).
- 3.4c per-frame `update_uniform_buffer()` with rotating MVP — planned (triangle will start spinning).
- 3.5 depth buffer — planned. Triggered by needing per-pixel z-test before the cube can render correctly.
- 3.6 spinning cube — planned. Swap triangle geometry for 8-vert / 36-index cube and rotate the model matrix per frame.
- 3.7 free-look camera — planned. SDL mouse capture + WASD; view matrix becomes a function of input.
- 3.8 texture loading — planned. stb_image, image layout transitions, sampler, combined-image-sampler descriptor.

Next up: 3.4c — get the triangle spinning to prove the UBO path is live, then move on to 3.5 (depth) and 3.6 (cube).
