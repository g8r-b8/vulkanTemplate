# Vulkan C++ Template — roadmap

What the template ships with, what you build on top of it, and what intentional shortcuts are flagged for future hardening.

Status legend: ✅ done · 🟡 in progress · ⬜ planned

## Cross-cutting: cross-platform (Linux + Windows)

The template targets both Linux and Windows as first-class.

- All deps are cross-platform: SDL2, Vulkan, GLM, glslc, CMake, Ninja.
- Code rules: `std::filesystem` for paths, no POSIX-only syscalls without `#ifdef`, no hardcoded `/`-separators, no line-ending assumptions.
- CMake uses `find_package(Vulkan)` and `find_package(SDL2)` on both platforms — on Windows that means `VULKAN_SDK` env var set + SDL2 dev libs reachable (vcpkg or pointed at by `SDL2_DIR`).
- Primary dev so far has been Linux (Arch). Windows toolchain bring-up + first build is on you when you fork — nothing Linux-only has been written, but it's also untested.

---

## Phase 0 — Foundation ✅

Tech stack and project skeleton.

- ✅ Language: C++20
- ✅ Build: CMake + Ninja
- ✅ Window/input: SDL2
- ✅ Math: GLM (with `GLM_FORCE_DEPTH_ZERO_TO_ONE`)
- ✅ Renderer: Vulkan 1.3 + validation layers (debug)
- ✅ Shaders: glslc
- ✅ Layout: `src/`, `include/`, `shaders/`, `assets/`, `third_party/`, `build/`, `cmake/`
- ✅ Annotated `CMakeLists.txt`

## Phase 1 — Window + event loop ✅

- ✅ SDL window with `SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE`
- ✅ Event loop with quit + ESC + resize-notify

## Phase 2 — Vulkan bringup ✅

A textured cube drawn each frame through the full Vulkan pipeline.

- ✅ 2.1 instance + validation layer
- ✅ 2.2 debug messenger
- ✅ 2.3 SDL surface
- ✅ 2.4 physical device + queue families
- ✅ 2.5 logical device + queue handles
- ✅ 2.6 swapchain
- ✅ 2.7 image views
- ✅ 2.8 render pass + pipeline + framebuffers + command pool/buffers + sync (split into a–e)
- ✅ 2.9 `draw_frame()` — acquire / record / submit / present
- ✅ 2.10 swapchain recreation on resize
- ✅ 2.11 per-image `render_finished` semaphores (avoids cross-frame semaphore reuse when swapchain image count > frames-in-flight)

## Phase 3 — 3D primitives + camera ✅

- ✅ 3.1 host-visible vertex buffer
- ✅ 3.2 staging buffer + device-local vertex buffer (one-shot `copy_buffer()` helper)
- ✅ 3.3 index buffer (device-local via staging)
- ✅ 3.4 uniform buffer per frame-in-flight + descriptor set layout + pool + sets + MVP matrices with Y-flip for Vulkan NDC
- ✅ 3.5 depth buffer (image + view + memory + render pass attachment + pipeline depth-stencil state)
- ✅ 3.6 spinning cube (24 verts / 36 indices, per-face colors, model rotation per frame)
- ✅ 3.7 free-look camera (`Camera` struct, Z-up world, yaw/pitch with ±89° clamp, WASDQE + mouse)
- ✅ 3.8 texture loading (stb_image → staging → `VkImage` with layout transitions → `VkSampler` → combined-image-sampler descriptor → fragment shader samples)

---

## Where you take it from here

The template ends at Phase 3 because that's where everything stops being generic Vulkan plumbing and starts being project-specific. Common next moves, depending on what you're building:

- **Asset pipeline**: glTF (`tinygltf`) or OBJ (`tinyobjloader`) mesh loading; material/shader pairing; optional shader hot-reload via filesystem watch.
- **Scene graph / ECS**: depends entirely on project shape.
- **Physics**: hand-rolled, Bullet, Jolt, PhysX — domain dependent.
- **Input abstraction**: an `Action` enum + binding table so game code never touches SDL key constants directly.
- **Audio**: SDL_mixer (cheap, in-stack already) or miniaudio (better 3D spatial).
- **UI**: Dear ImGui is the cheapest path to interactive UI on top of the existing render pass.
- **Networking**: ENet for LAN-only, GameNetworkingSockets for Steam.
- **Packaging**: AppImage on Linux, .zip with bundled SDL2.dll on Windows. CI cross-build via GitHub Actions.

---

## `// TODO(template):` markers

Markers flag intentional shortcuts the template currently ships with — grep these when you fork to make project-specific decisions. Pre-existing markers:

- **Hand-rolled allocator vs VMA** — `create_buffer` calls `vkAllocateMemory` directly. Real projects hit `maxMemoryAllocationCount` without sub-allocation. Replace with [VMA](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator) for any project doing meaningful resource counts.
- **Single graphics/transfer queue** — `copy_buffer` and texture transitions reuse `graphics_queue_`. Dedicated transfer queue + transient command pool is the production path.
- **`vkQueueWaitIdle` in init-time helpers** — fine for one-shot init; a fence-based path is what real engines use for runtime asset streaming.
- **Hardcoded depth format** (`VK_FORMAT_D32_SFLOAT`) — should query `vkGetPhysicalDeviceFormatProperties` and pick from `{D32_SFLOAT, D32_SFLOAT_S8_UINT, D24_UNORM_S8_UINT}`.
- **Per-image vs per-frame-in-flight semaphore decision** (the 2.11 fix) — non-obvious; document well when you carry it.
- **`destroy_and_null(device, handle, vkDestroyX)` helper** — the project hit three "missing `= VK_NULL_HANDLE` after destroy" bugs (framebuffer leak, descriptor pool double-destroy, depth image double-destroy). A helper would make the class of bug impossible.
- **`create_device_local_buffer<T>` template** — the staging-buffer pattern is duplicated between `create_vertex_buffer` and `create_index_buffer`. A template that takes a `std::span<T>` + usage flags would dedupe.
- **Mip generation** — texture loads with one mip level. Real textures want a full mip chain (use `vkCmdBlitImage` to generate, or load pre-generated mips).
- **Sampler anisotropy** — `anisotropyEnable = VK_FALSE`. Enabling needs the `samplerAnisotropy` device feature + a non-1.0 `maxAnisotropy` value.

---

## Recommended template-only upgrades

Upgrades that make sense for a reusable template but were out of scope of the original learning project:

- **VMA** integration (highest ROI — addresses several markers above).
- **Dedicated transfer queue** + transient command pool for staging.
- **Pipeline cache** persisted to disk (cuts first-frame latency on repeated runs).
- **MSAA scaffolding** (resolve attachment in render pass, multisample pipeline state).
- **Frame-time / GPU-timestamp queries** for a built-in perf overlay.
- **`fmt::format` or `std::format`** for the printf-based logging.
