# Parche 738 — Buscar la ROM de un juego en el disco, y las ROM en .zip

Marcadores: `SOMA_738_ROM_DISCO` y `SOMA_738_ZIP`

## Buscar en el disco

En la ficha de un juego que no tienes hay un botón nuevo, **Buscar en el disco**, junto a «Descargar…» (bajarla desde una
dirección). Abre el selector de archivos de las carátulas (parche 732), esta vez para ROM:

- A la izquierda, los sitios: Descargas, Imágenes, Mi unidad, la carpeta de ROM, los USB y Temporal.
- En medio, las carpetas y solo las ROM (también los `.zip`).
- A la derecha, de qué consola parece la ROM elegida.

Con **Es esta**, la ROM queda en tus juegos como la de ese juego:

- No se copia ni se mueve: se apunta donde está, aunque esté en un pendrive.
- Gana al nombre del archivo: un `juego1.bin` puede ser tu *Sonic the Hedgehog*.
- Queda en la lista de ROM (`V<tab>ficha<tab>ruta`) y sigue así al volver a buscar.
- Si la ROM es de otra consola, se dice: «Esa ROM es de Mega Drive, no de Super Nintendo».

Lo que se baja desde la ficha con «Descargar…» también queda como la ROM de ese juego.

## Las ROM dentro de un .zip

Cualquier consola juega una ROM dentro de un `.zip`: guardada o con deflate, en una carpeta o no, comprobando su CRC. Los `.zip`
de Neo Geo de MAME siguen como antes.

- **El núcleo solo lee el directorio central** del `.zip`, los nombres al final del archivo, para saber qué ROM lleva y de qué
  consola es (`emu_zip_rom`, por la extensión de dentro).
- **Se descomprime en el proceso de las consolas** (`emusvc`, ring 3): recibe el `.zip` tal cual. En AArch64, que no tiene
  ring 3, se hace en el núcleo, como el resto de la consola.
- **«Buscar ROM nuevas» encuentra los `.zip`**, con su consola. Las partidas y la carátula van por el nombre del `.zip`.
- **Desde la ficha se pueden bajar `.zip`:** antes se rechazaban.
- **Se dice si algo falla:** un `.zip` sin ROM dentro, cifrado o roto.
- El Deconstructor no ofrece desmontar un `.zip`: necesita la ROM suelta.

## Pruebas

- **`test_mdapp_372` (+10):**
  - un `.zip` hecho en la prueba con la ROM de la Mega Drive en una carpeta: se juega y queda en la lista;
  - con un byte cambiado: «No se pudo descomprimir»;
  - con un `.txt` dentro: «no tiene dentro ninguna ROM»;
  - en la ficha de *Sonic the Hedgehog*, «Buscar en el disco»: solo salen carpetas y ROM; se elige el `.zip`, queda como su ROM
    y se guarda en la lista;
  - una ROM de Mega Drive para un juego de Super Nintendo: se dice.
  - Capturas: `738_ficha_buscar_disco.png`, `738_buscar_rom.png` y `738_ficha_con_rom.png`.
- **QEMU** (`prueba_consolas_577`, nueva `mdzip`): la ROM de la Mega Drive en un `.zip` con deflate, descomprimida en ring 3.
  Se juega en un núcleo secundario, con partidas. Junto a Mega Drive y Neo Geo `.zip`: 38 de 38.
