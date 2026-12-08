# Parche 614 — Captura de pantalla en la barra

<!-- SOMA_614_CAPTURA_BARRA -->

Primera de las tareas finales. La barra lleva una cámara, entre los avisos y el monitor del sistema, para hacer fotos y vídeos de la
pantalla sin abrir ninguna aplicación ni recordar atajos.

## Cómo se usa

- **Un clic en la cámara** abre su cajón:
  - **Foto de la pantalla**: un PNG del escritorio a tamaño real, sin el cajón ni el puntero;
  - **Foto dentro de 5 segundos**: para dejar abierto un menú;
  - **Grabar vídeo con sonido** o **Grabar vídeo sin sonido**;
  - **Más opciones (Captura)**: abre la aplicación Captura (tramas por segundo, escala, solo audio...).
  Abajo se ve el último archivo guardado.
- **Grabando**, la cámara se convierte en un punto rojo; al pasar el ratón por encima dice el tiempo grabado. Un clic abre el cajón
  con **Parar y guardar el vídeo**. Mientras se guarda, el punto es ámbar.
- Los atajos de siempre siguen: ImprPant para la foto y Control+ImprPant para empezar o parar el vídeo.
- Las capturas van donde iban: a Imágenes/Capturas y Vídeos de Mi unidad si hay pendrive de SOMA, o a `/capturas` del almacén.

## Cómo funciona

- La foto y el vídeo los hace el hilo `scrcapd` de siempre; el cajón solo los pide con 300 ms de margen, para que el cajón ya
  esté cerrado cuando se copia la pantalla.
- `scrcap_estado()` da el estado sin efectos (la barra lo mira en cada repintado); `scrcapd` despierta al escritorio cuando
  empieza, para o guarda, para que la cámara cambie aunque nadie mueva el ratón.
- Si la captura de pantalla está desactivada en Ajustes > Privacidad, el cajón lo dice y no hace nada.

## Pruebas

- `tests/test_hz_geom_471.c`: la cámara cabe, no se solapa y respeta el orden de la barra en todas las resoluciones.
- `tests/prueba_captura_614.py` (QEMU): clic en la cámara, foto, vídeo con el punto rojo, parar y guardar; el PNG y el AVI quedan
  en el disco.
