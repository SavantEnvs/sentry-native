// libFuzzer harness: msgpack deserializers (sentry_value_from_msgpack and
// sentry_value_from_msgpack_stream, vendored mpack), then the JSON and msgpack
// writers on the resulting value tree. The first byte selects the entry point.
#include <stddef.h>
#include <stdint.h>

#include "sentry.h"

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 1) {
        return -1;
    }
    const char *buf = (const char *)data + 1;
    size_t len = size - 1;
    sentry_value_t v = (data[0] & 1) ? sentry_value_from_msgpack_stream(buf, len)
                                     : sentry_value_from_msgpack(buf, len);
    char *json = sentry_value_to_json(v);
    sentry_free(json);
    size_t out_len = 0;
    char *mp = sentry_value_to_msgpack(v, &out_len);
    if (mp) {
        sentry_value_t again = sentry_value_from_msgpack(mp, out_len);
        sentry_value_decref(again);
        sentry_free(mp);
    }
    sentry_value_decref(v);
    return 0;
}
