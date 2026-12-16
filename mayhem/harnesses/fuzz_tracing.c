// libFuzzer harness: incoming distributed-tracing headers (`sentry-trace` and
// `baggage`) through sentry_transaction_context_update_from_header_n, then a
// transaction started from that context. The input is split at the first
// newline: the part before is the sentry-trace value, the part after is baggage.
// sentry_init is never called, so no global options/scope state is kept.
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "sentry.h"

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const char *buf = (const char *)data;
    const char *nl = memchr(buf, '\n', size);
    size_t trace_len = nl ? (size_t)(nl - buf) : size;
    const char *baggage = nl ? nl + 1 : buf + size;
    size_t baggage_len = size - (size_t)(baggage - buf);

    sentry_transaction_context_t *ctx
        = sentry_transaction_context_new("fuzz", "fuzz.op");
    if (!ctx) {
        return 0;
    }
    sentry_transaction_context_update_from_header_n(
        ctx, "sentry-trace", strlen("sentry-trace"), buf, trace_len);
    sentry_transaction_context_update_from_header_n(
        ctx, "baggage", strlen("baggage"), baggage, baggage_len);

    sentry_transaction_t *tx
        = sentry_transaction_start(ctx, sentry_value_new_null());
    if (tx) {
        sentry_transaction_finish(tx);
    }
    return 0;
}
