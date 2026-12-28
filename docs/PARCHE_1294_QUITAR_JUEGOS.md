# Parche 1294: quitar juegos de la lista de SOMA PC

<!-- SOMA_1294_QUITAR_JUEGOS -->

Va encima del 1293. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Que hay

Lo pidio el autor: en la lista de juegos solo se podia annadir. Ahora cada fila tiene una papelera, que pregunta:

- **Borrarlo de C:**: se borra su carpeta, con las partidas guardadas. No se puede deshacer, y el aviso lo dice.
- **Solo quitarlo**: deja de salir, pero sigue en C:. Abajo aparece «Mostrar el quitado» (o «Mostrar los N quitados»).

En la Terminal: `abrir somapc quita NOMBRE`, `abrir somapc borra NOMBRE` (sin preguntar) y `abrir somapc muestra`.

Mientras se borra no se puede encender, como al annadir. Lo quitado se guarda en `/etc/somapc_juegos.conf`, con un guion al final de su linea.

## Pruebas

`test_pc_juegos_1211` y `test_pc_app_1203` (el cuadro, cancelar, quitar, volver a ver y borrar) y `tests/prueba_somapc_juegos_1211.py`, que borra uno de dos juegos en un C: de verdad y comprueba que el otro sigue.

## Archivos protegidos

No toca ninguno.
