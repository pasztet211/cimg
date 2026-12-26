#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>

#include "cimg_compress.h"


static int cimg_pixels_equal(
    const uint8_t *a,
    const uint8_t *b
)
{
    return a[0] == b[0] &&
           a[1] == b[1] &&
           a[2] == b[2];
}

static void cimg_encode_count(
    uint32_t count,
    uint32_t output[3],
    size_t *size
)
{
    if (count < 0x100) {
        *size = 1;
    } else if (count < 0x10000) {
        *size = 2;
    } else {
        *size = 3;
    }

    for (size_t i = 0; i < *size; i++) {
        size_t shift = (*size - 1 - i) * 8;
        uint8_t byte =
            (uint8_t)((count >> shift) & 0xFFu);

        output[i] =
            cimg_alphabet[byte];
    }
}

static uint8_t *cimg_delta_encode(
    const CIMGImage *input
)
{
    size_t width =
        (size_t)input->width;

    size_t height =
        (size_t)input->height;

    size_t pixel_count =
        width * height;

    uint8_t *delta =
        malloc(pixel_count * 3);

    if (!delta) {
        return NULL;
    }

    for (size_t y = 0; y < height; y++) {
        for (size_t x = 0; x < width; x++) {

            size_t pixel =
                y * width + x;

            for (int channel = 0;
                 channel < 3;
                 channel++) {

                uint8_t current =
                    input->pixels[pixel * 3 + channel];

                uint8_t prediction;

                if (x == 0 && y == 0) {

                    prediction = 0;

                } else if (x == 0) {

                    prediction =
                        input->pixels[
                            ((y - 1) * width) * 3 +
                            channel
                        ];

                } else if (y == 0) {

                    prediction =
                        input->pixels[
                            (y * width + x - 1) * 3 +
                            channel
                        ];

                } else {

                    uint8_t left =
                        input->pixels[
                            (y * width + x - 1) * 3 +
                            channel
                        ];

                    uint8_t up =
                        input->pixels[
                            ((y - 1) * width + x) * 3 +
                            channel
                        ];

                    uint8_t upper_left =
                        input->pixels[
                            ((y - 1) * width + x - 1) * 3 +
                            channel
                        ];

                    int p =
                        (int)left +
                        (int)up -
                        (int)upper_left;

                    int pa =
                        abs(p - (int)left);

                    int pb =
                        abs(p - (int)up);

                    int pc =
                        abs(p - (int)upper_left);

                    if (pa <= pb && pa <= pc) {
                        prediction = left;
                    } else if (pb <= pc) {
                        prediction = up;
                    } else {
                        prediction = upper_left;
                    }
                }

                delta[pixel * 3 + channel] =
                    (uint8_t)(current - prediction);
            }
        }
    }

    return delta;
}

static void cimg_delta_decode(
    const uint8_t *delta,
    uint8_t *pixels,
    uint32_t width,
    uint32_t height
)
{
    size_t image_width = (size_t)width;
    size_t image_height = (size_t)height;

    for (size_t y = 0; y < image_height; y++) {
        for (size_t x = 0; x < image_width; x++) {

            size_t pixel =
                y * image_width + x;

            for (int channel = 0;
                 channel < 3;
                 channel++) {

                uint8_t prediction;

                if (x == 0 && y == 0) {

                    prediction = 0;

                } else if (x == 0) {

                    prediction =
                        pixels[
                            ((y - 1) * image_width) * 3 +
                            channel
                        ];

                } else if (y == 0) {

                    prediction =
                        pixels[
                            (y * image_width + x - 1) * 3 +
                            channel
                        ];

                } else {

                    uint8_t left =
                        pixels[
                            (y * image_width + x - 1) * 3 +
                            channel
                        ];

                    uint8_t up =
                        pixels[
                            ((y - 1) * image_width + x) * 3 +
                            channel
                        ];

                    uint8_t upper_left =
                        pixels[
                            ((y - 1) * image_width + x - 1) * 3 +
                            channel
                        ];

                    int p =
                        (int)left +
                        (int)up -
                        (int)upper_left;

                    int pa =
                        abs(p - (int)left);

                    int pb =
                        abs(p - (int)up);

                    int pc =
                        abs(p - (int)upper_left);

                    if (pa <= pb && pa <= pc) {
                        prediction = left;
                    } else if (pb <= pc) {
                        prediction = up;
                    } else {
                        prediction = upper_left;
                    }
                }

                pixels[pixel * 3 + channel] =
                    (uint8_t)(
                        prediction +
                        delta[pixel * 3 + channel]
                    );
            }
        }
    }
}

static int cimg_compress_patterns(
    cimg_data **data
)
{
    if (!*data || !(*data)->data || (*data)->size < 5) {
        return 1;
    }

    size_t max_size = (*data)->size * 2;
    uint32_t *compressed =
        malloc(max_size * sizeof(uint32_t));

    if (!compressed) {
        return 0;
    }

    size_t input = 0;
    size_t output = 0;

    while (input < (*data)->size) {
        size_t pattern_start = input;
        size_t pattern_end = input;
        size_t elements = 0;

        while (pattern_end < (*data)->size) {
            size_t element_end = pattern_end;

            if ((*data)->data[element_end] == CIMG_REPEAT_MARKER ||
                (*data)->data[element_end] == CIMG_BLACK_RLE_START ||
                (*data)->data[element_end] == CIMG_WHITE_RLE_START) {

                uint32_t end_marker;

                if ((*data)->data[element_end] == CIMG_REPEAT_MARKER) {
                    end_marker = CIMG_COUNTER_END_MARKER;
                } else if ((*data)->data[element_end] == CIMG_BLACK_RLE_START) {
                    end_marker = CIMG_BLACK_RLE_END;
                } else {
                    end_marker = CIMG_WHITE_RLE_END;
                }

                element_end++;

                while (element_end < (*data)->size &&
                    (*data)->data[element_end] != end_marker) {

                    element_end++;
                }

                if (element_end >= (*data)->size) {
                    break;
                }

                element_end++;
            } else {
                element_end++;

                if (element_end >= (*data)->size ||
                    (*data)->data[element_end] !=
                        CIMG_GRAYSCALE_MARKER) {

                    break;
                }

                element_end++;
            }

            pattern_end = element_end;
            elements++;
        }

        if (elements >= 3) {
            size_t position = pattern_start;

            compressed[output++] =
                CIMG_PATTERN_START;

            while (position < pattern_end) {
                if ((*data)->data[position] == CIMG_REPEAT_MARKER ||
                    (*data)->data[position] == CIMG_BLACK_RLE_START ||
                    (*data)->data[position] == CIMG_WHITE_RLE_START) {

                    uint32_t end_marker;

                    if ((*data)->data[position] == CIMG_REPEAT_MARKER) {
                        end_marker = CIMG_COUNTER_END_MARKER;
                    } else if ((*data)->data[position] ==
                               CIMG_BLACK_RLE_START) {
                        end_marker = CIMG_BLACK_RLE_END;
                    } else {
                        end_marker = CIMG_WHITE_RLE_END;
                    }

                    do {
                        compressed[output++] =
                            (*data)->data[position];

                    } while ((*data)->data[position++] != end_marker);

                } else {
                    compressed[output++] =
                        (*data)->data[position++];

                    position++;
                }
            }

            compressed[output++] =
                CIMG_PATTERN_END;

            input = pattern_end;

        } else {
            size_t element_end = input + 1;

            if ((*data)->data[input] == CIMG_REPEAT_MARKER ||
                (*data)->data[input] == CIMG_BLACK_RLE_START ||
                (*data)->data[input] == CIMG_WHITE_RLE_START) {

                uint32_t end_marker;

                if ((*data)->data[input] == CIMG_REPEAT_MARKER) {
                    end_marker = CIMG_COUNTER_END_MARKER;
                } else if ((*data)->data[input] == CIMG_BLACK_RLE_START) {
                    end_marker = CIMG_BLACK_RLE_END;
                } else {
                    end_marker = CIMG_WHITE_RLE_END;
                }

                while (element_end < (*data)->size &&
                       (*data)->data[element_end] !=
                           end_marker) {

                    element_end++;
                }

                if (element_end < (*data)->size) {
                    element_end++;
                }

            } else if (element_end < (*data)->size &&
                       (*data)->data[element_end] ==
                           CIMG_GRAYSCALE_MARKER) {

                element_end++;

            } else {
                element_end += 2;
            }

            while (input < element_end &&
                   input < (*data)->size) {

                compressed[output++] =
                    (*data)->data[input++];
            }
        }
    }

    free((*data)->data);
    (*data)->data = compressed;
    (*data)->size = output;

    return 1;
}

static int cimg_decompress_patterns(
    const cimg_data *input,
    cimg_data *output
)
{
    if (!input || !output || !input->data) {
        return 0;
    }

    /*
     * Pattern expansion can never be larger than
     * the original uncompressed pixel stream by an
     * absurd amount, but allocate generously.
     */
    size_t max_size = input->size * 2 + 1;

    output->data =
        malloc(max_size * sizeof(uint32_t));

    if (!output->data) {
        return 0;
    }

    output->size = 0;

    size_t position = 0;

    while (position < input->size) {
        uint32_t character =
            input->data[position++];

        if (character != CIMG_PATTERN_START) {
            output->data[output->size++] = character;
            continue;
        }

        /*
         * Expand:
         *
         * ņABC...ń
         *
         * into:
         *
         * AńBńCń...
         *
         * except Ń...Ņ is one opaque element and
         * gets no ń after it.
         */
        while (position < input->size) {
            character = input->data[position++];

            /*
             * Final ń closes the pattern.
             */
            if (character == CIMG_PATTERN_END) {
                break;
            }

            /*
             * Ń...Ņ is copied as one complete block.
             * No ń is inserted after it.
             */
            if (character == CIMG_REPEAT_MARKER ||
                character == CIMG_BLACK_RLE_START ||
                character == CIMG_WHITE_RLE_START) {

                uint32_t end_marker;

                if (character == CIMG_REPEAT_MARKER) {

                    end_marker =
                        CIMG_COUNTER_END_MARKER;

                } else if (character == CIMG_BLACK_RLE_START) {

                    end_marker =
                        CIMG_BLACK_RLE_END;

                } else {

                    end_marker =
                        CIMG_WHITE_RLE_END;
                }

                output->data[output->size++] =
                    character;

                while (position < input->size) {

                    character =
                        input->data[position++];

                    output->data[output->size++] =
                        character;

                    if (character == end_marker) {
                        break;
                    }
                }

                continue;
            }
            /*
            * Normal pattern element.
            */
            output->data[output->size++] =
                character;

            output->data[output->size++] =
                CIMG_GRAYSCALE_MARKER;
        }
    }

    return 1;
}

int cimg_compress(
    const CIMGImage *input,
    cimg_data *output
)
{
    if (!input || !output || !input->pixels) {
        return 0;
    }

    size_t pixel_count =
        (size_t)input->width *
        (size_t)input->height;

    /*
     * Check for a solid image.
     */

    int solid = 1;

    const uint8_t *first_pixel =
        &input->pixels[0];

    for (size_t pixel = 1;
         pixel < pixel_count;
         pixel++) {

        if (!cimg_pixels_equal(
                first_pixel,
                &input->pixels[pixel * 3])) {

            solid = 0;
            break;
        }
    }

    if (solid) {

        output->data =
            malloc(4 * sizeof(uint32_t));

        if (!output->data) {
            return 0;
        }

        output->size = 0;

        /*
         * Solid image marker.
         */

        output->data[output->size++] =
            CIMG_REPEAT_MARKER;

        /*
         * Grayscale solid image.
         */

        if (first_pixel[0] == first_pixel[1] &&
            first_pixel[1] == first_pixel[2]) {

            output->data[output->size++] =
                cimg_alphabet[first_pixel[0]];

            output->data[output->size++] =
                CIMG_GRAYSCALE_MARKER;

        /*
         * Normal solid RGB image.
         */

        } else {

            output->data[output->size++] =
                cimg_alphabet[first_pixel[0]];

            output->data[output->size++] =
                cimg_alphabet[first_pixel[1]];

            output->data[output->size++] =
                cimg_alphabet[first_pixel[2]];
        }

        return 1;
    }

    uint8_t *delta =
        cimg_delta_encode(input);

    if (!delta) {
        return 0;
    }

    size_t max_size =
        pixel_count * 3 +
        pixel_count / 2 * 5;

    output->data =
        malloc(max_size * sizeof(uint32_t));

    if (!output->data && max_size != 0) {
        free(delta);
        return 0;
    }

    output->size = 0;

    for (size_t pixel = 0;
         pixel < pixel_count;
         ) {

        const uint8_t *current =
            &delta[pixel * 3];

        size_t run_length = 1;

        while (pixel + run_length < pixel_count &&
             run_length <= 0xFFFFFF &&
               cimg_pixels_equal(
                   current,
                   &delta[(pixel + run_length) * 3])) {

            run_length++;
        }

                /*
         * Store the first pixel.
         */

        if (run_length > 1 &&
            current[0] == 0 &&
            current[1] == 0 &&
            current[2] == 0) {

            /*
             * Black delta RLE:
             *
             * !ńŃ<count>Ņ
             *
             * becomes:
             *
             * ň<count>ŉ
             */

            uint32_t count =
                (uint32_t)(run_length - 1);

            uint32_t encoded_count[3];
            size_t count_size;

            cimg_encode_count(
                count,
                encoded_count,
                &count_size
            );

            output->data[output->size++] =
                CIMG_BLACK_RLE_START;

            for (size_t i = 0; i < count_size; i++) {
                output->data[output->size++] =
                    encoded_count[i];
            }

            output->data[output->size++] =
                CIMG_BLACK_RLE_END;

        } else if (run_length > 1 &&
                   current[0] == 255 &&
                   current[1] == 255 &&
                   current[2] == 255) {

            /*
             * White delta RLE:
             *
             * łńŃ<count>Ņ
             *
             * becomes:
             *
             * Ő<count>ő
             */

            uint32_t count =
                (uint32_t)(run_length - 1);

            uint32_t encoded_count[3];
            size_t count_size;

            cimg_encode_count(
                count,
                encoded_count,
                &count_size
            );

            output->data[output->size++] =
                CIMG_WHITE_RLE_START;

            for (size_t i = 0; i < count_size; i++) {
                output->data[output->size++] =
                    encoded_count[i];
            }

            output->data[output->size++] =
                CIMG_WHITE_RLE_END;

        } else if (current[0] == current[1] &&
                   current[1] == current[2]) {

            /*
             * Grayscale pixel:
             * value + grayscale marker.
             */

            output->data[output->size++] =
                cimg_alphabet[current[0]];

            output->data[output->size++] =
                CIMG_GRAYSCALE_MARKER;

            if (run_length > 1) {

                uint32_t count =
                    (uint32_t)(run_length - 1);

                uint32_t encoded_count[3];
                size_t count_size;

                cimg_encode_count(
                    count,
                    encoded_count,
                    &count_size
                );

                output->data[output->size++] =
                    CIMG_REPEAT_MARKER;

                for (size_t i = 0; i < count_size; i++) {
                    output->data[output->size++] =
                        encoded_count[i];
                }

                output->data[output->size++] =
                    CIMG_COUNTER_END_MARKER;
            }

        } else {

            /*
             * Normal RGB pixel.
             */

            output->data[output->size++] =
                cimg_alphabet[current[0]];

            output->data[output->size++] =
                cimg_alphabet[current[1]];

            output->data[output->size++] =
                cimg_alphabet[current[2]];

            if (run_length > 1) {

                uint32_t count =
                    (uint32_t)(run_length - 1);

                uint32_t encoded_count[3];
                size_t count_size;

                cimg_encode_count(
                    count,
                    encoded_count,
                    &count_size
                );

                output->data[output->size++] =
                    CIMG_REPEAT_MARKER;

                for (size_t i = 0; i < count_size; i++) {
                    output->data[output->size++] =
                        encoded_count[i];
                }

                output->data[output->size++] =
                    CIMG_COUNTER_END_MARKER;
            }
        }

        pixel += run_length;
    }
    free(delta);

    /*
    * Second compression layer:
    *
    * RLE output → pattern compression
    */

    cimg_data *data = output;

    if (!cimg_compress_patterns(&data)) {
        free(data->data);
        data->data = NULL;
        data->size = 0;
        return 0;
    }

    return 1;
}

CIMGImage *cimg_decompress(
    const cimg_data *input,
    uint32_t width,
    uint32_t height
)
{
    if (!input || width == 0 || height == 0) {
        return NULL;
    }

    size_t pixel_count =
        (size_t)width *
        (size_t)height;

    size_t pixel_bytes =
        pixel_count * 3;

    CIMGImage *image =
        malloc(sizeof(CIMGImage));

    if (!image) {
        return NULL;
    }

    image->width = width;
    image->height = height;

    image->pixels = malloc(pixel_bytes);

    if (!image->pixels) {
        free(image);
        return NULL;
    }

    /*
     * Check for solid image mode.
     */

    if (input->size > 0 &&
        input->data[0] == CIMG_REPEAT_MARKER) {

        if (input->size == 4) {

            /*
             * Solid RGB image.
             */

            uint8_t pixel[3];

            for (int channel = 0;
                 channel < 3;
                 channel++) {

                if (!cimg_decode_character(
                        &input->data[channel + 1],
                        &pixel[channel])) {

                    printf(
                        "ERROR: invalid solid pixel\n"
                    );

                    free(image->pixels);
                    free(image);

                    return NULL;
                }
            }

            for (size_t pixel_index = 0;
                 pixel_index < pixel_count;
                 pixel_index++) {

                image->pixels[pixel_index * 3] =
                    pixel[0];

                image->pixels[pixel_index * 3 + 1] =
                    pixel[1];

                image->pixels[pixel_index * 3 + 2] =
                    pixel[2];
            }

            return image;
        }

        if (input->size == 3 &&
            input->data[2] == CIMG_GRAYSCALE_MARKER) {

            /*
             * Solid grayscale image.
             */

            uint8_t value;

            if (!cimg_decode_character(
                    &input->data[1],
                    &value)) {

                printf(
                    "ERROR: invalid solid grayscale pixel\n"
                );

                free(image->pixels);
                free(image);

                return NULL;
            }

            for (size_t pixel_index = 0;
                 pixel_index < pixel_count;
                 pixel_index++) {

                image->pixels[pixel_index * 3] =
                    value;

                image->pixels[pixel_index * 3 + 1] =
                    value;

                image->pixels[pixel_index * 3 + 2] =
                    value;
            }

            return image;
        }

        printf(
            "ERROR: invalid solid image data\n"
        );

        free(image->pixels);
        free(image);

        return NULL;
    }

    cimg_data expanded = {0};

    if (!cimg_decompress_patterns(&*input, &expanded)) {
        free(image->pixels);
        free(image);
        return NULL;
    }

    /*
     * RLE decompression produces delta data first.
     */
    uint8_t *delta =
        malloc(pixel_bytes);

    if (!delta) {
        free(image->pixels);
        free(image);
        return NULL;
    }

    size_t input_position = 0;
    size_t output_pixel = 0;

    while (input_position < expanded.size) {

        /*
        * Special black/white RLE.
        */

        if (expanded.data[input_position] == CIMG_BLACK_RLE_START ||
            expanded.data[input_position] == CIMG_WHITE_RLE_START) {

            uint32_t start =
                expanded.data[input_position];

            uint32_t end =
                start == CIMG_BLACK_RLE_START
                    ? CIMG_BLACK_RLE_END
                    : CIMG_WHITE_RLE_END;

            input_position++;

            uint8_t count_bytes[3] = {0};
            size_t count_size = 0;

            while (input_position < expanded.size &&
                expanded.data[input_position] != end) {

                if (count_size >= 3) {

                    printf(
                        "ERROR: special RLE count is too long\n"
                    );

                    free(expanded.data);
                    free(delta);
                    free(image->pixels);
                    free(image);

                    return NULL;
                }

                if (!cimg_decode_character(
                        &expanded.data[input_position],
                        &count_bytes[count_size])) {

                    printf(
                        "ERROR: invalid special RLE count\n"
                    );

                    free(expanded.data);
                    free(delta);
                    free(image->pixels);
                    free(image);

                    return NULL;
                }

                count_size++;
                input_position++;
            }

            if (input_position >= expanded.size ||
                count_size == 0) {

                printf(
                    "ERROR: incomplete special RLE\n"
                );

                free(expanded.data);
                free(delta);
                free(image->pixels);
                free(image);

                return NULL;
            }

            input_position++;

            uint32_t repeat_count = 0;

            for (size_t i = 0; i < count_size; i++) {

                repeat_count =
                    (repeat_count << 8) |
                    count_bytes[i];
            }

            /*
            * The encoded count is run_length - 1.
            * The special marker itself represents the
            * first pixel, so produce repeat_count + 1.
            */

            size_t total_count =
                (size_t)repeat_count + 1;

            if (total_count >
                pixel_count - output_pixel) {

                printf(
                    "ERROR: special RLE exceeds image size\n"
                );

                free(expanded.data);
                free(delta);
                free(image->pixels);
                free(image);

                return NULL;
            }

            uint8_t value =
                start == CIMG_BLACK_RLE_START
                    ? 0
                    : 255;

            for (size_t i = 0; i < total_count; i++) {

                delta[output_pixel * 3] =
                    value;

                delta[output_pixel * 3 + 1] =
                    value;

                delta[output_pixel * 3 + 2] =
                    value;

                output_pixel++;
            }

            continue;
        }

    /*
     * Read one pixel.
     *
     * Normal RGB:
     *   RGB
     *
     * Grayscale:
     *   R + grayscale marker
     */

        if (input_position >= expanded.size) {
            printf("ERROR: incomplete pixel data\n");
            free(expanded.data);
            free(delta);
            free(image->pixels);
            free(image);
            return NULL;
        }

        uint8_t pixel[3];

        /*
        * Decode the first channel.
        */

        if (!cimg_decode_character(
                &expanded.data[input_position],
                &pixel[0])) {

            printf(
                "ERROR: invalid pixel character U+%04X at position %zu\n",
                expanded.data[input_position],
                input_position
            );

            free(expanded.data);
            free(delta);
            free(image->pixels);
            free(image);
            return NULL;
        }
        input_position++;

        /*
        * Check for grayscale marker.
        */

        if (input_position < expanded.size &&
            expanded.data[input_position] ==
                CIMG_GRAYSCALE_MARKER) {

            pixel[1] = pixel[0];
            pixel[2] = pixel[0];
            input_position++;

        } else {

            /*
            * Normal RGB pixel.
            */

            if (input_position + 2 > expanded.size) {
                printf("ERROR: incomplete RGB pixel data\n");
                free(expanded.data);
                free(delta);
                free(image->pixels);
                free(image);
                return NULL;
            }

            if (!cimg_decode_character(
                    &expanded.data[input_position],
                    &pixel[1]) ||
                !cimg_decode_character(
                    &expanded.data[input_position + 1],
                    &pixel[2])) {

                printf(
                    "ERROR: invalid RGB pixel character(s): "
                    "U+%04X U+%04X at position %zu\n",
                    expanded.data[input_position],
                    expanded.data[input_position + 1],
                    input_position
                );

                free(expanded.data);
                free(delta);
                free(image->pixels);
                free(image);
                return NULL;
            }

            input_position += 2;
        }

        /*
        * The pixel itself is always written once.
        */

        if (output_pixel >= pixel_count) {
            printf("ERROR: decompressed image is too large\n");
            free(expanded.data);
            free(delta);
            free(image->pixels);
            free(image);
            return NULL;
        }

        delta[output_pixel * 3] =
            pixel[0];

        delta[output_pixel * 3 + 1] =
            pixel[1];

        delta[output_pixel * 3 + 2] =
            pixel[2];

        output_pixel++;

        /*
        * If the next character is the repeat marker,
        * read 1 to 3 count symbols up to the counter end marker.
        */

        if (input_position < expanded.size &&
            expanded.data[input_position] ==
                CIMG_REPEAT_MARKER) {

            input_position++;

            uint8_t count_bytes[3] = {0};
            size_t count_size = 0;

            while (input_position < expanded.size &&
                expanded.data[input_position] !=
                    CIMG_COUNTER_END_MARKER) {

                if (count_size >= 3) {
                    printf("ERROR: repeat count is too long\n");
                    free(expanded.data);
                    free(delta);
                    free(image->pixels);
                    free(image);
                    return NULL;
                }

                if (!cimg_decode_character(
                        &expanded.data[input_position],
                        &count_bytes[count_size])) {

                    printf("ERROR: invalid repeat count\n");
                    free(expanded.data);
                    free(delta);
                    free(image->pixels);
                    free(image);
                    return NULL;
                }

                count_size++;
                input_position++;
            }

            if (input_position >= expanded.size ||
                count_size == 0) {

                printf("ERROR: incomplete repeat count\n");
                free(expanded.data);
                free(delta);
                free(image->pixels);
                free(image);
                return NULL;
            }

            input_position++;

            uint32_t repeat_count = 0;

            for (size_t i = 0; i < count_size; i++) {
                repeat_count =
                    (repeat_count << 8) |
                    count_bytes[i];
            }

            if ((size_t)repeat_count >
                pixel_count - output_pixel) {

                printf(
                    "ERROR: decompressed image is too large\n"
                );

                free(expanded.data);
                free(delta);
                free(image->pixels);
                free(image);
                return NULL;
            }

            for (uint32_t i = 0;
                i < repeat_count;
                i++) {

                delta[output_pixel * 3] =
                    pixel[0];

                delta[output_pixel * 3 + 1] =
                    pixel[1];

                delta[output_pixel * 3 + 2] =
                    pixel[2];

                output_pixel++;
            }
        }
    }

    if (output_pixel != pixel_count) {
        printf(
            "ERROR: decompressed image has "
            "incorrect pixel count\n"
        );

        free(delta);
        free(image->pixels);
        free(image);
        return NULL;
    }

    /*
     * Reverse the Paeth prediction.
     */

    for (size_t y = 0; y < (size_t)height; y++) {
        for (size_t x = 0; x < (size_t)width; x++) {

            size_t pixel =
                y * (size_t)width + x;

            for (int channel = 0;
                 channel < 3;
                 channel++) {

                uint8_t prediction;

                if (x == 0 && y == 0) {

                    prediction = 0;

                } else if (x == 0) {

                    prediction =
                        image->pixels[
                            ((y - 1) * (size_t)width) * 3 +
                            channel
                        ];

                } else if (y == 0) {

                    prediction =
                        image->pixels[
                            (y * (size_t)width + x - 1) * 3 +
                            channel
                        ];

                } else {

                    uint8_t left =
                        image->pixels[
                            (y * (size_t)width + x - 1) * 3 +
                            channel
                        ];

                    uint8_t up =
                        image->pixels[
                            ((y - 1) * (size_t)width + x) * 3 +
                            channel
                        ];

                    uint8_t upper_left =
                        image->pixels[
                            ((y - 1) * (size_t)width + x - 1) * 3 +
                            channel
                        ];

                    int p =
                        (int)left +
                        (int)up -
                        (int)upper_left;

                    int pa =
                        abs(p - (int)left);

                    int pb =
                        abs(p - (int)up);

                    int pc =
                        abs(p - (int)upper_left);

                    if (pa <= pb && pa <= pc) {
                        prediction = left;
                    } else if (pb <= pc) {
                        prediction = up;
                    } else {
                        prediction = upper_left;
                    }
                }

                image->pixels[pixel * 3 + channel] =
                    (uint8_t)(
                        prediction +
                        delta[pixel * 3 + channel]
                    );
            }
        }
    }

    free(delta);

    return image;
}
