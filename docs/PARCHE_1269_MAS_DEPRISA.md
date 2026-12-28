# Parche 1269: El procesador de SOMA PC va un 69 % más deprisa

<!-- SOMA_1269_MAS_DEPRISA -->

Va encima del 1268. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué cambia

La misma escena de un juego (la demostración de Freedoom, en el Pentium MMX a 200 MHz), en el mismo equipo de desarrollo:

| | Antes | Ahora |
|---|---|---|
| Lo que ocupa de un núcleo | 113 % (no llegaba) | 67 % |
| Millones de instrucciones por segundo | 158 | 267 |

Con eso, el Pentium MMX cabe entero donde antes tenía que bajar los MHz. Y los demás ordenadores gastan menos batería.

## Cómo

- Casi todas las instrucciones que ejecuta un programa son unas ochenta, sin prefijos y con el tamaño normal de su código. Ahora tienen su propio bucle, que ya sabe esos tamaños y no sale de la función entre una y otra.
- El puntero del código va en un registro del equipo. Antes se guardaba en memoria con cada byte leído, y el siguiente esperaba a ese.
- Lo que puede cortar el paso (interrupciones, paradas) se mira de una sola vez.
- Los saltos condicionales no pasan por una segunda tabla.

Todo lo demás (prefijos, coprocesador, cadenas, cambios de segmento) sigue por el camino de siempre.

## Además

Esa prueba destapó un fallo antiguo: si el procesador emulado moría (tres faltas seguidas) con una interrupción esperando, la atendía una y otra vez y SOMA PC se quedaba colgado. Ahora se reinicia, como un PC.

## Cómo está hecho

- `src/apps/pc_cpu_rap.inc`, que `pc_cpu.c` incluye para código de 32 y de 16 bits. Desde el 286.

## Comprobado

- `test_pc_deprisa_1269`: los dos caminos, el rápido y el de siempre, corren el mismo código al azar en modo real, protegido y con páginas, y se comparan registros, banderas, segmentos y memoria tras cada trozo. Aparte de la prueba, una tanda de 1.540.000 casos y 11,6 millones de instrucciones, sin una diferencia.
- Las de siempre del procesador: 1.646 casos contra un 386, 8.000 contra Bochs, y las del modo protegido, el coprocesador y las MMX.
- FreeDOS, Freedoom y los demás programas de la noche, igual que antes.
- **Sin comprobar**: los MHz que enseñará el T480s.

## Archivos protegidos

No toca ninguno.
