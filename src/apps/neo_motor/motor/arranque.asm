; Lo que la consola busca al principio del cartucho, y las interrupciones. Casi nunca hay que tocarlo.
        seccion p
        org     0
        dc.l    $10F300,$C00402                 ; los vectores: los errores, a la BIOS
        dc.l    $C00408,$C0040E,$C00414,$C00426,$C00426,$C00426,$C0041A,$C00420
        dc.l    $C00426,$C00426,$C00426,$C00426,$C00426,$C0042C
        org     $64
        dc.l    _fin_de_cuadro,_linea,_nada

        org     $100
        dc.b    "NEO-GEO",0
        dc.w    PROYECTO_NUMERO                 ; de proyecto.txt
        dc.l    P_TAM
        dc.l    guardado                        ; lo que la recreativa guarda al apagar
        dc.w    64
        dc.b    2,0                             ; 2: sin la presentacion con el logotipo de la consola
        dc.l    _opciones,_opciones,_opciones
        jmp     _usuario.l                      ; lo que llama la BIOS
        jmp     _pulsan_start.l
        jmp     _fin_de_demo.l
        jmp     _moneda.l

; La consola de verdad comprueba aqui un codigo antes de arrancar el cartucho. SOMA no lo incluye ni lo necesita: si lo tienes, guardalo
; en datos/seguridad.bin y se mete solo.
        org     $182
        dc.l    _seguridad
_seguridad:
        if existe("datos/seguridad.bin")
        incbin  "datos/seguridad.bin"
        endif
        even

_opciones:                                      ; 16 letras de nombre y ninguna opcion
        dc.b    "JUEGO DE SOMA   "
        dc.w    $FFFF,$FFFF
        dc.b    $FF,$FF
        ds.b    10,0

        seccion ram
guardado: ds.b  64                              ; 64 bytes que no se borran al empezar: para los records
        seccion p

_usuario:
        move.b  d0,$300001
        tst.b   $10FDAE
        bne     .a_jugar
        bsr     _borra_guardado                 ; 0: la primera vez que se enciende
        jmp     $C00444
.a_jugar:
        move    #$2700,sr
        lea     $10F300,sp
        move.b  d0,$3A0013                      ; los vectores y las letras, los del cartucho
        move.b  d0,$3A001B
        jsr     _inicia
        jsr     prepara_pantalla
        move.b  #1,$10FDAF                      ; presentacion
        move.b  #3,$320000
        move    #7,$3C000C
        move    #$2000,sr
        jsr     principal
        jmp     $C00444                         ; si principal acaba, que siga la BIOS

_borra_guardado:
        lea     guardado,a0
        moveq   #15,d0
.b:     clr.l   (a0)+
        dbra    d0,.b
        rts

_pulsan_start:                                  ; Start, con monedas en la recreativa: lo comprueba la BIOS
        move.b  $10FDB4,d0
        or.b    d0,han_pulsado
        rts
_fin_de_demo:
_moneda: rts

_fin_de_cuadro:
        btst    #7,$10FD80
        bne     .juego
        jmp     $C00438
.juego: movem.l d0-d7/a0-a6,-(sp)
        move    #$2200,sr                       ; que los avisos por linea esperen: aqui se escribe en el video (SOMA_1422)
        move    #4,$3C000C
        move.b  d0,$300001
        tst.w   _lin_on                         ; los avisos por linea: el contador ya se ha cargado para llegar arriba; despues, cada cuatro lineas
        beq     .sin_avisos
        move.w  _lin_ini,_lin_n
        move.w  #0,$3C0008
        move.w  _lin_per,$3C000A                ; SOMA_1432_NEOGEO_SUELO: 1535, o 383 si lo primero es el suelo
        jsr     _su_empieza
.sin_avisos:
        addq    #1,cuadros
        tst.b   _listo
        beq     .tarde
        jsr     _vuelca
        jsr     _lin_copia
        jsr     $C0044A                         ; la BIOS lee los mandos
        jsr     _lee_mandos
        clr.b   _listo
        bra     .fin
.tarde: addq    #1,perdidos
        jsr     $C0044A
        jsr     _apunta_mandos
; SOMA_1414_NEOGEO_MUSICA
.fin:   lea     _sonidos,a0                        ; las ordenes del sonido: hasta seis en cada cuadro
        moveq   #0,d0
        move.b  _son_s,d0
        moveq   #5,d1
.son:   cmp.b   _son_e,d0
        beq     .callado
        move.b  0(a0,d0.w),$320000
        addq.b  #1,d0
        and.b   #15,d0
        moveq   #70,d2                          ; que al Z80 le de tiempo a cogerla
.espera:
        dbra    d2,.espera
        dbra    d1,.son
.callado:
        move.b  d0,_son_s
        move.l  al_cuadro,d0
        beq     .no
        move.l  d0,a0
        jsr     (a0)
.no:    movem.l (sp)+,d0-d7/a0-a6
_nada_rte: rte
_linea: movem.l d0-d2/a0-a1,-(sp)
        move    #2,$3C000C
        move.l  al_linea,d0
        beq     .no
        move.l  d0,a0
        jsr     (a0)
.no:    movem.l (sp)+,d0-d2/a0-a1
        rte
_nada:  move    #1,$3C000C
        rte
