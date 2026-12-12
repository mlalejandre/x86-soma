# Parche 756: la CI del Mac, en verde otra vez

Marcador: `SOMA_756_CI_MAC_GESTOR`.

## Qué fallaba

El trabajo «Pruebas en host (macos-26)» de GitHub Actions se paraba con dos errores seguidos, uno escondido detrás del otro:

1. `tests/test_sesion_394.c` usaba `sprintf`, que el SDK de macOS marca como obsoleta (error con `-Werror`). Eso ya estaba
   arreglado en `main` desde la actualización del 9/12/2026 (`snprintf`); el registro que se veía era de una ejecución anterior.
2. Lo que salía justo después, y seguía roto en `main`: `test_gestor_app_733` (el Gestor de descargas, 733) compila
   `src/apps/web_font.c`, cuyas fuentes van incrustadas con ensamblador ELF (`.section .rodata` ... `.previous`). El ensamblador
   de macOS (Mach-O) no lo entiende, y la prueba no estaba protegida, así que `make ci` terminaba en error.

`make comprueba-mac` (las pruebas contra las cabeceras de macOS con zig) lo confirma: antes del parche, una compilación haría
fallar la CI del Mac (`test_gestor_app_733`); después, ninguna.

## El arreglo

- En el `Makefile`, `test_gestor_app_733` va ahora como `test_memview_283` y `test_chatapp_285`, que compilan lo mismo:
  `if $(HOST_CC) ...; then ./build/tests/test_gestor_app_733; elif [ -n "$(HOST_REF)" ]; then exit 1; else echo "...: SE OMITE"; fi`.
  En Linux x86_64 (`HOST_REF`) sigue siendo obligatoria: si no compila, falla. En el Mac se omite diciéndolo.
- `tools/audit.py` (`mac_secciones_elf`, dentro de la comprobación de macOS que hace `audit.py --strict` en `make ci`) busca los
  archivos `.c` de `src/` y `tests/` con `.section .rodata` o que incluyen `web_fontdata.h` / `web_fuentes_extra.h`, y avisa de
  cada prueba del Makefile (`[prueba] ...`, también partida en varias líneas con `\`) que compile uno sin `SE OMITE`. Así la CI de
  Linux lo dice antes que la del Mac.
- Una línea en el apartado «Lo que rompe la CI de macOS» de `CLAUDE.md`.

## Pruebas

- `tests/test_audit_mac_756.py` (en `make test`): un repositorio de mentira con pruebas buenas, malas, partidas en dos líneas,
  con un nombre parecido y fuera de `[prueba]`; el aviso sale solo donde toca, con la línea donde empieza la prueba. Y el
  Makefile de SOMA tiene que estar limpio.
- `make comprueba-mac`: 0 compilaciones que hagan fallar la CI del Mac.
- `test_gestor_app_733` sigue pasando en Linux (25 comprobaciones), y con un compilador que no puede (`HOST_CC=false`, Darwin
  arm64) se omite.
