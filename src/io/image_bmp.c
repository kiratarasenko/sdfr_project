#include "io/image.h"

#include <stdio.h>

static void put_u16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put_u32(uint8_t *p, uint32_t v) { put_u16(p, (uint16_t)v); put_u16(p + 2, (uint16_t)(v >> 16)); }

bool image_write_bmp(const Framebuffer *fb, const char *path, Arena *scratch)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return false;

    uint32_t row = ((uint32_t)fb->width * 3u + 3u) & ~3u;
    uint32_t data = row * (uint32_t)fb->height;
    uint8_t hdr[54] = { 'B', 'M' };
    put_u32(hdr + 2, 54 + data);
    put_u32(hdr + 10, 54);
    put_u32(hdr + 14, 40);
    put_u32(hdr + 18, (uint32_t)fb->width);
    put_u32(hdr + 22, (uint32_t)fb->height);
    put_u16(hdr + 26, 1);
    put_u16(hdr + 28, 24);
    put_u32(hdr + 34, data);
    put_u32(hdr + 38, 2835);
    put_u32(hdr + 42, 2835);

    size_t mark = arena_mark(scratch);
    uint8_t *buf = arena_alloc_zero(scratch, row, 16);
    bool ok = fwrite(hdr, 1, sizeof(hdr), f) == sizeof(hdr);
    for (int y = fb->height - 1; ok && y >= 0; y--) {
        for (int x = 0; x < fb->width; x++) {
            uint32_t c = fb_get(fb, x, y);
            buf[x * 3 + 0] = (uint8_t)c;
            buf[x * 3 + 1] = (uint8_t)(c >> 8);
            buf[x * 3 + 2] = (uint8_t)(c >> 16);
        }
        ok = fwrite(buf, 1, row, f) == row;
    }
    arena_reset_to(scratch, mark);
    return (fclose(f) == 0) && ok;
}
