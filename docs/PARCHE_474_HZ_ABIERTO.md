# Parche 474 · Horizonte (H06): Todo lo abierto

Un único sitio donde está todo lo que tienes abierto, también sin ratón. Con Horizonte encendido se abre con:

- un clic en el hueco libre de la zona de fichas de la barra, o en «+N»;
- el clic derecho en la barra (fuera de una ficha);
- «Lo que tienes abierto», en Inicio (cuando hay algo abierto);
- `escritorio abierto` desde la consola.

```
 ▦ Todo lo abierto                                   18 ventanas
 [ 🔍 Escribe para filtrar                                      ]
 A LA VISTA
   Noticias                                      delante      ×
   Correo                                        a la vista   ×
 APARTADAS
   Terminal 2                                    apartada     ×
   YouTube                              apartada · vídeo en pausa ×
   Paint                           apartada · sin guardar     ×
 SOMA
   (o) SOMA está trabajando                           [■ Parar]
 Intro o clic: ir · × o Supr: cerrar · flechas o rueda: elegir · Esc: volver
```

## Cómo funciona

- **Grupos**: a la vista (por uso reciente), apartadas y, si SOMA está trabajando o leyendo en voz alta, SOMA con **Parar**
  (la misma vía que Esc: `her_stop_escape`; si SOMA termina justo antes, Parar no hace nada).
- **Estado de cada fila**, solo lo que el sistema sabe de verdad: delante, a la vista, apartada, maximizada, trabajando (el
  mismo criterio que el borde que brilla), sin guardar (`her_inst_dirty`) y «vídeo en pausa» para YouTube apartado (al
  apartarlo el vídeo se para y vuelve al traerlo).
- **El orden se fija al abrir** la lista: no se reordena mientras está abierta. Si una ventana desaparece por detrás, su fila
  se quita y la selección pasa a la siguiente. Varios terminales se distinguen por su número.
- **Escribir filtra** por el nombre (mayúsculas, acentos y signos no cuentan). Esc borra el filtro; con el filtro vacío, cierra.
- **Cerrar** (× o Supr): igual que la × de la ventana. Con cambios sin guardar, la fila lo dice en rojo y hace falta una
  segunda pulsación en 8 s. Desde la lista el cierre no se anima y la lista vuelve con lo que queda; si era lo último, se va.
- Teclado completo: flechas, Tab, RePág/AvPág, Intro, Supr, Esc. La rueda del ratón mueve la selección (también en Inicio y
  en los menús de Horizonte). Si no cabe todo, unas flechas pequeñas indican que hay más arriba o más abajo.
- Sin miniaturas: no se copia el contenido de ninguna ventana. Con la pantalla bloqueada no se abre; si se bloquea, se cierra.
- Sin nada abierto: «No hay nada abierto. Abrir Inicio».
- Las tarjetas de consejos ya no se dibujan encima de Inicio, la lista ni los menús de Horizonte.

`escritorio ventanas` dice ahora el estado de SOMA (libre, trabajando, leyendo en voz alta) y marca las ventanas que trabajan,
las que tienen cambios sin guardar y el vídeo en pausa.

**Corrección**: `escritorio ventanas N cerrar` sobre una ventana apartada pedía confirmación solo si estaba a la vista; ahora
también pide la segunda orden si tiene cambios sin guardar.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/gui_horizonte.c` | La lista nueva (grupos, filtro, estado, cerrar, Parar), la rueda en las superficies, el enlace de Inicio, `escritorio abierto`, el estado en `escritorio ventanas`. |
| `src/ui/gui.c` | Atiende `escritorio abierto`. |
| `src/ui/gui_ayuda.c` | Los consejos no se dibujan encima de una superficie de Horizonte. |
| `src/agent/shell_apps.c`, `src/ui/gui.h` | `escritorio abierto`. |
| `tools/hz_recorrido.py` | Escenario `abierto`. |

## Pruebas

| Prueba | Resultado |
|---|---|
| Escenario `abierto` de `make hz-check`: sin Horizonte no se abre; YouTube apartado «video-en-pausa»; SOMA libre; cerrar una apartada | PASS |
| Resto de `make hz-check` | PASS |
| En QEMU: 18 ventanas (4 a la vista y 14 apartadas) a 1024×768 con desplazamiento por teclado; filtro «term»; Intro trae una apartada; Supr cierra; Paint con un trazo: primera Supr avisa en rojo, la segunda cierra; con lo último cerrado la lista se va; clic derecho en la barra la abre | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

No probado en QEMU: la fila de SOMA con Parar (en el emulador no hay modelo configurado y la misión termina al momento); usa la
vía de Esc, que no cambia. El límite de ventanas es el de siempre (10 a la vista y 16 apartadas): en la prueba algunas
aplicaciones no se abrieron porque ya había 10 a la vista o porque no tienen hardware en QEMU.

## Cómo se quita

`python3 parche_474_hz_abierto.py --revertir` y `make`.
