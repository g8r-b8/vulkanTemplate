# Man pages

The per-symbol pages at <https://registry.khronos.org/vulkan/specs/latest/man/html/> are where you'll spend more time than anywhere else in the Vulkan documentation ecosystem. Every `Vk*` struct, every `vk*` function, every `VK_*` enum constant, every `VkFlagBits` value has its own HTML page, generated from the same source as the full spec but sliced finely so you don't have to scroll through `vkspec.html` to find one struct's definition.

The URL convention is mechanical:

```
https://registry.khronos.org/vulkan/specs/latest/man/html/{SymbolName}.html
```

Examples:

* <https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateInstance.html>
* <https://registry.khronos.org/vulkan/specs/latest/man/html/VkBufferCreateInfo.html>
* <https://registry.khronos.org/vulkan/specs/latest/man/html/VK_FORMAT_R8G8B8A8_SRGB.html>
* <https://registry.khronos.org/vulkan/specs/latest/man/html/vkCmdCopyBuffer.html>

If you can type the symbol name, you can construct the URL. That alone is reason enough to bookmark `https://registry.khronos.org/vulkan/specs/latest/man/html/` as a *base* — the rest is concatenation.

## ELI5

Imagine you're reading a recipe book that has a single 1,200-page volume covering every dish in every cuisine. You'd never look anything up in it directly. So someone took the book and produced a little card for each ingredient: one card per flour type, one card per spice, one card per cooking technique, each card listing exactly what the big book says about that thing, with cross-references to related cards.

The big book is `vkspec.html`. The cards are the man pages. When you're cooking — recording a command buffer, building a pipeline — you don't reach for the big book. You reach for the card. The card tells you everything you need: what the ingredient is, how much to use, what it pairs with, what mistakes to avoid. And the cards are filed in alphabetical order, so finding the one you want is instant.

Once you fluently read these cards, ninety percent of your Vulkan documentation needs are met without ever opening the full spec.

## How to land on a man page

Three ways:

1. **Type the URL.** Fastest if you know the symbol name. `.../man/html/vkCmdDraw.html` exists; type it.
2. **Search engine.** Google `VkBufferCreateInfo` and the first or second result is the Khronos man page. The Khronos URL is reliably ranked first or second.
3. **From a "See Also" link on another man page.** Every man page ends with a list of related symbols, each a clickable link. This is how you discover the surrounding API surface — you land on `vkCreateImageView`, look at "See Also", click `VkImageViewCreateInfo`, see its members, click `VkImageSubresourceRange`, and so on until you've mapped the relevant call graph.

You almost never need to navigate the index page at `.../man/html/` itself; landing directly via URL or search is faster.

## The canonical page structure

Every man page has the same sections, in the same order. Learning this structure once means you can read any future man page in twenty seconds. The sections:

1. **Name** — one-line description.
2. **C Specification** — the actual function signature or struct declaration.
3. **Parameters** (functions) or **Members** (structs) — what each thing means.
4. **Description** — behavioral semantics, the meat.
5. **Valid Usage** — explicit VUIDs.
6. **Valid Usage (Implicit)** — auto-checked VUIDs.
7. **Host Synchronization** (functions only) — which objects must be externally synchronized by the caller.
8. **Return Codes** (functions only) — possible `VkResult` values.
9. **See Also** — cross-references.
10. **Document Notes** — provenance, version, link back to the spec.

Walking through each section in detail.

### 1. Name

A one-line summary. Tells you what the symbol *is for*, not how to use it. Example, from `vkCmdCopyBuffer`:

> vkCmdCopyBuffer - Copy data between buffer regions

This is the same string the spec uses as a chapter heading; it's also the `<title>` of the HTML page. Useful for skimming a list of search results.

### 2. C Specification

A `<pre>` block with the literal C declaration as it appears in `vulkan.h`. For a function:

```c
void vkCmdCopyBuffer(
    VkCommandBuffer                             commandBuffer,
    VkBuffer                                    srcBuffer,
    VkBuffer                                    dstBuffer,
    uint32_t                                    regionCount,
    const VkBufferCopy*                         pRegions);
```

For a struct:

```c
typedef struct VkBufferCreateInfo {
    VkStructureType        sType;
    const void*            pNext;
    VkBufferCreateFlags    flags;
    VkDeviceSize           size;
    VkBufferUsageFlags     usage;
    VkSharingMode          sharingMode;
    uint32_t               queueFamilyIndexCount;
    const uint32_t*        pQueueFamilyIndices;
} VkBufferCreateInfo;
```

This is the source of truth for the signature. If your C++ code disagrees with this, your code is wrong. Common gotcha: parameter *order* matters and is easy to get backwards (especially for `vkCmdCopyBuffer` — `srcBuffer` is the second parameter, `dstBuffer` the third; reversing them silently copies garbage).

For extension functions, the signature comes with a note about which extension or core version provides it:

```
Provided by VK_EXT_debug_utils
```

That note tells you what to enable to make the function callable.

### 3. Parameters / Members

A bulleted list, one entry per parameter (for functions) or member (for structs). Each entry says what the parameter *means*. Concrete example from `VkBufferCreateInfo`:

> * `sType` is a [VkStructureType](VkStructureType.html) value identifying this structure.
> * `pNext` is `NULL` or a pointer to a structure extending this structure.
> * `flags` is a bitmask of [VkBufferCreateFlagBits](VkBufferCreateFlagBits.html) specifying additional parameters of the buffer.
> * `size` is the size in bytes of the buffer to be created.
> * `usage` is a bitmask of [VkBufferUsageFlagBits](VkBufferUsageFlagBits.html) specifying allowed usages of the buffer.
> * `sharingMode` is a [VkSharingMode](VkSharingMode.html) value specifying the sharing mode of the buffer when it will be accessed by multiple queue families.
> * `queueFamilyIndexCount` is the number of entries in the `pQueueFamilyIndices` array.
> * `pQueueFamilyIndices` is a pointer to an array of queue families that will access this buffer. It is ignored if `sharingMode` is not `VK_SHARING_MODE_CONCURRENT`.

Each linked type name (`VkStructureType`, `VkBufferCreateFlagBits`, etc.) is a clickable link to that symbol's own man page. This is how you discover the type of a field — click through.

The descriptions are deliberately terse. They tell you the **semantic role** of the parameter, not the *behavior* — behavior lives in the next section.

### 4. Description

The behavioral meat. Free-form prose that explains *how* the call behaves: ordering guarantees, side effects, what's required to be true before vs after, what the values do at runtime.

For `vkCmdCopyBuffer`, this section explains that the copy is recorded into the command buffer (not executed immediately), that each region is independent, that overlapping source/destination regions inside one call yield undefined results, that the implicit synchronization across regions is unspecified, etc.

For `VkBufferCreateInfo`, the description section explains that the buffer's size cannot exceed `maxBufferSize`, that the `usage` flags determine which descriptor types can reference the buffer, that `sharingMode = CONCURRENT` carries a performance cost vs `EXCLUSIVE`, and so on.

This is the section you'll spend the most time *reading* (as opposed to *scanning*). It is where the answer to "why is this behaving the way it is?" usually lives. Read it slowly the first time you encounter a new symbol; skim it on repeat visits.

### 5. Valid Usage

A bulleted list of *preconditions* that must hold for the call to be defined behavior. Each bullet has a VUID identifier in brackets at the start. Example, from `vkCmdCopyBuffer`:

> * [VUID-vkCmdCopyBuffer-srcOffset-00113] The `srcOffset` member of each element of `pRegions` must be less than the size of `srcBuffer`
> * [VUID-vkCmdCopyBuffer-dstOffset-00114] The `dstOffset` member of each element of `pRegions` must be less than the size of `dstBuffer`
> * [VUID-vkCmdCopyBuffer-size-00115] The `size` member of each element of `pRegions` must be less than or equal to the size of `srcBuffer` minus `srcOffset`
> * [VUID-vkCmdCopyBuffer-size-00116] The `size` member of each element of `pRegions` must be less than or equal to the size of `dstBuffer` minus `dstOffset`
> * [VUID-vkCmdCopyBuffer-pRegions-00117] The union of the source regions, and the union of the destination regions, must not overlap in memory
> * [VUID-vkCmdCopyBuffer-srcBuffer-00118] `srcBuffer` must have been created with `VK_BUFFER_USAGE_TRANSFER_SRC_BIT` usage flag
> * [VUID-vkCmdCopyBuffer-dstBuffer-00119] `dstBuffer` must have been created with `VK_BUFFER_USAGE_TRANSFER_DST_BIT` usage flag
> * [VUID-vkCmdCopyBuffer-srcBuffer-00120] If `srcBuffer` is non-sparse then it must be bound completely and contiguously to a single `VkDeviceMemory` object
> * [VUID-vkCmdCopyBuffer-dstBuffer-00121] If `dstBuffer` is non-sparse then it must be bound completely and contiguously to a single `VkDeviceMemory` object

When the validation layer fires `VUID-vkCmdCopyBuffer-srcBuffer-00118`, you scan this list, find the bullet, and the rule is right there. No spec hunting required. The man page is the lookup table.

(More on VUIDs themselves in the [next chapter](vuids-and-validation.md). For now: each bullet is one rule the validation layer enforces.)

### 6. Valid Usage (Implicit)

Auto-generated boilerplate VUIDs. These are the "of course" rules: handles must not be `VK_NULL_HANDLE`, `sType` must be the right value, pointer parameters must not be null when they're not allowed to be, enum values must be valid members of the enum.

Example, from `vkCmdCopyBuffer`:

> * [VUID-vkCmdCopyBuffer-commandBuffer-parameter] `commandBuffer` must be a valid `VkCommandBuffer` handle
> * [VUID-vkCmdCopyBuffer-srcBuffer-parameter] `srcBuffer` must be a valid `VkBuffer` handle
> * [VUID-vkCmdCopyBuffer-dstBuffer-parameter] `dstBuffer` must be a valid `VkBuffer` handle
> * [VUID-vkCmdCopyBuffer-pRegions-parameter] `pRegions` must be a valid pointer to an array of `regionCount` valid `VkBufferCopy` structures
> * [VUID-vkCmdCopyBuffer-commandBuffer-recording] `commandBuffer` must be in the recording state
> * [VUID-vkCmdCopyBuffer-commandBuffer-cmdpool] The `VkCommandPool` that `commandBuffer` was allocated from must support transfer, graphics, or compute operations
> * [VUID-vkCmdCopyBuffer-renderpass] This command must only be called outside of a render pass instance
> * [VUID-vkCmdCopyBuffer-regionCount-arraylength] `regionCount` must be greater than `0`

These bullets are mostly machine-generated from the parameter declarations and a few annotations. You'll trigger them when you pass `VK_NULL_HANDLE` somewhere, forget to call `vkBeginCommandBuffer`, or call a non-render-pass command inside a `vkCmdBeginRenderPass`. The VUID name always ends in something descriptive: `-parameter`, `-recording`, `-renderpass`, `-arraylength`, `-sType-sType`.

The implicit section is shorter than it looks because the rules are formulaic. Once you've seen `-parameter` on a few different symbols, you know what it means everywhere.

### 7. Host Synchronization

Functions only. Lists the parameters whose underlying object must be **externally synchronized** by the caller — that is, no other thread may be calling Vulkan with the same object at the same time. The Vulkan API is mostly thread-safe at the call level, but specific objects (notably `VkCommandBuffer` during recording, `VkCommandPool`, and a few others) have a "one thread at a time" rule that the caller must enforce.

Example, from `vkCmdCopyBuffer`:

> Host access to `commandBuffer` must be externally synchronized
> Host access to the `VkCommandPool` that `commandBuffer` was allocated from must be externally synchronized

Translation: if thread A is calling `vkCmd*` on a command buffer, thread B may not touch that command buffer or its pool concurrently. You enforce this with a mutex, or by simply only ever recording each command buffer on one thread.

This section is the answer to "can I multithread my command-buffer recording?" — yes, but you need one pool per recording thread (or careful mutex discipline). The spec is precise here for a reason: violating it produces nondeterministic corruption that validation does *not* catch by default (synchronization validation is opt-in).

### 8. Return Codes

Functions that return `VkResult` (most of them) list the possible result values. Two sub-lists: "On success" and "On failure". Example, from `vkCreateBuffer`:

> **On success, this command returns**
> * `VK_SUCCESS`
>
> **On failure, this command returns**
> * `VK_ERROR_OUT_OF_HOST_MEMORY`
> * `VK_ERROR_OUT_OF_DEVICE_MEMORY`
> * `VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS_KHR`

This is the closed set. If you got back a different value, either it's a driver bug or you're on a function that returns a wider set under some extension.

Two values worth knowing project-wide:

* `VK_SUCCESS = 0` — always zero, so `if (vkXxx(...) != VK_SUCCESS)` is the standard error check.
* `VK_ERROR_OUT_OF_HOST_MEMORY` / `VK_ERROR_OUT_OF_DEVICE_MEMORY` — you can in principle hit these on any allocating call. Most projects assume they don't happen and throw on any non-success; we do the same.

Swapchain functions add a third class:

* `VK_SUBOPTIMAL_KHR` — call succeeded but the swapchain is no longer optimal for the surface (usually means a resize is pending). Handle by recreating.
* `VK_ERROR_OUT_OF_DATE_KHR` — swapchain is no longer compatible with the surface. Handle by recreating.

(Both covered in detail in substep 2.10.)

### 9. See Also

A flat list of cross-referenced symbol names, each a clickable link. For `vkCmdCopyBuffer`:

> [VkBuffer](VkBuffer.html), [VkBufferCopy](VkBufferCopy.html), [VkCommandBuffer](VkCommandBuffer.html)

For a struct like `VkBufferCreateInfo`, the list is much longer: every flag bit enum, every related struct, the create/destroy function pair, etc.

This is how you map an unfamiliar corner of the API. Land on one page, follow See Also links until the local graph is clear. Five to ten clicks usually covers everything around a single feature.

### 10. Document Notes

At the very bottom: provenance. Spec version generated against, link back to the chapter in `vkspec.html` that this page was sliced from, copyright notice. Skim once, never read again.

## A worked example: reading `VkBufferCreateInfo`

URL: <https://registry.khronos.org/vulkan/specs/latest/man/html/VkBufferCreateInfo.html>

Walk-through, with what you'd notice on each section:

1. **Name.** "VkBufferCreateInfo - Structure specifying the parameters of a newly created buffer object." Confirms what it's for.
2. **C Specification.** The struct: `sType`, `pNext`, `flags`, `size`, `usage`, `sharingMode`, `queueFamilyIndexCount`, `pQueueFamilyIndices`. Eight members. You'll set most of these explicitly.
3. **Members.** Bullets defining each. `size` is bytes. `usage` is the bitmask that determines what you can do with the buffer (`TRANSFER_SRC_BIT` for staging-source, `VERTEX_BUFFER_BIT` for vertex, `INDEX_BUFFER_BIT` for index, `UNIFORM_BUFFER_BIT` for UBO).
4. **Description.** Two important paragraphs here:
   * Buffer size must not exceed `maxBufferSize` (a device-level limit; check with `vkGetPhysicalDeviceProperties`).
   * If `sharingMode` is `CONCURRENT`, `pQueueFamilyIndices` must list at least two distinct queue families; if `EXCLUSIVE`, ignored.
5. **Valid Usage.** Bullets like:
   * `flags` must be a valid combination of `VkBufferCreateFlagBits`
   * `usage` must not be `0`
   * If `sharingMode` is `CONCURRENT`, `queueFamilyIndexCount` must be ≥ 2
   * Various sparse-resource constraints (skip; we don't use sparse)
6. **Valid Usage (Implicit).** `sType` must be `VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO`. `pNext` must be `NULL` or a pointer to a valid extending struct. `usage` must be a valid combination of flag bits.
7. **Host Synchronization.** N/A (this is a struct, not a call).
8. **Return Codes.** N/A (struct).
9. **See Also.** `VkBufferUsageFlags`, `VkSharingMode`, `vkCreateBuffer`, `VkStructureType`, `VkDeviceSize`. Click through to those for context.
10. **Document Notes.** Provenance.

Total time to read end-to-end: about 90 seconds. After two or three reads, this becomes "scan the members and Valid Usage; skip the rest unless something's wrong." That's the man-page reading skill.

## Conventions to internalize

* **`p` prefix means pointer.** `pNext`, `pRegions`, `pCreateInfo`. Mechanical Hungarian notation; ubiquitous.
* **`pp` prefix means pointer-to-pointer.** `ppEnabledLayerNames` is `const char* const*` — an array of C-strings.
* **`Count` paired with array pointer.** Every `XxxCount` field is paired with a `pXxx` array; the count is the number of valid entries in the array. The convention is so consistent you'll start expecting it.
* **`Vk*Info` structs are inputs.** Almost every `vkCreate*` takes a `Vk*CreateInfo*` as its second parameter.
* **`Vk*FlagBits` is the enum of bits; `Vk*Flags` is the typedef for `uint32_t` you actually pass.** You set `flags = VK_FOO_BIT_A | VK_FOO_BIT_B`, typed as `VkFooFlags`, but the bits themselves are defined in `VkFooFlagBits`. Two man pages, one concept.
* **`Vk*KHR`, `Vk*EXT`, `Vk*NV`, etc.** Suffix is the extension vendor. See the [extensions chapter](extensions.md).

## When the man page isn't enough

The man page is dense by design — it omits the connective tissue you need to *understand* a concept that spans many symbols. When the man page leaves you confused, the next move is to open the corresponding chapter in `vkspec.html`. The man page's "Document Notes" section links back to the chapter; click it.

Example: the man page for `vkCmdPipelineBarrier` lists every flag and parameter, but the *semantics* of execution dependencies and memory dependencies live in Chapter 7 (Synchronization). The man page is necessary but not sufficient for understanding barriers; you need to open the chapter once to build the mental model, then the man page becomes useful as a lookup table.

## Cross-references

* [Spec anatomy](spec-anatomy.md) — when you need the surrounding chapter, not just the symbol.
* [VUIDs and validation](vuids-and-validation.md) — the "Valid Usage" sections in depth.
* [Conventions](../conventions.md) — including the project's own naming conventions for our wrapper code.

## Current context

_Status: stable reference. Last reviewed 2026-05-25._

Man-page structure has been stable since Vulkan 1.0; the only addition in recent revisions is the "Document Notes" footer. The URL convention has been stable since the spec moved to `registry.khronos.org` in roughly 2018. The chapter is unlikely to need updates until Khronos restructures their toolchain.
