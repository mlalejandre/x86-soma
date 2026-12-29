# Parche 1296: dos pruebas que habrían salido en rojo en GitHub

<!-- SOMA_1296_GITHUB_VERDE -->

Va encima del 1295. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué pasaba

Al pasar todas las pruebas del proyecto antes de publicar, y no solo las de SOMA PC y SOMA MAC, han fallado dos:

- `test_mdapp_372` no enlazaba desde el 1276: la ventana de Mega Drive llama a `teclas_f_emula` y la prueba no la tenía. **Ese parche ya está publicado**, así que esa comprobación de GitHub debe de estar en rojo desde entonces. SOMA no tenía ningún fallo.
- `test_srcfs_pack.py`: con las fichas del 1293, `core/mem.c` se quedaba fuera del respaldo de las fuentes en el disco. El módulo de arranque las lleva siempre todas, así que tampoco se notaba en SOMA.

## Qué cambia

- La prueba de Mega Drive lleva su `teclas_f_emula` de mentira.
- Las fuentes de SOMA MAC, el Lisa, los Apple y las fichas ceden sitio antes en ese respaldo, como ya hacían las de SOMA PC y el Observatorio.
- `tools/entrega.py verifica` pasa `make ci-rapido`, que son todas las pruebas del proyecto.

No cambia nada de lo que se ve en SOMA.

## Archivos protegidos

No toca ninguno.
