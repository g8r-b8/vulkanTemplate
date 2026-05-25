# Phase 0 — Foundation

Phase 0 is the boring-but-load-bearing phase: pick a language, a build system, a window/input library, a math library, a shader compiler, a renderer API, and a directory layout — then commit. Nothing here is easy to swap out later, which is exactly why it's worth being deliberate before any "real" code gets written.

If you've come from Python, the gut reaction is "just `pip install` something and start." C++ doesn't work that way: there's no canonical package manager, no canonical build tool, no canonical project layout. You assemble the stack yourself. Phase 0 is the record of which pieces we picked and why.

## ELI5

Imagine you're about to build a house. Before you swing a single hammer, you choose what the house is made of (wood vs brick), what tools you'll use (hand tools vs power tools), where the kitchen and bedrooms will live on the floor plan, and which neighborhoods (countries, climates) the house has to survive in. None of that is "building" yet — but every later decision rests on it. Move the kitchen wall after the plumbing is in and you're tearing up floor; pick brick after you've already framed in wood and you're starting over.

Phase 0 is the floor-plan-and-materials meeting for the game. The "materials" are the programming language (C++) and the libraries we'll lean on (one to draw graphics, one to listen for the keyboard, one to do math). The "tools" are the build system — the thing that takes raw blueprints (source files) and assembles them into a finished product (the running game). The "floor plan" is the directory layout: which folder holds the engine, which holds the gameplay, which holds the art assets.

We also commit upfront to building a house that works in two climates at once: Linux and Windows. It's much easier to pour the foundation level on both than to come back later and retrofit. So even though no one ever sees a window or a triangle in Phase 0, every choice here gets paid back tenfold every day after.

## What we set up

By the end of Phase 0 the project had:

- A `CMakeLists.txt` at the project root that finds Vulkan, SDL2, GLM, and the `glslc` shader compiler on whatever machine we're on, builds `src/main.cpp` into a `vk_template` executable, and compiles every `shaders/*.{vert,frag}` to SPIR-V into `build/shaders/`.
- The directory layout we still use: `src/`, `include/`, `shaders/`, `assets/`, `third_party/`, `cmake/`, `prompts/`, `build/`, `daily/`, `docs/`.
- A bare `int main()` that doesn't yet do anything graphical.
- A cross-platform commitment: Linux (Arch) is primary dev, Windows is a first-class target, macOS is explicitly out of scope.

No window, no Vulkan calls. The exit criterion was simply that `cmake --build build` succeeds and `./build/vk_template` runs and returns status 0. That's it. Phase 1 is where the SDL window appears.

## Why these choices

| Concern | Choice | Why |
|---|---|---|
| Language | **C++20** | Designated initializers (`.field = value` struct construction) make Vulkan code dramatically more readable. Concepts and ranges help in places. C++17 would technically work; C++20 is the right floor in 2026. |
| Build | **CMake + Ninja** | CMake is the de-facto cross-platform C++ build system — every major library ships `find_package` support. Ninja is a fast build *executor* that CMake can generate files for. Together they give fast incremental builds on both Linux and Windows. |
| Window / input | **SDL2** | A full platform-abstraction layer: windowing, keyboard, mouse, gamepads, audio, timers, threading helpers. The game needs all of those eventually (controller support, gamepad rumble, audio), so picking the heavier abstraction up front saves rework. |
| Math | **GLM** (`GLM_FORCE_DEPTH_ZERO_TO_ONE`) | Header-only, designed to match GLSL types (so `vec3` / `mat4` mean what you expect). The flag matters because GLM defaults to OpenGL's `-1..1` clip-space Z and Vulkan uses `0..1`; without the flag, perspective matrices come out wrong. |
| Shader compiler | **`glslc`** | Bundled with the Vulkan SDK. Compiles GLSL to SPIR-V (the bytecode Vulkan actually consumes). |
| Renderer | **Vulkan 1.3** + validation layers | Cross-platform, low-level, explicit. Hard to learn, but the explicit-ness means once it works, it works the same on both target platforms. Validation layers are a free safety net during development. |
| Target platforms | **Linux + Windows** | Both first-class. No Linux-only code, no Windows-only code without `#ifdef`. macOS is excluded — see [Cross-platform notes](cross-platform-notes.md). |

Visually, the locked stack fans out like this — game code on top, hardware on the bottom, with each layer talking only to the layer immediately below it:

```mermaid
flowchart TD
    Game["Vulkan Template (C++20 source)"]
    SDL["SDL2<br/>(window, input, audio)"]
    GLM["GLM<br/>(vec/mat math)"]
    Vulkan["Vulkan 1.3<br/>(graphics API)"]
    GLSLC["glslc<br/>(GLSL &rarr; SPIR-V)"]
    Shaders["shaders/*.vert,*.frag"]
    CMake["CMake + Ninja<br/>(build)"]
    OS["OS: Linux (Arch) / Windows"]
    GPU["GPU + drivers"]

    Game --> SDL
    Game --> GLM
    Game --> Vulkan
    Shaders --> GLSLC --> Vulkan
    CMake -.builds.-> Game
    SDL --> OS
    Vulkan --> GPU
    OS --> GPU
```

The dashed line from CMake is a reminder that CMake isn't *called from* the game at runtime — it's the thing that turns the source into the executable in the first place. Everything else is a runtime dependency.

A few of these deserve more colour:

### Why SDL2 over GLFW

vulkan-tutorial.com (the canonical Vulkan walkthrough) uses GLFW. GLFW is smaller, simpler, and squarely focused on opening a window for an OpenGL or Vulkan context. SDL2 is the larger toolkit — it also gives you audio, gamepads, threading helpers, and timers. Phases 5+ of this game need controller support, mouse capture, and audio. Migrating from GLFW to SDL2 mid-project to get those would be painful; starting on SDL2 means we just `#include <SDL2/SDL.h>` and the rest of the toolkit is there. The Vulkan-relevant bits translate directly: anywhere the tutorial says `glfwGetRequiredInstanceExtensions` or `glfwCreateWindowSurface`, we use `SDL_Vulkan_GetInstanceExtensions` or `SDL_Vulkan_CreateSurface`. The shape of the calls is the same.

### Why C++20 specifically

The Vulkan API is dozens of `VkSomethingCreateInfo` structs with ten-plus fields each. In C++17:

```cpp
VkBufferCreateInfo info{};
info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
info.size = size;
info.usage = usage;
info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
```

In C++20, designated initializers let you write the same thing in one expression:

```cpp
VkBufferCreateInfo info{
    .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
    .size = size,
    .usage = usage,
    .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
};
```

Across a Vulkan codebase that's hundreds of these, the readability win is huge — and the second form looks comfortingly like Python keyword arguments.

### Why CMake + Ninja

CMake gets a lot of (deserved) criticism for its syntax. It's still the right pick because:

1. Every C++ library ships CMake support. Pulling in a new dependency is one `find_package` line.
2. It generates project files for whichever native build tool you prefer — Ninja, Make, Visual Studio, Xcode. Same source, different generators.
3. It produces `compile_commands.json`, which the language server (clangd, used by AstroNvim) needs for code intelligence.

Ninja is the fastest practical generator for command-line builds and is the right default. You could substitute Make if Ninja isn't available; everything else works the same.

## The mechanics (read these in order)

The three chapters in this section unpack each piece concretely:

1. **[CMake and Ninja](cmake-and-ninja.md)** — what CMake is (a build system *generator*, not a build system), what Ninja does, a full annotated walk-through of the project's `CMakeLists.txt`, the configure/build cycle (`cmake -S . -B build -G Ninja` once, then `cmake --build build` forever after), how `compile_commands.json` plugs into clangd, and the common pitfalls (forgetting to reconfigure after adding a new `.cpp` file, etc.).

2. **[Project layout](layout.md)** — what lives in `src/`, `include/`, `shaders/`, `assets/`, `third_party/`, `cmake/`, `prompts/`, `build/`, `daily/`, and `docs/`. Why we group `src/` by subsystem (`src/render/`, `src/core/`) rather than flat. Why `include/` exists but is empty. Why `build/` is gitignored.

3. **[Cross-platform notes](cross-platform-notes.md)** — the rules that keep both targets building from one source. `std::filesystem` over POSIX paths, no platform-specific syscalls without `#ifdef`, no hardcoded `/` separators. How `find_package` behaves on each platform. Why macOS is off the table. What Phase 10 will eventually handle (Windows packaging, GitHub Actions cross-build).

Read them in that order; each leans on the previous one.

## Common pitfalls

The Phase 0 pitfalls are mostly "I didn't realize I had to do that":

- **Configuring once and never again.** New to CMake users assume `cmake -S . -B build -G Ninja` is a one-time setup. It's the *configure* step; you re-run it only when something fundamental changes (new generator, fresh checkout, deleted `build/`). The day-to-day command is `cmake --build build`, which auto-reconfigures when `CMakeLists.txt` changes.
- **Confusing build dir with source dir.** All build output lives in `build/`. Never edit anything in `build/` by hand; it gets clobbered. Source is at the project root and under `src/`.
- **Forgetting that `find_package(SDL2)` only finds *installed* SDL2.** On Linux this is `pacman -S sdl2`. On Windows it's the libsdl.org dev libraries or vcpkg. There's no "fetch SDL2 from the internet at configure time" unless you explicitly add a FetchContent block, which we don't.
- **Picking C++17 by accident.** If you forget `set(CMAKE_CXX_STANDARD 20)`, designated initializers won't compile and you'll wonder why your Vulkan struct syntax errors. The line is in the project's CMakeLists; don't remove it.
- **Treating Linux-only as "good enough for now."** The cross-platform commitment is upfront. Writing POSIX-only code "to fix later" creates technical debt that compounds — every later refactor has to keep the Linux assumption working. Just write portable code from day one; see [Cross-platform notes](cross-platform-notes.md).

## Cross-references

- `./CLAUDE.md` (project root) — short reference for the same decisions.
- `./ROADMAP.md` (project root) — Phase 0 entry, plus the cross-cutting cross-platform section.
- [Conventions](../conventions.md) — comment style (`//` vs `///`), patch/diff format used in code blocks.
- [Phase 1 — Window and event loop](../phase-1-window-and-event-loop/index.md) — first time we actually open a window.
- [Vulkan primer](../vulkan-primer/index.md) — the mental model for everything Phase 2 builds.

## Current context

_As of 2026-05-24._

Live state:
- Tech stack locked since 2026-05-03 and unchanged: C++20, CMake + Ninja, SDL2, GLM, Vulkan 1.3, glslc. All decisions in the table above match the actual `CMakeLists.txt` at the project root.
- Development happens exclusively on Linux (Arch). The `vk_template` binary builds and runs there each session; the current state is mid-Phase 3 (UBOs wired through; spinning MVP next).

Notes:
- Windows is still a first-class target on paper but has not been brought up in practice — no Windows machine has touched the source tree yet. The portability rules from this chapter are being followed prospectively rather than verified.
