# Parche 468 · Horizonte (H00): red de seguridad y línea base del escritorio

Primer parche de la serie **SOMA Horizonte** (468 en adelante), que añade al escritorio una barra inferior, un campo «¿Qué
quieres hacer?», un orbe minimalista, botones Apartar/Cerrar con nombre, columnas y pilas, sin quitar nada de lo que hay.
Este parche **no cambia el sistema**: solo añade la forma de demostrar, en cada parche siguiente, que no se ha roto nada.

## Qué añade

| Archivo | Qué es |
|---|---|
| `tests/test_hz_inventario_468.py` | Prueba del anfitrión (entra en `make test`): lee la tabla real del escritorio (`her_dock_items`) y la lista de aplicaciones (`enum app_mode`) y las compara con el inventario. Falla si se añade, quita o renombra una aplicación sin actualizarlo, si hay etiquetas repetidas (son la clave de `/etc/escritorio.conf`) o si una aplicación no tiene icono ni está declarada como «sin icono». |
| `tests/hz_inventario_468.txt` | El inventario: 36 aplicaciones con icono y 1 sin icono (`APP_SOMA_APP`, las ventanas de los programas SOMA-LANG y Python). |
| `tools/hz_recorrido.py` | Recorrido del escritorio en QEMU (x86_64): con el escritorio ya en marcha ejecuta órdenes por `opt/soma/cmds` (SOMA_159) y comprueba lo que sale. Escenarios de este parche: `ventanas` (`escritorio prueba 2`) y `rendimiento`. Con `--capturas DIR` guarda una captura de cada escenario. Las fases siguientes añaden escenarios; los anteriores no se tocan. |
| `make hz-check` | Lanza el recorrido (`HZ_CAPTURAS=dir` para las capturas). Como `fault-check` o `soak-check`, no forma parte de `make ci`. |

## Inventario del escritorio (comprobado en el código)

Varias ventanas de la misma aplicación: Terminal, Bloc de notas, Imágenes, Lector PDF, Archivos, Paint y Coder
(`her_multi_app`). El resto, una ventana. Avisan de cambios sin guardar al cerrar (`her_inst_dirty`): Bloc de notas, Paint y
Coder. Esc propio (`her_esc_propio` y la cadena de Esc de `gui.c`): Agentes, Captura, Cámara, Grabadora, Calendario, Monitor,
Discos, Contactos, Noticias, Hoja, Procesador de textos, SSH, VPN, Consolas, Calculadora, Minero, Partituras, Compresor; en
varias de ellas, Esc sin nada abierto **cierra la ventana**.

| Etiqueta | Aplicación | Notas |
|---|---|---|
| SOMA | `APP_AGENT_CHAT` | chat; Esc no sale |
| TERM | `APP_TERMINAL_SHELL` | varias ventanas (`term_slot`) |
| WEB | `APP_WEB_BROWSER` | camino de dibujo propio (SOMA_152) |
| FILES | `APP_FILE_MANAGER` | varias ventanas |
| IMG | `APP_IMAGE_VIEWER` | varias ventanas |
| NOTES | `APP_NOTEPAD` | varias ventanas; avisa de cambios |
| MEM | `APP_AGENT_MEMORY` | |
| LAYOUT | `APP_LAYOUT` | |
| CODER | `APP_CODER_APP` | varias ventanas; avisa de cambios |
| PAINT | `APP_PAINT` | varias ventanas; avisa de cambios |
| AGENTES | `APP_AGENTS` | Esc cierra |
| MEDIA | `APP_MEDIA` | |
| PDF | `APP_PDF` | varias ventanas |
| MONITOR | `APP_SYSMON` | se repinta solo cada segundo |
| GRABAR | `APP_RECORDER` | Esc para y cierra |
| CAMARA | `APP_CAMERA` | Esc cierra |
| CAPTURA | `APP_CAPTURE` | Esc cierra |
| AJUSTES | `APP_SETTINGS` | |
| YOUTUBE | `APP_YOUTUBE` | **apartarla para el vídeo** (`youtube_close`) |
| AGENDA | `APP_AGENDA` | |
| CORREO | `APP_CORREO` | Esc cierra lo abierto o la ventana |
| DISCOS | `APP_DISCOS` | autorizaciones propias |
| NOTICIAS | `APP_NOTICIAS` | |
| CONTACTOS | `APP_CONTACTOS` | Esc cierra |
| HOJA | `APP_HOJA` | |
| TEXTOS | `APP_DOCUMENTO` | |
| SSH | `APP_SSH` | la sesión sigue sin la ventana delante |
| VPN | `APP_VPN` | |
| CONSOLAS | `APP_MEGADRIVE` | se queda con el teclado al jugar |
| CALCULADORA | `APP_CALCULADORA` | |
| ASISTENTE | `APP_PRIMEROS` | no es una ventana: abre los primeros pasos |
| MINERO | `APP_MINERO` | autorizaciones propias |
| RED | `APP_RED` | |
| WIKI | `APP_WIKI` | |
| PARTITURAS | `APP_PARTITURA` | sigue sonando apartada; se para al cerrar |
| COMPRESOR | `APP_COMPRESOR` | |
| (sin icono) | `APP_SOMA_APP` | ventana de los programas; Esc la cierra |

## Rutas trazadas (para no romperlas)

- **Clic en un icono de la órbita:** `her_dp_begin`/`her_dp_end` → `her_open_app` (si ya está abierta la trae delante; si está
  apartada, la restaura; si no, crea el nodo, coloca la ventana y llama a su `*_init`).
- **Clic en una ventana:** `her_win_hit_target` de arriba abajo: 3 = la X (aparta con `her_minimize_window_fx`), 1 = título
  (arrastre), 2 = borde (redimensión), 4 = cuerpo (se pasa a la aplicación, una rama por aplicación en `gui.c`).
- **Tecla:** `kgetc` → portapapeles → Esc del dictado → ayuda → Esc que para la lectura/misión → Esc propio de cada aplicación →
  con el foco en el orbe, la misión (Intro la envía a SOMA) → si no, la aplicación activa.
- **Cerrar de verdad:** apartar y después soltar el icono en el agujero negro o clic derecho sobre él
  (`her_kill_minimized_vortex`, con el aviso de cambios sin guardar de `her_kill_confirmed`), o `gui_close_app`
  (`her_close_target_window_vortex`).
- **Tecla Windows:** `console_take_super` en el bucle; con ventanas, el orbe al frente (`her_summon_run`); sin ventanas, la
  órbita de iconos (`her_toggle_icons`). **Alt** mantenida dicta (`gui_voz.c`); un toque corto abre el orbe; Alt con otra tecla
  descarta la grabación y deja pasar la tecla.
- **Bloqueo y primeros pasos:** `her_bloqueo_tick` y `her_pp_tick` se atienden antes que la tecla Windows y que el ratón.

## Franja inferior (lo que ya se dibuja abajo)

Las tarjetas de apagar y reiniciar y el cuadro de estado (hora, batería, red) solo se dibujan con la órbita de iconos abierta.
Los consejos y el recorrido de la ayuda ya reservan 44 px abajo (`SOMA_SYSTEM_BAR_H`, `ay_rect_recorrido`). El aviso del
portapapeles sale a 110 px del borde inferior. Una barra de 40 px no choca con nada de esto.

## Correcciones al mapa del paquete de instrucciones

Comprobado en el código, distinto de lo que decía el paquete «SOMA Horizonte»:

- **Varias ventanas por aplicación:** no solo el Terminal; también Bloc de notas, Imágenes, PDF, Archivos, Paint y Coder.
- **Alto mínimo:** al redimensionar es 260 px (180 en pantallas de menos de 650 px). Los 600 px son el tamaño **al abrir**.
  Dos ventanas apiladas sí caben; el diseño mantiene columnas por sencillez, no por imposibilidad.
- **La consola serie con el escritorio en marcha** no es la shell: lo que entra por ella llega como teclado al escritorio (va
  al orbe). Las órdenes de prueba van por `opt/soma/cmds`, que es lo que usa `tools/hz_recorrido.py`.

## Línea base (QEMU, x86_64)

QEMU 8.2 sin KVM en un anfitrión de 2 procesadores compartidos, `-vga std`, 1920×1080, 512 MiB, escritorio vacío:

- `rendimiento`: 40 fotogramas por segundo; entre fotogramas p50 27 ms, p95 39 ms, p99 46-47 ms; ninguno de más de 50 ms.
- `escritorio prueba 2`: las 10 aplicaciones de la prueba, 2/2 ciclos, memoria de vuelta a su valor, montículo correcto.

Las cifras solo valen para compararse con otras tomadas en la misma máquina y las mismas condiciones.

## Pruebas

| Prueba | Resultado |
|---|---|
| `python3 tests/test_hz_inventario_468.py` | PASS (117 comprobaciones) |
| `python3 tools/hz_recorrido.py` (sobre la imagen sin cambios) | PASS (ventanas, rendimiento) |
| `make ci` | ver el apartado del CHANGELOG |

## Cómo se quita

`python3 parche_468_hz_red.py --revertir`. No hace falta `make` (no cambia el núcleo).
