# Parche 1606: arrastrar una ventana no repinta lo de detrás

<!-- SOMA_1606_CAPA_ARRASTRE -->

Va encima del 1605. Es de la fase C de [GRAFICA_PLAN.md](GRAFICA_PLAN.md): mover una ventana tiene que ser componer, no repintar.

## Qué pasaba

Al arrastrar una ventana, en cada movimiento se volvía a pintar el escritorio entero: el fondo, los iconos, las sombras y los marcos de todas las ventanas, su contenido, y con transparencia, sus mezclas. Lo único que había cambiado era el sitio de una.

## Qué cambia

- **Lo de detrás se pinta una vez y se guarda** (la capa). En cada fotograma siguiente se repone de ella solo lo que se pintó encima en el anterior, y se pinta la ventana donde está ahora. Con ventanas translúcidas, la capa las lleva ya mezcladas.
- **El interior de la ventana que se arrastra también se guarda** y se pone en el sitio nuevo, en vez de pedirle a la aplicación que se pinte otra vez.
- **Al soltar, se pinta de verdad en el acto.** Las aplicaciones apuntan al pintarse dónde caen sus botones: si se quedara puesta la copia, los clics irían al sitio de antes.

Vale también al cambiar una ventana de tamaño (ahí el interior sí se pinta cada vez).

## Lo que se gana

Medido en QEMU con `escritorio banco`, el mismo programa con `escritorio capa off` y `on`:

| | Arrastrar (5 ventanas) | Arrastrar con transparencia |
|---|---|---|
| Recomponer, de media | 10,1 → 4,1 ms | 21,7 → 5,1 ms |
| Del ratón a la pantalla, mediana | 10 → 4 ms | 21 → 4 ms |
| Núcleo 0 ocupado | 84 → 66 % | 97 → 76 % |
| Vueltas de más de 16 ms | 106 → 16 | 369 → 73 |
| Peor recomposición | 14 → 18 ms | 25 → 40 ms |

La última fila es lo que empeora: el fotograma en que se vuelve a pintar la capa cuesta lo de antes más guardarla. Pasa al empezar a arrastrar, una vez por segundo y cuando cambia algo de detrás.

El criterio del plan para esta fase (con cinco ventanas, mover una a 50 fotogramas por segundo o más) se cumple en QEMU, donde ya se cumplía sin transparencia. El que cuenta es el del T480s.

**Memoria**: mientras dura el arrastre, un búfer de pantalla (8,1 MiB a 1920x1080) y el interior de la ventana. Al soltar se devuelve todo.

## Cuándo se rehace, y cuándo no hay capa

Se rehace si cambia algo de lo que hay detrás (qué ventanas, dónde, con qué versión, el tema, el fondo, los archivos del escritorio), una vez por segundo por seguridad, y más a menudo si alguna ventana de detrás es de una aplicación que no avisa de sus cambios.

No hay capa, y todo va como antes, con un cajón abierto, el panel de SOMA, un rótulo o una vista previa de la barra, un aviso del escritorio, algo arrastrándose de un sitio a otro, la lectura en voz alta, o si no hay memoria.

`escritorio capa on|off` la pone o la quita; `escritorio capa` dice cuánto se ha usado; `escritorio capa comprueba` compara cada fotograma con pintarlo todo.

## Cómo está hecho

- `src/ui/gui_capa.c`: cuándo hay capa, la firma de lo de detrás, el interior guardado y la comprobación.
- `src/drivers/fb.c`: `fb_capa_guarda` y `fb_capa_repone`. Usan la lista de lo dibujado que ya llevaba el borrado por zonas (209). Cualquier otro borrado deja la capa sin base y la siguiente reposición es de toda la pantalla.
- `src/ui/gui_fotograma.c`: la recomposición se salta lo de detrás si está repuesto. Al pintar la capa, la ventana de arriba no cuenta como tapa de las demás ni de los iconos.
- Para las pruebas: `escritorio banco estira W H` y `escritorio banco clic X Y`, como el `lleva` del 1605.

## Pruebas

- `tests/test_capa_1606.py`: las reglas de arriba, en el código.
- `tests/prueba_capa_1606.py`, en QEMU, tres minutos. Arrastra y estira ventanas con `escritorio capa comprueba`, que compara **cada** fotograma con pintarlo todo, punto a punto: opacas, translúcidas al 85 % y al 60 %, con imagen de fondo, con el tema claro, con la barra fija arriba y abajo, y con una sola ventana. Unos 2600 fotogramas, ninguno distinto. Después arrastra la Calculadora y pulsa dos teclas: la pantalla es la misma que haciéndolo con la capa apagada.

Dos cosas que no se comparan: la barra (el orbe y la hora cambian solos) y, solo mientras la barra se esconde o sale, los 16 puntos en que asoman sus curvas.

En una de las pasadas durante el desarrollo salió un fotograma distinto: una línea de texto dentro de Archivos. No volvió a salir en unos 9000 más. Lo que encaja es un aviso de Archivos que caducó entre los dos pintados, porque la comprobación tomaba la versión después de pintar; ahora la toma antes. No lo he podido reproducir para confirmarlo.

## Lo que no se ha probado

- El Navegador, los juegos y el vídeo como ventana arrastrada o de detrás.
- Nada en el T480s.
