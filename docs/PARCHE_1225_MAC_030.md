# Parche 1225: el procesador de los Mac de color: 68020, 68030 y 68882

<!-- SOMA_1225_MAC_030 -->

Va encima del 1224. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué hace

La pieza que faltaba para los Mac de color. Todavía no se ve nada nuevo en la ventana: la usa el parche siguiente.

- Todas las instrucciones y modos de direccionamiento del 68020 y del 68030, con sus excepciones y sus formatos de pila.
- **Fallos de bus**: la instrucción se deshace y se repite entera al volver. Los Mac los usan para saber qué hay enchufado.
- **La MMU del 68030**, con la que esos Mac pasan de 24 a 32 bits.
- **El coprocesador 68882**: sus ocho registros de 80 bits, los siete formatos (también el decimal), las cuarenta y tantas funciones y sus banderas.

## Cómo está hecho

- `src/apps/mac_cpu.c`, `mac_cpu_mmu.inc` y `mac_cpu_fpu.inc`. Solo enteros. Las cuentas de coma flotante son las del Pentium de SOMA PC (`pc_fpu.c`), con las
  funciones que el 68882 tiene y el x87 no: exponenciales, logaritmos, hiperbólicas y arcos (`fx_mas`).
- En este equipo hace unos 110 millones de instrucciones por segundo: de sobra para un 68030 a 16 MHz.

## Comprobado

- `tools/mac_prueba_cpu.py`: instrucciones al azar contra **qemu-m68k**, un emulador ajeno. En decenas de miles, ninguna diferencia en lo que Motorola deja definido. `make
  test` repite 6.558 de ellas (`tests/test_mac_cpu_1225.c`).
- Donde los dos no coincidían, un tercer juez, con aritmética exacta: 4.000 restos, 3.000 raíces y 6.000 funciones. El nuestro acertó todos los restos y las raíces, y las funciones salen
  con el último bit bien, menos seno, coseno y tangente cerca de un múltiplo de pi, que pierden precisión (usan el pi de 66 bits del x87).
- A mano, lo que QEMU no hace: excepciones, fallos de bus, MMU, PACK, CMP2 y el decimal.

## De paso

`fx_seno` copiaba un valor sin poner cuando el ángulo no valía. Al programa no le afectaba, porque en ese caso no hay resultado, pero la prueba `test_pc_x87_1212` dependía de lo que
hubiera en la pila. Arreglado; su resumen es otro, igual con gcc y con clang.

## Límites

- Tras un fallo de bus se repite la instrucción entera; no se admite que el programa complete el acceso a mano.
- Las excepciones de coma flotante, si se piden, llegan con la siguiente instrucción del coprocesador.

## Archivos protegidos

No toca ninguno.
