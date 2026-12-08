# Parche 552 — El navegador dice cuándo cambia

<!-- SOMA_552_NAVEGADOR_QUIETO -->

Octavo parche de la fase 1 y el de más efecto: con una página quieta, el navegador mantenía la CPU activa el 72-74 % del tiempo
(el 50 % de las muestras, copiando su fotograma en cada latido del escritorio). Es el hallazgo R2 de la auditoría.

## El cambio

- `browser_version()` (`src/apps/browser.c`) devuelve la misma clave con la que la ruta rápida del navegador (parche 152) decide
  si hay fotograma nuevo: `browser152_key`, que recoge el número de fotograma que entrega el proceso aislado (`gen`), la página
  y su desplazamiento, la carga y la animación de sus puntos, la barra de direcciones y la de búsqueda con el parpadeo de sus
  cursores, las pestañas, los menús, el zoom... Con el diálogo de guardar abierto, un desplazamiento suave en marcha o uno pedido
  por la página, cambia en cada consulta.
- `src/ui/gui_fotograma.c`: el navegador, con versión.
- `src/ui/gui_latido.c`: el latido quieto (545) exigía que cada ventana tuviera además copia guardada de su contenido. El
  navegador no la tiene (serían varios MiB más) y no la necesita para esto: en los latidos completos se sigue dibujando entero, y
  en los de solo la barra no se dibuja. Se admite sin copia solo al navegador.

Una página con algo en marcha (cargando, o con scripts con temporizadores) se considera ocupada y la clave cambia cada 90 ms:
ahí el escritorio sigue haciendo latidos completos, como antes. El ahorro llega con las páginas quietas, que son la mayoría.

## Medido (`make perf-check`, QEMU TCG, la página de inicio, quieta)

| | 544 | 552 |
|---|---|---|
| Tiempo en reposo (HLT) | 26-28 % | **84 %** |
| CPU del anfitrión | 72-74 % | **18 %** |
| `blit_rows` en las muestras | 50-51 % | 3 % |

## Lo que se ve no cambia

| Prueba | Resultado |
|---|---|
| `tools/pixeles_iguales.py`, las 33 aplicaciones contra el 544 (con 545-552) | 32 idénticas; el Monitor enseña la CPU usada |
| Navegador: abierto, Ctrl+L, escribir `hola`, Esc, AvPág, quieto (544 frente a 552) | idénticas en los seis pasos |
| Una página que cuenta sola cada 0,5 s con JavaScript, sin tocar nada, con el navegador delante | 12, 16, 20, 24 en las dos versiones |
| La misma página con la Terminal delante (el navegador no es la ventana activa) | la cuenta avanza igual; los fotogramas del proceso aislado se pintan entre 3 y 39 ms después de llegar |

En la última prueba, capturando desde fuera cada 0,5 s algo que cambia cada 0,5 s, a veces sale un número repetido o se salta
uno. Pasa también con el 544 (una de cada cinco series), y las trazas internas confirman que no hay retraso: es el instante de la
captura.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/apps/browser.c`, `src/apps/browser.h` | `browser_version()` |
| `src/ui/gui_fotograma.c` | el navegador, con versión (sin copia de la ventana) |
| `src/ui/gui_latido.c` | el navegador entra en el latido quieto aunque no tenga copia |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- Las pruebas de la tabla, `make perf-check` y `make soak-check` (abre y cierra el navegador en cada ronda).
- Aplicar sobre una copia limpia del 551, `--comprobar` y `--revertir` deja los archivos idénticos.
