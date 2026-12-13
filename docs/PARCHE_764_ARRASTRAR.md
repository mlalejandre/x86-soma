# Parche 764: arrastrar y soltar

Marca: `SOMA_764_ARRASTRAR`. Tercer paso del plan de Archivos y arrastrar y soltar (`CLAUDE.md`, «Lo siguiente»).

## Lo que se puede hacer

- En Archivos, pulsar sobre un archivo o una carpeta (o sobre lo seleccionado, 763) y moverse: junto al puntero sale una tarjeta
  con el nombre (o «3 elementos», con el número en una bolita) y lo que pasaría al soltar: **Mover aquí**, **Copiar aquí** o
  **Aquí no**.
- Se puede soltar sobre una carpeta de la lista, sobre una carpeta de la barra lateral (Mi unidad, Documentos, la carpeta de
  ROM...) o en el hueco de la carpeta que se ve, en la misma ventana o en otra ventana de Archivos. Donde caería se resalta en
  azul. La ventana de destino pasa al frente.
- Dentro del mismo disco **mueve** (al momento: renombrar); entre discos (Mi unidad, la carpeta de ROM, un USB) **copia**.
  **Ctrl** obliga a copiar y **Mayús** a mover. Lo que no se puede cambiar (un USB FAT, los modelos) siempre se copia.
- No se puede soltar una carpeta dentro de sí misma ni donde no se puede escribir; soltar en la misma carpeta de donde viene no
  hace nada (con Ctrl, la duplica: «nombre (copia)»). Soltar fuera de una ventana que lo acepte, cancela.
- La copia o el movimiento lo hace el motor del 762: en segundo plano, con progreso, cancelar y la pregunta si ya existe.

## Cómo está hecho

- `src/ui/gui_arrastre.c` (incluido en `gui.c`) y `src/ui/gui_arrastre.h` (lo que usan las aplicaciones): una aplicación llama
  a `arr_empieza(ARR_RUTAS, rutas, ...)`; desde ahí el escritorio se queda con el ratón (la aplicación de origen ya no recibe
  movimientos), pregunta a la ventana de debajo si lo acepta, dibuja la tarjeta al final de cada fotograma (`her_refresh_all`,
  como mucho cada 16 ms; con el modo eco marca la zona de antes y la de ahora) y, al soltar, se lo entrega.
- Copiar o mover lo decide `arr_copia()` (puro) con `fop_soma_mismo_disco()` y `fop_soma_escribible()`.
- Archivos: `fm_arr_empieza` (origen: lo seleccionado, o solo lo pulsado si no estaba seleccionado), `fm_arr_destino` (dónde
  caería y si se acepta, con la ventana de destino aunque no sea la activa) y `fm_arr_suelta` (lo lanza con `fm_trabajo_lanza`).
- Para que otra aplicación sea destino basta con su `*_arr_destino` y `*_arr_suelta` en `arr_mira` y `arr_suelta`; para que sea
  origen, con llamar a `arr_empieza`. Siguiente: Bloc de notas, editor de código, visor de imágenes (abrir), Correo (adjuntar),
  Terminal (pegar la ruta) y el panel de SOMA.

## Pruebas

- `tests/test_fop_soma_762.c` (ahora 31): `fop_soma_mismo_disco` y `arr_copia` (sin teclas, Ctrl, Mayús, origen de solo lectura).
- `tests/test_arrastre_764.py`: el escritorio lleva el ratón mientras se arrastra, la tarjeta, el frente, Archivos como origen y
  destino.
- `tests/prueba_arrastrar_764.py` (a mano, QEMU con un pendrive de verdad y el ratón): arrastrar un archivo sobre una carpeta de
  la lista y otro sobre una de la barra lateral; mira el pendrive desde fuera.
