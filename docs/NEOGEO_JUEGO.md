# Hacer un juego de Neo Geo en SOMA

<!-- SOMA_1410_NEOGEO_MOTOR -->

`megadrive neogeo nuevo Mi Juego` crea la carpeta con un juego de plataformas entero: título, tres niveles, enemigos, un jefe, música, efectos,
marcador y récord. Detrás del nombre se puede elegir otra plantilla:

| Plantilla | Qué trae |
|---|---|
| `plataformas` | Anda, salta y dispara. Es la que sale si no se dice nada |
| `naves` | La pantalla avanza sola y hay una nave nodriza al final |
| `lucha` | «Duelo en el muelle»: dos luchadores, contra la máquina o contra otro. Los golpes están en sus fichas |
| `puzle` | «Marea»: juntar piezas iguales antes de que se acabe el tiempo. En NeoScript |
| `aventura` | «El faro dormido»: un juego terminado, con cinco niveles, jefe, historia, dos jugadores, español e inglés |
| `vacio` | El motor y un dibujo que se mueve con el mando |
| `ensamblador` | Sin motor: todo en ensamblador |
| `calibra` | No es un juego: mide la consola en la que se ejecuta (`docs/PARCHE_1421_NEOGEO_CALIBRA.md`) |

## Sin programar

Los formatos de los personajes, los niveles, los efectos y las canciones están en `motor/LEEME.txt`, dentro de cada proyecto
(`src/apps/neo_motor/motor/LEEME.txt` en las fuentes). Son archivos de texto y PNG.

Los PNG pueden llevar los colores que se quiera. SOMA reparte los de los niveles y los fondos en hasta 16 paletas de 15 colores, y junta los más
parecidos si no caben. Un personaje de hasta 15 colores usa una paleta; con más, una por casilla de 16x16, hasta ocho, y lo que ha hecho lo
dice en `salida/informe.txt`.

Las cajas de un personaje pueden cambiar con el dibujo: `cuerpo 5: x y ancho alto` es por donde le pueden dar en el dibujo 5, y
`golpe 6: x y ancho alto`, por donde pega en el 6 (`golpe 5: no`: en ese no pega). Los dibujos que no dicen nada usan `cuerpo:` y `golpe:`. Con
el suelo y las paredes choca siempre la de `cuerpo:`.

Los WAV sin comprimir se convierten al formato de las voces de la consola, a 18.518 muestras por segundo.

Una canción puede ser un WAV entero, o llevarlo por encima de sus notas: `grabacion: sonido/tema.wav`, `hz: 22050`, `volumen: 15` y, si no se repite, `vuelve: no`.
Un efecto también: `frase: grabacion sonido/frase.wav hz 16000 vol 15`. Van por el canal ADPCM-B, así que solo suena una grabación a la vez.
Lo convertido se guarda en `salida/datos/` y no se vuelve a hacer mientras no cambie el WAV.  <!-- SOMA_1441_NEOGEO_GRABA -->

### Rampas y casillas por delante

<!-- SOMA_1438_NEOGEO_CAPAS -->

En `tipos:` de un nivel, además de `solido`, `tablon` y `pincho`, hay `sube` y `baja` (rampas de una casilla) y `sube1` `sube2` `baja1` `baja2` (suaves, en dos).
`delante: 112x14`, detrás del mapa y con sus mismas medidas, son las casillas que tapan a los personajes. En código, `pon_plano(DELANTE, ...)` pone
cualquier plano por delante de los sprites, y `quita_delante()` lo quita. Mientras está, quedan 359 tiras para lo demás en vez de 380.

### Una lucha

<!-- SOMA_1437_NEOGEO_GOLPES -->

Un juego de lucha son luchadores (`comportamiento: luchador`), niveles que hacen de escenario y un programa de una línea: `duelo("EL TÍTULO")`, de
`motor/lucha.ns`. Cada golpe es una línea de la ficha del luchador:

    movimiento gaviota: boton=A antes=adelante,abajo,adelante donde=suelo dibujos=8*3,13*22,6*8 dano=12 empuja=4 aturde=20 tumba=1 avanza=1.5 sube=7

Pega donde diga la caja `golpe N:` del dibujo N. Todos los campos están en `motor/LEEME.txt`. Si hace falta algo que la tabla no da, `lucha.ns` se puede copiar
a `codigo/` y cambiar.

### Un juego entero

En `proyecto.txt` se dice cómo es la partida: uno o dos jugadores, vidas, cuántas veces se puede continuar, si al morir se sigue en el sitio, el
menú, los idiomas y las escenas. En la consola, el nivel al que se ha llegado, los récords y las opciones se guardan en la tarjeta de
memoria; en la recreativa, en la suya. Start hace pausa en la consola.

En un nivel se pueden marcar **zonas**: `zona x y ancho alto: lo que pasa`. Cuando el jugador entra, se cuenta una escena, cambia la música, aparece
alguien, la cámara se queda quieta, se va a otro nivel... Con `avisa 3` llama a tu función `al_zona(3)`, si la has puesto con `al_zona = mi_funcion`.

Un personaje puede ser también un punto de control, un muelle, una plataforma que va y viene, una caja que se rompe y suelta algo, un arma, una
llave, una puerta o alguien que habla. Los enemigos y los jefes atacan de seis maneras.

La historia va en `escenas/`: páginas con una imagen, quién habla y el texto en cada idioma. Las letras llevan tildes, eñes y signos de apertura.

## Con código

`motor/juego.ns` es el juego hecho con esos archivos. Está escrito en NeoScript y se puede cambiar. También se puede no usar: con
`import motor` quedan solo las piezas.

| Pieza | Lo principal |
|---|---|
| `lineas.ns` | `pon_lineas(cielo, ondas, y)`: el cielo en degradado y las ondas del fondo; `sin_lineas()`. `pon_suelo(...)`, `mueve_suelo(x)`, `quita_suelo()`: el suelo en perspectiva |
| `consola.ns` | `espera_cuadro()`, `espera(n)`, `cuadros`, `en_linea(y, f)` para efectos a mitad de la pantalla |
| `pantalla.ns` | `pinta(casilla, x, y, cols, filas, paleta, modo)`, `pinta_encogido(...)`, `pinta_a(...)` (a un tanto de su tamaño), `tiras_libres()`. De un actor, `talla(a, n)`, en `juego.ns` |
| `planos.ns` | `pon_plano(n, mapa, ancho, alto, casilla, paleta, repite)`, `mueve_plano(n, x, y)` |
| `texto.ns` | `escribe(col, fila, texto, paleta)`, `escribe_centro`, `escribe_num`, `borra_texto()` |
| `paletas.ns` | `pon_paleta(n, colores)`, `pon_luz(0 a 32)`, `funde_a_negro()` |
| `mandos.ns` | `mando`, `mando_nuevo`, `mando2`, `quien_empieza()`, `acaba_partida()` |
| `cuentas.ns` | `seno(a)`, `coseno(a)`, `azar_hasta(n)`, `tocan(...)` |
| `partida.ns` | `guardado`, `guarda()`, `idioma`, `dificultad`, `apunta_record(puntos)` |
| `escenas.ns` | `texto(TX_MIO)`, `cuenta_escena(E_INICIO)`, `habla(E_ABUELA)` |
| `menus.ns` | `pantalla_titulo()`, `menu_principal()`, `pantalla_opciones()`, `pantalla_creditos()` |
| `sonido.ns` | `suena(S_SALTO)`, `musica(M_CAMPO)`, `calla()`. Se pueden pedir hasta 15 en un cuadro: esperan su turno |

Un personaje con `comportamiento: propio 0` llama en cada cuadro a la función que se guarde en `propios[0]`:

```
import juego

def mi_enemigo(a: Actor):
    a.x -= 1.5
    a.y = 100 + seno(a.t * 4) / 8

def principal():
    propios[0] = mi_enemigo
    juego_completo()
```

El lenguaje se explica en `docs/NEOSCRIPT.md`.

## Lo que gasta

El motor pinta en cada cuadro las tiras que se le piden y solo escribe en el vídeo las que han cambiado. Cada fondo gasta 21 tiras por línea de
las 96 que hay. `megadrive inspector` mide el juego en marcha.
