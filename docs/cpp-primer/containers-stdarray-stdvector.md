# `std::array` and `std::vector`

The two containers you need for Phase 0–3. Both behave like Python `list` from the user's perspective; the difference is *where their storage lives* and *how it grows*.

## ELI5

Picture two different ways to store cookies in your kitchen.

The first is a **muffin tin**: it has exactly 12 cups, the metal is rigid, and the tin sits right on your counter. You decided the size when you bought it. There's never any confusion about how many cookies you can fit (12), and grabbing any specific cup is instant because you know exactly where the tin is. That's `std::array<Cookie, 12>` — a fixed-size container whose storage lives right there, inline, wherever you put it.

The second is a **growing cookie jar** with elastic walls. You start with an empty jar. You drop in one cookie, then another, then another. Each time the jar gets full, it magically replaces itself with a bigger jar (twice as big) somewhere else on the counter, and quickly moves all the existing cookies into the new jar. You don't have to think about it — but if you'd handed someone a finger pointing at a specific cookie inside the jar, that pointer might now be aimed at empty counter where the jar *used to be*. That's `std::vector<Cookie>` — a dynamic, heap-stored, grows-as-needed container.

Both jars let you say "give me a raw line of cookies" with a `.data()` call — useful when you're handing them off to a recipe (a C library like Vulkan) that just wants "a flat row of cookies, here's how many." Python's `list` is most similar to `std::vector`, but Python lists are heterogeneous (you can put a string and an int in the same list); these C++ containers hold one type only, which is exactly the constraint that makes them fast and Vulkan-compatible.

When in doubt: if you know the size at compile time and it's small, use the muffin tin (`std::array`). If the size comes from somewhere at runtime (like "how many GPUs does this machine have"), use the cookie jar (`std::vector`).

```mermaid
flowchart TD
    Q{Do you know the<br/>size at compile time?}
    Q -- Yes, fixed --> Q2{Small and<br/>stack-friendly?}
    Q -- No, runtime --> V[std::vector&lt;T&gt;<br/>heap-backed, grows]
    Q2 -- Yes --> A[std::array&lt;T, N&gt;<br/>inline storage]
    Q2 -- No, huge --> V
    A --> Data[.data&#40;&#41; -&gt; T*<br/>for C APIs]
    V --> Data
```

## `std::array<T, N>` — fixed-size, stack-allocated

```cpp
#include <array>

std::array<Vertex, 3> kTriangleVertices = {{
    {.pos = {0.0f, -0.5f}, .color = {1.0f, 0.0f, 0.0f}},
    {.pos = {0.5f,  0.5f}, .color = {0.0f, 1.0f, 0.0f}},
    {.pos = {-0.5f, 0.5f}, .color = {0.0f, 0.0f, 1.0f}},
}};
/// ^^^ Note the double braces: outer for the array, inner for the
///     aggregate. C++20 *sometimes* lets you drop the inner pair; the
///     compiler will tell you when it can't.
```

* Size is part of the type: `std::array<int, 3>` and `std::array<int, 4>` are different types.
* Storage lives wherever the array does. As a local, it's on the stack; as a global / static, it's in the data segment; as a member, it's inline in the enclosing object.
* No allocation, no fragmentation, no `O(?)` growth surprises.
* `.size()` returns `N` (known at compile time).
* `.data()` returns a `T*` to the first element — exactly what C APIs want.

Use when you know the size at compile time and it's small.

## `std::vector<T>` — dynamic, heap-allocated

```cpp
#include <vector>

std::vector<VkImage> swapchain_images_;  // empty, no allocation yet
swapchain_images_.resize(actual_image_count);
vkGetSwapchainImagesKHR(device_, swapchain_, &actual_image_count,
                        swapchain_images_.data());
```

* Size is runtime, not part of the type: `std::vector<int>` is one type regardless of how many elements it holds.
* Storage lives on the heap. The vector itself (a small handle with `data`/`size`/`capacity` pointers) lives wherever you put it; the *backing array* is `new[]`'d behind the scenes.
* `.size()` is current count, `.capacity()` is allocated room. `push_back` grows capacity (typically doubling) when it overflows.
* `.data()` returns `T*` to the contiguous backing array — same as `std::array`, same C-API contract.
* Destructor frees the backing array. RAII.

Use for runtime-sized arrays.

## Python analogy

`std::vector<T>` is `list[T]` from a type-system standpoint *and* roughly from a performance standpoint (contiguous backing, amortized-O(1) append). The big difference is that `T` is fixed — you can't push a string into a `std::vector<int>`. That constraint is the price you pay for the contiguous-bytes layout that makes `.data()` usable from C.

`std::array<T, N>` has no clean Python equivalent. Closest is `tuple` (fixed size, fixed types) but `tuple` is heterogeneous; `std::array` is homogeneous.

## The two-call enumerate pattern

Vulkan's enumeration APIs all take this shape:

```cpp
uint32_t count = 0;
vkEnumerateXxx(handle, &count, nullptr);
/// ^^^ first call: pass nullptr for the array, get the count back via &count

std::vector<XxxThing> things(count);
vkEnumerateXxx(handle, &count, things.data());
/// ^^^ second call: now we know the size, allocate the vector, pass .data()
```

Pattern repeats everywhere:

* `vkEnumerateInstanceLayerProperties`
* `vkEnumeratePhysicalDevices`
* `vkEnumerateDeviceExtensionProperties`
* `vkGetPhysicalDeviceQueueFamilyProperties`
* `vkGetPhysicalDeviceSurfaceFormatsKHR`
* `vkGetSwapchainImagesKHR`

It's the Vulkan way of saying "you allocate, I'll fill." `std::vector` is the natural C++ container for the receiving end: `resize(count)` then `data()` to get a writable `T*`.

## When to use which

| Situation | Choice |
|---|---|
| 3 hardcoded triangle vertices | `std::array<Vertex, 3>` |
| 2 dynamic states for the pipeline | `std::array<VkDynamicState, 2>` (or a C array — both work) |
| Swapchain images (count known at runtime) | `std::vector<VkImage>` |
| Command buffers (count = kMaxFramesInFlight, known at compile time) | Could be `std::array<VkCommandBuffer, kMaxFramesInFlight>`. The codebase uses `std::vector` because `vkAllocateCommandBuffers` wants a `T*` and either works; `vector` is more flexible if `kMaxFramesInFlight` later becomes runtime-configurable. |
| Strings | `std::string`, not vector. |

The choice between `std::array` and `std::vector` for a compile-time-known size is partly stylistic. `std::array` is slightly faster (no heap allocation, no indirection) but slightly less convenient (you have to know the size when you declare it). For Phase 2, the codebase uses `std::vector` almost everywhere because the size often comes from Vulkan at runtime; the few `std::array` uses are for genuinely-static small arrays like vertices and dynamic-state lists.

## `.data()` is the bridge

Both `std::array` and `std::vector` expose `.data()`:

```cpp
std::vector<const char*> extensions(sdl_ext_count);
SDL_Vulkan_GetInstanceExtensions(window_, &sdl_ext_count, extensions.data());
                                                          ^^^^^^^^^^^^^^^^^
                                                          gives SDL a writable
                                                          char** to fill in
```

Without `.data()`, you'd have to write `&extensions[0]` (which is the same thing, but pointlessly more typing).

For *reading*, you use `.data()` the same way:

```cpp
vkCmdBindVertexBuffers(cmd, 0, 1, vertex_buffers, offsets);
                                  ^^^^^^^^^^^^^^  ^^^^^^^
                                  raw arrays here - VkBuffer[1] and VkDeviceSize[1]
```

When you have one element, sometimes a raw stack array (`VkBuffer vertex_buffers[] = {vertex_buffer_};`) is cleaner than constructing a `std::array<VkBuffer, 1>`. Both compile to identical code; pick whichever reads better.

## Initialization patterns

```cpp
// Default-initialize an empty vector (no allocation):
std::vector<VkImage> images;

// Pre-allocate but don't construct elements (works for trivial T):
std::vector<VkImage> images(count);
/// ^^^ images.size() == count, each element is VK_NULL_HANDLE (the default-init
///     value for the VkImage handle type).

// Reserve capacity without changing size (rare for our purposes):
std::vector<XX> xs;
xs.reserve(expected_count);
for (...) { xs.push_back(...); }

// Initializer list (for arrays of known small size):
std::array<VkDynamicState, 2> dyn_states = {
    VK_DYNAMIC_STATE_VIEWPORT,
    VK_DYNAMIC_STATE_SCISSOR,
};
```

## Common pitfalls

* **Iterator / pointer invalidation.** After a `push_back` that grows the vector, any previously held pointer / reference / iterator into the vector is *invalidated*. If Vulkan stored a pointer into your vector and you then `push_back`, the pointer dangles. (We don't do this in the renderer, but it's the #1 vector footgun.)
* **`std::vector<bool>` is a special-cased bit-packed thing.** Doesn't behave like other vectors. Avoid; use `std::vector<uint8_t>` or `std::array<bool, N>`.
* **Out-of-bounds access via `operator[]`.** No bounds check. Use `.at(i)` if you want a thrown exception on OOB. We use `[]` in performance-critical paths and trust ourselves; in non-perf code, `.at()` is fine.
* **Confusing `.size()` (`size_t`) with `int`.** `vector::size()` returns `size_t` (unsigned). Comparing to a negative int triggers signed/unsigned warnings; in loops, prefer `for (size_t i = 0; ...)` or range-for.

## Common idioms in the renderer

```cpp
// Range-for over a vector:
for (const auto &f : formats) {
  if (f.format == VK_FORMAT_B8G8R8A8_SRGB && ...) return f;
}

// Indexed for over a vector (when we need the index):
for (size_t i = 0; i < swapchain_images_.size(); ++i) {
  // create the image view for swapchain_images_[i]
}

// Indexed for over a fixed count:
for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) { ... }
```

`const auto &` is the standard "I want to look but not modify" range-for binding. `auto &` (no const) is "look and modify." `auto` alone (no `&`) is "copy each element," which is rarely what you want for non-trivial T.

## Cross-references

* [References and ownership](references-and-ownership.md) — `&` in range-for vs the `&` reference type.
* [Designated initializers](designated-initializers.md) — the `{{ ... }}` double-brace syntax for `std::array`.

## Exercises

1. The codebase uses `std::vector<VkCommandBuffer>` for `command_buffers_`. Convert it to `std::array<VkCommandBuffer, kMaxFramesInFlight>`. What lines change? What stays the same?
2. Read `pick_physical_device`. There's a `std::vector<VkPhysicalDevice> devices(count);` followed by an enumerate call. What happens if the GPU count is 0?
3. The two-call enumerate pattern wastes one call if you have an upper-bound on the count. Find a place in the renderer where that's true and could be replaced by a single-call form with a `std::array` of fixed size. (Hint: there isn't one in current code — explain why not.)

## Current context

_As of 2026-05-24._

Where this shows up in the live codebase:

`std::array<T, N>` — compile-time-fixed:

- `src/render/renderer.cpp:60-64` — `kTriangleVertices` (`std::array<Vertex, 3>`), the hardcoded triangle geometry.
- `src/render/renderer.cpp:66` — `kTriangleIndices` (`std::array<uint16_t, 3>`).
- `src/render/renderer.cpp:39-51` — `Vertex::attribute_descriptions()` returns `std::array<VkVertexInputAttributeDescription, 2>`.

`std::vector<T>` — runtime-sized members on `Renderer`:

- `src/render/renderer.hpp:80` — `swapchain_images_` (count chosen by the driver during `create_swapchain`).
- `src/render/renderer.hpp:83` — `swapchain_image_views_` (one per swapchain image).
- `src/render/renderer.hpp:90` — `swapchain_framebuffers_` (one per swapchain image).
- `src/render/renderer.hpp:93` — `command_buffers_` (sized to `kMaxFramesInFlight`).
- `src/render/renderer.hpp:99-101` — `uniform_buffers_`, `uniform_buffers_memory_`, `uniform_buffers_mapped_` (one per frame-in-flight).
- `src/render/renderer.hpp:103` — `descriptor_sets_` (one per frame-in-flight).
- `src/render/renderer.hpp:105-107` — `image_available_semaphores_`, `render_finished_semaphores_`, `in_flight_fences_` (the latter is sized per-swapchain-image; see the 2.11 fix in `ROADMAP.md`).
- `src/render/renderer.hpp:111-113` — `required_device_extensions_` (a tiny `std::vector<const char *>` populated at member-init time).

The two-call enumerate pattern:

- `src/render/renderer.cpp:82-92, 103-126, 128-147, 477-510, 597-601` — `layer_supported`, `find_queue_families`, `device_supports_extensions`, `pick_physical_device`, `create_swapchain` all use `vkEnumerate*` / `vkGet*` with the count-first-then-data shape into a `std::vector`.

Notes:
- `command_buffers_` is `std::vector` even though `kMaxFramesInFlight` is `static constexpr`; `std::array` would also work. The chapter's table calls this out — current style is to keep it `vector` because `vkAllocateCommandBuffers` takes a `T*` and either container's `.data()` satisfies it.
