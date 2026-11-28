# Parche 381 · Listo para publicar en GitHub (parches 378 a 380)

Pone al día lo que se sube a GitHub con las consolas nuevas (Master System y Game Gear en el 378, NES en el 379, Super
Nintendo en el 380) y comprueba, repitiendo en local cada paso del workflow, que la CI sigue en verde.

## Lo que comprueba GitHub, repetido aquí

| Paso de `.github/workflows/ci.yml` | Resultado en local |
|---|---|
| `make ci` (`make test STRICT=1` + `tools/audit.py --strict`), con gcc 13 como `ubuntu-latest` | 198 grupos, 0 fallos; auditoría limpia |
| … con clang (como `macos-latest`) | las pruebas de las consolas (Master System, NES, Super Nintendo y la aplicación) en verde con ASan/UBSan |
| referencias débiles sin definir (el enlazador de macOS no las acepta) en las pruebas nuevas | ninguna (`nm` sobre `test_sms_378`, `test_nes_379`, `test_snes_380` y `test_mdapp_372`) |
| `make ARCH=x86_64 WERROR=1`, `make ARCH=aarch64 WERROR=1` y la Raspberry Pi 5 | sin un aviso |
| Lo mismo con gcc 12 (el del contenedor Debian del trabajo `docker-build`) | sin un aviso |
| `size-check SIZE_FALLAR=90` | 73,9 % del límite (34,0 de 46 MiB) |
| `boot-smoke` (x86_64 y aarch64), `prueba_aarch64.py` (22 órdenes por la consola serie), `cpu-matrix`, `sbx-check`, `idle-check`, `fault-check` | todo bien |

Las pruebas nuevas solo necesitan Python 3 y el compilador: las ROM de prueba las escriben `tests/sms_rom_378.py`,
`tests/nes_rom_379.py` y `tests/snes_rom_380.py` (cada una con su pequeño ensamblador) al pasar las pruebas; no se sube ninguna ROM.

## README

- La sección **Consolas** pasa a ser un apartado completo: una tabla con las cinco consolas (archivos, qué se emula y cómo se ha
  comprobado), las teclas de cada una en una sola tabla, dónde se guardan las partidas y la memoria de los cartuchos, lo que aún
  no se emula y cómo pasar las pruebas públicas (`NES_PRUEBAS`, `SNES_PRUEBAS` con `tools/sst_convierte.py`).
- En *Pruebas*, la nota de las pruebas públicas de las consolas.

## Exportadores

`exportar_txt.py` y `tools/exporta_para_claude.py`: el tema `megadrive` («Consolas») incluye ya `sms`, `nes`, `cpu6502`, `snes*`,
`cpu65816`, `spc700`, sus pruebas, `tools/sst_convierte.py` y los documentos de los parches 378 a 380.
