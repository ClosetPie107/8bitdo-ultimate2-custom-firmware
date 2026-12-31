/* Bluetooth timing log: record layout and the parts that also run in the host test.
 * tools/u2bt_radio_log.py reads the same layout. */
#ifndef RADIO_LOG_H
#define RADIO_LOG_H
#include <stdint.h>

#define LOG_MAGIC     0x31474C52u   /* "RLG1" */
#define LOG_RECORDS   16u
#define LOG_GAP_BINS  24u           /* 1 ms each, the last one also holds everything longer */
#define LOG_WAIT_BINS 16u
#define LOG_EVENTS    6u
#define LOG_PENDING   8u
#define LOG_MIN_US    3000000u      /* shorter windows are not kept */

typedef struct {
    uint8_t  type, len;             /* event from the Bluetooth core, 0 = unused */
    uint16_t count;
    uint8_t  data[4];               /* first bytes of the last one, only for short events */
} log_event_t;

typedef struct {                    /* 256 bytes */
    uint32_t magic;
    uint16_t boot;                  /* number of the recording, one per start-up */
    uint8_t  window;                /* number within this recording */
    uint8_t  mode;                  /* CURRENT_MODE: 0 Switch, 1 D-Input, 3 Xbox */
    uint32_t us;                    /* length of the window */
    uint32_t tick_cycles;           /* SysTick period at the end, 48 MHz cycles */
    uint8_t  sniff[8];              /* last interval event, as received */
    uint16_t sniff_events;          /* since start-up */
    uint16_t capacity;              /* size of the send queue in bytes */
    uint16_t checks;                /* times the report task looked at the queue */
    uint16_t blocked;               /* ... and skipped the report because it was too full */
    uint16_t reports;               /* reports put in the queue */
    uint16_t replies;               /* other Bluetooth data put in the queue */
    uint16_t max_used;              /* fullest queue seen, bytes */
    uint16_t waits;                 /* reports seen leaving the queue */
    uint32_t wait_us;               /* total time they waited */
    uint32_t max_gap_us;            /* longest time between two reports */
    uint32_t max_wait_us;
    uint16_t lost;                  /* reports the wait measurement had no room for */
    uint16_t report_len;
    uint16_t gap[LOG_GAP_BINS];     /* time between two reports entering the queue */
    uint16_t leave[LOG_GAP_BINS];   /* time between two reports leaving it */
    uint16_t wait[LOG_WAIT_BINS];
    log_event_t event[LOG_EVENTS];
    uint8_t  cut;                   /* 1 = the connection ended during this window */
    uint8_t  reserved[23];
} log_record_t;

_Static_assert(sizeof(log_record_t) == 256, "the reader expects this");

typedef struct {
    log_record_t rec;
    uint32_t now, last_tick, last_left, reload;     /* clock, in CPU cycles */
    uint32_t start, last_report, last_leave;
    uint32_t polled;
    uint32_t written;                               /* bytes put in the queue, ever */
    struct { uint32_t t, end; } pend[LOG_PENDING];
    uint8_t  head, n;
    uint8_t  running, have_report, have_leave;
    uint8_t  window;
    uint8_t  chunk;                                 /* next part to send over USB */
} log_state_t;

/* Finished windows. They stay in RAM until the power goes off, also when the controller restarts. */
typedef struct {
    uint32_t magic;
    uint16_t session;                               /* start-ups since the power came on */
    uint8_t  count;                                 /* finished windows */
    uint8_t  unused;
    log_record_t rec[LOG_RECORDS];
} log_keep_t;

#define LOG_CYC_PER_US 48u

static uint32_t log_us(uint32_t cycles) { return cycles / LOG_CYC_PER_US; }

static void log_count(uint16_t *bins, uint32_t n, uint32_t cycles) {
    uint32_t i = cycles / (1000u * LOG_CYC_PER_US);
    if (i >= n) i = n - 1u;
    if (bins[i] != 0xffffu) ++bins[i];
}

/* Advance the clock. left counts down to the next tick. After a change of the tick length the time in
 * between is unknown: returns 0, and the window has to start again. */
static int log_clock(log_state_t *s, uint32_t tick, uint32_t left, uint32_t reload) {
    int ok = reload == s->reload;
    if (ok)
        s->now += (tick - s->last_tick) * (reload + 1u) + s->last_left - left;
    s->last_tick = tick;
    s->last_left = left;
    s->reload = reload;
    return ok;
}

static void log_start(log_state_t *s) {
    uint8_t *p = (uint8_t *)&s->rec;
    uint8_t sniff[8];
    uint16_t events = s->rec.sniff_events, capacity = s->rec.capacity;
    for (unsigned i = 0; i < 8u; ++i) sniff[i] = s->rec.sniff[i];
    for (unsigned i = 0; i < sizeof s->rec; ++i) p[i] = 0;
    for (unsigned i = 0; i < 8u; ++i) s->rec.sniff[i] = sniff[i];
    s->rec.sniff_events = events;
    s->rec.capacity = capacity;
    s->start = s->now;
    s->n = 0;
    s->have_report = s->have_leave = 0;
    s->running = 1;
}

/* `freeb` = free bytes in the queue. Finds the reports that left it since the last call. */
static void log_queue(log_state_t *s, uint32_t freeb) {
    log_record_t *r = &s->rec;
    if (freeb > r->capacity) r->capacity = (uint16_t)freeb;
    uint32_t used = r->capacity - freeb;
    if (used > r->max_used) r->max_used = (uint16_t)used;
    while (s->n && used <= s->written - s->pend[s->head].end) {
        uint32_t w = s->now - s->pend[s->head].t;
        log_count(r->wait, LOG_WAIT_BINS, w);
        r->wait_us += log_us(w);
        if (log_us(w) > r->max_wait_us) r->max_wait_us = log_us(w);
        ++r->waits;
        if (s->have_leave) log_count(r->leave, LOG_GAP_BINS, s->now - s->last_leave);
        s->last_leave = s->now;
        s->have_leave = 1;
        s->head = (uint8_t)((s->head + 1u) % LOG_PENDING);
        --s->n;
    }
}

/* A packet of len bytes was put in the queue, after a 4-byte header. */
static void log_sent(log_state_t *s, uint32_t len, int is_report) {
    log_record_t *r = &s->rec;
    s->written += len + 4u;
    if (!is_report) {
        ++r->replies;
        return;
    }
    ++r->reports;
    r->report_len = (uint16_t)len;
    if (s->have_report) {
        uint32_t gap = s->now - s->last_report;
        log_count(r->gap, LOG_GAP_BINS, gap);
        if (log_us(gap) > r->max_gap_us) r->max_gap_us = log_us(gap);
    }
    s->last_report = s->now;
    s->have_report = 1;
    if (s->n == LOG_PENDING) {
        ++r->lost;
        return;
    }
    unsigned i = (s->head + s->n) % LOG_PENDING;
    s->pend[i].t = s->now;
    s->pend[i].end = s->written;
    ++s->n;
}

static void log_event(log_state_t *s, uint8_t type, uint8_t len, const uint8_t *data) {
    for (unsigned i = 0; i < LOG_EVENTS; ++i) {
        log_event_t *e = &s->rec.event[i];
        if (e->count && e->type != type) continue;
        e->type = type;
        e->len = len;
        if (e->count != 0xffffu) ++e->count;
        /* Longer events can hold addresses and pairing keys: do not keep those. */
        for (unsigned j = 0; j < 4u; ++j) e->data[j] = len <= 4u && j < len ? data[j] : 0u;
        return;
    }
}

/* Two short windows for the start of a connection, then 30 s each. */
static uint32_t log_window_cycles(uint8_t window) {
    return (window < 2u ? 10u : 30u) * 1000000u * LOG_CYC_PER_US;
}
#endif
