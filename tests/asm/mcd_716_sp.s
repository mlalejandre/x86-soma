| SOMA_716_MEGACD: el SP del disco de prueba (CPU secundaria, se carga en $6000). Con la BIOS de SOMA: lee un sector por el CDC
| (CDCTRN) y otro con DMA a la Word RAM, pone la pista 2, toca el PCM, escribe y lee la memoria de partidas, usa el temporizador
| (INT3) y el procesador de graficos; deja los resultados en COMSTAT1..7 y $C0DE en COMSTAT0.
        .equ    CDBIOS, 0x5F22
        .equ    BURAM, 0x5F16
        .equ    VSYNC, 0x5F10
        .equ    INT2C, 0x7F000
        .equ    INT3C, 0x7F004
        .text
cab:    .ascii  "MAIN-SUBCPU"
        dc.b    0
        dc.w    0x0100, 0
        dc.l    0, fin - cab, tabla - cab, 0
tabla:  dc.w    sp_init - tabla, sp_main - tabla, sp_int2 - tabla, sp_user - tabla, 0
sp_init:
        clr.l   INT2C
        clr.l   INT3C
sp_user:
        rts
sp_int2:
        addq.l  #1, INT2C
        rts
int3:   addq.l  #1, INT3C
        rte
sp_main:
1:      cmp.w   #1, 0xFF8010              | COMCMD0
        bne.s   1b
        move.w  0x10000, 0xFF8022         | COMSTAT1: lo que puso la principal
        | un sector por el CDC, a la RAM de programa (CDCTRN)
        move.w  #0x89, %d0
        jsr     CDBIOS                    | CDCSTOP
        move.b  #3, 0xFF8004              | destino: lectura de la secundaria
        lea     lee20, %a0
        move.w  #0x20, %d0
        jsr     CDBIOS                    | ROMREADN 20, 1
2:      jsr     VSYNC
        move.w  #0x8A, %d0
        jsr     CDBIOS                    | CDCSTAT
        bcs.s   2b
        move.w  #0x8B, %d0
        jsr     CDBIOS                    | CDCREAD
        move.l  %d0, 0x40800              | la cabecera
        lea     0x40000, %a0
        lea     0x40804, %a1
        move.w  #0x8C, %d0
        jsr     CDBIOS                    | CDCTRN
        move.w  #0x8D, %d0
        jsr     CDBIOS                    | CDCACK
        move.w  0x40000, 0xFF8024         | COMSTAT2: el principio del sector 20
        | otro con DMA a la Word RAM ($10000)
        move.b  #7, 0xFF8004
        move.w  #0x2000, 0xFF800A
        lea     lee21, %a0
        move.w  #0x20, %d0
        jsr     CDBIOS
3:      jsr     VSYNC
        move.w  #0x8A, %d0
        jsr     CDBIOS
        bcs.s   3b
        move.w  #0x8B, %d0
        jsr     CDBIOS
4:      btst    #7, 0xFF8004              | EDT
        beq.s   4b
        move.w  #0x8D, %d0
        jsr     CDBIOS
        | la pista 2 del CD
        lea     pista2, %a0
        move.w  #0x11, %d0
        jsr     CDBIOS                    | MSCPLAY
        | el PCM: canal 0, una onda cuadrada en el banco 0
        move.b  #0x80, 0xFF000F           | encendido, ventana en el banco 0
        lea     0xFF2001, %a0
        move.w  #2047, %d1
5:      move.b  #0xC0, (%a0)
        addq.l  #2, %a0
        move.b  #0x40, (%a0)
        addq.l  #2, %a0
        dbra    %d1, 5b
        move.b  #0xC0, 0xFF000F           | encendido, registros del canal 0
        move.b  #0xFF, 0xFF0001           | ENV
        move.b  #0xFF, 0xFF0003           | PAN
        move.b  #0x00, 0xFF0005
        move.b  #0x08, 0xFF0007           | FD = $0800
        move.b  #0x00, 0xFF0009
        move.b  #0x00, 0xFF000B           | LS
        move.b  #0x00, 0xFF000D           | ST
        move.b  #0xFE, 0xFF0011           | el canal 0, encendido
        | la memoria de partidas: escribir y leer
        move.w  #0, %d0
        jsr     BURAM                     | BRMINIT
        lea     brparam, %a0
        lea     brdatos, %a1
        move.w  #4, %d0
        jsr     BURAM                     | BRMWRITE
        lea     brparam, %a0
        lea     0x41000, %a1
        move.w  #3, %d0
        jsr     BURAM                     | BRMREAD
        move.w  0x41000, 0xFF8026         | COMSTAT3
        | el temporizador (INT3)
        move.l  #int3, 0x5F84
        move.b  #10, 0xFF8031
        move.b  #0x0C, 0xFF8033           | INT2 e INT3
        move.w  #0x2000, %sr
        | el procesador de graficos: el sello 1 (color 1) en todo el mapa, 8 puntos de una linea
        lea     0x80080, %a0              | el sello 1, en la Word RAM de 2M
        move.w  #31, %d1
6:      move.l  #0x11111111, (%a0)+
        dbra    %d1, 6b
        lea     0x81000, %a0              | el mapa: 16 x 16 sellos, todos el 1
        move.w  #255, %d1
7:      move.w  #1, (%a0)+
        dbra    %d1, 7b
        lea     0x83000, %a0              | el vector de la linea 0: X 0, Y 0, dX 1, dY 0
        move.l  #0, (%a0)+
        move.l  #0x08000000, (%a0)
        move.w  #0, 0xFF8058
        move.w  #0x0400, 0xFF805A
        move.w  #0, 0xFF805C
        move.w  #0x0800, 0xFF805E
        move.w  #0, 0xFF8060
        move.w  #8, 0xFF8062
        move.w  #1, 0xFF8064
        move.w  #0x0C00, 0xFF8066         | empieza
8:      btst    #7, 0xFF8058              | GRON
        bne.s   8b
        move.w  0x82000, 0xFF8028         | COMSTAT4: la imagen
        | la Word RAM, para la principal
        bset    #0, 0xFF8003
        move.w  #0xC0DE, 0xFF8020
9:      jsr     VSYNC
        move.w  INT2C+2, 0xFF802E         | COMSTAT7: las INT2
        move.w  INT3C+2, 0xFF802C         | COMSTAT6: las INT3
        bra.s   9b
lee20:  dc.l    20, 1
lee21:  dc.l    21, 1
pista2: dc.w    2
brparam: .ascii "SOMATEST___"
        dc.b    0
        dc.w    1
brdatos: dc.w   0xBEEF
        .fill   62, 1, 0x55
fin:
