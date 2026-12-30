# Parche 1421: la ROM de calibración, y desmontar los .neo de MAME

<!-- SOMA_1421_NEOGEO_CALIBRA -->

Va encima del 1420.

## La ROM de calibración

`megadrive neogeo nuevo Calibracion calibra` y `megadrive neogeo juega Calibracion`. Es un cartucho que mide la máquina en la que se ejecuta: lo que tarda en
leer y escribir cada zona, multiplicar, dividir y llamar, las líneas de un cuadro, en qué línea avisa el temporizador y cada cuánto cambian las casillas
animadas. Al lado van los números de SOMA. Con el botón A salen dos páginas para mirar: los 96 sprites por línea y el encogido.

En SOMA todo coincide, porque los números son los suyos. **Falta ejecutarla en una consola.** Allí, lo que salga en rojo es en lo que SOMA se equivoca, y con una
foto se arregla. Para una consola con su BIOS original hace falta el código de seguridad en `datos/seguridad.bin`, como con cualquier otro juego.

SOMA no cuenta los ciclos de espera de cada zona de memoria: por eso leer cualquier sitio da lo mismo. Es lo primero que dirá la consola.

## Lo que ha encontrado ya

- El contador de líneas de `$3C0006` iba ocho líneas atrasado. La primera línea que se ve es la `$110`
  ([Display timing](https://wiki.neogeodev.org/index.php/Display_timing)); en SOMA era la `$108`. Los juegos que cambian algo a mitad de pantalla mirando ese
  contador lo hacían ocho líneas tarde.
- `en_linea()` y `sin_linea()` leían `$3C0006` para no perder la velocidad de las casillas animadas, pero ese registro da otra cosa al leerlo, y la velocidad quedaba
  en cualquier número. Ahora se guarda aparte, y hay `anima_cada(n)`.

## El Deconstructor

Abre también los `.neo` con la ROM P en el orden de bytes de MAME. La carpeta va derecha y al montarla sale el mismo `.neo`, byte a byte.

## Pruebas

- `tests/test_ng_1421.c`: los números de la calibración, dos veces; las 96 barras; y «El faro dormido» desmontado y montado igual, en los dos órdenes.
- `tests/test_deco_787.c`: lo mismo con su juego de prueba.
