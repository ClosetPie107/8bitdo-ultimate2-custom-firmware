#ifndef STICK12_H
#define STICK12_H
#include <stdint.h>

/* The two stick words at 0x846d48 and 0x846d4c: raw X in the low half, raw Y in the high half. 16 bits
 * each, 0x7fff at rest, from the stick chip's averaged 12-bit ADC. X rises to the left, Y rises down. */

/* Raw axis -> 12 useful bits in a 16-bit value. Keeps the ends (0, 0xffff) and the centre exact. */
static inline uint16_t stick12_to16(uint32_t raw) {
    raw &= 0xffffu;
    return (raw >> 4) ? (uint16_t)(raw | 0xfu) : 0u;
}

/* Both raw stick words -> X, Y, X, Y as 16-bit little endian, right and down positive (HID). */
static inline void stick12_hid(uint8_t out[8], const volatile uint32_t sticks[2]) {
    for (unsigned i = 0; i < 2u; i++) {
        uint32_t raw = sticks[i];
        uint32_t x = stick12_to16(raw) ^ 0xffffu, y = stick12_to16(raw >> 16);
        *out++ = (uint8_t)x;
        *out++ = (uint8_t)(x >> 8);
        *out++ = (uint8_t)y;
        *out++ = (uint8_t)(y >> 8);
    }
}

/* Raw stick word -> the packed 12-bit pair in Switch reports, right and up positive, centre 0x800. */
static inline void stick12_pack(uint8_t dst[3], uint32_t raw) {
    raw = ~raw;
    dst[0] = (uint8_t)(raw >> 4);
    dst[1] = (uint8_t)(((raw >> 12) & 0x0fu) | ((raw >> 16) & 0xf0u));
    dst[2] = (uint8_t)(raw >> 24);
}

#endif
