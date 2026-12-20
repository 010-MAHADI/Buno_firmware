#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "protocol_gen.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Pure reliable-event outbox for the ESP-B -> ESP-A UART link (host-testable). */

#define BUNO_OUTBOX_CAPACITY 8u
#define BUNO_OUTBOX_MAX_PAYLOAD 16u
#define BUNO_OUTBOX_MAX_RETRIES 3u
#define BUNO_OUTBOX_RETRY_INTERVAL_MS 150u

typedef struct {
    bool used;
    uint8_t type;
    uint16_t seq;
    uint16_t len;
    uint8_t payload[BUNO_OUTBOX_MAX_PAYLOAD];
    uint8_t retries_left;
    uint32_t next_retry_ms;
} buno_outbox_entry_t;

typedef struct {
    buno_outbox_entry_t entries[BUNO_OUTBOX_CAPACITY];
    uint32_t enqueued;
    uint32_t acked;
    uint32_t nacked;
    uint32_t drops;
} buno_outbox_t;

typedef struct {
    uint8_t type;
    uint8_t flags;
    uint16_t seq;
    uint16_t len;
    const uint8_t *payload;
} buno_outbox_tx_t;

typedef bool (*buno_outbox_tx_fn)(void *ctx, const buno_outbox_tx_t *frame);

void buno_outbox_init(buno_outbox_t *ob);

/* Reserve a slot, copy payload, and transmit the initial ACK_REQ frame.
 * Returns false (and counts a drop) when full, too large, or payload invalid. */
bool buno_outbox_enqueue(buno_outbox_t *ob, uint8_t type, uint16_t seq,
                         const void *payload, uint16_t len, uint32_t now_ms,
                         buno_outbox_tx_fn tx, void *ctx);

/* Retransmit due entries with ACK_REQ|IS_RETRY (same seq, up to 3 retries),
 * then drop entries still unacknowledged at the following interval. */
bool buno_outbox_process(buno_outbox_t *ob, uint32_t now_ms,
                         buno_outbox_tx_fn tx, void *ctx);

/* Remove an entry on ACK/NACK. Returns true when a matching entry existed. */
bool buno_outbox_ack(buno_outbox_t *ob, uint16_t seq);
bool buno_outbox_nack(buno_outbox_t *ob, uint16_t seq);

/* Forget all pending entries (used on link loss/safe state). */
void buno_outbox_clear(buno_outbox_t *ob);

uint8_t buno_outbox_pending(const buno_outbox_t *ob);

#ifdef __cplusplus
}
#endif
