    .section .vectors,"a"
    .long 0x00FFFE00, _start
    .rept 22
    .long _excepcion
    .endr
    .long _excepcion, _excepcion, _excepcion, _excepcion   /* 24-27: espuria, nivel 1-3 */
    .long _hint, _excepcion, _vint, _excepcion             /* 28: nivel 4 (H), 29: 5, 30: 6 (V), 31: 7 */
    .rept 32
    .long _excepcion
    .endr
    .section .header,"a"
    .ascii "SEGA MEGA DRIVE "
    .ascii "(C)SOMA 2026.NOV"
    .ascii "PRUEBA SOMA                                     "
    .ascii "PRUEBA SOMA                                     "
    .ascii "GM 00000000-00"
    .word 0
    .ascii "J               "
    .long 0, 0x3FFFFF, 0xFF0000, 0xFFFFFF
    .ascii "            "
    .ascii "            "
    .ascii "                                        "
    .ascii "JUE             "
    .text
    .globl _start
_start:
    move.w #0x2700, %sr
    move.b 0xA10001, %d0
    andi.b #0x0F, %d0
    beq.s 1f
    move.l #0x53454741, 0xA14000
1:  lea 0x00FFFE00, %sp
    /* bss a cero y data */
    lea __bss_start, %a0
    lea __bss_end, %a1
2:  cmpa.l %a1, %a0
    bcc.s 3f
    clr.b (%a0)+
    bra.s 2b
3:  lea __data_rom, %a0
    lea __data_start, %a1
    lea __data_end, %a2
4:  cmpa.l %a2, %a1
    bcc.s 5f
    move.b (%a0)+, (%a1)+
    bra.s 4b
5:  jsr main
6:  bra.s 6b
_excepcion:
    rte
_vint:
    movem.l %d0-%d1/%a0-%a1, -(%sp)
    jsr vint
    movem.l (%sp)+, %d0-%d1/%a0-%a1
    rte
_hint:
    movem.l %d0-%d1/%a0-%a1, -(%sp)
    jsr hint
    movem.l (%sp)+, %d0-%d1/%a0-%a1
    rte
