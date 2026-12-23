#include <stdio.h>

#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>

#include "cimg.h"

int main(int argc, char **argv)
{
    if (argc != 3) {
        printf("usage: cimg2png <input.cimg> <output.png>\n");
        return 1;
    }

    CIMGImage *image =
        cimg_read(argv[1]);

    if (!image) {
        printf("ERROR: failed to read CIMG file\n");
        return 1;
    }

    SDL_Surface *surface =
        SDL_CreateRGBSurfaceWithFormatFrom(
            image->pixels,
            image->width,
            image->height,
            24,
            image->width * 3,
            SDL_PIXELFORMAT_RGB24
        );

    if (!surface) {
        printf("ERROR: failed to create SDL surface: %s\n",
               SDL_GetError());

        cimg_free(image);
        return 1;
    }

    if (IMG_SavePNG(surface, argv[2]) != 0) {
        printf("ERROR: failed to save PNG: %s\n",
               IMG_GetError());

        SDL_FreeSurface(surface);
        cimg_free(image);
        return 1;
    }

    SDL_FreeSurface(surface);
    cimg_free(image);

    return 0;
}