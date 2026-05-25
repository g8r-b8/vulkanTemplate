# Vulkan C++ Template

A Vulkan / C++20 / SDL2 starter template for 3D graphics projects. Ships with the standard Vulkan bringup, descriptor sets, depth buffer, free-look camera, and the texture-loading pipeline pre-built so your new project starts at "make my game/sim/viewer", not "set up Vulkan."

The repo doubles as a **textbook reference** under `docs/` — each substep has its own chapter with concept → mechanics → annotated code → spec links → math derivations where the math illuminates. Built with [MkDocs Material](https://squidfunk.github.io/mkdocs-material/) and includes a meta-guide on reading the official Vulkan docs.

## What's included

- **Phase 0 — Foundation**: tech stack lockdown (C++20, CMake + Ninja, SDL2, Vulkan 1.3, GLM, glslc).
- **Phase 1 — Window + event loop**: SDL window with Vulkan surface, resize-aware main loop.
- **Phase 2 — Vulkan bringup**: instance, validation layer, debug messenger, surface, physical/logical device, swapchain + recreation, image views, render pass, graphics pipeline, framebuffers, command pool + buffers, semaphores/fences (per-image render-finished + per-frame-in-flight), `draw_frame`.
- **Phase 3 — 3D primitives + camera**: staging → device-local vertex/index buffers, per-frame UBOs + descriptor set layout/pool/sets, MVP matrices with Vulkan Y-flip, depth buffer (image + view + render pass attachment + pipeline depth-stencil state), 24-vertex/36-index cube with per-face colors, free-look camera (Z-up world, WASDQE + mouse), texture loading (stb_image → staging → `VkImage` with layout transitions → `VkSampler` → combined-image-sampler descriptor).

## Quick start

```bash
# clone, configure, build, run
git clone https://github.com/g8r-b8/vulkanTemplate.git
cd vulkanTemplate
cmake -S . -B build -G Ninja
cmake --build build
./build/vk_template       # ESC or close window to exit
```

Mouse is captured at startup. WASD to move, Q/E to descend/ascend (Z-up world). Window is resizable; the swapchain recreates on resize.

## Build requirements

- C++20 compiler (gcc 11+ / clang 13+ / MSVC 19.30+).
- CMake 3.20+ and Ninja.
- Vulkan SDK 1.3+ (provides loader headers + `glslc`).
- SDL2 development libraries.
- GLM.

On Arch Linux: `pacman -S vulkan-devel sdl2 glm cmake ninja shaderc`.
On Ubuntu: `apt install libvulkan-dev libsdl2-dev libglm-dev cmake ninja-build glslc`.
On Windows: install the [Vulkan SDK](https://vulkan.lunarg.com/sdk/home), point CMake at SDL2 via vcpkg or `SDL2_DIR`.

## Docs site

```bash
python -m venv .venv-docs
.venv-docs/bin/pip install -r docs/requirements-docs.txt
.venv-docs/bin/mkdocs serve       # http://127.0.0.1:8000
```

## What's NOT included

The template stops where game/project-specific logic begins:

- No mesh loader (glTF or OBJ). Drop in `tinygltf` or `tinyobjloader` when you need it.
- No materials, no scene graph, no ECS.
- No physics.
- No audio, no UI framework, no networking.
- No shipping/packaging story (AppImage, Windows zip, CI cross-build).

See `ROADMAP.md` for the suggested order to add these.

## License

MIT. See [LICENSE](LICENSE) (TODO: add one).

## Project conventions

See [CLAUDE.md](CLAUDE.md) for tech stack details and the `//` vs `///` comment convention used in the docs' annotated code blocks.
