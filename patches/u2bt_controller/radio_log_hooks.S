    .syntax unified
    .cpu cortex-m0
    .thumb
    .text
/* Called by a BL at 0x0101a646 in the stock event handler, r0 = interval in ms. The handler has the event
 * data on its stack at sp + 0x220: pass that as the second argument. */
    .global log_sniff_entry
    .thumb_func
log_sniff_entry:
    add  r1, sp, #0x220
    ldr  r2, =log_sniff
    bx   r2
    .ltorg
