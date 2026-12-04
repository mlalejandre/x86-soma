# Parche 470 · Horizonte (H02): cada ventana con su número fijo

Sin cambios visibles. Prepara lo que necesitan la barra, la lista de todo lo abierto, Deshacer, Alt+Tab y las pilas: poder
referirse a **una ventana concreta** aunque se aparte, se traiga o cambie de sitio en la pila de ventanas.

## Qué cambia

- `struct her_win_node` tiene un campo nuevo, `wid`: un número que la ventana recibe al nacer en `her_open_app` (el único sitio
  donde nace una ventana) y que no se reutiliza. Apartar y traer copian el nodo entero, así que el número viaja con ella.
- `gui_horizonte.c` (nuevo, incluido al final de los archivos del escritorio): las únicas formas de pasar de un número a una
  ventana (`her_wid_visible`, `her_wid_apartada`, `her_wid_viva`) y el **registro de uso reciente** (`horizonte_mru.h`): la de
  arriba es la última usada; las abiertas sin usar (desde una orden o el agente) entran al final; las cerradas salen solas.
- Regla para el código de Horizonte: ningún módulo guarda índices ni punteros a ventanas entre fotogramas; guarda el número y lo
  resuelve en el momento.

## Órdenes nuevas (diagnóstico)

```
escritorio ventanas        lista de ventanas con su número, posición y tamaño, las apartadas y el orden de uso
escritorio prueba todas    abre, pinta, aparta, trae, vuelve a pintar y cierra (dos veces) cada aplicación del escritorio
```

`escritorio prueba todas` recorre las 35 aplicaciones que son ventanas (todas las del inventario menos el asistente) y comprueba
también que cada ventana conserva su número al apartarla y traerla y que la memoria vuelve a su valor. Las que la persona tiene
abiertas no se tocan («se omite»). Lo atiende el hilo del escritorio, que cede la CPU entre aplicaciones. `escritorio prueba [n]`
(la prueba de siempre) no cambia.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/horizonte_mru.h` (nuevo) | Registro de uso reciente, lógica pura. |
| `src/ui/gui_horizonte.c` (nuevo) | Números de ventana, registro, peticiones de otros hilos, la lista y la prueba. |
| `src/ui/gui.c` | El campo `wid`, el contador, el `#include` y dos líneas en el bucle (registro y peticiones). |
| `src/ui/gui_fotograma.c` | `her_open_app` da el número. |
| `src/ui/gui.h` | `gui_hz_peticion`. |
| `src/agent/shell_apps.c` | `escritorio ventanas`, `escritorio prueba todas`. |
| `tests/test_hz_mru_470.c` (nuevo) | Prueba del anfitrión (en `make test`). |
| `tools/hz_recorrido.py` | Escenario `todas`. |
| `Makefile` | La prueba y las dependencias de `gui.o`. |

## Pruebas

| Prueba | Resultado |
|---|---|
| `test_hz_mru_470` (ASan/UBSan, incluye 100 000 operaciones al azar contra un modelo) | PASS |
| `escritorio prueba todas` en QEMU: 35 aplicaciones, memoria de vuelta, montículo correcto, sin aviso del vigilante | PASS |
| `make hz-check` (ventanas, rendimiento, orbe, todas) | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

## Cómo se quita

`python3 parche_470_hz_ident.py --revertir` y `make`.
