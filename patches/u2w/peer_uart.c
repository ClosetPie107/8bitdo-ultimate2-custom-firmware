/*
 * U2W v1.10 controller: keep stock peer MCU firmware from replaying its UART buffer ("stick freeze").
 *
 * The CH32X035 receives into a 256-byte circular DMA buffer. Its poll (RAM 0x2000198a) reads the DMA
 * counter twice; when the buffer wraps between the two reads it takes all 256 bytes for new and answers
 * ~35 old IMU requests (cmd 0x17) again. Each blocks it for ~0.5 ms, so the sticks stop for ~17 ms.
 *
 * It does not poll while it serves an IMU request. So shortly before the buffer wraps, send an IMU
 * request with zero bytes behind it (its parser skips anything but 0xaa between messages): the wrap
 * then falls into the time it is busy. Where the buffer wraps is not known after power-on, but a
 * replay tells: the wrap was in the message sent just before stick frames stopped.
 */
#include "s2_state.h"

#ifdef HOST_TEST
extern peer_uart_state_t peer_uart_ram;
extern uint8_t  peer_host_tx[], peer_host_frames;
extern uint16_t peer_host_rx;
extern uint32_t peer_host_tick(void);
extern int      peer_host_tx_idle(void);
#define TX_BUF       peer_host_tx
#define TX_IDLE()    peer_host_tx_idle()
#define TICK()       peer_host_tick()
#define STICK_FRAMES peer_host_frames
#define RX_BYTES     peer_host_rx
#else
extern peer_uart_state_t peer_uart_ram;                     /* link.ld */
#define TX_BUF       ((uint8_t *)0x00846d88u)               /* stock TX DMA buffer: u32 length, data */
#define TX_IDLE()    (*(volatile uint8_t *)0x0080009eu & 1u)
#define TICK()       (*(volatile uint32_t *)0x00800740u)
#define STICK_FRAMES (*(volatile uint8_t *)0x008463fcu)     /* stick frames from the peer MCU */
#define RX_BYTES     (*(volatile uint16_t *)0x008462e4u)    /* bytes from the peer MCU */
#endif

#define CMD_IMU        0x17u
#define IMU_REQ_LEN    6u
#define PAD_LEN        32u      /* 0.32 ms; the peer is busy for ~0.5 ms */
#define PAD_WHEN_LEFT  22u      /* one request (6) or LED message (15) may still come before this one */
#define REPLAY_BYTES   160u     /* received without any stick frame; normally at most ~50 */
#define TX_WAIT_TICKS  (600u * 16u)

extern void stock_uart_init(void);
extern int  stock_uart_start(uint8_t *dma_buf);             /* 0 = still sending, nothing done */

/* Hooked at 0xd8ee (first UART init after boot; RAM is not cleared). */
#if !defined(HOST_TEST) && !defined(SW1_MODE)
__attribute__((section(".cave.ext.text")))                  /* .cave is nearly full in switch2 builds */
#endif
void s2_peer_uart_init_hook(void) {
    peer_uart_state_t *s = &peer_uart_ram;
    s->sent = s->wrap = s->suspect = s->frames = 0u;
    s->rx_mark = 0u;
    stock_uart_init();
}

/* Hooked at 0x10530 (replaces `tjl 0xfd8c`): every message to the peer MCU goes through here. */
void s2_peer_uart_send_hook(const uint8_t *msg, uint32_t len) {
    peer_uart_state_t *s = &peer_uart_ram;
    uint8_t frames = STICK_FRAMES;
    uint16_t rx = RX_BYTES;
    uint32_t pad = 0u, t0 = TICK();
    uint8_t *p = TX_BUF;

    /* Stock overwrites the buffer and drops the message when the last one is still being sent. */
    while (!TX_IDLE() && (uint32_t)(TICK() - t0) < TX_WAIT_TICKS) {}

    if (frames != s->frames) {
        s->frames = frames;
        s->rx_mark = rx;
        s->suspect = (uint8_t)(s->sent + (len + 1u) / 2u);
    } else if ((uint16_t)(rx - s->rx_mark) >= REPLAY_BYTES) {
        s->wrap = s->suspect;
    }

    if (msg[1] == CMD_IMU && len == IMU_REQ_LEN && (uint8_t)(s->wrap - s->sent - IMU_REQ_LEN) <= PAD_WHEN_LEFT)
        pad = PAD_LEN;
    *(uint32_t *)(void *)p = len + pad;
    p += 4;
    for (uint32_t i = 0; i < len; i++) *p++ = msg[i];
    for (uint32_t i = 0; i < pad; i++) *p++ = 0u;
    if (stock_uart_start(TX_BUF)) s->sent = (uint8_t)(s->sent + len + pad);
}
