    .syntax unified
    .cpu cortex-m0
    .thumb
    .text
/* Called by a BL placed over `movs r4, #0; b.n 0x0101f26a` at 0x0101f25c
 * in the stock selector (the "slider at Bluetooth" branch). Reads the
 * magic-tagged BT mode word at 0x00029400 (0xB7000000 | mode, where mode
 * is 0 = Switch, 1 = D-Input, 3 = Xbox), sets r4 accordingly (defaulting
 * to 0 if uninitialized/invalid), and resumes at 0x0101f26a.
 * r0 is dead at 0x0101f26a (reloaded immediately). */
    .global elite_bt_mode
    .thumb_func
elite_bt_mode:
    ldr  r4, =0x00029400
    ldr  r4, [r4]
    ldr  r0, =0xB7000000
    eors r4, r0
    cmp  r4, #3
    bls  1f
    movs r4, #0
1:  mov  r0, lr
    adds r0, #10            /* lr = 0x0101f261 -> 0x0101f26b */
    bx   r0
    .ltorg
