/* Host unit tests for U2BT 4-slot 3-mode Bluetooth state machine, BD_ADDR salting,
 * and shared Ultimate 2 34-byte D-Input payload packing. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define HOST_TEST 1
#include "elite.c"

static void stock_bdaddr_sim(uint8_t *buf, const uint8_t base6[6], int mode, int one_s) {
    /* Exact model of stock 0x0101f064 (with optional one-s 0x0101f0a2 +7 salt). */
    buf[0] = (uint8_t)(base6[0] ^ base6[5]);
    buf[1] = (uint8_t)(base6[1] ^ base6[4]);
    buf[2] = (uint8_t)(base6[2] ^ base6[3]);
    buf[3] = 0xD8u;
    buf[4] = 0x17u;
    buf[5] = 0xE4u;
    if (mode == 3) {
        buf[1] ^= (uint8_t)((uint8_t)(~buf[0]) + (one_s ? 7u : 1u));
        buf[2] ^= (uint8_t)((uint8_t)(~buf[0]) + 2u);
    } else if (mode == 0) {
        buf[0] ^= (uint8_t)(buf[1] + 5u);
        buf[1] ^= (uint8_t)(buf[2] + 6u);
    } else if (mode == 5) {
        buf[0] ^= (uint8_t)(buf[1] + 7u);
        buf[1] ^= (uint8_t)(buf[2] + 8u);
    }
    /* Mode 1 falls through in stock 0x0101f064 (un-salted base MAC). */
}

static void test_defaults_and_migration(void) {
    /* Fresh / stock flash -> defaults: Up=DInput(1), Down=Sw(2), Left=Xbox(3), Right=Sw(0), active=Right */
    uint16_t st = bt_decode_state(0xFFFFu);
    assert(st == BT_STATE_DEFAULT);
    assert(state_active(st) == SLOT_RIGHT);
    assert(state_flash_slot(st) == 0u);
    assert(state_bt_mode(st) == 0u);
    assert(slot_mode(st, SLOT_UP)    == SLOT_MODE_DINPUT);
    assert(slot_mode(st, SLOT_DOWN)  == SLOT_MODE_SW);
    assert(slot_mode(st, SLOT_LEFT)  == SLOT_MODE_XBOX);
    assert(slot_mode(st, SLOT_RIGHT) == SLOT_MODE_SW);

    /* Legacy v1 Switch tag (0xE253) -> Right (Switch, flash slot 0) */
    assert(bt_decode_state(0xE253u) == BT_STATE_DEFAULT);

    /* Legacy v1 Xbox tag (0xE258) -> Left (Xbox, flash slot 3) */
    st = bt_decode_state(0xE258u);
    assert(st == BT_STATE_MIGRATE_XBOX);
    assert(state_active(st) == SLOT_LEFT);
    assert(state_flash_slot(st) == 3u);
    assert(state_bt_mode(st) == 3u);
    assert(slot_mode(st, SLOT_LEFT) == SLOT_MODE_XBOX);

    /* Lossless v2 (0xE5xx) migration: Up=Sw(0), Down=Xbox(1), Left=Xbox(1), Right=Sw(0), active=Down */
    uint16_t v2_tag = (uint16_t)(0xE500u | (0x6u << 4) | (SLOT_DOWN << 2) | SLOT_RIGHT);
    st = bt_decode_state(v2_tag);
    assert((st & BT_STATE_V3_MASK) == BT_STATE_V3_MAGIC);
    assert(state_active(st) == SLOT_DOWN);
    assert(slot_mode(st, SLOT_UP)    == SLOT_MODE_SW);
    assert(slot_mode(st, SLOT_DOWN)  == SLOT_MODE_XBOX);
    assert(slot_mode(st, SLOT_LEFT)  == SLOT_MODE_XBOX);
    assert(slot_mode(st, SLOT_RIGHT) == SLOT_MODE_SW);
    assert(state_bt_mode(st) == 3u);

    /* Valid v3 tag round-trips verbatim */
    uint16_t custom = BT_STATE_PACK(
        MODES_PACK(SLOT_MODE_XBOX, SLOT_MODE_DINPUT, SLOT_MODE_SW, SLOT_MODE_DINPUT),
        SLOT_DOWN
    );
    assert(bt_decode_state(custom) == custom);
    assert(state_bt_mode(custom) == 1u);

    /* Reserved 2-bit mode value 3 is sanitized to Switch (0) on decode */
    uint16_t bad_v3 = BT_STATE_PACK(MODES_PACK(3u, SLOT_MODE_DINPUT, 3u, SLOT_MODE_XBOX), SLOT_UP);
    uint16_t clean = bt_decode_state(bad_v3);
    assert(slot_mode(clean, SLOT_UP)    == SLOT_MODE_SW);
    assert(slot_mode(clean, SLOT_DOWN)  == SLOT_MODE_DINPUT);
    assert(slot_mode(clean, SLOT_LEFT)  == SLOT_MODE_SW);
    assert(slot_mode(clean, SLOT_RIGHT) == SLOT_MODE_XBOX);
    assert(state_bt_mode(clean) == 0u);
}

static void test_recall_and_mode_jump(void) {
    int clr = -1;
    uint16_t st = BT_STATE_DEFAULT; /* Up=DInput, Down=Sw, Left=Xbox, Right=Sw; active=Right */

    /* Recalling already-active Right -> no-op */
    assert(bt_apply_chord(st, B_RIGHT, 0, &clr) == st);
    assert(clr == -1);

    /* Plain Y while already in Switch -> no-op */
    assert(bt_apply_chord(st, 0, B_Y, &clr) == st);
    assert(clr == -1);

    /* Plain B -> jumps to Up (D-Input, flash slot 1, BT mode 1) */
    st = bt_apply_chord(st, 0, B_B, &clr);
    assert(clr == -1);
    assert(state_active(st) == SLOT_UP);
    assert(state_flash_slot(st) == 1u);
    assert(state_bt_mode(st) == 1u);

    /* Plain B while already in D-Input -> no-op */
    assert(bt_apply_chord(st, 0, B_B, &clr) == st);
    assert(clr == -1);

    /* Plain X -> jumps to Left (Xbox, flash slot 3, BT mode 3) */
    st = bt_apply_chord(st, 0, B_X, &clr);
    assert(clr == -1);
    assert(state_active(st) == SLOT_LEFT);
    assert(state_flash_slot(st) == 3u);
    assert(state_bt_mode(st) == 3u);

    /* Plain Y -> jumps back to Right (preferred Switch slot, flash slot 0, BT mode 0) */
    st = bt_apply_chord(st, 0, B_Y, &clr);
    assert(clr == -1);
    assert(state_active(st) == SLOT_RIGHT);
    assert(state_flash_slot(st) == 0u);
    assert(state_bt_mode(st) == 0u);

    /* Home + Down -> recalls Down (Switch, flash slot 2) */
    st = bt_apply_chord(st, B_DOWN, 0, &clr);
    assert(clr == -1);
    assert(state_active(st) == SLOT_DOWN);
    assert(state_flash_slot(st) == 2u);
    assert(state_bt_mode(st) == 0u);
}

static void test_reassign_and_all_same_mode(void) {
    int clr = -1;
    uint16_t st = BT_STATE_DEFAULT; /* Up=DInput(1), Down=Sw(2), Left=Xbox(3), Right=Sw(0); active=Right */

    /* Reassign Down to D-Input (Home + Down + B): clears flash slot 2, activates Down */
    st = bt_apply_chord(st, B_DOWN, B_B, &clr);
    assert(clr == 2);
    assert(state_active(st) == SLOT_DOWN);
    assert(slot_mode(st, SLOT_DOWN) == SLOT_MODE_DINPUT);
    assert(state_bt_mode(st) == 1u);

    /* Assigning Down to D-Input again while active -> no-op, does NOT clear flash slot */
    assert(bt_apply_chord(st, B_DOWN, B_B, &clr) == st);
    assert(clr == -1);

    /* Reassign all 4 slots to Xbox */
    st = bt_apply_chord(st, B_UP,    B_X, &clr); assert(clr == 1);
    st = bt_apply_chord(st, B_DOWN,  B_X, &clr); assert(clr == 2);
    st = bt_apply_chord(st, B_RIGHT, B_X, &clr); assert(clr == 0);
    assert(slot_mode(st, SLOT_UP)    == SLOT_MODE_XBOX);
    assert(slot_mode(st, SLOT_DOWN)  == SLOT_MODE_XBOX);
    assert(slot_mode(st, SLOT_LEFT)  == SLOT_MODE_XBOX);
    assert(slot_mode(st, SLOT_RIGHT) == SLOT_MODE_XBOX);
    assert(state_active(st) == SLOT_RIGHT);

    /* Plain Home + B when NO slot is D-Input -> reassigns active slot (Right) to D-Input! */
    st = bt_apply_chord(st, 0, B_B, &clr);
    assert(clr == 0);
    assert(state_active(st) == SLOT_RIGHT);
    assert(slot_mode(st, SLOT_RIGHT) == SLOT_MODE_DINPUT);
    assert(state_bt_mode(st) == 1u);

    /* Plain Home + Y when NO slot is Switch -> reassigns active slot (Right) back to Switch! */
    st = bt_apply_chord(st, 0, B_Y, &clr);
    assert(clr == 0);
    assert(state_active(st) == SLOT_RIGHT);
    assert(slot_mode(st, SLOT_RIGHT) == SLOT_MODE_SW);
    assert(state_bt_mode(st) == 0u);

    /* Ambiguous chords (diagonal D-pad or multiple face buttons) -> ignored cleanly */
    assert(bt_apply_chord(st, B_UP | B_LEFT, 0, &clr) == st);
    assert(clr == -1);
    assert(bt_apply_chord(st, 0, B_X | B_Y, &clr) == st);
    assert(clr == -1);
    assert(bt_apply_chord(st, 0, B_B | B_X, &clr) == st);
    assert(clr == -1);
    assert(bt_apply_chord(st, 0, B_B | B_Y, &clr) == st);
    assert(clr == -1);
    /* Diagonal D-pad with single X: D-pad invalid, falls through to plain X */
    uint16_t st2 = bt_apply_chord(st, B_UP | B_LEFT, B_X, &clr);
    assert(state_active(st2) != SLOT_RIGHT);
    assert(slot_mode(st2, state_active(st2)) == SLOT_MODE_XBOX);
    assert(clr == -1);
}

static void test_bdaddr_uniqueness_and_preservation(void) {
    static const uint8_t bases[][6] = {
        { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 },
        { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 },
        { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
        { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06 },
        { 0xC9, 0xFA, 0xD6, 0x00, 0x00, 0x00 },
    };
    static const int bt_modes[3] = { 0, 1, 3 };

    for (unsigned b = 0; b < sizeof(bases) / sizeof(bases[0]); ++b) {
        for (int one_s = 0; one_s <= 1; ++one_s) {
            uint8_t addrs[13][6];
            unsigned n = 0;

            /* 4 flash slots x 3 BT modes (0=Sw, 1=DInput, 3=Xbox) + mode 5 (2.4G) = 13 addresses */
            for (unsigned m_idx = 0; m_idx < 3u; ++m_idx) {
                int mode = bt_modes[m_idx];
                for (uint8_t fslot = 0; fslot < 4u; ++fslot) {
                    stock_bdaddr_sim(addrs[n], bases[b], mode, one_s);
                    uint8_t stock_copy[6];
                    memcpy(stock_copy, addrs[n], 6);
                    bt_salt_bdaddr(addrs[n], mode, fslot);

                    /* OUI preserved */
                    assert(addrs[n][3] == 0xD8u && addrs[n][4] == 0x17u && addrs[n][5] == 0xE4u);

                    /* Existing Right/Switch (fslot 0, mode 0) & Left/Xbox (fslot 3, mode 3) preserved verbatim! */
                    if ((mode == 0 && fslot == 0u) || (mode == 3 && fslot == 3u))
                        assert(memcmp(addrs[n], stock_copy, 6) == 0);
                    else
                        assert(memcmp(addrs[n], stock_copy, 6) != 0);
                    n++;
                }
            }
            /* Mode 5 (2.4G) untouched */
            stock_bdaddr_sim(addrs[n], bases[b], 5, one_s);
            uint8_t m5_copy[6];
            memcpy(m5_copy, addrs[n], 6);
            bt_salt_bdaddr(addrs[n], 5, 1u);
            assert(memcmp(addrs[n], m5_copy, 6) == 0);
            n++;

            /* All 13 addresses (12 BT + 2.4G) must be pairwise distinct! */
            for (unsigned i = 0; i < n; ++i) {
                for (unsigned j = i + 1u; j < n; ++j) {
                    assert(memcmp(addrs[i], addrs[j], 6) != 0);
                }
            }
        }
    }
}

static void test_shared_dinput_34b_packer(void) {
    uint8_t wire[DINPUT_34B_BT_LEN];
    memset(wire, 0xCC, sizeof(wire));
    wire[0] = 0xA1u;
    wire[1] = DINPUT_34B_REPORT_ID;

    uint8_t imu[12];
    for (uint8_t i = 0; i < 12u; ++i)
        imu[i] = (uint8_t)(0x20u + i);

    uint32_t btn = B_UP | B_RIGHT | B_A | B_PR | B_PL | B_MINUS | B_HOME | B_L4 | B_R4;
    dinput_34b_pack_payload(wire + 2, btn, 0x44332211u, 0xBBu, 0xAAu, 0xD5u, imu);

    assert(wire[0] == 0xA1u && wire[1] == 0x01u);
    assert(wire[2] == 1u); /* Hat NE */
    assert(wire[3] == 0x11u && wire[4] == 0x22u && wire[5] == 0x33u && wire[6] == 0x44u);
    assert(wire[7] == 0xBBu && wire[8] == 0xAAu); /* RT, LT */
    assert(wire[9] == (0x01u | 0x04u | 0x20u));   /* A + PR + PL */
    assert(wire[10] == (0x04u | 0x10u));          /* SELECT + HOME */
    assert(wire[11] == (0x01u | 0x02u));          /* L4 + R4 */
    assert(wire[12] == 0u && wire[13] == 0u && wire[14] == 0u);
    assert(wire[15] == 0xD5u);                    /* Battery + charging */
    for (uint8_t i = 0; i < 12u; ++i)
        assert(wire[16u + i] == (uint8_t)(0x20u + i));
    for (uint8_t i = 28u; i < DINPUT_34B_BT_LEN; ++i)
        assert(wire[i] == 0u);

    /* NULL imu pointer leaves dst[14..25] untouched so controller can fill via STOCK_IMU_READ */
    memset(wire + 16, 0x77, 12);
    dinput_34b_pack_payload(wire + 2, 0u, 0x80808080u, 0u, 0u, 0x50u, NULL);
    assert(wire[2] == 8u); /* Neutral hat */
    for (uint8_t i = 0; i < 12u; ++i)
        assert(wire[16u + i] == 0x77u);

    /* Hair-trigger microswitch: B_ZL / B_ZR with low/zero Hall ADC snaps analog RT/LT to 255 */
    dinput_34b_pack_payload(wire + 2, 1u << 22, 0x80808080u, 0u, 0u, 0x50u, NULL);
    assert(wire[9] == 0u && wire[10] == 0x80u && wire[11] == 0u); /* Square -> button 16 only */
    dinput_34b_pack_payload(wire + 2, ~(1u << 22), 0x80808080u, 0u, 0u, 0x50u, NULL);
    assert(wire[9] == 0xffu && wire[10] == 0x7fu && wire[11] == 0x03u);
    dinput_34b_pack_payload(wire + 2, B_ZL, 0x80808080u, 0u, 0u, 0x50u, NULL);
    assert(wire[7] == 0u && wire[8] == 255u && (wire[10] & 0x03u) == 0x01u);
    dinput_34b_pack_payload(wire + 2, B_ZR, 0x80808080u, 10u, 20u, 0x50u, NULL);
    assert(wire[7] == 255u && wire[8] == 20u && (wire[10] & 0x03u) == 0x02u);
    /* Normal analog travel >= 31 is preserved smoothly even when B_ZL/B_ZR asserts */
    dinput_34b_pack_payload(wire + 2, B_ZL | B_ZR, 0x80808080u, 120u, 150u, 0x50u, NULL);
    assert(wire[7] == 120u && wire[8] == 150u && (wire[10] & 0x03u) == 0x03u);
}

static void test_wired_mode_switching_and_persistence(void) {
    uint16_t tag = 0x0000u;
    uint8_t probe = 0u;

    /* Blank / uninitialized / corrupt tags default to XInput (3) with Switch auto-probe (5). */
    assert(wired_decode_mode(0x0000u) == WIRED_MODE_XINPUT);
    assert(wired_decode_mode(0xFFFFu) == WIRED_MODE_XINPUT);
    assert(wired_decode_mode(0xA502u) == WIRED_MODE_XINPUT);
    assert(wired_decode_mode(0xA505u) == WIRED_MODE_XINPUT);

    /* Plain plug-in on fresh flash: XInput + auto-probe, does NOT dirty flash tag. */
    assert(wired_select_mode(0x0000u, 0u, &tag, &probe) == WIRED_MODE_XINPUT);
    assert(tag == 0x0000u && probe == 5u);

    /* Hold B -> D-Input (1), no auto-probe (1), persists 0xA501. */
    assert(wired_select_mode(0x0000u, B_B, &tag, &probe) == WIRED_MODE_DINPUT);
    assert(tag == 0xA501u && probe == 1u);

    /* Subsequent plain plug-in remembers D-Input without rewriting flash. */
    uint16_t saved = tag;
    assert(wired_select_mode(saved, 0u, &tag, &probe) == WIRED_MODE_DINPUT);
    assert(tag == saved && probe == 1u);

    /* Unrelated buttons (e.g. LB+RB, Home, D-pad) do NOT alter saved wired mode. */
    assert(wired_select_mode(saved, B_L | B_R | B_HOME | B_UP, &tag, &probe) == WIRED_MODE_DINPUT);
    assert(tag == saved && probe == 1u);

    /* Ambiguous multi-face-button holds (B+X, B+Y, X+Y) keep saved mode safely. */
    assert(wired_select_mode(saved, B_B | B_X, &tag, &probe) == WIRED_MODE_DINPUT);
    assert(tag == saved && probe == 1u);
    assert(wired_select_mode(saved, B_X | B_Y, &tag, &probe) == WIRED_MODE_DINPUT);
    assert(tag == saved && probe == 1u);

    /* Hold Y -> Switch Pro (0), no auto-probe (0), persists 0xA500. */
    assert(wired_select_mode(saved, B_Y, &tag, &probe) == WIRED_MODE_SW);
    assert(tag == 0xA500u && probe == 0u);
    saved = tag;
    assert(wired_select_mode(saved, 0u, &tag, &probe) == WIRED_MODE_SW);
    assert(tag == saved && probe == 0u);

    /* Hold X -> XInput (3), re-enables Switch auto-probe (5), persists 0xA503. */
    assert(wired_select_mode(saved, B_X, &tag, &probe) == WIRED_MODE_XINPUT);
    assert(tag == 0xA503u && probe == 5u);
    saved = tag;
    assert(wired_select_mode(saved, 0u, &tag, &probe) == WIRED_MODE_XINPUT);
    assert(tag == saved && probe == 5u);

    /* Analog->digital ZL/ZR synthesis gate: wired XInput must NOT synthesize
     * B_ZL/B_ZR from analog travel even when rear slider is in BT Switch/D-Input! */
    assert(wired_trigger_digital_enable(1, WIRED_MODE_XINPUT, 0u, 0u, 0u) == 0);
    assert(wired_trigger_digital_enable(1, WIRED_MODE_XINPUT, 1u, 0u, 0u) == 0);
    assert(wired_trigger_digital_enable(1, WIRED_MODE_XINPUT, 3u, 0u, 0u) == 0);
    assert(wired_trigger_digital_enable(1, WIRED_MODE_XINPUT, 5u, 0u, 0u) == 0);
    /* Wired Switch & wired D-Input DO synthesize digital ZL/ZR regardless of slider. */
    assert(wired_trigger_digital_enable(1, WIRED_MODE_SW,     5u, 0u, 3u) == 1);
    assert(wired_trigger_digital_enable(1, WIRED_MODE_DINPUT, 5u, 0u, 3u) == 1);
    /* Wireless modes preserve exact stock behavior. */
    assert(wired_trigger_digital_enable(0, WIRED_MODE_XINPUT, 0u, 2u, 0u) == 1);
    assert(wired_trigger_digital_enable(0, WIRED_MODE_XINPUT, 1u, 2u, 0u) == 1);
    assert(wired_trigger_digital_enable(0, WIRED_MODE_XINPUT, 3u, 2u, 0u) == 0);
    assert(wired_trigger_digital_enable(0, WIRED_MODE_XINPUT, 5u, 2u, 0u) == 1);
    assert(wired_trigger_digital_enable(0, WIRED_MODE_XINPUT, 5u, 2u, 3u) == 0);
}

#define CYC_PER_MS 48000u

/* Run `ticks` ticks of a main loop that takes `pass` cycles per pass and is busy for `busy` cycles at the
 * start of each tick. Checks every request and returns how many there were. */
static unsigned run_stick_requests(uint32_t period, uint32_t pass, uint32_t busy, unsigned ticks,
                                   uint32_t *sent) {
    unsigned total = 0u;
    for (uint32_t tick = 100u; tick < 100u + ticks; tick++) {
        unsigned n = 0u;
        uint32_t last = 0u;
        for (uint32_t t = busy; t < period; t += pass) {
            uint32_t left = period - t;
            if (!stick_request_due(tick, left, sent)) continue;
            assert(left <= STICK_REQ_FIRST);
            assert(left <= STICK_REQ_SECOND || (!n && left > STICK_REQ_LATE));
            last = left;
            n++;
        }
        assert(n == 1u || n == 2u);              /* never a tick without fresh stick data */
        if (pass < CYC_PER_MS / 10u && busy < period - STICK_REQ_SECOND)
            assert(last + pass >= STICK_REQ_SECOND);   /* on time */
        total += n;
    }
    return total;
}

static void test_stick_requests(void) {
    static const uint32_t period[] = {
        3u * CYC_PER_MS, 4u * CYC_PER_MS, 364800u, 8u * CYC_PER_MS, 10u * CYC_PER_MS,
    };
    uint32_t sent[2] = { 100u, 2u };             /* leftover RAM contents: costs one tick at most */
    assert(!stick_request_due(100u, 10u, sent) && stick_request_due(101u, 10u, sent));

    for (unsigned i = 0; i < sizeof(period) / sizeof(period[0]); i++) {
        uint32_t p = period[i];
        sent[0] = 0u;
        assert(run_stick_requests(p, 500u, 0u, 50u, sent) == 100u);
        sent[0] = 0u;                             /* busy until just before the late limit: both */
        assert(run_stick_requests(p, 500u, p - 70000u, 50u, sent) == 100u);
        sent[0] = 0u;                             /* busy until between the two: only the second, on time */
        assert(run_stick_requests(p, 500u, p - 60000u, 50u, sent) == 50u);
        sent[0] = 0u;                             /* busy past the second: one request */
        assert(run_stick_requests(p, 500u, p - 20000u, 50u, sent) == 50u);
        sent[0] = 0u;                             /* slow passes */
        assert(run_stick_requests(p, 30000u, 0u, 50u, sent) >= 50u);
    }
    /* The tick counter wraps, and a tick that arrives between the two register reads sends nothing. */
    sent[0] = 0xFFFFFFFFu; sent[1] = 2u;
    assert(stick_request_due(0u, 1000u, sent));
    assert(!stick_request_due(7u, 3u * CYC_PER_MS - 5u, sent));
}

static void test_stick_request_before_send(void) {
    uint32_t sent[2] = { 4u, 2u };
    assert(stick_request_before_send(5u, 81600u, sent));            /* wired: ask, a second one can follow */
    assert(!stick_request_before_send(5u, 81000u, sent));
    assert(!stick_request_due(5u, 70000u, sent) && stick_request_due(5u, 38000u, sent));
    assert(stick_request_before_send(6u, 60000u, sent));            /* after the lights: only this one */
    assert(!stick_request_due(6u, 30000u, sent));
    assert(!stick_request_before_send(7u, 130000u, sent));          /* 2.4G and Bluetooth: leave it for later */
    assert(stick_request_due(7u, 80000u, sent) && stick_request_due(7u, 38000u, sent));
}

static void test_next_report_tick(void) {
    assert(next_report_tick(100u, 100u) == 101u);           /* on time: next tick */
    assert(next_report_tick(100u, 101u) == 101u);           /* one tick missed: right away */
    assert(next_report_tick(100u, 102u) == 103u);           /* further behind: no burst of reports */
    assert(next_report_tick(3u, 500u) == 501u);
    assert(next_report_tick(0xFFFFFFFFu, 0u) == 0u);        /* tick counter wraps */
}

static void test_lights_skip_wait(void) {
    assert(lights_skip_wait(1, WIRED_MODE_DINPUT, 1u) && lights_skip_wait(1, WIRED_MODE_XINPUT, 5u));
    assert(!lights_skip_wait(1, WIRED_MODE_SW, 5u));
    assert(lights_skip_wait(0, WIRED_MODE_SW, 5u));         /* 2.4G */
    assert(!lights_skip_wait(0, WIRED_MODE_DINPUT, 0u));    /* Bluetooth: wait like stock */
    assert(!lights_skip_wait(0, WIRED_MODE_XINPUT, 1u) && !lights_skip_wait(0, WIRED_MODE_XINPUT, 3u));
}

static void test_xbox_axis(void) {
    /* 12-bit value and its own top 8 bits: every step counts, exact ends and centre */
    uint32_t last = 0, values = 0;
    for (uint32_t v = 0; v < 4096u; ++v) {
        uint32_t out = xbox_axis((uint8_t)(v >> 4), (uint16_t)v);
        assert(v == 0u || out >= last);
        values += v == 0u || out != last;
        assert(v == 0x7ffu || v == 0x800u ? out == 0x8000u : out >> 4 == v);
        last = out;
    }
    assert(values == 4095u && xbox_axis(0, 0) == 0u && last == 0xffffu);
    /* Sticks changed by stock: the same result as before from the 8 bits alone */
    for (uint32_t v = 0; v < 256u; ++v) {
        uint32_t out = xbox_axis((uint8_t)v, (uint16_t)((v ^ 0x40u) << 4));
        assert(out == (v == 0x7fu || v == 0x80u ? 0x8000u : v ? (v << 8 | 0xffu) : 0u));
    }
}

int main(void) {
    test_xbox_axis();
    test_lights_skip_wait();
    test_stick_request_before_send();
    test_next_report_tick();
    test_stick_requests();
    test_defaults_and_migration();
    test_recall_and_mode_jump();
    test_reassign_and_all_same_mode();
    test_bdaddr_uniqueness_and_preservation();
    test_shared_dinput_34b_packer();
    test_wired_mode_switching_and_persistence();
    printf("u2bt 4-slot + D-Input BT + wired USB unit tests: ALL PASSED\n");
    return 0;
}
