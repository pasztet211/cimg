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

    /* Upper bound: at most 1 symbol per byte */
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

        default:
            return 0;
    }
}

int cimgb_write(
    const char *filename,
    const CIMGImage *image
)
{
    if (!filename ||
        !image ||
        !image->pixels) {

        return 0;
    }

    FILE *file = fopen(
        filename,
        "wb"
    );

    if (!file) {
        return 0;
    }

    /*
     * Write width and height as 8 raw bytes.
     */

    uint8_t dimensions[8] = {
        (uint8_t)(image->width >> 24),
        (uint8_t)(image->width >> 16),
        (uint8_t)(image->width >> 8),
        (uint8_t)image->width,

        (uint8_t)(image->height >> 24),
        (uint8_t)(image->height >> 16),
        (uint8_t)(image->height >> 8),
        (uint8_t)image->height
    };

    if (fwrite(
            dimensions,
            1,
            8,
            file
        ) != 8) {

        fclose(file);
        return 0;
    }

    /*
     * Compress the entire pixel data.
     */

    cimg_data compressed = {0};

    printf("Compressing pixel data...\n");

    if (!cimg_compress(
            image,
            &compressed
        )) {

        fclose(file);
        return 0;
    }

    printf(
        "Compressed to %zu Unicode symbols.\n",
        compressed.size
    );

    cimgb_data encoded = {0};

    if (!cimgb_encode_symbols(
            compressed.data,
            compressed.size,
            &encoded
        )) {

        printf("ERROR: failed to encode pixel data\n");
        free(compressed.data);
        fclose(file);
        return 0;
    }

    cimgb_data binary = {0};

    if (!cimgb_compress(encoded.data, encoded.size, &binary)) {
        printf("ERROR: cimgb_compress failed (encoded.size=%zu)\n", encoded.size);
        cimgb_data_free(&encoded);
        free(compressed.data);
        fclose(file);
        return 0;
    }

    if (fwrite(
            binary.data,
            1,
            binary.size,
            file
        ) != binary.size) {

        cimgb_data_free(&binary);
        cimgb_data_free(&encoded);
        free(compressed.data);
        fclose(file);
        return 0;
    }

    cimgb_data_free(&binary);
    cimgb_data_free(&encoded);
    free(compressed.data);

    fclose(file);

    return 1;
}

int cimgb_encode(
    const cimg_data *data,
    const char *filename
)
{
    if (!data ||
        !data->data ||
        data->size < 8 ||
        !filename) {
        return 0;
    }

    FILE *file = fopen(filename, "wb");

    if (!file) {
        return 0;
    }

    /* Write the raw 8-byte width/height header. */
    for (size_t i = 0; i < 8; i++) {
        uint8_t byte;

        if (!cimg_decode_character(
                &data->data[i],
                &byte
            )) {
            fclose(file);
            return 0;
        }

        if (fwrite(
                &byte,
                1,
                1,
                file
            ) != 1) {
            fclose(file);
            return 0;
        }
    }

    /* Convert CIMG symbols to binary bytes. */
    cimgb_data encoded = {0};

    if (!cimgb_encode_symbols(
            &data->data[8],
            data->size - 8,
            &encoded
        )) {
        fclose(file);
        return 0;
    }

    /* Apply binary-specific compression. */
    cimgb_data compressed = {0};

    if (!cimgb_compress(
            encoded.data,
            encoded.size,
            &compressed
        )) {
        cimgb_data_free(&encoded);
        fclose(file);
        return 0;
    }

    printf(
        "CIMGB encoded: %zu bytes -> compressed: %zu bytes\n",
        encoded.size,
        compressed.size
    );

    if (fwrite(
            compressed.data,
            1,
            compressed.size,
            file
        ) != compressed.size) {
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

    uint8_t dimensions[8];

    if (fread(
            dimensions,
            1,
            8,
            file
        ) != 8) {
        fclose(file);
        return 0;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return 0;
    }

    long file_size = ftell(file);

    if (file_size < 8 ||
        fseek(file, 8, SEEK_SET) != 0) {
        fclose(file);
        return 0;
    }

    size_t payload_size =
        (size_t)file_size - 8;

    uint8_t *payload =
        malloc(payload_size);

    if (payload_size > 0 && !payload) {
        fclose(file);
        return 0;
    }

    if (payload_size > 0 &&
        fread(
            payload,
            1,
            payload_size,
            file
        ) != payload_size) {

        free(payload);
        fclose(file);
        return 0;
    }

    fclose(file);

    /* Undo binary compression. */
    cimgb_data decompressed = {0};

    if (!cimgb_decompress(
            payload,
            payload_size,
            &decompressed
        )) {
        /* Compatibility fallback for older files that stored the
         * symbol stream directly without the extra XOR/RLE layer.
         */
        decompressed.data = malloc(payload_size);

        if (!decompressed.data) {
            free(payload);
            return 0;
        }

        memcpy(
            decompressed.data,
            payload,
            payload_size
        );
        decompressed.size = payload_size;
    }

    free(payload);

    /* Convert binary bytes back into CIMG symbols. */
    cimg_data symbols = {0};

    if (!cimgb_decode_symbols(
            decompressed.data,
            decompressed.size,
            &symbols
        )) {
        cimgb_data_free(&decompressed);
        return 0;
    }

    cimgb_data_free(&decompressed);

    uint32_t *output = realloc(
        symbols.data,
        (symbols.size + 8) * sizeof(uint32_t)
    );

    if (!output) {
        free(symbols.data);
        return 0;
    }

    memmove(
        &output[8],
        output,
        symbols.size * sizeof(uint32_t)
    );

    for (size_t i = 0; i < 8; i++) {
        output[i] = dimensions[i];
    }

    data->data = output;
    data->size = symbols.size + 8;

    return 1;
}