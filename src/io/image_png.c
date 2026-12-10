#include "io/image.h"

#include <stdio.h>
#include <string.h>

#define DEFLATE_BLOCK 65535u

static uint32_t crc_table[256];

static void crc_init(void)
{
    if (crc_table[1])
        return;
    for (uint32_t n = 0; n < 256; n++) {
        uint32_t c = n;
        for (int k = 0; k < 8; k++)
            c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        crc_table[n] = c;
    }
}

static uint32_t crc_update(uint32_t crc, const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++)
        crc = crc_table[(crc ^ p[i]) & 0xFF] ^ (crc >> 8);
    return crc;
}

typedef struct PngOut {
    FILE    *f;
    bool     ok;
    uint32_t crc;
    uint32_t adler_a, adler_b;
    uint32_t block_left;
    size_t   raw_left;
} PngOut;

static void put_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

static void emit(PngOut *o, const void *data, size_t n)
{
    o->crc = crc_update(o->crc, data, n);
    if (o->ok && fwrite(data, 1, n, o->f) != n)
        o->ok = false;
}

static void emit_raw(PngOut *o, const uint8_t *data, size_t n)
{
    while (n > 0) {
        if (o->block_left == 0) {
            uint32_t len = o->raw_left > DEFLATE_BLOCK ? DEFLATE_BLOCK : (uint32_t)o->raw_left;
            uint8_t hdr[5] = { o->raw_left <= DEFLATE_BLOCK ? 1 : 0, (uint8_t)len, (uint8_t)(len >> 8),
                               (uint8_t)~len, (uint8_t)(~len >> 8) };
            emit(o, hdr, sizeof(hdr));
            o->block_left = len;
        }
        size_t chunk = n < o->block_left ? n : o->block_left;
        emit(o, data, chunk);
        for (size_t i = 0; i < chunk; i++) {
            o->adler_a = (o->adler_a + data[i]) % 65521u;
            o->adler_b = (o->adler_b + o->adler_a) % 65521u;
        }
        o->block_left -= (uint32_t)chunk;
        o->raw_left -= chunk;
        data += chunk;
        n -= chunk;
    }
}

static void chunk_begin(PngOut *o, const char *type, uint32_t len)
{
    uint8_t b[4];
    put_be32(b, len);
    if (o->ok && fwrite(b, 1, 4, o->f) != 4)
        o->ok = false;
    o->crc = 0xFFFFFFFFu;
    emit(o, type, 4);
}

static void chunk_end(PngOut *o)
{
    uint8_t b[4];
    put_be32(b, o->crc ^ 0xFFFFFFFFu);
    if (o->ok && fwrite(b, 1, 4, o->f) != 4)
        o->ok = false;
}

bool image_write_png(const Framebuffer *fb, const char *path, Arena *scratch)
{
    crc_init();
    PngOut o = { .f = fopen(path, "wb"), .ok = true, .adler_a = 1 };
    if (!o.f)
        return false;

    static const uint8_t sig[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    o.ok = fwrite(sig, 1, 8, o.f) == 8;

    uint8_t ihdr[13] = { 0 };
    put_be32(ihdr, (uint32_t)fb->width);
    put_be32(ihdr + 4, (uint32_t)fb->height);
    ihdr[8] = 8;
    ihdr[9] = 2;
    chunk_begin(&o, "IHDR", 13);
    emit(&o, ihdr, 13);
    chunk_end(&o);

    size_t row_bytes = 1 + (size_t)fb->width * 3;
    size_t raw = row_bytes * (size_t)fb->height;
    size_t blocks = (raw + DEFLATE_BLOCK - 1) / DEFLATE_BLOCK;
    o.raw_left = raw;
    chunk_begin(&o, "IDAT", (uint32_t)(2 + raw + 5 * blocks + 4));
    static const uint8_t zhdr[2] = { 0x78, 0x01 };
    emit(&o, zhdr, 2);

    size_t mark = arena_mark(scratch);
    uint8_t *row = arena_alloc(scratch, row_bytes, 16);
    row[0] = 0;
    for (int y = 0; y < fb->height; y++) {
        for (int x = 0; x < fb->width; x++) {
            uint32_t c = fb_get(fb, x, y);
            row[1 + x * 3 + 0] = (uint8_t)(c >> 16);
            row[1 + x * 3 + 1] = (uint8_t)(c >> 8);
            row[1 + x * 3 + 2] = (uint8_t)c;
        }
        emit_raw(&o, row, row_bytes);
    }
    arena_reset_to(scratch, mark);

    uint8_t adler[4];
    put_be32(adler, (o.adler_b << 16) | o.adler_a);
    emit(&o, adler, 4);
    chunk_end(&o);

    chunk_begin(&o, "IEND", 0);
    chunk_end(&o);
    return (fclose(o.f) == 0) && o.ok;
}
