# Parche 861 — GitHub en verde: gcc 15 y el Mac

<!-- SOMA_861_CI_GITHUB -->

## Qué pasaba

La ejecución CI #109 de GitHub (sobre el 860) salió en rojo en tres trabajos:

| Trabajo | Dónde se paraba | Por qué |
|---|---|---|
| Aviso: compilador nuevo (`ubuntu-latest`, gcc 15) | `test_mdapp_372` no compilaba | `implicit declaration of function 'vfs_unid_rename'` |
| Pruebas en host (`macos-26`) | `fuzz-archivos`, primera línea | `AddressSanitizer: detect_leaks is not supported on this platform` (abort) |
| Aviso: compilador nuevo (`macos-latest`) | lo mismo | lo mismo |

### 1. `test_mdapp_372` y gcc 15

La Papelera de mentira de la prueba (`pap_mueve`, del 853) llama a `vfs_unid_rename`, que la prueba define más abajo. gcc 13
(la máquina fija `ubuntu-24.04`) lo pasa porque la prueba se compila con `-w`; gcc 14 y 15 tratan una función sin declarar
como **error**, también con `-w` (está en las reglas de CLAUDE.md). Ahora la prueba la declara antes de usarla.

Para saber si detrás había más pruebas que gcc 15 no compilara (la CI se para en el primer fallo), se pasaron por gcc 15 en modo
solo-sintaxis las 1177 compilaciones de C del anfitrión que salen de `make -n test`: con el arreglo, ninguna da error; sin él,
solo esta.

### 2. Las fugas de memoria en el Mac

En macOS no existe LeakSanitizer: con `ASAN_OPTIONS=detect_leaks=1` el programa aborta nada más empezar. `fuzz-archivos` (la
pasada corta que va dentro de `make test`) lo pedía en 24 líneas, y otros 11 guiones de Python de las pruebas
(`test_arc_46x`, `test_doc_fmt_4xx`, `test_ssh_370`, `test_vpn_371`, `fuzz_archivos_571`) también; en el Mac habrían ido cayendo
uno tras otro.

- **Makefile:** la variable `ASAN_FUGAS` vale `detect_leaks=1` en Linux y `detect_leaks=0` en macOS (`SOMA_HOST_OS`); todas
  las órdenes usan `ASAN_OPTIONS=$(ASAN_FUGAS)`.
- **Python:** cada guion define `ASAN_FUGAS` con la misma regla (`sys.platform == "darwin"`).
- En Linux no cambia nada: se siguen buscando fugas igual que antes.

## Que no vuelva a pasar

`tools/audit.py --strict` (va en `make ci`, así que la CI de Linux avisa antes que la del Mac) tiene una comprobación más,
`mac_fugas`: rechaza un `detect_leaks=1` escrito a mano en el Makefile o en `tests/` fuera de la definición de `ASAN_FUGAS` (los
comentarios no cuentan). `tests/test_audit_mac_756.py` lo prueba con un repositorio de mentira y con el de verdad.

## Pruebas

- `tests/test_audit_mac_756.py`: 10 comprobaciones (4 nuevas).
- `test_mdapp_372` con gcc 13 y gcc 15; `make fuzz-archivos` con las vueltas cortas de `make test`.
- `make -n fuzz-archivos SOMA_HOST_OS=Darwin`: todas las líneas con `detect_leaks=0`.
- `python3 tools/audit.py --strict` y `python3 tools/mac_check.py`.
