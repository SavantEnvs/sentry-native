// libFuzzer harness: the HTTP rate-limit header parsers a transport feeds with
// server-controlled strings (src/sentry_ratelimiter.h):
//   sentry__rate_limiter_update_from_header        (X-Sentry-Rate-Limits)
//   sentry__rate_limiter_update_from_http_retry_after (Retry-After)
// The input is split at the first '\n': the part before it is the
// X-Sentry-Rate-Limits value, the part after it the Retry-After value (both
// NUL-terminated copies, as the transports pass them). A fresh limiter is
// created and freed per input; sentry_init is never called.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "sentry_ratelimiter.h"

static char *
dup_n(const uint8_t *p, size_t n)
{
    char *s = malloc(n + 1);
    if (s) {
        memcpy(s, p, n);
        s[n] = '\0';
    }
    return s;
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const uint8_t *nl = memchr(data, '\n', size);
    size_t hlen = nl ? (size_t)(nl - data) : size;
    char *header = dup_n(data, hlen);
    char *retry = nl ? dup_n(nl + 1, size - hlen - 1) : NULL;

    sentry_rate_limiter_t *rl = sentry__rate_limiter_new();
    if (rl && header) {
        sentry__rate_limiter_update_from_header(rl, header);
        if (retry) {
            sentry__rate_limiter_update_from_http_retry_after(rl, retry);
        }
        for (int c = SENTRY_RL_CATEGORY_ANY; c <= SENTRY_RL_CATEGORY_TRACE_METRIC;
             c++) {
            (void)sentry__rate_limiter_is_disabled(rl, c);
        }
    }
    sentry__rate_limiter_free(rl);
    free(header);
    free(retry);
    return 0;
}
