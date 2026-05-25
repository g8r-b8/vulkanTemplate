# CMake and Ninja

## ELI5

Imagine you want to bake a cake, but instead of baking it yourself you write down the *recipe* (ingredients, oven temperature, mixing order) and hand it to a kitchen helper. The helper translates your recipe into a step-by-step worklist for the actual cook — chop this, preheat that, combine these — and then a fast, no-nonsense cook does each step in the right order. If you change one ingredient tomorrow, the helper updates the worklist, and the cook only redoes the steps that depend on what changed.

CMake is the helper. It reads your `CMakeLists.txt` (the recipe — "I want an executable called vk_template made from these source files, and it needs the Vulkan and SDL2 ingredients") and writes out a low-level worklist of compile-this, link-that commands. Ninja is the cook: it executes that worklist as fast as possible, skipping any step whose inputs haven't changed.

You almost never talk to Ninja directly. You write the recipe (CMakeLists.txt), tell CMake "set up a kitchen in the `build/` directory" once, and from then on you just say "build" and CMake quietly nudges Ninja to bring the kitchen up to date. The reason the dance exists — recipe author, worklist generator, fast worklist executor — is that the worklist depends on your machine (where Vulkan lives, which compiler you have), but the recipe shouldn't. Same recipe, different kitchens.

The configure-then-build flow looks like this:

```mermaid
flowchart LR
    A["CMakeLists.txt<br/>(the recipe)"] -->|cmake -S . -B build -G Ninja| B["CMake configure<br/>(find Vulkan, SDL2, GLM, glslc)"]
    B -->|generates| C["build/build.ninja<br/>(the worklist)"]
    C -->|cmake --build build| D["Ninja executor"]
    D -->|invokes| E["compiler (gcc/clang/msvc)<br/>+ linker<br/>+ glslc"]
    E -->|produces| F["build/vk_template<br/>build/shaders/*.spv"]
    A -.changes trigger reconfigure.-> B
```

The dashed loop is the auto-reconfigure: if `CMakeLists.txt` changes, the next `cmake --build build` notices and re-runs the configure step before building. Day-to-day you only ever type `cmake --build build`.

## What we set up

A build system that:

1. Finds Vulkan, SDL2, GLM, and the `glslc` shader compiler on whatever machine we're on (Linux today, Windows when a Windows box appears).
2. Compiles `src/main.cpp` + `src/render/renderer.cpp` into a `vk_template` executable with C++20, warnings on, and the GLM Vulkan-compatibility defines set.
3. Compiles every shader listed under `shaders/` to SPIR-V into `build/shaders/`, automatically, as a dependency of the executable.
4. Re-runs its own configure step when `CMakeLists.txt` changes — you almost never need to "reconfigure" by hand.
5. Emits `compile_commands.json` so clangd (the language server AstroNvim uses) can do code intelligence on the project.

The whole thing fits in ~65 lines of `CMakeLists.txt` at the project root.

## Why these choices

Coming from Python, the obvious question is "why is this so complicated?" Three things to internalize:

- **There is no canonical Python `setup.py` equivalent in C++.** Or rather, there are about ten of them. CMake is the one that won — every library you'll want to use ships CMake support, so you essentially have to learn it.
- **CMake is a *generator*, not a build system.** It reads `CMakeLists.txt` and writes out native build files for whichever back end you pick (Ninja, GNU Make, Visual Studio, Xcode). The "build system" that actually runs the compiler is the back end. You never invoke the back end directly; you go through CMake.
- **Ninja is the fastest practical back end.** Smaller and faster than Make for the same job, especially for incremental builds. Worth the install (`pacman -S ninja` on Arch; bundled with Visual Studio on Windows).

You could write a `Makefile` by hand instead — for two files it's actually shorter. But Make doesn't know how to find `Vulkan::Vulkan` for you (CMake's `find_package(Vulkan)` does the platform-specific lookup), doesn't generate `compile_commands.json`, and means MSYS/MinGW on Windows. CMake-with-Ninja gives you "same source, different generator" portability. The trade-off of learning CMake's idiosyncrasies once pays off the first time you add a dependency.

Ninja's input format is intentionally not human-friendly — it's optimized for the *generator* (CMake) to write fast and for the executor to parse fast. You'll never read or write a Ninja file by hand.

## The mechanics

### The canonical `CMakeLists.txt`

This is the real file at the project root, annotated. Remember: `///` lines are pedagogical commentary — they don't exist in the real file.

```cmake
cmake_minimum_required(VERSION 3.20)
project(vulkan_template LANGUAGES CXX)
/// project() must come after cmake_minimum_required and before anything
/// that uses CMake variables like CMAKE_SOURCE_DIR.

# C++20
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
/// EXTENSIONS OFF asks the compiler for -std=c++20 not -std=gnu++20.
/// Better for cross-platform portability — no GCC-specific syntax slips in.

# compile_commands.json (for clangd, IDE intellisense, etc.)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Vulkan REQUIRED)
find_package(SDL2 REQUIRED)
find_package(glm REQUIRED)
/// REQUIRED means "fail the configure step if missing." Without REQUIRED,
/// CMake silently continues with the package variables unset, and you get
/// a confusing link error later instead of a clear "Vulkan not found" up front.

add_executable(vk_template
  src/main.cpp
  src/render/renderer.cpp
)
/// add_executable lists the source files explicitly. We deliberately do
/// NOT use file(GLOB ...) here — globbing means CMake only notices new
/// files on reconfigure, and that's a footgun. Explicit list = obvious.

target_include_directories(vk_template PRIVATE
  include
  src
  /// src is on the include path so we can write
  ///     #include "render/renderer.hpp"
  /// instead of relative-path gymnastics from src/main.cpp.
)

target_link_libraries(vk_template PRIVATE
  Vulkan::Vulkan
  SDL2::SDL2
  glm::glm
  /// "Modern CMake" style: imported targets (the ones with :: in the name)
  /// carry their own include paths AND link flags. We don't need to
  /// separately add Vulkan_INCLUDE_DIRS or SDL2_LIBRARIES — just link.
)

target_compile_definitions(vk_template PRIVATE
  GLM_FORCE_DEPTH_ZERO_TO_ONE
  /// GLM defaults to OpenGL's -1..1 clip-space Z. Vulkan uses 0..1.
  /// This define makes glm::perspective() produce Vulkan-correct matrices
  /// out of the box. Get this wrong and your scene renders inside-out
  /// or with z-fighting.
  GLM_FORCE_RADIANS
  /// We always pass radians to GLM. Belt and suspenders.
)

target_compile_options(vk_template PRIVATE
  -Wall -Wextra -Wpedantic -Wno-missing-field-initializers
  /// The -Wno-missing-field-initializers opt-out is specifically so that
  /// designated-initializer code (the Vulkan struct style) doesn't drown
  /// us in warnings about every field we deliberately leave at default.
)
```

That's the executable. The remainder of the file deals with shader compilation:

```cmake
find_program(GLSLC glslc REQUIRED)
/// find_program looks in PATH for the named binary. REQUIRED makes the
/// configure step fail loudly if glslc isn't installed.

set(SHADER_SRC_DIR ${CMAKE_SOURCE_DIR}/shaders)
set(SHADER_OUT_DIR ${CMAKE_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${SHADER_OUT_DIR})

set(SHADER_SOURCES
  triangle.vert
  triangle.frag
)

set(SPV_FILES "")
foreach(SHADER ${SHADER_SOURCES})
  set(SRC ${SHADER_SRC_DIR}/${SHADER})
  set(OUT ${SHADER_OUT_DIR}/${SHADER}.spv)
  add_custom_command(
    OUTPUT ${OUT}
    COMMAND ${GLSLC} ${SRC} -o ${OUT}
    DEPENDS ${SRC}
    COMMENT "glslc ${SHADER}"
    VERBATIM
  )
  list(APPEND SPV_FILES ${OUT})
endforeach()

add_custom_target(shaders DEPENDS ${SPV_FILES})
add_dependencies(vk_template shaders)
```

Reading that bottom block: we loop over the shader list and generate one `add_custom_command` per shader. Each command says "to produce `build/shaders/triangle.vert.spv`, run `glslc shaders/triangle.vert -o build/shaders/triangle.vert.spv`, and re-run whenever `shaders/triangle.vert` is newer than the output." Then `add_custom_target(shaders DEPENDS ${SPV_FILES})` creates a meta-target whose only job is "make sure all those `.spv` files exist." Finally `add_dependencies(vk_template shaders)` makes the executable depend on that target, so building `vk_template` rebuilds shaders first if any changed.

To add a new shader: drop it in `shaders/`, append the filename to `SHADER_SOURCES`, rebuild. CMake re-detects on the next build.

### The configure / build cycle

The two commands you'll actually type:

```bash
# Configure — once per fresh checkout, or after deleting build/, or when
# switching generator. Reads CMakeLists.txt, writes Ninja files to build/.
cmake -S . -B build -G Ninja
/// -S: source dir (where CMakeLists.txt lives)
/// -B: build dir (where output goes — gitignored)
/// -G: generator (Ninja vs "Unix Makefiles" vs "Visual Studio 17 2022" etc.)

# Build — every day, every change. Re-runs the configure step automatically
# if CMakeLists.txt has changed since last build.
cmake --build build

# Run:
./build/vk_template

# Reset to a clean slate:
rm -rf build
```

There's no `./configure`, no `make distclean`, no `setup.py develop`. CMake watches `CMakeLists.txt` and the files it `include()`s; if any of them changes, the next `cmake --build build` re-runs configure for you before building. You just keep typing `cmake --build build` and everything stays in sync.

### `compile_commands.json` and clangd

`set(CMAKE_EXPORT_COMPILE_COMMANDS ON)` makes CMake emit `build/compile_commands.json` — a JSON array where each entry is "this source file, compiled with these flags, in this directory." Language servers consume it to know *exactly* how the project is built, so they give accurate diagnostics.

AstroNvim ships clangd as the C++ language server. On startup in this project, clangd walks up from the file you opened looking for `compile_commands.json`; it finds it in `build/` and uses it. Code completion, jump-to-definition, error squiggles — all of those are powered by this file.

If clangd starts giving nonsense errors ("unknown type `VkInstance`" while the project obviously builds), the first thing to check is whether `build/compile_commands.json` exists and is current. Re-run `cmake -S . -B build -G Ninja` to regenerate it.

### Debug vs Release

Pass `-DCMAKE_BUILD_TYPE=Debug` (default) or `-DCMAKE_BUILD_TYPE=Release` at configure time. Convention: `build/` for debug, `build-release/` for release — use separate directories rather than switching types in place. Debug builds have `NDEBUG` undefined, which is how the renderer detects "turn on Vulkan validation layers." Release builds have `NDEBUG` defined, validation off, optimizations on. **Always develop in Debug.** Switch to Release only to measure performance or verify no Debug-only behavior is masking a bug.

## Common pitfalls

- **The `CMAKE_EXPORT_COMPILE_CCOMMANDS` typo.** That extra C in `CCOMMANDS` was a real bug in the original `CMakeLists.txt`, caught on 2026-05-04. Symptom: clangd reports errors that don't match what the build sees, because clangd is operating without a `compile_commands.json` (the file never got generated). If your language server seems confused, check this variable name first.
- **Forgetting to reconfigure after adding a new `.cpp` file.** Since we list sources explicitly in `add_executable(...)`, a new source file requires editing `CMakeLists.txt`. CMake watches `CMakeLists.txt`, so the next `cmake --build build` auto-reconfigures. But if you forget to add the file to the list, it never compiles even though it's on disk. Symptom: link errors about missing symbols defined in your new file.
- **Confusing build dir vs source dir.** `build/` is generated output. Never edit files in `build/` directly — your changes get wiped on the next configure or build. Source lives at the project root and under `src/`.
- **`find_program(GLSLC glslc)` without `REQUIRED`.** Without `REQUIRED`, a missing `glslc` silently sets the `GLSLC` variable to `GLSLC-NOTFOUND`. Then the custom command runs `GLSLC-NOTFOUND triangle.vert -o ...` and fails with a confusing error about an unknown command. Always pass `REQUIRED` to `find_program` and `find_package` when the build genuinely needs the dependency.
- **Building Release accidentally and losing validation.** Symptoms: weird crashes with no Vulkan diagnostic output, behavior that "works on my machine" disagrees with documentation. Check `CMAKE_BUILD_TYPE` first.
- **Switching build types in the same build directory.** CMake caches the build type. Switching from Debug to Release inside `build/` is unreliable. Use separate directories.
- **Cached `find_package` results going stale.** If you install Vulkan SDK after configuring the project, the cached "not found" result lingers. Fix: `rm -rf build` and reconfigure.
- **Ninja not installed.** `cmake -G Ninja` fails with "Could not find Ninja." Either install it (`pacman -S ninja`) or fall back to `-G "Unix Makefiles"`.

## Cross-references

- [Project layout](layout.md) — why source lives where it does.
- [Cross-platform notes](cross-platform-notes.md) — what changes (and what doesn't) when you bring this build up on Windows.
- [Conventions](../conventions.md) — comment style used in the annotated `CMakeLists.txt` above.
- [Substep 2.8b — Shaders and pipeline](../phase-2-vulkan-bringup/2.8b-shaders-and-pipeline.md) — where the compiled `.spv` files are actually loaded at runtime.

## Current context

_As of 2026-05-24._

Live state:
- `CMakeLists.txt` is ~68 lines and matches the annotated walk-through above. Key anchors: `project(vulkan_template LANGUAGES CXX)` on line 2; C++20 setup on lines 5-7; `set(CMAKE_EXPORT_COMPILE_COMMANDS ON)` on line 10; `find_package(Vulkan|SDL2|glm REQUIRED)` on lines 12-14; `add_executable(vk_template ...)` on lines 16-19 (still just `src/main.cpp` + `src/render/renderer.cpp`); GLM defines on lines 32-35; the `glslc` shader-compile custom target on lines 41-67 (`SHADER_SOURCES` still just `triangle.vert` + `triangle.frag`).
- `compile_commands.json` is emitted into `build/`, not the project root. A `.clangd` config file was added at the project root on 2026-05-24 with `CompilationDatabase: build` so clangd finds it without symlinks or env vars.

Notes:
- The Windows configure path (`VULKAN_SDK` + vcpkg/SDL2_DIR) has not been exercised; only the Linux `find_package` path has been used so far.
