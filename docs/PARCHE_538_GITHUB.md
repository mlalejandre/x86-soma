# Parche 538 — Listo para publicar en GitHub (parches 509 a 537)

<!-- SOMA_538_GITHUB -->

Lo publicado en GitHub llega hasta el 508. Este parche pone al día la documentación y los exportadores con lo que ha entrado
después:

- el uso diario, del 509 al 522;
- el navegador, del 523 al 534;
- la memoria (527 y 529);
- la Wikipedia en formato propio, preparada en el ordenador (528 y 535);
- Seppia como modelo por defecto (536), con 1M de tokens de contexto (537).

También repite en local los pasos que hace GitHub antes de aceptar una versión (la integración continua).

## Documentación

- **`README.md`**
  - Arriba, el aviso de esta publicación. El del 508 pasa a «Publicación anterior» y el del 467 a «Antes». El del 430 sale de
    la cabecera; su contenido sigue en *El Minero* y en el `CHANGELOG`.
  - La línea del navegador: motor CSS, JavaScript, Canvas, zoom y Ctrl+F.
  - En *La IA de un servidor de tu red*: Seppia con 1M de contexto; en *Modelos con contexto grande*: `llm-limites auto`.
  - En *Wikipedia sin conexión*: cómo prepararla con `python3 zim_a_soma.py`.
  - En la estructura del proyecto: `zim_a_soma.py`.
- **`CLAUDE.md`**
  - El estado hasta el 538.
  - Tres reglas nuevas:
    - la Wikipedia solo se abre ya preparada, y el formato y el conversor van juntos;
    - cómo está hecho el navegador y con qué se compara;
    - Seppia como modelo por defecto: su configuración de 1M en un solo sitio, el reenvío de puerto y el contexto automático.
  - Lo que queda del plan del navegador.
- **`docs/INDICE.md`**: regenerado (`python3 tools/indice_docs.py`).
- **`CHANGELOG.md`**: el apartado de este parche.
- **`.gitignore`**: los `.zim` y las carpetas `.swk` no se suben al repositorio por error (la Wikipedia ocupa decenas de GiB).
- **`tools/fault_check.py`**: la prueba «terminal GUI» buscaba «SOMA v0.2» en el texto copiado del terminal. Desde el parche 521
  el terminal dice la versión de verdad («SOMA 0.3 pre-beta»), así que fallaba; ahora busca «SOMA 0.3».

## Exportadores

| Exportador | Temas puestos al día |
|---|---|
| `exportar_txt.py` | `wiki` (formato SWK, `zim_a_soma.py`, exFAT), `navegador` (plan y parches 523-534), `iaservidor` (Seppia 536-537) |
| `tools/exporta_para_claude.py` | `wiki`, `navegador` (motor JS, Canvas, CSS, maquetación, pruebas nuevas), `iaservidor` (Seppia 536-537 y los tamaños del diálogo) |

## Lo que comprueba GitHub, repetido aquí

Hecho sobre una copia limpia del parche (`git worktree`), con los mismos pasos que `.github/workflows/`:

| Paso | Resultado en local |
|---|---|
| `make ARCH=x86_64 WERROR=1` | sin avisos |
| `make ARCH=x86_64 size-check SIZE_FALLAR=90` | bien |
| `make ARCH=x86_64 boot-smoke BOOT_MAX_S=30` | arranca bien |
| `make ARCH=x86_64 cpu-matrix` | bien |
| `make ARCH=x86_64 sbx-check` | bien |
| `make ARCH=x86_64 idle-check` | bien |
| `make ARCH=x86_64 fault-check` | «terminal GUI» falló por el texto de la versión, que ya está arreglado (la prueba sola pasa: bien). «pantalla» y «pantalla+SMEP/SMAP» fallan: con la GUI activa, la captura sale con el color del escritorio en vez del patrón de `fbtest`. **Falla igual en el 508**, lo publicado ahora mismo, así que no viene de estos parches: queda pendiente |
| `make ARCH=aarch64 WERROR=1` | sin avisos |
| `make ARCH=aarch64 boot-smoke BOOT_MAX_S=30` | arranca bien |
| `python3 tools/prueba_aarch64.py --sin-compilar` | bien: 22 órdenes por la consola serie |
| `make ci` (`make test STRICT=1`, `pruebas-lcm` y `tools/audit.py --strict`) | bien: termina sin error en 60 min |
| `hz_recorrido`, `pruebas-lcm` (verificación del 537, el mismo código) | todo bien; los 5 grupos bien |

No se han repetido aquí `soak-check` (la prueba larga) ni la compilación en el contenedor del `Dockerfile`.
