# RAII — resource lifetimes by scope

## The one-sentence version

**RAII** stands for *Resource Acquisition Is Initialization*: when an object is constructed, it grabs a resource; when it goes out of scope, the destructor releases it. That's it. Everything else in this chapter is consequences.

## ELI5

Imagine renting a hotel room. When you check in, the front desk hands you a keycard — that's *construction*: you "acquired" the room as part of getting the keycard. When you leave, the moment you cross the threshold on your way out, the room is automatically released back to the hotel. You don't have to remember to "close the room" or "give back the air conditioning"; the act of leaving *is* the release.

Now imagine the opposite hotel: you check in, but checking out is your problem. If you forget, the room stays "yours" forever — nobody else can use it, and the bill keeps running. If a fire alarm goes off and you sprint out, you'd better remember to come back later and formally release every towel, the TV, the minibar, and the room itself, in the exact reverse order you used them. Miss one and something breaks. That's what programming without RAII feels like.

C++ is the first kind of hotel. When you create an object (a file, a network socket, a chunk of graphics memory), it grabs the resource. When that object's "scope" ends — usually the closing `}` of a function or block — the destructor runs automatically and releases the resource. Even if something explodes in the middle (an exception, an early return), the cleanup still happens. The closing brace is the threshold; crossing it triggers checkout.

This single idea is why C++ programs can be both fast (no garbage collector pausing things) and safe (no forgotten cleanup). It's also why the renderer's `Renderer` class has a destructor that calls `shutdown()` — when the renderer goes out of scope at the end of `main`, all the Vulkan handles get released in reverse order, guaranteed, no matter how the program exits.

```mermaid
stateDiagram-v2
    [*] --> Constructed: object declared<br/>(constructor acquires resource)
    Constructed --> InUse: scope active
    InUse --> Destroyed: scope ends (})<br/>OR exception unwinds<br/>(destructor releases resource)
    Destroyed --> [*]
```

## Python analogy (and where it fails)

In Python you handle resource cleanup with `with`:

```python
with open("foo.txt") as f:
    data = f.read()
# f is closed here, regardless of whether read() raised.
```

The `with` block is *explicit* — you write it everywhere a file is used. If you forget the `with`, the file's `__del__` *may* close it during GC, eventually, on CPython, if nothing else holds a reference. Other Python runtimes (PyPy, Jython) may delay arbitrarily long.

In C++ with RAII, the equivalent is:

```cpp
{
    std::ifstream f("foo.txt");
    std::string data{std::istreambuf_iterator<char>(f), {}};
}
// f's destructor ran at } - file is closed deterministically.
```

No `with` needed. The destructor runs at the closing `}` of the scope, deterministically, even if an exception propagates through. C++'s closing brace **is** the `with`-block exit, for every object declared in that scope.

The analogy fails when you have an object that needs to outlive the scope it was created in — Python uses references everywhere and lets the GC sort it out; C++ requires you to think about ownership transfer (move semantics) or shared ownership (`std::shared_ptr`).

## Why this matters for Vulkan

Vulkan hands you a pile of handles (`VkInstance`, `VkDevice`, `VkBuffer`, `VkSemaphore`, ...) and demands you call the matching `vkDestroyXxx` for every `vkCreateXxx`, in reverse-dependency order, before the program exits. Forgetting one is a leak; calling destroy on a still-in-use object is undefined behavior; calling destroy on something that depends on something already destroyed is undefined behavior.

There are two ways to manage this:

1. **Manual matching in `init()` / `shutdown()`** — what `vkt::Renderer` does. Every `vkCreateXxx` in `init()` has a matching `vkDestroyXxx` in `shutdown()`, in reverse order. The `Renderer` *destructor* calls `shutdown()`, so even if `main` throws, the renderer cleans up.
2. **One RAII wrapper per Vulkan handle** — what production engines do (often with VMA + `vk::raii` or custom wrappers). Every handle is owned by a small RAII class whose destructor releases it. Order is enforced by member-declaration order.

We pick option 1 for the project because option 2 means writing a lot of boilerplate before drawing a triangle. The *class* `Renderer` is still RAII — its destructor is the cleanup point — but the *members* are raw Vulkan handles, not individually-owned RAII wrappers.

## The Renderer pattern, in one block

```cpp
class Renderer {
public:
  Renderer() = default;
  ~Renderer();
  /// ^^^ Destructor declared but not `= default` - we'll define it explicitly
  ///     in the .cpp because it calls shutdown(), and we want the
  ///     destruction order to be visible there.

  Renderer(const Renderer &) = delete;
  Renderer &operator=(const Renderer &) = delete;
  /// ^^^ Non-copyable. Vulkan handles are owned references; copying the
  ///     Renderer would dup-handle the VkInstance and we'd destroy it twice.
  ///     Deletion at the type level is more honest than runtime errors.

  void init(SDL_Window *window);
  void shutdown();
  void draw_frame();
  /// ...
};
```

And in the `.cpp`:

```cpp
Renderer::~Renderer() { shutdown(); }
/// ^^^ The destructor's only job: call shutdown(). shutdown() is idempotent
///     (each branch is "if handle != VK_NULL_HANDLE, destroy and null it"),
///     so it's safe whether init() succeeded fully, partially, or not at all.
```

This means:

* If `main` returns normally, `renderer` falls out of scope, `~Renderer()` runs, `shutdown()` cleans up everything.
* If `main` throws or returns early, **same thing happens** — the destructor still runs because the object is on the stack.
* If `init()` itself throws partway through, the partially-constructed `Renderer` still has its destructor called, and `shutdown()`'s "if handle != VK_NULL_HANDLE" guards make that safe.

This is why you'll see in `main.cpp`:

```cpp
vkt::Renderer renderer;
try {
  renderer.init(window);
  // ... event loop ...
} catch (const std::exception &e) {
  std::fprintf(stderr, "Fatal: %s\n", e.what());
  renderer.shutdown();  // belt-and-suspenders: explicit shutdown on error path
  // ...
}
renderer.shutdown();
```

The two explicit `renderer.shutdown()` calls are belt-and-suspenders — they're idempotent and explicit cleanup before SDL teardown. The destructor will *also* call `shutdown()`. That's fine because each cleanup branch nulls its handle after destroying it.

The sequence below shows the normal-exit path through `main` — note that the destructor fires *after* the explicit `shutdown()`, and finds nothing left to do because every handle was already nulled:

```mermaid
sequenceDiagram
    participant main
    participant renderer as renderer (stack)
    participant SDL
    participant Vulkan

    main->>renderer: declare (constructor runs)
    main->>renderer: init(window)
    renderer->>Vulkan: vkCreateInstance, vkCreateDevice, ...
    Note over main,Vulkan: event loop runs
    main->>renderer: shutdown() (explicit)
    renderer->>Vulkan: vkDestroy* in reverse order
    main->>SDL: SDL_DestroyWindow
    main-->>renderer: scope ends — ~Renderer() fires
    renderer->>renderer: shutdown() (no-op, handles nulled)
```

## RAII vs `defer` (Go) vs `try-finally` (Java) vs `with` (Python)

| Language | Mechanism | Granularity |
|---|---|---|
| C++ | RAII (destructor at `}`) | Per scope, per object |
| Python | `with` block + `__exit__` | Per `with` block |
| Go | `defer` statement | Per function call |
| Java | try-with-resources | Per `try` block |
| Rust | `Drop` trait (destructor at `}`) | Per scope, per object — same as C++ |

C++ and Rust are the languages where this is built into the object model. In the others, you have to write the cleanup harness yourself.

## Things that surprise Python developers

**1. Stack vs heap.** `vkt::Renderer renderer;` in `main.cpp` puts the renderer *on the stack*. There's no `new`, no allocation. The destructor runs when `main` returns. This is the normal case.

In Python, every object lives on the heap and is GC'd eventually. In C++, an object can live on the stack (deterministic destruction at end-of-scope), the heap (you call `delete` or a smart pointer does), or as a member of another object (destroyed when the enclosing object is destroyed).

**2. The destructor is implicit.** You don't write a `try`/`finally` around `renderer`. The compiler emits the destructor call automatically at every exit point of the enclosing scope, including exception unwind.

**3. `= delete` is a real thing.** When you write `Renderer(const Renderer&) = delete;`, the compiler refuses to compile any code that tries to copy a `Renderer`. This is enforced at compile time, not runtime — there's no "raise on copy" runtime check; the program just won't build.

**4. Member destruction order is reverse declaration order.** Inside `Renderer`, the member `std::vector<VkCommandBuffer> command_buffers_;` is declared after `VkCommandPool command_pool_;`. When `~Renderer()` runs, *if it were defaulted*, members would destroy in reverse — `command_buffers_` first (a no-op for a vector of handles), then `command_pool_` (also a no-op for a raw handle). Neither releases its Vulkan resource. That's why `shutdown()` exists and manually calls `vkDestroyCommandPool` etc.

## Common pitfalls

* **Forgetting `= delete` on copy / assign.** If `Renderer` is accidentally copied, the copy and original both think they own `instance_`. The first to be destroyed calls `vkDestroyInstance`; the second double-frees. The validation layer will scream, and on a bad day the program will crash. Always `= delete` copy on classes that own raw handles.
* **Calling `shutdown()` in the destructor when `shutdown()` may throw.** Destructors must not throw (it terminates the program). Our `shutdown()` uses `if (handle != VK_NULL_HANDLE)` guards and avoids any throwing operation — that's deliberate, not incidental.
* **Reordering members carelessly.** Member declaration order determines destruction order (if the destructor were defaulted). Because we do manual cleanup in `shutdown()`, this doesn't bite us — but it's why the *call order* inside `shutdown()` is the reverse of `init()`'s create-call order, and breaking that order is a real bug. See the framebuffer-leak story in [Substep 2.10](../phase-2-vulkan-bringup/2.10-swapchain-recreation.md).

## Cross-references

* [References and ownership](references-and-ownership.md) — `T&` / `T*` semantics that pair with RAII.
* [Substep 2.1 — Instance and validation](../phase-2-vulkan-bringup/2.1-instance-and-validation.md) — first time `init()` / `shutdown()` shows up in practice.
* [Substep 2.10 — Swapchain recreation](../phase-2-vulkan-bringup/2.10-swapchain-recreation.md) — example of cleanup-order bugs in practice.

## Exercises

1. In `Renderer::shutdown()`, the loop over `image_available_semaphores_` indexes `i < kMaxFramesInFlight`. Why not `i < image_available_semaphores_.size()`? What goes wrong if `init()` threw after creating 1 semaphore but before creating the second?
2. Add a `std::printf("Renderer destructor running\n");` as the first line of `~Renderer()`. Run the program, press ESC. How many times does it print? Why?
3. Comment out the `renderer.shutdown()` call before `SDL_DestroyWindow(window)` in `main.cpp`. Does the program still clean up? How can you tell?

## Current context

_As of 2026-05-24._

Where this shows up in the live codebase:

- `src/render/renderer.hpp:12-25` — `class Renderer` declaration: default constructor, explicit `~Renderer()`, `init()` / `shutdown()` pair.
- `src/render/renderer.hpp:17-19` — non-copyable / non-movable declaration (`Renderer(const Renderer &) = delete;` and the matching `operator=`).
- `src/render/renderer.cpp:366` — `Renderer::~Renderer() { shutdown(); }` — the destructor's whole body, just like the chapter describes.
- `src/render/renderer.cpp:283-364` — `shutdown()` body: every branch is an idempotent `if (handle != VK_NULL_HANDLE)` guard followed by the matching `vkDestroy*`, in reverse-init order.
- `src/main.cpp:31, 51, 57` — the stack-allocated `vkt::Renderer renderer;` plus the two explicit belt-and-suspenders `renderer.shutdown()` calls (error path + normal exit).

Notes:
- The class is still non-movable on purpose; if/when we want to hand `Renderer` ownership around (unlikely before Phase 5), we'll need to revisit that.
- No RAII wrappers around individual Vulkan handles yet — that's an extraction-time decision (see `ROADMAP.md` "Milestone: extract Vulkan template", VMA bullet).
