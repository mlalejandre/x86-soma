# Parche 1222: la máquina de SOMA MAC: Macintosh Plus, SE y Classic

<!-- SOMA_1222_MAC -->

Va encima del 1221. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué hace

La máquina, todavía sin ventana: un 68000 a 7,83 MHz con hasta 4 MB, la pantalla de 512 x 342, el sonido de 22 kHz, los temporizadores y las interrupciones del VIA 6522, el
reloj con su memoria de 256 bytes, el teclado y el ratón (los del Plus, o por ADB en el SE y el Classic) y seis unidades de disco.

La ROM se reconoce por su suma. Si es de otro Mac, dice de cuál.

## Cómo está hecho

- `src/apps/mac_maq.c`, `mac_disco.c` y `mac_entrada.c`. Puro: ni archivos ni ventanas.
- El controlador de discos propio, en ensamblador del 68000, en F40000h, donde un Mac no tiene nada. Habla con la máquina escribiendo un número en F4F000h.
- El SCSI y los puertos serie contestan como vacíos.

## Comprobado

- `tests/test_mac_1222.c`, en `make test`, con una ROM de prueba propia que hace de sistema: memoria, temporizadores, reloj, leer y escribir discos, expulsar y meter,
  los errores, el teclado del Plus, la conversación del ADB, la pantalla, el sonido y el puntero. En los tres modelos, a velocidad normal y cuatro veces más rápido, y con los discos contestando al momento y tardando.
- **Sin probar: ninguna ROM de Apple.** El ADB sigue lo que cuenta el controlador de Linux para esas máquinas, no una prueba contra un Mac.

## Archivos protegidos

No toca ninguno.
