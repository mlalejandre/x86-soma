# Parche 743: menos tirones al jugar (la imagen, en cuanto está, y solo la imagen)

Marcador: `SOMA_743_CUADRO_RAPIDO`.

## El problema

En la Super Nintendo (*Aladdin*) y en la NES, el juego va a su ritmo pero da saltitos al moverse. En tu equipo no suena, así
que el ritmo lo marca el reloj y no la cola de sonido.

Lo que se midió:

- **Los emuladores van sobrados.**
  - Un cuadro de Super Nintendo cuesta de 1 a 4 ms con las demos de PeterLemon (Mode 7, HDMA, *Rings*, SPC700).
  - La NES cuesta unos 2 ms.
  - Salen siempre de 798 a 800 muestras de sonido por cuadro.
  - Los tiempos del 65816 (accesos de 6, 8 y 12 ciclos, ciclos internos, FastROM, DMA y refresco) están bien.
- **El problema estaba en cómo llega la imagen a la pantalla.**
  - La ventana de Consolas repintaba **la ventana entera** en cada cuadro: fondo, barra, textos e imagen. A pantalla completa
    son varios millones de puntos por cuadro.
  - Eso lo hace el hilo del escritorio, que en el núcleo 0 es cooperativo. Mientras tanto, el hilo que pide los cuadros a la
    consola esperaba.
  - Además, el escritorio solo miraba si había cuadro nuevo en su siguiente latido, hasta 8 ms después.
  - Con esos retrasos, unos cuadros llegaban tarde y otros de dos en dos. Un cuadro que no llega a verse es un saltito.
  - Pasa sobre todo en NES y Super Nintendo, que van a 60,1 cuadros por segundo, justo por encima de la pantalla.

## El arreglo

- **Solo la imagen** (`md_app_render_rapido`). Si desde el último pintado entero solo ha cambiado la imagen del juego, se pinta
  solo la imagen.
  - Cambiar solo la imagen quiere decir: misma ventana, mismo sitio y tamaño de la imagen, sin mensajes, sin pausa, sin globo de
    ayuda, sin teclas ni ratón que cambien la ventana, y la misma cifra de fps.
  - En cualquier otro caso se pinta la ventana entera, como antes.
  - Sale exactamente igual, punto a punto.
- **En cuanto está.** Al dejar un cuadro nuevo, el hilo de la consola despierta al escritorio (`gui_despierta`). Así se enseña
  al momento y no en el siguiente latido.

En QEMU, la prueba de la Super Nintendo pasa de 32 a 37 cuadros por segundo enseñados. En QEMU todo va más lento que en un
equipo real; la mejora es lo que cuenta.

## Pruebas

`test_mdapp_372` (+4):

- con un cuadro nuevo se pinta solo la imagen;
- la imagen sale igual que pintando la ventana entera;
- con un mensaje se pinta la ventana entera;
- si la ventana cambia de tamaño, también;
- si cambia algo más (una tecla, el ratón), también.

QEMU: `md`, `nes` y `snes`.
