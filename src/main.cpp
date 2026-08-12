#include "../Headers/Renderer.hpp"
#include <SDL3/SDL.h>

int main() {
    Renderer::Init();

    bool running = true;
    SDL_Event event;
    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) running = false;
            else if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) Renderer::OnFrameBufferResize();
        }
    }

    Renderer::Destroy();
    SDL_Quit();

    return 0;
}