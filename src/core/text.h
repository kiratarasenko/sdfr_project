#ifndef SDFR_TEXT_H
#define SDFR_TEXT_H

#include <stdio.h>

static inline int utf8_width(const char *s)
{
    int n = 0;
    for (; *s; s++)
        n += ((unsigned char)*s & 0xC0) != 0x80;
    return n;
}

static inline void fput_padded(FILE *f, const char *s, int width)
{
    fputs(s, f);
    for (int n = utf8_width(s); n < width; n++)
        fputc(' ', f);
}

#endif
