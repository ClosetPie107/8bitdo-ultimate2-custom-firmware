/* Shared Ultimate 2 34-byte D-Input (Report ID 0x01) payload packer.
 *
 * Used by both:
 *   - patches/u2bt_dongle/dinput_gyro.c   (JieLi BR22 pi32v2, USB HID)
 *   - patches/u2bt_controller/elite.c     (Yichip YC3121-L Cortex-M0, BT Classic HID)
 *
 * Both targets use the same 32-bit 8BitDo button bitmask and produce the exact
 * same 33-byte payload after Report ID 0x01 (matching SDL_hidapi_8bitdo.c for
 * 2dc8:6012):
 *   dst[0]      hat (0=N..7=NW, 8=neutral)
 *   dst[1..4]   sticks (LX, LY, RX, RY, unsigned 8-bit)
 *   dst[5]      RT (wire data[6], Accelerator 0xC4)
 *   dst[6]      LT (wire data[7], Brake 0xC5)
 *   dst[7]      b0: A(0), B(1), PR(2), X(3), Y(4), PL(5), LB(6), RB(7)
 *   dst[8]      b1: LT(0), RT(1), SELECT(2), START(3), HOME(4), L3(5), R3(6),
 *               Square/Capture(7) = button 16, unused by SDL
 *   dst[9]      b2: L4(0), R4(1)
 *   dst[10..12] 0
 *   dst[13]     battery byte (0..100, bit 7 = charging)
 *   dst[14..25] 12-byte 6-axis IMU (ax, ay, az, gx, gy, gz little-endian int16)
 *   dst[26..32] 0
 */
#ifndef U2BT_DINPUT_34B_H
#define U2BT_DINPUT_34B_H

#include <stdint.h>

#define DINPUT_34B_REPORT_ID   0x01u
#define DINPUT_34B_PAYLOAD_LEN 33u
#define DINPUT_34B_WIRE_LEN    34u  /* Report ID 0x01 + 33 payload bytes */
#define DINPUT_34B_BT_LEN      35u  /* HIDP 0xa1 + Report ID 0x01 + 33 payload bytes */

static inline __attribute__((always_inline)) void dinput_34b_pack_payload(
    uint8_t *dst,
    uint32_t btn,
    uint32_t sticks,
    uint8_t rt,
    uint8_t lt,
    uint8_t batt,
    const volatile uint8_t *imu
) {
    uint8_t hat = 8u;
    uint32_t d = btn & 0x3c0u;
    if      (d == 0x200u) hat = 0u;
    else if (d == 0x240u) hat = 1u;
    else if (d == 0x040u) hat = 2u;
    else if (d == 0x140u) hat = 3u;
    else if (d == 0x100u) hat = 4u;
    else if (d == 0x180u) hat = 5u;
    else if (d == 0x080u) hat = 6u;
    else if (d == 0x280u) hat = 7u;

    /* Hair-trigger (tactile microswitch) mode zeroes the Hall ADC byte (0x0101f3c8)
     * while asserting B_ZL (bit 14) / B_ZR (bit 15). In normal analog mode, B_ZL/B_ZR
     * only assert well above 31 (0x010289d2: > 85), so snapping < 31 (matching stock
     * Mode 1 at 0x01022cfa) gives instant full-scale 255 in hair-trigger mode for both
     * BT D-Input and 2.4G dongle D-Input while keeping analog travel 0..255 smooth. */
    if ((btn & 0x00004000u) && lt < 31u) lt = 255u;
    if ((btn & 0x00008000u) && rt < 31u) rt = 255u;

    dst[0] = hat;
    dst[1] = (uint8_t)(sticks);
    dst[2] = (uint8_t)(sticks >> 8);
    dst[3] = (uint8_t)(sticks >> 16);
    dst[4] = (uint8_t)(sticks >> 24);
    dst[5] = rt;  /* wire data[6] = RT */
    dst[6] = lt;  /* wire data[7] = LT */

    uint8_t b0 = 0u, b1 = 0u, b2 = 0u;
    if (btn & 0x00002000u) b0 |= 0x01u; /* A */
    if (btn & 0x00001000u) b0 |= 0x02u; /* B */
    if (btn & 0x04000000u) b0 |= 0x04u; /* PR (wire data[8] bit 2) */
    if (btn & 0x00000010u) b0 |= 0x08u; /* X */
    if (btn & 0x00000020u) b0 |= 0x10u; /* Y */
    if (btn & 0x02000000u) b0 |= 0x20u; /* PL (wire data[8] bit 5) */
    if (btn & 0x00000400u) b0 |= 0x40u; /* LB */
    if (btn & 0x00000800u) b0 |= 0x80u; /* RB */

    if (btn & 0x00004000u) b1 |= 0x01u; /* LT */
    if (btn & 0x00008000u) b1 |= 0x02u; /* RT */
    if (btn & 0x00000008u) b1 |= 0x04u; /* SELECT */
    if (btn & 0x00000001u) b1 |= 0x08u; /* START */
    if (btn & 0x00020000u) b1 |= 0x10u; /* HOME */
    if (btn & 0x00000002u) b1 |= 0x20u; /* L3 */
    if (btn & 0x00000004u) b1 |= 0x40u; /* R3 */
    if (btn & 0x00400000u) b1 |= 0x80u; /* Square (Capture in Switch mode) */

    if (btn & 0x00200000u) b2 |= 0x01u; /* L4 (wire data[10] bit 0) */
    if (btn & 0x40000000u) b2 |= 0x02u; /* R4 (wire data[10] bit 1) */

    dst[7]  = b0;
    dst[8]  = b1;
    dst[9]  = b2;
    dst[10] = 0u;
    dst[11] = 0u;
    dst[12] = 0u;
    dst[13] = batt;

    if (imu) {
        for (uint32_t i = 0u; i < 12u; ++i)
            dst[14u + i] = imu[i];
    }
    for (uint32_t i = 26u; i < 33u; ++i)
        dst[i] = 0u;
}

#endif /* U2BT_DINPUT_34B_H */
