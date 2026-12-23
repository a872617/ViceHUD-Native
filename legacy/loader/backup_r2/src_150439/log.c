#include "config.h"
#include "log.h"

#include <stdio.h>
#include <stdarg.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>

static FILE *g_log = NULL;

void
log_init(void) {
    mkdir(DATA_DIR, 0777);
    g_log = fopen(LOADER_LOG_PATH, "a");
    loader_log("=== loader boot ===\n");
}

void
loader_log(const char *fmt, ...) {
    time_t now = time(NULL);
    va_list ap;

    if (!g_log) {
        return;
    }
    fprintf(g_log, "[%ld] ", (long)now);
    va_start(ap, fmt);
    vfprintf(g_log, fmt, ap);
    va_end(ap);
    fflush(g_log);
}
