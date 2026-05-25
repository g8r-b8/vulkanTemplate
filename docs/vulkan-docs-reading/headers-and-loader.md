# Headers and loader

When you `#include <vulkan/vulkan.h>` and link against `vulkan`, you're consuming two distinct pieces of software:

1. **The headers** — `vulkan.h`, `vulkan_core.h`, the platform-specific `vulkan_xcb.h` / `vulkan_wayland.h` / `vulkan_win32.h`, etc. These declare every Vulkan type, function, and constant. They're install-time files; nothing runs from them. They ship with the Vulkan SDK or your distro's `vulkan-headers` package.
2. **The loader** — `libvulkan.so.1` on Linux, `vulkan-1.dll` on Windows, `libvulkan.dylib` on macOS (via MoltenVK). A small shared library that dispatches your `vk*` calls to the actual GPU driver(s) installed on the system. It's installed with the GPU driver or as a separate package (`vulkan-icd-loader` on Arch).

These two pieces and one less-obvious third piece — the source-of-truth XML registry — make up the Vulkan "front matter" you interact with at the C/C++ level. This chapter walks through each, plus the wrinkle about instance-level vs device-level function pointers that bites everyone exactly once.

## ELI5

Imagine you want to talk to a foreign embassy. You don't walk into the embassy directly — you go through a switchboard that knows which building each embassy is in. You always dial the same switchboard number; the switchboard routes your call to the right embassy based on what country you ask for.

The switchboard is the **loader** — `libvulkan.so.1`. You link against it. When you call `vkCreateInstance`, you're really calling the loader, which figures out which GPU drivers are installed (each one is a registered "embassy") and forwards the call to the right one.

The phone book of names and extension numbers is the **headers** — `vulkan.h`. Hardcoded list of who exists. Compile-time.

The phone book itself isn't typed by hand — it's generated from a master spreadsheet (`vk.xml`) that the standards body maintains. That spreadsheet is the **registry**. Changes to it propagate to every phone book the embassies print.

And the trick that bites everyone: some of the embassies (extensions) are too new or too obscure to be listed in the main switchboard's directory. For those, you have to first ask the switchboard "do you have a number for this embassy?" — that's `vkGetInstanceProcAddr` — and then dial what it gives back. Direct lookup.

## The headers

A typical Vulkan SDK includes (on Linux, under `/usr/include/vulkan/`):

```
vulkan.h               // the umbrella include; pulls in vulkan_core.h + platform headers
vulkan_core.h          // every core type, function, struct, enum, every KHR/EXT in the registry
vulkan_xcb.h           // VK_KHR_xcb_surface platform glue
vulkan_wayland.h       // VK_KHR_wayland_surface platform glue
vulkan_xlib.h          // VK_KHR_xlib_surface platform glue
vulkan_win32.h         // Windows surface glue (no-op on Linux)
vulkan_android.h       // Android glue
vulkan_metal.h         // Metal/MoltenVK glue
vulkan_video_codec_*.h // video extension headers
vk_platform.h          // VKAPI_CALL / VKAPI_PTR macros, integer typedefs
```

The pattern: include `<vulkan/vulkan.h>` and the right platform header gets pulled in based on which `VK_USE_PLATFORM_*` macro you define. For Linux, you might set `VK_USE_PLATFORM_XCB_KHR` before including, and `vulkan_xcb.h` will be included automatically. In this project, SDL2 handles platform branching for us — we don't define any `VK_USE_PLATFORM_*` macros because SDL provides the surface and we never call the platform-specific Vulkan surface functions directly.

The headers are large — `vulkan_core.h` alone is around 25,000 lines as of Vulkan 1.4 — but they're machine-generated and they parse fast. Most editors and IDEs handle them without breaking a sweat.

`vk_platform.h` is the tiny header that defines:

* `VKAPI_CALL` / `VKAPI_PTR` / `VKAPI_ATTR` — calling-convention macros (on Windows they expand to `__stdcall`; on Linux they're no-ops). You'll see them on the `debug_callback` signature.
* `VkBool32` — typedef for `uint32_t` (not `bool`!). `VK_TRUE` = 1, `VK_FALSE` = 0.
* Platform integer typedefs.

## The registry: `vk.xml`

The single source of truth for the Vulkan API is an XML file called `vk.xml`, hosted at:

<https://github.com/KhronosGroup/Vulkan-Headers/tree/main/registry>

(Specifically the file `registry/vk.xml`.)

This file is the data model from which everything else is generated:

* `vulkan_core.h` — generated from the XML by Khronos's generator script.
* The man pages — generated.
* The spec PDF / HTML — generated.
* The validation layer source code — generated (the layer reads the XML to know what to validate).
* `vulkan-hpp` (the C++ wrapper headers) — generated.

The XML is human-readable. If you ever wonder "is `VkBufferUsageFlagBits` the same in 1.2 and 1.3?", you can `git log` the XML in the Vulkan-Headers repo to see exactly when and how each enum entry was added. If you ever want to write your own Vulkan bindings (in Rust, Go, Python, whatever), `vk.xml` is your input.

For day-to-day development you'll never touch the XML directly. But knowing it exists explains why the headers, the man pages, the spec, and the validator are always in lockstep — they're all rendered from the same source. If you suspect a discrepancy between two of them, look at the XML and you'll find the truth.

## The loader

`libvulkan.so.1` (Linux) or `vulkan-1.dll` (Windows) is a small shared library that sits between your app and the GPU driver. Its job:

1. At process startup, enumerate the installed Vulkan drivers (called **ICDs** — Installable Client Drivers). Each ICD is itself a shared library, registered with the loader via a JSON manifest in a well-known directory (`/usr/share/vulkan/icd.d/` on Linux, the registry on Windows).
2. When your app calls `vkCreateInstance`, the loader forwards to each ICD's `vkCreateInstance` and aggregates the results into a single `VkInstance` handle that knows about all drivers.
3. When your app calls `vkEnumeratePhysicalDevices`, the loader returns the union of physical devices reported by all ICDs.
4. When your app calls any other `vk*` function, the loader dispatches to the right ICD based on the handle you passed (e.g. `vkCreateBuffer(device, ...)` — the loader looks up which ICD owns `device` and forwards to its `vkCreateBuffer`).
5. For functions involving `VkInstance` only (no device handle), the loader either handles them itself or fans out to all ICDs.

The loader also handles layers — including the validation layer. When you enable `VK_LAYER_KHRONOS_validation` at `vkCreateInstance`, the loader inserts the validation layer's library into the dispatch chain between your app and the driver. Subsequent `vk*` calls go App → Loader → Validation Layer → Driver. The layer can inspect, log, or modify each call before passing it on.

Visualization, mirroring the diagram in the [validation layers chapter](../vulkan-primer/validation-layers.md):

```
your app
   |
   v
libvulkan.so.1 (loader)
   |
   v
VK_LAYER_KHRONOS_validation  (optional, enabled in debug builds)
   |
   v
ICD: radeon_icd.x86_64.so   (or nvidia_icd.so, intel_icd.x86_64.so, etc.)
   |
   v
GPU
```

On a typical Linux desktop you'll have one or two ICDs installed (RADV for AMD, NVIDIA's proprietary blob for NVIDIA, ANV/Intel for Intel iGPUs, AMDVLK as the AMD-shipped AMD driver alternative). The loader sees all of them and your `vkEnumeratePhysicalDevices` will return GPUs from each.

## Where the loader lives

* **Arch Linux**: `pacman -S vulkan-icd-loader` installs the loader; `pacman -S vulkan-radeon` installs RADV; `pacman -S vulkan-validation-layers` installs the validator layer.
* **Ubuntu**: `apt install libvulkan1` for the loader, plus driver-specific packages.
* **Windows**: the loader is `vulkan-1.dll` and is installed by the GPU driver (NVIDIA, AMD, Intel all bundle it). The Vulkan SDK installer also drops a copy.
* **macOS**: there's no native loader; you use MoltenVK which translates Vulkan calls to Metal. The MoltenVK SDK provides a loader and an ICD that wraps Metal.

The loader version doesn't have to match the driver's Vulkan version — the loader is generally backward and forward compatible within the Vulkan major version. You can run an app built against Vulkan 1.3 headers with a loader from the 1.2 era, *as long as* you don't actually call 1.3-only functions. The reverse (1.2 app, 1.3 loader) works trivially.

## Instance-level vs device-level function pointers

The loader implements every `vk*` function as a thin dispatch stub. Most of them you just call as if they were ordinary C functions — the loader's symbol is exported by `libvulkan.so.1`, the linker links it in, and at runtime the dispatch happens transparently.

But for **extension functions**, the situation is different. Extension functions exist in the headers (so you can write code that calls them) but the loader doesn't *export* them as dispatchable symbols by default — because extensions may or may not be present on the actual driver. If the loader exported them and you called `vkCreateDebugUtilsMessengerEXT` without enabling `VK_EXT_debug_utils`, you'd get an undefined-behavior or no-op result with no clear error.

Instead, you fetch extension function pointers explicitly via two loader functions:

* **`vkGetInstanceProcAddr(instance, name)`** — returns a function pointer for `name`. Use this for *instance-level* extension functions (those that don't take a `VkDevice` as their first parameter, or that operate on the instance itself).
* **`vkGetDeviceProcAddr(device, name)`** — returns a function pointer for `name`. Use this for *device-level* extension functions, when you have a `VkDevice` available. The returned pointer is *specialized to that device* and skips the loader's per-call dispatch overhead.

Example (this is what we do in the project for the debug messenger):

```cpp
auto create_messenger = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
    vkGetInstanceProcAddr(instance_, "vkCreateDebugUtilsMessengerEXT"));
if (create_messenger == nullptr) {
  throw std::runtime_error("VK_EXT_debug_utils not available");
}
VkResult result = create_messenger(instance_, &create_info, nullptr, &debug_messenger_);
```

The `PFN_` prefix names a function pointer type — `PFN_vkCreateDebugUtilsMessengerEXT` is the typedef for "pointer to a function with the same signature as `vkCreateDebugUtilsMessengerEXT`." Defined in `vulkan_core.h`.

Why this split? Performance. Device-level functions are called millions of times per frame (`vkCmdDraw`, `vkCmdBindPipeline`, etc.). If every call went through the loader's "which ICD owns this device?" lookup, it'd be a measurable overhead. By fetching the function pointer once via `vkGetDeviceProcAddr`, the loader returns a pointer that calls the ICD directly — no per-call dispatch.

For core (non-extension) functions, you don't have to do this — the loader handles dispatch invisibly. But for any extension function, especially the debug messenger and any future texture-format or descriptor-indexing extension, you must fetch via `Get*ProcAddr`.

The pitfall everyone hits: trying to call an extension function directly (because the *header* declares it as if it were a normal function) and getting a link error or a runtime null-pointer crash. The header declaration is there so your code compiles; the runtime resolution is on you.

**Practical rule**: if the function name ends in `EXT`, `KHR`, `NV`, or any vendor suffix, fetch it via `vkGetInstanceProcAddr` or `vkGetDeviceProcAddr` before the first call. The man page tells you which scope.

(For extensions that get promoted to core in a later Vulkan version — like `vkCmdBeginRenderingKHR` becoming `vkCmdBeginRendering` in 1.3 — the core-named function *is* statically linked by the loader, so you can call it directly. Only the suffixed extension form needs `Get*ProcAddr`.)

## Validation layer placement

To re-emphasize the architecture (also in the [validation layers chapter](../vulkan-primer/validation-layers.md)): the validation layer is *not* part of the loader. It's a separate shared library (`libVkLayer_khronos_validation.so` on Linux) that the loader inserts into the dispatch chain when you request it at `vkCreateInstance` time via `ppEnabledLayerNames`. The layer reads a JSON manifest in `/usr/share/vulkan/explicit_layer.d/` to register itself with the loader.

So when validation is on:

```
App → Loader → Validation Layer → ICD → GPU
```

When validation is off (release builds):

```
App → Loader → ICD → GPU
```

The chain is built once at `vkCreateInstance` and stays the same for the instance's lifetime. You can't dynamically enable validation mid-run.

## Finding installed ICDs

If you're debugging "why doesn't my GPU show up?", check the ICD manifests:

```
ls /usr/share/vulkan/icd.d/
```

Each `.json` file there is a manifest pointing at one ICD library. Typical contents on an AMD+NVIDIA system:

```
radeon_icd.x86_64.json     # RADV (Mesa)
amd_icd.x86_64.json        # AMDVLK (AMD's open-source alternative)
nvidia_icd.json            # NVIDIA proprietary
intel_icd.x86_64.json      # ANV (Mesa Intel)
```

The Vulkan loader reads these at startup, loads the libraries they point at, and queries each for its physical devices. If a GPU isn't showing up in `vkEnumeratePhysicalDevices`, the ICD for it isn't installed or its manifest is missing.

The `VK_ICD_FILENAMES` and `VK_LOADER_DRIVERS_SELECT` environment variables let you override which ICDs the loader uses — useful for testing on a specific driver or excluding a driver that's misbehaving.

## Headers ship ahead of drivers

The Vulkan-Headers repository tracks the spec and updates within days of each spec release. Driver vendors update on their own cadence, often a few weeks or months behind. So you can `#include` a Vulkan 1.5 header before any driver supports 1.5.

This is fine for the most part — the headers just declare types and functions; they don't depend on a specific runtime. But if you accidentally call a function that exists in the headers but isn't implemented in your driver, the loader returns a function pointer that's null (for extensions) or the driver returns `VK_ERROR_INCOMPATIBLE_DRIVER` (for instance creation with too-new an `apiVersion`).

The fix is to declare a conservative `apiVersion` in `VkApplicationInfo` and not use any function whose extension or core version isn't supported by your target driver minimum. This project declares `VK_API_VERSION_1_3` and uses 1.3 features only.

## A short summary table

| Piece | What it is | Where it lives | When you interact |
|---|---|---|---|
| `vk.xml` | Source-of-truth XML for the entire API. | <https://github.com/KhronosGroup/Vulkan-Headers/tree/main/registry> | Almost never (only when writing bindings). |
| Headers (`vulkan.h` etc.) | Generated C declarations. | `/usr/include/vulkan/` | Every file that uses Vulkan. |
| Loader (`libvulkan.so.1`) | Dispatch library. | `/usr/lib/libvulkan.so.1` (Linux) | Linked at build time; called at runtime via every `vk*` call. |
| Validation layer | Spec-compliance checker. | `/usr/lib/libVkLayer_khronos_validation.so` | Enabled at `vkCreateInstance` in debug builds. |
| ICDs (drivers) | The actual driver libraries. | `/usr/lib/libvulkan_radeon.so` etc., manifested under `/usr/share/vulkan/icd.d/` | Indirectly through the loader. |
| `vkGetInstanceProcAddr` / `vkGetDeviceProcAddr` | Function-pointer fetch for extension functions. | Exported by the loader. | Once per extension function, before first call. |

## Cross-references

* [Extensions](extensions.md) — why some functions need `Get*ProcAddr`.
* [Validation layers (primer)](../vulkan-primer/validation-layers.md) — how the layer slots into the loader dispatch.
* [Spec anatomy](spec-anatomy.md) — Chapter 3 (Initialization) is the spec's coverage of the loader and instance creation.

## Current context

_Status: stable reference. Last reviewed 2026-05-25._

The loader architecture and the headers/registry split have been stable since Vulkan 1.0. The `vkGet*ProcAddr` rule, the ICD manifest format, and the validation layer's positioning in the dispatch chain haven't changed materially. Updates to this chapter would only be triggered by Khronos restructuring the loader (unlikely) or by us adopting `vulkan-hpp` for the C++ wrapper headers (a Phase 4+ consideration, not currently planned).
