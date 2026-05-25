# Vulkan primer

Before opening any Phase 2 substep, read these three short chapters. They build the mental model you'll need for everything that follows.

!!! tip "See also"
    For a meta-guide on reading the official Vulkan documentation — spec structure, man pages, VUIDs, extensions, the loader — see [Reading the Vulkan spec](../vulkan-docs-reading/index.md). The primer here teaches you *what Vulkan is*; that section teaches you *how to look things up* once you're stuck.

## What you're walking into

Vulkan is an *explicit*, *low-level*, *driver-thin* graphics and compute API. Coming from anywhere else — OpenGL, DirectX 11, Metal, Three.js, whatever — the first hour with Vulkan is jarring because the API expects you to make every decision the older APIs made for you. **Verbose. Explicit. Unforgiving.** Those are the three words most people reach for after a first read of the spec.

Concretely: where OpenGL has `glDrawArrays(GL_TRIANGLES, 0, 3)`, Vulkan wants you to first build a render pass (a *schema* for which color/depth attachments you'll target), a graphics pipeline (a *frozen snapshot* of every state setting from shader bytecode through blend equations), allocate command buffers from a command pool, record [`vkCmdBeginRenderPass`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCmdBeginRenderPass.html) / [`vkCmdBindPipeline`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCmdBindPipeline.html) / [`vkCmdDraw`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCmdDraw.html) / [`vkCmdEndRenderPass`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCmdEndRenderPass.html) into one of them, then submit the command buffer to a queue with the correct semaphores and fences for synchronization with both the GPU and the windowing system. The first triangle in this project was roughly 1,000 lines of bring-up code.

This sounds awful. The pay-off is real, though:

* **Predictable performance.** No hidden driver heuristics, no surprise stalls. What you wrote is what executes.
* **Multi-thread-friendly command recording.** Command buffers can be built on any thread; submission is the only single-threaded step.
* **Explicit memory and synchronization.** You decide where every byte lives and when every dependency is satisfied. No "the driver figured it out for you (poorly)" mystery slowdowns.
* **Cross-vendor consistency.** Validation layers (chapter 3) enforce that your code follows the spec, so behavior is the same on AMD, Nvidia, Intel, and mobile vendors. OpenGL drivers vary wildly in what they tolerate; Vulkan drivers are required to agree.

The *unforgiving* part is what makes the predictability possible. The API trusts you to follow the rules and rewards correctness with stability. It punishes "I'll figure it out later" with crashes that are someone else's fault on someone else's machine. That's the deal.

## ELI5

Imagine you've been ordering food from a *very* well-staffed restaurant. You walk in, say "I'd like a steak," and ten minutes later a steak appears. You don't think about who lit the grill, who set the table, what plate it'll come on, whether the waiter took your order to the right kitchen, or what happens if two cooks try to use the same pan. The restaurant just handles it. That's OpenGL: a helpful waiter and an experienced kitchen quietly making good guesses behind a swinging door.

Now imagine you've been asked to *run* the restaurant yourself. You file paperwork to register the business (the **instance**). You pick which kitchen to use out of several available (a **physical device**). You hire your specific staff for the night (a **logical device** with its **queues**). For every dish, you write out an index card with every step the cook needs to take (a **command buffer**), hand the card to a runner who walks it to the kitchen (**queue submit**), and you arrange a system of bells and timers so the dessert chef doesn't start plating before the main course is finished (**semaphores** and **fences**). You decide which plates to use, where they live, and you wash them yourself when the night is over.

It is exhausting compared to walking into the restaurant as a customer. The trade-off is that *nothing surprises you*. If a dish comes out wrong, you know exactly which index card to inspect. If service is slow, you know which station is backed up. And the food comes out exactly the same in every branch of the restaurant chain, on every continent, because every restaurant follows the same playbook to the letter.

This primer is the laminated playbook you'll keep on the counter for the first few months while you learn the routine. It doesn't teach you to cook — that's the substep chapters, where you actually pick up the knives — it teaches you the vocabulary so the recipes don't read like a foreign language.

## The Vulkan worldview at a glance

```mermaid
flowchart TD
    App["Your application (C++)"]
    Instance["VkInstance<br/>(this app's Vulkan session)"]
    PD["VkPhysicalDevice<br/>(a GPU you can see)"]
    Dev["VkDevice<br/>(your open connection to one GPU)"]
    Queue["VkQueue<br/>(the GPU's inbox)"]
    Cmd["VkCommandBuffer<br/>(a recorded list of work)"]
    Sync["Semaphores / Fences<br/>(who waits for whom)"]
    Swap["VkSwapchainKHR<br/>(images the OS will display)"]
    Screen["Window / display"]

    App --> Instance
    Instance --> PD
    PD --> Dev
    Dev --> Queue
    Dev --> Swap
    App -.records.-> Cmd
    Cmd -->|submitted to| Queue
    Queue -->|signals| Sync
    Sync -.gates.-> Swap
    Swap --> Screen
```

Every box on that diagram gets its own paragraph in the chapters that follow. For now, the shape is enough: your app creates an *instance*, which gives you access to *GPUs*, one of which you open as a *device*, which exposes *queues* that you submit *command buffers* to, with *sync primitives* coordinating between work and a *swapchain* that hands finished images to the *display*.

## Chapters

1. [Architecture overview](architecture-overview.md)
   The big-picture object graph: instance → device → queues → commands → swapchain → present.
2. [Handles and lifetimes](handles-and-lifetimes.md)
   `VkXxx` opaque handles, `vkCreate*`/`vkDestroy*` matching, who owns what.
3. [Validation layers](validation-layers.md)
   The single most valuable Vulkan feature. Treat them as part of the language.

**Suggested reading order: 1 → 2 → 3, in one sitting.** They're each short (~10 minutes). You don't need to memorize them — you need to recognize the words so the substep chapters parse.

## Why "primer" before "substeps"

The substep chapters drill into specific structs and calls. They assume you know what an "instance" is, what a "queue family" is, what "synchronization primitive" means. The primer gives you those words without yet writing any code that uses them.

If you tried to read Substep 2.5 (logical device + queue handles) cold, you'd hit "queue family" in the first sentence and need to know what it means. The primer is the dictionary.

## A note for Python folks

If you're coming from Python, the friction in Vulkan is two-layered: **C++ + Vulkan**, both at once. C++ is verbose and explicit about types and lifetimes in a way Python is not; Vulkan is verbose and explicit about resources and synchronization in a way *no* high-level API is. The combination is more shock than the sum of its parts.

The [C++ primer](../cpp-primer/index.md) covers the language side. This primer covers the Vulkan side. Read the C++ primer first if you haven't already — `VkInstanceCreateInfo info{ .sType = ..., }` should look like an aggregate initializer (not magic) before you start in here.

## What the primer doesn't cover

* **Compute shaders, ray tracing, mesh shaders.** Out of scope for this project (we're doing rasterized graphics for a car combat game; mesh shading might be interesting later, but Phase 4 at earliest).
* **Multi-queue scheduling beyond graphics + present.** We use exactly two queues (sometimes the same one) and never spawn dedicated transfer / compute queues for the game. (The [template-extraction milestone](../template-extraction-milestone.md) notes dedicated transfer queues as a template-only upgrade.)
* **Multi-GPU.** Out of scope.
* **Pipeline derivatives, pipeline cache persistence.** Standard performance topics; covered when relevant in Phase 3+ substeps.

## Resources beyond this book

Excellent external Vulkan references (also linked in [appendices/further-reading](../appendices/further-reading.md)):

* [vulkan-tutorial.com](https://vulkan-tutorial.com/) — the C++ tutorial that the Phase 2 substeps closely mirror. Uses GLFW (we use SDL2); the translation is mechanical.
* [vkguide.dev](https://vkguide.dev/) — more advanced, modern (uses Vulkan 1.3 features like dynamic rendering and synchronization2). Worth a second pass after Phase 3.
* [Vulkan Specification](https://registry.khronos.org/vulkan/specs/1.3-extensions/html/) — the canonical document. Searchable, dense, authoritative when in doubt.
* [LunarG Vulkan SDK docs](https://vulkan.lunarg.com/doc/sdk) — validation layer reference, tools.

## Cross-references

* [Conventions](../conventions.md)
* [C++ primer](../cpp-primer/index.md) — read this first if struct-init syntax is unfamiliar.
* [Phase 2 overview](../phase-2-vulkan-bringup/index.md) — where the primer becomes code.

## Spec references

- [`vkCmdBeginRenderPass`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCmdBeginRenderPass.html)
- [`vkCmdBindPipeline`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCmdBindPipeline.html)
- [`vkCmdDraw`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCmdDraw.html)
- [`vkCmdEndRenderPass`](https://registry.khronos.org/vulkan/specs/latest/man/html/vkCmdEndRenderPass.html)

## What the official docs say

### On what Vulkan is

> [Vulkan is an API (Application Programming Interface) for graphics and compute hardware. The API consists of many commands that allow a programmer to specify shader programs, compute kernels, objects, and operations involved in producing high-quality graphical images, specifically three-dimensional images.](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#introduction)

In practice: the spec is up-front that Vulkan is *both* graphics and compute behind a single API. For this project we use only the graphics side, but the same `VkDevice` / `VkQueue` / `VkCommandBuffer` machinery would carry compute work if we ever added it.

### On Vulkan's design philosophy

> [Vulkan is intended to provide a substantially lower CPU overhead than such alternatives, with more direct control over the GPU and a less complicated driver.](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#introduction)

The "verbose, explicit, unforgiving" feel of the API isn't an accident — it's the price the spec asks us to pay so the driver stays thin. Every decision we make ourselves (memory placement, synchronization, pipeline state) is a decision the driver no longer has to guess at.

### On the registry as the source of truth

> [The Vulkan registry contains formal definitions of the API, header files, specifications, and related documentation for the Vulkan graphics API.](https://registry.khronos.org/vulkan/)

Whenever a tutorial, blog post, or chat answer disagrees with `registry.khronos.org`, the registry wins. Every spec-reference link in this book points there for that reason.

## Current context

_As of 2026-05-24._

Vulkan bringup is complete (Phase 2). The renderer currently renders a static triangle through the full pipeline + descriptor sets. Phase 3 is mid-flight: vertex/index/uniform buffers in DEVICE_LOCAL memory, descriptor sets wired up with identity matrices, awaiting per-frame matrix updates (3.4c) and depth (3.5).

Where this lives in the codebase:
- `src/render/renderer.cpp:257` — `Renderer::init()` builds the whole tree (instance → device → swapchain → pipeline → buffers → descriptor sets → sync).
- `src/render/renderer.cpp:368` — `draw_frame()` runs the acquire/submit/present loop each frame.

Notes:
- 3.4a (descriptor set layout + pipeline layout) and 3.4b (UBOs + descriptor pool + sets, identity matrices) landed on 2026-05-24; 3.4c (per-frame MVP update) is the next substep.
- Depth (3.5), cube (3.6), free-look camera (3.7), and textures (3.8) are still ahead.
