# Reading the Vulkan spec

This section is a meta-guide to reading the official Vulkan documentation. It does not teach Vulkan itself — that is what the [Vulkan primer](../vulkan-primer/index.md) and the Phase 2/3 substep chapters are for. Instead, it teaches you how to *navigate* the corpus of documents that Khronos publishes, so that when validation prints a VUID at 1 a.m. or when your `vkCreateImageView` mysteriously fails on Intel UHD but works on RADV, you know exactly which document to open and which section to scroll to.

The spec is famously dense. Most newcomers bounce off `vkspec.html` on the first try because they treat it like a textbook — opening at the top, reading top-to-bottom, and giving up around the Fundamentals chapter when the prose starts talking about "implicit valid usage" and "host externally synchronized parameters" without preamble. The trick is that **you are not supposed to read the spec front-to-back**. You are supposed to *consult* it, the way a lawyer consults a statute or a doctor consults a drug interaction table — surgically, with a precise question in mind, knowing the document's structure well enough to jump straight to the relevant subsection.

This section gives you that structural map. Once you know where things live, the spec stops feeling like a brick wall and starts feeling like a well-indexed reference manual that happens to be 1,200 pages long.

## ELI5

You inherited a 1,200-page legal contract for an apartment lease. You will never sit down and read all of it. But if your landlord tries to charge you for a broken window and you want to know whether you owe him, you need to know two things: (1) is there a section called "Tenant repairs" somewhere in there, and (2) where? Once you find the right section, the answer is one paragraph. Without the index, you'd spend a week.

The Vulkan spec is that lease, except it covers every single thing the GPU driver and your code can negotiate about. The "index" comes in several forms: the chapter table-of-contents, the per-symbol man pages, the VUID identifiers, and a community hardware database. Each chapter of this section walks you through one of those indexing systems. After this section, when validation prints `VUID-vkCreateImageView-image-01018`, you'll know exactly what to do with it.

## Why this section exists

When the Phase 2 substeps were being written, every author hit the same workflow loop dozens of times:

1. Try to make a Vulkan call work.
2. Validation prints a `VUID-...` identifier.
3. Stare at the identifier for 30 seconds, wondering whether to Google it, search the spec, or try the man page.
4. Eventually figure out the canonical lookup path.
5. Forget the lookup path two weeks later, repeat from step 3.

The lookup path is short and learnable. This section captures it once, in writing, so the answer to "where do I look this up?" is a 30-second read of a single chapter rather than a re-derivation of the workflow.

It is also the section we wish had existed when we first tried to read `vkspec.html` and concluded it was unreadable. (It is not unreadable. It is *unreadable in linear order*. That distinction matters.)

## What's in this section

Read in order; each chapter builds on the previous.

1. **[Spec anatomy](spec-anatomy.md)** — the layout of `vkspec.html` itself: chapter map, search, the "Versions" combo, what each top-level chapter actually contains. Equips you to find a section by *concept* (e.g. "synchronization", "memory allocation") rather than by symbol.
2. **[Man pages](man-pages.md)** — the per-symbol pages at `.../man/html/{SymbolName}.html`. Every `Vk*` struct and `vk*` function has one. This is the highest-bang-for-buck chapter — once you can read a man page fluently, you can answer "what does this struct field mean?" in 20 seconds.
3. **[VUIDs and validation](vuids-and-validation.md)** — Valid Usage IDs (the `VUID-...-NNNNN` identifiers). The format, the validation-layer-to-spec workflow, how to look up a VUID without Google, and the difference between "Valid Usage" and "Valid Usage (Implicit)".
4. **[Extensions](extensions.md)** — `VK_KHR_*`, `VK_EXT_*`, `VK_AMD_*`, the promotion ladder, how "core in Vulkan 1.2" maps to "no extension needed", and how to enable an extension via instance vs device extension arrays.
5. **[gpuinfo and feature detection](gpuinfo-and-features.md)** — <https://vulkan.gpuinfo.org/> and the in-process `vkGetPhysicalDevice*` family. How to check at build-design time whether a feature is "actually available on real hardware" before you bake it into a hard requirement.
6. **[Headers and loader](headers-and-loader.md)** — `vulkan.h`, the `vk.xml` source-of-truth, and the loader (`libvulkan.so.1` / `vulkan-1.dll`) that dispatches `vk*` calls. Includes the instance-level vs device-level function pointer distinction that bites you the moment you try to call `vkCreateDebugUtilsMessengerEXT`.

## URL convention

Every external link in this section uses the form:

```
https://registry.khronos.org/vulkan/specs/latest/...
```

The `latest` segment auto-redirects to the current ratified spec version (1.4 as of this writing; 1.5 when it lands). Hardcoding `/specs/1.3-extensions/` would lock you to an older revision; `/specs/latest/` follows the standard. If you specifically need to pin to a Vulkan version your driver supports, swap `latest` for `1.3-extensions`, `1.2-extensions`, etc. — the URL shape is otherwise identical.

If you find yourself on a page from a different host (`khronos.org/registry/vulkan/...`, `vulkan.org/...`, or a mirror), check the URL. The canonical, always-current source is `registry.khronos.org/vulkan/specs/latest/`. Everything else is either outdated, a mirror, or a third-party rehosting.

## When you don't need this section

If you only ever copy-paste Vulkan code from vulkan-tutorial.com and never hit a validation error, you can skip this section. You won't, though. Within two substeps you'll see a VUID and need to know what it means, or you'll want to know whether `VK_KHR_dynamic_rendering` is core in 1.3 (yes), or you'll want to know whether your target GPU supports `VK_FORMAT_R8G8B8A8_SRGB` as a color attachment (every GPU made in the last decade, but the spec says check anyway). All of those answers come from the documents this section maps.

## Cross-references

* [Vulkan primer](../vulkan-primer/index.md) — concepts and vocabulary. Read first, then come here.
* [Vulkan spec references appendix](../appendices/vulkan-spec-references.md) — cheat-sheet companion: substep-to-chapter table.
* [Conventions](../conventions.md) — `//` vs `///`, patch syntax.

## Current context

_Status: stable reference. Last reviewed 2026-05-25._

This section is meta-documentation; it changes only when Khronos restructures the spec (rare) or when a new version of Vulkan ships (Vulkan 1.5 is the next likely event, no firm date). The URLs are stable as long as `registry.khronos.org` keeps the `latest/` redirect, which it has done since 1.0.
