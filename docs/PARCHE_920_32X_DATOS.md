# Parche 920 — Más datos del 32X en emulacion.txt

<!-- SOMA_920_32X_DATOS -->

Para el Spider-Man (Web of Fire) del autor: en el 32X se ve con recuadros azules alrededor de los personajes y casi sin el fondo
de la Mega Drive, y no suena. Su `emulacion.txt` dice que el emulador va bien por dentro: los SH-2 sueltos y sin instrucciones
ilegales, la 68000 en marcha, ninguna dirección sin emular, y el PWM (el sonido del 32X) a 22 kHz con 661 647 pulsos en 30 s y
**ninguno sin muestra**. El sonido llega, pues, al PWM. En QEMU, la ROM de prueba del 32X (un cuadrado de 440 Hz por el PWM) sí
suena por la tarjeta de sonido durante dos minutos: el camino del emulador al altavoz funciona. Lo que no dice el archivo es
**qué** escribe el juego ni **cómo** se mezcla su imagen: este parche lo añade, para arreglarlo a tiro hecho con el siguiente.

## Lo nuevo en emulacion.txt

- **PWM, lo que escribe el juego:** cuántas muestras, la menor y la mayor (12 bits) y cuántas cambian respecto a la anterior. Si
  escribe siempre el mismo valor, el condensador de la salida (906) lo deja en silencio, como la consola.
- **Sonido que sale:** la media de |muestra| del PWM y la de la Mega Drive (FM y PSG), tal como salen hacia la tarjeta.
- **Imagen del 32X:** cuántas líneas en cada modo (apagado, paleta, color directo, RLE) y si el bit PRI está puesto; de cada 1000
  puntos, cuántos del 32X se pintan sobre el fondo de la Mega Drive, cuántos delante por prioridad y cuántos de la Mega Drive; y
  cuántos del 32X con el color 0 de su paleta (y cuál es). Los recuadros azules son, casi seguro, puntos que deberían dejar ver
  la Mega Drive y no lo hacen: con esto se ve cuáles.

## Cómo sacarlo

Con el `.32x` sin comprimir (dentro de un `.zip` no sale el botón), en su ficha, **Deconstruir**; el archivo queda en
`/usuario/deconstruidos/<juego>/emulacion.txt`.

## Pruebas

`test_32x_906`: con la ROM de prueba, las muestras escritas (más de 50, al menos dos valores, que cambian), el sonido que sale se
mide y el texto trae las líneas nuevas.
