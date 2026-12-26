/*
 * U2W v1.10 controller: attach the latest IMU sample to 2.4G stick packets (see rf_combo.h).
 *
 * Stock queues stick (type 5) and IMU (type 6) packets in one 4-slot ring and sends the oldest once
 * per exchange until it is ACKed. With a capable dongle the IMU sample is kept outside the ring and
 * attached when a stick packet is built; it gets its own packet when the ring is empty, and once
 * every 256 combined packets because only standalone IMU packets carry the battery level.
 *
 * All four hooks run in the main loop, so the state needs no locking.
 */
#include "rf_combo.h"
#include "s2_state.h"

#ifdef HOST_TEST
extern uint8_t rf_host_ram[];             /* mocks 0x846000..0x848000 */
extern uint8_t *rf_host_rx;
extern rf_combo_state_t rf_combo_ram;
#define RF_MEM(a) (&rf_host_ram[(a) - 0x00846000u])
#define RF_RX_BUF rf_host_rx
#else
extern rf_combo_state_t rf_combo_ram;     /* link.ld: reserved above the stack */
#define RF_MEM(a) ((uint8_t *)(a))
#define RF_RX_BUF (*(uint8_t *volatile *)0x0084616cu)
#endif

/* .cave is nearly full in switch2 builds; switch1 has room there and no .cave_ext. */
#if defined(HOST_TEST) || defined(SW1_MODE)
#define RF_CODE
#else
#define RF_CODE __attribute__((section(".cave.ext.text")))
#endif

#define RF_TYPE_IMU         6u
#define RF_STICK_DATA_LEN   16u     /* stock copies 16 bytes; the sum overwrites the last two */
#define RF_COMBO_MAX_FAILS  3u      /* unACKed combined packets before one plain attempt */
#define RF_ACK_TIMEOUT_US   590u    /* stock's own value for its 28-byte type 0xae */

#define RF_TX_HDR      RF_MEM(0x00846fd8u)              /* u32 DMA length, u8 RF length, payload */
#define RF_TX_TOTAL    (*(volatile uint32_t *)RF_MEM(0x00846168u))
#define RF_CHAN_IDX    (*(volatile uint8_t  *)RF_MEM(0x00846178u))
#define RF_CHAN_STATE  (*(volatile uint8_t  *)RF_MEM(0x00846179u))
#define RF_RING_TAIL   (*(volatile uint32_t *)RF_MEM(0x008461d0u))
#define RF_RING_HEAD   (*(volatile uint32_t *)RF_MEM(0x008461d4u))
#define RF_RING_TYPE(n) (*(volatile uint8_t *)RF_MEM(0x00847034u + ((n) & 3u) * 20u))
#define RF_CHAN_TX     ((volatile uint16_t  *)RF_MEM(0x0084701au))

extern int   stock_rf_24g_tx(uint32_t type, const void *buf, uint32_t len, uint32_t arg);
extern void *stock_rf_ring_head(void);
extern void  stock_rf_stick_send(const uint8_t *data, uint32_t len);
extern void  stock_rf_stick_build(uint8_t *pkt, const uint8_t *data, uint32_t len);
extern void  stock_rf_start(const uint8_t *pkt, uint32_t len, uint32_t timeout_us);
extern void  stock_rf_set_link(uint32_t up);

RF_CODE void s2_rf_combo_init(void) {
    rf_combo_ram.cap = 0u;
    rf_combo_ram.fresh = 0u;
    rf_combo_ram.inflight = 0u;
    rf_combo_ram.fails = 0u;
    rf_combo_ram.since = 0u;
}

/* A standalone sample is still queued: nothing newer may overtake it. */
static inline int rf_imu_queued(void) {
    for (uint32_t n = RF_RING_TAIL; n != RF_RING_HEAD; n++)
        if (RF_RING_TYPE(n) == RF_TYPE_IMU) return 1;
    return 0;
}

/* Hooked at 0xe4d6 (IMU reply callback 0xe4cc, replaces `tjl 0x1360`). */
RF_CODE int s2_rf_imu_tx_hook(uint32_t type, const uint8_t *imu, uint32_t len, uint32_t arg) {
    rf_combo_state_t *s = &rf_combo_ram;
    if (!s->cap || len != RF_IMU_LEN) return stock_rf_24g_tx(type, imu, len, arg);
    for (uint32_t i = 0; i < RF_IMU_LEN; i++) s->imu[i] = imu[i];
    if (s->since == 0u && !rf_imu_queued() && stock_rf_24g_tx(type, imu, len, arg)) {
        s->since = 1u;
        s->fresh = 0u;
    } else {
        s->fresh = 1u;
    }
    return 1;
}

/* Hooked at RAM 0x02ee (2.4G scheduler, replaces `tjl 0x13d8`): runs once before every exchange. */
RF_CODE void *s2_rf_ring_head_hook(void) {
    rf_combo_state_t *s = &rf_combo_ram;
    if (s->inflight) {                    /* the last combined packet was never ACKed */
        s->inflight = 0u;
        s->fresh = 1u;                    /* resend its sample, or a newer one */
        if (s->fails < RF_COMBO_MAX_FAILS) s->fails++;
    }
    void *head = stock_rf_ring_head();
    if (head || !s->fresh) return head;
    if (stock_rf_24g_tx(RF_TYPE_IMU, s->imu, RF_IMU_LEN, 0u)) {
        s->fresh = 0u;
        s->since = 1u;
    }
    return stock_rf_ring_head();
}

/* Hooked at RAM 0x0372 (replaces `tjl 0xe40`): send the queued stick packet, with IMU if there is any. */
RF_CODE void s2_rf_stick_send_hook(const uint8_t *data, uint32_t len) {
    rf_combo_state_t *s = &rf_combo_ram;
    if (!s->cap || !s->fresh || s->fails >= RF_COMBO_MAX_FAILS || len != RF_STICK_DATA_LEN ||
        rf_imu_queued()) {
        stock_rf_stick_send(data, len);
        return;
    }
    uint8_t pkt[RF_COMBO_LEN + 1u];
    stock_rf_stick_build(pkt, data, len);
    rf_combo_pack(pkt, s->imu);
    s->fresh = 0u;
    s->inflight = 1u;
    s->since++;

    /* Same bookkeeping as stock 0xe40. */
    *(volatile uint32_t *)RF_TX_HDR = RF_COMBO_LEN + 1u;
    ((volatile uint8_t *)RF_TX_HDR)[4] = RF_COMBO_LEN;
    RF_CHAN_TX[RF_CHAN_IDX]++;
    RF_TX_TOTAL++;
    if (RF_CHAN_STATE == 1u) RF_CHAN_STATE = 2u;
    stock_rf_start(pkt, RF_COMBO_LEN, RF_ACK_TIMEOUT_US);
}

/* Hooked at RAM 0x0cae (replaces `tjl 0xfea4`): an ACK with a valid checksum has arrived. */
RF_CODE void s2_rf_ack_hook(uint32_t up) {
    rf_combo_state_t *s = &rf_combo_ram;
    s->inflight = 0u;
    s->fails = 0u;
    s->cap = RF_RX_BUF[5u + RF_COMBO_ACK_OFF] == RF_COMBO_CAP;
    stock_rf_set_link(up);
}
