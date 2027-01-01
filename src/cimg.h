#ifndef CIMG_H
#define CIMG_H

#include <stdint.h>
#include <stddef.h>

#define CIMG_MAGIC_0 0x40
#define CIMG_MAGIC_1 0x3E
#define CIMG_MAGIC_2 0x46

#define CIMG_CHANNEL_MASK 0x7F
#define CIMG_YCOCG_FLAG   0x80

/* CIMG compression markers */

#define CIMG_REPEAT_MARKER       0x0143  // Ń
#define CIMG_GRAYSCALE_MARKER    0x0144  // ń
#define CIMG_COUNTER_END_MARKER  0x0145  // Ņ
#define CIMG_PATTERN_START       0x0146  // ņ
#define CIMG_PATTERN_END         0x0147  // Ň
#define CIMG_BLACK_RLE_START     0x0148  // ň
#define CIMG_BLACK_RLE_END       0x0149  // ŉ
#define CIMG_WHITE_RLE_START     0x014A  // Ŋ
#define CIMG_WHITE_RLE_END       0x014B  // ŋ
#define CIMG_ALPHA_NAUGHT        0x014C  // Ō
#define CIMG_VERTICAL_RLE_START  0x014D  // ō
#define CIMG_VERTICAL_RLE_END    0x014E  // Ŏ

extern const uint32_t cimg_alphabet[268];

typedef struct {
    uint32_t width;
    uint32_t height;
    uint8_t channels; /* 3 = RGB, 4 = RGBA */
    uint8_t *pixels;
} CIMGImage;

int cimg_write(
    const char *filename,
    const CIMGImage *image
);

CIMGImage *cimg_read(
    const char *filename
);

void cimg_free(
    CIMGImage *image
);

typedef struct {
    uint32_t *data;
    size_t size;
} cimg_data;

int cimg_encode_byte(
    const uint8_t *value,
    uint32_t *character
);

int cimg_decode_character(
    const uint32_t *character,
    uint8_t *value
);

int cimg_encode(
    const uint8_t *input,
    size_t size,
    cimg_data *output
);

int cimg_decode(
    const cimg_data *input,
    uint8_t **output,
    size_t *size
);

void cimg_data_free(
    cimg_data *data
);

cimg_data cimg_read_data(const char *filename);

int cimg_write_data(
    const char *filename,
    const cimg_data *data
);

#endif