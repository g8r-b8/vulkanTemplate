# Headers and translation units

## The mental model

A C++ program is built up from **translation units**. One translation unit ≈ one `.cpp` file plus everything it `#include`s, expanded out as text, compiled into one object file. The linker then takes all the object files and merges them into one executable.

Python doesn't have this distinction. In Python, `import foo` runs `foo.py` and makes its module object available; module-level definitions exist once, period. In C++, every `.cpp` file is compiled in isolation — the compiler has no idea that `renderer.cpp` and `main.cpp` are part of the same program until the linker stage.

This is why headers exist.

## ELI5

Imagine a big company where every department writes its own report independently, with no shared whiteboard and no Slack. The Engineering department writes a report mentioning "the customer database." The Sales department writes a report mentioning "the customer database" too. Neither department knows the *details* of the database — only that it exists and you can ask it certain questions. They each got a one-page summary sheet ahead of time describing what the database is and what you can ask it.

At the end of the week, all the department reports are sent to a binder-clerk (the *linker*) who staples them together into one big company report and connects every "ask the database" mention to the one real database implementation. If two departments accidentally each wrote a full database from scratch, the clerk gets confused and refuses to staple the binder. If a department mentions the database but no one actually built one, the clerk also refuses.

That one-page summary sheet is a **header file** (`.hpp`). The full report from each department is a **translation unit** (`.cpp` file). The binder-clerk is the **linker**. Headers say "this thing exists, here's its shape"; `.cpp` files say "here's the actual work"; the linker glues them all together at the end.

This is wildly different from Python, where `import customer_db` just runs `customer_db.py` and gives you the live object. In C++, every `.cpp` file is written and compiled in total isolation — it has no idea other files even exist. The header is the only way one file can know "this thing in some other file is real and looks like this." That's why headers feel like an awful amount of bookkeeping at first: they're the only communication channel between parts of your program until the very last step.

```mermaid
flowchart LR
    subgraph headers[Headers - declarations only]
        H1[renderer.hpp]
    end
    subgraph units[Translation units - compiled independently]
        M[main.cpp]
        R[renderer.cpp]
    end
    subgraph objects[Object files]
        MO[main.o]
        RO[renderer.o]
    end
    H1 -.#include.-> M
    H1 -.#include.-> R
    M --compile--> MO
    R --compile--> RO
    MO --> L[Linker]
    RO --> L
    L --> EXE([vk_template executable])
```

## What `.hpp` and `.cpp` do

| File | Contains | Compiler sees it | Linker sees it |
|---|---|---|---|
| `.hpp` (header) | *Declarations*: "this type / function / variable **exists** and has this shape." | Yes, in every `.cpp` that `#include`s it. | No (headers don't compile standalone). |
| `.cpp` (translation unit) | *Definitions*: actual function bodies, member data, the work. | Yes, exactly one `.cpp` per definition. | Yes, one object file per `.cpp`. |

The rule: a `.hpp` describes *what something looks like*; a `.cpp` describes *what something does*. Calling code only needs the header to compile; it needs the matching object file to link.

## The Renderer example

`src/render/renderer.hpp`:

```cpp
#pragma once
/// ^^^ "Only process this file once per translation unit." Modern, simple
///     alternative to the classic #ifndef / #define / #endif include guard.

#include <vulkan/vulkan.h>
/// ^^^ Headers we use are pulled in here. If main.cpp #includes renderer.hpp,
///     it transitively sees vulkan.h too. (You'll see why we limit this.)

#include <vector>

struct SDL_Window;
/// ^^^ FORWARD DECLARATION. "An SDL_Window struct exists; I don't need to
///     know its layout right now, only that I can point to one." This avoids
///     pulling SDL.h into every file that #includes this header.

namespace vkt {

class Renderer {
public:
  Renderer() = default;
  ~Renderer();

  void init(SDL_Window *window);
  void shutdown();
  void draw_frame();
  void notify_resize();

private:
  void create_instance();
  /// ... more private methods declared, no bodies here

  VkInstance instance_ = VK_NULL_HANDLE;
  /// ... data members declared, with default initializers
};

} // namespace vkt
```

`src/render/renderer.cpp`:

```cpp
#include "render/renderer.hpp"
/// ^^^ Always include the header for THIS translation unit first. If the
///     header is missing something it needs to declare, this surfaces it
///     immediately rather than hiding it behind some other include's pull.

#include <SDL2/SDL.h>
#include <SDL2/SDL_vulkan.h>
/// ^^^ These are needed by the implementation but not by users of Renderer,
///     so they're #included here in the .cpp - not leaked through the .hpp.

#include <vector>
#include <stdexcept>
// ... standard library headers needed by the bodies below

namespace vkt {

void Renderer::init(SDL_Window *window) {
  /// ... body here
}

// ... all other method bodies

} // namespace vkt
```

The `Renderer::` qualification in the `.cpp` says "this is the definition of the `init` member of class `Renderer`, declared in the header." There's no equivalent in Python — Python class methods are defined inside the `class` block. In C++ you can split them.

## The `__init__.py` analogy fails interestingly

In Python, `__init__.py` declares what's in a package and runs as a side effect of import. In C++, headers neither "declare a package" nor "run on include" — they're verbatim text that gets pasted into the including file.

Concretely: `#include "render/renderer.hpp"` is roughly equivalent to "copy the contents of `renderer.hpp` and paste them here as if you'd typed them." The preprocessor does this textually before the compiler proper sees the source. That's why `#pragma once` matters — without it, if you `#include "renderer.hpp"` twice (directly or transitively), the contents are pasted twice, and the compiler errors on the duplicate `class Renderer` declaration.

## Why we forward-declare `struct SDL_Window`

In the header:

```cpp
struct SDL_Window;  // forward declaration — does not pull in SDL.h
```

This lets us declare `void init(SDL_Window *window);` without `#include <SDL2/SDL.h>` in the header. Why we care:

1. **Compile speed.** SDL's headers transitively include a lot of platform headers. If every file that touched `Renderer` also pulled in SDL2 + Windows.h (or X11/Xlib.h), every clean rebuild would crawl.
2. **Surface area.** Users of `Renderer` shouldn't need to learn anything about SDL just to call `renderer.init(...)`. The header advertises only what's needed at the call site: "you pass me a pointer to an SDL_Window, I'll figure out the rest."
3. **Layering hygiene.** If `Renderer` ever stops needing SDL (replaced with a different windowing layer), only the `.cpp` changes. The header stays the same; downstream code doesn't even rebuild.

The forward declaration works because `SDL_Window *window` only requires that `SDL_Window` is a *named type* — it doesn't need to know the size or layout. The compiler can lay out the pointer without knowing what it points to. The full definition only matters in code that dereferences the pointer, which is all in `renderer.cpp`, which `#include`s the real SDL header.

## Header best practices the project follows

* **`#pragma once` at the top.** Standard everywhere now; the old `#ifndef RENDERER_HPP_` boilerplate is no longer needed in practice.
* **Headers `#include` only what they need to declare their interface.** Implementations include more in the `.cpp`.
* **Forward-declare where possible.** Especially across module boundaries.
* **Don't put function *bodies* in headers** unless they're `inline` / templates / very short. Bodies belong in `.cpp` files. A body in a header means every `.cpp` that includes the header recompiles it — and if two `.cpp` files both include it and link together, you'll get duplicate-definition link errors (unless `inline`).
* **Don't `using namespace std;` in a header.** It pollutes every translation unit that includes the header. In `.cpp` files it's a stylistic choice; the project doesn't use it anywhere.

## Translation-unit-local helpers: the anonymous namespace

Inside `renderer.cpp`:

```cpp
namespace vkt {

namespace {  // anonymous namespace — internal linkage

constexpr const char *kValidationLayer = "VK_LAYER_KHRONOS_validation";

uint32_t find_memory_type(VkPhysicalDevice physical_device, ...) { ... }
QueueFamilyIndices find_queue_families(VkPhysicalDevice device, ...) { ... }
// ... more helpers

} // namespace (anonymous)

// public Renderer member definitions follow

} // namespace vkt
```

Everything inside the anonymous namespace is *internal* to this translation unit. The closest Python equivalent is a leading underscore convention (`_helper`) — but in C++ it's actually enforced: nothing outside `renderer.cpp` can see or call `find_memory_type`, because the symbol has internal linkage. No header even mentions it.

This is the right home for small helpers, free functions, and constants that don't belong on the class but are used only by the class's implementation. Putting them in the header would force every including file to recompile when the helper changes; putting them in the anonymous namespace keeps them local.

## Common pitfalls

* **Forgetting to put a function body in the `.cpp`.** Symptom: link error like `undefined reference to vkt::Renderer::create_instance()`. The header declared it, no `.cpp` defined it.
* **Body in the header, no `inline`.** Symptom: link error like `multiple definition of vkt::foo()`. Two `.cpp` files included the header, so the linker sees two definitions and refuses to pick.
* **`#include` cycles.** A `#include`s B, B `#include`s A. Solved by forward declarations and breaking the cycle: figure out which side really needs the full type and which can do with a forward declaration. `#pragma once` prevents the infinite recursion, but it doesn't fix the cycle — symptoms become "incomplete type" compile errors.
* **Header-only dependencies leaking into the public API.** If your header `#include`s a third-party header, every user of your header now depends on that library. Be deliberate.

## Cross-references

* [Conventions — header file convention](../conventions.md#header-file-convention)
* [RAII](raii.md) — header declares the destructor, `.cpp` defines what it does.

## Exercises

1. `renderer.hpp` forward-declares `SDL_Window` but `#include`s `<vulkan/vulkan.h>`. Why doesn't the Vulkan header get the same forward-declaration treatment? (Hint: look at where `VkInstance` is used in the header.)
2. Find every `VkXxx` type used in the header. Could we forward-declare any of them? (Hint: it depends on whether the type appears by-value as a class member.)
3. Move the body of `Renderer::~Renderer()` from the `.cpp` to the header. Build. What error do you get if you `#include "renderer.hpp"` in two `.cpp` files? Mark it `inline` and try again.

## Current context

_As of 2026-05-24._

Where this shows up in the live codebase:

- `src/render/renderer.hpp:1` — `#pragma once` at the top.
- `src/render/renderer.hpp:3-6` — header includes are minimal: `<vulkan/vulkan.h>`, `<vector>`, `<vulkan/vulkan_core.h>`.
- `src/render/renderer.hpp:8` — `struct SDL_Window;` forward declaration, exactly the pattern this chapter describes (avoids leaking `<SDL2/SDL.h>` into every translation unit that includes the renderer).
- `src/render/renderer.cpp:1-20` — the matching `.cpp`: own header first, then SDL headers (needed by the implementation only), then standard-library + GLM headers.
- `src/render/renderer.cpp:24-255` — the anonymous `namespace { ... }` inside `namespace vkt`, holding TU-local helpers (`kValidationLayer`, `find_memory_type`, `layer_supported`, `QueueFamilyIndices`, `find_queue_families`, `choose_*`, `read_file`, `create_shader_module`, `debug_callback`).
- `src/main.cpp:4` — the only other TU in the project: `#include "render/renderer.hpp"` is all it needs to use `vkt::Renderer`.

Notes:
- `include/` exists in the layout but is currently empty — everything lives next to its implementation under `src/`. No third TU has appeared yet to stress-test the header design.
