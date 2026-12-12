| SOMA_711_32X: la parte de la 68000 del cartucho de prueba del 32X (m68k-linux-gnu-as -m68000; lo junta tests/asm/s32x_711_hace.py
| con la de los SH-2, que va en 0x2000). Arranca como un cartucho de Mega Drive, enciende el adaptador y sigue en 0x880000; espera
| a los SH-2 ("M_OK", "S_OK"), prepara el VDP de la Mega Drive (dos columnas de casillas blancas sobre fondo negro), da el VDP del
| 32X a los SH-2, manda 16 palabras por la cola DREQ, tres interrupciones CMD al esclavo, mira los bancos del cartucho y, al final,
| pasa el mando al maestro (registro de comunicacion 7). Resultados en la RAM (0xFF0000).
        .text
        .long   0x00FFFF00, inicio
        .rept   62
        .long   otros
        .endr
        .ascii  "SEGA 32X        "
        .ascii  "(C)SOMA 2026.DIC"
        .ascii  "SOMA 32X PRUEBA                                 "
        .ascii  "SOMA 32X PRUEBA                                 "
        .ascii  "GM 00000711-00"
        .word   0
        .ascii  "J6              "
        .long   0, 0xFFFF, 0xFF0000, 0xFFFFFF
        .fill   12, 1, 0x20
        .fill   12, 1, 0x20
        .fill   40, 1, 0x20
        .ascii  "JUE             "
        | 0x200: la tabla de saltos de los vectores con el adaptador encendido (0x880200 + (n - 1) * 6)
        .irp    n,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29
        jmp     (0x880000 + otros).l
        .endr
        jmp     (0x880000 + vint).l                    | 30: la interrupcion V (nivel 6)
        .irp    n,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47
        jmp     (0x880000 + otros).l
        .endr
        .org    0x3C0
        .ascii  "MARS CHECK MODE "
        .long   0
        .long   0x2000                                  | el programa de los SH-2 en la ROM
        .long   0                                       | a la SDRAM, desde el principio
        .long   0                                       | tamano (lo pone s32x_711_hace.py)
        .long   0, 0                                    | arranque del maestro y del esclavo (idem)
        .long   0x06000000, 0x06000200                  | VBR de cada uno
        .org    0x400
inicio:
        move.w  #0x2700, %sr
        move.b  #3, 0xA15101                            | ADEN y nRES: los SH-2 arrancan
        jmp     (0x880000 + sigue).l
sigue:
        cmpi.l  #0x4D415253, 0xA130EC                   | "MARS"
        beq.s   1f
        move.w  #0xBAD1, 0xFF0004
1:      cmpi.l  #0x4D5F4F4B, 0xA15120                   | "M_OK"
        bne.s   1b
2:      cmpi.l  #0x535F4F4B, 0xA15124                   | "S_OK"
        bne.s   2b
        clr.l   0xA15120
        clr.l   0xA15124
        lea     0xC00004, %a0
        lea     0xC00000, %a1
        move.w  #0x8004, (%a0)
        move.w  #0x8174, (%a0)                          | imagen, interrupcion V, modo 5
        move.w  #0x8230, (%a0)                          | plano A en 0xC000
        move.w  #0x8407, (%a0)                          | plano B en 0xE000
        move.w  #0x8700, (%a0)                          | fondo: el color 0
        move.w  #0x8C81, (%a0)                          | 320 puntos
        move.w  #0x8F02, (%a0)
        move.w  #0x9001, (%a0)                          | planos de 64x32
        move.l  #0xC0000000, (%a0)                      | CRAM: negro y blanco
        move.w  #0x0000, (%a1)
        move.w  #0x0EEE, (%a1)
        move.l  #0x40200000, (%a0)                      | la casilla 1, toda del color 1
        moveq   #7, %d0
3:      move.l  #0x11111111, (%a1)
        dbra    %d0, 3b
        moveq   #27, %d1                                | 28 filas: columnas 8-11 y 28-31 del plano A
        move.l  #0x40100003, %d2                        | 0xC000 + 8 * 2
4:      move.l  %d2, (%a0)
        move.l  #0x00010001, (%a1)
        move.l  #0x00010001, (%a1)
        move.l  %d2, %d3
        add.l   #0x00280000, %d3                        | + 20 columnas
        move.l  %d3, (%a0)
        move.l  #0x00010001, (%a1)
        move.l  #0x00010001, (%a1)
        add.l   #0x00800000, %d2                        | siguiente fila (128 bytes)
        dbra    %d1, 4b
        move.b  #0x80, 0xA15100                         | FM: el VDP del 32X para los SH-2
5:      cmpi.w  #1, 0xA1512C                            | el maestro tiene la DMA lista
        bne.s   5b
        move.w  #16, 0xA15110
        move.w  #4, 0xA15106                            | 68S
        moveq   #15, %d0
        move.w  #0x1000, %d1
6:      btst    #7, 0xA15107                            | cola llena
        bne.s   6b
        move.w  %d1, 0xA15112
        addq.w  #1, %d1
        dbra    %d0, 6b
7:      cmpi.w  #2, 0xA1512C
        bne.s   7b
        moveq   #2, %d2                                 | tres CMD al esclavo
8:      move.w  #2, 0xA15102
9:      btst    #1, 0xA15103
        bne.s   9b
        dbra    %d2, 8b
        move.l  0x880100, 0xFF0014                      | "SEGA" por la ventana fija
        move.l  0x900100, 0xFF0018                      | y por la del banco 0
        move.w  #0x600D, 0xFF0004
        move.w  #0x2000, %sr
10:     move.b  #0x40, 0xA10009
        move.b  #0x40, 0xA10003
        nop
        nop
        move.b  0xA10003, %d0
        not.b   %d0
        andi.w  #0x3F, %d0
        move.w  %d0, 0xA1512E
        bra.s   10b
vint:
        addq.l  #1, 0xFF0000
        rte
otros:
        rte
        .org    0x2000
