# Parche 711 — 32X en Consolas

<!-- SOMA_711_32X -->

El **32X** (1994) de Sega, el adaptador de 32 bits que se pincha en la Mega Drive, en su proceso de ring 3 como las demás. Funciona
**sin las BIOS de Sega**: SOMA trae las suyas (la de la 68000 y las de los dos SH-2), escritas para el proyecto.

## Lo que se emula

- **`src/apps/sh2.[ch]`**, el Hitachi SH-2 (SH7604), dos veces:
  - todas las instrucciones, con las ranuras de retardo, MAC.L y MAC.W con saturación, DIV0S, DIV0U y DIV1, las excepciones,
    TRAPA y RTE, y las interrupciones por nivel con su máscara;
  - lo que lleva dentro el chip: el controlador de interrupciones (IPRA, IPRB y los registros de vectores), la división de 32 y
    de 64 bits (DIVU), el temporizador libre (FRT) con sus comparaciones, el perro guardián como temporizador (WDT), los dos
    canales de DMA (por petición propia o por DREQ, de 1, 2, 4 o 16 bytes) y el puerto serie (SCI), enlazado con el otro SH-2;
  - BCR1 dice a cada uno si es el maestro o el esclavo, y la memoria de la caché se puede usar como RAM (0xC0000000). La caché no
    se emula: todo es coherente.
  - **Las esperas se saltan:** un bucle corto hacia atrás que vuelve con los mismos registros y sin haber escrito nada no puede
    cambiar hasta que pase algo de fuera, así que el SH-2 salta hasta el final del tramo (o hasta su siguiente temporizador). Lo
    mismo con SLEEP. En el cartucho de prueba, el 90 % del tiempo de los SH-2 se ahorra así.
- **`src/apps/s32x.[ch]`**, el 32X enchufado a la Mega Drive:
  - los 256 KB de SDRAM; el mapa de la 68000 (los vectores de la BIOS, el cartucho en 0x880000 y por bancos de 1 MB en
    0x900000, los bancos de imagen en 0x840000 y los registros en 0xA15100) y el de los SH-2;
  - los registros de comunicación, las interrupciones de los SH-2 (V, H, CMD y PWM, cada uno con su máscara) y la cola DREQ por
    la que la 68000 manda datos a la DMA de los SH-2;
  - el VDP del 32X: dos bancos de 128 KB que se cambian en el retrazado, con sus tres modos (bytes con paleta de 256 colores,
    color directo de 15 bits y por tramos), el relleno automático, la escritura que no pisa con los ceros, y la mezcla con la
    imagen de la Mega Drive punto a punto: el bit de prioridad de cada punto del 32X (y el bit PRI) dice cuál va delante, y donde
    la Mega Drive solo tiene su color de fondo se ve el 32X;
  - el sonido PWM: los dos canales con sus colas de tres, la interrupción cada tantos pulsos y la petición de DMA, sumado al
    sonido de la Mega Drive.
  - Las BIOS propias: la de la 68000 (los vectores, que van a la tabla de saltos de cada cartucho, y las dos rutinas que tienen
    que estar fuera del cartucho) en `tests/asm/s32x_bios68_711.s`, y las de los SH-2 en `tests/asm/s32x_bios_711.s`; lo demás que
    hacen las de verdad (copiar el programa de los SH-2 del cartucho a la SDRAM) lo hace `s32x.c` al soltarlos.
- **La Mega Drive se engancha** (`md_core.c`): `struct md_ext` le cambia el bus a la 68000 y hace correr los SH-2 a tramos de una
  sexta parte de línea, y el VDP de la Mega Drive dice qué puntos de cada línea son de su color de fondo (`vdp_fondo`). Sin el
  32X, todo sigue igual.
- **Archivos:** `.32x` (y los `.bin` con «SEGA 32X» en la cabecera). Las partidas van a `/32x`. Mando, el de la Mega Drive.

## La Juegoteca

Ficha de la consola (Sega, 1994) y 16 juegos (`src/apps/juegoteca/32x.txt`): Knuckles' Chaotix, Virtua Racing Deluxe, Doom, Star
Wars Arcade, Space Harrier, After Burner Complete, Virtua Fighter, Kolibri, Shadow Squadron, Metal Head, Tempo, Mortal Kombat II,
NBA Jam: Tournament Edition, Blackthorne, Zaxxon's Motherbase 2000 y Spider-Man: Web of Fire.

## Pruebas

- **`test_32x_711` (63):**
  - el procesador con el mismo C de las pruebas del ARM (`tests/gba_cpu_710_prog.c`). No hay compilador de SH-2 en Ubuntu: se
    compila para SH-4 sin coma flotante y se ensambla para SH-2, que rechaza todo lo que no sea del SH-2; los desplazamientos
    variables del SH-3 van por TRAPA (`tests/asm/s32x_mac_711.s`) y la división, con DIV1. Los 48 resultados y la suma final son los
    del anfitrión;
  - instrucciones sueltas (MAC con y sin saturación, DIV0S, ADDV, SUBV, NEGC, TAS, XTRCT, SWAP, CMP/STR, ranuras de BRA y BT/S,
    TRAPA y RTE, interrupciones con su máscara) y lo de dentro del chip (DIVU, DMA de memoria a memoria con su interrupción, FRT,
    WDT y el puerto serie de un SH-2 al otro);
  - el cartucho de prueba (`tests/asm/s32x_711_68k.s`, `s32x_711_sh.s` y `s32x_711.c`; lo junta `s32x_711_hace.py`): arranca con
    las BIOS propias, el maestro repite la prueba del procesador, usa la DIVU y el FRT, dibuja (paleta, tabla de líneas, relleno,
    sobreescritura) y cambia de banco; la 68000 pone casillas en la Mega Drive y la imagen sale mezclada como debe (el 32X sobre el
    fondo, la Mega Drive delante de los puntos sin prioridad y detrás de los que la tienen); 16 palabras por la cola DREQ y la DMA;
    tres interrupciones CMD al esclavo, que además hace sonar un cuadrado de 440 Hz por PWM y cuenta las del perro guardián; la
    68000 lee el cartucho por sus dos ventanas y pasa el mando al maestro; partidas guardadas.
- **`test_mdapp_372` (155):** un `.32x` se juega en la ventana con las BIOS de SOMA y la tecla S llega al maestro.
- **Fuzzer** (`fuzz_consolas_571 32x`): 3000 iteraciones limpias.
- **QEMU** (`prueba_consolas_577`).
- Lo que no está: el Mega-CD con el 32X (los juegos de CD de 32X), la caché del SH-2 de verdad (algún juego cuenta con leer datos
  viejos de ella), las BIOS de Sega (no hacen falta) y las restricciones de acceso al VDP según el bit FM.
