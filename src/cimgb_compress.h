#ifndef CIMGB_COMPRESS_H
#define CIMGB_COMPRESS_H

#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint8_t *data;
    size_t size;
} cimgb_data;

int cimgb_compress(
    const uint8_t *input,
    size_t input_size,
    cimgb_data *output
);

int cimgb_decompress(
    const uint8_t *input,
    size_t input_size,
    cimgb_data *output
);

void cimgb_data_free(
    cimgb_data *data
);

void cimgb_test(void);

#endif