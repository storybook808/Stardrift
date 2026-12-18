    .section .header, "ax"
    .arm
    .global _start
_start:
    b       reset
    .fill   156, 1, 0           @ logo area (not checked by emulators)
    .ascii  "STARDRIFT   "      @ title, 12 bytes
    .ascii  "CSDE"              @ game code
    .ascii  "00"                @ maker code
    .byte   0x96, 0x00, 0x00
    .fill   7, 1, 0
    .byte   0x00                @ version
    .byte   0x00                @ complement (fixed by build script)
    .fill   2, 1, 0

reset:
    @ IRQ mode stack
    mov     r0, #0x12
    msr     cpsr_c, r0
    ldr     sp, =0x03007FA0
    @ System mode stack
    mov     r0, #0x1F
    msr     cpsr_c, r0
    ldr     sp, =0x03007F00

    @ copy .data from ROM to IWRAM
    ldr     r0, =__data_lma
    ldr     r1, =__data_start
    ldr     r2, =__data_end
1:  cmp     r1, r2
    ldrlt   r3, [r0], #4
    strlt   r3, [r1], #4
    blt     1b

    @ clear .bss
    ldr     r1, =__bss_start
    ldr     r2, =__bss_end
    mov     r3, #0
2:  cmp     r1, r2
    strlt   r3, [r1], #4
    blt     2b

    @ clear EWRAM variables
    ldr     r1, =__ewram_start
    ldr     r2, =__ewram_end
4:  cmp     r1, r2
    strlt   r3, [r1], #4
    blt     4b

    ldr     r0, =main
    mov     lr, pc
    bx      r0
3:  b       3b
    .pool
