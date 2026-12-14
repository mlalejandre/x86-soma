@ SOMA_781_DECO_GBA: el arranque del cartucho de prueba (ARM): las pilas y el salto a main (Thumb) por un literal
    .section .text.inicio, "ax"
    .arm
    .global _start
_start:
    b reset
    .fill 156, 1, 0          @ el logo (la BIOS de SOMA no lo mira)
    .ascii "SOMA PRUEBA "     @ titulo (12)
    .ascii "SOMA"            @ codigo
    .ascii "01"              @ fabricante
    .byte 0x96, 0, 0
    .fill 7, 1, 0
    .byte 0                  @ version
    .byte 0                  @ comprobacion (se pone luego)
    .byte 0, 0
reset:
    mov r0, #0x12
    msr cpsr_fc, r0
    ldr sp, =0x03007FA0
    mov r0, #0x1F
    msr cpsr_fc, r0
    ldr sp, =0x03007F00
    ldr r0, =main
    mov lr, pc
    bx r0
cuelga:
    b cuelga
    .ltorg
