; Los dibujos. Cada nombre vale el numero de su primera casilla.
        seccion c                               ; los sprites, en casillas de 16x16
        ds.b    128                             ; la 0, vacia
heroe:  incpng  "graficos/heroe.png", columnas  ; por tiras verticales, que es como dibuja la consola
suelo:  incpng  "graficos/suelo.png"

        seccion s                               ; las letras, en casillas de 8x8: la 65 es la A
        incpng  "graficos/letras.png"

        seccion p
colores:                                        ; las paletas, en orden: 0, 1, 2...
        incpal  "graficos/letras.png"
        incpal  "graficos/heroe.png"
        incpal  "graficos/suelo.png"
PAL_LETRAS = 0
PAL_HEROE  = 1
PAL_SUELO  = 2
COLORES_N  = (*-colores)/2
