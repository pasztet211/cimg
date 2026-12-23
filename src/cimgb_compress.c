#include "cimgb_compress.h"

#include <zstd.h>
#include <stdlib.h>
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

static int cimgb_xor_decompress(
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
            input[i] ^ output[i - 1];
    }

    return 1;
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
     * XOR stage
     */

    uint8_t *xor_data =
        malloc(input_size);

    if (!xor_data) {
        return 0;
    }

    if (!cimgb_xor_compress(
            input,
            input_size,
            xor_data
        )) {

        free(xor_data);
        return 0;
    }

    /*
     * ZSTD stage
     */

    size_t bound =
        ZSTD_compressBound(input_size);

    uint8_t *compressed =
        malloc(bound);

    if (!compressed) {
        free(xor_data);
        return 0;
    }

    size_t compressed_size =
        ZSTD_compress(
            compressed,
            bound,
            xor_data,
            input_size,
            9
        );

    free(xor_data);

    if (ZSTD_isError(compressed_size)) {
        free(compressed);
        return 0;
    }

    output->data = compressed;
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
     * Find original XOR-stream size.
     */

    unsigned long long original_size =
        ZSTD_getFrameContentSize(
            input,
            input_size
        );

    if (
        original_size == ZSTD_CONTENTSIZE_ERROR ||
        original_size == ZSTD_CONTENTSIZE_UNKNOWN ||
        original_size > SIZE_MAX
    ) {
        return 0;
    }

    /*
     * ZSTD stage
     */

    uint8_t *xor_data =
        malloc((size_t)original_size);

    if (!xor_data) {
        return 0;
    }

    size_t decompressed_size =
        ZSTD_decompress(
            xor_data,
            (size_t)original_size,
            input,
            input_size
        );

    if (ZSTD_isError(decompressed_size)) {
        free(xor_data);
        return 0;
    }

    /*
     * XOR reverse stage
     */

    uint8_t *decompressed =
        malloc(decompressed_size);

    if (!decompressed) {
        free(xor_data);
        return 0;
    }

    if (!cimgb_xor_decompress(
            xor_data,
            decompressed_size,
            decompressed
        )) {

        free(xor_data);
        free(decompressed);
        return 0;
    }

    free(xor_data);

    output->data = decompressed;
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