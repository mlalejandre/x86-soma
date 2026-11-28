# Parche 385: las ROM en MODELOS/roms

El pendrive de SOMA tiene cuatro particiones: SISTEMA (arranque), DATOS (la de SOMA, que el ordenador no ve), **MODELOS** y
**USUARIO** (exFAT las dos, se ven en el Mac y en Windows). Las ROM de las Consolas van ahora en **`MODELOS/roms`**: son
archivos grandes que se copian desde el ordenador y no se modifican, como los modelos de IA, y así no ocupan Mi unidad.

## Cómo se usa

1. Con el pendrive en el ordenador, abre la unidad **MODELOS** y copia las ROM en su carpeta `roms` (si no está, créala). Se
   pueden ordenar en subcarpetas: `roms/snes/`, `roms/nes/`, `roms/megadrive/`, `roms/sms/`...
2. Arranca SOMA y abre **Consolas**: salen en «En tus carpetas». También `megadrive juegos` las lista y
   `megadrive /modelos/roms/snes/juego.sfc` abre una.

En SOMA `/modelos` es de solo lectura: las partidas guardadas y la memoria del cartucho siguen yendo a `/md`, `/sms`, `/gg`,
`/nes` y `/snes`.

## Cambios

- `src/apps/md_app.c`: `/modelos/roms` es la primera carpeta que se busca (con dos niveles de subcarpetas); el campo de abrir
  empieza en `/modelos/roms/` y los avisos lo dicen.
- `src/core/unidades.c` y `tools/soma_disco.py`: `roms` entra en las carpetas de MODELOS. Los pendrives nuevos la traen;
  `construyeimagen.py --grabar` la crea en uno que ya está en cuatro particiones (solo la carpeta, nada más cambia); y SOMA la
  crea cuando agranda MODELOS. Una MODELOS con `roms/` vacía sigue contando como vacía para agrandarla.

## Probado

- En QEMU, con una imagen del pendrive hecha con `soma_disco.py` y `MODELOS/roms/snes/prueba.sfc`: SOMA monta `/modelos` y
  `megadrive juegos` lista `/modelos/roms/snes/prueba.sfc`.
- `tests/test_soma_disco_267.py` (MODELOS con `voz/`, `llm/` y `roms/`) y `tests/test_unidades_267.py` (agrandar), sin fallos.
