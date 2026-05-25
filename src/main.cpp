#include <SDL2/SDL.h>
#include <SDL2/SDL_vulkan.h>

#include "render/renderer.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

int main(int /*argc*/, char * /*argv*/[]) {
  // 1. Initialize SDL's video subsystem. Return 0 on success, negative on error
  if (SDL_Init(SDL_INIT_VIDEO) != 0) {
    std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
    return EXIT_FAILURE;
  }
  // 2. Create a window. SDL_WINDOW_VULKAN tells SDL we'll attach a Vulkan
  //    surface to this window later (Phase 2). SDL_WINDOW_RESIZABLE lets the
  //    user resize it; we'll handle the resize event in Phase 2 by recreating
  //    the swapchain.
  SDL_Window *window = SDL_CreateWindow(
      "Vulkan Template", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280,
      720, SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE);
  if (!window) {
    std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
    SDL_Quit();
    return EXIT_FAILURE;
  }
  SDL_SetRelativeMouseMode(SDL_TRUE);
  // 3. Main loop. SDL_PollEvent drains the OS event queue without blocking;
  //    when there are no events left it returns 0 and we fall through to the
  //    (currently empty) per frame work.
  vkt::Renderer renderer;
  try {
    renderer.init(window);
    bool running = true;
    auto last_frame = std::chrono::high_resolution_clock::now();
    while (running) {
      auto now = std::chrono::high_resolution_clock::now();
      float dt = std::chrono::duration<float>(now - last_frame).count();
      last_frame = now;
      SDL_Event event;
      while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT)
          running = false;
        if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE)
          running = false;
        if (event.type == SDL_WINDOWEVENT &&
            event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
          renderer.notify_resize();
        }
        if (event.type == SDL_MOUSEMOTION) {
          renderer.apply_mouse_motion(static_cast<float>(event.motion.xrel),
                                      static_cast<float>(event.motion.yrel));
        }
      }
      const uint8_t *keys = SDL_GetKeyboardState(nullptr);
      renderer.apply_keyboard(keys, dt);
      renderer.draw_frame();
    }
  } catch (const std::exception &e) {
    std::fprintf(stderr, "Fatal: %s\n", e.what());
    renderer.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return EXIT_FAILURE;
  }
  // Phase 2: draw_frame()
  renderer.shutdown();
  SDL_DestroyWindow(window);
  SDL_Quit();
  return EXIT_SUCCESS;
}
