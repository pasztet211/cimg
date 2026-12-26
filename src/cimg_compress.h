#ifndef CIMG_COMPRESS_H
#define CIMG_COMPRESS_H

#include <stdint.h>
#include "cimg.h"

int cimg_compress(
    const CIMGImage *input,
    cimg_data *output
);

CIMGImage *cimg_decompress(
    const cimg_data *input,
    uint32_t width,
    uint32_t height,
    uint8_t channels
);

#endif
