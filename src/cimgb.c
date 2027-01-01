#include "cimgb.h"
#include "cimgb_compress.h"
#include "cimg_compress.h"

#include <stdlib.h>
#include <string.h>

int cimgb_write_character(
    FILE *file,
    uint32_t character
);

int cimgb_read_character(
    FILE *file,
    uint32_t *character
);

static int cimgb_encode_symbols(
    const uint32_t *symbols,
    size_t symbol_count,
    cimgb_data *output
)
{
    if (!output) {
        return 0;
    }

    output->data = NULL;
    output->size = 0;

    if (!symbols && symbol_count != 0) {
        return 0;
    }

    if (symbol_count == 0) {
        return 1;
    }

    /* Worst case: every symbol is escaped (2 bytes per symbol) */
    uint8_t *bytes = malloc(symbol_count * 2);
    if (!bytes) {
        return 0;
    }

    size_t pos = 0;

    for (size_t i = 0; i < symbol_count; i++) {
        uint32_t ch = symbols[i];

        switch (ch) {
            case CIMG_REPEAT_MARKER:
                bytes[pos++] = CIMGB_ESCAPE;
                bytes[pos++] = CIMGB_REPEAT_MARKER;
                continue;

            case CIMG_GRAYSCALE_MARKER:
                bytes[pos++] = CIMGB_ESCAPE;
                bytes[pos++] = CIMGB_GRAYSCALE_MARKER;
                continue;

            case CIMG_COUNTER_END_MARKER:
                bytes[pos++] = CIMGB_ESCAPE;
                bytes[pos++] = CIMGB_COUNTER_END_MARKER;
                continue;

            case CIMG_PATTERN_START:
                bytes[pos++] = CIMGB_ESCAPE;
                bytes[pos++] = CIMGB_PATTERN_START;
                continue;

            case CIMG_PATTERN_END:
                bytes[pos++] = CIMGB_ESCAPE;
                bytes[pos++] = CIMGB_PATTERN_END;
                continue;

            case CIMG_BLACK_RLE_START:
                bytes[pos++] = CIMGB_ESCAPE;
                bytes[pos++] = CIMGB_BLACK_RLE_START;
                continue;

            case CIMG_BLACK_RLE_END:
                bytes[pos++] = CIMGB_ESCAPE;
                bytes[pos++] = CIMGB_BLACK_RLE_END;
                continue;

            case CIMG_WHITE_RLE_START:
                bytes[pos++] = CIMGB_ESCAPE;
                bytes[pos++] = CIMGB_WHITE_RLE_START;
                continue;

            case CIMG_WHITE_RLE_END:
                bytes[pos++] = CIMGB_ESCAPE;
                bytes[pos++] = CIMGB_WHITE_RLE_END;
                continue;
            
            case CIMG_ALPHA_NAUGHT:
                bytes[pos++] = CIMGB_ESCAPE;
                bytes[pos++] = CIMGB_ALPHA_NAUGHT;
                continue;

            case CIMG_VERTICAL_RLE_START:
                bytes[pos++] = CIMGB_ESCAPE;
                bytes[pos++] = CIMGB_VERTICAL_RLE_START;
                continue;

            case CIMG_VERTICAL_RLE_END:
                bytes[pos++] = CIMGB_ESCAPE;
                bytes[pos++] = CIMGB_VERTICAL_RLE_END;
                continue;
        }

        uint8_t value;
        if (!cimg_decode_character(&ch, &value)) {
            free(bytes);
            return 0;
        }

        if (value == CIMGB_ESCAPE) {
            bytes[pos++] = CIMGB_ESCAPE;
            bytes[pos++] = CIMGB_ESCAPE;
        } else {
            bytes[pos++] = value;
        }
    }

    output->data = bytes;
    output->size = pos;

    return 1;
}

static int cimgb_decode_symbols(
    const uint8_t *bytes,
    size_t byte_count,
    cimg_data *output
)
{
    if (!output) {
        return 0;
    }

    output->data = NULL;
    output->size = 0;

    if (!bytes && byte_count != 0) {
        return 0;
    }

    if (byte_count == 0) {
        return 1;
    }

    uint32_t *symbols = malloc(byte_count * sizeof(uint32_t));
    if (!symbols) {
        return 0;
    }

    size_t symbol_count = 0;
    size_t pos = 0;

    while (pos < byte_count) {
        uint8_t value = bytes[pos++];

        if (value != CIMGB_ESCAPE) {
            symbols[symbol_count++] = cimg_alphabet[value];
            continue;
        }

        if (pos >= byte_count) {
            free(symbols);
            return 0;
        }

        uint8_t esc = bytes[pos++];

        if (esc == CIMGB_ESCAPE) {
            symbols[symbol_count++] = cimg_alphabet[255];
            continue;
        }

        switch (esc) {
            case CIMGB_REPEAT_MARKER:
                symbols[symbol_count++] = CIMG_REPEAT_MARKER;
                break;
            case CIMGB_GRAYSCALE_MARKER:
                symbols[symbol_count++] = CIMG_GRAYSCALE_MARKER;
                break;
            case CIMGB_COUNTER_END_MARKER:
                symbols[symbol_count++] = CIMG_COUNTER_END_MARKER;
                break;
            case CIMGB_PATTERN_START:
                symbols[symbol_count++] = CIMG_PATTERN_START;
                break;
            case CIMGB_PATTERN_END:
                symbols[symbol_count++] = CIMG_PATTERN_END;
                break;
            case CIMGB_BLACK_RLE_START:
                symbols[symbol_count++] = CIMG_BLACK_RLE_START;
                break;
            case CIMGB_BLACK_RLE_END:
                symbols[symbol_count++] = CIMG_BLACK_RLE_END;
                break;
            case CIMGB_WHITE_RLE_START:
                symbols[symbol_count++] = CIMG_WHITE_RLE_START;
                break;
            case CIMGB_WHITE_RLE_END:
                symbols[symbol_count++] = CIMG_WHITE_RLE_END;
                break;
            case CIMGB_ALPHA_NAUGHT:
                symbols[symbol_count++] = CIMG_ALPHA_NAUGHT;
                break;
            case CIMGB_VERTICAL_RLE_START:
                symbols[symbol_count++] = CIMG_VERTICAL_RLE_START;
                break;
            case CIMGB_VERTICAL_RLE_END:
                symbols[symbol_count++] = CIMG_VERTICAL_RLE_END;
                break;

            default:
                free(symbols);
                return 0;
        }
    }

    output->data = symbols;
    output->size = symbol_count;

    return 1;
}

static int cimgb_write_control(
    FILE *file,
    uint8_t marker
)
{
    uint8_t bytes[2] = {
        CIMGB_ESCAPE,
        marker
    };

    return fwrite(
        bytes,
        1,
        2,
        file
    ) == 2;
}

int cimgb_write_character(
    FILE *file,
    uint32_t character
)
{
    uint8_t value;

    if (!file) {
        return 0;
    }

    switch (character) {
        case CIMG_REPEAT_MARKER:
            return cimgb_write_control(
                file,
                CIMGB_REPEAT_MARKER
            );

        case CIMG_GRAYSCALE_MARKER:
            return cimgb_write_control(
                file,
                CIMGB_GRAYSCALE_MARKER
            );

        case CIMG_COUNTER_END_MARKER:
            return cimgb_write_control(
                file,
                CIMGB_COUNTER_END_MARKER
            );

        case CIMG_PATTERN_START:
            return cimgb_write_control(
                file,
                CIMGB_PATTERN_START
            );

        case CIMG_PATTERN_END:
            return cimgb_write_control(
                file,
                CIMGB_PATTERN_END
            );

        case CIMG_BLACK_RLE_START:
            return cimgb_write_control(
                file,
                CIMGB_BLACK_RLE_START
            );

        case CIMG_BLACK_RLE_END:
            return cimgb_write_control(
                file,
                CIMGB_BLACK_RLE_END
            );

        case CIMG_WHITE_RLE_START:
            return cimgb_write_control(
                file,
                CIMGB_WHITE_RLE_START
            );

        case CIMG_WHITE_RLE_END:
            return cimgb_write_control(
                file,
                CIMGB_WHITE_RLE_END
            );

        case CIMG_ALPHA_NAUGHT:
            return cimgb_write_control(
                file,
                CIMGB_ALPHA_NAUGHT
            );

        case CIMG_VERTICAL_RLE_START:
            return cimgb_write_control(
                file,
                CIMGB_VERTICAL_RLE_START
            );

        case CIMG_VERTICAL_RLE_END:
            return cimgb_write_control(
                file,
                CIMGB_VERTICAL_RLE_END
            );

    }

    if (!cimg_decode_character(
            &character,
            &value
        )) {

        return 0;
    }

    /*
     * 0xFF is escaped as FF FF.
     */

    if (value == CIMGB_ESCAPE) {
        uint8_t bytes[2] = {
            CIMGB_ESCAPE,
            CIMGB_ESCAPE
        };

        return fwrite(
            bytes,
            1,
            2,
            file
        ) == 2;
    }

    /*
     * Every other normal CIMG alphabet
     * character is exactly one byte.
     */

    return fwrite(
        &value,
        1,
        1,
        file
    ) == 1;
}

int cimgb_read_character(
    FILE *file,
    uint32_t *character
)
{
    uint8_t value;

    if (!file || !character) {
        return 0;
    }

    if (fread(
            &value,
            1,
            1,
            file
        ) != 1) {

        return 0;
    }

    /*
     * Normal alphabet value.
     */

    if (value != CIMGB_ESCAPE) {
        *character = cimg_alphabet[value];
        return 1;
    }

    /*
     * Escape sequence.
     */

    if (fread(
            &value,
            1,
            1,
            file
        ) != 1) {

        return 0;
    }

    /*
     * FF FF = alphabet[255]
     */

    if (value == CIMGB_ESCAPE) {
        *character = cimg_alphabet[255];
        return 1;
    }

    switch (value) {
        case CIMGB_REPEAT_MARKER:
            *character = CIMG_REPEAT_MARKER;
            return 1;

        case CIMGB_GRAYSCALE_MARKER:
            *character = CIMG_GRAYSCALE_MARKER;
            return 1;

        case CIMGB_COUNTER_END_MARKER:
            *character = CIMG_COUNTER_END_MARKER;
            return 1;

        case CIMGB_PATTERN_START:
            *character = CIMG_PATTERN_START;
            return 1;

        case CIMGB_PATTERN_END:
            *character = CIMG_PATTERN_END;
            return 1;

        case CIMGB_BLACK_RLE_START:
            *character = CIMG_BLACK_RLE_START;
            return 1;

        case CIMGB_BLACK_RLE_END:
            *character = CIMG_BLACK_RLE_END;
            return 1;

        case CIMGB_WHITE_RLE_START:
            *character = CIMG_WHITE_RLE_START;
            return 1;

        case CIMGB_WHITE_RLE_END:
            *character = CIMG_WHITE_RLE_END;
            return 1;

        case CIMGB_ALPHA_NAUGHT:
            *character = CIMG_ALPHA_NAUGHT;
            return 1;
        
        case CIMGB_VERTICAL_RLE_START:
            *character = CIMGB_VERTICAL_RLE_START;
            return 1;

        case CIMGB_VERTICAL_RLE_END:
            *character = CIMGB_VERTICAL_RLE_END;
            return 1;

        default:
            return 0;
    }
}

static int cimgb_compress_image_candidate(
    const CIMGImage *image,
    int use_ycocg,
    cimgb_data *binary
)
{
    cimg_data compressed = {0};
    cimgb_data encoded = {0};

    if (!cimg_compress_with_transform(image, use_ycocg, &compressed)) {
        return 0;
    }
    if (!cimgb_encode_symbols(compressed.data, compressed.size, &encoded)) {
        cimg_data_free(&compressed);
        return 0;
    }
    cimg_data_free(&compressed);

    int success = cimgb_compress(encoded.data, encoded.size, binary);
    cimgb_data_free(&encoded);
    return success;
}

int cimgb_write(
    const char *filename,
    const CIMGImage *image
)
{
    if (!filename || !image || !image->pixels ||
        (image->channels != 3 && image->channels != 4)) {
        return 0;
    }

    cimgb_data rgb = {0}, ycocg = {0};
    if (!cimgb_compress_image_candidate(image, 0, &rgb) ||
        !cimgb_compress_image_candidate(image, 1, &ycocg)) {
        cimgb_data_free(&rgb);
        cimgb_data_free(&ycocg);
        return 0;
    }

    int use_ycocg = ycocg.size < rgb.size;
    cimgb_data *selected = use_ycocg ? &ycocg : &rgb;

    FILE *file = fopen(filename, "wb");
    if (!file) {
        cimgb_data_free(&rgb);
        cimgb_data_free(&ycocg);
        return 0;
    }

    const uint8_t magic[3] = {
        CIMGB_MAGIC_0,
        CIMGB_MAGIC_1,
        CIMGB_MAGIC_2
    };
    uint8_t header[9] = {
        (uint8_t)(image->width >> 24),
        (uint8_t)(image->width >> 16),
        (uint8_t)(image->width >> 8),
        (uint8_t)image->width,
        (uint8_t)(image->height >> 24),
        (uint8_t)(image->height >> 16),
        (uint8_t)(image->height >> 8),
        (uint8_t)image->height,
        (uint8_t)(image->channels |
            (use_ycocg ? CIMG_YCOCG_FLAG : 0))
    };

    int success =
        fwrite(magic, 1, sizeof(magic), file) == sizeof(magic) &&
        fwrite(header, 1, sizeof(header), file) == sizeof(header) &&
        fwrite(selected->data, 1, selected->size, file) == selected->size;

    if (!success) {
        printf("ERROR: failed to write CIMGB file\n");
    }
    fclose(file);
    cimgb_data_free(&rgb);
    cimgb_data_free(&ycocg);
    return success;
}

int cimgb_encode(
    const cimg_data *data,
    const char *filename
)
{
    if (!data || !data->data || data->size < 9 || !filename) {
        return 0;
    }

    FILE *file = fopen(filename, "wb");
    if (!file) {
        return 0;
    }

    uint8_t magic[3] = {
        CIMGB_MAGIC_0,
        CIMGB_MAGIC_1,
        CIMGB_MAGIC_2
    };

    if (fwrite(magic, 1, 3, file) != 3) {
        fclose(file);
        return 0;
    }

    /* Write the raw 9-byte width/height/channels header. */
    for (size_t i = 0; i < 9; i++) {
        uint8_t byte;

        if (!cimg_decode_character(&data->data[i], &byte) ||
            fwrite(&byte, 1, 1, file) != 1) {
            fclose(file);
            return 0;
        }
    }

    /* Convert CIMG symbols to binary bytes. */
    cimgb_data encoded = {0};

    if (!cimgb_encode_symbols(&data->data[9], data->size - 9, &encoded)) {
        fclose(file);
        return 0;
    }

    /* Apply binary-specific compression. */
    cimgb_data compressed = {0};

    if (!cimgb_compress(encoded.data, encoded.size, &compressed)) {
        cimgb_data_free(&encoded);
        fclose(file);
        return 0;
    }

    printf(
        "CIMGB encoded: %zu bytes -> compressed: %zu bytes\n",
        encoded.size,
        compressed.size
    );

    if (fwrite(compressed.data, 1, compressed.size, file) != compressed.size) {
        cimgb_data_free(&compressed);
        cimgb_data_free(&encoded);
        fclose(file);
        return 0;
    }

    cimgb_data_free(&compressed);
    cimgb_data_free(&encoded);
    fclose(file);

    return 1;
}

int cimgb_decode(
    const char *filename,
    cimg_data *data
)
{
    if (!filename || !data) {
        return 0;
    }

    data->data = NULL;
    data->size = 0;

    FILE *file = fopen(filename, "rb");
    if (!file) {
        return 0;
    }

    uint8_t magic[3];
    uint8_t header[9];

    if (fread(magic, 1, 3, file) != 3 ||
        magic[0] != CIMGB_MAGIC_0 ||
        magic[1] != CIMGB_MAGIC_1 ||
        magic[2] != CIMGB_MAGIC_2 ||
        fread(header, 1, 9, file) != 9) {
        fclose(file);
        return 0;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return 0;
    }

    long file_size = ftell(file);

    if (file_size < 12 || fseek(file, 12, SEEK_SET) != 0) {
        fclose(file);
        return 0;
    }

    size_t payload_size = (size_t)file_size - 12;
    uint8_t *payload = malloc(payload_size);

    if (payload_size > 0 && !payload) {
        fclose(file);
        return 0;
    }

    if (payload_size > 0 &&
        fread(payload, 1, payload_size, file) != payload_size) {
        free(payload);
        fclose(file);
        return 0;
    }

    fclose(file);

    /* Undo binary compression. */
    cimgb_data decompressed = {0};

    if (!cimgb_decompress(payload, payload_size, &decompressed)) {
        decompressed.data = malloc(payload_size);
        if (!decompressed.data) {
            free(payload);
            return 0;
        }
        memcpy(decompressed.data, payload, payload_size);
        decompressed.size = payload_size;
    }

    free(payload);

    /* Convert binary bytes back into CIMG symbols. */
    cimg_data symbols = {0};

    if (!cimgb_decode_symbols(decompressed.data, decompressed.size, &symbols)) {
        cimgb_data_free(&decompressed);
        return 0;
    }

    cimgb_data_free(&decompressed);

    uint32_t *output = realloc(
        symbols.data,
        (symbols.size + 9) * sizeof(uint32_t)
    );

    if (!output) {
        free(symbols.data);
        return 0;
    }

    memmove(&output[9], output, symbols.size * sizeof(uint32_t));

    for (size_t i = 0; i < 9; i++) {
        output[i] = cimg_alphabet[header[i]];
    }

    data->data = output;
    data->size = symbols.size + 9;

    return 1;
}

static inline uint8_t cimgb_paeth_fast(uint8_t a, uint8_t b, uint8_t c)
{
    int p = (int)a + (int)b - (int)c;
    int pa = abs(p - (int)a);
    int pb = abs(p - (int)b);
    int pc = abs(p - (int)c);

    if (pa <= pb && pa <= pc) return a;
    if (pb <= pc) return b;
    return c;
}

static inline int cimgb_match(
    const uint8_t *buf,
    size_t size,
    size_t pos,
    uint8_t marker
)
{
    return (pos + 1 < size &&
            buf[pos] == CIMGB_ESCAPE &&
            buf[pos + 1] == marker);
}

static inline int cimgb_read_u8(
    const uint8_t *buf,
    size_t size,
    size_t *pos,
    uint8_t *out
)
{
    if (*pos >= size) return 0;

    uint8_t b = buf[(*pos)++];
    if (b != CIMGB_ESCAPE) {
        *out = b;
        return 1;
    }

    if (*pos >= size) return 0;
    if (buf[(*pos)++] == CIMGB_ESCAPE) {
        *out = 255;
        return 1;
    }

    return 0;
}

static int cimgb_read_u24_count(
    const uint8_t *buf,
    size_t size,
    size_t *pos,
    uint8_t end_marker,
    uint32_t *count_out
)
{
    uint32_t count = 0;
    size_t n = 0;

    while (*pos < size && !cimgb_match(buf, size, *pos, end_marker)) {
        uint8_t b;
        if (n >= 3 || !cimgb_read_u8(buf, size, pos, &b)) return 0;
        count = (count << 8) | b;
        n++;
    }

    if (n == 0 || !cimgb_match(buf, size, *pos, end_marker)) return 0;

    *pos += 2;
    *count_out = count;
    return 1;
}

static int cimgb_expand_u8_patterns(
    const uint8_t *src,
    size_t src_size,
    uint8_t channels,
    const uint8_t **out_buf,
    size_t *out_size,
    uint8_t **owned_buf
)
{
    *owned_buf = NULL;

    int has_pat = 0;
    for (size_t i = 0; i < src_size; i++) {
        if (src[i] == CIMGB_ESCAPE) {
            if (i + 1 >= src_size) return 0;
            if (src[i + 1] == CIMGB_PATTERN_START) {
                has_pat = 1;
                break;
            }
            i++;
        }
    }

    if (!has_pat) {
        *out_buf = src;
        *out_size = src_size;
        return 1;
    }

    size_t cap = src_size * 3 + 64;
    uint8_t *buf = malloc(cap);
    if (!buf) return 0;

    size_t len = 0;
    size_t i = 0;

    while (i < src_size) {
        if (!cimgb_match(src, src_size, i, CIMGB_PATTERN_START)) {
            if (src[i] == CIMGB_ESCAPE) {
                if (i + 1 >= src_size) { free(buf); return 0; }
                if (len + 2 > cap) {
                    cap *= 2;
                    uint8_t *tmp = realloc(buf, cap);
                    if (!tmp) { free(buf); return 0; }
                    buf = tmp;
                }
                buf[len++] = src[i++];
                buf[len++] = src[i++];
            } else {
                if (len + 1 > cap) {
                    cap *= 2;
                    uint8_t *tmp = realloc(buf, cap);
                    if (!tmp) { free(buf); return 0; }
                    buf = tmp;
                }
                buf[len++] = src[i++];
            }
            continue;
        }

        /* Skip CIMGB_PATTERN_START */
        i += 2;

        while (i < src_size) {
            if (cimgb_match(src, src_size, i, CIMGB_PATTERN_END)) {
                i += 2;
                break;
            }

            if (cimgb_match(src, src_size, i, CIMGB_REPEAT_MARKER) ||
                cimgb_match(src, src_size, i, CIMGB_BLACK_RLE_START) ||
                cimgb_match(src, src_size, i, CIMGB_WHITE_RLE_START) ||
                cimgb_match(src, src_size, i, CIMGB_VERTICAL_RLE_START)) {

                uint8_t marker = src[i + 1];
                uint8_t end_marker =
                    (marker == CIMGB_REPEAT_MARKER) ? CIMGB_COUNTER_END_MARKER :
                    (marker == CIMGB_BLACK_RLE_START) ? CIMGB_BLACK_RLE_END :
                    (marker == CIMGB_WHITE_RLE_START) ? CIMGB_WHITE_RLE_END :
                    CIMGB_VERTICAL_RLE_END;
                    
                if (len + 2 > cap) {
                    cap *= 2;
                    uint8_t *tmp = realloc(buf, cap);
                    if (!tmp) { free(buf); return 0; }
                    buf = tmp;
                }
                buf[len++] = src[i++];
                buf[len++] = src[i++];

                while (i < src_size) {
                    if (cimgb_match(src, src_size, i, end_marker)) {
                        if (len + 2 > cap) {
                            cap *= 2;
                            uint8_t *tmp = realloc(buf, cap);
                            if (!tmp) { free(buf); return 0; }
                            buf = tmp;
                        }
                        buf[len++] = src[i++];
                        buf[len++] = src[i++];
                        break;
                    }
                    if (src[i] == CIMGB_ESCAPE) {
                        if (i + 1 >= src_size) { free(buf); return 0; }
                        if (len + 2 > cap) {
                            cap *= 2;
                            uint8_t *tmp = realloc(buf, cap);
                            if (!tmp) { free(buf); return 0; }
                            buf = tmp;
                        }
                        buf[len++] = src[i++];
                        buf[len++] = src[i++];
                    } else {
                        if (len + 1 > cap) {
                            cap *= 2;
                            uint8_t *tmp = realloc(buf, cap);
                            if (!tmp) { free(buf); return 0; }
                            buf = tmp;
                        }
                        buf[len++] = src[i++];
                    }
                }
                continue;
            }

            /* Copy grayscale value byte (1 or 2 bytes if escaped 0xFF) */
            if (src[i] == CIMGB_ESCAPE) {
                if (i + 1 >= src_size) { free(buf); return 0; }
                if (len + 4 > cap) {
                    cap *= 2;
                    uint8_t *tmp = realloc(buf, cap);
                    if (!tmp) { free(buf); return 0; }
                    buf = tmp;
                }
                buf[len++] = src[i++];
                buf[len++] = src[i++];
            } else {
                if (len + 3 > cap) {
                    cap *= 2;
                    uint8_t *tmp = realloc(buf, cap);
                    if (!tmp) { free(buf); return 0; }
                    buf = tmp;
                }
                buf[len++] = src[i++];
            }

            /* Insert implicit CIMGB_GRAYSCALE_MARKER */
            buf[len++] = CIMGB_ESCAPE;
            buf[len++] = CIMGB_GRAYSCALE_MARKER;

            /* If RGBA, also copy the alpha byte (1 or 2 bytes if escaped 0xFF) */
            if (channels == 4 && i < src_size) {
                if (src[i] == CIMGB_ESCAPE) {
                    if (i + 1 >= src_size) { free(buf); return 0; }
                    if (len + 2 > cap) {
                        cap *= 2;
                        uint8_t *tmp = realloc(buf, cap);
                        if (!tmp) { free(buf); return 0; }
                        buf = tmp;
                    }
                    buf[len++] = src[i++];
                    buf[len++] = src[i++];
                } else {
                    if (len + 1 > cap) {
                        cap *= 2;
                        uint8_t *tmp = realloc(buf, cap);
                        if (!tmp) { free(buf); return 0; }
                        buf = tmp;
                    }
                    buf[len++] = src[i++];
                }
            }
        }
    }

    *out_buf = buf;
    *out_size = len;
    *owned_buf = buf;
    return 1;
}

static inline void cimgb_ycocg_to_rgb(
    uint8_t y,
    uint8_t co,
    uint8_t cg,
    uint8_t *r,
    uint8_t *g,
    uint8_t *b
)
{
    *r = y;
    *g = (uint8_t)(y + co);
    *b = (uint8_t)(*g + cg);
}

CIMGImage *cimgb_read(const char *filename)
{
    if (!filename) return NULL;

    FILE *file = fopen(filename, "rb");
    if (!file) return NULL;

    uint8_t magic[3];
    uint8_t header[9];
    if (fread(magic, 1, sizeof(magic), file) != sizeof(magic) ||
        magic[0] != CIMGB_MAGIC_0 ||
        magic[1] != CIMGB_MAGIC_1 ||
        magic[2] != CIMGB_MAGIC_2 ||
        fread(header, 1, sizeof(header), file) != sizeof(header)) {
        fclose(file);
        return NULL;
    }

    uint32_t width =
        ((uint32_t)header[0] << 24) |
        ((uint32_t)header[1] << 16) |
        ((uint32_t)header[2] << 8) |
        header[3];

    uint32_t height =
        ((uint32_t)header[4] << 24) |
        ((uint32_t)header[5] << 16) |
        ((uint32_t)header[6] << 8) |
        header[7];

    int use_ycocg = (header[8] & CIMG_YCOCG_FLAG) != 0;
    uint8_t channels = header[8] & CIMG_CHANNEL_MASK;

    if (width == 0 || height == 0 || (channels != 3 && channels != 4)) {
        fclose(file);
        return NULL;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }

    long file_size = ftell(file);
    if (file_size < 12 || fseek(file, 12, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }

    size_t payload_size = (size_t)file_size - 12;
    uint8_t *payload = malloc(payload_size);
    if (payload_size > 0 && !payload) {
        fclose(file);
        return NULL;
    }

    if (payload_size > 0 && fread(payload, 1, payload_size, file) != payload_size) {
        free(payload);
        fclose(file);
        return NULL;
    }
    fclose(file);

    cimgb_data decompressed = {0};
    if (!cimgb_decompress(payload, payload_size, &decompressed)) {
        decompressed.data = payload;
        decompressed.size = payload_size;
    } else {
        free(payload);
    }

    /* Solid image fast fallback */
    if (cimgb_match(decompressed.data, decompressed.size, 0, CIMGB_REPEAT_MARKER)) {
        cimgb_data_free(&decompressed);
        cimg_data symbols = {0};
        if (!cimgb_decode(filename, &symbols)) return NULL;
        cimg_data sub = { .data = symbols.data + 9, .size = symbols.size - 9 };
        CIMGImage *solid = cimg_decompress_with_transform(
            &sub,
            width,
            height,
            channels,
            use_ycocg
        );
        free(symbols.data);
        return solid;
    }

    const uint8_t *stream = NULL;
    size_t stream_size = 0;
    uint8_t *owned_stream = NULL;

    if (!cimgb_expand_u8_patterns(
            decompressed.data, decompressed.size, channels,
            &stream, &stream_size, &owned_stream)) {
        cimgb_data_free(&decompressed);
        return NULL;
    }

    size_t pixel_count = (size_t)width * (size_t)height;
    size_t pixel_bytes = pixel_count * channels;

    CIMGImage *image = malloc(sizeof(CIMGImage));
    uint8_t *delta = malloc(pixel_bytes);
    uint8_t *is_naught = (channels == 4) ? calloc(pixel_count, 1) : NULL;

    uint8_t *is_vert = calloc(pixel_count, 1);

    if (!image || !delta || !is_vert || (channels == 4 && !is_naught)) {
        free(is_vert);
        free(is_naught);
        free(delta);
        free(image);
        free(owned_stream);
        cimgb_data_free(&decompressed);
        return NULL;
    }


    image->width = width;
    image->height = height;
    image->channels = channels;
    image->pixels = malloc(pixel_bytes);

    if (!image->pixels) {
        free(is_naught);
        free(delta);
        free(image);
        free(owned_stream);
        cimgb_data_free(&decompressed);
        return NULL;
    }

    size_t pos = 0;
    size_t out_pixel = 0;

    while (pos < stream_size) {
        if (cimgb_match(stream, stream_size, pos, CIMGB_BLACK_RLE_START) ||
            cimgb_match(stream, stream_size, pos, CIMGB_WHITE_RLE_START)) {

            uint8_t start_m = stream[pos + 1];
            uint8_t end_m = (start_m == CIMGB_BLACK_RLE_START)
                ? CIMGB_BLACK_RLE_END
                : CIMGB_WHITE_RLE_END;

            pos += 2;
            uint32_t repeat_count = 0;
            if (!cimgb_read_u24_count(stream, stream_size, &pos, end_m, &repeat_count)) {
                goto fail;
            }

            size_t total = (size_t)repeat_count + 1;
            if (total > pixel_count - out_pixel) goto fail;

            uint8_t val = (start_m == CIMGB_BLACK_RLE_START) ? 0 : 255;
            for (size_t i = 0; i < total; i++) {
                delta[out_pixel * channels + 0] = val;
                delta[out_pixel * channels + 1] = val;
                delta[out_pixel * channels + 2] = val;
                if (channels == 4) delta[out_pixel * 4 + 3] = 0;
                out_pixel++;
            }
            continue;
        }

        if (cimgb_match(stream, stream_size, pos, CIMGB_VERTICAL_RLE_START)) {
            pos += 2;
            uint32_t repeat_count = 0;
            if (!cimgb_read_u24_count(stream, stream_size, &pos, CIMGB_VERTICAL_RLE_END, &repeat_count)) {
                goto fail;
            }

            size_t total = (size_t)repeat_count + 1;
            if (out_pixel < (size_t)width || total > pixel_count - out_pixel) goto fail;

            for (size_t i = 0; i < total; i++) {
                is_vert[out_pixel] = 1;
                out_pixel++;
            }
            continue;
        }


        uint8_t pixel[4] = {0};
        uint8_t pixel_is_naught = 0;

        if (channels == 4 && cimgb_match(stream, stream_size, pos, CIMGB_ALPHA_NAUGHT)) {
            pixel_is_naught = 1;
            pos += 2;
        } else {
            if (!cimgb_read_u8(stream, stream_size, &pos, &pixel[0])) goto fail;

            if (cimgb_match(stream, stream_size, pos, CIMGB_GRAYSCALE_MARKER)) {
                pos += 2;
                pixel[1] = pixel[0];
                pixel[2] = pixel[0];
                if (channels == 4 && !cimgb_read_u8(stream, stream_size, &pos, &pixel[3])) {
                    goto fail;
                }
            } else {
                for (uint8_t c = 1; c < channels; c++) {
                    if (!cimgb_read_u8(stream, stream_size, &pos, &pixel[c])) goto fail;
                }
            }
        }

        if (out_pixel >= pixel_count) goto fail;

        for (uint8_t c = 0; c < channels; c++) {
            delta[out_pixel * channels + c] = pixel[c];
        }
        if (is_naught) is_naught[out_pixel] = pixel_is_naught;
        out_pixel++;

        if (cimgb_match(stream, stream_size, pos, CIMGB_REPEAT_MARKER)) {
            pos += 2;
            uint32_t repeat_count = 0;
            if (!cimgb_read_u24_count(
                    stream, stream_size, &pos,
                    CIMGB_COUNTER_END_MARKER, &repeat_count)) {
                goto fail;
            }

            if ((size_t)repeat_count > pixel_count - out_pixel) goto fail;

            for (uint32_t i = 0; i < repeat_count; i++) {
                for (uint8_t c = 0; c < channels; c++) {
                    delta[out_pixel * channels + c] = pixel[c];
                }
                if (is_naught) is_naught[out_pixel] = pixel_is_naught;
                out_pixel++;
            }
        }
    }

    if (out_pixel != pixel_count) goto fail;

    /* Fast hoisted Paeth reconstruction */
    size_t w = (size_t)width;
    size_t h = (size_t)height;
    size_t stride = w * channels;
    uint8_t *dst = image->pixels;

    if (channels == 3) {
        dst[0] = delta[0];
        dst[1] = delta[1];
        dst[2] = delta[2];

        for (size_t x = 1; x < w; x++) {
            size_t off = x * 3;
            dst[off + 0] = (uint8_t)(dst[off - 3] + delta[off + 0]);
            dst[off + 1] = (uint8_t)(dst[off - 2] + delta[off + 1]);
            dst[off + 2] = (uint8_t)(dst[off - 1] + delta[off + 2]);
        }

        for (size_t y = 1; y < h; y++) {
            size_t row = y * stride;
            size_t prev_row = row - stride;
            size_t row_p = y * w;

            if (is_vert[row_p]) {
                dst[row + 0] = dst[prev_row + 0];
                dst[row + 1] = dst[prev_row + 1];
                dst[row + 2] = dst[prev_row + 2];
            } else {
                dst[row + 0] = (uint8_t)(dst[prev_row + 0] + delta[row + 0]);
                dst[row + 1] = (uint8_t)(dst[prev_row + 1] + delta[row + 1]);
                dst[row + 2] = (uint8_t)(dst[prev_row + 2] + delta[row + 2]);
            }

            for (size_t x = 1; x < w; x++) {
                size_t off = row + x * 3;
                size_t up_off = prev_row + x * 3;

                if (is_vert[row_p + x]) {
                    dst[off + 0] = dst[up_off + 0];
                    dst[off + 1] = dst[up_off + 1];
                    dst[off + 2] = dst[up_off + 2];
                    continue;
                }

                dst[off + 0] = (uint8_t)(
                    cimgb_paeth_fast(dst[off - 3], dst[up_off + 0], dst[up_off - 3]) +
                    delta[off + 0]
                );
                dst[off + 1] = (uint8_t)(
                    cimgb_paeth_fast(dst[off - 2], dst[up_off + 1], dst[up_off - 2]) +
                    delta[off + 1]
                );
                dst[off + 2] = (uint8_t)(
                    cimgb_paeth_fast(dst[off - 1], dst[up_off + 2], dst[up_off - 1]) +
                    delta[off + 2]
                );
            }
        }

        if (use_ycocg) {
            for (size_t pixel = 0; pixel < pixel_count; pixel++) {
                size_t off = pixel * 3;
                uint8_t r, g, b;
                cimgb_ycocg_to_rgb(
                    dst[off + 0],
                    dst[off + 1],
                    dst[off + 2],
                    &r,
                    &g,
                    &b
                );
                dst[off + 0] = r;
                dst[off + 1] = g;
                dst[off + 2] = b;
            }
        }
    } else {
        for (size_t y = 0; y < h; y++) {
            for (size_t x = 0; x < w; x++) {
                size_t p = y * w + x;
                size_t off = p * 4;

                if (is_naught && is_naught[p]) {
                    dst[off + 0] = 0;
                    dst[off + 1] = 0;
                    dst[off + 2] = 0;
                    dst[off + 3] = 0;
                    continue;
                }

                if (is_vert[p]) {
                    dst[off + 0] = dst[off - stride + 0];
                    dst[off + 1] = dst[off - stride + 1];
                    dst[off + 2] = dst[off - stride + 2];
                    dst[off + 3] = dst[off - stride + 3];
                    continue;
                }

                for (uint8_t c = 0; c < 4; c++) {
                    uint8_t pred;
                    if (x == 0 && y == 0) {
                        pred = 0;
                    } else if (x == 0) {
                        pred = dst[off - stride + c];
                    } else if (y == 0) {
                        pred = dst[off - 4 + c];
                    } else {
                        pred = cimgb_paeth_fast(
                            dst[off - 4 + c],
                            dst[off - stride + c],
                            dst[off - stride - 4 + c]
                        );
                    }
                    dst[off + c] = (uint8_t)(pred + delta[off + c]);
                }
            }
        }

        if (use_ycocg) {
            for (size_t pixel = 0; pixel < pixel_count; pixel++) {
                if (is_naught && is_naught[pixel]) {
                    continue;
                }
                size_t off = pixel * 4;
                uint8_t r, g, b;
                cimgb_ycocg_to_rgb(
                    dst[off + 0],
                    dst[off + 1],
                    dst[off + 2],
                    &r,
                    &g,
                    &b
                );
                dst[off + 0] = r;
                dst[off + 1] = g;
                dst[off + 2] = b;
            }
        }
    }

    free(is_vert);
    free(is_naught);
    free(delta);
    free(owned_stream);
    cimgb_data_free(&decompressed);
    return image;

fail:
    free(is_vert);
    free(is_naught);
    free(delta);
    free(image->pixels);
    free(image);
    free(owned_stream);
    cimgb_data_free(&decompressed);
    return NULL;
}