# Parche 896 — El Deconstructor rastrea de dónde de la ROM sale cada byte que llega a la pantalla

<!-- SOMA_896_DECO_ORIGEN -->

Primero de la serie que convierte el Deconstructor en una herramienta de mods que vale para cualquier ROM, y no solo para los
juegos cuyo formato se conoce. Hasta ahora, un gráfico se encontraba buscando en la ROM los mismos 32 bytes que se habían visto en
pantalla. Si estaba comprimido con un formato desconocido, solo se sabía que «no está tal cual en la ROM».

## El rastreo

Mientras el Deconstructor juega, cada byte lleva una **etiqueta**: la dirección de la ROM de la que salió, o «no se sabe». Se lleva
en cuatro sitios:

- la RAM de la 68000;
- la memoria de vídeo (VRAM);
- los colores (CRAM);
- los registros de la 68000 (byte a byte).

Cómo viaja la etiqueta:

- **Copias.** Lo que lee una instrucción por su modo de direccionamiento queda apuntado, y lo que escribe se lleva esas etiquetas.
  Una copia (`move`) las conserva, pase por donde pase: ROM → RAM → VRAM o ROM → registro → puerto del VDP.
- **Cuentas y descompresores.** El resultado se queda con la etiqueta de lo último leído. Un descompresor deja cada byte con la
  dirección del trozo comprimido que estaba leyendo.
- **DMA del VDP.** Las tres clases: desde la memoria de la 68000 (cada palabra con la etiqueta de su origen), el relleno (sin
  origen) y la copia dentro de la VRAM (se copian las etiquetas).

Se hace en el emulador de siempre (`md_m68k.c`, `md_vdp.c`, `md_core.c`), solo cuando lo pide el Deconstructor
(`md_origen_pon`). Al jugar normalmente no cuesta nada. Deconstruir tarda un 7 % más. Las partidas guardadas no llevan las etiquetas: cargar una deja el rastreo como estaba, puesto o quitado
(`md_estado_carga`). Una partida rota ya no puede dejar punteros de basura.

## Lo que se saca de ahí

De cada tile visto, al hacer la foto de la VRAM:

- **Tal cual:** sus 32 etiquetas son direcciones seguidas, así que está en la ROM desde la primera. Si la búsqueda por contenido
  no lo encontró (un tile suelto, o uno que está repetido en otro sitio), ahora tiene su región (`tiles/rom_XXXXXX.png`) y se edita
  como los demás.
- **De un trozo comprimido:** sus etiquetas caen en un trozo de la ROM, el grupo más grande con menos de 4 KB entre unas y otras.
  Si ese trozo es un Nemesis o un Kosinski ya conocido (889), se sabe leer. Si no, es un **trozo con una compresión que aún no se
  sabe leer**: los de cerca se juntan y se apuntan en `tiles/origen.txt` (desde, hasta y cuántos tiles vistos salen de ahí).
- **Hecho por el juego:** no viene de la ROM (lo calculó el programa).

En `juego.txt`:

- «origen de lo visto»: cuántos tiles hay de cada clase.
- **Cuánto de la ROM queda identificado**, por porcentajes: código, gráficos y paletas, comprimido sin leer y sin identificar
  (datos, sonido, niveles…). Así se sabe siempre cuánto falta, en vez de dar por hecho que está todo.

## Comprobado con un juego libre: Dragon's Castle

Dragon's Castle es un juego de Sik, con licencia zlib. Su código fuente dice dónde está cada gráfico en la ROM. Antes, 2.834 de
los 3.186 tiles vistos «no estaban en la ROM». Ahora, 2.739 de ellos se atribuyen a 7 trozos comprimidos (el formato SLZ de Sik),
y esos trozos coinciden con los archivos del juego:

| el rastreo | el código fuente |
|---|---|
| `$00C8BA–$00DD50` (1.349 tiles) | `enemies.slz` `$00CCEC–$00DD68` |
| `$00EA05–$00F70E` | `tileset.slz` `$00EA02–$00F74A` |
| `$0113FB–$012578` | `ingame.slz` `$0113F8–$012485` |
| `$012FE7–$014340` | `logo_en.slz` y `font.slz`, seguidos |

Los gráficos de Merlina, la protagonista, van sin comprimir y con DMA. Ya los encontraba la búsqueda por contenido y el rastreo lo
confirma. Lo que no salió en la partida (`portrait`, `cogwheel`, `lava` y los fondos de parallax) no aparece aún: para eso está el
siguiente parche, que deduce las tablas de recursos.

## Pruebas

`test_deco_896` (nuevo, en `make test`) usa un cartucho que lleva sus dibujos a la VRAM por los tres caminos de los juegos:

- un tile suelto, con DMA desde la ROM;
- cuatro tiles copiados a la RAM con `move.l` y de ahí con DMA;
- ocho tiles con una compresión inventada (pares veces/byte) que descomprime el juego y escribe por el puerto de datos.

Comprueba que:

- el tile suelto sale con su región (encontrado solo por el rastreo);
- los cuatro salen tal cual aunque pasaran por la RAM;
- los ocho salen como un trozo desconocido, justo donde está la compresión en la ROM;
- la carpeta da la misma ROM.

Sin las etiquetas de la DMA fallan 3 de las 12 comprobaciones. `test_deco_734`, `776`, `887` y `889` siguen bien.
