# SDL window creation

## ELI5

Think about opening a window in a real room. First you have to *exist in the room* — you walk in, you flip the light switch, you check that the room is the kind of room that has windows at all. Then you actually *open* the window: you choose where it goes (centered on the wall), how big it is (1280 by 720 — about the size of a small painting), and what features it has (can the person outside see in? can you resize it later?). Now you can look out, and the outside world can look in.

In our program, "walking into the room and turning on the lights" is `SDL_Init` — we tell the SDL library "wake up, I want to use your video features." Then `SDL_CreateWindow` is the actual opening of the window: we name it ("Vulkan Template"), pick a size, and check a couple of important boxes. The most important box is labeled `SDL_WINDOW_VULKAN`, which means "I plan to paint this window using Vulkan, the graphics system." If we forget to check that box now, we can't add it later — it would be like installing a window that won't accept the kind of glass we want, after the wall is built.

When the show is over, we close the window (`SDL_DestroyWindow`) and then turn off the lights and leave the room (`SDL_Quit`). Order matters: you don't turn off the lights with the window still hanging open. Later, when the Vulkan painter is involved, the painter has to pack up their easel *before* we close the window, because their easel is leaning against it.

## Lifecycle of an SDL window

```mermaid
sequenceDiagram
    participant main as main()
    participant SDL as SDL library
    participant OS as Windowing system<br/>(X11 / Wayland / Win32)
    participant Vk as Vulkan loader<br/>(Phase 2)

    main->>SDL: SDL_Init(SDL_INIT_VIDEO)
    SDL->>OS: connect to display server
    OS-->>SDL: ok
    SDL-->>main: 0 (success)

    main->>SDL: SDL_CreateWindow("Vulkan Template", ..., VULKAN | RESIZABLE)
    SDL->>OS: request window, pick Vulkan-capable visual
    OS-->>SDL: window handle (HWND / xcb_window_t / wl_surface)
    SDL-->>main: SDL_Window *

    Note over main,Vk: ... Phase 2 begins ...
    main->>Vk: vkCreateInstance(...)
    Vk-->>main: VkInstance
    main->>SDL: SDL_Vulkan_CreateSurface(window, instance, &surface)
    SDL->>Vk: vkCreate{Xcb,Win32,Wayland}SurfaceKHR(...)
    Vk-->>SDL: VkSurfaceKHR
    SDL-->>main: surface (out-param)

    Note over main,Vk: ... event loop runs ...

    main->>Vk: vkDestroySurfaceKHR(instance, surface, nullptr)
    main->>SDL: SDL_DestroyWindow(window)
    SDL->>OS: release window
    main->>SDL: SDL_Quit()
    SDL->>OS: disconnect
```

The arrow into Vulkan (the `SDL_Vulkan_CreateSurface` call) is the moment the window earns its keep. Everything before it is preparation; everything after it is rendering. Phase 1 stops at "create the window"; Phase 2 picks up at "use the window to make a surface."

## Which flag enables what

```mermaid
flowchart LR
    F1[SDL_WINDOW_VULKAN] --> C1[loads libvulkan loader]
    F1 --> C2[SDL_Vulkan_GetInstanceExtensions works]
    F1 --> C3[picks Vulkan-capable visual on X11]
    F2[SDL_WINDOW_RESIZABLE] --> C4[user can drag window edge]
    F2 --> C5[fires SDL_WINDOWEVENT_SIZE_CHANGED]
    C5 --> C6[triggers swapchain recreation<br/>in Substep 2.10]
    F3[SDL_WINDOW_FULLSCREEN_DESKTOP<br/>not used yet] --> C7[borderless windowed at desktop res]
    F4[SDL_WINDOW_ALLOW_HIGHDPI<br/>not used yet] --> C8[must use SDL_Vulkan_GetDrawableSize<br/>for swapchain extent]
```

For Phase 1 only the top two flags fire — the bottom two are foreshadowing for later phases.

## What we're building

A single SDL window — 1280×720, centered on the primary display, titled "Vulkan Template", resizable, and flagged for Vulkan surface attachment. After this chapter's code runs, you have an `SDL_Window *` you can pass into the renderer in Phase 2.

The visible artifact is small: a blank window appears on screen and stays open. The interesting work is in the flags, the error-handling pattern, and the destruction order — all of which set up dependencies that bite later if you get them wrong.

## Why it exists

SDL is the library we picked in Phase 0 for window + input. There were two real choices — SDL2 and GLFW — and we went with SDL2 because it's the broader toolkit: input devices, audio, threads, timers, controllers, networking, image loading — all behind one library, all cross-platform, all C-API stable for years. GLFW is leaner and more focused; SDL is more game-engine-shaped. Since this project is the first in a series of game-dev experiments, the heavier toolkit wins.

The window itself exists because Vulkan needs one. Vulkan's core API knows nothing about displays — see the [Phase 1 index](index.md#why-it-exists) for the full chain. Briefly: you cannot create a `VkSurfaceKHR` without a platform window handle, and SDL is the layer that hides "platform" from us. As long as we ask SDL for a window with `SDL_WINDOW_VULKAN`, the rest of the Vulkan setup (extension queries, surface creation) works identically on Linux X11, Linux Wayland, and Windows.

For a Python developer, the most surprising thing about SDL is how *unmagical* it is. There's no application object, no main-loop framework, no widget tree, no main-thread enforcement (well, mostly). You call `SDL_Init`, you call `SDL_CreateWindow`, you get a pointer back, and from there you're driving the bus. This chapter is about that handoff.

## The canonical code

```cpp
#include <SDL2/SDL.h>
#include <SDL2/SDL_vulkan.h>
/// ^^^ SDL2/SDL.h is the umbrella header. SDL_vulkan.h is the Vulkan-WSI
///     companion that exposes SDL_Vulkan_* functions. We include it now even
///     though Phase 1 doesn't call any of them — the include is cheap and it
///     stops the #include block churning in Phase 2.

#include <cstdio>
#include <cstdlib>

int main(int /*argc*/, char * /*argv*/[]) {
  // 1. Initialize SDL's video subsystem. Returns 0 on success, negative on
  //    error.
  if (SDL_Init(SDL_INIT_VIDEO) != 0) {
    /// SDL is a C library: error codes via return value, error description via
    /// thread-local SDL_GetError(). Same pattern as errno + strerror, but
    /// scoped to SDL.
    std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
    return EXIT_FAILURE;
  }

  // 2. Create the window. SDL_WINDOW_VULKAN signals Vulkan WSI; we'll attach
  //    a surface in Substep 2.3. SDL_WINDOW_RESIZABLE lets the user resize
  //    the window — Substep 2.10 handles the resulting swapchain recreation.
  SDL_Window *window = SDL_CreateWindow(
      "Vulkan Template",
      SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
      /// ^^^ Sentinel constants. SDL_WINDOWPOS_CENTERED says "center on the
      ///     primary display." SDL_WINDOWPOS_UNDEFINED would say "let the WM
      ///     pick". Plain integers would say "this exact pixel coordinate".
      1280, 720,
      SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE);

  if (!window) {
    std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
    SDL_Quit();
    /// ^^^ SDL_Init succeeded, so we MUST call SDL_Quit even on the error
    ///     path. Otherwise SDL leaks subsystem state.
    return EXIT_FAILURE;
  }

  // ... event loop here (see the next chapter) ...

  // 3. Tear down in reverse order of construction.
  SDL_DestroyWindow(window);
  SDL_Quit();
  return EXIT_SUCCESS;
}
```

### The flags, in detail

`SDL_WINDOW_VULKAN` is the one that matters for the rest of this project. It tells SDL to set the window up so it can host a Vulkan surface. Specifically:

* It causes SDL to load the Vulkan loader (`libvulkan.so.1` / `vulkan-1.dll`) eagerly.
* It enables `SDL_Vulkan_GetInstanceExtensions` to return the correct WSI extensions for the current platform (`VK_KHR_xcb_surface` on X11, `VK_KHR_wayland_surface` on Wayland, `VK_KHR_win32_surface` on Windows).
* It changes how `SDL_CreateWindow` talks to the window manager — on X11 it picks a visual compatible with Vulkan presentation, for example.

Without this flag the SDL window is fine for OpenGL, software rendering, or no rendering at all — but the Vulkan WSI helpers will refuse to work, and you'll get a confusing failure two substeps from now. Set it at creation time. It cannot be added later.

`SDL_WINDOW_RESIZABLE` lets the user grab the window edge and drag. It's important *now* because it foreshadows [Substep 2.10](../phase-2-vulkan-bringup/index.md) — swapchain recreation. Without `SDL_WINDOW_RESIZABLE`, the window size is fixed and the swapchain you create once is good forever. With it, every resize invalidates the swapchain images (their extent no longer matches the window) and you must rebuild them. Substep 2.10 is the chapter that handles that loop; this chapter is where we sign up for it.

Other flags you'll meet later in the project:

* `SDL_WINDOW_FULLSCREEN_DESKTOP` — borderless windowed at desktop resolution. The user-friendly "fullscreen" mode.
* `SDL_WINDOW_HIDDEN` — created hidden; show with `SDL_ShowWindow`. Useful for splash sequences or loading.
* `SDL_WINDOW_ALLOW_HIGHDPI` — on HiDPI displays, opt into pixel-accurate sizing. If you set this, you must use `SDL_Vulkan_GetDrawableSize` (not `SDL_GetWindowSize`) to get the swapchain extent.

For Phase 1 the two-flag combo is exactly right.

### Shutdown order

```cpp
SDL_DestroyWindow(window);  /// release the window resources
SDL_Quit();                 /// shut down SDL subsystems
```

Reverse of construction. In Phase 2 a Vulkan-resource destruction step slips in *before* `SDL_DestroyWindow`:

```cpp
renderer.shutdown();        /// destroys VkSurfaceKHR (which references window)
SDL_DestroyWindow(window);  /// safe now — nothing else references the window
SDL_Quit();
```

The Vulkan validation layer will complain loudly if you destroy the window first, because the surface still holds the underlying handle.

## i3 tiling, and why your window might look weird

If you're on an i3 (or sway, or any tiling) window manager, the first time you run the program your window won't be 1280×720. It'll be whatever size the current i3 split allows — possibly a thin strip, possibly half your screen. That's because **the window manager has the final say**, not the application. `SDL_CreateWindow(1280, 720, …)` is a *request*; the WM is free to ignore it.

Two layers, two concerns:

* **Application layer (what we control):** title, requested size, resizable-or-not flag, fullscreen-or-not flag, what to do when an event arrives.
* **Window manager layer (we don't control):** actual placement, actual size, whether to honor the requested size at all, decorations, tiling vs floating, focus behavior.

You can ask i3 to float a specific window class. The class for our window defaults to the executable name (`vk_template`). In your i3 config:

```text
for_window [class="(?i)vk_template"] floating enable
```

The `(?i)` makes the match case-insensitive. After reloading i3 config (`mod+Shift+c`), the next `./build/vk_template` launch will open in a floating window at the requested 1280×720, centered.

This is not an SDL bug or a project bug — it's the right separation of concerns. The application has no business overriding the user's WM policy. If you really want to force floating-window behavior from inside the app, the answer is `SDL_WINDOW_FULLSCREEN_DESKTOP` or a borderless-window flag, not arguing with i3. The `for_window` rule is the polite local opt-in.

The same concern shows up on macOS (the OS decides where to place windows), on Windows (DPI scaling and the snap layouts policy), and on Wayland (the compositor can ignore size hints entirely). It's worth being conscious that "1280×720 centered" is a *hint*, everywhere.

## Common pitfalls

* **Forgetting `SDL_WINDOW_VULKAN`.** Symptom: a few substeps later, `SDL_Vulkan_GetInstanceExtensions` returns false and the renderer dies in `create_instance`. The flag must be present at `SDL_CreateWindow` time.
* **Calling `SDL_Vulkan_*` before `SDL_Init`.** Undefined behavior, typically a segfault. Always init video first.
* **Not handling a NULL window.** `SDL_CreateWindow` can return NULL for many reasons (no display, no GL/Vulkan loader, malformed flags, OOM). The pattern is always: check, log `SDL_GetError()`, call `SDL_Quit()`, return non-zero.
* **Combining `SDL_WINDOW_FULLSCREEN` with `SDL_WINDOW_RESIZABLE`.** Conflicting flags. SDL will pick one and the other gets silently dropped. Don't mix them.
* **Hardcoding pixel sizes that look right only on your monitor.** 1280×720 covers about half a 1080p display; on a 4K screen it's small. For Phase 1 this is fine — we're not shipping yet. When you start shipping (Phase 10), pick the size from `SDL_GetDesktopDisplayMode` or scale by `SDL_GetDisplayDPI`.
* **Reusing the `SDL_Window *` after `SDL_DestroyWindow`.** Classic use-after-free. The pointer is dangling immediately. Set it to `nullptr` after destroy if you're going to keep the variable in scope.

## Cross-references

* [Phase 1 index](index.md) — the surrounding `main.cpp`.
* [Event loop](event-loop.md) — what fills the "..." in the canonical code above.
* [Conventions](../conventions.md) — `//` vs `///`.
* [Substep 2.3 — SDL surface](../phase-2-vulkan-bringup/2.3-sdl-surface.md) — where `SDL_Vulkan_CreateSurface(window, instance, &surface)` finally consumes the window.

## Current context

_As of 2026-05-24._

Live in the codebase:
- `src/main.cpp:20-22` — the `SDL_CreateWindow` call, 1280×720, `SDL_WINDOWPOS_CENTERED`, flags `SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE`.
- `src/main.cpp:12` — `SDL_Init(SDL_INIT_VIDEO)` guard.
- `src/main.cpp:58` — `SDL_DestroyWindow(window)` runs after `renderer.shutdown()` (line 57), preserving the required teardown order.

Notes:
- The i3 floating-window rule (`for_window [class="(?i)vk_template"] floating enable` in `~/.config/i3/config`) is the WM-side complement that makes the requested 1280×720 actually take effect on a tiling WM.
