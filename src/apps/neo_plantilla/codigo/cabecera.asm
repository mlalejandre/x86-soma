; Lo que la consola busca al principio del cartucho. Casi nunca hay que tocarlo.
        seccion p
        org     0
        dc.l    PILA,$C00402                    ; los vectores del 68000: los errores, a la BIOS (en SOMA ensena que ha pasado)
        dc.l    $C00408,$C0040E,$C00414,$C00426,$C00426,$C00426,$C0041A,$C00420
        dc.l    $C00426,$C00426,$C00426,$C00426,$C00426,$C0042C
        org     $64
        dc.l    fin_de_cuadro,sin_usar,sin_usar

        org     $100
        dc.b    "NEO-GEO",0
        dc.w    PROYECTO_NUMERO                 ; de proyecto.txt
        dc.l    P_TAM                           ; lo que mide el programa
        dc.l    guardado                        ; lo que la recreativa guarda al apagar
        dc.w    64                              ; cuanto
        dc.b    2,0                             ; 2: sin presentacion con el logotipo de la consola
        dc.l    opciones,opciones,opciones      ; las opciones de la recreativa, por paises
        jmp     usuario.l                       ; lo que llama la BIOS
        jmp     pulsan_start.l
        jmp     fin_de_demo.l
        jmp     moneda.l

; La consola de verdad comprueba aqui un codigo antes de arrancar el cartucho. SOMA no lo incluye ni lo necesita: si lo tienes, guardalo
; en datos/seguridad.bin y se mete solo.
        org     $182
        dc.l    seguridad
seguridad:
        if existe("datos/seguridad.bin")
        incbin  "datos/seguridad.bin"
        endif
        even

opciones:                                       ; 16 letras de nombre y ninguna opcion
        dc.b    "MI JUEGO        "
        dc.w    $FFFF,$FFFF
        dc.b    $FF,$FF
        ds.b    10,0

        seccion ram
guardado: ds.b  64
        seccion p
