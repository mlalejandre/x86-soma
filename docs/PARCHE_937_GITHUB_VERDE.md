# Parche 937: las pruebas del anfitrión de GitHub, otra vez en verde

<!-- SOMA_937_GITHUB_VERDE -->

Desde el parche 863 (17 de diciembre) todas las ejecuciones de GitHub Actions salían en rojo. Compilar y arrancar (x86_64 y
aarch64) y el contenedor Debian iban bien, así que el sistema funcionaba; lo que fallaba eran las **pruebas del anfitrión**
(`make ci`), en Ubuntu y en el Mac. Con los registros de GitHub delante salieron tres causas distintas. La 935 y la 936 no
dieron veredicto: GitHub no consiguió un Mac («The job was not acquired by Runner») y el flujo acabó con «Internal server
error».

## Qué fallaba

| Dónde | Prueba | Causa | Estado |
|---|---|---|---|
| Ubuntu 24.04 (hasta el 926) | `test_stubs_fb_916` | El 926 metió `tests/stubs_selector.c` en medio de 16 líneas del Makefile, la cuenta de pruebas bajó de 28 a 13 y la prueba salía con error **escribiendo «0 fallos»** | Arreglado en el 927. Ahora además dice qué mínimo no alcanza |
| Mac (macos-26) | `test_arc_460.py` | «FALLO: 7z prueba nuestro AES»: el `7z` del Mac no entiende la contraseña `Clave ñ 123` del ZIP con AES que crea el Compresor. Con el 7-Zip 23.01 de Linux el mismo archivo pasa en cualquier configuración regional: el cifrado es correcto y lo distinto es cómo convierte la «ñ» ese `7z` | Este parche |
| Ubuntu nuevo, gcc 15 («Aviso: compilador nuevo») | `test_ayuda_maquina_294` | `src/ui/gui_ayuda.c` llama a `fb_damage`; la prueba incluye el `.c` con sus propias declaraciones y le faltaba esa. gcc 13 solo avisa (y la prueba compila con `-w`); gcc 15 da error | Este parche |

## Qué cambia

- **`test_arc_460.py`**: 7-Zip tiene que leer siempre un ZIP con AES y clave ASCII (`Clave n 123`). La clave con «ñ» se le pasa
  con un entorno UTF-8 (`C.UTF-8` en Linux, `en_US.UTF-8` en el Mac). En Linux sigue siendo obligatoria. En el Mac, si aun así
  falla, sale un `AVISO`: es cosa de ese `7z`, y el cifrado ya queda comprobado con la clave ASCII y, en Linux, con la «ñ».
- **`test_ayuda_maquina_294.c`**: declara `fb_damage` (la definición está en `tests/stubs_fb_nada.c`).
- **`test_stubs_fb_916.py`**: si no llega a 8 funciones o a 28 pruebas, lo dice con un `FALLO:` y lo cuenta.
- **`tools/pruebas_sintaxis.py`** (nuevo): compila con `-fsyntax-only` cada orden de compilación en C de `make test STRICT=1`
  con el gcc del PATH (414 órdenes, menos de un minuto). **`tools/github_check.py` lo pasa con gcc 15 en cada parche.** Antes,
  lo que solo rompe gcc 15 en las pruebas aparecía en GitHub a las dos horas, porque la comprobación rápida no pasa `make ci`
  con gcc 15 (solo `--completo`).

## Comprobado

- `make ci` entero aquí (Ubuntu 24.04, gcc 13, como el Ubuntu de GitHub), repartido entre dos pasadas: los 536 grupos en verde.
- `test_arc_460.py` con 7-Zip 23.01 instalado, con la configuración regional normal y con `LC_ALL=C`: 265 comprobaciones, 0 fallos.
- `test_ayuda_maquina_294` con gcc 15.2 y con gcc 13: 65/65.
- `pruebas_sintaxis.py` con gcc 15.2: 414 órdenes, 0 con error (antes del arreglo, 1: esta).
- `test_github_verde_937`: 15 comprobaciones.

## Lo que no se ha podido comprobar

- El Mac de verdad: aquí no hay macOS. Lo del Mac se sabrá en la siguiente ejecución de GitHub. Si el `7z` del Mac acepta la
  clave en UTF-8, pasa sin aviso; si no, pasa con el aviso.
- Las pruebas de `make ci` que compilan desde Python (`HOST_CC` dentro del guion) no entran en `pruebas_sintaxis.py`. Con gcc 15
  las sigue cubriendo `github_check --completo`.
