# Parche 889 — El Deconstructor saca todos los gráficos de la Mega Drive, también los comprimidos (Nemesis y Kosinski)

<!-- SOMA_889_DECO_MD_COMPRIMIDOS -->

Segundo de la serie que empezó en el 887, después de toda la música. Antes, el Deconstructor solo sacaba de la ROM los gráficos
**sin comprimir**: los tiles vistos en pantalla que estaban tal cual en la ROM y las zonas con forma de tiles. La mayoría de los
juegos de Mega Drive guardan los gráficos comprimidos. Sonic, por ejemplo, guarda casi todos con **Nemesis**, y otros juegos usan
**Kosinski**. Esos gráficos solo aparecían si se veían al jugar, y como `tiles/no_en_rom.png`: sin saber de dónde salían y sin
poder editarlos.

## Qué hace

1. **Busca los comprimidos por toda la ROM.** En cada dirección par que no sea código (ni tablas de saltos, ni otro trozo), se
   intenta descomprimir con Nemesis y con Kosinski. Un trozo vale si:
   - sale entero, con una tabla de códigos sin solapes (Nemesis) o sin copiar de antes del principio (Kosinski);
   - ocupa menos que lo que da;
   - y lo que da tiene **forma de tiles**, con la misma prueba que ya usaban los «parece gráficos» (776).

   Una tabla de números comprimida con Kosinski, por ejemplo, no sale como gráfico.
2. **Cada uno sale descomprimido**, en `tiles/nem_XXXXXX.png` o `tiles/kos_XXXXXX.png` (XXXXXX es dónde está en la ROM). Va en
   16 grises, como los demás tiles. Los bytes de verdad, todos seguidos, van en `tiles/comprimidos.bin`.
3. **El código los incluye** con `incpng "tiles/nem_XXXXXX.png", nemesis, bytes, tiles, desde` (o `kosinski`). Al volver a montar
   la ROM:
   - si el dibujo es el mismo que dan los bytes de `comprimidos.bin`, van esos bytes, y la ROM sale idéntica;
   - si se ha editado, se vuelve a comprimir. Tiene que caber en los bytes que tenía; lo que sobra va a cero, porque el juego no
     lo lee. Si no cabe, el error lo dice: «el dibujo nuevo comprimido ocupa N bytes y solo caben M».
4. **Los tiles vistos al jugar que salen de un comprimido ya no «faltan».** `juego.txt` dice cuántos son. `no_en_rom.png` se queda
   solo con los que no están en ninguna parte conocida.
5. **Las tablas de la VRAM no cuentan como tiles vistos.** Son los mapas de los planos A y B, el de la ventana si se ve, la tabla
   de sprites y la del scroll horizontal. Antes, al mirar toda la VRAM, se colaban como tiles en `no_en_rom.png`.
6. **Un trozo que pasa de un archivo de código al siguiente** (cada uno es de 64 KB) ya no se escribe dos veces. El archivo
   siguiente empieza donde acaba el trozo. Antes se volvían a poner sus bytes como datos y el ensamblador decía «este byte de la
   ROM ya lo escribió otro trozo». Entonces el Deconstructor se rendía y lo ponía todo como datos: sin instrucciones ni gráficos.
   Pasaba también con los tiles sin comprimir.

En `juego.txt`: «comprimidos: N con Nemesis y M con Kosinski, T tiles (están en la cuenta de arriba); V de los vistos salen de
ahí». `LEEME.txt` lo explica.

## Los formatos

- **Nemesis.**
  - Una palabra: el bit 15 dice si cada fila va en XOR con la anterior; el resto, cuántos tiles.
  - Una tabla de códigos de hasta 8 bits: `0x80|color`, luego `(veces-1)<<4|largo` y el código; `0xFF` al final.
  - Los bits: cada código da «veces» píxeles seguidos del mismo color. `111111` + 7 bits para lo que no está en la tabla.
  - El compresor prueba las dos formas (con y sin XOR) y se queda con la más corta. La tabla es un Huffman de longitudes
    limitadas a 8 bits que deja libre el prefijo `111111`.
- **Kosinski.** Un LZ con banderas de 16 bits, la de abajo primero. La palabra de banderas siguiente se lee nada más gastar la
  última, antes de los bytes de esa orden.
  - `1`: un byte tal cual.
  - `00` + 2 bits + un byte: de 2 a 5 bytes, de hasta 256 atrás.
  - `01` + 2 bytes: de 3 a 9 bytes, de hasta 8 KB atrás; o, con un tercer byte, `0` = fin, `1` = nada y `n` = n+1 bytes.
  - El compresor busca el camino más corto en bits (programación dinámica de atrás adelante).

Los dos van en `deco_md.c` (`md_nem_lee/hace`, `md_kos_lee/hace`) y los usa también el ensamblador de `deco.c`.

## Comprobado

**Con los archivos de verdad de Sonic 1.** Se usaron los gráficos del desensamblado público de Sonic Retro, solo como datos para
probar; no están en el repositorio.
- Los 157 archivos Nemesis se descomprimen y gastan **exactamente** su tamaño.
- Los 9 Kosinski acaban en su marca de fin, en el relleno a 16 bytes.
- Vueltos a comprimir con los compresores de SOMA, dan lo mismo y ocupan:
  - Nemesis: 178 547 bytes en total, frente a 178 828 los de Sega;
  - Kosinski: entre un 3 y un 6 % menos que los de Sega.

  Así que un dibujo editado con un parecido nivel de detalle cabe donde estaba.

**Velocidad.** Buscar en 4 MB de datos de verdad (todas las direcciones pares) lleva 0,02 s.

**`test_deco_889`** (nuevo, en `make test`). Es un cartucho de prueba con:
- dos Nemesis, uno de ellos con XOR;
- un Kosinski que el juego descomprime con su propio descompresor de 68000 y pone en pantalla;
- una tabla de números con Kosinski.

Comprueba que:
- salen los tres dibujos, iguales al de verdad, y la tabla no;
- los 64 tiles vistos salen del Kosinski, y no queda `no_en_rom.png`;
- la carpeta da la misma ROM;
- con un dibujo de cada formato editado, se vuelven a comprimir, la ROM nueva los trae y todo lo demás queda igual;
- un dibujo de ruido da el error de que no cabe.

El primer Nemesis de la prueba empieza al final de los primeros 64 KB y acaba en los siguientes. Sin el arreglo del punto 6
fallan 12 de las 22 comprobaciones.

`test_deco_734`, `test_deco_776` y `test_deco_887` siguen bien.

## Además: `tools/datos.py` en macOS

`sudo python3 tools/datos.py /dev/rdisk4 listar` decía «no parece un disco (0 bytes)». En macOS, `/dev/rdiskN` no dice su tamaño
al buscar el final; ahora se le pregunta a `diskutil info -plist`, como ya hacía el grabador.

## Además: el servidor web espera al disco

Con el 888, el informe del T480s dijo quién pedía un archivo antes de tener el disco: «hilo httpd». El hilo del servidor web
esperaba 1,5 s y leía `/etc/httpd.conf`, pero en el portátil el pendrive tarda más (la etapa del disco duró 2,4 s). El 888 ya
impide que eso pise nada; ahora además `httpd` espera a que acabe la etapa del disco (`vfs_disco_pendiente`, como mucho 30 s), y
así lee su configuración de verdad.

## Lo que queda

- Los fondos y niveles (el tercer paso de la serie): los mapas de Enigma (Sonic los usa para los bloques de 16×16 y las pantallas
  de título) y los bloques de 256×256 con Kosinski, que ya se descomprimen pero aún no se dibujan.
- Otros formatos menos comunes (Kosinski por módulos de Sonic 3, Comper, Saxman…).
- Los PNG de los comprimidos van en grises, como los demás tiles. No se sabe con qué paleta se pintan si no se ven al jugar.
