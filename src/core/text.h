#ifndef SDFR_TEXT_H
#define SDFR_TEXT_H

#include <stdio.h>

/* Форма слова по числу: 1 окно, 3 окна, 5 окон. */
static inline const char *plural_ru(long n, const char *one, const char *few, const char *many)
{
    long m100 = n % 100, m10 = n % 10;
    if (m100 >= 11 && m100 <= 14)
        return many;
    if (m10 == 1)
        return one;
    if (m10 >= 2 && m10 <= 4)
        return few;
    return many;
}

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
