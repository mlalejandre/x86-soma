# Parche 1401: el inspector de Neo Geo

<!-- SOMA_1401_NEOGEO_INSPECTOR -->

Va encima del 1400. Segundo parche de la suite para crear juegos de Neo Geo: los números que después enseñará la ventana del
inspector. De momento se piden con una orden, y sirven con cualquier juego.

## Cómo se usa

Con un juego de Neo Geo abierto (`.neo` o `.zip`):

1. `megadrive inspector` empieza a medir.
2. Se juega la parte que se quiera comprobar.
3. `megadrive inspector` otra vez da el informe y lo guarda en `/usuario/inspector_neogeo.txt`.

## Qué dice

- **Sprites por línea:** cuántos pide la peor línea, cuál es y en qué cuadro. Si pasa de 96, cuántos se quedan sin dibujar, en
  cuántos cuadros y en qué líneas.
- **Sprites en pantalla**, de los 381.
- **Procesador:** qué parte de cada cuadro trabaja el 68000, de media y en el peor, y en cuántos cuadros no le sobra tiempo.
- **Paletas** distintas a la vez, de las 256.
- **Perro guardián:** la consola se reinicia sola si el juego pasa unos 8 cuadros sin escribir en `$300001`. SOMA no lo hace, así que
  un juego que se olvide funcionaría aquí y no allí: el informe avisa.

## Cómo se mide

- Un cuadro va de una VBL a la siguiente, que es cuando el juego empieza a trabajar.
- El 68000 **espera** si está en `STOP`, o si una vuelta de un bucle corto acaba con todos los registros igual que empezó y sin haber
  escrito nada: la siguiente hará lo mismo hasta que una interrupción cambie algo. Tocar el perro guardián no cuenta como escribir.
- Un bucle de espera que además cambia algo (cuenta, lee la línea por la que va el vídeo o llama a una rutina) se toma por trabajo: en
  esos juegos el porcentaje sale más alto de lo real, nunca más bajo.
- Los sprites se cuentan aparte de dibujarlos, porque el dibujo se para en el 96. Los que caen fuera por los lados también gastan.

Sin pedirlo no se mide nada y el juego hace exactamente lo mismo. Las medidas van en la página de órdenes del proceso de la consola
(`EMU_MED_OFF`), y el protocolo pasa a la versión 9.

## Lo que falta

- Los tiempos del 68000 son los de la documentación. Las esperas que mete la consola al leer algunas memorias no se cuentan: lo dirá la
  ROM de calibración.
- El sonido (canales ocupados), la memoria y la Neo Geo CD.
- La ventana, que llega con la aplicación de la suite.

## Pruebas

`tests/test_ng_1401.c`, con una BIOS y un cartucho hechos en la propia prueba: 100.000 ciclos de trabajo por cuadro dan un 49 %, igual con
bucle de espera que con `STOP`; medir no cambia el juego; el perro; 100 sprites en una línea, y el informe con cualquier contenido.
`tests/prueba_consolas_577.py` (`neogeo` y `neozip`) lo pide en SOMA arrancado en QEMU, y
`tests/prueba_neogeo_grande_1401.py` juega y mide desde un pendrive el cartucho más grande posible (173,5 MiB) y un `.zip` de 64 MiB.
