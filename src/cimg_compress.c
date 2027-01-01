#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "cimg_compress.h"

static int cimg_compress_patterns(cimg_data **data, uint8_t channels);

static int cimg_pixels_equal(
    const uint8_t *a,
    const uint8_t *b,
    uint8_t channels
)
{
    for (uint8_t c = 0; c < channels; c++) {
        if (a[c] != b[c]) {
            return 0;
        }
    }
    return 1;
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
        uint8_t byte = (uint8_t)((count >> shift) & 0xFFu);
        output[i] = cimg_alphabet[byte];
    }
}

static uint8_t cimg_paeth(uint8_t left, uint8_t up, uint8_t upper_left)
{
    int p = (int)left + (int)up - (int)upper_left;
    int pa = abs(p - (int)left);
    int pb = abs(p - (int)up);
    int pc = abs(p - (int)upper_left);

    if (pa <= pb && pa <= pc) {
        return left;
    }
    if (pb <= pc) {
        return up;
    }
    return upper_left;
}

static inline int cimg_floor_half(int value)
{
    return value >= 0 ? value / 2 : -(((-value) + 1) / 2);
}

static inline int cimg_signed_byte(uint8_t value)
{
    int signed_value = (int)value;
    return signed_value >= 128 ? signed_value - 256 : signed_value;
}

static inline void cimg_ycocg_to_rgb(
    uint8_t y,
    uint8_t co_byte,
    uint8_t cg_byte,
    uint8_t *r,
    uint8_t *g,
    uint8_t *b
)
{
    uint8_t green = (uint8_t)((int)y + (int)co_byte);
    uint8_t blue = (uint8_t)((int)green + (int)cg_byte);
    *r = y;
    *g = green;
    *b = blue;
}

static inline void cimg_rgb_to_ycocg(
    uint8_t r,
    uint8_t g,
    uint8_t b,
    uint8_t *y,
    uint8_t *co,
    uint8_t *cg
)
{
    *y = r;
    *co = (uint8_t)((int)g - (int)r);
    *cg = (uint8_t)((int)b - (int)g);
}

static uint8_t cimg_sample_channel(
    const uint8_t *pixels,
    size_t pixel_index,
    uint8_t channels,
    uint8_t channel
)
{
    if (channels == 4 && pixels[pixel_index * 4 + 3] == 0) {
        return 0;
    }
    return pixels[pixel_index * channels + channel];
}

static uint8_t *cimg_delta_encode(
    const CIMGImage *input,
    int use_ycocg
)
{
    size_t width = (size_t)input->width;
    size_t height = (size_t)input->height;
    uint8_t channels = input->channels;
    size_t pixel_count = width * height;

    uint8_t *delta = malloc(pixel_count * channels);
    if (!delta) {
        return NULL;
    }

    uint8_t *ycocg = malloc(pixel_count * channels);
    if (!ycocg) {
        free(delta);
        return NULL;
    }

    for (size_t pixel = 0; pixel < pixel_count; pixel++) {
        size_t off = pixel * channels;

        if (channels == 4 && input->pixels[off + 3] == 0) {
            for (uint8_t c = 0; c < 4; c++) {
                ycocg[off + c] = 0;
            }
            continue;
        }

        if (use_ycocg) {
            uint8_t y, co, cg;
            cimg_rgb_to_ycocg(
                input->pixels[off + 0],
                input->pixels[off + 1],
                input->pixels[off + 2],
                &y,
                &co,
                &cg
            );
            ycocg[off + 0] = y;
            ycocg[off + 1] = co;
            ycocg[off + 2] = cg;
            if (channels == 4) {
                ycocg[off + 3] = input->pixels[off + 3];
            }
        } else {
            memcpy(&ycocg[off], &input->pixels[off], channels);
        }
    }

    for (size_t y = 0; y < height; y++) {
        for (size_t x = 0; x < width; x++) {
            size_t pixel = y * width + x;

            if (channels == 4 && ycocg[pixel * 4 + 3] == 0) {
                for (uint8_t c = 0; c < 4; c++) {
                    delta[pixel * 4 + c] = 0;
                }
                continue;
            }

            for (uint8_t c = 0; c < channels; c++) {
                uint8_t current = ycocg[pixel * channels + c];
                uint8_t prediction;

                if (x == 0 && y == 0) {
                    prediction = 0;
                } else if (x == 0) {
                    prediction = cimg_sample_channel(
                        ycocg, (y - 1) * width, channels, c);
                } else if (y == 0) {
                    prediction = cimg_sample_channel(
                        ycocg, y * width + (x - 1), channels, c);
                } else {
                    uint8_t left = cimg_sample_channel(
                        ycocg, y * width + (x - 1), channels, c);
                    uint8_t up = cimg_sample_channel(
                        ycocg, (y - 1) * width + x, channels, c);
                    uint8_t upper_left = cimg_sample_channel(
                        ycocg, (y - 1) * width + (x - 1), channels, c);
                    prediction = cimg_paeth(left, up, upper_left);
                }

                delta[pixel * channels + c] = (uint8_t)(current - prediction);
            }
        }
    }

    free(ycocg);
    return delta;
}

static void cimg_delta_decode(
    const uint8_t *delta,
    const uint8_t *is_naught,
    const uint8_t *is_vert,
    uint8_t *pixels,
    uint32_t width,
    uint32_t height,
    uint8_t channels,
    int use_ycocg
)
{
    size_t w = (size_t)width;
    size_t h = (size_t)height;
    size_t stride = w * channels;

    /* Fast path for 3-channel RGB (screenshots, opaque images) */
    if (channels == 3) {
        /* Top-left pixel (0, 0) */
        pixels[0] = delta[0];
        pixels[1] = delta[1];
        pixels[2] = delta[2];

        /* Top row (y = 0, x = 1..w-1): left predictor only */
        for (size_t x = 1; x < w; x++) {
            size_t off = x * 3;
            pixels[off + 0] = (uint8_t)(pixels[off - 3] + delta[off + 0]);
            pixels[off + 1] = (uint8_t)(pixels[off - 2] + delta[off + 1]);
            pixels[off + 2] = (uint8_t)(pixels[off - 1] + delta[off + 2]);
        }

        /* Remaining rows (y = 1..h-1) */
        for (size_t y = 1; y < h; y++) {
            size_t row = y * stride;
            size_t prev_row = row - stride;
            size_t row_p = y * w;

            /* Left edge (x = 0): up predictor only */
            if (is_vert && is_vert[row_p]) {
                pixels[row + 0] = pixels[prev_row + 0];
                pixels[row + 1] = pixels[prev_row + 1];
                pixels[row + 2] = pixels[prev_row + 2];
            } else {
                pixels[row + 0] = (uint8_t)(pixels[prev_row + 0] + delta[row + 0]);
                pixels[row + 1] = (uint8_t)(pixels[prev_row + 1] + delta[row + 1]);
                pixels[row + 2] = (uint8_t)(pixels[prev_row + 2] + delta[row + 2]);
            }

            /* Interior (x = 1..w-1) */
            for (size_t x = 1; x < w; x++) {
                size_t off = row + x * 3;
                size_t up_off = prev_row + x * 3;

                if (is_vert && is_vert[row_p + x]) {
                    pixels[off + 0] = pixels[up_off + 0];
                    pixels[off + 1] = pixels[up_off + 1];
                    pixels[off + 2] = pixels[up_off + 2];
                    continue;
                }

                pixels[off + 0] = (uint8_t)(
                    cimg_paeth(pixels[off - 3], pixels[up_off + 0], pixels[up_off - 3]) +
                    delta[off + 0]
                );
                pixels[off + 1] = (uint8_t)(
                    cimg_paeth(pixels[off - 2], pixels[up_off + 1], pixels[up_off - 2]) +
                    delta[off + 1]
                );
                pixels[off + 2] = (uint8_t)(
                    cimg_paeth(pixels[off - 1], pixels[up_off + 2], pixels[up_off - 1]) +
                    delta[off + 2]
                );
            }
        }

        if (use_ycocg) {
            for (size_t pixel = 0; pixel < w * h; pixel++) {
                size_t off = pixel * 3;
                uint8_t r, g, b;
                cimg_ycocg_to_rgb(
                    pixels[off + 0],
                    pixels[off + 1],
                    pixels[off + 2],
                    &r,
                    &g,
                    &b
                );
                pixels[off + 0] = r;
                pixels[off + 1] = g;
                pixels[off + 2] = b;
            }
        }
        return;
    }

    /* 4-channel RGBA path with CIMG_ALPHA_NAUGHT & CIMG_VERTICAL_RLE support */
    for (size_t y = 0; y < h; y++) {
        for (size_t x = 0; x < w; x++) {
            size_t p = y * w + x;
            size_t off = p * 4;

            if (is_naught && is_naught[p]) {
                pixels[off + 0] = 0;
                pixels[off + 1] = 0;
                pixels[off + 2] = 0;
                pixels[off + 3] = 0;
                continue;
            }

            if (is_vert && is_vert[p]) {
                pixels[off + 0] = pixels[off - stride + 0];
                pixels[off + 1] = pixels[off - stride + 1];
                pixels[off + 2] = pixels[off - stride + 2];
                pixels[off + 3] = pixels[off - stride + 3];
                continue;
            }

            for (uint8_t c = 0; c < 4; c++) {
                uint8_t pred;
                if (x == 0 && y == 0) {
                    pred = 0;
                } else if (x == 0) {
                    pred = pixels[off - stride + c];
                } else if (y == 0) {
                    pred = pixels[off - 4 + c];
                } else {
                    pred = cimg_paeth(
                        pixels[off - 4 + c],
                        pixels[off - stride + c],
                        pixels[off - stride - 4 + c]
                    );
                }
                pixels[off + c] = (uint8_t)(pred + delta[off + c]);
            }
        }
    }

    if (use_ycocg) {
        for (size_t pixel = 0; pixel < w * h; pixel++) {
            size_t off = pixel * 4;
            if (is_naught && is_naught[pixel]) {
                continue;
            }
            uint8_t r, g, b;
            cimg_ycocg_to_rgb(
                pixels[off + 0],
                pixels[off + 1],
                pixels[off + 2],
                &r,
                &g,
                &b
            );
            pixels[off + 0] = r;
            pixels[off + 1] = g;
            pixels[off + 2] = b;
        }
    }
}

static int cimg_read_count(
    const cimg_data *expanded,
    size_t *input_position,
    uint32_t end_marker,
    uint32_t *out_count
)
{
    uint8_t count_bytes[3] = {0};
    size_t count_size = 0;

    while (*input_position < expanded->size &&
           expanded->data[*input_position] != end_marker) {
        if (count_size >= 3) {
            return 0;
        }
        if (!cimg_decode_character(
                &expanded->data[*input_position],
                &count_bytes[count_size])) {
            return 0;
        }
        count_size++;
        (*input_position)++;
    }

    if (*input_position >= expanded->size || count_size == 0) {
        return 0;
    }

    (*input_position)++; /* consume end_marker */

    uint32_t count = 0;
    for (size_t i = 0; i < count_size; i++) {
        count = (count << 8) | count_bytes[i];
    }

    *out_count = count;
    return 1;
}

static void cimg_emit_repeat(
    cimg_data *output,
    size_t run_length
)
{
    if (run_length <= 1) {
        return;
    }

    uint32_t count = (uint32_t)(run_length - 1);
    uint32_t encoded_count[3];
    size_t count_size;

    cimg_encode_count(count, encoded_count, &count_size);

    output->data[output->size++] = CIMG_REPEAT_MARKER;
    for (size_t i = 0; i < count_size; i++) {
        output->data[output->size++] = encoded_count[i];
    }
    output->data[output->size++] = CIMG_COUNTER_END_MARKER;
}

int cimg_compress_with_transform(
    const CIMGImage *input,
    int use_ycocg,
    cimg_data *output
)
{
    if (!input || !output || !input->pixels ||
        (input->channels != 3 && input->channels != 4)) {
        return 0;
    }

    uint8_t channels = input->channels;
    size_t pixel_count = (size_t)input->width * (size_t)input->height;

    if (pixel_count == 0) {
        return 0;
    }

    CIMGImage collapsed = *input;
    uint8_t *collapsed_pixels = NULL;

    if (channels == 4) {
        collapsed_pixels = malloc(pixel_count * 4);
        if (!collapsed_pixels) {
            return 0;
        }

        memcpy(collapsed_pixels, input->pixels, pixel_count * 4);
        for (size_t pixel = 0; pixel < pixel_count; pixel++) {
            size_t off = pixel * 4;
            if (collapsed_pixels[off + 3] == 0) {
                collapsed_pixels[off + 0] = 0;
                collapsed_pixels[off + 1] = 0;
                collapsed_pixels[off + 2] = 0;
            }
        }
        collapsed.pixels = collapsed_pixels;
    }

    const CIMGImage *source = channels == 4 ? &collapsed : input;

    /*
     * Alpha collapsing happens before solid detection, YCoCg-RA, and Paeth.
     */
    int solid = 1;
    const uint8_t *first_pixel = &source->pixels[0];
    int first_transparent = (channels == 4 && first_pixel[3] == 0);

    for (size_t pixel = 1; pixel < pixel_count; pixel++) {
        const uint8_t *p = &source->pixels[pixel * channels];
        int p_transparent = (channels == 4 && p[3] == 0);

        if (first_transparent || p_transparent) {
            if (first_transparent != p_transparent) {
                solid = 0;
                break;
            }
        } else if (!cimg_pixels_equal(first_pixel, p, channels)) {
            solid = 0;
            break;
        }
    }

    if (solid) {
        output->data = malloc(5 * sizeof(uint32_t));
        if (!output->data) {
            free(collapsed_pixels);
            return 0;
        }

        output->size = 0;
        output->data[output->size++] = CIMG_REPEAT_MARKER;

        if (first_transparent) {
            /* Solid fully transparent image: [Ń, Ō] */
            output->data[output->size++] = CIMG_ALPHA_NAUGHT;
        } else if (first_pixel[0] == first_pixel[1] &&
                   first_pixel[1] == first_pixel[2]) {
            /* Solid grayscale image */
            output->data[output->size++] = cimg_alphabet[first_pixel[0]];
            output->data[output->size++] = CIMG_GRAYSCALE_MARKER;
            if (channels == 4) {
                output->data[output->size++] = cimg_alphabet[first_pixel[3]];
            }
        } else {
            if (use_ycocg) {
                uint8_t y, co, cg;
                cimg_rgb_to_ycocg(
                    first_pixel[0],
                    first_pixel[1],
                    first_pixel[2],
                    &y,
                    &co,
                    &cg
                );
                output->data[output->size++] = cimg_alphabet[y];
                output->data[output->size++] = cimg_alphabet[co];
                output->data[output->size++] = cimg_alphabet[cg];
            } else {
                for (uint8_t c = 0; c < 3; c++) {
                    output->data[output->size++] =
                        cimg_alphabet[first_pixel[c]];
                }
            }
            if (channels == 4) {
                output->data[output->size++] = cimg_alphabet[first_pixel[3]];
            }
        }

        free(collapsed_pixels);
        return 1;
    }

    uint8_t *delta = cimg_delta_encode(source, use_ycocg);
    if (!delta) {
        free(collapsed_pixels);
        return 0;
    }

    size_t max_size = pixel_count * channels + (pixel_count / 2) * 5 + 5;
    output->data = malloc(max_size * sizeof(uint32_t));
    if (!output->data) {
        free(delta);
        free(collapsed_pixels);
        return 0;
    }

    output->size = 0;
    size_t vert_run = 0;

    output->size = 0;

    for (size_t pixel = 0; pixel < pixel_count; ) {
        int is_transparent =
            (channels == 4 && source->pixels[pixel * 4 + 3] == 0);

        if (is_transparent) {
            size_t run_length = 1;
            while (pixel + run_length < pixel_count &&
                   run_length <= 0xFFFFFF &&
                   source->pixels[(pixel + run_length) * 4 + 3] == 0) {
                run_length++;
            }

            output->data[output->size++] = CIMG_ALPHA_NAUGHT;
            cimg_emit_repeat(output, run_length);

            pixel += run_length;
            continue;
        }

        const uint8_t *current = &delta[pixel * channels];
        size_t run_length = 1;

        while (pixel + run_length < pixel_count &&
               run_length <= 0xFFFFFF) {
            if (channels == 4 &&
                source->pixels[(pixel + run_length) * 4 + 3] == 0) {
                break;
            }
            if (!cimg_pixels_equal(
                    current,
                    &delta[(pixel + run_length) * channels],
                    channels)) {
                break;
            }
            run_length++;
        }

        /* Measure vertical match against the row directly above */
        size_t vert_run = 0;
        if (pixel >= (size_t)source->width) {
            while (pixel + vert_run < pixel_count &&
                   vert_run <= 0xFFFFFF) {
                if (channels == 4 &&
                    source->pixels[(pixel + vert_run) * 4 + 3] == 0) {
                    break;
                }
                if (!cimg_pixels_equal(
                        &source->pixels[(pixel + vert_run) * channels],
                        &source->pixels[(pixel + vert_run - source->width) * channels],
                        channels)) {
                    break;
                }
                vert_run++;
            }
        }

        int alpha_zero_delta = (channels == 3 || current[3] == 0);

        if (run_length > 1 &&
            current[0] == 0 && current[1] == 0 && current[2] == 0 &&
            alpha_zero_delta) {

            uint32_t count = (uint32_t)(run_length - 1);
            uint32_t encoded_count[3];
            size_t count_size;

            cimg_encode_count(count, encoded_count, &count_size);

            output->data[output->size++] = CIMG_BLACK_RLE_START;
            for (size_t i = 0; i < count_size; i++) {
                output->data[output->size++] = encoded_count[i];
            }
            output->data[output->size++] = CIMG_BLACK_RLE_END;

        } else if (run_length > 1 &&
                   current[0] == 255 && current[1] == 255 && current[2] == 255 &&
                   alpha_zero_delta) {

            uint32_t count = (uint32_t)(run_length - 1);
            uint32_t encoded_count[3];
            size_t count_size;

            cimg_encode_count(count, encoded_count, &count_size);

            output->data[output->size++] = CIMG_WHITE_RLE_START;
            for (size_t i = 0; i < count_size; i++) {
                output->data[output->size++] = encoded_count[i];
            }
            output->data[output->size++] = CIMG_WHITE_RLE_END;

        } else if (vert_run >= 2 && vert_run > run_length) {

            uint32_t count = (uint32_t)(vert_run - 1);
            uint32_t encoded_count[3];
            size_t count_size;

            cimg_encode_count(count, encoded_count, &count_size);

            output->data[output->size++] = CIMG_VERTICAL_RLE_START;
            for (size_t i = 0; i < count_size; i++) {
                output->data[output->size++] = encoded_count[i];
            }
            output->data[output->size++] = CIMG_VERTICAL_RLE_END;

            pixel += vert_run;
            continue;

        } else if (current[0] == current[1] && current[1] == current[2]) {

            output->data[output->size++] = cimg_alphabet[current[0]];
            output->data[output->size++] = CIMG_GRAYSCALE_MARKER;
            if (channels == 4) {
                output->data[output->size++] = cimg_alphabet[current[3]];
            }
            cimg_emit_repeat(output, run_length);

        } else {

            for (uint8_t c = 0; c < channels; c++) {
                output->data[output->size++] = cimg_alphabet[current[c]];
            }
            cimg_emit_repeat(output, run_length);
        }

        pixel += run_length;
    }

    free(delta);

    cimg_data *data = output;
    if (!cimg_compress_patterns(&data, channels)) {
        free(data->data);
        data->data = NULL;
        data->size = 0;
        free(collapsed_pixels);
        return 0;
    }

    free(collapsed_pixels);
    return 1;
}

int cimg_compress(
    const CIMGImage *input,
    cimg_data *output
)
{
    return cimg_compress_with_transform(input, 1, output);
}

static int cimg_compress_patterns(
    cimg_data **data,
    uint8_t channels
)
{
    if (!*data || !(*data)->data || (*data)->size < 5) {
        return 1;
    }

    size_t max_size = (*data)->size * 2;
    uint32_t *compressed = malloc(max_size * sizeof(uint32_t));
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
            uint32_t tok = (*data)->data[element_end];

            if (tok == CIMG_REPEAT_MARKER ||
                tok == CIMG_BLACK_RLE_START ||
                tok == CIMG_WHITE_RLE_START ||
                tok == CIMG_VERTICAL_RLE_START) {

                uint32_t end_marker =
                    (tok == CIMG_REPEAT_MARKER) ? CIMG_COUNTER_END_MARKER :
                    (tok == CIMG_BLACK_RLE_START) ? CIMG_BLACK_RLE_END :
                    (tok == CIMG_WHITE_RLE_START) ? CIMG_WHITE_RLE_END :
                    CIMG_VERTICAL_RLE_END;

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
                    (*data)->data[element_end] != CIMG_GRAYSCALE_MARKER) {
                    break;
                }
                /* Grayscale is [val, ń] for RGB, or [val, ń, delta_a] for RGBA */
                element_end += (channels == 4) ? 2 : 1;
                if (element_end > (*data)->size) {
                    break;
                }
            }

            pattern_end = element_end;
            elements++;
        }

        if (elements >= 3) {
            size_t position = pattern_start;
            compressed[output++] = CIMG_PATTERN_START;

            while (position < pattern_end) {
                uint32_t tok = (*data)->data[position];

                if (tok == CIMG_REPEAT_MARKER ||
                    tok == CIMG_BLACK_RLE_START ||
                    tok == CIMG_WHITE_RLE_START ||
                    tok == CIMG_VERTICAL_RLE_START) {

                    uint32_t end_marker =
                        (tok == CIMG_REPEAT_MARKER) ? CIMG_COUNTER_END_MARKER :
                        (tok == CIMG_BLACK_RLE_START) ? CIMG_BLACK_RLE_END :
                        (tok == CIMG_WHITE_RLE_START) ? CIMG_WHITE_RLE_END :
                        CIMG_VERTICAL_RLE_END;

                    do {
                        compressed[output++] = (*data)->data[position];
                    } while ((*data)->data[position++] != end_marker);
                } else {
                    compressed[output++] = (*data)->data[position++];
                    position++; /* skip CIMG_GRAYSCALE_MARKER */
                    if (channels == 4) {
                        compressed[output++] = (*data)->data[position++];
                    }
                }
            }

            compressed[output++] = CIMG_PATTERN_END;
            input = pattern_end;
        } else {
            size_t element_end = input + 1;
            uint32_t tok = (*data)->data[input];

            if (tok == CIMG_REPEAT_MARKER ||
                tok == CIMG_BLACK_RLE_START ||
                tok == CIMG_WHITE_RLE_START ||
                tok == CIMG_VERTICAL_RLE_START) {

                uint32_t end_marker =
                    (tok == CIMG_REPEAT_MARKER) ? CIMG_COUNTER_END_MARKER :
                    (tok == CIMG_BLACK_RLE_START) ? CIMG_BLACK_RLE_END :
                    (tok == CIMG_WHITE_RLE_START) ? CIMG_WHITE_RLE_END :
                    CIMG_VERTICAL_RLE_END;

                while (element_end < (*data)->size &&
                       (*data)->data[element_end] != end_marker) {
                    element_end++;
                }
                if (element_end < (*data)->size) {
                    element_end++;
                }
            } else if (tok == CIMG_ALPHA_NAUGHT) {
                /* Single symbol: element_end is already input + 1 */
            } else if (element_end < (*data)->size &&
                       (*data)->data[element_end] == CIMG_GRAYSCALE_MARKER) {
                element_end += (channels == 4) ? 2 : 1;
            } else {
                element_end += (channels - 1);
            }

            while (input < element_end && input < (*data)->size) {
                compressed[output++] = (*data)->data[input++];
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
    cimg_data *output,
    uint8_t channels
)
{
    if (!input || !output || !input->data) {
        return 0;
    }

    size_t max_size = input->size * 2 + 1;
    output->data = malloc(max_size * sizeof(uint32_t));
    if (!output->data) {
        return 0;
    }

    output->size = 0;
    size_t position = 0;

    while (position < input->size) {
        uint32_t character = input->data[position++];

        if (character != CIMG_PATTERN_START) {
            output->data[output->size++] = character;
            continue;
        }

        while (position < input->size) {
            character = input->data[position++];

            if (character == CIMG_PATTERN_END) {
                break;
            }

            if (character == CIMG_REPEAT_MARKER ||
                character == CIMG_BLACK_RLE_START ||
                character == CIMG_WHITE_RLE_START ||
                character == CIMG_VERTICAL_RLE_START) {

                uint32_t end_marker =
                    (character == CIMG_REPEAT_MARKER) ? CIMG_COUNTER_END_MARKER :
                    (character == CIMG_BLACK_RLE_START) ? CIMG_BLACK_RLE_END :
                    (character == CIMG_WHITE_RLE_START) ? CIMG_WHITE_RLE_END :
                    CIMG_VERTICAL_RLE_END;

                output->data[output->size++] = character;

                while (position < input->size) {
                    character = input->data[position++];
                    output->data[output->size++] = character;
                    if (character == end_marker) {
                        break;
                    }
                }
                continue;
            }

            output->data[output->size++] = character;
            output->data[output->size++] = CIMG_GRAYSCALE_MARKER;
            if (channels == 4 && position < input->size) {
                output->data[output->size++] = input->data[position++];
            }
        }
    }

    return 1;
}

CIMGImage *cimg_decompress_with_transform(
    const cimg_data *input,
    uint32_t width,
    uint32_t height,
    uint8_t channels,
    int use_ycocg
)
{
    if (!input || width == 0 || height == 0 ||
        (channels != 3 && channels != 4)) {
        return NULL;
    }

    size_t pixel_count = (size_t)width * (size_t)height;
    size_t pixel_bytes = pixel_count * channels;

    CIMGImage *image = malloc(sizeof(CIMGImage));
    if (!image) {
        return NULL;
    }

    image->width = width;
    image->height = height;
    image->channels = channels;
    image->pixels = malloc(pixel_bytes);

    if (!image->pixels) {
        free(image);
        return NULL;
    }

    if (input->size > 0 && input->data[0] == CIMG_REPEAT_MARKER) {
        if (channels == 4 &&
            input->size == 2 &&
            input->data[1] == CIMG_ALPHA_NAUGHT) {
            for (size_t i = 0; i < pixel_bytes; i++) {
                image->pixels[i] = 0;
            }
            return image;
        }

        size_t expected_gray_size = (channels == 4) ? 4 : 3;
        if (input->size == expected_gray_size &&
            input->data[2] == CIMG_GRAYSCALE_MARKER) {
            uint8_t val = 0;
            uint8_t alpha = 255;

            if (!cimg_decode_character(&input->data[1], &val) ||
                (channels == 4 &&
                 !cimg_decode_character(&input->data[3], &alpha))) {
                printf("ERROR: invalid solid grayscale pixel\n");
                free(image->pixels);
                free(image);
                return NULL;
            }

            for (size_t p = 0; p < pixel_count; p++) {
                image->pixels[p * channels + 0] = val;
                image->pixels[p * channels + 1] = val;
                image->pixels[p * channels + 2] = val;
                if (channels == 4) {
                    image->pixels[p * 4 + 3] = alpha;
                }
            }
            return image;
        }

        if (input->size == (size_t)(1 + channels)) {
            uint8_t pixel[4] = {0};

            for (uint8_t c = 0; c < channels; c++) {
                if (!cimg_decode_character(&input->data[c + 1], &pixel[c])) {
                    printf("ERROR: invalid solid pixel\n");
                    free(image->pixels);
                    free(image);
                    return NULL;
                }
            }

            uint8_t r = pixel[0], g = pixel[1], b = pixel[2];
            if (use_ycocg) {
                cimg_ycocg_to_rgb(pixel[0], pixel[1], pixel[2], &r, &g, &b);
            }

            for (size_t p = 0; p < pixel_count; p++) {
                image->pixels[p * channels + 0] = r;
                image->pixels[p * channels + 1] = g;
                image->pixels[p * channels + 2] = b;
                if (channels == 4) {
                    image->pixels[p * 4 + 3] = pixel[3];
                }
            }
            return image;
        }

        printf("ERROR: invalid solid image data\n");
        free(image->pixels);
        free(image);
        return NULL;
    }

    cimg_data expanded = {0};
    if (!cimg_decompress_patterns(input, &expanded, channels)) {
        free(image->pixels);
        free(image);
        return NULL;
    }

    uint8_t *delta = malloc(pixel_bytes);
    uint8_t *is_naught = (channels == 4) ? calloc(pixel_count, 1) : NULL;
    uint8_t *is_vert = calloc(pixel_count, 1);

    if (!delta || !is_vert || (channels == 4 && !is_naught)) {
        free(is_vert);
        free(is_naught);
        free(delta);
        free(expanded.data);
        free(image->pixels);
        free(image);
        return NULL;
    }

    size_t input_position = 0;
    size_t output_pixel = 0;

    while (input_position < expanded.size) {
        uint32_t tok = expanded.data[input_position];

        if (tok == CIMG_BLACK_RLE_START || tok == CIMG_WHITE_RLE_START) {
            uint32_t end_marker = (tok == CIMG_BLACK_RLE_START)
                ? CIMG_BLACK_RLE_END
                : CIMG_WHITE_RLE_END;

            input_position++;
            uint32_t repeat_count = 0;

            if (!cimg_read_count(&expanded, &input_position, end_marker, &repeat_count)) {
                printf("ERROR: invalid special RLE count\n");
                goto fail;
            }

            size_t total_count = (size_t)repeat_count + 1;
            if (total_count > pixel_count - output_pixel) {
                printf("ERROR: special RLE exceeds image size\n");
                goto fail;
            }

            uint8_t value = (tok == CIMG_BLACK_RLE_START) ? 0 : 255;

            for (size_t i = 0; i < total_count; i++) {
                delta[output_pixel * channels + 0] = value;
                delta[output_pixel * channels + 1] = value;
                delta[output_pixel * channels + 2] = value;
                if (channels == 4) {
                    delta[output_pixel * 4 + 3] = 0;
                }
                output_pixel++;
            }
            continue;
        }

        if (tok == CIMG_VERTICAL_RLE_START) {
            input_position++;
            uint32_t repeat_count = 0;

            if (!cimg_read_count(&expanded, &input_position, CIMG_VERTICAL_RLE_END, &repeat_count)) {
                printf("ERROR: invalid vertical RLE count\n");
                goto fail;
            }

            size_t total_count = (size_t)repeat_count + 1;
            if (output_pixel < (size_t)width || total_count > pixel_count - output_pixel) {
                printf("ERROR: vertical RLE out of bounds\n");
                goto fail;
            }

            for (size_t i = 0; i < total_count; i++) {
                is_vert[output_pixel] = 1;
                output_pixel++;
            }
            continue;
        }

        uint8_t pixel[4] = {0};
        uint8_t pixel_is_naught = 0;

        if (channels == 4 && tok == CIMG_ALPHA_NAUGHT) {
            pixel_is_naught = 1;
            input_position++;
        } else {
            if (!cimg_decode_character(&tok, &pixel[0])) {
                printf("ERROR: invalid pixel character U+%04X at position %zu\n",
                       tok, input_position);
                goto fail;
            }
            input_position++;

            if (input_position < expanded.size &&
                expanded.data[input_position] == CIMG_GRAYSCALE_MARKER) {

                pixel[1] = pixel[0];
                pixel[2] = pixel[0];
                input_position++;

                if (channels == 4) {
                    if (input_position >= expanded.size ||
                        !cimg_decode_character(&expanded.data[input_position], &pixel[3])) {
                        printf("ERROR: invalid grayscale alpha at position %zu\n",
                               input_position);
                        goto fail;
                    }
                    input_position++;
                }
            } else {
                size_t remaining_channels = (size_t)(channels - 1);
                if (input_position + remaining_channels > expanded.size) {
                    printf("ERROR: incomplete pixel data\n");
                    goto fail;
                }

                for (uint8_t c = 1; c < channels; c++) {
                    if (!cimg_decode_character(
                            &expanded.data[input_position + (c - 1)],
                            &pixel[c])) {
                        printf("ERROR: invalid pixel channel at position %zu\n",
                               input_position + (c - 1));
                        goto fail;
                    }
                }
                input_position += remaining_channels;
            }
        }

        if (output_pixel >= pixel_count) {
            printf("ERROR: decompressed image is too large\n");
            goto fail;
        }

        for (uint8_t c = 0; c < channels; c++) {
            delta[output_pixel * channels + c] = pixel[c];
        }
        if (is_naught) {
            is_naught[output_pixel] = pixel_is_naught;
        }
        output_pixel++;

        if (input_position < expanded.size &&
            expanded.data[input_position] == CIMG_REPEAT_MARKER) {

            input_position++;
            uint32_t repeat_count = 0;

            if (!cimg_read_count(
                    &expanded,
                    &input_position,
                    CIMG_COUNTER_END_MARKER,
                    &repeat_count)) {
                printf("ERROR: invalid repeat count\n");
                goto fail;
            }

            if ((size_t)repeat_count > pixel_count - output_pixel) {
                printf("ERROR: repeat count exceeds image size\n");
                goto fail;
            }

            for (uint32_t i = 0; i < repeat_count; i++) {
                for (uint8_t c = 0; c < channels; c++) {
                    delta[output_pixel * channels + c] = pixel[c];
                }
                if (is_naught) {
                    is_naught[output_pixel] = pixel_is_naught;
                }
                output_pixel++;
            }
        }
    }

    if (output_pixel != pixel_count) {
        printf("ERROR: decompressed image has incorrect pixel count\n");
        goto fail;
    }

    cimg_delta_decode(
        delta,
        is_naught,
        is_vert,
        image->pixels,
        width,
        height,
        channels,
        use_ycocg
    );

    free(is_vert);
    free(is_naught);
    free(expanded.data);
    free(delta);
    return image;

fail:
    free(is_vert);
    free(is_naught);
    free(expanded.data);
    free(delta);
    free(image->pixels);
    free(image);
    return NULL;
}

CIMGImage *cimg_decompress(
    const cimg_data *input,
    uint32_t width,
    uint32_t height,
    uint8_t channels
)
{
    return cimg_decompress_with_transform(
        input,
        width,
        height,
        channels,
        1
    );
}
