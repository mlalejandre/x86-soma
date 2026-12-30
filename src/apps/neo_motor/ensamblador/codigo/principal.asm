; El juego. Se mueve con la palanca, A salta y D acaba la partida.
        include "codigo/neogeo.asm"
        include "codigo/cabecera.asm"
        include "codigo/graficos.asm"
        include "sonido/principal.asm"

SPR_HEROE = 1                   ; que sprites usa cada cosa (hay 380, y 96 como mucho en una linea)
SPR_SUELO = 3
SUELO_N   = 21                  ; 21 tiras de 16 puntos: la pantalla entera y una de sobra
SUELO_Y   = 192                 ; donde pisa
GRAVEDAD  = 90                  ; en 256 partes de punto
SALTO     = -1500

; ---------------------------------------------------------------- la memoria
        seccion ram
cuadros:  ds.w  1               ; cuantos han pasado
hay_cuadro: ds.b 1              ; 1: empieza uno nuevo
empieza:  ds.b  1               ; 1: han pulsado Start
jugando:  ds.b  1
izquierda: ds.b 1               ; 1: mira a la izquierda
anda:     ds.b  1
        even
heroe_x:  ds.w  1
heroe_y:  ds.l  1               ; la parte entera, en la palabra alta
heroe_vy: ds.l  1

        seccion p
; ---------------------------------------------------------------- la BIOS llama aqui
usuario:
        move.b  d0,PERRO
        tst.b   BIOS_PETICION
        bne     .a_jugar
        jmp     BIOS_VUELVE     ; 0: la primera vez que se enciende; no hay nada que preparar
.a_jugar:
        move    #$2700,sr       ; sin interrupciones hasta que este todo listo
        lea     PILA,sp
        move.b  d0,VECTORES_JUEGO
        move.b  d0,LETRAS_JUEGO
        bsr     prepara
        move.b  #1,BIOS_JUEGO
        move.b  #3,SONIDO       ; el Z80, desde el principio
        move    #4,IRQ_VISTA
        move    #$2000,sr

bucle:                          ; una vuelta por cuadro: 59 por segundo
        tst.b   hay_cuadro
        beq     bucle
        clr.b   hay_cuadro
        bsr     dibuja          ; lo primero, el video: el haz aun no ha llegado arriba
        tst.b   empieza
        beq     .sigue
        bsr     empieza_partida
.sigue: tst.b   jugando
        bne     .partida
        cmp     #1800,cuadros   ; medio minuto sin que nadie juegue: que mande la BIOS
        bcs     bucle
        jmp     BIOS_VUELVE
.partida:
        bsr     mueve
        btst    #BOT_D,BIOS_P1_NUEVO
        beq     bucle
        bsr     acaba_partida
        bra     bucle

; Start (con monedas en la recreativa). La llama BIOS_MANDOS desde el fin de cuadro: solo se apunta
pulsan_start:
        btst    #0,BIOS_START
        beq     .no
        move.b  #1,empieza
        move.b  #2,BIOS_JUEGO
        move.b  #1,BIOS_JUG1
.no:    rts
fin_de_demo:
moneda: rts

; ---------------------------------------------------------------- el fin de cuadro
fin_de_cuadro:
        btst    #7,BIOS_MODO
        bne     .juego
        jmp     BIOS_INT1
.juego: movem.l d0-d7/a0-a6,-(sp)
        move    #4,IRQ_VISTA
        move.b  d0,PERRO
        jsr     BIOS_MANDOS
        addq    #1,cuadros
        move.b  #1,hay_cuadro
        movem.l (sp)+,d0-d7/a0-a6
        rte
sin_usar:
        move    #3,IRQ_VISTA
        rte

; ---------------------------------------------------------------- preparar la pantalla
macro texto columna, fila, donde
        move    #FIJA+(\columna)*32+(\fila),d0
        lea     \donde,a0
        bsr     escribe
endm

prepara:
        lea     cuadros,a0      ; la memoria del juego, a cero
        move    #(heroe_vy+4-cuadros)/2-1,d0
.cero:  clr     (a0)+
        dbra    d0,.cero

        lea     colores,a0
        lea     PALETAS,a1
        move    #COLORES_N-1,d0
.color: move    (a0)+,(a1)+
        dbra    d0,.color
        move    #color(6,10,18),COLOR_FONDO

        move    #1,VRAM_PASO
        move    #FIJA,VRAM_DIR  ; la capa fija, con espacios
        move    #40*32-1,d0
.fija:  move    #' ',VRAM_DATO
        dbra    d0,.fija
        move    #SPR_Y,VRAM_DIR ; los sprites, sin altura: no salen
        move    #380,d0
.nada:  move    #0,VRAM_DATO
        dbra    d0,.nada
        move    #SPR_TAMANO,VRAM_DIR
        move    #380,d0
.entero: move   #$0FFF,VRAM_DATO
        dbra    d0,.entero

        moveq   #SUELO_N-1,d1   ; las tiras del suelo: dos casillas de alto, y todas pegadas a la primera
        move    #SPR_SUELO*64,d2
.suelo: move    d2,VRAM_DIR
        move    #suelo,VRAM_DATO
        move    #PAL_SUELO<<8,VRAM_DATO
        move    #suelo+1,VRAM_DATO
        move    #PAL_SUELO<<8,VRAM_DATO
        add     #64,d2
        dbra    d1,.suelo
        move    #SPR_Y+SPR_SUELO,VRAM_DIR
        move    #((496-SUELO_Y)<<7)|2,VRAM_DATO
        moveq   #SUELO_N-2,d1
.pega:  move    #PEGADO,VRAM_DATO
        dbra    d1,.pega

        move    #144,heroe_x
        move    #SUELO_Y-32,heroe_y
        texto   11, 6, t_titulo
        texto   12, 12, t_start
        rts

; escribe un texto: d0, la casilla de la capa fija; a0, el texto, acabado en 0
escribe:
        move    #32,VRAM_PASO   ; la de la derecha esta 32 palabras mas alla
        move    d0,VRAM_DIR
        moveq   #0,d1
.letra: move.b  (a0)+,d1
        beq     .fin
        move    d1,VRAM_DATO
        bra     .letra
.fin:   rts

t_titulo: dc.b  "MI JUEGO DE NEO GEO",0
t_start:  dc.b  "PULSA  START",0
t_nada:   dc.b  "            ",0
        even

; ---------------------------------------------------------------- dibujar
dibuja:
        moveq   #0,d3           ; que postura: 0 quieto, 4 el otro paso (cada una son 4 casillas)
        tst.b   anda
        beq     .quieto
        move    cuadros,d3
        lsr     #1,d3
        and     #4,d3
.quieto:
        move    #1,VRAM_PASO
        move    #SPR_HEROE*64,d2
        moveq   #0,d4           ; la tira: 0 y 1
.tira:  move    d2,VRAM_DIR
        move    d4,d0
        move    #PAL_HEROE<<8,d1
        tst.b   izquierda
        beq     .derecho
        eor     #1,d0           ; al mirar a la izquierda, las tiras al reves y cada una en espejo
        or      #1,d1
.derecho:
        add     d0,d0
        add     d3,d0
        add     #heroe,d0
        move    d0,VRAM_DATO
        move    d1,VRAM_DATO
        addq    #1,d0
        move    d0,VRAM_DATO
        move    d1,VRAM_DATO
        add     #64,d2
        addq    #1,d4
        cmp     #2,d4
        bne     .tira

        move    #496,d0
        sub     heroe_y,d0
        lsl     #7,d0
        or      #2,d0           ; dos casillas de alto
        move    #SPR_Y+SPR_HEROE,VRAM_DIR
        move    d0,VRAM_DATO
        move    #PEGADO,VRAM_DATO
        move    heroe_x,d0
        lsl     #7,d0
        move    #SPR_X+SPR_HEROE,VRAM_DIR
        move    d0,VRAM_DATO

        tst.b   jugando         ; el aviso de Start, a parpadeos
        bne     .fin
        lea     t_start,a0
        btst    #5,cuadros+1
        beq     .aviso
        lea     t_nada,a0
.aviso: move    #FIJA+12*32+12,d0
        bsr     escribe
.fin:   rts

; ---------------------------------------------------------------- la partida
empieza_partida:
        clr.b   empieza
        tst.b   jugando
        bne     .fin
        move.b  #1,jugando
        move.b  #$21,SONIDO
        move    #FIJA+11*32+6,d0
        lea     t_borra,a0
        bsr     escribe
        move    #FIJA+12*32+12,d0
        lea     t_nada,a0
        bsr     escribe
.fin:   rts
t_borra: dc.b   "                   ",0
        even

acaba_partida:
        clr.b   jugando
        clr.b   anda
        clr     cuadros
        move.b  #1,BIOS_JUEGO
        move.b  #3,BIOS_JUG1
        texto   11, 6, t_titulo
        rts

mueve:
        move.b  BIOS_P1,d7
        clr.b   anda
        btst    #DCHA,d7
        beq     .no_dcha
        clr.b   izquierda
        move.b  #1,anda
        cmp     #320-32,heroe_x
        bcc     .no_dcha
        addq    #2,heroe_x
.no_dcha:
        btst    #IZQ,d7
        beq     .no_izq
        move.b  #1,izquierda
        move.b  #1,anda
        tst     heroe_x
        beq     .no_izq
        subq    #2,heroe_x
.no_izq:
        move.l  heroe_vy,d0     ; caer
        add.l   #GRAVEDAD<<8,d0
        cmp     #SUELO_Y-32,heroe_y
        blt     .aire
        moveq   #0,d0           ; en el suelo: quieto o a saltar
        btst    #BOT_A,BIOS_P1_NUEVO
        beq     .aire
        move.l  #SALTO<<8,d0
        move.b  #$20,SONIDO
.aire:  move.l  d0,heroe_vy
        add.l   d0,heroe_y
        cmp     #SUELO_Y-32,heroe_y
        blt     .fin
        move.l  #(SUELO_Y-32)<<16,heroe_y
.fin:   rts
