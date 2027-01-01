#include "cimgb_compress.h"

#include <zstd.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static int cimgb_xor_compress(
    const uint8_t *input,
    size_t size,
    uint8_t *output
)
{
    if (!input || !output) {
        return 0;
    }

    if (size == 0) {
        return 1;
    }

    output[0] = input[0];

    for (size_t i = 1; i < size; i++) {
        output[i] =
            input[i] ^ input[i - 1];
    }

    return 1;
}

static void cimgb_xor_decompress_inplace(
    uint8_t *data,
    size_t size
)
{
    if (!data || size <= 1) {
        return;
    }

    for (size_t i = 1; i < size; i++) {
        data[i] ^= data[i - 1];
    }
}

#define CIMGB_NULL_LITERAL_0 0x00
#define CIMGB_NULL_LITERAL_1 0x00
#define CIMGB_NULL_RUN_0     0x00
#define CIMGB_NULL_RUN_1     0x01

static int cimgb_null_rle_encode(
    const uint8_t *input,
    size_t input_size,
    cimgb_data *output
)
{
    if (!output) {
        return 0;
    }

    output->data = NULL;
    output->size = 0;

    if (!input && input_size != 0) {
        return 0;
    }

    if (input_size == 0) {
        return 1;
    }

    size_t capacity = input_size * 2;
    if (capacity < input_size) {
        return 0;
    }

    uint8_t *encoded = malloc(capacity);
    if (!encoded) {
        return 0;
    }

    size_t input_pos = 0;
    size_t output_pos = 0;

    while (input_pos < input_size) {
        if (input[input_pos] == 0) {
            size_t run = 1;
            while (
                run < input_size - input_pos &&
                input[input_pos + run] == 0 &&
                run < 0xFFFFFF
            ) {
                run++;
            }

            if (run >= 2) {
                if (output_pos + 5 > capacity) {
                    free(encoded);
                    return 0;
                }
                encoded[output_pos++] = CIMGB_NULL_RUN_0;
                encoded[output_pos++] = CIMGB_NULL_RUN_1;
                encoded[output_pos++] = (uint8_t)(run >> 16);
                encoded[output_pos++] = (uint8_t)(run >> 8);
                encoded[output_pos++] = (uint8_t)run;
                input_pos += run;
                continue;
            }

            if (output_pos + 2 > capacity) {
                free(encoded);
                return 0;
            }
            encoded[output_pos++] = CIMGB_NULL_LITERAL_0;
            encoded[output_pos++] = CIMGB_NULL_LITERAL_1;
            input_pos++;
            continue;
        }

        if (output_pos + 1 > capacity) {
            free(encoded);
            return 0;
        }
        encoded[output_pos++] = input[input_pos++];
    }

    output->data = encoded;
    output->size = output_pos;
    return 1;
}

static int cimgb_null_rle_decode(
    const uint8_t *input,
    size_t input_size,
    cimgb_data *output
)
{
    if (!output) {
        return 0;
    }

    output->data = NULL;
    output->size = 0;

    if (!input && input_size != 0) {
        return 0;
    }

    if (input_size == 0) {
        return 1;
    }

    uint8_t *decoded = malloc(input_size);
    if (!decoded) {
        return 0;
    }

    size_t input_pos = 0;
    size_t output_pos = 0;
    size_t capacity = input_size;

    while (input_pos < input_size) {
        if (input[input_pos] != 0) {
            if (output_pos >= capacity) {
                uint8_t *expanded = realloc(decoded, capacity * 2);
                if (!expanded) {
                    free(decoded);
                    return 0;
                }
                decoded = expanded;
                capacity *= 2;
            }
            decoded[output_pos++] = input[input_pos++];
            continue;
        }

        if (input_pos + 1 >= input_size) {
            free(decoded);
            return 0;
        }

        if (input[input_pos + 1] == CIMGB_NULL_LITERAL_1) {
            if (output_pos >= capacity) {
                uint8_t *expanded = realloc(decoded, capacity * 2);
                if (!expanded) {
                    free(decoded);
                    return 0;
                }
                decoded = expanded;
                capacity *= 2;
            }
            decoded[output_pos++] = 0;
            input_pos += 2;
            continue;
        }

        if (input[input_pos + 1] != CIMGB_NULL_RUN_1 ||
            input_pos + 5 > input_size) {
            free(decoded);
            return 0;
        }

        size_t run =
            ((size_t)input[input_pos + 2] << 16) |
            ((size_t)input[input_pos + 3] << 8) |
            (size_t)input[input_pos + 4];

        if (run < 2 || run > 0xFFFFFF) {
            free(decoded);
            return 0;
        }

        if (run > capacity - output_pos) {
            size_t required = output_pos + run;
            size_t new_capacity = capacity * 2;
            if (new_capacity < required) {
                new_capacity = required;
            }
            uint8_t *expanded = realloc(decoded, new_capacity);
            if (!expanded) {
                free(decoded);
                return 0;
            }
            decoded = expanded;
            capacity = new_capacity;
        }

        memset(decoded + output_pos, 0, run);
        output_pos += run;
        input_pos += 5;
    }

    output->data = decoded;
    output->size = output_pos;
    return 1;
}

static int cimgb_zstd_compress(
    const uint8_t *input,
    size_t input_size,
    cimgb_data *output
)
{
    output->data = NULL;
    output->size = 0;

    size_t bound = ZSTD_compressBound(input_size);
    uint8_t *compressed = malloc(bound);
    if (!compressed) {
        return 0;
    }

    size_t compressed_size = ZSTD_compress(
        compressed,
        bound,
        input,
        input_size,
        9
    );

    if (ZSTD_isError(compressed_size)) {
        free(compressed);
        return 0;
    }

    output->data = compressed;
    output->size = compressed_size;
    return 1;
}

#define CIMGB_TRANSFORM_NONE 0xF0
#define CIMGB_TRANSFORM_XOR 0xF1
#define CIMGB_TRANSFORM_XOR_NULL_RLE 0xF2

int cimgb_compress(
    const uint8_t *input,
    size_t input_size,
    cimgb_data *output
)
{
    if (!output) {
        return 0;
    }

    output->data = NULL;
    output->size = 0;

    if (!input && input_size != 0) {
        return 0;
    }

    if (input_size == 0) {
        return 1;
    }

    cimgb_data best = {0};
    uint8_t best_transform = CIMGB_TRANSFORM_NONE;

    if (!cimgb_zstd_compress(input, input_size, &best)) {
        return 0;
    }

    uint8_t *xor_data = malloc(input_size);
    if (!xor_data) {
        cimgb_data_free(&best);
        return 0;
    }
    if (!cimgb_xor_compress(input, input_size, xor_data)) {
        free(xor_data);
        cimgb_data_free(&best);
        return 0;
    }

    cimgb_data candidate = {0};
    if (!cimgb_zstd_compress(xor_data, input_size, &candidate)) {
        free(xor_data);
        cimgb_data_free(&best);
        return 0;
    }
    if (candidate.size < best.size) {
        cimgb_data_free(&best);
        best = candidate;
        candidate.data = NULL;
        candidate.size = 0;
        best_transform = CIMGB_TRANSFORM_XOR;
    }
    cimgb_data_free(&candidate);

    cimgb_data rle = {0};
    if (!cimgb_null_rle_encode(xor_data, input_size, &rle)) {
        free(xor_data);
        cimgb_data_free(&best);
        return 0;
    }
    free(xor_data);

    if (!cimgb_zstd_compress(rle.data, rle.size, &candidate)) {
        cimgb_data_free(&rle);
        cimgb_data_free(&best);
        return 0;
    }
    cimgb_data_free(&rle);

    if (candidate.size < best.size) {
        cimgb_data_free(&best);
        best = candidate;
        candidate.data = NULL;
        candidate.size = 0;
        best_transform = CIMGB_TRANSFORM_XOR_NULL_RLE;
    }
    cimgb_data_free(&candidate);

    uint8_t *framed = malloc(best.size + 1);
    if (!framed) {
        cimgb_data_free(&best);
        return 0;
    }
    size_t best_size = best.size;
    framed[0] = best_transform;
    memcpy(framed + 1, best.data, best_size);
    cimgb_data_free(&best);

    output->data = framed;
    output->size = best_size + 1;

    return 1;
}

int cimgb_decompress(
    const uint8_t *input,
    size_t input_size,
    cimgb_data *output
)
{
    if (!output) {
        return 0;
    }

    output->data = NULL;
    output->size = 0;

    if (!input && input_size != 0) {
        return 0;
    }

    if (input_size == 0) {
        return 1;
    }

    uint8_t transform = input[0];
    int tagged =
        transform == CIMGB_TRANSFORM_NONE ||
        transform == CIMGB_TRANSFORM_XOR ||
        transform == CIMGB_TRANSFORM_XOR_NULL_RLE;
    const uint8_t *zstd_input = tagged ? input + 1 : input;
    size_t zstd_input_size = tagged ? input_size - 1 : input_size;

    if (zstd_input_size == 0) {
        return 0;
    }

    unsigned long long original_size = ZSTD_getFrameContentSize(
        zstd_input,
        zstd_input_size
    );

    if (
        original_size == ZSTD_CONTENTSIZE_ERROR ||
        original_size == ZSTD_CONTENTSIZE_UNKNOWN ||
        original_size > SIZE_MAX
    ) {
        return 0;
    }

    uint8_t *buffer = malloc((size_t)original_size);
    if (!buffer) {
        return 0;
    }

    size_t decompressed_size = ZSTD_decompress(
        buffer,
        (size_t)original_size,
        zstd_input,
        zstd_input_size
    );

    if (ZSTD_isError(decompressed_size)) {
        free(buffer);
        return 0;
    }

    if (!tagged || transform == CIMGB_TRANSFORM_XOR_NULL_RLE) {
        cimgb_data unrle = {0};
        if (cimgb_null_rle_decode(buffer, decompressed_size, &unrle)) {
            free(buffer);
            buffer = unrle.data;
            decompressed_size = unrle.size;
        } else if (tagged) {
            free(buffer);
            return 0;
        }
    }

    if (!tagged || transform != CIMGB_TRANSFORM_NONE) {
        cimgb_xor_decompress_inplace(buffer, decompressed_size);
    }

    output->data = buffer;
    output->size = decompressed_size;

    return 1;
}

void cimgb_data_free(
    cimgb_data *data
)
{
    if (!data) {
        return;
    }

    free(data->data);

    data->data = NULL;
    data->size = 0;
}