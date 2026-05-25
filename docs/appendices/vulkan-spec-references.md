# Vulkan spec references

If you haven't already, read [Reading the Vulkan spec](../vulkan-docs-reading/index.md) for the meta-guide; this appendix is the cheat-sheet companion — a substep-to-chapter map for when you're mid-bug and need to know which chapter to open.

The Vulkan spec is the source of truth when this book disagrees with itself, or when you hit something neither this book nor the validation layers explain. It's terse, but it's also *exact* — once you know which chapter to open, the rest is fast.

## Where to look

* **Per-symbol man pages:** <https://registry.khronos.org/vulkan/specs/latest/man/html/>
  One HTML page per `Vk*` type and `vk*` function. Bookmark this. `vkCreateImageView` lands on `vkCreateImageView.html`, with the struct signature, parameter constraints (the "Valid Usage" section, which is what the validation layers check), and a "See Also" panel.
* **Full spec:** <https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html>
  Single huge HTML document, but searchable. Use this for *concepts* — pipeline state, synchronization, memory model — that span many functions.
* **Hardware capability database:** <https://vulkan.gpuinfo.org/>
  Crowdsourced reports of `VkPhysicalDeviceProperties`, supported features, supported extensions, and supported formats, indexed by GPU and driver version. Use this to answer "is this format / present mode / feature actually available on the hardware I'm targeting?" before you make it a hard requirement.

## Complementary code-walkthrough

* **Vulkan Tutorial:** <https://vulkan-tutorial.com/>
  The canonical online walkthrough — works the reader from instance creation through a textured spinning model. This project's Phase 2 closely follows its structure. The one translation: Vulkan Tutorial uses GLFW for window + surface; the project uses **SDL2** instead. That swap is mostly local — `glfwGetRequiredInstanceExtensions` → `SDL_Vulkan_GetInstanceExtensions`, `glfwCreateWindowSurface` → `SDL_Vulkan_CreateSurface`, `glfwGetFramebufferSize` → `SDL_Vulkan_GetDrawableSize`, and the window/event loop is SDL2 idiomatic. Everything else (Vulkan calls, struct fields, sequencing) carries over verbatim.

## Substep-to-chapter map

When you are mid-substep and something is not behaving, this flowchart points you at the chapter to open. (Many substeps cross-reference more than one chapter — the diagram shows the *primary* one; the bullet list below this section spells out the rest.)

```mermaid
flowchart LR
  S21[2.1 instance + validation]
  S22[2.2 debug messenger]
  S23[2.3 SDL surface]
  S24[2.4 physical device + queue families]
  S25[2.5 logical device + queues]
  S26[2.6 swapchain]
  S27[2.7 image views]
  S28a[2.8a render pass]
  S28b[2.8b shaders + pipeline]
  S28c[2.8c framebuffers]
  S28d[2.8d command pool + buffer]
  S28e[2.8e sync]
  S29[2.9 draw_frame]
  S210[2.10 swapchain recreation]
  S31[3.1 vertex buffer]
  S32[3.2 staging buffer]
  S33[3.3 index buffer]
  S34[3.4 descriptor sets / UBO]
  S35[3.5 depth buffer]
  S38[3.8 textures]

  C4[Ch.4 Devices and Queues]
  C5[Ch.5 Command Buffers]
  C6[Ch.6 Synchronization]
  C7[Ch.7 Render Pass]
  C8[Ch.8 Shaders]
  C9[Ch.9 Pipelines]
  C10[Ch.10 Memory Allocation]
  C11[Ch.11 Resource Creation]
  C12[Ch.12 Samplers]
  C13[Ch.13 Descriptors]
  C16[Ch.16 Image Views]
  C17[Ch.17 Image Layouts]
  C20[Ch.20 Copy Commands]
  C21[Ch.21 Drawing Commands]
  C26[Ch.26 Fragment Operations]
  C33[Ch.33 WSI]
  C34[Ch.34 Swapchain]
  CApx[Appendices: Extensions]

  S21 --> CApx
  S22 --> CApx
  S23 --> C33
  S24 --> C4
  S25 --> C4
  S26 --> C34
  S26 --> C33
  S27 --> C16
  S28a --> C7
  S28a --> C17
  S28a --> C6
  S28b --> C9
  S28b --> C8
  S28c --> C7
  S28d --> C5
  S28e --> C6
  S29 --> C34
  S29 --> C6
  S210 --> C34
  S31 --> C11
  S31 --> C10
  S32 --> C20
  S32 --> C5
  S33 --> C21
  S34 --> C13
  S35 --> C26
  S35 --> C17
  S38 --> C12
  S38 --> C20
```

## Spec chapters worth knowing by name

Reference the *full spec* (vkspec.html) chapter numbers; the man pages link back into the same chapters.

* **Chapter 4 — Devices and Queues.** Consult when working on substep 2.4 (physical-device selection, queue-family enumeration) or 2.5 (logical-device creation, queue retrieval, queue priorities).
* **Chapter 5 — Command Buffers.** Consult when working on substep 2.8d (command pools, primary vs secondary, recording lifecycle, reset behavior) or the substep 3.2 transient one-time-submit copy pattern.
* **Chapter 6 — Synchronization and Cache Control.** The hardest chapter, and the one you'll reread the most. Consult for substep 2.8e (semaphores, fences, the per-image vs per-frame-in-flight question), the render-pass subpass dependency in 2.8a, and anywhere you start adding pipeline barriers (Phase 3.5 depth, Phase 3.8 textures).
* **Chapter 7 — Render Pass.** Consult for substep 2.8a (attachment descriptions, subpasses, dependencies, load/store ops) and 2.8c (framebuffers, attachment binding).
* **Chapter 8 — Shaders.** Consult when GLSL/SPIR-V questions come up — interface matching, built-in variables, the SPIR-V environment Vulkan accepts. Relevant from substep 2.8b onward.
* **Chapter 9 — Pipelines.** The big one for substep 2.8b: vertex input state, input assembly, rasterization, multisample, color blend, dynamic state, pipeline layout, pipeline cache. Reread when adding depth state in Phase 3.5.
* **Chapter 10 — Memory Allocation.** Consult for `vkAllocateMemory`, memory type selection, `maxMemoryAllocationCount`, and the reasoning behind the planned VMA `// TODO(template):` swap.
* **Chapter 11 — Resource Creation.** Consult for `VkBuffer` / `VkImage` creation, memory binding (`vkBindBufferMemory`, `vkBindImageMemory`), and the `VK_SHARING_MODE_*` rules. Relevant from substep 3.1 onward.
* **Chapter 12 — Samplers.** Consult when textures arrive in Phase 3.8.
* **Chapter 13 — Resource Descriptors.** Consult when descriptor set layouts, descriptor pools, and descriptor sets land in Phase 3.4. Includes push constant rules.
* **Chapter 16 — Image Views.** Consult for substep 2.7 (component swizzle, subresource range, view types).
* **Chapter 17 — Image Layouts.** Consult when an `IMAGE_LAYOUT_*` value matters — render-pass `initialLayout` / `finalLayout`, attachment references, manual barrier transitions.
* **Chapter 20 — Copy Commands.** Consult for `vkCmdCopyBuffer` (substep 3.2 staging pattern), `vkCmdCopyBufferToImage` (Phase 3.8 textures), and the planned dedicated-transfer-queue extraction.
* **Chapter 21 — Drawing Commands.** `vkCmdDraw`, `vkCmdDrawIndexed`, indirect variants. Consult when wiring up the index buffer in substep 3.3 and instancing later on.
* **Chapter 26 — Fragment Operations.** Consult when adding depth/stencil testing in Phase 3.5 or color blending in earnest later.
* **Chapter 33 — Window System Integration (WSI).** Consult for `VkSurfaceKHR`, the `VK_KHR_surface` extension, present modes, and surface capabilities. Relevant from substep 2.3 and again every time the swapchain misbehaves.
* **Chapter 34 — Swapchain.** Consult for `vkCreateSwapchainKHR`, `vkAcquireNextImageKHR`, `vkQueuePresentKHR`, `VK_ERROR_OUT_OF_DATE_KHR` / `VK_SUBOPTIMAL_KHR` handling, and the swapchain-recreation flow (substep 2.10).
* **Appendices — Extensions.** When you need to look up `VK_EXT_debug_utils` (substep 2.2) or any other `VK_KHR_*` / `VK_EXT_*` you're enabling.

Chapter numbers shift slightly between spec revisions; titles are stable.

## How to read a "Valid Usage" section

The VUID-driven debug loop (validation message → VUID → spec bullet → fix) is covered in depth in [VUIDs and validation](../vulkan-docs-reading/vuids-and-validation.md). Short version: every "Valid Usage" bullet on a man page has an identifier like `VUID-vkCmdDraw-None-04007`; paste it into Google (or directly into the symbol's man page URL with `#`-anchor) and you'll land on the exact rule. Faster than asking the internet.

## Current context

_As of 2026-05-24._

Coverage:
- Spec chapter pointers focus on substeps actually implemented: Phase 2 (instance, devices, queues, WSI/surface, swapchain, render pass, pipeline, command buffers, sync) and early Phase 3 (vertex/staging buffers, descriptor set layout + sets, UBOs).
- The descriptor-binding (Ch. 14), image/sampler (Ch. 12), and depth/stencil (Ch. 26) sections will become more load-bearing as substeps 3.4c (rotating MVP), 3.5 (depth buffer), and 3.8 (texture loading) land.

Notes:
- VUID-driven debugging loop (validation message → VUID → spec bullet → fix) is the canonical workflow; revisit it whenever a new spec chapter enters scope.
