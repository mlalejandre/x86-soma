# CLAUDE.md — guía para trabajar en SOMA con Claude

<!-- SOMA_467_GITHUB -->
Este archivo resume lo que hace falta saber para seguir mejorando SOMA en una conversación nueva: qué es, dónde está cada cosa,
cómo se compila y se prueba, cómo son los parches y en qué punto está el proyecto. Lo más fiable siempre es el código, el
[CHANGELOG.md](CHANGELOG.md) (un apartado por parche) y [docs/INDICE.md](docs/INDICE.md) (el documento de cada parche).

## Qué es

**SOMA** (Sistema Operativo Multi-Agente) es un sistema operativo de 64 bits escrito desde cero en C *freestanding* y ensamblador
para **x86_64** (QEMU, PC con UEFI desde un pendrive; probado a fondo en un ThinkPad T480s) y **AArch64** (QEMU `virt` y Raspberry
Pi 5). No usa Linux, glibc ni bibliotecas externas en el núcleo. Tiene escritorio gráfico propio, red TCP/IP con TLS 1.3, sistemas
de archivos (SOMAFS, FAT, exFAT, ext4, NTFS), un agente de IA que usa un modelo de lenguaje (local o de la red) y ~50 aplicaciones.
Lo que llega de fuera (web, correo, documentos, archivos comprimidos...) se analiza en **servicios aislados de ring 3**.

**Idioma:** todo en castellano: interfaz, mensajes, comentarios del código, documentación y conversación con el autor.

## Empezar una sesión de cero  <!-- SOMA_753_SESION -->

El autor abre una conversación nueva con el mensaje de [`docs/EMPEZAR_SESION.md`](docs/EMPEZAR_SESION.md). Lo primero, en este orden:

1. **El repositorio:** `https://github.com/mlalejandre/x86-soma` (rama `main`). Trabajar en una rama local sacada de `origin/main`
   (`git checkout -b trabajo origin/main`): `origin/main` es exactamente lo que el autor tiene. **Nunca hacer `git push`**: publica
   el autor.
2. **La máquina:** `sh tools/prepara_sesion.sh` (QEMU x86 y ARM, grub, clang con ASan, compiladores de GitHub, zig para comprobar como en macOS; se puede repetir).
3. **El número del siguiente parche:** el mayor `SOMA_NNN` de `git log --format=%s origin/main`, más uno.
4. **Leer** este archivo hasta «Estado del proyecto». Lo de detrás son mil líneas de reglas por parche: de ahí, solo lo del tema (`grep -n navegador CLAUDE.md`, `grep -n '\*\*13[0-9][0-9]\*\*' CLAUDE.md`).
   De lo que se vaya a tocar, su apartado del `CHANGELOG.md` y su `docs/PARCHE_*.md`.  <!-- SOMA_1346_CIERRE -->
5. **Preguntar** lo que no esté claro antes de algo largo; si el autor dice que se va (a dormir...), trabajar sin preguntar y
   dejarle al final un resumen.

## Por dónde va el trabajo (31 de diciembre de 2026, parche 1346)  <!-- SOMA_1346_CIERRE -->

- **Lo último: el navegador** (1297 a 1345). La línea «que responda siempre» está cerrada: qué se hizo, qué queda y cómo se busca un fallo, en
  [`docs/NAVEGADOR_RESPONDE.md`](docs/NAVEGADOR_RESPONDE.md). **Empezar por ahí** si la petición es del navegador.
- **Falta que el autor lo pruebe en el T480s**: la pinza en la pantalla táctil, y mandar `banco_navegador.txt`. Hasta entonces, las medidas son del motor en Linux y de QEMU sin aceleración.
- Otros frentes, cada uno con su punto de partida: [`docs/SOMA_PC_SIGUE.md`](docs/SOMA_PC_SIGUE.md), [`docs/SOMA_MAC.md`](docs/SOMA_MAC.md) y «Lo siguiente», al final de este archivo.
- Antes de empezar nada: `git log --oneline -20 origin/main`. Dos veces se ha rehecho trabajo que ya estaba.

## Mapa del código

| Carpeta | Qué hay |
|---|---|
| `src/arch/x86_64`, `src/arch/aarch64` | arranque, interrupciones, MMU, SMP, drivers de cada plataforma (xHCI, NVMe, AHCI, WiFi Intel, Pi 5) |
| `src/core` | núcleo: memoria (`mem.c`, `kmalloc`), hilos (`thread.c`), ACPI, USB, sistemas de archivos de disco, El Minero, llavero |
| `src/drivers` | framebuffer (`fb.c`), ratón, teclado, VirtIO, Ethernet Intel (`e1000e`) |
| `src/fs` | VFS (`fs.c`: `vfs_read_alloc`, `vfs_write`), SOMAFS, SRCFS |
| `src/net` | IP, TCP, UDP, DNS, HTTP, TLS, SSH, WireGuard |
| `src/ui` | escritorio (`gui.c`, `gui_abrir.c` abre las ventanas), orbe, ventanas, fuentes, `textfield.c` |
| `src/apps` | las aplicaciones: navegador (`web_*`), Procesador de textos (`doc*`, con el Maquetador `layout.c`, `docgen.c`, `tex.c`), Hoja (`hoja*`), Calculadora y motor matemático (`mate*`, `calc_app.c`, problemas: `problema.c`, `magnitudes.c`, `mate_tex.c`), Compresor (`arc*`), Partituras (`partitura*`, `sinte.c`), Wikipedia (`wiki*`, `swk.c`, `zim.c`), Red local (`red*`), Modelado 3D (`m3d*`, 813), Consolas (`md_*`, `nes`, `snes*`, `a26`, `ng*`, la Juegoteca: `juegoteca*`, `jt_caratula`, `md_juegoteca.inc`), Correo, Noticias, YouTube, Paint... |
| `src/agent` | el agente: rutas de las peticiones (`agent.c`, `agent_ruta.c`), LLM (`llm.c`, `llm_proto.c`), el LCM (`lcm_*.inc`: entiende órdenes sin modelo), shell (`shell*.c`), el matemático, el maquetador con IA |
| `src/user` | programas de ring 3: servicios aislados (`netsvc`, `leesvc`, `zdec`, ...), Python, TinyCC, JavaScript, IA local |
| `tests/` | pruebas en el anfitrión (C con ASan/UBSan y Python); muchas pintan las ventanas y guardan capturas |
| `tools/` | herramientas del anfitrión: comprobaciones de la CI, exportadores, LCM, Pi 5, lanzador de IA |
| `docs/` | un `PARCHE_NNN_NOMBRE.md` por parche (índice en `docs/INDICE.md`) |

**El escritorio** es SOMA Horizonte (parches 468–489, informe en `docs/HORIZONTE_FINAL.md`; desde el 489, el único: el escritorio
clásico, el orbe de agujero negro, sus partículas e iconos en órbita y el orbe al frente se han quitado). Vive en
`src/ui/gui_horizonte.c` (incluido por `gui.c` al final, comparte su estado: barra, superficies modales `hz_modal`, lista de lo
abierto, Alt+Tab, columnas y pilas, estado de SOMA, la matriz `escritorio prueba horizonte`), en `src/ui/gui_panel.c` (el panel de
SOMA: la tecla Windows o el orbe de la barra lo abren, aparta las ventanas a la derecha con `hzp_aparta`/`hzp_devuelve` y dibuja la
respuesta con el maquetador del orbe, `prm_*` de `gui_prompter.c`) y en cabeceras puras con prueba del anfitrión: `horizonte_geom.h`
(barra arriba o abajo con `hz_barra_arriba`, área útil, columnas), `horizonte_mru.h`, `horizonte_catalogo.h`, `horizonte_orbe.h`
(el orbe pequeño de la barra y del panel, `hzo_mini` en `gui_orbe_min.c`). Cada ventana tiene `wid`, `max`, `col` y su rectángulo de
antes en `struct her_win_node`. `/etc/escritorio.conf` guarda la línea `BARRA arriba|abajo`. En QEMU: `make hz-check`
(`tools/hz_recorrido.py`) y, para el estado de SOMA, `tools/hz_llm_falso.py`.

Piezas que se repiten: `kmalloc`/`kfree`; `thread_create(nombre, fn, arg)`; texto con `wf_draw`/`wf_width` (`web_font.h`);
dibujo con `fb_*` (`fb.h`); campos de texto `tf_*` (`textfield.h`); coma flotante **por software** con `f64` (`web_f64.h`: el núcleo
se compila con `-mgeneral-regs-only`, no hay `double`); Markdown y LaTeX con `md_layout` (`chat_md.c`) y `tex_typeset` (`tex.c`);
el modelo de lenguaje con `llm_chat_ex`/`llm_chat_hist` y lo que va llegando con `llm_vivo_pon`; abrir una ventana desde otro hilo
con las funciones `gui_open_*` de `gui_abrir.c` (piden turno con `gui_enter`/`gui_leave`). Las aplicaciones tienen
`*_init`, `*_render`, `*_click`, `*_key`, `*_mouse`, `*_tick` y una orden de consola.

## Compilar, arrancar y probar

```
make                          # núcleo x86_64 (build/soma.elf)
make ARCH=aarch64             # AArch64
make WERROR=1                 # sin un aviso (lo exige la CI)
python3 ejecutar.py           # compilar y arrancar en QEMU (con Docker si hace falta)
python3 construyeimagen.py    # imagen del pendrive (o --carpeta para imagen/)
make test                     # todas las pruebas del anfitrión (ASan/UBSan)
make test-rapido              # en paralelo y con caché
make ci                       # lo que hace la CI: make test STRICT=1 + tools/audit.py --strict
make WERROR=1 boot-smoke size-check cpu-matrix sbx-check sbx-check-np idle-check fault-check soak-check   # arranques en QEMU (sbx-check-np: 4 nucleos, 880)
make perf-check              # reposo de la CPU, despertares/s y memoria por aplicacion (tools/perfil_reposo.py, 539)
make pixeles-ref; make pixeles-check   # antes y despues de un cambio: ni un pixel distinto (tools/pixeles_iguales.py, 544)
```

Las pruebas se declaran **en el Makefile** (objetivo `test`), una línea por prueba: `@echo "[prueba] nombre"; $(HOST_CC) ... &&
./build/tests/nombre`. Las que dependen de un programa del equipo (LibreOffice, sympy, unrar...) lo buscan y, si falta, se omiten.

**GitHub Actions** (`.github/workflows/ci.yml`; máquinas fijas desde el 645): `make ci-rapido` (lo mismo que `make ci`, en paralelo; 939) en Ubuntu **y macOS** (clang), compilar x86_64 y aarch64 con
`WERROR=1`, `size-check`, `boot-smoke`, órdenes por la consola serie en aarch64 (`tools/prueba_aarch64.py`), `cpu-matrix`,
`sbx-check`, `sbx-check-np` (4 núcleos, núcleo propio: 880), `idle-check`, `fault-check`, `soak-check` y compilar en el contenedor del `Dockerfile` (Debian, otro gcc).

### Que GitHub no dé errores (OBLIGATORIO en cada parche)  <!-- SOMA_645_GITHUB_ESTABLE -->

GitHub comprueba cada subida (`.github/workflows/ci.yml`). Lo que cuenta va en **máquinas fijas**: `ubuntu-24.04` (gcc 13,
QEMU 8.2), `macos-26` y el contenedor Debian del `Dockerfile` (gcc 12). El trabajo «Aviso: compilador nuevo» va en
`ubuntu-latest`/`macos-latest` y **no bloquea**: avisa con tiempo cuando GitHub cambia de máquina. En noviembre de 2026
`ubuntu-latest` pasó por su cuenta a Ubuntu 26.04 (gcc 15) y todo se puso en rojo sin haber tocado nada (642).

```
sh tools/compiladores_github.sh          # una vez por sesion: gcc 12 y gcc 15 + binutils de Ubuntu 26.04 en /opt/soma-cc (~1 min)
python3 tools/github_check.py            # EN CADA PARCHE, antes de entregarlo: las pruebas compiladas y enlazadas como en
                                         # el Mac de GitHub (mac_check), x86_64 y aarch64 con -Werror con los tres
                                         # compiladores, size-check y los arranques (10-20 min; la segunda vez, menos)
python3 tools/mac_check.py               # solo lo del Mac (segundos si ya se paso): SIEMPRE que se toquen tests/, el Makefile
                                         # o un .c/.h que compile alguna prueba, aunque el parche sea pequeno
python3 tools/github_check.py --completo --clang   # ANTES DE CADA PUBLICACION: ademas make ci con el gcc de GitHub y con
                                         # gcc 15, todas las pruebas de QEMU de la CI y make ci con clang (2-3 horas)
```

- Solo vale «`github_check: TODO BIEN`» (salida 0). Si falta un compilador sale 2: no es un aprobado.
- Si GitHub sale en rojo, el resumen público de la ejecución (sin iniciar sesión) trae una anotación «prueba X» con su primera línea
  de error (939, `make ci-rapido`): con eso basta para empezar. Con gcc 15, `github_check` pasa `tools/pruebas_sintaxis.py` (937).  <!-- SOMA_939_CI_RAPIDA -->
- No dar nunca por bueno un compilado mirando solo la última línea: `github_check` busca en **toda** la salida `error:`,
  `undefined reference`, `multiple definition`, `Error:` del ensamblador y `ERROR al compilar` (en el 637-639 se escaparon
  errores del enlazador de aarch64 por mirar mal).
- Lo que gcc 15 y gcc 14 ya no perdonan: usar una función antes de declararla (error, incluso con `-w`); escapes `\x` seguidos de
  una letra que también es cifra hexadecimal (`"\x91and"`: partir la cadena, `"\x91" "and"`); y avisos de `stringop-overflow`
  cuando el límite de un búfer no se ve en la misma función (escribir `o[cap - 1]` o `o[p]` con `p` sin acotar a la vista).
  Para añadir texto a un búfer, `soma_str_put` o un `put()` con el límite a la vista (ver `red.c`).
- Cuando GitHub anuncie una máquina nueva y el aviso se ponga en rojo: arreglarlo con `github_check` (añadiendo ese compilador a
  `tools/compiladores_github.sh`) y, cuando esté en verde, pasar las máquinas fijas a la nueva en `ci.yml` y en
  `tests/test_github_ci_645.py`.
- No compilar a mano con las `CFLAGS` del núcleo en la raíz del repositorio: `-MMD` deja archivos `*.d` (están en `.gitignore`).

### Lo que rompe la CI de macOS (clang con `-Werror`) y hay que evitar

- Texto no ASCII en cadenas de C: con **escapes octales de 3 cifras** (`"\303\241"` para «á»), nunca UTF-8 tal cual.
- Nada de símbolos débiles (`__attribute__((weak))`, `#pragma weak`) sin definir: el enlazador de macOS no los acepta (usa
  punteros a función). Si un `.c` de `src/` ya los usa, cada prueba que lo enlace sin el módulo lleva su definición de mentira
  (`tests/stubs_cf_off.c`, `tests/stubs_vpn_off.c`, incluidos desde `tests/stubs_netif.c`).  <!-- SOMA_757_CI_MAC_ENLAZA -->
- Nada de funciones anidadas (extensión de gcc).
- Ningún `char x[N] = "..."` con la cadena justa de N caracteres; nada sin declarar; comentarios en ASCII mejor.
- `printf` con formatos que cuadren; sin variables sin usar.
- Nada de `ASAN_OPTIONS=detect_leaks=1` a mano: en macOS no hay LeakSanitizer y aborta el programa. En el Makefile
  `ASAN_OPTIONS=$(ASAN_FUGAS)`; en Python, `ASAN_FUGAS` (`detect_leaks=0` si `sys.platform == "darwin"`). `audit.py` lo vigila.  <!-- SOMA_861_CI_GITHUB -->
- El Mac de la CI es **ARM** (Apple Silicon): una prueba que incluya código con ensamblador x86 (drivers, `memfn.h`, `io.h`) va
  dentro de `if [ "$(HOST_MACHINE)" = x86_64 ] || [ "$(HOST_MACHINE)" = amd64 ]; then ...; else echo "...: SE OMITE"; fi`.
  Igual una prueba que compile `web_font.c` (fuentes incrustadas con `.section .rodata`, ELF): `if $(HOST_CC) ...; then ...;
  else echo "...: SE OMITE"; fi` (`audit.py --strict` lo vigila).  <!-- SOMA_756_CI_MAC_GESTOR -->
- Lo que gcc perdona y clang no: estructuras sin inicializar que una función libera (`pt_carga` sustituye la partitura).
  Para probar sin Mac: `clang --target=aarch64-linux-gnu -fsigned-char` compila las pruebas como allí.
- Una función nueva de `fb.h` que **no pinta** (zonas sucias, la pantalla de verdad, el barrido...) va a `tests/stubs_fb_nada.c`,
  que enlazan las pruebas que pintan ventanas; no a cada prueba.  <!-- SOMA_916_STUBS_FB -->
- En las pruebas, nada de `sprintf`/`vsprintf`/`gets`/`tmpnam`/`mktemp`/`vfork` (el SDK de macOS las marca obsoletas): `snprintf`.
- Nada de `"texto" + n` (clang: `-Wstring-plus-int`): `&"texto"[n]`.
- Nada de `__builtin_setjmp`/`__builtin_longjmp` nuevos (clang no los tiene en AArch64): `src/core/salto.h`
  (`SALTO_PON`/`SALTO_VE`; en el núcleo siguen siendo los builtins).
- `python3 tools/audit.py --strict` (va en `make ci`) busca las tres cosas, así la CI de Linux avisa antes que la del Mac.
- **`python3 tools/mac_check.py`** (757; dentro de `github_check.py`): saca de `make -n test` todas las órdenes del compilador
  de las pruebas, como si fuera el Mac de GitHub, y las **compila y enlaza** para macOS con zig (`pip install ziglang`), sin
  ejecutarlas y repitiendo solo lo que cambia. Solo vale «`mac_check: TODO BIEN`»; sin zig sale 2 y no es un aprobado. Con
  `--guiones` ejecuta además los guiones de Python de las pruebas con el compilador espía (lo pasa `github_check --completo`).
  En el Mac del autor, `publicar.py` pasa `mac_check.py --nativo` (el `cc` del Mac) antes de subir.
  `make comprueba-mac` hace lo mismo ejecutando todas las pruebas (1 hora) y `make comprueba-arm` las ejecuta en AArch64 con
  qemu-aarch64 (char con signo, como en el Mac).  <!-- SOMA_650_CI_MAC SOMA_757_CI_MAC_ENLAZA -->

## Cómo son los parches  <!-- SOMA_753_SESION -->

Cada parche es **un commit** sobre `origin/main` (más los de la misma tanda), y se entrega como archivo de `git format-patch`.

**Lo que lleva cada parche** (el número NNN y un NOMBRE corto en mayúsculas):

- En el código, la marca `SOMA_NNN_NOMBRE` en un comentario junto a cada cambio (`grep -rn SOMA_463 src` dice qué hizo el 463).
- `docs/PARCHE_NNN_NOMBRE.md`: qué hace, por qué, cómo funciona y sus pruebas, en castellano claro.
- Su apartado en `CHANGELOG.md`, precedido de `<!-- SOMA_NNN_NOMBRE -->`, **encima** del apartado del parche anterior (arriba del todo).
- Una línea en `README.md` con la misma marca, **después** de la línea del parche anterior.
- Sus pruebas en el `Makefile` (dentro de `test`), junto a las de lo que toca.
- Su documento en la lista de su tema en `tools/exporta_para_claude.py`.
- `python3 tools/indice_docs.py` (rehace `docs/INDICE.md`) y `python3 tools/audit.py --strict`, que tiene que decir `bien`
  (rechaza `sprintf` en las pruebas: `snprintf`).
- Comentarios del código en ASCII sin tildes; los textos que ve el usuario, con tildes en escapes octales (`"\303\241"` = á).
- No tocar los archivos de `protected.txt` (entre otros `src/fs/fs.c`, `src/agent/shell.c`, `src/core/thread.c`, `src/ui/console.c`).
- Todo lo que corre código de fuera (emuladores, decodificadores, red) va en **ring 3** en x86_64; en el núcleo de aarch64 no hay
  coma flotante (`-mgeneral-regs-only`).

**Antes de entregarlo** (para que los fallos no se acumulen hasta la publicación, lo que pasó en el 750):

| Si el parche toca... | Comprobar |
|---|---|
| código de SOMA | `make ARCH=x86_64 WERROR=1`, `make ARCH=aarch64 WERROR=1`, `python3 tools/pruebas_rapidas.py --cambios origin/main` (lo que el cambio puede romper), `python3 tools/github_check.py` (`TODO BIEN`), una vez por tanda y siempre antes de publicar `make test-rapido` (todas; se puede entregar antes de que acabe, diciéndolo) <!-- SOMA_1116_ESPERAS -->, y `make ci-nucleo` (unos 10 min) si toca el núcleo o algo que se ve en QEMU |
| pruebas (`tests/`), el `Makefile` o guiones | su prueba propia, `audit.py --strict` y `python3 tools/mac_check.py` (`TODO BIEN`; segundos si ya se pasó) |
| solo documentación | `audit.py --strict` (segundos) |
| una publicación grande | además `python3 tools/github_check.py --completo --clang` (2-3 horas): avisar al autor antes |

Si se ve en pantalla, mirarlo: las capturas de las pruebas (`test_mdapp_372` las deja en el directorio que se le pase) o QEMU.

**Entregarlo:**

```
git add -A && git commit        # mensaje "SOMA_NNN: ...", con las líneas Co-Authored-By y Claude-Session que pida la sesión
git format-patch -1 --binary --stdout > /home/claude/parches/parche_NNN_nombre.patch
```

y mandarlo con capturas si las hay, con un resumen corto en castellano (qué cambia para el autor, no cómo se hizo).

**El autor**, en su Mac (`soma 2.0`, compila con Docker):

```
python3 aplicarparches.py      # cada .patch de la carpeta, un commit; si uno no entra, lo deshace entero y dice qué pasar a Claude
python3 publicar.py            # comprueba (Docker + QEMU en el Mac), y git push
python3 publicar.py --imagen   # además, la imagen del pendrive como Release de GitHub (no va en git)
```

`aplicarparches.py` reconoce un parche ya aplicado por su contenido (`git patch-id`), no por su número: una corrección se puede
entregar con el mismo número y entra como un commit más. Los `.patch` tratados quedan en `.git/soma_parches/`.  <!-- SOMA_911_APLICAR_CONTENIDO -->

Las órdenes que se le den al autor, sin comentarios `#` ni `!`: su terminal es zsh y los toma como órdenes.

## Reglas de diseño que se mantienen

- **Los núcleos** (`docs/PARCHE_862_NUCLEOS.md`): el núcleo 0 lleva el sistema (planificador, interrupciones, procesos de ring 3);
  los secundarios solo calculan trozos de `smp_parallel` (sin `kprint`, `kmalloc`, red ni ficheros), hilos de usuario sin
  llamadas al sistema (IA, voz, emuladores) o el trabajo reservado de la consola. `smp_parallel` reparte entre los libres por
  núcleo físico y nunca usa el hermano de hyperthreading de uno ocupado (`smp_reparto.h`). Quien cambie una entrada presente de
  las tablas del núcleo fuera de `vmm_map_page`/`vmm_unmap_page`/`vmm_protect_page` llama a `vmm_tlb_cambio()`: los secundarios
  solo vacían la TLB cuando sube esa versión.  <!-- SOMA_862_NUCLEOS -->
- **Procesos con núcleo propio** (`docs/PARCHE_871_NUCLEO_PROPIO.md`; navegador, vídeo, IA, voz, `js` y Python desde el 874): su
  hilo principal corre en un secundario y sus llamadas al sistema las ejecuta en el núcleo 0 su intermediario (`np_bucle`),
  como si vinieran de ring 3. El proceso corre a la vez que el núcleo: quitarle una página obliga a vaciar la TLB de los núcleos que lo
  ejecutan (`smp_tlb_proceso`, 878) antes de soltar el marco, como hacen `svc_trim` y `devuelve` (1345), y cualquier memoria
  compartida con él se lee con su protocolo de secuencias, nunca suponiendo que el proceso está parado. Lo mismo vale para los
  hilos de cálculo. Las páginas bajo demanda que piden los secundarios las sirve el núcleo 0 (867), de 16 en 16 y antes de
  contestar.  <!-- SOMA_874_PYTHON_NUCLEO -->
- **El tema claro lo pone `fb.c`**, no cada pantalla: las primitivas de color pasan su color por `tema_c` mientras `fb_tema_pon(1)`.
  Las imágenes (`fb_blit*`) y lo que se dibuja en un búfer propio nunca cambian. Una aplicación de contenido nueva (cuyo interior
  no debe cambiar de color) se añade a `hz_tema_tematizable` en `gui.c`. Los avisos flotantes se dibujan con el tema quitado.
- **El agente (`agent.c`, protegido) atiende una misión a la vez**: la cola (`cola.c`) reparte por carriles, pero el escritorio usa
  `COLA_NUCLEO` = 1. Los puntos donde se puede pausar son `gui_fase_orden` (antes de cada orden), sin la pantalla cogida.

- **La Wikipedia solo se abre ya preparada** (carpetas `NOMBRE.swk`, `src/apps/swk.h`): SOMA no lee ni convierte `.zim` (convertir
  dentro de SOMA dejaba el escritorio a tirones). El `.zim` se convierte en el ordenador con `zim_a_soma.py` (raíz), que compila y
  usa `tools/zim_a_soma.c` + `src/apps/swk_conv.c`; el formato y el conversor son compartidos: si cambia uno, el otro y
  `tests/test_wiki_528.c`.  <!-- SOMA_538_GITHUB -->
- **El navegador**: el motor (`web_*`) corre en el proceso aislado `websvc` (`websvc.c`, `web_r3.c`, `web_r3_abi.h`; permiso del
  autor para tocarlos). El fotograma va por capas (525: fondo + fijos/pegajosos) y el desplazamiento no espera al motor (523).
  El JavaScript es un intérprete de árbol (`web_js_run.c`): las variables locales se cachean en el nodo (`ident_local`) y las
  cuentas de enteros pequeños no pasan por `f64` (533). Canvas 2D en `web_js_canvas.c` (526). Las páginas de prueba se comparan
  con Chrome (`tools/banco_web/www/`, `google-chrome --headless --dump-dom`).
- **El modelo de IA por defecto es Seppia** (`qwen4-35b-a3b`, `DEF_MODEL` en `llm_proto.c`), con 1M de contexto. Su orden y su
  configuración salen de un solo sitio (`seppia_args`/`seppia_firma` y las variables `SEPPIA_*` de `tools/soma_lanzador.py`;
  `tools/llm_server.py` las importa): `seppia serve ... --ctx 1048576 --port 8006` en su GPU. Un reenvío (`RELAY_CODE`) lo pone en
  el puerto del LLM (8087). SOMA adopta el nombre con el que se sirve el modelo y, mientras el usuario no fije `llm-limites`, el
  contexto que anuncia (`llm_tam_auto`, `llm_limites.inc`). `llm.c`, `llm_proto.c/.h` y `shell.c` están protegidos (permiso del
  autor en el 536-537).
- **La IA no calcula ni inventa datos**: el modelo dirige, las cuentas las hace el motor matemático exacto (`mate*.c`) y cada cifra
  se comprueba (el matemático, los problemas paso a paso, la hoja). En lo que escribe el modelo (ABC de las partituras, planes de
  los problemas, documentos), SOMA valida el resultado y, si algo falla, se lo devuelve con el fallo exacto una o dos veces.
- Todo lo que llega de fuera se lee **con límites** y, si es complejo (HTML, imágenes, descompresión, documentos), en ring 3.
- Las ventanas no se bloquean: lo lento va en un hilo y la ventana enseña en qué fase está.
- Las pruebas no necesitan red ni modelo: el modelo se sustituye por uno falso (`pt_ia_modelo`, `pb_modelo`...).
- Las comprobaciones en QEMU (`tools/fault_check.py`, `tools/soak_check.py`, `tools/prueba_aarch64.py`, `tests/prueba_*.py`)
  esperan **textos exactos** de la consola serie y de las órdenes: antes de cambiar un mensaje, buscarlo en `tools/` y `tests/`
  (el 435 cambió el de `media list` y `fault-check` dejó de pasar hasta el 467).

## Estado del proyecto (diciembre de 2026, parche 753)  <!-- SOMA_621_GITHUB --> <!-- SOMA_640_GITHUB --> <!-- SOMA_645_GITHUB_ESTABLE --> <!-- SOMA_750_GITHUB -->

Versión **0.3 pre-beta**. Lo último (ver `CHANGELOG.md`):

- **460-462** Compresor: ZIP (AES), TAR, GZ, 7Z, XZ, BZ2, ZST, LZMA y RAR 5/4 (PPMd, filtros, contraseña).
- **463** Partituras compone con IA (notación ABC validada compás a compás).
- **464-466** Calculadora: problemas de matemáticas y física paso a paso en siete fases (la IA dirige, la calculadora calcula),
  fórmulas LaTeX, gráficas y figuras, documento al Maquetador y análisis dimensional de las unidades.
- **1060** control de cambios: cada carácter lleva `ins` y `del` en su atributo (revisión + 1) y cada párrafo `mins` y `mdel` para su fin
  (`doc_cambios.inc`). `d->rastreo` lo pone `doc_paso` antes de cada edición: quien edite sin pasar por ahí no marca. Los lectores usan
  `DC_REV_CRUDO`. Quien saque texto del documento mira `dc_borrado` o trabaja sobre `dc_final`. «SOMA-DOC A» es el formato 10.  <!-- SOMA_1060_CAMBIOS -->
- **1061** `dc_compara` (`doc_compara.inc`) lleva un trozo de un documento a decir lo que otro tocando solo lo que cambia; con
  `rastreo` puesto, como cambios marcados. Para que la IA corrija un texto, mejor esto que sustituirlo entero.  <!-- SOMA_1061_COMPARA -->
- **1062-1077** El **Observatorio** (`docs/OBSERVATORIO.md`): escucha Wi-Fi y Bluetooth **sin conectarse a nada** y eso no se toca:
  nada de asociarse, sondear, descifrar ni identificar a quien usa direcciones rotatorias. La única pregunta es la de un emisor
  Bluetooth concreto, pedida con su botón. Las cuentas van en ficheros sin nada del sistema, con enteros, probados en el anfitrión con
  simulaciones en coma flotante (`obs_nucleo`, `obs_pos`, `obs_meta.h`, `obs_hab.h`, `obs_act.h`, `obs_mira.h`, `obs_graba.h`); el
  servicio es `obs_srv.c` y la ventana `obs_gui.c` con `obs_casa.inc` dentro. Reglas del servicio (1075): con `g_lk` cogido, ni disco
  (`escribe_luego`) ni cuentas largas (sobre una copia, cediendo con `obs_cede`, y se tiran si `g_ajeno` cambió); quien solo lee usa
  `lkr`, quien cambia algo, `lk`. Lo que sale del equipo para compartir (grabación, informe) no lleva nombres ni direcciones.
  Sus fuentes ceden antes en el respaldo SRCFS del disco (`apps/obs_` y `core/obs_` en `SRCFS_LOW_PRIORITY`, 1062): ese respaldo se
  llena por orden alfabético y `core/mem.c`, que `tests/test_srcfs_pack.py` exige, queda a unas 40 fuentes del corte; todo lo que
  crezca en `agent/`, `apps/` o `arch/` lo acerca.
  Nada de la radio ni de la cámara se ha probado en hardware: los números de los documentos son de simulación.  <!-- SOMA_1077_OBS_CIERRE -->
- **454-459** Procesador de textos: corrector, vínculos, índice, el Maquetador dentro, convertir editable/maquetado, notas al pie.
- **467** esta puesta al día para GitHub (README, este archivo, el índice de documentos, los temas de los exportadores).
- **468-482** SOMA Horizonte: barra, Inicio, botones – □ ×, Deshacer, Todo lo abierto, Alt+Tab, columnas y pilas, el estado de
  SOMA, la matriz de pruebas y (482, opcional) la activación por defecto. Informe: `docs/HORIZONTE_FINAL.md`.
- **489** Un único escritorio: Horizonte con el panel de SOMA; la barra arriba (o abajo, en Ajustes) con el orbe de SOMA en lugar
  del campo «¿Qué quieres hacer?»; el escritorio clásico y el orbe de fondo, quitados (unas 2900 líneas menos).
- **490-491** Sin la tarjeta de consejos al iniciar (490) y fuera todo el código heredado del escritorio clásico (491: iconos en
  órbita, vórtice, capa de fondo, botones de apagar y cuadro de estado del escritorio; unas 1750 líneas menos).
- **492** Menú de GRUB: escritorio, terminal de SOMA (`soma.inicio=terminal`) o a prueba de fallos (`soma.inicio=seguro`,
  `src/core/arranque.h`); las pruebas en QEMU pasan `-smbios type=1,serial=soma-auto` para no esperar al menú.
- **483-488** Lo que se vio usando SOMA como un usuario (informe: `docs/EXPERIENCIA_DE_USO.md`): documentos que ya no se pisan
  y con nombre propio, Archivos que dice la verdad (483), el panel lateral de SOMA en lugar del orbe de fondo (484), frases en el
  buscador (485), Esc ya no saca del escritorio y el navegador para personas (486), primeros pasos sin jerga (487) y la barra con
  la IA de las aplicaciones (488).

- **493-508** Noticias por DuckDuckGo con fuentes enlazadas y el maquetador que investiga (493); la Wikipedia del pendrive (ZIM
  6.3, `._` de macOS, partes: 494); el campo del panel que crece y la conversación que se desplaza (495); la **cola** de
  peticiones con pausa en punto seguro y reanudación con lo hecho (`src/agent/cola.c`, 496); SOMA **mira la pantalla**
  (`ar_pantalla`, `src/ui/gui_pantalla.c`, 497); ventanas y panel que **se deslizan** (`hz_mov_*`, `hzp_entra/sale`, 498); Paint
  **revisa el dibujo con visión** (499); el **orbe del dictado** y la tarjeta de volumen y brillo (`clip_osd`, 500); **fondo de
  pantalla** (`src/ui/gui_fondo.c`, `fb_clear_fondo`, 501); **tema claro** (`tema_c` en `fb.c`, `hz_tema_*` en `gui.c`, 502);
  menús y panel como **cajones que brotan de la barra** al estilo de Caelestia (`hz_cajon`, `hz_cj_curva`, 503); el tema claro en
  los rectángulos redondeados y Apariencia al momento (504); **ventanas fluidas**: genio al apartar y traer (`hz_genio_apartar`,
  `hz_activa_fx`), gota al cerrar (`src/ui/gui_gelatina.c`; la gelatina del arrastre se quito en el 514), y la rueda del Procesador maquetado (505);
  las fotos de **Noticias** encuadradas (`foto_encuadra`, 506); Ajustes, Calendario y ayuda como **cajones de la barra**
  (`src/ui/gui_cajon.c`, `win->cajon`, 507); y esta puesta al día (508).
- **509-522** Uso diario: tema claro en todas las aplicaciones (509); animaciones sin frenar el ratón (510); el Correo sin repintarse
  (511); panel de SOMA y VPN (512); Wikipedia sin congelar (513, 515); sin la gelatina del arrastre (514); el Programador cierra
  llaves y paréntesis (516); más fuentes (517) y letra al cuarto de píxel (520); muchas ventanas sin tirones (518) y las tapadas
  sin pintar (519); `heap` y la versión del terminal (521); la red sin gastar CPU en reposo (522).
- **523-534** El navegador a otro nivel (plan: `docs/NAVEGADOR_ANALISIS_523.md`): rueda que no espera al motor (523), `s += x`
  lineal (524), fotograma por capas con cabeceras fijas (525), Canvas 2D (526), memoria devuelta al cerrar (527), `CSS.supports`,
  `@supports`, `clamp()` con % y CSS anidado (530), Alpine.js (531), zoom y Ctrl+F (532), JavaScript un tercio más rápido (533) y
  columnas CSS (534).
- **528, 535** Wikipedia en formato propio (`swk.c`, `swk_conv.c`), preparada en el ordenador con `zim_a_soma.py` (535); el exFAT
  recuerda dónde está cada trozo de un archivo con cadena de clusters (`cluster_at`, `g_wk` en `exfat.c`, 535).
- **529** El montón del núcleo devuelve al sistema lo que ya no usa (`kheap_recorta`, `mem.c`, con permiso del autor).
- **536-537** Seppia (Qwen4-35B-A3B), el modelo por defecto en `ejecutar.py` y en *Ajustes → IA*, con la configuración de 1M de
  contexto del lanzador del Mac y los tamaños del diálogo automáticos.
- **538** esta puesta al día para GitHub.
- **539-569** Gastar lo mínimo (informe: `docs/PARCHE_574_*`): `make perf-check` (539) y `make pixeles-ref`/`pixeles-check`
  (544: ni un píxel distinto); con todo quieto solo se repinta la barra (545); cada aplicación dice cuándo cambia (546-559); el
  escritorio espera a que pase algo (560), hilos que duermen hasta que se les avisa (561), reposo sin tic fijo (562), menos
  despertares (569). El Monitor del sistema en la barra (568).
- **570-588** Seguridad y uso diario: la terminal de texto pide la contraseña (570); fuzzers de discos, comprimidos, consolas y
  partituras (571); la IA de la red local cifrada (573); avisos en vez de sondeo (575); ring 3 en direcciones al azar (576); los
  emuladores (577) y el Compresor (588) fuera del núcleo; el reproductor aislado con MP4, H.265, MKV/WebM, MP3/FLAC/Ogg
  (579-583); reposo con la pantalla apagada (584); la caja fuerte (585); actualizar con vuelta a la anterior (586); la hora por la
  red (587).
- **589-598** Bluetooth del T480s (Intel 8265 con firmware), ratones y teclados BLE, emparejamiento seguro (589-597) y respuestas
  del modelo sin cortes (598).
- **599-612** La lista de la valoración de la 0.3: Programador sin el tope de 64 KB (599), imprimir IPP (600), accesibilidad
  (601), planificador con prioridades (602), papelera (603), permisos e indicador de privacidad (604), copias de seguridad (605),
  direcciones al azar y páginas de guarda en el núcleo (606), fuentes sin límite (607), auriculares (608), centro de avisos (609),
  registro (610), cortafuegos de entrada (611) y búsqueda global (612).
- **613-620** Carpetas compartidas SMB (613), captura en la barra (614), batería (615), grabación HD H.264 (616), pantalla
  táctil (617), pruebas al día (618), lector de huellas detectado (619: sin protocolo todavía) y emoji (620).
- **621** esta puesta al día para GitHub, y las pilas de los hilos a 384 GiB (`THREAD_STACK_BASE`): a 2 GiB chocaban con los
  registros PCI que OVMF pone ahí con 2 GiB de RAM (fallo de página al arrancar desde el 606).
- **622-631** Montaje, el editor de vídeo: modo fotogramas del decodificador aislado (622), proyecto, transiciones, títulos y
  exportar (623), la ventana (624), codificador AAC propio (625), sonido, música y atenuación (626), filtros y velocidad (627),
  deshacer, formatos vertical y cuadrado, preajustes (628), montaje automático con IA (629), miniaturas, rótulos, voz en off y
  normalizar (630) y exportar con el codificador en ring 3 (`VP_MODE_CODIFICA` de vplay, 631).
- **632-636, 639** Presentaciones: el núcleo puro (`pres_core.c`: temas, diseños, archivo `SOMA-PRES 1`, dibujo con
  antialias; 632), la ventana (633), presentar con vista del orador (634), PowerPoint de ida y vuelta, leído en mimesvc (635),
  crear con una frase (636) y tablas, gráficos, patrón (logo, pie, número), alinear y animaciones en el .pptx (639).
- **637-638** La pantalla táctil de verdad: modo ratón y Contact ID constante (637) y la ELAN 04f3:2398 del T480s, cuyos
  informes de 116 bytes ocupan dos paquetes USB (638: la transferencia pide el informe entero). `tactil descriptor` lo cuenta.
- **640** esta puesta al día para GitHub (README, este archivo, temas `montaje` y `presentaciones` de los exportadores).
- **641** la zona baja de x86_64 pasa a 96 MiB: la imagen del núcleo puede llegar a 94 MiB (`PMMC_LOWER`, `linker_x86_64.ld`).
- **642** compila con gcc 15 (el de GitHub ahora) y con gcc 12. **643** los programas grandes de ring 3 (ia, vplay, websvc, voz,
  jsrun, cc, python) y el modelo del LCM van en el módulo de arranque `programas.mod` (`tools/programas_mod.py`, `progmod.c`),
  con su SHA-256 compilada en el núcleo: la imagen x86_64 baja de 41 a 29 MiB. aarch64 los sigue llevando dentro.
- **644** las categorías de Inicio ya no se cortan a las 9 aplicaciones (`HZ_INI_FILAS` en `horizonte_catalogo.h`, con
  `_Static_assert`): toda aplicación nueva va en `her_dock_items` y en `hz_catalogo`, con al menos una categoría.
- **645** puesta al día para GitHub con máquinas fijas, el aviso de compilador nuevo y `tools/github_check.py` (ver arriba).
- **646** SOMA orquesta lo que se le pide (`docs/PARCHE_646_ORQUESTA.md`): frases en la Terminal con el resultado allí
  (`term_mision` en `gui_agente.c`), `listar` con filtros (`shell_listar.c`, `arch_lista.c`), acciones con archivos por sus
  palabras (`orquesta.c`, `ar_archivos`/`ar_accion_archivo`/`ar_compuesta` en `agent_ruta.c`), `pide` para que el modelo
  encargue partes a las aplicaciones, el prompt del bucle con `/usuario`, preguntas sobre la pantalla desde cualquier sitio (`gui_pantalla_pregunta`, `mirar pantalla`) y el LCM reentrenado y medido (la puerta lo rechaza: no instalado).  <!-- SOMA_646_ORQUESTA -->
- **647** una Terminal cómoda (`docs/PARCHE_647_TERMINAL.md`): carpeta actual (`cd`, `pwd`, `shell_cwd_get`, rutas relativas
  en `dispatch_command_usuario` con `tc_reescribe`), Tab con rutas y opciones, erratas, historial de 64 (`terminal_core.c`).
- **648** ayuda interactiva en la Terminal (`docs/PARCHE_648_AYUDA.md`): `ayuda`/`?` (`ayuda.c`, `ayuda_core.c`,
  `lcm_sugiere`) y la sugerencia atenuada de la línea (`term_set_sugerencia` en `term_ui.c`).  <!-- SOMA_647_TERMINAL --> <!-- SOMA_648_AYUDA -->
- **649** Ctrl+C y estado en vivo en la Terminal (`docs/PARCHE_649_TERMINAL_VIVA.md`): `tc_estado` (`terminal_core.c`),
  `term_set_estado` (`term_ui.c`), fase y orden en curso en `gui_prompter.c`; Ctrl+C en `gui.c`.  <!-- SOMA_649_TERMINAL_VIVA -->
- **650** la CI de macOS en verde y vigilada (`docs/PARCHE_650_CI_MAC.md`): `sprintf` fuera de las pruebas, `salto.h` en
  `mate.c`, `audit.py` con la comprobación del Mac, `make comprueba-mac` y `make comprueba-arm` (`tools/ci_mac/`).  <!-- SOMA_650_CI_MAC -->
- **651** el historial de la Terminal (`docs/PARCHE_651_HISTORIAL.md`): `tc_hist_*` (`terminal_core.c`), sugerencia y Ctrl+R
  (`term_cola` en `term_ui.c`, `term_busca_tecla` en `gui_ventanas.c`), `/etc/terminal_historial.txt`.  <!-- SOMA_651_HISTORIAL -->
- **652** paginación y `help` (`docs/PARCHE_652_PAGINA.md`): `tc_scroll_para` (`term_core.c`), `term_pagina_*` (`term_ui.c`),
  `help_categories` sin «Otros» y la primera página de `help` (`shell.c`).  <!-- SOMA_652_PAGINA -->
- **653** `rm` a la Papelera y `deshaz` (`docs/PARCHE_653_DESHAZ.md`): `deshaz_core.c`, `cmd_deshaz`/`deshaz_anota`
  (`shell_archivos.c`), `mv` en Mi unidad con `vfs_unid_rename`.  <!-- SOMA_653_DESHAZ -->
- **654** la línea en color y el uso en vivo (`docs/PARCHE_654_COLOR.md`): `tc_colorea`, `tc_pista_uso` (`terminal_core.c`),
  `term_set_color_fn`/`term_set_pista_fn` (`term_ui.c`), `term_tipo_palabra`/`term_pista` (`gui_ventanas.c`).  <!-- SOMA_654_COLOR -->
- **655** errores en rojo y `?` (`docs/PARCHE_655_ERRORES.md`): `ay_es_error`, `ay_pide_explicacion` (`ayuda_core.c`),
  `tc_corrige_args` (`terminal_core.c`), `ayuda --error` y `ayuda_anota_error` (`ayuda.c`).  <!-- SOMA_655_ERRORES -->
- **656** tuberías en lenguaje natural (`docs/PARCHE_656_TUBERIA.md`): `tc_tuberia_ia` (`terminal_core.c`),
  `shell_tuberia_ia`/`shell_tuberia_ia_hace` (`shell.c`), en segundo plano (`tbg_is_slow`).  <!-- SOMA_656_TUBERIA -->
- **657** alias y `cd` con memoria (`docs/PARCHE_657_ALIAS.md`): `tc_alias_*`, `tc_frec_*` (`terminal_core.c`), `cmd_alias` y
  las visitas en `cmd_cd` (`shell_listar.c`), expansión en `dispatch_command_usuario`.  <!-- SOMA_657_ALIAS -->
- **658** el menú de Tab (`docs/PARCHE_658_MENU.md`): `tc_menu_*` (`terminal_core.c`), `term_menu_*` (`term_ui.c`),
  `term_menu_desc` (`gui_ventanas.c`).  <!-- SOMA_658_MENU -->
- **659** progreso y Ctrl+C en lo largo (`docs/PARCHE_659_PROGRESO.md`): `shell_progreso_*` (`shell.c`), `tc_barra`
  (`terminal_core.c`); `comprimir`/`extraer` en segundo plano.  <!-- SOMA_659_PROGRESO -->
- **660** bloques (`docs/PARCHE_660_BLOQUES.md`): `tc_replace_id`/`tc_text_range` (`term_core.c`), `term_bloque_fin` y
  `copia_bloque` (`term_ui.c`).  <!-- SOMA_660_BLOQUES -->
- **661** doble clic en la salida (`docs/PARCHE_661_CLIC.md`): `term_set_abrir_fn` (`term_ui.c`), `term_abre_palabra` y
  `term_orden_visible` (`gui_ventanas.c`).  <!-- SOMA_661_CLIC -->
- **662** `? <orden>` explica sin ejecutar (`docs/PARCHE_662_EXPLICA.md`): `explica_orden` (`ayuda.c`).  <!-- SOMA_662_EXPLICA -->
- **663** la siguiente orden sugerida (`docs/PARCHE_663_SIGUIENTE.md`): `tc_siguiente` (`terminal_core.c`).  <!-- SOMA_663_SIGUIENTE -->
- **664** CSV y Markdown con formato en `cat` (`docs/PARCHE_664_VISTA.md`): `tc_csv_tabla`, `tc_md_terminal`
  (`terminal_core.c`), `shell_en_tuberia` (`shell.c`).  <!-- SOMA_664_VISTA -->
- **665** respuestas de SOMA con formato y aviso al terminar (`docs/PARCHE_665_AVISOS.md`): `term_mis_texto`, `tbg_show`,
  `agent_turn_finish` (`gui_agente.c`).  <!-- SOMA_665_AVISOS -->
- **666** recetas (`docs/PARCHE_666_RECETAS.md`): `alias -u N`, `tc_hist_ultimas`, `tc_receta_paso`; alias con `;` paso a paso
  en `dispatch_command_usuario`.  <!-- SOMA_666_RECETAS -->
- **667** la carpeta actual entre reinicios (`docs/PARCHE_667_SESION.md`): `/etc/terminal_cwd.txt`.  <!-- SOMA_667_SESION -->
- **668** sinónimos de otros sistemas y en castellano (`docs/PARCHE_668_SINONIMOS.md`): `tc_sinonimo` (`terminal_core.c`),
  `abrir` (`shell_listar.c`), `gui_abre_archivo` (`gui_ventanas.c`).  <!-- SOMA_668_SINONIMOS -->
- **669** lo de Linux funciona (`docs/PARCHE_669_UNIX.md`): `tc_unix`, `tc_secuencia` (`terminal_core.c`), secuencias y tuberías
  en `dispatch_command_usuario`, comodines y `cp -r` (`shell_archivos.c`).  <!-- SOMA_669_UNIX -->
- **670** Ctrl+F (`docs/PARCHE_670_BUSCAR.md`): `tc_busca`/`tc_cuenta` (`term_core.c`), `term_busca*` (`term_ui.c`),
  `term_busca_pantalla` (`gui_ventanas.c`); Ctrl+F = 6 con Ctrl (`keyboard_last_mods`).  <!-- SOMA_670_BUSCAR -->
- **671** confirmar (`docs/PARCHE_671_CONFIRMA.md`): `tc_peligrosa`/`tc_respuesta_si` (`terminal_core.c`); `shell_confirma_on`,
  `shell_confirma_propone`/`_pendiente`/`_quita` (`shell.c`, en `dispatch_agent_command`); pregunta en `gui_agente.c`
  (`term_mis_pregunta`), respuesta en `gui.c`.  <!-- SOMA_671_CONFIRMA -->
- **672** dictado (`docs/PARCHE_672_DICTADO.md`): `tc_dictado` (`terminal_core.c`), en `her_voz_type_text` (`gui_voz.c`) si la
  Terminal tiene el foco; `escritorio dictado texto <frase>` lo simula (`her_voz_simula`).  <!-- SOMA_672_DICTADO -->
- **673** pestañas (`docs/PARCHE_673_PESTANAS.md`): `term_nueva`/`term_pestana_otra` (final de `gui_horizonte.c`, con columnas y
  pilas); `live_on` y el prompt, uno por sesión (`term_ui.c`).  <!-- SOMA_673_PESTANAS -->
- **674** variables (`docs/PARCHE_674_VARIABLES.md`): `tc_var_*`, `tc_for`, `tc_shell_no` (`terminal_core.c`), en
  `dispatch_command_usuario` (`shell.c`); `shell_glob` (`shell_archivos.c`).  <!-- SOMA_674_VARIABLES -->
- **675** principiante (`docs/PARCHE_675_PRINCIPIANTE.md`): copia/mueve X a Y en `tc_sinonimo`; barra final = carpeta
  (`tc_reescribe`, `arch_destino_carpeta`); `du` en Mi unidad = `listar -r -c`; nombre de carpeta = cd.  <!-- SOMA_675_PRINCIPIANTE -->
- **676** intermedio (`docs/PARCHE_676_INTERMEDIO.md`): `tc_redir_ruta`, `tc_glob_secuencia` (`terminal_core.c`); `>>` en la
  redireccion de `dispatch_command`; `shell_grep_callado` (`shell_archivos.c`).  <!-- SOMA_676_INTERMEDIO -->
- **677** experto (`docs/PARCHE_677_EXPERTO.md`): `tc_cut/tc_sed/tc_awk/tc_tr/tc_seq` (`terminal_core.c`), órdenes en
  `shell_utilidades.c`; `grep -c/-v`; `--help` en `dispatch_command_usuario`; alias antes que `tc_sinonimo` (`gui.c`).  <!-- SOMA_677_EXPERTO -->
- **678** diario (`docs/PARCHE_678_DIARIO.md`): «lee X» suave (`agent_ruta.c`, `orquesta.c`); `lcm_hay_pendiente` y la
  respuesta desde la Terminal (`gui.c`, `gui_agente.c`); frases peligrosas preguntan.  <!-- SOMA_678_DIARIO -->
- **679** pestañas vivas (`docs/PARCHE_679_PESTANAS_VIVAS.md`): `term_set_estado_en` (`term_ui.c`), Ctrl+C por pestaña y
  `term_cola_tick` (`gui.c`, `gui_agente.c`).  <!-- SOMA_679_PESTANAS_VIVAS -->
- **680** memoria (`docs/PARCHE_680_MEMORIA.md`): `term_core` con anillo de bytes (`arena`, `reserva`, `TC_RAW` 512,
  `TC_LINES` 1500); sin cache de pixeles en ventanas tapadas en una pila (`her_bc_baseline`).  <!-- SOMA_680_MEMORIA -->
- **682** CI (`docs/PARCHE_682_CI.md`): el LCM no toca variables de `shell.c` (la prueba del LCM se enlaza sin él):
  `lcm_confirmado` en `lcm_soma.inc`, mirado por `dispatch_agent_command`.  <!-- SOMA_682_CI -->
- **681** quieta (`docs/PARCHE_681_QUIETA.md`): `term_ui_version` sin parpadeo tras 10 s o sin foco (`term_cursor_vivo`,
  `term_ui_foco`); latido de seguridad cada 4 s en reposo (`hz_lq_basta_barra`).  <!-- SOMA_681_QUIETA -->
- **683** edición (`docs/PARCHE_683_EDICION.md`): `tc_edita`/`tc_bang` (`terminal_core.c`); bit 4 = tecla especial en
  `kbd_mod` (`console.c`); el bloque en `gui.c` tras Ctrl+R.  <!-- SOMA_683_EDICION -->
- **684** parecido (`docs/PARCHE_684_PARECIDO.md`): `tc_ruta_parecida` (`terminal_core.c`), tras un error en `gui.c`.  <!-- SOMA_684_PARECIDO -->
- **685** colores (`docs/PARCHE_685_COLORES.md`): `tc_colorea_ls` (`terminal_core.c`) en la salida de ls/listar (`gui.c`).  <!-- SOMA_685_COLORES -->
- **686** subórdenes (`docs/PARCHE_686_SUBORDENES.md`): `tc_subordenes`/`tc_completa_sub` (`terminal_core.c`), antes de
  `tc_completa` en el Tab de `gui.c`.  <!-- SOMA_686_SUBORDENES -->
- **687** unix2 (`docs/PARCHE_687_UNIX2.md`): `tc_fecha` (`terminal_core.c`) en `hora_cmd`; `history N`; `AL_TAMANO` (`arch_lista`).  <!-- SOMA_687_UNIX2 -->
- **688** sort (`docs/PARCHE_688_SORT.md`): `tc_sort_compara` (`terminal_core.c`) en `cmd_sort`; sort es tipo `C` en `tc_reescribe`.  <!-- SOMA_688_SORT -->
- **689** CI (`docs/PARCHE_689_CI.md`): `tools/fault_check.py` (terminal GUI) al día con la paginación del 652; `make ci-nucleo`
  = el trabajo kernel-boot x86_64 de GitHub. **Antes de entregar una tanda de parches: `make ci-nucleo`.**  <!-- SOMA_689_CI -->

- **690-701** Consolas: Atari 2600 (690-691) y Neo Geo (692-694: sonido YM2610, .zip de MAME; sin CMC) emulados en su proceso de
  ring 3 (`emusvc`, `emu_abi.h` v3); modos de imagen (695, `emu_filtro.c`, en el proceso de la partida); la **Juegoteca** (696-701):
  la enciclopedia se escribe en `src/apps/juegoteca/<consola>.txt` (sinopsis propias, nunca copiadas) y se compila con
  `tools/juegoteca_gen.py`; la ventana en `md_juegoteca.inc`; las carátulas (`jt_caratula.c`) se decodifican en imgdec y se
  descargan por netsvc en un hilo, sin bloquear; las órdenes, `megadrive juegoteca|busca|nota|favorito|estado|apunta|caratulas`.
  `make consolas-check` las juega todas en QEMU.  <!-- SOMA_701_JUEGOTECA_ORDENES -->
- **703-716** Consolas nuevas, cada una con su CPU y su prueba hecha con un ensamblador de verdad (`tests/asm/`): SG-1000 (703),
  ColecoVision (704), MSX (705), PC Engine (706), Game Boy y Color (707), Atari 7800 (708), WonderSwan (709), Game Boy Advance
  (710), 32X (711), Lynx (712), Neo Geo Pocket (713), Neo Geo CD (715) y Mega-CD (716). **714** el catálogo completo
  (`tools/juegoteca_catalogo.py`, `src/apps/juegoteca/catalogo/<clave>.tsv`).
- **717-735** la experiencia: fluidez de la Mega Drive (718) y de la Lynx (719), una sola carpeta de ROM `/modelos/roms` con una
  subcarpeta por consola (720, 732), juegos libres de un clic con SHA-256 (721, `libres.tsv`), iconos vectoriales
  (`md_iconos.inc`, 722), crear juegos de Mega Drive en Python (`mdpy*`, 723), el **jugador** («quiero jugar al Sonic»,
  `jugador.[ch]`, 726), todo con el mando y menú de pausa (727), cajas de la época (728), sinopsis (730, `juegoteca_auditoria.py`
  la vigila), el **Deconstructor** de Game Boy y Mega Drive (731, 734, `decosvc` en ring 3), el gestor de descargas (733).
- **736** Amstrad CPC y **744** Commodore 64 (`cpc*.c`, `c64*.c`; sus pruebas generan ROM sintéticas con
  `tests/c64_prueba_744.py`). Las ROM de verdad de esas máquinas **no se suben**: para probar, en `/tmp` y por argv.
- **737-743** miles de ROM: la lista guardada se abre al momento (737), ROM dentro de `.zip` (738), miniaturas (739), carpetas
  enteras (740, `LIB_DIR_MAX`), búsqueda poco a poco en un hilo de fondo (742), y al jugar se pinta solo la imagen
  (`md_app_render_rapido`, 743). **741** C-BIOS (libre) va dentro: `third_party/cbios`, `emu_bios_libres.[ch]`.
- **745-749** revisión de Consolas desde el jugador: **746** `test_mdapp_372` comprueba en 800×600, 1100×760 y 1920×1080 que
  textos, botones e imágenes no se cruzan ni se cortan (`zona()`, `mira_solapes`): toda pantalla nueva de Consolas debe pasarla;
  **747** bienvenida en pasos, juegos del catálogo aparte (`g_sep`), controles al empezar (`guia_pon`), aviso de BIOS
  (`bios_falta`, `aviso_bios`); **748** caché del catálogo (`cc_asegura`) y contador de saltos (`g_saltados`, `g_perdidos`);
  **749** campos de varias líneas proporcionales (`tfield.prop`). `tf_render` devuelve el recorte de quien lo pinta.
- **750** puesta al día para GitHub (README, este archivo, exportadores) y `github_check --completo --clang`.
- **751-752** un commit por parche (`aplicarparches.py` con `git am`, nunca a medias) y `publicar.py` (comprueba y `git push`; en el
  Mac compila en Docker). La imagen del pendrive va en las Releases de GitHub: el historial se limpió de las 40 imágenes viejas
  (`git filter-repo`, de 629 MB a 37 MB).  <!-- SOMA_751_PUBLICAR --> <!-- SOMA_752_PUBLICAR_MAC -->
- **753** empezar una sesión de cero: `docs/EMPEZAR_SESION.md` (el mensaje del autor), `tools/prepara_sesion.sh` y este archivo.
- **756-758** la CI del Mac: `test_gestor_app_733` se omite allí; las pruebas de red llevan el cortafuegos de mentira
  (`tests/stubs_cf_off.c`); y `tools/mac_check.py` compila y enlaza las pruebas como en el Mac en cada parche (`github_check.py`)
  y, con el `cc` del Mac, en `publicar.py` (758: en una carpeta temporal propia; una herramienta nunca escribe en una carpeta
  fija que en otro equipo puede no existir).
- **759** medir las consolas: `make banco-emu` (ms por cuadro de la Super Nintendo y de cada modo de imagen, con la ROM pesada
  `tests/snes_banco_759.py`) y `megadrive medir` en SOMA (tirones en pantalla, coste de emular y filtrar, sonido). Antes de
  tocar la velocidad de una consola o de un modo de imagen, medir con los dos y comparar después. Plan (aplazado por el autor,
  sin número todavía): el ritmo con sonido, los modos de imagen (el CRT) y la imagen de la SNES (`docs/PARCHE_759_BANCO_SNES.md`).
- **795** el ritmo con sonido (`emu_ritmo.h`): en `emu_hilo` manda siempre el reloj; lo que dura un cuadro sale de las muestras
  que da la consola (por eso la consola da sonido siempre) y el sonido se remuestrea ±0,5 % para quedarse a `ER_OBJETIVO_MS`. La
  partida no espera nunca a la tarjeta.  <!-- SOMA_795_RITMO -->
- **796** el camino del cuadro: el nucleo 0 es cooperativo, asi que nada que se haga en el escritorio mientras se juega puede
  esperar en bucle sin ceder (`fb_espera_retrazo` cede y tiene tope); con solo fps nuevos se repinta la barra (`g_solo_barra`); la
  memoria del cartucho se escribe en el hilo `consolas-sram` (`guarda_sram_fondo`).  <!-- SOMA_796_CAMINO -->
- **797** el CRT con su tabla por tamano (`crt_tabla`, en `tmp` y `crt_m`) y los modos de imagen por filas en dos nucleos
  (`ef_prepara`/`ef_filas`; en `emusvc.c`, `lanza_mitad`/`filtra_cuadro`). Un modo nuevo que solo mire su fila de origen se
  reparte solo; si necesita una pasada sobre toda la imagen, `ef_prepara` debe devolver 0. `EMU_VERSION` 8.  <!-- SOMA_797_CRT -->
- **798** la Juegoteca: las cajas sin caratula se guardan dibujadas (`pinta_caja_guardada`, 64, por tamano y tema); `fb_line_aa`
  solo hace la raiz en el borde. Un tic de la ventana nunca debe pedir repintar en cada latido (8 ms) para un parpadeo: solo
  cuando cambia la fase.  <!-- SOMA_798_JUEGOTECA_FLUIDA -->
- **800** `escritorio medir` (`esc_medida.c`) y `make banco-escritorio` (`tools/escritorio_banco.py`): antes y despues de tocar el
  escritorio, medir. Toda ventana se pinta con `her_pinta_app(APP_…)` (= `her_render_app_body`): no llamar a la funcion de pintar de
  una aplicacion directamente desde `gui.c`.  <!-- SOMA_800_ESCRITORIO_MEDIR -->
- **801** el latido (`gui_latido.c`): el raton dentro del cuerpo de una ventana no cuenta en la firma; la ventana de arriba que se
  pinta sola pone la firma al dia (`hz_lq_arriba_pintada`); elegir sesion de Terminal no sube su version. Lo que se dibuje encima de
  las ventanas en el latido despues de ellas (hoy solo el dock) tiene que entrar en `dock_pisa` o equivalente. `escritorio latido`
  dice por que un latido fue completo; `escritorio raton X Y [rueda N]` para las pruebas.  <!-- SOMA_801_LATIDO_JUSTO -->
- **802** la Juegoteca por trozos (`md_app_render_parcial`): lo que se pinte distinto segun el raton en Consolas tiene que
  apuntarse con `zs_pon` (si no, no se repinta al moverse el raton), y todo cambio que no sea raton ni rejilla, hacer `++g_ver`
  (sin `g_ver_seg++`). Las zonas de clic y los recortes guardados, con `fb_get_clip_logico`. Comprobar con
  `make banco-escritorio BANCO_ARGS="--antes 'megadrive parcial comprueba'"` (0 distintas).  <!-- SOMA_802_JUEGOTECA_PARCIAL -->
- **803** con transparencia el latido tambien tiene firma; pero una ventana translucida que se pinta sola no pone la firma al dia
  (`hz_lq_arriba_pintada`): su mezcla en el bufer no queda igual. Probar cambios del escritorio tambien con
  `--antes 'escritorio opacidad 85'` y `--compara` sin el Monitor (`--ventanas`), y en reposo con `--quieto`.  <!-- SOMA_803_LATIDO_TRANSPARENTE -->
- **804** al recomponer, la ventana de arriba al dia se pone de la pantalla (`her_ca_*` en `gui_fotograma.c`, `fb_vigila` en
  `fb.c`). Quien dibuje en el bufer sin `fb_damage` (o con `vg_calla`) lo rompe: todo dibujo tiene que avisar del dano. Lo que
  pinte encima de la ventana activa fuera de la recomposicion, igual. Comprobar con
  `make banco-escritorio BANCO_ARGS="--antes 'escritorio cuerpo comprueba'"` (0 distintas).  <!-- SOMA_804_CUERPO_AL_DIA -->
- **805** `HER_MAX_WINDOWS` 24 y `HER_MINIMIZED_MAX` 32 (`HZ_MRU_MAX` tiene que ser al menos la suma). Toda reserva de copia de
  ventana pasa por `her_bc_cabe` (presupuesto: un octavo de `kheap_max_bytes`). Lo que no se pueda hacer por un limite se dice con
  `her_hint_msg`, nunca un `return` callado.  <!-- SOMA_805_VENTANAS_DE_SOBRA -->
- **806** el bucle del escritorio cuenta en que se va cada vuelta (`her_vl[]` en `gui.c`). Una espera nueva del escritorio va con
  `her_duerme*` (o suma su parte en `her_vl`), no con `thread_sleep` a pelo: si no, sale en «el resto».  <!-- SOMA_806_VUELTA_LENTA -->
- **807** recomponer por zona (`her_refresh_zona`, `fb_zona`). Todo lo que escriba en el bufer durante una recomposicion tiene que
  respetar el recorte (o `fb_zona_rect`); lo que no pueda, marcar `zona_fallo` o no hacerse con zona. Comprobar con
  `make banco-escritorio BANCO_ARGS="--antes 'escritorio zona comprueba'"`, tambien con `--antes 'escritorio opacidad 85'`.  <!-- SOMA_807_RECOMPONER_ZONA -->
- **808** lo que la ventana de arriba pinte ella sola fuera de `her_pinta_directa` (otro camino rapido como el de Consolas) tiene que
  apuntarse con `fb_tr_fuerza` antes de `hz_lq_arriba_pintada`; si no, con transparencia quedan puntos sin mezclar.  <!-- SOMA_808_MEZCLA_JUSTA -->
- **809** quien tenga el turno de pantalla (`gui_enter` / `gui_turn_begin`) no debe hacer nada lento con el (red, disco grande,
  pensar el agente): el escritorio espera. `escritorio latencia` dice el turno mas largo; `make donde DIR=0x...`, de donde.  <!-- SOMA_809_TURNO_QUIEN -->
- **810** para esperar algo con el turno del agente cogido (sin dibujar), `gui_turno_respira(ms)`, no `thread_sleep`: devuelve la
  pantalla mientras. Las animaciones con el turno, con un numero de pasos acotado.  <!-- SOMA_810_TURNO_CORTO -->
- **811** algo nuevo en el bucle del escritorio (`gui.c`) va entre dos marcas `VRM("...")` con nombre propio: si no, su tiempo sale
  en `escritorio latencia` a nombre del tramo de al lado.  <!-- SOMA_811_RESTO_DONDE -->
- **812** el bucle del escritorio no llama a `thread_yield` directo: `her_cede()` (lo cuenta y apunta quien uso la CPU mientras).
  Dormir, con `her_duerme`.  <!-- SOMA_812_CEDER_QUIEN -->
- **813** Modelado 3D (`m3d*.c`): el modelo (`m3d.c`), el dibujo (`m3d_vista.c`), la IA (`m3d_ia.c`) y la ventana (`m3d_gui.c`).
  Sin `float` ni `double` (milimetros enteros y Q16; lo vigila `test_modelado_813.py`). El formato `.s3d` es el que escribe la IA:
  una clave nueva se anade en `atributo()` de `m3d.c`, en `m3d_escribe_obj` y en el prompt (`M3D_IA_SISTEMA`); una pieza nueva, en
  `enum m3d_tipo`, `TIPO[]`, `prim_init` y el prompt. Lo que la IA debe cumplir lo comprueba `m3d_problemas`.  <!-- SOMA_813_MODELADO_3D -->
- **938** la barra se esconde como el dock (`hz_barra_auto`): las ventanas tienen toda la pantalla (`hz_area_util`); lo que no debe
  ir nunca debajo de la barra (iconos del escritorio, cajones) usa `hz_area_barra`. Una solapa escondida tiene su geometria fuera
  de la pantalla (`hz_geom_actual` la corre): saber si un punto cae en la barra es `hz_en_barra`/`hz_raton_barra`, nunca
  `hz_dentro(g.barra, ...)` ni `hz_y_en_barra`. Repintar la barra sola es `hz_barra_repinta` (encima de las ventanas recompone su
  franja); lo que se pinte solo sobre la ventana de arriba mira `hz_barra_pisa` como `dock_pisa`.  <!-- SOMA_938_BARRA_ESCONDIDA -->
- **940** KPTI: lo que se ejecute con el CR3 de un proceso (entrada de interrupciones, de `syscall`, la vuelta a ring 3) va en
  `.kpti_texto`, y lo que toque ahi, en la vista de usuario (`kpti_mapea`). Ningun camino vuelve a ring 3 con su propio `iretq`:
  salta a `kpti_iret` (o al `sysretq` de `usermode.c`). Una puerta nueva de la IDT que pueda llegar desde ring 3 entra por un stub
  de `boot.s` (o una `KPTI_IPI`); un vector IST nuevo se anade a `KPTI_ES_IST`. La pila de entrada de un nucleo se pone con
  `kpti_pon_rsp0`, nunca escribiendo `tss.rsp0`. Lo vigila `test_kpti_940.py`.  <!-- SOMA_940_KPTI -->
- **941** en `fop.c` nada se borra antes de que lo nuevo este en su sitio: el viejo se aparta (renombrado o copia) con un nombre de
  `nombre_aparte` (nunca se borra un temporal que ya estuviera) y vuelve si algo falla. El sistema de archivos de
  `test_fop_762.c` no renombra fuera de `/a` y `/b`, como RamFS y FAT.  <!-- SOMA_941_REEMPLAZO_SEGURO -->
- **946** en cada vuelta de un parche, `make comprueba` (segundos); antes de entregarlo, `tools/github_check.py` una vez (ya incluye
  `mac_check` y las dos arquitecturas).  <!-- SOMA_946_COMPRUEBA_CAMBIOS -->
- **949** una aplicacion que pinta seguido (video, arrastres) guarda lo que no cambia y pinta solo lo que se mueve
  (`montaje_gui_render`); su `*_version` es la de lo que ya pinto su tic. En el latido, la barra va con `hz_barra_late`, no
  con `hz_barra_repinta`.  <!-- SOMA_949_MONTAJE_AGIL -->
- **951** los avisos (`clip_toast`) y todo lo que se ve van con `si_text*` (tildes y simbolos), nunca con `font_draw_string`.
  Una palabra recortada se corta por letras, no por bytes. Una aplicacion se llama igual en el panel, en su titulo y en los
  avisos.  <!-- SOMA_951_USO_DIARIO -->
- **952** los textos que se ven en una ventana o en un aviso van con tildes y enes (`"p\303\241gina"`); los comentarios, los
  nombres de ordenes, las claves de archivos y los registros siguen en ASCII. Lo mira `test_tildes_952`.  <!-- SOMA_952_TILDES
- **953** una aplicacion con documentos propios da `X_cambiada()`, `X_ruta()` y `X_salva(ruta)` y se apunta en
  `salvo_lista`/`salvo_uno` (`gui_salvo.c`) y en `her_inst_dirty`. Guardar sin preguntar nunca pisa un archivo que no sea el
  suyo.  <!-- SOMA_953_A_SALVO -->
- **954** lo que se dibuje encima de todo (avisos, tarjetas) no sale con `gui_bloqueo_activo` (`clip_tapa`), y una tecla
  global pulsada mientras no se atendia no actua despues.  <!-- SOMA_954_LLAVE -->
- **955** lo que se ve se prueba usandolo: `python3 tools/soma_viva.py arranca` (10 s) y luego `hace "raton ...; clic; escribe
  ...; foto a"` sin volver a arrancar. Antes de entregar algo del escritorio, `mono --semilla N`.  <!-- SOMA_955_SOMA_VIVA -->
- **958** en la receta de `make test`, un `$(MAKE)` lleva siempre objetivo; `pruebas_rapidas.py` conserva la linea entera
  (`orden_make`). Un objetivo nuevo que deba ir en un Mac sin compilador cruzado se apunta en la lista de
  `SOMA_MAC_NO_TOOLCHAIN`.  <!-- SOMA_958_CI_MAKE -->
- **959** el navegador se prueba con el motor de verdad en Linux: `sh tools/banco_web/motor.sh` (20 s la primera vez) y
  `build/banco/motor pagina.html -o x.ppm -D -e "js"`. Cada arreglo lleva su página en `tests/web/NNN_*.html`, que se
  comprueba sola (`tests/test_motor_web_959.py [filtro] [--chrome]`). Del 959 en adelante, los parches del navegador tocan
  `web_net.c`, `web_page.c`, `websvc.c`, `web_r3.c/.h` y `web_r3_abi.h` (protegidos) con permiso del autor (22/12/2026); los
  demás protegidos, no.  <!-- SOMA_959_NAVEGADOR_DIAGNOSTICO -->
- **963** lo que se pinta girado o en grupo pasa por `web_capas.inc` (`fb_capa_mete`/`fb_capa_saca`, que se anidan). El banco
  (`motor.sh`) pinta con `drivers/fb.c`: sus capturas son las de SOMA.  <!-- SOMA_963_TRANSFORMA -->
- **965** fondos, bordes, esquinas y sombras se dibujan en `web_fondo.inc` (por filas, con `fb_mezcla_pre`); lo que se lee de
  la hoja, en `web_pintura.inc` (`st->fo` son los textos, `st->fon` lo ya convertido). Una prueba de dibujo se hace con `<!--
  pixeles x,y,rrggbb -->` en su página de `tests/web`, con los colores que da Chrome.  <!-- SOMA_965_PINTURA -->
- **966** las capas, las variables declaradas y los contenedores están en `web_capasl.inc`; el orden de dos reglas lo decide
  solo `regla_clave`.  <!-- SOMA_966_HOJAS -->
- **967** flex y rejilla están en `web_flex.inc`: cada elemento se mide (`mide`) y luego se coloca (`coloca`), y las dos cosas
  se recuerdan. Las pistas se leen en `web_pistas.inc`. Un fallo de colocación se arregla añadiendo su caso a
  `tests/web/967_maqueta.html` con lo que mide Chrome.  <!-- SOMA_967_MAQUETA -->
- **968** lo que falta del lenguaje y se puede escribir en JavaScript va en `src/apps/web_js_base.js` (se carga el primero).
  Los símbolos son cadenas que empiezan por los bytes `\377\376`: nunca se comparan con `@@`. Una corrutina suspendida no es
  raíz del recolector (`js_co_gc_vivas`). Un fallo del lenguaje se arregla añadiendo su fila a `tests/web/968_lengua.html` con
  lo que da Chrome.  <!-- SOMA_968_LENGUA -->
- **969** la selección de una página es `doc->rsel` (posiciones del DOM); `wl_sel_del_dom` la lleva a la pantalla y
  `wl_sel_al_dom` al revés. Los trozos vivos (`Range`) se ponen al día en `web_html.c`: quien cambie el texto de un nodo por
  otra vía tiene que llamar a `wd_texto_cambia`. Lo que hace cada tecla está en `src/apps/web_js_edita.js`. Una prueba puede
  pedir teclas y ratón de verdad con `ORDEN()` (`tests/web/comun.js`).  <!-- SOMA_969_EDITAR -->
- **970** el ratón de una página entra por `wp_raton` (`src/apps/web_raton.inc`): mover, pulsar, soltar, salir y menú; la
  rueda, por `wp_rueda`. `p->rat_no` a 1 significa que la página se ha quedado con el arrastre y no se selecciona texto. Un
  suceso que nadie escucha no llega a JavaScript (`js_dom_escucha`)  <!-- SOMA_970_RATON -->
- **971** lo que un navegador actual ofrece y no es de otra parte va en `src/apps/web_js_apis.js`, y solo si funciona (no se
  anuncia WebGPU ni WebRTC). Las listas del DOM (`children`, `getElementsBy...`) son `JC_ARGS` con `flag 4`: antes de
  mirar `el[]` hay que llamar a `LISTA_AL_DIA`. Todo cambio del árbol o de un atributo sube `wd_gen`  <!-- SOMA_971_COMPAT -->
- **972** la validez de un campo se calcula en un solo sitio (`wf_validez`, `src/apps/web_valida.inc`): la usan el script, el
  CSS (`:invalid`) y el envío. Los estados nuevos de un nodo van en `f2` (`F2_*`), porque `flags` está llena. Quien cambie lo
  escrito o elegido en un campo llama a `campo_cambia`; quien cambie el foco, a `wd_foco`  <!-- SOMA_972_CONTROLES -->
- **973** el cuerpo de una función puede estar sin analizar (`fi->pz`): quien vaya a leer `f->b`, `strict`, `has_await` o
  `ncap` de una función llama antes a `js_analiza`. El texto de un script tiene que durar lo que sus funciones: `js_fuente` lo
  guarda en el montón del script  <!-- SOMA_973_PEREZOSO -->
- **974** un ámbito nace con todo lo que va a declarar (`struct jlx`): nadie añade variables después, salvo `eval` directo
  (`fi->dinamico`) y `with`. Los identificadores recuerdan cuántos ámbitos hay que subir y en qué posición están
  (`ident_local`). Quien cree un ámbito en la pila deja `rt->stop` como estaba  <!-- SOMA_974_AMBITOS -->
- **975** quien ponga el valor de un campo desde el teclado pasa por `set_value`, que deja la selección a cero. Los campos de
  formulario se estiran en flex y grid (`estirable`); las imágenes, no  <!-- SOMA_975_RETOQUES -->
- **976** para medir o recorrer texto en el navegador se usa `wf_sig` o `wf_width64`, nunca código a código: un emoji puede
  ser una serie de códigos. Dónde se corta una línea lo dice `pieza` (web_layout.c), igual al medir y al colocar. Las letras
  de respaldo van en `src/user/web_letras.c`, solo en el proceso del navegador, comprimidas  <!-- SOMA_976_EMOJI -->
- **977** las cuentas de `crypto.subtle` van en `web_js_cripto.c` (`__cri`, que se borra antes de que corra la página) y los
  formatos y permisos en `web_js_cripto.js`. Una página nunca puede leer una clave no exportable  <!-- SOMA_977_CRIPTO -->
- **978** el orden de pintado lo decide `web_orden.inc` (contextos de apilamiento); `pinta_capas` y `mira_capas` recorren la
  misma lista, una para pintar y otra para el clic. Lo que tenga que salir por encima de toda la página va en `d->sup`
  (`wd_encima`), nunca con un z-index grande. Si algo puede recibir clic o foco se pregunta a `wl_inerte`  <!-- SOMA_978_ORDEN
- **979** un `<svg>` de la página se dibuja desde sus nodos (`web_svgdom.inc`), no desde un texto. El dibujante
  (`web_svg2.inc`) no sabe de páginas: todo lo que necesita se lo da `svg_ganchos`. Pintar, buscar qué hay en un punto y medir
  usan el mismo recorrido (`S->modo`)  <!-- SOMA_979_SVG -->
- **980** en el documento, textos y valores de atributos se piden con `wd_cad` y se devuelven con `wd_cad_tira`, nunca con
  `wa_strndup`. Los nodos sueltos y sus estilos los libera `wd_recicla` (`web_mem.inc`) entre tareas; quien guarde un `struct
  wnode *` de una tarea a otra tiene que apuntarlo en `mem_protege`  <!-- SOMA_980_MEMORIA -->
- **981** `filter`, `backdrop-filter`, `clip-path`, `mask` y `mix-blend-mode` se leen en `web_efes.inc` y se dibujan en
  `web_efecto.inc`: la caja se pinta aparte y se le aplica todo en el orden de la norma (filtros, recorte, máscara, opacidad,
  mezcla). Un estilo creado fuera de la cascada tiene que llamar a `ef_fija` además de a `fo_fija`  <!-- SOMA_981_EFECTOS -->
- **982** un WebSocket corre entero en su corrutina (`web_ws.inc`, solo en el proceso del navegador) y deja lo que llega en
  una lista; al JavaScript se lo da `ws_reparte` (`web_red.inc`) en el bucle de la página. `URL` y `URLSearchParams` son
  `web_js_url.js`  <!-- SOMA_982_WEBSOCKET -->
- **983** `alert`, `confirm` y `prompt` paran el script en `host_dialogo` (`web_dialogo.inc`), que da vueltas en
  `wp_dlg_gira`. Mientras tanto la página no recibe órdenes: en `dialogo_gira` (websvc.c), una orden nueva que toque la página
  tiene que esperar en `s_luego`  <!-- SOMA_983_DIALOGOS -->
- **984** el proceso del navegador guarda una `struct wpage` por pestaña (`web_ventanas.inc`); la interfaz elige la que se ve
  con `W3C_PESTANA`. Todo lo que sea de una página va en su `wpage` o apunta a ella: nada de estado global «de la página».
  Antes de mandar una orden de otra pestaña, `r3_pestana`  <!-- SOMA_984_PESTANAS -->
- **985** una propiedad nueva de un elemento se puede añadir a `ATTRS` o a Element, pero tiene que salir en la lista de su
  clase en `web_js_clases.js` (las saca de Chrome `tools/banco_web/clases.py`); lo que no es de esa clase se quita de Element
  al final del arranque  <!-- SOMA_985_CLASES -->
- **986** una hoja de estilo solo vale si `scan_styles` la apunta en esta pasada (`hoja_pon`); no añadas reglas de una página
  con `wc_add_sheet` sin pasar antes por `hoja_nueva` (`web_hojas.inc`)  <!-- SOMA_986_AMBITOS -->
- **987** un valor de dibujo que se anima se escribe en los textos de su `wmov` (`wc_mz_buf`), nunca en los del estilo base; y
  para copiar un `wstyle` de un dibujo usa `wc_est_copia`, porque sus textos van aparte  <!-- SOMA_987_TRAZOS -->
- **988** quien baje por las cajas sumando posiciones tiene que restar los dos desplazamientos, `box_scroll` (alto) y
  `box_scrollx` (ancho); lo que se sale de una caja lo mide `mide_desplaza` al acabar de maquetar  <!-- SOMA_988_DESPLAZA -->
- **989** una `url("...")` de una hoja se copia tal cual (puede llevar `\"` y ser larguísima); solo se rehace si es relativa
  (`css_absolutize`)  <!-- SOMA_989_RETOQUES -->
- **990** el estilo de una parte (`::-webkit-slider-thumb`, `::marker`...) se pide con `wc_parte` al pintar y no se guarda: se
  rehace en cada cálculo de estilos y lo comparten muchos nodos  <!-- SOMA_990_PARTES -->
- **992** el banco abre ya sitios `https://` de verdad (`build/banco/motor https://…`; con `HTTPS_PROXY`, por él) y
  `BANCO_CAMBIA=carpeta` cambia un script de la web por el tuyo para ponerle chivatos; `letter_sp` va en 1/1024 px y quien
  pinte texto pone antes `wf_ls`  <!-- SOMA_992_REALES -->
- **993** un valor de CSS que no se conoce se ignora (`valor_vale`), nunca devuelve la propiedad a su inicio; los atributos de
  aspecto (`align`, `cellpadding`, `hidden`…) se añaden en `ph_texto`, que los escribe como CSS y pesan menos que cualquier
  regla; `BANCO_RED=1` saca cada petición del banco  <!-- SOMA_993_MASREALES -->
- **994** los cambios del árbol avisan solos (`wd_cambio`, en web_html.c, ANTES de hacer el cambio) y marcan a quién afectan
  (`F2_E_YO`, `F2_E_SUB`); si cambias un estado que miran las reglas (`:hover`, el foco, un valor), llama antes a `wc_estado`
  y pon `need_style = 2`; `need_style = 1` rehace todo. Con `BANCO_INC=1` el banco compara cada pasada corta con la entera
  <!-- SOMA_994_ALMOMENTO -->
- **995** el grosor es un número (`st->peso`; `bold` sale de él con `peso_pon`), y la cara que se pinta la elige
  `font_resolve` -> `wc_instancia` -> `wf_web_inst`, que saca de la fuente variable otra normal con los ejes en su sitio
  (`src/apps/web_wvar.inc`) y la guarda. Una propiedad de letra nueva que cambie la cara tiene que entrar en la clave de
  `fcache`. Las letras de la prueba las hace `tools/fuentes_prueba_995.py`; quien enlace `web_font.c` sin `web_wfont.c` se
  queda sin variables, no sin compilar.  <!-- SOMA_995_LETRAS -->
- **996** el texto de las webs se mide y se pinta por palabras, ya con su forma (`wf_forma`, en `src/apps/web_forma.inc`):
  GSUB, y GPOS o kern. Para medir usa siempre `wf_width64` o `wf_sig`, no sumes `wf_cp_adv64` signo a signo. Los rasgos de
  cada estilo (`font-feature-settings`, `font-variant-*`, `font-kerning`, y sin ligaduras si hay `letter-spacing`) son un
  juego numerado que va en los bits de `WF_RAS`. Fuera de las webs (editores, documentos, escritorio) no cambia nada. La tabla
  de pares de las cuatro Liberation la pone `tools/kern_996.py`.  <!-- SOMA_996_PARES -->
- **997** un `import` es un enlace (`JT_ENLACE` en el sitio de la variable; `enlace_lee` en web_js_run.c), no su valor de
  entonces. Ese tipo no sale nunca de ahí: quien lea `vars[i].v` directamente tiene que mirar `VACIA` antes. En
  `web_js_module.c`, los enlaces de un módulo se ponen antes de ejecutar los que importa (`__ins` da el espacio de nombres sin
  ejecutar; `__imp` ejecuta).  <!-- SOMA_997_ENLACES -->
- **998** lo que va pegado (una palabra y la nota de detrás, «hardware,[2]») pasa junto a la otra línea: `il_pega` mira lo que
  ocupa hasta el siguiente sitio donde se puede cortar, y `pegado` impide cortar ahí. Un valor de CSS largo no se copia a un
  búfer corto para mirarlo: así se perdían los `calc()` de `flex`.  <!-- SOMA_998_REMATES -->
- **999** un `<script type=module>` no lo descarga `script_fetch152`: lo pide el registro del preludio (`grafo`: él y todos
  los que importa) y `run_scripts_budget` espera con `mod_listo`. Mientras solo se espera a la red (`script_wait`, `mod_esp`),
  los temporizadores, las respuestas y el pintado siguen. Un módulo de más en la página se pide con `propia`, nunca con
  `__fetch`, que para todo.  <!-- SOMA_999_MODULOS -->
- **1000** HTTP/2 va en `src/apps/web_h2.inc` (dentro de web_net.c, solo en el proceso del navegador). `h2_pide` deja la
  respuesta como si fuera de HTTP/1.1 y lo demás no se entera; -100 = no se llegó a atender, repítela por otra conexión. Entre
  escribir las cabeceras (`hp_pon`) y mandarlas no se puede ceder el turno: las tablas de las dos puntas dejarían de
  coincidir. Las conexiones HTTP/1.1 se racionan en `http_exchange` (`h1_vivas`), no en quien pide. Si se toca,
  `tests/fuzz_h2_1000.c`. El `load` de una imagen no pasa por la ventana ni en captura.  <!-- SOMA_1000_HTTP2 -->
- **1003** `el.style`, `cssText` y el `style` de una regla pasan por `src/apps/web_cssom.inc`: `co_valor` mira el valor y lo
  escribe como un navegador; una propiedad nueva con gramática propia se apunta en `CO_P`. Las reglas que mete un script en un
  `<style>` viven en una lista de JavaScript (`F2_HOJA`, `js_dom_hoja`) y el texto del elemento no cambia. `@supports` y
  `CSS.supports` preguntan lo mismo (`wc_css_vale_h`).  <!-- SOMA_1003_CSSOM -->
- **1004** el `kmalloc` del navegador devuelve memoria con lo que hubiera dentro; el banco hace ahora lo mismo (antes la daba
  a ceros y ocultaba fallos). Las propiedades de un objeto de JavaScript están en `o->pv` y sus nombres en una forma
  compartida (`o->fo`): se miran con `js_pos`/`js_ve` y se cambian de atributos con `js_flags`, nunca escribiendo en la forma.
  `struct jn` comparte sitio entre `c`/`p` y entre `d`/`num`. Quien guarde un `wnode` entre dos turnos lo apunta en
  `mem_protege`.  <!-- SOMA_1004_CIERRES -->
- **1005** las hojas que mete un script (insertadas después de leer el documento) se piden en segundo plano y no frenan ni los
  scripts ni las medidas; solo las del HTML bloquean el primer pintado. Todo `<link>` y `<style>` acaba en `load` o `error`.
  <!-- SOMA_1005_HOJAS -->
- **1006** las bibliotecas (core-js) prueban cada función del lenguaje y, si falla en un detalle, la cambian por la suya, en
  JavaScript y mucho más lenta. Al tocar una función de `web_js_lib*.c` o `web_js_regex.c`, pasar
  `tests/web/1006_nativos.html`, que repite esas pruebas. Las expresiones regulares corrientes van por el camino rápido
  (`js_re_pura`); si la página cambia `exec` o `Symbol.replace`, por los algoritmos del estándar en `web_js_base.js`.
  Exponencial, logaritmo, seno, potencia… están en `web_f64_mate.inc` (fdlibm).  <!-- SOMA_1006_NATIVOS -->
- **1007** para saber en qué se va el tiempo de una web: `BANCO_PERFIL=/tmp/p ./build/banco/motor https://… -q` y `python3
  tools/banco_web/perfil.py /tmp/p [función]`; y `BANCO_PAUSAS=100` para los parones. `eval` y `exec` solo reparten: lo
  pesado, en funciones aparte (`APARTE`). Un `N_MEMBER` guarda en `p` y `num` dónde estaba la propiedad (`ic_get`, `ic_put`);
  no usar esos campos para otra cosa. Para probar cortes de red: `BANCO_CORTA=12`. Nada del prelude debe recorrer el documento
  entero en JavaScript.  <!-- SOMA_1007_FLUIDO -->
- **1009** el JavaScript del propio navegador (web_js_prelude.h y web_js_*.js) usa los globales limpios (`rt->limpio`): si una
  web cambia `setTimeout` o `Promise`, lo nuestro no se entera; por eso ahí se escribe `setTimeout(...)`, nunca
  `g.setTimeout(...)`. Un nativo que hace de getter o de setter lleva su marca (`u.nat.lee`). Las peticiones llevan
  `Sec-Fetch-*` (`sec_sitio` en web_net.c); si se añade un tipo de recurso, que diga su `sec_dest`. En una rejilla, lo que
  cruza una pista `fr` no ensancha las demás (`cruza_fr`).  <!-- SOMA_1009_SOCIAL -->
- **1010** `document.fonts` y `FontFace` están en web_js_letras.js, sobre `host_fuente` (web_page.c) y la lista de `wc_fonts`;
  una fuente puesta por un script lleva `suelta`, y `oculta` mientras no se añade. Un nombre privado se guarda como `#x~7`,
  con el número de su clase (`prv_clase` en web_js_parse.c): no se enumera y leerlo donde no está es un `TypeError`. Los
  trozos de un atajo de estilo (`transition-duration` a partir de `transition`) los saca `co_saca2`.  <!-- SOMA_1010_LETRAS
- **1011** un dibujo con sombra, filtro o una operación que mira todo el lienzo va aparte y se junta (`aparta`/`sigue` en
  web_js_canvas.c, `cv_junta` en web_lienzo.inc); lo que se añada que pinte en un canvas pasa por ahí. Los degradados y tramas
  usan la transformación de cuando se pinta. Una dirección `blob:soma/n` la resuelve `abs_url` (web_page.c) con `wjs_blob`:
  por dentro circula como un `data:` largo. Las tablas JPEG estándar están en src/core/jpeg_dht.inc.  <!-- SOMA_1011_LIENZO
- **1012** lo que una página quiere guardar pasa por `baja_pon` (web_page.c), que sube `baja_seq`; la ventana lo recoge en
  `baja_guarda` (browser.c) con la orden `W3C_BAJA`. El nombre lo dice la web y se limpia siempre con `gd_nombre_limpio`;
  nunca se pisa un archivo. Una respuesta con `Content-Disposition: attachment` no cambia de página.  <!-- SOMA_1012_BAJAR -->
- **1013** una tabla nunca es más estrecha que su contenido (`size_block_w`, `outer_mm`, `lay_abs`); en `table_cols`, primero
  las celdas de una columna y luego las que cogen más, de menos a más, repartiendo con `reparte_col`. El contenido de un
  `<button>` se centra también con `min-height` (`alto_boton`). En las expresiones regulares sin `u`, `\012` es octal y `\2`
  solo es una referencia si hay dos grupos.  <!-- SOMA_1013_MEDIDAS -->
- **1014** `web_js_letras.js` se carga siempre, también sin maquetador (`jsrun`, con `HOST(rt)->fuente` a cero): entonces una
  `FontFace` creada se da por cargada y `document.fonts.ready` se cumple al momento. Si se cambia algo del JavaScript de las
  webs, pasar también `make pruebas-js`.  <!-- SOMA_1014_PRUEBASJS -->
- **1015** si cambia la firma de una función de `web_js.h`, buscar también quién la usa en `tests/` (`fuzz_js_200.c` se
  compila aparte, sin el sistema).  <!-- SOMA_1015_FUZZJS -->
- **1017** `tools/soak_check.py` mira lo que suben a la vez el mínimo y el máximo de la segunda mitad y cuenta el menor. Una
  fuga sube los dos; una caché que se reserva y se suelta, solo uno.  <!-- SOMA_1017_PRUEBALARGA -->
- **1018** `tls13_connect_web` (solo el navegador) admite TLS 1.2 si el servidor no sabe 1.3 (`src/core/tls12.inc`); el túnel
  y el correo siguen exigiendo 1.3. En 1.2 solo ECDHE (X25519 o P-256) con AES-128-GCM: nada de RSA directo, CBC, SHA-1,
  reanudación ni renegociación. El orden de los mensajes es fijo y la marca «DOWNGRD» corta la conexión. Quien sustituya
  `tls13_connect` en una prueba, que defina también `tls13_connect_web`.  <!-- SOMA_1018_TLS12 -->
- **1019** sin pantalla táctil no existe ningún `ontouch*` y `createEvent('TouchEvent')` falla, como en los navegadores de
  escritorio. En un módulo, `import(...) {` es un método con ese nombre, no una carga. `getComputedStyle` da los márgenes,
  rellenos y `top/left/right/bottom` ya calculados (`lado1019`, `borde1019`). `start` y `end` de `justify-content` van aparte
  (`JC_INI`, `JC_FIN`): no se invierten con `*-reverse`.  <!-- SOMA_1019_PORTADAS -->
- **1020** para seguir con el navegador, leer antes `docs/NAVEGADOR_SIGUE.md` (estado, pendientes por orden, herramientas y
  permisos en archivos protegidos). Para ver qué falla en una web, `tools/banco_web/frente_a_chrome.sh`; para abrirlas en QEMU
  desde una sesión, `tools/banco_web/red_sesion.py`. `--cambios` elige también las pruebas que se lanzan con `make objetivo`.
  Al cerrar una tanda, `make ci-rapido`, `sbx-check` y `soak-check` sobre una copia limpia.  <!-- SOMA_1020_RELEVO -->
- **1021** recorrer un `Proxy` con `for-in` pide sus claves a `js_proxy_own_keys` y sigue por `js_proxy_proto` (`collect_keys` en
  web_js_run.c). Todo lo que mire `o->pv` o `o->proto` de un objeto cualquiera tiene que apartar antes `JC_PROXY`: ahí no hay
  nada del objeto de verdad.  <!-- SOMA_1021_PROXY -->
- **1022** para saber qué hay alrededor de donde se pulsa se sube con `wc_padre` (web_css.c), no con `n->parent`: lo que se mete en un
  `<slot>` cuelga del slot. `wl_hit` puede devolver un `<slot>`, que no tiene caja.  <!-- SOMA_1022_RANURAS -->
- **1023** lo que se puede pulsar de una página lo da `wp_elementos` (web_elems.inc; `W3C_ELEMS`; `motor pagina -E`), nunca
  JavaScript de la página. Un tipo o una marca nueva se añade allí, en `EL_F_*` y en `NA_F_*` (nav_agente.h). El valor de una
  contraseña no sale. El plan de los modos asistido y autónomo está en `docs/NAVEGADOR_MODOS.md`.  <!-- SOMA_1023_ELEMENTOS -->
- **1024** el navegador manejado por el modelo está en `src/apps/nav_agente.c` (sin memoria, hilos ni ventanas): `na_peticion`,
  `na_lee_accion`, `na_valida`, `na_riesgo`, `na_haz`. El riesgo se calcula solo con lo que dice el motor, y otra vez justo
  antes de hacer la acción. Una acción nueva se añade en `NA_VERBOS`, `NA_SISTEMA`, `na_riesgo` y `na_haz`, con su caso en
  `tests/test_nav_agente_1024.c`. Para verlo: `motor web -G "encargo"` o `tools/banco_web/agente.py`.  <!-- SOMA_1024_AGENTE -->
- **1025** los modos del navegador están en `src/apps/browser_modos.inc`: el hilo `navegador_agente` decide, el trabajador hace
  (`J_AGENTE`, `ag_op`) y el escritorio pinta. Lo que haga la persona entra por `q_push` (y para al agente); lo que haga el
  programa por su cuenta, por `q_mete`. Ninguna orden de consola puede dar un permiso ni pasar a autónomo: las órdenes también
  las escribe un modelo. En QEMU, `navegador modos`; para contestar a mano por el modelo, `tools/banco_web/modelo_a_mano.py`.  <!-- SOMA_1025_MODOS -->
- **1026** el campo del panel de SOMA en el navegador es un `struct tfield` (`ia_campo`): las teclas del campo se atienden antes que
  los atajos del navegador. En `browser_handle_key`, una flecha y un Ctrl+letra pueden dar el mismo código (la derecha y Ctrl+F
  son 6): se distinguen con `keyboard_last_mods() & 4`. El dictado con botón es `gui_dictado_alterna` (gui_voz.c).  <!-- SOMA_1026_PANEL -->
- **1027** el modelo abre pestañas con `NUEVA url` y cambia con `PESTANA n` (`AGO_NUEVA`, `AGO_PESTANA`; en el banco, una `wpage`
  por pestaña). Lo que se le pide a SOMA para el navegador lo reconoce `ar_navega` (agent_ruta.c) y lo lleva
  `browser_haz_soma` desde `agent_thread_main` (gui_agente.c), en autónomo.  <!-- SOMA_1027_PESTANAS -->
- **1028** en el intérprete de JavaScript, el ámbito de una llamada o un bloque se libera al acabar (`scope_suelta`) si `capt` es 0. Quien
  guarde un `struct scope *` en algo que viva más que la llamada tiene que llamar a `scope_capta`. Los cambios de velocidad se miden con
  `tools/banco_web/velocidad.py` (graba, mide, compara).  <!-- SOMA_1028_AMBITOS -->
- **1029** la versión con la que cuenta una ventana en el latido se pide con `hz_lq_ver(i, &v)` (gui_latido.c), no con
  `her_app_version`: la que está tapada no cuenta, y el navegador de detrás va limitado. No hay copia de la ventana del navegador, así que
  cada cambio de versión suyo es dibujarla entera en el núcleo 0.  <!-- SOMA_1029_JUEGO_FLUIDO -->
- **1030** precarga de una web: `web_precarga.inc` (`prec_mira` lee el HTML que da `wn_req.ojea`; `hc_fetch` coge lo adelantado). Un recurso nuevo que pida el motor pasa por `hc_fetch`, con la misma dirección que da `abs_url`, o se bajará dos veces. Velocidad con red: `velocidad.py lejos 40`.  <!-- SOMA_1030_PRECARGA -->
- **1031** cálculo en otros núcleos desde `websvc`: `wh_lanza(fn, arg)` y `wh_sigue(h)` (`web_hilos.h`); -1 = no hay núcleo, hazlo ahí. Allí no se llama al sistema ni se toca la página ni el montón de JavaScript, y el código no puede tener variables `static` que cambien. Se comprueba con `HL_GC_COMPRUEBA=1` y `BANCO_HILOS=0..3`.  <!-- SOMA_1031_NUCLEOS -->
- **1032** un vídeo de una página lo lleva `web_js_medios.js`; `web_medios.inc` publica cómo tiene que estar el reproductor (`wp_medio`, `w3_state.medio`) y `md_hilo` (`browser.c`) lo obedece y contesta con `W3C_MEDIO`. El sitio del vídeo se pinta con `W3_HUECO` y `web_r3_video` pone ahí la imagen: no pintar encima en `vid_pinta`. En `do_hop_ck` y lo que llama, nada de arrays grandes: cada descarga corre en una pila de `WDL_STACK`. Banco: `BANCO_MEDIO=carpeta` guarda el flujo en `.mkv`  <!-- SOMA_1032_VIDEO -->
- **1033** lo que pinta el navegador es un anillo: la fila `y` del documento está en `(y - frame_base) mod frame_cap` (`web_anillo.h`). En `web_r3.c` se lee con `lienzo_lee`/`fila_de`/`lienzo_deja`, nunca los píxeles a pelo. Si algo de la página depende de por dónde va (fijo, pegajoso, fondo fijo), `wl_scan_flags` tiene que verlo y el pintor marcar `fij_mal`, `fij_lo`/`fij_hi` o `mov`. Tras tocar el pintor: `BANCO_TIRAS=1` y `python3 tests/prueba_compositor_1033.py`  <!-- SOMA_1033_COMPOSITOR -->
- **1034** un cambio que solo se ve no recoloca (`web_repinta.inc`, `rp_nivel`). Una propiedad nueva en `struct wstyle` cuenta como que mueve; añádela a la lista solo si la maquetación no la mira. Quien cambie algo que mueva sin pasar por el árbol (una fuente, lo que mide un vídeo, una animación que escribe en el estilo) pone `p->recoloca = 1`. Tras tocar estilos o maquetación: `BANCO_REPINTA=1` con `BANCO_FLUIDEZ=1` tiene que dar «0 mal»  <!-- SOMA_1034_REPINTA -->
- **1035** el panel de SOMA del navegador: lo que llega del modelo lo lee `ia_anima` (hilo del escritorio) de `s_ia_v` (`llm_vivo`), como mucho 25 veces por segundo. Para cambiar el texto de una entrada, siempre `cv_pon` (`web_conversa.h`): guarda los renglones ya partidos, y un `wu_copy` encima los deja mal. Prueba de punta a punta con un modelo falso que escribe a trozos: `tests/prueba_conversa_1035.py` (QEMU, no va en `make test`)  <!-- SOMA_1035_CONVERSA -->
- **1036** la maquetación se conserva entre cambios (`wl_recoloca`, `web_recoloca.inc`): si algo nuevo cambia lo que mide o dónde va un elemento sin pasar por `wd_cambio` ni por los estilos, llama a `wl_marca(n, 0)`; si afecta a todo, pon `p->entera = 1`. Lo que toque lo de dentro de una caja después de colocarla tiene que quitarle `memo.ok`. Compruébalo con `BANCO_REPINTA=1` y `tests/web/1036_recoloca.html?s=SEMILLA`  <!-- SOMA_1036_RECOLOCA -->
- **1037** pantalla completa: el motor lleva `d->llena` (`web_completa.inc`) y la ventana mira `w3_state.completa` o F11 (`browser_completa_quiere`); mientras dura corre `her_web_completa` (`src/ui/gui_web_completa.c`) y `geo_of` manda las barras fuera de la pantalla (`s_full`). Lo que se añada a `browser_render_window` después de la página no sale a pantalla completa si va detrás del `if (s_full)`  <!-- SOMA_1037_COMPLETA -->
- **1038** el intérprete despacha por tablas (`EV`, `EX` en `web_js_run.c`): un nodo nuevo del programa tiene que estar en su rango o tener su entrada, sin solaparse (`-Woverride-init`). `web_js_run.c` se compila dos veces: con SSE2 para websvc (`F64_EN_SITIO`) y sin él para el núcleo. Un estado nuevo de un campo (`:checked` y parecidos) avisa con `estado_de` antes de cambiar; `touch(rt)` rehace los estilos de toda la página: evítalo. Una regla que dependa de hermanos o de la posición de otra manera tiene que apuntarse en `hrm_apunta`. Compruébalo con `BANCO_INC=1` y `tests/web/1038_hermanos.html?s=SEMILLA`  <!-- SOMA_1038_DEPRISA -->
- **1039** `web_js_subtitulos.js` va detrás de `web_js_medios.js` y habla con el mismo `__medio`. En los JavaScript de la casa, un `onX` de una clase propia solo se guarda en `_onX`: quien despacha (`invoke`, en el preludio) ya mira `t['on' + tipo]`, y si además se añade como oyente se llama dos veces. Las propiedades que se añadan a un prototipo para que se puedan envolver van en la lista `O` de `web_js_clases.js`, con `__blanda` en su `set`: así escribirlas no cuesta una llamada. Lo que cae dentro de una tabla se construye en `tabla_pon` (`web_layout.c`), también lo que no tiene tabla.  <!-- SOMA_1039_REPRODUCTORES -->
- **1016** nada de `char x[WN_URL_MAX]` (8 KiB) ni listas grandes en funciones a las que llama la maquetación (`img_cb`,
  `repl_size`, `wn_url_origin`): al montón, o en una función aparte con `noinline`. El navegador dentro del núcleo corre en
  hilos de 60 KiB; `make sbx-check` lo comprueba. Las funciones `wc_*` admiten `c == 0` (documento sin estilos).  <!--
  SOMA_1016_PILA -->
  -->
  -->
- **1008** las direcciones `data:` largas circulan por dentro con un nombre corto (`larga_pon`, `larga_ve` en web_page.c);
  quien reciba una dirección y quiera el contenido, con `larga_ve`. La imagen de un `<img>` es `wl_img_src(n)` (la elige
  `elige_img`: `srcset`, `<picture>`); nunca se cambia su `src`. Un ancho en `%` guarda sus decimales en `pf` y `wq`. Los
  `@import` se traen en `imp_trae`, en profundidad. Una hoja que se envuelve en `@media` pasa por `css_equilibra`. Lo que el
  navegador guarda en objetos de la página no puede llamarse como algo que use una web (`_onload` chocaba con Adobe).  <!--
  SOMA_1008_FIRME -->
- **1002** AES-GCM tiene dos caminos que deben dar lo mismo: el de `src/core/tlscrypto.c` (por software, todo el sistema) y el
  de `src/user/web_aes.c` (AES-NI y PCLMUL, solo websvc, por el gancho `tls_gcm_hw`). Si se toca uno,
  `tests/test_gcm_hw_1002.c`. web_aes.c se compila aparte, sin `-mgeneral-regs-only`: no enlazarlo en el núcleo.  <!--
  SOMA_1002_CIFRADO -->
- **1001** `load` lo da `carga_mira` (web_page.c), no `scripts_finish`: espera a las imágenes a la vista y a los scripts
  metidos por otros, 10 s como mucho (`carga_lim`). `performance.now()` cuenta desde `load_t0`. Cada petición queda apuntada
  en web_net.c (`wn_apunta`) a nombre de `wn_dueno`: quien arranque una descarga fuera de `wp_tick` tiene que ponerlo.  <!--
  SOMA_1001_TIEMPOS -->
- **991** lo de dentro de un `<iframe>` es otra `struct wpage` con `marco_de`; al recorrer `s_pags` decide si quieres pestañas
  (sáltate las que tengan `marco_de`) o todas, y nunca guardes el nodo del marco sin protegerlo (`marcos_protege`)  <!--
  SOMA_991_MARCOS -->
  -->
- **964** lo que cambia con el tiempo lo lleva `web_anim.inc` (reloj, tramos y avisos) y lo mezcla `web_mueve.inc` (grupos
  `AG_*`). Una propiedad CSS nueva que se pueda animar se añade en `ag_de`, `wc_mezcla` y `wc_difiere`.  <!--
  SOMA_964_ANIMACIONES -->
- **962** `cuadro()` (web_page.c) es el pulso de la página: lo que deba pasar una vez por cuadro va en `__cuadroEv`
  (`web_js_vista.js`). Las condiciones de `@media` se evalúan en `web_media.inc`; no volver a los rangos de anchura.  <!--
  SOMA_962_VISTA -->
- **960** el JavaScript del navegador que se escribe nuevo va en `src/apps/web_js_*.js` y `python3 tools/js_a_h.py` lo pasa a
  su `.h` (no se edita). Para ver una página de `tests/web` en SOMA: `python3 tests/test_motor_web_959.py --sirve`.  <!--
  SOMA_960_FETCH -->
  -->
- **947** el cuerpo de una ventana se pinta con `fb_clip_ventana`: aunque la aplicacion llame a `fb_reset_clip` no sale de
  ella. Lo que tenga que verse fuera (menus, etiquetas, lo que se arrastra) lo pinta el escritorio, no la aplicacion.  <!--
  SOMA_947_VENTANA_RECORTADA -->
- **814** un campo nuevo en `struct her_win_node` se pone a cero en `her_open_app` (`gui_fotograma.c`): la lista de ventanas se
  compacta sin borrarse y el hueco trae lo de la ventana anterior.  <!-- SOMA_814_VENTANA_LIMPIA -->
- **815** si `escritorio latencia` culpa a «la espera del final», mira «venía de» y la última tecla o clic: es lo que atendió una
  aplicación en el hilo del escritorio.  <!-- SOMA_815_RESTO_DESDE -->
- **816** quien escriba en la pantalla (VRAM) fuera de `fb_present` toma `fb_vram_llave`: el puntero de rescate
  (`fb_cursor_rescate`) la usa para no pisarse con el volcado.  <!-- SOMA_816_RATON_PRIMERO -->
- **817** una region del AML que no cabe en su misma direccion se proyecta aparte (`acpi_mapa.h`, ventana en 511 GiB): no
  rechazarla, que un fallo al cargar el DSDT lo tira entero.  <!-- SOMA_817_ACPI_APARTE -->
- **818** seleccion de texto del navegador: la lleva el motor (`wl_sel` en `web_layout.c`, extremos = texto + posicion en el
  texto normalizado); un cambio sube `wdoc.sel_gen`, que entra en `wl_inner_gen` para repintar.  <!-- SOMA_818_SELECCION -->
- **819** campos de texto del navegador: `wnode.sel_anc` (ancla + 1) con `sel` (cursor); `text_edit` recibe los modificadores;
  cortar y pegar son las teclas `WPK_CORTAR`/`WPK_PEGAR`. Una contrasena nunca sale por `wp_sel_text`.  <!-- SOMA_819_CAMPOS -->
- **820** historial del navegador: `web_hist.c` (puro, probado en el anfitrion); lo apunta y guarda el hilo trabajador
  (`hist_apunta`), nunca el del escritorio; la lista va con `hist_toma`/`hist_suelta`.  <!-- SOMA_820_HISTORIAL -->
- **821** marcadores del navegador: `web_marc.c` (puro); la barra solo existe con marcadores (`geo.mb_y`), asi la ventana de
  siempre no cambia; las paginas de SOMA (historial, marcadores) se abren con `pag_abre`.  <!-- SOMA_821_MARCADORES -->
- **822** pestanas: una con `hpos == -1` y direccion aun no se ha cargado (de fondo o de la sesion); `tab_load` la carga. Si
  `MAX_TABS` pasa de 20, cambia los codigos de resalte (`10+i`, `30+i`, `50`).  <!-- SOMA_822_PESTANAS -->
- **823** subir archivos: el proceso del navegador solo lee del disco con la pagina local, o lo que la persona eligio
  (`web_r3_permite`, se olvida al navegar). No abrir esa puerta para nada mas.  <!-- SOMA_823_SUBIR -->
- **824** contrasenas del navegador: en `/etc/secreto/` (llavero); con el llavero cerrado no se escribe (`s_cl_ok`). Borrar
  las copias de contrasenas al acabar con ellas.  <!-- SOMA_824_CLAVES -->
- **825** el boton de descargas del navegador solo existe con descargas de esta vez (`geo.dl_x`), como la barra de marcadores:
  la ventana de siempre (y las pruebas de pixeles) no cambian.  <!-- SOMA_825_DESCARGAS -->
- **826** guardar como PDF: `wp_imprime` cambia el ancho de la pagina mientras dura; siempre llamarla al final con i = -1
  (vuelve a su ancho).  <!-- SOMA_826_PDF -->
- **827** consola del navegador: el anillo de `wlog` (`about:log`) guarda todos los niveles; para ver que hace una pagina, abre
  la consola (Ctrl+Mayus+J) antes que mirar el puerto serie.  <!-- SOMA_827_CONSOLA -->
- **828** preguntar a SOMA en el navegador: el modelo va en su propio hilo (`navegador_ia`), nunca en el del escritorio ni en el
  trabajador del navegador.  <!-- SOMA_828_IA -->
- **829** modo lectura: `wl_texto_vis(..., 1)` deja fuera nav/header/footer/aside/form/button; las paginas de SOMA del navegador
  (`/sys/*_web.html`) se generan en el trabajador y no van al historial.  <!-- SOMA_829_LECTURA -->
- **830** quien guarde punteros a nodos fuera del documento (como la busqueda) se engancha a `wd_al_liberar`. Los 818-830 tocan `web_page.c`, `websvc.c`, `web_r3_abi.h` y
  `web_r3.c/.h` (protegidos) con permiso del autor (15/12/2026).  <!-- SOMA_830_BUSCAR -->
- **831** modo privado del navegador: lo que se guarde en disco (historial, sesion, contrasenas) mira `s_priv`; el motor aparta
  cookies y almacenamiento con `wp_privado`, y `websvc` no entrega copias al nucleo mientras dura.  <!-- SOMA_831_PRIVADO -->
- **832** el reproductor nativo (`vps_*`) es uno para todo el sistema: quien lo arranque guarda `vps_gen()` y, si cambia, se retira
  sin llamar a `vps_stop` (el video ya es de otro).  <!-- SOMA_832_VIDEO_EN_PAGINA -->
- **833** WebAssembly (`web_js_wasm.c`): todo acceso se comprueba al ejecutar (el motor corre en el nucleo en aarch64); bucles y
  llamadas pasan por `JS_STEP`. Comparar con V8: `node` esta en `/opt/node22/bin` y clang compila a wasm32.  <!-- SOMA_833_WASM -->
- **834** caratulas: un fallo de red nunca da la tanda por perdida al primer corte (`JTC_REINT`, `JTC_RED_SEGUIDAS`); los indices de la
  Juegoteca son de 16 bits: ningun tope por encima de 32768.  <!-- SOMA_834_CARATULAS_TODAS -->
- **835** la coleccion en fisico va en `/etc/juegoteca_fisico.txt` (`jt_fis_lee/escribe`): no cambiar el formato de `/etc/juegoteca.txt`
  (lo leen versiones anteriores). Las acciones nuevas de la Juegoteca, dentro de `A_JT_TENGO..A_JT_SIG` y por debajo de 100.  <!-- SOMA_835_FISICO -->
- **836** las fuentes llegan en el modulo de arranque (x86_64 GRUB; aarch64 en `SOMA_SRCFS_MOD_ADDR`): la region SRCFS del disco es
  solo respaldo. No sacar archivos a `SRCFS_LOW_PRIORITY` para que quepan: no hace falta.  <!-- SOMA_836_FUENTES_RESPALDO -->
- **837** `ps2_pendiente` repite el marco de paquetes y la aceleracion de `mouse_poll_raw`/`syn_poll` sobre copias: si cambia uno,
  cambiar el otro (si no, el puntero salta al volver el escritorio).  <!-- SOMA_837_TRACKPAD_RESCATE -->
- **838** Excepciones de wasm: una funcion con `try`/`try_table` corre bajo su propio jtry en `wcall`; `atrapa()` recorre sus
  etiquetas de dentro afuera. Los `catch` de un try van encadenados por `sig` (no son contiguos). Al cambiar la pila de etiquetas
  o de llamadas, revisar `x->depth = d_mio` y la restauracion de `x->lp`. Casos: `tests/gen_wasm_838.py` (regenerar con Node).  <!-- SOMA_838_WASM_EXCEPCIONES -->
- **839** SIMD de wasm: un v128 ocupa una posicion de la pila con la mitad alta en `x->hi`. Todo lo que mueva valores (PUSHV, locales,
  globales, `MUEVE` en bloques y saltos, select, excepciones) tiene que llevar tambien `hi`. Casos: `tests/gen_wasm_839.py`.  <!-- SOMA_839_WASM_SIMD -->
- **840** Workers: cada uno es otra `struct wjs` (con documento vacio y sin `window`), bombeada desde `wjs_pump` de quien la creo
  y FUERA de su `pcall`; todo en el mismo hilo. Los mensajes se copian fuera de los arenas (kmalloc). En el prelude, `ArrayBuffer` a
  secas es el disfraz de antes del 186: usar `g.ArrayBuffer`.  <!-- SOMA_840_WEB_WORKERS -->
- **841** Hilos: un SharedArrayBuffer es un `struct wshared` fuera de los arenas (refs = motores que lo retienen + mensajes en
  vuelo). `Atomics.wait` de un worker mueve a los demas motores con `js_wk_sched`; nunca se entra en uno con `in_task`, y las
  esperas se anidan en la pila de C (LIFO). `js_wk_asiste` solo desde tareas largas de la pagina.  <!-- SOMA_841_HILOS -->
- **842** Topes de descarga del navegador: `WP_MAX_SCRIPT`/`WP_MAX_FETCH` en `web_page.c`. Una respuesta con `rs.corte` (red o
  descompresion al tope) no se ejecuta ni se guarda en la cache.  <!-- SOMA_842_SCRIPTS_GRANDES -->
- **843** Velocidad del navegador: medir con `make banco-js` (`--guarda`/`--compara`) antes y despues; cada tarea comprueba su
  resultado. En `web_regex.c`, `anclado`/`primeros` son por encima: si se toca el analizador de regex, `test_regex_843` (4000 contra V8).  <!-- SOMA_843_REGEX_RAPIDO -->
- **844** Decodificar imagenes: en `web_jpeg.c` la conversion de color usa tablas por columna (`tx0`/`tax`) y caminos para 1 y 3
  componentes. Cualquier cambio en `web_jpeg.c`/`web_img.c` debe dar los mismos pixeles: `test_jpeg_rapido_844` (huellas del de antes).  <!-- SOMA_844_IMAGENES_RAPIDAS -->
- **845** `web_f64.c` tiene dos caminos: software (nucleo, jsrun, pruebas) y SSE2 con `SOMA_F64_HW` (solo websvc, lote `f64hw` del
  Makefile). Deben dar los mismos bits: `test_f64_hw_845`. En QEMU TCG el SSE no acelera; medir con `navegador velocidad`.  <!-- SOMA_845_F64_HW -->
- **846** Lexico JS por tablas (`lx_init` en `web_js_parse.c`): si se anade un operador o palabra reservada, va en PUNCTS/KW y las
  tablas salen solas (maximo 8 por primer caracter). Cambios en el analizador: `test_lexer_846` (huella de 10 000 arboles).  <!-- SOMA_846_LEXER_RAPIDO -->
- **847** `bin_op` tiene dos niveles de enteros (30 bits y 53 bits) antes de f64. Si se toca: `test_enteros_847` (contra V8,
  `tests/gen_enteros_847.py` lo regenera con node).  <!-- SOMA_847_ENTEROS_53 -->
- **848** `f64_to_str`/`f64_parse` (web_f64.c) coinciden con V8: si se tocan, `test_numero_848` (`tests/gen_numero_848.py` con node).  <!-- SOMA_848_NUMERO_A_TEXTO -->
- **849** El proceso del navegador recibe la IP en cada `W3C_NAVIGATE`/`W3C_HISTORY` (`a[6]`, marca `W3_NET_MARCA` en `a[7]`); pasarela
  solo en 10.0.2.x. No usar `a[6]`/`a[7]` de esas ordenes para otra cosa.  <!-- SOMA_849_RED_ACTUAL -->
- **850** `add_var` (web_js_parse.c) es lineal (`vcap`, indice `vh`): nada en el analizador puede copiar listas enteras por
  elemento. `test_scripts_enormes_850` lo vigila.  <!-- SOMA_850_SCRIPTS_ENORMES -->
- **851** El monton del navegador es de la reserva alta (`demand = 2`): el nucleo no puede leerlo por identidad; `reg_read` usa
  `usermode_lee_proc` (CR3 del proceso). La superficie queda en la baja. Medir con `navegador memoria` (QEMU con 4 GiB).  <!-- SOMA_851_MEMORIA_GRANDE -->
- **852** `fb_cursor_rescate` no lee el bufer de atras (puede estar a medio pintar): usa `cur_bajo` (guardado al volcar) y la pantalla.
  Comprobar con `pantalla rastro` en QEMU.  <!-- SOMA_852_RASTRO_RATON -->
- **853** Juegoteca: pagina `MO_COLECCION` (acciones `A_COL_*` en 3200 y `A_COL_DUP0` + indice de ROM) con las ROM repetidas
  (`dup_calcula` en md_juegoteca.inc; `jt_rom_puntos` en juegoteca.c). Borrar siempre pasa por la Papelera si es de Mi unidad.  <!-- SOMA_853_DUPLICADOS -->
- **854** Juegoteca: exportar/importar en .zip (`md_exporta.inc`, acciones `A_EX_*` en 3210-3241). Crear con `arc_crea_con`
  (nombre de dentro por archivo); importar junta (`jt_col_mezcla`), nunca vacia. El hilo solo comprime/saca; juntar, en la ventana.  <!-- SOMA_854_JUEGOTECA_EXPORTA -->
- **855** Tu coleccion: la pagina entera se desplaza (`BARRA_COLECCION`, `col_tecla`); quitar repetidas en hilo (`col_q_prepara` /
  `col_q_trabaja` / `col_q_acaba`, `col_tick`). Nada que tarde segundos en la ventana: el sistema la cierra a los 10 s.  <!-- SOMA_855_DUPLICADOS_FLUIDOS -->
- **856** JS: `construct_obj` con `JC_BOUND` antepone los argumentos ligados; `arguments` hereda de Object con su `@@iterator`.
  Para depurar una pagina real: `navegador consola vuelca` / `consola ejecuta <js>` (salen por la serie).  <!-- SOMA_856_YOUTUBE_ARRANCA -->
- **857** Planificador: `consolas` es PRIO_INTERACTIVA (`thread_prio_de_nombre`); `smp_kjob_reserve` prefiere un nucleo fisico
  entero y `user_score` evita el hermano del reservado. Un hilo nuevo que lleve ritmo (audio, cuadros), con nombre en esas listas.  <!-- SOMA_857_EMULADOR_FLUIDO -->
- **858** JS: `rt->sc_flag` se borra al volver de cada llamada; `from_desc` conserva atributos; `Object(simbolo)` hereda de
  Symbol; `<link rel=stylesheet>` dispara load (`img_events`). Para depurar una web real: banco en el anfitrion con la pagina y sus
  scripts (ver el doc 858), trazas con archivo por llamada (`js_fuente_apunta`).  <!-- SOMA_858_CHATGPT -->
- **859** JS/DOM: errores sin capturar -> `__errHook` (`js_error_event`); `<style>.sheet` reescribe el texto por rafaga;
  `proto_extra` da la interfaz por etiqueta (SVG y HTMLxxx del prologo); `tpl_salta` recursivo. Al probar webs en el banco: los
  modulos y defer van tras el analisis, como en `web_page.c`.  <!-- SOMA_859_WEBS -->
- **860** JS: `f()` dentro de `with` lleva el objeto como this (`eval_call`); el prologo vacia los `<template>` al empezar y usa
  accesores nativos (`NFC`) en `content`.  <!-- SOMA_860_WEBS2 -->
- **760** carátulas al momento: el álbum (`/usuario/.consolas/caratulas.alb` + `.idx`, en `jt_caratula.c`), caché según la RAM y
  `jtc_precarga`. Regla: en Mi unidad (exFAT del pendrive) buscar un nombre recorre la carpeta entera; nada que se haga al pintar
  puede buscar en carpetas grandes ni crear un archivo por elemento (`make banco-caratulas` lo mide; `make test` lo vigila).
- **761** la carpeta de ROM de las Consolas (`/modelos/roms`) se edita desde Archivos como Mi unidad. En `fm.c` se pregunta
  siempre `fm_escribible()`, nunca `usuario_ruta_escribible` a pelo (está en `agent_policy.h`, protegido, y no la conoce).  <!-- SOMA_761_ROMS_EDITABLES -->
- **762** copiar y mover en Archivos va por el motor `fop.c` (puro, con `struct fop_ops`; los discos en `fop_soma.c`) en el hilo
  «archivos» (`fm_trabajo.inc`): por trozos, progreso, cancelar y conflictos. Todo lo que copie o mueva archivos (arrastrar,
  la selección múltiple) se lanza con `fm_trabajo_lanza()`; nada copia archivos enteros en el hilo de la ventana.  <!-- SOMA_762_MOTOR_ARCHIVOS -->
- **763** seleccionar varios en Archivos (`fm_sel.h`, puro): la marca va en cada `fm_item`, `selected_idx` es el foco. Las
  letras saltan al nombre; las órdenes van con Ctrl (F2-F12 no llegan a las aplicaciones: `console.c` está protegido).  <!-- SOMA_763_SELECCION_MULTIPLE -->
- **764** arrastrar y soltar: el escritorio lo lleva (`gui_arrastre.c`); una aplicación es origen llamando a `arr_empieza` y
  destino con su `*_arr_destino` y `*_arr_suelta` en `arr_mira` y `arr_suelta`. Archivos es las dos cosas.  <!-- SOMA_764_ARRASTRAR -->
- **765** soltar en las demás aplicaciones: `arr_app_accion` (qué acepta cada una) y `arr_entrega` (qué hace) en
  `gui_arrastre.c`. Una aplicación nueva que abra archivos se añade ahí.  <!-- SOMA_765_SOLTAR -->
- **766** fechas (`fm_fecha.h`) y nombres largos en Archivos: `FM_PATH` 512 y nombres de 256 bytes; lo que no cabe no se
  enseña (nunca una ruta cortada).  <!-- SOMA_766_FECHAS -->
- **767** buscar en las subcarpetas: `fop_busca` (puro, con `fop_ops`) en el hilo «buscar» y la vista `FV_BUSCA`.  <!-- SOMA_767_BUSCAR -->
- **768** Abrir con, favoritos (`/usuario/.archivos/favoritos.txt`), ocultos (Ctrl+H) y expulsar un USB (`medios_expulsa`), en
  `fm_extra.inc`.  <!-- SOMA_768_ARCHIVOS_AUDITORIA -->
- **769** renombrar en lote: `fm_lote.h` (puro, los nombres) y `fm_lote.inc` (el diálogo `FM_MODAL_LOTE`); deshacer con
  `0x80` = carpeta.  <!-- SOMA_769_RENOMBRAR_LOTE -->
- **770** pestañas en Archivos: `fm_pestanas.h` (puro) y `fm_pestanas.inc`; la que se ve vive en la ventana, las otras en
  `fm_tab`.  <!-- SOMA_770_PESTANAS -->
- **771** el escritorio con archivos: `escritorio.c` (lista y trabajos en el hilo «escritorio»), `esc_orden.h` (a dónde va cada
  tipo) y `gui_escritorio.c` (dibujo, ratón, menú y la pregunta). Soltar en el escritorio = `ARR_DEST_ESCRITORIO`.  <!-- SOMA_771_ESCRITORIO -->
- **772** el dock: `dock_geom.h` (puro) y `gui_dock.c`; `ARR_APP` arrastra un lanzador (desde el panel de SOMA o el propio dock);
  se guarda en `/etc/escritorio.conf` (DOCK, DOCKMODO).  <!-- SOMA_772_DOCK -->
  **794**: es una solapa en la esquina derecha, pegada al borde opuesto a la barra y al derecho (`dock_forma` con `hz_cj_curva`, del color `HZ_BARRA_FONDO`);
  escondida, `dock_pestana`. `dock_cerca` y `dock_llama` en `dock_geom.h`.  <!-- SOMA_794_DOCK_SOLAPA -->
- **773** (issue #1) si el `iretq` de `isr_common_stub` (`isr_vuelta_iretq`) falla volviendo a ring 3, `idt.c` termina el proceso
  y escribe el marco; `tests/prueba_iret_773.py` lo provoca con gdb.  <!-- SOMA_773_IRET -->
- **774** Deconstructor completo (1), Game Boy: `explora` (ramas con partidas guardadas, semilla de la ROM), `traza` (banco,
  tablas de `jp hl`, despachadores) y `cobertura.txt`, todo en `deco_gb.c`.  <!-- SOMA_774_DECO_COMPLETO -->
- **775** Deconstructor completo (2): `teja_parece`/`parecen_graficos` (deco_gb.c) sacan como `tiles/parece_*.png` las zonas con
  forma de tiles que no se vieron.  <!-- SOMA_775_DECO_GRAFICOS -->
- **776** Deconstructor completo (3), Mega Drive: `explora` (ramas; se guarda la partida en el cuadro en que aparece código
  nuevo), `traza_tramo`/`lee_tabla`/`tabla_bra` (vectores y tablas de saltos del 68000, en `c->tab`; `hace_codigo` las escribe
  como `dc.l`/`dc.w`), `teja_parece4`/`parecen_graficos` (4bpp; ajustado con los ejemplos de SGDK) y `cobertura` en deco_md.c.
  <!-- SOMA_776_DECO_MD_COMPLETO -->
- **777** Deconstructor completo (4), NES: `deco_6502.c` (dis/ensamblador; tamaño por las cifras, `#<`/`#>`), `deco_nes.c`
  (trozos de 8 KB con su ventana `org[]`, `fijo[]`, `dmap`; tablas de rts/`jmp (zp)`/despachador; `teja_parece` de la NES;
  `cobertura`), `TEJA_NES` e `ENS_6502` en deco.c, `nes_color` y `deco_oye` en nes.c. `DECO_NES_EMU` en el Makefile.
  <!-- SOMA_777_DECO_NES -->
- **778** Deconstructor completo (5), Master System y Game Gear: `deco_z80.c` (plantillas de todas las documentadas, sintaxis
  de Zilog), `deco_sms.c` (bancos de 16 KB con su ventana; tablas `ld hl/de/bc` + `jp (hl)` o `call` a un `jp (hl)`, tablas de
  `jp`, despachadores; `deco_sms_sumas`), `TEJA_SMS`/`ENS_Z80` en deco.c, `sms_rom_dir`/`sms_color`/`deco_traza`/`deco_oye` en
  sms.c. Las etiquetas solo si `dir_de(t) == d` (también en la NES).  <!-- SOMA_778_DECO_SMS -->
- **779** Deconstructor completo (6), Super Nintendo: `deco_65816.c` (tabla de 256 códigos con su modo; el ancho por las cifras;
  `m816_dis` necesita M y X), `deco_snes.c` (trozos de 32 KB con `org` de 24 bits; el mapa es fijo: `snes_rom_dir` sobre la copia
  cargada; `mx[]` por byte con las banderas vistas y las que se le ponen al seguir; lo ejecutado se marca antes de seguir nada;
  tablas `jmp/jsr (tabla,x)`, truco de rts `dw L-1`, `jmp (puntero)`; `.spc` cada segundo; se juega sin pintar: `destino = 0`,
  10 veces más rápido), `TEJA_SNES`/`ENS_65816`/`dl` de 3 bytes en deco.c, `deco_traza` y `snes_rom_dir` en snes.c.
  <!-- SOMA_779_DECO_SNES -->
- **780** Deconstructor completo (7), PC Engine: `deco_huc.c` (234 códigos: 65C02, Rockwell, Hudson; `tii` de 7 bytes),
  `deco_pce.c` (bancos de 8 KB con ventana `org[]` 0-7, `fijo[]`, `dmap`; tablas como la NES con la RAM en `$2000-$3FFF`; vectores
  `$FFF6`; `vram_bytes`; VGM `$B9`; los volcados al revés: `recta` y `bits: al reves`), `TEJA_PCESPR` de 16x16 con `teja_lado` en
  deco.c (hojas, incpng y vistas), `ENS_HUC`, `pce_rom_dir`/`deco_traza`/`deco_oye` en pce.c.  <!-- SOMA_780_DECO_PCE -->
- **781** Deconstructor completo (8), GBA: `deco_arm.c` (ARMv4T entero, ARM y Thumb; el inmediato girado: `canonico()` o
  `#imm8, ror #n`; lo no canónico, datos), `deco_gba.c` (trozos de 64 KB en `$08000000`; `mx[]` con el modo ejecutado y el
  seguido; `pv[]` por palabra: literal o puntero ARM/Thumb; bx por literal, switch de gcc en los dos modos, tablas de punteros
  impares), `TEJA_GBA`, `ENS_ARM` con `e->modo` y las directivas `arm`/`thumb`, `dd`; `deco_traza` en gba.c. El cartucho de la
  prueba sale de gcc (`tests/asm/gba_781`, sus bytes en `tests/gba_rom_781.py`).  <!-- SOMA_781_DECO_GBA -->
- **782** Deconstructor completo (9), Atari 2600: `deco_a26.c` (bancos de 1, 2 o 4 KB según el tipo, `org[]` de donde se
  ejecutaron; los dibujos: una escritura en GRP0/GRP1 con el valor del último byte leído del cartucho marca esa fila en `graf`;
  tablas partidas de `jmp (zp)` y el truco de `rts`; vectores por banco), `TEJA_1BPP` en deco.c (`incpng ..., 1bpp`), y
  `a26_rom_dir`/`deco_traza`/`deco_lee`/`deco_tia` en a26.c. Usa `m65_dis`/`m65_ensambla` de la NES.  <!-- SOMA_782_DECO_A26 -->
- **783** Deconstructor completo (10), SG-1000: `deco_sg.c` sale de `deco_sms.c` (mismo Z80, SN76489 y mapeador); lo distinto,
  el TMS9918: patrones de 8 bytes (`TB`, `TEJA_1BPP`), modos I y II, sprites de 16x16 en orden TL/BL/TR/BR, celdas con 2 colores
  en `vistas.txt` (en el fondo, solo si sus 8 filas los tienen iguales y distintos), regiones de 4 patrones como mínimo y `parece_`
  de un bit (16 como mínimo). `sg_rom_dir`/`deco_traza`/`deco_oye` en sg.c.  <!-- SOMA_783_DECO_SG -->
- **784** Deconstructor completo (11), MSX: `deco_msx.c` sale de `deco_sg.c`; bancos de `c->U` (16 KB sin mapeador o ASCII16, 8 KB
  los demás) en ventanas de `U` (`org[]`, `fijo[]`, `vent[][8]`); `dmap` de las llamadas a otro banco apuntado al jugar (`prev` en
  `traza_pc`; `destino()` lo mira primero); la cabecera AB como `dw`; VGM del AY. La BIOS: `deco_pide_bios` (deco.h), que ponen
  decosvc y md_deco.inc (`emu_bios_libre`) y las pruebas (del disco); `DECO_E_BIOS`. `msx_rom_dir`/`deco_traza`/`deco_oye` en
  msx.c.  <!-- SOMA_784_DECO_MSX -->
- **785** Deconstructor completo (12), ColecoVision: `deco_cv.c` sale de `deco_sg.c` (ventanas `$8000`/`$C000`; MegaCart con el
  último banco fijo en `$8000`; la cabecera AA 55/55 AA: arranque en `+$0A` y 8 `jp` de `+$0C`). La BIOS del jugador:
  `busca_bios(&EMU_CV, ...)` en `dc_trabaja`, `g_dc_bios`; al proceso, `deco_req.bios_n` detrás de la ficha (`DECO_VERSION` 2);
  `deco_pide_bios("colecovision.rom")`. `cv_rom_dir`/`deco_traza`/`deco_oye` en coleco.c.  <!-- SOMA_785_DECO_CV -->
- **786** Deconstructor completo (13), Atari 7800: `deco_a78.c` sale de `deco_a26.c` (6502; `org[]` como direcciones y `fijo[]`
  por ventana de 16 KB; SuperGame; la cabecera .a78 en `codigo/cabecera.asm`, `c->ini`). Los gráficos: `deco_graf` en `grafico()`
  marca `graf`/`g320`; `regiones()` junta páginas seguidas en hojas (`struct hoja`) y emite una `struct region` por página;
  `incpng ruta, a78|a78h, fila, n` (`incluye_a78`, `a78_fila_px`/`a78_fila_bytes` en deco.c). `a78_rom_dir` en a78.c.
  <!-- SOMA_786_DECO_A78 -->
- **787** Deconstructor completo (14), Neo Geo: `deco_ng.c` con el 68000 de `deco_md.c` sobre `c->v`, la ROM P como la ve el
  68000 (`$000000` y `$200000`, el hueco marcado en `en_rg`; `neo_de()` da el sitio en el .neo); las entradas `$122-$134`; M con
  `hace_m` (Z80, `zini`); S y C enteras (`TEJA_NEOFIX`, `TEJA_NEOSPR`); V con incbin. Directiva `cpu z80|68000` en deco.c (cada
  archivo vuelve al de la consola). `deco_pide_bios`: las libres primero, luego la del jugador (`g_dc_bios` de `busca_bios`).
  `deco_traza`/`deco_ztraza` en ng.c.  <!-- SOMA_787_DECO_NG -->
- **788** Deconstructor completo (15), WonderSwan: `deco_v30.c` (V30MZ: `v30_dis`, `v30_largo`, `v30_ensambla` por generar y
  comprobar; cifras = tamaño, `.d`, `jmp short`, `jmp far $S:$O`, prefijos `lock rep seg:`; las etiquetas se buscan antes de pasar
  a minúsculas) y `deco_ws.c`: un archivo por banco de 64 KB con `org` = la IP más vista (`ipc`/`ipn`), `fijo[ventana]` = el
  banco visto en ella, `dmap` para los `jmp/call far`; tablas `jmp/call word [bx+tabla]`; casillas de `$2000`/`$4000`
  (2bpp/sms/4bpp); `deco_ws_sumas`; `.wsc` si la cabecera es de la Color. `ENS_V30` en deco.c (y `es:` no es etiqueta).
  `deco_traza(ctx, cs, ip)` y `ws_rom_dir` en ws.c.  <!-- SOMA_788_DECO_WS -->
- **789** Deconstructor completo (16), Lynx: `deco_lynx.c`. El cartucho no se ejecuta: `deco_cart` marca lo leído (`leido`,
  `leido_t`), y `busca_trozo` encuentra los bytes de la RAM de una instrucción nueva en lo leído (índice `hcab`/`hsig` por 4 bytes,
  lo más reciente) y lo extiende: `struct seg` (cart, RAM, largo); `mseg` por dirección, `fallo` para no repetir. `pon_trozos`
  los deja sin solaparse; `cart_XX.asm` por 64 KB con `rom`/`org` por trozo y etiquetas `Lnn_XXXX`. 65SC02: `c02_dis`/`c02_ensambla`
  en deco_huc.c (`ENS_C02`). Sprites: `deco_spr` en lynx_suzy.c, `lnx_spr_lee`/`lnx_spr_hace` (cada línea, la forma más corta
  que se lee igual) e `incpng ruta, lynx, bpp, literal, bytes, lineas...` con `.bin` al lado si hace falta. `codigo/cargador.txt`
  con `lynx_descifra`. `.lyx` sin cabecera.  <!-- SOMA_789_DECO_LYNX -->
- **790** Deconstructor completo (17), 32X: `deco_sh2.c` (SH-2: `sh2_dis`, `sh2_retardo`, `sh2_ensambla` por fuerza bruta: las
  65536 agrupadas por la forma del texto sin números, `CUBOS`; saltos y cargas pc, directos) y `deco_32x.c`: `traza68` (ventanas
  $000000/$880000/$900000, RAM por búsqueda) y `trazash` ($02000000; SDRAM por búsqueda, `struct esp`, el trozo de `$3D4` primero);
  `reclama` guarda en `cl` el `struct dt` (procesador y dirección menos sitio) de cada instrucción; `pon_trozos`; pools de `mov.l`
  con etiqueta y `dl` si llevan a código. `cpu sh2` en deco.c; `deco_md_sumas` también para el 32X; `deco_traza` en sh2.h.
  <!-- SOMA_790_DECO_32X -->
- **791** Deconstructor completo (18), Commodore 64: `deco_c64.c`, el motor del 32X con un solo procesador (el 6502 de
  `deco_6502.c`): `c64_vista` (c64.c) dice qué ve la CPU sin tocar nada; `busca_trozo` sobre el archivo entero; `cl`/`dt` y
  `pon_trozos` (sin pasar de $FFFF). VIC: `mira_video` busca los sprites encendidos (63 bytes) y el juego de caracteres (de 64 en 64)
  en el archivo; `incpng ruta, c64spr, n, mc, relleno...` (`c64_spr_png`/`c64_spr_bytes`) y `1bpp`. BIOS: kernal+basic+chargen
  seguidos (`deco_pide_bios("c64")`; md_deco con `busca_bios(&EMU_C64, 1..3)`). `deco_c64_ext` nombra la reconstruida.
  <!-- SOMA_791_DECO_C64 -->
- **792** Deconstructor completo (19), Amstrad CPC: `deco_cpc.c`, el de 791 con el Z80 (`z80_dis`/`z80_flujo`/`z80_ensambla`) y
  `cpc_vista` (cpc.c); sin gráficos. BIOS: 12 bytes con los largos (sistema, AMSDOS, BASIC) y detrás las tres
  (`deco_pide_bios("cpc")`; md_deco con `busca_bios(&EMU_CPC, 1..3)`). `deco_cpc_ext`: .sna o .dsk.  <!-- SOMA_792_DECO_CPC -->
- **793** Deconstructor completo (20), Neo Geo Pocket: `deco_t900.c` (TLCS-900/H como tlcs900.c: `operando` (prefijo y operando A),
  `cuerpo` (segundo byte por clase K_SRC0-2, K_DST, K_REG0-2), `solo` (sin prefijo); `struct cuerpo` con los campos numéricos;
  ensamblador por formas: `prepara` indexa clase+segundo byte con A = "@" (y las variantes `_p`, y las fijas como ldi/cpi/ret cc),
  `lee_opa`/`pon_prefijo` codifican el operando A) y `deco_ngp.c` (el motor del C64: el cartucho directo en $200000/$800000, la RAM
  por búsqueda; `TEJA_NGP`, `incpng ngp`). `deco_traza` en ngp.c; `ENS_T900`.  <!-- SOMA_793_DECO_NGP -->

Para trabajar en Consolas:

- Cada consola es una `struct emu_sis` (`emu_sis.c`). En x86_64 el núcleo solo la reconoce (`EMU_FICHA`); se emula en `emusvc`
  (ring 3). En aarch64 se emula en el núcleo con `-mgeneral-regs-only`: nada de coma flotante en los emuladores.
- Una consola nueva lleva: su entrada en `JT_*` (al final, `juegoteca.h`), `tools/juegoteca_gen.py`, su `catalogo/<clave>.tsv`,
  el mínimo en `juegoteca_auditoria.py` y en `test_juegoteca_696.c`, su imagen en `third_party/retroarch_assets/consolas` y su
  línea en `tests/prueba_consolas_577.py`. `JT_CATALOGO_MAX` = 24576.
- Las capturas de `test_mdapp_372` (en el directorio que se le pase) son la forma rápida de ver la interfaz: mirarlas antes de
  entregar un cambio visual.

Ideas pendientes que ha pedido el autor: seguir ampliando la Calculadora (más tipos de figura, explicaciones por paso) y las demás aplicaciones con
IA. Del plan del navegador (`docs/NAVEGADOR_ANALISIS_523.md`) quedan `@container`, `writing-mode`, consola de JavaScript,
MediaSource y Service Workers (selección de texto 818, historial 820, marcadores 821, 20 pestañas 822 y WebAssembly ya están).  <!-- SOMA_934_COMENTARIOS -->
De la valoración de la 0.3 (`docs/` y el documento de valoración) quedan: varios monitores y HiDPI fraccional (hace falta el
controlador de pantalla de Intel), punto de acceso Wi-Fi (modo AP de iwlwifi, autenticador WPA y NAT) y el protocolo del lector de
huellas 06cb:009a (con el portátil delante; emparejar y cargar firmware solo con una orden explícita del autor).  <!-- SOMA_621_GITHUB -->
De Presentaciones quedan: celdas combinadas, selección de varios elementos y el libro de Excel dentro de los gráficos del .pptx;
de Montaje, probar la voz en off con un micrófono de verdad (en QEMU sale «demasiado corta»).  <!-- SOMA_640_GITHUB -->

## Para empezar una tarea

1. Leer el apartado de `CHANGELOG.md` y el `docs/PARCHE_*.md` de lo que se va a tocar (o `python3 tools/exporta_para_claude.py
   --tema <tema>`; `--temas` los lista).
2. Buscar la marca del parche que lo introdujo y las pruebas que lo cubren (`grep -n "nombre" Makefile`).
3. Hacer el cambio con su marca `SOMA_NNN_...`, su prueba en el Makefile, su documento y su apartado del CHANGELOG.
4. `make ci`, `make ARCH=x86_64 WERROR=1`, `make ARCH=aarch64 WERROR=1` y, si se ve en pantalla, probarlo en QEMU.
5. `python3 tools/github_check.py` en verde (`TODO BIEN`). Antes de publicar en GitHub, `--completo --clang`.  <!-- SOMA_645_GITHUB_ESTABLE -->

## Lo siguiente (diciembre de 2026)  <!-- SOMA_753_SESION -->

- **SOMA MAC, un Macintosh de los primeros dentro de SOMA (tanda cerrada; parche 1296, 29-12).** El plan, en [`docs/SOMA_MAC.md`](docs/SOMA_MAC.md).  <!-- SOMA_1222_MAC -->
- **SOMA PC, un ordenador con MS-DOS dentro de SOMA (tanda cerrada; MS-DOS, Windows 3.11 y Windows 95 funcionan).** Dónde está, qué falta por confirmar, cómo se busca un fallo y qué sigue, en
  [`docs/SOMA_PC_SIGUE.md`](docs/SOMA_PC_SIGUE.md): **empezar por ahí**. Cómo está hecho, en [`docs/SOMA_PC.md`](docs/SOMA_PC.md).  <!-- SOMA_1295_TRASPASO --> La numeración salta del 1136 al 1201: no falta nada.  <!-- SOMA_1211_PC_JUEGOS -->
  Reglas: un servicio de la BIOS que toque un aparato mira `pcc_vedado` y, si el puerto está vedado, lo hace la ROM con `IN` y `OUT` (Windows vigila los puertos); el tamaño de la pantalla, con `pcv_talla`, nunca por `m->modo`; una falta del procesador deja la instrucción sin hacer (leer y comprobar todo antes de escribir en un registro); un segmento se cambia solo con `pon_seg` o `carga_real`; antes de cambiar algo que
  suene, `pcs_hasta`; con la máquina solo habla el hilo `somapc` (la ventana lo apunta en `g_quiere`); si cambia `struct pc_ctl` o `pc_req`, sube `PC_VERSION`. Tras tocar el procesador, `tools/pc_prueba_cpu.py`; el coprocesador, `tools/pc_prueba_x87.c` y `pc_prueba_x87i.c`; la
  pantalla, `tools/pc_prueba_vga.py`. MS-DOS y los juegos los pone el autor: ni se descargan ni van al repositorio, y tampoco código de otros emuladores (GPL).  <!-- SOMA_1211_PC_JUEGOS -->
- **El navegador (parche 1136, 26-12; tanda cerrada).** El punto exacto, lo que falta por comprobar en el T480s y los pasos siguientes están en
  [`docs/NAVEGADOR_SIGUE.md`](docs/NAVEGADOR_SIGUE.md), apartado «En qué punto estamos». Empezar por ahí.  <!-- SOMA_1109_ESTADO -->
  Reglas nuevas: **1110** lo que se envía por la WiFi pasa por `wifi_cola` (`src/drivers/wifi_cola.c`), que puede juntar acuses de TCP y cambiar el orden entre lo urgente y ellos; un tipo de trama que
  no pueda adelantarse a otra va por `tx_data_x`. Tras tocar la cola o TCP, `tests/test_aire_1110.c`.  <!-- SOMA_1110_COLA_WIFI -->
  **1111** quien use la caché con `rq->vivo` no puede dejar que el 304 llegue a la página (`hc_oye`), y lo guardado se vuelve a comprobar con el CORS de quien pide (`hc_puede`).  <!-- SOMA_1111_FETCH_CACHE -->
  **1112** las rayas del texto las pinta `rayas` (`web_layout.c`); `dec_*` viaja a los hijos con `text_decor`.  <!-- SOMA_1112_SUBRAYADO -->
  **1113** lo que cambia de aspecto sin tocar la página (`gen`) se apunta al pintar con `vivo_apunta` y se marca con `vivo_cambia` (`web_vivos.inc`); si no se sabe dónde cae, `anim_todo++` repinta la
  ventana. Quien pinte algo fuera de su caja con una imagen dentro tiene que dejar `s_viv.ok` a 0. Tras tocar el pintado, `BANCO_VENTANA=3`.  <!-- SOMA_1113_TROZOS -->
  **1114** `sombra` guarda esquinas: si cambia la cuenta de `reb_punto`, lo que dependa de algo nuevo tiene que entrar en la clave (`somg_de`).  <!-- SOMA_1114_SOMBRAS -->
  **1115** el orden de los puntos de acceso lo decide solo `bss_vale` (`iwl.c`). Los canales con radar: ver 1135.  <!-- SOMA_1115_BANDA -->
  **1116** en `tests/test_motor_web_959.py`, un bloque nuevo empieza por `if toca("NNNN"):`, no usa nada de otro bloque y no comparte archivos con nombre fijo: van a la vez.  <!-- SOMA_1116_ESPERAS -->
  **1117** lo que pida la página por la red lleva `rq.sigue = 1` (el plazo cuenta desde lo último recibido). Una respuesta con `rs.corte` está a medias: ni a la caché ni a decodificar sin intentar seguirla.  <!-- SOMA_1117_FOTOS -->
  **1118** cada salto de un vídeo de MediaSource es otro flujo con **el mismo** proceso vplay (`vps_flujo`, `VP_CMD_FLUJO`): todo bucle de espera del reproductor mira también `otro_flujo()`, y un flujo no empieza en cero (nada de "hasta el segundo 2"). Se prueba con `tests/prueba_saltos_1118.py` (QEMU).  <!-- SOMA_1118_SALTOS -->
  **1119** los dibujos de otro archivo (`web_dibujos.inc`) se apuntan al pintar y se piden en el turno de la pagina: ahi hay que llamar a `wdl_pump()`, o sin otra cosa en la red no llegan nunca. `size_block_w` con `fit` 2 = en la linea o flotando.  <!-- SOMA_1119_ESTILOS -->
  **1121** una foto de la lista del agente va detras de las cosas que se pulsan (`v->f`, de n + 1 a n + nf) y solo vale para GUARDA: la cosa numero n se pide con `na_cual`, nunca con `v->e[n - 1]`.  <!-- SOMA_1121_GUARDA -->
  **1122** los valores de CSS se parten con `next_tok` (tras un parentesis cerrado empieza otra cosa) y nunca a mano por los espacios; lo comparado con Chrome va en `tests/web/1122/*.html`, que deja sus lineas en `o`, con su `.txt`.  <!-- SOMA_1122_MASWEBS -->
  **1123** el cuerpo de una funcion puede soltarse en cualquier recogida (`js_codigo_suelta`): quien la llame coge `fn->b`, `fi->lx` y `fi->nvn` al empezar, tras mirar `fi->pz`, y no los vuelve a leer; se prueba con `HL_SUELTA=1 HL_GC_STRESS=n`.  <!-- SOMA_1123_MEMORIA -->
  **1124** expresiones regulares: `run()` (web_regex.c) es el rápido y recursivo; si se queda sin pila, `wre_exec` sigue con `web_regex_pila.inc`. Lo que se cambie en uno va en los dos: `test_regex_843` se compila también con `-DWRE_SOLO_PILA`. Un selector que Chrome rechaza se decide en `web_selval.inc` (una pseudoclase nueva entra ahí o su regla entera se pierde). Mientras corren los guiones de la carga, `doc->analiza` dice por dónde iría el analizador: `innerHTML` no ve ni borra lo de detrás.  <!-- SOMA_1124_PUBLICAS -->
  **1125** formas de objeto (`struct jforma`): las transiciones (`sig`, `mas`) no sujetan a nadie (van con los bits al revés o en memoria que no se mira) y `js_formas_poda` quita al recoger las que no se han marcado; quien guarde una forma tiene que hacerlo en memoria que se recorra. Dentro de `paint_tf` lo que recorta por fuera ya está contado (`s_tf_raiz`).  <!-- SOMA_1125_FORMAS -->
  **1126** Tablas: los bordes juntos, las `<col>` y los fondos de fila están en `web_tabla.inc` (rejilla `tj`, colocar) y `web_tabla_pinta.inc` (pintar); una celda de una tabla así no pinta sus bordes. Los títulos van fuera del borde: `titulos()`. Estilos de borde `BE_*`; `border_color == 1` con groove, ridge, inset u outset no es el color del texto. Lo generado en `apps/` va en `SRCFS_LOW_PRIORITY`.  <!-- SOMA_1126_TABLAS -->
  **1127** El analizador de HTML sigue la norma con las letras cruzadas y las tablas (`web_html_cruces.inc`: `rehace_letras`, `cierra_letra`; `tabla_fuera` en `web_html.c`). Para compararlo con Chrome: sopas de etiquetas con `innerHTML`, como `tests/web/1127/sopa.html`.  <!-- SOMA_1127_CRUCES -->
  **1128** En la cascada, `color` va en la primera vuelta con la letra, para que `currentcolor` sea el definitivo. El filtro de antepasados (`abl_node351`) apunta todas las clases: si se le pone un tope, las reglas que no quepan dejan de aplicarse sin avisar.  <!-- SOMA_1128_ANTEPASADOS -->
  **1129** El `load` de un `<iframe>` va por carga: `marco_t0` se compara con `load_t0` en `marcos_gira`. Quien busque un marco no toca `marco_load`.  <!-- SOMA_1129_MARCOS -->
  **1130** Antes de escribir en un documento que un parche no toca archivos protegidos: `git show --name-only --format= HEAD | grep -xFf protected.txt`.  <!-- SOMA_1130_PROTEGIDOS -->
  **1131** JavaScript: `EVAL_HOJA`/`var_ya`/`num_ya`/`cond` resuelven en el sitio lo corriente; lo raro sigue en `eval`. `arguments` se crea tarde (`scope.con_args == 2`, `args_ve`): quien llame a una función con una lista que pueda cambiar tiene que pasar por `call_closure`, que la copia. `__llano(v)` copia datos corrientes y da `undefined` si hay algo más. `tools/banco_web/ritmo.html` mide cosas sueltas.  <!-- SOMA_1131_PASOS -->
  **1132** Repintar por cuadros (`wp_cambios`, `web_vivos.inc`): con `fb_firma` puesto, cada primitiva de `fb.c` se apunta en vez de pintar. **Lo nuevo que pinte en la página sin pasar por esas primitivas, o que lea lo ya pintado, tiene que llamar a `fb_firma_op`** con todo aquello de lo que dependa; si no, no se repintará al cambiar. Lo que se salga de su caja, contarlo en `mas` (`paint_box`). Tras tocar el pintado: `BANCO_VENTANA=3`, que tiene que dar «mal 0».  <!-- SOMA_1132_FIRMA -->
  **1133** Chino, japonés y coreano: tercera letra de respaldo (`web_letras(2)`, `wf_resp`), `src/fonts/respaldo/chino.woff2`; se rehace con `tools/letras_1133.py`. Las caras de respaldo ya son las 253 a 255 y el número de cara cabe en 8 bits: no cabe otra sin bajar `WF_MAXWEB`. El proceso del navegador tiene un tope de 12 MiB (`USER_CODE_AREA`), contando la memoria fija: los búferes grandes, con `kmalloc`. `tools/programas_mod.py` lo comprueba al compilar.  <!-- SOMA_1133_CHINO -->
  **1134** El ancho exacto de una caja es `w` (entero) mas `cq` (1/64, lo que se aparta su contenido): quien calcule un ancho con decimales lo pone con `cq_pon`, que ademas tira lo ya colocado dentro. En el renglon todo va en 1/64 (`lxq`, `pend_sp`, `il_cabe`); no sumar anchos redondeados.  <!-- SOMA_1134_DECIMALES -->
  **1135** un canal con radar cuenta la mitad en `bss_vale`; el aviso de cambio de canal (elementos 37 y 60 de la baliza, en `conn_rx`) suelta la conexion y se busca de nuevo.  <!-- SOMA_1135_RADAR -->
  **1136** WebGL está en `src/user/gl` (solo websvc, con `SOMA_GL`; sin funciones de C: `cad.h`) y su parte de JavaScript en `web_js_gl.js`, que se carga la primera vez que una página nombra WebGL. Lo que corre en `parte_vertices` y `parte_puntos` va en varios núcleos: ni memoria ni llamadas al sistema ahí, y el dibujo sale idéntico con uno y con cuatro (`tests/web/1136/reparto.html`). `vm.inc` se compila dos veces (SSE2 y AVX2). `websvc` ocupa 11,7 de 12 MB.  <!-- SOMA_1136_WEBGL -->
  **1297** fluidez: el plan y las medidas están en `docs/NAVEGADOR_FLUIDEZ.md`. Antes y después de tocar algo que se mueva, `python3 tools/banco_web/fluidez.py --guarda` y `--compara` (y `webs`, con las grabadas). Lo que devuelve `wp_tick` se cuenta desde que vuelve: quien añada trabajo al bucle de `websvc.c` va entre `t_vuelve` y la resta.  <!-- SOMA_1297_RITMO -->
  **1298** `wc_estado` marca solo a quien puede dar estilo cada regla (`wies.k`): un estado nuevo entra en `PF_ESTADO` o en `estado`, y quien cambie el valor o la marca de un campo llama a `campo_va` ANTES y a `campo_cambia` después, nunca a `need_style = 1`. Lo que cambie las hojas puestas sin pasar por `wd_cambio` sube `doc->hojas_mut`. Se comprueba con `BANCO_INC=1 BANCO_RATON=150`.  <!-- SOMA_1298_RATON -->
  **1299** `width` y `height` de un `<canvas>` son sus puntos, no su medida (`repl_size`). Un texto largo de un atributo se reconoce por su dirección con `wd_cad_largo` mientras `wd_cad_sueltas` no cambie: quien suelte textos del documento por otra vía tiene que subirlo.  <!-- SOMA_1299_IMAGENES -->
  **1300** las cuentas por punto (mezclar, entre cuatro, promediar, desenfocar) van en `web_px.h`, sin divisiones, y cada una se comprueba en `tests/test_pixeles_1300.c` contra la fórmula lenta. Quien dibuje en un `<canvas>` sube `c->gen`: con ese número se decide si se repinta.  <!-- SOMA_1300_PIXELES -->
  **1301** quien escriba en `c->px` de un `<canvas>` llama a `toca()` con el rectángulo (o `toca_todo()`): lo que no se marca no se repinta. Se comprueba con `BANCO_VENTANA=3` y `tests/web/1301/lienzo.html`.  <!-- SOMA_1301_LIENZO -->
  **1302** `python3 tools/banco_web/parones.py URL` dice de qué es cada parón. En `wp_tick0`, lo que pueda ejecutar un script cede el turno con `CEDE()` si la tarea anterior ha sido larga. Lo que se haga con fotos en el hilo de la página, con tope `IMG_TURNO`.  <!-- SOMA_1302_PARONES -->
  **1303** quien lea un trozo de HTML aparte para ponerlo luego en otro sitio usa `wd_parse_fragment_en` y dice cuál es ese sitio: dentro de un `<svg>`, `<circle/>` se cierra solo.  <!-- SOMA_1303_TROZOS -->
  **1304** en la función de ratón de una ventana, `wheel` solo dice el sentido: cuánto se mueve lo dan `rueda_px(wheel, puntos)`, `rueda_filas(wheel, filas)` o, si va de una en una, `rueda_pasos(wheel)` (`src/ui/rueda.h`). Se entrega en cada cuadro mientras quede movimiento.  <!-- SOMA_1304_RUEDA -->
  **1305** en la capa 2 (`wp_fijos`) solo se pintan los fijos y los pegajosos pegados, dos veces, sobre negro y sobre blanco: lo que lea lo que hay debajo tiene que dar 1 en `mira_debajo` (va de remiendo). Lo pintado en el margen puede ser de antes del último cambio: lo que está al día es `[s_val0, s_val1)`. Tras tocar el orden de pintado, los fijos o `publish()`: `BANCO_SCROLL=1800 BANCO_SCROLL_MIRA=1`, que tiene que dar «0 distintas».  <!-- SOMA_1305_SCROLL -->
  **1306** lo que pinte algo nuevo en un `<svg>` lo apunta también en `S->lis` (`sl_pon`), o pone `raro`: si no, al cambiar no se vería. Un filtro nuevo dice en `fil_margen` hasta dónde alcanza. Se comprueba con `BANCO_SVG=1 BANCO_VENTANA=3` y `tests/web/1306/figuras.html`.  <!-- SOMA_1306_FIGURAS -->
  **1307** quien lea la ventana al pintar (como `backdrop-filter`) apunta en `L->bdf` su zona y hasta dónde mira, y lee con `fondo_lee`. Se comprueba con `BANCO_VENTANA=3` y `tests/web/1307/cristal.html`.  <!-- SOMA_1307_CRISTAL -->
  **1308** `gu_trae` solo da lo guardado con `L->guarda` a 1, y eso solo se pone entre `firma_pasa` y pintar los cuadros que cambian. Todo lo que cambie lo que se ve dentro de una caja tiene que llegar a la firma (1132). Se comprueba con `BANCO_VENTANA=3` y `tests/web/1308/anima.html`.  <!-- SOMA_1308_GUARDADO -->
  **1309** en la capa de los fijos, lo que se pinta de remiendo ocupa su rectángulo entero, no solo lo que se ve de él: quien lo quite o lo mueva limpia el rectángulo (`s_rem`).  <!-- SOMA_1309_FRANJA -->
  **1310** Tras cada parche de JavaScript, `python3 tools/banco_web/t262.py` (medio minuto) y, una vez por tanda, con `--de 1` (diez): nada que no esté en `tests/t262_fallan.txt` puede fallar. Si pasan más, `--de 1 --apunta` rehace la lista. La velocidad, con `ritmos.py --compara`; el plan y su estado, en `docs/NAVEGADOR_JAVASCRIPT.md`.  <!-- SOMA_1310_MEDIDORES -->
  **1311** En `web_js_gc.c`, los bloques de un trozo por detrás de `nblocks` no se han dado nunca: nadie los mira al marcar. `avanza_cierra` va siempre justo antes de `sweep`.  <!-- SOMA_1311_MEMORIA -->
  **1312** `jser` (web_js_lib3.c) recorre los objetos por su forma: todo lo que pueda ejecutar código de la página dentro de un `stringify` tiene que poner `c->limpio = 0`.  <!-- SOMA_1312_JSON -->
  **1313** `js_claves_mete` da las claves de una forma compartida ya en orden (`fo->cl`). Nada puede cambiar una forma que no sea `propia`.  <!-- SOMA_1313_CLAVES -->
  **1314** Las funciones de JavaScript van por `web_js_bc_comp.inc` (el traductor) y `web_js_bc_maq.inc` (la máquina); el árbol (`eval`/`exec`) queda para `with`, `eval` directo, módulos y scripts sueltos. Una novedad del lenguaje hay que ponerla en los dos sitios. Un `setjmp` nuevo que recoja fallos lleva `JTRY_BC(rt, tb)`. Lo que guarde un `struct bcf *` tiene que volver a leer `rt->fr` tras cualquier cosa que pueda parar una corrutina. Los valores que solo estén en `rt->rp` por encima de `bc_cima` no los ve el recolector. `BANCO_JS=arbol` compara con el árbol.  <!-- SOMA_1314_INSTRUCCIONES -->
  **1315** `web_html.c` y `web_css.c`: el tope de nodos es `TOPE_NODOS` (con memoria grande manda `ar.limit`). Nada que recorra los hermanos por cada elemento: el número de orden lo da `orden_de` y `a ~ b`, `detras_de` (lo recordado vale mientras no cambie `wd_gen` o dentro de `ti_abre`).  <!-- SOMA_1315_NODOS -->
  **1316** `js_run_micro` no hace nada si `rt->nido`: las microtareas, solo con la pila vacía. Los mensajes (puertos, `postMessage`) van por `__tarea`, no por `setTimeout`. Las funciones de un objeto del navegador se definen en su clase (`X.prototype`), no en cada objeto. Las comprobaciones contra robots no se investigan ni se rodean.  <!-- SOMA_1316_VIVO -->
  **1317** lo que se pregunta en cada fotograma no recorre la página: se guarda la respuesta con lo que la puede cambiar (`s_maq_n` al colocar, `g_inc_n` al rehacer un estilo, `wd_gen_a` con el árbol, `wd_gen` también con los atributos). Quien cambie el árbol sube `wd_gen` y `wd_gen_a`.  <!-- SOMA_1317_RECORRIDOS -->
  **1318** una clave de propiedad se saca con `js_tokey` (deja pasar los símbolos); `js_tostr` es para texto de verdad y lanza con un símbolo.  <!-- SOMA_1318_NORMA -->
  **1319** un texto puede ir en varios trozos (`wii.todo`, `ntodo`, `base`): para pasar de posición en el nodo a posición en pantalla se usan `IT_T` e `IT_N`, no `it->txt`.  <!-- SOMA_1319_CSS -->
  **1320** las fotos se escalan en `web_escala.inc` (primero a lo ancho, luego a lo alto); la caché de fotos escaladas distingue también `pixelated` (`s_cerca`).  <!-- SOMA_1320_FOTOS -->
  **1321** el texto de `web_js_*.h` es constante y se puede recordar por su dirección (`pz_casa`); el de las páginas, no: lo mueve y lo suelta el recolector.  <!-- SOMA_1321_ARRANQUE -->
  **1322** los mensajes entre documentos pasan por `ser`/`conPuertos` al salir y por `recibe` al llegar (preludio); quien añada otro camino entre documentos usa esos dos.  <!-- SOMA_1322_PUERTOS -->
  **1323** una cuenta de CSS que compara o redondea porcentajes se rehace al colocar (`wexpr_texto`); quien lea un `wlen` mira antes `ex`. Lo que se pruebe a leer y se deshaga en el analizador se apunta, o el tiempo se dobla en cada nivel (`nf_no`).  <!-- SOMA_1323_AL_DETALLE -->
  **1324** un error nuevo que pueda ver una página web se escribe en castellano en el código y su texto de Chrome va en la tabla de `web_js_ingles.inc`; los del documento empiezan por su nombre (`NotFoundError: ...`) y salen como `DOMException`. El nombre del navegador, solo en `web_nombre.h`.  <!-- SOMA_1324_NOMBRE -->
  **1325** una imagen de página con `state == 2` puede no tener puntos todavía (`px == 0`, guardada en `crudo`): quien los necesite al momento pide con `ahora` en `struct wimginfo`, y quien pinte mira `px` antes.  <!-- SOMA_1325_FOTOS -->
  **1326** `python3 tools/banco_web/memoria_js.py URL` dice quién pidió la memoria de JavaScript que sigue viva. Una función traducida no puede guardar nodos del árbol: lo que necesite, copiado o como sitio en el texto (`bcnom`). Los nodos se piden con `js_alloc_nodo`. Lo que el motor tenga que contar a la consola va por `W3C_MEDIDAS` y `wp_medidas`.  <!-- SOMA_1326_MEMORIA_JS -->
  **1327** Todo lo que en el navegador pueda durar más de unos milisegundos tiene que ceder (`wu_tick`) y dejar que lo corten: los scripts con `js_step` (`js_corta`), la red con `unet_corta`, los diálogos en `dialogo_gira`. El hilo trabajador espera siempre con `r3_espera`, no con `web_r3_wait` a pelo. `python3 tests/prueba_atasco_1327.py` lo comprueba en QEMU.  <!-- SOMA_1327_ATASCOS -->
  **1328** En `browser_handle_key`, Control y Mayús son `tec_ctrl()` y `tec_mayus()` (como estaban al pulsar), nunca `keyboard_ctrl_held()`. La pestaña de destino se calcula con `pest_ira()`, que cuenta lo que hay en la cola. Los cambios en la interacción se prueban con `python3 tests/prueba_interaccion_azar_1328.py` (QEMU).  <!-- SOMA_1328_INTERACCION -->
  **1329** Cada pestaña lleva la tanda de encargos a la que pertenece (`struct tab.ctx`, `s_ag_ctx`): lo que se le enseñe al modelo sobre pestañas pasa por `ag_pestanas`. Lo que se le dice a SOMA para navegar lo entiende `na_orden` (nav_agente.c) y decide si es para el navegador `ar_navega` (agent_ruta.c); con frases nuevas, sus pruebas.  <!-- SOMA_1329_DE_CERO -->
  **1330** `python3 tools/banco_web/autonomo.py --local` tras tocar el agente, `web_elems.inc` o la carga de la página; `--sistema` para lo mismo en QEMU. Los fallos y lo pendiente, en `docs/NAVEGADOR_BANCO.md`. Las webs que piden demostrar que hay una persona se apuntan y se dejan. Un `<script async>` va por `host_load_script`, no en su sitio.  <!-- SOMA_1330_BANCO_AUTONOMO -->
  **1331** `document.write` va por `web_escribe.inc`: `d->analiza` es el script en el que estaría parado el analizador, `d->tras` un `<script src>` escrito que aún no ha corrido. Tras ejecutar un script de la página hay que llamar a `wjs_escribe_fin`.  <!-- SOMA_1331_ESCRIBE -->
  **1332** `python3 tests/prueba_fondo_1332.py` tras tocar el cambio de pestaña o la carga del documento. `wp_abre_fondo` baja el documento en una corrutina (`p->trae`), `p->fondo` retiene los scripts hasta `wp_pag_ve`. En el banco, `BANCO_FONDO=1`.  <!-- SOMA_1332_FONDO -->
  **1333** lo que pare, recoja o lance el proceso del navegador pasa por `turno()` en `web_r3.c`. Un fallo de «a veces» se busca con `tools/banco_web/desgaste.py` (motor suelto, con `--san`) y `tests/prueba_desgaste_1333.py` (QEMU); `navegador turnos` tiene que dar 12 de 12.  <!-- SOMA_1333_DESGASTE -->
  **1334** la ampliación con dos dedos es `wp_pinza_pc` (motor) y `s_pin_t` (ventana); el desplazamiento de la ventana va siempre a la escala que se ve. Lo que coloque según el tamaño de la ventana usa `LVW/LVH` en `web_page.c`, no `p->vw`. Se prueba sin pantalla táctil con `tactil pinza` y `tests/prueba_pinza_1334.py`.  <!-- SOMA_1334_PINZA -->
  **1335** con la página ampliada con los dedos, lo fijo se coloca desde `vent_col` (la ventana de colocar), no desde `L->scroll_x/y`; quien pregunte por una caja fija tiene que tener el desplazamiento de ahora en `L->scroll_x/y`.  <!-- SOMA_1335_FIJOS -->
  **1336** una medida fija en la maquetación (un tamaño por defecto, un hueco) va con `zpx()`; lo que mide una imagen llega ya con el zoom (`img_zoom`). Tras tocar algo de eso: `python3 tools/banco_web/pinza.py tests/web/*/*.html` y `test_motor_web_959.py 1336`.  <!-- SOMA_1336_ZOOM_ENTERO -->
  **1337** la página ampliada no es la de antes multiplicada: nada que dependa del sitio (dónde quedarse, qué se ve) se calcula multiplicando el desplazamiento; se apunta un elemento (`wp_ancla`) y se pregunta dónde ha quedado (`wp_ancla_donde`).  <!-- SOMA_1337_ANCLA -->
  **1338** todo lo que se le conteste a un script (o llegue de él) con una medida pasa por `src/apps/web_medida.inc` (`jh_*`, `wc_a_css`, `wc_de_css`); el resto del motor va en puntos de pantalla. Una función nueva del `wjs_host` con medidas necesita su `jh_`. Para medir puntos de verdad en una prueba: `-C 1` en el banco.  <!-- SOMA_1338_MEDIDAS -->
  **1339** a un script nunca se le contesta una medida vieja para ahorrar tiempo: puede estar esperando a que cambie. Las tablas de `web_incr.inc` crecen; si se añade otra forma de selector, se prueba con `BANCO_INC=1` y `tests/web/1339/reglas.html`, y rompiéndola a propósito para ver que falla.  <!-- SOMA_1339_CNN -->
  **1340** los `z-index` de la página pasan por `WL_Z_PAGINA` (web_layout.h): desde 0x7FFFFF00 el orden es de lo que va por encima de todo. Quien escriba en el estilo de algo de dentro de un `<svg>` sin pasar por `compute_node` tiene que sumar en `wc_svg_gen`; se comprueba con `BANCO_SVG=1` («viejos 0»). Dentro de una misma tarea de JavaScript el reloj de las animaciones no avanza.  <!-- SOMA_1340_ENCIMA -->
  **1341** lo que se lee de `out` en `web_net.c` o `web_h2.inc` antes de que acabe la petición se copia primero: cualquier cosa que llame a `wu_tick`, `web_yield` o `unet_idle` (descomprimir, analizar) deja que otra descarga lo cambie de sitio. La prueba es `tests/fuzz_h2_1000.c`.  <!-- SOMA_1341_AMEDIAS -->
  **1342** en `web_regex.c`, lo que va dentro de `(?<=...)` tiene sus listas al revés (`atras`): todo lo que gaste letras tiene que mirar esa marca, en los dos motores. Tras tocarlo, `python3 tests/test_regex_1342.py 30000 semilla` con Node: 0 distintas.  <!-- SOMA_1342_DETRAS -->
  **1343** `web_js_gc.c` recoge a la vez que la página: lo que un ayudante lee puede estar cambiando, y lo escrito lo dice `wh_paginas`. Quien guarde punteros a cosas de JavaScript fuera del montón tiene que ser raíz en `gc_marca_todo`, que se repite en cada ronda. Tras tocarlo, `python3 tests/test_motor_web_959.py 1343` y, en SOMA, `tests/prueba_recogida_1343.py`: falta 0. Un solo montón a la vez (`s_cc`).  <!-- SOMA_1343_A_LA_VEZ -->
  **1344** un objeto de JavaScript ocupa según su clase: se crea con `js_obj_cls(rt, proto, JC_...)`, nunca con `js_obj_new` y `->cls =` después (salvo ERROR, BOUND, PROXY y las que no usan `u`). Antes de leer `u.host.p`, mirar la clase y el `kind` (`host_p`). Un ámbito `corto` no tiene `this_v` ni lo que sigue. Tras tocarlo, `OBJP=1` en el banco y `python3 tests/test_motor_web_959.py 1344`.  <!-- SOMA_1344_MENOS_MEMORIA -->
  **1345** el montón del navegador puede tener páginas devueltas al sistema (`h_devuelve`, `websvc.c`): de un bloque grande libre solo vale la primera página, y lo que se reserve ahí viene a cero o con basura: nunca se da por hecho. Tras tocar ese montón o `devuelve` en `web_r3.c`, `python3 tests/prueba_devuelve_1345.py`.  <!-- SOMA_1345_DEVUELVE -->
  **1346** para apuntar un parche en todos sus sitios, `alta_tema` de `tools/entrega.py`; para saber qué ha cambiado, `tools/banco_web/dos_motores.py` con las webs de `webs_97.txt`.  <!-- SOMA_1346_CIERRE -->
- **Archivos y arrastrar y soltar** (lo pidió el autor; decide lo que sea mejor para quien lo usa).  <!-- SOMA_761_ROMS_EDITABLES -->
  Hechos: 762 el motor de operaciones, 763 la selección múltiple, 764 arrastrar y soltar en Archivos, 765 soltar en las
  aplicaciones, 766 fechas y nombres largos y 767 buscar en las subcarpetas. Siguen: las aplicaciones como origen (una imagen
  del navegador, un adjunto de Correo...). Pedido el 13-12 (en este orden): 768 Abrir con, favoritos, ocultos y expulsar (hecho);
  769 renombrar en lote (hecho); 770 pestañas (hecho); 771 el escritorio con archivos (hecho) (soltar en el escritorio pregunta si ordenarlo por tipo;
  clic derecho > Ordenar); 772 el dock, hecho (esquina opuesta a la barra, papelera, lanzadores arrastrados desde el menú de SOMA,
  se oculta solo); 794: el dock es una solapa del color de la barra pegada a la esquina derecha, como los cajones (pedido el 14-12).

- **El Deconstructor completo** (lo pidió el autor). Hoy juega 30 s fijos y solo saca lo que se ve al principio. Plan:
  - explorar jugando de verdad, por ramas con partidas guardadas, guiado por el código nuevo que se alcanza;
  - seguir el código de toda la ROM, también lo que no se ejecuta (vectores, llamadas, tablas de saltos, bancos);
  - sacar como gráficos editables las zonas que lo parezcan;
  - un informe de cobertura.

  Primero Game Boy, luego Mega Drive, luego una consola por parche (NES, Master System y Game Gear, Super Nintendo...).
  Hecho: 774 Game Boy (explorar por ramas, seguir el código sin ejecutarlo, cobertura.txt), 775 sus gráficos que no se vieron
  776 todo ello en la Mega Drive, 777 la NES, 778 Master System y Game Gear, 779 Super Nintendo, 780 PC Engine, 781 Game Boy
  Advance, 782 Atari 2600, 783 SG-1000, 784 MSX, 785 ColecoVision, 786 Atari 7800, 787 Neo Geo, 788 WonderSwan, 789 Lynx, 790 32X, 791 Commodore 64,
  792 Amstrad CPC y 793 Neo Geo Pocket. Siguen las de disco (Neo Geo CD, Mega CD), una por parche.
- **`fuzz_js_541` con clang en Linux:** fallo interno de ASan al liberar memoria del recolector de JavaScript. Con gcc y valgrind
  está limpio, y GitHub no lo ejecuta (`docs/PARCHE_750_GITHUB.md`).
- Del autor, sin fecha: Amiga 500 y MS-DOS en Consolas (aparcados); lo de «Ideas pendientes» de arriba.
