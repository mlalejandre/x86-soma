# Parche 1410: el motor de los juegos de Neo Geo, y juegos sin programar

<!-- SOMA_1410_NEOGEO_MOTOR -->

Va encima del 1409. Un proyecto nuevo es ya un juego entero, y se cambia con archivos de texto, PNG y WAV. Cómo se usa está en
`docs/NEOGEO_JUEGO.md`.

## Qué trae

- `src/apps/neo_motor/motor`: el motor, en NeoScript y ensamblador, que se copia en cada proyecto. Sprites, planos, texto, paletas, mandos y
  `juego.ns`, que hace el juego con los datos.
- `motor/sonido.asm`: el programa del Z80. Toca canciones de 4 canales FM, 3 sencillos y 6 de voces, y hasta 4 efectos encima.
- `neo_dat.c` convierte los personajes y los niveles; `neo_son.c`, los instrumentos, los efectos, las canciones y los WAV.
- Cuatro plantillas: `plataformas`, `naves`, `vacio` y `ensamblador`. Los dibujos, los sonidos y las canciones son de SOMA, y los hace
  `tools/neo_arte.py`. Van comprimidos en `neo_plantilla.h`.
- NeoScript acepta tablas con direcciones de otras tablas, y al mezclar un número con signo y otro sin él el resultado siempre tiene signo.

## Pruebas

`tests/test_ng_1410.c` crea las cuatro plantillas, las monta y las juega en el emulador, en la consola y en la recreativa: andar, saltar, disparar,
perder vidas, el jefe, la nave nodriza, el final y el récord. También comprueba 28 errores con su sitio, los colores, la señal de un WAV
convertido y 160 carpetas estropeadas al azar.

## Sin comprobar

No se ha probado en una consola real. Los instrumentos FM se han hecho sin oírlos en una: puede que haya que retocarlos.

`tests/prueba_neogeo_motor_1410.py`: SOMA arrancado en QEMU crea, monta y abre un juego con cada plantilla, y mira la pantalla.
