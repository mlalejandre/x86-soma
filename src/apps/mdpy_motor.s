| SOMA_723_CREADOR_MD: el motor de los juegos de Mega Drive que se escriben en Python (m68k-linux-gnu-as -m68000; lo convierte en
| src/apps/mdpy_motor.h tools/mdpy_motor_hace.py). Va al principio de la ROM; detras, en 0x8000, el puente (src/apps/mdpy.c) pone
| la descripcion del juego ("MDPY"), las paletas, la letra, las imagenes, las listas y el codigo del juego (bytecode).
|
| El codigo del juego es una pila de enteros de 32 bits: a5 es por donde va, a4 la cima de la pila (crece hacia abajo), a3 las
| variables (cada una 4 bytes) y a2 el estado del motor. Las llamadas guardan la vuelta en la pila de la 68000. La interrupcion V
| manda los sprites por DMA, pone el desplazamiento, cuenta el sonido y avisa a espera(). Lo que toca el VDP desde el juego va con
| las interrupciones cerradas (la interrupcion V tambien lo usa).
|
| RAM: 0xFF0000 variables (4096) | 0xFF4000 listas | 0xFFC000-0xFFD000 pila del juego | 0xFFD000 sprites (80 x 8) | 0xFFD400 motor
|      | la pila de la 68000 baja desde 0xFFFE00.

        .equ    VARS,   0x00FF0000
        .equ    PILA,   0x00FFD000
        .equ    PILA_FIN, 0x00FFC000
        .equ    SPR,    0x00FFD000
        .equ    MOT,    0x00FFD400
        .equ    VDPD,   0x00C00000
        .equ    VDPC,   0x00C00004
        .equ    PSG,    0x00C00011
        .equ    DESC,   0x00008000
        .equ    NOPS,   35
        .equ    NSIS,   20
        | el estado del motor (a2)
        .equ    M_CUADROS, 0                | long
        .equ    M_AVISO,   4                | byte: hubo interrupcion V
        .equ    M_MANDO0,  6                | word
        .equ    M_MANDO1,  8                | word
        .equ    M_AZAR,    12               | long
        .equ    M_SCX,     16               | word
        .equ    M_SCY,     18               | word
        .equ    M_SON,     20               | 4 words: cuadros que le quedan a cada canal
        .equ    M_ERROR,   28               | word

        .text
        .long   0x00FFFE00, inicio
        .rept   26
        .long   fallo
        .endr
        .long   nada                        | 28: interrupcion H
        .long   nada
        .long   vint                        | 30: interrupcion V
        .rept   33
        .long   fallo
        .endr
        .ascii  "SEGA MEGA DRIVE "
        .ascii  "(C)SOMA 2026.DIC"
        .ascii  "JUEGO HECHO CON SOMA                            "
        .ascii  "JUEGO HECHO CON SOMA                            "
        .ascii  "GM 00000723-00"
        .word   0                           | suma (la pone el puente)
        .ascii  "J               "
        .long   0, 0x7FFFF, 0xFF0000, 0xFFFFFF   | el final de la ROM lo pone el puente
        .fill   12, 1, 0x20
        .fill   12, 1, 0x20
        .fill   40, 1, 0x20
        .ascii  "JUE             "

inicio:
        move.w  #0x2700, %sr
        move.b  0xA10001, %d0               | TMSS
        andi.b  #0x0F, %d0
        beq.s   1f
        move.l  #0x53454741, 0xA14000
1:      lea     MOT, %a2
        lea     VARS, %a3
        movea.l #PILA, %a4
        | la RAM a cero (todo menos la pila de la 68000)
        lea     0xFF0000, %a0
        move.w  #(0xFE00/4)-1, %d0
2:      clr.l   (%a0)+
        dbra    %d0, 2b
        move.l  #0x2A6D1F3B, M_AZAR(%a2)
        | el Z80 quieto (no tiene programa) y el PSG callado
        move.w  #0x100, 0xA11100
        move.w  #0x000, 0xA11200
        lea     PSG, %a0
        move.b  #0x9F, (%a0)
        move.b  #0xBF, (%a0)
        move.b  #0xDF, (%a0)
        move.b  #0xFF, (%a0)
        | los mandos: TH de salida
        move.b  #0x40, 0xA10009
        move.b  #0x40, 0xA1000B
        move.b  #0x40, 0xA10003
        move.b  #0x40, 0xA10005
        | el VDP
        lea     VDPC, %a0
        lea     regs(%pc), %a1
        moveq   #18, %d0
3:      move.w  (%a1)+, (%a0)
        dbra    %d0, 3b
        | la VRAM a cero
        move.l  #0x40000000, (%a0)
        lea     VDPD, %a1
        move.w  #0x8000-1, %d0
4:      move.w  #0, (%a1)
        dbra    %d0, 4b
        | la VSRAM a cero
        move.l  #0x40000010, (%a0)
        moveq   #39, %d0
5:      move.w  #0, (%a1)
        dbra    %d0, 5b
        | las paletas del juego
        movea.l DESC+8, %a6
        move.l  #0xC0000000, (%a0)
        moveq   #63, %d0
6:      move.w  (%a6)+, (%a1)
        dbra    %d0, 6b
        | la letra: 96 caracteres de 8x8 (1 bit) a casillas 0-95, en el color 15
        movea.l DESC+12, %a6
        move.l  #0x40000000, (%a0)
        move.w  #96*8-1, %d1
7:      move.b  (%a6)+, %d2
        moveq   #0, %d3
        moveq   #7, %d4
8:      lsl.l   #4, %d3
        lsl.b   #1, %d2
        bcc.s   9f
        ori.b   #0x0F, %d3
9:      dbra    %d4, 8b
        move.l  %d3, (%a1)
        dbra    %d1, 7b
        | las casillas del juego, desde la 128 (VRAM 0x1000)
        movea.l DESC+16, %a6
        move.l  DESC+20, %d1
        beq.s   11f
        move.l  #0x50000000, (%a0)
        lsl.l   #3, %d1                     | casillas x 8 longs
        subq.l  #1, %d1
10:     move.l  (%a6)+, (%a1)
        subq.l  #1, %d1
        bpl.s   10b
11:     | los sprites: todos enlazados y fuera de la pantalla
        lea     SPR, %a6
        moveq   #0, %d0
12:     move.w  #0, (%a6)+
        move.w  %d0, %d1
        addq.w  #1, %d1
        cmpi.w  #80, %d1
        bne.s   13f
        moveq   #0, %d1
13:     move.w  %d1, (%a6)+
        move.l  #0, (%a6)+
        addq.w  #1, %d0
        cmpi.w  #80, %d0
        bne.s   12b
        | los valores iniciales de las listas: (direccion, cuantos, valores...), hasta direccion 0
        movea.l DESC+36, %a6
14:     move.l  (%a6)+, %d0
        beq.s   16f
        movea.l %d0, %a0
        move.l  (%a6)+, %d1
        move.l  %d1, (%a0)+                 | la longitud va delante
        bra.s   17f
15:     move.l  (%a6)+, (%a0)+
17:     subq.l  #1, %d1
        bpl.s   15b
        bra.s   14b
16:     move.w  #0x2000, %sr
        movea.l DESC+24, %a5                | y a jugar
        bra     vm

regs:   .word   0x8004, 0x8174, 0x8230, 0x832C, 0x8407, 0x8578, 0x8600, 0x8700, 0x8800, 0x8900, 0x8AFF, 0x8B00, 0x8C81, 0x8D3F, 0x8E00, 0x8F02, 0x9001, 0x9100, 0x9200

| ================================================================ la interrupcion V
vint:
        movem.l %d0-%d2/%a0-%a2, -(%sp)
        lea     MOT, %a2
        lea     VDPC, %a0
        | los sprites, por DMA desde la RAM
        move.w  #0x9340, (%a0)              | 320 palabras
        move.w  #0x9401, (%a0)
        move.w  #0x9500, (%a0)              | desde 0xFFD000
        move.w  #0x96E8, (%a0)
        move.w  #0x977F, (%a0)
        move.l  #0x70000083, (%a0)          | a 0xF000
        | el desplazamiento del fondo (plano B): horizontal en 0xFC02, vertical en la VSRAM 2
        move.l  #0x7C020003, (%a0)
        move.w  M_SCX(%a2), %d0
        neg.w   %d0
        move.w  %d0, VDPD
        move.l  #0x40020010, (%a0)
        move.w  M_SCY(%a2), VDPD
        | el sonido: cuando se acaba lo que dura, se calla
        lea     PSG, %a1
        moveq   #3, %d1
        lea     M_SON(%a2), %a0
1:      move.w  (%a0), %d0
        beq.s   2f
        subq.w  #1, %d0
        move.w  %d0, (%a0)
        bne.s   2f
        move.w  %d1, %d2
        neg.w   %d2
        addq.w  #3, %d2                     | canal 3 - d1
        lsl.b   #5, %d2
        ori.b   #0x9F, %d2
        move.b  %d2, (%a1)
2:      addq.l  #2, %a0
        dbra    %d1, 1b
        addq.l  #1, M_CUADROS(%a2)
        st      M_AVISO(%a2)
        movem.l (%sp)+, %d0-%d2/%a0-%a2
nada:   rte
fallo:  move.w  #0x2700, %sr
        lea     MOT, %a2
        move.w  #1, M_ERROR(%a2)
        bra     error

| ================================================================ la maquina del juego
vm:     move.w  (%a5)+, %d0
        cmpi.w  #NOPS, %d0
        bhs     error_op
        add.w   %d0, %d0
        add.w   %d0, %d0
        lea     ops(%pc), %a0
        movea.l 0(%a0,%d0.w), %a0
        jmp     (%a0)

ops:    .long   op_fin, op_k, op_v, op_pv, op_suma, op_resta, op_por, op_div, op_mod, op_y, op_o, op_xo, op_izq, op_der
        .long   op_neg, op_no, op_inv, op_eq, op_ne, op_lt, op_le, op_gt, op_ge, op_salta, op_si0, op_sino0, op_llama, op_vuelve
        .long   op_lee, op_pon, op_sis, op_saca, op_dup, op_largo, op_trampa

op_fin: bsr     espera
        bra.s   op_fin
op_k:   move.l  (%a5)+, -(%a4)
        bra     vm
op_v:   move.w  (%a5)+, %d0
        add.w   %d0, %d0
        add.w   %d0, %d0
        move.l  0(%a3,%d0.w), -(%a4)
        bra     vm
op_pv:  move.w  (%a5)+, %d0
        add.w   %d0, %d0
        add.w   %d0, %d0
        move.l  (%a4)+, 0(%a3,%d0.w)
        bra     vm
op_suma: move.l (%a4)+, %d1
        add.l   %d1, (%a4)
        bra     vm
op_resta: move.l (%a4)+, %d1
        sub.l   %d1, (%a4)
        bra     vm
op_por: move.l  (%a4)+, %d1
        move.l  (%a4)+, %d0
        bsr     mul32
        move.l  %d0, -(%a4)
        bra     vm
op_div: move.l  (%a4)+, %d1
        move.l  (%a4)+, %d0
        bsr     div32
        move.l  %d0, -(%a4)
        bra     vm
op_mod: move.l  (%a4)+, %d1
        move.l  (%a4)+, %d0
        bsr     div32
        move.l  %d2, -(%a4)
        bra     vm
op_y:   move.l  (%a4)+, %d1
        and.l   %d1, (%a4)
        bra     vm
op_o:   move.l  (%a4)+, %d1
        or.l    %d1, (%a4)
        bra     vm
op_xo:  move.l  (%a4)+, %d1
        eor.l   %d1, (%a4)
        bra     vm
op_izq: move.l  (%a4)+, %d1
        move.l  (%a4), %d0
        andi.w  #31, %d1
        lsl.l   %d1, %d0
        move.l  %d0, (%a4)
        bra     vm
op_der: move.l  (%a4)+, %d1
        move.l  (%a4), %d0
        andi.w  #31, %d1
        asr.l   %d1, %d0
        move.l  %d0, (%a4)
        bra     vm
op_neg: neg.l   (%a4)
        bra     vm
op_no:  tst.l   (%a4)
        seq     %d0
        andi.l  #1, %d0
        move.l  %d0, (%a4)
        bra     vm
op_inv: not.l   (%a4)
        bra     vm
        | las comparaciones: 1 si se cumple, 0 si no
cmp_ini: move.l (%a4)+, %d1
        move.l  (%a4)+, %d0
        moveq   #0, %d2
        cmp.l   %d1, %d0
        rts
op_eq:  bsr.s   cmp_ini
        seq     %d2
        bra.s   cmp_fin
op_ne:  bsr.s   cmp_ini
        sne     %d2
        bra.s   cmp_fin
op_lt:  bsr.s   cmp_ini
        slt     %d2
        bra.s   cmp_fin
op_le:  bsr.s   cmp_ini
        sle     %d2
        bra.s   cmp_fin
op_gt:  bsr.s   cmp_ini
        sgt     %d2
        bra.s   cmp_fin
op_ge:  bsr.s   cmp_ini
        sge     %d2
cmp_fin: andi.l #1, %d2
        move.l  %d2, -(%a4)
        bra     vm
op_salta: movea.l (%a5), %a5
        bra     vm
op_si0: tst.l   (%a4)+                      | salta si es cero
        beq.s   op_salta
        addq.l  #4, %a5
        bra     vm
op_sino0: tst.l (%a4)+                      | salta si no es cero
        bne.s   op_salta
        addq.l  #4, %a5
        bra     vm
op_llama: movea.l (%a5)+, %a0
        cmpa.l  #0x00FFE800, %sp            | demasiadas llamadas anidadas
        bls     error_pila
        move.l  %a5, -(%sp)
        movea.l %a0, %a5
        bra     vm
op_vuelve: movea.l (%sp)+, %a5
        bra     vm
op_lee: movea.l (%a5)+, %a0                 | lista[i]: fuera de la lista vale 0
        move.l  (%a4), %d0
        cmp.l   (%a0), %d0
        bhs.s   1f
        lsl.l   #2, %d0
        move.l  4(%a0,%d0.l), (%a4)
        bra     vm
1:      clr.l   (%a4)
        bra     vm
op_pon: movea.l (%a5)+, %a0                 | lista[i] = v (fuera de la lista no hace nada)
        move.l  (%a4)+, %d1
        move.l  (%a4)+, %d0
        cmp.l   (%a0), %d0
        bhs     vm
        lsl.l   #2, %d0
        move.l  %d1, 4(%a0,%d0.l)
        bra     vm
op_sis: move.w  (%a5)+, %d0
        cmpi.w  #NSIS, %d0
        bhs     error_op
        add.w   %d0, %d0
        add.w   %d0, %d0
        lea     sis(%pc), %a0
        movea.l 0(%a0,%d0.w), %a0
        jsr     (%a0)
        cmpa.l  #PILA_FIN, %a4
        bls     error_pila
        bra     vm
op_saca: addq.l #4, %a4
        bra     vm
op_dup: move.l  (%a4), -(%a4)
        bra     vm
op_largo: movea.l (%a5)+, %a0
        move.l  (%a0), -(%a4)
        bra     vm
op_trampa: bra  error_op

| d0 = d0 x d1 (los 32 bits de abajo: igual con signo que sin el)
mul32:  movem.l %d2-%d3, -(%sp)
        move.l  %d0, %d2
        mulu.w  %d1, %d2                    | aL * bL
        move.l  %d0, %d3
        swap    %d3
        mulu.w  %d1, %d3                    | aH * bL
        swap    %d1
        mulu.w  %d1, %d0                    | aL * bH
        add.w   %d3, %d0
        swap    %d0
        clr.w   %d0
        add.l   %d2, %d0
        movem.l (%sp)+, %d2-%d3
        rts
| d0 / d1 con signo, cortando hacia cero: cociente en d0, resto en d2 (entre 0, 0 y 0)
div32:  movem.l %d3-%d5, -(%sp)
        moveq   #0, %d2
        tst.l   %d1
        bne.s   1f
        moveq   #0, %d0
        bra.s   9f
1:      moveq   #0, %d4                     | signo del cociente
        moveq   #0, %d5                     | signo del resto (el del dividendo)
        tst.l   %d0
        bpl.s   2f
        neg.l   %d0
        not.b   %d4
        not.b   %d5
2:      tst.l   %d1
        bpl.s   3f
        neg.l   %d1
        not.b   %d4
3:      moveq   #31, %d3
4:      add.l   %d0, %d0
        addx.l  %d2, %d2
        cmp.l   %d1, %d2
        blo.s   5f
        sub.l   %d1, %d2
        addq.l  #1, %d0
5:      dbra    %d3, 4b
        tst.b   %d4
        beq.s   6f
        neg.l   %d0
6:      tst.b   %d5
        beq.s   9f
        neg.l   %d2
9:      movem.l (%sp)+, %d3-%d5
        rts

| ================================================================ lo que el juego puede pedir (sis): cada una saca sus
| argumentos de la pila y deja un resultado (0 si no tiene)
sis:    .long   s_espera, s_sprite, s_oculta, s_fondo, s_texto, s_numero, s_limpia, s_mando, s_azar, s_color
        .long   s_sonido, s_ruido, s_desplaza, s_choca, s_cuadro, s_fondo_color, s_abs, s_min, s_max, s_rellena

s_espera: bsr.s espera
        clr.l   -(%a4)
        rts
espera: sf      M_AVISO(%a2)
1:      stop    #0x2000
        tst.b   M_AVISO(%a2)
        beq.s   1b
        | los mandos, al empezar el cuadro
        lea     0xA10003, %a0
        bsr.s   lee_mando
        move.w  %d0, M_MANDO0(%a2)
        lea     0xA10005, %a0
        bsr.s   lee_mando
        move.w  %d0, M_MANDO1(%a2)
        rts
lee_mando: move.b #0x40, (%a0)
        nop
        nop
        move.b  (%a0), %d1                  | ?1CBRLDU
        move.b  #0x00, (%a0)
        nop
        nop
        move.b  (%a0), %d2                  | ?0SA00DU
        move.b  #0x40, (%a0)
        not.b   %d1
        not.b   %d2
        moveq   #0, %d0
        move.b  %d1, %d0
        andi.w  #0x3F, %d0                  | arriba abajo izquierda derecha B C
        andi.w  #0x30, %d2
        lsl.w   #2, %d2                     | A (64) y Start (128)
        or.w    %d2, %d0
        rts

| sprite(n, x, y, imagen, paleta)
s_sprite: move.l (%a4)+, %d4                | paleta
        move.l  (%a4)+, %d3                 | imagen
        move.l  (%a4)+, %d2                 | y
        move.l  (%a4)+, %d1                 | x
        move.l  (%a4)+, %d0                 | n
        cmpi.l  #80, %d0
        bhs.s   9f
        bsr     imagen
        tst.w   %d5
        bmi.s   9f
        lea     SPR, %a0
        lsl.w   #3, %d0
        adda.w  %d0, %a0
        addi.w  #128, %d2
        andi.w  #0x3FF, %d2
        move.w  %d2, (%a0)
        cmpi.w  #4, %d6                     | los sprites, como mucho de 4 x 4 casillas
        bls.s   1f
        moveq   #4, %d6
1:      cmpi.w  #4, %d7
        bls.s   2f
        moveq   #4, %d7
2:      subq.w  #1, %d6
        subq.w  #1, %d7
        lsl.w   #2, %d6
        or.w    %d7, %d6
        move.b  %d6, 2(%a0)                 | el tamano; el enlace ya esta
        andi.w  #3, %d4
        ror.w   #3, %d4                     | paleta a los bits 13-14
        or.w    %d5, %d4
        move.w  %d4, 4(%a0)
        addi.w  #128, %d1
        andi.w  #0x1FF, %d1
        move.w  %d1, 6(%a0)
9:      clr.l   -(%a4)
        rts
| la imagen d3 (su numero): casilla en d5 (-1 si no existe), ancho en d6 y alto en d7 (en casillas)
imagen: movea.l DESC+40, %a1
        cmp.l   DESC+44, %d3
        bhs.s   1f
        move.w  %d3, %d5
        mulu.w  #6, %d5
        adda.w  %d5, %a1
        move.w  (%a1)+, %d5
        addi.w  #128, %d5
        move.w  (%a1)+, %d6
        move.w  (%a1)+, %d7
        rts
1:      moveq   #-1, %d5
        rts
s_oculta: move.l (%a4)+, %d0
        cmpi.l  #80, %d0
        bhs.s   1f
        lea     SPR, %a0
        lsl.w   #3, %d0
        clr.w   0(%a0,%d0.w)                | a la fila 0: fuera de la pantalla
1:      clr.l   -(%a4)
        rts
| fondo(x, y, imagen, paleta): la imagen en el plano B, en la casilla (x, y)
s_fondo: move.l (%a4)+, %d4
        move.l  (%a4)+, %d3
        move.l  (%a4)+, %d2
        move.l  (%a4)+, %d1
        bsr     imagen
        tst.w   %d5
        bmi.s   9f
        andi.w  #3, %d4
        ror.w   #3, %d4
        or.w    %d4, %d5                    | casilla + paleta
        move.w  #0xE000, %d0
        bsr     pon_bloque
9:      clr.l   -(%a4)
        rts
| pone en el plano (d0 = su direccion en la VRAM) un bloque de d6 x d7 casillas desde (d1, d2); las casillas van por columnas
| desde d5 (que ya lleva la paleta). No cambia ningun registro.
pon_bloque: move.w %sr, -(%sp)
        move.w  #0x2700, %sr
        movem.l %d0-%d7/%a0-%a1, -(%sp)
        andi.l  #0xFFFF, %d0
        movea.l %d0, %a0                    | la base del plano
        movea.w %d5, %a1                    | la casilla
        tst.w   %d6
        ble.s   9f
        tst.w   %d7
        ble.s   9f
        moveq   #0, %d3                     | columna
1:      moveq   #0, %d4                     | fila
2:      move.w  %d2, %d5
        add.w   %d4, %d5
        andi.w  #31, %d5
        lsl.w   #6, %d5
        move.w  %d1, %d0
        add.w   %d3, %d0
        andi.w  #63, %d0
        add.w   %d0, %d5
        add.w   %d5, %d5
        add.w   %a0, %d5
        move.l  %d3, -(%sp)
        move.w  %d5, %d3
        bsr     vram_dir
        move.l  (%sp)+, %d3
        move.w  %a1, VDPD
        addq.w  #1, %a1
        addq.w  #1, %d4
        cmp.w   %d7, %d4
        blo.s   2b
        addq.w  #1, %d3
        cmp.w   %d6, %d3
        blo.s   1b
9:      movem.l (%sp)+, %d0-%d7/%a0-%a1
        move.w  (%sp)+, %sr
        rts
s_texto: move.l (%a4)+, %a1                 | texto(x, y, "...")
        move.l  (%a4)+, %d2
        move.l  (%a4)+, %d1
        move.w  %sr, -(%sp)
        move.w  #0x2700, %sr
1:      moveq   #0, %d0
        move.b  (%a1)+, %d0
        beq.s   9f
        bsr     pon_letra
        addq.w  #1, %d1
        bra.s   1b
9:      move.w  (%sp)+, %sr
        clr.l   -(%a4)
        rts
| la letra d0 en la casilla (d1, d2) del plano A (con las interrupciones ya cerradas)
pon_letra: cmpi.w #40, %d1
        bhs.s   9f
        cmpi.w  #28, %d2
        bhs.s   9f
        subi.w  #32, %d0
        bcs.s   8f
        cmpi.w  #96, %d0
        blo.s   1f
8:      moveq   #0, %d0
1:      ori.w   #0x8000, %d0                | por delante de los sprites
        move.w  %d2, %d3
        lsl.w   #6, %d3
        add.w   %d1, %d3
        add.w   %d3, %d3
        addi.w  #0xC000, %d3
        bsr.s   vram_dir
        move.w  %d0, VDPD
9:      rts
| prepara la escritura en la VRAM, en la direccion d3 (no cambia ningun registro)
vram_dir: movem.l %d3-%d4, -(%sp)
        andi.l  #0xFFFF, %d3
        move.l  %d3, %d4
        andi.w  #0x3FFF, %d3
        swap    %d3
        lsr.w   #8, %d4
        lsr.w   #6, %d4
        or.w    %d4, %d3
        ori.l   #0x40000000, %d3
        move.l  %d3, VDPC
        movem.l (%sp)+, %d3-%d4
        rts
s_numero: move.l (%a4)+, %d5                | numero(x, y, valor)
        move.l  (%a4)+, %d2
        move.l  (%a4)+, %d1
        move.w  %sr, -(%sp)
        move.w  #0x2700, %sr
        lea     -16(%sp), %sp               | las cifras, al reves
        movea.l %sp, %a1
        tst.l   %d5
        bpl.s   1f
        neg.l   %d5
        moveq   #'-', %d0
        bsr     pon_letra
        addq.w  #1, %d1
1:      moveq   #0, %d6                     | cuantas
2:      move.l  %d5, %d0
        move.l  %d1, -(%sp)
        moveq   #10, %d1
        move.l  %d2, -(%sp)
        bsr     div32
        move.l  %d2, %d7
        move.l  (%sp)+, %d2
        move.l  (%sp)+, %d1
        move.l  %d0, %d5
        addi.b  #'0', %d7
        move.b  %d7, (%a1)+
        addq.w  #1, %d6
        tst.l   %d5
        bne.s   2b
3:      moveq   #0, %d0
        move.b  -(%a1), %d0
        bsr     pon_letra
        addq.w  #1, %d1
        subq.w  #1, %d6
        bne.s   3b
        moveq   #' ', %d0                   | un hueco detras (por si el numero se hace mas corto)
        bsr     pon_letra
        lea     16(%sp), %sp
        move.w  (%sp)+, %sr
        clr.l   -(%a4)
        rts
s_limpia: move.w %sr, -(%sp)
        move.w  #0x2700, %sr
        move.l  #0x40000003, VDPC           | el plano A (0xC000)
        move.w  #64*32-1, %d0
1:      move.w  #0, VDPD
        dbra    %d0, 1b
        move.w  (%sp)+, %sr
        clr.l   -(%a4)
        rts
s_mando: move.l (%a4)+, %d0
        moveq   #0, %d1
        move.w  M_MANDO0(%a2), %d1
        tst.l   %d0
        beq.s   1f
        move.w  M_MANDO1(%a2), %d1
1:      move.l  %d1, -(%a4)
        rts
s_azar: move.l  (%a4)+, %d1                 | 0 .. n-1 (xorshift de 32 bits)
        move.l  M_AZAR(%a2), %d0
        move.l  %d0, %d2
        lsl.l   #8, %d2
        lsl.l   #5, %d2
        eor.l   %d2, %d0
        move.l  %d0, %d2
        swap    %d2
        lsr.w   #1, %d2
        andi.l  #0x7FFF, %d2
        eor.l   %d2, %d0
        move.l  %d0, %d2
        lsl.l   #5, %d2
        eor.l   %d2, %d0
        move.l  %d0, M_AZAR(%a2)
        tst.l   %d1
        ble.s   1f
        lsr.l   #1, %d0
        bsr     div32
        move.l  %d2, -(%a4)
        rts
1:      clr.l   -(%a4)
        rts
| color(paleta, indice, 0xRGB): de 4 bits por componente a los 3 de la Mega Drive
s_color: move.l (%a4)+, %d2
        move.l  (%a4)+, %d1
        move.l  (%a4)+, %d0
        bsr.s   a_md
        andi.w  #3, %d0
        andi.w  #15, %d1
        lsl.w   #4, %d0
        add.w   %d1, %d0
        add.w   %d0, %d0
        move.w  %sr, -(%sp)
        move.w  #0x2700, %sr
        swap    %d0
        clr.w   %d0
        ori.l   #0xC0000000, %d0
        move.l  %d0, VDPC
        move.w  %d3, VDPD
        move.w  (%sp)+, %sr
        clr.l   -(%a4)
        rts
a_md:   moveq   #0, %d3                     | d2 = 0xRGB -> d3 = 0000BBB0GGG0RRR0
        move.w  %d2, %d4
        lsr.w   #8, %d4
        andi.w  #0xE, %d4                   | R
        or.w    %d4, %d3
        move.w  %d2, %d4
        andi.w  #0xE0, %d4                  | G
        or.w    %d4, %d3
        move.w  %d2, %d4
        andi.w  #0xE, %d4                   | B
        lsl.w   #8, %d4
        or.w    %d4, %d3
        rts
| sonido(canal, hz, cuadros): un tono en el canal 0-2 del PSG
s_sonido: move.l (%a4)+, %d3
        move.l  (%a4)+, %d1
        move.l  (%a4)+, %d0
        cmpi.l  #3, %d0
        bhs.s   9f
        cmpi.l  #110, %d1
        bge.s   1f
        move.l  #110, %d1
1:      move.l  %d0, -(%sp)
        move.l  #111860, %d0
        bsr     div32
        move.l  %d0, %d1                    | el periodo
        move.l  (%sp)+, %d0
        cmpi.l  #1023, %d1
        bls.s   2f
        move.l  #1023, %d1
2:      lea     PSG, %a0
        move.w  %d0, %d2
        lsl.b   #5, %d2
        move.b  %d1, %d4
        andi.b  #15, %d4
        or.b    %d2, %d4
        ori.b   #0x80, %d4
        move.b  %d4, (%a0)
        lsr.w   #4, %d1
        andi.b  #0x3F, %d1
        move.b  %d1, (%a0)
        move.b  %d2, %d4
        ori.b   #0x90, %d4                  | volumen al maximo
        move.b  %d4, (%a0)
        add.w   %d0, %d0
        move.w  %d3, M_SON(%a2,%d0.w)
9:      clr.l   -(%a4)
        rts
s_ruido: move.l (%a4)+, %d3                 | ruido(cuadros)
        lea     PSG, %a0
        move.b  #0xE5, (%a0)                | ruido blanco
        move.b  #0xF0, (%a0)
        move.w  %d3, M_SON+6(%a2)
        clr.l   -(%a4)
        rts
s_desplaza: move.l (%a4)+, %d1
        move.l  (%a4)+, %d0
        move.w  %d0, M_SCX(%a2)
        move.w  %d1, M_SCY(%a2)
        clr.l   -(%a4)
        rts
| choca(x1, y1, an1, al1, x2, y2, an2, al2): 1 si los dos rectangulos se tocan
s_choca: movem.l (%a4)+, %d0-%d7            | d0 = al2, d1 = an2, d2 = y2, d3 = x2, d4 = al1, d5 = an1, d6 = y1, d7 = x1
        movea.l %d3, %a0                    | x1 < x2 + an2
        adda.l  %d1, %a0
        cmp.l   %a0, %d7
        bge.s   8f
        movea.l %d7, %a0                    | x2 < x1 + an1
        adda.l  %d5, %a0
        cmp.l   %a0, %d3
        bge.s   8f
        movea.l %d2, %a0                    | y1 < y2 + al2
        adda.l  %d0, %a0
        cmp.l   %a0, %d6
        bge.s   8f
        movea.l %d6, %a0                    | y2 < y1 + al1
        adda.l  %d4, %a0
        cmp.l   %a0, %d2
        bge.s   8f
        move.l  #1, -(%a4)
        rts
8:      clr.l   -(%a4)
        rts
s_cuadro: move.l M_CUADROS(%a2), -(%a4)
        rts
s_fondo_color: move.l (%a4)+, %d2           | el color del fondo (el 0 de la paleta 0)
        bsr     a_md
        move.w  %sr, -(%sp)
        move.w  #0x2700, %sr
        move.l  #0xC0000000, VDPC
        move.w  %d3, VDPD
        move.w  (%sp)+, %sr
        clr.l   -(%a4)
        rts
s_abs:  tst.l   (%a4)
        bpl.s   1f
        neg.l   (%a4)
1:      rts
s_min:  move.l  (%a4)+, %d1
        cmp.l   (%a4), %d1
        bge.s   1f
        move.l  %d1, (%a4)
1:      rts
s_max:  move.l  (%a4)+, %d1
        cmp.l   (%a4), %d1
        ble.s   1f
        move.l  %d1, (%a4)
1:      rts
| rellena(imagen, paleta): todo el plano B con la imagen, repetida
s_rellena: move.l (%a4)+, %d4
        move.l  (%a4)+, %d3
        bsr     imagen
        tst.w   %d5
        bmi.s   9f
        andi.w  #3, %d4
        ror.w   #3, %d4
        or.w    %d4, %d5
        move.w  #0xE000, %d0
        moveq   #0, %d2
1:      moveq   #0, %d1
2:      bsr     pon_bloque
        add.w   %d6, %d1
        cmpi.w  #64, %d1
        blo.s   2b
        add.w   %d7, %d2
        cmpi.w  #32, %d2
        blo.s   1b
9:      clr.l   -(%a4)
        rts

| ================================================================ fallos: un aviso en la pantalla y quieto
error_op: move.w #2, M_ERROR(%a2)
        bra.s   error
error_pila: move.w #3, M_ERROR(%a2)
error:  move.w  #0x2700, %sr
        lea     MOT, %a2
        lea     txt_error(%pc), %a1
        moveq   #2, %d1
        moveq   #2, %d2
1:      moveq   #0, %d0
        move.b  (%a1)+, %d0
        beq.s   2f
        bsr     pon_letra
        addq.w  #1, %d1
        bra.s   1b
2:      move.w  M_ERROR(%a2), %d0
        addi.w  #'0', %d0
        bsr     pon_letra
3:      bra.s   3b
txt_error: .asciz "EL JUEGO SE HA PARADO: FALLO "
        .even
