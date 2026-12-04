# Parche 476 · Horizonte (H08a): columnas

Dos ventanas lado a lado sin pelearse con los bordes. **Columnas, nunca filas.** Con Horizonte encendido.

```
 +----------------------------+ +----------------------------+
 | Calculadora        – □ ×   | | Monitor del sistema  – □ × |
 |                            |↔|                            |
 |                            | |                            |
 +----------------------------+ +----------------------------+
 [¿Qué quieres hacer?] [Monitor del sistema] [Calculadora]     (o) SOMA ...
```

## Cómo se usa

- **Con el ratón**: arrastra el título de una ventana hasta el borde **izquierdo** o **derecho** de la pantalla. Aparece el
  hueco resaltado con «Suelta aquí: columna izquierda». Al soltar, la ventana ocupa esa columna. Si la alejas del borde antes
  de soltar, no pasa nada.
- Con 1920 px o más de ancho hay también **centro**: se ofrece al llevar el título al borde de arriba. Mientras haya una
  ventana en el centro hay tres columnas; si no, dos.
- **El separador** entre dos columnas ocupadas se arrastra (el puntero cambia a la flecha doble). Nunca deja una columna por
  debajo del ancho mínimo de su aplicación (ni de 120 px).
- **Sacarla**: arrastra su título (vuelve a su tamaño de antes bajo el ratón), «Sacar de la columna» en el clic derecho de su
  ficha, o desde el campo.
- **Sin ratón**: en el campo, escribe «izquierda», «derecha», «centro», «columna», «mitad» o «soltar»: sale «Poner
  «Calculadora» a la izquierda», etc., para la ventana de delante. En el clic derecho de una ficha: «Columna izquierda»,
  «Columna derecha». En la consola: `escritorio columna izquierda|derecha|centro|soltar [N]`.
- Poner y sacar de una columna entran en **Deshacer** (8 s).
- Si una aplicación no cabe (por su ancho mínimo), se avisa y la ventana se queda como estaba. Ejemplo: a 1920 px, el Monitor
  (900 px de mínimo) no cabe en un tercio, pero sí en una mitad.
- **Cambiar de resolución** recalcula las columnas; si ya no caben, las ventanas vuelven a su sitio de antes, con un aviso. El
  centro desaparece por debajo de 1920 px (esas ventanas vuelven a flotar).
- Maximizar una ventana encolumnada y restaurarla la devuelve a su sitio flotante de antes. Cambiar su tamaño a mano la saca de
  la columna. Apagar Horizonte deja todas las ventanas donde están, flotando.
- La ayuda de Horizonte (F1) tiene una fila nueva: «Dos ventanas lado a lado».

El cambio de tamaño es el mismo que el de maximizar (473): la ventana recibe su rectángulo nuevo y la aplicación se repinta a
ese tamaño, como al redimensionar a mano. Dos ventanas en la misma columna se solapan (las **pilas** con pestañas son la
fase H08b).

## Geometría

`src/ui/horizonte_geom.h` (pura): `hz_col_rect`, `hz_col_cortes_iguales`, `hz_col_caben`, `hz_col_mueve_corte`. Hueco de 6 px entre
columnas y en los bordes. Prueba del anfitrión `test_hz_columnas_476`: a 800, 1024, 1280 y 1920 (y 2560) px, todas las
combinaciones de mínimos reales (320 a 1000 px) para dos y tres columnas, y el separador arrastrado a cualquier sitio: nunca
fuera del área, nunca solapadas, hueco de 4 a 8 px, nunca una columna bajo su mínimo (945 218 comprobaciones).

## Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/horizonte_geom.h` | Geometría de las columnas. |
| `src/ui/gui_horizonte.c` | Columnas: poner, sacar, vista previa, separador, resolución, Deshacer, filas del campo, menú, `escritorio columna`, fila de la ayuda. |
| `src/ui/gui.c` | El nodo de ventana guarda su columna; el arrastre ofrece el hueco y suelta en él; el separador; tras cambiar la resolución. |
| `src/agent/shell_apps.c` | `escritorio columna`. |
| `tests/test_hz_columnas_476.c` (nuevo), `Makefile` | La prueba del anfitrión. |
| `tools/hz_recorrido.py` | Escenario `columnas`. |

## Pruebas

| Prueba | Resultado |
|---|---|
| `test_hz_columnas_476` (ASan/UBSan) | PASS, 945 218 comprobaciones |
| Escenario `columnas`: izquierda y derecha a 1920×1080, sacar, Deshacer, el centro que no cabe, **20 ciclos poner/sacar con el sitio de antes recuperado exacto** | PASS |
| Resto de `make hz-check` | PASS |
| QEMU con el ratón: arrastrar al borde izquierdo (vista previa y soltar), sacar arrastrando el título, separador arrastrado hasta el mínimo del Monitor (Monitor 900 px exactos) | PASS |
| QEMU: a 1280×720 con Monitor + Calculadora encolumnadas, no caben: vuelven a flotar con su sitio | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

No probado: 100 ciclos con el ratón (sí 20 por consola, con el mismo código); escribir en una columna mientras la otra carga una
página (no hay red fiable en la prueba; el bucle no cambia: cada aplicación sigue con su `tick`).

## Cómo se quita

`python3 parche_476_hz_columnas.py --revertir` y `make`.
