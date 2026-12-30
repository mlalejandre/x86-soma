# El ensamblador de Neo Geo de SOMA

<!-- SOMA_1407_NEOGEO_ENSAMBLADOR -->

Para escribir juegos de Neo Geo en ensamblador: el 68000 del programa y el Z80 del sonido, con los gráficos y las voces en el mismo sitio. Lo
que sale es lo que se escribe: no cambia una instrucción por otra ni añade nada.

## Lo básico

```
; un comentario
bucle:                      ; una etiqueta lleva : detrás
        move.w  #5,d0
.otra:  dbra    d0,.otra    ; con punto delante es local: vale hasta la siguiente etiqueta normal
        bra     bucle       ; el tamaño del salto lo elige solo (bra.s o bra.w, si se quiere fijar)
```

Si no se dice el tamaño, es `.w`. Da igual escribir `move` o `movea`, `add` o `addi`: se entiende por los operandos. Valen `4(a0)` y `(4,a0)`.
Una dirección suelta (`move.w vidas,d0`) usa la forma corta si cabe; `vidas.w` y `vidas.l` la fijan.

## Las secciones

Cada ROM del cartucho es una sección. Se puede ir y volver: cada una sigue donde se quedó.

| Sección | Qué es | Cabe | Una etiqueta vale |
|---|---|---|---|
| `seccion p` | El programa, siempre a la vista en `$000000` | 1 MB | Su dirección |
| `seccion banco 0` a `7` | Lo que se ve en `$200000` al elegir ese banco | 1 MB cada uno | Su dirección |
| `seccion c` | Los sprites | 128 MB | El número de casilla de 16×16 |
| `seccion s` | La capa fija (letras y marcadores) | 512 KB | El número de casilla de 8×8 |
| `seccion v1`, `v2` | Las voces y efectos (ADPCM-A y ADPCM-B) | 16 MB cada una | La página de 256 bytes |
| `seccion m` | El programa del Z80 | 4 MB | Su dirección |
| `seccion ram` | La memoria del juego, de `$100000` a `$10F2FF` | 62208 bytes | Su dirección |
| `seccion ramz` | La memoria del Z80, desde `$F800` | 2 KB | Su dirección |

Así, un gráfico se usa por su nombre:

```
        seccion c
heroe:  incpng  "graficos/heroe.png", columnas
        seccion p
        move.w  #heroe,d0           ; la primera casilla del héroe
paleta_heroe:
        incpal  "graficos/heroe.png"
        seccion ram
vidas:  ds.w    1
```

## Datos y archivos

| Directiva | Qué hace |
|---|---|
| `dc.b`, `dc.w`, `dc.l` | Valores; en `dc.b`, también textos: `dc.b "HOLA",0`. Para el Z80, `db`, `dw` |
| `ds.b n`, `ds.w n`, `ds.l n` | Reserva sitio. `ds.b 10,$FF` lo rellena |
| `even`, `align 256` | Pasa a una dirección par, o a un múltiplo |
| `org $200` | Sigue en esa dirección (solo hacia delante) |
| `include "codigo/otro.asm"` | Mete otro archivo de código |
| `incbin "datos/mapa.bin"` | Mete un archivo tal cual. Con `, desde, cuantos`, un trozo |
| `incpng "graficos/x.png"` | Un PNG como casillas, de izquierda a derecha y de arriba abajo |
| `incpng "graficos/x.png", columnas` | Por tiras verticales, que es como dibuja la consola |
| `incpng "graficos/x.png", paleta "graficos/y.png"` | Con los colores en el orden de otro PNG |
| `incpal "graficos/x.png"` | Los 16 colores de un PNG |

Los archivos se buscan desde la carpeta del proyecto. Un PNG lleva 15 colores como mucho y el transparente, que es lo que no tiene opacidad o el
magenta puro (`FF00FF`).

## Valores

Números: `25`, `$1F`, `0x1F`, `%1010`, `'A'`. Se pueden separar con `_`: `$3C_0002`. `*` es la dirección actual.

Operaciones: `+ - * / %`, `<< >>`, `& | ^ ~`, `== != < > <= >=`, `&& || !` y paréntesis, con las prioridades de C.

| Función | Da |
|---|---|
| `banco(etiqueta)` | En qué banco está |
| `alto(x)`, `bajo(x)` | Los 16 bits altos o bajos |
| `color(r, g, b)` | Un color de la consola; cada uno, de 0 a 31 |
| `casillas("x.png")`, `ancho("x.png")`, `altura("x.png")` | Lo que mide un PNG |
| `tamano("x.bin")` | Los bytes de un archivo |
| `existe("x.bin")` | 1 si está ese archivo |
| `definido(x)` | 1 si `x` ya está definido |

`P_TAM` y `C_TAM` son los tamaños de esas ROM. `nombre = valor` (o `equ`) hace una constante; `nombre set valor`, una que puede cambiar.

Para los campos de una estructura:

```
        rsreset
EN_X    rs.w    1
EN_Y    rs.w    1
EN_VIDA rs.b    1
EN_TAM  rs.b    0
        move.w  EN_X(a0),d0
```

## Macros, condiciones y repeticiones

```
macro suma_puntos cuantos, jugador
        move.w  #\cuantos,d0
        lea     \jugador,a0
.l\@:   jsr     suma
endm
        suma_puntos 100, puntos_1

        if DEPURA && !definido(RAPIDO)
        jsr     pinta_datos
        elseif DEPURA == 2
        nop
        else
        nop
        endif

i set 0
        rept 16
        dc.w    i*i
i set i+1
        endr
```

`\@` es distinto en cada llamada, para que las etiquetas de dentro no choquen. Sin nombres de parámetros, se usan `\1`, `\2`...

`assert tamano("x.bin") == 512, "el mapa no mide 512"` para si no se cumple. `error "texto"` para siempre.

## Los errores

Cada uno dice el archivo, la línea, qué pasa y qué hacer. Si está dentro de una macro, también desde dónde se la llamó. Se enseñan hasta 20 de una
vez.
