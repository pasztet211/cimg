#ifndef CIMGB_H
#define CIMGB_H

#include "cimg.h"

#include <stdint.h>
#include <stdio.h>

#define CIMGB_MAGIC_0 0x40
#define CIMGB_MAGIC_1 0x1A
#define CIMGB_MAGIC_2 0x0F

#define CIMGB_ESCAPE 0xFF

#define CIMGB_REPEAT_MARKER       0x00
#define CIMGB_GRAYSCALE_MARKER    0x01
#define CIMGB_COUNTER_END_MARKER  0x02
#define CIMGB_PATTERN_START       0x03
#define CIMGB_PATTERN_END         0x04
#define CIMGB_BLACK_RLE_START     0x05
#define CIMGB_BLACK_RLE_END       0x06
#define CIMGB_WHITE_RLE_START     0x07
#define CIMGB_WHITE_RLE_END       0x08
#define CIMGB_ALPHA_NAUGHT        0x09
#define CIMGB_VERTICAL_RLE_START  0x0A
#define CIMGB_VERTICAL_RLE_END    0x0B

int cimgb_write_character(
    FILE *file,
    uint32_t character
);

int cimgb_read_character(
    FILE *file,
    uint32_t *character
);

int cimgb_encode(
    const cimg_data *data,
    const char *filename
);

int cimgb_decode(
    const char *filename,
    cimg_data *data
);

int cimgb_write(
    const char *filename,
    const CIMGImage *image
);

CIMGImage *cimgb_read(const char *filename);

#endif