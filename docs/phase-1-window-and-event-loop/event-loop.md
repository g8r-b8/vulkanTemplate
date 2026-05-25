# Event loop

## ELI5

Picture a small post office with one clerk and a conveyor belt. All day, letters fall onto the belt from the outside world — "the user pressed a key", "the user clicked the close button", "the user resized the window." The clerk has a simple rhythm: walk to the belt, grab *every* letter that's piled up since last time, sort each one into the right bin ("quit", "ignore", "tell the renderer to resize"), and then go do one fixed chore — like drawing one frame of the picture. Then back to the belt. Forever, sixty times a second.

That clerk is our event loop. The conveyor belt is SDL's internal event queue. The crucial trick is that the clerk *never sits down to wait*. Even when no letters arrive — the user is just staring at the screen, not touching anything — the clerk still does the chore (draw a frame) and goes back to check the belt. A game isn't a calculator that only acts when you press a button; it's a movie that keeps playing whether or not you're clapping. So the loop runs constantly, and "no events this iteration" is a perfectly normal answer.

If you've used Python GUI apps, this flip might feel weird: there, you usually *register a callback* and let the framework call you when something happens. In a game, *you* are the framework. You poll, you decide what to do, you draw, you repeat. Nobody is going to wake you up — you are the one doing the waking.

The only way out of the loop is for the clerk to receive a letter that says "stop." We watch for two such letters: the user clicked the close button (`SDL_QUIT`) or the user pressed Escape. Either flips a `running` switch from `true` to `false`, and the next time the clerk looks at the switch, they pack up and go home.

## Per-frame flow

```mermaid
flowchart TD
    Start([loop starts<br/>running = true])
    Check{running?}
    PollHead[SDL_Event event]
    Poll{SDL_PollEvent<br/>got one?}
    Dispatch[dispatch by event.type]
    Q[SDL_QUIT<br/>-> running = false]
    K[SDL_KEYDOWN + ESC<br/>-> running = false]
    R[SDL_WINDOWEVENT_SIZE_CHANGED<br/>-> renderer.notify_resize]
    Other[other event<br/>-> ignored / discarded]
    Draw[renderer.draw_frame<br/>blocks on vsync in Phase 2]
    End([exit loop<br/>shutdown + SDL_Quit])

    Start --> Check
    Check -- yes --> PollHead
    PollHead --> Poll
    Poll -- yes --> Dispatch
    Dispatch --> Q
    Dispatch --> K
    Dispatch --> R
    Dispatch --> Other
    Q --> Poll
    K --> Poll
    R --> Poll
    Other --> Poll
    Poll -- no, queue empty --> Draw
    Draw --> Check
    Check -- no --> End
```

The two loops nest: the inner `while (SDL_PollEvent…)` drains the queue all the way to empty *before* we render. If we only handled one event per outer iteration, the queue would back up and SDL would eventually drop the overflow.

## The `running` flag, as a state machine

```mermaid
stateDiagram-v2
    [*] --> Running: main starts<br/>running = true
    Running --> Running: SDL_PollEvent loop +<br/>renderer.draw_frame
    Running --> Stopping: SDL_QUIT received
    Running --> Stopping: SDLK_ESCAPE pressed
    Stopping --> [*]: outer while exits<br/>renderer.shutdown,<br/>SDL_DestroyWindow, SDL_Quit
```

`running` only has two values and only one transition direction (true to false). There's no pause state, no "soft quit then revive" — once the flag flips, the program is on rails to shutdown. Pause-and-resume during a match is a Phase 6+ concern handled inside the game state, not by toggling this flag.

## What we're building

A `while (running)` loop that runs once per frame for the lifetime of the program. Each iteration does three things, in order:

1. **Drain** SDL's event queue — pull every pending event off and dispatch it. Right now we recognize three event types: `SDL_QUIT`, `SDL_KEYDOWN` (only `SDLK_ESCAPE`), and `SDL_WINDOWEVENT_SIZE_CHANGED`.
2. **Render** — call `renderer.draw_frame()`. In Phase 1 this is a no-op stub; in Phase 2 it acquires a swapchain image, records a command buffer, submits, and presents.
3. **Loop** — back to step 1.

That's it. No `time.sleep`. No `await`. No idle-callback registration. The loop runs as fast as it can; pacing is the renderer's problem (more on that below).

## Why it exists

Coming from Python GUI work — Tk, PyQt, wxPython, gtk — the inversion here is the surprise. In those frameworks, you build a widget tree, register callbacks, and call `app.mainloop()`. The framework owns the loop and *calls you back* when something happens (a button click, a timer tick, a redraw request). The control flow is:

> "Here's my handler. Call me when something interesting happens."

A game inverts that completely:

> "I am the loop. **I** will ask the OS what happened since last frame. I'll do my thing. Then I'll ask again. I run every 16.67 milliseconds whether the world has changed or not."

Why? Because a game has to redraw *every frame* regardless of input. If the camera is panning, if a projectile is in flight, if an animation is playing — there is per-frame state to update and per-frame pixels to push, even if the user isn't touching the keyboard. An event-driven "wake up only when something happens" model would render once and then sit silent until the user moved the mouse.

The classic game loop is therefore "drain events, advance simulation, render, repeat" — and our Phase 1 version is a simplified one without the simulation step yet.

## The canonical code

```cpp
bool running = true;
while (running) {
  SDL_Event event;
  /// SDL_Event is a tagged-union: an .type discriminator and a payload that
  /// you read depending on the type. Like Python's match-case on a dataclass.

  while (SDL_PollEvent(&event)) {
    /// SDL_PollEvent fills *event and returns 1 if it dequeued something,
    /// 0 if the queue was empty. The inner loop drains until empty.
    if (event.type == SDL_QUIT)
      running = false;

    if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE)
      running = false;
    /// ^^^ event.key is the SDL_KeyboardEvent payload (valid because
    ///     event.type says it's a key event). .keysym.sym is the logical
    ///     key code — SDLK_ESCAPE on every layout / locale. Use .keysym.scancode
    ///     instead if you want "the physical key in the upper-left of WASD"
    ///     regardless of layout (that matters in Phase 5 for vehicle input).

    if (event.type == SDL_WINDOWEVENT &&
        event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
      renderer.notify_resize();
      /// ^^^ Window events are double-tagged: outer event.type ==
      ///     SDL_WINDOWEVENT, inner event.window.event == one of the
      ///     SDL_WINDOWEVENT_* constants. Annoying but standard SDL.
    }
  }

  renderer.draw_frame();
  /// One frame of work. In Phase 1 this is empty. In Phase 2 it's the
  /// acquire-record-submit-present cycle. In Phase 5+ a game.tick(dt) call
  /// will land above this line.
}
```

### `SDL_PollEvent` vs `SDL_WaitEvent`

SDL gives you two ways to read events:

| Function | Behavior | When to use |
|---|---|---|
| `SDL_PollEvent(&event)` | Returns immediately. Returns 1 if it pulled an event, 0 if the queue was empty. | **Games.** You want to keep redrawing whether or not the user did anything. |
| `SDL_WaitEvent(&event)` | Blocks until an event is available. Returns 1 (event captured) or 0 (error). | Text editors, IDEs, any app where "do nothing when nothing is happening" is the right behavior. |

There's also `SDL_WaitEventTimeout(&event, ms)` — block up to `ms` milliseconds — which sometimes shows up in low-power apps. We won't use it.

Use **`SDL_PollEvent`** for the entire lifetime of this project. The day you accidentally call `SDL_WaitEvent` instead, your renderer will freeze whenever the user stops moving the mouse, and you'll have a moment of "why is the game choppy when I'm sitting still?" before remembering this rule.

### Events we handle today

**`SDL_QUIT`** — the user clicked the close button, alt-F4'd, or the OS asked the application to terminate. We set `running = false`; the outer loop exits naturally and shutdown happens after it.

**`SDL_KEYDOWN` with `SDLK_ESCAPE`** — ESC is a global "quit" shortcut during development. In a shipped game ESC would open a pause menu and confirm before exit, but during Phases 1–6 we want a one-tap way out. Note we use `SDL_KEYDOWN` (the press event), not `SDL_KEYUP` (the release event), because the press is the natural "moment of intent."

**`SDL_WINDOWEVENT_SIZE_CHANGED`** — the window's size has changed for any reason: the user dragged the edge, the OS snapped it to half-screen, a multi-monitor change, `SDL_SetWindowSize` was called programmatically. The renderer needs to know because its swapchain images were created at the old extent and need to be rebuilt at the new one. Substep 2.10 handles the rebuild; this chapter just forwards the fact-of-change.

There's a sibling event, `SDL_WINDOWEVENT_RESIZED`, that fires *only* for user-initiated drags. `SIZE_CHANGED` fires for both user and programmatic resizes. We use `SIZE_CHANGED` because we want to react to every size change however it was caused.

### Events we don't yet handle

A non-exhaustive list of events that arrive in our queue but go unread:

| Event | What it is | Phase it shows up in |
|---|---|---|
| `SDL_KEYDOWN` (non-ESC) | Any other key press | Phase 5 (vehicle input) |
| `SDL_MOUSEMOTION` | Mouse movement | Phase 3.7 (free-look camera) |
| `SDL_MOUSEBUTTONDOWN`/`UP` | Mouse clicks | Phase 6 (combat) |
| `SDL_CONTROLLERAXISMOTION`, `SDL_CONTROLLERBUTTONDOWN`/`UP` | Gamepad input | Phase 5 |
| `SDL_WINDOWEVENT_FOCUS_LOST`/`GAINED` | Alt-tab in/out | Phase 9+ (pause-on-defocus policy) |
| `SDL_WINDOWEVENT_MINIMIZED`/`RESTORED` | Window minimized | Phase 9+ |
| `SDL_DROPFILE` | Drag-and-drop a file onto the window | Probably never |

Unread events are silently discarded by `SDL_PollEvent`. The queue is bounded (SDL drops events when it overflows), so the cost of ignoring them is essentially zero.

## Frame pacing (teaser)

Notice what's *not* in the loop: no `SDL_Delay(16)`, no `std::this_thread::sleep_for`. Why not? At first glance the loop will burn 100% of one CPU core spinning.

The answer is that **Vulkan paces us**. In Substep 2.6 we'll pick a swapchain *present mode* — most commonly `VK_PRESENT_MODE_FIFO_KHR`, which is vsync. With FIFO, the `vkQueuePresentKHR` call inside `draw_frame()` blocks until the display is ready to show the next frame (at the monitor's refresh rate, e.g. every 16.67 ms at 60 Hz). That block is the pacing. The loop runs as often as it can, but each iteration through `draw_frame` waits for vsync before returning, so the actual frame rate is capped at the refresh rate.

The alternatives are:

* `VK_PRESENT_MODE_MAILBOX_KHR` — frames are queued but only the latest is shown at vsync; CPU runs ahead, no tearing, latency stays low. Best on high-end GPUs; not always available.
* `VK_PRESENT_MODE_IMMEDIATE_KHR` — no wait at all; tears if the GPU finishes mid-scan. Used for uncapped-frame-rate benchmarking.

We'll cover the choice in Substep 2.6 and the actual wait in Substep 2.9. For Phase 1, just know: the lack of a `sleep` in the loop is intentional, not an oversight.

(In Phase 1 with no Vulkan yet, the loop *will* burn 100% CPU. That's fine — it's a placeholder. Phase 2 makes it well-behaved.)

## A future shape: simulation step

When the game proper arrives (Phase 5), the loop grows a per-frame simulation step:

```cpp
uint64_t last_tick = SDL_GetPerformanceCounter();
while (running) {
  while (SDL_PollEvent(&event)) { /* dispatch */ }

  uint64_t now = SDL_GetPerformanceCounter();
  float dt = (now - last_tick) / (float)SDL_GetPerformanceFrequency();
  last_tick = now;

  game.tick(dt);                  /// advance the simulation by dt seconds
  renderer.draw_frame(game.view); /// render the current state
}
```

Variable-`dt` simulation is fine for cameras and interpolated entity positions, but it falls apart for physics (which wants a fixed timestep for stability). The canonical fix is Glenn Fiedler's [Fix Your Timestep](https://gafferongames.com/post/fix_your_timestep/) — fixed-step physics with accumulator, variable-step rendering with interpolation. We'll adopt it in Phase 5 when physics enters.

## Common pitfalls

* **Not draining the queue.** If you only handle one event per outer iteration (`if` instead of `while`), events arrive faster than you process them and the queue eventually drops events. Always loop on `SDL_PollEvent` until it returns 0.
* **Accidentally calling `SDL_WaitEvent`.** Easy autocomplete mistake. Symptom: the renderer freezes whenever the user stops touching input. Fix: change back to `SDL_PollEvent`.
* **Acting on `SDL_KEYDOWN` for held keys.** SDL fires `SDL_KEYDOWN` *repeatedly* while a key is held (it's designed for text input). For "is this key currently held?" use `SDL_GetKeyboardState(NULL)` once per frame instead. ESC-to-exit is fine on `KEYDOWN` because a double-exit is just an exit.
* **Doing long work inside an event handler.** A 100 ms file load inside the inner loop stalls the renderer. Mark the request, do the work asynchronously, react to completion later.
* **Calling SDL from a thread other than the one that ran `SDL_Init`.** Most SDL functions are main-thread only. If you spawn worker threads later, the renderer and the event loop both stay on the main thread.

## Cross-references

* [SDL window creation](sdl-window-creation.md) — what `window` is, why we passed `SDL_WINDOW_RESIZABLE` so this loop sees `SIZE_CHANGED`.
* [Phase 1 index](index.md) — the surrounding `main.cpp`.
* [Substep 2.6 — Swapchain](../phase-2-vulkan-bringup/2.6-swapchain.md) — where present mode is picked and frame pacing actually lives.
* [Substep 2.9 — draw_frame](../phase-2-vulkan-bringup/index.md) — the acquire/record/submit/present cycle this loop calls every iteration.
* [Substep 2.10 — Swapchain recreation](../phase-2-vulkan-bringup/index.md) — what `notify_resize()` triggers downstream.

## Current context

_As of 2026-05-24._

Live in the codebase:
- `src/main.cpp:35-48` — the `while (running)` loop, with inner `SDL_PollEvent` drain at lines 37-46 and `renderer.draw_frame()` at line 47.
- `src/main.cpp:42-45` — `SDL_WINDOWEVENT_SIZE_CHANGED` calls `renderer.notify_resize()`.
- `src/render/renderer.cpp:812` — `void Renderer::notify_resize() { framebuffer_resized_ = true; }` — just flips a flag.
- `src/render/renderer.cpp:377-380, 416-419` — `draw_frame()` consumes the flag: it calls `recreate_swapchain()` on `VK_ERROR_OUT_OF_DATE_KHR` from acquire, and on `VK_ERROR_OUT_OF_DATE_KHR` / `VK_SUBOPTIMAL_KHR` / `framebuffer_resized_` after present (substep 2.10, done 2026-05-11).

Notes:
- The decoupling matters: the event-loop thread only sets a bool, all GPU work stays inside `draw_frame()`.
