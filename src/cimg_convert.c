#include <stdlib.h>
#include <string.h>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "cimg_convert.h"

CIMGImage *cimg_load_image(const char *filename)
{
    if (!filename) {
        return NULL;
    }

    int w = 0, h = 0, orig_channels = 0;
    if (!stbi_info(filename, &w, &h, &orig_channels) || w <= 0 || h <= 0) {
        return NULL;
    }

    /* Expand 1-channel grayscale to RGB (3) and 2-channel gray+alpha to RGBA (4) */
    int load_channels = (orig_channels == 4 || orig_channels == 2) ? 4 : 3;

    uint8_t *pixels = stbi_load(filename, &w, &h, &orig_channels, load_channels);
    if (!pixels) {
        return NULL;
    }

    uint32_t width = (uint32_t)w;
    uint32_t height = (uint32_t)h;
    uint8_t channels = (uint8_t)load_channels;

    /* Downgrade RGBA to 3-channel RGB if every pixel has alpha == 255 */
    if (channels == 4) {
        int uses_alpha = 0;
        size_t total_pixels = (size_t)width * (size_t)height;
        for (size_t i = 0; i < total_pixels; i++) {
            if (pixels[i * 4 + 3] != 255) {
                uses_alpha = 1;
                break;
            }
        }
        if (!uses_alpha) {
            channels = 3;
        }
    }

    CIMGImage *image = malloc(sizeof(CIMGImage));
    if (!image) {
        stbi_image_free(pixels);
        return NULL;
    }

    image->width = width;
    image->height = height;
    image->channels = channels;

    size_t total_bytes = (size_t)width * (size_t)height * (size_t)channels;
    image->pixels = malloc(total_bytes);
    if (!image->pixels) {
        free(image);
        stbi_image_free(pixels);
        return NULL;
    }

    if (load_channels == channels) {
        memcpy(image->pixels, pixels, total_bytes);
    } else {
        /* Pack RGBA -> RGB */
        size_t total_pixels = (size_t)width * (size_t)height;
        for (size_t i = 0; i < total_pixels; i++) {
            image->pixels[i * 3 + 0] = pixels[i * 4 + 0];
            image->pixels[i * 3 + 1] = pixels[i * 4 + 1];
            image->pixels[i * 3 + 2] = pixels[i * 4 + 2];
        }
    }

    stbi_image_free(pixels);
    return image;
}
