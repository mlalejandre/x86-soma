# Parche 477 · Horizonte (H08b): pilas con pestañas

Una **pila** son las ventanas a la vista que están en la **misma columna** (476): comparten rectángulo y el título de la de encima
muestra una **pestaña** por cada una.

```
 +-----------------------------+ +--[ Calculadora ][ Terminal ]------ – □ × +
 | Wikipedia                   | |                                          |
 |                             | |  (la de la pestaña elegida)              |
 +-----------------------------+ +------------------------------------------+
 [¿Qué quieres hacer?] [Wikipedia] [Terminal +1]                    (o) SOMA ...
```

## Cómo se usa

- **Formar una pila**: suelta una ventana en una columna que ya tiene otra (la vista previa dice «Suelta aquí: apilar con
  Calculadora»); o escribe «apilar» en el campo («Apilar «Terminal» con «Calculadora»»); o `escritorio columna derecha N` sobre
  una columna ocupada.
- **Cambiar de ventana**: clic en su pestaña. La elegida pasa encima con el foco y el teclado (el reordenado de siempre).
- **Sacar una ventana**: arrastra su título fuera (vuelve a su tamaño de antes), o «Sacar de la columna». Una pila de una deja de
  ser pila (vuelve a ser un título normal).
- **La barra** enseña una ficha por pila: «Terminal +1». Un clic trae la de encima. «Todo lo abierto» las lista todas.
- Cerrar o apartar la de encima deja encima a la siguiente por uso reciente. Las de debajo **no se apartan**: YouTube sigue
  sonando y cada aplicación sigue con su `tick`, como cualquier ventana sin foco. Cuentan para el límite de 10 ventanas (al
  abrir la undécima, lo de siempre).
- El separador de columnas mueve la pila entera; el ancho mínimo de una pila es el mayor de sus ventanas.
- **Apagar Horizonte** con pilas: las de debajo vuelven a su sitio flotante de antes; la de encima se queda donde está. Ninguna se
  pierde.

## Dibujo

Una ventana tapada por completo por otra de su pila **no se dibuja** (aunque la de encima sea translúcida: así lo pide el diseño).
Todas siguen en `her_windows`. Medido en QEMU con 10 ventanas (`rendimiento`, 12 s):

| 10 ventanas | fotogramas/s con movimiento | p50 | p95 | p99 |
|---|---|---|---|---|
| flotantes y solapadas | 19 | 35 ms | 151 ms | 165 ms |
| en dos pilas | 28 | 31 ms | 64 ms | 70 ms |

## Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/gui_horizonte.c` | Pilas: pestañas (dibujo y clic), una ficha por pila, «apilar» en el campo, la vista previa, al apagar Horizonte. |
| `src/ui/gui_ventanas.c` | Con una pila, el título dibuja las pestañas. |
| `src/ui/gui_fotograma.c` | Las tapadas de una pila no se dibujan. |
| `src/ui/gui.c` | Clic en una pestaña. |
| `tools/hz_recorrido.py` | Escenario `pilas`. |

## Pruebas

| Prueba | Resultado |
|---|---|
| Escenario `pilas`: Wikipedia a la izquierda; Calculadora y Terminal apiladas a la derecha; traer la de debajo; apagar Horizonte (la de debajo vuelve a su sitio exacto) | PASS |
| Resto de `make hz-check` (incluido `todas`: cada aplicación abre, se aparta, se trae y se cierra) | PASS |
| QEMU con el ratón: 50 clics alternos en las pestañas y luego escribir: el texto va a la de encima (Terminal), ninguna letra a la otra | PASS |
| QEMU: `escritorio prueba 2` con una pila abierta: integridad del montón correcta | PASS |
| Rendimiento, 10 ventanas flotantes frente a dos pilas | mejor con pilas (tabla) |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

No probado: YouTube sonando debajo de una pila (sin red en la prueba; el código no lo aparta ni lo para); copiar entre las
ventanas de una pila y pegar en otra columna (el portapapeles no cambia).

## Cómo se quita

`python3 parche_477_hz_pilas.py --revertir` y `make`.
