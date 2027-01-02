# 🧠 SOMA v0.3 pre-beta — AI-Native Operating System with the Horizonte desktop

SOMA (Sistema Operativo Multi-Agente) es un sistema operativo experimental de 64 bits para arquitecturas x86_64 y AArch64 desarrollado desde cero en C freestanding y ensamblador, sin Linux, sin glibc ni dependencias externas.

> **🍓 Primera versión que arranca en una Raspberry Pi 5 real.** Probada en placa: consola de texto y escritorio gráfico por HDMI a la resolución del monitor, teclado y ratón USB en los cuatro puertos y ventilador activo. También se puede probar sin placa en una Pi 5 emulada (QEMU `raspi5b`).

Diseñado desde el hardware como entorno nativo para agentes de Inteligencia Artificial, SOMA integra un escritorio gráfico TrueColor acelerado en Ring 0, multitarea multiventana, pila de red TCP/IP y almacenamiento persistente.

<!-- SOMA_339_GITHUB -->
**Lo que llega de fuera no se analiza en el núcleo.** Las descargas, el TLS, las páginas web, el correo, YouTube, los canales de
noticias, el navegador, Python, C, JavaScript, el vídeo y el motor de IA local corren en **ring 3**, cada uno en su proceso y con
lo justo para trabajar (ver *Red: el núcleo no habla con Internet*).

> **🧪 Fase pre-beta (v0.3.0-prebeta).** El sistema se usa a diario en QEMU y en un ThinkPad T480s real, pero sigue siendo
> experimental: guarda copia de tus datos y no lo instales como único sistema. Los cambios de esta fase están en
> [CHANGELOG.md](CHANGELOG.md). Para informar de un fallo, abre una *issue* con lo que hiciste, el equipo y, si puedes, la
> salida de la consola serie (las líneas `[ESCRITORIO]`, `[WATCHDOG]` o el informe de pánico).

<!-- SOMA_750_GITHUB -->
> **🎮 Nuevo en esta publicación (parches 690 a 750): Consolas, con 25 sistemas y una Juegoteca para todos.** A la Mega Drive,
> Master System, Game Gear, NES y Super Nintendo se suman **Atari 2600 y 7800, Neo Geo (AES, MVS y CD), SG-1000,
> ColecoVision, MSX, PC Engine, Game Boy, Game Boy Color y Advance, WonderSwan y WonderSwan Color, 32X, Mega-CD, Atari Lynx,
> Neo Geo Pocket y Pocket Color, Amstrad CPC y Commodore 64**, todas escritas desde cero y emuladas en su proceso de **ring 3**.
> La **Juegoteca** tiene la ficha de los 18.409 juegos que salieron (1.510 con sinopsis escrita aquí), carátulas que se
> descargan solas, más de 60 juegos libres que se bajan y se juegan con un clic, y una bienvenida que guía paso a paso. Lee
> carpetas con miles de ROM sin pararse, también dentro de `.zip`. Además: pídele a SOMA «quiero jugar al Sonic»; crea juegos de
> Mega Drive en Python con la IA; y el **Deconstructor** desmonta un juego de Game Boy o Mega Drive en código, gráficos y música,
> y lo vuelve a montar. El MSX trae la BIOS libre C-BIOS; la Neo Geo, una propia de SOMA; las demás BIOS (ColecoVision, CPC, C64) las pones tú, y SOMA
> te dice cuál falta. Detalle en *Consolas* (más abajo) y en [CHANGELOG.md](CHANGELOG.md).

<!-- SOMA_650_CI_MAC -->
> **✅ Parche 650:** la CI de GitHub vuelve a pasar en macOS (Apple Silicon) y `make ci` avisa desde Linux de lo que la rompería.

<!-- SOMA_647_TERMINAL --> <!-- SOMA_648_AYUDA --> <!-- SOMA_649_TERMINAL_VIVA --> <!-- SOMA_651_HISTORIAL --> <!-- SOMA_652_PAGINA --> <!-- SOMA_653_DESHAZ --> <!-- SOMA_654_COLOR --> <!-- SOMA_655_ERRORES --> <!-- SOMA_656_TUBERIA --> <!-- SOMA_657_ALIAS --> <!-- SOMA_658_MENU --> <!-- SOMA_659_PROGRESO --> <!-- SOMA_660_BLOQUES --> <!-- SOMA_661_CLIC --> <!-- SOMA_662_EXPLICA --> <!-- SOMA_663_SIGUIENTE --> <!-- SOMA_664_VISTA --> <!-- SOMA_665_AVISOS --> <!-- SOMA_666_RECETAS --> <!-- SOMA_667_SESION --> <!-- SOMA_668_SINONIMOS --> <!-- SOMA_669_UNIX --> <!-- SOMA_670_BUSCAR --> <!-- SOMA_671_CONFIRMA --> <!-- SOMA_672_DICTADO --> <!-- SOMA_673_PESTANAS --> <!-- SOMA_674_VARIABLES --> <!-- SOMA_675_PRINCIPIANTE --> <!-- SOMA_676_INTERMEDIO --> <!-- SOMA_677_EXPERTO --> <!-- SOMA_678_DIARIO --> <!-- SOMA_679_PESTANAS_VIVAS --> <!-- SOMA_680_MEMORIA --> <!-- SOMA_681_QUIETA --> <!-- SOMA_683_EDICION --> <!-- SOMA_684_PARECIDO --> <!-- SOMA_685_COLORES --> <!-- SOMA_686_SUBORDENES --> <!-- SOMA_687_UNIX2 --> <!-- SOMA_688_SORT -->
> **⌨️ Parches 647-688: la Terminal, cómoda.** `cd` y rutas relativas (empieza en Mi unidad), Tab que completa órdenes y
> rutas y enseña las opciones, «¿querías decir listar?» ante una errata, historial de 64, y **ayuda interactiva**: pregunta
> «? cómo comprimo una carpeta» y te da la orden, un ejemplo y cómo pedírselo a SOMA, con la orden lista para Tab.
> Y mientras SOMA trabaja, la línea dice qué está haciendo y cuánto lleva; **Ctrl+C** lo para. El historial sugiere mientras
> escribes, **Ctrl+R** lo busca y se guarda entre reinicios. Lo que no cabe se pagina, y `help` empieza por lo más usado.
> `rm` manda a la Papelera y **`deshaz`** vuelve atrás lo último. La línea se colorea al escribir y enseña el uso de la orden.
> Si algo falla, escribe **`?`** y SOMA te explica qué ha pasado y cómo arreglarlo. Y las tuberías entienden frases:
> `cat acta.txt | traduce al inglés`. Con `alias` creas tus atajos (`alias x -u 3` guarda las tres últimas órdenes) y `cd` recuerda las carpetas que visitas (`cd we`). Tab abre un menú para elegir y **Ctrl+F** busca en la pantalla. Lo que no tiene vuelta atrás, SOMA lo pregunta antes. Y se pueden dictar las órdenes (mantener Alt) y abrir pestañas (Ctrl+T) o paneles (Ctrl+D). Para quien viene de bash: variables (`X=1`, `$X`), `for`, `cut`, `sed`, `awk`, `tr` y `seq`. Lo largo tiene barra de progreso, y Copiar copia la salida de la última orden. Doble clic en un archivo o carpeta de la salida lo abre.
> Entiende `dir`, `borrar`, `salir`, `sudo`... y te dice la orden de SOMA; y lo de Linux (`&&`, `grep -r`, `find -name`,
> `cp -r`, `mv *.md`) funciona. Y `? <orden>` te dice qué hará antes de ejecutarla; tras cada orden, la siguiente lógica queda sugerida.
> `cat` de un CSV lo enseña como tabla, y el de un Markdown (y las respuestas de SOMA), con formato; y avisa
> cuando algo largo termina mientras estás en otra ventana.

<!-- SOMA_646_ORQUESTA -->
> **🧭 Parche 646: pídeselo con tus palabras, también en la Terminal.** Escribe en la Terminal «muéstrame los archivos de
> Documentos que empiecen por a», «crea una carpeta Viajes en Documentos» o «resume el acta de la reunión» y el resultado sale
> ahí mismo. SOMA lista, cuenta, crea, renombra, copia, comprime y manda a la Papelera sin pasar por el modelo; y cuando una
> petición tiene varias partes («lee el acta y hazme una presentación con los acuerdos») el modelo la hace por pasos y encarga
> cada parte a la aplicación que sabe hacerla (`pide`). Y si preguntas por algo que tienes en pantalla, SOMA la mira. Detalle: [docs/PARCHE_646_ORQUESTA.md](docs/PARCHE_646_ORQUESTA.md).

<!-- SOMA_645_GITHUB_ESTABLE -->
> **✨ Publicación anterior (parches 641 a 645):** el núcleo x86_64 tiene **más sitio** (la zona baja pasa a 96 MiB) y
> **adelgaza de 41 a 29 MiB**: la IA local, el vídeo, el navegador aislado, la voz, JavaScript, C, Python y el modelo del
> traductor de órdenes van en el módulo de arranque `programas.mod`, con su huella SHA-256 comprobada. En el menú de SOMA ya
> salen **todas las aplicaciones** (en «Crear» faltaban Montaje y Presentaciones; en «El equipo», SSH, VPN, El Minero...). Y
> las **comprobaciones de GitHub** vuelven a pasar con gcc 15 y van en máquinas fijas, con un aviso temprano que no bloquea
> cuando GitHub estrena compilador (`tools/github_check.py` las reproduce antes de subir).

<!-- SOMA_640_GITHUB -->
> **Antes (parches 622 a 639): un editor de vídeo y un programa de presentaciones.** **Montaje** es un
> editor de vídeo como iMovie: línea de tiempo con miniaturas, transiciones, títulos con estilos, sonido de los clips con música,
> voz en off y atenuación, filtros y ajustes de color, velocidad, formatos vertical y cuadrado, deshacer, y un **montaje
> automático** con una frase («haz un montaje con los vídeos de ayer»). Exporta a MP4 (H.264 y **AAC** propios) con el
> codificador en un proceso aislado de **ring 3**. **Presentaciones** es la alternativa a PowerPoint: 8 temas y 8 diseños,
> formas, imágenes, **tablas y gráficos** (columnas, barras, líneas, tarta y anillo), logo, pie y número en todas las
> diapositivas, presentar a pantalla completa con transiciones, animaciones y **vista del orador**, PDF y **PowerPoint de ida y
> vuelta** (lo de fuera se lee aislado en ring 3), y **crear una presentación con una frase**. Además, la **pantalla táctil** del
> T480s (ELAN) ya responde a los toques. Todo, parche a parche, en [CHANGELOG.md](CHANGELOG.md); para trabajar en el proyecto
> con Claude, [CLAUDE.md](CLAUDE.md).

<!-- SOMA_621_GITHUB -->
> **🧭 Publicación anterior (parches 539 a 620): un sistema completo que gasta lo mínimo.** El escritorio duerme hasta que pasa
> algo; procesos aislados en direcciones al azar, cortafuegos, permisos, caja fuerte y copias cifradas; el reproductor con MP4,
> MKV y WebM; Bluetooth, imprimir, accesibilidad, papelera, avisos, registro y búsqueda global; captura y vídeo HD en la barra,
> batería, pantalla táctil y emoji.

---

## 💽 Novedad de la v0.3: arrancar SOMA desde un pendrive en un PC x86_64

La principal novedad de esta versión es que SOMA arranca **en un PC real desde un pendrive USB**, sin instalar nada en el
disco del ordenador. Está probado a fondo en un **Lenovo ThinkPad T480s** (pantalla, teclado, trackpad, USB, Ethernet, WiFi
Intel 8265 con 802.11n/ac, audio, cámara, batería y brillo); en otros PC x86_64 con UEFI debería arrancar, aunque el soporte de su
hardware puede ser parcial. En sobremesa: el Ethernet Intel I219 de las generaciones nuevas (Comet Lake a Lunar Lake, probado en
un Dell OptiPlex 5090), la rueda de los ratones USB y el apagado por ACPI aunque falle el intérprete.  <!-- SOMA_441_I219 --> <!-- SOMA_442_I219_TX --> <!-- SOMA_443_I219_RESCATE --> <!-- SOMA_434_RATON_APAGADO -->

**Qué necesitas:** un pendrive de **8 GB o más** (32 GB o más para que MODELOS tenga sus 16 GiB), un PC de 64 bits con **UEFI** o con BIOS antigua (1643) y, para compilar,
**Docker** (Docker Desktop en Windows y Mac) y **Python 3**.

Al actualizar, la versión de antes se guarda en el pendrive y la nueva **arranca a prueba**: si no llega al escritorio, el
siguiente arranque vuelve solo a la anterior (también en el menú: «SOMA - Versión anterior»; orden `actualizacion`).  <!-- SOMA_586_ACTUALIZA_SEGURA -->

La **hora se pone sola por la red** (HTTPS con certificado verificado, varios servidores que deben coincidir; orden `hora red`).  <!-- SOMA_587_HORA_RED -->

**Busqueda global**: lo que se escribe en el orbe busca tambien en Mi unidad (nombre y contenido, documentos y hojas incluidos) y en el correo (orden `buscar`).  <!-- SOMA_612_BUSQUEDA -->
**Carpetas compartidas**: abre las carpetas de Windows, Samba o un NAS para listar, bajar y subir archivos (orden `smb`).  <!-- SOMA_613_SMB -->
**Captura en la barra**: la camara de la barra hace fotos y videos de la pantalla; grabando, se ve un punto rojo.  <!-- SOMA_614_CAPTURA_BARRA -->
**Bateria en la barra**: en un portatil, la carga junto a la hora, avisos de bateria baja y el modo de energia a un clic.  <!-- SOMA_615_BATERIA -->
**Grabacion de pantalla en HD**: videos a tamano real y 30 tramas/s en H.264 (MP4, o MOV con sonido), sin limite de memoria.  <!-- SOMA_616_GRABACION_HD -->
**Pantalla tactil**: tocar, arrastrar, mantener pulsado y desplazar con dos dedos en las pantallas tactiles USB (como la del T480s).  <!-- SOMA_617_TACTIL -->
**Pantalla tactil de verdad**: funciona aunque la pantalla siga en modo raton o declare mal su Contact ID (Melfas/LG de los ThinkPad); `tactil` dice que pasa.  <!-- SOMA_637_TACTIL_REAL -->
**Pantalla tactil ELAN** (la del T480s): sus informes de 10 dedos se leen enteros.  <!-- SOMA_638_TACTIL_ELAN -->
**Lector de huellas**: reconoce el del T480s y lo ensena en Ajustes; la pantalla de bloqueo esta preparada para el dedo (falta el controlador del sensor).  <!-- SOMA_619_HUELLA -->
**Emoji**: en color en todo el texto, y un selector con Control+. que los escribe donde estes escribiendo.  <!-- SOMA_620_EMOJI -->
**Montaje (editor de video)**: une videos y fotos con cortes, fundidos, deslizar, paso a negro, Ken Burns y titulos, y exporta a MP4 H.264 de 480p a 1080p (orden `montaje`; la ventana llega en el siguiente parche).  <!-- SOMA_623_MONTAJE_PROYECTO -->
**Montaje, la ventana**: editor de video al estilo de iMovie con biblioteca, visor y linea de tiempo (arrastrar para mover y recortar, S para cortar, Espacio para reproducir); icono de la claqueta en el panel.  <!-- SOMA_624_MONTAJE_APP -->
**Sonido AAC**: codificador AAC propio; grabar la pantalla con sonido da un .mp4 normal (AAC) que se abre en cualquier sitio.  <!-- SOMA_625_AAC -->
**Montaje con sonido**: el sonido de cada clip, musica de fondo que baja sola cuando hablan los clips, volumen y fundidos, forma de onda, vista previa con sonido y exportar con sonido.  <!-- SOMA_626_MONTAJE_SONIDO -->
**Montaje: filtros y velocidad**: 8 filtros, brillo, contraste, saturacion, temperatura y vineta por clip, y camara lenta o rapida (de 0,25x a 4x).  <!-- SOMA_627_MONTAJE_FILTROS -->
**Montaje profesional**: deshacer y rehacer, videos verticales (9:16) y cuadrados, preajustes para YouTube y Shorts, J/K/L, marcadores, iman y autoguardado.  <!-- SOMA_628_MONTAJE_PRO -->
**Montaje automatico**: "SOMA, haz un montaje con los videos de ayer": SOMA mira cada fotograma, escucha el ritmo de la musica y monta lo mejor, cortado a golpe (tambien con el boton Automatico).  <!-- SOMA_629_MONTAJE_IA -->
**Montaje, el acabado**: tira de miniaturas en la linea de tiempo, rotulos en banda y creditos que suben, voz en off con el microfono (tecla R) y sonido normalizado al exportar.  <!-- SOMA_630_MONTAJE_ACABADO -->
**Montaje en ring 3**: al exportar, el video y el sonido se codifican en un proceso aislado de ring 3 y el sistema sigue fluido.  <!-- SOMA_631_MONTAJE_RING3 -->
**Presentaciones**: diapositivas con temas, disenos, texto, imagenes y formas; exporta a PDF (orden `presenta`).  <!-- SOMA_632_PRES_NUCLEO -->
**Presentaciones, la ventana**: editor al estilo de Keynote y PowerPoint: miniaturas, texto que se edita en su sitio, asas, guias que pegan e inspector; icono en el panel.  <!-- SOMA_633_PRES_VENTANA -->
**Todas las aplicaciones en el menú**: cada categoría de Inicio muestra todas las suyas (en Crear faltaban Montaje y Presentaciones; en El equipo, SSH, VPN, Primeros pasos, El Minero y Red local).  <!-- SOMA_644_LANZADORES -->
**Presentar**: a pantalla completa con transiciones y animaciones paso a paso, y la vista del orador (O) con la siguiente diapositiva, las notas y el reloj.  <!-- SOMA_634_PRES_PRESENTAR -->
**Presentaciones y PowerPoint**: abre y guarda .pptx (lo de fuera se lee aislado en ring 3), con textos, vinetas, formas, imagenes, fondos, transiciones y notas.  <!-- SOMA_635_PRES_PPTX -->
**Presentaciones con una frase**: «hazme una presentación sobre…» y queda hecha, con su tema y sus transiciones, a partir de unas notas, del documento abierto, del modelo de IA o de la Wikipedia.  <!-- SOMA_636_PRES_IA -->
**Presentaciones con datos**: tablas y graficos (columnas, barras, lineas, tarta, anillo), logo, pie y numero en todas las diapositivas; todo pasa a PowerPoint y vuelve.  <!-- SOMA_639_PRES_PRO -->

**Cortafuegos**: lo que entra sin pedirlo, por servicio (todos, red local o nadie), con sigilo; conexiones abiertas en Red local > Conexiones (orden `cortafuegos`).  <!-- SOMA_611_CORTAFUEGOS -->

**Registro del sistema**: se guarda entre arranques y se ve en Monitor del sistema > Registro, con filtros (orden `registro`).  <!-- SOMA_610_REGISTRO -->

**Avisos**: la campana de la barra guarda los avisos con su hora y tiene «No molestar» (orden `avisos`).  <!-- SOMA_609_AVISOS -->

**Bluetooth**: el del T480s (Intel 8265, con su firmware) o un adaptador USB; encender, buscar y emparejar ratones y teclados de bajo consumo y auriculares o altavoces (todo el sonido va por ellos, A2DP), que se reconectan solos (Ajustes > Bluetooth u orden `bluetooth`). <!-- SOMA_608_BLUETOOTH_AUDIO -->  <!-- SOMA_589_BLUETOOTH --> <!-- SOMA_590_BLUETOOTH_LE --> <!-- SOMA_597_BLUETOOTH_AJUSTES -->

<!-- SOMA_267_DISCOS -->
El pendrive lleva **cuatro particiones** en una tabla **MBR** (las prepara `construyeimagen.py`, en Python, sin herramientas extra):

| Partición | Formato | Etiqueta | Tamaño | Para qué |
|---|---|---|---|---|
| 1 | FAT32 | `SOMA` | 1 GiB | El **sistema**: `EFI/BOOT/BOOTX64.EFI` (GRUB + núcleo + firmware WiFi) e `INFORME.TXT`. Es lo único que cambia al actualizar | 
| 2 | propio de SOMA | `DATOS` | 2 GiB | **Configuración, memoria y programas instalados**. No cambia al actualizar. Dentro de SOMA solo la tocan sus programas; desde fuera, `python3 tools/datos.py` (Windows y macOS no la abren: es normal) |
| 3 | exFAT | `MODELOS` | 16 GiB | **Modelos de IA** (`voz/`, `llm/`) y las **ROM** de las Consolas (`roms/`). En SOMA se ve en `/modelos`, de solo lectura. En pendrives de menos de 32 GB, menos |
| 4 | exFAT | `USUARIO` | el resto | **Tus archivos**: `Documentos`, `Imágenes`, `Audio`, `Vídeos`, `Descargas`, `Proyectos`. En SOMA es `/usuario`; se abre desde cualquier ordenador |

Al grabar, `construyeimagen.py` **mira primero lo que tiene el pendrive**: si ya es de SOMA **solo reescribe el sistema**
(DATOS, MODELOS y USUARIO quedan igual); si es de una versión anterior (SOMA + SOMADATA, con o sin la partición DATOS FAT32 de
macOS, o con el fichero `SOMADATA.IMG`) **conserva todo y lo pasa a cuatro particiones** (lo que cambia de sitio se copia antes
al ordenador; si no cabe, no toca nada); cualquier otro pendrive se prepara de cero pidiendo escribir `BORRAR`. Los modelos de
voz que pongas en la carpeta `modelos/` del proyecto (whisper.cpp `ggml-*.bin`, voces de Piper `.onnx`) se copian a `MODELOS/voz`.

### ⚡ Opción rápida: imagen ya compilada

En la página [**Releases**](https://github.com/mlalejandre/x86-soma/releases/latest) del repositorio hay una imagen de SOMA lista para grabar en el pendrive con
**balenaEtcher** o **Rufus**, sin compilar nada; sus instrucciones para Windows, macOS y Linux están en [`imagen/LEEME.md`](imagen/LEEME.md).  <!-- SOMA_751_PUBLICAR -->

Si prefieres compilarla tú, usa `python3 construyeimagen.py`: compila y **graba la imagen en el pendrive** (Linux y macOS)
o **genera la carpeta `imagen/`** (imagen comprimida + instrucciones); `python3 publicar.py --imagen` la publica como Release. También puedes seguir los pasos de abajo.

> ⚠️ Los pasos de abajo **borran el pendrive entero**. Comprueba dos veces que eliges el pendrive y no el disco del ordenador.

### Paso 1 · Compilar el archivo de arranque (igual en los tres sistemas)

Desde la carpeta del repositorio, con Docker abierto:

    docker build --platform linux/amd64 -t soma-toolchain .
    docker run --rm --platform linux/amd64 -v "$PWD":/soma -w /soma soma-toolchain make ARCH=x86_64 PLATFORM=qemu_virt EXTRA_CFLAGS=-DSOMA_WEB_ASYNC_IMAGES=1 t480s-usb

En Windows (PowerShell) cambia `"$PWD"` por `"${PWD}"`; en el `cmd` clásico, por `"%cd%"`.
El resultado es **`build/usb/EFI/BOOT/BOOTX64.EFI`** (unos 5 MB).

### Paso 2 · Preparar el pendrive

#### 🍎 macOS y 🐧 Linux (automático)

    python3 construyeimagen.py --grabar

(o `python3 ejecutar.py -t t480s-usb`, que hace lo mismo). Compila, lista **solo discos externos** y deja el pendrive con las
cuatro particiones; se pedirá tu contraseña (sudo) para escribir en él. Opciones: `--disco disk4` o `--disco /dev/sdb` para no
preguntar, `--formatear` para borrarlo entero aunque ya sea de SOMA, `--temporal CARPETA` si al migrar un pendrive antiguo no hay
sitio en el disco del sistema para la copia temporal.
Si macOS dice que no puede leer un disco, es la partición `DATOS`: pulsa **Ignorar**, nunca «Inicializar».

#### 🪟 Windows

Graba la imagen de la página [Releases](https://github.com/mlalejandre/x86-soma/releases/latest) con **balenaEtcher** o **Rufus** (modo imagen DD). Para actualizar
después sin perder nada, hazlo desde Linux o macOS con `construyeimagen.py --grabar`.

Un pendrive preparado a mano con las dos particiones antiguas (`SOMA` y `SOMADATA`) sigue arrancando y guardando, pero sin
`/usuario` ni `/modelos`: `construyeimagen.py --grabar` lo pasa a cuatro particiones conservando lo que tenga.

### Paso 3 · Arrancar el PC desde el pendrive

1. En la BIOS/UEFI del PC: **desactiva Secure Boot** (SOMA no está firmado) y deja activado el arranque UEFI desde USB.
   En el ThinkPad T480s: `F1` al encender → *Security → Secure Boot → Disabled*.
2. Enchufa el pendrive y abre el menú de arranque (`F12` en Lenovo; `F11`, `F8` o `Esc` en otras marcas) y elige el USB.
3. En el menú de GRUB elige **SOMA - Escritorio** (lo de siempre), **SOMA - Terminal (modo texto)** (la terminal de SOMA, sin
   escritorio; `vsoma` lo abre) o **SOMA - Modo a prueba de fallos** (lo mínimo, con tus archivos, si algo no arranca). El resto
   (otro PC, desde RAM, *resolución segura 1024x768* si la pantalla se queda en negro...) está en **Más opciones**.  <!-- SOMA_492_ARRANQUE -->
4. En el primer arranque SOMA prepara `DATOS` y, si grabaste la imagen del repositorio en un pendrive de más de 8 GB, agranda
   `MODELOS` y `USUARIO` hasta el final mientras están vacías (`soma.agrandar=off` lo evita). Desde ahí lo que guardes se conserva.
5. ¿Tu teclado no es español? Elige **Más opciones → SOMA - PC genérico con teclado inglés (US)** en el menú de GRUB.

**Si algo falla:** prueba otro puerto USB, comprueba que Secure Boot está desactivado y que el PC arranca en modo UEFI
(no «Legacy/CSM»).

#### 💾 Si SOMA no guarda la configuración (WiFi, IA, escritorio...)

SOMA guarda su configuración en la partición `DATOS` del pendrive (`SOMADATA` en los pendrives antiguos). Si no la encuentra, trabaja solo en memoria: al arrancar sale un
aviso en el escritorio y *Ajustes → Sistema → SOMADATA* dice el motivo (también la orden `disco`). Lo habitual es un pendrive
preparado con una versión antigua, que solo tiene la unidad *SOMA*. Hay dos arreglos, sin y con borrado:

- **Sin borrar nada:** crea en la unidad *SOMA* un archivo `SOMADATA.IMG` de 64 MB a 4 GB (vacío, en un pendrive con sitio
  libre) y SOMA lo usará como disco desde el siguiente arranque. `ejecutar.py -t t480s-usb` lo ofrece solo. A mano:
  - macOS: `mkfile 2g /Volumes/SOMA/SOMADATA.IMG`
  - Linux: `dd if=/dev/zero of=/media/$USER/SOMA/SOMADATA.IMG bs=1M count=2048 && sync`
  - Windows (como administrador): `fsutil file createnew E:\SOMADATA.IMG 2147483648` (cambia `E:` por la unidad SOMA)
- **Pasándolo a cuatro particiones** con `python3 construyeimagen.py --grabar`: conserva lo que tenga (también ese
  `SOMADATA.IMG`).

#### 📂 Tus archivos, los modelos y DATOS (SOMA_267)

- Dentro de SOMA: `ls /usuario`, `ls /usuario/Documentos`, `cat /usuario/Documentos/nota.txt`, `write`, `cp`, `rm`, `mkdir`,
  `rmdir` funcionan en `/usuario`. `/modelos` se lee pero no se escribe (solo los programas del sistema). La orden `disco`
  dice qué unidades hay, su tamaño y lo libre.
- Los modelos de voz de `MODELOS/voz` se usan **directamente** desde allí (ya no hace falta `voz instalar` ni copiarlos a DATOS).
- Desde fuera, `DATOS` se lee y se edita con `tools/datos.py` (siguiendo los mismos protocolos a prueba de cortes que el núcleo):

        python3 tools/datos.py /dev/sdb listar
        python3 tools/datos.py /dev/sdb leer /etc/hostname
        python3 tools/datos.py /dev/sdb escribir /etc/hostname mi_nombre.txt
        python3 tools/datos.py /dev/sdb exportar copia_de_seguridad

  En macOS, el pendrive es `/dev/rdiskN` (con `sudo`, tras `diskutil unmountDisk`). `exportar` no copia claves ni `.conf` salvo
  con `--con-secretos`. `--crudo build/hdd.img` sirve para el disco de QEMU.

#### 🩺 Diagnóstico del arranque e informe de hardware

SOMA está probado a fondo en el ThinkPad T480s. En otros equipos puede faltar algún driver, y para arreglarlo hace falta
saber qué hardware hay. SOMA ayuda de tres formas:

- **Etapas en pantalla.** El arranque muestra `[ARRANQUE 1/13] ...` hasta `[ARRANQUE 13/13] escritorio`. Si el equipo se
  cuelga, la última línea dice en qué paso.
- **Pantalla de error útil.** Si el núcleo falla durante el arranque, la pantalla dice la etapa y qué opción de GRUB la salta
  (por ejemplo `soma.acpi=off`): en el menú de GRUB pulsa `e`, añádela al final de la línea `multiboot2` y pulsa `F10`.
- **`INFORME.TXT`.** En cada arranque, SOMA escribe un informe en ese archivo de la unidad *SOMA* del pendrive, que se abre
  desde Windows, macOS o Linux. Dice el modelo del equipo, las etapas y sus tiempos, si el arranque anterior se quedó a
  medias y dónde, y la lista de dispositivos PCI con lo que SOMA hace con cada uno (*SI: driver*, *no: aún no*, *no hace
  falta*). No contiene contraseñas ni claves. Compártelo en una *issue*: es lo que permite añadir el driver que falta.
  También se genera con la orden `informe` o en *Ajustes → Sistema → Guardar informe*, y se guarda en `/informe.txt`.

SOMA escribe el informe **en el sitio** del `INFORME.TXT` que ya trae el pendrive (256 KiB, lo crean `construyeimagen.py`
y `ejecutar.py`): no crea archivos ni toca la tabla FAT, así que la partición de arranque no corre ningún riesgo.

---

## 🌌 Entorno de Escritorio Gráfico

SOMA incorpora un servidor visual con doble búfer, recorte por tijera (clipping), optimización por rectángulos de daño y mezcla alfa con soporte para resoluciones HD (1280×720) y Full HD (1920×1080) a 32 bpp TrueColor.

    +------------------------------------------------------------------------+
    | [(o) SOMA libre] [Textos] [Navegador] [+2]            red 21:37  ?  (I) |
    +------------------+-----------------------------------------------------+
    |  (o) SOMA      x |                                                     |
    |  [Escribe o      |      tus ventanas, apartadas a la derecha           |
    |   preguntale]    |      mientras el panel esta abierto                 |
    |  la respuesta,   |      (vuelven a su sitio al cerrarlo)               |
    |  Copiar Guardar  |                                                     |
    +------------------+-----------------------------------------------------+

- Escritorio con una barra arriba (o abajo) y SOMA en un panel lateral (ver **El escritorio de SOMA**, más abajo). Desde el
  parche 489 el vórtice de partículas, el orbe de fondo y los iconos en órbita ya no existen.  <!-- SOMA_489_HZ_UNICO -->
- El borde de la ventana brilla con un destello que gira mientras su programa trabaja (cargando una web, ejecutando una orden, esperando a la IA, tocando una partitura…); `escritorio borde off` lo quita.  <!-- SOMA_452_BORDE_VIVO -->
- Gestor Multiventana Flotante: Mueve, redimensiona interactivamente por los bordes (drag & resize), apila en profundidad Z y conmuta entre ventanas abiertas.
- Motor Tipográfico e Iconográfico Vectorial: Renderizado de curvas de Bézier y máscaras antialiasing de 8 sub-muestras por píxel (formato TrueType TTF sin librerías externas), junto a una colección de iconos vectoriales procedurales.
- Las respuestas de SOMA salen en su panel como un teleprompter: suben solas mientras se escriben y se recorren con la rueda, las
  flechas o la barra; negrita, cursiva, subrayado, código, listas, fórmulas (`$...$`) y enlaces que se abren con un clic. Encima,
  una barra de fases con iconos dice qué está haciendo SOMA.  <!-- SOMA_508_GITHUB -->
- Fluidez: un programa en segundo plano ya no congela la pantalla (el reloj cede la CPU cada 10 ms también en x86_64), las
  ventanas se arrastran a unas 56 posiciones por segundo en QEMU y las gráficas se repintan solo cuando cambia la vista. La orden
  `rendimiento` mide los fotogramas por segundo, cuánto tarda cada uno (p50, p95, p99) y el retraso de una tecla o del ratón.  <!-- SOMA_430_GITHUB -->

### 🌅 SOMA Horizonte  <!-- SOMA_471_HZ_BARRA -->

**El escritorio de SOMA** (desde el parche 489 es el único: el escritorio clásico con el orbe de agujero negro se ha quitado),
pensado para quien nunca ha usado un ordenador, para quien viene de Windows o Mac y para quien quiere ir rápido con el
teclado. Una barra **arriba** (o abajo, en Ajustes > Pantalla o con `escritorio barra abajo`) y SOMA en un **panel a la
izquierda** que abre la tecla Windows o su orbe en la barra: aparta un poco tus ventanas, responde ahí mismo (con Copiar y
Guardar) y, al cerrarlo, todo vuelve a su sitio. El fondo queda en calma, sin orbe, y gasta menos. Informe de la serie:
`docs/HORIZONTE_FINAL.md`; una sesión de uso comparada con Windows, macOS y GNOME: `docs/EXPERIENCIA_DE_USO.md`.  <!-- SOMA_489_HZ_UNICO -->
Los documentos nuevos del Procesador de textos toman el nombre de su primera línea al guardarlos y nunca pisan a otro
archivo; Archivos muestra cuántos elementos hay en cada carpeta y en qué unidad está cada cosa.  <!-- SOMA_483_HZ_DATOS -->
Al encender no hay tarjetas de consejos que tapen nada: se abre el panel de SOMA y F1 tiene toda la ayuda.  <!-- SOMA_490_HZ_SIN_CONSEJOS -->
El código del escritorio clásico se ha retirado por completo (parche 491): menos código y un fotograma algo más ligero.  <!-- SOMA_491_LIMPIEZA -->
Al encender, el menú de GRUB deja elegir el escritorio, la terminal de SOMA o el modo a prueba de fallos.  <!-- SOMA_492_ARRANQUE -->
Las noticias se buscan primero en DuckDuckGo, el maquetador investiga antes de redactar y las fuentes salen enlazadas (un clic en el panel de SOMA las abre).  <!-- SOMA_493_NOTICIAS -->
La Wikipedia de Kiwix copiada desde otro ordenador (también las ZIM recientes y las partidas) se encuentra sola en el pendrive.  <!-- SOMA_494_WIKI_PENDRIVE -->
En el panel de SOMA se ve todo lo que escribes (hasta 255 caracteres) y la conversación se desplaza con la rueda, las flechas o la barra.  <!-- SOMA_495_PANEL_TEXTO -->
Lo que pides a SOMA mientras trabaja va a una cola (como la de impresión); puedes pausar lo de ahora para hacer antes otra cosa.  <!-- SOMA_496_COLA -->
Pregúntale a SOMA por lo que tienes delante («explícame este error», «¿cómo hago esto?»): mira la pantalla con el modelo de visión y te contesta.  <!-- SOMA_497_PANTALLA -->
Las ventanas se deslizan al abrir el panel, maximizar o ponerlas en columna, en lugar de saltar.  <!-- SOMA_498_MOVIMIENTO -->
Al abrir y cerrar el panel de SOMA el fondo se queda quieto y solo se mueven las ventanas, que al final se funden con su aspecto definitivo en vez de cambiar de golpe.  <!-- SOMA_567_PANEL_SUAVE -->
Los dibujos de la IA se revisan con la visión del modelo y se corrigen antes de pintarlos.  <!-- SOMA_499_PAINT_REVISA -->
Al dictar (mantener Alt) un orbe vivo indica que SOMA escucha; el volumen y el brillo del teclado salen en una tarjeta con barra.  <!-- SOMA_500_VOZ_OSD -->
Fondo de pantalla: seis dibujados por SOMA o tu propia imagen (clic derecho en el escritorio vacío).  <!-- SOMA_501_FONDO -->
Tema claro para el día u oscuro para la noche (panel de SOMA > «Fondo de pantalla y tema»).  <!-- SOMA_502_TEMA -->
Los menús de la barra y el panel de SOMA brotan de ella como una continuación (al estilo de Caelestia).  <!-- SOMA_503_CAJONES -->
Con el tema claro las ventanas se ven claras de arriba abajo, y la tarjeta de Apariencia cambia el escritorio al momento.  <!-- SOMA_504_APARIENCIA -->
Las ventanas se escurren hacia su ficha al apartarlas y caen como una gota al cerrarlas.  <!-- SOMA_505_GENIO -->
Noticias encuadra cada foto en su hueco y pone la primera noticia en grande.  <!-- SOMA_506_NOTICIAS -->
El icono de red abre Ajustes por Redes como un cajón pegado a la barra; el reloj, el Calendario; la «?», la ayuda.  <!-- SOMA_507_CAJONES -->
El Monitor del sistema tiene su icono en la barra, junto a la red, y también sale como cajón. Ajustes, el Calendario y el Monitor cuelgan de su icono aunque se abran desde el panel de SOMA, y como el menú de apagar no llevan botones: se recogen con su icono, Esc o un clic fuera, y arrastrando el título se despegan.  <!-- SOMA_568_BARRA_CAJONES -->

    +------------------------------------------------------------------------------------------+
    | [(o) SOMA  libre] [Textos] [Wikipedia] [Correo] [+2]                      red  21:37  ?  ⏻ |
    +------------------------------------------------------------------------------------------+
    |  ventanas, siempre por debajo de la barra (o por encima, con la barra abajo)             |
    +------------------------------------------------------------------------------------------+

- **La barra**, arriba (o abajo) y siempre en el mismo orden: el orbe de SOMA con lo que está haciendo (abre el panel de SOMA,
  como la tecla Windows), una ficha por cada ventana abierta (la de delante resaltada, las apartadas con el borde discontinuo; un
  clic la trae), «+N» con la lista de todo lo abierto cuando no caben, la red (abre Ajustes), la hora (abre el Calendario), la
  ayuda (F1) y apagar (Apagar, Reiniciar y Bloquear, con confirmación).  <!-- SOMA_489_HZ_UNICO -->
- **El panel de SOMA** (tecla Windows, el orbe de la barra o empezar a escribir con el escritorio vacío): escribe lo que quieras
  hacer («calcu», «word», «quiero escribir una partitura»...) y sale la aplicación, sin IA y siempre igual; si es una pregunta,
  Intro se la hace a SOMA y la respuesta llega en el panel; con `>` delante va al Terminal. Sin escribir, ocho categorías,
  todas las aplicaciones y un recorrido de cinco tarjetas para la primera vez. `escritorio buscar TEXTO` enseña lo que propondría.  <!-- SOMA_472_HZ_CAMPO -->
- Las ventanas viven fuera de la barra: al abrirlas, moverlas, cambiar su tamaño, traerlas o cambiar la resolución.
- Cada ventana lleva **– □ ×** (apartar, maximizar, cerrar); apartar y maximizar se pueden **deshacer** durante 8 s; cerrar con
  cambios sin guardar pide una segunda ×; clic derecho en una ficha de la barra para más opciones.  <!-- SOMA_473_HZ_VENTANAS -->
- **Todo lo abierto** (clic en el hueco de la barra o clic derecho en ella): todas las ventanas, a la vista y apartadas, con su
  estado (sin guardar, trabajando, vídeo en pausa); escribe para filtrar, × para cerrar; y SOMA con «Parar» si está trabajando.  <!-- SOMA_474_HZ_ABIERTO -->
- **Alt+Tab** cambia de ventana (mantén Alt, pulsa Tab, suelta). Con un juego o una sesión SSH delante, la tecla Windows abre
  una tarjeta para volver, ir al inicio o apagar. **F1** o la «?» de la barra: la ayuda de Horizonte en una pantalla.  <!-- SOMA_475_HZ_TECLAS -->
- **Columnas**: arrastra el título de una ventana al borde izquierdo o derecho y suéltala; dos ventanas lado a lado, con el
  separador ajustable. `escritorio columna izquierda|derecha|soltar`.  <!-- SOMA_476_HZ_COLUMNAS -->
- **Pilas**: suelta una ventana en una columna ocupada y quedan juntas con pestañas en el título; una ficha por pila en la barra.  <!-- SOMA_477_HZ_PILAS -->
- **SOMA en la barra**: libre, te escucha, pensando, respondiendo, respuesta lista... sin interrumpirte; clic derecho para pararla.  <!-- SOMA_478_HZ_SOMA -->
- `escritorio ventanas` lista las ventanas con su número fijo; `escritorio prueba todas` abre, aparta, trae y cierra cada aplicación.
- **La cola de SOMA**: lo que pides mientras trabaja se apunta (franja encima de la conversación, `agentes cola`); con
  «Pausar lo de ahora y hacer esto ya», lo de ahora se para en su próximo punto seguro y después se reanuda con lo hecho. Los
  dibujos siguen en Paint en paralelo.  <!-- SOMA_496_COLA -->
- **SOMA mira la pantalla** cuando la pregunta es sobre lo que tienes delante («¿qué pone en este error?», «¿cómo hago esto?»):
  envía al modelo con visión lo que había al abrir el panel (sin el panel); la copia queda en `/tmp/pantalla_soma.jpg`.  <!-- SOMA_497_PANTALLA -->
- **Movimiento**: el panel entra y sale a la vez que las ventanas se apartan y vuelven; maximizar, columnas y deshacer deslizan
  la ventana (`escritorio movimiento off` para quitarlo).  <!-- SOMA_498_MOVIMIENTO -->
- **Apariencia** (panel de SOMA > «Fondo de pantalla y tema», o clic derecho en el escritorio vacío): seis fondos dibujados por
  SOMA a tu resolución o tu propia imagen (`escritorio fondo …`), y **tema claro** para el día u **oscuro** para la noche
  (`escritorio tema claro|oscuro`). El tema claro cambia la interfaz; las imágenes y el contenido de documentos, PDF, web o
  vídeo se quedan como son.  <!-- SOMA_501_FONDO --> <!-- SOMA_502_TEMA -->

---

## 🖥️ Suite de Aplicaciones Gráficas Nativas

- SOMA Browser: Navegador visual con motor HTML/CSS propio (flex, rejilla, columnas, CSS anidado, `@supports`, `clamp()`), JavaScript
  (React, Vue, Preact, Alpine, jQuery, Chart.js), Canvas 2D, pestañas, zoom (Ctrl + / − / 0) y buscar en la página (Ctrl+F). La
  rueda responde aunque la página trabaje, y al cerrarlo devuelve su memoria.  <!-- SOMA_538_GITHUB -->
- SOMA Paint: Editor bitmap sobre lienzo de 80×60 con lápiz, pincel, figuras geométricas, relleno por inundación (flood fill), paleta y guardado BMP a disco.
- SOMA File Manager: Explorador de archivos para SOMAFS02 con clasificación por tipo, tamaño, metadatos y apertura directa.
- SOMA Notepad: Editor de texto gráfico con seguimiento en vivo de los archivos creados por los agentes y lectura en voz alta.
- Memoria: consola de la memoria de SOMA (monitor del ciclo de sueño, explorador de temas y recuerdos, búsqueda por significado, cartuchos y ajustes; ver *Memoria de SOMA*).
- Maquetación (dentro del Procesador de textos desde el 457): documentos HTML y LaTeX paginados como en papel (A4, A5, carta, 16:9, email), exportación a PDF/HTML/PNG y revisión con IA (ver *Documentos con acabado profesional*).  <!-- SOMA_457_MAQUETA -->
- Terminal Gráfica: Consola interactiva con emulación ANSI, historial persistente, autocompletado y tuberías (| , > , && , ||).
- SOMA Studio: editor de código para SOMA-LANG y Python con explorador, verificación, ejecución y peticiones a la IA; pestañas *Crear con IA*, *Proyectos* y *Registro*. Lo que se ejecuta (Python, C, JavaScript) muestra su salida en el panel **Salida** del propio Studio, donde también se le escribe; Esc lo para.  <!-- SOMA_339_GITHUB -->
- SOMA Media: reproductor de vídeo AVI (MJPG + PCM) y audio WAV de tus carpetas Vídeos, Audio y Descargas y del almacén BIGFS, con biblioteca, visualización del sonido y controles con nombre.  <!-- SOMA_435_MEDIA -->
  Pantalla completa con F, doble clic o su botón (Esc para salir) y la imagen ampliada en bilineal.  <!-- SOMA_579_MEDIA_COMPLETA -->
  También MP4, M4V, MOV y M4A (H.264 y AAC, hasta 1080p), decodificados en un proceso aislado de ring 3.  <!-- SOMA_580_MEDIA_MP4 -->
  Y vídeo H.265 (HEVC) de 8 bits en MP4, con libhevc.  <!-- SOMA_582_MEDIA_HEVC -->
  Y MKV y WebM: H.264, H.265 o VP9 (libvpx) con AAC u Opus (libopus).  <!-- SOMA_583_MEDIA_WEBM -->
  Y música en MP3, FLAC y Ogg Vorbis (minimp3, dr_flac y stb_vorbis, de dominio público), en el mismo proceso aislado.  <!-- SOMA_581_MEDIA_AUDIO -->
- Archivos: doble clic en un `.py`, `.c` o `.js` lo **ejecuta** en SOMA Studio (botón derecho: ejecutar, editor de código o Bloc de notas); orden `archivos [carpeta]`.  <!-- SOMA_436_EJECUTAR -->
- SOMA (chat): conversaciones con el agente al estilo de Open WebUI, con historial, Markdown, adjuntos y voz.  <!-- SOMA_297_GITHUB -->
- Correo: correo electrónico IMAP/SMTP con TLS 1.3 y la IA dentro (búsqueda en lenguaje natural, resúmenes y respuestas redactadas; ver *Correo con IA*).
- YouTube: buscar, ver y hablar con los vídeos (pestaña IA con resúmenes y minutos que se pulsan).
- Paint con IA: el botón **IA** dibuja lo que le pidas, paso a paso, y el resultado se retoca a mano.
- Navegador con visor de documentos: PDF, LaTeX (`.tex`) e imágenes dentro de la pestaña.
- Noticias: categorías, noticias de tu ciudad y canales RSS propios, con un resumen con IA que cita sus fuentes (ver *Noticias*).  <!-- SOMA_339_GITHUB -->
- Agentes: panel en vivo de la misión en curso, los ocho especialistas, las misiones recientes y la actividad; «Detener» y «Probar».
- Discos: discos y particiones, tablas GPT/MBR, formato exFAT/FAT32 y grabar imágenes `.img`/`.iso` (ver *Discos*).
- Ajustes → Fecha y hora: zona horaria con su horario de verano (ver *Fecha y hora*).
- Contactos y Calendario: fichas con fotos, voz y vCard; altas y citas escritas como se dirían, con IA (ver *Contactos y Calendario*).  <!-- SOMA_377_GITHUB -->
- Hoja de cálculo: XLSX, ODS y CSV, unas 130 funciones, gráficos e IA (ver *Hoja de cálculo*).
- Procesador de textos: DOCX, ODT, PDF y Markdown con páginas A4 y la IA dentro (ver *Procesador de textos*).
- Calculadora: básica, científica, de matemáticas y **gráficas de funciones**, con el motor exacto de SOMA (ver *El matemático*). Y **problemas resueltos paso a paso**: la IA dirige y la calculadora hace todas las cuentas, en directo y con fórmulas.  <!-- SOMA_464_PROBLEMAS -->
- SSH: terminal xterm completa para los equipos de tu red, con huellas y claves (ver *SSH y VPN*).
- VPN: WireGuard con los `.conf` de cualquier proveedor (ver *SSH y VPN*).
- Consolas: Mega Drive, Master System, Game Gear, SG-1000, ColecoVision, MSX, PC Engine, Game Boy, Game Boy Color, WonderSwan, WonderSwan Color, Game Boy Advance, 32X, Atari Lynx, Neo Geo Pocket, Neo Geo Pocket Color, Neo Geo CD, Mega-CD, NES, Super Nintendo, Atari 2600, Atari 7800 y Neo Geo, con partidas guardadas, mando de 3 o 6 botones y sonido (ver *Consolas*). Mientras se juega, la emulación va en un núcleo de la CPU reservado y el escritorio sigue fluido.  <!-- SOMA_449_CONSOLAS_NUCLEO -->
- Partituras: editor de partituras como Encore, con su sintetizador MIDI: escribir con ratón o teclado, grabar tocando, reproducir, transportar, partes, letra, cifrado y tablatura; MIDI y MusicXML (ver *Partituras*).  <!-- SOMA_451_PARTITURAS --> Y componer con la IA: «crea una melodía allegro en do mayor en 3/4 de doce compases» la escribe en el pentagrama; también ABC.  <!-- SOMA_463_PARTITURA_IA -->
- Compresor: abrir, extraer y crear ZIP (con contraseña AES), TAR, TAR.GZ y GZ, también desde el gestor de archivos (ver *Compresor*).  <!-- SOMA_460_COMPRESOR --> Abre y extrae también 7Z (con contraseña), XZ, BZ2, ZST y LZMA.  <!-- SOMA_461_FORMATOS --> Y RAR (5 y 4, con contraseña).  <!-- SOMA_462_RAR -->
- El Minero: los discos internos del PC (NTFS, ext4, FAT, exFAT) para rescatar archivos, recuperar borrados, hacer imágenes y clonar (ver *El Minero*).  <!-- SOMA_430_GITHUB -->
- Asistente: los primeros pasos (teclado, red, contraseña, IA, memoria y zona horaria), en cualquier momento (ver *Primeros pasos: el asistente*).  <!-- SOMA_430_GITHUB -->
- Wikipedia: la Wikipedia en español entera sin conexión (archivos ZIM de Kiwix), con imágenes, buscador y la IA que responde citándola (ver *Wikipedia sin conexión*).  <!-- SOMA_438_WIKIPEDIA -->
- Red local: el mapa de los equipos de tu red (router, ordenadores, móviles, impresoras, televisiones...) con su ficha y su web (ver *Red local*).  <!-- SOMA_437_RED -->

Todas usan los **iconos vectoriales del sistema** (`src/ui/sysicon.h`): se dibujan con antialiasing a cualquier tamaño y se
pueden ver todos en *Ajustes → Iconos*. Para añadir uno: una entrada nueva en `enum si_icon` (antes de `SI_COUNT`), su dibujo en
`si_icon()` sobre una rejilla de 48×48 con las primitivas `L` (trazo), `D` (disco), `O` (aro), `B` (caja redondeada) y `P`
(polígono), y su nombre en la página de iconos de `settings.c`. La prueba `tests/test_iconos_240.c` comprueba que cada icono
pinta algo, cabe en su caja y no repite el dibujo de otro.

---

## 🤖 Jerarquía y Orquestación Multi-Agente

SOMA elige el camino más corto para cada petición (ver *Cómo decide SOMA el camino de una petición*). Agentes:

- soma: orquestador. Responde directamente con una sola llamada al modelo cuando no hacen falta herramientas; si las necesita,
  usa un bucle ReAct (Reason + Act) con herramientas y delegación (como mucho dos niveles, nunca en sí mismo).
- LCM: traductor de frases a órdenes dentro del núcleo, sin el modelo de lenguaje (ver *LCM*); también la charla corta.
- mayordomo: agente operativo determinista y sin modelo: RAM, disco, archivos, carpetas y órdenes del sistema.
- programador: crea y modifica programas SOMA-LANG y Python (compila, comprueba y, con modelos multimodales, revisa la ventana).
  SOMA-LANG acepta comas finales (`[1, 2,]`, `f(a, b,)`), `lista.push(a, b, c)` y llamar a una función declarada más abajo; los
  errores dicen qué se esperaba («Sobran argumentos: se esperaba ')' y aparece ','»).  <!-- SOMA_566_PROGRAMADOR_PEQUENOS -->
- buscador: investigación web (Wikipedia y DuckDuckGo por HTTPS) y búsqueda en la memoria interna (BM25). `investiga` detecta
  el tema (deportes, salud, ciencia, tecnología, actualidad), lee primero las fuentes fiables de ese tema y adapta el informe.  <!-- SOMA_339_GITHUB -->
- maquetador: documentos con acabado profesional y PDF.
- el matemático: todas las matemáticas las hace el motor exacto de SOMA; un cálculo directo no pasa por el modelo y en un
  problema el modelo plantea y pide cada operación al motor (ver *El matemático*).  <!-- SOMA_377_GITHUB -->
- Pizarra (/agent/blackboard.txt): contexto compartido solo entre los agentes de una misma delegación.

La aplicación **Agentes** (orden `agentes`) enseña qué especialista está trabajando ahora, por cuáles ha pasado la misión y cómo
terminaron las últimas.  <!-- SOMA_339_GITHUB -->

---

## 🌐 Red: el núcleo no habla con Internet  <!-- SOMA_339_GITHUB -->

- VirtIO-NET, e1000e y WiFi Intel: controladores de red (PCI legacy en x86_64, MMIO en AArch64). La WiFi Intel 8265 se asocia en 802.11n/ac (hasta 80 MHz y 2 flujos, Block Ack); `wifi ht off` la deja en 11a/g.  <!-- SOMA_447_WIFI_HT -->
- Pila TCP/IP nativa en el núcleo: Ethernet, ARP, IPv4, ICMP, UDP, TCP con retransmisión, ventana de 1 MiB con escala de ventana y SACK, DHCP y DNS.  <!-- SOMA_446_RED_RAPIDA -->
- Servidor HTTPD: Dashboard y API REST en el puerto 80 (mapeado a http://localhost:8090/).

El núcleo mueve paquetes, pero **no interpreta nada que venga de Internet**. Eso lo hacen servicios de ring 3, un proceso por
petición o por conexión, que mueren al terminar (una respuesta hostil no se queda para espiar la siguiente):

| Servicio | Qué hace | Lo usan |
|---|---|---|
| `netsvc` | HTTP y HTTPS con su propio TLS 1.3 y verificación de certificados | `investiga`, `search`, `curl`, `descargar`, el LLM, los embeddings, las noticias, las imágenes del chat |
| `tlstun` | Túnel TLS 1.3: el núcleo solo ve el texto en claro | Correo (IMAP/SMTP), YouTube nativo |
| `leesvc` | Lee HTML, resultados de búsqueda, el JSON de YouTube y los canales RSS/Atom; solo puede llamar a `exit` | `investiga`, `search`, YouTube, Noticias |
| `mimesvc` | Lee los correos (MIME, base64, juegos de caracteres, HTML); solo puede llamar a `exit` | Correo |
| `imgdec` | Decodifica imágenes (PNG, GIF, JPEG, BMP); solo puede llamar a `exit` | Navegador, chat, visor de imágenes |
| `pdfsvc` | Analiza los PDF y devuelve una lista de dibujo que el núcleo valida | Visor de documentos |
| `websvc` | El motor web y el JavaScript del navegador | Navegador |
| `zdec` | Descomprime los programas grandes de la imagen y comprueba su huella | Navegador, `python`, `cc`, `js`, `voz`, reproductor |

Si un servicio no arranca o se cae, la petición falla y se dice; nunca se vuelve a hacer en el núcleo.

---

## 🔒 Bloqueo, llavero y lo que un agente no puede hacer  <!-- SOMA_430_GITHUB -->

- **Pantalla de bloqueo con contraseña** (`bloqueo contrasena`): el escritorio arranca bloqueado y se bloquea solo tras 10 minutos
  sin actividad (`bloqueo minutos N`). Se guarda PBKDF2-HMAC-SHA256 con sal, nunca la contraseña.
  La terminal de texto (entrada «Terminal» del menú de arranque, también por la consola serie) pide la misma contraseña.  <!-- SOMA_570_CONSOLA_CON_LLAVE -->
  Al cerrar la tapa (o con `reposo`) la pantalla se apaga y el sistema gasta lo mínimo; al volver, pide la contraseña.  <!-- SOMA_584_REPOSO -->
- **Caja fuerte** (`/usuario/Caja fuerte`, orden `caja`): lo que guardes en esa carpeta de Mi unidad va cifrado con la clave del llavero y
  solo se abre tras desbloquear la sesión. Los nombres de archivo no se cifran.  <!-- SOMA_585_CAJA_FUERTE -->
- **Llavero de la sesión**: con contraseña, las claves de la IA, la cuenta de correo, la identidad SSH de SOMA, las claves de la VPN
  y todo `/etc/secreto/` van cifrados (AES-128-GCM) y se abren al desbloquear.
- **Lo que un agente no puede**: leer los discos por debajo del sistema de archivos (`blk`, `ahci`, `nvme`, `fat`), leer o cambiar
  los secretos (también lo impide el propio sistema de archivos), ni cambiar el equipo (WiFi, USB, brillo, red, servidor web...)
  si **tu misión** no lo pide: lo que diga una página o un correo no cuenta. La orden `minero` es solo para la persona.
- **WiFi**: si una red está guardada con clave, SOMA no se conecta a un punto de acceso abierto con el mismo nombre.
- **Navegador**: mismo origen y CORS como en Chrome y Firefox (otro sitio no lee tus sesiones), y una página de Internet no puede
  pedir nada a tu red local (router, NAS, `localhost`).
- **Núcleo**: pilas propias para la NMI y la #MC, y si una aplicación falla dentro del núcleo se comprueba el montículo antes de
  seguir. Los parches que propone la IA sin nadie delante (`--sin-aprobar`) solo pueden tocar `src/apps`, `src/ui` y `src/lang`.

## 🧠 IA local: modelos pequeños sin servidor  <!-- SOMA_339_GITHUB -->

SOMA trae un motor de IA (llama.cpp en ring 3, con AVX2 y varios hilos) para usar modelos GGUF sin ningún servidor:

- **Embeddings de la memoria** con el mismo modelo que el servidor (`bge-m3`): `memoria config emb_motor local|servidor|auto`.
- **LLM pequeños** como LFM2.5-350M: proveedor «En SOMA» en *Ajustes → Inteligencia artificial*.
- Copia los `.gguf` en la partición **MODELOS** del pendrive y, en SOMA, `ia instalar <nombre>`. Para usarlos basta parte del
  nombre: `lfm2` encuentra `LFM2.5-350M-Q4_K_M.gguf`.
- `ia` enseña el estado; también `ia modelos`, `ia chat <modelo> <texto>`, `ia embed <modelo> <texto>` e `ia parar`. El modelo se
  queda en memoria mientras se usa y se descarga solo tras 10 minutos sin uso.

El núcleo sigue sin coma flotante: toda la aritmética del modelo está en el proceso de ring 3.

## 🖧 La IA de un servidor de tu red, sin teclear claves  <!-- SOMA_430_GITHUB -->

Si el modelo grande está en otro equipo de tu red (llama.cpp con el lanzador `tools/soma_lanzador.py`), SOMA lo maneja solo:

- Al grabar el pendrive (`ejecutar.py` → t480s-usb) se instala o actualiza el lanzador en el servidor por SSH y su clave viaja en
  `IA.TXT`, que SOMA importa a su llavero en el primer arranque y deja en blanco.
- Desde el propio portátil: *Ajustes → IA → Preparar por SSH* (o `llm-config preparar`) entra con la clave SSH de SOMA, sube el
  lanzador y lo deja como servicio.
- *Ajustes → IA* y `llm-config diagnostico` dicen qué falla de verdad: sin red, servidor apagado o cargando, clave del lanzador
  que falta o no vale. Con `llama-server` apagado, **Ver modelos** enseña los que el lanzador puede arrancar: basta con tocar uno.
- **Cifrado en la red local**: el lanzador abre además un puerto con TLS (8443) delante del servidor de IA, con certificado propio. `llm-config tls` lo fija en SOMA y pasa a `https://`; desde entonces lo que se pregunta a SOMA no viaja en claro. HTTP sigue funcionando.  <!-- SOMA_573_IA_CIFRADA -->
- **Seppia (Qwen4-35B-A3B)** es el modelo por defecto: sale el primero en el menú de `ejecutar.py` y en *Ver modelos*. Se arranca
  como en el lanzador del Mac (`seppia serve` con **1 048 576 tokens de contexto**, KV Seal3, DFlash2 INT8 y visión BF16, en la
  RTX 4090), se reutiliza si ya está en marcha con esa configuración y un reenvío deja que SOMA lo use en el puerto de siempre
  (8087 → 8006, solo para la red local). SOMA adopta solo ese contexto (`llm-limites`
  dice «automáticos»; `llm-limites auto` vuelve a eso), y le pide con temperature 1.0 y top_p 0.95, con imágenes. Tras actualizar, `python3 ejecutar.py --preparar-ia` sube el lanzador nuevo.  <!-- SOMA_536_SEPPIA --> <!-- SOMA_537_SEPPIA_1M -->
- **Respuestas sin cortes**: SOMA no pone límite a lo que escribe el modelo (solo el suyo propio; `llm-limites salida <tokens>` fija uno si se quiere), espera mientras siga llegando texto (no a reloj) y, si el modelo para por su límite, le pide que siga y lo junta todo. `llm-cortes` dice en qué punto se cortó (o no) la última respuesta.  <!-- SOMA_598_LLM_SIN_CORTES -->
- **Programas grandes**: el Programador trabaja con programas de hasta 2 MB (unas 50 000 líneas) y el editor de SOMA Studio no tiene tope de líneas.  <!-- SOMA_599_PROGRAMADOR_GRANDE -->
- **Imprimir**: en cualquier impresora de red IPP Everywhere, sin controladores (`imprimir buscar`, `imprimir <archivo>`, o Imprimir en el procesador de textos).  <!-- SOMA_600_IMPRESION -->
- **Accesibilidad**: lector de pantalla (Control+Alt+L lee la ventana activa), alto contraste, colores invertidos o grises, lupa y teclas pegajosas (Ajustes > Accesibilidad).  <!-- SOMA_601_ACCESIBILIDAD -->
- **Papelera**: lo que se elimina en Mi unidad va a la Papelera y se puede recuperar en su sitio (Mayúsculas+Supr borra para siempre).  <!-- SOMA_603_PAPELERA -->
- **Privacidad**: decides si las aplicaciones, el agente de IA o tus programas pueden usar la cámara, el micrófono, la pantalla y tus archivos; en la barra se ve lo que está en uso (Ajustes > Privacidad).  <!-- SOMA_604_PERMISOS -->
- **Copias de seguridad** de Mi unidad en una memoria USB, cifradas e incrementales (`copia hacer /usb/<medio> clave <contraseña>`; `copia restaura` recupera un archivo o todo).  <!-- SOMA_605_COPIAS -->

## 📰 Noticias  <!-- SOMA_339_GITHUB -->

La aplicación **Noticias** reúne titulares por categorías (portada, España, local, mundo, economía, tecnología, ciencia, salud,
deportes, cultura) y de los canales RSS o Atom que añadas. Un clic abre la noticia en el Navegador; **Resumen** escribe con IA lo
más importante de una categoría citando cada dato, y **Guardar en memoria** lo lleva al cartucho *Noticias*.

```
noticias tecnologia            noticias resumen deportes        noticias lugar Valencia
noticias categorias portada,local,ciencia                       noticias fuente anadir <url>
```

**Buscar con IA** (la primera pestaña, o «encuéntrame las últimas noticias sobre Tesla» en el orbe, o `noticias busca ...`): la
IA prepara varias búsquedas en español y en inglés, junta lo que llega sin repetidos y del periodo pedido, y escribe un informe
que cita cada titular. Un clic en un titular abre la noticia **en la web del medio** (no en Google).  <!-- SOMA_433_NOTICIAS_IA --> <!-- SOMA_432_PANTALLA_NOTICIAS -->

## 📚 Wikipedia sin conexión  <!-- SOMA_438_WIKIPEDIA -->

La aplicación **Wikipedia** (icono WIKI, «abre la wikipedia» o la orden `wiki`) usa los archivos **ZIM de Kiwix**: la Wikipedia
en español entera en el disco (mini, sin imágenes o completa). La Biblioteca descarga por partes, sigue donde se quedó y avisa de
versiones nuevas; el lector tiene buscador con sugerencias, tablas e imágenes. «Preguntar a la IA» (o «según la wikipedia…»)
busca el artículo y el modelo responde con él, citándolo. Los datos de fuera (clusters zstd, HTML, imágenes) se procesan en
servicios aislados de ring 3.

**Prepararla en el ordenador** (SOMA no usa el `.zim` directamente): con el pendrive de SOMA enchufado,

```
python3 zim_a_soma.py ~/Downloads/wikipedia_es_all_maxi_2026-10.zim
```

convierte el `.zim` una sola vez al formato de SOMA (una carpeta `NOMBRE.swk` troceada en piezas pequeñas), la comprueba y la deja
en `/Volumes/USUARIO/Wikipedia`; la aplicación la abre sola. Opciones: `--sin-imagenes`, `--borrar-zim`, `--comprobar CARPETA.swk`
(`python3 zim_a_soma.py --ayuda`). La Wikipedia entera (unos 34 GiB) tarda del orden de una hora; va más deprisa con el `.zim` en
el disco del ordenador.  <!-- SOMA_528_WIKI_SWK --> <!-- SOMA_535_WIKI_PC -->

## 🗺️ Red local  <!-- SOMA_437_RED --> <!-- SOMA_450_RED_SIN_FRENAR -->

**Red local** («¿qué dispositivos hay en mi red?», `red escanea`) hace un barrido ARP, pregunta nombres (DNS, mDNS, NetBIOS),
mira el fabricante por la MAC y los servicios abiertos, y deduce qué es cada equipo: router, ordenador, móvil, impresora,
televisión, cámara, NAS, consola... Los pinta en un mapa con Internet arriba y el router en el centro; cada uno tiene su ficha
(IP, MAC, ping, servicios), «Abrir su web» y un nombre que se recuerda. Mientras explora, el resto del sistema sigue usando la red
sin esperas.

## 💽 Discos  <!-- SOMA_339_GITHUB -->

La aplicación **Discos** (y la orden `discos`) enseña los discos y sus particiones, crea tablas GPT o MBR, crea, borra y formatea
particiones (exFAT o FAT32) y graba imágenes `.img`/`.iso` comprobando lo escrito. Para escribir en un disco hay que
desbloquearlo tecleando su nombre dos veces; el disco del sistema no se desbloquea nunca.

## ⛏️ El Minero: rescatar archivos de los discos del PC  <!-- SOMA_430_GITHUB -->

Arranca SOMA desde el pendrive en un PC que no arranca, o del que quieres sacar algo, y abre **El Minero** (el pico sobre un
disco en el escritorio, o `minero ventana`). A la izquierda salen sus discos internos (SATA, NVMe y USB externos, con MBR, GPT o
sin tabla) y, debajo, dónde guardar: el pendrive de SOMA (`/usuario`) y los USB externos (`/usb/NOMBRE`). **El disco del
sistema y el pendrive de SOMA no salen nunca, y los discos internos solo se leen** salvo el que desbloquees tú.

| Sistema de archivos | Explorar y copiar | Recuperar borrados | Escribir en él (desbloqueado) |
|---|---|---|---|
| NTFS (Windows) | Sí: comprimidos (LZNT1), fragmentados, dispersos, `$ATTRIBUTE_LIST`, Unicode | Del MFT, con su carpeta | Carpetas y archivos nuevos |
| ext2, ext3, ext4 (Linux) | Sí: htree, extensiones, bloques indirectos, datos en línea; el diario a medias se repasa en memoria | Por firmas | Carpetas y archivos nuevos, y borrar al cortar |
| FAT12, FAT16, FAT32 | Sí | Con el nombre largo | — |
| exFAT | Sí | Si el archivo estaba seguido | Es el formato del pendrive y de los USB de destino |

Lo que no se puede abrir se reconoce y se dice: BitLocker y LUKS (cifrados), LVM, intercambio de Linux, XFS, ReFS, APFS y HFS+.
Avisa también si Windows está hibernado o con inicio rápido y si un ext4 no se apagó bien.

Qué hace:

- **Copiar** (Ctrl+C, abrir el destino, Ctrl+V): cada archivo se comprueba leyéndolo otra vez del destino y conserva su fecha.
  Los sectores malos se reintentan de 4 KiB en 4 KiB y luego de uno en uno; solo lo ilegible queda a ceros y el archivo sale como
  PARCIAL. Nada se pisa (`foto (2).jpg`), los nombres que el destino no admite se arreglan y queda `INFORME_MINERO.txt`.
- **Borrados**: los archivos borrados de NTFS, FAT y exFAT con la carpeta donde estaban y si están buenos, dudosos o perdidos;
  se recuperan a su carpeta de antes, comprobados.
- **Por firmas**: recorre el disco, o solo lo libre, buscando unos 35 tipos (fotos, también RAW; documentos de Office y
  OpenDocument, PDF, vídeo, música, SQLite, 7z...) y sigue la estructura de cada uno hasta su final exacto.
- **Crear imagen**: copia sector a sector a un `.img` como ddrescue (primero lo que se lee bien, luego los sectores malos), con
  mapa, SHA-256 e informe; se puede cortar y seguir otro día. **Restaurar** una imagen y **Clonar** un disco a otro, comprobando
  el destino entero, tecleando su nombre para confirmar.
- **Otro disco interno como destino** (ext4 o NTFS): *Permitir escribir* en la ventana o `minero desbloquea sda2`. Solo se crean
  carpetas y archivos nuevos; se respeta lo reservado para root (ext4) o un 2 % para Windows (NTFS), y no se escribe si el
  sistema de ese disco no se apagó del todo. Después de escribir en un disco de Windows, pásale `chkdsk /scan` desde Windows
  (solo mira). **Cortar** desde un ext4 desbloqueado copia, comprueba y solo entonces borra del origen.

```
minero                                  minero ls sda2:/Users/Ana              minero cp sda2:"/Users/Ana/Mis fotos" /usb/RESCATE
minero borrados sda2 foto               minero recupera sda2 /usb/RESCATE      minero firmas sda2 libre
minero imagen sda /usb/RESCATE          minero restaura /usb/RESCATE/sda.img sdb sdb     minero clona sda sdb sdb
minero desbloquea sdb1                  minero cp sda2:/Users/Ana sdb1:/RESCATE          minero bloquea sdb1
```

Los motores están en `src/core` (`ntfs.c`, `ext4.c`, `fat.c` y `exfat.c` para leer; `ext4w.c` y `ntfsw.c` para escribir;
`minero_*.c` para copiar, recuperar, buscar por firmas y hacer imágenes) y la aplicación en `src/apps/minero*.c`. Cada pieza se
prueba en el anfitrión contra volúmenes de verdad (`mkntfs` y ntfs-3g, `mke2fs`, mtools), comprobados después con `e2fsck -fn`,
`ntfsfix -n`, `ntfsresize -i -n` y `tests/ntfs_revisa.py`. Además hay una prueba de punta a punta en QEMU para cada paso
(`tests/prueba_minero_4NN.py`), que también comprueba que los discos que no se tocan no cambian ni un byte.

## 🕐 Fecha y hora  <!-- SOMA_339_GITHUB -->

SOMA guarda la hora del equipo en UTC y la enseña en tu zona, con su horario de verano (55 zonas). Se elige en *Ajustes → Fecha y
hora* o con `hora zona Madrid` (`hora zonas` las lista). Si el equipo también arranca Windows, que guarda la hora local:
`hora reloj local`.

## 📁 Mi unidad y los USB  <!-- SOMA_377_GITHUB -->

Todos los programas guardan y abren en **Mi unidad** (`/usuario`): Documentos, Imágenes (con Fotos, Dibujos y Capturas), Audio,
Vídeos, Descargas y Proyectos. Los pendrives y discos USB que se enchufan aparecen en `/usb/<etiqueta>`, en Archivos y en los
cuadros de abrir y guardar: en exFAT se lee y se escribe; en FAT, de momento, solo se lee.

## 🗜️ Compresor: ZIP, RAR, 7Z, TAR, GZ, XZ, BZ2 y ZST  <!-- SOMA_460_COMPRESOR -->

Abre y crea archivos comprimidos: ve lo que hay dentro por carpetas, extrae todo o lo elegido, prueba que está bien y crea ZIP,
TAR, TAR.GZ y GZ. Entiende las **contraseñas** de los ZIP (ZipCrypto y AES de WinZip) y pone **AES-256** a los que crea. Desde el
gestor de archivos: doble clic en un comprimido, o botón derecho > *Extraer aquí*, *Extraer en una carpeta*, *Comprimir en ZIP*.
Órdenes: `comprimir fotos.zip Imágenes/viaje -c clave`, `extraer Descargas/x.tar.gz`, `comprimido x.zip`. Lo que llega de fuera
se descomprime aislado en ring 3 y los nombres de dentro nunca escriben fuera de la carpeta elegida.
También abre y extrae **7Z** (LZMA, LZMA2, BZip2, Deflate, filtros BCJ y Delta, **contraseña AES-256**, también con los nombres
cifrados), **XZ**, **BZ2**, **ZST** y **LZMA**, sueltos o con un TAR dentro (`.tar.xz`, `.tar.bz2`, `.tar.zst`).  <!-- SOMA_461_FORMATOS -->
Y **RAR**: los de WinRAR 5-7 y los de WinRAR 3-4 (con PPMd, sus filtros, sólidos, **contraseña** y nombres cifrados; sumas
CRC-32 y BLAKE2sp). Crear RAR no (hace falta la licencia de WinRAR).  <!-- SOMA_462_RAR -->

## 📇 Contactos y Calendario  <!-- SOMA_377_GITHUB -->

**Contactos** guarda nombre, teléfonos, correos, dirección, cumpleaños, grupos, hasta 6 fotos y una muestra de voz (vCard 3.0 en
DATOS). Una ficha nueva se puede escribir como se diría («Ana López, móvil 600 123 456, vive en Valencia, nació el 3 de mayo
de 1990»): la IA la rellena. En el **Calendario**, igual con las citas («el miércoles a las 13 h fútbol con Ana»).

## 📊 Hoja de cálculo  <!-- SOMA_377_GITHUB -->

Abre y guarda **XLSX, ODS, CSV** y su formato propio. Unas 130 funciones en castellano o en inglés (`SUMA`/`SUM`, `PAGO`,
`BUSCARV`, `SI.ERROR`...), insertar y borrar filas y columnas, ordenar, filtrar, buscar, formatos de número y gráficos de columnas,
barras, líneas, tarta, área y dispersión, que se guardan dentro del XLSX. Lo que llega de fuera se lee aislado en ring 3. SOMA
la usa como agente: «hazme una hoja de cálculo con mis gastos del mes» la prepara y la deja abierta. `=MATE("x^2+1"; A1)` usa el
motor matemático exacto.

```
hoja ventana /usuario/cuentas.xlsx      hoja pon B5 =SUMA(B1:B4)      hoja grafico columnas A1:D5
```

## 📝 Procesador de textos  <!-- SOMA_377_GITHUB --> <!-- SOMA_431_FORMATO --> <!-- SOMA_439_PARRAFO --> <!-- SOMA_440_PAGINA -->

Documentos con títulos, listas, citas y búsqueda; la página que quieras (A4, A5, Carta, Oficio, vertical u horizontal, márgenes)
con encabezado y pie de página editables en su sitio, número de página y de páginas, primera página distinta y numeración desde
cualquier número; formato de letra completo: fuente (Sans, Serif, Mono), tamaño,
color, resaltado, negrita, cursiva, subrayado, tachado, superíndice y subíndice, quitar el formato y brocha; formato de párrafo
completo: sangrías (primera línea y francesa), espaciado, interlineado, saltos de página, tabulaciones con relleno y una regla;
**tablas** como en Word (insertar con una rejilla, Tab entre celdas, filas y columnas, anchos arrastrando, bordes, sombreado,
fila de encabezado repetida en cada página, también en ODT, DOCX y Markdown);  <!-- SOMA_444_TABLAS -->
**imágenes** en línea (PNG, JPEG, GIF; el tamaño, arrastrando su esquina; en DOCX, ODT y PDF).  <!-- SOMA_445_IMAGENES --> **Corrector ortográfico** de español mientras escribes (el diccionario es_ES de LibreOffice, sin conexión): subrayado rojo, sugerencias con el botón derecho, diccionario personal y `textos ortografia`.  <!-- SOMA_454_ORTOGRAFIA --> **Vínculos** (Ctrl+K, Ctrl+clic para abrirlos; las direcciones y los correos se convierten al escribir; en DOCX, ODT, Markdown y en el PDF).  <!-- SOMA_455_VINCULOS --> **Índice** de los títulos con sus páginas (botón Índice; Ctrl+clic en una línea lleva al título; en DOCX es un campo TOC que Word actualiza).  <!-- SOMA_456_INDICE --> **Maquetación** en la misma ventana: abre, crea con IA y exporta documentos LaTeX y HTML, y **convierte** entre editable y maquetado en los dos sentidos (Convertir en editable; Archivo > Maquetar en HTML / LaTeX).  <!-- SOMA_458_CONVIERTE --> **Notas al pie** numeradas en el pie de su página (botón Nota al pie; en DOCX, ODT, Markdown, HTML, LaTeX y PDF).  <!-- SOMA_459_NOTAS --> Abre **DOCX, ODT,
Markdown**, texto, **LaTeX y HTML** (leídos aislados en ring 3) y guarda DOCX, ODT, PDF, HTML, LaTeX, Markdown y texto. Con la IA dentro: «escribe una carta de reclamación en Word» la redacta
y la deja en el procesador; «corrige el documento» trabaja sobre el que tienes abierto. Orden `textos` (`textos pagina a4 horizontal
margenes 2`, `textos pie numero`).

## 🧮 El matemático: motor exacto, Calculadora y gráficas  <!-- SOMA_377_GITHUB -->

Un solo motor de cálculo **exacto** (enteros de cualquier tamaño, fracciones, radicales, complejos, π) para todo el sistema: la
hoja de cálculo, la **Calculadora**, la orden `calc` y el agente «el matemático». Simplifica, factoriza, resuelve ecuaciones y
sistemas, deriva, integra (cada primitiva se comprueba derivándola), límites, series, Taylor, ecuaciones diferenciales, matrices y
primos; cada cálculo tiene un límite de tiempo.

```
calc integra(x*e^x, x)          = x*e^x - e^x + C
calc resuelve(x^2 - 5x + 6 = 0)  = [x = 2, x = 3]
calc edo(y'' + y = 0, y(0) = 1, y'(0) = 0)   = y = cos(x)
calc grafica(x^3 - 3x, x, -3, 3) = cortes, máximo en (-1, 2), mínimo en (1, -2)...
```

La Calculadora tiene un modo **Gráfica**: varias funciones a la vez, zoom con la rueda, arrastrar para moverse y los valores bajo
el ratón. Desde el orbe: «¿cuánto es 37 por 48?», «integral de x² entre 0 y 3» o «dibuja x² − 4» se resuelven sin modelo; en un
problema con enunciado el modelo plantea y **cada cuenta la hace el motor**.

La Calculadora tiene también un modo **Problemas** para estudiar: se escribe el enunciado («se deja caer una piedra desde 20 m:
¿cuánto tarda en llegar al suelo?») y se ve en directo, como en un libro, cómo se resuelve en siete fases —planteamiento, datos,
plan, cómo se comprobará, cálculo, comprobación y respuesta—, con las fórmulas en LaTeX y cada paso sustituido y calculado. La IA
**solo dirige**: escribe las fórmulas pero ninguna cifra (si cuela un resultado, se le devuelve); todas las cuentas las hace la
calculadora exacta, que también comprueba el resultado, y la respuesta final la redacta la IA con los valores calculados. Desde
el orbe, los problemas con enunciado se resuelven así y se abren en la Calculadora.  <!-- SOMA_464_PROBLEMAS -->
La calculadora también **dibuja**: gráficas de funciones (que pueden usar los datos y resultados del problema) y figuras
geométricas (polígonos, circunferencias, segmentos y puntos, a escala real). **Maquetar** guarda el problema resuelto como
documento LaTeX en Documentos/Problemas, con las fórmulas y las figuras en PNG, y lo abre en el Maquetador, desde donde se
exporta a PDF.  <!-- SOMA_465_PROBLEMAS_MAQUETA -->
Y comprueba las **unidades** sin IA (análisis dimensional): que cada fórmula dé la unidad de su paso, que no se sumen metros y
segundos, que un seno no reciba grados sin pasarlos a radianes y que no falte un cambio de unidades (km/h → m/s); si algo no
cuadra se lo devuelve a la IA y, si sigue, lo avisa en el cuaderno.  <!-- SOMA_466_UNIDADES -->

## 🔐 SSH y VPN  <!-- SOMA_377_GITHUB -->

- **SSH**: cliente para los equipos de tu red con una terminal xterm completa (colores, vim, tmux, htop). Busca los equipos con
  SSH de la red local, enseña la huella la primera vez y avisa si cambia, e instala la clave de SOMA para entrar sin contraseña
  (la contraseña nunca se guarda). `ssh <equipo> <orden>` desde la consola.
- **VPN**: WireGuard. Se pega o se importa el `.conf` del proveedor o del router (Mullvad, Proton, Fritz!Box, OpenWrt, wg-easy...),
  o se crea a mano con una clave nueva. `vpn conecta`, `vpn desconecta`, o «conecta la VPN» al orbe.

## 🎮 Consolas: 25 sistemas, de la Atari 2600 a la Game Boy Advance  <!-- SOMA_377_GITHUB --> <!-- SOMA_381_GITHUB --> <!-- SOMA_690_ATARI2600 --> <!-- SOMA_692_NEOGEO --> <!-- SOMA_750_GITHUB -->

La aplicación **Consolas** (icono «CONSOLAS», orden `megadrive` o `consolas`, o «quiero jugar al Sonic de Mega Drive» al orbe)
juega a **25 consolas y ordenadores** (la tabla de abajo). Cada una es una pieza aparte (`src/apps/emu_sis.[ch]`): la aplicación reconoce la ROM por su cabecera y su
extensión, reserva la consola que toca y la mueve en su propio hilo, con sonido, partidas guardadas y la memoria del cartucho.
Todo está escrito desde cero para SOMA, en C sin coma flotante, y funciona igual en x86_64 y en AArch64. **Las ROM no vienen
con SOMA**: se usan las tuyas (o juegos caseros libres) desde cualquier carpeta; la biblioteca las encuentra sola.
En x86_64 cada partida se emula en su propio proceso aislado de ring 3: una ROM que rompa un emulador solo para ese juego.  <!-- SOMA_577_EMULADORES_FUERA -->

| Consola | Archivos | Qué se emula | Cómo se ha comprobado |
|---|---|---|---|
| **Mega Drive / Genesis** | `.md` `.bin` `.gen` `.smd` | 68000, Z80, VDP (planos, sprites, ventana, DMA, entrelazado), sonido FM YM2612 y PSG; mando de 3 o 6 botones | 68000 y Z80 contra **SingleStepTests** (ciclos incluidos); imagen igual píxel a píxel a la de Genesis Plus GX |
| **Master System** | `.sms` | Z80, VDP en modo 4 (desplazamientos, sprites con zoom, interrupciones de línea), mapeadores Sega y Codemasters, PSG, pausa | ROM de prueba propia en Z80; juegos caseros (Astro Hunter, Food Fighter) |
| **Game Gear** | `.gg` | lo mismo con su paleta de 12 bits, su ventana de 160×144 y sonido estéreo | ROM de prueba propia |
| **NES / Famicom** | `.nes` | 6502 con todas sus instrucciones, PPU punto a punto, los 5 canales de sonido, mapeadores 0, 1, 2, 3, 4, 7, 11, 66 y 71 | **nestest**, **instr_test**, **ppu_vbl_nmi**, **apu_test**, **mmc3_test**, **sprite_hit** (pruebas públicas de la comunidad) |
| **Super Nintendo / Super Famicom** | `.sfc` `.smc` `.swc` `.fig` | 65C816, SPC700, DMA y HDMA, PPU con los modos 0 a 7 (modo 7, mosaico, ventanas, suma de colores, alta resolución, entrelazado), DSP de 8 voces con eco; LoROM, HiROM y ExHiROM | **5,3 millones** de pruebas de **SingleStepTests** (las dos CPU, ciclo a ciclo), las demos de PeterLemon contra sus capturas, el DSP contra el de blargg |
| **Atari 2600 (VCS)** | `.a26` `.bin` | 6507, TIA por relojes de color (jugadores, misiles, bola, campo de juego, HMOVE, colisiones) y su sonido, RIOT; cartuchos 1K/2K/4K, F8, F6, F4 (+SuperChip), FA, E0, E7 y 3F; NTSC, PAL y SECAM | ROM de prueba propia (F8 con temporizador, píxel a píxel); juegos caseros libres (Atomchess, 2048, Snake)  <!-- SOMA_690_ATARI2600 --> |
| **Neo Geo (AES y MVS)** | `.neo` `.zip` (MAME)  <!-- SOMA_694_NEOGEO_ZIP --> | 68000, Z80, LSPC (381 sprites con contracción y encadenado, capa fija, paletas, temporizador de línea), YM2610 (FM, SSG, ADPCM-A y B)  <!-- SOMA_693_NEOGEO_SONIDO -->; con la BIOS de SOMA o **con la tuya** (`neogeo.zip`, `neo-epo.bin`, `sp-s2.sp1`, `uni-bios`...) en `roms/neogeo`; los cifrados (CMC) aún no | ROM y BIOS de prueba propias en código máquina (píxel a píxel, interrupciones, Z80, tonos y muestras del YM2610)  <!-- SOMA_692_NEOGEO --> |
| **SG-1000 / SC-3000** | `.sg` `.sc` | Z80, TMS9918A (los cuatro modos, 32 sprites con el límite de 4 por línea, colisión), SN76489AN, mapeador de Sega y RAM de cartucho; pausa | ROM de prueba propia en Z80 (píxel a píxel); un programa hecho con devkitSMS/SGlib  <!-- SOMA_703_SG1000 --> |
| **ColecoVision** | `.col` `.cv` | Z80, TMS9928A, SN76489AN, mandos con teclado numérico (cifras, * y #), MegaCart; **con tu BIOS** (`colecovision.rom`, 8 KB) en `roms/bios` | Cartucho y BIOS mínima de prueba en Z80; un programa hecho con devkitSMS/SGlib para ColecoVision  <!-- SOMA_704_COLECOVISION --> |
| **MSX** | `.rom` (con cabecera AB) `.mx1` | Z80 (con la espera del M1), TMS9918A, AY-3-8910, PPI y slots, teclado entero (el del PC) y joysticks; cartuchos sin mapeador y MegaROM Konami, Konami SCC (con el SCC), ASCII 8 y ASCII 16; con la BIOS libre **C-BIOS**, que viene con SOMA (o la tuya, `MSX.ROM`, en `roms/bios`)  <!-- SOMA_741_CBIOS --> | Cartucho y BIOS mínima de prueba en Z80; arranca con C-BIOS (su logotipo y su pantalla de texto)  <!-- SOMA_705_MSX --> |
| **PC Engine / TurboGrafx-16** | `.pce` | HuC6280 (MMU, SET, transferencias de bloque, dos velocidades), HuC6270 (fondo, 64 sprites, interrupción de línea, DMA), HuC6260 (512 colores), 6 canales de onda con DDA y ruido en estéreo, temporizador, multitap; HuCards de 3 Mbit y Street Fighter II; los volcados de América al revés | HuCard de prueba propia hecha con ca65 (píxel a píxel, interrupciones, temporizador, mando, tono); un programa en C hecho con cc65  <!-- SOMA_706_PCENGINE --> |
| **Game Boy / Game Boy Color** | `.gb` `.gbc` | SM83 (con el tiempo de cada acceso), la imagen con sus modos y sus interrupciones, 40 sprites; en la Color, paletas de 15 bits, bancos de VRAM y WRAM, HDMA y doble velocidad; 4 canales de sonido en estéreo; MBC1, MBC2, MBC3 (con reloj) y MBC5, con la RAM a pilas | Cartucho de prueba propio hecho con sdasgb (píxel a píxel en los dos modos); cpu_instrs, mem_timing y halt_bug de Blargg  <!-- SOMA_707_GAMEBOY --> |
| **Atari 7800** | `.a78` | 6502 parado por el DMA, MARIA (listas de zonas y de objetos, 160A/B, 320A/B/C/D, caracteres, DMA con huecos, DLI), la TIA para el sonido, el RIOT, SuperGame con RAM; NTSC y PAL | Cartucho de prueba propio hecho con ca65 (píxel a píxel, DLI, joystick, tono)  <!-- SOMA_708_ATARI7800 --> |
| **WonderSwan / WonderSwan Color** | `.ws` `.wsc` | V30MZ (80186), los dos planos y 128 sprites con sus ventanas, grises o 241 colores con casillas de 4 bits, interrupciones y temporizadores a 75 Hz, 4 canales de onda con voz, barrido y ruido, SRAM y EEPROM; los juegos en vertical, girados | Cartucho de prueba propio y un programa para el procesador, hechos con nasm  <!-- SOMA_709_WONDERSWAN --> |
| **Game Boy Advance** | `.gba` | ARM7TDMI (ARM y Thumb), los modos 0 a 5 con planos afines, 128 sprites normales y afines, ventanas, mezcla alfa y aclarado, DMA, temporizadores, Direct Sound y los canales de la Game Boy, SRAM, Flash y EEPROM; **sin BIOS de Nintendo** (SOMA trae la suya) o **con la tuya** (`gba_bios.bin`) en `roms/bios` | El mismo C en el ARM y en el anfitrión; cartucho de prueba propio hecho con arm-none-eabi-gcc; las de jsmolka (ARM, Thumb, memoria, BIOS, partidas)  <!-- SOMA_710_GBA --> |
| **32X** | `.32x` | Dos SH-2 (con su DIVU, DMA, FRT, WDT y puerto serie) que se saltan sus esperas, el VDP del 32X (paleta, color directo y tramos; relleno y sobreescritura) mezclado con la Mega Drive por la prioridad de cada punto, el sonido PWM, la cola DREQ y las interrupciones; **sin BIOS de Sega** (SOMA trae las suyas) | El mismo C en el SH-2 y en el anfitrión; instrucciones y el chip por separado; cartucho de prueba propio (68000 y los dos SH-2)  <!-- SOMA_711_32X --> |
| **Atari Lynx** | `.lnx`, `.lyx` | 65SC02, Mikey (temporizadores encadenados, imagen de 160 × 102, sonido de registro de desplazamiento, cartucho por bloques) y Suzy (sprites literales y empaquetados con zoom, estirado, inclinación y colisiones; multiplicar y dividir); pantallas giradas; **sin la ROM de Atari** (SOMA descifra el cargador) | Prueba de Klaus Dormann; Suzy por separado; cartucho de prueba propio con el cargador de cc65  <!-- SOMA_712_LYNX --> |
| **Neo Geo Pocket y Pocket Color** | `.ngp`, `.ngc`, `.npc` | TLCS-900/H, K2GE (dos planos, 64 sprites, gris o color), micro-DMA, Z80 con T6W28 estéreo, reloj y Flash; **sin la BIOS de SNK** (SOMA trae una propia) | Cartucho de prueba propio; TLCS-900 comparado con una referencia  <!-- SOMA_713_NGP --> |
| **Neo Geo CD** | `.cue` (con sus `.bin`), `.iso` | La Neo Geo con sus RAM de CD, la ventana de $E00000, DMA, CD de audio y memoria de partidas; **sin la BIOS de SNK** (SOMA trae una propia que carga IPL.TXT) | Disco de prueba propio (ISO 9660 con una pista de audio)  <!-- SOMA_715_NEOGEO_CD --> |
| **Amstrad CPC** | `.dsk` `.sna` | Z80, Gate Array (modos 0 a 3, paleta de 27 colores), CRTC 6845, 128 KB del 6128, PPI 8255, AY-3-8912, disquetera uPD765 (DSK normales y extendidos, sectores protegidos); el teclado del PC y joystick; **con tu ROM del CPC** (`cpc6128.rom` o `cpc464.rom`) en `roms/bios` | Instantánea y disco de prueba propios en Z80  <!-- SOMA_736_AMSTRAD_CPC --> |
| **Commodore 64** | `.prg` `.t64` `.d64` `.crt` | 6510, VIC-II (modos de texto y mapa de bits, sprites con prioridad y colisiones, bordes, interrupción de línea, líneas malas), SID (tres voces con envolvente y filtro, digis), dos CIA con temporizadores y reloj; cartuchos de 8 y 16 KB, Ocean y Magic Desk; los discos se cargan solos (`LOAD` y `RUN`); **con tus ROM del C64** (kernal, basic y chargen) en `roms/bios` | KERNAL de prueba propio en 6502, cartucho, programa y disco de prueba; juegos caseros  <!-- SOMA_744_COMMODORE64 --> |
| **Mega-CD** | `.cue` (con sus `.bin`), `.iso` | Segundo 68000, RAM de programa, Word RAM 2M/1M, CDC con DMA, procesador de graficos, PCM RF5C164, CD de audio y memoria de partidas; **sin la BIOS de Sega** (SOMA trae una propia en las dos CPU) | Disco de prueba propio (IP y SP)  <!-- SOMA_716_MEGACD --> |

Revision de usuario (717): vista «Mis juegos» en la Juegoteca, barra lateral mas rapida y filtros de imagen entre 2 y 4 veces mas rapidos; ver `docs/PARCHE_717_REVISION_USUARIO.md`.  <!-- SOMA_717_REVISION_USUARIO -->

Mega Drive fluida (718): la DMA ya no le roba el cuadro a la 68000, el VDP pinta el doble de rapido y la ventana no salta cuadros sin motivo; ver `docs/PARCHE_718_MD_FLUIDEZ.md`.  <!-- SOMA_718_MD_FLUIDEZ -->

Consolas sin ralentizaciones (719): la Lynx ya no duerme a la CPU el triple mientras pinta sprites; revisadas las demas; ver `docs/PARCHE_719_CONSOLAS_RITMO.md`.  <!-- SOMA_719_CONSOLAS_RITMO -->

Carpeta de ROM (720): /usuario/roms con una subcarpeta por consola, abrirla desde la Juegoteca y ordenar lo descargado; ver `docs/PARCHE_720_CARPETA_ROMS.md`.  <!-- SOMA_720_CARPETA_ROMS -->

Descargas (721): 65 juegos libres de un clic (verificados con SHA-256) y descarga desde una direccion propia, a la carpeta de su consola; ver `docs/PARCHE_721_DESCARGAS.md`.  <!-- SOMA_721_DESCARGAS -->

Iconos (722): Consolas con iconos vectoriales y su nombre al pasar el raton; ver `docs/PARCHE_722_ICONOS.md`.  <!-- SOMA_722_ICONOS -->
Crear juegos (723): juegos de Mega Drive en Python, escritos con la IA del Programador; ver `docs/PARCHE_723_CREADOR_MD.md`.  <!-- SOMA_723_CREADOR_MD -->
Barras y Neo Geo (724): barras de desplazamiento que se arrastran; Neo Geo AES o MVS, con el reloj del MVS; ver `docs/PARCHE_724_BARRAS_NEOGEO.md`.  <!-- SOMA_724_BARRAS_NEOGEO -->
Revision de Consolas (725): crear juegos de Mega Drive desde Crear con IA, caratulas tambien de GitHub, sin cortes de pantalla y arreglos del Atari 7800; ver `docs/PARCHE_725_CONSOLAS_REVISION.md`.  <!-- SOMA_725_CONSOLAS_REVISION -->
El jugador (726): pide a SOMA "quiero jugar al Sonic de Mega Drive" y lo abre; ver `docs/PARCHE_726_JUGADOR.md`.  <!-- SOMA_726_JUGADOR -->
Consolas desde el sofa (727): menu de pausa, todo con el mando, juegos libres con un clic y buscar con faltas; ver `docs/PARCHE_727_MANDO_SOFA.md`.  <!-- SOMA_727_MANDO_SOFA -->
Cajas de juego (728): las caratulas hechas aqui parecen cajas de la epoca; ver `docs/PARCHE_728_CAJAS.md`.  <!-- SOMA_728_CAJAS -->
En pantalla completa (729): el jugador abre el juego con Consolas maximizada; ver `docs/PARCHE_729_PANTALLA_COMPLETA.md`.  <!-- SOMA_729_PANTALLA_COMPLETA -->
Sinopsis (730): 1.466 juegos con sinopsis, resumen del catalogo para el resto, auditoria y "de que va X" en el jugador; ver `docs/PARCHE_730_SINOPSIS.md`.  <!-- SOMA_730_SINOPSIS -->
El Deconstructor (731): un juego de Game Boy o Game Boy Color a una carpeta (codigo, graficos, musica) y de vuelta a la ROM; ver `docs/PARCHE_731_DECONSTRUCTOR.md`.  <!-- SOMA_731_DECONSTRUCTOR -->
Consolas, arreglos (732): una sola carpeta de ROM (/modelos/roms), caratula y descripcion a mano y arranque sin bloqueos con muchas ROM; ver `docs/PARCHE_732_CONSOLAS_ARREGLOS.md`.  <!-- SOMA_732_CONSOLAS_ARREGLOS -->
Gestor de descargas (733): los enlaces a archivos se bajan desde el navegador; pausar y reanudar donde se dejo; ver `docs/PARCHE_733_GESTOR_DESCARGAS.md`.  <!-- SOMA_733_GESTOR_DESCARGAS -->
Deconstructor de Mega Drive (734): juegos de Mega Drive desmontados (68000, tiles, sprites, paletas, musica) y vueltos a montar; el emulador abre .bin, .md y .gen; ver `docs/PARCHE_734_DECONSTRUCTOR_MD.md`.  <!-- SOMA_734_DECONSTRUCTOR_MD -->
Caratulas y Atari (735): las caratulas se buscan tambien en GitHub si libretro contesta sin la imagen; el Atari 2600 con fosforo (textos enteros); ver `docs/PARCHE_735_CARATULAS_ATARI.md`.  <!-- SOMA_735_CARATULAS_ATARI -->
Lista de ROM (737): Consolas abre al momento con la lista de tus ROM y solo busca cuando lo pides; ver `docs/PARCHE_737_LISTA_ROMS.md`.  <!-- SOMA_737_LISTA_ROMS -->
ROM en el disco y .zip (738): "Buscar en el disco" en la ficha y ROM dentro de .zip en todas las consolas; ver `docs/PARCHE_738_ROM_DISCO_ZIP.md`.  <!-- SOMA_738_ROM_DISCO_ZIP -->
Consolas rapida (739): miles de ROM sin cuelgues, miniaturas de caratulas e imagen de cada consola; ver `docs/PARCHE_739_CONSOLAS_RAPIDAS.md`.  <!-- SOMA_739_RAPIDO -->
Todas las ROM (740): Consolas lee cada carpeta entera (antes unas 48 ROM por consola), Archivos entra en /modelos/roms y el Atari 7800 pinta bien; ver `docs/PARCHE_740_TODAS_LAS_ROM.md`.  <!-- SOMA_740_TODAS_LAS_ROM -->
C-BIOS (741): el MSX funciona sin poner ninguna BIOS (C-BIOS libre incluida); ver `docs/PARCHE_741_CBIOS.md`.  <!-- SOMA_741_CBIOS -->
Amstrad CPC (736): discos .dsk e instantaneas .sna, en ring 3, con su Juegoteca; ver `docs/PARCHE_736_AMSTRAD_CPC.md`.  <!-- SOMA_736_AMSTRAD_CPC -->
Buscar poco a poco (742): las ROM encontradas entran segun se encuentran y no se pierden si la busqueda se corta; ver `docs/PARCHE_742_BUSCA_POCO_A_POCO.md`.  <!-- SOMA_742_BUSCA_POCO_A_POCO -->
Cuadro rapido (743): al jugar se pinta solo la imagen y en cuanto llega (menos tirones); ver `docs/PARCHE_743_CUADRO_RAPIDO.md`.  <!-- SOMA_743_CUADRO_RAPIDO -->
Commodore 64 (744): .prg, .t64, .d64 y .crt, en ring 3, con su Juegoteca; ver `docs/PARCHE_744_COMMODORE64.md`.  <!-- SOMA_744_COMMODORE64 -->
Consolas pulida (745): buscador con la letra de la interfaz, tus juegos delante y como se juega en cada ficha; ver `docs/PARCHE_745_JUEGOTECA_PULIDA.md`.  <!-- SOMA_745_JUEGOTECA_PULIDA -->
Consolas sin solapes (746): nada se pisa en 800x600, 1100x760 ni 1920x1080, con una prueba que lo vigila; ver `docs/PARCHE_746_SIN_SOLAPES.md`.  <!-- SOMA_746_SIN_SOLAPES -->
Consolas guia (747): bienvenida en tres pasos, juegos del catalogo aparte, controles al empezar y aviso de BIOS; ver `docs/PARCHE_747_GUIA.md`.  <!-- SOMA_747_GUIA -->
Consolas fluida (748): buscar hasta 4 veces mas rapido y contador de saltos para encontrar tirones; ver `docs/PARCHE_748_FLUIDEZ.md`.  <!-- SOMA_748_FLUIDEZ -->
Notas proporcionales (749): tus notas y tu descripcion con la letra de la interfaz; ver `docs/PARCHE_749_NOTAS_PROPORCIONALES.md`.  <!-- SOMA_749_NOTAS -->
Publicacion (750): documentacion y exportadores al dia y comprobaciones de GitHub en verde; ver `docs/PARCHE_750_GITHUB.md`.  <!-- SOMA_750_GITHUB -->
Publicar (751): un commit por parche con `aplicarparches.py` y `python3 publicar.py` para subir a GitHub; la imagen, en las Releases; ver `docs/PARCHE_751_PUBLICAR.md`.  <!-- SOMA_751_PUBLICAR -->
Publicar en el Mac (752): publicar.py compila en Docker y arranca en el QEMU del Mac; ver `docs/PARCHE_752_PUBLICAR_MAC.md`.  <!-- SOMA_752_PUBLICAR_MAC -->
Sesiones nuevas (753): como empezar una conversacion con Claude y preparar su maquina; ver `docs/EMPEZAR_SESION.md` y `docs/PARCHE_753_SESION.md`.  <!-- SOMA_753_SESION -->
Limpieza (754): fuera dos archivos sueltos de la raiz que ya no se usan; ver `docs/PARCHE_754_LIMPIEZA.md`.  <!-- SOMA_754_LIMPIEZA -->
LEEME de la imagen (755): publicar.py --imagen deja la copia limpia; ver `docs/PARCHE_755_LEEME_IMAGEN.md`.  <!-- SOMA_755_LEEME_IMAGEN -->
CI del Mac (756): la prueba del Gestor de descargas se omite en macOS y audit.py avisa de casos parecidos; ver `docs/PARCHE_756_CI_MAC_GESTOR.md`.  <!-- SOMA_756_CI_MAC_GESTOR -->
CI del Mac (757): las pruebas de red enlazan en macOS y `tools/mac_check.py` compila y enlaza todas las pruebas como en el Mac antes de subir; ver `docs/PARCHE_757_CI_MAC_ENLAZA.md`.  <!-- SOMA_757_CI_MAC_ENLAZA -->
Comprobar en el Mac (758): `publicar.py` ya compila las pruebas en el Mac sin el falso «277 fallan»; ver `docs/PARCHE_758_MAC_NATIVO.md`.  <!-- SOMA_758_MAC_NATIVO -->
Medir las consolas (759): `make banco-emu` y `megadrive medir` (tirones, coste de emular y de cada modo de imagen, sonido); ver `docs/PARCHE_759_BANCO_SNES.md`.  <!-- SOMA_759_BANCO_SNES -->
Carátulas al momento (760): un álbum en vez de miles de archivos, más memoria y carga por adelantado; ver `docs/PARCHE_760_CARATULAS_YA.md`.  <!-- SOMA_760_CARATULAS_YA -->
La carpeta de ROM se edita desde Archivos (761): renombrar, borrar, mover y pegar como en Mi unidad; ver `docs/PARCHE_761_ROMS_EDITABLES.md`.  <!-- SOMA_761_ROMS_EDITABLES -->
Copiar y mover carpetas en segundo plano (762): progreso, cancelar y preguntar si ya existe; ver `docs/PARCHE_762_MOTOR_ARCHIVOS.md`.  <!-- SOMA_762_MOTOR_ARCHIVOS -->
Seleccionar varios en Archivos (763): Ctrl y Mayús con clic y flechas, rectángulo, Ctrl+A y teclear para saltar; ver `docs/PARCHE_763_SELECCION_MULTIPLE.md`.  <!-- SOMA_763_SELECCION_MULTIPLE -->
Arrastrar y soltar (764): en Archivos, entre carpetas y ventanas; mover en el mismo disco, copiar entre discos; ver `docs/PARCHE_764_ARRASTRAR.md`.  <!-- SOMA_764_ARRASTRAR -->
Soltar archivos en las aplicaciones (765): Terminal, chat de SOMA, Correo, Bloc, código, imágenes, Paint y PDF; ver `docs/PARCHE_765_SOLTAR.md`.  <!-- SOMA_765_SOLTAR -->
Fechas y nombres largos en Archivos (766): columna Modificado, ordenar por fecha, nombres de 255 bytes y rutas de 511; ver `docs/PARCHE_766_FECHAS.md`.  <!-- SOMA_766_FECHAS -->
Buscar en las subcarpetas (767): Intro en la búsqueda de Archivos, sin mayúsculas ni tildes, en segundo plano; ver `docs/PARCHE_767_BUSCAR.md`.  <!-- SOMA_767_BUSCAR -->
Abrir con, favoritos, ocultos y expulsar un USB en Archivos (768); ver `docs/PARCHE_768_ARCHIVOS_AUDITORIA.md`.  <!-- SOMA_768_ARCHIVOS_AUDITORIA -->
Renombrar varios a la vez en Archivos (769): numerar o reemplazar texto; ver `docs/PARCHE_769_RENOMBRAR_LOTE.md`.  <!-- SOMA_769_RENOMBRAR_LOTE -->
Pestañas en Archivos (770): Ctrl+T, Ctrl+W, Ctrl+Tab y soltar sobre una pestaña; ver `docs/PARCHE_770_PESTANAS.md`.  <!-- SOMA_770_PESTANAS -->
Archivos en el escritorio y ordenarlos por tipo (771); ver `docs/PARCHE_771_ESCRITORIO.md`.  <!-- SOMA_771_ESCRITORIO -->
El dock de la esquina: lanzadores y Papelera, con su menú y ocultarse solo (772); ver `docs/PARCHE_772_DOCK.md`.  <!-- SOMA_772_DOCK -->
El dock, ahora una solapa que sale de la esquina de la pantalla como los cajones de la barra (794); ver `docs/PARCHE_794_DOCK_SOLAPA.md`.  <!-- SOMA_794_DOCK_SOLAPA -->
Consolas con sonido sin tirones: manda el reloj y el sonido se ajusta solo (795); ver `docs/PARCHE_795_RITMO.md`.  <!-- SOMA_795_RITMO -->
Consolas: el cuadro llega antes a la pantalla (796); ver `docs/PARCHE_796_CAMINO.md`.  <!-- SOMA_796_CAMINO -->
Consolas: el CRT y los modos de imagen, sin cálculos repetidos y en dos núcleos (797); ver `docs/PARCHE_797_CRT.md`.  <!-- SOMA_797_CRT -->
La Juegoteca sin repintar de más y líneas suavizadas 9 veces más rápidas (798); ver `docs/PARCHE_798_JUEGOTECA_FLUIDA.md`.  <!-- SOMA_798_JUEGOTECA_FLUIDA -->
La máquina de una sesión nueva trae ntfs-3g para las pruebas de NTFS (799); ver `docs/PARCHE_799_SESION_NTFS.md`.  <!-- SOMA_799_SESION_NTFS -->
`escritorio medir` y `make banco-escritorio`: qué ventana frena el escritorio (800); ver `docs/PARCHE_800_ESCRITORIO_MEDIR.md`.  <!-- SOMA_800_ESCRITORIO_MEDIR -->
El latido del escritorio solo recompone lo que hace falta (801); ver `docs/PARCHE_801_LATIDO_JUSTO.md`.  <!-- SOMA_801_LATIDO_JUSTO -->
La Juegoteca repinta solo lo que cambia (802); ver `docs/PARCHE_802_JUEGOTECA_PARCIAL.md`.  <!-- SOMA_802_JUEGOTECA_PARCIAL -->
Con transparencia, el latido tampoco recompone si nada cambió (803); ver `docs/PARCHE_803_LATIDO_TRANSPARENTE.md`.  <!-- SOMA_803_LATIDO_TRANSPARENTE -->
Al recomponer, la ventana de arriba al día no se vuelve a pintar (804); ver `docs/PARCHE_804_CUERPO_AL_DIA.md`.  <!-- SOMA_804_CUERPO_AL_DIA -->
Caben 24 ventanas, se avisa cuando no cabe otra y las copias tienen presupuesto (805); ver `docs/PARCHE_805_VENTANAS_DE_SOBRA.md`.  <!-- SOMA_805_VENTANAS_DE_SOBRA -->
`escritorio latencia` dice en qué se fue la vuelta más larga (806); ver `docs/PARCHE_806_VUELTA_LENTA.md`.  <!-- SOMA_806_VUELTA_LENTA -->
Cuando cambia una ventana de detrás, se recompone solo lo suyo (807); ver `docs/PARCHE_807_RECOMPONER_ZONA.md`.  <!-- SOMA_807_RECOMPONER_ZONA -->
Con ventanas translúcidas, mover el ratón ya no recompone todo (808); ver `docs/PARCHE_808_MEZCLA_JUSTA.md`.  <!-- SOMA_808_MEZCLA_JUSTA -->
`escritorio latencia` dice quién tuvo la pantalla mientras el escritorio esperaba (809); ver `docs/PARCHE_809_TURNO_QUIEN.md`.  <!-- SOMA_809_TURNO_QUIEN -->
El agente no deja el escritorio parado al escribir un archivo grande o al abrir una página (810); ver `docs/PARCHE_810_TURNO_CORTO.md`.  <!-- SOMA_810_TURNO_CORTO -->
`escritorio latencia` dice qué hay dentro de «el resto» de la vuelta más lenta (811); ver `docs/PARCHE_811_RESTO_DONDE.md`.  <!-- SOMA_811_RESTO_DONDE -->
`escritorio latencia` dice quién usa la CPU cuando el escritorio la cede tras un fotograma (812); ver `docs/PARCHE_812_CEDER_QUIEN.md`.  <!-- SOMA_812_CEDER_QUIEN -->
Modelado 3D: diseño 3D con IA (piezas, vista 3D, exportar a OBJ y STL) (813); ver `docs/PARCHE_813_MODELADO_3D.md`.  <!-- SOMA_813_MODELADO_3D -->
Una ventana recién abierta ya no desaparece al hacer clic en otro sitio (814); ver `docs/PARCHE_814_VENTANA_LIMPIA.md`.  <!-- SOMA_814_VENTANA_LIMPIA -->
`escritorio latencia` dice qué tecla o clic causó un parón (815); ver `docs/PARCHE_815_RESTO_DESDE.md`.  <!-- SOMA_815_RESTO_DESDE -->
El puntero se mueve aunque el escritorio esté ocupado (816); ver `docs/PARCHE_816_RATON_PRIMERO.md`.  <!-- SOMA_816_RATON_PRIMERO -->
El DSDT del Dell OptiPlex 5090 carga entero (817); ver `docs/PARCHE_817_ACPI_APARTE.md`.  <!-- SOMA_817_ACPI_APARTE -->
En el navegador se puede seleccionar y copiar texto, como en Chrome (818); ver `docs/PARCHE_818_SELECCION.md`.  <!-- SOMA_818_SELECCION -->
Y en sus campos de texto, seleccionar, cortar y pegar (819); ver `docs/PARCHE_819_CAMPOS.md`.  <!-- SOMA_819_CAMPOS -->
El navegador guarda el historial y su barra sugiere y completa (820); ver `docs/PARCHE_820_HISTORIAL.md`.  <!-- SOMA_820_HISTORIAL -->
Y marcadores, con su barra y su página (821); ver `docs/PARCHE_821_MARCADORES.md`.  <!-- SOMA_821_MARCADORES -->
Pestañas como en Chrome: 20, reabrir, de fondo y la sesión (822); ver `docs/PARCHE_822_PESTANAS.md`.  <!-- SOMA_822_PESTANAS -->
Se pueden subir archivos en los formularios (823); ver `docs/PARCHE_823_SUBIR.md`.  <!-- SOMA_823_SUBIR -->
El navegador guarda y rellena las contraseñas, cifradas con el llavero (824); ver `docs/PARCHE_824_CLAVES.md`.  <!-- SOMA_824_CLAVES -->
Botón y panel de descargas en el navegador (825); ver `docs/PARCHE_825_DESCARGAS.md`.  <!-- SOMA_825_DESCARGAS -->
El navegador guarda la página como PDF (826); ver `docs/PARCHE_826_PDF.md`.  <!-- SOMA_826_PDF -->
La consola de la página en el navegador (827); ver `docs/PARCHE_827_CONSOLA.md`.  <!-- SOMA_827_CONSOLA -->
Preguntar a SOMA sobre la página, desde el navegador (828); ver `docs/PARCHE_828_IA.md`.  <!-- SOMA_828_IA -->
Modo lectura en el navegador (829); ver `docs/PARCHE_829_LECTURA.md`.  <!-- SOMA_829_LECTURA -->
Buscar en la página como Chrome (830); ver `docs/PARCHE_830_BUSCAR.md`.  <!-- SOMA_830_BUSCAR -->
El navegador tiene modo privado (831); ver `docs/PARCHE_831_PRIVADO.md`.  <!-- SOMA_831_PRIVADO -->
Los vídeos de las páginas se ven dentro de ellas (832); ver `docs/PARCHE_832_VIDEO_EN_PAGINA.md`.  <!-- SOMA_832_VIDEO_EN_PAGINA -->
El navegador ejecuta WebAssembly (833); ver `docs/PARCHE_833_WASM.md`.  <!-- SOMA_833_WASM -->
La búsqueda de carátulas sigue hasta el final y caben consolas de miles de juegos (834); ver `docs/PARCHE_834_CARATULAS_TODAS.md`.  <!-- SOMA_834_CARATULAS_TODAS -->
La Juegoteca apunta los juegos que tienes en físico, con su fecha y su precio de compra (835); ver `docs/PARCHE_835_FISICO.md`.  <!-- SOMA_835_FISICO -->
Las fuentes de SOMA llegan siempre en el módulo de arranque, también en aarch64 (836); ver `docs/PARCHE_836_FUENTES_RESPALDO.md`.  <!-- SOMA_836_FUENTES_RESPALDO -->
El puntero del trackpad PS/2 se mueve aunque el escritorio esté ocupado (837); ver `docs/PARCHE_837_TRACKPAD_RESCATE.md`.  <!-- SOMA_837_TRACKPAD_RESCATE -->
El WebAssembly del navegador admite excepciones: try/catch de C++ y Rust, `try_table` con `exnref`, `WebAssembly.Tag` y `WebAssembly.Exception` (838); ver `docs/PARCHE_838_WASM_EXCEPCIONES.md`.  <!-- SOMA_838_WASM_EXCEPCIONES -->
El WebAssembly del navegador admite SIMD (`v128`, las 236 órdenes de SIMD fijo), comprobado orden por orden contra V8 (839); ver `docs/PARCHE_839_WASM_SIMD.md`.  <!-- SOMA_839_WASM_SIMD -->
El navegador tiene Web Workers (`new Worker`, `postMessage`, `importScripts`) y `structuredClone` de verdad (840); ver `docs/PARCHE_840_WEB_WORKERS.md`.  <!-- SOMA_840_WEB_WORKERS -->
El navegador tiene `SharedArrayBuffer`, `Atomics` (`wait`/`notify` entre la página y sus workers) y memoria compartida y atómicas de WebAssembly (841); ver `docs/PARCHE_841_HILOS.md`.  <!-- SOMA_841_HILOS -->
Los scripts de más de 2 MiB (YouTube) ya no llegan cortados: hasta 16 MiB por script y 24 MiB por `fetch` (842); ver `docs/PARCHE_842_SCRIPTS_GRANDES.md`.  <!-- SOMA_842_SCRIPTS_GRANDES -->
Expresiones regulares mucho más rápidas en los analizadores (marked ×7,7) y banco de velocidad del motor JS, `make banco-js` (843); ver `docs/PARCHE_843_REGEX_RAPIDO.md`.  <!-- SOMA_843_REGEX_RAPIDO -->
Las fotos JPEG se decodifican hasta 2 veces más rápido y los PNG con un 18 % menos de trabajo, con los mismos píxeles, y banco `make banco-pagina` (844); ver `docs/PARCHE_844_IMAGENES_RAPIDAS.md`.  <!-- SOMA_844_IMAGENES_RAPIDAS -->
El navegador opera los números de JavaScript con SSE2 (mismos bits que el software) y `navegador velocidad` mide su motor JS (845); ver `docs/PARCHE_845_F64_HW.md`.  <!-- SOMA_845_F64_HW -->
El analizador de JavaScript del navegador trabaja un 30 % menos al cargar bibliotecas, con el mismo árbol (846); ver `docs/PARCHE_846_LEXER_RAPIDO.md`.  <!-- SOMA_846_LEXER_RAPIDO -->
Las cuentas de JavaScript con enteros de hasta 2^53 (marcas de tiempo) van con enteros de la CPU, con los mismos bits que V8 (847); ver `docs/PARCHE_847_ENTEROS_53.md`.  <!-- SOMA_847_ENTEROS_53 -->
Los números del navegador se escriben y se leen exactamente como en V8 (empates, potencias de dos, más de 19 cifras) (848); ver `docs/PARCHE_848_NUMERO_A_TEXTO.md`.  <!-- SOMA_848_NUMERO_A_TEXTO -->
El navegador usa la dirección de red actual en cada navegación: https funciona en el portátil aunque se abriera antes de conectar la WiFi (849); ver `docs/PARCHE_849_RED_ACTUAL.md`.  <!-- SOMA_849_RED_ACTUAL -->
Los scripts enormes (el módulo base de YouTube, 7 MiB) se analizan con 4 veces menos memoria (850); ver `docs/PARCHE_850_SCRIPTS_ENORMES.md`.  <!-- SOMA_850_SCRIPTS_ENORMES -->
El navegador usa la memoria de todo el equipo (hasta 3 GiB) y transfiere MessagePort (851); ver `docs/PARCHE_851_MEMORIA_GRANDE.md`.  <!-- SOMA_851_MEMORIA_GRANDE -->
El ratón ya no deja rastro negro mientras una aplicación carga del pendrive (852); ver `docs/PARCHE_852_RASTRO_RATON.md`.  <!-- SOMA_852_RASTRO_RATON -->
La Juegoteca encuentra y quita las ROM repetidas de un mismo juego, quedándose con la mejor (853); ver `docs/PARCHE_853_DUPLICADOS.md`.  <!-- SOMA_853_DUPLICADOS -->
La Juegoteca se exporta e importa en un .zip: datos escritos, lista de ROM, formatos físicos, carátulas y ROM, a elegir (854); ver `docs/PARCHE_854_JUEGOTECA_EXPORTA.md`.  <!-- SOMA_854_JUEGOTECA_EXPORTA -->
En «Tu colección», la página se desplaza entera y quitar miles de ROM repetidas va en un hilo con progreso (855); ver `docs/PARCHE_855_DUPLICADOS_FLUIDOS.md`.  <!-- SOMA_855_DUPLICADOS_FLUIDOS -->
La aplicación de YouTube arranca: `new` con `bind` y `arguments` como en V8 (856); ver `docs/PARCHE_856_YOUTUBE_ARRANCA.md`.  <!-- SOMA_856_YOUTUBE_ARRANCA -->
Abrir una web ya no ralentiza la consola: prioridad interactiva para su ritmo y su núcleo sin hermano ocupado (857); ver `docs/PARCHE_857_EMULADOR_FLUIDO.md`.  <!-- SOMA_857_EMULADOR_FLUIDO -->
ChatGPT arranca: trece arreglos del motor de JavaScript y de la página (858); ver `docs/PARCHE_858_CHATGPT.md`.  <!-- SOMA_858_CHATGPT -->
Navegar por otras webs: plantillas anidadas, módulos con muchos nombres, CSSOM, eventos de error, SVG y más (859); ver `docs/PARCHE_859_WEBS.md`.  <!-- SOMA_859_WEBS -->
Más webs: Alpine.js (`with`), plantillas, Spotify, Twitch (860); ver `docs/PARCHE_860_WEBS2.md`.  <!-- SOMA_860_WEBS2 -->
GitHub en verde: la prueba de Consolas con gcc 15 y las pruebas con ASan en el Mac (861); ver `docs/PARCHE_861_CI_GITHUB.md`.  <!-- SOMA_861_CI_GITHUB -->
Repartir mejor entre los núcleos: los libres aunque la IA o una consola ocupen otros, por núcleo físico y sin vaciar la TLB de más (862); ver `docs/PARCHE_862_NUCLEOS.md`.  <!-- SOMA_862_NUCLEOS -->
El vídeo con SSE4.2 y AVX2: H.264 y H.265 a 720p unas 2,2 veces más rápidos, con la misma imagen (863); ver `docs/PARCHE_863_VIDEO_SIMD.md`.  <!-- SOMA_863_VIDEO_SIMD -->
El H.265 en varios núcleos: el principal y hasta dos hilos de cálculo en los núcleos secundarios, misma imagen (864); ver `docs/PARCHE_864_VIDEO_HILOS.md`.  <!-- SOMA_864_VIDEO_HILOS -->
El VP9 en varios núcleos: por columnas de tiles y con el filtro en paralelo, misma imagen (865); ver `docs/PARCHE_865_VP9_HILOS.md`.  <!-- SOMA_865_VP9_HILOS -->
El VP9 con SSE2, SSSE3 y AVX2 (intrínsecos de libvpx, sin ensamblador), misma imagen (866); ver `docs/PARCHE_866_VP9_SIMD.md`.  <!-- SOMA_866_VP9_SIMD -->
Los hilos de cálculo pueden usar memoria nueva: el núcleo 0 les sirve las páginas bajo demanda (867); ver `docs/PARCHE_867_HILOS_MEMORIA.md`.  <!-- SOMA_867_HILOS_MEMORIA -->
Escribir mucho en el pendrive del sistema ya no para el escritorio: la espera del USB cede la CPU (868); ver `docs/PARCHE_868_USB_FLUIDO.md`.  <!-- SOMA_868_USB_FLUIDO -->
Grabar la pantalla y exportar vídeo en varios núcleos: el H.264 en cortes que se codifican a la vez (869); ver `docs/PARCHE_869_GRABAR_NUCLEOS.md`.  <!-- SOMA_869_GRABAR_NUCLEOS -->
Componer el montaje en todos los núcleos (idéntico píxel a píxel), y las páginas de los hilos servidas al momento (870); ver `docs/PARCHE_870_MONTAJE_NUCLEOS.md`.  <!-- SOMA_870_MONTAJE_NUCLEOS -->
El navegador en su propio núcleo: sus llamadas al sistema las hace por él el núcleo 0, que queda para el escritorio (871); ver `docs/PARCHE_871_NUCLEO_PROPIO.md`.  <!-- SOMA_871_NUCLEO_PROPIO -->
El vídeo en su propio núcleo, con las esperas de sus hilos contestadas allí mismo (872); ver `docs/PARCHE_872_VIDEO_NUCLEO.md`.  <!-- SOMA_872_VIDEO_NUCLEO -->
La IA, la voz y JavaScript en su propio núcleo (873); ver `docs/PARCHE_873_IA_NUCLEO.md`.  <!-- SOMA_873_IA_NUCLEO -->
Python en su propio núcleo: con un programa acaparando la CPU, el escritorio despierta como mucho 2 ms tarde (874); ver `docs/PARCHE_874_PYTHON_NUCLEO.md`.  <!-- SOMA_874_PYTHON_NUCLEO -->
Los hilos de cálculo empiezan con los registros SIMD limpios: ya no ven los de otro proceso (875); ver `docs/PARCHE_875_SIMD_LIMPIO.md`.  <!-- SOMA_875_SIMD_LIMPIO -->
Los marcos de la reserva alta se ponen a cero antes de entrar en las tablas del proceso (876); ver `docs/PARCHE_876_MARCO_LIMPIO.md`.  <!-- SOMA_876_MARCO_LIMPIO -->
El núcleo lee una sola vez lo que escriben los procesos aislados antes de validarlo (877); ver `docs/PARCHE_877_LECTURA_UNICA.md`.  <!-- SOMA_877_LECTURA_UNICA -->
Quitar una página a un proceso vacía la TLB de los núcleos donde corren sus hilos (878); ver `docs/PARCHE_878_TLB_PROCESO.md`.  <!-- SOMA_878_TLB_PROCESO -->
La bandeja de eventos USB es de 256 y la base de FS del núcleo 0 queda bien anotada (879); ver `docs/PARCHE_879_ESTABILIDAD.md`.  <!-- SOMA_879_ESTABILIDAD -->
La CI prueba el núcleo propio con 4 núcleos, `make sbx-check-np` (880); ver `docs/PARCHE_880_CI_NUCLEOS.md`.  <!-- SOMA_880_CI_NUCLEOS -->
`cpu-matrix` y `prueba_nucleos_862` ya no fallan por tener la máquina cargada (881); ver `docs/PARCHE_881_PRUEBAS_ROBUSTAS.md`.  <!-- SOMA_881_PRUEBAS_ROBUSTAS -->
Escribir en el disco del sistema ya no para el escritorio: los drivers y el VFS ceden la CPU (882); ver `docs/PARCHE_882_DISCO_FLUIDO.md`.  <!-- SOMA_882_DISCO_FLUIDO -->
El núcleo propio respeta el filtro de llamadas del proceso (883); ver `docs/PARCHE_883_NP_FILTRO.md`.  <!-- SOMA_883_NP_LOCAL -->
Los juegos de Neo Geo en .zip se reconocen por todos sus archivos (884); ver `docs/PARCHE_884_NEOGEO_ZIP.md`.  <!-- SOMA_884_NEOGEO_ZIP -->
La Neo Geo reduce los sprites con la tabla de la placa, tiene modo sombra y admite cartuchos de hasta 174 MiB, el máximo de la máquina (1400); ver `docs/PARCHE_1400_NEOGEO_VIDEO.md`.  <!-- SOMA_1400_NEOGEO_VIDEO -->
`megadrive inspector` mide lo que un juego de Neo Geo gasta de la consola (1401); ver `docs/PARCHE_1401_NEOGEO_INSPECTOR.md`.  <!-- SOMA_1401_NEOGEO_INSPECTOR -->
La Neo Geo trae una BIOS propia de SOMA, que se usa si no tienes la tuya (1402); ver `docs/PARCHE_1402_NEOGEO_BIOS.md`.  <!-- SOMA_1402_NEOGEO_BIOS -->
Los cartuchos de Neo Geo de 174 MiB también se juegan desde un `.zip` (1403); ver `docs/PARCHE_1403_NEOGEO_MONTON.md`.  <!-- SOMA_1403_NEOGEO_MONTON -->
Guardar o pausar un juego a pantalla completa ya no congela SOMA (1404); ver `docs/PARCHE_1404_COMPLETA_TURNO.md`.  <!-- SOMA_1404_COMPLETA_TURNO -->
Los `.zip` de Neo Geo se montan como en la placa de cada juego (1405); ver `docs/PARCHE_1405_NEOGEO_ZIP.md`.  <!-- SOMA_1405_NEOGEO_ZIP -->
La Neo Geo imita los chips propios de los cartuchos: NEO-SMA, NEO-PVC, NEO-CMC y otros (1406); ver `docs/PARCHE_1406_NEOGEO_CHIPS.md`.  <!-- SOMA_1406_NEOGEO_CHIPS -->
SOMA lleva un ensamblador propio para crear juegos de Neo Geo (1407); se explica en `docs/NEOGEO_ENSAMBLADOR.md`.  <!-- SOMA_1407_NEOGEO_ENSAMBLADOR -->
Para empezar un juego propio de Neo Geo, `megadrive neogeo nuevo <nombre>`, y para montarlo y jugarlo, `megadrive neogeo juega <nombre>` (1408).  <!-- SOMA_1408_NEOGEO_PROYECTO -->
El código de esos juegos se escribe en NeoScript, parecido a Python, o en ensamblador; NeoScript se explica en `docs/NEOSCRIPT.md` (1409).  <!-- SOMA_1409_NEOSCRIPT -->
Los juegos de plataformas y de naves se hacen sin programar, con archivos de texto, PNG y WAV: `docs/NEOGEO_JUEGO.md` (1410).  <!-- SOMA_1410_NEOGEO_MOTOR -->
La aplicación «Crear juegos» reúne el proyecto, los editores y el juego en marcha, que se cambia sin pararlo: `docs/NEOGEO_ESTUDIO.md` (1411).  <!-- SOMA_1411_NEOGEO_ESTUDIO -->
Los niveles se pintan con el ratón o el mando, con aviso de lo que la consola no puede pintar (1412).  <!-- SOMA_1412_NEOGEO_NIVELES -->
Los personajes se dibujan y se animan dentro de la ventana, con los colores que tiene la consola (1413).  <!-- SOMA_1413_NEOGEO_DIBUJO -->
La música, los efectos y los instrumentos se componen dentro de la ventana y se oyen en el chip de la consola (1414).  <!-- SOMA_1414_NEOGEO_MUSICA -->
El motor lleva la partida entera: dos jugadores, menú, escenas, idiomas, récords y tarjeta de memoria (1415).  <!-- SOMA_1415_NEOGEO_PARTIDA -->
Las escenas, los textos en cada idioma y los créditos se hacen también en la ventana (1416).  <!-- SOMA_1416_NEOGEO_HISTORIA -->
SOMA juega solo cada nivel para ver si se puede pasar, y guarda la partida (1417).  <!-- SOMA_1417_NEOGEO_PRUEBAS -->
Un ayudante hace los cambios que le pidas, uno a uno o por pasos, y te los enseña antes (1418).  <!-- SOMA_1418_NEOGEO_IA -->
- **El juego por dentro** (1419): lo que tarda cada parte del programa, las variables en vivo y paradas en el código.  <!-- SOMA_1419_NEOGEO_DEPURADOR -->
- **El faro dormido** (1420): un juego de Neo Geo terminado, para jugarlo y ver cómo está hecho, y la lista de comprobación del cartucho.  <!-- SOMA_1420_NEOGEO_AVENTURA -->
- **ROM de calibración** (1421): mide la consola y la compara con SOMA. El Deconstructor abre también los `.neo` de MAME.  <!-- SOMA_1421_NEOGEO_CALIBRA -->
- **El cielo y el agua** (1422): efectos línea a línea en los niveles, copias del proyecto y un paso a paso.  <!-- SOMA_1422_NEOGEO_LINEAS -->
- **Lucha y puzle** (1423): dos plantillas más para hacer juegos de Neo Geo, las dos en NeoScript.  <!-- SOMA_1423_NEOGEO_GENEROS -->
- **Motor más rápido** (1424): un tercio menos de procesador en los juegos de Neo Geo, y tildes en los textos de NeoScript.  <!-- SOMA_1424_NEOGEO_RAPIDO -->
- **Cajas por dibujo** (1425): en los juegos de Neo Geo, cada dibujo de una animación lleva sus cajas de cuerpo y de golpe, y los personajes pueden tener más de 15 colores.  <!-- SOMA_1425_NEOGEO_CAJAS -->
- **Paso a paso** (1426): los juegos de Neo Geo se depuran línea a línea, con variables vigiladas y un visor de sprites, paletas y capa fija.  <!-- SOMA_1426_NEOGEO_PASOS -->
- **Zonas** (1427): en los niveles de Neo Geo se marcan sitios en los que, al entrar el jugador, pasa algo, sin programar.  <!-- SOMA_1427_NEOGEO_ZONAS -->
- **Lucha con los editores** (1428): en la plantilla de lucha de Neo Geo, los golpes y las cajas de los luchadores se editan sobre sus dibujos.  <!-- SOMA_1428_NEOGEO_LUCHA -->
- **Depurar desde la Terminal** (1429): `megadrive neogeo depura` maneja el depurador del estudio de Neo Geo.  <!-- SOMA_1429_NEOGEO_ORDENES -->
- **Comparar versiones** (1430): dos versiones de un juego de Neo Geo, jugadas a la vez con las mismas partidas.  <!-- SOMA_1430_NEOGEO_COMPARA -->
- **Música de un MIDI** (1431): los juegos de Neo Geo traen canciones de archivos `.mid`, repartidas entre los canales de la consola.  <!-- SOMA_1431_NEOGEO_MIDI -->
- **Suelo en perspectiva** (1432): los niveles de Neo Geo pueden tener un suelo en el que cada línea se mueve a su velocidad.  <!-- SOMA_1432_NEOGEO_SUELO -->
- **El Deconstructor y las direcciones cortas** (1433): `jsr ($0400).w` sale con su etiqueta, y su código, como instrucciones.    <!-- SOMA_1433_DECO_CORTOS -->
- **Abrir juegos desmontados** (1434): los de Neo Geo que saca el Deconstructor se juegan, se miran por dentro y se cambian en «Crear juegos».  <!-- SOMA_1434_NEOGEO_DESMONTADO -->
- **Teclas de función del estudio** (1435): una pulsación corta de F9 ya no se pierde.  <!-- SOMA_1435_NEOGEO_TECLAS -->
- **Encoger sprites** (1436): los personajes de un juego de Neo Geo pueden ir encogidos, crecer, latir y encogerse al morir.  <!-- SOMA_1436_NEOGEO_ENCOGE -->
- **Editor de golpes** (1437): los golpes de un juego de lucha de Neo Geo se hacen y se prueban en el estudio, sin programar.  <!-- SOMA_1437_NEOGEO_GOLPES -->
- **Rampas y capa de delante** (1438): los niveles de Neo Geo tienen cuestas y casillas que tapan a los personajes.  <!-- SOMA_1438_NEOGEO_CAPAS -->
- **Buscar y cambiar nombres** (1439): en un juego de Neo Geo, F12 lleva a donde se hace algo y F2 le cambia el nombre en todo el programa.  <!-- SOMA_1439_NEOGEO_BUSCA -->
- **Sugerencias al escribir** (1440): el editor de los juegos de Neo Geo propone las funciones y explica lo que hacen.  <!-- SOMA_1440_NEOGEO_SUGIERE -->
- **Músicas y voces grabadas** (1441): un WAV entero como música o como efecto en los juegos de Neo Geo.  <!-- SOMA_1441_NEOGEO_GRABA -->
- **Sonidos en las animaciones** (1442): pisadas, aleteos y golpes en el dibujo en que tocan.  <!-- SOMA_1442_NEOGEO_PISADAS -->
- **Editor del marcador** (1443): los puntos, las vidas y la energía, donde y como se quiera.  <!-- SOMA_1443_NEOGEO_MARCADOR -->
- **La gráfica, a la vista**: `pantalla grafica` cuenta cómo la deja el firmware, sin escribir en ella; primer paso del [plan del escritorio y la gráfica](docs/GRAFICA_PLAN.md) ([1600](docs/PARCHE_1600_GPU_SONDA.md)). <!-- SOMA_1600_GPU_SONDA -->
- **El escritorio se mide solo**: `escritorio banco` pasa siete escenas fijas y deja en un archivo fotogramas por segundo, vatios y memoria, para comparar antes y después de cada cambio ([1601](docs/PARCHE_1601_BANCO.md)). <!-- SOMA_1601_BANCO -->
- **Cambio de búfer**: la pantalla admite controladores con capacidades; el primero, para la tarjeta de QEMU, vuelca cada cuadro en una memoria que no se ve y lo enseña entero. `pantalla controlador` dice qué sabe hacer la pantalla ([1602](docs/PARCHE_1602_CAMBIO_BUFER.md)). <!-- SOMA_1602_CAMBIO_BUFER -->
- **Controlador de pantalla propio**: con virtio-gpu, SOMA pone el modo y la memoria de la pantalla y envía solo las zonas que cambian; arranca en una máquina virtual sin tarjeta VGA ([1603](docs/PARCHE_1603_VIRTIO_GPU.md)). <!-- SOMA_1603_VIRTIO_GPU -->
- **Puntero por hardware**: si el controlador de la pantalla sabe, el puntero lo pinta él y moverlo no toca la pantalla; hoy lo hace el de virtio-gpu ([1604](docs/PARCHE_1604_PUNTERO.md)). <!-- SOMA_1604_PUNTERO -->
- **Transparencia sin gasto en reposo**: con ventanas translúcidas y todo quieto, el escritorio ya no recompone la pantalla entera para mover el orbe de la barra ([1605](docs/PARCHE_1605_LATIDO_TRANSLUCIDO.md)). <!-- SOMA_1605_LATIDO_TRANSLUCIDO -->
- **Arrastrar es componer**: al mover una ventana, lo de detrás se pinta una vez y se guarda, en vez de repintar el escritorio en cada movimiento ([1606](docs/PARCHE_1606_CAPA_ARRASTRE.md)). <!-- SOMA_1606_CAPA_ARRASTRE -->
- **La barra, por franjas**: resaltar un icono, enseñar un rótulo o esconder una solapa recompone solo la barra, también con ventanas translúcidas ([1607](docs/PARCHE_1607_RITMO.md)). <!-- SOMA_1607_RITMO -->
- **Medir en el equipo de verdad, con una orden**: `escritorio banco compara` mide el escritorio antes y después, lee la gráfica y deja los informes en el pendrive ([1608](docs/PARCHE_1608_INFORMES.md)). <!-- SOMA_1608_INFORMES -->
- **Sin cable de red no hay tirones**: enviar por una tarjeta sin enlace ya no para el sistema ([1609](docs/PARCHE_1609_SIN_CABLE.md)). <!-- SOMA_1609_SIN_CABLE -->
- **Arrastrar sin escalones**: al mover una ventana, la imagen se copia cuando el panel no pasa por ella ([1610](docs/PARCHE_1610_ARRASTRE_LISO.md)). <!-- SOMA_1610_ARRASTRE_LISO -->
- **Las medidas del T480s**: qué gasta el escritorio en cada escena y cómo deja la gráfica el firmware ([medidas](docs/GRAFICA_T480S.md)) ([1611](docs/PARCHE_1611_BANCO_PORTATIL.md)). <!-- SOMA_1611_BANCO_PORTATIL -->
- **La comprobación de la rueda**, sin la falsa alarma de la charla de Neo Geo ([1612](docs/PARCHE_1612_RUEDA_CHARLA.md)). <!-- SOMA_1612_RUEDA_CHARLA -->
- **Pasear el puntero no gasta**: una ventana solo se repinta si algo cambia bajo el ratón ([1613](docs/PARCHE_1613_RATON_QUIETO.md)). <!-- SOMA_1613_RATON_QUIETO -->
- **Imagen sin cortes con la gráfica Intel**: cada fotograma se enseña entero en el refresco del panel (apagado hasta probarlo: `pantalla cambio prueba`) ([1614](docs/PARCHE_1614_INTEL_CAMBIO.md)). <!-- SOMA_1614_INTEL_CAMBIO -->
- **La Terminal, quieta con el ratón encima**: solo se repinta si cambia lo que se resalta ([1615](docs/PARCHE_1615_TERMINAL_QUIETA.md)). <!-- SOMA_1615_TERMINAL_QUIETA -->
- **Puntero por hardware en la Intel** (apagado hasta probarlo: `pantalla puntero on`) ([1616](docs/PARCHE_1616_INTEL_PUNTERO.md)). <!-- SOMA_1616_INTEL_PUNTERO -->
- **Vídeo y juegos estirados por la gráfica** a pantalla completa (apagado hasta probarlo: `pantalla plano on`) ([1617](docs/PARCHE_1617_INTEL_PLANO.md)). <!-- SOMA_1617_INTEL_PLANO -->
- **Jugar gasta menos**: con el cambio de imagen en la gráfica, la partida duerme hasta el refresco ([1618](docs/PARCHE_1618_SIN_GIRAR.md)). <!-- SOMA_1618_SIN_GIRAR -->
- **Probar la gráfica con una orden**: `escritorio banco intel` ([1619](docs/PARCHE_1619_BANCO_INTEL.md)). <!-- SOMA_1619_BANCO_INTEL -->
- **Primer contacto con los motores de la gráfica Intel**: `pantalla motor` ([1620](docs/PARCHE_1620_INTEL_MOTOR.md)). <!-- SOMA_1620_INTEL_MOTOR -->
- **Cambio de búfer sin copias de más** ([1621](docs/PARCHE_1621_TRES_MEMORIAS.md)). <!-- SOMA_1621_TRES_MEMORIAS -->
- **La gráfica Intel del T480s, de serie**: sin cortes, puntero por hardware y vídeo y juegos estirados por ella ([1622](docs/PARCHE_1622_INTEL_DE_SERIE.md)). <!-- SOMA_1622_INTEL_DE_SERIE -->
- **Programas propios en los núcleos de la gráfica Intel**, comprobados contra el procesador ([1623](docs/PARCHE_1623_INTEL_CALCULO.md)). <!-- SOMA_1623_INTEL_CALCULO -->
- **El filtro CRT, por la gráfica**: `pantalla filtro on` ([1624](docs/PARCHE_1624_FILTRO_GRAFICA.md)). <!-- SOMA_1624_FILTRO_GRAFICA -->
- **Los colores del vídeo a pantalla completa, por la gráfica** ([1625](docs/PARCHE_1625_VIDEO_GRAFICA.md)). <!-- SOMA_1625_VIDEO_GRAFICA -->
- **Modelado 3D más rápido**: la vista se pinta en varios núcleos ([1626](docs/PARCHE_1626_MODELADO_RAPIDO.md)). <!-- SOMA_1626_MODELADO_RAPIDO -->
- **Preguntar al panel si sabe refrescarse solo**: `pantalla panel` ([1627](docs/PARCHE_1627_INTEL_PANEL.md)). <!-- SOMA_1627_INTEL_PANEL -->
- **40 MiB menos al arrancar**: las tablas grandes de las aplicaciones solo ocupan memoria cuando se usan ([1628](docs/PARCHE_1628_BSS_PEREZOSO.md)). <!-- SOMA_1628_BSS_PEREZOSO -->
- **La red devuelve su memoria**: hasta 54 MiB después de navegar ([1629](docs/PARCHE_1629_ANILLOS.md)). <!-- SOMA_1629_ANILLOS -->
- **El núcleo pesa 4,4 MiB menos**: las consolas, el Deconstructor, SOMA PC y SOMA Mac van en `programas.mod` ([1630](docs/PARCHE_1630_MAQUINAS_MODULO.md)). <!-- SOMA_1630_MAQUINAS_MODULO -->
- **El informe de arranque**, completo y con lo privado tapado ([1631](docs/PARCHE_1631_INFORME.md)). <!-- SOMA_1631_INFORME -->
- **La caja negra**: tras un cuelgue, el arranque siguiente recupera el registro del anterior ([1632](docs/PARCHE_1632_CAJA_NEGRA.md)). <!-- SOMA_1632_CAJA_NEGRA -->
- **Diagnóstico del arranque**: en el menú, y solo cuando el arranque anterior no llegó al escritorio ([1633](docs/PARCHE_1633_DIAGNOSTICO.md)). <!-- SOMA_1633_DIAGNOSTICO -->
- **Un código QR en la pantalla de pánico** abre el aviso en GitHub ya escrito ([1634](docs/PARCHE_1634_QR_PANICO.md)). <!-- SOMA_1634_QR_PANICO -->
- **Las mezclas del escritorio, de ocho en ocho puntos**: ventanas translúcidas, sombras, fundidos y texto con AVX2 o SSE2, idénticos punto por punto ([1635](docs/PARCHE_1635_DIBUJO_SIMD.md)). <!-- SOMA_1635_DIBUJO_SIMD -->
- **La transparencia, a la medida de la ventana**: sus dos capas ya no ocupan la pantalla entera (16 MiB) ([1636](docs/PARCHE_1636_CAPAS_JUSTAS.md)). <!-- SOMA_1636_CAPAS_JUSTAS -->
- **Los bloques grandes, aparte y con páginas de 2 MiB**: la memoria de ventanas y fotos vuelve al sistema al soltarla ([1637](docs/PARCHE_1637_BLOQUES_GRANDES.md)). <!-- SOMA_1637_BLOQUES_GRANDES -->
- **Las fotos se abren en la mitad de tiempo**: JPEG y PNG con SSE2, y un descompresor más rápido para zip y páginas ([1638](docs/PARCHE_1638_FOTOS_SIMD.md)). <!-- SOMA_1638_FOTOS_SIMD -->
- **Cifrar cuesta menos**: VPN con AVX2, y TLS y SSH con las instrucciones AES ([1639](docs/PARCHE_1639_CIFRADO_AGIL.md)). <!-- SOMA_1639_CIFRADO_AGIL -->
- **El USB avisa**: con teclado y ratón USB, de 574 despertares por segundo en reposo a 37 ([1640](docs/PARCHE_1640_USB_AVISA.md)). <!-- SOMA_1640_USB_AVISA -->
- **Los discos avisan**: con NVMe y SATA el procesador descansa mientras el disco trabaja ([1641](docs/PARCHE_1641_DISCO_AVISA.md)). <!-- SOMA_1641_DISCO_AVISA -->
- **Ahorro a prueba**: `ahorro mide` compara en el T480s seis mejoras de consumo, apagadas de serie ([1642](docs/PARCHE_1642_AHORRO_A_PRUEBA.md)). <!-- SOMA_1642_AHORRO_A_PRUEBA -->
- **Arranque sin UEFI**: el mismo pendrive arranca también en equipos con BIOS antigua ([1643](docs/PARCHE_1643_BIOS_ANTIGUA.md)). <!-- SOMA_1643_BIOS_ANTIGUA -->
- **Banco del dictado**: mide aciertos y tiempos del reconocimiento de voz; en el portátil, `voz mide` ([1644](docs/PARCHE_1644_BANCO_DICTADO.md)). <!-- SOMA_1644_BANCO_DICTADO -->
- **Dictado más ágil**: 414 MiB menos que tocar al cargar el modelo y cuentas de cuatro en cuatro, con el mismo texto ([1645](docs/PARCHE_1645_RECONOCER_AGIL.md)). <!-- SOMA_1645_RECONOCER_AGIL -->
- **Dictado fiel**: los dictados de más de 30 s se parten en las pausas y ya no pierden frases ([1646](docs/PARCHE_1646_DICTADO_FIEL.md)). <!-- SOMA_1646_DICTADO_FIEL -->
- **Dictado adelantado**: el modelo se carga mientras se mantiene Alt, no al soltarla ([1647](docs/PARCHE_1647_DICTADO_ADELANTADO.md)). <!-- SOMA_1647_DICTADO_ADELANTADO -->
- **El dictado empieza en la pausa**: callar un momento antes de soltar Alt deja el texto hecho ([1648](docs/PARCHE_1648_DICTADO_PAUSA.md)). <!-- SOMA_1648_DICTADO_PAUSA -->
- **Texto en vivo**: mientras se dicta se ve lo que SOMA va entendiendo ([1649](docs/PARCHE_1649_TEXTO_VIVO.md)). <!-- SOMA_1649_TEXTO_VIVO -->
- **Micrófono sin huecos**: un atasco del sistema ya no se come trozos de lo que se graba, y `voz mide` dice cómo llegó la voz ([1650](docs/PARCHE_1650_MICRO_SIN_HUECOS.md)). <!-- SOMA_1650_MICRO_SIN_HUECOS -->
- **Dictado largo sobre la marcha** (apagado): `soma.dictado_escribe=on` escribe cada trozo sin esperar a soltar Alt ([1651](docs/PARCHE_1651_ESCRIBE_ANTES.md)). <!-- SOMA_1651_ESCRIBE_ANTES -->
Los emuladores vuelcan sin desgarro: el volcado espera al barrido de la pantalla (885); ver `docs/PARCHE_885_SIN_DESGARRO.md`.  <!-- SOMA_885_SIN_DESGARRO -->
Se graba a 60 fps mientras se juega, codificando fuera del núcleo 0 (886); ver `docs/PARCHE_886_GRABAR_60.md`.  <!-- SOMA_886_GRABAR_60 -->
El Deconstructor saca toda la música de la Mega Drive con una prueba de sonido automática (887); ver `docs/PARCHE_887_DECO_MUSICA.md`.  <!-- SOMA_887_DECO_MUSICA -->
El portátil ya no olvida la configuración si un archivo se pide antes de tener el disco (888); ver `docs/PARCHE_888_DISCO_TARDE.md`.  <!-- SOMA_888_DISCO_TARDE -->
El Deconstructor saca los gráficos comprimidos de la Mega Drive (Nemesis y Kosinski), editables (889); ver `docs/PARCHE_889_DECO_MD_COMPRIMIDOS.md`.  <!-- SOMA_889_DECO_MD_COMPRIMIDOS -->
Medir lo que cuesta leer del pendrive: `planificador lectura` (como «Buscar ROM») y `planificador usb cuentas` (890); ver `docs/PARCHE_890_MEDIR_LECTURA.md`.  <!-- SOMA_890_MEDIR_LECTURA -->
El cerrojo pasa el turno al que espera: el escritorio no se queda esperando a la búsqueda de ROM (891); ver `docs/PARCHE_891_CERROJO_TURNO.md`.  <!-- SOMA_891_CERROJO_TURNO -->
exFAT lee las carpetas a bloques de 32 KiB y las guarda en memoria: buscar ROM, de 5.705 órdenes USB por ROM a 1 (892); ver `docs/PARCHE_892_EXFAT_BLOQUES.md`.  <!-- SOMA_892_EXFAT_BLOQUES -->
Buscar un nombre en una carpeta grande ya no la recorre: un índice por carpeta; 3.000 ROM en 2,5 s (893); ver `docs/PARCHE_893_EXFAT_INDICE.md`.  <!-- SOMA_893_EXFAT_INDICE -->
La búsqueda de ROM la publica un solo hilo (antes, con Consolas abierta y la Terminal, podía caer); 15.000 ROM en 16,5 s (894); ver `docs/PARCHE_894_BUSQUEDA_UNA.md`.  <!-- SOMA_894_BUSQUEDA_UNA -->
La lista de juegos de Consolas llega a 32.000 ROM, sin frenar el escritorio al juntarla (895); ver `docs/PARCHE_895_LISTA_32000.md`.  <!-- SOMA_895_LISTA_32000 -->
El Deconstructor rastrea de dónde de la ROM sale cada byte que llega a la pantalla (896); ver `docs/PARCHE_896_DECO_ORIGEN.md`.  <!-- SOMA_896_DECO_ORIGEN -->
Los vídeos grabados de la pantalla se reproducen enteros (897); ver `docs/PARCHE_897_VIDEO_ENTERO.md`.  <!-- SOMA_897_VIDEO_ENTERO -->
El Deconstructor lee la compresión propia de cada juego con el código del juego (898); ver `docs/PARCHE_898_DECO_TABLAS.md`.  <!-- SOMA_898_DECO_TABLAS -->
Gráficos en SLZ: el Deconstructor los reconoce y los vuelve a comprimir (899); ver `docs/PARCHE_899_DECO_SLZ.md`.  <!-- SOMA_899_DECO_SLZ -->
Una hoja por personaje con todos sus cuadros (900); ver `docs/PARCHE_900_DECO_PERSONAJES.md`.  <!-- SOMA_900_DECO_PERSONAJES -->
El mod como parche IPS, para compartirlo sin la ROM (901); ver `docs/PARCHE_901_DECO_IPS.md`.  <!-- SOMA_901_DECO_IPS -->
Prueba de sonido con controladores que piden la canción por su dirección (902); ver `docs/PARCHE_902_DECO_SONIDO_RUTINA.md`.  <!-- SOMA_902_DECO_SONIDO_RUTINA -->
`megadrive medir` cuenta el volcado: desgarros, cuadros repetidos y perdidos y el escalado (903); ver `docs/PARCHE_903_MEDIR_VOLCADO.md`.  <!-- SOMA_903_MEDIR_VOLCADO -->
El barrido de la pantalla se busca aunque PIPECONF no marque ninguna tubería, y `pantalla barrido` vuelca los registros (904); ver `docs/PARCHE_904_LEER_BARRIDO.md`.  <!-- SOMA_904_LEER_BARRIDO -->
Un cuadro de la consola por cada retrazado de la pantalla (905); ver `docs/PARCHE_905_ATAR_RETRAZADO.md`.  <!-- SOMA_905_ATAR_RETRAZADO -->
32X: ROMs sin «SEGA 32X», el sonido PWM sin saturar y `emulacion.txt` (906); ver `docs/PARCHE_906_32X_JUEGOS.md`.  <!-- SOMA_906_32X_JUEGOS -->
El Deconstructor usa tus partidas: salen las fases a las que llegaste (907); ver `docs/PARCHE_907_DECO_RECORRIDO.md`.  <!-- SOMA_907_DECO_RECORRIDO -->
El móvil por USB: el anclaje se detecta sin desenchufar y usb0 no se queda «sin conexión» (908, issues #5 y #6); ver `docs/PARCHE_908_ISSUES.md`.  <!-- SOMA_908_ISSUES -->
La barra junta las ventanas de la misma aplicación y enseña una vista previa (909); ver `docs/PARCHE_909_BARRA_GRUPOS.md`.  <!-- SOMA_909_BARRA_GRUPOS -->
Desplazar con un dedo en la pantalla táctil, como en un iPad, también a los lados y con inercia (910); ver `docs/PARCHE_910_TACTIL_DESLIZA.md`.  <!-- SOMA_910_TACTIL_DESLIZA -->
aplicarparches.py decide por el contenido de cada parche (`git patch-id`) y guarda los `.patch` tratados en vez de borrarlos (911); ver `docs/PARCHE_911_APLICAR_CONTENIDO.md`.  <!-- SOMA_911_APLICAR_CONTENIDO -->
Las pruebas que fallaban a ratos con la máquina cargada: fault-check repite lo de reloj y test_vplay_252 va de una en una (912); ver `docs/PARCHE_912_PRUEBAS_QUIETAS.md`.  <!-- SOMA_912_PRUEBAS_QUIETAS -->
Agrupar y vista previa de la barra, atar al retrazado y el recorrido de Consolas se guardan al reiniciar (913); ver `docs/PARCHE_913_CONF_GUARDA.md`.  <!-- SOMA_913_CONF_GUARDA -->
megadrive medir ya no marca tirones que no se ven: con el barrido, lo que se ve son los retrazados (914); ver `docs/PARCHE_914_MEDIR_VISTOS.md`.  <!-- SOMA_914_MEDIR_VISTOS -->
Las partidas del recorrido del Deconstructor solo de los 3 últimos juegos: ya no llenan la memoria de archivos (915); ver `docs/PARCHE_915_RECORRIDO_TOPE.md`.  <!-- SOMA_915_RECORRIDO_TOPE -->
Las funciones del framebuffer que no pintan, una vez para todas las pruebas del anfitrión (916); ver `docs/PARCHE_916_STUBS_FB.md`.  <!-- SOMA_916_STUBS_FB -->
Ninguna partida guardada puede tocar un puntero ni colgar la consola: barrido de las 21 consolas y cinco arreglos (917); ver `docs/PARCHE_917_PARTIDAS_SEGURAS.md`.  <!-- SOMA_917_PARTIDAS_SEGURAS -->
Qué se prueba al azar de lo que llega de fuera: el mapa, y los dos huecos cerrados (918); ver `docs/PARCHE_918_FUZZ_COBERTURA.md`.  <!-- SOMA_918_FUZZ_COBERTURA -->
Las pruebas rápidas ya no recompilan los emuladores en cada prueba: un objeto por fuente, compartido (919); ver `docs/PARCHE_919_OBJETOS.md`.  <!-- SOMA_919_OBJETOS -->
Más datos del 32X en emulacion.txt: el PWM que escribe el juego, el sonido que sale y cómo se mezcla la imagen (920); ver `docs/PARCHE_920_32X_DATOS.md`.  <!-- SOMA_920_32X_DATOS -->
La barra, en tres piezas flotantes: el botón de SOMA en la esquina, un dock centrado con lo abierto y el estado a la derecha (921); ver `docs/PARCHE_921_BARRA_FLOTANTE.md`.  <!-- SOMA_921_BARRA_FLOTANTE -->
Sonido en los juegos de 32X con el controlador estándar de Sega: el Z80 ya ve el cartucho y los registros del 32X (922); ver `docs/PARCHE_922_Z80_VENTANA.md`.  <!-- SOMA_922_Z80_VENTANA -->
El logo de SOMA desde que acaba la BIOS hasta el escritorio; el menú de GRUB, con la tecla m (923); ver `docs/PARCHE_923_SPLASH.md`.  <!-- SOMA_923_SPLASH -->
Más ventanas de una aplicación desde los docks: «Nueva» en la vista previa de arriba y un segundo clic en el de abajo (924); ver `docs/PARCHE_924_INSTANCIAS.md`.  <!-- SOMA_924_INSTANCIAS -->
El panel de SOMA empieza con «Hola. ¿Qué quieres hacer?» (sin repetir el botón de la barra) (925); ver `docs/PARCHE_925_PANEL_SALUDO.md`.  <!-- SOMA_925_PANEL_SALUDO -->
Un solo cuadro de abrir y guardar, navegable, para todas las aplicaciones (926); ver `docs/PARCHE_926_SELECTOR.md`.  <!-- SOMA_926_SELECTOR -->
La barra y los iconos siguen el tema claro (sin franja negra; la cámara se ve) (927); ver `docs/PARCHE_927_TEMA_BARRA.md`.  <!-- SOMA_927_TEMA_BARRA -->
La rueda y el deslizar con el dedo, en el mismo sentido que el navegador en todas las aplicaciones (928); ver `docs/PARCHE_928_RUEDA_UNICA.md`.  <!-- SOMA_928_RUEDA_UNICA -->
Del logo de arranque a la bienvenida, la contraseña o el escritorio, con un fundido (929); ver `docs/PARCHE_929_TRANSICION.md`.  <!-- SOMA_929_TRANSICION -->
La Grabadora abre y guarda con el cuadro común, y el cuadro de abrir y guardar se puede mover (930); ver `docs/PARCHE_930_GRABADORA.md`.  <!-- SOMA_930_GRABADORA -->
Consolas a pantalla completa de verdad: solo el juego, con F11, un botón o doble clic (931); ver `docs/PARCHE_931_CONSOLAS_COMPLETA.md`.  <!-- SOMA_931_CONSOLAS_COMPLETA -->
Recientes en el cuadro de abrir y guardar: lo último abierto o guardado, en cualquier aplicación (932); ver `docs/PARCHE_932_RECIENTES.md`.  <!-- SOMA_932_RECIENTES -->
github_check ya no recompila todo en cada ejecución: de ~40 min a unos pocos sin cambios (933); ver `docs/PARCHE_933_COPIAS_QUIETAS.md`.  <!-- SOMA_933_COPIAS_QUIETAS -->
Comentarios en el Procesador de textos, como en Word (934); ver `docs/PARCHE_934_COMENTARIOS.md`.  <!-- SOMA_934_COMENTARIOS -->
Los comentarios también en ODT, como LibreOffice (935); ver `docs/PARCHE_935_ODT_COMENTARIOS.md`.  <!-- SOMA_935_ODT_COMENTARIOS -->
El Procesador de textos tiene control de cambios, como Word y LibreOffice, y van y vienen en DOCX y ODT (1060); ver `docs/PARCHE_1060_CAMBIOS.md`.  <!-- SOMA_1060_CAMBIOS -->
El Procesador de textos compara dos versiones de un documento y enseña lo que propone la IA como cambios que se aceptan uno a uno (1061); ver `docs/PARCHE_1061_COMPARA.md`.  <!-- SOMA_1061_COMPARA -->
Empieza el Observatorio, que escucha lo que se emite alrededor por Wi-Fi y Bluetooth sin conectarse a nada: este parche trae su núcleo de cálculo (1062); ver `docs/PARCHE_1062_OBS_NUCLEO.md` y `docs/OBSERVATORIO.md`.  <!-- SOMA_1062_OBS_NUCLEO -->
La Wi-Fi Intel barre en pasivo para el Observatorio, sin conectarse a ninguna red (1063); ver `docs/PARCHE_1063_OBS_WIFI.md`.  <!-- SOMA_1063_OBS_WIFI -->
El Bluetooth explora en pasivo para el Observatorio, sin emparejarse con nada (1064); ver `docs/PARCHE_1064_OBS_BLUETOOTH.md`.  <!-- SOMA_1064_OBS_BLUETOOTH -->
El Observatorio es ya una aplicación: radar, emisores, canales, diario y escenas, con nombres que pone la persona (1065); ver `docs/PARCHE_1065_OBS_APP.md`.  <!-- SOMA_1065_OBS_APP -->
El Observatorio reconoce a los emisores por el nombre que anuncian y los sitúa con un recorrido por la casa (1066); ver `docs/PARCHE_1066_OBS_NOMBRES.md`.  <!-- SOMA_1066_OBS_NOMBRES -->
El Observatorio puede preguntar a un emisor lo que publica en abierto, y recuerda los lugares y sus emisores de siempre (1067); ver `docs/PARCHE_1067_OBS_PREGUNTA.md`.  <!-- SOMA_1067_OBS_PREGUNTA -->
El Observatorio lee lo que routers y aparatos Bluetooth publican de sí mismos: clientes, carga del canal, sensores, reinicios (1068); ver `docs/PARCHE_1068_OBS_METADATOS.md`.  <!-- SOMA_1068_OBS_METADATOS -->
El Observatorio calcula dónde está el equipo usando los routers ya situados como balizas, con su margen y los cálculos a la vista (1069); ver `docs/PARCHE_1069_OBS_POSICION.md`.  <!-- SOMA_1069_OBS_POSICION -->
El radar del Observatorio se ve como una esfera, con la altura de cada emisor y los pisos del edificio (1070); ver `docs/PARCHE_1070_OBS_ESFERA.md`.  <!-- SOMA_1070_OBS_ESFERA -->
El Observatorio tiene el plano de habitaciones de cada piso y dice en cuál cae cada emisor (1071); ver `docs/PARCHE_1071_OBS_PLANO.md`.  <!-- SOMA_1071_OBS_PLANO -->
Con el equipo quieto, el Observatorio pinta por dónde se mueve algo según lo que tiembla cada señal fija (1072); ver `docs/PARCHE_1072_OBS_MOVIMIENTO.md`.  <!-- SOMA_1072_OBS_MOVIMIENTO -->
El Observatorio mide una habitación con la cámara y unos pasos, por cruce de visuales desde dos sitios (1073); ver `docs/PARCHE_1073_OBS_MEDIR.md`.  <!-- SOMA_1073_OBS_MEDIR -->
El Observatorio puede centrar la escucha y los cálculos en un emisor, una habitación, un piso o una zona (1074); ver `docs/PARCHE_1074_OBS_FOCO.md`.  <!-- SOMA_1074_OBS_FOCO -->
El servicio del Observatorio corre de fondo, hace sus cuentas largas sin el cerrojo y escribe en disco fuera de él (1075); ver `docs/PARCHE_1075_OBS_HILOS.md`.  <!-- SOMA_1075_OBS_HILOS -->
El Observatorio graba lo que oye, sin nombres ni direcciones, y comprueba el equipo dejando un informe (1076); ver `docs/PARCHE_1076_OBS_GRABADORA.md`.  <!-- SOMA_1076_OBS_GRABADORA -->
El Observatorio se compila entero también en ARM, donde corre con la demostración (1077); ver `docs/PARCHE_1077_OBS_CIERRE.md`.  <!-- SOMA_1077_OBS_CIERRE -->
- El Observatorio oye mucho más a menudo a los routers de otros canales: repasa solo los canales donde los hay. <!-- SOMA_1078_OBS_REPASO -->
- El arranque espera a que el pendrive esté leído entero: ya no sale la bienvenida teniendo la configuración guardada. <!-- SOMA_1079_CARGA_DISCO -->
- Observatorio: las señales flojas de otros canales se miden bien, terminar el recorrido no para la ventana y se avisa si no sitúa ningún router. <!-- SOMA_1080_OBS_ARREGLOS -->
- El navegador autónomo maneja calendarios, listas de resultados y ofertas repetidas, y apunta los precios que ve. <!-- SOMA_1090_NAVEGA -->
- El navegador autónomo abre los menús que salen al pasar el ratón y recorre lo que queda a los lados. <!-- SOMA_1091_MENUS -->
- El navegador autónomo no da vueltas en círculo y deja a la persona las comprobaciones de que no es un robot. <!-- SOMA_1092_FIRME -->
- El navegador autónomo comprueba que los precios que te da los ha visto en alguna página. <!-- SOMA_1093_VISTOS -->
- Las webs saben de verdad qué opción de un formulario está marcada; los encargos típicos se prueban enteros. <!-- SOMA_1094_ENCARGOS -->
- El navegador autónomo da su respuesta entera, con renglones y viñetas. <!-- SOMA_1095_RESPUESTA -->
- El navegador autónomo maneja los deslizadores, contadores y desplegables hechos a mano por cada web. <!-- SOMA_1096_CONTROLES -->
- El navegador autónomo reconoce tarjetas, cuentas y claves por su rótulo y por su número, y no las escribe. <!-- SOMA_1097_SEGURO -->
- **Webs de verdad**: maquetación igual que Chrome en Google Vuelos, AEMET y Renfe, y shadow DOM declarativo ([1098](docs/PARCHE_1098_ENCAJE.md)). <!-- SOMA_1098_ENCAJE -->
- **Navegador autónomo en webs reales**: Renfe, AEMET y Booking de principio a fin ([1099](docs/PARCHE_1099_REALES.md)). <!-- SOMA_1099_REALES -->
- **Iconos con `content: url()`** y `getComputedStyle` de las formas cortas ([1100](docs/PARCHE_1100_PAGINA.md)). <!-- SOMA_1100_PAGINA -->
- Navegador: las webs cargan varias veces mas rapido, sin esperas en cada operacion de red ([1101](docs/PARCHE_1101_RED_SIN_ESPERAS.md)). <!-- SOMA_1101_RED_SIN_ESPERAS -->
- Pruebas: la red sin esperas del 1101 se comprueba tambien en macOS ([1102](docs/PARCHE_1102_RED_MAC.md)). <!-- SOMA_1102_RED_MAC -->
- Pruebas: el comprobador de macOS ve los nombres sin definir como el enlazador de Apple ([1103](docs/PARCHE_1103_MAC_ENLAZA.md)). <!-- SOMA_1103_MAC_ENLAZA -->
- Navegador: conexiones cifradas mucho mas baratas y abiertas por adelantado, y un medidor de en que se va la carga ([1104](docs/PARCHE_1104_CIFRADO_RAPIDO.md)). <!-- SOMA_1104_CIFRADO_RAPIDO -->
- Navegador: guarda casi todo lo ya bajado y pregunta si ha cambiado, en vez de bajarlo otra vez ([1105](docs/PARCHE_1105_CACHE.md)). <!-- SOMA_1105_CACHE -->
- Pruebas: la del comprobador de macOS admite sus versiones nuevas ([1106](docs/PARCHE_1106_MAC_VERSION.md)). <!-- SOMA_1106_MAC_VERSION -->
- Navegador: los mapas de Leaflet se ven, los SVG sin `viewBox` se escalan y los iconos de letra miden lo suyo ([1107](docs/PARCHE_1107_GRUPOS.md)). <!-- SOMA_1107_GRUPOS -->
- Navegador: memoria nueva a tramos grandes, WiFi que no tira tramas y repeticiones mas rapidas ([1108](docs/PARCHE_1108_RAFAGAS.md)). <!-- SOMA_1108_RAFAGAS -->
- Estado del navegador y pasos siguientes; la prueba de arranque ya no corta antes de tiempo; propiedades de Unicode en las expresiones regulares ([1109](docs/PARCHE_1109_ESTADO.md)). <!-- SOMA_1109_ESTADO -->
- WiFi: lo urgente sale antes que los acuses de lo que se baja, mas preguntas de nombres a la vez y un informe que cuenta lo que se recibe ([1110](docs/PARCHE_1110_COLA_WIFI.md)). <!-- SOMA_1110_COLA_WIFI -->
- Lo que piden las paginas con JavaScript usa la cache, y ya no reciben respuestas vacias al volver a una web ([1111](docs/PARCHE_1111_FETCH_CACHE.md)). <!-- SOMA_1111_FETCH_CACHE -->
- Subrayados y tachados con su color, estilo, grosor y separacion, donde los pone Chrome ([1112](docs/PARCHE_1112_SUBRAYADO.md)). <!-- SOMA_1112_SUBRAYADO -->
- Navegador: un GIF o un marco que cambia repinta su sitio y no la ventana entera ([1113](docs/PARCHE_1113_TROZOS.md)). <!-- SOMA_1113_TROZOS -->
- Navegador: sombras y rellenos medio transparentes a la mitad de coste, con los mismos puntos ([1114](docs/PARCHE_1114_SOMBRAS.md)). <!-- SOMA_1114_SOMBRAS -->
- WiFi: entre 2,4 y 5 GHz se elige lo mas rapido, no lo que mas se oye ([1115](docs/PARCHE_1115_BANDA.md)). <!-- SOMA_1115_BANDA -->
- Pruebas: la del navegador, de 10 minutos a menos de 3 ([1116](docs/PARCHE_1116_ESPERAS.md)). <!-- SOMA_1116_ESPERAS -->
- Navegador: las fotos grandes o lentas se ven enteras y nitidas ([1117](docs/PARCHE_1117_FOTOS.md)). <!-- SOMA_1117_FOTOS -->
- Navegador: adelantar y retrasar un video, al momento y sin colgarse ([1118](docs/PARCHE_1118_SALTOS.md)). <!-- SOMA_1118_SALTOS -->
- ine.es entera, iconos de otro archivo, letra con el grosor de Chrome ([1119](docs/PARCHE_1119_ESTILOS.md)). <!-- SOMA_1119_ESTILOS -->
- `setAttributeNS` y los atributos, como en Chrome: el reproductor de pexels.com y las graficas SVG que lo usan ([1120](docs/PARCHE_1120_ATRIBUTOS.md)). <!-- SOMA_1120_ATRIBUTOS -->
- el navegador autonomo guarda fotos, PDF, musica y videos de las webs, y lee los PDF ([1121](docs/PARCHE_1121_GUARDA.md)). <!-- SOMA_1121_GUARDA -->
- cnn.com, theguardian.com, ikea.com, mercadona.es, correos.es, metromadrid.es y weather.com, como en Chrome; fechas y zonas horarias ([1122](docs/PARCHE_1122_MASWEBS.md)). <!-- SOMA_1122_MASWEBS -->
- el JavaScript recoge antes de rendirse y suelta el codigo que no se usa; `stretch` y `fit-content(100%)` ([1123](docs/PARCHE_1123_MEMORIA.md)). <!-- SOMA_1123_MEMORIA -->
- webs públicas y encargos corrientes: correos.es, aena.es, ine.es, mapa.gob.es y miteco.gob.es como en Chrome; expresiones regulares sin límite de pila ([1124](docs/PARCHE_1124_PUBLICAS.md)). <!-- SOMA_1124_PUBLICAS -->
- las webs grandes gastan menos memoria y contestan antes (las formas de objeto que ya no se usan se sueltan); los mapas de Google, sin trozos en blanco ([1125](docs/PARCHE_1125_FORMAS.md)). <!-- SOMA_1125_FORMAS -->
- Navegador: tablas con sus rayas, títulos y columnas; la imagen de fondo de la página; iconos SVG y de Font Awesome en su tamaño ([1126](docs/PARCHE_1126_TABLAS.md)). <!-- SOMA_1126_TABLAS -->
- Navegador: etiquetas cruzadas, sin cerrar o fuera de sitio como manda la norma; cambiar un trozo de la dirección de un enlace ([1127](docs/PARCHE_1127_CRUCES.md)). <!-- SOMA_1127_CRUCES -->
- Navegador: se aplican todas las reglas en webs con muchas clases por elemento (Tailwind); `currentcolor` y `document.createEvent` como en Chrome ([1128](docs/PARCHE_1128_ANTEPASADOS.md)). <!-- SOMA_1128_ANTEPASADOS -->
- Navegador: los `<iframe>` avisan una vez por cada carga, y recargan al volver a poner su dirección ([1129](docs/PARCHE_1129_MARCOS.md)). <!-- SOMA_1129_MARCOS -->
- Documentos: qué parches del navegador tocan archivos de `protected.txt` ([1130](docs/PARCHE_1130_PROTEGIDOS.md)). <!-- SOMA_1130_PROTEGIDOS -->
- Navegador: entre un 5 y un 13 % menos de trabajo en webs con mucho JavaScript (`arguments`, búsquedas en cadenas, copias de datos) ([1131](docs/PARCHE_1131_PASOS.md)). <!-- SOMA_1131_PASOS -->
- Navegador: un cambio en la página repinta solo los cuadros que cambian, de 3 a 9 veces menos trabajo ([1132](docs/PARCHE_1132_FIRMA.md)). <!-- SOMA_1132_FIRMA -->
- Navegador: escribe chino, japonés y coreano ([1133](docs/PARCHE_1133_CHINO.md)). <!-- SOMA_1133_CHINO -->
- Navegador: los renglones se parten por donde los parte Chrome (anchos en 1/64 de punto) y el texto justificado cuenta todos sus blancos ([1134](docs/PARCHE_1134_DECIMALES.md)). <!-- SOMA_1134_DECIMALES -->
- WiFi: usa el 5 GHz del router aunque vaya por un canal con radar, si da más del doble, y atiende al aviso de cambio de canal ([1135](docs/PARCHE_1135_RADAR.md)). <!-- SOMA_1135_RADAR -->
- Navegador: gráficos en 3D dentro de las webs (WebGL 1 y 2), dibujados por el procesador con todos los núcleos libres ([1136](docs/PARCHE_1136_WEBGL.md)). <!-- SOMA_1136_WEBGL -->
- SOMA PC: el procesador x86 de un ordenador con MS-DOS dentro de SOMA, comprobado contra un 386 real; el plan, en [docs/SOMA_PC.md](docs/SOMA_PC.md) ([1201](docs/PARCHE_1201_PC_CPU.md)). <!-- SOMA_1201_PC_CPU -->
- SOMA PC: la máquina (interrupciones, reloj, teclado, texto, discos) y una BIOS propia; arranca FreeDOS ([1202](docs/PARCHE_1202_PC_MAQUINA.md)). La letra es Spleen, de Frederic Cambus (BSD). <!-- SOMA_1202_PC_MAQUINA -->
- SOMA PC: la aplicación, con sus disquetes, su disco duro y su botón de encendido; la máquina corre aislada en ring 3 ([1203](docs/PARCHE_1203_PC_VENTANA.md)). <!-- SOMA_1203_PC_VENTANA -->
- SOMA PC: su disco C: se crea con un clic y se abre desde Archivos y la Terminal ([1204](docs/PARCHE_1204_PC_DISCO.md)). <!-- SOMA_1204_PC_DISCO -->
- SOMA PC: la unidad S: de DOS es una carpeta de Mi unidad, en vivo ([1205](docs/PARCHE_1205_PC_COMPARTIDA.md)). <!-- SOMA_1205_PC_COMPARTIDA -->
- SOMA PC: gráficos CGA, EGA y VGA, y el ratón de SOMA dentro de DOS ([1206](docs/PARCHE_1206_PC_VGA.md)). La letra de 8x8 es de font8x8 (dominio público). <!-- SOMA_1206_PC_VGA -->
- SOMA PC: el sonido, con altavoz, AdLib y Sound Blaster ([1207](docs/PARCHE_1207_PC_SONIDO.md)). <!-- SOMA_1207_PC_SONIDO -->
- SOMA PC: el modo protegido del 386, con paginación, tareas y modo virtual 8086 ([1208](docs/PARCHE_1208_PC_PROTEGIDO.md)). <!-- SOMA_1208_PC_PROTEGIDO -->
- SOMA PC: se elige entre un 8086 y un 386 con 4 MB, y la velocidad, en marcha ([1209](docs/PARCHE_1209_PC_386.md)). <!-- SOMA_1209_PC_386 -->
- SOMA PC: a pantalla completa, con Alt+Intro ([1210](docs/PARCHE_1210_PC_COMPLETA.md)). <!-- SOMA_1210_PC_COMPLETA -->
- SOMA PC: la lista de tus juegos de DOS, cada uno con su máquina y su velocidad ([1211](docs/PARCHE_1211_PC_JUEGOS.md)). <!-- SOMA_1211_PC_JUEGOS -->
- SOMA PC: el coprocesador matemático del 386, 486 y Pentium ([1212](docs/PARCHE_1212_PC_X87.md)). <!-- SOMA_1212_PC_X87 -->
- SOMA PC: 486 con 16 MB y Pentium con 32 MB ([1213](docs/PARCHE_1213_PC_PENTIUM.md)). <!-- SOMA_1213_PC_PENTIUM -->
- SOMA PC: SVGA con VESA 2.0, hasta 1280x1024 ([1214](docs/PARCHE_1214_PC_SVGA.md)). <!-- SOMA_1214_PC_SVGA -->
- SOMA PC: Sound Blaster Pro y 16, con OPL3 ([1215](docs/PARCHE_1215_PC_SB16.md)). <!-- SOMA_1215_PC_SB16 -->
- SOMA PC: el teclado responde a tiempo, y un informe para buscar fallos ([1216](docs/PARCHE_1216_PC_TECLADO.md)). <!-- SOMA_1216_PC_TECLADO -->
- SOMA PC: 286 y Pentium MMX ([1217](docs/PARCHE_1217_PC_286_MMX.md)). <!-- SOMA_1217_PC_286_MMX -->
- SOMA PC: microchips, turbo, marcador de MHz y arrastrar archivos ([1218](docs/PARCHE_1218_PC_ASPECTO.md)). <!-- SOMA_1218_PC_ASPECTO -->
- SOMA PC: lector de CD-ROM con música ([1219](docs/PARCHE_1219_PC_CD.md)). <!-- SOMA_1219_PC_CD -->
- SOMA PC: discos por sus puertos y ratón PS/2, para Windows ([1220](docs/PARCHE_1220_PC_IDE.md)). <!-- SOMA_1220_PC_IDE -->
- SOMA PC: aceleradora 3D Voodoo en el Pentium ([1221](docs/PARCHE_1221_PC_VOODOO.md)). <!-- SOMA_1221_PC_VOODOO -->
- SOMA MAC: la máquina de un Macintosh Plus, SE o Classic; el plan, en [docs/SOMA_MAC.md](docs/SOMA_MAC.md) ([1222](docs/PARCHE_1222_MAC.md)). <!-- SOMA_1222_MAC -->
- SOMA MAC: hace y lee discos HFS ([1223](docs/PARCHE_1223_MAC_HFS.md)). <!-- SOMA_1223_MAC_HFS -->
- SOMA MAC: la aplicación, con sus discos y una carpeta compartida; dice dónde van las ROM ([1224](docs/PARCHE_1224_MAC_VENTANA.md)). <!-- SOMA_1224_MAC_VENTANA -->
- SOMA MAC: el 68020, el 68030 y el 68882 de los Mac de color ([1225](docs/PARCHE_1225_MAC_030.md)). <!-- SOMA_1225_MAC_030 -->
- SOMA MAC: el Macintosh IIcx, en color ([1226](docs/PARCHE_1226_MAC_IICX.md)). <!-- SOMA_1226_MAC_IICX -->
- SOMA PC y SOMA MAC cuentan la historia de cada ordenador, con fotos, curiosidades y una línea del tiempo ([1227](docs/PARCHE_1227_FICHAS.md)). <!-- SOMA_1227_FICHAS -->
- Los datos de las fichas de los ordenadores, comparados con Wikipedia ([1228](docs/PARCHE_1228_FICHAS_DATOS.md)). <!-- SOMA_1228_FICHAS_DATOS -->
- SOMA PC y SOMA MAC se encienden sin parar el escritorio, y cambiar de disco en marcha es seguro ([1229](docs/PARCHE_1229_MAQ_HILOS.md)). <!-- SOMA_1229_MAQ_HILOS -->
- La carpeta compartida de SOMA PC escribe solo lo que cambia, y un programa no puede llenar el pendrive por error ([1230](docs/PARCHE_1230_MENOS_ESPERAS.md)). <!-- SOMA_1230_FICHAS_LIGERAS -->
- `conctest` prueba también Mi unidad con varios hilos a la vez ([1231](docs/PARCHE_1231_CONCTEST_UNIDADES.md)). <!-- SOMA_1231_CONC_UNIDADES -->
- Mi unidad: carpetas de miles de archivos sin frenazos, y a salvo de errores del pendrive a media escritura ([1232](docs/PARCHE_1232_EXFAT_AL_DIA.md)). <!-- SOMA_1232_EXFAT_AL_DIA -->
- Discos de SOMA PC y SOMA MAC revisados con discos estropeados a propósito, y la unidad S: más ligera ([1233](docs/PARCHE_1233_MAQ_DISCOS.md)). <!-- SOMA_1233_MAQ_DISCOS -->
- SOMA PC: el modo protegido de 16 bits, comparado con Bochs, para Windows 3.x ([1234](docs/PARCHE_1234_PC_WINDOWS.md)). <!-- SOMA_1234_PC_WINDOWS -->
- SOMA MAC: el Plus y el SE pasan la prueba de memoria de su ROM ([1235](docs/PARCHE_1235_MAC_MEMORIA.md)). <!-- SOMA_1235_MAC_MEMORIA -->
- SOMA PC y SOMA MAC: cada ordenador tiene su propio disco duro ([1236](docs/PARCHE_1236_DISCO_DE_CADA_UNO.md)). <!-- SOMA_1236_DISCO_DE_CADA_UNO -->
- Las fichas recomiendan el sistema operativo de cada ordenador ([1237](docs/PARCHE_1237_QUE_INSTALAR.md)). <!-- SOMA_1237_QUE_INSTALAR -->
- Los programas aislados arrancan entre 2 y 4 veces antes, sin parar el escritorio ([1238](docs/PARCHE_1238_LANZAR_RAPIDO.md)). <!-- SOMA_1238_LANZAR_RAPIDO -->
- Los cerrojos del núcleo se recuperan todos si muere el hilo que los tenía ([1239](docs/PARCHE_1239_CERROJOS_64.md)). <!-- SOMA_1239_CERROJOS_64 -->
- SOMA PC y SOMA MAC, en su propio núcleo del procesador ([1240](docs/PARCHE_1240_MAQ_NUCLEO.md)). <!-- SOMA_1240_MAQ_NUCLEO -->
- SOMA MAC: Macintosh 128K, 512K, II, IIx y SE/30 ([1241](docs/PARCHE_1241_MAC_MAS.md)). <!-- SOMA_1241_MAC_MAS -->
- SOMA MAC: el Macintosh IIci, a 25 MHz ([1242](docs/PARCHE_1242_MAC_IICI.md)). <!-- SOMA_1242_MAC_IICI -->
- SOMA MAC: el Apple 1 y el Apple II ([1243](docs/PARCHE_1243_APPLE_1_Y_II.md)). <!-- SOMA_1243_APPLE_1_Y_II -->
- SOMA MAC: LC, LC II, Classic II, Color Classic, LC III y IIvx ([1244](docs/PARCHE_1244_MAC_LC.md)). <!-- SOMA_1244_MAC_LC -->
- SOMA PC: gráfica Cirrus Logic y Sound Blaster 16 para Windows, y más velocidad ([1245](docs/PARCHE_1245_PC_CIRRUS.md)). <!-- SOMA_1245_PC_CIRRUS -->
- SOMA PC: el ratón ya no puede dejar mudo al teclado ([1246](docs/PARCHE_1246_PC_TECLADO.md)). <!-- SOMA_1246_PC_TECLADO -->
- SOMA MAC: el disco duro sale en el escritorio y se puede instalar en él ([1247](docs/PARCHE_1247_MAC_DISCOS.md)). <!-- SOMA_1247_MAC_DISCOS -->
- SOMA MAC: el procesador 68040 ([1248](docs/PARCHE_1248_MAC_040.md)). <!-- SOMA_1248_MAC_040 -->
- SOMA MAC: LC 475, Centris 650, Quadra 650 y Performa 580 y 630 ([1249](docs/PARCHE_1249_MAC_QUADRA.md)). <!-- SOMA_1249_MAC_QUADRA -->
- SOMA MAC: el Apple 1 arranca sin ROM ([1250](docs/PARCHE_1250_AP1_MONITOR.md)). <!-- SOMA_1250_AP1_MONITOR -->
- SOMA MAC: el Apple Lisa ([1251](docs/PARCHE_1251_LISA.md)). <!-- SOMA_1251_LISA -->
- Las barras de desplazamiento, y un repaso de las ventanas de SOMA PC y SOMA MAC ([1252](docs/PARCHE_1252_BARRAS.md)). <!-- SOMA_1252_BARRAS -->
- SOMA MAC: los disquetes del Apple II y del Lisa, siempre guardados ([1253](docs/PARCHE_1253_DISQUETES.md)). <!-- SOMA_1253_DISQUETES -->
- La pantalla de SOMA PC y SOMA MAC, más nítida ([1254](docs/PARCHE_1254_NITIDEZ.md)). <!-- SOMA_1254_NITIDEZ -->
- SOMA MAC: la imagen, siempre de un cuadro entero ([1255](docs/PARCHE_1255_CUADRO.md)). <!-- SOMA_1255_CUADRO -->
- Los discos de SOMA PC y SOMA MAC, más rápidos y sin mezclar datos con el CD ([1256](docs/PARCHE_1256_ADELANTO.md)). <!-- SOMA_1256_ADELANTO -->
- El ratón en los juegos de SOMA PC, y un botón de pausa en SOMA PC y SOMA MAC ([1257](docs/PARCHE_1257_RATON_PAUSA.md)). <!-- SOMA_1257_RATON_PAUSA -->
- SOMA PC y SOMA MAC, a prueba de programas estropeados ([1258](docs/PARCHE_1258_AZAR.md)). <!-- SOMA_1258_AZAR -->
- SOMA PC: el arranque de Windows 95 ([1259](docs/PARCHE_1259_WINDOWS_95.md)). <!-- SOMA_1259_WINDOWS_95 -->
- SOMA PC: el ratón ya no desborda la pila de DOS ([1260](docs/PARCHE_1260_RATON_PILA.md)). <!-- SOMA_1260_RATON_PILA -->
- SOMA PC: el CD y la carpeta compartida, solas en cualquier DOS ([1261](docs/PARCHE_1261_UNIDADES.md)). <!-- SOMA_1261_UNIDADES -->
- SOMA PC: la velocidad ya no baja por esperar al CD ([1262](docs/PARCHE_1262_VELOCIDAD.md)). <!-- SOMA_1262_VELOCIDAD -->
- SOMA PC: el CD y la carpeta compartida, también con EMM386 ([1263](docs/PARCHE_1263_EMM386.md)). <!-- SOMA_1263_EMM386 -->
- SOMA PC: los programas que miran el teclado ya no van frenados ([1264](docs/PARCHE_1264_SIESTA.md)). <!-- SOMA_1264_SIESTA -->
- SOMA PC: la BIOS contesta al joystick y a los programas parados ([1265](docs/PARCHE_1265_BIOS.md)). <!-- SOMA_1265_BIOS -->
- SOMA PC: arranca desde un CD, sin disquete ([1266](docs/PARCHE_1266_ARRANQUE_CD.md)). <!-- SOMA_1266_ARRANQUE_CD -->
- SOMA PC: el puntero casa desde el primer movimiento y el reloj no vuelve atrás al reiniciar ([1267](docs/PARCHE_1267_PUNTERO.md)). <!-- SOMA_1267_PUNTERO -->
- SOMA PC: sintetizador General MIDI propio en el puerto 330 ([1268](docs/PARCHE_1268_MIDI.md)). <!-- SOMA_1268_MIDI -->
- SOMA PC: el procesador, un 69 % más deprisa ([1269](docs/PARCHE_1269_MAS_DEPRISA.md)). <!-- SOMA_1269_MAS_DEPRISA -->
- SOMA PC: apagar desde dentro lo apaga de verdad (APM) ([1270](docs/PARCHE_1270_APAGAR.md)). <!-- SOMA_1270_APAGAR -->
- SOMA MAC: cinco fallos de los 68030 y 68040 que encontró NetBSD ([1271](docs/PARCHE_1271_MAC_LIBRE.md)). <!-- SOMA_1271_MAC_LIBRE -->
- SOMA PC: el puntero cae en su sitio aunque DOS cargue otro controlador de ratón ([1272](docs/PARCHE_1272_RATON_DOS.md)). <!-- SOMA_1272_RATON_DOS -->
- SOMA PC: los reinicios que piden los programas de DOS funcionan en todos los PC ([1273](docs/PARCHE_1273_REINICIO.md)). <!-- SOMA_1273_REINICIO -->
- SOMA PC: arrancan CP/M-86 y MINIX 2, y los programas que se enganchan al reloj no estropean a los demás ([1274](docs/PARCHE_1274_COMO_IBM.md)). <!-- SOMA_1274_COMO_IBM -->
- SOMA PC: el teclado sigue funcionando después de reiniciar desde un programa de DOS ([1275](docs/PARCHE_1275_OTRO_ARRANQUE.md)). <!-- SOMA_1275_OTRO_ARRANQUE -->
- Las teclas F1 a F12, Alt y Alt+F4 son del ordenador emulado cuando está delante ([1276](docs/PARCHE_1276_TECLAS_F.md)). <!-- SOMA_1276_TECLAS_F -->
- SOMA PC y SOMA MAC: cada ordenador a la velocidad que tuvo, y el botón Turbo solo en los que lo llevaban ([1277](docs/PARCHE_1277_VELOCIDAD_DE_VERDAD.md)). <!-- SOMA_1277_VELOCIDAD_DE_VERDAD -->
- SOMA PC: el código de Windows de 16 bits va casi al doble ([1278](docs/PARCHE_1278_VENTANAS.md)). <!-- SOMA_1278_VENTANAS -->
- Con un ordenador emulado en marcha, el procesador del portátil va a toda su frecuencia ([1279](docs/PARCHE_1279_FRECUENCIA.md)). <!-- SOMA_1279_FRECUENCIA -->
- Cerrar SOMA PC o SOMA MAC encendidos avisa antes de apagarlos ([1280](docs/PARCHE_1280_COMO_USUARIO.md)). <!-- SOMA_1280_COMO_USUARIO -->
- SOMA PC: un juego se añade soltando su carpeta o su .zip, y el siguiente disquete se pone con un clic ([1281](docs/PARCHE_1281_INSTALAR.md)). <!-- SOMA_1281_INSTALAR -->
- Si un sistema se para en SOMA PC: `abrir somapc informe` guarda en Mi unidad la carpeta `SOMA PC informe`; `abrir somapc caja`, lo último que ha hablado con cada aparato; `abrir somapc arranque`, el final de BOOTLOG.TXT ([1282](docs/PARCHE_1282_WINDOWS_APM.md)). <!-- SOMA_1282_WINDOWS_APM -->
- SOMA PC: discos duros de hasta 2 GB en los Pentium, y doble clic en un ordenador para encenderlo ([1283](docs/PARCHE_1283_MAS_A_MANO.md)). <!-- SOMA_1283_MAS_A_MANO -->
- SOMA PC, para buscar fallos: `abrir somapc hilos` (en qué se quedó cada programa) y `abrir somapc vuelta` (qué bucle da) ([1284](docs/PARCHE_1284_VUELTA.md)). <!-- SOMA_1284_VUELTA -->
- SOMA PC: los bloques de memoria de más de 64 KB de Windows ya no se recortan ([1285](docs/PARCHE_1285_LAR.md)). <!-- SOMA_1285_LAR -->
- SOMA PC: el `KEYB` de MS-DOS reconoce el teclado de 102 teclas ([1286](docs/PARCHE_1286_QUE_TECLADO.md)). <!-- SOMA_1286_QUE_TECLADO -->
- SOMA PC: `DIV` deja las banderas que deja un 386 de verdad ([1287](docs/PARCHE_1287_BANDERAS.md)). <!-- SOMA_1287_BANDERAS -->
- SOMA PC: el ratón en Windows 3.x ya no se frena hasta pararse ([1288](docs/PARCHE_1288_RATON_WINDOWS.md)). <!-- SOMA_1288_RATON_WINDOWS -->
- SOMA PC: Windows 95 puede usar el disco duro con su propio controlador de 32 bits ([1289](docs/PARCHE_1289_DISCO_WINDOWS.md)). <!-- SOMA_1289_DISCO_WINDOWS -->
- SOMA PC: un programa de MS-DOS en una ventana ya no le cambia la pantalla a Windows ([1290](docs/PARCHE_1290_VENTANA_DOS.md)). <!-- SOMA_1290_VENTANA_DOS -->
- SOMA PC: un solo puntero en Windows, y sus modos de 256 colores y mas ([1291](docs/PARCHE_1291_COLORES_WINDOWS.md)). <!-- SOMA_1291_COLORES_WINDOWS -->
- SOMA PC: la consulta del monitor (DDC) de la Cirrus, y un informe con los puertos ([1292](docs/PARCHE_1292_QUE_ESPERA.md)). <!-- SOMA_1292_QUE_ESPERA -->
- SOMA PC: fichas con el esquema de cada chip, los juegos de su epoca y mas preguntas ([1293](docs/PARCHE_1293_FICHAS_PC.md)). <!-- SOMA_1293_FICHAS_PC -->
- SOMA PC: quitar o borrar juegos de la lista ([1294](docs/PARCHE_1294_QUITAR_JUEGOS.md)). <!-- SOMA_1294_QUITAR_JUEGOS -->
- SOMA PC y SOMA MAC: dónde están y cómo seguir, y las herramientas del laboratorio ([1295](docs/PARCHE_1295_TRASPASO.md)). <!-- SOMA_1295_TRASPASO -->
- corregidas dos comprobaciones de GitHub que salían en rojo ([1296](docs/PARCHE_1296_GITHUB_VERDE.md)). <!-- SOMA_1296_GITHUB_VERDE -->
- Navegador: animaciones a 60 cuadros por segundo aunque pintarlas cueste, sin frenarse mientras llegan las fotos, y un medidor de fluidez ([1297](docs/PARCHE_1297_RITMO.md)). <!-- SOMA_1297_RITMO -->
- Navegador: el ratón y, sobre todo, el teclado contestan mucho antes en las webs grandes ([1298](docs/PARCHE_1298_RATON.md)). <!-- SOMA_1298_RATON -->
- Navegador: las páginas con imágenes incrustadas ya no se frenan al dibujarlas, y los lienzos no salen estirados ([1299](docs/PARCHE_1299_IMAGENES.md)). <!-- SOMA_1299_IMAGENES -->
- Navegador: fotos, sombras, desenfoques y lienzos, alrededor del doble de rápidos con los mismos puntos ([1300](docs/PARCHE_1300_PIXELES.md)). <!-- SOMA_1300_PIXELES -->
- Navegador: de un `<canvas>` se repinta solo la parte que cambia ([1301](docs/PARCHE_1301_LIENZO.md)). <!-- SOMA_1301_LIENZO -->
- Navegador: menos parones mientras cargan las webs grandes; `parones.py` dice de qué es cada uno ([1302](docs/PARCHE_1302_PARONES.md)). <!-- SOMA_1302_PARONES -->
- Navegador: las figuras que una página mete en un SVG con `innerHTML`, `border-block` y desplegables centrados ([1303](docs/PARCHE_1303_TROZOS.md)). <!-- SOMA_1303_TROZOS -->
- Desplazamiento fino en todas las ventanas: la rueda sin tirones y el trackpad punto a punto, con inercia ([1304](docs/PARCHE_1304_RUEDA.md)). <!-- SOMA_1304_RUEDA -->
- Las webs se desplazan sin tirones también con cabeceras transparentes, redondas, con sombra o desenfocadas ([1305](docs/PARCHE_1305_SCROLL.md)). <!-- SOMA_1305_SCROLL -->
- Dibujos SVG y cajas con filtros que se mueven: se dibuja solo lo que cambia ([1306](docs/PARCHE_1306_FIGURAS.md)). <!-- SOMA_1306_FIGURAS -->
- Menús y diálogos de fondo desenfocado: se repinta solo donde cambia algo ([1307](docs/PARCHE_1307_CRISTAL.md)). <!-- SOMA_1307_CRISTAL -->
- Animaciones de menús, diálogos y tarjetas: lo de dentro se pinta una vez y luego solo se coloca ([1308](docs/PARCHE_1308_GUARDADO.md)). <!-- SOMA_1308_GUARDADO -->
- Arreglado: franja de página vieja bajo una cabecera que pierde el desenfoque ([1309](docs/PARCHE_1309_FRANJA.md)). <!-- SOMA_1309_FRANJA -->
- Pruebas oficiales de JavaScript y medidores para comparar con Chrome ([1310](docs/PARCHE_1310_MEDIDORES.md)). <!-- SOMA_1310_MEDIDORES -->
- JavaScript: la memoria nueva no se toca hasta que se usa, y se mide cuánto para el recolector ([1311](docs/PARCHE_1311_MEMORIA.md)). <!-- SOMA_1311_MEMORIA -->
- JavaScript: escribir JSON cuesta la quinta parte ([1312](docs/PARCHE_1312_JSON.md)). <!-- SOMA_1312_JSON -->
- JavaScript: recorrer las propiedades de un objeto, más rápido ([1313](docs/PARCHE_1313_CLAVES.md)). <!-- SOMA_1313_CLAVES -->
- JavaScript: cada función se traduce a instrucciones; las webs pesadas trabajan entre un 20 y un 33 % menos ([1314](docs/PARCHE_1314_INSTRUCCIONES.md)). <!-- SOMA_1314_INSTRUCCIONES -->
- **Páginas con muchos elementos**: ya no hay un tope de 60.000 nodos, y las listas larguísimas no se atascan ([1315](docs/PARCHE_1315_NODOS.md)). <!-- SOMA_1315_NODOS -->
- **Webs de verdad que fallaban**: VS Code para la web, Notion, DeepL, mapas de Google… ([1316](docs/PARCHE_1316_VIVO.md)). <!-- SOMA_1316_VIVO -->
- **Menos recorridos de la página entera**: rtve.es, un tercio menos de procesador; fotos JPEG más deprisa ([1317](docs/PARCHE_1317_RECORRIDOS.md)). <!-- SOMA_1317_RECORRIDOS -->
- **JavaScript más cerca de la norma**: nombres con escapes, símbolos que no se convierten en texto, `name` y `length` de las funciones ([1318](docs/PARCHE_1318_NORMA.md)). <!-- SOMA_1318_NORMA -->
- **CSS que faltaba**: `::first-letter`, `word-spacing`, `tab-size`, `text-align-last`, `@scope` y `color-scheme: dark` ([1319](docs/PARCHE_1319_CSS.md)). <!-- SOMA_1319_CSS -->
- **Fotos sin escalones**: al agrandar y al encoger se mezclan los puntos como en Chrome, y `image-rendering: pixelated` ([1320](docs/PARCHE_1320_FOTOS.md)). <!-- SOMA_1320_FOTOS -->
- **Cada marco arranca en una cuarta parte menos de tiempo**: lo que se sabe de los scripts del navegador se apunta una vez ([1321](docs/PARCHE_1321_ARRANQUE.md)). <!-- SOMA_1321_ARRANQUE -->
- **Un `MessagePort` cruza de verdad** a un worker o a un marco ([1322](docs/PARCHE_1322_PUERTOS.md)). <!-- SOMA_1322_PUERTOS -->
- **Treinta webs comparadas con Chrome**: Spotify ya no se queda parada; arreglos en variables de CSS, `round()` con porcentajes, cristal, botones y desplegables ([1323](docs/PARCHE_1323_AL_DETALLE.md)). <!-- SOMA_1323_AL_DETALLE -->
- **Nombre, letra y errores como los de Chrome**: RTVE con su menú, WhatsApp Web hasta el código QR y jQuery con sus búsquedas propias ([1324](docs/PARCHE_1324_NOMBRE.md)). <!-- SOMA_1324_NOMBRE -->
- **Fotos al tamaño al que se ven**: Filmaffinity con un 40 % menos de memoria y menos de la mitad de trabajo; las fotos de móvil salen derechas ([1325](docs/PARCHE_1325_FOTOS.md)). <!-- SOMA_1325_FOTOS -->
- **La mitad de memoria para el JavaScript** (YouTube, de 384 a 165 MB); `navegador fluidez` dice qué para la página y en qué se va la memoria; `navegador js arbol` cambia de motor sin reiniciar ([1326](docs/PARCHE_1326_MEMORIA_JS.md)). <!-- SOMA_1326_MEMORIA_JS -->
- **Una web bloqueada ya no bloquea el navegador**: ir a otra, cambiar de pestaña o cerrar corta lo que estuviera haciendo la página, y si no suelta se sigue con otro proceso ([1327](docs/PARCHE_1327_ATASCOS.md)). <!-- SOMA_1327_ATASCOS -->
- **Las pestañas responden a lo que se hace en ellas**: el desplazamiento de la página y el de la ventana ya no se separan, y los atajos funcionan con el equipo cargado; pruebas nuevas con ratón y teclado ([1328](docs/PARCHE_1328_INTERACCION.md)). <!-- SOMA_1328_INTERACCION -->
- **«Empezar de cero» en la navegación asistida y autónoma**, para que no arrastre lo anterior; y «quiero que uses el navegador web para…», dicho a SOMA, es un encargo del navegador ([1329](docs/PARCHE_1329_DE_CERO.md)). <!-- SOMA_1329_DE_CERO -->
- **Banco de navegación autónoma** (`navegador banco`, y `autonomo.py` en la sesión): encargos de fácil a difícil y un informe ([NAVEGADOR_BANCO.md](docs/NAVEGADOR_BANCO.md)); y lo que ha encontrado: `window.location = …` no cambiaba de página, los `<script async>` paraban la carga ([1330](docs/PARCHE_1330_BANCO_AUTONOMO.md)). <!-- SOMA_1330_BANCO_AUTONOMO -->
- **`document.write` en su sitio**: lo que escribe un script queda detrás de él y no al final de la página; a trozos, con scripts dentro y desde la cabecera ([1331](docs/PARCHE_1331_ESCRIBE.md)). <!-- SOMA_1331_ESCRIBE -->
- **Pestañas de fondo**: las de Ctrl+clic se cargan sin ir a ellas, y una que se deja cargando sigue por detrás; sus scripts esperan a que se vean ([1332](docs/PARCHE_1332_FONDO.md)). <!-- SOMA_1332_FONDO -->
- **El bloqueo total del navegador, arreglado** (dos hilos recogían a la vez el proceso terminado); las letras de las webs ya no se agotan tras una tarde de uso; herramientas de desgaste ([1333](docs/PARCHE_1333_DESGASTE.md)). <!-- SOMA_1333_DESGASTE -->
- **Pinza de dos dedos en la pantalla táctil** para ampliar y reducir la web (100 a 500 %), con la página siguiendo a los dedos en cada cuadro ([1334](docs/PARCHE_1334_PINZA.md)). <!-- SOMA_1334_PINZA -->
- Con la web ampliada con los dedos, **lo fijo y lo pegajoso se quedan atrás** al moverse por la página y vuelven al llegar al borde ([1335](docs/PARCHE_1335_FIJOS.md)). <!-- SOMA_1335_FIJOS -->
- Con zoom **todo crece igual** (fotos, fondos, iconos de lámina, lienzos, formularios) y nada se anima por ampliar; `tools/banco_web/pinza.py` compara cada web al 100 % y ampliada ([1336](docs/PARCHE_1336_ZOOM_ENTERO.md)). <!-- SOMA_1336_ZOOM_ENTERO -->
- La pinza **lleva lo que hay bajo los dedos** en vez de calcular dónde quedarse: en páginas largas se iba cientos de puntos ([1337](docs/PARCHE_1337_ANCLA.md)). <!-- SOMA_1337_ANCLA -->
- Con zoom, **los scripts miden en píxeles de la página**: carruseles, menús y ventanas emergentes se colocan bien, y `visualViewport` dice lo que se ve ([1338](docs/PARCHE_1338_MEDIDAS.md)). <!-- SOMA_1338_MEDIDAS -->
- **cnn.com ya no se queda 30 segundos parada**: un script que mide recibe siempre la medida de ahora, y con miles de reglas `:has()` los estilos se rehacen solo donde toca ([1339](docs/PARCHE_1339_CNN.md)). <!-- SOMA_1339_CNN -->
- **Avisos de cookies que quedaban tapados, webs que enseñaban sus scripts como texto y rejillas amontonadas: arreglado**; y un script puede medir miles de elementos sin que la página se pare ([1340](docs/PARCHE_1340_ENCIMA.md)). <!-- SOMA_1340_ENCIMA -->
- **Una caída menos**: leer una página mientras se baja ya no puede tropezar con otra descarga de la misma conexión ([1341](docs/PARCHE_1341_AMEDIAS.md)). <!-- SOMA_1341_AMEDIAS -->
- **microsoft.com ya no se para dos segundos**, los logotipos SVG no salen aplastados y los degradados cuestan la mitad ([1342](docs/PARCHE_1342_DETRAS.md)). <!-- SOMA_1342_DETRAS -->
- **la memoria de JavaScript se recoge sin parar la página**: en 98 webs, las pausas de más de un cuadro pasan de 146 a 13 ([1343](docs/PARCHE_1343_A_LA_VEZ.md)). <!-- SOMA_1343_A_LA_VEZ -->
- **el navegador gasta menos memoria**: un 12 % en 98 webs, y en las más pesadas hasta un 40 % ([1344](docs/PARCHE_1344_MENOS_MEMORIA.md)). <!-- SOMA_1344_MENOS_MEMORIA -->
- **cerrar una pestaña devuelve su memoria al sistema** en un par de segundos; antes el navegador se la quedaba ([1345](docs/PARCHE_1345_DEVUELVE.md)). <!-- SOMA_1345_DEVUELVE -->
- cierre de la tanda del navegador: qué queda y por dónde seguir, en [NAVEGADOR_RESPONDE.md](docs/NAVEGADOR_RESPONDE.md) ([1346](docs/PARCHE_1346_CIERRE.md)). <!-- SOMA_1346_CIERRE -->
La cache de compilación de las pruebas ya no guarda ni sirve ejecutables vacíos (936); ver `docs/PARCHE_936_CACHE_ATOMICA.md`.  <!-- SOMA_936_CACHE_ATOMICA -->
Las pruebas del anfitrión de GitHub otra vez en verde, y gcc 15 comprobado en cada parche (937); ver `docs/PARCHE_937_GITHUB_VERDE.md`.  <!-- SOMA_937_GITHUB_VERDE -->
La barra se esconde como el dock y las ventanas tienen toda la pantalla; el panel tapa el botón de SOMA (938); ver `docs/PARCHE_938_BARRA_ESCONDIDA.md`.  <!-- SOMA_938_BARRA_ESCONDIDA -->
GitHub pasa las pruebas del anfitrión en paralelo (`make ci-rapido`) y el resumen dice qué prueba falla (939); ver `docs/PARCHE_939_CI_RAPIDA.md`.  <!-- SOMA_939_CI_RAPIDA -->
Los procesos ya no tienen el núcleo en sus tablas de páginas (KPTI, contra Meltdown; `soma.kpti=off` la quita) (940); ver `docs/PARCHE_940_KPTI.md`.  <!-- SOMA_940_KPTI -->
Reemplazar un archivo nunca pierde el original, tampoco en RamFS ni en un pendrive (941); ver `docs/PARCHE_941_REEMPLAZO_SEGURO.md`.  <!-- SOMA_941_REEMPLAZO_SEGURO -->
Las pestañas cerradas en modo privado ya no se pueden reabrir después de salir (942); ver `docs/PARCHE_942_PRIVADO_CERRADAS.md`.  <!-- SOMA_942_PRIVADO_CERRADAS -->
Entrar en modo privado con poca memoria ya no borra las cookies normales (943); ver `docs/PARCHE_943_PRIVADO_SEGURO.md`.  <!-- SOMA_943_PRIVADO_SEGURO -->
Las curvas de abajo del botón de SOMA y de la barra del reloj ya no aparecen y desaparecen (944); ver `docs/PARCHE_944_PICOS_BARRA.md`.  <!-- SOMA_944_PICOS_BARRA -->
La barra y el dock escondidos salen sin saltos y solo cuando se les llama desde el borde (945); ver `docs/PARCHE_945_DOCKS_SUAVES.md`.  <!-- SOMA_945_DOCKS_SUAVES -->
`make comprueba` pasa en segundos solo las pruebas que un cambio puede romper (946); ver `docs/PARCHE_946_COMPRUEBA_CAMBIOS.md`.  <!-- SOMA_946_COMPRUEBA_CAMBIOS -->
Lo que pinta una aplicación ya no puede salirse de su ventana (947); ver `docs/PARCHE_947_VENTANA_RECORTADA.md`.  <!-- SOMA_947_VENTANA_RECORTADA -->
Volver atrás en un vídeo grande ya no deja la imagen parada o verde (948); ver `docs/PARCHE_948_VIDEO_REBOBINA.md`.  <!-- SOMA_948_VIDEO_REBOBINA -->
El editor de vídeo ya no frena el ratón ni el resto del sistema al reproducir, recorrer o añadir vídeos (949); ver `docs/PARCHE_949_MONTAJE_AGIL.md`.  <!-- SOMA_949_MONTAJE_AGIL -->
En Montaje, vídeos, fotos y música se arrastran con el ratón a la línea de tiempo, también desde Archivos (950); ver `docs/PARCHE_950_MONTAJE_ARRASTRA.md`.  <!-- SOMA_950_MONTAJE_ARRASTRA -->
Alt+F4 cierra la ventana, las fotos se recorren por carpeta y los avisos usan la letra del sistema (951); ver `docs/PARCHE_951_USO_DIARIO.md`.  <!-- SOMA_951_USO_DIARIO -->
Los textos de las aplicaciones llevan sus tildes y sus eñes (952); ver `docs/PARCHE_952_TILDES.md`.  <!-- SOMA_952_TILDES -->
Al apagar, SOMA dice qué hay sin guardar y lo guarda todo; con el botón de encendido deja copias (953); ver `docs/PARCHE_953_A_SALVO.md`.  <!-- SOMA_953_A_SALVO -->
SOMA avisa si el pendrive se desconecta, y con la pantalla bloqueada no se ve nada de lo de detrás (954); ver `docs/PARCHE_954_LLAVE.md`.  <!-- SOMA_954_LLAVE -->
`tools/soma_viva.py` deja un SOMA abierto en QEMU y lo usa como una persona: ratón, teclado, fotos y un mono (955); ver `docs/PARCHE_955_SOMA_VIVA.md`.  <!-- SOMA_955_SOMA_VIVA -->
Dos pruebas al día y `make comprueba` mira también las que leen el Makefile (956); ver `docs/PARCHE_956_PRUEBAS_AL_DIA.md`.  <!-- SOMA_956_PRUEBAS_AL_DIA -->
La prueba del parche 947 se omite en el Mac (ARM), donde no compilaba (957); ver `docs/PARCHE_957_MAC_947.md`.  <!-- SOMA_957_MAC_947 -->
La CI de GitHub vuelve a pasar: las pruebas rápidas ya no intentan construir la ISO, y en el Mac arrancan (958); ver `docs/PARCHE_958_CI_MAKE.md`.  <!-- SOMA_958_CI_MAKE -->
`navegador diagnostico` abre tus webs y apunta en Descargas qué falló, qué APIs y qué CSS les faltan (959); ver `docs/PARCHE_959_NAVEGADOR_DIAGNOSTICO.md`.  <!-- SOMA_959_NAVEGADOR_DIAGNOSTICO -->
las páginas piden datos sin pararse: con sus cabeceras, por trozos según llegan, cancelables y con archivos (`fetch`, `XMLHttpRequest`, `EventSource`) (960); ver `docs/PARCHE_960_FETCH.md`.  <!-- SOMA_960_FETCH -->
el navegador guarda sesiones de verdad (cookies de hasta 4 KB, miles de claves de almacenamiento) y da a las páginas la fecha y la zona horaria de SOMA (961); ver `docs/PARCHE_961_GALLETAS.md`.  <!-- SOMA_961_GALLETAS -->
medidas exactas, avisos de desplazamiento, observadores, 60 cuadros por segundo y consultas de pantalla como en los demás navegadores (962); ver `docs/PARCHE_962_VISTA.md`.  <!-- SOMA_962_VISTA -->
`transform` completo (girar, escalar, sesgar, matrices, giros en 3D), grupos medio transparentes y `elementFromPoint` exacto (963); ver `docs/PARCHE_963_TRANSFORMA.md`.  <!-- SOMA_963_TRANSFORMA -->
transiciones, `@keyframes` y `element.animate()` de verdad, a 60 cuadros por segundo: menús que se despliegan, ruedas de carga, tarjetas que aparecen (964); ver `docs/PARCHE_964_ANIMACIONES.md`.  <!-- SOMA_964_ANIMACIONES -->
degradados completos (varios colores, en ángulo, radiales y cónicos), varias capas de fondo, esquinas distintas, sombras suaves, letras con degradado y `outline` (965); ver `docs/PARCHE_965_PINTURA.md`.  <!-- SOMA_965_PINTURA -->
`@layer`, `@property`, `@container` y sus medidas (`cqw`), que es como se escriben hoy las hojas de estilo (Tailwind 4) (966); ver `docs/PARCHE_966_HOJAS.md`.  <!-- SOMA_966_HOJAS -->
flex y rejilla (`grid`) completos, porcentajes, elementos colocados a mano, imágenes con proporción y texto a la altura exacta: 196 trozos de página quedan como en Chrome, píxel arriba o abajo (967); ver `docs/PARCHE_967_MAQUETA.md`.  <!-- SOMA_967_MAQUETA -->
el lenguaje de las páginas responde como en Chrome en 869 comprobaciones (iteradores, generadores, funciones a la vez, números enormes, textos largos, expresiones regulares) (968); ver `docs/PARCHE_968_LENGUA.md`.  <!-- SOMA_968_LENGUA -->
se puede escribir en las cajas de texto modernas (las de Claude, ChatGPT, Gmail o Notion): cursor, selección con teclado y ratón, negrita, listas, deshacer, pegar, y los botones "Copiar" de las páginas funcionan (969); ver `docs/PARCHE_969_EDITAR.md`.  <!-- SOMA_969_EDITAR -->
las páginas reciben el ratón según pasa: deslizadores, mapas, dibujo a mano, tarjetas que se arrastran, menús que se abren al pasar por encima y menús propios con el botón derecho (970); ver `docs/PARCHE_970_RATON.md`.  <!-- SOMA_970_RATON -->
muchas webs que fallaban al arrancar ya funcionan: se ha comparado SOMA con Chrome, nombre a nombre, y con 30 bibliotecas y 100 páginas de las más usadas (971); ver `docs/PARCHE_971_COMPAT.md`.  <!-- SOMA_971_COMPAT -->
campos, listas, casillas, deslizadores, fechas y avisos de los formularios funcionan y se ven como en Chrome; y se corrige un fallo de memoria al cambiar de página que venía del 969 (972); ver `docs/PARCHE_972_CONTROLES.md`.  <!-- SOMA_972_CONTROLES -->
el navegador solo analiza el JavaScript que de verdad se usa: la mitad de memoria y hasta el doble de rápido al abrir aplicaciones web (973); ver `docs/PARCHE_973_PEREZOSO.md`.  <!-- SOMA_973_PEREZOSO -->
los bucles de JavaScript moderno van tres veces más rápido, y `let`, `const` y `class` se comportan como manda el lenguaje (974); ver `docs/PARCHE_974_AMBITOS.md`.  <!-- SOMA_974_AMBITOS -->
al pulsar en un campo y escribir ya no se pierde la primera letra, y los campos llenan su sitio en los formularios modernos (975); ver `docs/PARCHE_975_RETOQUES.md`.  <!-- SOMA_975_RETOQUES -->
las webs muestran los emoji en color (3720, con familias, banderas y tonos de piel) y miles de símbolos que antes salían como «?» (976); ver `docs/PARCHE_976_EMOJI.md`.  <!-- SOMA_976_EMOJI -->
las webs disponen de `crypto.subtle` entero, contrastado con OpenSSL: lo piden los inicios de sesión modernos, los gestores de contraseñas y los chats cifrados (977); ver `docs/PARCHE_977_CRIPTO.md`.  <!-- SOMA_977_CRIPTO -->
el orden de las capas (`z-index`), los `<dialog>` y los popover se comportan como en Chrome (978); ver `docs/PARCHE_978_ORDEN.md`.  <!-- SOMA_978_ORDEN -->
los dibujos SVG de las webs llevan texto, rayas, recortes, flechas e imágenes; se pueden pulsar y los scripts los miden, así que funcionan ApexCharts, Plotly, D3, Mermaid o Leaflet (979); ver `docs/PARCHE_979_SVG.md`.  <!-- SOMA_979_SVG -->
una conversación larga con un asistente, o cualquier web que cambia sin parar, usa siempre la misma memoria: lo que ya no está en la página se reutiliza (980); ver `docs/PARCHE_980_MEMORIA.md`.  <!-- SOMA_980_MEMORIA -->
las webs muestran cabeceras de cristal, fondos desenfocados, recortes con forma, bordes de degradado y sombras de texto, como en Safari (981); ver `docs/PARCHE_981_EFECTOS.md`.  <!-- SOMA_981_EFECTOS -->
funcionan las webs que hablan en directo con su servidor (chats, cotizaciones, editores compartidos), y las direcciones con acentos, espacios o la ñ (982); ver `docs/PARCHE_982_WEBSOCKET.md`.  <!-- SOMA_982_WEBSOCKET -->
cuando una web pregunta «¿seguro que quieres borrar?» o pide un dato, sale el cuadro y la web espera la respuesta, como en Safari (983); ver `docs/PARCHE_983_DIALOGOS.md`.  <!-- SOMA_983_DIALOGOS -->
al volver a una pestaña está tal como se dejó, con lo escrito y donde se iba leyendo; las demás siguen trabajando por detrás (984); ver `docs/PARCHE_984_PESTANAS.md`.  <!-- SOMA_984_PESTANAS -->
más webs hechas con Vue, Preact o componentes propios funcionan, porque encuentran cada propiedad donde la esperan (985); ver `docs/PARCHE_985_CLASES.md`.  <!-- SOMA_985_CLASES -->
las webs hechas con Tailwind (Claude, ChatGPT y muchas más) se ven con sus estilos completos, el modo oscuro cambia al momento y los componentes web no mezclan sus estilos con la página (986); ver `docs/PARCHE_986_AMBITOS.md`.  <!-- SOMA_986_AMBITOS -->
las ruedas de espera, los iconos que se dibujan solos y las animaciones escritas dentro de un SVG se mueven como en cualquier navegador (987); ver `docs/PARCHE_987_TRAZOS.md`.  <!-- SOMA_987_TRAZOS -->
los bloques de código, las tablas anchas y las filas de tarjetas se desplazan de lado, con barras que se pueden coger con el ratón (988); ver `docs/PARCHE_988_DESPLAZA.md`.  <!-- SOMA_988_DESPLAZA -->
hojas de estilo que perdían la mitad de sus reglas, fotos redondas que salían cuadradas, botones flotantes fuera de su línea... corregidos comparando páginas enteras con Chrome (989); ver `docs/PARCHE_989_RETOQUES.md`.  <!-- SOMA_989_RETOQUES -->
deslizadores, botones de archivo, viñetas, barras de progreso y texto seleccionado se ven con los colores y formas de cada web (990); ver `docs/PARCHE_990_PARTES.md`.  <!-- SOMA_990_PARTES -->
los vídeos incrustados, los mapas, los pagos y los cuadros de inicio de sesión que las webs meten en un marco se ven y se usan (991); ver `docs/PARCHE_991_MARCOS.md`.  <!-- SOMA_991_MARCOS -->
YouTube, Vercel, React, Anthropic, Apple, Stripe, la BBC y la Wikipedia, comparadas con Chrome y arregladas (992); ver `docs/PARCHE_992_REALES.md`.  <!-- SOMA_992_REALES -->
fotos dentro de enlaces, tablas de las antiguas, selectores largos y scripts que bajan a la vez (993); ver `docs/PARCHE_993_MASREALES.md`.  <!-- SOMA_993_MASREALES -->
las webs con mucho JavaScript responden antes: tocar una cosa ya no obliga a repasar la página entera (994); ver `docs/PARCHE_994_ALMOMENTO.md`.  <!-- SOMA_994_ALMOMENTO -->
las letras de cada web, con su grosor justo (fuentes variables), también las de contornos PostScript y las que van dentro de la hoja (995); ver `docs/PARCHE_995_LETRAS.md`.  <!-- SOMA_995_LETRAS -->
el texto de las webs ocupa lo mismo que en los demás navegadores: pares de letras que se acercan, ligaduras e iconos escritos con palabras (996); ver `docs/PARCHE_996_PARES.md`.  <!-- SOMA_996_PARES -->
arrancan las webs hechas con las herramientas más nuevas (Vite 8, Rolldown): sus módulos comparten variables que se llenan más tarde (997); ver `docs/PARCHE_997_ENLACES.md`.  <!-- SOMA_997_ENLACES -->
figma.com se abre entera; `border-image`, palabras pegadas a una nota que ya no se parten, calc() muy anidados y fechas y JSON al pie de la letra (998); ver `docs/PARCHE_998_REMATES.md`.  <!-- SOMA_998_REMATES -->
las webs hechas con muchos módulos pequeños cargan bastante antes: sus trozos se piden a la vez y no en fila; microsoft.com sale entera (999); ver `docs/PARCHE_999_MODULOS.md`.  <!-- SOMA_999_MODULOS -->
las webs grandes cargan bastante antes: el navegador habla HTTP/2 y pide todos los trozos de una web a la vez en vez de cinco en cinco (1000); ver `docs/PARCHE_1000_HTTP2.md`.  <!-- SOMA_1000_HTTP2 -->
el navegador mide la carga de cada web (cuándo se ve, cuándo termina, qué se ha pedido) y las páginas lo pueden consultar como en los demás navegadores (1001); ver `docs/PARCHE_1001_TIEMPOS.md`.  <!-- SOMA_1001_TIEMPOS -->
el navegador descifra las webs con las instrucciones que trae el procesador para eso (AES-NI), unas treinta veces más rápido que antes (1002); ver `docs/PARCHE_1002_CIFRADO.md`.  <!-- SOMA_1002_CIFRADO -->
las webs que cambian estilos desde sus scripts (casi todas las hechas con React) se comportan como en los demás navegadores: un valor que no vale se ignora y queda el de antes (1003); ver `docs/PARCHE_1003_CSSOM.md`.  <!-- SOMA_1003_CSSOM -->
arreglados los cierres inesperados del navegador en webs grandes, y muchas menos pausas en las páginas con muchos scripts (1004); ver `docs/PARCHE_1004_CIERRES.md`.  <!-- SOMA_1004_CIERRES -->
una hoja de estilo pedida por un script se descarga sin parar la página (YouTube) (1005); ver `docs/PARCHE_1005_HOJAS.md`.  <!-- SOMA_1005_HOJAS -->
las webs grandes usan las funciones de JavaScript del propio motor y no copias lentas: pausas hasta cuatro veces más cortas (1006); ver `docs/PARCHE_1006_NATIVOS.md`.  <!-- SOMA_1006_NATIVOS -->
arreglado un cierre del navegador en webs con muchas peticiones a la vez; YouTube y Twitch cargan mucho antes (1007); ver `docs/PARCHE_1007_FLUIDO.md`.  <!-- SOMA_1007_FLUIDO -->
Correos, MSN, RTVE, Renfe y AEMET se ven como en Chrome; imágenes a la medida de la pantalla y portadas con cientos de fotos (1008); ver `docs/PARCHE_1008_FIRME.md`.  <!-- SOMA_1008_FIRME -->
Instagram, Facebook, Threads, X y el reproductor web de Spotify se ven como en Chrome (1009); ver `docs/PARCHE_1009_SOCIAL.md`.  <!-- SOMA_1009_SOCIAL -->
`document.fonts` y `FontFace` de verdad; campos `#privados` propios de cada clase, como manda el lenguaje (1010); ver `docs/PARCHE_1010_LETRAS.md`.  <!-- SOMA_1010_LETRAS -->
canvas con sombras, filtros, tramas, todos los modos de mezcla y JPEG; direcciones `blob:` en imágenes, hojas de estilo y marcos (1011); ver `docs/PARCHE_1011_LIENZO.md`.  <!-- SOMA_1011_LIENZO -->
enlaces con `download`, archivos hechos por la propia página y adjuntos, a la carpeta Descargas (1012); ver `docs/PARCHE_1012_BAJAR.md`.  <!-- SOMA_1012_BAJAR -->
tablas que nunca se salen de su sitio, botones con el texto en medio, iconos a la medida de su caja (1013); ver `docs/PARCHE_1013_MEDIDAS.md`.  <!-- SOMA_1013_MEDIDAS -->
el motor de JavaScript suelto (`jsrun`) vuelve a tener `FontFace` (1014); ver `docs/PARCHE_1014_PRUEBASJS.md`.  <!-- SOMA_1014_PRUEBASJS -->
la prueba que lanza miles de programas al azar contra el JavaScript del navegador vuelve a funcionar (1015); ver `docs/PARCHE_1015_FUZZJS.md`.  <!-- SOMA_1015_FUZZJS -->
colocar imágenes muy anidadas ya no agota la memoria de trabajo del hilo (1016); ver `docs/PARCHE_1016_PILA.md`.  <!-- SOMA_1016_PILA -->
la prueba de fugas distingue mejor una caché de una fuga de verdad (1017); ver `docs/PARCHE_1017_PRUEBALARGA.md`.  <!-- SOMA_1017_PRUEBALARGA -->
las webs que solo hablan TLS 1.2 (El Mundo, Marca, Expansión…) ya abren, con el certificado comprobado igual (1018); ver `docs/PARCHE_1018_TLS12.md`.  <!-- SOMA_1018_TLS12 -->
las webs muestran su versión de escritorio y no la de móvil táctil (1019); ver `docs/PARCHE_1019_PORTADAS.md`.  <!-- SOMA_1019_PORTADAS -->
`docs/NAVEGADOR_SIGUE.md` dice qué va, qué falta y cómo seguir con el navegador (1020); ver `docs/PARCHE_1020_RELEVO.md`.  <!-- SOMA_1020_RELEVO -->
el buscador de la cabecera de Wikipedia, y los campos de las webs hechas con Vue, envían lo escrito (1021); ver `docs/PARCHE_1021_PROXY.md`.  <!-- SOMA_1021_PROXY -->
los botones y enlaces hechos con componentes web responden al pulsar su texto (1022); ver `docs/PARCHE_1022_RANURAS.md`.  <!-- SOMA_1022_RANURAS -->
el motor del navegador da la lista de lo que se puede pulsar en una página, base de los modos asistido y autónomo de `docs/NAVEGADOR_MODOS.md` (1023); ver `docs/PARCHE_1023_ELEMENTOS.md`.  <!-- SOMA_1023_ELEMENTOS -->
el núcleo que deja a un modelo manejar una web, con lo crítico decidido por SOMA y no por el modelo (1024); ver `docs/PARCHE_1024_AGENTE.md`.  <!-- SOMA_1024_AGENTE -->
el navegador tiene modo manual, asistido y autónomo, con un puntero propio para SOMA (1025); ver `docs/PARCHE_1025_MODOS.md`.  <!-- SOMA_1025_MODOS -->
el navegador tiene un botón para SOMA en la barra y el campo del panel se edita con ratón, selección, portapapeles y dictado con un clic (1026); ver `docs/PARCHE_1026_PANEL.md`.  <!-- SOMA_1026_PANEL -->
SOMA abre pestañas para comparar opciones, y un encargo para el navegador hecho a SOMA en el sistema se hace en su modo autónomo (1027); ver `docs/PARCHE_1027_PESTANAS.md`.  <!-- SOMA_1027_PESTANAS -->
el JavaScript de las webs gasta un 15 % menos de procesador al cargar: lo que usa una llamada se devuelve al acabar (1028); ver `docs/PARCHE_1028_AMBITOS.md`.  <!-- SOMA_1028_AMBITOS -->
se puede jugar mientras el navegador, o SOMA en él, trabaja detrás: ya no le quita cuadros al juego (1029); ver `docs/PARCHE_1029_JUEGO_FLUIDO.md`.  <!-- SOMA_1029_JUEGO_FLUIDO -->
las webs piden hojas, scripts y fuentes según llega su HTML y la red avanza aunque la página esté trabajando (1030); ver `docs/PARCHE_1030_PRECARGA.md`.  <!-- SOMA_1030_PRECARGA -->
el navegador reparte entre núcleos la decodificación de fotos y la recogida de memoria del JavaScript (1031); ver `docs/PARCHE_1031_NUCLEOS.md`.  <!-- SOMA_1031_NUCLEOS -->
Vídeos en las webs con MediaSource, dentro de la página; la red de los workers no para la página (1032); ver `docs/PARCHE_1032_VIDEO.md`.  <!-- SOMA_1032_VIDEO -->
Desplazamiento de las webs a tiras, sin repintar lo que ya estaba (1033); ver `docs/PARCHE_1033_COMPOSITOR.md`.  <!-- SOMA_1033_COMPOSITOR -->
Los cambios que solo se ven no recolocan la página (1034); ver `docs/PARCHE_1034_REPINTA.md`.  <!-- SOMA_1034_REPINTA -->
En el navegador, la respuesta de SOMA se ve mientras la escribe, se puede parar y se le puede seguir preguntando (1035); ver `docs/PARCHE_1035_CONVERSA.md`.  <!-- SOMA_1035_CONVERSA -->
Las webs largas responden antes: al cambiar algo solo se recoloca ese trozo (1036); ver `docs/PARCHE_1036_RECOLOCA.md`.  <!-- SOMA_1036_RECOLOCA -->
En el navegador, los vídeos y cualquier página se ven a pantalla completa (1037); ver `docs/PARCHE_1037_COMPLETA.md`.  <!-- SOMA_1037_COMPLETA -->
Las webs cargan con menos trabajo (rtve.es, la mitad) y va bien una forma corriente de escribir JavaScript que se quedaba a medias (1038); ver `docs/PARCHE_1038_DEPRISA.md`.  <!-- SOMA_1038_DEPRISA -->
Los reproductores de Dailymotion y Vimeo arrancan, y los vídeos de las webs llevan subtítulos (1039); ver `docs/PARCHE_1039_REPRODUCTORES.md`.  <!-- SOMA_1039_REPRODUCTORES -->
Se puede entrar en webs que preguntan por un certificado de cliente, como alsa.es (1040); ver `docs/PARCHE_1040_CERTCLIENTE.md`.  <!-- SOMA_1040_CERTCLIENTE -->
Una vuelta a ring 3 que falla ya no detiene el sistema (773, issue #1); ver `docs/PARCHE_773_IRET.md`.  <!-- SOMA_773_IRET -->
El Deconstructor de Game Boy explora por ramas, sigue todo el código y cuenta su cobertura (774); ver `docs/PARCHE_774_DECO_COMPLETO.md`.  <!-- SOMA_774_DECO_COMPLETO -->
El Deconstructor de Game Boy saca también los gráficos que no se vieron al jugar (775); ver `docs/PARCHE_775_DECO_GRAFICOS.md`.  <!-- SOMA_775_DECO_GRAFICOS -->
El de Mega Drive hace lo mismo: explora por ramas, sigue las tablas de saltos del 68000, saca los gráficos que no se vieron y deja `cobertura.txt` (776); ver `docs/PARCHE_776_DECO_MD_COMPLETO.md`.  <!-- SOMA_776_DECO_MD_COMPLETO -->
Y la NES ya se puede deconstruir, con todo lo anterior (777); ver `docs/PARCHE_777_DECO_NES.md`.  <!-- SOMA_777_DECO_NES -->
Y la Master System y la Game Gear (778); ver `docs/PARCHE_778_DECO_SMS.md`.  <!-- SOMA_778_DECO_SMS -->
Y la Super Nintendo, con la música en SPC (779); ver `docs/PARCHE_779_DECO_SNES.md`.  <!-- SOMA_779_DECO_SNES -->
Y la PC Engine, con los sprites de 16x16 editables (780); ver `docs/PARCHE_780_DECO_PCE.md`.  <!-- SOMA_780_DECO_PCE -->
Y la Game Boy Advance, en ARM y en Thumb (781); ver `docs/PARCHE_781_DECO_GBA.md`.  <!-- SOMA_781_DECO_GBA -->
Y la Atari 2600, con los dibujos de los jugadores editables (782); ver `docs/PARCHE_782_DECO_A26.md`.  <!-- SOMA_782_DECO_A26 -->
Y la SG-1000, con los patrones del TMS9918 editables (783); ver `docs/PARCHE_783_DECO_SG.md`.  <!-- SOMA_783_DECO_SG -->
Y los cartuchos del MSX, con C-BIOS (784); ver `docs/PARCHE_784_DECO_MSX.md`.  <!-- SOMA_784_DECO_MSX -->
Y la ColecoVision, con tu BIOS (785); ver `docs/PARCHE_785_DECO_CV.md`.  <!-- SOMA_785_DECO_CV -->
Y el Atari 7800, con las páginas de MARIA en hojas editables (786); ver `docs/PARCHE_786_DECO_A78.md`.  <!-- SOMA_786_DECO_A78 -->
Y la Neo Geo (.neo), con los sprites y la capa fija editables (787); ver `docs/PARCHE_787_DECO_NG.md`.  <!-- SOMA_787_DECO_NG -->
Y la WonderSwan y la Color, con su V30MZ (788); ver `docs/PARCHE_788_DECO_WS.md`.  <!-- SOMA_788_DECO_WS -->
Y el Atari Lynx, con sus sprites editables (789); ver `docs/PARCHE_789_DECO_LYNX.md`.  <!-- SOMA_789_DECO_LYNX -->
Y el 32X, con la 68000 y los dos SH-2 en la misma carpeta (790); ver `docs/PARCHE_790_DECO_32X.md`.  <!-- SOMA_790_DECO_32X -->
Y el Commodore 64 (cartuchos, programas, cintas y discos), con tu KERNAL (791); ver `docs/PARCHE_791_DECO_C64.md`.  <!-- SOMA_791_DECO_C64 -->
Y el Amstrad CPC (instantáneas y discos), con tu ROM del sistema (792); ver `docs/PARCHE_792_DECO_CPC.md`.  <!-- SOMA_792_DECO_CPC -->
Y la Neo Geo Pocket (y la Color), con su TLCS-900/H (793); ver `docs/PARCHE_793_DECO_NGP.md`.  <!-- SOMA_793_DECO_NGP -->

Se juegan con el teclado o con **mandos USB** (los HID, como DualShock 4, DualSense, 8BitDo o los genéricos, y los Xbox 360 y
Xbox One / Series por cable; dos jugadores). El botón **Mandos** muestra los conectados, el mando en vivo y deja cambiar cada
botón pulsándolo en el mando (se guarda en `/etc/mandos.conf`).  <!-- SOMA_382_MANDOS -->
El **mando de PS5 (DualSense)** y el DualShock 4 van por cable USB con sus nombres de botones, y su barra de luz dice el
jugador (azul el 1, roja el 2).  <!-- SOMA_383_DUALSENSE -->
Las ROM se copian desde el ordenador en la carpeta **`roms`** de la partición **MODELOS** del pendrive de SOMA (en SOMA,
`/modelos/roms`; se pueden hacer subcarpetas como `roms/snes`). También valen `/usuario/roms` y cualquier carpeta de otro
pendrive (`/usb/<etiqueta>`, FAT32 o exFAT). Consolas las lista solas en «En tus carpetas»; también se abren con
`megadrive <ruta>`.  <!-- SOMA_384_ROMS_USB --> <!-- SOMA_385_ROMS_MODELOS -->
La ventana abre en la **Juegoteca**: las fichas de cada consola y de sus juegos (las tengas o no), tus juegos como carátulas,
por consola, favoritos o jugados hace poco, con buscador, filtro por género y orden; en la ficha de cada juego, su sinopsis, tu
nota del 1 al 10, el estado, el tiempo jugado y tus notas (se guardan en `/etc/juegoteca.txt`).  <!-- SOMA_697_JUEGOTECA_VENTANA -->
Las **carátulas** salen de una carpeta `caratulas` junto a tus ROM (valen las de libretro tal cual) o de una imagen con el nombre
de la ROM a su lado; las que falten se pueden descargar de libretro-thumbnails con *Descargar carátulas* o
`megadrive caratulas descarga`.  <!-- SOMA_698_CARATULAS -->
El catálogo de cada consola está **completo**: todos los juegos que salieron (18 409 de las 25 consolas, de No-Intro y MAME por
libretro-database), con año, estudio, género y el nombre exacto de su carátula, para que la descarga acierte; encima, 1 510 fichas
escritas aquí con sinopsis y curiosidades (las demás llevan un resumen del catálogo) (`megadrive caratulas descarga todo` baja las de todo el catálogo).  <!-- SOMA_714_JUEGOTECA_COMPLETA -->
Desde la terminal: `megadrive juegoteca [consola|favoritos]`, `megadrive busca <texto>`, `megadrive nota <juego> <1-10>`,
`megadrive favorito <juego>`, `megadrive estado <juego> terminado` y `megadrive apunta <juego>: <texto>`.  <!-- SOMA_701_JUEGOTECA_ORDENES -->

Todas tienen **10 ranuras de partidas** (F5 guardar, F8 cargar, F6/F7 cambiar de ranura), la **memoria del cartucho** que se
guarda sola (en `/md`, `/sms`, `/gg`, `/nes` o `/snes`), **región** automática o forzada (Japón, América, Europa = PAL), pausa
(Esc), reinicio (Tab), «Ajustar» a la ventana y el botón **Controles** con las teclas de cada consola:

| Tecla | Mega Drive | Master System / Game Gear | NES | Super Nintendo | Atari 2600 |
|---|---|---|---|---|---|
| Flechas | cruceta | cruceta | cruceta | cruceta | palanca |
| S | B | botón 1 | B | B | botón |
| D | C | botón 2 | A | A | botón |
| A | A | botón 1 | B | Y | botón |
| W / Q / E | Y / X / Z (mando de 6) | — | — | X / L / R | dificultad 2 / dificultad 1 / color o B-N |
| Intro | Start | pausa (Start en Game Gear) | Start | Start | Reset de la consola |
| Mayús derecha | Modo | reset | Select | Select | Select de la consola |

El botón **Imagen** cambia cómo se ve: nítida, suave, líneas de barrido, **CRT** (con máscara de apertura, curvatura y
viñeta), LCD o píxel art (Scale2x/3x); se calcula en el proceso aislado de cada partida.  <!-- SOMA_695_FILTROS -->

Con el **Atari 2600**, encima del juego aparecen los interruptores de la consola (Reset, Select, las dos dificultades y
color o blanco y negro), los **paddles** se juegan con el ratón y se puede elegir NTSC, PAL o SECAM.  <!-- SOMA_691_ATARI_MANDOS -->

Las consolas que necesitan la BIOS de la máquina de verdad (ColecoVision, Amstrad CPC y Commodore 64) lo dicen **antes**
de jugar: un punto ámbar en su icono y, en su ficha, qué archivo falta y dónde ponerlo. SOMA no las trae porque tienen derechos de
autor. La Game Boy Advance, la Neo Geo, la Neo Geo Pocket, el Neo Geo CD y el Mega-CD funcionan con una BIOS propia de SOMA.  <!-- SOMA_747_GUIA -->

Lo que aún no: los cartuchos de Super Nintendo con chips especiales (Super FX, SA-1, DSP-1...), que al abrirlos dicen qué chip
llevan, los mapeadores de NES menos comunes (MMC5, VRC...) y las recreativas.

Para pasar también las pruebas públicas (no van en el repositorio):

        make test NES_PRUEBAS=/ruta/a/nes-test-roms
        python3 tools/sst_convierte.py 65816  SingleStepTests/65816/v1  /tmp/sst65
        python3 tools/sst_convierte.py spc700 SingleStepTests/spc700/v1 /tmp/sstspc
        make test SNES_PRUEBAS="--sst65 /tmp/sst65 --sstspc /tmp/sstspc"

---

## 🎼 Partituras  <!-- SOMA_451_PARTITURAS -->

La aplicación **Partituras** (icono «PARTITURAS», con lo multimedia, u orden `partitura`) es un editor de partituras al estilo de
Encore con su propio **sintetizador MIDI** (32 voces, sin coma flotante: piano, órgano, cuerda pulsada, cuerdas, coro, metales,
lengüetas, flauta, sintetizador y batería).

- **Escribir**: en *modo escritura* (N) se pone la nota con un clic en el pentagrama (se ve una nota fantasma bajo el ratón) o con el
  teclado como en MuseScore: **A–G** la nota (en la octava más cercana), **1–7** la figura (7 redonda … 1 semifusa), **.** puntillo,
  **0** silencio, **Mayús+letra** añade la nota al acorde, **+ / - / =** sostenido, bemol, becuadro, **↑ ↓** un semitono,
  **Ctrl+↑ ↓** una octava, **T** una nota igual ligada, **Supr** la borra, **← →** de figura en figura (**Ctrl** de compás en
  compás), **Tab** cambia de pentagrama. Lo que no cabe en el compás sigue en el siguiente, ligado.
- **Grabar en tiempo real** (R o el botón rojo): un compás de cuenta con metrónomo y a tocar con el teclado del ordenador como
  piano (A S D F G H J K L teclas blancas, W E T Y U O P las negras; Z/X octava). Al parar se escribe ajustado a corcheas,
  semicorcheas o fusas.
- **Reproducir** (Espacio): tempo, volumen, repeticiones, ligaduras, dinámicas, staccato y acentos; metrónomo opcional; la
  partitura sigue a lo que suena. Sin tarjeta de sonido, el cursor avanza igual.
- **Arreglos y maquetación**: compás y armadura desde cualquier compás, tempo, repeticiones, doble barra, **transportar** (con el
  cifrado), **compases por sistema**, ver o **extraer una parte**, añadir y quitar pentagramas (24 instrumentos, batería en el
  canal 10 con cada sonido en su sitio), **cifrado de acordes**, **letra** (Intro pasa a la nota siguiente), dinámicas
  (ppp … fff), staccato, acento, tenuto, calderón, tresillos y **tablatura de guitarra**.
- **Archivos**: `.spt` (texto), **MIDI** (abrir y exportar) y **MusicXML** (para MuseScore, Finale o Sibelius). Los `.spt`, `.mid`
  y `.musicxml` se abren con doble clic en Archivos. Deshacer y rehacer (Ctrl+Z / Ctrl+Y).
- Orden: `partitura` | `partitura nueva piano|voz|guitarra|cuarteto|rock|coro` | `partitura abre <ruta>` |
  `partitura guarda <ruta.spt|.mid|.musicxml>` | `partitura toca` | `partitura para` | `partitura transporta <semitonos>`.
- **Componer con la IA** (menú **IA** o tecla **I**; también desde el orbe): «crea una melodía allegro en do mayor con un compás de
  3 por 4 y doce compases» y la música aparece escrita en el pentagrama, lista para oírla. El modelo la escribe en notación **ABC**;
  SOMA la lee, comprueba que cada compás sume lo que debe y que estén los compases pedidos y, si algo no cuadra, se lo devuelve
  una vez diciéndole exactamente qué falla. Con una partitura abierta se le puede pedir que la **continúe**, le **añada un
  acompañamiento** o **una segunda voz**, ponga el **cifrado** o haga una **variación**; Ctrl+Z lo deshace. También abre y exporta
  **ABC** (`.abc`) y la orden `partitura ia <petición>`.  <!-- SOMA_463_PARTITURA_IA -->

El teclado MIDI USB todavía no está soportado: para grabar se usa el teclado del ordenador.

## 💾 Almacenamiento Persistente (SOMAFS02)

- VirtIO-BLK: Controlador de bloques de bajo nivel sobre disco físico virtual de 16 MiB.
- SOMAFS02: Sistema de archivos con 64 inodos, hasta 16 KiB por archivo, sincronización transaccional (dirty tracking) y partición de fábrica.
- SRCFS: Empaquetador que almacena el código fuente del kernel en sectores reservados para auto-inspección en tiempo de ejecución.
  Desde el parche 607 las fuentes viajan además como módulo de arranque (`fuentes.srcfs`, en la ISO y dentro de BOOTX64.EFI):
  sin el límite de 4 MiB y 1023 archivos, y también en el pendrive (antes allí la región quedaba vacía).  <!-- SOMA_607_FUENTES -->
- SRCFS: desde el 426 los archivos van seguidos, sin empezar cada uno en un sector nuevo (los discos antiguos se siguen leyendo).  <!-- SOMA_430_GITHUB -->
- SRCFS: desde el 453 las fuentes van juntas en bloques de ~512 KiB comprimidos con LZMA (el de xz), con CRC-32 por bloque; se descomprimen en el servicio aislado zdec. Caben con ~870 KiB de sobra.  <!-- SOMA_453_SRCFS_LZMA -->
- Programas grandes (x86_64): desde el 643 la IA local, el reproductor de vídeo, el navegador aislado, la voz, JavaScript, C y Python, y el modelo del traductor de órdenes, van en el módulo de arranque `programas.mod` (junto a `soma.elf` en la ISO, en el pendrive y dentro de `BOOTX64.EFI`). El núcleo solo acepta el módulo con el que se compiló (SHA-256 de cada programa). Si falta, el sistema arranca igual y esos programas dicen que no están.  <!-- SOMA_643_PROGRAMAS_MODULO -->
- Singularity Loop: Mecanismo donde el agente puede proponer parches de código C (SEARCH / REPLACE), reiniciar en modo prueba canaria y validar o revertir el parche automáticamente. Cada parche se enseña y se confirma; con `--sin-aprobar` (sin nadie delante) solo se admiten cambios en `src/apps`, `src/ui` y `src/lang`.  <!-- SOMA_392_PARCHES_IA -->

---

## 🍓 Raspberry Pi 5 (BCM2712 + RP1)

| Componente | Estado | Probado en placa |
|---|---|---|
| Arranque (EL2 → EL1, MMU y cachés, GIC-400, temporizador 1 kHz) | ✅ | Sí |
| HDMI: consola de texto desde el arranque y escritorio `vsoma` a la resolución del monitor | ✅ | Sí |
| USB (los dos xHCI del RP1): teclado, ratón, hubs, discos USB | ✅ | Sí |
| Ventilador (GPIO45 del RP1) | ✅ (al 100 %, sin regulación) | Sí |
| Tarjeta SD (SDHCI) con FAT16/FAT32 | ✅ | Sí |
| PCIe (Broadcom STB), enlace con el RP1 | ✅ | Sí |
| Ethernet (Cadence GEM del RP1) con negociación del PHY | ✅ en emulador | No |
| GPIO 0..27 (comando `gpio`) | ✅ en emulador | No |
| LED verde de actividad (latido) | ⚠️ dirección sin verificar | No |

Detalles técnicos y la historia de cada corrección en [`docs/ESTABILIDAD.md`](docs/ESTABILIDAD.md) (parches 058-078). Nota sobre el vídeo: el firmware de la Pi 5 da una pantalla de 16 bits (RGB565) y contesta con el modo pedido aunque no lo aplique; SOMA calcula la geometría real con la pitch y el tamaño del buffer.

---

## 🚀 Puesta en Marcha

Requisitos en el equipo anfitrión: Python 3, Docker y QEMU (`qemu-system-x86_64` y/o `qemu-system-aarch64`). La compilación se hace en contenedores Docker (`soma-toolchain`), no hace falta instalar compiladores.
Para compilar sin Docker hacen falta `gcc`, `g++` (con su `libstdc++` estática), `make`, `grub-pc-bin`, `xorriso` y `mtools`; la CI comprueba las dos formas.  <!-- SOMA_339_GITHUB -->
La máquina virtual necesita al menos 64 MiB de RAM (lo normal es darle 512 MiB o más); con menos, el menú de arranque lo dice.  <!-- SOMA_543_RAM_MINIMA -->

1. Clonar el repositorio:

        git clone https://github.com/mlalejandre/x86-soma.git
        cd x86-soma

2. Elegir destino con el menú o con `-t`:

        python3 ejecutar.py                  # menú interactivo
        python3 ejecutar.py -t x86_64        # PC x86_64 en QEMU (por defecto)
        python3 ejecutar.py -t virt          # ARM64 en QEMU virt

   | Destino | Qué hace |
   |---|---|
   | `x86_64` | Compila y arranca en QEMU x86_64 |
   | `virt` | Compila y arranca en QEMU ARM64 `virt` |
   | `pi5-qemu` | Construye la Pi 5 emulada (imagen Docker, una vez, ~20-40 min) |
   | `pi5` | Arranca en la Pi 5 emulada (USB en PCIe1) |
   | `pi5-rp1` | Pi 5 emulada con RP1 simulado: USB, Ethernet y GPIO como en la placa |
   | `pi5-img` | Solo compila `build/aarch64/kernel_2712.img` |
   | `pi5-sd` | Genera `soma_pi5_sd.img` para una Pi 5 real |

   `-a x86_64|aarch64` sigue funcionando por compatibilidad.

3. Dashboard web (x86_64 y `pi5-rp1`): http://localhost:8090/

4. Pruebas (en el anfitrión, con ASan/UBSan):  <!-- SOMA_377_GITHUB -->

        make test              # toda la batería, en serie (la referencia)
        make test-rapido       # la misma batería en paralelo y con caché de compilación
        make ci                # lo que comprueba GitHub: make test STRICT=1 y la auditoría
        make test-aarch64      # arranca la imagen aarch64 y le escribe órdenes por la consola serie

   Las de las consolas aceptan además las pruebas públicas de la comunidad (`NES_PRUEBAS`, `SNES_PRUEBAS`; ver *Consolas*).  <!-- SOMA_381_GITHUB -->
   Las de El Minero que escriben en NTFS necesitan las herramientas de ntfs-3g (`mkntfs`, `ntfscat`, `ntfsfix`, `ntfsresize`) y
   las de ext4, e2fsprogs; sin ellas, en un Mac, se omiten. `make ARCH=x86_64 soak-check` usa SOMA un rato seguido en QEMU y
   falla si se pierde o se corrompe memoria (también en la CI).  <!-- SOMA_430_GITHUB -->
   `make ARCH=x86_64 perf-check` mide en QEMU cuánto descansa la CPU, cuántas veces por segundo despierta el sistema y la
   memoria que cuesta cada aplicación (`tools/perfil_reposo.py`; `PERF_TODAS=1` las mide todas).  <!-- SOMA_539_MEDIDA_BASE -->
   `make pixeles-ref` antes de un cambio y `make pixeles-check` después comprueban que ninguna pantalla cambia ni un píxel.  <!-- SOMA_544_PIXELES_IGUALES -->

5. Controles básicos de la interfaz:
    - Escribir en cualquier momento: el orquestador captura el texto directamente.
    - Tecla X: alterna la visibilidad del dock orbital de iconos.
    - ESC: cierra o minimiza la ventana activa hacia el escritorio cósmico.

### En una Raspberry Pi 5 real

1. Generar la imagen (descarga el DTB oficial de la Pi 5 la primera vez):

        python3 ejecutar.py -t pi5-sd

2. Grabar `soma_pi5_sd.img` en una microSD con Raspberry Pi Imager ("Usar personalizada") o balenaEtcher.
3. Conectar monitor por micro-HDMI, teclado y ratón USB, y encender. El arranque se ve en pantalla.
4. En la consola, `vsoma` abre el escritorio gráfico.

Comandos útiles en la placa:

| Comando | Para qué |
|---|---|
| `vsoma` | Abrir el escritorio gráfico |
| `hdmi` / `hdmi swap` | Ver el modo de pantalla / intercambiar rojo y azul |
| `usb`, `blk`, `fat ls sd0` | Dispositivos USB, discos y ficheros de la SD |
| `fan on`, `fan off`, `fan inv` | Ventilador |
| `placa` | Modelo, memoria y revisión de la Raspberry |
| `wifi prueba` | Wi-Fi (fase 1, en pruebas): enciende el chip, lo identifica y carga su firmware desde `/wifi` de la SD |
| `wifi scan`, `wifi conectar <red> <clave>` | Redes Wi-Fi cercanas y conexión WPA2 (escrito, pendiente de probar en placa) |
| `dhcp` | Pide dirección IP al router |
| `cpus`, `cpus prueba` | Núcleos del procesador y prueba de cálculo en paralelo |
| `netif`, `netif usar wlan0` | Interfaces de red (Ethernet, Wi-Fi) y cambio entre ellas |
| `wpa`, `wpa psk <ssid> <clave>` | Autoprueba de la criptografía WPA2 y clave de una red |
| `eth`, `ping 10.0.2.2` | Ethernet (verificada en emulador) |
| `gpio`, `gpio N out`, `gpio N 1` | Pines GPIO del RP1 |
| `pci`, `threads` | Bus PCIe y planificador |

Consola serie opcional: conector UART de depuración, 115200 8N1.

### Pi 5 emulada (sin placa)

    python3 ejecutar.py -t pi5-qemu      # una vez
    python3 ejecutar.py -t pi5-rp1

La pantalla se abre en el navegador (http://localhost:6080/) y la consola serie queda en el terminal (salir: Ctrl+A y X). Variables: `SOMA_PI5_RAM`, `SOMA_PI5_CPUS`, `SOMA_PI5_GUI=0`, `SOMA_PI5_USB=0|kbd`, `SOMA_PI5_NET=0`.

---

## 📂 Estructura del Proyecto

    soma/
    ├── Dockerfile          # Toolchain de compilación cruzada reproducible
    ├── Makefile            # Reglas de construcción para x86_64 y AArch64
    ├── ejecutar.py         # Runner maestro con soporte multi-arquitectura
    ├── zim_a_soma.py       # prepara la Wikipedia (.zim de Kiwix) para SOMA en el ordenador  <!-- SOMA_535_WIKI_PC -->
    ├── grub/               # Configuración de arranque GRUB Multiboot
    ├── src/
    │   ├── arch/           # HAL: arranque, IDT/GIC, MMU, PMM; aarch64: PCIe, RP1, xHCI, GEM, SDHCI, HDMI
    │   ├── core/           # Kernel, planificador KThreads, mutex, heap
│   │                   # ntfs, ext4, fat, exfat (leer), ext4w y ntfsw (escribir con cuidado), minero_* y llavero  <!-- SOMA_430_GITHUB -->
    │   ├── drivers/        # VirtIO-NET, VirtIO-BLK, Framebuffer BGA, Ratón
    │   ├── fs/             # SOMAFS02, VFS virtual, BM25 y SRCFS
    │   ├── net/            # Pila IP, TCP, UDP, ARP, DNS, cliente HTTP y HTTPD
    │   ├── ui/             # Escritorio Her-Aura, compositor 2D y consola
    │   ├── apps/           # Browser, Paint, Notepad, File Manager, MemView, Layout, Noticias, Discos, Agentes,
    │   │                   # Contactos, Hoja, Procesador, Calculadora (motor mate_*), SSH, VPN, Mega Drive (md_*)
    │   │                   # Compresor (arc_*), Partituras (partitura_*, sinte), Wikipedia (wiki, swk, zim), Red local (red),
    │   │                   # problemas paso a paso (problema, magnitudes, mate_tex)  <!-- SOMA_467_GITHUB -->
│   │                   # El Minero (minero, minero_gui)  <!-- SOMA_430_GITHUB -->
    │   ├── user/           # Programas de ring 3: servicios aislados (netsvc, leesvc, mimesvc...), python, cc, js, ia
    │   ├── fonts/          # Rasterizador vectorial TrueType e iconos
    │   └── agent/          # Agentes ReAct, integración LLM, shell y LCM (lcm_*.inc)
    ├── tools/pi5/          # Pi 5 emulada (QEMU raspi5b + RP1 simulado) y generador de la SD
    ├── tools/lcm_ordenes/  # LCM: entrenar, medir y exportar el traductor
    ├── tools/exporta_para_claude.py   # .txt para preparar un parche con Claude
    ├── CLAUDE.md           # guía del proyecto para trabajar con Claude (estructura, compilar, pruebas, parches)  <!-- SOMA_467_GITHUB -->
    ├── tests/              # Pruebas en el host (ASAN/UBSAN) de las capas puras
    └── docs/               # PARCHE_NNN_*.md (uno por parche; índice en docs/INDICE.md), ESTABILIDAD.md, navegador, diseño

---

## 🐍 Python en SOMA

SOMA trae **Python 3** (MicroPython 1.30, en `third_party/micropython`, licencia MIT) como un programa más de ring 3: un error
o un bucle infinito en un script nunca tumba el sistema. Solo en x86_64 (en aarch64 aún no hay procesos de usuario).

```
python                      # modo interactivo (>>>); exit() para salir
python hola.py uno dos      # ejecuta /workspace/hola.py con sys.argv = ['hola.py', 'uno', 'dos']
python -c "print(2**100)"   # una línea de código
```

En el **Terminal** del escritorio la salida aparece al momento, lo que escribes va a `input()` y **Esc** detiene el script.

**Ventanas, ratón y teclado** con `soma.win`, la misma ventana que usan los programas SOMA-LANG:

```python
from soma import win
import time

win.create("Hola", 320, 200)
n = 0
while win.active():                      # False cuando se cierra (también con Esc)
    m = win.mouse()                      # m.x, m.y, m.clicked, m.button, m.inside
    if m.clicked: n += 1
    if win.key() == win.UP: n += 10      # win.UP/DOWN/LEFT/RIGHT, 10 Intro, 32 espacio, ord('a')...
    win.clear(0x101828)
    win.text(20, 30, "Clics: " + str(n), 0xFFFFFF)
    win.rect(20, 80, 120, 40, 0x2563EB); win.circle(220, 100, 30, win.rgb(220, 38, 38))
    win.present()
    time.sleep_ms(16)
```

También `win.line`, `win.pixel`, `win.size()` y `win.close()`. **SOMA Studio → Crear con IA** puede escribir el programa
en Python (botón *Python* junto a *Lenguaje*, o «en Python» en la descripción): el programador lo comprueba con el
intérprete de verdad antes de guardarlo y *Probar* lo lanza en el Terminal. Lo mismo con la orden `programa archivo.py ...`.

Qué hay: enteros de precisión ilimitada, `float` doble, cadenas, listas, diccionarios, clases, excepciones, generadores,
`import` de tus `.py` de `/workspace`, `open()` (texto; lee el VFS y escribe solo en `/workspace`), `input()`, y los módulos
`math`, `cmath`, `random`, `json`, `re`, `time`, `struct`, `collections`, `heapq`, `binascii`, `array`, `io`, `sys`, `gc`,
`errno` y `soma` (`leer`, `escribir`, `existe`, `reloj`, `ms`, `dormir`, `win`). No hay `os`, red ni hilos; las rutas privadas
(`/etc`, `/agent`, `/mem`...) no se pueden leer. Memoria del intérprete: 6 MiB. Plazo: 10 minutos por script (8 horas en modo
interactivo). La prueba automática está en `tests/prueba_python_237.py`.

<!-- SOMA_265_CC -->
## ⚙️ C en SOMA (TinyCC)

SOMA trae un **compilador de C**: TinyCC (en `third_party/tinycc`, licencia LGPL 2.1) con una biblioteca de C propia, como un
programa más de ring 3, igual que Python. Solo en x86_64.

```
cc hola.c                   # compila /workspace/hola.c -> /workspace/hola.elf
cc -run hola.c uno dos      # compila y ejecuta con argumentos
cc -run hola.elf            # ejecuta uno ya compilado
cc a.c b.c -o juego.elf     # varios archivos (-c, -w, -Dnombre=valor, -Iruta, -heap MiB)
```

Ventanas con `#include <soma.h>` (`soma_win_create`, `soma_win_clear`, `soma_win_rect`, `soma_win_text`, `soma_win_mouse`,
`soma_win_key`, `soma_win_present`...), la misma ventana que SOMA-LANG y Python. La biblioteca tiene `stdio` (con archivos del
VFS: se escribe solo en `/workspace`), `stdlib`, `string`, `ctype`, `math`, `time`, `setjmp`, `wchar` y atómicos; `printf` y
`strtod` dan exactamente lo mismo que glibc. Cada programa tiene 12 MiB (8 de memoria dinámica y 1 de pila). En el Terminal,
**Esc** lo para. **SOMA Studio → Crear con IA** también escribe C (botón *C*, o «en C» en la descripción) y lo comprueba con el
compilador de verdad. Detalles en `docs/PARCHE_265_CC.md`; pruebas: `make pruebas-cc` y `tests/prueba_cc_265.py` (QEMU).

## 🎙️ Voz a texto (whisper.cpp)

SOMA transcribe audio en español **sin conexión**, con [whisper.cpp](https://github.com/ggml-org/whisper.cpp) (MIT) como
proceso de usuario con AVX2. Solo en x86_64 (el T480s y QEMU con `-cpu max`).

1. **Descarga el modelo** `ggml-base-q5_1.bin` (60 MB, multilingüe) de <https://huggingface.co/ggerganov/whisper.cpp>.
   Más preciso pero unas 3 veces más lento: `ggml-small-q5_1.bin` (181 MB). Los `.en` solo entienden inglés.
2. **Cópialo al pendrive**, en una carpeta `MODELOS` de la unidad *SOMA* (o deja el archivo en la carpeta `modelos/` del
   proyecto y `ejecutar.py -t t480s-usb` lo copia solo).
3. **En SOMA**, una sola vez: `voz instalar` (lo copia al almacén, en `/modelos`).
4. **Transcribe**:
   - en la *Grabadora*: elige una grabación y pulsa **Transcribir** (o la tecla `T`). El texto sale en pantalla, se puede
     copiar y se guarda junto al audio (`/grabaciones/grab_N.txt`);
   - en el terminal: `voz ultima` (la última grabación) o `voz /grabaciones/grab_3.wav`. Opciones: `-T` marcas de tiempo,
     `-l en` otro idioma, `-C` ventana completa de 30 s (algo más preciso en audios cortos, más lento), `-v` detalles.

     `-b 1` decodificación voraz (más rápida; por defecto búsqueda en haz de 5), `-V` sin recortar silencios.

**Dictado en todo el sistema (pulsar para hablar):** mantén pulsada la tecla **Alt** izquierda mientras hablas y suéltala al
terminar. El texto se escribe donde esté el cursor, igual que si lo tecleases: el orbe, el terminal, las notas, el editor de
programas o cualquier campo de texto. En el orbe, además, se envía a SOMA. Mientras se graba aparece abajo "Escuchando" con el
nivel del micrófono y, al soltar, "Transcribiendo...".
- Un toque corto de Alt sigue abriendo el orbe; Alt + otra tecla es un atajo normal (no se graba nada).
- **Esc** cancela mientras graba. Máximo 2 minutos por dictado.

**Elegir el modelo (Ajustes > Voz, o `voz modelo rapido|preciso|maximo`):**

| Nivel | Archivo (whisper.cpp) | Tamaño | Velocidad |
|---|---|---|---|
| Rápido | `ggml-base-q5_1.bin` | ~60 MB | la de siempre |
| Preciso (recomendado) | `ggml-small-q5_1.bin` | ~190 MB | ~3 veces más lento |
| Máxima precisión | `ggml-large-v3-turbo-q5_0.bin` | ~575 MB | ~8-10 veces más lento |

Se descargan de `huggingface.co/ggerganov/whisper.cpp` y se copian en la carpeta `MODELOS` del pendrive, junto al de
siempre. En Ajustes > Voz se ve cuál está instalado o en el pendrive; **Instalar desde el pendrive** lo copia al almacén (si
no, se instala solo la primera vez que se dicta). Si el elegido no está, se usa el instalado más parecido. La elección se
guarda en `/etc/voz.conf`. El nivel se deduce del nombre (base/tiny, small/medium, large/turbo), así que sirven otras
variantes (`q5_0`, `q8_0`...).

**Contra las alucinaciones de whisper** (inventar frases con silencio o ruido, "Subtítulos por la comunidad de Amara.org",
"Gracias por ver", bucles que repiten lo mismo):
- un detector de voz por energía con umbral adaptado al ruido: sin voz no se reconoce nada, y con voz se recortan los silencios
  del principio y del final y se acortan las pausas largas;
- decodificación conservadora: búsqueda en haz, sin texto anterior como contexto, sin tokens de "no habla" (música, aplausos),
  y los umbrales de OpenAI para repetir con más temperatura o descartar un tramo sin voz;
- cada tramo se descarta si es probable que no haya voz y su confianza es baja, si es una frase típica de subtítulos, o si es
  una frase corta dudosa ("Gracias.", "Música."); se quitan las anotaciones (`[Música]`, `(risas)`, ♪) y las repeticiones en bucle.
- contra los bucles de repetición (la misma frase escrita varias veces): un bloque de 4 o más palabras repetido seguido se deja
  una sola vez, también entre tramos y con una copia a medias al final; hay un tope de tokens según lo que dura el audio; y si el
  resultado huele a bucle (repetía, o más de 5,5 palabras por segundo), se vuelve a reconocer con la ventana de audio completa,
  que es donde whisper entra menos en bucle.

El reconocimiento usa varios núcleos (hasta 4 hilos de cálculo en los núcleos libres). Con el modelo base, 7 segundos de voz se transcriben en ~1,5 s con un hilo en el ordenador de pruebas; con 4 hilos, bastante menos. Acepta WAV PCM de
8/16/24/32 bits o float, mono o estéreo, a cualquier frecuencia (se pasa a 16 kHz con un filtro sinc). En QEMU funciona pero
es muy lento, porque emula AVX2: para probar en el ordenador está `make voz-host ARCH=x86_64` (ver
`third_party/whisper/LEEME_SOMA.md`).

## 🔊 Texto a voz (voces de Piper)

**Notas → Leer en voz alta** lee el documento (o lo seleccionado) con una voz neuronal, sin conexión. El botón pasa a
**Parar lectura** mientras habla. También desde el terminal: `habla Hola, ¿qué tal?`, `habla parar`, `habla` (estado).

1. Descarga una voz de [Piper](https://huggingface.co/rhasspy/piper-voices/tree/main/es): los **dos** archivos, el `.onnx` y
   su `.onnx.json`. Para español de España, `es_ES-davefx-medium` (hombre, ~63 MB); de América, `es_MX-claude-high` o
   `es_AR-daniela-high` (mujer). Las calidades `x_low`, `low`, `medium` y `high` funcionan; `medium` es el mejor equilibrio.
2. Cópialos en la carpeta `MODELOS` del pendrive (junto al modelo de whisper). La primera vez que se lee algo, la voz se copia
   sola a `/voces` del almacén (o ahora con `habla instalar`).

Cómo funciona:
- **Sin onnxruntime**: SOMA implementa la red VITS de Piper (codificador de texto con atención relativa, duraciones
  estocásticas, flujo y generador HiFi-GAN) leyendo los pesos directamente del `.onnx`. Va en el mismo programa que `voz`
  (`src/user/voz/habla*.{h,cpp}`) y usa los núcleos libres. En el ordenador de pruebas, 3 s de voz se calculan en 0,6 s con
  un núcleo; la frase siguiente se calcula mientras suena la anterior.
- **Pronunciación propia** (`habla_g2p_es.h`): el texto en español pasa a fonemas con reglas (números a palabras, c/z, ll,
  g/j, r/rr, diptongos e hiatos, acento, alófonos de b/d/g, siglas...), imitando a espeak-ng, que es con lo que se entrenan
  las voces (espeak-ng no se usa: es GPL). En un corpus de 380 frases coincide en el 95 % de las palabras. Con voces de
  América (`es-419`, `es-mx`...) aplica seseo y yeísmo.
- Con una voz de otro idioma lee igualmente, pero con la pronunciación española.

**El orbe habla** (por defecto): las respuestas del orbe se leen en voz alta con la voz elegida. Pulsar **Alt** (para dictar) o
hacer otra pregunta corta la lectura. Al leer se quitan los adornos de markdown, el código, las rutas largas (de
`/workspace/docs/informe.pdf` se lee «informe») y los enlaces («el enlace»). Todo se ajusta en **Ajustes → Voz → Lectura en voz
alta**: activar o desactivar, **voz** (lista desplegable con todas las de `/voces`: copia más en `MODELOS` del pendrive y pulsa
**Instalar del pendrive**; se instalan todas las que falten), **velocidad** y, en voces con varios hablantes, cuál. **Probar voz**
lee una frase de ejemplo. Se guarda en `/etc/habla.conf`.

**Ajustes → Sonido**: volumen de la salida (el mismo que las teclas del portátil), silencio y **Probar sonido**; micrófono
(entrada en una lista desplegable y ganancia). Se guarda en `/etc/sonido.conf` y se aplica al arrancar. También `ajustes sonido`.


## 📰 Documentos con acabado profesional (maquetación en el Procesador de textos)

Pide a SOMA un documento con formato y lo redacta, lo **pagina como en papel**, lo **revisa** y lo deja en **PDF**:

```
documento Redacta un informe trimestral de ventas con gráficos, en PDF
documento prepara una presentación de 8 diapositivas sobre energía solar para el comité
soma redacta un paper sobre redes neuronales con ecuaciones (en LaTeX)
```

También desde el orbe ("redacta un informe... con formato profesional") o desde el **Procesador de textos** (el antiguo Maquetador
vive dentro desde el 457: botón **Maquetación** o *Archivo > Crear un documento maquetado con IA*): elige el tipo, escribe la
petición y pulsa **Crear** (trabaja en el hilo del agente; el orbe enseña el progreso). Tipos: **informe**, **paper** (HTML o LaTeX),
**revista**, **presentación 16:9**, **carta formal**, **currículum**, **email** y **libro A5**. Se guardan en `/workspace/docs/`
(la fuente `.html`/`.tex` y el `.pdf`).

Cómo funciona:
- **El modelo escribe HTML con la hoja de estilo de la casa** (`dg_house_css`: tipografía en puntos, portada, resumen,
  indicadores, tablas con cifras alineadas, recuadros, columnas, gráficos SVG, diapositivas, email, carta, libro) y elige el
  color cambiando seis variables. Para papers con matemáticas escribe LaTeX (motor `tex.c`).
- **Paginación de verdad** (`src/apps/docgen.c`): formatos A4, A4 apaisado, A5, carta, 16:9 y email con
  `<meta name="soma-pagina" content="A4; margen=20; pie={titulo} · {n}; cabecera=...">`. Los cortes se buscan en blanco entre
  bloques, sin dejar un título solo al pie; `.salto-pagina` y cada `.diapositiva` fuerzan página. Texto justificado de verdad.
- **Revisión automática**: lo que se sale de la página, diapositivas desbordadas, imágenes que faltan, última página casi vacía.
- **Revisión de director de arte con IA**: si el modelo es **multimodal** (ve imágenes), recibe las páginas renderizadas tal y
  como saldrán en el PDF y devuelve el documento corregido; si no, revisa con el informe de la maquetación. Hasta dos rondas;
  la corrección solo se acepta si no empeora. El informe queda en `/agent/doc_revision.txt`. Funciona con los cuatro
  proveedores (local con `mmproj`, ChatGPT, Claude y Gemini); si el modelo no admite imágenes, SOMA lo recuerda.
- **Exportar**: PDF (páginas a 192 ppp, 1920×1080 en presentaciones; se abre en cualquier lector y en el de SOMA), **HTML
  autónomo** (con la hoja de estilo incrustada y `@page`, se ve igual en cualquier navegador) y **PNG** por página:
  `documento exportar <ruta> pdf|html|png`, o los botones **PDF** y **HTML** de la vista de maquetación. **Revisar con IA** revisa el
  documento abierto (guarda la versión anterior como `-ant`).
- **Programas también**: cuando el programador termina una aplicación gráfica y el modelo ve imágenes, SOMA la abre, captura
  su ventana y un "diseñador de interfaces" la critica; si propone cambios, el programador hace una ronda de mejora (solo se
  queda si compila). La captura queda en `/agent/coder_captura.png`.

<!-- SOMA_284_GITHUB: la memoria de SOMA (277-283) -->
## 🧠 Memoria de SOMA (portada de memorIA)

SOMA recuerda lo que hablas con él con la memoria de memorIA, portada al núcleo en C (parches 277–283):

- **Hechos y mensajes**: después de cada respuesta, con todo en calma, el modelo saca los hechos de lo que dijiste («El usuario vive
  en Bilbao»), con su fecha y su fuente; si uno sustituye a otro, el antiguo queda como historia. Los mensajes se guardan tal cual.
- **Búsqueda por significado**: con el servidor de embeddings **bge-m3** (`memoria servidor arrancar` lo levanta en el servidor de
  IA, puerto 8089); sin él, por palabras. Lo relevante entra solo en el prompt del agente, junto a la agenda si se habla de planes.
- **Ciclo de sueño**: con SOMA en calma ordena los recuerdos en temas, describe las ramas, fusiona repetidos, olvida lo que no se usa
  (y lo restaura si vuelve a hacer falta), rescata lo importante y parte o une ramas.
- **Cartuchos**: memorias completas e independientes. El primario aprende; hasta 3 más se conectan en solo lectura y el agente los
  consulta a la vez. Se pueden crear, clonar, exportar, importar, vaciar y borrar, y copiar o mover recuerdos entre ellos.
- **La ventana Memoria**: monitor en vivo del ciclo de sueño, explorador del árbol con editor de recuerdos, búsqueda, cartuchos y ajustes.
- **Tu memoria de memorIA**: en el Mac, `python3 tools/exporta_memoria.py CARPETA_DEL_CARTUCHO --servir`; en SOMA, `descargar` cada
  parte y `memoria importar /usuario/memoria-001.smem`. El exportador solo lee `memoria.db` y se salta lo que parezca un secreto.

En el terminal: `memoria ayuda`. Detalles: `docs/PARCHE_277_MEMORIA.md` a `docs/PARCHE_283_APP_MEMORIA.md`.

---

<!-- SOMA_262_PUBLICAR: LCM y llm-limites -->
## 🗣️ LCM: SOMA entiende lo que le pides (sin el modelo de lenguaje)

El **LCM** es un traductor pequeño que vive dentro del núcleo: convierte lo que dices o escribes al orbe en una orden del terminal,
en milisegundos, sin conexión y sin gastar el modelo de lenguaje. Es una red BiLSTM en enteros (dos modelos que votan) entrenada
para SOMA; el entrenamiento y las medidas están en `tools/lcm_ordenes/` y en [github.com/mlalejandre/LCM](https://github.com/mlalejandre/LCM).

```
soma borra el archivo notas.txt                     → rm notas.txt (pregunta antes)
soma ¿serías tan amable de decirme qué archivos contienen la palabra casa?   → contiene casa
soma cierra el navegador                            → cerrar navegador
soma qué hora es                                    → «Son las cinco y diez.»
soma hola, ¿cómo estás?                             → charla, sin el modelo de lenguaje
```

- **98 órdenes** y muchas formas de pedirlas (directas, indirectas o educadas). En un examen a ciegas: 79 % exactas,
  2 % equivocadas y ninguna peligrosa. Lo que **borra, mueve, mata o apaga siempre pregunta** antes («sí» / «no»).
- **Lo que no entiende sigue su camino de siempre** (mayordomo o modelo de lenguaje); si duda, también.
- **Respuestas para la voz**: una frase natural («Son las cinco y diez») en vez de la salida del terminal; se puede
  cambiar a técnicas.
- **Aprende de tus correcciones**: si se equivoca, dile «no era eso» y escríbele la orden buena.
- **Ajustes → LCM**: encender o apagar, voz natural o técnica, umbral de seguridad, probar una frase sin ejecutarla, lo aprendido
  y la letra de las respuestas del orbe. En el terminal: `lcm <frase>` (qué haría, sin ejecutar), `lcm estado`, `lcm apagar`.
- <!-- SOMA_266_AVISO --> **Avisa antes de usar el modelo de lenguaje**: si la petición va al modelo (una pregunta, un programa, un
  documento, una búsqueda), el LCM dice al momento lo que se va a hacer y cuánto suele tardar, con lo que tardaron las anteriores
  del mismo tipo («Voy a programarlo en C con el modelo de IA: primero planifico el programa, después escribo el código y lo
  compruebo, y al final lo pruebo y corrijo lo que falle. Suele tardar unos 2 minutos, ten un poco de paciencia»). Sale en el orbe,
  en la conversación, en el terminal y en voz alta si el orbe lee sus respuestas; la respuesta de verdad lo sustituye.
  Se apaga en **Ajustes → LCM**, donde también se ve lo que suele tardar cada tipo.

## 📏 Modelos con contexto grande: `llm-limites`

Por defecto SOMA habla con el modelo con tamaños prudentes (prompt del agente de 16 KB, de cada orden el modelo ve 450
caracteres). Si tu modelo admite un contexto grande, díselo y SOMA lo aprovecha:

```
llm-limites contexto 250000     la ventana de contexto de tu modelo (con llama.cpp, como mucho el -c del servidor)
llm-limites salida 16000        cuánto puede escribir de una vez (no pases del máximo del modelo)
llm-limites                     enseña los tamaños
llm-limites como-antes          vuelve a los de siempre
llm-limites auto                el contexto lo dice el servidor (lo de por defecto; Seppia: 1 048 576 tokens)
```

Con 250 000 tokens el agente le manda hasta 700 KB de prompt y 29 000 caracteres de cada orden ejecutada. Las respuestas finales
pueden ocupar 384 KB, y si algo no cabe termina con «[... respuesta recortada ...]» en vez de cortarse en silencio. El maquetador
y el programador también lo usan. Se guarda en `/etc/llm_limites.conf`.

## 🧭 Primeros pasos: el asistente  <!-- SOMA_430_GITHUB -->

En el primer arranque de un SOMA sin configurar se abre un asistente a pantalla completa: **teclado** (español o EE. UU.),
**conexión** (cable, móvil por USB o las WiFi cercanas con su clave), **contraseña de la sesión** (activa el llavero), **IA** (en
este equipo, en un servidor de tu red o un proveedor, con una prueba de verdad), **memoria** y **detalles** (zona horaria, si el
reloj guarda UTC o la hora local, y la voz). Todo se puede saltar (AvPag o «Ahora no») y volver atrás, con el teclado o el ratón.
Se vuelve a abrir con el icono **ASISTENTE** del escritorio o la orden `primeros_pasos`.

## ⌨️ Primeros pasos: la ayuda rápida (F1)  <!-- SOMA_297_GITHUB -->

Al arrancar, el orbe da la bienvenida y una tarjeta abajo enseña consejos cortos. No bloquea nada: se puede usar SOMA desde el
primer segundo, y **F1** vuelve a mostrar la ayuda cuando haga falta.

| Tecla | Qué hace |
|---|---|
| Tecla Windows (o tocar Alt) | Aplicaciones en órbita y el reloj |
| Mantener Alt | Hablar con SOMA; al soltar, escribe lo dicho |
| Escribir + Intro | Pedir lo que sea al orbe: abrir apps, buscar, programar, escribir un correo… |
| Clic derecho en un icono en órbita | Cerrar esa aplicación |
| Esc | Detener lo que esté haciendo el agente o la voz |
| F1 | La ayuda rápida otra vez |

## 📧 Correo con IA  <!-- SOMA_297_GITHUB -->

La aplicación **Correo** habla IMAP y SMTP de verdad con el cliente TLS 1.3 de SOMA (nunca se conecta sin cifrar). La primera vez
pide nombre, dirección y clave y pone solos los servidores de Gmail, Yahoo, iCloud, GMX, Zoho o de tu dominio.

- **Buscar como hablas**: «facturas de la luz de octubre», «el correo donde me hablaban del presupuesto de la reforma»; también `de:ana tiene:adjunto esta semana`.
- **Resumir** un mensaje o un hilo y **redactar** respuestas o un correo nuevo desde una frase; el borrador se mejora con Corregir, Formal, Cercano, Breve o Inglés. Nada se envía sin pulsar Enviar o decir «envíalo».
- **Desde el orbe**: «escribe un correo a María diciéndole que llego tarde», «envíalo», «¿tengo correos nuevos?», «resume mis correos de hoy». En el terminal, `correo`.

Avisos: Gmail, Yahoo e iCloud piden una *contraseña de aplicación*. Outlook/Hotmail ya solo acepta OAuth, que SOMA aún no tiene.
La clave se guarda **solo en el equipo** (`/etc/correo.conf`, sin cifrar), y `.gitignore` evita subirla por error.

## ⚡ Cómo decide SOMA el camino de una petición

1. **Documento con formato** (PDF, maquetar, presentación, revista, paper...) → el agente Maquetador (el resultado se abre en el Procesador de textos).
2. **Programa** (crea/haz + app, programa, juego, calculadora...) → Programador.
3. **Una orden o una charla corta dicha con palabras** («borra notas.txt», «qué hora es», «hola») → **LCM**, sin el
   modelo de lenguaje (ver *LCM*). Lo que borra, mueve o apaga pregunta antes; si duda, sigue al paso siguiente.
4. **Operación del sistema** (RAM, disco, archivos, carpetas...) → Mayordomo, sin el modelo.
5. **Conversación, redacción, explicación, traducción** → **respuesta directa**: una sola llamada al modelo.
6. **Correo** («escribe un correo a…», «¿tengo correos nuevos?») → la app Correo; solo envía al pulsar Enviar o decir «envíalo».  <!-- SOMA_297_GITHUB -->
7. **Investigar** («investiga…», «busca información sobre…») → `investiga`: varias búsquedas, lee las páginas y cita fuentes.
8. **Lo demás** (internet, datos actuales, archivos, ejecutar) → agente con herramientas (`search` busca en Wikipedia y DuckDuckGo).

Las palabras se comparan completas, sin mayúsculas ni tildes. Si pides guardar («guárdalo», «en notas.txt»), SOMA guarda el
texto ya escrito. `traza` enseña el tiempo y los tokens de las últimas llamadas al modelo (`/agent/traza.txt`): si algo tarda,
ahí se ve si es el modelo (y si razona en oculto) o el camino.

Mientras trabaja, el orbe enseña una **barra de fases** con iconos (LCM, mayordomo, búsqueda, documento, programador,
orden, pensando, escribiendo, voz, hecho): se ve por qué camino ha ido cada petición.

## 🧾 Exportar el proyecto en texto

`exportar_txt.py` genera archivos `.txt` con el código del proyecto, listos para pegarlos en una conversación con un asistente de IA
(cada archivo entre marcas con su ruta, sus líneas y su huella; nunca binarios ni claves de API, que se sustituyen por `[CLAVE OCULTA]`).
El proyecto completo son unos 6 MB de código, así que lo práctico es ir por partes:

```
python3 exportar_txt.py --indice              # mapa del proyecto (~30 000 tokens): qué hay en cada archivo
python3 exportar_txt.py --tema escritorio     # un tema completo (python3 exportar_txt.py --temas los lista)
python3 exportar_txt.py src/ui/gui.c src/apps/settings.c     # archivos o carpetas concretos
python3 exportar_txt.py                       # todo el código propio, en partes de ~400 KB
python3 exportar_txt.py --cambiados           # solo lo que cambió desde la última exportación completa
```

Los archivos quedan en `exportacion/` (no se sube al repositorio).

Para preparar un parche con Claude hay otro exportador, más corto y centrado en una conversación:

```
python3 tools/exporta_para_claude.py                 # lo cambiado desde el último commit
python3 tools/exporta_para_claude.py --tema lcm      # un tema (--temas los lista: lcm, voz, orbe, llm, maquetador...)
python3 tools/exporta_para_claude.py --funcion lang_compile src/ui/gui.c
```

Crea `para_claude_FECHA.txt` con el estado del repositorio, los parches aplicados y los archivos pedidos (sin claves ni binarios).

Si Claude puede leer el repositorio directamente (Claude Code, o una sesión con el repositorio de GitHub conectado), empieza por
[`CLAUDE.md`](CLAUDE.md): qué es cada parte, cómo se compila y se prueba, cómo son los parches y en qué punto está el proyecto; el
índice de los documentos de cada parche está en [`docs/INDICE.md`](docs/INDICE.md). Temas nuevos de los exportadores:
`compresor`, `partituras`, `problemas`, `wiki`, `redlocal` y `procesador`.  <!-- SOMA_467_GITHUB -->

## 📄 Licencia

Distribuido bajo licencia MIT. Consulta el archivo LICENSE para más detalles.

## 👤 Autor

SOMA está diseñado y desarrollado por **Marcos Luis Álvarez Alejandre**.

- Correo: mlalejandre@gmail.com
- YouTube: [Mente de Von Neumann](https://youtube.com/@mentedevonneumann)
- GitHub: [mlalejandre/x86-soma](https://github.com/mlalejandre/x86-soma)

Estos datos también aparecen dentro del sistema, en **Ajustes → Acerca de**.
