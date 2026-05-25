# VUIDs and validation

When validation prints something like:

```
[vk] Validation Error: [ VUID-vkDestroyDescriptorPool-device-parameter ]
Object 0: handle = 0x7f3..., type = VK_OBJECT_TYPE_DEVICE;
| MessageID = 0x... | vkDestroyDescriptorPool():
device is VK_NULL_HANDLE. The Vulkan spec states: ...
```

the bracketed string `VUID-vkDestroyDescriptorPool-device-parameter` is a **Valid Usage ID** — a stable identifier for a specific rule in the spec. Once you know the format and the lookup workflow, every validation message becomes a 30-second debugging loop: read VUID → look up rule → fix code.

This chapter explains the format, walks the lookup workflow, and notes the difference between the two flavors of VUID ("explicit" and "implicit") so you can tell at a glance which kind of bug you're chasing.

## ELI5

Imagine you're taking a driving test. The instructor doesn't just say "you failed" — she hands you a checklist of every traffic rule the state of California enforces, each with a unique reference number. When you make a mistake, she circles the relevant rule by number: "rule 142.7(b) — failure to signal when changing lanes." You can look up rule 142.7(b) in the manual and read the exact wording, the exact reasoning, and the exact penalty.

VUIDs are those reference numbers. The Vulkan spec is the driving manual. The validation layer is the instructor circling rules as you drive. When you see a VUID in a validation message, you know exactly which rule in the manual to flip to — no guessing, no Googling required (though Googling works, see below).

## Format

```
VUID-{StructOrFuncName}-{paramName}-{number}
```

Three parts after the `VUID-` prefix:

* **`{StructOrFuncName}`** — the symbol the rule applies to. `vkCmdCopyBuffer`, `VkImageCreateInfo`, `vkDestroyDescriptorPool`, `vkAcquireNextImageKHR`. Camel-cased.
* **`{paramName}`** — the parameter or member the rule is about. For `vkCmdCopyBuffer-srcBuffer-00118`, the rule is about the `srcBuffer` parameter. Sometimes a positional name like `pRegions` for an array, sometimes a generic name like `None` when the rule isn't about a specific argument (e.g. `VUID-vkCmdDraw-None-04007` is a general drawing-state rule, not about any one parameter).
* **`{number}`** — a five-digit serial. Just an identifier; the digits aren't meaningful, they're just a monotonically-assigned ID. Old VUIDs have low numbers (`00118`); recently added ones have high numbers (`08600+`).

Sometimes the last part is a word instead of a number:

```
VUID-vkCmdCopyBuffer-commandBuffer-parameter
VUID-vkCmdCopyBuffer-commandBuffer-recording
VUID-vkCmdCopyBuffer-commandBuffer-cmdpool
VUID-vkCmdCopyBuffer-pRegions-arraylength
VUID-VkBufferCreateInfo-sType-sType
```

These are **implicit VUIDs** — auto-generated boilerplate. See below.

## Explicit vs implicit

Every man page (and every per-symbol section of `vkspec.html`) has two "Valid Usage" blocks:

* **Valid Usage** — *explicit* rules. Each gets a numbered VUID. These are the rules the spec authors *thought hard about*: "you can't copy into a buffer larger than the source minus offset", "this descriptor type requires that flag bit", "this command can't be inside a render pass". When you see a numbered VUID like `VUID-vkCmdCopyBuffer-srcOffset-00113`, the bug is almost certainly *interesting* — there's a semantic constraint you missed.
* **Valid Usage (Implicit)** — *machine-generated* rules. The suffix is descriptive, not numeric: `-parameter`, `-recording`, `-renderpass`, `-arraylength`, `-sType-sType`, `-sType-unique`, `-pNext-pNext`, `-commonparent`. These cover the structural rules: "handles must not be null", "`sType` must be the right value", "you must be in the recording state", "pointers to arrays must be non-null if the count is nonzero". When you see a `-parameter` or `-sType` VUID, the bug is almost always *trivial* — a forgotten field, a stale handle, a null pointer.

A rough heuristic: numeric VUID = you misunderstood a rule, read the spec carefully. Word-suffix VUID = you forgot something obvious, scan your call site for missing fields.

Concrete examples from this project's actual debugging history:

* `VUID-VkRenderPassBeginInfo-clearValueCount-...` (numeric) — substep 2.8c missed setting `clearValueCount = 1` when the render pass declared `LOAD_OP_CLEAR`. Required reading the spec rule to understand *why* the count had to match the attachment count. Bug took 30 seconds once the message landed; without validation, hours.
* `VUID-vkDestroyDescriptorPool-device-parameter` (implicit) — substep 3.4b shutdown destroyed the descriptor pool without resetting it to `VK_NULL_HANDLE`, so the destructor's second `shutdown()` call passed a stale handle. Bug took 5 seconds to fix once the message named the call.

## The lookup workflow

Three ways to go from VUID to spec text, in increasing order of self-sufficiency:

### 1. Google it (default, fastest)

Paste the VUID into Google. The first or second result is the Khronos man page for the symbol, anchored to the specific rule. Click, read, fix. Total elapsed time: 15–30 seconds.

This works because Khronos publishes the man pages as a flat HTML tree and Google indexes them. Every VUID is a URL anchor on the man page; the man page URL is `.../man/html/{SymbolName}.html#{VUID-name}` (the anchor is the literal VUID string).

For `VUID-vkDestroyDescriptorPool-device-parameter`:

```
https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyDescriptorPool.html#VUID-vkDestroyDescriptorPool-device-parameter
```

You can construct this URL by hand if Google is slow or you're offline (and you have the spec mirrored locally — see "offline" below).

### 2. Open the man page directly (faster if you trust the URL convention)

The VUID name tells you the man page. `VUID-vkDestroyDescriptorPool-device-parameter` is a rule for `vkDestroyDescriptorPool`, so:

1. URL: `https://registry.khronos.org/vulkan/specs/latest/man/html/vkDestroyDescriptorPool.html`
2. Ctrl-F: paste the VUID, hit Enter, land on the rule.

Two clicks; no search engine in the loop. This is the right move when Google would round-trip through a slow connection or when you want to read the *surrounding* Valid Usage block (e.g. to understand related rules you're close to violating too).

### 3. The master VUID index (rare, but exists)

There's an appendix in `vkspec.html` that lists every VUID with its full text. Search for "Valid Usage ID" or "VUID-" in the spec's TOC. It's a long table; not useful for one-off lookups but occasionally helpful when you want to grep for a VUID pattern (e.g. "all VUIDs about descriptor set bindings").

In practice you'll use method 1 or 2 ninety-nine percent of the time.

## What a Valid Usage entry actually contains

Once you're on the man page anchored to the VUID, the entry is just one bullet point. Example, for `VUID-VkImageCreateInfo-format-00943`:

> If `format` is a depth-stencil format that includes a stencil aspect, `usage` must not include `VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT` unless [appropriate device feature]…

That's it. One sentence. Sometimes two. The rule is precise, the parameter names match the symbol's declaration, and the cross-references are clickable.

You will not get prose explaining *why* the rule exists in the bullet itself. For "why", scroll up to the **Description** section of the same man page — usually the rationale is there. If it isn't, open the corresponding spec chapter for the larger context.

## The full validation message anatomy

Re-reading the example from the top:

```
[vk] Validation Error: [ VUID-vkDestroyDescriptorPool-device-parameter ]
Object 0: handle = 0x7f3..., type = VK_OBJECT_TYPE_DEVICE;
| MessageID = 0x... | vkDestroyDescriptorPool():
device is VK_NULL_HANDLE. The Vulkan spec states: ...
```

Field by field:

* `[vk]` — prefix added by our project's `debug_callback` (`renderer.cpp:243`). Not from validation; we tag it for grep.
* `Validation Error:` — message severity (this one is an error; could also be `Validation Warning`, `Validation Performance Warning`, etc.).
* `[ VUID-vkDestroyDescriptorPool-device-parameter ]` — **the lookup key**. Copy this exact string into Google or the URL.
* `Object 0: handle = ..., type = ...` — which Vulkan object the message is about. There may be multiple objects (Object 0, Object 1, ...) when the rule involves several handles. The hex handle is useful for cross-referencing with `vkSetDebugUtilsObjectNameEXT` debug names if you've named your objects.
* `MessageID = ...` — a numeric hash of the VUID. Stable across runs; useful for filtering.
* `vkDestroyDescriptorPool():` — which Vulkan call was being made when validation fired.
* English text — the spec rule restated in human-readable form, usually with a link to the spec at the end.

The English text alone is often enough to fix the bug. The VUID is for when the English is ambiguous and you need the exact spec rule.

## A worked debugging loop

From substep 3.4b in this project:

1. Run the program, hit ESC to quit.
2. Validation fires on shutdown:
   ```
   [vk] Validation Error: [ VUID-vkDestroyDescriptorPool-device-parameter ]
   Object 0: handle = 0x0, type = VK_OBJECT_TYPE_DEVICE;
   vkDestroyDescriptorPool(): device is VK_NULL_HANDLE.
   ```
3. Scan the VUID: `-device-parameter`. That's an *implicit* VUID (suffix is a word). Means a parameter validation failure, specifically on the `device` parameter, which says it's null.
4. Open `renderer.cpp` shutdown path. Search for `vkDestroyDescriptorPool`. Find:
   ```cpp
   if (descriptor_pool_ != VK_NULL_HANDLE) {
     vkDestroyDescriptorPool(device_, descriptor_pool_, nullptr);
   }
   ```
5. Notice: the check guards `descriptor_pool_`, but the call doesn't reset `descriptor_pool_` to `VK_NULL_HANDLE` afterward. And `shutdown()` is being called twice (once explicitly, once from the destructor), so the second call passes a stale `descriptor_pool_` to a destroyed `device_`. The device is null on the second pass because `device_` was already reset to null in the first pass.
6. Fix: add `descriptor_pool_ = VK_NULL_HANDLE;` after the destroy.
7. Rebuild, run, ESC. Validation clean.

Total elapsed time including the rebuild: about 90 seconds. VUID-driven debugging is the fastest loop in Vulkan.

## The Khronos validation layer

The validation layer we enable is the **canonical Khronos implementation**, distributed as `VK_LAYER_KHRONOS_validation`. It's developed at <https://github.com/KhronosGroup/Vulkan-ValidationLayers> and shipped with the Vulkan SDK (or via `pacman -S vulkan-validation-layers` on Arch).

There's only one. Historically there were multiple separate layers (`VK_LAYER_LUNARG_object_tracker`, `VK_LAYER_LUNARG_parameter_validation`, etc.) which were consolidated into the single `VK_LAYER_KHRONOS_validation` umbrella around the Vulkan 1.1 timeframe. Modern tutorials and the project codebase enable only `VK_LAYER_KHRONOS_validation`.

The layer reads its configuration from environment variables (`VK_LAYER_VK_*`) and from an optional `vk_layer_settings.txt` file. By default it checks everything except synchronization (which is opt-in because it has overhead).

This project enables it unconditionally in non-Release builds (see [validation layers chapter in the primer](../vulkan-primer/validation-layers.md) for the toggle).

## VUID stability

VUIDs are *not* reordered or renamed between spec versions — that's a stability guarantee. A VUID assigned in Vulkan 1.0 will still exist in 1.4 with the same identifier, unless the rule itself was removed (which is rare and signals a spec bug fix).

This matters because:

* Tutorial blog posts from years ago that reference specific VUIDs are still valid lookups.
* Validation layer source code (which embeds VUID strings) is forward-compatible.
* If you find a VUID in old code, you can paste it into the current spec and it'll resolve.

The only thing that changes is the *text* of the rule — wording is tightened over time, but the VUID identifier stays put.

## Synchronization validation

Basic validation catches struct misuse, lifetime errors, and threading mistakes. It does *not* catch synchronization hazards (writes without barriers, race conditions between submissions) by default — that's a separate opt-in feature called **GPU-AV** for some checks and **Synchronization Validation** for the rest.

To enable synchronization validation, you chain a `VkValidationFeaturesEXT` struct into the instance create-info's `pNext` with `VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT` in `pEnabledValidationFeatures`. The cost is non-trivial (startup time, runtime overhead), but the bugs it catches — missing pipeline barriers, races between queue submits, image layout mismatches that "happen to work" on one driver — are nearly impossible to find any other way.

The project doesn't enable it by default yet; it'll likely turn on for substep 3.5 (depth buffer) or 3.8 (textures), where barrier discipline gets non-trivial. See [the validation layers chapter](../vulkan-primer/validation-layers.md) for the setup recipe.

## Offline access

If you're working without internet (plane, train, lakefront cabin), the spec and man pages can be downloaded:

* `pacman -S vulkan-html-docs` on Arch installs them to `/usr/share/doc/vulkan/html/`.
* The Vulkan SDK ships them under `<sdk>/Documentation/`.
* The Khronos GitHub releases at <https://github.com/KhronosGroup/Vulkan-Docs/releases> include rendered HTML tarballs.

Once installed, `file:///usr/share/doc/vulkan/html/vkspec.html` and `file:///usr/share/doc/vulkan/html/man/html/vkCreateBuffer.html` (etc.) are accessible. Same content as the online version, just air-gapped.

## When validation lies (it doesn't)

You'll occasionally suspect that validation has a false positive — "I'm doing this right, the validator is wrong." Resist the suspicion. Validation has been wrong on rare occasions (it's a complex piece of software), but ninety-nine times out of a hundred *the spec rule the layer is enforcing is right and your code is wrong*. The remaining one percent: if you're absolutely sure, file an issue at <https://github.com/KhronosGroup/Vulkan-ValidationLayers/issues>. Don't disable the message; that buries the next ninety-nine real bugs behind it.

## Cross-references

* [Validation layers (primer)](../vulkan-primer/validation-layers.md) — what the layer is, how we wire it up in this project, common pitfalls.
* [Man pages](man-pages.md) — where the Valid Usage blocks live.
* [Spec anatomy](spec-anatomy.md) — when the man page rule isn't enough and you need the surrounding chapter.

## Current context

_Status: stable reference. Last reviewed 2026-05-25._

VUID format and the validation layer's message format have been stable since Vulkan 1.1 (when the consolidated `VK_LAYER_KHRONOS_validation` layer landed). The lookup workflow doesn't change between Vulkan revisions; only the inventory of VUIDs grows over time. This chapter is unlikely to need maintenance.
