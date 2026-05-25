# Cross-platform notes

## ELI5

Imagine packing one suitcase that has to work for a trip to both Iceland and the Sahara. You'd pack things that handle either climate (layers, neutral colors, sturdy boots) and avoid anything that only fits one trip (heavy parka, beach umbrella). It's *more* discipline up front than packing for just Iceland, but the payoff is that you can leave for either country tomorrow without re-packing.

That's the cross-platform commitment. The game has to run on Linux (where development happens) and on Windows (where most players are). Every piece of code we write has to "pack for both climates" — we use standard-library tools that exist on both, and we lean on SDL2 and the standard library's `<filesystem>` to paper over the few places where the two operating systems genuinely disagree (path separators, line endings, where libraries get installed).

The alternative — "I'll write it for Linux now and fix it for Windows later" — sounds cheaper, but it's the classic "I'll learn the language *and* the camping gear once I get there" plan. Every later refactor preserves the Linux-only assumption, so six months in there are hundreds of papercuts to fix at once. Packing right from day one means we hand the same source tree to either operating system and it just builds.

Here's the same source tree taking two paths, one per OS, ending in a runnable game on each:

```mermaid
flowchart LR
    Src["Source tree<br/>(CMakeLists.txt + src/ + shaders/)"]
    Src --> CmL["cmake -S . -B build -G Ninja<br/>(on Linux)"]
    Src --> CmW["cmake -S . -B build -G Ninja<br/>(on Windows, Dev Cmd Prompt)"]

    CmL --> FpL["find_package looks in<br/>/usr/lib, /usr/include<br/>(system packages)"]
    CmW --> FpW["find_package reads<br/>VULKAN_SDK, SDL2_DIR env vars<br/>(LunarG SDK + vcpkg)"]

    FpL --> TcL["Toolchain: gcc/clang<br/>+ system Vulkan loader<br/>+ libSDL2.so"]
    FpW --> TcW["Toolchain: MSVC or clang-cl<br/>+ vulkan-1.dll<br/>+ SDL2.dll"]

    TcL --> OutL["./build/vk_template"]
    TcW --> OutW["build\vk_template.exe<br/>(ship with SDL2.dll)"]
```

Notice the source tree at the top is *one* box. Same CMakeLists.txt, same `src/`, same shaders. The OS-specific differences live entirely in where `find_package` looks and which compiler toolchain picks up the job.

## What we set up

A cross-platform commitment, adopted formally on 2026-05-05 (see `daily/20260505.daily.md`):

- **Linux (Arch)** is the primary development platform. Day-to-day coding, testing, and iteration happen here.
- **Windows** is a first-class target. No Linux-only code is allowed without an `#ifdef` guard. Windows toolchain bring-up itself is deferred until a Windows machine is in play, but the *code* must build there from day one of trying.
- **macOS** is explicitly out of scope.

This decision is cross-cutting — it runs through every phase, not just Phase 0. The ROADMAP records it in a top-level "Cross-cutting: cross-platform" section above the phase list. Phase 10 (Ship) is where Windows packaging and CI cross-builds actually happen; everything before Phase 10 just has to *stay portable*.

## Why these choices

### Why both Linux and Windows

Two reasons. First, the target audience for the game is overwhelmingly on Windows; a Linux-only release would orphan it. Second, the user does dev on Linux, so writing portable code is essentially free — the discipline cost is small if the commitment is upfront, and large if Windows support is bolted on at the end after months of POSIX-isms have crept in.

### Why not macOS

Vulkan on macOS works via **MoltenVK**, a translation layer over Apple's Metal API. It's mostly fine, but adds friction: one extra layer of indirection (bugs could be in your code, the loader, MoltenVK, *or* Metal), some Vulkan features behave differently, validation messages can be cryptic, and Apple has explicitly *not* prioritized Vulkan support. Neither developer is on a Mac. If a contributor wants to add it later it's a few CMake lines plus testing — but it's not in scope.

### Why portable code now, not later

The seductive alternative is "write Linux-only code now, fix Windows-specific bits later." The trap: every refactor preserves the Linux assumption, so six months later you have hundreds of portability fixes to make at once, none of them obvious in isolation. Writing portable code from day one is cheap: a handful of rules (below), applied consistently.

## The mechanics

### The rules

1. **`std::filesystem` for paths.** No POSIX-only paths, no Windows-only paths, no manual `/` separators. `std::filesystem::path` handles the difference.
2. **No POSIX-only syscalls without `#ifdef`.** Don't call `open()`, `mmap()`, `pipe()`, `pthread_*` directly. Use `<thread>`, `<fstream>`, `<future>` from the standard library, or SDL2's helpers.
3. **No Windows-only APIs without `#ifdef`.** Same rule, other direction.
4. **Line endings: LF in source files.** Git is configured (`core.autocrlf=input` on Windows) to keep this consistent. Editors should save LF.
5. **Path strings in code are forward-slash.** Windows accepts forward slashes in most APIs; using them in string literals keeps source identical across platforms.
6. **Don't write anything Linux-only "for now, fix later for Windows."** See above.

### What's already free

The dependencies all run on both platforms unchanged:

| Dep | Linux | Windows |
|---|---|---|
| Vulkan loader + validation | system pkg (`vulkan-icd-loader`, `vulkan-validation-layers`) | LunarG SDK installer |
| SDL2 | system pkg (`sdl2`) | libsdl.org dev libraries or vcpkg |
| GLM | system pkg (`glm`) | header-only; vcpkg or vendor |
| glslc | system pkg (`shaderc`) or bundled with Vulkan SDK | bundled with LunarG SDK |
| CMake | system pkg | installer from cmake.org |
| Ninja | system pkg | installer from ninja-build.org |
| compiler | system gcc/clang | MSVC (Visual Studio 2022 Build Tools) or clang |

The `CMakeLists.txt` doesn't care which OS it's running on. `find_package(Vulkan)` and `find_package(SDL2)` do the right thing on both — they consult standard install paths on Linux and the `VULKAN_SDK` / `SDL2_DIR` environment variables on Windows.

### `find_package` behavior on each platform

- **Linux.** Packages installed via the system package manager land in standard locations (`/usr/lib`, `/usr/include`). `find_package(Vulkan REQUIRED)` finds the loader and headers without configuration. Same for SDL2 and GLM.
- **Windows.** The LunarG Vulkan SDK installer sets the `VULKAN_SDK` environment variable; `find_package(Vulkan)` reads it. For SDL2, either install via vcpkg and pass `-DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake` at configure time, or download the SDL2 dev libraries from libsdl.org and point `SDL2_DIR` at the `cmake/` subdirectory of that install.

### Windows toolchain bring-up (when a Windows box appears)

Concrete steps:

1. **Install the LunarG Vulkan SDK** (sets `VULKAN_SDK`, includes `glslc`, validation layers, headers, loader).
2. **Install SDL2 dev libraries** from libsdl.org, or `vcpkg install sdl2`. Set `SDL2_DIR` to the cmake config dir of the install.
3. **Install GLM** — `vcpkg install glm` is easiest.
4. **Install CMake** (3.20+) and **Ninja**.
5. **Install Visual Studio 2022 Build Tools** (or full VS).

Then build:

```bat
:: From a "Developer Command Prompt for VS 2022":
cmake -S . -B build -G Ninja
cmake --build build
build\vk_template.exe
```

Or use the Visual Studio generator and open the resulting solution:

```bat
cmake -S . -B build -G "Visual Studio 17 2022"
:: then open build\vulkan_template.sln
```

For distribution, bundle `SDL2.dll` next to `vk_template.exe` (or statically link SDL2; we don't do that yet). The Vulkan loader (`vulkan-1.dll`) is installed system-wide by the SDK, so end users typically have it from any other Vulkan game.

### Path handling in code

```cpp
#include <filesystem>
namespace fs = std::filesystem;

fs::path shader_path = fs::path("build") / "shaders" / "triangle.vert.spv";
/// operator/ inserts the correct separator for the host OS:
///   Linux:   "build/shaders/triangle.vert.spv"
///   Windows: "build\shaders\triangle.vert.spv"

std::ifstream f(shader_path, std::ios::binary);
/// std::ifstream accepts a fs::path directly in C++17+.
```

The current renderer's `read_file` uses `std::string` paths — it works on Windows by accident because the strings are all-ASCII and forward-slash-only, both of which Windows accepts. As we add more file IO in Phase 3+, migrate to `fs::path`-aware helpers.

### Endianness and pointer size

Both Linux x86_64 and Windows x86_64 are little-endian, 64-bit. We assume this implicitly. If we ever ship for ARM (Windows-on-ARM, or Linux on Raspberry Pi), revisit any code that does pointer-bit-packing. So far, none does.

### Threading

When threads arrive (Phase 5/8), use the standard library: `std::thread`, `std::mutex`, `std::lock_guard`, `std::scoped_lock`, `std::atomic<T>`, `std::condition_variable`. All portable. **Don't** call `pthread_create` directly on Linux even though it works — Windows doesn't have it without shims.

### SDL's role

SDL is the abstraction over the differences between Linux's X11/Wayland windowing systems and Windows's Win32. Everywhere we'd otherwise need an `#ifdef _WIN32` for window setup, input handling, gamepad detection, or audio device enumeration, SDL handles it transparently. The same translation is true for Vulkan integration via `SDL_Vulkan_*` calls.

This is the main reason we picked SDL over writing a thin wrapper: SDL has already done the cross-platform work, including the dozen edge cases per platform that aren't obvious until you trip over one.

### What Phase 10 will handle

Phase 10 covers actual shipping work: settings/config persistence with portable paths, Linux packaging (static linking or AppImage), Windows packaging (zip with bundled `SDL2.dll` and Vulkan loader, or an installer), and GitHub Actions CI running both `ubuntu-latest` and `windows-latest` from one source tree. The smoke test is "launch the executable, send an SDL_QUIT after 1 second, expect exit 0." None of that is needed before Phase 10. The point of the upfront cross-platform commitment is so Phase 10 is "package and CI," not "package, CI, and rewrite half the codebase."

## Common pitfalls

- **Path-with-spaces on Windows.** `C:\Program Files\...` is the classic. Always quote when invoking external programs from CMake. Modern `add_custom_command(VERBATIM)` handles this for you.
- **Backslash escapes in string literals.** `"C:\Users"` in a C++ string is `C:` + `\U`, which the compiler interprets as a unicode escape sequence. Use raw strings: `R"(C:\Users)"`. Easier: don't hardcode paths; build them with `std::filesystem::path`.
- **Hardcoded line-ending assumptions.** `std::getline` strips `\n` but leaves `\r` if the file is CRLF. Trim it. Or read binary and parse explicitly.
- **Case-sensitivity differences.** Linux filesystems are case-sensitive (`Foo.txt` ≠ `foo.txt`). Windows is case-preserving but case-insensitive. Pick a casing convention for filenames and stick to it — usually lowercase. A wrong-cased `#include` will compile on Windows and fail on Linux.
- **The `min` / `max` macros on Windows.** `<Windows.h>` defines `min` and `max` macros that collide with `std::min` / `std::max`. If you ever include `<Windows.h>` directly, `#define NOMINMAX` before it, or parenthesize: `(std::min)(a, b)`. We use SDL2 instead of `<Windows.h>` directly, so this rarely bites us.
- **`pthread_*` calls slipping in.** They work on Linux and fail to compile on Windows. Use `<thread>` and friends. Same for `unistd.h`, `sys/socket.h`, etc. — if it lives under `sys/`, it's probably POSIX-only.
- **Forgetting the SDL2 runtime DLL on Windows distributions.** The executable links fine but refuses to run with `SDL2.dll not found`. Bundle the DLL next to the executable for releases.
- **`VULKAN_SDK` not set on Windows.** `find_package(Vulkan)` fails with a confusing "Vulkan not found" even though you installed the SDK. Re-run the SDK installer or set the env var manually, then reconfigure (`rm -rf build && cmake -S . -B build -G Ninja`).
- **Assuming `/tmp` exists.** It doesn't on Windows. Use `std::filesystem::temp_directory_path()`.

## Cross-references

- [CMake and Ninja](cmake-and-ninja.md) — the build setup that has to stay portable.
- [Project layout](layout.md) — directory structure that doesn't change per OS.
- `./ROADMAP.md` (project root) — the "Cross-cutting: cross-platform" section at the top is the canonical statement of policy.
- `daily/20260505.daily.md` — the session in which the cross-platform commitment was formalized.
- [Phase 10 — Ship](../phase-10-ship/index.md) — where Windows packaging and CI cross-builds actually happen (forward-looking).

## Current context

_As of 2026-05-24._

Live state:
- Still Linux-only in practice. All builds and runs to date have been on Arch Linux; `./build/vk_template` is a current Linux ELF binary, no `vk_template.exe` has ever been produced.
- The portability rules in this chapter are being followed prospectively — no `#ifdef _WIN32`, no POSIX-only syscalls, no `pthread_*` — but nothing has been compiled on Windows to confirm.

Notes:
- Windows toolchain bring-up (LunarG SDK install, SDL2 dev libs, MSVC/clang-cl) is deferred until a Windows machine is in play. The "what Phase 10 will handle" section above is still the canonical plan; nothing in CI exists yet.
- `src/render/renderer.cpp` still uses `std::string`-based shader paths with forward-slash literals (works on Windows by accident). Migration to `std::filesystem::path`-aware helpers is queued for Phase 3+ as more file IO appears.
