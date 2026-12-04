# Parche 479 · Horizonte (H10a/H10b): validación de la serie y correcciones

Sin cambios de comportamiento salvo las correcciones de abajo. Añade las herramientas para comprobar toda la serie Horizonte en
el propio SOMA y deja los resultados.

## `escritorio prueba horizonte`: la matriz de regresión

Con Horizonte encendido, para cada una de las aplicaciones del escritorio (34: todas menos el asistente de primeros pasos y el
Monitor, que hace de ventana de ayuda para las pilas), tres vueltas de:

abrir (dentro del área útil) → maximizar (ocupa el área útil exacta) → restaurar (su sitio exacto) → columna izquierda → sacarla
(sitio exacto; o «no cabe», avisado y sin cambiar nada) → pila con el Monitor (pestañas; la de debajo no se dibuja) → sacarla
(sitio exacto) → apartar → **Deshacer** (vuelve con su número y su sitio) → apartar → traer → cerrar.

Después, la memoria (la menor de la 2.ª y 3.ª vuelta: otros hilos también piden memoria) y la integridad del montón.

### Resultado (QEMU x86_64, 1920×1080)

| | |
|---|---|
| Aplicaciones | 34, todas **ok** |
| No caben en una columna a 1920 px (se avisa y no cambian) | Correo, Hoja de cálculo, Procesador de textos, Red local (su ancho mínimo pasa de 951 px) |
| Integridad del montón | correcta |
| Memoria | la primera ejecución tras arrancar deja crecer las cachés del chat de SOMA (unos 730 KiB, las maquetas de los mensajes a cada ancho); una segunda ejecución: **+0 B en todas** |

## Otros resultados

| Prueba | Resultado |
|---|---|
| `make hz-check`: 14 escenarios (ventanas, rendimiento, orbe, todas, barra, campo, botones, abierto, teclas, columnas, pilas, soma, matriz, estabilidad) | PASS |
| Escenario `estabilidad`: Horizonte encendido y apagado 50 veces con una columna y una pila, y dos cambios de resolución: las 3 ventanas siguen, todas en el área útil | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |
| `make ci` completo (Linux) | ver el informe final (se ejecuta con el árbol 468–479) |

### Rendimiento (QEMU TCG, `rendimiento` durante 12 s; misma máquina y resolución)

| Ventanas | Horizonte | fotogramas/s con movimiento | p50 | p95 | p99 |
|---|---|---|---|---|---|
| 0 | apagado | 40 | 26 ms | 40 ms | 45 ms |
| 0 | encendido | 40 | 26 ms | 40 ms | 46 ms |
| 4 | apagado | 16 | 64 ms | 128 ms | 142 ms |
| 4 | encendido | 15 | 64 ms | 128 ms | 142 ms |
| 10 | apagado (tres medidas) | 16–17 | 37–39 ms | 157–170 ms | 184–197 ms |
| 10 | encendido (tres medidas) | 16 | 38 ms | 173–180 ms | 198–302 ms |
| 10 en dos pilas | encendido | 28 | 31 ms | 64 ms | 70 ms |

Con 10 ventanas flotantes, Horizonte cuesta algo en el p95 (la barra se vuelve a dibujar en cada fotograma). El parche 480 lo
corrige guardando la barra ya dibujada.

## Correcciones

- **El saludo de bienvenida** decía «pulsa la tecla Windows para ver tus aplicaciones y el reloj». Con Horizonte, la tecla
  Windows abre Inicio: ahora dice «Escribe abajo, en «¿Qué quieres hacer?», o pulsa la tecla Windows…». Sin Horizonte, el de
  siempre.
- La matriz no encontró más fallos funcionales en las aplicaciones. Los fallos que sí aparecieron durante la serie ya se
  corrigieron en su parche (474: cerrar desde la consola una apartada con cambios sin guardar; 475: Alt+Tab con una sola
  ventana llegaba al Terminal como tabulador).

## NO EJECUTADO (y por qué)

- `make ci` en macOS, `boot-smoke`/`size-check`/`cpu-matrix`/`sbx-check`/`idle-check`/`fault-check`/`soak-check`: no forman parte
  de este entorno (no hay macOS) o necesitan hardware; `make ci` de Linux sí.
- **Pruebas con personas** (los tres perfiles del contrato): las tiene que hacer el propietario. El guion está en
  `docs/HORIZONTE_FINAL.md` (parche 481). El LLM no rellena esos resultados.
- Lector de pantalla: SOMA no tiene; es un límite conocido.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/gui_horizonte.c` | `escritorio prueba horizonte`. |
| `src/ui/gui_ayuda.c` | El saludo con Horizonte. |
| `src/agent/shell_apps.c` | `escritorio prueba horizonte`. |
| `tools/hz_recorrido.py` | Escenarios `matriz` y `estabilidad`. |

## Cómo se quita

`python3 parche_479_hz_valida.py --revertir` y `make`.
