# Parche 1253: los disquetes del Apple II y del Lisa, siempre guardados

<!-- SOMA_1253_DISQUETES -->

Va encima del 1252. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué arregla

El Apple II y el Lisa no pasan cada sector a la imagen en el momento. Esperan un tercio de segundo desde la última escritura y lo hacen todo de una vez. Si en ese rato se apagaba el ordenador, se sacaba el disquete, se cambiaba por otro o se reiniciaba, **lo último que se había guardado se perdía**.

Ahora se acaba de escribir antes de cualquiera de esas cuatro cosas.

También al apagar o reiniciar SOMA: SOMA PC y SOMA MAC se apagan antes, y se espera a que acaben (hasta cinco segundos). Vale para el menú, la orden y el botón de encendido del ordenador.

Los Mac y los PC ya escribían cada sector en el momento.

## Cómo está hecho

- `MAQ_C_GUARDA` (`src/core/mac_abi.h`), una orden nueva para la máquina: escribe lo que quede y avisa si hay que atender el disco y repetir.
- `ap_guarda` y `lisa_guarda`, en sus máquinas; `acaba_de_guardar`, en `src/apps/mac_app.c`, con un tope de cuatro segundos.
- `pc_app_fin` y `mac_app_fin`, que llama `gui_salvo_copias` (`src/ui/gui_salvo.c`).

## Comprobado

- `test_mac_app_1224`: un programa del Apple II escribe un sector y, antes de que llegue a la imagen, se apaga, se saca el disquete, se cambia o se reinicia. En los cuatro casos está en la imagen.
- `test_lisa_1251`: lo mismo con el Lisa, y con las sumas de la imagen al día.
- **Sin comprobar**: apagar SOMA con una máquina encendida. Está escrito, pero no hay prueba que apague SOMA de verdad.

## Archivos protegidos

No toca ninguno.
