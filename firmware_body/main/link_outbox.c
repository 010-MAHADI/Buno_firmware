#include "link_outbox.h"

#include <string.h>

static void send_frame_cb(buno_outbox_t *ob, const buno_outbox_entry_t *entry,
                          uint8_t flags, buno_outbox_tx_fn tx, void *ctx,
                          bool *sent_out) {
    buno_outbox_tx_t frame = {
        .type = entry->type,
        .flags = flags,
        .seq = entry->seq,
        .len = entry->len,
        .payload = entry->payload,
    };
    bool sent = (tx != NULL) && tx(ctx, &frame);
    if (sent_out != NULL) {
        *sent_out = sent;
    }
    (void)ob;
}

void buno_outbox_init(buno_outbox_t *ob) {
    if (ob != NULL) {
        memset(ob, 0, sizeof(*ob));
    }
}

bool buno_outbox_enqueue(buno_outbox_t *ob, uint8_t type, uint16_t seq,
                         const void *payload, uint16_t len, uint32_t now_ms,
                         buno_outbox_tx_fn tx, void *ctx) {
    if (ob == NULL || len > BUNO_OUTBOX_MAX_PAYLOAD || (len > 0u && payload == NULL)) {
        if (ob != NULL) {
            ob->drops++;
        }
        return false;
    }

    buno_outbox_entry_t *slot = NULL;
    for (uint8_t i = 0; i < BUNO_OUTBOX_CAPACITY; ++i) {
        if (!ob->entries[i].used) {
            slot = &ob->entries[i];
            break;
        }
    }
    if (slot == NULL) {
        ob->drops++;
        return false;
    }

    memset(slot, 0, sizeof(*slot));
    slot->used = true;
    slot->type = type;
    slot->seq = seq;
    slot->len = len;
    if (len > 0u) {
        memcpy(slot->payload, payload, len);
    }
    slot->retries_left = BUNO_OUTBOX_MAX_RETRIES;
    slot->next_retry_ms = now_ms + BUNO_OUTBOX_RETRY_INTERVAL_MS;
    ob->enqueued++;

    bool sent = false;
    send_frame_cb(ob, slot, BUNO_FLAG_ACK_REQ, tx, ctx, &sent);
    return true;
}

bool buno_outbox_process(buno_outbox_t *ob, uint32_t now_ms,
                         buno_outbox_tx_fn tx, void *ctx) {
    if (ob == NULL) {
        return false;
    }
    bool changed = false;
    for (uint8_t i = 0; i < BUNO_OUTBOX_CAPACITY; ++i) {
        buno_outbox_entry_t *e = &ob->entries[i];
        if (!e->used) {
            continue;
        }
        if ((int32_t)(now_ms - e->next_retry_ms) < 0) {
            continue;
        }
        changed = true;
        if (e->retries_left == 0u) {
            e->used = false;
            ob->drops++;
            continue;
        }
        bool sent = false;
        send_frame_cb(ob, e, (uint8_t)(BUNO_FLAG_ACK_REQ | BUNO_FLAG_IS_RETRY),
                      tx, ctx, &sent);
        if (sent) {
            e->retries_left--;
            e->next_retry_ms = now_ms + BUNO_OUTBOX_RETRY_INTERVAL_MS;
        } else {
            /* TX was unavailable; try again at the next link tick. */
            e->next_retry_ms = now_ms + 33u;
        }
    }
    return changed;
}

bool buno_outbox_ack(buno_outbox_t *ob, uint16_t seq) {
    if (ob == NULL) {
        return false;
    }
    for (uint8_t i = 0; i < BUNO_OUTBOX_CAPACITY; ++i) {
        buno_outbox_entry_t *e = &ob->entries[i];
        if (e->used && e->seq == seq) {
            e->used = false;
            ob->acked++;
            return true;
        }
    }
    return false;
}

bool buno_outbox_nack(buno_outbox_t *ob, uint16_t seq) {
    if (ob == NULL) {
        return false;
    }
    for (uint8_t i = 0; i < BUNO_OUTBOX_CAPACITY; ++i) {
        buno_outbox_entry_t *e = &ob->entries[i];
        if (e->used && e->seq == seq) {
            e->used = false;
            ob->nacked++;
            return true;
        }
    }
    return false;
}

void buno_outbox_clear(buno_outbox_t *ob) {
    if (ob == NULL) {
        return;
    }
    for (uint8_t i = 0; i < BUNO_OUTBOX_CAPACITY; ++i) {
        ob->entries[i].used = false;
    }
}

uint8_t buno_outbox_pending(const buno_outbox_t *ob) {
    if (ob == NULL) {
        return 0;
    }
    uint8_t count = 0;
    for (uint8_t i = 0; i < BUNO_OUTBOX_CAPACITY; ++i) {
        if (ob->entries[i].used) {
            count++;
        }
    }
    return count;
}
