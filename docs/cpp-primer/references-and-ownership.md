# References and ownership

In Python, every name binds to a reference and the GC sorts ownership out. In C++, the difference between `T`, `T&`, `const T&`, `T*`, and `const T*` is *the* expressive vocabulary for who-owns-what and what-you're-allowed-to-do.

This chapter is the short version. We cover only what shows up in the renderer.

## ELI5

Think about lending out a book from your shelf. There are a few different *ways* you can hand it over, and each says something different about your relationship with that book:

- You can **photocopy** the whole book and give the copy away. Now there are two books. The other person can scribble in theirs; yours is untouched. (That's pass-by-value, `T`.)
- You can hand them the **actual book** and say "you can read or write in it, but it's still mine and I want it back." They can't pretend the book doesn't exist, and they can't swap your book for a different one. (That's a reference, `T&`.)
- Same as above but you add "...and please don't write in it." (That's a `const` reference, `const T&`.)
- You can hand them a **sticky note with the book's shelf location** instead of the book itself. They can go look at the book, write in it, or stick the note onto a *different* book's location. The note might also be blank — pointing at nothing. (That's a pointer, `T*`.)
- Same as above but you tell them "don't modify whatever this note points to." (That's `const T*`.)

The other big idea is *ownership* — which is just "whose job is it to throw the book away when we're done?" In Python, the librarian (garbage collector) handles all of this; you never think about it. In C++, it's a strict convention that the programmer decides and enforces. For this project, the rule is simple: the `Renderer` object owns every Vulkan handle it creates. When somebody else's code receives a window pointer from SDL, the renderer is *borrowing* — SDL still owns the window and will eventually throw it away, not the renderer.

Getting these distinctions right is most of what makes C++ memory-safe in practice. Most C++ crashes you hear about are someone borrowing a book that's already been thrown away (use-after-free), or two people both throwing away the same book (double-free).

```mermaid
classDiagram
    class Book {
        +contents
    }
    class Copy {
        T value
        owns own copy
    }
    class Reference {
        T& alias
        borrows, cannot be null
    }
    class ConstRef {
        const T& alias
        borrows read-only
    }
    class Pointer {
        T* address
        borrows, may be null
        can point elsewhere
    }
    Copy ..> Book : duplicates
    Reference ..> Book : aliases
    ConstRef ..> Book : aliases read-only
    Pointer ..> Book : addresses (or null)
```

## The five forms

| Form | Reading | Mutable? | Owns? | Reseats? | Nullable? |
|---|---|---|---|---|---|
| `T` | value (copy) | yes | yes | n/a | no |
| `T&` | mutable reference | yes | no | no | no |
| `const T&` | read-only reference | no | no | no | no |
| `T*` | mutable pointer | yes | maybe | yes | yes |
| `const T*` | read-only pointer | no | maybe | yes | yes |

"Reseats" means "can be rebound to a different object." References can't; pointers can. "Nullable" means "can be null."

### Examples from the renderer

```cpp
// Pass-by-value: a copy. Useful for primitives and small structs.
VkResult vkAcquireNextImageKHR(VkDevice device, /// VkDevice is an opaque handle (a pointer-sized integer);
                                                 /// passing by value is cheap.
                               VkSwapchainKHR swapchain,
                               uint64_t timeout,
                               VkSemaphore semaphore,
                               VkFence fence,
                               uint32_t* pImageIndex);
                                /// ^^^ pointer for OUT param. Vulkan style:
                                ///     prefix p for pointer.

// Reference: like a pointer with no syntax overhead, can't be null, can't be reseated.
void Renderer::create_buffer(VkDeviceSize size,
                             VkBufferUsageFlags usage,
                             VkMemoryPropertyFlags properties,
                             VkBuffer &buffer,        /// out-parameter by reference
                             VkDeviceMemory &memory); /// out-parameter by reference
```

In `create_buffer`, the trailing `VkBuffer &buffer` is the C++ way to write an out-parameter when you don't want to pay for the syntactic cost of passing a pointer. Inside the function, `buffer = ...;` assigns to the caller's variable. Equivalent to Python's "function returns a tuple and the caller unpacks" but with no allocation.

You could also use a single pointer parameter like the Vulkan C API does:

```cpp
// hypothetical
void create_buffer(..., VkBuffer *out_buffer, VkDeviceMemory *out_memory);
```

The reference form is preferred in C++ because:

1. The caller's syntax is cleaner: `create_buffer(..., buffer, memory)` instead of `create_buffer(..., &buffer, &memory)`.
2. It can't be null, so the function body doesn't need to defend against it.

The pointer form is preferred at C-API boundaries (Vulkan, SDL, the standard library's C bits) because C has no references.

## Const correctness in one paragraph

`const T&` is "I promise not to modify this." `const T*` is "I promise not to modify what this points at." `T* const` is "this pointer itself is const, but the pointee isn't." `const T* const` is both.

You'll see `const std::vector<char>& code` in `create_shader_module`:

```cpp
VkShaderModule create_shader_module(VkDevice device,
                                    const std::vector<char> &code);
```

Three things in one parameter:

1. **`const`** — `create_shader_module` will not modify the vector.
2. **`&`** — pass by reference (no copy of the potentially-large vector).
3. **`std::vector<char>`** — the type itself.

`const T&` for non-trivial inputs is the C++ idiom: it pays the cost of a single indirection (a pointer-sized hidden parameter) instead of copying the whole object, and the `const` documents intent both for humans and for the compiler.

## "Owns" in practice

C++ has no language-level notion of ownership. Ownership is a *convention* that the programmer enforces.

For the renderer, the conventions in use:

| Owner | Owned thing | How it cleans up |
|---|---|---|
| `Renderer` | All `VkInstance` / `VkDevice` / `VkBuffer` / etc. handles | `shutdown()` calls the matching `vkDestroy*` for each, in reverse order. |
| Vulkan itself | Images inside a swapchain | Destroyed automatically when the swapchain is destroyed. We don't `vkDestroyImage` swapchain images — we *do* destroy our `VkImageView`s that wrap them. |
| Vulkan itself | Queues belonging to a device | Destroyed with the device. No explicit destroy call. |
| `std::vector` | Its heap storage | Destructor frees memory automatically. RAII. |

The Renderer is the *single* owner of every Vulkan handle in this codebase. Nothing else holds a copy. Pointers passed *into* the Renderer (like `SDL_Window *window`) are *borrowed*: SDL still owns the window, the Renderer holds a non-owning reference to it for the duration of `init` → `shutdown`.

```mermaid
flowchart LR
    SDL[SDL library] -- owns --> Window[SDL_Window]
    Window -. borrowed by .-> Renderer
    Renderer -- owns --> Instance[VkInstance]
    Renderer -- owns --> Device[VkDevice]
    Renderer -- owns --> Swapchain[VkSwapchainKHR]
    Renderer -- owns --> Buffers[VkBuffer, VkDeviceMemory, ...]
    Device -- owns internally --> Queue[VkQueue]
    Swapchain -- owns internally --> Images[VkImage]
```

We document borrowed-pointer parameters by convention: a function parameter `SDL_Window *window` is borrowed; if it ever became an owning transfer, we'd typically use `std::unique_ptr<SDL_Window, void(*)(SDL_Window*)>` to make ownership explicit.

## What you avoid in Vulkan code

* **`new` / `delete` directly.** We never `new` a Vulkan handle. `vkCreate*` and `vkAllocate*` are the allocation API.
* **`std::shared_ptr<VkBuffer>`.** Vulkan handles aren't pointers in the language-level sense (on 64-bit, they're typedef'd to opaque uint64_t-like things). Wrapping them in shared_ptr doesn't make sense; an RAII wrapper class would, but we don't write one for now.
* **Raw `T*` for owning purposes.** If a function returns a pointer that the caller has to `delete` later, that's a smell. The renderer doesn't do this.

## Passing structs into Vulkan

Vulkan takes most structs by **const pointer**:

```cpp
VkResult vkCreateBuffer(VkDevice                     device,
                        const VkBufferCreateInfo*    pCreateInfo,
                        const VkAllocationCallbacks* pAllocator,
                        VkBuffer*                    pBuffer);
```

So we always pass `&buf_info` after constructing it locally:

```cpp
VkBufferCreateInfo buf_info{
    .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
    .size = size,
    .usage = usage,
    .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
};
if (vkCreateBuffer(device_, &buf_info, nullptr, &buffer) != VK_SUCCESS) { ... }
```

Pattern: build a struct on the stack with designated initializers, pass its address to Vulkan, let it go out of scope after the call. Vulkan reads the struct synchronously during the call; it never holds the pointer afterwards. (There are edge cases where Vulkan does retain pointers across calls — `pNext` chains for some objects — but the create-info structs themselves are always one-shot.)

## Common pitfalls

* **Returning a reference to a local.** Compile-time warning in modern compilers, undefined behavior at runtime. Don't do `T& foo() { T x; return x; }`.
* **Storing a reference to a temporary.** `const T& x = some_function_returning_T();` is fine — the temporary is lifetime-extended to match the reference. But `const T& x = some_function_returning_T_pointer();` and then storing `x` somewhere outliving the call site is a use-after-free.
* **Confusing `T*` with `T&`.** A common Python-to-C++ stumble: thinking `T*` is somehow more powerful than `T&`. They're roughly equivalent at the machine level. Use `T&` when you can (no null, no reseat), `T*` when you must (C APIs, nullable, reseatable).
* **Forgetting `const` on a parameter you don't modify.** Compiles fine, but loses documentation value and may prevent callers from passing `const` data.

## Cross-references

* [RAII](raii.md) — how ownership pairs with lifetime.
* [Containers](containers-stdarray-stdvector.md) — `std::vector` is an owning container; understanding that solidifies the ownership concept.
* [Substep 3.1 — Host-visible vertex buffer](../phase-3-3d-primitives-and-camera/3.1-host-visible-vertex-buffer.md) — first time `create_buffer(..., VkBuffer &buffer, VkDeviceMemory &memory)` is used.

## Exercises

1. Why does `create_buffer` use `VkBuffer &buffer` for the out-parameter instead of returning a `std::pair<VkBuffer, VkDeviceMemory>` by value?
2. What changes if we declare `Renderer::draw_frame() const`? Why is it not const? (Hint: think about what it modifies.)
3. Add a `const` qualifier to a parameter in `create_image_views` and see if the function still compiles. Which parameters can become `const` without changing behavior?

## Current context

_As of 2026-05-24._

Where this shows up in the live codebase — Vulkan handle ownership map inside `Renderer`:

- `src/render/renderer.hpp:18-19` — `Renderer(const Renderer &) = delete;` / `Renderer &operator=(const Renderer &) = delete;` enforce single ownership at the type level.
- `src/render/renderer.hpp:61` — `SDL_Window *window_` is *borrowed* (SDL owns it; main.cpp creates/destroys it; `Renderer` just keeps the pointer for the lifetime of `init` → `shutdown`).
- `src/render/renderer.hpp:62-63` — `Renderer` owns `instance_` and `debug_messenger_` (top of the dependency tree).
- `src/render/renderer.hpp:65-66` — `instance_` owns `surface_` (destroyed via `vkDestroySurfaceKHR(instance_, ...)`) and exposes `physical_device_` (not destroyed — physical devices are not owned).
- `src/render/renderer.hpp:73-75` — `device_` owns `graphics_queue_` / `present_queue_` (queues are destroyed automatically with the device — no explicit destroy).
- `src/render/renderer.hpp:79-83` — `swapchain_` owns the `VkImage`s in `swapchain_images_` (we never `vkDestroyImage` them); we *do* own the `swapchain_image_views_` that wrap them.
- `src/render/renderer.hpp:48-51` — `create_buffer(..., VkBuffer &buffer, VkDeviceMemory &memory)` and `copy_buffer(...)` use the reference-out-parameter idiom.
- `src/render/renderer.cpp:283-364` — `shutdown()` honors the ownership tree by destroying children before parents (queues/images are skipped because their owner cleans them up).

Notes:
- `Renderer` is non-movable today; the moment we want to hand it around (Phase 5+), we'll need either move support or `std::unique_ptr<Renderer>`.
