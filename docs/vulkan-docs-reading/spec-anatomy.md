# Spec anatomy

The full Vulkan specification lives at <https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html>. It is a single HTML file. When rendered in a browser it is roughly five megabytes of text, mermaid-free, with embedded SVG diagrams. On a fast machine it loads in a couple of seconds; on a slow one or over a tethered connection, you'll want to wait for the whole page to finish before you start scrolling, because in-page anchors won't resolve until the DOM is built.

That single page is the *entire* core Vulkan API — every function, every struct, every enum, every behavioral rule, every Valid Usage statement, every synchronization scope definition. The man pages (next chapter) are just slices of this file, regenerated per symbol. If a man page disagrees with `vkspec.html`, the spec wins. They are generated from the same source XML so the disagreement should never happen, but in principle the spec is canonical.

## ELI5

Imagine a phone book for an entire city, except the city is the Vulkan API and every "person" is a function or struct or behavioral rule. The phone book has chapters by neighborhood ("Initialization", "Synchronization", "Memory Allocation"), and within each neighborhood the entries are listed alphabetically. There is no way you're going to read the whole phone book. But once you know that "Synchronization" lives in Chapter 7 and "Pipelines" lives in Chapter 10, finding the right entry is two clicks of Ctrl-F away.

The spec is the phone book. This chapter is the map of which neighborhoods live where, so when you need to look up the rules for `VkPipelineBarrier2`, you don't waste five minutes scrolling.

## How to actually use the spec

Three workflows, in order of frequency:

1. **Ctrl-F for a symbol name.** You know you want `VkBufferCreateInfo`. Hit Ctrl-F, type `VkBufferCreateInfo`, jump to the first match. This is the most common use. The spec has anchors for every defined name, so Ctrl-F lands you on the definition, not a passing mention. (Worth knowing: the *first* match is usually the formal definition; subsequent matches are cross-references from other sections.)
2. **Inbound link from a man page.** You're on the man page for `vkCmdPipelineBarrier`, you see "see Chapter 7 for execution dependency scope semantics", you click the link, it deep-links into the relevant subsection of `vkspec.html`. This is the second most common — the spec is a *destination* for links from the man pages, more than a starting point.
3. **Browse a chapter when learning a concept.** You're trying to understand subpass dependencies for the first time. You open Chapter 8 (Render Pass) and read the relevant subsections top-to-bottom. This is rare but the only effective way to learn a *concept* — symbols you can look up one at a time, but concepts span dozens of symbols and need the prose connective tissue.

You will essentially never read the spec front-to-back. The front matter (Fundamentals chapter) is the closest thing to required reading, and even there, most people skim it once and never return.

## Top-level chapter map

These are the chapter numbers and titles as they exist in Vulkan 1.3 / 1.4. Numbering shifts very slightly between versions (a new chapter inserted moves everything after it down by one); titles are stable. When in doubt, use the in-spec table of contents at the top of `vkspec.html`.

| Ch. | Title | What lives here |
|---|---|---|
| 1 | **Introduction** | Who Khronos is, what Vulkan is for, how the spec is organized. Skim once. |
| 2 | **Fundamentals** | The bedrock: handles, return codes, threading rules, host/device memory model, command-recording state, valid-usage conventions. The closest thing to required reading. |
| 3 | **Initialization** | `vkCreateInstance`, `VkApplicationInfo`, the loader's role at instance creation, layer enumeration. Substep 2.1 territory. |
| 4 | **Devices and Queues** | Physical device enumeration, properties, features, queue families, logical device creation, queue retrieval. Substeps 2.4 and 2.5. |
| 5 | **Command Buffers** | Command pools, allocation, recording state machine, primary vs secondary, reset, transient pools, one-time-submit. Substep 2.8d, and again in 3.2 for staging copies. |
| 6 | **Synchronization and Cache Control** | The hardest chapter. Semaphores, fences, events, pipeline barriers, execution and memory dependencies, the cache hierarchy, queue ownership transfers. Reread for substep 2.8e and every barrier you ever add. |
| 7 | **Render Pass** | Attachment descriptions, subpasses, subpass dependencies, load/store ops, framebuffer-attachment compatibility. Substeps 2.8a and 2.8c. |
| 8 | **Shaders** | The SPIR-V environment Vulkan accepts, interface matching, built-ins, descriptor decoration rules. Substep 2.8b. |
| 9 | **Pipelines** | Graphics, compute, ray-tracing pipelines. Vertex input, input assembly, tessellation, rasterization, multisample, depth/stencil, color blend, dynamic state, pipeline layout, pipeline cache. Substep 2.8b and again for 3.5 (depth). |
| 10 | **Memory Allocation** | `vkAllocateMemory`, memory types and heaps, `maxMemoryAllocationCount`, host visibility, coherency. Substep 3.1. |
| 11 | **Resource Creation** | `VkBuffer`, `VkImage`, `vkBindBufferMemory`, `vkBindImageMemory`, sharing modes. Substep 3.1 and 3.8. |
| 12 | **Samplers** | `VkSampler`, filtering, addressing modes, mipmap modes, anisotropy. Substep 3.8. |
| 13 | **Resource Descriptors** | Descriptor set layouts, descriptor pools, descriptor sets, push constants. Substep 3.4. |
| 14 | **Shader Interfaces** | Vertex input attribute matching, fragment output, descriptor binding interface. Cross-reference for 2.8b and 3.4. |
| 15 | **Vertex Input Description** | `VkVertexInputBindingDescription`, attribute descriptions, formats. Substep 3.1. |
| 16 | **Tessellation** | Out of scope for this project. |
| 17 | **Geometry Shading** | Out of scope. |
| 18 | **Fixed-Function Vertex Post-Processing** | Clip/cull distances, primitive clipping. Rarely consulted. |
| 19 | **Rasterization** | Triangle/line/point rasterization rules, sample positions, conservative raster. Skim once for context. |
| 20 | **Fragment Operations** | Scissor, depth/stencil test, blending, logic op. Substep 3.5 (depth). |
| 21 | **The Framebuffer** | `VkFramebuffer` semantics, attachment-output mapping. Substep 2.8c. |
| 22 | **Dispatching Commands** | Compute dispatch. Out of scope for now. |
| 23 | **Sparse Resources** | Out of scope. |
| 24 | **Window System Integration (WSI)** | `VkSurfaceKHR`, surface capabilities, present modes. Substep 2.3 (and re-read whenever the swapchain misbehaves). |
| 25 | **Swapchain** | `vkCreateSwapchainKHR`, `vkAcquireNextImageKHR`, `vkQueuePresentKHR`, out-of-date/suboptimal handling, swapchain recreation. Substep 2.6 and 2.10. |
| 26 | **Drawing Commands** | `vkCmdDraw`, `vkCmdDrawIndexed`, indirect variants, mesh shading. Substep 3.3. |
| 27 | **Copy Commands** | `vkCmdCopyBuffer`, `vkCmdCopyBufferToImage`, blits. Substep 3.2 (staging) and 3.8 (texture upload). |
| 28+ | Various | Inline uniform blocks, video decode/encode, ray tracing, mesh shading — all out of scope here. |
| Appendices | **Extensions, Glossary, Valid Usage IDs index** | The appendix listing every `VK_KHR_*` / `VK_EXT_*`, the glossary of terms, and a master index of every VUID. |

(Chapter numbers above are accurate for the 1.4 spec at time of writing. Don't memorize the numbers; memorize the titles. Titles are stable across versions; numbers can shift.)

## The "Versions" combo

At the top of `vkspec.html` there is a small combo box labeled something like "Vulkan 1.4" with a dropdown. The choices are 1.0, 1.1, 1.2, 1.3, 1.4. **Picking a version controls which features are documented as core vs as extensions.**

* Vulkan 1.3 includes `VK_KHR_dynamic_rendering` as core; in the 1.2 view of the spec, it's documented as an extension.
* Vulkan 1.2 includes `VK_KHR_buffer_device_address` as core; in 1.0/1.1, it's an extension.

For this project, we target **Vulkan 1.3** (declared via `VK_API_VERSION_1_3` in `VkApplicationInfo`). When in doubt, set the dropdown to 1.3. If your driver only supports 1.2, switch to the 1.2 view so you don't accidentally use features that don't exist on your hardware.

There is also a slightly different spec variant called **"1.x-extensions"** — that view shows core + *every published extension*, even ones your driver may not support. This is useful when you're evaluating whether an extension exists at all, less useful when you want to know what's portable.

A pragmatic default: bookmark `https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html` and let the version dropdown decide per-visit.

## Table of contents and search

At the very top of `vkspec.html`, after the title page, there is a clickable table of contents nested several levels deep. Use it. The browser's "find" works on the rendered text, but the TOC is faster for *jumping by chapter title*.

The spec also has a built-in search box at the top right — third-party-rendered (via DocBook or the Khronos toolchain). It's serviceable but slower than Ctrl-F for symbols you already know by name. Use the search for *concepts* ("queue ownership", "implicit synchronization"), not for symbols (use Ctrl-F).

## Anatomy of a chapter

Each chapter (above the substructure level) typically has:

1. **Overview prose.** Short, defines the chapter's scope and the concepts it covers.
2. **Definitions.** Formal definitions of any new terms introduced in the chapter. These look like glossary entries inline.
3. **Per-symbol sections.** For each function, struct, or enum defined in the chapter:
   * The C declaration in a `<pre>` block.
   * A description of each parameter or member.
   * Behavioral semantics paragraph(s).
   * A "Valid Usage" block listing the VUIDs (see the [VUIDs chapter](vuids-and-validation.md)).
   * A "Valid Usage (Implicit)" block listing implicit VUIDs.
   * (For functions) "Host Synchronization" and "Return Codes" sections.
   * A "See Also" cross-reference list.

If this looks familiar, it's because the man pages (next chapter) are sliced out of these same per-symbol sections. The structure is identical; the spec just glues many of them into one chapter with surrounding prose.

## A worked example: looking up "subpass dependency"

You're writing a render pass in Substep 2.8a and you need to understand the `srcSubpass = VK_SUBPASS_EXTERNAL` convention. Workflow:

1. Open `vkspec.html`.
2. Ctrl-F `VK_SUBPASS_EXTERNAL`.
3. First match lands inside Chapter 7's "Subpass Dependencies" subsection.
4. Read the surrounding prose (about half a page) — it explains that `VK_SUBPASS_EXTERNAL` refers to operations *outside* the render pass instance (before-`vkCmdBeginRenderPass` or after-`vkCmdEndRenderPass`), and that `srcSubpass = VK_SUBPASS_EXTERNAL` plus a destination subpass index sets up a barrier between "stuff that happened before the render pass" and "the start of the named subpass".
5. Skim "Valid Usage" at the end of the subsection — confirms `srcSubpass` must be less than `dstSubpass` *or* one of them must be `VK_SUBPASS_EXTERNAL`.
6. Close the tab. Total elapsed time: maybe 90 seconds.

That's the workflow. The spec is impenetrable in linear order; it's surgical when you know what you're hunting.

## Don't read the spec end-to-end

Several smart people have tried. The result is always "I learned a lot of things I'll never use and have no memory of the things I'll actually need." The spec is reference material, not pedagogy. Use the [Vulkan primer](../vulkan-primer/index.md) and the [vulkan-tutorial.com](https://vulkan-tutorial.com/) walkthrough to *learn* Vulkan; use the spec to *check facts* about Vulkan.

The one exception worth recommending: read **Chapter 2 (Fundamentals)** once, slowly, with a coffee. It defines the conventions that the rest of the spec assumes you know — what "host externally synchronized" means as a parameter qualifier, the threading model, the cache and memory model overview, the return-code convention. The first three or four times you hit those terms downstream, you'll need to know them, and Chapter 2 is where they're defined. Total time investment: 30–45 minutes. Pays for itself within a week.

## Cross-references

* [Man pages](man-pages.md) — the per-symbol slices of the spec.
* [VUIDs and validation](vuids-and-validation.md) — what those `VUID-...` strings in the "Valid Usage" sections mean.
* [Vulkan spec references appendix](../appendices/vulkan-spec-references.md) — substep-to-chapter cheat sheet.

## Current context

_Status: stable reference. Last reviewed 2026-05-25._

The chapter numbering used above tracks the Vulkan 1.4 spec; the 1.3 spec is one or two chapters off in the back half (sparse-resources placement varies). Titles are stable. If Vulkan 1.5 ships with a major restructure (unlikely — Khronos prizes spec stability), this chapter may need an update.
