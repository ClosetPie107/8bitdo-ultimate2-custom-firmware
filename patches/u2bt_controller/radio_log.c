/* Bluetooth timing log, only in builds made with build.py --radio-log.
 *
 * Measures how often reports are sent over Bluetooth, how long they wait in the send queue and which
 * interval the host picked. Results stay in RAM and go out over USB in the wired Switch reports: read them
 * with tools/u2bt_radio_log.py. Writing them to flash made the controller switch itself off. */
#include "radio_log.h"

#define STOCK_QUEUE_FREE   ((uint32_t (*)(void))0x01025a79)
#define STOCK_QUEUE_SEND   ((int (*)(const uint8_t *, uint32_t))0x0101abf9)
#define STOCK_NEXT_EVENT   ((int (*)(void))0x010194c5)
#define STOCK_USB_ACTIVE   ((int (*)(void))0x01026acd)
#define STOCK_USB_SEND     ((int (*)(const uint8_t *, uint32_t))0x0101db91)

#define BT_CONN_STATE  (*(volatile uint8_t  *)0x0002018au)      /* 2 = connected */
#define CURRENT_MODE   (*(volatile uint8_t  *)0x000201beu)      /* 5 = 2.4G */
#define NOW_TICKS      (*(volatile uint32_t *)0x00020200u)
#define SYSTICK_RELOAD (*(volatile uint32_t *)0xE000E014u)
#define SYSTICK_LEFT   (*(volatile uint32_t *)0xE000E018u)
#define EVENT_BUF      (*(uint8_t *volatile *)0x00020ff4u)      /* ring: base, size, used, read position */
#define EVENT_SIZE     (*(volatile uint32_t *)0x00020ff8u)
#define EVENT_POS      (*(volatile uint32_t *)0x00021000u)

#define LOG_PART       32u                                      /* bytes of the log in one USB report */
#define QUEUE_NEEDED   0x356u                                   /* stock skips a report with less space free */
#define POLL_CYCLES    (200u * LOG_CYC_PER_US)

/* RAM above the stock data and the variables in elite.c, below the stack. */
#define S    (*(log_state_t *)0x00029500u)
#define KEEP (*(log_keep_t *)0x00029800u)

/* Division: the compiler asks for this function, and the stock image has one. */
uint32_t __aeabi_uidiv(uint32_t a, uint32_t b) { return ((uint32_t (*)(uint32_t, uint32_t))0x01018219)(a, b); }

extern int elite_boot_select(int n);
extern void stick_poll(void);
extern void bt_sniff_systick(uint32_t ms);

static void clock_now(void) {
    uint32_t tick, left;
    do {
        tick = NOW_TICKS;
        left = SYSTICK_LEFT;
    } while (tick != NOW_TICKS);
    if (!log_clock(&S, tick, left, SYSTICK_RELOAD))
        S.running = 0;
}

static int bt_connected(void) {
    return BT_CONN_STATE == 2u && CURRENT_MODE != 5u && !STOCK_USB_ACTIVE();
}

/* Keep the current window. */
static void finish(uint8_t cut) {
    log_record_t *r = &S.rec;
    uint32_t us = log_us(S.now - S.start);
    S.running = 0;
    if (us < LOG_MIN_US || KEEP.count >= LOG_RECORDS) return;
    r->magic = LOG_MAGIC;
    r->boot = KEEP.session;
    r->window = S.window++;
    r->mode = CURRENT_MODE;
    r->us = us;
    r->tick_cycles = S.reload + 1u;
    r->cut = cut;
    const uint32_t *from = (const uint32_t *)r;
    volatile uint32_t *to = (volatile uint32_t *)&KEEP.rec[KEEP.count];
    for (unsigned i = 0; i < sizeof *r / 4u; ++i) to[i] = from[i];
    ++KEEP.count;
}

/* Replaces elite_boot_select() in the boot init. */
int log_boot_select(int n) {
    uint8_t *p = (uint8_t *)&S;
    for (unsigned i = 0; i < sizeof S; ++i) p[i] = 0;
    if (KEEP.magic != LOG_MAGIC || KEEP.count > LOG_RECORDS) {
        KEEP.magic = LOG_MAGIC;
        KEEP.session = 0;
        KEEP.count = 0;
    }
    ++KEEP.session;
    return elite_boot_select(n);
}

/* Replaces the USB send (0x0101db90) call at 0x0102af4c, for wired Switch reports only. Puts part of the
 * log in the place of the motion data: "RL", part number, number of parts, 32 bytes. */
int log_usb_send(uint8_t *report, uint32_t len) {
    uint32_t parts = KEEP.count * (uint32_t)(sizeof(log_record_t) / LOG_PART);
    if (parts && !S.running) {
        uint8_t *out = report + 13;
        const uint8_t *from;
        if (S.chunk >= parts) S.chunk = 0;
        from = (const uint8_t *)KEEP.rec + S.chunk * LOG_PART;
        out[0] = 'R';
        out[1] = 'L';
        out[2] = S.chunk++;
        out[3] = (uint8_t)parts;
        for (unsigned i = 0; i < LOG_PART; ++i) out[4u + i] = from[i];
    }
    return STOCK_USB_SEND(report, len);
}

/* Replaces stick_poll(), called on every main loop pass. */
void log_poll(void) {
    stick_poll();
    clock_now();
    if (!bt_connected()) {
        if (S.running) finish(1);
        return;
    }
    if (KEEP.count >= LOG_RECORDS) return;
    if (!S.running) {
        log_start(&S);
        return;
    }
    if (S.n && S.now - S.polled >= POLL_CYCLES) {
        S.polled = S.now;
        log_queue(&S, STOCK_QUEUE_FREE());
    }
    if (S.now - S.start >= log_window_cycles(S.window))
        finish(0);
}

/* Replaces the free space check (0x01025a78) call at 0x01021e04 in the report task. */
uint32_t log_queue_free(void) {
    uint32_t freeb = STOCK_QUEUE_FREE();
    if (S.running) {
        clock_now();
        log_queue(&S, freeb);
        ++S.rec.checks;
        if (freeb < QUEUE_NEEDED) ++S.rec.blocked;
    }
    return freeb;
}

/* Replaces the queue write (0x0101abf8) call at 0x0103237e, used for all HID data over Bluetooth and 2.4G.
 * data[0] is the HIDP header, data[1] the report ID. */
int log_queue_send(const uint8_t *data, uint32_t len) {
    int r = STOCK_QUEUE_SEND(data, len);
    if (S.running) {
        clock_now();
        log_sent(&S, len, data[0] == 0xa1u && (data[1] == 0x30u || data[1] == 0x3fu || data[1] == 0x01u));
    }
    return r;
}

/* Replaces the call at 0x0101a236 that takes the next event from the Bluetooth core. */
int log_next_event(void) {
    uint32_t pos = EVENT_POS;       /* before: the call already removes some events from the buffer */
    int type = STOCK_NEXT_EVENT();
    if (type >= 0 && S.running) {
        uint32_t size = EVENT_SIZE;
        const uint8_t *buf = EVENT_BUF;
        uint8_t b[5];               /* length + the first 4 bytes */
        for (unsigned i = 0; i < 5u; ++i) {
            uint32_t p = pos + 2u + i;
            b[i] = buf[p >= size ? p - size : p];
        }
        log_event(&S, (uint8_t)type, b[0], b + 1);
    }
    return type;
}

/* From log_sniff_entry, which replaces bt_sniff_systick() at 0x0101a646. raw = the event data:
 * the interval in slots of 0.625 ms, 16 bits. ms is that interval rounded down. */
void log_sniff(uint32_t ms, const uint8_t *raw) {
    for (unsigned i = 0; i < 8u; ++i) S.rec.sniff[i] = raw[i];
    ++S.rec.sniff_events;
    bt_sniff_systick(ms);
}
