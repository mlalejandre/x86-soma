# Parche 1239: todos los cerrojos del núcleo se recuperan

<!-- SOMA_1239_CERROJOS_64 -->

Va encima del 1238. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

Séptimo de la serie de estabilidad.

Cuando un hilo muere con un cerrojo cogido, SOMA lo suelta para que los demás no esperen para siempre. Para eso los lleva apuntados en una lista de 32, y en el núcleo hay ya unos 45. En uso normal se usan unos 15, pero tras muchas horas abriendo aplicaciones, los últimos en estrenarse se quedaban fuera: ni se recuperaban ni salían en la orden `mutex`.

Ahora caben 64 y, si algún día vuelve a faltar sitio, se dice en la consola. Todos son fijos (ninguno vive en memoria que se libere), así que apuntar más no deja nada colgando.

## Pruebas

`test_mutex`: 45 cerrojos de un hilo que muere, y se sueltan los 45. Con el límite de antes, falla.

## Archivos protegidos

Toca `src/core/mutex.c`, con permiso del autor (27/12/2026).
