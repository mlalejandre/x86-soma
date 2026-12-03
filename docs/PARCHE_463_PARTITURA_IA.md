# Parche 463: Partituras compone con la IA

Partituras ya sabe **pedirle música a la IA**. Se escribe lo que se quiere, por ejemplo

> crea una melodía allegro en do mayor con un compás de 3 por 4 y doce compases y que se escriba en el pentagrama

y la obra aparece escrita en el pentagrama (doce compases de 3/4, do mayor, tempo 132), lista para oírla con Espacio.

## Dónde se pide

- **En la ventana**: menú **IA** → *Pedir a la IA…* (o la tecla **I**). Se abre una barra abajo: se escribe la petición y
  **Componer**. Mientras la IA trabaja, el pie de la ventana lo dice con tres notas que saltan, la fase («componiendo»,
  «comprobando los compases», «corrigiendo lo que no cuadra») y los segundos. Se puede seguir mirando la partitura.
- **Peticiones de un clic** (menú IA): componer una melodía nueva o un vals para piano (abren la barra con el texto para
  cambiarlo), **continuar** la partitura ocho compases más, **añadir un acompañamiento** de piano en clave de fa, **poner el
  cifrado** de los acordes, **añadir una segunda voz** (terceras y sextas) y **hacer una variación** más animada.
- **Desde el orbe**: «componme un vals para piano en sol mayor», «crea una melodía triste en la menor de dieciséis compases»…
  La obra se guarda en la carpeta **Audio** con su título (`.spt`) y se abre en Partituras.
- **Orden**: `partitura ia <petición>` (espera a que acabe y la deja en la ventana).

Si la petición habla de la partitura que hay («continúa», «añade un bajo», «armonízala», «cambia el ritmo»…) y tiene notas,
se le manda al modelo entera (en ABC) y devuelve la obra completa con los cambios; si no, es una obra nueva (y se guarda
aparte). En los dos casos **Ctrl+Z** vuelve a lo de antes.

## Cómo funciona

1. **El modelo escribe ABC.** La notación ABC es texto (`X:1`, `M:3/4`, `L:1/8`, `K:C`, `E2 G2 c2 | …`), los modelos la conocen
   bien y es fácil de comprobar. Las instrucciones le piden la cabecera completa, que cada compás sume exactamente lo que dice
   `M:`, el número exacto de compases, cuatro por línea, frases de cuatro compases con un motivo, empezar y acabar en la tónica
   y cadencia final, voces (`V:1` melodía, `V:2` bajo) e instrumento (`%%MIDI program`) si hace falta, y una línea final `NOTA:`
   que la describe.
2. **SOMA lo lee** (`partitura_abc.c`) tolerando lo que suelen añadir: charla antes y después, vallas de código, líneas de prosa
   entre la música, `Q:"Allegro"` con palabra. Entiende alturas y octavas, alteraciones (que duran hasta la barra) y armadura
   (también modos: dórico, mixolidio…), figuras con cualquier `L:`, puntillos y duraciones que hay que partir en figuras
   ligadas, silencios (`z`, `Z4`), acordes, ligaduras, ritmo con puntillo (`>` `<`), tresillos, cifrado, dinámicas y
   articulaciones, notas de adorno (se saltan), repeticiones y finales, cambios de compás, tonalidad y tempo en medio, varias
   voces con su clave, nombre e instrumento, batería por el canal 10, letra (`w:`) y anacrusa.
3. **Se comprueba**: la suma de cada compás de cada voz y el número de compases pedido (en cifras o en palabras; «ocho compases
   más» suma los que ya hay). Si algo falla, se le devuelve la obra **una vez** con los errores exactos («El compás 2 suma 4
   corcheas y debe sumar 6», «Tiene 4 compases y se pidieron 12») y se queda la mejor de las dos. Lo que aún no cuadre se
   rellena con silencio o se recorta, para que el pentagrama siempre sea correcto, y se avisa.
4. Si la petición dice el tempo con palabra («allegro», «andante», «muy rápido»…) y el modelo no puso `Q:`, se aplica.

El modelo corre en el hilo `partitura_ia`; la ventana solo mira el estado en cada tick.

## ABC como formato

Partituras abre `.abc` (también con doble clic en Archivos) y exporta a ABC (*Archivo → Exportar ABC*, `partitura guarda
x.abc`): con `L:1/16`, cambios de compás, tonalidad y tempo, repeticiones, tresillos, cifrado, dinámicas, articulaciones,
alteraciones, ligaduras, voces con clave, nombre e instrumento, cuatro compases por línea y la letra. Lo que se exporta se
vuelve a leer igual (lo comprueban las pruebas).

## Archivos

- `src/apps/partitura_abc.c/.h`: leer y escribir ABC.
- `src/apps/partitura_ia.c/.h`: las instrucciones del compositor, la petición (compases, tempo), la ronda de corrección, el
  hilo y lo del orbe.
- `src/apps/partitura_gui.c`, `partitura_dibujo.inc`: el menú IA, la barra, el aviso animado, abrir/exportar ABC, `partitura ia`.
- `src/agent/agent_ruta.c/.h` (`ar_partitura`) y `src/agent/agent.c`: la ruta del orbe (no se confunde con «escribe la letra de
  una canción», «pon música», «busca partituras de Bach», «qué es una melodía», «dibuja un pentagrama» o un documento sobre
  música).
- `src/apps/fm.c`: los `.abc` se abren en Partituras.

## Pruebas

- `tests/test_partitura_abc_463.c` (114 comprobaciones, con ASan y UBSan): lectura de cada elemento de ABC, charla y vallas,
  armaduras y modos, compases que no cuadran y su diagnóstico, ida y vuelta ABC → partitura → ABC con tres obras, 4000
  mutaciones (ninguna rompe nada y todos los compases quedan exactos), compases y tempo pedidos, la IA con un modelo falso
  (bien a la primera, corregida, corrección peor, sin música, el modelo falla, cambio sobre la que hay, el hilo) y la ruta del
  orbe (8 peticiones que sí y 11 que no).
- `tests/test_partitura_gui_451.c` ampliado: la tecla I, la barra, el aviso mientras compone, la obra en la ventana, Ctrl+Z y
  Ctrl+Y, el menú IA (continuar manda la partitura y cuenta 12 + 8 compases), la orden, exportar y abrir `.abc` y el fallo del
  modelo.

Hace falta `make`.
