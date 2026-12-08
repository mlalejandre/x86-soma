# Parche 545 — Con todo quieto, el latido solo repinta la barra

<!-- SOMA_545_LATIDO_QUIETO -->

Primer parche de la fase 1 del plan de eficiencia (CPU con ventanas abiertas).

## El problema

El escritorio tiene un latido (`gui.c`): a su ritmo (de 4 a 30 veces por segundo según lo que cueste) recompone la pantalla
entera: fondo, sombras, marco y cuerpo de cada ventana, y la barra. El cuerpo de las aplicaciones que dicen cuándo cambia su
contenido (tienen *versión*, `her_app_version`) ya sale de una copia guardada (parches 209, 216 y 519), pero todo lo demás se
vuelve a dibujar. Con una ventana quieta, lo único que cambia de un latido a otro es la barra (el orbe pequeño y la hora). Con el
Monitor abierto, la CPU estaba activa el 31 % del tiempo.

## El cambio

`src/ui/gui_latido.c` (nuevo, incluido por `gui.c`) calcula en cada latido una firma de todo lo que decide el dibujo fuera de la
barra:

- cuántas ventanas hay (y apartadas), y de cada una: aplicación, número, instancia, posición, tamaño, maximizada, columna, si la
  tapa su pila y **la versión de su contenido**;
- la posición del ratón, las teclas recibidas, la aplicación activa;
- la generación de las fuentes y del tema (`her_bc_gen`), el tamaño de la pantalla, el fondo de pantalla, el tema claro, la
  barra arriba o abajo.

Si la firma es la misma que la del último latido completo, ese latido solo pinta la barra (que ya guarda su propia copia desde el
parche 480 y se dibuja encima de todo), el puntero y presenta. Si no, el latido es completo, como antes.

No hay firma (latido completo) cuando:

- alguna ventana es de una aplicación **sin versión** (Terminal, Dibujar, Notas, Archivos, Imágenes, PDF, Programar, navegador...):
  su contenido puede cambiar sin avisar; las fases 546 y 547 les darán versión;
- hay transparencia, un cajón, un arrastre o un cambio de tamaño, o el botón del ratón pulsado;
- hay un aviso del escritorio en pantalla (caduca solo), el panel de SOMA abierto, una ventana animándose, la pantalla de bloqueo o
  el asistente;
- la respuesta de SOMA aún se está mostrando;
- la copia de las ventanas está apagada (`escritorio eco off`) o en modo de verificación.

Además, al menos una vez por segundo el latido es completo. El coste medio del latido (`h155_cost`, que fija su ritmo) se queda
el del último completo: el latido sigue al mismo ritmo y el orbe de la barra se anima igual.

`escritorio latido on|off` lo enciende o lo apaga y dice cuántos latidos han sido solo de la barra y cuántos completos.

## Medido (`make perf-check`, QEMU TCG, 8 s con la ventana quieta)

| Ventana | En HLT antes (544) | Después | CPU del anfitrión antes | Después |
|---|---|---|---|---|
| Escritorio vacío | 96-97 % | 97 % | 13 % | 11 % |
| Monitor del sistema | 69 % | **86 %** | 42 % | **16 %** |
| Hoja de cálculo | 70 % aprox. | **88 %** | 39 % | **16 %** |
| Calculadora | 70 % aprox. | **90 %** | 38 % | **15 %** |
| Dibujar (sin versión: no cambia) | 69-72 % | 64-70 % | 37-41 % | 34-37 % |

(Las cifras de «antes» de Hoja y Calculadora son de la auditoría, con el mismo método.)

Se benefician las 20 aplicaciones con versión: Calendario, Agentes, Hablar con SOMA, Memoria, Calculadora, Contactos, Correo,
Discos, Procesador de textos, Hoja, Juegos, Noticias, Red local, SSH, Monitor, VPN, Wikipedia, El Minero, Partituras y Compresor.

## Lo que se ve no cambia

| Prueba | Resultado |
|---|---|
| `tools/pixeles_iguales.py` con las 33 aplicaciones, contra la referencia del 544 | 31 idénticas. Monitor: muestra la CPU usada (33 % antes, 6,2 % después: es la mejora). Navegador: su barra de estado dice el tiempo de carga («Listo (0.2 s)» frente a «0.4 s»), y el 545 no actúa sobre él |
| Hoja abierta: teclear `123`, Intro, `45`, Intro; mover el ratón; flechas; quieto (capturas tras cada paso, 544 frente a 545) | idénticas en los cuatro momentos |

## Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/gui_latido.c` | nuevo: la firma y la decisión |
| `src/ui/gui.c` | lo incluye; el latido solo pinta la barra cuando basta |
| `src/agent/shell_apps.c` | `escritorio latido [on|off]` |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- Las pruebas de la tabla anterior, `make perf-check`, `make soak-check` y `make hz-check`.
- Aplicar sobre una copia limpia del 544, `--comprobar` y `--revertir` deja los archivos idénticos.
