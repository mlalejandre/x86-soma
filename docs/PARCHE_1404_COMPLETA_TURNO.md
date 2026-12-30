# Parche 1404: guardar o pausar a pantalla completa no congela SOMA

<!-- SOMA_1404_COMPLETA_TURNO -->

Va encima del 1403, pero no depende de los de Neo Geo. El fallo es de antes: se repite igual en la versión 1300 y en la 1309.

## Qué pasaba

Con un juego de cualquier consola a pantalla completa, SOMA podía quedarse congelado al darle una orden al juego: guardar, cargar, pausar o
abrir otro.

El bucle de la pantalla completa (`src/ui/gui_md_completa.c`) espera al retrazado del monitor después de pintar. Esa espera vuelve en el acto
si el monitor ya está en el retrazado, o si el equipo no deja leerlo. Con una orden pendiente hay algo que pintar en cada vuelta, así que el
bucle no cedía nunca el turno, y el hilo que tenía que atender la orden no llegaba a correr.

## Qué cambia

Después de esperar al retrazado se cede el turno, o se duerme 1 ms si no se pudo esperar.

## Pruebas

- `tests/prueba_consolas_577.py`, caso `md`, en QEMU: de 13 a 20 de 22, sin avisos del vigilante. Los dos que quedan son de la prueba, y fallaban
  igual antes: sin disco de usuario, el Deconstructor escribe en `/tmp`, que admite 256 archivos.
- `tests/test_consolas_931.py` comprueba que el bucle cede el turno.
- Sin probar en un equipo real.
