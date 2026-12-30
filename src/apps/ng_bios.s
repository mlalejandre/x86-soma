| SOMA_1402_NEOGEO_BIOS: la BIOS de Neo Geo de SOMA, para crear y jugar sin la de SNK. Escrita desde cero con la documentacion publica
| (wiki.neogeodev.org y el manual del programador): las entradas, las variables y los formatos son los que usan los juegos; el codigo
| no sale de ninguna otra BIOS. La monta tools/ng_bios_hace.py (m68k-linux-gnu-as) en src/apps/ng_bios.h.
|   - arranca, comprueba la cabecera del cartucho y le hace las peticiones (USER, $122): 0 prepararse, 1 su presentacion, 2 demostracion,
|     3 titulo (solo en la recreativa, con creditos);
|   - SYSTEM_IO: mandos, Start (PLAYER_START, $128), monedas y creditos (COIN_SOUND, $134; DEMO_END, $12E);
|   - MESS_OUT, FIX_CLEAR, LSP_1st, CARD (la tarjeta de memoria con el formato de siempre), el reloj y la memoria de la recreativa;
|   - si el juego hace algo que el 68000 no puede (direccion impar, instruccion que no existe...), lo dice en la pantalla con los registros.
        .equ    PILA, 0x0010F300
        .equ    PERRO, 0x300001
        .equ    V_REG, 0x10FB00           | la pantalla de error: D0-D7, A0-A7
        .equ    V_EXC, 0x10FB40           | que paso (texto)
        .equ    V_EPC, 0x10FB44
        .equ    V_ESR, 0x10FB48
        .equ    V_EDIR, 0x10FB4A
        .equ    V_HAYDIR, 0x10FB4E
        .equ    V_VBL, 0x10FB50           | cuadros de la BIOS
        .equ    V_FMT, 0x10FB52           | MESS_OUT: formato (indicadores), valor
        .equ    V_VAL, 0x10FB54
        .equ    V_VRAM, 0x10FB56
        .equ    V_DATO, 0x10FB58
        .equ    V_MON, 0x10FB5C           | monedas del cuadro anterior
        .equ    V_MODO, 0x10FD80
        .equ    V_SYSRET, 0x10FD81
        .equ    V_MVS, 0x10FD82
        .equ    V_PAIS, 0x10FD83
        .equ    V_DIP, 0x10FD84
        .equ    V_P1, 0x10FD94
        .equ    V_P2, 0x10FD9A
        .equ    V_ST, 0x10FDAC
        .equ    V_STC, 0x10FDAD
        .equ    V_PET, 0x10FDAE
        .equ    V_JUEGO, 0x10FDAF
        .equ    V_DEC, 0x10FDB0
        .equ    V_START, 0x10FDB4
        .equ    V_JUG, 0x10FDB6
        .equ    V_MPUNT, 0x10FDBE
        .equ    V_MOCUP, 0x10FDC2
        .equ    V_CORD, 0x10FDC4
        .equ    V_CRES, 0x10FDC6
        .equ    V_CPUNT, 0x10FDC8
        .equ    V_CTAM, 0x10FDCC
        .equ    V_CFCB, 0x10FDCE
        .equ    V_CSUB, 0x10FDD0
        .equ    V_FECHA, 0x10FDD2
        .equ    V_CUADROS, 0x10FE88
        .equ    V_STR, 0x10FEDC
        .equ    V_SALTA, 0x10FEE1
        .equ    V_SININT, 0x10FEE3
        .equ    MBUF, 0x10FF00
        .equ    CRED, 0xD00034
        .equ    TARJ, 0x800001            | la tarjeta: un byte en cada direccion impar

        .text
        .org    0
        dc.l    PILA, arranca
        dc.l    x_bus, x_dir, x_ileg, x_div, x_chk, x_chk, x_priv, x_traza, x_ileg, x_ileg, x_otra, x_otra, x_otra, x_otra
        dc.l    x_otra, x_otra, x_otra, x_otra, x_otra, x_otra, x_otra, x_otra
        dc.l    x_otra, i_vbl, i_tim, i_ini, x_otra, x_otra, x_otra, x_otra
        .rept   32
        dc.l    x_otra
        .endr
        .org    0x100
        .ascii  "BIOS DE SOMA PARA NEO GEO"
        dc.b    0
        .macro  salto a                   | siempre de 6 bytes (el ensamblador acortaria un jmp)
        dc.w    0x4EF9
        dc.l    \a
        .endm
        .org    0x402
        salto   arranca                   | $C00402
        salto   x_bus                     | $C00408 en adelante: a donde apuntan los vectores de los cartuchos
        salto   x_dir
        salto   x_ileg
        salto   x_priv
        salto   x_traza
        salto   x_otra
        salto   x_otra
        salto   x_otra
        salto   int1                      | $C00438 SYSTEM_INT1
        salto   int2                      | $C0043E SYSTEM_INT2
        salto   vuelve                    | $C00444 SYSTEM_RETURN
        salto   entradas                  | $C0044A SYSTEM_IO
        salto   cred_mira                 | $C00450 CREDIT_CHECK
        salto   cred_baja                 | $C00456 CREDIT_DOWN
        salto   reloj                     | $C0045C READ_CALENDAR
        salto   nada                      | $C00462 SETUP_CALENDAR
        salto   tarjeta                   | $C00468 CARD
        salto   nada                      | $C0046E CARD_ERROR
        salto   nada                      | $C00474 HOW_TO_PLAY
        .rept   12
        salto   nada                      | $C0047A-$C004BC
        .endr
        salto   borra_fija                | $C004C2 FIX_CLEAR
        salto   borra_spr                 | $C004C8 LSP_1st
        salto   mensajes                  | $C004CE MESS_OUT
        salto   nada                      | $C004D4 CONTROLLER_SETUP
        salto   nada
        .org    0x500
nada:   rts

| ---------------------------------------------------------------- interrupciones mientras manda la BIOS
i_vbl:  move.w  #4, 0x3C000C
        move.b  %d0, PERRO
        addq.w  #1, V_VBL
        rte
i_tim:  move.w  #2, 0x3C000C
        rte
i_ini:  move.w  #7, 0x3C000C
        rte
| SYSTEM_INT1: los juegos saltan aqui desde su VBL cuando no la quieren. Quita la interrupcion, los mensajes y los mandos
int1:   move.w  #4, 0x3C000C
        move.b  %d0, PERRO
        tst.b   V_SININT
        bne.s   1f
        bsr     mensajes
        bsr     entradas
1:      rte
int2:   move.w  #2, 0x3C000C
        rte

| ---------------------------------------------------------------- el arranque
arranca:
        move.w  #0x2700, %sr
        lea     PILA, %sp
        move.b  %d0, PERRO
        lea     0x100000, %a0
        moveq   #0, %d0
        move.w  #0x3FFF, %d1
1:      move.l  %d0, (%a0)+
        move.b  %d0, PERRO
        dbra    %d1, 1b
        bsr     toma
        bsr     negro
        move.l  #MBUF, V_MPUNT
        move.b  #2, V_PAIS
        btst    #7, 0x380000              | la placa de la recreativa
        beq.s   2f
        move.b  #0x80, V_MVS
2:      lea     0x100, %a0                | la cabecera
        cmpi.l  #0x4E454F2D, (%a0)
        bne     sin_cabecera
        cmpi.w  #0x4745, 4(%a0)
        bne     sin_cabecera
        cmpi.b  #0x4F, 6(%a0)
        bne     sin_cabecera
        tst.w   0x122                     | y a donde entrar
        beq     sin_cabecera
        cmpi.w  #0xFFFF, 0x122
        beq     sin_cabecera
        move.b  #3, 0x320000              | el Z80, que empiece de cero
        moveq   #12, %d0
        bsr     espera
        bsr     ajustes
        bsr     reloj
        bsr     tarj_nueva
        bsr     placa                     | la memoria de la recreativa; d0 = 1 si ya estan los datos del juego
        tst.b   %d0
        bne.s   3f
        moveq   #0, %d0
        bra     pide
3:      clr.b   V_PET
        bra     sigue

| el control es de la BIOS: sus vectores, su capa fija, las interrupciones quitadas
toma:   move.b  %d0, 0x3A0003
        move.b  %d0, 0x3A000B
        move.b  %d0, 0x3A0001
        move.b  %d0, 0x3A001F
        move.w  #0, 0x3C0006
        move.w  #7, 0x3C000C
        bsr     borra_fija
        bra     borra_spr
negro:  move.b  %d0, 0x3A000F             | los dos bancos de paletas
        bsr.s   1f
        move.b  %d0, 0x3A001F
1:      lea     0x400000, %a0
        move.w  #0x0FFF, %d1
2:      move.w  #0x8000, (%a0)+
        move.b  %d0, PERRO
        dbra    %d1, 2b
        rts
espera: move.w  V_VBL, %d1                | d0 cuadros
        add.w   %d0, %d1
        move.w  #0x2000, %sr
1:      cmp.w   V_VBL, %d1
        bne.s   1b
        move.w  #0x2700, %sr
        rts

| SYSTEM_RETURN: el juego devuelve el control
vuelve: move.w  #0x2700, %sr
        lea     PILA, %sp
        move.b  %d0, PERRO
        clr.b   V_MODO
        bsr     placa_guarda
        bsr     toma
        moveq   #5, %d0
        bsr     espera
sigue:  move.b  V_PET, %d1
        moveq   #2, %d0
        tst.b   %d1
        bne.s   1f
        tst.b   V_MVS                     | su presentacion: en la consola, una vez, si el cartucho la trae
        bne.s   1f
        cmpi.b  #1, 0x114
        bne.s   1f
        moveq   #1, %d0
        bra.s   pide
1:      tst.b   V_MVS
        beq.s   pide
        tst.w   CRED                      | en la recreativa, si quedan creditos, al titulo
        beq.s   pide
        moveq   #3, %d0
| la peticion d0 al juego
pide:   move.w  #0x2700, %sr
        lea     PILA, %sp
        move.b  %d0, V_PET
        clr.b   V_JUEGO
        tst.b   %d0
        beq.s   1f
        move.b  #1, V_JUEGO
1:      clr.l   V_JUG
        clr.b   V_START
        move.b  #10, V_SALTA
        move.b  #0x80, V_MODO
        move.b  %d0, 0x3A001B             | la capa fija y los vectores del cartucho
        move.b  %d0, 0x3A0013
        move.w  #7, 0x3C000C
        move.l  #vuelve, (%sp)            | por si vuelve con RTS
        lea     ceros(%pc), %a0
        movem.l (%a0), %d0-%d7/%a0-%a6
        jmp     0x122
ceros:  .rept   15
        dc.l    0
        .endr

| ---------------------------------------------------------------- los ajustes del juego (DIP por programa) de su pais, los de fabrica
ajustes:
        lea     V_DIP, %a1
        moveq   #0, %d0
        move.b  V_PAIS, %d0
        lsl.w   #2, %d0
        lea     0x116, %a0
        move.l  (%a0, %d0.w), %d0
        beq.s   9f
        btst    #0, %d0
        bne.s   9f
        cmpi.l  #0x00100000, %d0
        bcc.s   9f
        move.l  %d0, %a0
        lea     16(%a0), %a0
        moveq   #5, %d1                   | dos tiempos y dos cuentas, tal cual
1:      move.b  (%a0)+, (%a1)+
        dbra    %d1, 1b
        moveq   #9, %d1                   | diez de elegir: la de fabrica, en los 4 bits de arriba
2:      move.b  (%a0)+, %d0
        lsr.b   #4, %d0
        move.b  %d0, (%a1)+
        dbra    %d1, 2b
9:      rts

| ---------------------------------------------------------------- FIX_CLEAR y LSP_1st (no cambian ningun registro)
borra_fija:
        movem.l %d0/%a0, -(%sp)
        lea     0x3C0000, %a0
        move.w  #1, 4(%a0)
        move.w  #0x7000, (%a0)
        moveq   #31, %d0                  | la primera columna y la ultima, con la casilla $20
1:      move.w  #0x0020, 2(%a0)
        dbra    %d0, 1b
        move.w  #0x04BF, %d0
2:      move.w  #0x00FF, 2(%a0)
        dbra    %d0, 2b
        move.w  #0x74E0, (%a0)
        moveq   #31, %d0
3:      move.w  #0x0020, 2(%a0)
        dbra    %d0, 3b
        movem.l (%sp)+, %d0/%a0
        rts
borra_spr:
        movem.l %d0-%d1/%a0, -(%sp)
        lea     0x3C0000, %a0
        move.w  #1, 4(%a0)
        move.w  #0x8000, (%a0)            | sin contraer
        move.w  #0x0FFF, %d1
        bsr.s   1f
        moveq   #0, %d1
        move.w  #0x8200, (%a0)            | sin alto
        bsr.s   1f
        move.w  #0x8400, (%a0)
        bsr.s   1f
        move.w  #0x0000, (%a0)            | y el primer mapa
        moveq   #63, %d0
        bsr.s   2f
        movem.l (%sp)+, %d0-%d1/%a0
        rts
1:      move.w  #0x01FF, %d0
2:      move.w  %d1, 2(%a0)
        dbra    %d0, 2b
        rts

| ---------------------------------------------------------------- SYSTEM_IO: mandos, monedas y Start (una vez por cuadro)
| solo toca d0-d3/a0-a1 antes de llamar al juego: sus rutinas encuentran los demas registros como los dejo el
entradas:
        movem.l %d0-%d7/%a0-%a6, -(%sp)
        addq.l  #1, V_CUADROS
        move.b  0x300000, %d0
        lea     V_P1, %a0
        bsr     mando
        move.b  0x340000, %d0
        lea     V_P2, %a0
        bsr     mando
        move.b  0x380000, %d0             | Start y Select de los dos (0 = pulsado)
        not.b   %d0
        andi.b  #0x0F, %d0
        move.b  V_STR, %d1
        move.b  %d0, V_STR
        not.b   %d1
        and.b   %d0, %d1
        move.b  %d1, V_STR+1
        tst.b   V_MVS
        beq.s   1f
        andi.b  #0x05, %d0                | en la recreativa Select no se da
        andi.b  #0x05, %d1
1:      move.b  %d0, V_ST
        move.b  %d1, V_STC
        tst.b   V_MVS
        beq.s   2f
        bsr     monedas
2:      btst    #7, V_MODO                | con el control de la BIOS, ni Start ni titulo
        beq     9f
        tst.b   V_SALTA
        beq.s   3f
        subq.b  #1, V_SALTA
        bra     9f
3:      cmpi.b  #2, V_PET
        bcs     9f
        tst.b   V_MVS
        beq.s   4f
        cmpi.b  #2, V_PET                 | hay creditos en la demostracion: al titulo
        bne.s   4f
        cmpi.b  #1, V_JUEGO
        bne.s   4f
        tst.w   CRED
        beq.s   4f
        lea     0x12E, %a0                | DEMO_END
        bsr     llama
        move.w  #0x2700, %sr
        lea     PILA, %sp
        clr.b   V_MODO
        bsr     toma
        moveq   #3, %d0
        bra     pide
4:      moveq   #0, %d2                   | quien acaba de pulsar Start
        move.b  V_STC, %d1
        btst    #0, %d1
        beq.s   5f
        moveq   #1, %d2
5:      btst    #2, %d1
        beq.s   6f
        bset    #1, %d2
6:      tst.b   V_MVS                     | en la recreativa, con creditos y sin estar ya jugando
        beq.s   8f
        lea     CRED, %a0
        lea     V_JUG, %a1
        moveq   #1, %d3
7:      tst.b   (%a0, %d3.w)
        beq.s   71f
        cmpi.b  #1, (%a1, %d3.w)
        bne.s   72f
71:     bclr    %d3, %d2
72:     dbra    %d3, 7b
8:      tst.b   %d2
        beq.s   9f
        move.b  %d2, V_START
        lea     0x128, %a0                | PLAYER_START: quita el bit de quien no deja entrar
        bsr     llama
        tst.b   V_MVS
        beq.s   9f
        clr.l   V_DEC                     | y los que quedan pagan
        btst    #0, V_START
        beq.s   81f
        move.b  #1, V_DEC
81:     btst    #1, V_START
        beq.s   82f
        move.b  #1, V_DEC+1
82:     bsr     cred_baja
9:      movem.l (%sp)+, %d0-%d7/%a0-%a6
        rts
| la rutina del cartucho en a0, si hay algo
llama:  move.w  (%a0), %d0
        beq.s   1f
        cmpi.w  #0xFFFF, %d0
        beq.s   1f
        jsr     (%a0)
1:      rts
| un mando: d0 lo leido (0 = pulsado), a0 su bloque: estado, antes, ahora, recien pulsado, con repeticion, cuenta
mando:  not.b   %d0
        move.b  #1, (%a0)
        move.b  2(%a0), %d1
        move.b  %d1, 1(%a0)
        move.b  %d0, 2(%a0)
        move.b  %d1, %d2
        not.b   %d2
        and.b   %d0, %d2
        move.b  %d2, 3(%a0)
        cmp.b   %d0, %d1
        beq.s   1f
        move.b  %d0, 4(%a0)               | al cambiar; a los 16 cuadros otra vez y luego cada 8
        move.b  #16, 5(%a0)
        rts
1:      subq.b  #1, 5(%a0)
        beq.s   2f
        clr.b   4(%a0)
        rts
2:      move.b  %d0, 4(%a0)
        move.b  #8, 5(%a0)
        rts
| las monedas (REG_STATUS_A, 0 = entra una): un credito cada una, a su jugador
monedas:
        move.b  0x320001, %d0
        not.b   %d0
        andi.b  #3, %d0
        move.b  V_MON, %d1
        move.b  %d0, V_MON
        not.b   %d1
        and.b   %d0, %d1
        beq.s   3f
        move.b  %d0, 0x3A001D
        btst    #0, %d1
        beq.s   1f
        lea     CRED, %a0
        bsr.s   4f
1:      btst    #1, %d1
        beq.s   2f
        lea     CRED+1, %a0
        bsr.s   4f
2:      move.b  %d0, 0x3A000D
        lea     0x134, %a0                | COIN_SOUND
        bsr     llama
3:      rts
4:      move.b  (%a0), %d2                | hasta 99
        cmpi.b  #0x99, %d2
        beq.s   5f
        moveq   #1, %d3
        move.w  #0, %ccr
        abcd    %d3, %d2
        move.b  %d2, (%a0)
5:      rts
| CREDIT_CHECK: lo que pide cada jugador (V_DEC, en BCD) se queda a 0 si no le llega. En la consola siempre llega
cred_mira:
        tst.b   V_MVS
        beq.s   3f
        movem.l %d0/%a0-%a1, -(%sp)
        lea     V_DEC, %a0
        lea     CRED, %a1
        move.b  (%a1)+, %d0
        cmp.b   (%a0)+, %d0
        bcc.s   1f
        clr.b   -1(%a0)
1:      move.b  (%a1), %d0
        cmp.b   (%a0), %d0
        bcc.s   2f
        clr.b   (%a0)
2:      movem.l (%sp)+, %d0/%a0-%a1
3:      rts
cred_baja:
        tst.b   V_MVS
        beq.s   3b
        movem.l %d0-%d1/%a0-%a1, -(%sp)
        bsr.s   cred_mira
        move.b  %d0, 0x3A001D
        lea     V_DEC, %a0
        lea     CRED, %a1
        move.b  (%a0)+, %d0
        move.b  (%a1), %d1
        move.w  #0, %ccr
        sbcd    %d0, %d1
        move.b  %d1, (%a1)+
        move.b  (%a0), %d0
        move.b  (%a1), %d1
        move.w  #0, %ccr
        sbcd    %d0, %d1
        move.b  %d1, (%a1)
        move.b  %d0, 0x3A000D
        movem.l (%sp)+, %d0-%d1/%a0-%a1
        rts

| ---------------------------------------------------------------- READ_CALENDAR: la fecha del uPD4990 de la recreativa (BCD) a V_FECHA
| anio, mes, dia, dia de la semana, hora, minuto, segundo
reloj:  tst.b   V_MVS
        beq     9f
        movem.l %d0-%d4/%a0-%a1, -(%sp)
        lea     0x380051, %a0
        lea     0x320001, %a1
        moveq   #3, %d0                   | orden 3: la hora al registro (4 bits, el de abajo primero)
        moveq   #3, %d1
1:      move.b  %d0, %d2
        andi.b  #1, %d2
        move.b  %d2, (%a0)
        ori.b   #2, %d2
        move.b  %d2, (%a0)
        lsr.b   #1, %d0
        dbra    %d1, 1b
        move.b  #0, (%a0)
        move.b  #4, (%a0)
        move.b  #0, (%a0)
        moveq   #0, %d3                   | 48 bits: segundo, minuto, hora, dia, semana y mes, anio
        moveq   #0, %d4
        moveq   #47, %d1
2:      move.b  (%a1), %d0
        lsr.w   #1, %d4                   | d4:d3 baja un bit y entra el nuevo por arriba (de 48)
        roxr.l  #1, %d3
        btst    #7, %d0
        beq.s   3f
        bset    #15, %d4
3:      move.b  #2, (%a0)
        move.b  #0, (%a0)
        dbra    %d1, 2b
        lea     V_FECHA, %a0
        move.w  %d4, %d0
        lsr.w   #8, %d0
        move.b  %d0, (%a0)                | anio
        move.b  %d4, %d0
        lsr.b   #4, %d0
        cmpi.b  #10, %d0                  | el mes viene en binario
        bcs.s   4f
        addq.b  #6, %d0
4:      move.b  %d0, 1(%a0)
        move.b  %d4, %d0
        andi.b  #0x0F, %d0
        move.b  %d0, 3(%a0)
        rol.l   #8, %d3
        move.b  %d3, 2(%a0)               | dia
        rol.l   #8, %d3
        move.b  %d3, 4(%a0)
        rol.l   #8, %d3
        move.b  %d3, 5(%a0)
        rol.l   #8, %d3
        move.b  %d3, 6(%a0)
        movem.l (%sp)+, %d0-%d4/%a0-%a1
9:      rts

| ---------------------------------------------------------------- la memoria de la recreativa ($D00000), con el reparto de siempre
| d0 = 1 si los datos de este juego ya estaban (y quedan en su sitio de la RAM)
placa:  moveq   #0, %d0
        tst.b   V_MVS
        beq     9f
        move.b  %d0, 0x3A001D
        lea     0xD00010, %a0
        lea     firma(%pc), %a1
        moveq   #3, %d1
1:      cmpm.l  (%a0)+, (%a1)+
        dbne    %d1, 1b
        beq.s   3f
        lea     0xD00000, %a0             | nueva: a cero y con su firma
        move.w  #0x3FFF, %d1
2:      clr.l   (%a0)+
        move.b  %d0, PERRO
        dbra    %d1, 2b
        lea     0xD00010, %a0
        lea     firma(%pc), %a1
        move.l  (%a1)+, (%a0)+
        move.l  (%a1)+, (%a0)+
        move.l  (%a1)+, (%a0)+
        move.l  (%a1)+, (%a0)+
3:      move.w  0x108, %d1
        cmp.w   0xD00124, %d1
        bne.s   5f
        bsr.s   zona                      | a0 = la copia, a1 = la RAM del juego, d1 = bytes
        beq.s   8f
        subq.w  #1, %d1
4:      move.b  (%a0)+, (%a1)+
        dbra    %d1, 4b
        moveq   #1, %d0
        bra.s   8f
5:      move.w  %d1, 0xD00124             | el primer hueco, para este juego
        clr.w   0xD00126
8:      move.b  %d0, 0x3A000D
9:      rts
placa_guarda:
        tst.b   V_MVS
        beq.s   2f
        bsr.s   zona
        beq.s   2f
        move.b  %d0, 0x3A001D
        subq.w  #1, %d1
1:      move.b  (%a1)+, (%a0)+
        dbra    %d1, 1b
        move.b  %d0, 0x3A000D
2:      rts
| lo que guarda el juego: $10E apunta a su RAM y $112 dice cuanto (como mucho 4 KB). Z = nada que guardar
zona:   move.l  0x10E, %a1
        cmpa.l  #0x100000, %a1
        bcs.s   1f
        cmpa.l  #0x10F000, %a1
        bcc.s   1f
        lea     0xD00320, %a0
        moveq   #0, %d1
        move.b  0xD00127, %d1             | en cual de los ocho trozos
        andi.w  #7, %d1
        ror.w   #4, %d1
        adda.w  %d1, %a0
        move.w  0x112, %d1
        cmpi.w  #0x1000, %d1
        bls.s   2f
1:      moveq   #0, %d1
2:      tst.w   %d1
        rts
firma:  .ascii  "BACKUP RAM OK !"
        dc.b    0x80

| ---------------------------------------------------------------- MESS_OUT: la lista de V_MPUNT a la pantalla
mensajes:
        movem.l %d0-%d7/%a0-%a6, -(%sp)
        tst.b   V_MOCUP
        bne.s   9f
        lea     0x3C0000, %a4
        lea     MBUF, %a0
        move.l  V_MPUNT, %d6
        cmpi.l  #MBUF, %d6
        bcs.s   8f
        cmpi.l  #0x110000, %d6
        bcc.s   8f
1:      cmp.l   %d6, %a0
        bcc.s   8f
        move.l  (%a0)+, %d0
        beq.s   2f
        move.l  %d0, %a2                  | la direccion de una lista
        move.l  %a0, -(%sp)
        bsr.s   lista
        move.l  (%sp)+, %a0
        bra.s   1b
2:      move.l  %a0, %a2                  | o las ordenes, aqui mismo
        bsr.s   lista
        move.l  %a2, %a0
        bra.s   1b
8:      move.l  #MBUF, V_MPUNT
9:      movem.l (%sp)+, %d0-%d7/%a0-%a6
        rts
lista:  move.l  %sp, %a5                  | para volver aunque acabe dentro de una lista llamada desde otra
        movea.l V_DATO, %a3
        moveq   #0, %d7
orden:  move.w  (%a2)+, %d0
        moveq   #0, %d1
        move.b  %d0, %d1
        lsr.w   #8, %d0                   | d0 = lo de arriba, d1 = la orden
        cmpi.w  #14, %d1
        bcc.s   m_fin
        add.w   %d1, %d1
        move.w  tabla(%pc, %d1.w), %d1
        jmp     tabla(%pc, %d1.w)
tabla:  dc.w    m_fin-tabla, m_formato-tabla, m_paso-tabla, m_vram-tabla, m_dato-tabla, m_suma-tabla, m_sigue-tabla, m_aqui-tabla
        dc.w    m_alta-tabla, m_japo-tabla, m_llama-tabla, m_vuelve-tabla, m_repite-tabla, m_cuenta-tabla
m_fin:  move.l  %a3, V_DATO
        move.l  %a5, %sp
        rts
m_formato:
        move.w  %d0, V_FMT                | bit 0: con largo (si no, con marca de fin); bit 1: palabras
        move.w  (%a2)+, V_VAL
        bra.s   orden
m_paso: ext.w   %d0
        move.w  %d0, 4(%a4)
        bra.s   orden
m_vram: move.w  (%a2)+, %d0
1:      move.w  %d0, V_VRAM
        move.w  %d0, (%a4)
        bra.s   orden
m_suma: move.w  (%a2)+, %d0               | desde el principio de la linea, no desde donde se quedo
        add.w   V_VRAM, %d0
        bra.s   1b
m_dato: move.l  (%a2)+, %a3
m_sigue:
        bsr.s   saca
        bra.s   orden
m_aqui: move.l  %a2, %a3
        bsr.s   saca
        move.l  %a3, %d0
        addq.l  #1, %d0
        bclr    #0, %d0
        move.l  %d0, %a2
        bra.s   orden
m_llama:
        move.l  (%a2)+, %a0
        cmpi.w  #16, %d7
        bcc.s   m_fin
        addq.w  #1, %d7
        move.l  %a2, -(%sp)
        move.l  %a0, %a2
        bra     orden
m_vuelve:
        tst.w   %d7
        beq.s   m_fin
        subq.w  #1, %d7
        move.l  (%sp)+, %a2
        bra     orden
m_repite:
        move.w  (%a2)+, %d1
        bra.s   2f
1:      move.w  %d1, 2(%a4)
2:      dbra    %d0, 1b
        bra     orden
m_cuenta:
        move.w  (%a2)+, %d1
        bra.s   2f
1:      move.w  %d1, 2(%a4)
        addq.b  #1, %d1
2:      dbra    %d0, 1b
        bra     orden
| los datos de a3 a la VRAM con el formato puesto
saca:   move.w  V_FMT, %d2
        move.w  V_VAL, %d3
        btst    #1, %d2
        bne.s   5f
        moveq   #0, %d4
        move.b  %d3, %d4                  | bytes: el de arriba, fijo; el de abajo, la marca o cuantos
        btst    #0, %d2
        bne.s   3f
1:      move.b  (%a3)+, %d3
        cmp.b   %d4, %d3
        beq.s   9f
        move.w  %d3, 2(%a4)
        bra.s   1b
2:      move.b  (%a3)+, %d3
        move.w  %d3, 2(%a4)
3:      dbra    %d4, 2b
9:      rts
5:      btst    #0, %d2
        bne.s   8f
6:      move.w  (%a3)+, %d4
        cmp.w   %d3, %d4
        beq.s   9b
        move.w  %d4, 2(%a4)
        bra.s   6b
7:      move.w  (%a3)+, 2(%a4)
8:      dbra    %d3, 7b
        rts
| letras de 8x16: dos casillas, una encima de otra. d0 = el juego de letras
m_japo: moveq   #1, %d5
        bra.s   1f
m_alta: moveq   #0, %d5
1:      moveq   #0x20, %d1
        move.w  %d1, 4(%a4)
        moveq   #0, %d4                   | primero la fila de arriba y luego la de abajo
2:      move.l  %a2, %a3
        move.w  V_VRAM, %d1
        add.w   %d4, %d1
        move.w  %d1, (%a4)
3:      moveq   #0, %d1
        move.b  (%a3)+, %d1
        cmpi.b  #0xFF, %d1
        beq.s   6f
        tst.w   %d5
        beq.s   4f
        move.w  %d1, %d2                  | en japones, $00-$1F y $60-$7F son otras casillas
        andi.w  #0x9F, %d2
        cmpi.w  #0x20, %d1
        bcs.s   31f
        cmpi.w  #0x60, %d1
        bcs.s   4f
        cmpi.w  #0x80, %d1
        bcc.s   4f
        subi.w  #0x40, %d1
31:     addi.w  #0x80, %d1
        tst.w   %d4
        beq.s   5f
        addi.w  #0x40, %d1
        bra.s   5f
4:      move.w  %d0, %d2
        add.w   %d4, %d2
        lsl.w   #8, %d2
        or.w    %d2, %d1
5:      move.w  V_VAL, %d2                | la paleta, la del formato
        andi.w  #0xF000, %d2
        or.w    %d2, %d1
        move.w  %d1, 2(%a4)
        bra.s   3b
6:      addq.w  #1, %d4
        cmpi.w  #2, %d4
        bcs.s   2b
        move.l  %a3, %d1
        addq.l  #1, %d1
        bclr    #0, %d1
        move.l  %d1, %a2
        move.w  V_VRAM, (%a4)
        bra     orden

| ---------------------------------------------------------------- CARD: la tarjeta de memoria (2 KB, 32 bloques de 64)
| bloque 0 la cabecera; 1 y 2 el directorio (32 entradas: numero, juego (2) y primer bloque); 3 y 4 la lista de bloques, dos veces;
| de la lista: 0 libre, 1 el ultimo, 2 del sistema, otro valor el que sigue
tarjeta:
        movem.l %d0-%d7/%a0-%a6, -(%sp)
        lea     TARJ, %a6
        lea     3*64*2(%a6), %a2          | la lista de bloques
        move.b  0x380000, %d0
        andi.b  #0x30, %d0
        bne     t_80                      | no hay
        move.b  %d0, 0x3A0005             | que se pueda escribir
        move.b  %d0, 0x3A0017
        moveq   #0, %d0
        move.b  V_CORD, %d0
        beq     t_borra
        bsr     t_vale
        bne     t_81
        move.b  V_CORD, %d0
        subq.b  #1, %d0
        beq.s   t_busca
        subq.b  #1, %d0
        beq     t_lee
        subq.b  #1, %d0
        beq     t_escribe
        subq.b  #1, %d0
        beq     t_quita
        subq.b  #1, %d0
        beq     t_letrero
        subq.b  #1, %d0
        beq     t_pon_nombre
        subq.b  #1, %d0
        beq     t_da_nombre
        bra     t_82
t_80:   moveq   #-0x80, %d0
        bra.s   t_fin
t_81:   moveq   #-0x7F, %d0
        bra.s   t_fin
t_82:   moveq   #-0x7E, %d0
        bra.s   t_fin
t_84:   moveq   #-0x7C, %d0
        bra.s   t_fin
t_bien: moveq   #0, %d0
t_fin:  move.b  %d0, V_CRES
        move.b  %d0, 0x3A0015
        move.b  %d0, 0x3A0007
        movem.l (%sp)+, %d0-%d7/%a0-%a6
        rts
t_borra:
        bsr.s   formatea
        bra.s   t_bien
| 1: de este juego, que numeros hay (un bit cada uno)
t_busca:
        moveq   #0, %d5
        moveq   #31, %d7
        lea     64*2(%a6), %a0
1:      bsr     t_entrada
        bne.s   2f
        bset    %d4, %d5
2:      addq.l  #8, %a0
        dbra    %d7, 1b
        move.w  %d5, V_CSUB
        tst.w   %d5
        bne.s   t_bien
        bra.s   t_82
| 2: a la RAM
t_lee:  bsr     t_encuentra
        bne.s   t_82
        move.l  V_CPUNT, %a1
        move.w  V_CTAM, %d5
        beq.s   t_bien
1:      bsr     t_bloque                  | a0 = el bloque d3
        moveq   #63, %d1
2:      move.b  (%a0), (%a1)+
        addq.l  #2, %a0
        subq.w  #1, %d5
        beq.s   t_bien
        dbra    %d1, 2b
        bsr     t_sigue
        cmpi.b  #5, %d3                   | se acaba antes de tiempo
        bcs.s   t_bien
        bra.s   1b
| 4: borrar una
t_quita:
        bsr     t_encuentra
        bne     t_82
        move.b  #0xFF, (%a0)
        bsr     t_suelta
        bsr     t_cierra
        bra     t_bien
formatea:                                 | 0: dejarla como nueva
        lea     TARJ, %a6
        move.l  %a6, %a0
        move.w  #2047, %d1
1:      clr.b   (%a0)
        addq.l  #2, %a0
        dbra    %d1, 1b
        move.b  #0x10, 0x0A*2(%a6)
        lea     marca(%pc), %a1
        lea     0x20*2(%a6), %a0
        moveq   #7, %d1
        moveq   #0x40, %d0                | entre letra y letra, $40, $44, $48...
2:      move.b  (%a1)+, (%a0)
        move.b  %d0, 2(%a0)
        addq.b  #4, %d0
        addq.l  #4, %a0
        dbra    %d1, 2b
        move.b  V_PAIS, 0x30*2(%a6)
        lea     64*2(%a6), %a0
        moveq   #31, %d1
3:      move.b  #0xFF, (%a0)
        addq.l  #8, %a0
        dbra    %d1, 3b
        lea     3*64*2(%a6), %a0
        moveq   #4, %d1
4:      move.b  #2, (%a0)
        addq.l  #2, %a0
        dbra    %d1, 4b
| la segunda lista, igual que la primera, y sus sumas
t_cierra:
        lea     3*64*2(%a6), %a0
        lea     4*64*2(%a6), %a1
        moveq   #0, %d2
        moveq   #63, %d1
1:      move.b  (%a0), %d0
        move.b  %d0, (%a1)
        add.b   %d0, %d2
        addq.l  #2, %a0
        addq.l  #2, %a1
        dbra    %d1, 1b
        move.b  %d2, 0x0D*2(%a6)
        move.b  %d2, 0x0E*2(%a6)
        rts
marca:  .ascii  "NEO-GEO"
        dc.b    0x80
| Z = es una tarjeta con formato
t_vale: lea     marca(%pc), %a1
        lea     0x20*2(%a6), %a0
        moveq   #7, %d1
1:      move.b  (%a0), %d0
        cmp.b   (%a1)+, %d0
        bne.s   2f
        addq.l  #4, %a0
        dbra    %d1, 1b
        moveq   #0, %d0
2:      rts
| Z = la entrada a0 es de este juego; d4 = su numero, d3 = su primer bloque
t_entrada:
        moveq   #0, %d4
        moveq   #0, %d3
        move.b  (%a0), %d4
        cmpi.b  #16, %d4
        bcc.s   1f
        move.b  6(%a0), %d3
        move.b  2(%a0), %d0
        lsl.w   #8, %d0
        move.b  4(%a0), %d0
        cmp.w   V_CFCB, %d0
        rts
1:      moveq   #1, %d0
        rts
| el numero pedido: la palabra V_CSUB, o su primer byte si el juego lo pone como byte
t_num:  moveq   #0, %d6
        move.w  V_CSUB, %d6
        cmpi.w  #16, %d6
        bcs.s   1f
        lsr.w   #8, %d6
        andi.w  #15, %d6
1:      rts
t_encuentra:
        bsr.s   t_num
        moveq   #31, %d7
        lea     64*2(%a6), %a0
1:      bsr.s   t_entrada
        bne.s   2f
        cmp.b   %d4, %d6
        bne.s   2f
        cmpi.b  #5, %d3
        bcs.s   2f
        cmpi.b  #32, %d3
        bcc.s   2f
        moveq   #0, %d0
        rts
2:      addq.l  #8, %a0
        dbra    %d7, 1b
        moveq   #1, %d0
        rts
t_bloque:                                 | a0 = donde empieza el bloque d3
        moveq   #0, %d0
        move.b  %d3, %d0
        lsl.w   #7, %d0
        lea     (%a6, %d0.w), %a0
        rts
t_sigue:                                  | d3 = el bloque que sigue a d3 (0 si ya no hay)
        move.w  %d3, %d0
        add.w   %d0, %d0
        move.b  (%a2, %d0.w), %d3
        cmpi.b  #32, %d3
        bcs.s   1f
        moveq   #0, %d3
1:      rts
t_suelta:                                 | los bloques desde d3, libres
        moveq   #31, %d1
1:      cmpi.b  #5, %d3
        bcs.s   2f
        move.w  %d3, %d2
        add.w   %d2, %d2
        bsr.s   t_sigue
        clr.b   (%a2, %d2.w)
        dbra    %d1, 1b
2:      rts
| 3: de la RAM a la tarjeta
t_escribe:
        move.w  V_CTAM, %d5
        beq     t_bien
        addi.w  #63, %d5
        lsr.w   #6, %d5                   | bloques que hacen falta
        moveq   #0, %d2                   | libres, mas los que ya tuviera
        moveq   #31, %d1
        lea     3*64*2(%a6), %a0
1:      tst.b   (%a0)
        bne.s   2f
        addq.w  #1, %d2
2:      addq.l  #2, %a0
        dbra    %d1, 1b
        bsr     t_encuentra
        bne.s   5f
        move.l  %a0, %a5
        move.w  %d3, -(%sp)
        moveq   #31, %d1
3:      cmpi.b  #5, %d3
        bcs.s   4f
        addq.w  #1, %d2
        bsr.s   t_sigue
        dbra    %d1, 3b
4:      move.w  (%sp)+, %d3
        cmp.w   %d5, %d2
        bcs     t_84
        bsr.s   t_suelta
        bra.s   7f
5:      cmp.w   %d5, %d2
        bcs     t_84
        lea     64*2(%a6), %a5            | una entrada libre
        moveq   #31, %d1
6:      cmpi.b  #0xFF, (%a5)
        beq.s   7f
        addq.l  #8, %a5
        dbra    %d1, 6b
        bra     t_84
7:      move.b  %d6, (%a5)
        move.b  V_CFCB, 2(%a5)
        move.b  V_CFCB+1, 4(%a5)
        move.l  V_CPUNT, %a1
        move.w  V_CTAM, %d6               | bytes que faltan
        lea     6(%a5), %a4               | donde se apunta el proximo bloque
        moveq   #5, %d3
8:      move.w  %d3, %d2                  | el primero libre
        add.w   %d2, %d2
        tst.b   (%a2, %d2.w)
        beq.s   9f
        addq.w  #1, %d3
        bra.s   8b
9:      move.b  %d3, (%a4)
        lea     (%a2, %d2.w), %a4
        move.b  #1, (%a4)
        bsr     t_bloque
        moveq   #63, %d1
10:     moveq   #0, %d0
        tst.w   %d6
        beq.s   11f
        move.b  (%a1)+, %d0
        subq.w  #1, %d6
11:     move.b  %d0, (%a0)
        addq.l  #2, %a0
        dbra    %d1, 10b
        subq.w  #1, %d5
        bne.s   8b
        bsr     t_cierra
        bra     t_bien
| 5: el letrero (los 20 primeros bytes) de la partida que hace la V_CTAM
t_letrero:
        move.w  V_CTAM, %d5
        moveq   #31, %d7
        lea     64*2(%a6), %a0
1:      moveq   #0, %d3
        cmpi.b  #0xFF, (%a0)
        beq.s   2f
        move.b  6(%a0), %d3
        subq.w  #1, %d5
        bcs.s   3f
2:      addq.l  #8, %a0
        dbra    %d7, 1b
        bra     t_82
3:      bsr     t_bloque
        moveq   #19, %d1
        bra.s   t_copia
| 6 y 7: el nombre del duenio
t_pon_nombre:
        move.l  V_CPUNT, %a1
        lea     0x10*2(%a6), %a0
        moveq   #15, %d1
1:      move.b  (%a1)+, (%a0)
        addq.l  #2, %a0
        dbra    %d1, 1b
        move.b  #1, 0x0F*2(%a6)
        bra     t_bien
t_da_nombre:
        lea     0x10*2(%a6), %a0
        moveq   #15, %d1
t_copia:
        move.l  V_CPUNT, %a1
1:      move.b  (%a0), (%a1)+
        addq.l  #2, %a0
        dbra    %d1, 1b
        bra     t_bien
| al arrancar: una tarjeta sin estrenar (todo $FF) se deja con formato, como las que se vendian; con algo dentro no se toca
tarj_nueva:
        move.b  0x380000, %d0
        andi.b  #0x30, %d0
        bne.s   9f
        lea     TARJ, %a0
        move.w  #2047, %d1
1:      cmpi.b  #0xFF, (%a0)
        bne.s   9f
        addq.l  #2, %a0
        dbra    %d1, 1b
        move.b  %d0, 0x3A0005
        move.b  %d0, 0x3A0017
        bsr     formatea
        move.b  %d0, 0x3A0015
        move.b  %d0, 0x3A0007
9:      rts

| ---------------------------------------------------------------- lo que el 68000 no puede hacer: en la pantalla, con los registros
        .macro  falta nombre, texto, dir
\nombre:
        move.w  #0x2700, %sr
        move.l  #\texto, V_EXC
        move.b  #\dir, V_HAYDIR
        bra     cae
        .endm
        falta   x_bus, s_bus, 1
        falta   x_dir, s_dir, 1
        falta   x_ileg, s_ileg, 0
        falta   x_div, s_div, 0
        falta   x_chk, s_chk, 0
        falta   x_priv, s_priv, 0
        falta   x_traza, s_traza, 0
        falta   x_otra, s_otra, 0
cae:    movem.l %d0-%d7/%a0-%a6, V_REG
        tst.b   V_HAYDIR
        beq.s   1f
        move.l  2(%sp), V_EDIR            | direccion impar o de bus: 8 bytes mas en la pila
        addq.l  #8, %sp
1:      move.w  (%sp), V_ESR
        move.l  2(%sp), V_EPC
        addq.l  #6, %sp
        move.l  %sp, V_REG+60
        lea     PILA, %sp
        bsr     letrero
        lea     s_para(%pc), %a0
        moveq   #3, %d0
        moveq   #4, %d1
        bsr     texto
        move.l  V_EXC, %a0
        moveq   #3, %d0
        moveq   #6, %d1
        bsr     texto
        lea     s_pc(%pc), %a0
        moveq   #3, %d0
        moveq   #8, %d1
        bsr     texto
        move.l  V_EPC, %d2
        moveq   #6, %d0
        bsr     hexa8
        move.w  V_ESR, %d2
        moveq   #20, %d0
        bsr     hexa4
        tst.b   V_HAYDIR
        beq.s   2f
        lea     s_donde(%pc), %a0
        moveq   #3, %d0
        moveq   #9, %d1
        bsr     texto
        move.l  V_EDIR, %d2
        moveq   #14, %d0
        bsr     hexa8
2:      lea     V_REG, %a3                | D0-D7 y A0-A7 en dos columnas
        moveq   #0, %d5
3:      move.w  %d5, %d0
        andi.w  #7, %d0
        move.w  %d0, %d1
        addi.w  #11, %d1
        move.w  %d0, %d4
        addi.w  #0x30, %d4
        moveq   #3, %d0
        moveq   #0x44, %d2
        cmpi.w  #8, %d5
        bcs.s   4f
        moveq   #20, %d0
        moveq   #0x41, %d2
4:      bsr     casilla
        move.w  %d2, 2(%a4)
        move.w  %d4, 2(%a4)
        addq.w  #3, %d0
        move.l  (%a3)+, %d2
        bsr     hexa8
        addq.w  #1, %d5
        cmpi.w  #16, %d5
        bcs.s   3b
        lea     s_pila(%pc), %a0
        moveq   #3, %d0
        moveq   #20, %d1
        bsr     texto
        move.l  V_REG+60, %d0             | y lo de encima de la pila, si esta en la RAM
        btst    #0, %d0
        bne.s   6f
        cmpi.l  #0x100000, %d0
        bcs.s   6f
        cmpi.l  #0x10FFF0, %d0
        bhi.s   6f
        move.l  %d0, %a3
        moveq   #3, %d0
        moveq   #21, %d1
        moveq   #5, %d5
5:      move.w  (%a3)+, %d2
        bsr     hexa4
        addq.w  #5, %d0
        dbra    %d5, 5b
6:      lea     s_start(%pc), %a0
        moveq   #3, %d0
        moveq   #25, %d1
        bsr     texto
| hasta que se pulse Start (soltandolo antes)
para:   move.b  %d0, PERRO
        btst    #0, 0x380000
        beq.s   para
1:      move.b  %d0, PERRO
        btst    #0, 0x380000
        bne.s   1b
        bra     arranca

sin_cabecera:
        bsr.s   letrero
        lea     s_cab(%pc), %a0
        moveq   #3, %d0
        moveq   #4, %d1
        bsr.s   texto
        lea     s_cab2(%pc), %a0
        moveq   #6, %d1
        bsr.s   texto
        lea     s_cab3(%pc), %a0
        moveq   #7, %d1
        bsr.s   texto
        lea     s_start(%pc), %a0
        moveq   #25, %d1
        bsr.s   texto
        bra.s   para
| la pantalla de la BIOS: su letra, blanco sobre azul oscuro
letrero:
        bsr     toma
        bsr     negro
        move.w  #0x7FFF, 0x400002
        move.w  #0x0004, 0x401FFE
        lea     0x3C0000, %a4
        rts
casilla:                                  | la columna d0, la fila d1; las siguientes, a la derecha
        move.w  %d0, %d3
        lsl.w   #5, %d3
        add.w   %d1, %d3
        addi.w  #0x7000, %d3
        move.w  %d3, (%a4)
        move.w  #0x20, 4(%a4)
        rts
texto:  bsr.s   casilla
        moveq   #0, %d3
1:      move.b  (%a0)+, %d3
        beq.s   2f
        move.w  %d3, 2(%a4)
        bra.s   1b
2:      rts
hexa4:  swap    %d2
        moveq   #3, %d4
        bra.s   1f
hexa8:  moveq   #7, %d4
1:      bsr.s   casilla
2:      rol.l   #4, %d2
        move.w  %d2, %d3
        andi.w  #15, %d3
        move.b  cifras(%pc, %d3.w), %d3
        move.w  %d3, 2(%a4)
        dbra    %d4, 2b
        rts
cifras: .ascii  "0123456789ABCDEF"
| los textos, en la pagina 437 (la letra es la de SOMA PC)
s_para: .asciz  "EL JUEGO SE HA PARADO"
s_bus:  .asciz  "Error de bus"
s_dir:  .asciz  "Direcci\242n impar en palabra o largo"
s_ileg: .asciz  "Instrucci\242n que no existe"
s_div:  .asciz  "Divisi\242n entre cero"
s_chk:  .asciz  "CHK o TRAPV: fuera de margen"
s_priv: .asciz  "Instrucci\242n de supervisor"
s_traza: .asciz "Traza"
s_otra: .asciz  "Divisi\242n entre 0, CHK, TRAP u otra"
s_pc:   .asciz  "PC           SR"
s_donde: .asciz "Direcci\242n"
s_pila: .asciz  "Pila"
s_start: .asciz "Start: empezar de nuevo"
s_cab:  .asciz  "ESTE CARTUCHO NO SE PUEDE ARRANCAR"
s_cab2: .asciz  "Falta NEO-GEO en $100"
s_cab3: .asciz  "o el salto a USER en $122"
        .even
