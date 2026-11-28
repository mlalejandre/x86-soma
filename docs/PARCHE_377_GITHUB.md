# Parche 377 · Listo para publicar en GitHub (parches 364 a 376)

Lo publicado en GitHub llega hasta el 363. Este parche pone al día la documentación y los exportadores con lo que ha entrado
después, y deja la CI en verde: se ha repetido en local cada paso del workflow.

## Lo que comprueba GitHub, repetido aquí

| Paso de `.github/workflows/ci.yml` | Resultado en local |
|---|---|
| `make ci` (`make test STRICT=1` + `tools/audit.py --strict`), con gcc 13 como `ubuntu-latest` | 198 grupos, 0 fallos; auditoría limpia |
| … sin QEMU, sin compiladores cruzados, sin GRUB ni LibreOffice en el `PATH` (como la máquina de las pruebas en host) | 0 fallos: lo que necesita esas herramientas se omite y lo dice |
| … sin `sympy`, `openpyxl`, `python-docx`, `cryptography`, `Pillow`, `numpy` ni `torch` | 0 fallos: cada prueba se omite o usa lo que hay |
| … con clang (como `macos-latest`) | 0 fallos salvo las pruebas que solo se exigen en Linux x86_64 (en macOS ni se enlazan y se omiten) |
| `make ARCH=x86_64 WERROR=1` y `make ARCH=aarch64 WERROR=1`, desde cero | sin un aviso |
| Lo mismo con gcc 12 (el del contenedor Debian del trabajo `docker-build`) | sin un aviso |
| `size-check SIZE_FALLAR=90` | 73 % del límite (33,6 de 46 MiB) |
| `boot-smoke` (x86_64 y aarch64), `cpu-matrix`, `sbx-check`, `idle-check`, `fault-check` | todo bien |

## Arreglos para que no falle

- **macOS no enlaza referencias débiles sin definir.** En Linux una función `__attribute__((weak))` que nadie define vale 0; el
  enlazador de macOS, en cambio, se niega a enlazar. Había cuatro casos en código que se prueba en el anfitrión, y ahora son
  definiciones débiles (sin la pieza, no hacen nada; en el núcleo manda la definición de verdad):
  - `hj_mate_fn` en `hoja_core.c` (las pruebas de la hoja sin el motor matemático);
  - `hj_funcion_existe` en `mate_expr.c` (no la definía nadie);
  - `clip_set_text`, `clip_text` y `clip_seq` en `term_core.c` (la prueba del terminal);
  - abrir la Calculadora desde el matemático: ahora es un puntero que pone el núcleo (en las pruebas, la propia prueba).

  Comprobado con `nm` sobre todos los ejecutables de `build/tests`: ninguno lleva ya referencias débiles sin definir propias
  (quedan solo las de glibc, y la de `__libc_stack_end` va dentro de `#if __linux__`).
- Dos avisos que con `-Werror` habrían parado la compilación: `x` sin inicializar en `medios.c` (Raspberry Pi 5) y `simps`
  en `mate_cal.c` (`grafica([])`, que ahora da un error claro).
- Una variable sin usar en `mate_alg.c` que clang avisa.

## CI: un paso nuevo

En el trabajo aarch64, después del arranque: `python3 tools/prueba_aarch64.py --sin-compilar` (la imagen recibe 22 órdenes por
la consola serie). Es lo que encontró en el 374 que la imagen del núcleo pisaba el heap.

## README

Secciones nuevas: **Mi unidad y los USB**, **Contactos y Calendario**, **Hoja de cálculo**, **Procesador de textos**, **El
matemático** (motor exacto, Calculadora y gráficas), **SSH y VPN** y **Mega Drive**. En la lista de aplicaciones, las siete
nuevas; en los agentes, el matemático; en la puesta en marcha, cómo pasar las pruebas (`make test`, `make test-rapido`,
`make ci`, `make test-aarch64`); en la estructura, las carpetas de las aplicaciones nuevas.

## Exportadores

| Exportador | Temas nuevos |
|---|---|
| `exportar_txt.py` | `contactos`, `hoja`, `textos`, `ssh`, `vpn`, `megadrive`, `matematico`, `acceso` |
| `tools/exporta_para_claude.py` | `contactos`, `hoja`, `textos`, `ssh`, `vpn`, `megadrive`, `matematico`, `pruebas` |

## Pruebas

`tools/pruebas_rapidas.py` acepta variables de make (`STRICT=1`, `HOST_CC=clang`): así se ha repetido `make ci` en paralelo.

## Antes de subir

```
python3 subir_github.py --comprobar
```

Entre los parches nuevos tienen que aparecer del 364 al 377. Si quieres que la imagen ya compilada de `imagen/` lleve esta
versión, regenérala antes con `python3 construyeimagen.py --carpeta`.
