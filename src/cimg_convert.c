#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <stdlib.h>
#include <string.h>

#include "cimg_convert.h"

CIMGImage *cimg_load_image(
    const char *filename
)
{
    if (!filename) {
        return NULL;
    }

    SDL_Surface *loaded = IMG_Load(filename);
    if (!loaded) {
        return NULL;
    }

    uint8_t channels =
        (SDL_ISPIXELFORMAT_ALPHA(loaded->format->format) ||
         SDL_HasColorKey(loaded)) ? 4 : 3;


    uint32_t target_format =
        (channels == 4) ? SDL_PIXELFORMAT_RGBA32 : SDL_PIXELFORMAT_RGB24;

    SDL_Surface *converted =
        SDL_ConvertSurfaceFormat(
            loaded,
            target_format,
            0
        );

    SDL_FreeSurface(loaded);

    if (!converted) {
        return NULL;
    }

    CIMGImage *image = malloc(sizeof(CIMGImage));
    if (!image) {
        SDL_FreeSurface(converted);
        return NULL;
    }

    image->width = (uint32_t)converted->w;
    image->height = (uint32_t)converted->h;
    image->channels = channels;

    size_t row_bytes = (size_t)image->width * channels;
    size_t pixel_size = row_bytes * (size_t)image->height;

    image->pixels = malloc(pixel_size);

    if (!image->pixels) {
        free(image);
        SDL_FreeSurface(converted);
        return NULL;
    }

    for (uint32_t y = 0; y < image->height; y++) {
        const uint8_t *source =
            (const uint8_t *)converted->pixels +
            (size_t)y * (size_t)converted->pitch;

        uint8_t *destination =
            image->pixels +
            (size_t)y * row_bytes;

        memcpy(destination, source, row_bytes);
    }

    SDL_FreeSurface(converted);

    return image;
}
