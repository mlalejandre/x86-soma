# Parche 544 — Ni un píxel distinto: `make pixeles-ref` y `make pixeles-check`

<!-- SOMA_544_PIXELES_IGUALES -->

Segunda herramienta del plan de eficiencia. Los parches 545 y siguientes cambian cómo y cuándo se dibuja el escritorio, y la
condición es que **no cambie nada de lo que se ve**. Esta herramienta lo demuestra pantalla a pantalla.

## Cómo se usa

```
make ARCH=x86_64 pixeles-ref                 # con el código de antes: guarda la referencia en build/pixeles_ref
# aplicar el parche y make
make ARCH=x86_64 pixeles-check               # compara; sale con 1 si alguna pantalla cambia
make ARCH=x86_64 pixeles-ref PIX_TODAS=1     # las 33 aplicaciones (unos 6 minutos)
python3 tools/pixeles_iguales.py --guarda DIR --escenarios vacio,hoja,correo
```

Las pantallas que cambian se guardan en `build/pixeles_dif/` (PNG) para mirarlas.

## Cómo funciona

`tools/pixeles_iguales.py` arranca `build/soma.iso` en QEMU con:

- **el reloj fijo** (`-rtc base=2026-06-01T10:00:00,clock=vm`): la hora de la barra es la misma en las dos ejecuciones;
- **la red sin salida** (`-netdev user,restrict=on`): nada que dependa de Internet cambia entre una y otra;
- las mismas órdenes que `tools/perfil_reposo.py` para abrir cada aplicación, con esperas `@ms`.

Para cada pantalla hace cuatro capturas seguidas con el monitor de QEMU. Lo que cambia entre ellas dentro de una misma
ejecución (el orbe pequeño de la barra, un cursor que parpadea) se marca como **móvil** y no cuenta, con 2 píxeles de margen (en
cuatro capturas una animación no pasa por todos sus píxeles). La **hora** de la barra tampoco cuenta: el reloj se fija al arrancar,
pero si un cambio hace el sistema más rápido o más lento llega a cada pantalla en otro minuto. El resto tiene que coincidir
píxel a píxel con la referencia. Las capturas se guardan en PNG con un escritor propio (solo `zlib`, sin Pillow).

## Lo que detecta

| Prueba | Resultado |
|---|---|
| Dos ejecuciones del mismo código | idénticas; móviles: 129-141 píxeles en el escritorio vacío (el orbe de la barra), 253-271 con la Terminal (más el cursor) |
| Una compilación con el fondo de la barra cambiado en **una unidad** de azul (`0x0B1122` → `0x0B1123`) | «DISTINTA: 70851 píxeles en x=0 y=1 1920x39» en las tres pantallas |
| Una compilación con un color que no se pinta en QEMU (las rayas inactivas del indicador de red) | idénticas: la herramienta compara lo que se ve, no el código |

La última fila es el límite de la herramienta: solo cubre las pantallas que se capturan y el estado en que quedan. Un cambio en
un diálogo que no se abre, o en una aplicación con datos que en QEMU no tiene, no se ve.

## Archivos

| Archivo | Cambio |
|---|---|
| `tools/pixeles_iguales.py` | nuevo: captura y comparación |
| `tests/test_pixeles_544.py` | nuevo: PNG de ida y vuelta, lo móvil, y que un solo píxel con una unidad de diferencia se detecta (en `make test`) |
| `Makefile` | `pixeles-ref`, `pixeles-check` y la prueba |
| `README.md`, `CLAUDE.md`, `CHANGELOG.md`, `docs/INDICE.md` | una línea cada uno |

## Comprobado

- `python3 tests/test_pixeles_544.py`.
- Las tres filas de la tabla, en QEMU.
- Aplicar sobre una copia limpia del 543, `--comprobar` y `--revertir` deja los archivos idénticos.
