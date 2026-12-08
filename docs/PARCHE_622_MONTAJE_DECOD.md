# Parche 622 — Montaje (1): el decodificador aislado entrega fotogramas para editar

<!-- SOMA_622_MONTAJE_DECOD -->

Petición del autor: un editor de vídeo del estilo de iMovie para SOMA. Va en varios parches; este pone la base: poder sacar
fotogramas de cualquier vídeo, uno a uno y desde el punto que se pida, para las miniaturas, la vista previa y la exportación.
**Necesita `make`.**

## El cambio

- **Un modo nuevo del reproductor aislado (`vplay`, ring 3): «fotogramas»** (`VP_MODE_FRAMES`, `src/user/vplay/vp_core.c`).
  Usa los mismos decodificadores que SOMA Media (H.264, H.265 y VP9, en MP4, MOV, MKV y WebM), pero sin reloj ni sonido:
  - decodifica desde el punto pedido (salta a la clave anterior y decodifica sin convertir hasta llegar) y publica los
    fotogramas de uno en uno, en orden de presentación, cada uno en cuanto el núcleo ha recogido el anterior;
  - cada fotograma lleva su instante y el salto al que pertenece: tras un salto, los que estuvieran listos se descartan;
  - si se pide un ancho máximo, reduce la imagen con un **promedio de área exacto** (cada píxel es la media de lo que cubre,
    con decimales: como `area` de ffmpeg o `BOX` de Pillow). Sirve para las miniaturas y para exportar a 720p desde 1080p.
- **En el núcleo, dos instancias independientes** (`vpf_start`, `vpf_seek`, `vpf_next`, `vpf_stop` en
  `src/arch/x86_64/vplay_sys.c`): dos vídeos a la vez, para encadenar uno con otro en una transición. Todo lo que dice el
  proceso se comprueba antes de copiarlo (tamaño, búfer, salto).
- **`src/apps/montaje.c`**: cualquier archivo de Mi unidad, del almacén BIGFS o del sistema como fuente del decodificador
  (`montaje_fuente`), y la orden **`montaje fotogramas <ruta> [desde_ms] [cuántos] [ancho]`**, que decodifica y dice el
  instante, el tamaño y una suma de cada fotograma.
- Solo en PC x86_64 (el decodificador aislado no existe en la Raspberry Pi; allí la orden lo dice).

## Comprobado

| Prueba | Resultado |
|---|---|
| `tests/test_vplay_252.py` (en `make test`): guion nuevo «fotogramas» en el anfitrión, con tres vídeos (Baseline, High con fotogramas B y sin sonido), a tamaño real y a 320 de ancho: 20 desde el principio, salto a 3 s, atrás a 0,5 s y casi al final hasta acabar | bien: en orden, sin huecos, del tamaño pedido |
| El primer fotograma tras saltar a 3 s frente al de ffmpeg en ese instante | 48 dB a tamaño real y 48 dB reducido (frente al mismo promedio de área hecho en Python) |
| Los guiones de antes (reproducir, saltos, red lenta, corte, solo audio) | bien |
| `tests/prueba_montaje_622.py` en QEMU: MP4 1280x720 a 320 de ancho y a tamaño real desde 3 s, WebM (VP9) desde 2 s, un M4A sin vídeo (lo dice, no se cuelga) y un archivo que no existe | 7 de 7 |
| Velocidad en QEMU sin KVM (720p H.264) | 100 fotogramas en 6 s (tamaño real) y 7,2 s (reducidos a 320) |
| `tests/prueba_media_579.py mp4 webm` (el reproductor sigue igual) | 18 de 18 |
| `make ARCH=aarch64` | compila |
