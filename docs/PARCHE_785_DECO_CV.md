# Parche 785: el Deconstructor completo (12): ColecoVision

Marca: `SOMA_785_DECO_CV`. Duodécimo de la serie «el Deconstructor completo»: la ColecoVision entra en el Deconstructor con todo lo
de los parches anteriores. Por dentro es casi una SG-1000 (el mismo Z80, el TMS9918A y el SN76489), así que `deco_cv.c` sale de
`deco_sg.c` (parche 783): los patrones de un bit, el fondo, los sprites y sus vistas editables salen igual. Lo propio de la
ColecoVision es la BIOS, el sitio del cartucho, su cabecera y el teclado numérico.

## Lo que sale

```
juego.txt        tamaño, CRC, SHA-256, si es un MegaCart y la cabecera (AA 55 o 55 AA, la dirección de arranque)
mapa.txt         consola: cv; cpu: z80
codigo/banco_XX.asm   un archivo por banco de 16 KB, con la dirección en que se ejecuta ($8000 o $C000)
tiles/ sprites/ fondos/ vistas.txt   como en la SG-1000
musica/          escenas en VGM (lo que se mandó al SN76489) y WAV
cobertura.txt    banco a banco
```

## La BIOS del jugador

La ColecoVision no arranca un cartucho sin la BIOS de Coleco (8 KB), y SOMA no la trae: la pone el jugador en `roms/bios`, como
para jugar. El Deconstructor la busca igual que Consolas (`busca_bios`, con los mismos nombres: `colecovision.rom`, `coleco.rom`...)
y se la da al proceso aislado: `struct deco_req` lleva ahora `bios_n` y la BIOS va detrás de la ficha (`DECO_VERSION` 2). En el
proceso, y en la versión de AArch64, `deco_pide_bios` (parche 784) la devuelve cuando se pide `colecovision.rom`; las demás siguen
siendo las libres de SOMA. Sin BIOS, el error lo dice: «Falta la BIOS de la ColecoVision: copia la tuya (colecovision.rom, 8 KB) en
la carpeta roms/bios.» La BIOS no se copia en la carpeta: para volver a montar la ROM no hace falta.

## El cartucho

El cartucho se ve en `$8000-$FFFF`. Los de hasta 32 KB van en dos trozos de 16 KB (`$8000` y `$C000`); los MegaCart, con su último
banco fijo en `$8000` y los demás en `$C000`, cada uno donde se vio. Lo que se ejecuta de la BIOS (por debajo de `$2000`) y de la
RAM no es del juego: solo cuentan las instrucciones del cartucho (`cv_rom_dir`, que no cambia de banco al mirar, aunque leer de
`$FFC0-$FFFF` sí lo haga). Las llamadas a la BIOS se quedan como números.

La cabecera (al principio del cartucho, o del último banco en los MegaCart) empieza por `AA 55` (con la pantalla de Coleco) o
`55 AA` (sin ella), lleva unos punteros a la RAM, la dirección de arranque en `+$0A` y los saltos (`jp`) de los rst y de la NMI de
`+$0C` a `+$23`. El código se sigue desde el arranque, desde cada uno de esos saltos y desde lo ejecutado, y por las tablas de saltos
y los despachadores, como en la Master System. La interrupción del vídeo llega como NMI.

## Jugar

`coleco.c` avisa de cada instrucción (`deco_traza`) y de lo que se manda al SN76489 (`deco_oye`); los dos, fuera de la partida
guardada. Se juega 30 segundos con la palanca, los dos botones y la tecla 1 del teclado numérico (muchos juegos eligen ahí la
partida al empezar), y luego por ramas, también con la tecla 2.

## Pruebas

- `tests/test_deco_785.c` (en `make test`, con la BIOS mínima de prueba de `tests/cv_bios_704.py`, que reparte los vectores y salta
  al cartucho): un cartucho de 32 KB hecho con el ensamblador del Deconstructor, con la cabecera `55 AA`, la NMI del vídeo, el modo
  gráfico I con un sprite de 16x16 y la palanca y el teclado leídos a mano. Con lo que solo hace la tecla 2 (lo encuentra la
  exploración), un caso imposible en una tabla de `jp`, un estado al que no se llega, otro detrás de un despachador, los rst de la
  cabecera que nadie usa, 32 patrones que nunca se cargan y un texto y un mapa que no deben salir. Da la misma ROM; un cambio en el
  código llega a la ROM; un píxel del fondo y otro del sprite llegan, cada uno, a un bit; sin BIOS, el error.
- `tests/prueba_consolas_577.py` (con `SOLO=coleco`): en QEMU, en el proceso de ring 3, con la BIOS de prueba.
- A mano: el cartucho de `tests/cv_rom_704.py`, el de la prueba en 16 KB y como banco fijo de un MegaCart de 64 KB: idénticos.

## Lo siguiente

Las demás consolas, una por parche (Neo Geo, Atari 7800, Lynx, WonderSwan...).
