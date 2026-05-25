# Vulkan C++ Template — project notes for Claude

This file is loaded as context for any Claude session in this directory. Keep it tight.

## What this is

A Vulkan/C++/SDL2 starter template. Fork this for new 3D graphics projects. Ships with the Vulkan bringup, descriptor sets, depth buffer, free-look camera, and the texture-loading pipeline already in place. Phase 0–3 of a typical graphics project are pre-built; your project starts at Phase 4 (asset pipeline, game logic, whatever your domain calls for).

Extracted from a hands-on learning project; the textbook docs site under `docs/` is the primary deliverable alongside the code — chapters cover each substep at textbook depth (concept → mechanics → annotated code → pitfalls → spec links → math derivations where applicable).

## Tech stack (locked)

- **Language**: C++20 (designated initializers + concepts — required for Vulkan structs).
- **Build**: CMake + Ninja.
- **Window/input**: SDL2.
- **Math**: GLM with `GLM_FORCE_DEPTH_ZERO_TO_ONE` (Vulkan clip-space Z is 0..1).
- **Shaders**: glslc.
- **Renderer**: Vulkan 1.3, validation layers in non-NDEBUG builds.
- **Target**: cross-platform (Linux + Windows). Code rules: `std::filesystem` over POSIX paths, no platform-specific syscalls without `#ifdef`, no hardcoded `/`-separators in asset paths.

## Layout

```
src/             (main.cpp, render/, core/ subdirs by subsystem)
include/         (public headers — currently empty, may be unused)
shaders/         (GLSL source, compiled to SPV at build time)
assets/          (test texture etc.)
third_party/     (stb_image.h)
cmake/
docs/            (mkdocs Material textbook reference)
build/           (cmake build dir, gitignored)
```

## Build & run

```
cmake -S . -B build -G Ninja     # configure (once per fresh checkout)
cmake --build build              # incremental
./build/vk_template              # ESC or window-close to exit
```

## Collaboration conventions

Starter conventions for when you fork this template; adjust per project.

- **Comment convention** for code shown in chat tutorials:
  - `// comment` — text typed into the file (real, persistent).
  - `/// comment` — text read but NOT typed (pedagogical annotations). Lives only in chat, never in source.
  - Be generous with `///` on first appearance of any C++/Vulkan idiom for learners coming from higher-level languages.
- **Patch/diff convention for mid-file edits**: include 1–3 lines of surrounding *unchanged* context as anchors, and prefix each *new* line with `+ `. Type the line content but NOT the leading `+`.
  - Example:
    ```
      pick_physical_device();
    + create_logical_device();
      std::fprintf(stderr, "Vulkan setup ok so far.\n");
    ```
- **Default to no `//` comments** unless the *why* is non-obvious.
- **`// TODO(template):` markers** flag intentional template-vs-game tradeoffs; grep at extraction-time when forking. See ROADMAP.

## Editor / tooling

- The repo ships with a `.clangd` config at the root pointing clangd at `build/` for `compile_commands.json` and turning off the heaviest per-keystroke work (UnusedIncludes / MissingIncludes / ClangTidy / InlayHints).
- Indent overrides for treesitter cpp (if relevant for your editor) belong in your editor config, not the project.

## Keeping ROADMAP.md current

`ROADMAP.md` is the source of truth for "what's done / in progress / planned" in this project. Treat it as a living checklist — update it as substeps land, not in batches.

**Status legend:** ✅ done · 🟡 in progress · ⬜ planned.

**When you complete a substep**, edit its line in `ROADMAP.md`:

- Flip the leading marker from `⬜` (or `🟡`) to `✅`.
- Optionally append a date and a one-line description of *what actually landed* (matters when the implementation diverged from the original plan):

  ```
  - ⬜ 4.2 mesh loading (glTF or OBJ)
  ```
  becomes
  ```
  - ✅ 4.2 mesh loading (2026-06-04) — `tinygltf` reader → MeshAtlas with shared
    vertex + index buffers; per-mesh draw offsets; tangents auto-generated when
    absent from source.
  ```

**When you start a substep that will span multiple sessions**, mark it `🟡 in progress` and add a sub-bullet listing what's left. Convert to `✅` once done.

**When you split a substep mid-flight** (because it grew bigger than expected), nest the children under the parent and mark each independently:

```
- 🟡 4.2 mesh loading (glTF or OBJ)
  - ✅ 4.2a reader pass: tinygltf integration, vertex stream extraction
  - 🟡 4.2b tangent generation for normal mapping
  - ⬜ 4.2c MeshAtlas with shared vertex + index buffers
```

**When a phase closes**, flip the phase header's marker too (the `## Phase 4 — Asset pipeline 🟡` → `✅`).

**Out-of-scope items** belong at the bottom under a "Locked out" section, with a one-line reason.

Add `// TODO(template):` markers inline in source for intentional shortcuts that future projects forking from this template should revisit. They're grep-able and act as the extraction punch-list.
