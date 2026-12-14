#include "app/console.h"

#include <stdarg.h>
#include <stdlib.h>
#include <unistd.h>

#include "core/text.h"
#include "core/timer.h"

#define KEY_WIDTH 26
#define BAR_WIDTH 32

static bool   g_color;
static bool   g_quiet;
static bool   g_tty;
static double g_progress_start;
static int    g_progress_last = -1;

void console_init(bool allow_color, bool quiet)
{
    const char *no_color = getenv("NO_COLOR");
    g_tty = isatty(STDOUT_FILENO);
    g_color = allow_color && g_tty && !(no_color && *no_color);
    g_quiet = quiet;
}

bool console_quiet(void) { return g_quiet; }

const char *con_bold(void)   { return g_color ? "\033[1m" : ""; }
const char *con_dim(void)    { return g_color ? "\033[2m" : ""; }
const char *con_green(void)  { return g_color ? "\033[32m" : ""; }
const char *con_yellow(void) { return g_color ? "\033[33m" : ""; }
const char *con_red(void)    { return g_color ? "\033[31m" : ""; }
const char *con_cyan(void)   { return g_color ? "\033[36m" : ""; }
const char *con_reset(void)  { return g_color ? "\033[0m" : ""; }

void con_banner(const char *subtitle)
{
    if (g_quiet)
        return;
    printf("%s%s┌──────────────────────────────────────────────────────┐%s\n", con_bold(), con_cyan(), con_reset());
    printf("%s%s│%s %ssdfr %-8s%s программный SDF-рендерер здания        %s%s│%s\n",
           con_bold(), con_cyan(), con_reset(), con_bold(), SDFR_VERSION, con_reset(),
           con_bold(), con_cyan(), con_reset());
    printf("%s%s└──────────────────────────────────────────────────────┘%s\n", con_bold(), con_cyan(), con_reset());
    if (subtitle)
        printf("%s%s%s\n", con_dim(), subtitle, con_reset());
}

void con_section(const char *title)
{
    if (g_quiet)
        return;
    printf("\n%s%s▸ %s%s\n", con_bold(), con_cyan(), title, con_reset());
}

void con_kv(const char *key, const char *fmt, ...)
{
    if (g_quiet)
        return;
    printf("  %s", con_dim());
    fput_padded(stdout, key, KEY_WIDTH);
    printf("%s ", con_reset());
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');
}

static void tagged(const char *color, const char *tag, const char *fmt, va_list ap)
{
    printf("  %s%s%s ", color, tag, con_reset());
    vprintf(fmt, ap);
    putchar('\n');
}

void con_ok(const char *fmt, ...)
{
    if (g_quiet)
        return;
    va_list ap;
    va_start(ap, fmt);
    tagged(con_green(), "✓", fmt, ap);
    va_end(ap);
}

void con_warn(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    tagged(con_yellow(), "!", fmt, ap);
    va_end(ap);
}

void con_progress(void *user, int done, int total)
{
    UNUSED(user);
    if (g_quiet || !g_tty || total <= 0)
        return;
    if (done == 0 || g_progress_last < 0)
        g_progress_start = time_now();
    int pct = (int)(100LL * done / total);
    if (pct == g_progress_last)
        return;
    g_progress_last = pct;

    int fill = BAR_WIDTH * done / total;
    printf("\r  %s", con_green());
    for (int i = 0; i < BAR_WIDTH; i++)
        fputs(i < fill ? "█" : "░", stdout);
    printf("%s %3d%%  %5.1f с", con_reset(), pct, time_now() - g_progress_start);
    fflush(stdout);
}

void con_progress_end(void)
{
    if (g_progress_last >= 0 && !g_quiet && g_tty)
        printf("\r\033[K");
    g_progress_last = -1;
}
