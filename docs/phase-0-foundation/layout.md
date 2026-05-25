# Project layout

## ELI5

Think of the project directory like a well-organized kitchen. Every kind of thing has a drawer. Sharp knives don't go in with the dish towels; spices live near the stove, not under the sink. If a guest walks in and needs a wooden spoon, they should be able to *guess* which drawer to open. That's what a good code layout does: when you sit down tomorrow morning and need to add a new gameplay feature, you should know exactly which folder to open without thinking about it.

We have a drawer for raw ingredients (`src/` — the code that runs the game), a drawer for art and sound (`assets/`), a drawer for the cookbook (`docs/`, the book you're reading), a drawer for the daily food journal (`daily/`, a one-page-per-day log of what we cooked and what burned), and a drawer for tools that come from other kitchens (`third_party/`, where outside libraries land if we vendor them). The `build/` drawer is the dishwasher — full of clean output that the kitchen produced, totally regenerable, you'd never put it in the silverware drawer because tomorrow's dishwasher load will overwrite it.

Inside the main ingredients drawer (`src/`), we sort by *kind of cooking*: graphics code goes in `src/render/`, general engine plumbing goes in `src/core/`, gameplay will go in `src/game/`, networking in `src/net/`. Same logic — open the right sub-drawer, find what you need, no rummaging.

The visualization below shows the drawer layout. Solid arrows are "this folder contains these files/subfolders"; the build folder is dashed because it's regenerated output, not source you author.

```mermaid
flowchart TD
    Root["vulkan-template/"]
    Root --> CM["CMakeLists.txt"]
    Root --> CL["CLAUDE.md"]
    Root --> RM["ROADMAP.md"]
    Root --> Src["src/"]
    Root --> Inc["include/<br/>(empty: reserved for<br/>public headers)"]
    Root --> Sh["shaders/"]
    Root --> As["assets/"]
    Root --> Tp["third_party/"]
    Root --> Cm2["cmake/"]
    Root --> Pr["prompts/<br/>(AI-writable)"]
    Root --> Da["daily/<br/>(YYYYMMDD.daily.md)"]
    Root --> Do["docs/<br/>(this book)"]
    Root -.-> Bu["build/<br/>(gitignored, regenerated)"]

    Src --> Main["main.cpp"]
    Src --> Core["core/<br/>(input, time, ECS)"]
    Src --> Rend["render/<br/>(renderer.cpp/.hpp)"]
    Src -.future.-> Game["game/ (Phase 5+)"]
    Src -.future.-> Net["net/ (Phase 8+)"]

    Sh --> Sv["triangle.vert"]
    Sh --> Sf["triangle.frag"]

    Bu --> BuExe["vk_template (executable)"]
    Bu --> BuSh["shaders/*.spv"]
    Bu --> BuCC["compile_commands.json"]
```

## What we set up

```
vulkan-template/
├── CMakeLists.txt        — build configuration (Phase 0)
├── CLAUDE.md             — project notes loaded by AI sessions in this dir
├── ROADMAP.md            — phase / substep plan
├── src/                  — translation units (.cpp) and their headers (.hpp)
│   ├── main.cpp
│   ├── core/             — non-rendering subsystems (input, time, ECS, etc.)
│   └── render/
│       ├── renderer.cpp
│       └── renderer.hpp
├── include/              — public headers (currently empty; may stay empty)
├── shaders/              — GLSL source for vertex/fragment shaders
│   ├── triangle.vert
│   └── triangle.frag
├── assets/               — meshes, textures, sounds (mostly empty in Phase 2)
├── third_party/          — vendored dependencies (empty so far)
├── cmake/                — CMake helper modules (empty so far)
├── prompts/              — saved original prompts for AI sessions
├── daily/                — one Markdown file per working day
├── docs/                 — this book (MkDocs source)
└── build/                — CMake/Ninja output (gitignored)
```

Most of these are present from day one; some (`cmake/`, `third_party/`) exist as empty placeholders for when they're needed.

## Why these choices

The layout follows the most common "modern small C++ project" shape with one or two deliberate deviations. A few choices are worth justifying because they cut against habits a Python dev might bring.

### Subsystem-grouped `src/`, not flat

You could put every `.cpp` directly under `src/` and let filenames do the disambiguating: `src/renderer.cpp`, `src/input.cpp`, `src/vehicle.cpp`. That works at five files and falls over by twenty.

Instead, we group by subsystem:

- `src/render/` — Vulkan-facing code. The renderer itself, GPU resource helpers, shader loaders.
- `src/core/` — engine-agnostic infrastructure. Logging, time/clock, math helpers, input plumbing.
- `src/game/` (when it appears in Phase 5) — gameplay code. Vehicles, weapons, match state.
- `src/net/` (when it appears in Phase 8) — networking.

The win is that "where does this file go?" becomes obvious. New Vulkan helper → `src/render/`. New input handler → `src/core/`. New weapon implementation → `src/game/`. You don't have to scan the entire `src/` directory listing to remember what's already there.

Subdirectories also map cleanly onto namespaces (`vkt::render::`, `vkt::core::`) if we ever want them; we don't enforce that today, but the path is open.

### `include/` exists but is empty

A classic library layout splits public headers (`include/`) from implementation (`src/`). The motivation is: when someone *consumes* your library, they `#include <yourlib/foo.hpp>` from `include/`, and they shouldn't see anything else.

For a single-executable project, there is no external consumer. Every header is "internal." Splitting public and private adds friction (you jump between `include/foo/bar.hpp` and `src/foo/bar.cpp` every edit) for zero gain.

So we keep headers next to their `.cpp` files in `src/`. `src/render/renderer.hpp` lives next to `src/render/renderer.cpp`. The `include/` directory is reserved for the day this project either becomes a library or spawns one (the `vulkan-cpp-template` extraction milestone after Phase 3). Until then it's an empty directory that documents the option.

If you find yourself reaching for `include/`, the question to ask is: "is this header genuinely consumed by something outside `src/`?" Almost always the answer is no, and it belongs next to its `.cpp`.

### Source headers use `.hpp`, not `.h`

`.h` traditionally signals "C header" — it could be included from either C or C++. `.hpp` signals "this is C++ only." Since we're a C++-only project, `.hpp` makes the language explicit and avoids any accidental "I tried to include this from C and got 6,000 lines of template errors" mishaps. Mostly cultural, but worth picking a convention and sticking to it.

### `build/` is gitignored

Everything under `build/` is generated. Object files, the linked executable, compiled shaders, `compile_commands.json`, CMake's own caches and scripts — all of it. Checking any of it in would just create merge conflicts and bloat history.

The `build/` directory is recreatable in one command (`cmake -S . -B build -G Ninja`), so losing it is harmless. That recreatability is why the `.gitignore` can be aggressive about excluding it.

### `prompts/` is the writable-by-AI exception

The collaboration rules in `CLAUDE.md` say the human types all code by hand — Claude shows code blocks in chat, you type them into files. `./prompts/` is the one directory where Claude can `Write` directly. It holds saved kickoff prompts and documentation generation prompts. Nothing in `prompts/` is consumed at build time; it's project archaeology.

### `daily/` and `docs/`

`daily/` is the project journal. One Markdown file per working day, named `YYYYMMDD.daily.md` (e.g. `daily/20260504.daily.md`). End-of-session: append what changed, decisions made, open items. Start-of-session: read the most recent file. This is how context carries across sessions — `daily/` is the durable record, `CLAUDE.md` is the stable project guide.

`docs/` is this book — a MkDocs site, with `mkdocs.yml` *inside* `docs/` rather than at the project root, so the documentation layer is entirely self-contained. The Phase 0-3 chapters describe code that already exists; later chapters are forward-looking.

## The mechanics

### Where does this new `.cpp` go?

- *Rendering* (Vulkan, GLSL helpers, GPU asset loading) → `src/render/`.
- *General engine* (input, math, log, time) → `src/core/`.
- *Gameplay* (player state, projectiles, match flow) → `src/game/` (Phase 5+).
- *Networking* → `src/net/` (Phase 8+).
- *The main loop and entry point* → `src/main.cpp` (singular; stays small).

### Where does this new `.hpp` go?

Right next to the `.cpp` it pairs with, in the same `src/...` subdir. Do not mirror to `include/` — that's reserved for *public* headers, which we don't have any of yet.

### Where does this new asset go?

- Mesh → `assets/meshes/`
- Texture → `assets/textures/`
- Sound → `assets/sounds/`
- Music → `assets/music/`

Create the subdirectory on first use. Don't pre-create empty directories — `git` won't track them anyway without a placeholder file.

### Where does this new shader go?

`shaders/`. Then edit `CMakeLists.txt` to append the filename to `SHADER_SOURCES`. Rebuild. See [CMake and Ninja](cmake-and-ninja.md#the-canonical-cmakeliststxt) for the relevant block.

### File naming

- C++ source/header: `lower_snake_case.cpp` / `lower_snake_case.hpp`.
- GLSL: `lower_snake_case.{vert,frag,comp,...}`. The extension distinguishes the shader stage.
- CMake: `CMakeLists.txt` (canonical) at every directory you want CMake to descend into. We only have the one for now.
- Daily logs: `YYYYMMDD.daily.md` (e.g. `20260524.daily.md`).
- Documentation: `kebab-case.md` (e.g. `cmake-and-ninja.md`).

### The `vkt` namespace

All project code lives in `namespace vkt { ... }`. Three letters, easy to type, recognizable. The renderer is `vkt::Renderer`. Free helpers go in `vkt::` (or `vkt::detail::` if internal but cross-translation-unit).

For translation-unit-local helpers (functions a `.cpp` uses internally and nobody else should see), wrap them in an anonymous namespace (`namespace { ... }`) inside the `.cpp` itself.

### Path conventions in code

- `std::filesystem::path` for any path manipulation that isn't a fixed asset string. (We don't have any path manipulation yet; Phase 4 will introduce it.)
- No hardcoded `/` separators in dynamic paths. Use `path::operator/` to build them.
- Asset paths are relative to either the executable directory or a project-root constant. Phase 0–2 code loads `build/shaders/triangle.vert.spv` with a relative path that assumes the current working directory is the project root — that's a known limitation, to be fixed when we introduce proper asset paths in Phase 3+.

## Common pitfalls

- **Creating a new `.cpp` and forgetting to add it to `add_executable(...)` in `CMakeLists.txt`.** The file sits on disk, compiles nothing, and you get link errors about missing symbols. Always edit `CMakeLists.txt` when adding a source file.
- **Putting an internal header in `include/` "because that's where headers go."** Then you have two header directories and cross-includes get confusing. Internal headers go in `src/` next to their `.cpp`. `include/` is for the day we have an actual library to publish.
- **Committing `build/` by accident.** Make sure `.gitignore` has `build/` (the project does). If you ever see hundreds of files in `git status` after a build, check the gitignore.
- **Creating empty `assets/meshes/`, `assets/textures/`, `assets/sounds/` ahead of time.** Git doesn't track empty directories. They vanish on the next clone. Don't bother creating them until you have a file to put inside.
- **Confusing `daily/` with `docs/`.** `daily/` is journal-style notes you write in-session and never substantially revise. `docs/` is the curated reference book — stable, structured, edited carefully. Don't dump stream-of-consciousness into `docs/`; don't try to make `daily/` polished.
- **Putting AI-generated content in source directories.** The collaboration rule is that source-like content (`.cpp`, `.hpp`, `CMakeLists.txt`, shaders) is typed by the human. `prompts/` is the one exception where AI tools can write directly. If you need AI assistance with source, the loop is: AI shows code in chat → human types it → file exists.

## Cross-references

- [CMake and Ninja](cmake-and-ninja.md) — how the build picks up files from this layout.
- [Cross-platform notes](cross-platform-notes.md) — how paths and filesystem code stay portable across OSes.
- [Conventions](../conventions.md) — naming, comments, daily-log format.

## Current context

_As of 2026-05-24._

Live state:
- Directories that actually exist at the project root: `src/` (with `src/core/` and `src/render/` subdirs; `src/main.cpp` plus the renderer pair), `include/` (with an empty `core/` subdir, no files), `shaders/` (`triangle.vert`, `triangle.frag`), `assets/` (empty), `third_party/` (empty), `cmake/` (empty), `prompts/` (one saved kickoff prompt), `daily/`, `docs/`, `build/` (gitignored). Tooling/cache dirs also present: `.cache/`, `.venv-docs/`, `.claude/`.
- New top-level files since this chapter was first written: `RUNBOOK.md` at the project root (added 2026-05-24) for environment/build runbook notes, and the `.clangd` config also at the root (2026-05-24).
- `src/game/` and `src/net/` are still planned-not-created; they appear in Phases 5 and 8 of the roadmap.

Notes:
- `assets/`, `third_party/`, `cmake/`, and `include/core/` remain empty placeholders — nothing has needed them yet through mid-Phase 3.
