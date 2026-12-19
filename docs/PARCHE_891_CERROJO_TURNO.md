# Parche 891 — El cerrojo pasa el turno: el escritorio no se queda esperando a la búsqueda de ROM

<!-- SOMA_891_CERROJO_TURNO -->

Primero de la serie que hace usable SOMA mientras se buscan las ROM (unas 15.000 en el pendrive del autor). En el ThinkPad,
durante una búsqueda, `escritorio latencia` dio una vuelta de **19 s**, y `planificador usb cuentas` (890) explicó por qué:

- el escritorio (`kernel_main`) esperó el cerrojo de las unidades **17,7 s** seguidos;
- pero la búsqueda (`roms`) nunca lo tuvo más de 1,4 s seguidos.

## Qué pasaba

`kmutex_unlock` dejaba el cerrojo **libre**. El que esperaba estaba dormido (duerme 1 ms entre intento e intento), y quien
acababa de soltarlo seguía en la CPU y lo volvía a coger al instante, en la siguiente lectura. La búsqueda toma y suelta el
cerrojo de las unidades una y otra vez, así que el escritorio casi nunca llegaba a tiempo: perdía la carrera durante segundos.

## El arreglo

Al soltar un cerrojo, si alguien espera, **pasa a ese hilo sin quedar libre**. El que lo soltó, si lo quiere otra vez, se pone
a la cola.

A quién se le pasa:

1. A quien lleva más de 200 ms esperando (`KMUTEX_TURNO_MAX_MS`): pasa delante de todos, y así nadie se queda sin turno.
2. Si no, al de más prioridad (el escritorio y la entrada antes que lo normal, y lo normal antes que el fondo).
3. Entre iguales, al que llegó antes.

Solo se pasa a quien está de verdad esperando dentro de `kmutex_lock`. Si una espera se apuntó a mano (`kmutex_wait_register`,
para las pruebas o para detectar interbloqueos), el cerrojo queda libre como antes. Con un plazo (`kmutex_lock_timeout`), si el
cerrojo ya se le pasó, lo coge aunque el plazo acabe en ese momento.

Vale para todos los cerrojos del núcleo, no solo para los del pendrive. `planificador usb cuentas` dice cuántas veces pasó un
cerrojo al que esperaba (desde el arranque) y cuántas de esas a un hilo interactivo.

## Medido (QEMU, `tests/prueba_lectura_usb_890.py`, 3.000 ROM)

| | 890 | 891 |
|---|---|---|
| hilo interactivo que toca Mi unidad cada 100 ms: media | 290 ms | **45 ms** |
| … lo que más esperó | 553 ms | **228 ms** |

Lo que más esperó ya es lo que la búsqueda tiene el cerrojo en una sola operación (263 ms en QEMU, hasta 1,4 s en el
ThinkPad), porque ahora espera como mucho a la que está en marcha. Bajar eso es el siguiente parche: leer las carpetas a trozos y
guardarlas en memoria.

(Esta medida se hizo con otra compilación en marcha en la misma máquina: los tiempos absolutos son peores que los del 890.)

## Pruebas

`test_mutex` (en `make test`) comprueba, con el planificador de verdad:

- quien espera recibe el cerrojo al soltarse, y quien lo soltó ya no puede cogerlo (`trylock` falla);
- con dos esperando, el interactivo primero, aunque llegara después, y luego el de fondo;
- quien lleva más de 200 ms pasa delante del interactivo;
- una espera apuntada a mano no recibe el cerrojo.

Sin el traspaso fallan 7 de las 111 comprobaciones.
