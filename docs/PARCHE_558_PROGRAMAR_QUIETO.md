# Parche 558 — Programar dice cuándo cambia, y las copias de ventana solo se guardan en el latido

<!-- SOMA_558_PROGRAMAR_QUIETO -->

Decimocuarto parche de la fase 1. Dos cambios.

## 1. Programar, con versión

`coder_app_version()` (`src/apps/coder_app.c`):

- **Cambia en cada consulta**, y la ventana se pinta como hasta ahora, mientras SOMA trabaja en un programa, mientras corre un
  programa lanzado desde aquí, o si el hilo trabajador ha dejado algo por recoger (proyectos por releer o un archivo por recargar:
  lo recoge el propio dibujo).
- **Si no**, es un resumen del trabajo del agente (fase, plan, registro, avisos de compilación, tiempo) más un contador que suben
  todas las funciones de entrada de la ventana, el cambio de instancia y el tic cuando el programa ha escrito algo.

El editor de código no tiene cursor que parpadee. El cursor de la entrada del programa sí, pero solo se ve mientras el programa
corre, y entonces la versión ya cambia en cada consulta.

Con dos ventanas de Programar abiertas, pintar cada una cambia de instancia y sube la versión, así que se siguen pintando en cada
latido, como antes. Pasa lo mismo con Notas (550).

## 2. Las copias de ventana solo se guardan en el latido

Probando Programar salió un fallo que afectaba a todas las aplicaciones con versión desde el parche 519. Si una tecla o un clic
provoca un repintado del escritorio a mitad (Ctrl+E en una página HTML la abre en el Navegador), la copia de la ventana se
guardaba con la versión de ese momento. Si la aplicación cambiaba algo después sin subir la versión, la copia vieja seguía
valiendo: Programar se quedaba con «HTML: la página es correcta.» en vez de «Programa lanzado.».

Ahora las copias de las aplicaciones con versión solo se guardan en el repintado del latido (`her_bc_en_latido`,
`src/ui/gui_fotograma.c` y `src/ui/gui.c`). Lo pintado a mitad de una entrada no se guarda, y el latido siguiente vuelve a
pintar la ventana con su estado final. Las copias se crean igual, solo que en el latido siguiente.

## Medido (`tools/perfil_reposo.py`, QEMU TCG, la ventana abierta y quieta, cada versión arrancada sola)

| | 544 | 558 |
|---|---|---|
| CPU activa | 35,1 % | **11,0 %** |
| Montículo con la ventana abierta (`ram -v`) | 17 KiB | 4.445 KiB |
| Montículo tras cerrarla | 17 KiB | 17 KiB |

El ahorro de CPU se paga en memoria: la copia de la ventana mientras está abierta. Al cerrarla se libera; si no hay memoria para
ella, la ventana se pinta en cada latido, como antes.

## Lo que se ve no cambia

| Prueba (544 frente a 558) | Resultado |
|---|---|
| `tools/pixeles_iguales.py`, las 33 aplicaciones | Programar idéntica |
| Programar: abierta, escribir `print(42)`, Ctrl+E (abre la página en el Navegador), 4 s, ratón, quieta | idénticas en los seis pasos (sin el cambio 2, «Programa lanzado.» no aparecía) |
| Notas, Imágenes, Terminal, PDF, Maquetador (las pruebas de sus parches), con el cambio 2 | como en sus parches: solo cambian los milisegundos que tardó el PDF y un dígito de `uptime` |

## Archivos

| Archivo | Cambio |
|---|---|
| `src/apps/coder_app.c`, `src/apps/coder_app.h` | `coder_app_version()`; las funciones de entrada y el tic suben el contador |
| `src/ui/gui_fotograma.c` | Programar, con versión y en la lista de copia; las copias solo se guardan en el latido |
| `src/ui/gui.c` | marca el repintado del latido |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- Las pruebas de la tabla y `make soak-check`.
- Aplicar sobre una copia limpia del 557, `--comprobar` y `--revertir` deja los archivos idénticos.
