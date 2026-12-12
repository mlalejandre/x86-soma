# Parche 704 — ColecoVision en Consolas

<!-- SOMA_704_COLECOVISION -->

La **ColecoVision** (Coleco, 1982), en su proceso de ring 3 como las demás consolas.

## Lo que se emula (`src/apps/coleco.[ch]`)

- Comparte con la SG-1000 el Z80, el TMS9918A (en la ColecoVision, el TMS9928A, con la misma paleta) y el SN76489AN.
- **La BIOS**, de 8 KB, la pone el jugador, igual que la de la Neo Geo. Se busca como pieza (`colecovision.rom`, `coleco.rom`,
  `COLECO.ROM`...) en la carpeta del juego, en `roms/bios` o en `roms`. Si no está, el aviso lo dice.
- **Memoria:** 1 KB de RAM repetido en 6000-7FFF y el cartucho de hasta 32 KB. El **MegaCart** sirve para los más grandes:
  8000-BFFF es el último banco (el de la cabecera) y C000-FFFF el que se elige leyendo de FFC0-FFFF.
- **Mandos:** el modo palanca o el modo teclado, según el último puerto escrito (80 o C0). En modo palanca dan la cruceta y el
  botón izquierdo; en modo teclado, la tecla y el botón derecho.
- El video interrumpe por la **NMI**, por flanco: el juego tiene que leer el estado para que vuelva a llegar.
- NTSC o PAL, y partidas guardadas. Archivos `.col` y `.cv`; las partidas van a `/coleco`.

## El teclado numérico

- En la ventana, la fila de las cifras (1…0) es el teclado del mando 1, y las dos teclas a la derecha del 0 son * y #. Muchos
  juegos piden elegir la dificultad con ellas al empezar.
- Va a la consola por el canal `extra` de `emu_sis` (`EX_TECLA`, bits 16-19) en cada cuadro. El Atari 2600 usa el mismo canal
  para los paddles.
- Las consolas con piezas aparte (la BIOS) ya no reservan 8 MB por pieza en su proceso: se reserva lo que miden las que se han
  encontrado. La Neo Geo sigue como estaba.

## La Juegoteca

Ficha de la consola y 16 juegos (`src/apps/juegoteca/cv.txt`): Donkey Kong (el que venía con la consola), Donkey Kong Junior,
Zaxxon, Venture, Lady Bug, Mr. Do!, Smurf, Cosmic Avenger, Turbo (con su volante), BurgerTime, Pepper II, Mouse Trap, Carnival,
Antarctic Adventure, Pitfall! y Q*bert. Coleco aparece como fabricante en la barra lateral.

## Pruebas

- **`test_coleco_704` (28):** usa un cartucho y una BIOS mínima de prueba, escritos en Z80 (la BIOS solo salta al cartucho y
  reparte los vectores; no es la de Coleco). Comprueba:
  - sin BIOS no arranca y se dice por qué;
  - una NMI por cuadro;
  - la imagen y el sprite;
  - mandos en los dos modos, con los dos botones y el mando 2, el asterisco y «sin tecla»;
  - el tono;
  - partidas guardadas;
  - el MegaCart: el banco fijo, el que se elige y la máscara, y que se rechaza uno que no es potencia de dos;
  - la RAM repetida.
- **`test_mdapp_372` (129):** sin BIOS se avisa; con ella en `roms/bios` se juega, y la tecla 5 llega al mando.
- **Fuzzer** (`fuzz_consolas_571 cv`): 3000 iteraciones limpias.
- **QEMU** (`prueba_consolas_577`, 84 de 84): con la BIOS de prueba.
- Además, sin incluirlo en el repositorio, un programa compilado con SDCC y la SGlib de devkitSMS para ColecoVision (su crt0, la
  cabecera, la NMI): cuenta 120 cuadros en 120 y mueve un sprite.
- Lo que no está: el Super Game Module (el AY-3-8910 y la RAM de más que usan algunos juegos caseros modernos) y el volante y el
  Super Action Controller.
