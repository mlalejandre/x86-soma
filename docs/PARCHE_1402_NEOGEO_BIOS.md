# Parche 1402: la BIOS de Neo Geo de SOMA

<!-- SOMA_1402_NEOGEO_BIOS -->

Va encima del 1401. Tercer parche de la suite para crear juegos de Neo Geo. Hasta ahora hacía falta la BIOS de SNK hasta para probar un
cartucho propio. Ahora SOMA trae una suya, escrita desde cero: sin código, letras ni logotipo de SNK.

## Cómo se usa

- Sin BIOS en `roms/neogeo`, los juegos se abren con la de SOMA. No hay que hacer nada.
- Con BIOS propia, se sigue usando esa, como antes.
- `megadrive neogeo bios soma` usa la de SOMA aunque haya otra. `megadrive neogeo bios mia` vuelve a la del jugador. Se guarda, y cuenta al
  abrir el juego.
- `megadrive neogeo aes|mvs|auto` sirve igual con la de SOMA.
- El Deconstructor también la usa si no hay otra.

## Qué hace

- Mira la cabecera del cartucho y llama a sus rutinas: preparación, presentación, demostración y título (`USER` 0 a 3).
- Mandos, Start, monedas y créditos. En la AES no hacen falta monedas.
- Los servicios que usan los juegos: `SYSTEM_IO`, `MESS_OUT`, `FIX_CLEAR`, `LSP_1st`, `CARD`, créditos y calendario.
- La tarjeta de memoria con el formato de siempre. Una tarjeta vacía se formatea sola; una con algo que no se reconoce no se toca.
- La memoria de la recreativa: opciones (DIP por programa) y datos guardados de cada juego.
- **Si el juego hace algo imposible** (una dirección impar, una instrucción que no existe, una división entre cero), en vez de colgarse
  sale una pantalla con el motivo, la instrucción, los registros y la pila. Start empieza de nuevo.
- Si al cartucho le falta la cabecera, lo dice.

## Cómo está hecha

`src/apps/ng_bios.s` es código de 68000. `tools/ng_bios_hace.py` lo ensambla (con `m68k-linux-gnu-as`) y escribe `src/apps/ng_bios.h`, que va
en el repositorio: para compilar SOMA no hace falta el ensamblador. `ng_bios_hace.py --comprueba` dice si los dos se corresponden. La letra es
la que ya usaba el PC (`pc_letra8.h`, de dominio público).

Las direcciones, las variables y los formatos salen de documentación pública (wiki.neogeodev.org y el manual del programador).

## Lo que no se ha podido comprobar

No se ha comparado con una Neo Geo real ni con ningún juego comercial. En particular:

- La letra de 8×16 de `MESS_OUT`, la suma de la lista de bloques de la tarjeta y el incremento negativo de la orden 2 de `MESS_OUT` están
  hechos según lo que se deduce de la documentación.
- `CARD_ERROR`, `HOW_TO_PLAY` y `SETUP_CALENDAR` no hacen nada todavía.
- No hay presentación de arranque ni menú de pruebas de la recreativa.
- Un juego que salte a direcciones internas de la BIOS de SNK, fuera de la tabla documentada, no irá con esta.

## Pruebas

- `tests/test_ng_1402.c` juega un cartucho escrito para la prueba (`tests/asm/ng_1402.s`) en AES y MVS: peticiones, mandos, créditos,
  mensajes, tarjeta, calendario, memoria de la recreativa y los errores del 68000.
- `test_mdapp_372` (la orden, y que a la Neo Geo ya no le falta la BIOS) y `test_deco_787` (deshacer un juego sin BIOS).
- `tests/prueba_consolas_577.py`, caso `neosoma`: el mismo cartucho en SOMA arrancado en QEMU, sin ninguna BIOS.
