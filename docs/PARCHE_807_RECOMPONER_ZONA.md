# Parche 807: recomponer solo la zona de las ventanas que cambiaron

Marcador: `SOMA_807_RECOMPONER_ZONA`. Es el paso «para todo el sistema» del que hablamos a raíz del 802. Cuando cambia el
contenido de una ventana que no es la de arriba (el Monitor, un radar, una descarga), el escritorio ya no recompone la pantalla
entera: recompone solo lo que ocupa esa ventana.

## Cómo

- **La zona** (`fb_zona`, en `fb.c`) es un límite por fuera de todo recorte. Se recompone con el mismo código que la recomposición
  entera (fondo, sombras, cada ventana, la barra, el dock), pero nada se dibuja fuera de la zona. Lo de fuera es lo de la última
  vez, y lo de dentro, lo mismo que saldría recomponiendo entero.
- **Lo que escribía en la pantalla sin pasar por el recorte ahora respeta la zona:**
  - el borrado del fondo (`fb_clear*`): en una zona solo pone el fondo, imagen o color, dentro de ella;
  - la mezcla de las ventanas translúcidas de detrás;
  - las esquinas redondeadas;
  - el fondo guardado de la ventana activa translúcida (`fb_tr_begin`);
  - las copias de las ventanas (`her_bc_put`);
  - los iconos del dock y de la barra.
- **Lo que no se puede hacer bien en una zona no se hace en ella:** no se guardan copias de ventanas, ni la barra se guarda a sí
  misma (justo después de la zona se repinta, como en un latido de solo la barra). Si algo no cabe en la zona (la ventana activa
  translúcida cambió de sitio, sus esquinas), se recompone entero.
- **Cuándo:** el latido recuerda la versión de cada ventana. Si la firma, contando las ventanas con sus versiones de entonces, es
  la de entonces, lo único que cambió es el contenido de algunas ventanas, y la zona es la unión de ellas (si no pasa del 60 % de
  la pantalla). El Monitor tapado por otra ventana también la usa cada segundo; antes recomponía todo.
- **`escritorio zona [on|off|comprueba|reinicia]`:** cuántas recomposiciones fueron por zona y qué parte de la pantalla de media.
  Con `comprueba`, tras cada zona se vuelca, se recompone entero, se vuelca y se comparan las dos pantallas (sin la barra, cuyo orbe
  y reloj cambian solos). Si alguna ventana cambió de versión entretanto, no se compara.

## Un arreglo de paso: las esquinas de la ventana activa translúcida

Al volcar, la ventana activa translúcida se mezclaba primero con lo de debajo y después se redondeaban sus esquinas sobre lo ya
mezclado. Al recomponer era al revés. Así que los puntos de sus dos esquinas de abajo salían distintos según la ventana se hubiera
pintado sola o al recomponer. Ahora se redondean primero (sobre lo que pintó la aplicación), se mezcla después y lo mezclado queda
apuntado como hecho. Con las ventanas opacas no cambia nada.

## Lo medido

QEMU, `make banco-escritorio`, ventanas al 85 % de opacidad, 30 s en reposo, el Monitor del sistema detrás de Consolas:

| | sin zona | con zona |
|---|---:|---:|
| Núcleo 0 ocupado por el escritorio | 16,9 % | 13,8 % |
| Recomposiciones enteras | 63 | 46 (31 por zona) |
| Tiempo recomponiendo | 3,9 s | 3,1 s |

Aquí la ganancia es modesta, porque el Monitor ocupa más de la mitad de la pantalla (la zona media es el 56 %) y Consolas, encima,
se vuelve a pintar dentro de cada zona. Con ventanas pequeñas que cambian detrás, la zona es proporcionalmente más pequeña. Con el
ratón moviéndose sin parar sobre la ventana activa translúcida no ayuda: lo que cambia es la propia ventana de arriba.

## Pruebas

En QEMU, con `escritorio zona comprueba`, cada zona contra recomponer entero:

- opaco y en reposo: 30 zonas, 0 distintas;
- translúcido y en reposo: 12, 0 distintas;
- translúcido, con el ratón en movimiento y sin el Monitor: 101, 0 distintas, y la pantalla final idéntica a la de un latido completo
  (`--compara`);
- con el Monitor: alguna sale distinta en un dígito de sus cifras, que cambian sin cambiar su versión. Dos recomposiciones enteras
  seguidas también saldrían distintas ahí.

Además:

- `tests/test_zona_807.py`: todo lo que escribe en la pantalla al recomponer respeta la zona, y el latido y el Monitor la usan.
- `make pixeles-check` con las 33 aplicaciones.

`megadrive parcial comprueba` (802) no vale con transparencia: fuera del trozo, en el búfer queda lo ya mezclado y la ventana pintada
entera aún no lo está, así que salen distintas aunque en pantalla no lo sean.
