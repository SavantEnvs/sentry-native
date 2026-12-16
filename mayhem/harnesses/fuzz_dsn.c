// libFuzzer harness: DSN / URL parser (sentry_options_set_dsn_n ->
// sentry__dsn_new_n -> sentry__url_parse). sentry_init is never called.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "sentry.h"

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    sentry_options_t *opts = sentry_options_new();
    if (!opts) {
        return 0;
    }
    sentry_options_set_dsn_n(opts, (const char *)data, size);
    const char *dsn = sentry_options_get_dsn(opts);
    if (dsn) {
        // Re-parse the stored DSN through the NUL-terminated entry point. The
        // returned pointer is owned by the current DSN, which the setter frees
        // first, so pass a copy.
        char *copy = strdup(dsn);
        if (copy) {
            sentry_options_set_dsn(opts, copy);
            free(copy);
        }
    }
    sentry_options_free(opts);
    return 0;
}
