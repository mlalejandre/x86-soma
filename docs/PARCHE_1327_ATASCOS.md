# Parche 1327: una web que se bloquea ya no bloquea el navegador

<!-- SOMA_1327_ATASCOS -->

Va encima del 1326. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

## Qué pasaba

Todas las pestañas las lleva un mismo proceso aislado, y un solo hilo le da las órdenes por turno. Si una página no lo soltaba (un script que no acaba, un servidor que no contesta), lo siguiente que pidiera la persona (otra dirección, otra pestaña, cerrar) esperaba en la cola. Cerrar la ventana y volver a abrirla no servía: el proceso y la cola eran los mismos. Reproducido en QEMU con una página atascada de doce maneras, **en diez de ellas no se podía ver otra página nunca**.

## Qué hace ahora

- **Lo que pide la persona manda.** Ir a otra dirección, cerrar la pestaña o cerrar la ventana corta en el momento lo que estuviera haciendo la página: el script, una expresión regular, una ventana de aviso, la espera de la red.
- **Cambiar de pestaña espera un segundo y medio** por si la página acaba sola (cortar una que solo iba lenta la dejaría a medias) y luego la corta. Si se cortó la carga, se repite al volver a esa pestaña.
- **Una pestaña que no se ve no puede retener a la que se ve**: si su script pasa de medio segundo y hay algo esperando, se corta. A la tercera, sus scripts se quedan parados.
- **Si ni así suelta** en unos segundos, se termina el proceso y se sigue con otro. Lo que se pidió se abre en el nuevo en vez de perderse.
- **A los cinco segundos sin contestar, se avisa** de que se puede recargar, ir a otra o cerrar la pestaña.
- Una cadena de promesas sin fin no tenía límite ninguno (los scripts normales sí, treinta segundos): ahora lo tiene.
- Abrir una dirección desde la consola o desde un encargo a SOMA esperaba hasta tres segundos a que la página anterior acabase de cargar. Solo hace falta cuando el navegador acaba de arrancar.

Un script que corta la persona no cuenta como falta: la página sigue funcionando si se vuelve a ella.

De paso se ha arreglado **una caída del navegador**: cortar un script justo cuando empezaba la primera función de la página dejaba el motor sin su punto de partida, y la llamada siguiente tiraba el proceso con todas las pestañas.

## Medidas

QEMU sin aceleración, en la máquina de la sesión (el T480s es bastante más rápido; ahí no se ha medido). Desde que se pide otra dirección con la página atascada hasta que la nueva se ve y ejecuta su script:

| Página atascada en | antes | ahora |
|---|---|---|
| un bucle sin fin (al cargar o después) | nunca | 1,6 a 1,9 s |
| promesas sin fin | nunca | 1,5 s |
| tareas de cuatro segundos seguidas | nunca | 1,7 s |
| colocar tres mil elementos una y otra vez | nunca | 2,0 s |
| recargarse sin parar | nunca | 2,1 s |
| avisos sin fin | nunca | 1,4 s |
| una expresión regular imposible | nunca | 1,6 s |
| llenar la memoria, o la página de párrafos | nunca | 1,7 y 5,2 s |
| un servidor que no contesta, o que contesta gota a gota | hasta 3 min | 1,5 y 1,2 s |

## Pruebas

`python3 tests/prueba_atasco_1327.py [caso ...]` (en QEMU) repite la tabla; con `MANOS=1`, con el teclado: Ctrl+Tab a una pestaña viva, Ctrl+W en la atascada, y Alt+F4 y volver a abrir. En el banco, `BANCO_CORTA=n` corta scripts al azar: con ASan, trescientas recargas sin errores.

## Archivos protegidos

`src/arch/x86_64/web_r3.c` y `web_r3.h` (hora de cada orden, avisos y terminar el proceso que no suelta), `src/user/websvc.c` (atender los avisos) y `src/apps/web_page.c` (cortar la espera de la red). El autor dio permiso el 30 de diciembre de 2026.
