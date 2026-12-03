# Parche 451: Partituras, un editor de partituras con sintetizador MIDI

Aplicación nueva al estilo de **Encore**: escribir y editar partituras con el ratón y el teclado, grabarlas tocando, oírlas con un
sintetizador propio y prepararlas (transportar, extraer partes, maquetar). Icono «PARTITURAS» (columna *Media*) u orden
`partitura`.

## Cómo se usa

| Para | Haz |
|---|---|
| Poner una nota | Modo escritura (N, el lápiz): clic en el pentagrama, o la letra **A–G** (octava más cercana a la anterior) |
| Elegir la figura | **1–7** (7 redonda, 6 blanca, 5 negra, 4 corchea, 3 semicorchea, 2 fusa, 1 semifusa) o la paleta |
| Puntillo / tresillo / silencio | **.** / botón «3» / **0** |
| Acorde | **Mayús+letra** (la nota encima de la más aguda) o **Mayús+clic** |
| Alteraciones | **+** sostenido, **-** bemol, **=** becuadro; **↑ ↓** un semitono, **Ctrl+↑ ↓** una octava |
| Ligadura | **T** (pone una nota igual, ligada) |
| Moverse | **← →** figura a figura, **Ctrl+← →** compás a compás, **Tab** pentagrama siguiente, clic derecho elige sin escribir |
| Borrar | **Supr** (la figura pasa a silencio), **Retroceso** borra y vuelve |
| Letra / cifrado | **L** / **K**: se escribe abajo y **Intro** pasa a la nota siguiente (como en Encore) |
| Reproducir | **Espacio** (desde lo elegido o el cursor); Reproducir → desde el principio, metrónomo |
| Grabar | **R** o el botón rojo: un compás de cuenta y a tocar con **A S D F G H J K L** (blancas) y **W E T Y U O P** (negras), **Z/X** octava; Espacio para |
| Deshacer | **Ctrl+Z**, **Ctrl+Y** (32 pasos) |
| Guardar / abrir | **Ctrl+S** / **Ctrl+O**: `.spt`, `.mid`, `.musicxml` |

Menús: **Archivo** (nuevas: piano, voz y piano, guitarra con tablatura, cuarteto de cuerda, grupo de rock, coro SATB o un
instrumento; abrir, guardar, exportar MIDI, MusicXML y la parte del pentagrama elegido), **Editar**, **Notas** (figuras,
alteraciones, articulaciones, dinámicas ppp…fff, cifrado y letra), **Compás** (2/4 … 12/8, otro, repeticiones, doble barra),
**Armadura** (las 15), **Partitura** (título, autor, tempo, transportar, compases por sistema), **Pentagramas** (ver la
partitura o una parte, nombre, tablatura, quitar, añadir 24 instrumentos y batería) y **Reproducir** (tocar, grabar, metrónomo,
ajuste de la grabación, instrumento del pentagrama).

## Cómo está hecho

- **`src/apps/partitura.c`** (el modelo, sin pantalla ni sonido): compases siempre llenos, lo que no cabe sigue ligado en el
  siguiente, alteraciones visibles según la armadura y el compás, eventos con repeticiones/ligaduras/dinámicas, `.spt`, MIDI
  (con mapa de tempo) y MusicXML, y la cuantización de lo grabado. Nuevo: `pt_recorrido` (los compases en el orden en que
  suenan), batería con cada sonido en su línea (fa4 bombo, do5 caja, sol5 charles… `pt_bat_sonido`), el cifrado se transporta
  y MusicXML lee cifrado, dinámicas y articulaciones.
- **`src/apps/sinte.c`**: 32 voces solo con enteros (el núcleo no usa coma flotante); un modelo por familia General MIDI. Se
  arregla un desbordamiento de 64 bits en la tabla del seno (cerca de π/2).
- **`src/apps/partitura_glifos.c`**: los signos (cabezas, claves de sol/fa/do, alteraciones, silencios, corchetes, calderón,
  acento) son contornos (elipses y trazos de grosor variable por curvas Catmull-Rom) rasterizados con `vraster.h` y guardados en
  una caché por tamaño.
- **`src/apps/partitura_dibujo.inc`**: la maqueta (cada compás mide lo que piden sus figuras, con más espacio a las largas por la
  raíz cuadrada de la duración; los compases se reparten en sistemas y se estiran hasta el margen) y el grabado (barras de
  corcheas por pulsos con la inclinación limitada, plicas según la posición, segundas desplazadas, alteraciones escalonadas…).
- **`src/apps/partitura_gui.c`**: la ventana, deshacer (copias de la partitura), archivos y un hilo de sonido que mezcla a
  48 kHz con la cola de audio a unos 40 ms; mientras graba lee las teclas físicas (`teclado_pulsada`) cada milisegundo y anota
  cada toque en el tiempo que se oye (descontando la cola).
- Integración: ventana `APP_PARTITURA`, icono `ICON_PARTITURA`, orden `partitura` (`src/agent/shell_partitura.c`) y doble clic
  en `.spt`, `.mid`, `.midi` y `.musicxml` en Archivos.

## Pruebas

- `test_partitura_451`: el modelo (2823 comprobaciones).
- `test_sinte_451`: afinación por autocorrelación, envolventes, batería, mezcla y lo que tarda.
- `test_partitura_gui_451`: la ventana pintada en el anfitrión con la fuente de verdad y el hilo de sonido en un pthread:
  teclado, ratón en clave de fa, acordes, tresillos, deshacer, menús, letra y cifrado, tablatura, batería, partes, guardar y
  abrir `.spt`/MIDI/MusicXML, transportar, reproducir (el reloj avanza a 48 kHz, las repeticiones) y grabar do-mi-sol con
  teclas simuladas (negra, negra, blanca). Con una carpeta como argumento guarda capturas PNG.

`tests/test_srcfs_pack.py` ahora empaqueta las fuentes como `ejecutar.py`, una arquitectura cada vez (antes las dos juntas, una
imagen que nunca se hace y en la que ya no cabía todo). Ojo: la región de fuentes (SRCFS, 4 MiB) de x86_64 queda casi llena.

Limitaciones: una voz por pentagrama, sin ligaduras de expresión ni casillas de 1.ª/2.ª vez, y los teclados MIDI USB todavía no
se reconocen (para grabar se usa el teclado del ordenador).

No hace falta nada más que compilar: `make`.
