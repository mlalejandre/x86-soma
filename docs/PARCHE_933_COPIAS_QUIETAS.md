# Parche 933: github_check ya no recompila todo en cada ejecución (SOMA_933_COPIAS_QUIETAS)

De «acelerar las comprobaciones». `tools/github_check.py` compila con tres compiladores (el del sistema, gcc 15 y gcc 12), cada
uno en su copia del árbol (`/tmp/soma-ghc/<nombre>`) que `sincroniza()` pone al día. Con el mismo contenido y otra fecha, la
copia recibía la fecha del árbol: tras un clon nuevo, un cambio de rama, un `git stash` o deshacer un rebase, todo el árbol tiene
fecha nueva, la copia quedaba más nueva que sus objetos y `make` recompilaba entero en cada compilador (unos 6,5 min cada uno) sin que hubiera cambiado nada.

## Los dos cambios

**1. Las opciones de compilación, iguales en todos los pasos (lo que más pesaba).** El Makefile guarda las opciones del núcleo
en `build/<arch>/.cflags` y, si cambian, recompila todo (328). Ese archivo se reescribe **al leerse el Makefile**, sea cual sea
el objetivo. Los pasos `size-check` y `boot-smoke` se llamaban sin `WERROR=1`, así que cambiaban las opciones guardadas y la
vez siguiente cada compilador recompilaba x86_64 y aarch64 enteros: unos 26 de los ~40 minutos, **en cada ejecución**, aunque
no hubiera cambiado nada. Ahora todos los pasos llevan `WERROR=1`. No se ha quitado `-Werror` de la comparación: un objeto
compilado sin él podría esconder un aviso a la compilación siguiente.

Medido (solo el compilador del sistema, sin cambios entre dos ejecuciones): x86_64 de 101-107 s a 4 s, aarch64 de 152-170 s a
3 s.

**1b. Lo mismo fuera de github_check.** `make test`, `make test-rapido` y `make ci` solo compilan las pruebas del anfitrión (en
`build/tests/`, con sus propias opciones), pero al leer el Makefile reescribían `.cflags` sin `-Werror`, y el `make WERROR=1`
siguiente recompilaba el núcleo entero. Ahora, si todo lo pedido es uno de esos tres, no se apuntan; los `make` que lanza
`make test` por dentro (`pruebas-lcm`, `pruebas-discos`, `fuzz-archivos`...) lo heredan por el entorno (`SOMA_SOLO_ANFITRION`),
y ninguno compila objetos del núcleo. `make ci-nucleo` lleva `WERROR=1` en todos sus pasos, y `CLAUDE.md` lo pone así en la
lista de arranques en QEMU. Medido: `make WERROR=1` después de `make test`, de unos 2 min a 5 s.

**2. Las copias, por contenido.**

- Si el contenido es el mismo, la fecha de la copia no se toca. Es correcto: su objeto se hizo con ese mismo contenido. La vez
  siguiente se vuelve a comparar el contenido (leer el árbol cuesta segundos; recompilar, minutos).
- Lo que cambia se copia como antes y queda más nuevo que sus objetos (se recompila); lo nuevo se copia; lo borrado se borra.

En tu copia de siempre, aplicando parches con `git am` (solo cambian de fecha los archivos que tocan), ya se compilaba solo lo
necesario; esto cubre los demás casos. La otra parte lenta, `mac_check` (15 min la primera vez), ya guarda lo comprobado en
`build/mac_check/` y luego tarda 1-2 min.

## Prueba

`tests/test_copias_933.py`: en un repositorio de usar y tirar, un archivo igual con fecha nueva no cambia de fecha en la copia
(sigue siendo más viejo que su objeto), uno cambiado sí y queda más nuevo, lo nuevo llega y lo borrado se va, sin tocar `build/`.
Sin el cambio fallan 5 de las 11 comprobaciones. Además comprueba que todos los pasos de `make` de github_check y de `ci-nucleo` llevan
`WERROR=1`, y que las pruebas del anfitrión no apuntan las opciones.
