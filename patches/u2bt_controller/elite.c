/* Multi-mode Bluetooth Classic personalities (Switch, D-Input + 6-axis gyro
 * 2dc8:6012, and Xbox One S 045e:02fd / Elite Series 2 045e:0b05) + 4 universal
 * Bluetooth device slots for the 8BitDo Ultimate 2 Bluetooth controller
 * (type 97, stock v2.02).
 *
 * The stock image carries two dormant Bluetooth Classic modes alongside Switch
 * (mode 0):
 *   - mode 1 ("GAMEPAD_J_M"): legacy D-Input report 3 (13 bytes, broken SDP
 *     length) + Report 5 rumble. Upgraded here to the Ultimate 2 34-byte
 *     D-Input report (Report ID 0x01, 24 buttons incl. L4/R4/PL/PR, battery,
 *     12-byte 6-axis IMU) with PnP 2dc8:6012, fixed SDP, and continuous PWM
 *     Report 5 rumble on both Interrupt OUT (0xa2) and Control SET_REPORT (0x52).
 *   - mode 3 ("XINPUT_M"): Xbox One S / Elite Series 2 with 16-byte or 39-byte
 *     report + Windows LMP/Sniff stability fix.
 *
 * 4 universal Bluetooth slots bound to the D-pad directions:
 *   logical slot 0 = Up    -> flash slot 1 (default: D-Input)
 *   logical slot 1 = Down  -> flash slot 2 (default: Switch)
 *   logical slot 2 = Left  -> flash slot 3 (default: Xbox, preserves stock mode-3 slot/MAC)
 *   logical slot 3 = Right -> flash slot 0 (default: Switch, preserves Switch/Switch 2 wake)
 *
 * Persisted in the unused trailing 4 bytes (+0x9c..+0x9f, RAM 0x000250f4..f7,
 * flash 0x0107d09c..9f) of the stock 160-byte user-settings struct at 0x0107d000,
 * flushed by stock's own 0x01030f7c:
 *   +0x9c..+0x9d (RAM 0x000250f4): remembered wired USB mode (0xA500/0xA501/0xA503)
 *   +0x9e..+0x9f (RAM 0x000250f6): v3 4-slot BT state (migrates v2 0xE5xx / v1 0xE258)
 */
#include <stdint.h>
#include "../u2bt_common/dinput_34b.h"

/* Stock button word bits (from the D-Input report-3 builder 0x01022bc0). */
#define B_PLUS   (1u << 0)
#define B_L3     (1u << 1)
#define B_R3     (1u << 2)
#define B_MINUS  (1u << 3)
#define B_X      (1u << 4)
#define B_Y      (1u << 5)
#define B_RIGHT  (1u << 6)
#define B_LEFT   (1u << 7)
#define B_DOWN   (1u << 8)
#define B_UP     (1u << 9)
#define B_DPAD   (0xfu << 6)
#define B_L      (1u << 10)
#define B_R      (1u << 11)
#define B_B      (1u << 12)
#define B_A      (1u << 13)
#define B_ZL     (1u << 14)
#define B_ZR     (1u << 15)
#define B_HOME   (1u << 17)
#define B_L4     (1u << 21)
#define B_PL     (1u << 25)   /* verified on hardware 2026-11-29 */
#define B_PR     (1u << 26)
#define B_R4     (1u << 30)

#define B_MODE_BTNS (B_B | B_X | B_Y)

/* Per-slot 2-bit mode values (stored in v3 16-bit state word). */
#define SLOT_MODE_SW     0u   /* Switch / Switch 2 (CURRENT_MODE = 0, chord Y) */
#define SLOT_MODE_DINPUT 1u   /* D-Input + gyro    (CURRENT_MODE = 1, chord B) */
#define SLOT_MODE_XBOX   2u   /* Xbox One S / El2  (CURRENT_MODE = 3, chord X) */

/* v3 4-slot, 3-mode state encoding in 16 bits at flash 0x0107d09e (RAM 0x000250f6):
 *   [15:10] magic      = 0xD800 (6-bit tag: 0b110110, mask 0xFC00)
 *   [9:2]   slot_modes = 4 x 2-bit modes (bits [2*i+3 : 2*i+2] for slot i)
 *   [1:0]   active     = active logical slot (0:Up, 1:Down, 2:Left, 3:Right)
 *
 * Factory default: Up=D-Input(1), Down=Switch(0), Left=Xbox(2), Right=Switch(0),
 *   active = 3 (Right) -> modes_8b = 0x21. */
#define BT_STATE_V3_MASK     0xFC00u
#define BT_STATE_V3_MAGIC    0xD800u
#define BT_STATE_V2_MASK     0xFF00u
#define BT_STATE_V2_MAGIC    0xE500u  /* v2 4-slot Switch/Xbox tag -> lossless migrate */
#define BT_LEGACY_XBOX_TAG   0xE258u  /* v1 single-mode tag -> migrate to Left (Xbox) */

#define SLOT_UP     0u
#define SLOT_DOWN   1u
#define SLOT_LEFT   2u
#define SLOT_RIGHT  3u

#define MODES_PACK(m0, m1, m2, m3) \
    ((uint8_t)(((m0) & 3u) | (((m1) & 3u) << 2) | (((m2) & 3u) << 4) | (((m3) & 3u) << 6)))
#define DEFAULT_SLOT_MODES \
    MODES_PACK(SLOT_MODE_DINPUT, SLOT_MODE_SW, SLOT_MODE_XBOX, SLOT_MODE_SW)

#define BT_STATE_PACK(modes8, act) \
    ((uint16_t)(BT_STATE_V3_MAGIC | (((uint16_t)(modes8) & 0xFFu) << 2) | ((uint16_t)(act) & 0x3u)))
#define BT_STATE_DEFAULT      BT_STATE_PACK(DEFAULT_SLOT_MODES, SLOT_RIGHT)
#define BT_STATE_MIGRATE_XBOX BT_STATE_PACK(DEFAULT_SLOT_MODES, SLOT_LEFT)

/* Logical slot -> 28-byte flash slot index in 0x0107e000 (slot 5 is 2.4G dongle). */
static const uint8_t SLOT_TO_FLASH[4] = { 1u, 2u, 3u, 0u };

static inline uint8_t state_modes(uint16_t st)  { return (uint8_t)((st >> 2) & 0xFFu); }
static inline uint8_t state_active(uint16_t st) { return (uint8_t)(st & 0x3u); }
static inline uint8_t slot_mode(uint16_t st, uint8_t slot) {
    uint8_t m = (uint8_t)((state_modes(st) >> ((slot & 3u) * 2u)) & 3u);
    return (m > SLOT_MODE_XBOX) ? SLOT_MODE_SW : m;
}
static inline uint8_t slot_mode_to_bt_mode(uint8_t sm) {
    if (sm == SLOT_MODE_DINPUT) return 1u;
    if (sm == SLOT_MODE_XBOX)   return 3u;
    return 0u;
}
static inline uint8_t state_bt_mode(uint16_t st) {
    return slot_mode_to_bt_mode(slot_mode(st, state_active(st)));
}
static inline uint8_t state_flash_slot(uint16_t st) {
    return SLOT_TO_FLASH[state_active(st)];
}
static inline uint8_t modes_set(uint8_t modes8, uint8_t slot, uint8_t m) {
    uint8_t shift = (uint8_t)((slot & 3u) * 2u);
    return (uint8_t)((modes8 & ~(3u << shift)) | ((m & 3u) << shift));
}

static uint16_t bt_decode_state(uint16_t raw_tag) {
    if ((raw_tag & BT_STATE_V3_MASK) == BT_STATE_V3_MAGIC) {
        uint8_t modes = state_modes(raw_tag);
        for (uint8_t i = 0u; i < 4u; ++i) {
            if (((modes >> (i * 2u)) & 3u) > SLOT_MODE_XBOX)
                modes = modes_set(modes, i, SLOT_MODE_SW);
        }
        return BT_STATE_PACK(modes, state_active(raw_tag));
    }
    if ((raw_tag & BT_STATE_V2_MASK) == BT_STATE_V2_MAGIC) {
        /* Lossless v2 -> v3 migration: preserve every slot's Switch/Xbox mode & active slot. */
        uint8_t v2_modes = (uint8_t)((raw_tag >> 4) & 0xFu);
        uint8_t v2_act   = (uint8_t)((raw_tag >> 2) & 0x3u);
        uint8_t modes = 0u;
        for (uint8_t i = 0u; i < 4u; ++i) {
            uint8_t m = ((v2_modes >> i) & 1u) ? SLOT_MODE_XBOX : SLOT_MODE_SW;
            modes = modes_set(modes, i, m);
        }
        return BT_STATE_PACK(modes, v2_act);
    }
    if (raw_tag == BT_LEGACY_XBOX_TAG)
        return BT_STATE_MIGRATE_XBOX;
    return BT_STATE_DEFAULT;
}

static int bt_dpad_to_slot(uint32_t dpad) {
    switch (dpad & B_DPAD) {
    case B_UP:    return (int)SLOT_UP;
    case B_DOWN:  return (int)SLOT_DOWN;
    case B_LEFT:  return (int)SLOT_LEFT;
    case B_RIGHT: return (int)SLOT_RIGHT;
    default:      return -1;
    }
}

static int bt_btn_to_mode(uint32_t bxy) {
    switch (bxy & B_MODE_BTNS) {
    case B_Y: return (int)SLOT_MODE_SW;
    case B_B: return (int)SLOT_MODE_DINPUT;
    case B_X: return (int)SLOT_MODE_XBOX;
    default:  return -1;
    }
}

/* Pure state transition for a boot-window chord (unit-tested on host).
 *   dpad: single cardinal bit (B_UP/B_DOWN/B_LEFT/B_RIGHT) or 0.
 *   bxy:  single mode button bit (B_Y Switch, B_B D-Input, B_X Xbox) or 0.
 * Writes the flash slot index to wipe (0..3) into *clear_fslot_out if a slot's
 * mode changed, or -1 if no pairing needs clearing.
 * Returns the updated v3 0xD8xx..0xDBxx state word (equal to `st` if no-op). */
static uint16_t bt_apply_chord(uint16_t st, uint32_t dpad, uint32_t bxy, int *clear_fslot_out) {
    *clear_fslot_out = -1;
    int req_slot = bt_dpad_to_slot(dpad);
    int req_mode = bt_btn_to_mode(bxy);

    if (req_slot < 0 && req_mode < 0)
        return st;

    uint8_t modes = state_modes(st);
    uint8_t cur   = state_active(st);
    uint8_t cur_mode = slot_mode(st, cur);

    if (req_slot >= 0) {
        uint8_t s = (uint8_t)req_slot;
        uint8_t old_mode = slot_mode(st, s);
        uint8_t new_mode = (req_mode >= 0) ? (uint8_t)req_mode : old_mode;

        if (new_mode != old_mode) {
            modes = modes_set(modes, s, new_mode);
            *clear_fslot_out = (int)SLOT_TO_FLASH[s];
        } else if (s == cur) {
            return st;
        }
        return BT_STATE_PACK(modes, s);
    }

    /* Mode button only (B, X, or Y without D-pad). */
    if ((uint8_t)req_mode == cur_mode)
        return st;

    /* Preference order matches factory defaults:
     *   Switch  (0) -> Right, Down, Up, Left
     *   D-Input (1) -> Up, Down, Left, Right
     *   Xbox    (2) -> Left, Down, Up, Right */
    static const uint8_t PREF[3][4] = {
        { SLOT_RIGHT, SLOT_DOWN, SLOT_UP,   SLOT_LEFT  },
        { SLOT_UP,    SLOT_DOWN, SLOT_LEFT, SLOT_RIGHT },
        { SLOT_LEFT,  SLOT_DOWN, SLOT_UP,   SLOT_RIGHT },
    };
    const uint8_t *pref = PREF[req_mode];
    for (unsigned i = 0u; i < 4u; ++i) {
        if (slot_mode(st, pref[i]) == (uint8_t)req_mode)
            return BT_STATE_PACK(modes, pref[i]);
    }

    /* No slot currently has req_mode: reassign active slot. */
    modes = modes_set(modes, cur, (uint8_t)req_mode);
    *clear_fslot_out = (int)SLOT_TO_FLASH[cur];
    return BT_STATE_PACK(modes, cur);
}

/* Mix active flash slot into the low 3 bytes of the 6-byte little-endian
 * BD_ADDR (keeping bytes 3..5 = 8BitDo OUI E4:17:D8).
 * Leaves Right/Switch (fslot 0, mode 0) and Left/Xbox (fslot 3, mode 3)
 * unchanged so existing pairings stay valid across upgrades. */
static void bt_salt_bdaddr(uint8_t *buf, int mode, uint8_t fslot) {
    if (mode == 1) {
        /* STOCK_GET_BDADDR leaves mode 1 un-salted (base chip MAC); apply a
         * nonzero per-slot salt so all 4 D-Input slots stay distinct from
         * Switch (0), Xbox (3), and 2.4G (5). */
        uint8_t s = (uint8_t)((fslot & 3u) + 1u);
        buf[0] ^= (uint8_t)(s * 0x25u);
        buf[1] ^= (uint8_t)(s * 0x29u);
        buf[2] ^= (uint8_t)(0xA0u | (uint8_t)(s << 3));
        return;
    }
    if (mode != 0 && mode != 3)
        return;
    uint8_t s = (mode == 0) ? (fslot & 3u) : (uint8_t)(3u - (fslot & 3u));
    if (s == 0u)
        return;
    buf[0] ^= (uint8_t)(s * 0x11u);
    buf[1] ^= (uint8_t)(s * 0x13u);
    buf[2] ^= (uint8_t)(s << (mode == 0 ? 2u : 4u));
}

/* ============================================================================
 * Wired USB mode switching & persistence (Hold B/X/Y while plugging in USB)
 *   Hold B -> D-Input + 6-axis gyro + rumble (2dc8:6012, 3 ms / 333 Hz nominal)
 *   Hold X -> XInput (2dc8:310b, 3 ms / 333 Hz nominal, with Switch auto-probe)
 *   Hold Y -> Switch Pro (057e:2009, 125 Hz / 8 ms, immediate)
 *   None   -> remembered last wired mode (defaults to XInput + Switch auto-probe)
 * ============================================================================ */
#define WIRED_TAG_MASK    0xFF00u
#define WIRED_TAG_MAGIC   0xA500u
#define WIRED_MODE_SW     0u
#define WIRED_MODE_DINPUT 1u
#define WIRED_MODE_XINPUT 3u
#define WIRED_TAG_PACK(m) ((uint16_t)(WIRED_TAG_MAGIC | ((uint16_t)(m) & 0xFFu)))

static uint8_t wired_decode_mode(uint16_t raw_tag) {
    if ((raw_tag & WIRED_TAG_MASK) == WIRED_TAG_MAGIC) {
        uint8_t m = (uint8_t)(raw_tag & 0xFFu);
        if (m == WIRED_MODE_SW || m == WIRED_MODE_DINPUT || m == WIRED_MODE_XINPUT)
            return m;
    }
    return WIRED_MODE_XINPUT;
}

static int wired_btn_to_mode(uint32_t btns) {
    switch (btns & B_MODE_BTNS) {
    case B_B: return (int)WIRED_MODE_DINPUT;
    case B_X: return (int)WIRED_MODE_XINPUT;
    case B_Y: return (int)WIRED_MODE_SW;
    default:  return -1;
    }
}

static uint8_t wired_select_mode(uint16_t saved_tag, uint32_t btns,
                                 uint16_t *new_tag_out, uint8_t *probe_out) {
    int req = wired_btn_to_mode(btns);
    uint8_t mode;
    if (req >= 0) {
        mode = (uint8_t)req;
        *new_tag_out = WIRED_TAG_PACK(mode);
    } else {
        mode = wired_decode_mode(saved_tag);
        *new_tag_out = saved_tag;
    }
    /* Stock auto-probes XInput (1 s) <-> Switch (3 s) when 0x000201bf == 5;
     * explicit Switch (0) or D-Input (1) disables auto-probe. */
    *probe_out = (mode == WIRED_MODE_XINPUT) ? 5u : mode;
    return mode;
}

/* The stick chip answers a request with the average of all samples since the previous one. Stock asks
 * at the start of each tick and sends the answer at the next, so a stick move reaches the host about two
 * ticks later than a button. Ask twice at the end of the tick instead: the first request only restarts
 * the average, the answer to the second one is ready just before the report is built.
 * An exchange takes ~0.4 ms, during which the stick chip does not sample. */
#define STICK_REQ_FIRST  81600u     /* 1.7 ms before the next tick, in 48 MHz cycles */
#define STICK_REQ_LATE   62400u     /* 1.3 ms: from here on, a restart leaves too little to average */
#define STICK_REQ_SECOND 38400u     /* 0.8 ms */
#define STICK_REQ_SEND   124800u    /* 2.6 ms: STICK_REQ_FIRST + the time it takes to send a wired report */

/* Called on every main loop pass: send a request now? `left` = cycles until the next tick,
 * sent[0] = tick of the last request, sent[1] = requests sent in that tick. */
static int stick_request_due(uint32_t tick, uint32_t left, volatile uint32_t *sent) {
    uint32_t n = sent[0] == tick ? sent[1] : 0u;
    if (left <= STICK_REQ_SECOND ? n == 2u
                                 : (n || left > STICK_REQ_FIRST || left <= STICK_REQ_LATE))
        return 0;
    sent[0] = tick;
    sent[1] = left <= STICK_REQ_SECOND ? 2u : 1u;
    return 1;
}

/* Called once per report, just before it is sent: ask now? A wired report often ends less than 0.8 ms
 * before the next tick. The answer to a request after that is too late, and the next report repeats the
 * old sticks. With longer ticks there is enough time left, so stick_request_due() does it. */
static int stick_request_before_send(uint32_t tick, uint32_t left, volatile uint32_t *sent) {
    if ((sent[0] == tick && sent[1]) || left > STICK_REQ_SEND)
        return 0;
    sent[0] = tick;
    sent[1] = left > STICK_REQ_LATE ? 1u : 2u;     /* 2: too late for a second one */
    return 1;
}

/* Tick for the next report. Stock plans it from the end of the current one, so a report that runs past a
 * tick skips a whole period. Keep the original plan when only one tick was missed, and send right away. */
static uint32_t next_report_tick(uint32_t planned, uint32_t now) {
    return now - planned == 1u ? now : now + 1u;
}

/* Decide whether analog trigger > 85 should synthesize digital B_ZL/B_ZR.
 * Stock checked CURRENT_MODE before USB_MODE, which caused wired XInput (3)
 * launched from a BT Switch/D-Input slot (CURRENT_MODE 0/1) to synthesize
 * B_ZL/B_ZR at ~33% travel and snap XInput triggers to 255 early. */
static int wired_trigger_digital_enable(int usb_active, uint8_t usb_mode,
                                        uint8_t cur_mode, uint8_t bt_conn, uint8_t rad_mode) {
    if (usb_active)
        return (usb_mode == WIRED_MODE_SW || usb_mode == WIRED_MODE_DINPUT);
    if (cur_mode == 0u || cur_mode == 1u)
        return 1;
    if (bt_conn == 2u && cur_mode == 5u && rad_mode == 0u)
        return 1;
    return 0;
}

/* Skip the 0.9 ms wait for the light transfer? Only ticks of 3 ms (wired) and 4 ms (2.4G) are too short
 * for it. */
static int lights_skip_wait(int usb_active, uint8_t usb_mode, uint8_t cur_mode) {
    if (usb_active)
        return usb_mode == WIRED_MODE_DINPUT || usb_mode == WIRED_MODE_XINPUT;
    return cur_mode == 5u;
}

/* One axis for the Xbox report, 16 bits. fine is the stock 12-bit value. v8 are its top 8 bits, unless
 * stock changed the sticks for this report (a stick used as a button, for example): then only v8 counts.
 * The centre (0x7ff or 0x800) becomes 0x8000. The stock mode-3 builder used only v8, in the same way. */
static uint16_t xbox_axis(uint8_t v8, uint16_t fine) {
    if ((fine >> 4) != v8) {
        if (v8 == 0x7fu || v8 == 0x80u) return 0x8000u;
        return v8 ? (uint16_t)((v8 << 8) | 0xffu) : 0u;
    }
    if (fine == 0x7ffu || fine == 0x800u) return 0x8000u;
    return fine ? (uint16_t)((fine << 4) | 0xfu) : 0u;
}

#ifndef HOST_TEST

/* Stock v2.02 functions (Thumb addresses, bit 0 set). */
#define STOCK_SELECT             ((int (*)(int))0x0101f23d)       /* slider -> mode, debounced */
#define STOCK_POSITIONAL         ((int (*)(void))0x01026559)      /* A/B X/Y swap flag */
#define STOCK_CFG_WORD           ((uint32_t (*)(void))0x0101fac5) /* bits 14/15: digital triggers */
#define STOCK_GPIO_IN            ((int (*)(int, uint32_t))0x0101e255)
#define STOCK_GET_BDADDR         ((void (*)(uint8_t *, int))0x0101f065)
#define STOCK_BATT_PCT           ((uint8_t (*)(void))0x0101efc1)
#define STOCK_IS_CHARGING        ((int (*)(void))0x01026b03)
#define STOCK_IMU_READ           ((int (*)(void *))0x0101f46d)    /* 12-byte 6-axis raw IMU */
#define STOCK_SET_SDP            ((int (*)(const void *, uint32_t))0x0101ad05)
#define STOCK_MODE15_HID_RX      ((void (*)(uint8_t *, uint16_t, uint32_t))0x0101d4c9)
#define STOCK_CTRL_HID_RX        ((void (*)(uint8_t *, uint16_t, uint32_t))0x01024db5)
#define STOCK_MOTOR_DIRECT       ((void (*)(uint32_t, uint32_t, uint32_t, uint32_t))0x0102f255)
#define STOCK_FLASH_READ         ((int (*)(uint32_t, void *, uint32_t))0x01032a4d)
#define STOCK_WRITE_PAIRING_SLOT ((int (*)(const void *, int))0x010290f9)
#define STOCK_READ_SW2_WAKE      ((int (*)(void *))0x0101fb3d)
#define STOCK_CHECK_SW2_WAKE     ((void (*)(const void *))0x01029985)
#define STOCK_CLEAR_SW2_WAKE     ((void (*)(void))0x0101c7c5)
#define STOCK_SAVE_SW2_WAKE      ((void (*)(const void *, const void *, uint32_t))0x01029aa5)
#define STOCK_MS_TO_TICKS        ((uint32_t (*)(uint32_t))0x010301ed)
#define STOCK_REBOOT_MODE        ((void (*)(int))0x0101c075)
#define STOCK_RAW_BTNS           ((uint32_t (*)(void))0x01028761)
#define STOCK_SET_USB_MODE       ((void (*)(uint8_t))0x0102a7a9)
#define STOCK_GET_USB_MODE       ((uint8_t (*)(void))0x0101fb19)
#define STOCK_USB_ENUMERATED     ((uint8_t (*)(void))0x0101fb0d)
#define STOCK_USB_ACTIVE         ((int (*)(void))0x01026acd)
#define STOCK_GET_RAD_MODE       ((uint8_t (*)(void))0x0101fb81)
#define STOCK_SET_PROBE_MODE     ((void (*)(uint8_t))0x0102a375)
#define STOCK_USB_CONNECT        ((int (*)(void))0x01024469)
#define STOCK_USB_DISCONNECT     ((void (*)(void))0x0102447d)
#define STOCK_USB_CONNECTED      ((void (*)(void))0x01024245)
#define STOCK_USB_UNPLUG_RESET   ((void (*)(void))0x0102e529)
#define STOCK_SET_SYSTICK_MS     ((void (*)(uint32_t))0x0101fd95)
#define STOCK_SYSTICK_CONFIG     ((void (*)(uint32_t))0x0102b95d)
#define STOCK_SAVE_SETTINGS      ((void (*)(void))0x01030f7d)
#define STOCK_VENDOR_OUT         ((void (*)(uint32_t, uint32_t, uint8_t *, uint32_t))0x0102e935)
#define STOCK_USB_EP_READY_SET   ((void (*)(void))0x0101d6e5)
#define STOCK_XINPUT_POST_CONN   ((void (*)(void))0x0102602d)
#define STOCK_STICK_POLL         ((void (*)(void))0x010241d5)     /* handles stick chip replies */
#define STOCK_STICK_REQUEST      ((void (*)(void))0x0101f2b1)
#define STOCK_STICK_TAKE         ((void (*)(void))0x0102df9d)     /* use the last reply for this report */
#define STOCK_REPORT_SEND        ((void (*)(uint32_t, uint32_t, uint32_t))0x01026d8d)
#define STOCK_SET_TIMER          ((void (*)(uint32_t *, uint32_t))0x010302e1)
#define STOCK_UART_WAITING       ((uint32_t (*)(uint32_t))0x0102c205)

/* Stock RAM. */
#define BUTTONS           (*(volatile uint32_t *)0x0002016cu)
#define USB_STATE         (*(volatile uint8_t  *)0x00020189u)
#define BT_CONN_STATE     (*(volatile uint8_t  *)0x0002018au)
#define CURRENT_MODE      (*(volatile uint8_t  *)0x000201beu)
#define NOW_TICKS         (*(volatile uint32_t *)0x00020200u)      /* stock tick (0x0101faac) */
#define TIMER_TICKS       (*(volatile uint32_t *)0x000205b8u)      /* tick counter of the timer list */
#define STICKS_12BIT      ((volatile uint16_t *)0x00024f00u)       /* LX, LY, RX, RY; from 0x01026c30 */
#define SETTINGS_DIRTY    (*(volatile uint8_t  *)0x00020218u)
#define LAST_BTNS         (*(volatile uint32_t *)0x00020268u)      /* guide-change tracking */
#define SYSTICK_MS_RAM    (*(volatile uint8_t  *)0x000202c5u)      /* current SysTick period (ms) */
#define WIRED_MODE_TAG_RAM (*(volatile uint16_t *)0x000250f4u)     /* +0x9c in 160B settings */
#define BT_MODE_TAG_RAM   (*(volatile uint16_t *)0x000250f6u)      /* +0x9e in 160B settings */

#define BT_MODE_FLASH_WORD 0x0107d09cu                            /* upper 16 bits = 0x0107d09e */
#define SLIDER_AT_BT()     (!STOCK_GPIO_IN(2, 0x200))
#define USB_VBUS_RAW()     (STOCK_GPIO_IN(0, 2) != 0)

/* Patch RAM above the stock ZI end (0x29344), far below the stack top 0x2ff00.
 * Not initialized by the C runtime; elite_boot_select sets it on every boot. */
#define BT_MODE_VAR   (*(volatile uint32_t *)0x00029400u)         /* 0xB7000000 | mode (0/1/3) */
#define BT_MODE_MAGIC 0xB7000000u
#define CHORD_STATE   (*(volatile uint32_t *)0x00029404u)         /* 0 idle, 1 open, 2 done */
#define CHORD_T0      (*(volatile uint32_t *)0x00029408u)
#define CHORD_ARM_T   (*(volatile uint32_t *)0x0002940cu)
#define PENDING       (*(volatile uint32_t *)0x00029410u)         /* survives soft reboot */
#define PEND_PREFIX   0x50530000u                                 /* "PS" + 16-bit v3 state */
#define BT_STATE      (*(volatile uint32_t *)0x00029414u)         /* active v3 state word */
#define CHORD_SEEN    (*(volatile uint32_t *)0x00029418u)         /* latched dpad|bxy bits */
#define FORCE_REBOOT  (*(volatile uint32_t *)0x0002941cu)         /* force stock save+reboot */
#define WIRED_LATCHED (*(volatile uint32_t *)0x00029420u)         /* 1 once USB mode latched */
#define LIGHTS_SENDING (*(volatile uint32_t *)0x0002942cu)        /* 1 = light transfer may still run */
#define LIGHTS_DMA_DONE() (*(volatile uint32_t *)0x000f8910u & 1u)
/* Stock parser for stick chip messages */
#define PARSER_STATE      (*(volatile uint8_t *)0x00020649u)
#define PARSER_BUSY       (*(volatile uint8_t *)0x0002064bu)
#define PARSER_NEED       (*(volatile uint16_t *)0x0002064cu)      /* bytes needed for the next step */
#define PARSER_STORED     (*(volatile uint16_t *)0x0002064eu)
#define PARSER_LEN        (*(volatile uint16_t *)0x00020650u)
#define STICK_SENT    ((volatile uint32_t *)0x00029424u)          /* 2 words, see stick_request_due() */

#define USB_FIFO_EP1  (*(volatile uint8_t *)0x000f6019u)
#define USB_READY_A   (*(volatile uint8_t *)0x000f6027u)          /* bit n = data for EP n is ready */
#define USB_READY_B   (*(volatile uint8_t *)0x000f6010u)
#define USB_EP1_IDLE  (*(volatile uint8_t *)0x0002021bu)          /* XInput: 1 = last report was sent */
#define USB_SENT_FLAG (*(volatile uint8_t *)0x0002011fu)

#define SYSTICK_LEFT   (*(volatile uint32_t *)0xE000E018u)         /* counts down to the next tick */

#define CHORD_WINDOW_MS 1500u
#define CHORD_SETTLE_MS 120u

static uint16_t read_saved_state(void) {
    uint32_t primask, word = 0;
    __asm__ volatile("mrs %0, PRIMASK" : "=r"(primask));
    STOCK_FLASH_READ(BT_MODE_FLASH_WORD, &word, 4u);
    __asm__ volatile("msr PRIMASK, %0" :: "r"(primask) : "memory");
    return bt_decode_state((uint16_t)(word >> 16));
}

static inline uint16_t cur_state(void) {
    return bt_decode_state((uint16_t)BT_STATE);
}

static inline uint8_t active_flash_slot(void) {
    return state_flash_slot(cur_state());
}

static void clear_pairing_slot(uint8_t fslot) {
    uint8_t ff[28];
    for (unsigned i = 0; i < 28u; ++i) ff[i] = 0xFFu;
    STOCK_WRITE_PAIRING_SLOT(ff, (int)fslot);
    if (fslot == 0u)
        STOCK_CLEAR_SW2_WAKE();
}

/* Preserves active BT slot & mode table across stock soft-reboots that should
 * stay on the current slot (6 s reconnect retries in 0x01028b84 and Pair
 * button in 0x0101c3a8). */
void elite_keep_reboot(int mode) {
    PENDING = PEND_PREFIX | (uint32_t)cur_state();
    STOCK_REBOOT_MODE(mode);
}

/* Replaces STOCK_SELECT(0) in the boot init (0x0102a5d8). Restores the saved
 * 4-slot Bluetooth state from 0x0107d09e (or the pending soft-reboot token). */
int elite_boot_select(int n) {
    uint32_t pend = PENDING;
    PENDING = 0u;
    CHORD_STATE = 0u;
    CHORD_ARM_T = 0u;
    CHORD_SEEN = 0u;
    FORCE_REBOOT = 0u;
    WIRED_LATCHED = 0u;

    uint16_t st;
    if ((pend & 0xFFFF0000u) == PEND_PREFIX)
        st = bt_decode_state((uint16_t)(pend & 0xFFFFu));
    else
        st = read_saved_state();

    BT_STATE = (uint32_t)st;
    BT_MODE_VAR = BT_MODE_MAGIC | (uint32_t)state_bt_mode(st);
    return STOCK_SELECT(n);
}

/* Replaces STOCK_SELECT(10) in the main loop (0x01023cc4). During the first
 * 1.5 s after start-up with the slider at Bluetooth, recognizes U2W-style
 * universal slot chords:
 *   - D-pad only           : recall that slot in its saved mode
 *   - D-pad + B / X / Y    : assign that slot to D-Input (B), Xbox (X), or Switch (Y)
 *   - B / X / Y (no D-pad) : jump to a slot of that mode (or reassign active slot)
 * Waits up to 120 ms after the first button appears (or commits immediately
 * once both D-pad and B/X/Y are seen) so two-button chords register reliably. */
int elite_tick_select(int n) {
    if (FORCE_REBOOT)
        return (int)(CURRENT_MODE ^ 3u);

    int usb_vbus = USB_VBUS_RAW();
    if (!usb_vbus) {
        if (WIRED_LATCHED && USB_STATE == 1u)
            STOCK_USB_DISCONNECT(); /* clear stale state 1 after dumb USB charger */
        WIRED_LATCHED = 0u;
    }

    uint32_t st_fsm = CHORD_STATE;
    if (st_fsm == 0u) {
        CHORD_T0 = NOW_TICKS;
        CHORD_ARM_T = 0u;
        CHORD_SEEN = 0u;
        CHORD_STATE = st_fsm = 1u;
    }
    if (st_fsm == 1u) {
        /* Suppress BT slot chords while USB VBUS is present so Hold B/X/Y + USB
         * selects wired mode without triggering a BT slot switch or reboot. */
        if (!SLIDER_AT_BT() || usb_vbus || WIRED_LATCHED) {
            CHORD_STATE = 2u;
        } else {
            uint32_t btns = BUTTONS;
            uint32_t dpad = btns & B_DPAD;
            uint32_t bxy  = btns & B_MODE_BTNS;
            int dpad_ok = (bt_dpad_to_slot(dpad) >= 0);
            int bxy_ok  = (bt_btn_to_mode(bxy) >= 0);

            int commit = 0;
            if (dpad_ok || bxy_ok) {
                uint32_t seen = CHORD_SEEN;
                if (seen == 0u)
                    CHORD_ARM_T = NOW_TICKS;
                if (dpad_ok) seen = (seen & ~B_DPAD) | dpad;
                if (bxy_ok)  seen = (seen & ~B_MODE_BTNS) | bxy;
                CHORD_SEEN = seen;

                if (((seen & B_DPAD) && (seen & B_MODE_BTNS)) ||
                    (NOW_TICKS - CHORD_ARM_T > STOCK_MS_TO_TICKS(CHORD_SETTLE_MS))) {
                    commit = 1;
                }
            } else if (CHORD_SEEN != 0u) {
                /* User released the chord early: commit what we latched. */
                commit = 1;
            } else if (NOW_TICKS - CHORD_T0 > STOCK_MS_TO_TICKS(CHORD_WINDOW_MS)) {
                CHORD_STATE = 2u;
            }

            if (commit) {
                uint32_t seen = CHORD_SEEN;
                uint16_t old_st = cur_state();
                int clear_fslot = -1;
                uint16_t new_st = bt_apply_chord(old_st, seen & B_DPAD,
                                                 seen & B_MODE_BTNS, &clear_fslot);
                CHORD_STATE = 2u;
                if (new_st != old_st) {
                    BT_STATE = (uint32_t)new_st;
                    BT_MODE_TAG_RAM = new_st;
                    SETTINGS_DIRTY = 1u;
                    PENDING = PEND_PREFIX | (uint32_t)new_st;
                    BT_MODE_VAR = BT_MODE_MAGIC | (uint32_t)state_bt_mode(new_st);
                    if (clear_fslot >= 0)
                        clear_pairing_slot((uint8_t)clear_fslot);
                    FORCE_REBOOT = 1u;
                    return (int)(CURRENT_MODE ^ 3u);
                }
            }
        }
    }
    return STOCK_SELECT(n);
}

/* Replaces calls to STOCK_GET_BDADDR (0x0101f064) from BT init (0x0101f05a),
 * WakeUpNS (0x0101d42a), and Switch Pro Device Info (0x0102afec). */
void elite_get_bdaddr(uint8_t *buf, int mode) {
    STOCK_GET_BDADDR(buf, mode);
    if (SLIDER_AT_BT())
        bt_salt_bdaddr(buf, mode, active_flash_slot());
}

/* Replaces STOCK_WRITE_PAIRING_SLOT call at 0x0101a594 (BT pairing save). */
int elite_write_pairing_slot(const void *data, int slot) {
    if (SLIDER_AT_BT() && (slot == 0 || slot == 1 || slot == 3))
        slot = (int)active_flash_slot();
    return STOCK_WRITE_PAIRING_SLOT(data, slot);
}

/* Replaces `ldr r0, [0x000201be]; ldrb r0, [r0]` at 0x01028a24 (BT reconnect). */
int elite_reconnect_slot(void) {
    uint8_t m = CURRENT_MODE;
    if (m == 5u || !SLIDER_AT_BT())
        return (int)m;
    return (int)active_flash_slot();
}

/* Replaces STOCK_FLASH_READ at 0x0102be6e inside WakeUpNS (0x0102be50).
 * Copies the active flash slot's 28-byte record into slot 0 of the local stack
 * buffer so Switch-mode WakeUpNS pages the active slot's host, never slot 0's. */
int elite_read_wakeup_slot(uint32_t addr, uint8_t *buf, uint32_t len) {
    int r = STOCK_FLASH_READ(addr, buf, len);
    if (SLIDER_AT_BT()) {
        uint8_t fslot = active_flash_slot();
        if (fslot != 0u && len >= (uint32_t)(fslot + 1u) * 28u) {
            const uint8_t *src = buf + (uint32_t)fslot * 28u;
            for (unsigned i = 0; i < 28u; ++i)
                buf[i] = src[i];
        }
    }
    return r;
}

/* Gate Switch 2 BLE wake record (0x0107e0e8) strictly to flash slot 0 (Right)
 * so other Switch slots never overwrite, clear, or spuriously trigger Switch 2 wake. */
int elite_read_sw2_wake(void *buf) {
    if (SLIDER_AT_BT() && active_flash_slot() != 0u)
        return 0;
    return STOCK_READ_SW2_WAKE(buf);
}

void elite_check_sw2_wake(const void *mac) {
    if (SLIDER_AT_BT() && active_flash_slot() != 0u)
        return;
    STOCK_CHECK_SW2_WAKE(mac);
}

void elite_clear_sw2_wake(void) {
    if (SLIDER_AT_BT() && active_flash_slot() != 0u)
        return;
    STOCK_CLEAR_SW2_WAKE();
}

void elite_save_sw2_wake(const void *a, const void *b, uint32_t c) {
    if (SLIDER_AT_BT() && active_flash_slot() != 0u)
        return;
    STOCK_SAVE_SW2_WAKE(a, b, c);
}

/* ============================================================================
 * Mode 1: D-Input + 6-axis gyro + rumble over Bluetooth Classic (2dc8:6012)
 * ============================================================================ */

/* Patched by build.py / apply_patch_file() with the cave address of the Mode 1
 * SDP blob (fixed 0x1f6 bytes, leaving stock 0x01037cf6 untouched for Mode 5).
 * Lives in .rodata (since link.ld discards .data) and is read through a
 * volatile pointer so GCC cannot constant-fold the placeholder address. */
const uint32_t dinput_sdp_meta[2] __attribute__((used)) = { 0x44495344u, 0x000001F6u };

/* Replaces BT_SetSDP_SERVICE call at 0x01028c96 (Mode 1 only). */
int dinput_set_sdp(const void *stock_sdp, uint32_t stock_len) {
    (void)stock_sdp;
    (void)stock_len;
    const volatile uint32_t *meta = dinput_sdp_meta;
    return STOCK_SET_SDP((const void *)meta[0], meta[1]);
}

/* Replaces stock Mode 1 builder call 0x01022bc0 at 0x01026fe6 (BT Mode 1 only).
 * out[0..1] = HIDP header 0xa1 0x01; out[2..34] = 33-byte Ultimate 2 payload
 * (35 bytes total on wire; 34-byte HID report with Report ID 0x01). */
void dinput_bt_build(uint32_t b, uint32_t sticks, uint32_t trig, uint8_t *out) {
    out[0] = 0xA1u;
    out[1] = DINPUT_34B_REPORT_ID;

    uint8_t rt = (uint8_t)trig;
    uint8_t lt = (uint8_t)(trig >> 8);
    uint32_t cfg = STOCK_CFG_WORD();
    if (cfg & (1u << 14)) lt = (b & B_ZL) ? 255u : 0u;
    if (cfg & (1u << 15)) rt = (b & B_ZR) ? 255u : 0u;

    uint8_t batt = STOCK_BATT_PCT();
    if (STOCK_IS_CHARGING())
        batt |= 0x80u;

    dinput_34b_pack_payload(out + 2, b, sticks, rt, lt, batt, (const volatile uint8_t *)0);
    for (unsigned i = 0; i < 12u; ++i)
        out[16u + i] = 0u;
    STOCK_IMU_READ(out + 16); /* dst[14..25]: 12-byte raw 6-axis IMU */
}

/* Replaces STOCK_SET_SYSTICK_MS (0x0101fd94) call at 0x0101a646 (IPC 0xb8
 * sniff-interval callback). Stock truncates 12-slot Sniff (7.50 ms = 133.3 Hz)
 * to 7 ms (142.9 Hz), outpacing the radio and building a standing IPC queue.
 * Run SysTick at 7.60 ms (364800 cycles @ 48 MHz = 131.6 Hz, strictly slower
 * than 7.50 ms Sniff) with SYSTICK_MS_RAM = 8 for timeout scaling, keeping the
 * IPC queue empty for minimum latency. */
void bt_sniff_systick(uint32_t ms) {
    if (ms == 7u) {
        STOCK_SYSTICK_CONFIG(364800u);
        SYSTICK_MS_RAM = 8u;
        return;
    }
    STOCK_SET_SYSTICK_MS(ms);
}

/* Replaces STOCK_MODE15_HID_RX (0x0101d4c8) call at 0x01024f50 (Interrupt channel).
 * Handles D-Input Report ID 0x05 rumble over BT Interrupt OUT (0xa2 0x05 L R)
 * directly via 0x0102f254 (full 0..255 range without stock's 2.5x clipping). */
void dinput_hid_rx(uint8_t *data, uint16_t len, uint32_t chan) {
    if (chan == 2u && CURRENT_MODE == 1u && len >= 4u &&
        data[0] == 0xA2u && data[1] == 0x05u) {
        STOCK_MOTOR_DIRECT(data[2], data[3], 40u, 3u);
        return;
    }
    STOCK_MODE15_HID_RX(data, len, chan);
}

/* Replaces STOCK_CTRL_HID_RX (0x01024db4) call at 0x0101a3b8 (Control channel).
 * Handles D-Input Report ID 0x05 rumble sent via BT Control SET_REPORT
 * (0x52 0x05 L R), then always calls stock so HIDP HANDSHAKE_SUCCESSFUL is sent. */
void dinput_ctrl_rx(uint8_t *data, uint16_t len, uint32_t chan) {
    if (chan == 2u && CURRENT_MODE == 1u && len >= 4u &&
        data[0] == 0x52u && data[1] == 0x05u) {
        STOCK_MOTOR_DIRECT(data[2], data[3], 40u, 3u);
    }
    STOCK_CTRL_HID_RX(data, len, chan);
}

const char dinput_bt_name[] = "8BitDo Ultimate 2 Controller";
const char *dinput_name(void) { return dinput_bt_name; }

/* ============================================================================
 * Wired USB mode switching, persistence & 333 Hz D-Input (2dc8:6012)
 * ============================================================================ */

/* Replaces STOCK_USB_CONNECT (0x01024468) call at 0x010242d2 (the sole caller).
 * Runs in the main loop after settings_load (0x01024ba4) and before USB pull-up:
 * latches Hold B (D-Input) / X (XInput) / Y (Switch) or restores the remembered
 * wired mode from 0x0107d09c (RAM 0x000250f4). Re-enumerations during stock's
 * XInput <-> Switch auto-probe keep WIRED_LATCHED == 1 and pass straight through. */
int wired_usb_connect(void) {
    if (!WIRED_LATCHED) {
        WIRED_LATCHED = 1u;
        uint32_t btns = STOCK_RAW_BTNS();
        uint16_t saved_tag = WIRED_MODE_TAG_RAM;
        uint16_t new_tag = saved_tag;
        uint8_t probe = 5u;
        uint8_t mode = wired_select_mode(saved_tag, btns, &new_tag, &probe);
        STOCK_SET_USB_MODE(mode);
        STOCK_SET_PROBE_MODE(probe);
        if (new_tag != saved_tag) {
            WIRED_MODE_TAG_RAM = new_tag;
            SETTINGS_DIRTY = 1u;
            STOCK_SAVE_SETTINGS();
        }
    }
    return STOCK_USB_CONNECT();
}

/* Replaces STOCK_USB_UNPLUG_RESET (0x0102e528) call at 0x0102432e. */
void wired_usb_unplug(void) {
    WIRED_LATCHED = 0u;
    STOCK_MOTOR_DIRECT(0u, 0u, 40u, 3u);
    STOCK_USB_UNPLUG_RESET();
}

/* Replaces STOCK_USB_CONNECTED (0x01024244) call at 0x01024500 (USB_MODE == 1
 * enumeration after host fetches the 136-byte HID report descriptor). Raises
 * SysTick from 10 ms (100 Hz) to 3 ms (333 Hz) for wired D-Input + live IMU. */
void wired_dinput_enum(void) {
    STOCK_USB_CONNECTED();
    STOCK_SET_SYSTICK_MS(3u);
}

/* Replaces bl 0x0102602c inside stock USB XInput vendor-command connect path
 * (0x01027948): ensures wired XInput keeps SysTick at 3 ms (333 Hz nominal) and
 * EP1 ready when entered via vendor/profile commands without the LED block. */
void wired_xinput_alt_enum(void) {
    STOCK_XINPUT_POST_CONN();
    if (STOCK_GET_USB_MODE() == WIRED_MODE_XINPUT && SYSTICK_MS_RAM != 3u) {
        STOCK_SET_SYSTICK_MS(3u);
        STOCK_USB_EP_READY_SET();
    }
}

/* Replaces STOCK_STICK_POLL (0x010241d4) call at 0x0102df96, which runs on every main loop pass.
 * The stock request at the start of the tick (0x01021d40) is removed. */
void stick_poll(void) {
    STOCK_STICK_POLL();
    uint32_t tick = NOW_TICKS;            /* before SYSTICK_LEFT, so a tick in between is harmless */
    if (stick_request_due(tick, SYSTICK_LEFT, STICK_SENT))
        STOCK_STICK_REQUEST();
}

/* Replaces the parser reset (0x01025b6c) at 0x01025cca, after a good message. Stock also drops all
 * bytes that are still waiting, so a newer reply gets lost. After an error stock still drops them. */
void stick_parser_done(void) {
    PARSER_NEED = 1u;
    PARSER_STATE = 0u;
    PARSER_STORED = 0u;
    PARSER_LEN = 0u;
    PARSER_BUSY = 0u;
}

/* Replaces STOCK_STICK_TAKE (0x0102df9c) call at 0x01021f12, just before the report is built.
 * Stock parses a reply in 6 steps, one per main loop pass. A pass can take over 2 ms, so the reply was
 * often not finished in time and the report repeated the old sticks. Finish all waiting replies here. */
void stick_take(void) {
    for (uint32_t i = 0; i < 32u && STOCK_UART_WAITING(1u) >= PARSER_NEED; ++i)
        STOCK_STICK_POLL();
    STOCK_STICK_TAKE();
}

/* Replaces STOCK_REPORT_SEND (0x01026d8c) call at 0x01021ff8: builds and sends the report. */
void report_send(uint32_t buttons, uint32_t sticks, uint32_t triggers) {
    uint32_t tick = NOW_TICKS;
    if (stick_request_before_send(tick, SYSTICK_LEFT, STICK_SENT))
        STOCK_STICK_REQUEST();
    STOCK_REPORT_SEND(buttons, sticks, triggers);
}

/* Replaces the EP 0x81 send (0x0101db90) call at 0x01027264, for wired D-Input reports only. Same register
 * writes as stock 0x0101fe38, which first waits up to 1 ms (probably for the next USB frame). */
uint32_t wired_dinput_send(const uint8_t *buf, uint32_t len) {
    for (uint32_t i = 0; i < len; ++i) USB_FIFO_EP1 = buf[i];
    USB_READY_A = 1u << 1;
    USB_READY_B = 1u << 1;
    USB_SENT_FLAG = 0u;
    return len;
}

/* Replaces the EP 0x81 send (0x0101fe38) call at 0x0102712a, for wired XInput reports only. Stock marks the
 * endpoint busy after the send (0x01027130, removed). Without the wait the USB interrupt could mark it idle
 * before that, and reports would stop until the stall reset. So mark it busy first. */
void wired_xinput_send(uint32_t ep, const uint8_t *buf, uint32_t len) {
    (void)ep;
    USB_EP1_IDLE = 0u;
    wired_dinput_send(buf, len);
}

/* Replaces the stock timer calls (0x010302e0) at 0x0101e5ce and 0x0101e5f0, at the end of the report
 * task. timer[1] is the tick at which the timer runs; ms is 0 here (= next tick). */
void report_rearm(uint32_t *timer, uint32_t ms) {
    uint32_t planned = timer[1];
    STOCK_SET_TIMER(timer, ms);
    timer[1] = next_report_tick(planned, TIMER_TICKS);
}

/* Replaces the wait for the light transfer (0x01029600) in 0x010295dc, which only the lights use.
 * Skip it where it costs reports. Without flash_begin() that made the controller reset on most starts
 * in 2.4G, just as it connected, and a reset also cuts its power. */
void lights_wait(void) {
    if (lights_skip_wait(STOCK_USB_ACTIVE() && STOCK_USB_ENUMERATED(), STOCK_GET_USB_MODE(), CURRENT_MODE)) {
        LIGHTS_SENDING = 1u;
        return;
    }
    while (!LIGHTS_DMA_DONE()) { }
    LIGHTS_SENDING = 0u;
}

/* Replaces 0x01030d22 (read PRIMASK), which every flash read, write and erase calls first. They stop the
 * code cache and change the clock, so let a light transfer finish before that. The limit (over 1 ms) is
 * only for a transfer that never reports back. */
uint32_t flash_begin(void) {
    if (LIGHTS_SENDING) {
        for (uint32_t i = 0; i < 10000u && !LIGHTS_DMA_DONE(); ++i) { }
        LIGHTS_SENDING = 0u;
    }
    uint32_t primask;
    __asm__ volatile("mrs %0, PRIMASK" : "=r"(primask));
    return primask;
}

/* Replaces 0x0102899a..0x010289c9 in stock button/trigger scan (0x01028760):
 * gate analog->digital ZL/ZR synthesis on USB_MODE while wired so wired XInput
 * launched from a BT Switch/D-Input slot keeps full 0..255 analog travel. */
int wired_want_digital_triggers(void) {
    int usb_active = (STOCK_USB_ACTIVE() && STOCK_USB_ENUMERATED()) ? 1 : 0;
    return wired_trigger_digital_enable(
        usb_active,
        STOCK_GET_USB_MODE(),
        CURRENT_MODE,
        BT_CONN_STATE,
        STOCK_GET_RAD_MODE()
    );
}

/* Replaces STOCK_VENDOR_OUT (0x0102e934) call at 0x0102e622 (USB EP2 OUT in
 * USB_MODE == 1). Stock passed buf+1 (stripping Report ID); intercept Report ID
 * 0x05 rumble while forwarding 0x81 vendor/Ultimate Software packets unchanged. */
void wired_dinput_out(uint32_t dev_id, uint32_t flag, uint8_t *payload, uint32_t len) {
    if (STOCK_GET_USB_MODE() == WIRED_MODE_DINPUT && len >= 3u && payload[-1] == 0x05u) {
        STOCK_MOTOR_DIRECT(payload[0], payload[1], 40u, 3u);
        return;
    }
    STOCK_VENDOR_OUT(dev_id, flag, payload, len);
}

/* ============================================================================
 * Mode 3: Xbox Bluetooth Classic (One S 045e:02fd / Elite Series 2 045e:0b05)
 * ============================================================================ */

static uint16_t trig10(uint8_t v) {
    uint32_t t = (uint32_t)v << 2;
    if (t) t += 15u;
    return t > 1023u ? 1023u : (uint16_t)t;
}

#ifdef XBOX_ONE_S
#define XBOX_REPORT_DATA_LEN 16u
#else
#define XBOX_REPORT_DATA_LEN 38u
#endif

/* Replaces the stock mode-3 builder 0x01022da0 (same arguments). out[0..1]
 * holds the HIDP header a1 01; the report data starts at out[2] (SDL data[1]).
 * Returns nonzero when the Home state changed (the caller then sends report 2). */
int elite_build(uint32_t b, uint32_t sticks, uint32_t trig, uint8_t *out) {
    uint8_t *d = out + 1;                 /* d[i] == SDL data[i] */
    for (unsigned i = 1; i <= XBOX_REPORT_DATA_LEN; ++i) d[i] = 0;

    for (unsigned i = 0; i < 4u; ++i) {
        uint16_t v = xbox_axis((uint8_t)(sticks >> (8 * i)), STICKS_12BIT[i]);
        d[1 + 2 * i] = (uint8_t)v;
        d[2 + 2 * i] = (uint8_t)(v >> 8);
    }

    uint8_t raw_lt = (uint8_t)(trig >> 8), raw_rt = (uint8_t)trig;
    uint16_t lt = trig10(raw_lt), rt = trig10(raw_rt);
    if (STOCK_CFG_WORD() & (1u << 14)) {
        lt = (b & B_ZL) ? 1023u : 0u;
        rt = (b & B_ZR) ? 1023u : 0u;
    } else {
        /* Hair-trigger (tactile microswitch) zeroes the Hall ADC byte while asserting B_ZL/B_ZR. */
        if ((b & B_ZL) && raw_lt < 31u) lt = 1023u;
        if ((b & B_ZR) && raw_rt < 31u) rt = 1023u;
    }
    d[9] = (uint8_t)lt;  d[10] = (uint8_t)(lt >> 8);
    d[11] = (uint8_t)rt; d[12] = (uint8_t)(rt >> 8);

    static const uint8_t hat[16] = {
        /* index = (b >> 6) & 0xf: bit 0 right, 1 left, 2 down, 3 up.
         * Values as in the stock mode-3 builder: 1 = up ... 8 = up-left. */
        0, 3, 7, 0, 5, 4, 6, 0, 1, 2, 8, 0, 0, 0, 0, 0,
    };
    d[13] = hat[(b & B_DPAD) >> 6];

    uint8_t x = 0;
    if (STOCK_POSITIONAL()) {             /* stock: label mapping */
        if (b & B_A) x |= 0x01;
        if (b & B_B) x |= 0x02;
        if (b & B_X) x |= 0x08;
        if (b & B_Y) x |= 0x10;
    } else {                              /* stock default: positional */
        if (b & B_B) x |= 0x01;
        if (b & B_A) x |= 0x02;
        if (b & B_Y) x |= 0x08;
        if (b & B_X) x |= 0x10;
    }
    if (b & B_L) x |= 0x40;
    if (b & B_R) x |= 0x80;
    d[14] = x;

    x = 0;
    if (b & B_MINUS) x |= 0x04;
    if (b & B_PLUS)  x |= 0x08;
    if (b & B_HOME)  x |= 0x10;
    if (b & B_L3)    x |= 0x20;
    if (b & B_R3)    x |= 0x40;
    d[15] = x;

#ifdef XBOX_ONE_S
    /* SDL/Steam reads View/Select from byte 16 bit 0 (AC Back) on 045e:02fd,
     * while Windows xinputhid and hid-microsoft use Button 11 (d[15] & 0x04). */
    if (b & B_MINUS) d[16] = 0x01;
#else
    /* Paddles, P1 = R4, P2 = PR, P3 = L4, P4 = PL (same as the U2W Elite mode).
     * d[19] (Consumer Order Movie = profile) stays 0, so hosts report the
     * paddles unmapped. */
    x = 0;
    if (b & B_R4) x |= 0x01;
    if (b & B_PR) x |= 0x02;
    if (b & B_L4) x |= 0x04;
    if (b & B_PL) x |= 0x08;
    d[17] = x;   /* Consumer Assign Selection (SDL, xpadneo) */
    d[18] = x;   /* the same bits as Buttons 21-24 (Linux hid-generic, Android) */
#endif

    int guide_changed = (b & B_HOME) != (LAST_BTNS & B_HOME);
    LAST_BTNS = b;
    return guide_changed;
}

/* Bluetooth name for mode 3 (stock returns the shared pointer at 0x205ac). */
const char elite_bt_name[] = "Xbox Wireless Controller";
const char *elite_name(void) { return elite_bt_name; }

#endif /* !HOST_TEST */
