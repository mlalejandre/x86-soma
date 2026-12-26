# Parche 1208: SOMA PC, el modo protegido del procesador

<!-- SOMA_1208_PC_PROTEGIDO -->

Va encima del 1207. El plan está en [SOMA_PC.md](SOMA_PC.md). Abre la fase 3 (Doom).

## Qué hace

- El procesador ya entiende el **modo protegido** del 286 y el 386: descriptores (GDT, LDT, IDT), los cuatro anillos, puertas de llamada, interrupción y tarea, cambio de tareas, **paginación**, **modo virtual 8086** y el mapa de
  permisos de los puertos. Es lo que necesitan DOS/4GW, EMM386 y Windows.
- Con el procesador de 486, la protección de escritura del sistema; con el Pentium, las páginas de 4 MB.
- **Todavía no se nota en la ventana**: el perfil que se enciende sigue siendo el Classic (8086, 640 KB). El de 386 con 4 MB llega en el siguiente parche.

## Cómo funciona

- `src/apps/pc_cpu_prot.inc`. Cada salto, llamada o interrupción comprueba y escribe todo antes de cambiar nada: si falta, la instrucción no ha empezado, como en el de verdad.
- Cada segmento lleva apuntado cuánto se puede leer y escribir en él sin mirar más, y la memoria tiene una caché de páginas para el sistema y otra para el anillo 3. En una medida simple, el procesador va un 4 % más despacio que antes.

## Comprobado

- **test386** (barotto/test386.asm, GPL; no está en el repositorio): se pasa entero, con la ROM de 64 y la de 128 KB, y sus **44.926 líneas de resultados son iguales a las de referencia**. Comprueba el cambio de anillo, el modo
  virtual 8086, las tareas y las faltas de página.
- Las 1.758.700 capturas de un 386 real en modo real siguen dando lo mismo que en el 1201 (143 distintas, las conocidas).
- `tests/test_pc_prot_1208.c`, en `make test`: un programa propio con cada pieza, y el mismo programa estropeado al azar, sin salirse de la memoria.
- **Sin probar**: ningún extensor de DOS (DOS/4GW, EMM386, HIMEM) ni juego.

## Lo que falta

- Las banderas que Intel deja sin definir (el acarreo auxiliar de los desplazamientos y parecidas) no se copian todas.
- El coprocesador matemático (fase 4).

## Archivos protegidos

No toca ninguno.
