# C++ primer for Python developers

You don't need to know all of C++ to read this project. You need to know the slice that the renderer code actually uses: RAII, references, headers, `std::vector` / `std::array`, designated initializers, namespaces, and a sense of where ownership lives. That's it. The rest you can pick up as you go.

This primer is short on purpose. The five chapters below cover everything assumed by Phase 2 code. Read them in order on a first pass.

## ELI5

Imagine you're learning to cook in a fancy restaurant kitchen, but you've only ever made instant noodles at home. The restaurant has hundreds of tools, ovens, blenders, spice cabinets — but to cook tonight's *one specific dish*, you need maybe a dozen of them. The head chef hands you a short cheat-sheet with just those dozen. That's what this primer is.

C++ as a whole is huge. But the slice of C++ used to make this game's renderer light up the screen is small and well-defined. The chapters here are like the cheat-sheet stations in that kitchen: "here's the stove (RAII), here's how the pantry is organized (headers), here's how to label your ingredients (references), here are your mixing bowls (containers), and here's the order-pad shorthand (designated initializers)."

If you already cook at home in Python, a lot of this will feel like learning a stricter, more formal version of habits you already have. Python is the friendly home kitchen where the dishwasher (garbage collector) just *handles things*. C++ is the restaurant kitchen where every pan has to be washed and put back in the right place before service ends — but the upside is that dinner comes out faster and the same way every night, with no surprises.

Read the chapters in order on your first pass. Each one will start with its own ELI5 to set the intuition before any code shows up.

```mermaid
flowchart LR
    Start([New to C++]) --> RAII[1. RAII<br/>lifetimes]
    RAII --> Headers[2. Headers &<br/>translation units]
    Headers --> Refs[3. References<br/>& ownership]
    Refs --> Containers[4. std::array<br/>& std::vector]
    Containers --> Designated[5. Designated<br/>initializers]
    Designated --> Ready([Ready for<br/>Phase 2 code])
```

## Chapters

1. [RAII — resource lifetimes by scope](raii.md)
   The single most important idea in C++. Replaces `try` / `finally` / `with`.
2. [Headers and translation units](headers-and-translation-units.md)
   How `.hpp` and `.cpp` files fit together. The `__init__.py` analogy fails interestingly here.
3. [References and ownership](references-and-ownership.md)
   `T&`, `const T&`, `T*`, and who is responsible for what.
4. [`std::array` and `std::vector`](containers-stdarray-stdvector.md)
   Fixed-size vs dynamic; what `.data()` is for at the C-API boundary.
5. [Designated initializers](designated-initializers.md)
   C++20's "kwargs for structs". Why Vulkan structs look the way they do here.

## Things you don't need yet (and roughly when)

| Concept | First needed | Why |
|---|---|---|
| Smart pointers (`std::unique_ptr`, `std::shared_ptr`) | Phase 4 (asset pipeline) | Renderer owns Vulkan handles via raw `VkXxx` + manual destroy; that's still RAII-flavored at the class scope. Smart pointers come in for owned heap objects with non-trivial lifetimes. |
| Templates beyond basic use | Phase 4+ | We use templates implicitly (`std::vector<T>`) but don't write any yet. |
| Move semantics (`std::move`, rvalue refs) | Phase 5+ | The `Renderer` class is deliberately non-movable; once we start passing meshes around by value it'll matter. |
| `constexpr` beyond `static constexpr int` | Phase 5+ | The arena bounds / weapon stats might motivate compile-time evaluation. |
| Coroutines | Maybe Phase 8 (networking) | If async-flavored I/O ends up cleaner than callback chains. Not certain we'll go there. |
| Concepts (the `requires`-clause kind) | Phase 4+ | Useful when we write our own templates. The renderer code uses zero. |

If you find yourself reading a chapter and tripping over a concept not in this primer, that's a hint the primer should grow. Note it in a daily log.

## Cross-references

* [Conventions](../conventions.md) — naming, comment, and patch rules used in every code block.
* [Vulkan primer overview](../vulkan-primer/index.md) — once C++ syntax is no longer a barrier.

## Current context

_As of 2026-05-24._

Where these idioms show up in the live codebase (Phase 2 complete, Phase 3 in progress through 3.4b):

- `src/render/renderer.hpp:12-122` — RAII via the `Renderer` class (non-copyable, destructor calls `shutdown()`).
- `src/render/renderer.hpp:80-106` — `std::vector` for swapchain images, image views, framebuffers, command buffers, uniform buffers, descriptor sets, and per-frame sync objects.
- `src/render/renderer.cpp:60-66` — `std::array` for the hardcoded triangle vertex/index data.
- `src/render/renderer.cpp` — designated initializers on essentially every `VkSomethingCreateInfo` struct (see e.g. `create_instance` at lines 443-457, `create_swapchain` at 569-583, `create_graphics_pipeline` at 705-803).
- `src/render/renderer.hpp:8` — `struct SDL_Window;` forward declaration (header/translation-unit hygiene).
- `src/render/renderer.hpp:48-50` — references as out-parameters in `create_buffer(..., VkBuffer &buffer, VkDeviceMemory &memory)`.

Notes:
- All five chapter topics are exercised by `renderer.{hpp,cpp}`; no other source file in `src/` uses these idioms in any meaningful way yet (`src/main.cpp` is a thin SDL+event-loop shell).
