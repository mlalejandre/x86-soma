# Parche 374: pruebas rápidas, límite de tiempo del motor matemático y aarch64 al día

## `make test-rapido`: la batería entera en paralelo y con caché

`tools/pruebas_rapidas.py` saca de `make -n test` la lista de pasos de la batería y los agrupa: los pasos que comparten un
binario de `build/tests/` (compilar y después ejecutar, varias pruebas sobre el mismo programa) van juntos y en orden; los grupos
independientes se reparten entre hilos (`-j N`, por defecto uno por núcleo). Un grupo se para en su primer paso que falla y su
registro queda en `build/tests/rapidas/NNN_nombre.log`. Al final, los grupos que han fallado se repiten **solos**: solo se
cuenta como fallo lo que vuelve a fallar sin otras pruebas compitiendo por la CPU («fallos de verdad»).

`tools/cc_cache.py` envuelve al compilador del anfitrión (`cc`/`gcc`) solo para las pruebas que enlazan un ejecutable en
`build/tests/`: la clave es la orden entera y el compilador; las dependencias se sacan con `-MM` (más los `-include` y los
archivos de `.incbin`) y se guarda el hash de cada una. Si ninguna ha cambiado, el ejecutable sale de la caché
(`build/tests/.cc_cache/`) sin compilar. `SOMA_SIN_CACHE=1` o `--sin-cache` la desactivan.

```
make test-rapido                 # todo, un hilo por núcleo
make test-rapido RAPIDO="-j 4 --filtro mate"
python3 tools/pruebas_rapidas.py --lista
```

`make test` sigue igual (en serie y sin caché): es la referencia.

## El motor matemático ya no se puede quedar colgado

- **Límite de tiempo** (`mate_limite_ms`, 20 s por defecto; 0 = sin límite): los bucles largos del motor (simplificación,
  evaluación, MCD, potencias, raíces enteras, Durand–Kerner, ρ de Pollard, las series de alta precisión, la exponenciación
  modular) miran el reloj cada 1024 vueltas y, si se pasa, el cálculo se corta con «el cálculo tarda demasiado (más de N s):
  prueba con algo más sencillo o aprox(...)». La sesión, las variables y la memoria del motor quedan bien para el siguiente.
- **Enteros enormes**: `factorial` usa un árbol de productos (antes, un producto por paso: `20000!` agotaba la memoria),
  `comb` igual, `fib` el doblado rápido (`fib(1000000)` al momento). Si el resultado no cabe en pantalla ya no se imprime a medias:
  «el resultado es un entero de 77338 cifras: demasiado largo para mostrarlo entero (aproximadamente 1.819206320230345e+77337)».
  Se puede seguir operando con él: `factorial(400)/factorial(398) = 159600`, `fib(1000000) mod 1000000007`.
- Prueba nueva `test_mate_tiempo_374` (con ASan).

## aarch64 (QEMU virt) al día

Los parches 364–373 no se habían compilado en aarch64. Ahora la imagen compila (también la de la Raspberry Pi 5) y arranca, y se
han corregido tres fallos que solo se veían allí:

- **La imagen del núcleo pisaba el heap.** Con las fuentes, el motor matemático y las aplicaciones nuevas, la imagen ocupa ya más de
  23 MiB y desde `0x40080000` se metía en el heap, que empezaba en `0x41000000`: el primer archivo que se escribía en el VFS caía
  sobre las variables del framebuffer y abrir cualquier ventana sin pantalla acababa en pánico. Mapa nuevo de QEMU virt: núcleo
  hasta `0x42000000`, heap `0x42000000` (64 MiB), pilas de hilos `0x46000000` (512 ranuras de 64 KiB), marcos desde `0x48000000`.
  El enlazador lo comprueba (`ASSERT` en `linker_aarch64.ld`): si la imagen vuelve a crecer tanto, no compila y dice qué cambiar.
- **Órdenes mudas en la consola serie.** `calc`, `vpn`, `ssh`, `megadrive`, `hoja`… dejan su respuesta en el búfer, que la
  terminal gráfica y el agente muestran, pero la consola serie no lo imprimía. Ahora, si la orden no ha escrito nada por su
  cuenta, se imprime su búfer.
- La agenda (preguntar a la IA) y la hoja (carpeta de las hojas, `acceso.h`) no compilaban en aarch64.

`make test-aarch64` (`tools/prueba_aarch64.py`) compila la imagen si hace falta, la arranca y le escribe 21 órdenes por la consola
serie: el motor (`2^100`, primitivas, ecuaciones, EDO, 30 cifras de π, factorizar `2^67-1`, `20000!`, determinantes, variables),
VPN, SSH, Mega Drive, la hoja y abrir sus ventanas sin pantalla (deben decirlo, no caer). Sin compilador cruzado o sin
`qemu-system-aarch64` se omite.
