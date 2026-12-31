/* Host test for radio_log.h: cc -std=gnu11 -Wall -Wextra -Werror test_radio_log.c -o t && ./t */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "radio_log.h"

#define MS 48000u
static log_state_t s;

/* A queue of 1000 bytes, one report of 50 + 4 bytes every 8 ms, taken out 3 ms later. Starts just before
 * the 32-bit clock wraps. */
static void test_steady(void) {
    memset(&s, 0, sizeof s);
    s.now = 0xffffffffu - 100u * MS;
    log_start(&s);
    log_queue(&s, 1000);
    for (int i = 0; i < 100; ++i) {
        log_sent(&s, 50, 1);
        s.now += 2u * MS;
        log_queue(&s, 946);         /* still there */
        s.now += MS + 10u;
        log_queue(&s, 1000);
        s.now += 5u * MS;
    }
    assert(s.rec.reports == 100 && s.rec.waits == 100 && !s.rec.lost && !s.n);
    assert(s.rec.gap[8] == 99 && s.rec.leave[8] == 99 && s.rec.wait[3] == 100);
    assert(s.rec.max_used == 54 && s.rec.max_wait_us == 3000 && s.rec.wait_us == 300000);
    assert(s.rec.max_gap_us == 8000);
}

/* Two reports waiting: they leave one by one, and other data in between counts too. */
static void test_backlog(void) {
    memset(&s, 0, sizeof s);
    log_start(&s);
    log_queue(&s, 1000);
    log_sent(&s, 50, 1);
    log_sent(&s, 20, 0);
    log_sent(&s, 50, 1);
    s.now += MS;
    log_queue(&s, 1000 - 132);
    assert(s.rec.waits == 0);
    log_queue(&s, 1000 - 78);
    assert(s.rec.waits == 1 && s.rec.replies == 1);
    log_queue(&s, 1000 - 54);
    assert(s.rec.waits == 1);
    log_queue(&s, 1000);
    assert(s.rec.waits == 2 && s.rec.max_used == 132);
    for (unsigned i = 0; i < LOG_PENDING + 3u; ++i) log_sent(&s, 50, 1);
    assert(s.rec.lost == 3 && s.n == LOG_PENDING);
}

static void test_clock(void) {
    memset(&s, 0, sizeof s);
    assert(!log_clock(&s, 10, 100, 8u * MS - 1u));          /* first call: tick length not known yet */
    assert(log_clock(&s, 10, 40, 8u * MS - 1u) && s.now == 60);
    assert(log_clock(&s, 12, 90, 8u * MS - 1u) && s.now == 60 + 16u * MS - 50);
    assert(!log_clock(&s, 13, 5, 5u * MS - 1u));            /* tick length changed */
}

static void test_events(void) {
    static const uint8_t d[4] = { 1, 2, 3, 4 };
    memset(&s, 0, sizeof s);
    log_event(&s, 1, 30, d);
    log_event(&s, 1, 30, d);
    log_event(&s, 0xb8, 2, d);
    assert(s.rec.event[0].count == 2 && !s.rec.event[0].data[0]);   /* long events: no data kept */
    assert(s.rec.event[1].type == 0xb8 && s.rec.event[1].data[1] == 2 && !s.rec.event[1].data[2]);
    s.rec.sniff[0] = 12; s.rec.sniff_events = 1; s.rec.capacity = 1000;
    log_start(&s);
    assert(s.rec.sniff[0] == 12 && s.rec.sniff_events == 1 && s.rec.capacity == 1000 && !s.rec.event[0].count);
    assert(log_window_cycles(0) == 480000000u && log_window_cycles(2) == 1440000000u);
}

int main(void) {
    test_steady(); test_backlog(); test_clock(); test_events();
    puts("radio log tests passed");
    return 0;
}
