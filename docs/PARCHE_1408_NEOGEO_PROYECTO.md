# Parche 1408: crear un juego de Neo Geo desde SOMA

<!-- SOMA_1408_NEOGEO_PROYECTO -->

Va encima del 1407. Con él ya se puede hacer un juego de Neo Geo sin salir de SOMA. De momento, desde la Terminal; la ventana llega en la fase 4.

## Cómo se usa

| Orden | Qué hace |
| --- | --- |
| `megadrive neogeo nuevo Mi Juego` | Crea `/usuario/neogeo/Mi-Juego` con un juego pequeño que ya funciona: un personaje que anda y salta |
| `megadrive neogeo juega` | Lo monta y lo abre en Consolas |
| `megadrive neogeo monta` | Solo lo monta |
| `megadrive neogeo exporta` | Lo monta y deja también un archivo por chip en `salida/chips` |
| `megadrive neogeo informe` | Lo que ocupa cada ROM y los avisos |
| `megadrive neogeo proyectos` | Los que hay |

Con el nombre detrás, trabajan con ese proyecto; sin él, con el último. Se cambia lo que se quiera en `codigo` o en `graficos` y se repite
`juega`. Un error dice el archivo, la línea y qué pasa; si hay varios, todos quedan en `salida/errores.txt`.

El cartucho sale en `salida/juego.neo`. Sin la unidad del usuario, las carpetas van a `/tmp/neogeo` y se pierden al apagar.

## El código de seguridad

Una consola con su BIOS original solo arranca el cartucho si lleva en la cabecera un trozo de programa de SNK. No es nuestro y SOMA no lo pone.
En el emulador, con la BIOS de SOMA, no hace falta. Si el autor deja el suyo en `datos/seguridad.bin`, la plantilla lo mete sola. Mientras
falte, el informe lo avisa.

## Cómo está hecho

- `src/apps/neo_proy.c` crea y monta. Corre en el proceso aislado del Deconstructor (`decosvc`), con hasta 384 MiB de memoria.
- Los archivos grandes van directos del disco a su sitio del cartucho (`trozo`, en `struct deco_es`). Antes se cargaban aparte, y uno de 128 MiB
  no cabía junto al cartucho.
- La plantilla está en `src/apps/neo_plantilla` (desde el 1410, en `src/apps/neo_motor/ensamblador`). `tools/neo_plantilla_hace.py` lo mete todo en
  `neo_plantilla.h`.
- El ensamblador gana `existe("archivo")`.

## Pruebas

- `tests/test_ng_1408.c`: crea el proyecto, lo monta y juega con él, en AES y en MVS: andar, saltar, sonido, Start, monedas y fin de partida.
  Rehace el cartucho desde los chips exportados y sale el mismo.
- `tests/test_mdapp_372.c`: las órdenes.
- `tests/prueba_neogeo_proyecto_1408.py`: SOMA arrancado en QEMU, con pendrive y sin él. Monta y abre también un proyecto con los 128 MiB de
  dibujos que admite la consola y 16 de voces.

## Sin comprobar

No se ha probado en una consola, ni con la BIOS original.
