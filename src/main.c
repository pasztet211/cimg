#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cimg.h"
#include "cimg_convert.h"
#include "cimg_render.h"
#include "cimgb.h"
#include "cimg_compress.h"
#include "cimgb_compress.h"

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("Usage: cimg <image>\n");
        return 1;
    }

    const char *input_path =
        argv[1];

    size_t input_length =
        strlen(input_path);

    char *extension =
        strrchr(input_path, '.');

    /*
     * Open an existing CIMG file.
     */

    // cimgb_test();
    // return 0;

    if (extension &&
        strcmp(extension, ".cimg") == 0) {

        if (argc >= 3 &&
            strcmp(argv[2], "--cimgb") == 0) {

            char output_path[1024];

            snprintf(
                output_path,
                sizeof(output_path),
                "%.*s.cimgb",
                (int)(extension - input_path),
                input_path
            );

            printf("Converting CIMG to CIMGB...\n");

            cimg_data data =
                cimg_read_data(input_path);

            if (!data.data) {
                printf("ERROR: failed to read CIMG data\n");
                return 1;
            }

            if (!cimgb_encode(
                    &data,
                    output_path
                )) {

                printf("ERROR: failed to encode CIMGB\n");

                free(data.data);
                return 1;
            }

            free(data.data);

            printf("CIMGB written successfully.\n");

            return 0;
        }

        printf("Reading CIMG...\n");

        CIMGImage *image =
            cimg_read(input_path);

        if (!image) {
            printf("ERROR: failed to read CIMG\n");
            return 1;
        }

        printf(
            "Loaded image: %u x %u\n",
            image->width,
            image->height
        );

        printf("Rendering...\n");

        cimg_render(image);

        cimg_free(image);

        return 0;
    }
    if (extension &&
        strcmp(extension, ".cimgb") == 0) {
            if (argc >= 3 &&
                strcmp(argv[2], "--cimg") == 0) {

                char output_path[1024];

                snprintf(
                    output_path,
                    sizeof(output_path),
                    "%.*s.cimg",
                    (int)(extension - input_path),
                    input_path
                );

                printf("Converting CIMGB to CIMG...\n");

                cimg_data data = {0};

                if (!cimgb_decode(
                        input_path,
                        &data
                    )) {

                    printf("ERROR: failed to decode CIMGB\n");
                    return 1;
                }

                uint8_t dimensions[8];

                for (size_t i = 0; i < 8; i++) {
                    if (data.data[i] > 255) {
                        free(data.data);
                        return 1;
                    }

                    dimensions[i] =
                        (uint8_t)data.data[i];
                }

                cimg_data cimg_data = {0};

                if (!cimg_encode(
                        dimensions,
                        8,
                        &cimg_data
                    )) {

                    printf("ERROR: failed to encode CIMG dimensions\n");

                    free(data.data);
                    return 1;
                }

                size_t compressed_size =
                    data.size - 8;

                uint32_t *combined_data = realloc(
                    cimg_data.data,
                    (cimg_data.size + compressed_size) *
                    sizeof(uint32_t)
                );

                if (!combined_data) {
                    cimg_data_free(&cimg_data);
                    free(data.data);
                    return 1;
                }

                cimg_data.data = combined_data;

                memcpy(
                    &cimg_data.data[cimg_data.size],
                    &data.data[8],
                    compressed_size * sizeof(uint32_t)
                );

                cimg_data.size += compressed_size;

                if (!cimg_write_data(
                        output_path,
                        &cimg_data
                    )) {

                    printf("ERROR: failed to write CIMG\n");

                    cimg_data_free(&cimg_data);
                    free(data.data);
                    return 1;
                }

                cimg_data_free(&cimg_data);
                free(data.data);

                printf("CIMG written successfully.\n");

                return 0;
            }

        printf("Reading CIMGB...\n");

        cimg_data data = {0};

        if (!cimgb_decode(
                input_path,
                &data
            )) {

            printf("ERROR: failed to decode CIMGB\n");
            return 1;
        }

        if (data.size < 8) {
            printf("ERROR: invalid CIMGB file\n");
            free(data.data);
            return 1;
        }

        uint8_t dimensions[8];

        for (size_t i = 0; i < 8; i++) {
            dimensions[i] = data.data[i];
        }

        uint32_t width =
            ((uint32_t)dimensions[0] << 24) |
            ((uint32_t)dimensions[1] << 16) |
            ((uint32_t)dimensions[2] << 8) |
            dimensions[3];

        uint32_t height =
            ((uint32_t)dimensions[4] << 24) |
            ((uint32_t)dimensions[5] << 16) |
            ((uint32_t)dimensions[6] << 8) |
            dimensions[7];

        cimg_data compressed = {
            .data = &data.data[8],
            .size = data.size - 8
        };

        printf(
            "CIMGB dimensions: %u x %u\n",
            width,
            height
        );

        printf(
            "Compressed size: %zu\n",
            compressed.size
        );

        CIMGImage *image =
            cimg_decompress(
                &compressed,
                width,
                height
            );

        if (!image) {
            printf(
                "ERROR: failed to decompress CIMGB\n"
            );

            free(data.data);
            return 1;
        }

        printf(
            "Loaded image: %u x %u\n",
            image->width,
            image->height
        );

        printf("Rendering...\n");

        cimg_render(image);

        cimg_free(image);
        free(data.data);

        return 0;
    }
    /*
    * Load a normal image.
    */

    printf("Loading image...\n");

    CIMGImage *image =
        cimg_load_image(input_path);

    if (!image) {
        printf("ERROR: failed to load image\n");
        return 1;
    }

    printf(
        "Loaded image: %u x %u\n",
        image->width,
        image->height
    );

    /*
     * PNG -> CIMGB
     */

    if (argc >= 3 &&
        strcmp(argv[2], "--cimgb") == 0) {

        size_t output_length =
            input_length + 7; /* ".cimgb" (6) + '\0' (1) */

        char *output_path =
            malloc(output_length);


        if (!output_path) {
            printf(
                "ERROR: failed to allocate output path\n"
            );

            cimg_free(image);
            return 1;
        }

        memcpy(
            output_path,
            input_path,
            input_length + 1
        );

        extension =
            strrchr(output_path, '.');

        if (extension) {
            strcpy(extension, ".cimgb");
        } else {
            strcpy(
                output_path + input_length,
                ".cimgb"
            );
        }

        printf(
            "Writing CIMGB: %s\n",
            output_path
        );

        if (!cimgb_write(
                output_path,
                image
            )) {

            printf(
                "ERROR: failed to write CIMGB\n"
            );

            free(output_path);
            cimg_free(image);
            return 1;
        }

        printf("CIMGB written successfully.\n");

        free(output_path);
        cimg_free(image);

        return 0;
    }

    /*
    * Create the .cimg output path.
    */

    size_t output_length =
        input_length + 6; /* ".cimg" (5) + '\0' (1) */

    char *output_path =
        malloc(output_length);

    if (!output_path) {
        printf(
            "ERROR: failed to allocate output path\n"
        );

        cimg_free(image);
        return 1;
    }

    memcpy(
        output_path,
        input_path,
        input_length + 1
    );

    extension =
        strrchr(output_path, '.');

    if (extension) {
        strcpy(extension, ".cimg");
    } else {
        strcpy(
            output_path + input_length,
            ".cimg"
        );
    }

    /*
    * Write CIMG.
    */

    printf(
        "Writing CIMG: %s\n",
        output_path
    );

    if (!cimg_write(
            output_path,
            image
        )) {

        printf(
            "ERROR: failed to write CIMG\n"
        );

        free(output_path);
        cimg_free(image);
        return 1;
    }

    printf("Done.");

    /*
    * Render the original image.
    */

    printf("Rendering...\n");

    cimg_render(image);

    free(output_path);
    cimg_free(image);

    return 0;
}