#include <SDL2/SDL.h>

#include "cimg_render.h"

int cimg_render(
    const CIMGImage *image
)
{
    if (!image || !image->pixels ||
        image->width == 0 ||
        image->height == 0) {
        return 0;
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        return 0;
    }

    uint32_t scale = 1;

    if (image->width < 100 ||
        image->height < 100) {

        uint32_t scale_x =
            (100 + image->width - 1) /
            image->width;

        uint32_t scale_y =
            (100 + image->height - 1) /
            image->height;

        scale =
            scale_x > scale_y
                ? scale_x
                : scale_y;
    }

    uint32_t window_width =
        image->width * scale;

    uint32_t window_height =
        image->height * scale;

    SDL_Window *window = SDL_CreateWindow(
        "CIMG",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        (int)window_width,
        (int)window_height,
        SDL_WINDOW_SHOWN
    );

    if (!window) {
        SDL_Quit();
        return 0;
    }

    SDL_Renderer *renderer = SDL_CreateRenderer(
        window,
        -1,
        SDL_RENDERER_ACCELERATED
    );

    if (!renderer) {
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    }

    SDL_Texture *texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_RGB24,
        SDL_TEXTUREACCESS_STATIC,
        (int)image->width,
        (int)image->height
    );

    if (!texture) {
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    }

    int pitch = (int)image->width * 3;

    if (SDL_UpdateTexture(
            texture,
            NULL,
            image->pixels,
            pitch
        ) != 0) {

        SDL_DestroyTexture(texture);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();

        return 0;
    }

    SDL_SetHint(
        SDL_HINT_RENDER_SCALE_QUALITY,
        "0"
    );

    int running = 1;

    while (running) {
        SDL_Event event;

        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running = 0;
            }
        }

        SDL_RenderClear(renderer);

        SDL_RenderCopy(
            renderer,
            texture,
            NULL,
            NULL
        );

        SDL_RenderPresent(renderer);
    }

    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);

    SDL_Quit();

    return 1;
}