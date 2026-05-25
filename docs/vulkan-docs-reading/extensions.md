# Extensions

Vulkan ships a small **core** API and a large collection of **extensions** that bolt additional features onto it. Every `VK_KHR_*`, `VK_EXT_*`, `VK_AMD_*`, `VK_NV_*` you see in tutorials and source code is an extension. Knowing how the naming works, when an extension is or isn't available, and how to enable one is essential — even our two-substep "instance + validation" pair already enables three extensions.

## ELI5

Imagine you bought a basic car (the core Vulkan API). It drives, brakes, turns lights on. Everything else — heated seats, sunroof, towing package, sport suspension — is sold as **packages** with stickers on the side. Some packages come from the manufacturer ("KHR" — Khronos, the standards body), some from third-party partners ("EXT" — multi-vendor consortia), and some are dealer add-ons specific to one dealership chain ("AMD", "NV", "INTEL" — single-vendor).

If you want heated seats, you check whether the package is on this particular car (the GPU's extension list), pay for it (enable it at instance or device creation time), and then the heated-seats controls light up in your dashboard. If you don't enable the package, the controls are physically absent — you can't accidentally turn on heated seats by guessing the API.

The trick is: every year the manufacturer takes the most popular packages and bundles them into the base model. Last year's "sport suspension" optional is this year's "comes standard." That's what *promotion* means — an extension graduates from optional to core in a new Vulkan version.

## The naming hierarchy

Look at the prefix after `VK_`:

| Prefix | Meaning | Trust level |
|---|---|---|
| `VK_KHR_*` | **Khronos** extension. Multi-vendor, blessed by the Khronos working group. The "everyone agreed" tier. | Highest. Usually safe to depend on. |
| `VK_EXT_*` | **Multi-vendor** extension. Implemented by two or more independent vendors but not yet ratified as KHR. | High. Usually safe; occasionally an EXT gets revised before promotion. |
| `VK_AMD_*` | AMD-only extension. | Low for portability. Fine if you're targeting AMD specifically. |
| `VK_NV_*` | Nvidia-only extension. | Low for portability. Same caveat. |
| `VK_INTEL_*` | Intel-only extension. | Low. |
| `VK_HUAWEI_*`, `VK_QCOM_*`, `VK_ARM_*`, `VK_VALVE_*`, etc. | Single-vendor (mobile or special-purpose). | Low for general portability; sometimes essential on specific platforms (e.g. mobile). |

There are also a few special prefixes:

* `VK_GOOGLE_*` — usually Android-specific.
* `VK_KHX_*` — historical, "experimental KHR" (no longer used; treat as legacy).
* `VK_NVX_*`, `VK_EXTX_*` — historical experimental prefixes; rare.

The full list of currently-registered extensions: <https://registry.khronos.org/vulkan/specs/latest/man/html/extensions.html>. Browseable, with each entry linking to the extension's own man page.

## The promotion ladder

Extensions move through a roughly standard lifecycle:

```
single-vendor          multi-vendor          Khronos              core
VK_NV_foo  ─────────→  VK_EXT_foo  ─────────→  VK_KHR_foo  ─────────→ (no prefix needed)
```

Stages:

1. **Vendor introduces** the feature as `VK_NV_foo` (or `VK_AMD_foo`, etc.). Other vendors can't use it.
2. **EXT promotion**: a second vendor implements it; the consortium agrees to share. Renamed to `VK_EXT_foo`, struct fields and function names usually preserved (`VkFooCreateInfoNV` → `VkFooCreateInfoEXT`). Old NV-suffixed symbols stay registered as aliases.
3. **KHR promotion**: the Khronos working group ratifies it. Renamed again to `VK_KHR_foo`. Symbol suffixes again update; aliases preserved.
4. **Core promotion**: in a future Vulkan minor version (1.x), the feature is built into the core API. No extension enable needed; the functions exist on every driver claiming support for that core version. Symbol suffixes drop entirely (`vkCmdBeginRenderingKHR` → `vkCmdBeginRendering`).

Not every extension goes all the way. Some stay at `VK_EXT_*` forever because they're not deemed essential enough for promotion. Some stay vendor-specific because they're tied to vendor-specific hardware (`VK_NV_ray_tracing` was eventually promoted to `VK_KHR_ray_tracing_pipeline`, but a chunk of NV-specific features remain).

Real-world examples relevant to recent Vulkan versions:

* **`VK_KHR_dynamic_rendering`** — started as the experimental dynamic-rendering proposal, promoted through EXT, KHR, then **core in Vulkan 1.3**. Lets you skip render pass / framebuffer objects entirely. If you target 1.3 you can use `vkCmdBeginRendering` (no suffix) directly.
* **`VK_KHR_synchronization2`** — modern barrier and semaphore wait/signal API. **Core in 1.3**. We're not using it yet in this project (we still use the original synchronization API), but Phase 4+ may switch.
* **`VK_KHR_buffer_device_address`** — get a raw GPU virtual address for a buffer, pass it to shaders as a pointer. **Core in 1.2**.
* **`VK_EXT_descriptor_indexing`** — bindless descriptors, runtime descriptor arrays. **Core in 1.2** as `VK_KHR_descriptor_indexing` (also still callable as the original EXT name).
* **`VK_KHR_swapchain`** — the swapchain extension. **Never promoted to core** because the swapchain is inherently tied to WSI (window system integration), which varies per platform. Every Vulkan app that draws to a window enables it as a device extension.

## "Promoted From" and "Promoted To"

Each extension's documentation has a short header listing its promotion history. On the spec or man page for an extension, you'll see lines like:

> **Promoted to** [VK_VERSION_1_3](VK_VERSION_1_3.html)
>
> **Required Extensions** VK_KHR_get_physical_device_properties2

That tells you (a) the extension is now core in Vulkan 1.3 (you can use the core-named symbols if you target ≥1.3, or the extension-named symbols otherwise), and (b) it depends on another extension you'd need to enable first.

For an extension that *was* a promotion target (not the source), you'll see:

> **Promoted from** [VK_EXT_descriptor_indexing](VK_EXT_descriptor_indexing.html)

Meaning: this is the KHR/core version, and the EXT version exists as the historical predecessor.

The "Promoted To" / "Promoted From" headers are the fastest way to answer "do I need to enable this extension or is it already core in the Vulkan version I'm targeting?". Open the extension man page, scan the header, done.

## Instance vs device extensions

There are two scopes:

* **Instance extensions** affect the `VkInstance` and what you can do *before* selecting a physical device. Enabled in `VkInstanceCreateInfo::ppEnabledExtensionNames` at `vkCreateInstance` time. Example: `VK_KHR_surface`, `VK_KHR_xcb_surface`, `VK_EXT_debug_utils`.
* **Device extensions** affect the `VkDevice` and the operations you can perform on a specific GPU. Enabled in `VkDeviceCreateInfo::ppEnabledExtensionNames` at `vkCreateDevice` time. Example: `VK_KHR_swapchain`, `VK_KHR_dynamic_rendering`.

The spec is unambiguous about which is which — every extension's man page says "Instance Extension" or "Device Extension" in its header. If you enable an instance extension in the device array (or vice versa), Vulkan returns `VK_ERROR_EXTENSION_NOT_PRESENT` at create-time. Validation will flag this clearly.

A rough rule of thumb: anything to do with the loader, debug messages, or surface creation is instance-level. Anything to do with the GPU's actual rendering, memory, or queues is device-level.

## How to enable an extension

Same pattern at both scopes. You build a `const char* const*` array of extension name strings and pass count + pointer:

```cpp
std::vector<const char*> required_device_extensions = {
    VK_KHR_SWAPCHAIN_EXTENSION_NAME,
};

VkDeviceCreateInfo dev_info{
    .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
    /// ... queue create info, features, ...
    .enabledExtensionCount = static_cast<uint32_t>(required_device_extensions.size()),
    .ppEnabledExtensionNames = required_device_extensions.data(),
};
```

The `VK_KHR_SWAPCHAIN_EXTENSION_NAME` macro is defined in `vulkan_core.h` and expands to the string `"VK_KHR_swapchain"`. Always use the macro — typos in the string literal would give a runtime error instead of a compile error.

Before enabling, you should **check that the extension is supported** on the physical device (for device extensions) or by the loader (for instance extensions):

```cpp
uint32_t ext_count = 0;
vkEnumerateDeviceExtensionProperties(phys, nullptr, &ext_count, nullptr);
std::vector<VkExtensionProperties> available(ext_count);
vkEnumerateDeviceExtensionProperties(phys, nullptr, &ext_count, available.data());
/// ^^^ The classic two-call enumerate pattern: first call gets the count
///     with a null buffer, second call fills the buffer.

// Check each required extension is in 'available'.
```

Then `vkCreateDevice` succeeds. If you skip the check and the extension isn't supported, `vkCreateDevice` fails with `VK_ERROR_EXTENSION_NOT_PRESENT`.

For some extensions you also need to check or enable a corresponding **physical device feature** — extensions can introduce optional features which themselves need to be opted into. The extension's man page documents which features it adds. (For example, `VK_KHR_dynamic_rendering` adds a `dynamicRendering` feature that must be enabled in `VkPhysicalDeviceVulkan13Features` or via the standalone feature struct.)

## What this project enables

As of the current substep:

**Instance extensions:**

* Whatever SDL2 reports via `SDL_Vulkan_GetInstanceExtensions` — typically `VK_KHR_surface` plus the platform-specific surface extension (`VK_KHR_xcb_surface` or `VK_KHR_wayland_surface` on Linux, `VK_KHR_win32_surface` on Windows). SDL handles the platform branching for us.
* `VK_EXT_debug_utils` — added when validation is enabled, used for the debug messenger.

**Device extensions:**

* `VK_KHR_SWAPCHAIN_EXTENSION_NAME` (literally `"VK_KHR_swapchain"`) — required to render to a window.

That's it. Three extensions total (the SDL set is two on Linux, one of them platform-specific). Everything else we're using — even features like dynamic uniform buffer descriptor types — is in the Vulkan 1.3 core API.

This minimalism is deliberate. Every extension we enable is something we need to remember when porting to a new platform, when debugging, when reviewing. Keep the list short.

## Reading an extension's man page

Each extension has a man page at `.../man/html/{ExtensionName}.html`. Examples:

* <https://registry.khronos.org/vulkan/specs/latest/man/html/VK_KHR_swapchain.html>
* <https://registry.khronos.org/vulkan/specs/latest/man/html/VK_EXT_debug_utils.html>
* <https://registry.khronos.org/vulkan/specs/latest/man/html/VK_KHR_dynamic_rendering.html>

Each page has:

* **Name** — extension name and one-line description.
* **Other Extension Metadata** — extension type (Instance/Device), API version that supersedes it (if promoted), required other extensions, deprecated-by (if obsoleted).
* **Description** — what the extension does, why it exists, the use case it solves.
* **Promoted to / Promoted from** — where it sits on the ladder.
* **New Object Types / Commands / Structures / Enums / Macros** — every new symbol the extension introduces. Each linked to its own man page.
* **Version History** — revision log.
* **Examples** — sometimes a code snippet showing the canonical use.

Skim the Description and New Commands sections to understand what the extension gives you. Open the linked symbol pages for the gritty details.

## The full extension list

<https://registry.khronos.org/vulkan/specs/latest/man/html/extensions.html> is the master list. It's organized as a table with columns for extension name, vendor, type (instance/device), promoted-to, etc. Sortable. When you encounter an extension name in someone else's code and don't know what it does, this is the page to grep.

The list is long — hundreds of entries — but most are vendor-specific or niche. The set you'll actually consider for a typical desktop renderer is maybe 15–20.

## Extensions and headers

Extension symbols are guarded by `#define` macros in `vulkan_core.h`. For example, `vkCmdBeginRenderingKHR` is only declared if `VK_KHR_dynamic_rendering` is in the headers' build, which it is in any modern SDK. The headers themselves don't gate at runtime; the runtime gate is whether the *driver* exposes the extension via `vkEnumerateDeviceExtensionProperties`.

A few extension functions are *not* exposed by the loader's static dispatch and must be fetched via `vkGetInstanceProcAddr` or `vkGetDeviceProcAddr`. `vkCreateDebugUtilsMessengerEXT` is the canonical example — it's an extension function, so the loader doesn't link it statically. You have to ask for it:

```cpp
auto create_messenger = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
    vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"));
```

More on this in the [headers and loader](headers-and-loader.md) chapter.

## When an extension isn't available

If your code needs an extension that isn't on a particular driver, you have three options:

1. **Refuse to run.** Print a clear error ("requires VK_KHR_dynamic_rendering"), exit cleanly. Acceptable for a small project; common in tutorials.
2. **Skip the extension, use a fallback.** "If dynamic rendering is available, use it; otherwise build render passes the old way." Maintains two code paths.
3. **Require a minimum Vulkan version that includes the feature in core.** "We require Vulkan 1.3, which makes dynamic rendering core, so the extension question is moot." Cleanest for a project targeting modern hardware. This is what this project does — we declare `VK_API_VERSION_1_3` in `VkApplicationInfo` and assume any driver that supports 1.3 supports everything 1.3 promoted.

The third option is the cleanest but cuts off older drivers. For desktop Linux in 2026, requiring Vulkan 1.3 is reasonable; for Android or Steam Deck, it might not be. The gpuinfo chapter covers how to research what's actually available on real hardware.

## A pitfall: enabling an extension without the corresponding feature

Some extensions add new physical device features that are *opt-in even after enabling the extension*. The classic example is `VK_KHR_dynamic_rendering`: enabling the extension makes `vkCmdBeginRenderingKHR` callable, but actually *using* it requires also setting `dynamicRendering = VK_TRUE` in the `VkPhysicalDeviceDynamicRenderingFeatures` struct chained into `VkDeviceCreateInfo::pNext`.

If you skip the feature enable, validation fires with a clear message at the first `vkCmdBeginRenderingKHR` call. The extension's man page lists which features it adds, and the feature struct's man page tells you which struct to chain.

This pattern — "enable the extension, also enable the feature it gates" — is common enough that you'll meet it within the first few extensions you adopt. The man page tells you; read it.

## Cross-references

* [Headers and loader](headers-and-loader.md) — how extension function pointers work.
* [VUIDs and validation](vuids-and-validation.md) — how to read the validation message when you enable an extension wrong.
* [Substep 2.1 — Instance and validation](../phase-2-vulkan-bringup/2.1-instance-and-validation.md) — where the instance extension list is built.
* [Substep 2.5 — Logical device and queues](../phase-2-vulkan-bringup/2.5-logical-device-and-queues.md) — where the device extension list is built.

## Current context

_Status: stable reference. Last reviewed 2026-05-25._

The extension landscape evolves with each Vulkan minor release (new core features promoted from extensions), but the *mechanism* described here — naming hierarchy, instance vs device scope, the enable-with-name-array pattern — has been stable since Vulkan 1.0. The project's enabled extension list grows slowly as substeps add features (e.g. shader debug printf may be added later); revisit when that happens.
