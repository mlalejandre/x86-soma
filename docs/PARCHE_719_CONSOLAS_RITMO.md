# Parche 719 — Las demás consolas: sin ralentizaciones

Marcador: `SOMA_719_CONSOLAS_RITMO`

En el parche 718 la Mega Drive se ralentizaba porque la DMA del VDP le quitaba a la 68000 más tiempo del real. Aquí se ha revisado
el resto de consolas buscando lo mismo: cuánto tiempo de CPU le queda al juego en cada cuadro y qué se lo come (DMA, motores de
sprites, esperas de memoria, robos de ciclos del vídeo).

## Lo que estaba mal: la Atari Lynx

Mientras Suzy pinta sprites, la CPU de la Lynx duerme, y el tiempo que duerme lo calcula `suzy_pinta()`. Las cuentas ya estaban en
relojes de 16 MHz (3 por acceso a la RAM: 15 la cabecera, 6 cada punto escrito, 9 cada choque), pero al final se multiplicaban
otra vez por 3. Además, cada punto leído sumaba 10 relojes más. Resultado: Suzy tenía dormida a la CPU unas tres veces más de lo
debido, y un juego con muchos sprites se quedaba sin CPU.

Ahora se cobra lo que cobra Handy: 6 relojes por punto escrito, 9 por choque y 3 por cada byte de datos del sprite leído. Un
sprite que llena la pantalla (160 × 102) duerme a la CPU el **37 %** de un cuadro; antes era el **111 %**, más de un cuadro entero
por un solo sprite.

## Lo que se revisó y estaba bien

| Consola | Lo que se miró |
|---|---|
| Super Nintendo | DMA a 8 ciclos maestros por byte y 8 por canal; HDMA (18 al empezar); refresco de 40; velocidad de la ROM rápida |
| NES | DMA de la OAM: 513 o 514 ciclos |
| Game Boy y Color | doble velocidad de la Color; la DMA de la OAM y la HDMA no paran la CPU (un poco más rápido que la real) |
| Game Boy Advance | esperas de la ROM, EWRAM, IWRAM y vídeo; la DMA paga cada acceso; con precarga, casi gratis (algo más rápido que la real) |
| PC Engine | 7,16 o 1,79 MHz según CSH o CSL; transferencias de bloque de 17 + 6 por byte |
| Atari 7800 | MARIA para la CPU lo de sus cabeceras y gráficos (como ProSystem) |
| 32X | SH-2 a 23 MHz; la SDRAM y la ROM sin esperas (más rápido que la real); la 68000, con la DMA del 718 |
| Mega-CD y Neo Geo CD | sus DMA no paran la CPU (más rápido que la real) |
| Neo Geo, Master System, Game Gear, SG-1000, ColecoVision, MSX | ciclos por línea y por cuadro; el MSX, con su espera de M1 |
| WonderSwan, Neo Geo Pocket | ciclos por línea y líneas por cuadro; su DMA no para la CPU |
| Atari 2600 | WSYNC |

Donde se simplifica algo, la consola emulada va un poco sobrada, nunca corta. Además, el ritmo de presentación arreglado en el 718
(saltar un cuadro solo cuando de verdad vamos atrasados, contar los cuadros que se ven y no pintar medias imágenes) vale para todas
las consolas.

## Pruebas

- `test_lynx_712` añade el sprite que llena la pantalla: lo pinta entero y cobra 6 relojes por punto. Con el código anterior falla
  (296 920 relojes).
- El fuzzer de la Lynx (3000 iteraciones, limpio) y `prueba_consolas_577` en QEMU.
