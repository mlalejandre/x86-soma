# Parche 1278: Windows de 16 bits, casi el doble de rápido

<!-- SOMA_1278_VENTANAS -->

Va encima del 1277. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué pasaba

El 1269 aceleró los juegos de 32 bits. Pero Windows 3.1, y una buena parte de Windows 95, son programas de 16 bits, y se comportan de otra manera: cargan un segmento o hacen una llamada lejana cada cuatro o cinco instrucciones. Con ese código el emulador se quedaba en la mitad de lo que pide un Pentium MMX a 200 MHz, y por eso bajaban los MHz.

## Qué cambia

Medido en el equipo de desarrollo, en millones de instrucciones por segundo:

| Código | Antes | Ahora |
|---|---|---|
| De ventanas, 16 bits en modo protegido | 104 | 183 |
| Llamadas al sistema (del anillo 3 al 0 y vuelta) | 43 | 53 |
| Juegos de 32 bits | igual | igual |

## Cómo

- **Los segmentos.** Cargar uno obliga a leer su descriptor y comprobar una docena de cosas. Casi siempre son los mismos, así que se guarda el resultado de los 64 últimos. Los ocho bytes del descriptor se leen siempre: si el programa los cambia, se comprueba todo otra vez.
- **Los prefijos.** Una instrucción con prefijo de segmento o de tamaño (una de cada diez en estos programas) ya no sale del bucle rápido.
- También están ya en él las llamadas lejanas, `LES`, `LDS`, `PUSH` y `POP` de segmentos, multiplicaciones, divisiones, desplazamientos por `CL`, cadenas sueltas, bucles y puertos.

## Cómo está hecho

- `dc_mira` y `dc_pon` (`src/apps/pc_cpu_prot.inc`).
- `src/apps/pc_cpu_rap_op.inc`: las instrucciones, que `pc_cpu_rap.inc` incluye en el bucle y en las cuatro versiones de una sola instrucción tras un prefijo.

## Comprobado

- `test_pc_ventanas_1278`: el camino rápido y el de siempre corren lo mismo a la vez, con código al azar de este tipo, en modo real y protegido, anillos 0 y 3, con tabla local y con páginas, cambiando los descriptores entre un trozo y el siguiente. Se comprobó que detecta seis fallos puestos a propósito.
- FreeGEOS, SEAL, Freedoom, GEM, ReactOS y NetBSD acaban con la misma imagen, punto por punto, que con la versión anterior.
- **Sin comprobar**: Windows 3.1 y 95, que pone el autor.

## Archivos protegidos

No toca ninguno.
