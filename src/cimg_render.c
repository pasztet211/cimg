#include <SDL2/SDL.h>

#include "cimg_render.h"

int cimg_render(
    const CIMGImage *image
)
{
    if (!image || !image->pixels ||
        image->width == 0 ||
        image->height == 0 ||
        (image->channels != 3 && image->channels != 4)) {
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

    SDL_SetHint(
        SDL_HINT_RENDER_SCALE_QUALITY,
        "0"
    );

    uint32_t pixel_format =
        (image->channels == 4)
            ? SDL_PIXELFORMAT_RGBA32
            : SDL_PIXELFORMAT_RGB24;

    SDL_Texture *texture = SDL_CreateTexture(
        renderer,
        pixel_format,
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

    if (image->channels == 4) {
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    }

    int pitch = (int)image->width * image->channels;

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

    /* Dark gray background so transparent areas and white sprites are clearly visible */
    SDL_SetRenderDrawColor(renderer, 48, 48, 48, 255);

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

        SDL_Delay(16);
    }

    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);

    SDL_Quit();

    return 1;
}
