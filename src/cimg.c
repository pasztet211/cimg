#include <stdint.h>
#include <stdlib.h>
#include <stddef.h>
#include <stdio.h>

#include "cimg.h"
#include "cimg_compress.h"

const uint32_t cimg_alphabet[266] = {
    0x0021, 0x0022, 0x0023, 0x0024, 0x000A, 0x0026, 0x0027, 0x0028,
    0x0029, 0x002A, 0x002B, 0x002C, 0x002D, 0x002E, 0x002F, 0x0030,
    0x0031, 0x0032, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037, 0x0038,
    0x0039, 0x003A, 0x003B, 0x003C, 0x003D, 0x003E, 0x003F, 0x0040,
    0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x0046, 0x0047, 0x0048,
    0x0049, 0x004A, 0x004B, 0x004C, 0x004D, 0x004E, 0x004F, 0x0050,
    0x0051, 0x0052, 0x0053, 0x0054, 0x0055, 0x0056, 0x0057, 0x0058,
    0x0059, 0x005A, 0x005B, 0x005C, 0x005D, 0x005E, 0x005F, 0x0060,

    0x0061, 0x0062, 0x0063, 0x0064, 0x0065, 0x0066, 0x0067, 0x0068,
    0x0069, 0x006A, 0x006B, 0x006C, 0x006D, 0x006E, 0x006F, 0x0070,
    0x0071, 0x0072, 0x0073, 0x0074, 0x0075, 0x0076, 0x0077, 0x0078,
    0x0079, 0x007A, 0x007B, 0x007C, 0x007D, 0x007E,

    0x00A1, 0x00A2, 0x00A3, 0x00A4, 0x00A5, 0x00A6, 0x00A7, 0x00A8,
    0x00A9, 0x00AA, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x00AF, 0x00B0,
    0x00B1, 0x00B2, 0x00B3, 0x00B4, 0x00B5, 0x00B6, 0x00B7, 0x00B8,
    0x00B9, 0x00BA, 0x00BB, 0x00BC, 0x00BD, 0x00BE, 0x00BF,

    0x00C0, 0x00C1, 0x00C2, 0x00C3, 0x00C4, 0x00C5, 0x00C6, 0x00C7,
    0x00C8, 0x00C9, 0x00CA, 0x00CB, 0x00CC, 0x00CD, 0x00CE, 0x00CF,
    0x00D0, 0x00D1, 0x00D2, 0x00D3, 0x00D4, 0x00D5, 0x00D6, 0x00D7,
    0x00D8, 0x00D9, 0x00DA, 0x00DB, 0x00DC, 0x00DD, 0x00DE, 0x00DF,
    0x00E0, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5, 0x00E6, 0x00E7,
    0x00E8, 0x00E9, 0x00EA, 0x00EB, 0x00EC, 0x00ED, 0x00EE, 0x00EF,
    0x00F0, 0x00F1, 0x00F2, 0x00F3, 0x00F4, 0x00F5, 0x00F6, 0x00F7,
    0x00F8, 0x00F9, 0x00FA, 0x00FB, 0x00FC, 0x00FD, 0x00FE, 0x00FF,

    0x0100, 0x0101, 0x0102, 0x0103, 0x0104, 0x0105, 0x0106, 0x0107,
    0x0108, 0x0109, 0x010A, 0x010B, 0x010C, 0x010D, 0x010E, 0x010F,
    0x0110, 0x0111, 0x0112, 0x0113, 0x0114, 0x0115, 0x0116, 0x0117,
    0x0118, 0x0119, 0x011A, 0x011B, 0x011C, 0x011D, 0x011E, 0x011F,
    0x0120, 0x0121, 0x0122, 0x0123, 0x0124, 0x0125, 0x0126, 0x0127,
    0x0128, 0x0129, 0x012A, 0x012B, 0x012C, 0x012D, 0x012E, 0x012F,
    0x0130, 0x0131, 0x0132, 0x0133, 0x0134, 0x0135, 0x0136, 0x0137,
    0x0138, 0x0139, 0x013A, 0x013B, 0x013C, 0x013D, 0x013E, 0x013F,
    0x0140, 0x0141, 0x0142, 0x0143, 0x0144, 0x0145, 0x0146, 0x0147,
    0x0148, 0x0149, 0x014A, 0x014B, 0x014C
};

#define CIMG_ALPHABET_SIZE 256

static int cimg_utf8_encode(
    uint32_t character,
    uint8_t output[4],
    size_t *size
)
{
    if (!output || !size) {
        return 0;
    }

    if (character <= 0x7F) {
        output[0] = (uint8_t)character;
        *size = 1;
    } else if (character <= 0x7FF) {
        output[0] =
            0xC0 | (uint8_t)(character >> 6);

        output[1] =
            0x80 | (uint8_t)(character & 0x3F);

        *size = 2;
    } else if (character <= 0xFFFF) {
        output[0] =
            0xE0 | (uint8_t)(character >> 12);

        output[1] =
            0x80 | (uint8_t)((character >> 6) & 0x3F);

        output[2] =
            0x80 | (uint8_t)(character & 0x3F);

        *size = 3;
    } else if (character <= 0x10FFFF) {
        output[0] =
            0xF0 | (uint8_t)(character >> 18);

        output[1] =
            0x80 | (uint8_t)((character >> 12) & 0x3F);

        output[2] =
            0x80 | (uint8_t)((character >> 6) & 0x3F);

        output[3] =
            0x80 | (uint8_t)(character & 0x3F);

        *size = 4;
    } else {
        return 0;
    }

    return 1;
}

static int cimg_utf8_decode(
    const uint8_t *input,
    size_t size,
    uint32_t *character,
    size_t *consumed
)
{
    if (!input || !character || !consumed || size == 0) {
        return 0;
    }

    if (input[0] <= 0x7F) {
        *character = input[0];
        *consumed = 1;
        return 1;
    }

    if ((input[0] & 0xE0) == 0xC0) {
        if (size < 2 ||
            (input[1] & 0xC0) != 0x80) {
            return 0;
        }

        *character =
            ((uint32_t)(input[0] & 0x1F) << 6) |
            (input[1] & 0x3F);

        *consumed = 2;
        return 1;
    }

    if ((input[0] & 0xF0) == 0xE0) {
        if (size < 3 ||
            (input[1] & 0xC0) != 0x80 ||
            (input[2] & 0xC0) != 0x80) {
            return 0;
        }

        *character =
            ((uint32_t)(input[0] & 0x0F) << 12) |
            ((uint32_t)(input[1] & 0x3F) << 6) |
            (input[2] & 0x3F);

        *consumed = 3;
        return 1;
    }

    if ((input[0] & 0xF8) == 0xF0) {
        if (size < 4 ||
            (input[1] & 0xC0) != 0x80 ||
            (input[2] & 0xC0) != 0x80 ||
            (input[3] & 0xC0) != 0x80) {
            return 0;
        }

        *character =
            ((uint32_t)(input[0] & 0x07) << 18) |
            ((uint32_t)(input[1] & 0x3F) << 12) |
            ((uint32_t)(input[2] & 0x3F) << 6) |
            (input[3] & 0x3F);

        *consumed = 4;
        return 1;
    }

    return 0;
}

int cimg_encode_byte(
    const uint8_t *value,
    uint32_t *character
)
{
    if (!value || !character) {
        return 0;
    }

    *character = cimg_alphabet[*value];

    return 1;
}

int cimg_decode_character(const uint32_t *character, uint8_t *value)
{
    for (size_t i = 0; i < CIMG_ALPHABET_SIZE; i++) {
        if (cimg_alphabet[i] == *character) {
            *value = (uint8_t)i;
            return 1;
        }
    }

    return 0;
}

int cimg_encode(
    const uint8_t *input,
    size_t size,
    cimg_data *output
)
{
    if (!input || !output) {
        return 0;
    }

    output->data = malloc(size * sizeof(uint32_t));

    if (!output->data && size != 0) {
        return 0;
    }

    output->size = size;

    for (size_t i = 0; i < size; i++) {
        if (!cimg_encode_byte(
                &input[i],
                &output->data[i])) {

            free(output->data);
            output->data = NULL;
            output->size = 0;

            return 0;
        }
    }

    return 1;
}

int cimg_decode(
    const cimg_data *input,
    uint8_t **output,
    size_t *size
)
{
    if (!input || !output || !size) {
        return 0;
    }

    *output = malloc(input->size);

    if (!*output && input->size != 0) {
        return 0;
    }

    *size = input->size;

    for (size_t i = 0; i < input->size; i++) {
        if (!cimg_decode_character(
                &input->data[i],
                &(*output)[i])) {

            free(*output);
            *output = NULL;
            *size = 0;
            return 0;
        }
    }

    return 1;
}

void cimg_free(CIMGImage *image)
{
    if (!image) {
        return;
    }

    free(image->pixels);
    free(image);
}

void cimg_data_free(cimg_data *data)
{
    if (!data) {
        return;
    }

    free(data->data);
    data->data = NULL;
    data->size = 0;
}

int cimg_write(
    const char *filename,
    const CIMGImage *image
)
{
    if (!filename || !image || !image->pixels) {
        return 0;
    }

    FILE *file = fopen(filename, "wb");

    if (!file) {
        return 0;
    }

    uint8_t dimensions[8] = {
        (uint8_t)(image->width >> 24),
        (uint8_t)(image->width >> 16),
        (uint8_t)(image->width >> 8),
        (uint8_t)image->width,

        (uint8_t)(image->height >> 24),
        (uint8_t)(image->height >> 16),
        (uint8_t)(image->height >> 8),
        (uint8_t)image->height
    };

    cimg_data encoded = {0};

    /*
     * Write width and height.
     */
    if (!cimg_encode(dimensions, 8, &encoded)) {
        printf("ERROR: failed to encode dimensions\n");
        fclose(file);
        return 0;
    }

    for (size_t i = 0; i < encoded.size; i++) {
        uint8_t utf8[4];
        size_t utf8_size = 0;

        if (!cimg_utf8_encode(
                encoded.data[i],
                utf8,
                &utf8_size)) {

            printf("ERROR: failed to UTF-8 encode dimension %zu\n", i);

            cimg_data_free(&encoded);
            fclose(file);
            return 0;
        }

        if (fwrite(
                utf8,
                1,
                utf8_size,
                file
            ) != utf8_size) {

            printf("ERROR: failed to write dimension %zu\n", i);

            cimg_data_free(&encoded);
            fclose(file);
            return 0;
        }
    }

    cimg_data_free(&encoded);

        /*
     * Write compressed RGB pixel data.
     */

    cimg_data compressed = {0};

    printf("Compressing pixel data...\n");

    if (!cimg_compress(
            image,
            &compressed)) {

        printf("ERROR: failed to compress pixels\n");
        fclose(file);
        return 0;
    }

    printf(
        "Compressed to %zu Unicode symbols.\n",
        compressed.size
    );

    for (size_t i = 0; i < compressed.size; i++) {

        uint8_t utf8[4];
        size_t utf8_size = 0;

        if (!cimg_utf8_encode(
                compressed.data[i],
                utf8,
                &utf8_size)) {

            printf(
                "ERROR: failed to UTF-8 encode pixel symbol %zu\n",
                i
            );

            cimg_data_free(&compressed);
            fclose(file);
            return 0;
        }

        if (fwrite(
                utf8,
                1,
                utf8_size,
                file
            ) != utf8_size) {

            printf(
                "ERROR: failed to write pixel symbol %zu\n",
                i
            );

            cimg_data_free(&compressed);
            fclose(file);
            return 0;
        }
    }

    cimg_data_free(&compressed);

    fclose(file);

    return 1;
}

CIMGImage *cimg_read(
    const char *filename
)
{
    if (!filename) {
        printf("DEBUG: filename is NULL\n");
        return NULL;
    }

    FILE *file = fopen(filename, "rb");

    if (!file) {
        printf("DEBUG: fopen failed\n");
        return NULL;
    }

    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    fseek(file, 0, SEEK_SET);

    if (file_size <= 0) {
        printf("DEBUG: invalid file size\n");
        fclose(file);
        return NULL;
    }

    uint8_t *file_data = malloc((size_t)file_size);

    if (!file_data) {
        fclose(file);
        return NULL;
    }

    if (fread(
            file_data,
            1,
            (size_t)file_size,
            file
        ) != (size_t)file_size) {

        free(file_data);
        fclose(file);
        return NULL;
    }

    fclose(file);

    /*
     * note: Every Unicode character takes at least one
     * byte in UTF-8, so file_size is a safe upper
     * bound for the number of decoded characters.
     */
    uint32_t *characters =
        malloc((size_t)file_size * sizeof(uint32_t));

    if (!characters) {
        free(file_data);
        return NULL;
    }

    size_t character_count = 0;
    size_t position = 0;

    while (position < (size_t)file_size) {
        size_t consumed;

        if (!cimg_utf8_decode(
                &file_data[position],
                (size_t)file_size - position,
                &characters[character_count],
                &consumed)) {

            printf(
                "ERROR: invalid UTF-8 at byte %zu\n",
                position
            );

            free(characters);
            free(file_data);
            return NULL;
        }

        position += consumed;
        character_count++;
    }

    free(file_data);

    if (character_count < 8) {
        printf("ERROR: file is too small\n");

        free(characters);
        return NULL;
    }

    /*
     * Decode the first 8 Unicode characters into
     * the 8 dimension bytes.
     */
    uint8_t dimensions[8];

    for (size_t i = 0; i < 8; i++) {
        if (!cimg_decode_character(
                &characters[i],
                &dimensions[i])) {

            printf(
                "ERROR: invalid dimension character %zu\n",
                i
            );

            free(characters);
            return NULL;
        }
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

    if (width == 0 || height == 0) {
        printf("ERROR: invalid image dimensions\n");

        free(characters);
        return NULL;
    }

    /*
     * The remaining Unicode characters are compressed
     * pixel data.
     */

    cimg_data compressed = {
        .data = &characters[8],
        .size = character_count - 8
    };

    CIMGImage *image =
        cimg_decompress(
            &compressed,
            width,
            height
        );

    free(characters);

    if (!image) {
        printf("ERROR: failed to decompress image\n");
        return NULL;
    }

    return image;
}

cimg_data cimg_read_data(const char *filename)
{
    cimg_data result = {0};

    if (!filename) {
        return result;
    }

    FILE *file = fopen(filename, "rb");

    if (!file) {
        return result;
    }

    fseek(file, 0, SEEK_END);

    long file_size = ftell(file);

    if (file_size <= 0) {
        fclose(file);
        return result;
    }

    rewind(file);

    uint8_t *bytes = malloc((size_t)file_size);

    if (!bytes) {
        fclose(file);
        return result;
    }

    if (fread(
            bytes,
            1,
            (size_t)file_size,
            file
        ) != (size_t)file_size) {

        free(bytes);
        fclose(file);
        return result;
    }

    fclose(file);

    result.data = malloc(
        (size_t)file_size * sizeof(uint32_t)
    );

    if (!result.data) {
        free(bytes);
        return result;
    }

    size_t i = 0;

    while (i < (size_t)file_size) {

        uint8_t first = bytes[i];

        uint32_t character;
        size_t length;

        if (first < 0x80) {
            character = first;
            length = 1;

        } else if ((first & 0xE0) == 0xC0) {
            if (i + 1 >= (size_t)file_size) {
                goto fail;
            }

            character =
                ((uint32_t)(first & 0x1F) << 6) |
                (bytes[i + 1] & 0x3F);

            length = 2;

        } else if ((first & 0xF0) == 0xE0) {
            if (i + 2 >= (size_t)file_size) {
                goto fail;
            }

            character =
                ((uint32_t)(first & 0x0F) << 12) |
                ((uint32_t)(bytes[i + 1] & 0x3F) << 6) |
                (bytes[i + 2] & 0x3F);

            length = 3;

        } else if ((first & 0xF8) == 0xF0) {
            if (i + 3 >= (size_t)file_size) {
                goto fail;
            }

            character =
                ((uint32_t)(first & 0x07) << 18) |
                ((uint32_t)(bytes[i + 1] & 0x3F) << 12) |
                ((uint32_t)(bytes[i + 2] & 0x3F) << 6) |
                (bytes[i + 3] & 0x3F);

            length = 4;

        } else {
            goto fail;
        }

        result.data[result.size++] = character;
        i += length;
    }

    free(bytes);

    return result;

fail:
    free(bytes);
    free(result.data);

    result.data = NULL;
    result.size = 0;

    return result;
}

int cimg_write_data(
    const char *filename,
    const cimg_data *data
)
{
    if (!filename || !data || !data->data) {
        return 0;
    }

    FILE *file = fopen(filename, "wb");

    if (!file) {
        return 0;
    }

    for (size_t i = 0; i < data->size; i++) {
        uint32_t character = data->data[i];

        if (character <= 0x7F) {
            uint8_t bytes[1] = {
                (uint8_t)character
            };

            if (fwrite(bytes, 1, 1, file) != 1) {
                fclose(file);
                return 0;
            }
        }
        else if (character <= 0x7FF) {
            uint8_t bytes[2] = {
                (uint8_t)(0xC0 | (character >> 6)),
                (uint8_t)(0x80 | (character & 0x3F))
            };

            if (fwrite(bytes, 1, 2, file) != 2) {
                fclose(file);
                return 0;
            }
        }
        else if (character <= 0xFFFF) {
            uint8_t bytes[3] = {
                (uint8_t)(0xE0 | (character >> 12)),
                (uint8_t)(0x80 | ((character >> 6) & 0x3F)),
                (uint8_t)(0x80 | (character & 0x3F))
            };

            if (fwrite(bytes, 1, 3, file) != 3) {
                fclose(file);
                return 0;
            }
        }
        else if (character <= 0x10FFFF) {
            uint8_t bytes[4] = {
                (uint8_t)(0xF0 | (character >> 18)),
                (uint8_t)(0x80 | ((character >> 12) & 0x3F)),
                (uint8_t)(0x80 | ((character >> 6) & 0x3F)),
                (uint8_t)(0x80 | (character & 0x3F))
            };

            if (fwrite(bytes, 1, 4, file) != 4) {
                fclose(file);
                return 0;
            }
        }
        else {
            fclose(file);
            return 0;
        }
    }

    fclose(file);
    return 1;
}