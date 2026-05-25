# Validation layers

## What they are

Vulkan validation layers are a separate piece of software (shipped with the Vulkan SDK) that sits between your `vk*` calls and the actual driver. When enabled, the validation layer inspects each call — checks the create-info structs, watches handle lifetimes, traces synchronization, detects misuse — and reports problems to a callback you register.

Without validation layers, the driver assumes you're correct. If you pass a bogus `sType`, an invalid handle, an out-of-bounds index, the driver may crash, hang the GPU, or silently produce garbage. Validation layers turn those into clear diagnostic messages.

**Run with validation enabled at all times during development.** Disable only for release builds.

## ELI5

Imagine you're shipping a letter through the post. Normally you write the address, stick a stamp on, drop it in the box, and trust it'll get there. The postal service doesn't open your envelope, doesn't check your spelling, doesn't tell you "hey, you wrote the zip code in the city field." If it's wrong it just goes nowhere, or somewhere weird, and you find out a week later from a confused stranger.

Now imagine you hired a meticulous assistant who sits at the desk between you and the mailbox. Every letter you finish, you hand to them. They open the envelope, check that the address is complete, verify the zip is real, confirm the stamp covers the weight, make sure you haven't sealed a passport you needed back. If anything is wrong, they hand it back with a sticky note: "line 3, missing apartment number." If it's fine, they drop it in the mailbox themselves. The mail goes faster on the back end because the post office never has to deal with malformed envelopes from your house.

That's a **validation layer**. It's an optional middleman between your code and the GPU driver. It opens up every Vulkan call you make, checks it against the spec, and either lets it through silently (good letter) or shouts at you with a precise diagnostic (bad letter). The driver — the post office — never has to handle a malformed call from you, because the assistant caught it first.

The reason this matters more in Vulkan than anywhere else: the driver is *fast* precisely because it doesn't do the checks itself. In production it trusts you. So if you ship buggy code without ever running validation, the symptoms aren't "your letter got bounced" — they're "the post office burns down on someone else's machine because you sealed a firework in the envelope." Validation is non-optional during development for exactly that reason.

## How calls flow when validation is on

```mermaid
sequenceDiagram
    participant App as Your app
    participant Loader as Vulkan loader<br/>(libvulkan.so)
    participant Val as Validation layer<br/>(VK_LAYER_KHRONOS_validation)
    participant Driver as ICD<br/>(GPU driver)
    participant CB as debug_callback()
    App->>Loader: vkCreateImageView(...)
    Loader->>Val: forward call
    Val->>Val: inspect args,<br/>track handle state
    alt args are valid
        Val->>Driver: forward call
        Driver-->>Val: VK_SUCCESS
        Val-->>Loader: VK_SUCCESS
        Loader-->>App: VK_SUCCESS
    else args are invalid
        Val->>CB: emit message<br/>(VUID, severity, text)
        CB-->>Val: VK_FALSE (don't abort)
        Val->>Driver: forward anyway
        Driver-->>Val: result
        Val-->>Loader: result
        Loader-->>App: result
    end
```

With validation **off**, the validation box is removed from the chain — calls go App → Loader → Driver with no inspection.

## Where a validation message actually comes from

```mermaid
flowchart TD
    App["App makes vk* call"]
    Layer["Validation layer<br/>inspects call"]
    OK{"Spec-compliant?"}
    Driver["Forward to driver"]
    Build["Build message<br/>(VUID + severity + text)"]
    Filter{"Severity ≥ filter<br/>set in messenger?"}
    Drop["Dropped silently"]
    CB["debug_callback()<br/>(your function)"]
    SevFilter{"severity ≥ WARNING?"}
    Stderr["fprintf(stderr, ...)"]
    Return["return VK_FALSE<br/>(don't abort)"]

    App --> Layer
    Layer --> OK
    OK -->|yes| Driver
    OK -->|no| Build
    Build --> Filter
    Filter -->|no| Drop
    Filter -->|yes| CB
    CB --> SevFilter
    SevFilter -->|yes| Stderr
    SevFilter -->|no| Return
    Stderr --> Return
```

The flowchart shows the two filters a message passes through: first the **messenger's** `messageSeverity` mask (set at [`vkCreateDebugUtilsMessengerEXT`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateDebugUtilsMessengerEXT.html) time), then your callback's own logic. If you want fewer messages, prefer tightening the messenger mask — the callback filter is for fine-grained, ad-hoc tweaks.

## How they're enabled in this project

In `renderer.cpp`:

```cpp
#ifdef NDEBUG
  static constexpr bool enable_validation_ = false;
#else
  static constexpr bool enable_validation_ = true;
#endif
```

`NDEBUG` is the standard "release build" macro — defined by CMake in Release configs, undefined in Debug. So:

* `cmake -S . -B build -G Ninja` (or `-DCMAKE_BUILD_TYPE=Debug`) → validation on.
* `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release` → validation off.

When enabled:

1. `create_instance()` adds `"VK_LAYER_KHRONOS_validation"` to the instance's `ppEnabledLayerNames`.
2. It also adds `VK_EXT_DEBUG_UTILS_EXTENSION_NAME` to instance extensions ([`VK_EXT_debug_utils`](https://registry.khronos.org/vulkan/specs/latest/man/html/VK_EXT_debug_utils.html)).
3. `setup_debug_messenger()` registers our `debug_callback` to receive messages.

The first time this works, you should see validation messages printed to stderr (we filter to warnings + errors only — info and verbose are noisy). If you see no messages, that's a good sign — but **only** if you also see the GPU+queue-family print and nothing's silently broken.

## Reading a validation message

Typical message format:

```
[vk] Validation Error: [ VUID-vkDestroyImageView-imageView-01026 ] Object 0:
handle = 0x9876543210, type = VK_OBJECT_TYPE_IMAGE_VIEW;
| MessageID = 0xabcdef12 | vkDestroyImageView():
Cannot call vkDestroyImageView on VkImageView 0x9876543210 that is currently in use
by a command buffer. The Vulkan spec states: All submitted commands that refer to
imageView must have completed execution (https://...)
```

Breakdown:

* `[vk]` — prefix added by our `debug_callback`.
* `VUID-xxx-yyy-NNNNN` — a Valid Usage ID. Look it up in the spec for the full rule.
* `Object 0: handle = ..., type = ...` — which handle the message is about.
* `vkDestroyImageView():` — which Vulkan call.
* English description + spec link.

When you see one, treat it like a compiler error: stop, read it, fix it. Validation messages are *almost never* false positives.

## What validation catches

* **Misuse of structs:** wrong `sType`, missing required fields, illegal combinations of flags.
* **Lifetime errors:** destroying an object while it's still referenced, double-destroying.
* **Synchronization bugs:** writes without barriers, hazards between submissions, missing semaphore/fence waits.
* **Image layout issues:** rendering to a layout the spec disallows, transitioning incorrectly.
* **Memory misuse:** binding incompatible memory types, accessing unmapped memory.
* **Threading misuse:** calling a non-thread-safe function from two threads.
* **Best-practice warnings** (with the right config): suboptimal patterns even when technically legal.

## What validation doesn't catch

* **Visual / logical errors.** A black screen because your math is wrong, a triangle pointing the wrong way because you flipped winding order, a texture sampled with bad UVs — validation can't help. That's debugging.
* **Perf-but-not-incorrect.** "You allocated 100 tiny VkDeviceMemory objects" is technically legal even though `maxMemoryAllocationCount` exists.
* **Driver bugs.** Rare, but real. If you've quadruple-checked and validation is clean and the output is still wrong, suspect the driver and try a different GPU / driver version.

## The debug callback in this project

```cpp
VKAPI_ATTR VkBool32 VKAPI_CALL debug_callback(
    VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT /*type*/,
    const VkDebugUtilsMessengerCallbackDataEXT *data, void * /*user*/) {
  if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
    std::fprintf(stderr, "[vk] %s\n", data->pMessage);
  }
  return VK_FALSE; /// VK_TRUE would abort the call that triggered this
}
```

`severity` is the message level. We filter to warnings + errors. The four levels are (all values of [`VkDebugUtilsMessageSeverityFlagBitsEXT`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkDebugUtilsMessageSeverityFlagBitsEXT.html)):

* `VERBOSE_BIT_EXT` — chatty, mostly "you did this, it's fine."
* `INFO_BIT_EXT` — bookkeeping events.
* `WARNING_BIT_EXT` — "this works but is suspect."
* `ERROR_BIT_EXT` — "this is wrong."

You can enable the lower levels temporarily when chasing a specific issue, but they bury the signal in normal use. Warning + error is the right default.

The return value is almost always [`VK_FALSE`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkBool32.html). Returning `VK_TRUE` would abort the call that caused the message — useful for "treat warnings as errors" workflows, but it makes incremental debugging harder.

## When you'll need it

Every time. Substep 2.7 had a `for`/`if` typo that broke the image-view destroy loop; validation caught the resulting leaks immediately. Substep 2.8e had a sync-objects typo that silently leaked semaphores; validation again. Substep 2.10 had a stray `swapchain_framebuffers_.clear()` left over from a refactor that double-freed framebuffers; validation surfaced it as an `Invalid device` error during shutdown. Without validation, these would have been hours of head-scratching each.

## A canonical example: the missing `clearValueCount`

The single best argument for *always* running with validation enabled is the class of bugs where the program *looks correct on your machine* but is undefined behavior. The Phase 2 bring-up shipped one of these and it survived until the 2026-05-11 review:

`record_command_buffer()` builds a `VkRenderPassBeginInfo` for the color attachment with `loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR`. The render pass declares "clear this attachment on entry" — and the *begin-info* is supposed to carry the actual clear value plus a `.clearValueCount` of 1. The original code passed `pClearValues` but forgot `clearValueCount = 1`, so the count was zero and the driver should have had no clear value to apply.

The triangle still rendered against a dark-navy background, exactly as designed. Why? **RADV happens to zero-initialize the framebuffer memory on allocation**, which made the missing clear invisible. On a different driver — Nvidia, Intel, AMD's Windows driver, or even RADV on a different memory path — the framebuffer would have been whatever junk was last in that VRAM page, and the bug would have shown up as flickering garbage behind the triangle.

Validation flagged it the moment it was enabled with the right severity. The message named the exact field that was missing. Five seconds to diagnose, one line to fix.

Without validation, the bug would have escaped Phase 2 entirely and resurfaced months later on a Windows test machine as "the game flickers on startup, only on Windows." Cause: a missing field set during a tutorial substep. Time-to-debug for that scenario: hours, maybe days.

**The takeaway:** "it looks right on my machine" is not a correctness check. Validation is.

## How to enable verbose / info temporarily

Edit `setup_debug_messenger()`:

```cpp
.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                   VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
```

becomes:

```cpp
.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
                   VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT |
                   VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                   VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
```

And the `if (severity >= WARNING)` filter in the callback needs to be relaxed too.

You'll get a *lot* more output. Use sparingly.

## Synchronization Validation

The [`VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkValidationFeatureEnableEXT.html) feature catches a class of bugs the basic validation can't: hazards where two operations access the same resource without a proper barrier or semaphore. This is the one to enable when you suspect your sync is wrong but everything else is "clean."

We don't have it on by default — it adds startup cost and a chunk of overhead. But it's worth enabling when chasing a sync bug. The right way is via the [`VkValidationFeaturesEXT`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkValidationFeaturesEXT.html) struct chained into the instance create-info's `pNext`. See [Vulkan SDK docs](https://vulkan.lunarg.com/doc/sdk/latest/linux/synchronization_usage.html) for the recipe — we'll likely add this in Phase 3 when descriptor and texture sync becomes non-trivial.

## Common pitfalls

* **Building Release and wondering why crashes don't help.** Build Debug. Always. (Until you're actually shipping.)
* **Validation not installed.** On Arch: `pacman -S vulkan-validation-layers`. Without it, the layer load fails at instance create. We check via `layer_supported(kValidationLayer)` before passing it; if missing in debug build, we `throw`.
* **Ignoring a warning because "it still works."** Warnings are often "works on this driver, undefined on another." Fix every one.
* **Capturing validation in a noisy log that you skim past.** Validation goes to stderr; don't suppress it. Make sure your terminal scrollback is long enough to catch a startup-time message.

## Cross-references

* [Substep 2.1 — Instance and validation](../phase-2-vulkan-bringup/2.1-instance-and-validation.md) — where the layer is requested.
* [Substep 2.2 — Debug messenger](../phase-2-vulkan-bringup/2.2-debug-messenger.md) — where the callback is registered.
* [Substep 2.11 — Per-image render-finished semaphores](../phase-2-vulkan-bringup/2.11-per-image-render-finished-semaphores.md) — bug found *by* validation that took a substep to fix.

## Spec references

- [`vkCreateDebugUtilsMessengerEXT`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCreateDebugUtilsMessengerEXT.html)
- [`VkBool32`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkBool32.html)
- [`VkDebugUtilsMessageSeverityFlagBitsEXT`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkDebugUtilsMessageSeverityFlagBitsEXT.html)
- [`VkValidationFeatureEnableEXT`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkValidationFeatureEnableEXT.html)
- [`VkValidationFeaturesEXT`](https://registry.khronos.org/vulkan/specs/latest/man/html/VkValidationFeaturesEXT.html)
- [`VK_EXT_debug_utils`](https://registry.khronos.org/vulkan/specs/latest/man/html/VK_EXT_debug_utils.html)

## What the official docs say

### On what a layer is

> [When a layer is enabled, it inserts itself into the call chain for Vulkan commands the layer is interested in. Layers can be used for a variety of purposes, including implementing API logging/tracing, API profiling, debugging utilities, runtime API validation, and more.](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#extendingvulkan-layers)

In practice: a layer is a shared library the loader splices into the chain between your `vk*` call and the driver. Validation is one such layer; RenderDoc's capture layer is another; you could write your own. The "call chain" is the same flowchart the ELI5 above draws.

### On instance vs device layers

> [Layers may be implicit or explicit. Implicit layers are layers that are enabled by their existence. Explicit layers are layers that must be specified when an instance is created or a device is created.](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#extendingvulkan-layers)

`VK_LAYER_KHRONOS_validation` is an explicit layer: we name it in `ppEnabledLayerNames` at `vkCreateInstance` time. If we didn't, it wouldn't load even though the SDK installed it. (Implicit layers are mostly things like Steam's overlay or RenderDoc's "always on" mode set via environment variables — out of scope here.)

### On enabling layers at instance create

> [`ppEnabledLayerNames` is a pointer to an array of `enabledLayerCount` null-terminated UTF-8 strings containing the names of layers to enable for the created instance.](https://registry.khronos.org/vulkan/specs/latest/man/html/VkInstanceCreateInfo.html)

This is the one slot where the validation layer gets requested. We pass `"VK_LAYER_KHRONOS_validation"` in debug builds and an empty array in release. Forget this and the layer never loads — no validation errors, no warning, just silently-trusted-by-the-driver code.

### On the debug utils extension

> [`VK_EXT_debug_utils` is an extension that introduces concepts of object naming, labeling, debug messengers, and debug messenger callbacks into the Vulkan API.](https://registry.khronos.org/vulkan/specs/latest/man/html/VK_EXT_debug_utils.html)

The validation layer *produces* messages; `VK_EXT_debug_utils` is how we *receive* them. The extension provides `VkDebugUtilsMessengerEXT` plus the callback signature. Both pieces — the layer and the extension — are needed to get diagnostic output.

### On the LunarG validation layer

> [The Khronos Validation Layer (`VK_LAYER_KHRONOS_validation`) provides Vulkan API validation. It performs many different types of checks including parameter validation, object lifetime tracking, core validation checks, GPU-assisted validation, synchronization validation, and best practices validation.](https://vulkan.lunarg.com/doc/sdk/latest/linux/khronos_validation_layer.html)

LunarG ships the validation layer as part of the SDK and maintains the most useful operational documentation for it — what each sub-checker does, how to toggle them, how the layer settings file works. When the spec is too dry and you want a "how do I configure this thing" answer, the LunarG SDK page is usually the right next click.

## Current context

_As of 2026-05-24._

Where this is live in the codebase:
- `src/render/renderer.cpp:260` — `setup_debug_messenger()` call site inside `Renderer::init()`.
- `src/render/renderer.cpp:1154` — `setup_debug_messenger()` definition (registers `debug_callback` with `WARNING | ERROR` severity, all message types).
- `src/render/renderer.cpp:243` — `debug_callback()` definition (filters to warnings + errors, prints `[vk] %s` to stderr, returns `VK_FALSE`).
- `src/render/renderer.hpp:117-121` — `enable_validation_` toggled off `NDEBUG`.

Bugs validation has actually caught in this project:
- **2026-05-11 — missing `.clearValueCount = 1`** in the `VkRenderPassBeginInfo` at `renderer.cpp:1084`. RADV's zero-init hid the bug visually; validation named the field instantly. Documented in detail in the "canonical example" section above.
- **2026-05-11 — framebuffer double-free / `vkDestroyFramebuffer: Invalid device`** during shutdown (`cleanup_swapchain` refactor leftover). Documented in [handles and lifetimes](handles-and-lifetimes.md).
- **2026-05-11 — leaked semaphores from cross-frame `render_finished` reuse** (2-frames-in-flight × 4 swapchain images). Surfaced as the 2.11 substep.
- **2026-05-24 — `vkDestroyDescriptorPool: Invalid device`** during shutdown: 3.4b initially destroyed `descriptor_pool_` without resetting it to `VK_NULL_HANDLE`, so the destructor's second `shutdown()` call double-destroyed it. Caught instantly; fix matched the pattern used by every other destroy block in `shutdown()`.

Notes:
- Validation has been clean across phases 2 and 3 so far, every substep, modulo the bugs above (each fixed within the same session).
- `VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT` still not enabled by default; likely to be turned on during 3.5 (depth) or 3.8 (texture sync) when barrier discipline gets non-trivial.
