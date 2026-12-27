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

    /*
     * 1. ZSTD stage (compress clean token stream first)
     */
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

    /*
     * 2. XOR stage (on the ZSTD-compressed bytes)
     */
    uint8_t *xor_data = malloc(compressed_size);
    if (!xor_data) {
        free(compressed);
        return 0;
    }

    if (!cimgb_xor_compress(compressed, compressed_size, xor_data)) {
        free(xor_data);
        free(compressed);
        return 0;
    }

    free(compressed);

    output->data = xor_data;
    output->size = compressed_size;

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

    /*
     * 1. Undo XOR stage first so ZSTD sees a valid frame header
     */
    uint8_t *unxored = malloc(input_size);
    if (!unxored) {
        return 0;
    }

    memcpy(unxored, input, input_size);
    cimgb_xor_decompress_inplace(unxored, input_size);

    /*
     * 2. ZSTD decompress stage
     */
    unsigned long long original_size = ZSTD_getFrameContentSize(
        unxored,
        input_size
    );

    if (
        original_size == ZSTD_CONTENTSIZE_ERROR ||
        original_size == ZSTD_CONTENTSIZE_UNKNOWN ||
        original_size > SIZE_MAX
    ) {
        free(unxored);
        return 0;
    }

    uint8_t *buffer = malloc((size_t)original_size);
    if (!buffer) {
        free(unxored);
        return 0;
    }

    size_t decompressed_size = ZSTD_decompress(
        buffer,
        (size_t)original_size,
        unxored,
        input_size
    );

    free(unxored);

    if (ZSTD_isError(decompressed_size)) {
        free(buffer);
        return 0;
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