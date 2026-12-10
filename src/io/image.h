#ifndef SDFR_IMAGE_H
#define SDFR_IMAGE_H

#include "gfx/framebuffer.h"
#include "mem/arena.h"

bool image_write_ppm(const Framebuffer *fb, const char *path, Arena *scratch);
bool image_write_bmp(const Framebuffer *fb, const char *path, Arena *scratch);
bool image_write_png(const Framebuffer *fb, const char *path, Arena *scratch);

bool image_format_supported(const char *path);
bool image_write(const Framebuffer *fb, const char *path, Arena *scratch);

#endif
