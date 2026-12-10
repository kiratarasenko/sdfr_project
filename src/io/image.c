#include "io/image.h"

#include <string.h>
#include <strings.h>

static const char *extension(const char *path)
{
    const char *dot = strrchr(path, '.');
    return dot ? dot + 1 : "";
}

bool image_format_supported(const char *path)
{
    const char *ext = extension(path);
    return !strcasecmp(ext, "png") || !strcasecmp(ext, "bmp") || !strcasecmp(ext, "ppm");
}

bool image_write(const Framebuffer *fb, const char *path, Arena *scratch)
{
    const char *ext = extension(path);
    if (!strcasecmp(ext, "png"))
        return image_write_png(fb, path, scratch);
    if (!strcasecmp(ext, "bmp"))
        return image_write_bmp(fb, path, scratch);
    return image_write_ppm(fb, path, scratch);
}
