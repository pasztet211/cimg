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

    int has_alpha_fmt =
        SDL_ISPIXELFORMAT_ALPHA(loaded->format->format) ||
        SDL_HasColorKey(loaded);

    SDL_Surface *converted =
        SDL_ConvertSurfaceFormat(
            loaded,
            has_alpha_fmt ? SDL_PIXELFORMAT_RGBA32 : SDL_PIXELFORMAT_RGB24,
            0
        );

    SDL_FreeSurface(loaded);

    if (!converted) {
        return NULL;
    }

    uint32_t width = (uint32_t)converted->w;
    uint32_t height = (uint32_t)converted->h;
    uint8_t channels = has_alpha_fmt ? 4 : 3;

    /* Downgrade RGBA to 3-channel RGB if every pixel has alpha == 255 */
    if (channels == 4) {
        int uses_alpha = 0;
        for (uint32_t y = 0; y < height && !uses_alpha; y++) {
            const uint8_t *row =
                (const uint8_t *)converted->pixels + (size_t)y * (size_t)converted->pitch;
            for (uint32_t x = 0; x < width; x++) {
                if (row[x * 4 + 3] != 255) {
                    uses_alpha = 1;
                    break;
                }
            }
        }
        if (!uses_alpha) {
            channels = 3;
        }
    }

    CIMGImage *image = malloc(sizeof(CIMGImage));
    if (!image) {
        SDL_FreeSurface(converted);
        return NULL;
    }

    image->width = width;
    image->height = height;
    image->channels = channels;

    size_t row_bytes = (size_t)width * channels;
    image->pixels = malloc(row_bytes * (size_t)height);

    if (!image->pixels) {
        free(image);
        SDL_FreeSurface(converted);
        return NULL;
    }

    for (uint32_t y = 0; y < height; y++) {
        const uint8_t *source =
            (const uint8_t *)converted->pixels + (size_t)y * (size_t)converted->pitch;
        uint8_t *destination =
            image->pixels + (size_t)y * row_bytes;

        if (converted->format->BytesPerPixel == channels) {
            memcpy(destination, source, row_bytes);
        } else {
            for (uint32_t x = 0; x < width; x++) {
                destination[x * 3 + 0] = source[x * 4 + 0];
                destination[x * 3 + 1] = source[x * 4 + 1];
                destination[x * 3 + 2] = source[x * 4 + 2];
            }
        }
    }

    SDL_FreeSurface(converted);
    return image;
}
