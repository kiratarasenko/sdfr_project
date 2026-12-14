#ifndef SDFR_CONSOLE_H
#define SDFR_CONSOLE_H

#include <stdio.h>

#include "core/common.h"

void console_init(bool allow_color, bool quiet);
bool console_quiet(void);

const char *con_bold(void);
const char *con_dim(void);
const char *con_green(void);
const char *con_yellow(void);
const char *con_red(void);
const char *con_cyan(void);
const char *con_reset(void);

void con_banner(const char *subtitle);
void con_section(const char *title);
void con_kv(const char *key, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void con_ok(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void con_warn(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

void con_progress(void *user, int done, int total);
void con_progress_end(void);

#endif
