#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <stdlib.h>

#include "cimg_convert.h"

CIMGImage *cimg_load_image(
    const char *filename
)
{
    if (!filename) {
        return NULL;
    }

    SDL_Surface *loaded =
        IMG_Load(filename);

    if (!loaded) {
        return NULL;
    }

    SDL_Surface *converted =
        SDL_ConvertSurfaceFormat(
            loaded,
            SDL_PIXELFORMAT_RGB24,
            0
        );

    SDL_FreeSurface(loaded);

    if (!converted) {
        return NULL;
    }

    CIMGImage *image =
        malloc(sizeof(CIMGImage));

    if (!image) {
        SDL_FreeSurface(converted);
        return NULL;
    }

    image->width = (uint32_t)converted->w;
    image->height = (uint32_t)converted->h;

    size_t pixel_size =
        (size_t)image->width *
        (size_t)image->height *
        3;

    image->pixels = malloc(pixel_size);

    if (!image->pixels) {
        free(image);
        SDL_FreeSurface(converted);
        return NULL;
    }

    for (uint32_t y = 0; y < image->height; y++) {
        const uint8_t *source =
            (const uint8_t *)converted->pixels +
            (size_t)y * converted->pitch;

        uint8_t *destination =
            image->pixels +
            (size_t)y * image->width * 3;

        memcpy(
            destination,
            source,
            (size_t)image->width * 3
        );
    }

    SDL_FreeSurface(converted);

    return image;
}