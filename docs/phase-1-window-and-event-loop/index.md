# Phase 1 — Window and event loop

## ELI5

Imagine you want to put on a puppet show. Before any puppets can dance, you need a *stage* — a rectangle the audience can look at. Phase 1 is "build the stage and open the curtain." We're not performing anything yet; we're just making sure the theater exists, the lights are on, and someone is standing at the door ready to listen if the audience yells "stop the show."

The "stage" here is a **window** on your computer screen. Operating systems don't just let any program draw pixels wherever it wants — you have to politely ask for a rectangle of screen real estate first. We use a library called SDL to make that ask, because asking directly is tedious and the polite phrase is different on Linux, Windows, and macOS. SDL hands us back a stage we can paint on later.

The "doorman" is the **event loop**. While the show is running, lots of little messages arrive from the outside world: the user clicked the close button, they pressed a key, they dragged the window's edge to resize it. The doorman's job is to check the mail slot many times per second, sort the letters, and act on the ones that matter. If a letter says "the audience wants to leave," the doorman lowers the curtain and turns off the lights.

Phase 1 builds both pieces — stage and doorman — without yet hiring any puppeteers. The puppeteer (the Vulkan renderer that actually draws pictures) shows up in Phase 2 and just plugs into the slot we leave for it.

## Where Phase 1 fits

```mermaid
flowchart LR
    P0[Phase 0<br/>Foundation<br/>CMake + Ninja<br/>SDL linked]
    P1[Phase 1<br/>Window + Event loop<br/>SDL_Window + while-running]
    P2[Phase 2<br/>Vulkan bringup<br/>instance to draw_frame]
    P3[Phase 3+<br/>3D primitives,<br/>game world, etc.]
    P0 --> P1 --> P2 --> P3
    P1 -.exposes.-> H1[SDL_Window *<br/>for surface]
    P1 -.exposes.-> H2[draw_frame slot<br/>in main loop]
    H1 --> P2
    H2 --> P2
```

Phase 1 is the smallest possible runnable artifact between "the build system works" (Phase 0) and "we can draw a triangle" (Phase 2). It is deliberately tiny — about 25 lines of pure-Phase-1 code — so that when Phase 2's Vulkan failures arrive, we already know SDL itself is healthy.

## What we're building

A program that, when launched, opens a 1280×720 resizable window titled "Vulkan Template" and stays alive until the user closes it (window-X) or hits ESC. The window is created with the `SDL_WINDOW_VULKAN` flag so a Vulkan surface can be attached to it later, and a top-level event loop drains SDL's event queue every iteration.

Concretely Phase 1 produces three things:

1. An SDL-backed `SDL_Window *` with the Vulkan-compatible surface flag set.
2. A `while (running)` loop that polls events, dispatches the few we care about (`SDL_QUIT`, ESC, `SDL_WINDOWEVENT_SIZE_CHANGED`), and calls a per-frame `renderer.draw_frame()` slot — currently a no-op, soon the entire Vulkan rendering path.
3. A clean shutdown sequence — Vulkan teardown first, then `SDL_DestroyWindow`, then `SDL_Quit` — wrapped in a `try`/`catch` so a fatal Vulkan error logs and unwinds without leaking the window.

There is no rendering yet. After Phase 1 you can run `./build/vk_template` and see an empty window whose contents are *undefined* (the OS compositor will fill it with whatever stale pixels happen to be there). That's fine — the rendering path lands in Phase 2.

## Why it exists

Phase 1 exists because **you cannot do Vulkan without a window to render into.** That sentence is doing a lot of work, so unpack it.

Vulkan as an API is windowless. The core spec talks about devices, queues, memory, command buffers, and pipelines — none of that mentions a screen. Presenting rendered images to a display happens through a separate extension family called `VK_KHR_surface` + `VK_KHR_swapchain`. To create a `VkSurfaceKHR` you need:

* A platform-specific window handle (an `HWND` on Windows, an `xcb_window_t` on X11, a `wl_surface*` on Wayland, etc.).
* A platform-specific surface-creation call (`vkCreateWin32SurfaceKHR`, `vkCreateXcbSurfaceKHR`, …).

SDL2 abstracts both of those: `SDL_CreateWindow(... SDL_WINDOW_VULKAN ...)` produces a window the underlying WSI knows about, and `SDL_Vulkan_CreateSurface(window, instance, &surface)` runs the right platform call for you. Without an SDL window flagged for Vulkan, you have no surface; without a surface, you have no swapchain; without a swapchain, you can compute and rasterize all you want but the user never sees a pixel.

So the order is forced:

```
Phase 1: window  →  Phase 2.1: instance  →  Phase 2.3: surface  →
Phase 2.6: swapchain  →  Phase 2.9: draw_frame()  →  pixels on screen.
```

Phase 1 is the smallest possible first step: get a window, get an event loop. Doing it standalone — before the renderer exists — means we can verify SDL is installed and linked correctly, validate the build system end-to-end (your first runnable binary!), and lock in the shape of `main()` that the renderer will plug into. When something goes wrong in Phase 2.3 (surface creation), you already know SDL itself works.

The event loop has the same justification. A game is a real-time program: it runs at 60+ frames per second regardless of whether the user is doing anything. That's the inverted control flow you may find unfamiliar if you've only written Python GUI apps before — see the [event loop chapter](event-loop.md) for the long version.

## The canonical code

The entire Phase 1 deliverable is one `main.cpp`. With the Phase 2 hooks already wired in (since this codebase has progressed past Phase 1), it looks like this:

```cpp
#include <SDL2/SDL.h>
#include <SDL2/SDL_vulkan.h>
/// ^^^ SDL_vulkan.h pulls in SDL_Vulkan_GetInstanceExtensions and friends.
///     Phase 1 doesn't call them, but Phase 2.1 will — include it now so the
///     #include block doesn't churn.

#include "render/renderer.hpp"
/// ^^^ Our Renderer class. In Phase 1 this is a stub; by Phase 2 it owns
///     every Vulkan handle.

#include <cstdio>
#include <cstdlib>
#include <stdexcept>

int main(int /*argc*/, char * /*argv*/[]) {
  /// Phase 1 has no use for argv; the comment-style void cast (/*argc*/)
  /// silences -Wunused-parameter without naming the parameters.

  if (SDL_Init(SDL_INIT_VIDEO) != 0) {
    std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
    return EXIT_FAILURE;
  }

  SDL_Window *window = SDL_CreateWindow(
      "Vulkan Template", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280,
      720, SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE);
  if (!window) {
    std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
    SDL_Quit();
    return EXIT_FAILURE;
  }

  vkt::Renderer renderer;
  /// Default constructor only zero-inits handles. No Vulkan calls yet.

  try {
    renderer.init(window);
    bool running = true;
    while (running) {
      SDL_Event event;
      while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT)
          running = false;
        if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE)
          running = false;
        if (event.type == SDL_WINDOWEVENT &&
            event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
          renderer.notify_resize();
        }
      }
      renderer.draw_frame();
    }
  } catch (const std::exception &e) {
    std::fprintf(stderr, "Fatal: %s\n", e.what());
    renderer.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return EXIT_FAILURE;
  }

  renderer.shutdown();
  SDL_DestroyWindow(window);
  SDL_Quit();
  return EXIT_SUCCESS;
}
```

If you strip the Phase 2 hooks (the `Renderer`, `notify_resize`, `draw_frame`, and the `try`/`catch`), the pure-Phase-1 version is about 25 lines: init, create window, loop polling for QUIT/ESC, destroy window, quit.

## Reading order

Read the two chapters in order:

1. **[SDL window creation](sdl-window-creation.md)** — `SDL_Init`, `SDL_CreateWindow`, the flags that matter (`SDL_WINDOW_VULKAN`, `SDL_WINDOW_RESIZABLE`), the shutdown sequence, and a quick note on how the i3 tiling window manager interacts with application-level windowing.
2. **[Event loop](event-loop.md)** — the canonical `while (running) { while (SDL_PollEvent…) { dispatch } draw }` shape, the difference between `SDL_PollEvent` and `SDL_WaitEvent`, the three event types Phase 1 cares about, and a teaser on frame pacing (spoiler: we don't `sleep`; Vulkan's present mode does it for us).

Together they're about 1500 words of reading and translate to roughly 50 lines of code. Phase 1 is small on purpose — the heavy lifting is in Phase 2.

## Common pitfalls

* **Skipping `SDL_WINDOW_VULKAN` because Phase 1 doesn't need it.** It's tempting to add the flag "later" when you start writing Vulkan code. Don't. The flag is set at *window creation time* — you can't add it after the fact, and forgetting it leads to a confusing `SDL_Vulkan_GetInstanceExtensions failed` error one phase from now.
* **Forgetting `SDL_Quit()` on the error path.** If `SDL_CreateWindow` fails, the window is null but SDL itself is still initialized. Always pair `SDL_Init` with `SDL_Quit`, even when bailing out early.
* **Destroying the window before the Vulkan surface.** Once Phase 2 is in play, the surface (`VkSurfaceKHR`) holds a reference to the window. The Vulkan validation layer will scream if you reverse the order. The shape in the canonical `main.cpp` — `renderer.shutdown()` (destroys surface) *before* `SDL_DestroyWindow` — is the correct order.

## Cross-references

* [Conventions](../conventions.md) — `//` vs `///`, the patch/diff format used in later chapters.
* [Phase 0 — CMake and Ninja](../phase-0-foundation/cmake-and-ninja.md) — how `SDL2::SDL2` ends up linked into the binary.
* [Phase 2 overview](../phase-2-vulkan-bringup/index.md) — what `renderer.init(window)` actually does, in nine substeps.
* [Substep 2.3 — SDL surface](../phase-2-vulkan-bringup/2.3-sdl-surface.md) — the moment the window from this phase becomes a `VkSurfaceKHR`.
* [Substep 2.10 — Swapchain recreation](../phase-2-vulkan-bringup/index.md) — what `notify_resize()` eventually triggers in response to the resize event we forward.

## Current context

_As of 2026-05-24._

Phase 1 was completed 2026-05-03. Live in the codebase:
- `src/main.cpp:31` — `vkt::Renderer renderer;` constructed on the stack.
- `src/main.cpp:33` — `renderer.init(window)` runs once before the loop.
- `src/main.cpp:35` — `while (running)` main loop; `renderer.draw_frame()` called every iteration at line 47.
- `src/main.cpp:38-41` — both `SDL_QUIT` and `SDLK_ESCAPE` flip `running = false`.

Notes:
- Phase 2 (Vulkan bringup) is also done, so `draw_frame()` is no longer a stub — it runs the full acquire/record/submit/present cycle.
