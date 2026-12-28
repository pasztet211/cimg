#include <stdio.h>
#include <string.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include "cimg.h"
#include "cimgb.h"

int main(int argc, char **argv)
{
    if (argc != 3) {
        printf("usage: cimg2png <input.cimg|input.cimgb> <output.png>\n");
        return 1;
    }

    const char *ext = strrchr(argv[1], '.');
    CIMGImage *image = NULL;

    if (ext && strcmp(ext, ".cimgb") == 0) {
        image = cimgb_read(argv[1]);
    } else {
        image = cimg_read(argv[1]);
    }

    if (!image) {
        printf("ERROR: failed to read CIMG/CIMGB file\n");
        return 1;
    }

    int stride = (int)(image->width * image->channels);
    if (!stbi_write_png(argv[2], (int)image->width, (int)image->height, (int)image->channels, image->pixels, stride)) {
        printf("ERROR: failed to save PNG\n");
        cimg_free(image);
        return 1;
    }

    cimg_free(image);
    return 0;
}
