# Parche 757: la CI del Mac deja de romperse por sorpresa

Marcador: `SOMA_757_CI_MAC_ENLAZA`.

## Qué fallaba

Tras el 756, «Pruebas en host (macos-26)» seguía en rojo, ahora al enlazar `test_tcp_reap`:

    Undefined symbols for architecture arm64:
      "_cf_bloqueado_cerrado", "_cf_permite", "_cf_sigilo", referenced from: _tcp_input, _icmp_input

`src/net/ip.c` y `src/net/tcp.c` llaman al cortafuegos (611) a través de símbolos débiles (`#pragma weak cf_permite`...), para
que las pruebas de red enlacen sin `cortafuegos.c`. En Linux un símbolo débil sin definir vale 0; el enlazador de macOS no lo
acepta. No era una prueba: eran **seis** (`test_tcp_reap`, `test_tcp_send`, `test_tcp_rx`, `test_tcp_446`, `test_arp_191` y
`fuzz_net`), que habrían ido saliendo de una en una.

El fondo del problema: la CI del Mac se para en el primer error, así que cada arreglo destapaba el siguiente; y la herramienta
que había para verlo desde Linux (`make comprueba-mac`, 650) solo **compilaba** cada archivo para macOS, no enlazaba, de modo
que los fallos del enlazador no se veían hasta GitHub. Además tarda una hora y no se pasaba en cada parche.

## El arreglo

- `tests/stubs_cf_off.c`: un cortafuegos de mentira (todo permitido, sin sigilo: lo mismo que hacían `ip.c` y `tcp.c` con los
  símbolos sin definir). Lo incluyen `tests/stubs_netif.c` (cinco de las pruebas) y `tests/test_arp_191.c`. El código de SOMA
  no cambia.

## Para que no vuelva a pasar

- **`tools/mac_check.py`** (`make mac-check`). Saca de `make -n test STRICT=1`, como si fuera el Mac de GitHub (Darwin arm64),
  todas las órdenes del compilador de las pruebas (361) y las **compila y enlaza** para macOS con zig
  (`zig cc -target aarch64-macos`: las cabeceras de macOS y un enlazador Mach-O), sin ejecutar las pruebas. Da todos los fallos
  de una vez, no el primero.
  - Entiende las recetas: una orden dentro de `if ...; else echo "...: SE OMITE"; fi` puede fallar (el Mac la omite diciéndolo),
    y la rama `if [ "$(HOST_MACHINE)" = x86_64 ]` no se mira (en el Mac no se ejecuta).
  - Guarda lo comprobado en `build/mac_check/` por orden y por el contenido de cada archivo que la orden incluye: la primera vez
    tarda unos 10 minutos; después, segundos, y solo repite lo que el parche cambia.
  - Salida 0 = `mac_check: TODO BIEN`; 1 = hay órdenes que harían fallar la CI del Mac (las lista con su error); 2 = no se ha
    podido comprobar (falta zig), que no es un aprobado.
  - `--guiones` ejecuta además los guiones de las pruebas que compilan por su cuenta (`HOST_CC=... python3 tests/x.py`) con el
    compilador espía. `--solo texto` mira solo las órdenes que lo nombren.
- **`tools/github_check.py`** (obligatorio en cada parche) lo pasa lo primero; `--completo` lo pasa con `--guiones`. Sin zig,
  el resultado es «incompleto» (salida 2). `tools/prepara_sesion.sh` instala zig y comprueba que está.
- **`publicar.py`**, en el Mac del autor, pasa antes de subir `tools/mac_check.py --nativo`: las mismas órdenes con el `cc` del
  propio Mac (Apple clang y el enlazador de verdad). Si alguna falla, no sube y dice qué pasarle a Claude; `--sin-mac` lo salta.
  Si no hay `cc` o la comprobación no puede hacerse, avisa y sigue.
- `make comprueba-mac` (el compilador espía `tools/ci_mac/maccc.py`) ahora también enlaza; lo común está en
  `tools/ci_mac/zigmac.py`.
- `CLAUDE.md`: `mac_check.py` en la lista de lo que se comprueba antes de entregar un parche que toque pruebas o el Makefile.

Lo que zig no puede saber: los símbolos de los sanitizadores (se enlaza sin ASan; en el Mac sí están) se dan por buenos. Y no
ejecuta nada: un fallo al ejecutar una prueba en el Mac solo lo ven `make comprueba-arm` (AArch64 con qemu) y GitHub.

## Pruebas

- `tests/test_mac_check_757.py` (en `make test`): cómo se sacan las órdenes de una receta (if/then/else, guardas por máquina,
  redirecciones, C++, comillas), qué opciones no valen en el Mac y, si hay zig, tres casos de verdad: un símbolo débil sin
  definir no enlaza para macOS (y solo compilando sí pasaba: por eso no se veía), con su definición enlaza, y `sprintf` con
  `-Werror` falla.
- `python3 tools/mac_check.py` sobre `main` antes del parche: las seis pruebas de red, con el mismo error que GitHub. Después:
  `TODO BIEN`. Volviendo a poner el `sprintf` del 394 o quitando el cortafuegos de mentira, los señala en 4 segundos.
- Las seis pruebas de red siguen pasando en Linux.
