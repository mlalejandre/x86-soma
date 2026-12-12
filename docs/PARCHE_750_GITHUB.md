# Parche 750: listo para publicar en GitHub (parches 690 a 749)

<!-- SOMA_750_GITHUB -->

Lo publicado en GitHub (la actualización del 10/12/2026, `2373cc4`) llega hasta el parche 689. Este parche:

- pone al día la documentación y los exportadores con lo que ha entrado después;
- deja comprobado que las verificaciones de GitHub Actions (`.github/workflows/ci.yml`) pasan, con los compiladores de GitHub.

## Lo que entra en esta publicación

| Parches | Qué |
| --- | --- |
| 690-701 | Atari 2600 y Neo Geo (en ring 3), modos de imagen y la Juegoteca |
| 703-716 | SG-1000, ColecoVision, MSX, PC Engine, Game Boy y Color, Atari 7800, WonderSwan, Game Boy Advance, 32X, Lynx, Neo Geo Pocket, Neo Geo CD y Mega-CD; el catálogo completo (714) |
| 717-735 | Fluidez, carpeta de ROM única, juegos libres, iconos, crear juegos de Mega Drive en Python, el jugador, el mando, cajas, sinopsis, el Deconstructor y el gestor de descargas |
| 736, 744 | Amstrad CPC y Commodore 64 |
| 737-743 | Miles de ROM: lista guardada, `.zip`, miniaturas, carpetas enteras, búsqueda poco a poco, C-BIOS y pintado rápido |
| 745-749 | Revisión de Consolas desde el jugador: sin solapes, guía para quien empieza, fluidez y notas |

## Comprobaciones

`python3 tools/github_check.py --completo --clang` es lo que pide `CLAUDE.md` antes de cada publicación. Se ha pasado con:

- el gcc del sistema (13, el de `ubuntu-24.04`);
- gcc 12 (el del contenedor del `Dockerfile`);
- gcc 15 (el de Ubuntu 26.04 y `ubuntu-latest`);
- clang (lo más parecido al Mac).

El resultado está más abajo, en «Resultado».

`make ci-nucleo` (el trabajo kernel-boot de GitHub) ya estaba en verde en cada parche del 740 al 749.

## Lo que fallaba en las comprobaciones y se arregla

`make ci-nucleo` no pasa las pruebas del anfitrión, así que estos fallos no se veían al entregar cada parche:

| Comprobación | Qué pasaba | Arreglo |
| --- | --- | --- |
| `make ci` (`test_srcfs_pack`) | Con las consolas del 690 al 749, x86_64 tiene 1.042 archivos de código. El índice de la región antigua de fuentes del disco admite 1.023 y no puede crecer sin descolocar los discos ya hechos. Desde el 607 esa región es solo la copia para los discos viejos: el módulo de arranque `fuentes.srcfs` no tiene límite y lleva todas las fuentes. | En la región antigua solo pueden quedarse fuera programas de ring 3 (`user/`, los últimos por orden de ruta), nunca código del núcleo, y la prueba lo avisa. La prueba comprueba además que el módulo de arranque de cada arquitectura lleva **todas** las fuentes. |
| `make ci` (`test_hz_inventario_468`) | El 733 añadió el icono DESCARGAS al escritorio, pero no al inventario de aplicaciones. | Se añade a `tests/hz_inventario_468.txt`. |
| `make ci` (`test_hz_catalogo_472`) | La orden equivalente de DESCARGAS lleva argumentos («descargar lista») y la prueba solo aceptaba una palabra: no encontraba la entrada. | La prueba admite argumentos y comprueba que la primera palabra es una orden de la shell. |
| `make ci` con clang (las 12 pruebas del navegador que enlazan con `--unresolved-symbols=ignore-all`) | Con clang en Linux, en un ejecutable PIE ese enlace deja relocaciones PLT de tipo 0 y el cargador no arranca la prueba («unexpected PLT reloc type 0x00»). En GitHub no se veía: Ubuntu usa gcc, y en el Mac el enlazador no conoce la opción y la prueba se omite. | La opción va en la variable `SIN_RESOLVER` del `Makefile`. Con clang añade `-fno-pie -no-pie`; con gcc no cambia nada. |
| `make ci` con clang (`fuzz_mkv_583`) | Un MKV estropeado podía traer una frecuencia de muestreo imposible (−1,3·10³⁰⁸), y pasarla a entero es comportamiento indefinido. El UBSan de clang lo mira; el de gcc, no. | `mkv.h` acepta la frecuencia solo si es razonable, y la duración solo si no desborda. |
| `make ci` con clang (`test_web_js_186`) | clang no define `__SANITIZE_ADDRESS__`. El recorrido conservador de las pilas del recolector de JavaScript (`scan_range`) se compilaba con ASan, y ASan lo paraba como desbordamiento. | `web_js_gc.c` y `mate_expr.h` también lo reconocen por `__has_feature(address_sanitizer)`. |
| `make ci` con clang (`test_web_mutation_147`) | `js_co_available` leía `g_jsco_off`, que algunas pruebas no definen: con el enlace sin resolver, se leía la dirección 0. | La referencia es débil: si no existe, cuenta como «no». |
| `make ci` con clang (`test_web_maquetar_352`) | Tras el salto de un error de sintaxis, `js_parse` leía sus variables locales, que pueden llegar cambiadas en un registro. Con clang y ASan, la línea del error salía como 21264. **Fallo real**, aunque con gcc no se notara. | Lo que se lee tras el salto va por copias `volatile`. La estructura del analizador se pone a cero al empezar. Antes de cada `__builtin_longjmp`, en las pruebas con ASan, se avisa a ASan (`__asan_handle_no_return`). |
| `make ci` con clang (`test_web_js_187`, `test_web_js_188`) | Se sumaba un desplazamiento a un puntero nulo (comportamiento indefinido) y, con los marcos de clang y ASan, 390 llamadas no cabían en la pila de una corrutina. | Sin sumar al puntero nulo. En las pruebas con ASan de clang, la pila de cada corrutina es el doble. |
| Aviso de compilación (`test_c64_744`) | Se comparaba un entero con signo con uno sin signo. | Se convierte antes de comparar. |

Además, `fuzz_web_200` usaba `memcpy` con trozos que podían solaparse; ahora usa `memmove`.

**Pendiente (no afecta a GitHub):** con clang en Linux, `fuzz_js_541` (400 programas) acaba con un fallo interno de ASan, una
cabecera del montón estropeada al liberar. Con gcc y ASan pasa, y valgrind no ve ninguna escritura fuera de sitio. GitHub no lo
ejecuta: en Ubuntu compila con gcc, y en el Mac el enlazador no conoce `--unresolved-symbols` y la prueba se omite. Queda para un
parche propio, el del recolector de JavaScript con ASan de clang. Por eso `github_check --clang` da un fallo: este.

En la máquina de las comprobaciones faltaban `qemu-system-aarch64` y las bibliotecas ASan de clang (`libclang-rt-18-dev`). Eran
fallos del entorno, no de SOMA: con ellas instaladas, el arranque en aarch64 pasa.

## Licencias y binarios

Lo binario que entra en esta publicación, todo con su licencia al lado:

| Archivo | Licencia | Dónde se dice |
| --- | --- | --- |
| `third_party/cbios/*.rom` (C-BIOS 0.33, BIOS libre del MSX) | la de C-BIOS (libre, con aviso de autoría) | `third_party/cbios/LICENCIA.txt`, `LEEME.md` |
| `third_party/retroarch_assets/consolas/*.png` (imágenes de las consolas) | CC BY 4.0 (libretro / RetroArch) | `third_party/retroarch_assets/LEEME.md` y la ficha de cada consola |
| `tests/datos/2048gb/2048.gb` (juego casero de prueba) | zlib | `tests/datos/2048gb/LICENSE` |

No va ninguna ROM ni BIOS con derechos de autor. Las de Amstrad y Commodore se usan solo para probar en local, desde `/tmp`, y
las pruebas del repositorio generan las suyas (`tests/c64_prueba_744.py` y `tests/asm/`).

Los exportadores dicen «No lleva claves ni binarios».

## Documentación

- **`README.md`**:
  - arriba, el aviso de esta publicación (690-750);
  - el aviso del 645 pasa a «Publicación anterior» y el del 640 a «Antes»;
  - el del 538 sale de la cabecera;
  - el apartado **Consolas** se reescribe para los 25 sistemas: la tabla con el Amstrad CPC y el Commodore 64, el MSX con C-BIOS, el catálogo (18.409 juegos, 1.510 con sinopsis) y las BIOS que hay que poner.
- **`CLAUDE.md`**: el estado hasta el 750 y cómo se trabaja en Consolas (consola nueva, la prueba de solapes, capturas).
- **`CHANGELOG.md`** y **`docs/INDICE.md`**: al día.

## Exportadores

| Exportador | Cambios |
| --- | --- |
| `tools/exporta_para_claude.py` | El tema `megadrive` describe las 25 consolas y añade `textfield`, las licencias de `third_party`, `prueba_consolas_577.py` y los documentos 733 y 750 |
| `exportar_txt.py` | El tema `megadrive` se había quedado en el 380. Ahora lleva las consolas de los parches 690 a 749, la Juegoteca, el jugador, el Deconstructor y sus documentos |

## Para publicar

Lo publicado está en `origin/main` (`2373cc4`). Hay dos caminos:

- **Si ya tienes aplicados, en orden, todos los parches del 690 al 749**, aplica este parche igual que los demás.
- **Si no estás seguro de lo que tienes aplicado**, guarda lo que haya y parte de `origin/main` limpio con el parche acumulado, que
  trae todos los cambios del 690 al 750 de una vez:

      git stash push -u -m "antes del 750"        # guarda lo aplicado a mano (se recupera con git stash pop)
      git apply --whitespace=nowarn parche_acumulado_690_750.patch

Después, en los dos casos:

    make ci-nucleo                              # unos 10 minutos
    python3 construyeimagen.py --carpeta        # la imagen del pendrive en imagen/ (el parche no la lleva: es binaria)
    git add -A && git commit -m "SOMA v0.3.0-prebeta: Consolas (parches 690 a 750)"
    git push

## Resultado

Con los arreglos de este parche:

| Comprobación | Resultado |
| --- | --- |
| `make ci` (gcc 13 del sistema, ASan/UBSan, `-Werror`, auditoría) | bien |
| `github_check`: x86_64 y aarch64 con `-Werror` con gcc 13, gcc 15 y gcc 12; `size-check`; arranque en QEMU de las dos | **TODO BIEN** |
| QEMU como en GitHub: `prueba_aarch64`, `cpu-matrix`, `sbx-check`, `idle-check`, `fault-check`, `soak-check` | bien (en la pasada anterior a los arreglos para clang, que no tocan el núcleo) |
| `make ci-nucleo` | bien |
| `make test` con clang | todo bien salvo `fuzz_js_541` (ver «Pendiente», arriba) |
| `tools/audit.py --strict` | bien |
