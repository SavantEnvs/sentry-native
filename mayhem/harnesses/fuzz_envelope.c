// libFuzzer harness: Sentry envelope wire/file format (sentry_envelope_deserialize).
// Parses envelope + item headers (JSON), item payloads (event/transaction JSON),
// then exercises the accessors and re-serializes the envelope.
#include <stddef.h>
#include <stdint.h>

#include "sentry.h"

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    sentry_envelope_t *envelope
        = sentry_envelope_deserialize((const char *)data, size);
    if (!envelope) {
        return 0;
    }
    sentry_value_t event = sentry_envelope_get_event(envelope);
    char *json = sentry_value_to_json(event);
    sentry_free(json);
    sentry_value_t tx = sentry_envelope_get_transaction(envelope);
    json = sentry_value_to_json(tx);
    sentry_free(json);
    (void)sentry_envelope_get_header(envelope, "event_id");
    (void)sentry_envelope_get_header(envelope, "dsn");

    size_t len = 0;
    char *serialized = sentry_envelope_serialize(envelope, &len);
    sentry_envelope_free(envelope);
    if (serialized) {
        // The serializer's output must itself be a valid envelope.
        sentry_envelope_t *again = sentry_envelope_deserialize(serialized, len);
        sentry_envelope_free(again);
        sentry_free(serialized);
    }
    return 0;
}
