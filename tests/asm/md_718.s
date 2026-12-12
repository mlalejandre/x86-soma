| SOMA_718_MD_FLUIDEZ: cartucho de prueba de Mega Drive con mucho en pantalla (m68k-linux-gnu-as -m68000; lo pone en
| tests/md_rom_718.py tests/asm/md_718_hace.py). Como un juego de accion: 80 sprites de 32x32 (muchos en las mismas lineas) que se
| mueven en cada cuadro, y en la interrupcion V dos DMA de la 68000 a la VRAM: la tabla de sprites (320 palabras) y 4 KB de
| casillas (2048 palabras). El bucle principal cuenta vueltas: cuantas caben en un cuadro dice cuanto tiempo le deja la DMA al juego.
| RAM: 0xFF0000 cuadros (palabra), 0xFF0002 vueltas del ultimo cuadro (larga), 0xFF0006 aviso de cuadro nuevo, 0xFF1000 sprites.
        .text
        .long   0x00FFFE00, inicio
        .rept   26
        .long   otros
        .endr
        .long   otros                                   | 28: interrupcion H (no se usa)
        .long   otros
        .long   vint                                    | 30: interrupcion V (nivel 6)
        .rept   33
        .long   otros
        .endr
        .ascii  "SEGA MEGA DRIVE "
        .ascii  "(C)SOMA 2026.DIC"
        .ascii  "SOMA PRUEBA DE FLUIDEZ                          "
        .ascii  "SOMA PRUEBA DE FLUIDEZ                          "
        .ascii  "GM 00000718-00"
        .word   0
        .ascii  "J               "
        .long   0, 0x10FFF, 0xFF0000, 0xFFFFFF
        .fill   12, 1, 0x20
        .fill   12, 1, 0x20
        .fill   40, 1, 0x20
        .ascii  "JUE             "
inicio:
        move.w  #0x2700, %sr
        lea     0xC00004, %a0
        lea     0xC00000, %a1
        move.w  #0x8004, (%a0)
        move.w  #0x8174, (%a0)                          | imagen, interrupcion V, DMA, modo 5
        move.w  #0x8230, (%a0)                          | plano A en 0xC000
        move.w  #0x8407, (%a0)                          | plano B en 0xE000
        move.w  #0x8578, (%a0)                          | sprites en 0xF000
        move.w  #0x8700, (%a0)
        move.w  #0x8B00, (%a0)
        move.w  #0x8C81, (%a0)                          | 40 columnas
        move.w  #0x8D3F, (%a0)                          | desplazamiento H en 0xFC00
        move.w  #0x8F02, (%a0)
        move.w  #0x9001, (%a0)                          | planos de 64x32
        move.l  #0xC0000000, (%a0)                      | la paleta 0
        moveq   #15, %d0
        move.w  #0x0000, %d1
1:      move.w  %d1, (%a1)
        addi.w  #0x0222, %d1
        dbra    %d0, 1b
        | la tabla de sprites en la RAM: 80 de 4x4 casillas, enlazados, en 6 bandas de lineas (se pisan muchos)
        lea     0xFF1000, %a2
        moveq   #0, %d0                                 | numero de sprite
2:      move.w  %d0, %d1
        andi.w  #7, %d1
        mulu    #24, %d1
        addi.w  #136, %d1
        move.w  %d1, (%a2)+                             | y
        move.w  %d0, %d1
        addq.w  #1, %d1
        cmpi.w  #80, %d1
        bne.s   3f
        moveq   #0, %d1                                 | el ultimo no enlaza
3:      ori.w   #0x0F00, %d1                            | 4x4
        move.w  %d1, (%a2)+
        move.w  %d0, %d1
        andi.w  #7, %d1
        lsl.w   #4, %d1
        addq.w  #1, %d1
        move.w  %d1, (%a2)+                             | casilla
        move.w  %d0, %d1
        mulu    #13, %d1
        andi.w  #0xFF, %d1
        addi.w  #128, %d1
        move.w  %d1, (%a2)+                             | x
        addq.w  #1, %d0
        cmpi.w  #80, %d0
        bne.s   2b
        moveq   #0, %d7
        move.w  #0x2000, %sr
bucle:
        addq.l  #1, %d7
        tst.b   0xFF0006
        beq.s   bucle
        clr.b   0xFF0006
        move.l  %d7, 0xFF0002
        moveq   #0, %d7
        lea     0xFF1006, %a2                           | todos un punto a la derecha, como un juego que mueve sus objetos
        moveq   #79, %d0
4:      addq.w  #1, (%a2)
        addq.l  #8, %a2
        dbra    %d0, 4b
        bra.s   bucle
vint:
        movem.l %d0-%d1/%a0-%a1, -(%sp)
        lea     0xC00004, %a0
        move.w  #0x9340, (%a0)                          | 320 palabras
        move.w  #0x9401, (%a0)
        move.w  #0x9500, (%a0)                          | desde 0xFF1000
        move.w  #0x9688, (%a0)
        move.w  #0x977F, (%a0)
        move.l  #0x70000083, (%a0)                      | a la VRAM 0xF000, con DMA
        move.w  #0x9300, (%a0)                          | 2048 palabras
        move.w  #0x9408, (%a0)
        move.w  #0x9500, (%a0)                          | desde 0x010000 (la ROM)
        move.w  #0x9680, (%a0)
        move.w  #0x9700, (%a0)
        move.l  #0x40200080, (%a0)                      | a la VRAM 0x0020, con DMA
        addq.w  #1, 0xFF0000
        st      0xFF0006
        movem.l (%sp)+, %d0-%d1/%a0-%a1
        rte
otros:
        rte
        .org    0x10000
        .rept   256                                     | 4 KB de casillas
        .long   0x11223344, 0x55667788, 0x99AABBCC, 0xDDEEFF11
        .endr
