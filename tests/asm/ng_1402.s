| SOMA_1402_NEOGEO_BIOS: el cartucho que prueba la BIOS de SOMA. La prueba (tests/test_ng_1402.c) le manda lo que tiene que hacer por la RAM
        .equ    CUENTA, 0x100000          | cuadros del juego
        .equ    PET, 0x100010             | cuantas veces le piden cada cosa (0-3)
        .equ    INI, 0x100018             | registros al entrar (0 = todos a cero)
        .equ    SRENT, 0x10001A
        .equ    PS_N, 0x100030            | PLAYER_START: veces, quien, y si se niega
        .equ    PS_F, 0x100031
        .equ    PS_NO, 0x100032
        .equ    PS_A5, 0x100034
        .equ    DE_N, 0x100038            | DEMO_END y COIN_SOUND
        .equ    CO_N, 0x100039
        .equ    ORD, 0x100040             | lo que pide la prueba
        .equ    HECHO, 0x100041
        .equ    GUARDA, 0x100100          | lo que se guarda en la recreativa
        .text
        .org    0
        dc.l    0x0010F300, 0x00C00402, 0x00C00408, 0x00C0040E, 0x00C00414, 0x00C00426, 0x00C00426, 0x00C00426, 0x00C0041A, 0x00C00420
        dc.l    0x00C00426, 0x00C00426, 0x00C00426, 0x00C00426, 0x00C00426, 0x00C0042C
        .org    0x64
        dc.l    vbl, nada, nada
        .org    0x100
        .ascii  "NEO-GEO"
        dc.b    0
        dc.w    0x1402
        dc.l    0x1000, GUARDA
        dc.w    0x40
        dc.b    0, 1
        dc.l    dips, dips, dips
        dc.w    0x4EF9                    | jmp de 6 bytes
        dc.l    usuario
        dc.w    0x4EF9                    | jmp de 6 bytes
        dc.l    jugador
        dc.w    0x4EF9                    | jmp de 6 bytes
        dc.l    fin_demo
        dc.w    0x4EF9                    | jmp de 6 bytes
        dc.l    moneda
        .org    0x200
nada:   move.w  #2, 0x3C000C
        rte
vbl:    btst    #7, 0x10FD80
        bne.s   1f
        jmp     0xC00438
1:      movem.l %d0-%d7/%a0-%a6, -(%sp)
        move.w  #4, 0x3C000C
        move.b  %d0, 0x300001
        addq.w  #1, CUENTA
        lea     0xA5A5A5A4, %a5
        jsr     0xC0044A
        jsr     0xC004CE
        cmpa.l  #0xA5A5A5A4, %a5
        beq.s   2f
        move.b  #0xEE, HECHO
2:      movem.l (%sp)+, %d0-%d7/%a0-%a6
        rte
usuario:
        move.w  %sr, SRENT
        or.l    %d1, %d0
        or.l    %d7, %d0
        move.l  %a6, %d1
        or.l    %d1, %d0
        move.w  %d0, INI
        move.b  %d0, 0x300001
        moveq   #0, %d0
        move.b  0x10FDAE, %d0
        lea     PET, %a0
        addq.b  #1, (%a0, %d0.w)
        cmpi.b  #1, %d0
        beq.s   presenta
        bcc.s   juega
        lea     GUARDA, %a0               | 0: los datos de fabrica
        moveq   #0x3F, %d1
1:      move.b  %d1, (%a0)+
        dbra    %d1, 1b
        jmp     0xC00444
presenta:
        rts                               | tambien se puede volver asi
juega:  move.w  #0x7FFF, 0x400002
        move.w  #0x0F00, 0x401FFE
        move.w  #0x2000, %sr
bucle:  move.b  ORD, %d0
        beq.s   bucle
        clr.b   ORD
        cmpi.b  #1, %d0
        beq.s   vuelve
        cmpi.b  #2, %d0
        beq.s   tarjeta
        cmpi.b  #3, %d0
        beq.s   impar
        cmpi.b  #4, %d0
        beq.s   ilegal
        cmpi.b  #5, %d0
        beq.s   cero
        cmpi.b  #6, %d0
        beq.s   mira
        cmpi.b  #7, %d0
        beq.s   baja
        bra.s   bucle
vuelve: jmp     0xC00444
tarjeta:
        jsr     0xC00468
        bra.s   hecho
mira:   jsr     0xC00450
        bra.s   hecho
baja:   jsr     0xC00456
hecho:  addq.b  #1, HECHO
        bra.s   bucle
impar:  move.l  #0x12345678, %d3
        lea     0x100201, %a2
aqui:   move.w  (%a2), %d0
        bra.s   bucle
ilegal: dc.w    0x4AFC
        bra.s   bucle
cero:   moveq   #0, %d1
        divu    %d1, %d0
        bra.s   bucle
jugador:
        addq.b  #1, PS_N
        move.b  0x10FDB4, PS_F
        move.l  %a5, PS_A5
        tst.b   PS_NO
        beq.s   1f
        clr.b   0x10FDB4
        rts
1:      move.b  #2, 0x10FDAF
        btst    #0, 0x10FDB4
        beq.s   2f
        move.b  #1, 0x10FDB6
2:      btst    #1, 0x10FDB4
        beq.s   3f
        move.b  #1, 0x10FDB7
3:      rts
fin_demo:
        addq.b  #1, DE_N
        rts
moneda: addq.b  #1, CO_N
        rts
dips:   .ascii  "PRUEBA 1402     "
        dc.w    0x1230, 0xFFFF
        dc.b    5, 0xFF
        dc.b    0x24, 0x02, 0x13, 0, 0, 0, 0, 0, 0, 0
        .even
| una lista de MESS_OUT en la ROM: el ejemplo de la documentacion
        .org    0x800
lista:  dc.w    0x0001, 0x00FF, 0x2002, 0x0003, 0x7024, 0x0004
        dc.l    ms1
        dc.w    0x0005, 0x0001, 0x0006, 0x0005, 0x0001, 0x0007
        .ascii  "MESSAGE3"
        dc.b    0xFF, 0
        dc.w    0x0005, 0x0001, 0x0108
        .ascii  "ABCDE"
        dc.b    0xFF
        dc.w    0x0005, 0x0002, 0x000A
        dc.l    sublista
        dc.w    0x000A
        dc.l    sublista
        dc.w    0x0301, 0x0003, 0x0003, 0x7101, 0x0007, 0x1111, 0x2222, 0x3333, 0x0201, 0x8000, 0x0007, 0x4444, 0x8000
        dc.w    0x0101, 0x1502, 0x0007, 0x4142, 0x0000
ms1:    .ascii  "MESSAGE 1"
        dc.b    0xFF
        .ascii  "MESSAGE 2"
        dc.b    0xFF
        .even
sublista:
        dc.w    0x030C, 0x0022, 0x040D, 0x42FE, 0x0005, 0x0001, 0x000B
